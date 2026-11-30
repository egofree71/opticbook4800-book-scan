#pragma once
#include "Scanner.h"
#include <QImage>
#include <QString>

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
/** Capture the process umask before starting any threads. */
void initializePagePermissions();
/** Delete the eligible last page by path, without comparing file identity.
 * @pre The caller owns the target path for the current scanning session.
 * @throws std::runtime_error If the target is missing, not a regular file or cannot be removed.
 */
void removePage(const QString& path);
/** Encode and publish atomically without replacing an existing file.
 * @return True if the directory was synchronized; false if publication succeeded but synchronization failed.
 * @throws std::runtime_error On publication failure.
 */
bool savePage(const QImage& image, const QString& path, const QString& format, int quality);
/** Atomically replace the eligible last page with the cached acquired pixels.
 * Preserve its permission bits; do not compare the file's identity or contents.
 * @pre The caller owns the target path for the current scanning session.
 * @return True if the directory was synchronized; false if replacement succeeded but synchronization failed.
 * @throws std::runtime_error If the target is missing, not a regular file or replacement fails.
 */
bool replacePage(const QImage& image, const QString& path, const QString& format, int quality);
}
