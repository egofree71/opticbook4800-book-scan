#pragma once
#include "Scanner.h"
#include <QImage>
#include <QString>
#include <sys/stat.h>

namespace book {
enum class Rotation { None, Right, Left, Even, Odd };
/** Tracks the next file number and the single page eligible for deletion.
 * Call saved() or deleted() only after successful filesystem operations.
 * Changing the output sequence invalidates the previous deletion target.
 */
class PageSequence {
public:
    void reset(int next) noexcept { next_=next; lastPath_.clear(); last_=0; }
    int next() const noexcept { return next_; }
    const QString& lastPath() const noexcept { return lastPath_; }
    void saved(QString path, int number);
    void deleted() noexcept;
private:
    int next_=1, last_=0;
    QString lastPath_;
};
/** Convert the scanner's owned buffer to an image without copying the pixels. */
QImage toImage(Frame frame);
/** Rotate according to the output number; retain image resolution metadata. */
void rotatePage(QImage& image, Rotation rotation, int number);
/** Construct a single output filename. The prefix must not contain path separators. */
QString pagePath(const QString& folder, const QString& prefix, int digits, int number, const QString& format);
/** Return one past the highest numbered image for an exact prefix in the folder.
 * Recognizes PNG, JPEG and TIFF regardless of extension case or number width.
 * Returns 1 if no match exists, or the reserved limit if numbers are exhausted.
 */
int discoverNextNumber(const QString& folder, const QString& prefix);
/** Filesystem identity of a successfully published page. */
struct PageFileIdentity {
    struct stat metadata{};
};
/** Encode and publish atomically without replacing an existing file.
 * Throws on failure; returns the identity of the published file on success.
 */
PageFileIdentity savePage(const QImage& image, const QString& path, const QString& format, int quality);
/** Atomically replace only the previously saved page, after checking its identity.
 * Reject missing, replaced, or modified files. External concurrent edits are unsupported.
 * The returned identity is used for subsequent manual rotations.
 */
PageFileIdentity replacePage(const QImage& image, const QString& path, const QString& format,
                             int quality, const PageFileIdentity& expected);
}
