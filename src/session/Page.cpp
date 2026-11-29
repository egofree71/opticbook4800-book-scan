/** @file
 * @brief Image ownership, page orientation and non-overwriting file publication.
 */
#include "Page.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageWriter>
#include <QTemporaryFile>
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <memory>
#include <unistd.h>
#include <fcntl.h>
#include <sys/syscall.h>
#include <linux/fs.h>

namespace book {
QImage toImage(Frame frame) {
    auto owned = std::make_unique<Frame>(std::move(frame));
    const auto format = owned->mode == Mode::Color ? QImage::Format_RGB888 :
                        owned->mode == Mode::Gray ? QImage::Format_Grayscale8 : QImage::Format_Mono;
    const int dpm = qRound(owned->dpi / 0.0254);
    auto* buffer = owned.release();
    QImage image(buffer->pixels.data(), buffer->width, buffer->height, buffer->stride, format,
                 [](void* data) { delete static_cast<Frame*>(data); }, buffer);
    if (image.isNull()) throw std::runtime_error("Cannot create image");
    if (format == QImage::Format_Mono) image.setColorTable({qRgb(255,255,255), qRgb(0,0,0)});
    image.setDotsPerMeterX(dpm);
    image.setDotsPerMeterY(dpm);
    return image;
}
void rotatePage(QImage& image, Rotation rotation, int number) {
    if (rotation == Rotation::Right || rotation == Rotation::Left) {
        const int dpm = image.dotsPerMeterX();
        image = image.transformed(QTransform().rotate(rotation == Rotation::Right ? 90 : -90));
        if (image.isNull()) throw std::runtime_error("Cannot rotate image");
        image.setDotsPerMeterX(dpm); image.setDotsPerMeterY(dpm);
        return;
    }
    if (!((rotation == Rotation::Odd && number % 2) || (rotation == Rotation::Even && number % 2 == 0))) return;
    rotate180(image);
}
void rotate180(QImage& image) {
    // Swap opposing pixels, not entire scanline padding. Keep mono images packed.
    const int w = image.width(), h = image.height();
    auto* data = image.bits();
    if (!data) throw std::runtime_error("Cannot access image pixels");
    const qsizetype stride = image.bytesPerLine();
    const int channels = image.depth()/8;
    const bool mono = image.format() == QImage::Format_Mono;
    for (int y=0; y<(h+1)/2; ++y) {
        auto* top = data+qsizetype(y)*stride;
        auto* bottom = data+qsizetype(h-1-y)*stride;
        const int count = top==bottom ? w/2 : w;
        for (int x=0; x<count; ++x) {
            const int other=w-1-x;
            if (mono) {
                const unsigned char m1 = 0x80u >> (x%8), m2 = 0x80u >> (other%8);
                if (bool(top[x/8]&m1) != bool(bottom[other/8]&m2)) {
                    top[x/8] ^= m1;
                    bottom[other/8] ^= m2;
                }
            } else {
                for (int c=0;c<channels;++c)
                    std::swap(top[x*channels+c], bottom[other*channels+c]);
            }
        }
    }
}
QString pagePath(const QString& folder, const QString& prefix, int digits, int number, const QString& format) {
    if (folder.isEmpty() || prefix.contains('/') || prefix.contains('\\') || prefix.contains(QChar(0)) || digits<1 || digits>9 || number<1 || number>=999999999 ||
        (format!="png" && format!="jpg" && format!="tif")) throw std::invalid_argument("Invalid output settings");
    return QDir(folder).absoluteFilePath(prefix+QString::number(number).rightJustified(digits,'0')+'.'+format);
}
int discoverNextNumber(const QString& folder, const QString& prefix) {
    if (folder.isEmpty() || !QDir(folder).exists()) return 1;
    constexpr int limit = 999999998;
    int highest = 0;
    QDirIterator files(folder, QDir::Files | QDir::Hidden | QDir::System);
    while (files.hasNext()) {
        files.next();
        const QString name = files.fileName();
        if (!name.startsWith(prefix)) continue;
        const auto dot = name.lastIndexOf('.');
        if (dot <= prefix.size()) continue;
        const QString extension = name.mid(dot + 1).toLower();
        if (extension != "png" && extension != "jpg" && extension != "jpeg" &&
            extension != "tif" && extension != "tiff") continue;
        const QString number = name.mid(prefix.size(), dot - prefix.size());
        if (!std::all_of(number.cbegin(), number.cend(), [](QChar c) {
            return c >= QChar('0') && c <= QChar('9');
        })) continue;
        // Saturate rather than wrapping if a directory contains an oversized number.
        int value = 0;
        for (QChar c : number) {
            const int digit = c.unicode() - '0';
            if (value > (limit - digit) / 10) { value = limit; break; }
            value = value * 10 + digit;
        }
        highest = std::max(highest, value);
    }
    return highest >= limit - 1 ? limit : highest + 1;
}
PageDestination preparePage(const OutputSettings& output) {
    if (!QFileInfo(output.folder).isDir()) throw std::runtime_error("Destination folder does not exist");
    const int next = discoverNextNumber(output.folder, output.prefix);
    if (next >= 999999998) throw std::runtime_error("Page number limit reached");
    const auto path = pagePath(output.folder, output.prefix, output.digits, next, output.format);
    if (QFileInfo::exists(path)) throw std::runtime_error("Destination file already exists; retry the scan");
    return {path, next};
}
namespace {
mode_t newPageMode = 0600;
// Publication has already committed: a sync failure must not turn it into a retry.
bool syncDirectory(const QString& path) {
    const auto dir = QFile::encodeName(QFileInfo(path).absolutePath());
    const int fd = ::open(dir.constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) return false;
    int result;
    do { result = ::fsync(fd); } while (result < 0 && errno == EINTR);
    ::close(fd);
    return result == 0;
}
PageFileIdentity encodePage(QTemporaryFile& temp, const QImage& image, const QString& format, int quality, mode_t mode) {
    if (!temp.open()) throw std::runtime_error(temp.errorString().toStdString());
    QImageWriter writer(&temp, format.toLatin1());
    if (format == "jpg") writer.setQuality(quality);
    if (format == "tif") writer.setCompression(1);
    if (!writer.write(image)) throw std::runtime_error(writer.errorString().toStdString());
    if (::fchmod(temp.handle(), mode) != 0) throw std::runtime_error("Cannot set image permissions");
    if (!temp.flush() || ::fsync(temp.handle()) != 0) throw std::runtime_error("Cannot flush image to disk");
    PageFileIdentity identity;
    if (::fstat(temp.handle(), &identity.metadata) != 0) throw std::runtime_error("Cannot identify saved image");
    return identity;
}
struct stat checkIdentity(const QByteArray& path, const PageFileIdentity& expected) {
    struct stat actual{};
    const auto& saved=expected.metadata;
    if (::lstat(path.constData(), &actual) != 0 || !S_ISREG(actual.st_mode) ||
        actual.st_dev != saved.st_dev || actual.st_ino != saved.st_ino ||
        actual.st_size != saved.st_size || actual.st_mtim.tv_sec != saved.st_mtim.tv_sec ||
        actual.st_mtim.tv_nsec != saved.st_mtim.tv_nsec)
        throw std::runtime_error("Last page was removed or modified outside the application");
    return actual;
}
}
void initializePagePermissions() {
    const mode_t mask = ::umask(0);
    ::umask(mask);
    newPageMode = 0666 & ~mask;
}
void removePage(const QString& path, const PageFileIdentity& expected) {
    const auto target = QFile::encodeName(path);
    checkIdentity(target, expected);
    if (::unlink(target.constData()) != 0)
        throw std::runtime_error(std::string("Cannot delete page: ") + std::strerror(errno));
}
PageFileIdentity savePage(const QImage& image, const QString& path, const QString& format, int quality) {
    if (QFile::exists(path)) throw std::runtime_error("Destination file already exists");
    QTemporaryFile temp(path+".partial.XXXXXX");
    auto identity=encodePage(temp,image,format,quality,newPageMode);
    // Atomic no-replace publication also works on filesystems without hard links
    // when renameat2 is supported. Never fall back to an overwriting rename.
    const auto source = QFile::encodeName(temp.fileName());
    const auto target = QFile::encodeName(path);
#ifdef SYS_renameat2
    if (::syscall(SYS_renameat2, AT_FDCWD, source.constData(), AT_FDCWD, target.constData(), RENAME_NOREPLACE) == 0) {
        temp.setAutoRemove(false);
        identity.directorySynced = syncDirectory(path);
        return identity;
    }
    if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP)
        throw std::runtime_error(std::string("Cannot publish image: ")+std::strerror(errno));
#endif
    if (::link(source.constData(), target.constData()) != 0)
        throw std::runtime_error(std::string("Cannot publish image: ")+std::strerror(errno));
    if (::unlink(source.constData()) == 0) temp.setAutoRemove(false);
    identity.directorySynced = syncDirectory(path);
    return identity;
}
PageFileIdentity replacePage(const QImage& image, const QString& path, const QString& format,
                             int quality, const PageFileIdentity& expected) {
    const auto target=QFile::encodeName(path);
    const auto original = checkIdentity(target,expected);
    QTemporaryFile temp(path+".partial.XXXXXX");
    auto identity=encodePage(temp,image,format,quality,original.st_mode & 0777);
    // The original remains readable until a complete replacement is ready.
    // Do not edit the same file concurrently in another application.
    checkIdentity(target,expected);
    const auto source=QFile::encodeName(temp.fileName());
    if (::rename(source.constData(),target.constData()) != 0)
        throw std::runtime_error(std::string("Cannot replace rotated page: ")+std::strerror(errno));
    temp.setAutoRemove(false);
    identity.directorySynced = syncDirectory(path);
    return identity;
}
}
