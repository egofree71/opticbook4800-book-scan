// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Image ownership, page orientation and non-overwriting file publication.
 */
#include "Page.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageWriter>
#include <QImageReader>
#include <QTemporaryFile>
#include <QSet>
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <memory>
#include <optional>
#include <unistd.h>
#include <fcntl.h>
#include <sys/syscall.h>
#include <sys/stat.h>
#include <linux/fs.h>

namespace book {
QImage toImage(Frame frame) {
    auto owned = std::make_unique<Frame>(std::move(frame));
    const auto format = owned->mode == Mode::Color ? QImage::Format_RGB888 :
                        owned->mode == Mode::Gray ? QImage::Format_Grayscale8 : QImage::Format_Mono;
    // Qt stores resolution in dots per meter; one inch is exactly 0.0254 m.
    const int dpm = qRound(owned->dpi / 0.0254);
    // Tie the frame lifetime to the implicitly shared QImage, including queued
    // copies crossing threads. The cleanup callback releases the pixel storage.
    auto* buffer = owned.release();
    QImage image(buffer->pixels.data(), buffer->width, buffer->height, buffer->stride, format,
                 [](void* data) { delete static_cast<Frame*>(data); }, buffer);
    if (image.isNull()) throw std::runtime_error("Cannot create image");
    // SANE mono uses MSB-first bits with 1 = black, so index zero is white.
    if (format == QImage::Format_Mono) image.setColorTable({qRgb(255,255,255), qRgb(0,0,0)});
    image.setDotsPerMeterX(dpm);
    image.setDotsPerMeterY(dpm);
    return image;
}
int rotationDegrees(Rotation rotation, int number) {
    if (rotation == Rotation::Right) return 90;
    if (rotation == Rotation::Left) return -90;
    if (number > 0 && ((rotation == Rotation::Odd && number % 2) || (rotation == Rotation::Even && number % 2 == 0))) return 180;
    return 0;
}
void rotateImage(QImage& image, int degrees) {
    if (degrees == 90 || degrees == -90) {
        const int dpm = image.dotsPerMeterX();
        image = image.transformed(QTransform().rotate(degrees));
        if (image.isNull()) throw std::runtime_error("Cannot rotate image");
        image.setDotsPerMeterX(dpm); image.setDotsPerMeterY(dpm);
        return;
    }
    if (degrees == 180) rotate180(image);
}
void rotate180(QImage& image) {
    // Swap opposing pixels, not entire scanline padding. Keep mono images packed.
    const int w = image.width(), h = image.height();
    auto* data = image.bits();
    if (!data) throw std::runtime_error("Cannot access image pixels");
    const qsizetype stride = image.bytesPerLine();
    // The middle row of an odd-height image must be swapped only halfway;
    // packed mono bits cannot be reversed by exchanging padded bytes.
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
QString pagePath(const QString& folder, const QString& prefix, int number, const QString& format) {
    if (folder.isEmpty() || prefix.contains('/') || prefix.contains('\\') || prefix.contains(QChar(0)) || (number==0 && prefix.trimmed().isEmpty()) || number<0 || number>=999999999 ||
        (format!="png" && format!="jpg" && format!="tif")) throw std::invalid_argument("Invalid output settings");
    return QDir(folder).absoluteFilePath(prefix+(number ? QString::number(number).rightJustified(4,'0') : QString())+'.'+format);
}
int discoverNextNumber(const QString& folder, const QString& prefix, const QString& format) {
    if (format != "png" && format != "jpg" && format != "tif")
        throw std::invalid_argument("Invalid output format");
    if (folder.isEmpty() || !QDir(folder).exists()) return 1;
    constexpr int limit = 999999998;
    QSet<int> occupied;
    // Count matching directory entries, including hidden files and dangling
    // symlinks, so an occupied name cannot block repeated scan attempts.
    QDirIterator files(folder, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    while (files.hasNext()) {
        files.next();
        const QString name = files.fileName();
        if (!name.startsWith(prefix)) continue;
        const auto dot = name.lastIndexOf('.');
        if (dot <= prefix.size()) continue;
        const QString extension = name.mid(dot + 1).toLower();
        if (extension != format && !(format == "jpg" && extension == "jpeg") &&
            !(format == "tif" && extension == "tiff")) continue;
        const QString number = name.mid(prefix.size(), dot - prefix.size());
        if (!std::all_of(number.cbegin(), number.cend(), [](QChar c) {
            return c >= QChar('0') && c <= QChar('9');
        })) continue;
        // Saturate rather than wrapping. Out-of-range suffixes cannot occupy
        // an allocatable number and must not hide lower gaps.
        int value = 0;
        for (QChar c : number) {
            const int digit = c.unicode() - '0';
            if (value > (limit - digit) / 10) { value = limit; break; }
            value = value * 10 + digit;
        }
        if (value > 0 && value < limit) occupied.insert(value);
    }
    int next = 1;
    while (next < limit && occupied.contains(next)) ++next;
    return next;
}
PageDestination preparePage(const OutputSettings& output) {
    const auto folder = QFile::encodeName(output.folder);
    struct stat directory{};
    if (::stat(folder.constData(), &directory) != 0)
        throw std::runtime_error(std::string("Cannot access destination folder: ") + std::strerror(errno));
    if (!S_ISDIR(directory.st_mode)) throw std::runtime_error("Destination is not a directory");
    // Best-effort access check only: publication still has to handle concurrent
    // permission changes, exhausted space and storage failures.
    if (::access(folder.constData(), W_OK | X_OK) != 0)
        throw std::runtime_error(std::string("Cannot write to destination folder: ") + std::strerror(errno));
    const int next = output.numbering ? discoverNextNumber(output.folder, output.prefix, output.format) : 0;
    if (next >= 999999998) throw std::runtime_error("Page number limit reached");
    const auto path = pagePath(output.folder, output.prefix, next, output.format);
    struct stat target{};
    if (::lstat(QFile::encodeName(path).constData(), &target) == 0) {
        if (output.numbering || !output.overwrite)
            throw std::runtime_error("Destination file already exists; retry the scan");
        if (!S_ISREG(target.st_mode))
            throw std::runtime_error("Destination is not a regular file");
    } else {
        const int error = errno;
        if (error != ENOENT)
            throw std::runtime_error(std::string("Cannot access destination file: ") + std::strerror(error));
        if (output.overwrite)
            throw std::runtime_error("Approved destination no longer exists; retry the scan");
    }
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
// Keep the first short/failed write even when an image plugin reports only
// an unspecified encoder error or attempts further writes after the failure.
class ImageTemporaryFile : public QTemporaryFile {
public:
    explicit ImageTemporaryFile(const QString& path)
        : QTemporaryFile(QDir(QFileInfo(path).absolutePath()).filePath(".opticbook-XXXXXX")) {}
    QString writeFailure() const { return writeFailure_; }
protected:
    qint64 writeData(const char* data, qint64 size) override {
        errno = 0;
        const qint64 written = QTemporaryFile::writeData(data, size);
        const int writeError = errno;
        if (written != size && writeFailure_.isEmpty()) {
            if (error() != QFileDevice::NoError) writeFailure_ = errorString();
            else if (writeError) writeFailure_ = QString::fromLocal8Bit(std::strerror(writeError));
            else writeFailure_ = QStringLiteral("Incomplete write");
        }
        return written;
    }
private:
    QString writeFailure_;
};
void encodePage(ImageTemporaryFile& temp, const QImage& image, const QString& format, int quality, int tiffCompression, mode_t mode) {
    // Unbuffered writes expose device errors during encoding instead of
    // deferring them to an unrelated encoder diagnostic.
    if (!static_cast<QFile&>(temp).open(QIODevice::ReadWrite | QIODevice::Unbuffered))
        throw std::runtime_error("Cannot create temporary image: " + temp.errorString().toStdString());
    QImageWriter writer(&temp, format.toLatin1());
    if (format == "jpg") writer.setQuality(quality);
    // Qt's TIFF plugin uses compression value 1 for lossless LZW.
    if (format == "tif") writer.setCompression(tiffCompression);
    const bool encoded = writer.write(image);
    if (!temp.writeFailure().isEmpty())
        throw std::runtime_error("Cannot write temporary image: " + temp.writeFailure().toStdString());
    if (temp.error() != QFileDevice::NoError)
        throw std::runtime_error("Cannot write temporary image: " + temp.errorString().toStdString());
    if (!encoded)
        throw std::runtime_error("Cannot encode " + format.toUpper().toStdString() + " image: " + writer.errorString().toStdString());
    // QTemporaryFile starts private (0600); apply the intended final mode
    // before publication, while failures can still leave the target untouched.
    if (::fchmod(temp.handle(), mode) != 0)
        throw std::runtime_error(std::string("Cannot set image permissions: ") + std::strerror(errno));
    if (!temp.flush())
        throw std::runtime_error("Cannot flush image: " + temp.errorString().toStdString());
    int synced;
    do { synced = ::fsync(temp.handle()); } while (synced < 0 && errno == EINTR);
    if (synced != 0)
        throw std::runtime_error(std::string("Cannot synchronize image to disk: ") + std::strerror(errno));
}
std::optional<mode_t> regularFileMode(const QByteArray& path) {
    struct stat actual{};
    if (::lstat(path.constData(), &actual) != 0) {
        const int error = errno;
        if (error == ENOENT) return std::nullopt;
        throw std::runtime_error(std::string("Cannot access page: ") + std::strerror(error));
    }
    if (!S_ISREG(actual.st_mode))
        throw std::runtime_error("Page target is not a regular file");
    return actual.st_mode & 0777;
}
}
void initializePagePermissions() {
    // Reading umask temporarily changes process-wide state. Do this before
    // threads can create files, then use the cached mode for every publication.
    const mode_t mask = ::umask(0);
    ::umask(mask);
    newPageMode = 0666 & ~mask;
}
QImage loadSavedPage(const QString& path, const QString& format) {
    // Refuse symlinks and avoid blocking on non-regular entries such as FIFOs.
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return {};
    QFile file;
    if (!file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return {};
    }
    struct stat opened{};
    if (::fstat(fd, &opened) != 0 || !S_ISREG(opened.st_mode)) return {};
    QImageReader reader(&file, format.toLatin1());
    reader.setAutoDetectImageFormat(false);
    const QSize size = reader.size();
    // Bound decoded storage even for compressed files; the maximum physical
    // 1200-dpi platen fits within 600 MiB at four bytes per pixel.
    if (!size.isValid() || size.isEmpty() || size.width()>20000 || size.height()>20000 ||
        qint64(size.width()) * size.height() * 4 > 600LL*1024*1024) return {};
    QImage image = reader.read();
    if (image.size()!=size) return {};
    return image;
}
void removePage(const QString& path) {
    const auto target = QFile::encodeName(path);
    if (!regularFileMode(target)) return;
    if (::unlink(target.constData()) != 0 && errno != ENOENT)
        throw std::runtime_error(std::string("Cannot delete page: ") + std::strerror(errno));
}
bool savePage(const QImage& image, const QString& path, const QString& format, int quality, int tiffCompression) {
    if (QFile::exists(path)) throw std::runtime_error("Destination file already exists");
    ImageTemporaryFile temp(path);
    encodePage(temp, image, format, quality, tiffCompression, newPageMode);
    // Atomic no-replace publication also works on filesystems without hard links
    // when renameat2 is supported. Never fall back to an overwriting rename.
    const auto source = QFile::encodeName(temp.fileName());
    const auto target = QFile::encodeName(path);
#ifdef SYS_renameat2
    if (::syscall(SYS_renameat2, AT_FDCWD, source.constData(), AT_FDCWD, target.constData(), RENAME_NOREPLACE) == 0) {
        temp.setAutoRemove(false);
        return syncDirectory(path);
    }
    if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP)
        throw std::runtime_error(std::string("Cannot publish image: ")+std::strerror(errno));
#endif
    if (::link(source.constData(), target.constData()) != 0)
        throw std::runtime_error(std::string("Cannot publish image: ")+std::strerror(errno));
    if (::unlink(source.constData()) == 0) temp.setAutoRemove(false);
    return syncDirectory(path);
}
bool replacePage(const QImage& image, const QString& path, const QString& format, int quality, int tiffCompression) {
    const auto target = QFile::encodeName(path);
    const auto mode = regularFileMode(target);
    if (!mode) throw MissingPage();
    ImageTemporaryFile temp(path);
    encodePage(temp, image, format, quality, tiffCompression, *mode);
    // The caller has authorized this path. Keep the original readable until
    // a complete replacement is ready; do not recreate a missing target.
    if (!regularFileMode(target)) throw MissingPage();
    const auto source=QFile::encodeName(temp.fileName());
    if (::rename(source.constData(),target.constData()) != 0)
        throw std::runtime_error(std::string("Cannot replace page: ")+std::strerror(errno));
    temp.setAutoRemove(false);
    return syncDirectory(path);
}
}
