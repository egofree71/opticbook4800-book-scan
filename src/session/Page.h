#pragma once
#include "Scanner.h"
#include <QImage>
#include <QString>

namespace book {
/// Right/Left are 90-degree turns; Even/Odd select 180 degrees by output number.
enum class Rotation { None, Right, Left, Even, Odd };
/// Clockwise orientation in degrees for a prepared positive page number.
int rotationDegrees(Rotation rotation, int number);
/**
 * @brief Transfer an acquired frame into a QImage without copying pixel data.
 * @param frame Owned, validated frame; pass by move to avoid copying its buffer.
 * @return Image retaining the frame storage and acquisition resolution.
 * @throws std::runtime_error If a null image is produced.
 */
QImage toImage(Frame frame);
/**
 * @brief Rotate an image by 180 degrees, retaining its format and metadata.
 * @pre Non-null RGB888, Grayscale8 or MSB-first Mono image.
 * @throws std::runtime_error If pixels cannot be accessed.
 */
void rotate180(QImage& image);
/**
 * @brief Apply the selected orientation, retaining acquisition resolution.
 * @param image Acquired image; same supported formats as rotate180().
 * @param rotation Orientation policy.
 * @param number Positive output number, used only for Even/Odd.
 * @throws std::runtime_error If rotation fails.
 */
void rotatePage(QImage& image, Rotation rotation, int number);
/// Apply a resolved clockwise orientation (0, -90, 90 or 180 degrees).
void rotateImage(QImage& image, int degrees);
/**
 * @brief Construct an absolute output path without accessing the file contents.
 * @param folder Nonempty destination directory path.
 * @param prefix Filename prefix, without slash, backslash or NUL.
 * @param digits Minimum number width, 1–9 (does not truncate larger numbers).
 * @param number Page number, 1–999999998 inclusive.
 * @param format Lowercase png, jpg or tif extension.
 * @throws std::invalid_argument On invalid output settings.
 */
QString pagePath(const QString& folder, const QString& prefix, int digits, int number, const QString& format);
/** Return the smallest unoccupied positive number for an exact prefix and format.
 * @param format Lowercase png, jpg or tif; jpg/jpeg and tif/tiff are equivalent.
 * Matches directory entries regardless of extension case or number width.
 * @throws std::invalid_argument For an unsupported format.
 * Matches only decimal suffixes after the exact prefix; ignores temporary files.
 * Returns 1 if no positive number is occupied (also for a missing folder), or 999999998
 * as the reserved exhaustion sentinel. This does not reserve a filename.
 */
int discoverNextNumber(const QString& folder, const QString& prefix, const QString& format);
/// Output settings captured by value for one acquisition.
struct OutputSettings {
    QString folder, prefix, format; ///< Destination, filename prefix and lowercase encoder name.
    int digits = 4; ///< Minimum decimal width, 1–9 inclusive.
};
/// Resolved name and number; neither is reserved on the filesystem.
struct PageDestination {
    QString path;
    int number; ///< Positive page number used to determine automatic rotation.
};
/**
 * @brief Resolve the next filename before scanning, without creating a file.
 * @throws std::runtime_error If the directory is missing, numbers are exhausted
 * or the chosen path exists.
 * @throws std::invalid_argument For invalid naming settings.
 * A concurrent writer can still claim this path; savePage() must not replace it.
 */
PageDestination preparePage(const OutputSettings& output);
/// Capture 0666 masked by the process umask; call once before starting threads.
void initializePagePermissions();
/** Delete the eligible last page by path, without comparing file identity.
 * @pre The caller owns the target path for the current scanning session.
 * @warning External deletions between scans are supported; a replaced regular
 * file at this path is deliberately deleted. No protection from concurrent path changes.
 * @throws std::runtime_error If the target is missing, not a regular file or cannot be removed.
 */
void removePage(const QString& path);
/** Encode and publish atomically without replacing an existing file.
 * @param image Complete image to encode.
 * @param path Final path, which must not already exist.
 * @param format Encoder name (png, jpg or tif).
 * @param quality JPEG quality, 1–100; ignored for PNG and TIFF.
 * @return True if the directory was synchronized; false if publication succeeded but synchronization failed.
 * @throws std::runtime_error On publication failure.
 */
bool savePage(const QImage& image, const QString& path, const QString& format, int quality);
/** Atomically replace the eligible last page with the cached acquired pixels.
 * Preserve ordinary permission bits (0777); do not compare the file's identity or contents.
 * @param image Cached acquired pixels, already rotated as requested.
 * @param path Eligible last-page path.
 * @param format Original encoder name (png, jpg or tif).
 * @param quality Original JPEG quality, 1–100; ignored for PNG and TIFF.
 * @warning This deliberately replaces external edits at the recorded path.
 * The regular-file checks are not atomic with replacement.
 * @pre The caller owns the target path for the current scanning session.
 * @return True if the directory was synchronized; false if replacement succeeded but synchronization failed.
 * @throws std::runtime_error If the target is missing, not a regular file or replacement fails.
 */
bool replacePage(const QImage& image, const QString& path, const QString& format, int quality);
}
