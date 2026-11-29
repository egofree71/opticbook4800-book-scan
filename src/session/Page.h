#pragma once
#include "Scanner.h"
#include <QImage>
#include <QString>
#include <sys/stat.h>

namespace book {
enum class Rotation { None, Right, Left, Even, Odd };
/** Convert the scanner's owned buffer to an image without copying the pixels. */
QImage toImage(Frame frame);
/** Rotate according to the output number; retain image resolution metadata. */
void rotate180(QImage& image);
void rotatePage(QImage& image, Rotation rotation, int number);
/** Construct a single output filename. The prefix must not contain path separators. */
QString pagePath(const QString& folder, const QString& prefix, int digits, int number, const QString& format);
/** Return one past the highest numbered image for an exact prefix in the folder.
 * Recognizes PNG, JPEG and TIFF regardless of extension case or number width.
 * Returns 1 if no match exists, or the reserved limit if numbers are exhausted.
 */
int discoverNextNumber(const QString& folder, const QString& prefix);
/** Immutable output settings for one acquisition. */
struct OutputSettings {
    QString folder, prefix, format;
    int digits = 4;
};
struct PageDestination {
    QString path;
    int number;
};
/** Resolve the next filename on the filesystem; never opens or replaces an image. */
PageDestination preparePage(const OutputSettings& output);
/** Filesystem identity of a successfully published page. */
struct PageFileIdentity {
    struct stat metadata{};
    bool directorySynced = true; ///< False if publication succeeded but directory sync failed.
};
/** Capture the process umask before starting any threads. */
void initializePagePermissions();
/** Delete only the page matching the stored identity; concurrent edits are unsupported. */
void removePage(const QString& path, const PageFileIdentity& expected);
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
