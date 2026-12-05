// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "Scanner.h"
#include <QImage>
#include <QString>
#include <stdexcept>

namespace book {
/// Right/Left are 90-degree turns; Even/Odd select 180 degrees by output number.
enum class Rotation { None, Right, Left, Even, Odd };
/// Clockwise orientation in degrees; number zero disables alternating rotation.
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
 * @param number Zero for a literal name, otherwise a positive page number
 * padded to at least four digits.
 * @param format Lowercase png, jpg or tif extension.
 * @throws std::invalid_argument On invalid output settings.
 */
QString pagePath(const QString& folder, const QString& prefix, int number, const QString& format);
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
    bool numbering = true; ///< Append the lowest available four-digit number.
    bool overwrite = false; ///< Explicit approval for an existing literal destination.
};
/// Resolved name and number; neither is reserved on the filesystem.
struct PageDestination {
    QString path;
    int number; ///< Positive page number for alternating rotation; zero for a literal name.
};
/**
 * @brief Resolve the next filename and check destination access before scanning.
 * @throws std::runtime_error If the directory is missing or inaccessible,
 * numbers are exhausted or the chosen path is invalid or occupied without approval.
 * @throws std::invalid_argument For invalid naming settings.
 * Access and availability may change; savePage() must not replace an entry
 * created concurrently at the prepared path.
 */
PageDestination preparePage(const OutputSettings& output);
/// Capture 0666 masked by the process umask; call once before starting threads.
void initializePagePermissions();
/** Delete the eligible last page by path, without comparing file identity.
 * @pre The caller owns the target path for the current scanning session.
 * @warning External deletions between scans are supported; a replaced regular
 * file at this path is deliberately deleted. No protection from concurrent path changes.
 * A missing target is already removed.
 * @throws std::runtime_error If the target is not a regular file or cannot be removed.
 */
void removePage(const QString& path);
/** Encode and publish atomically without replacing an existing file.
 * @param image Complete image to encode.
 * @param path Final path, which must not already exist.
 * @param format Encoder name (png, jpg or tif).
 * @param quality JPEG quality, 1–100; ignored for PNG and TIFF.
 * @param tiffCompression 0 for uncompressed TIFF, 1 for LZW.
 * @return True if the directory was synchronized; false if publication succeeded but synchronization failed.
 * @throws std::runtime_error On publication failure.
 */
bool savePage(const QImage& image, const QString& path, const QString& format, int quality, int tiffCompression = 1);
/// The approved replacement target was observed missing; no replacement committed.
class MissingPage : public std::runtime_error {
public:
    MissingPage() : std::runtime_error("Destination file no longer exists") {}
};
/** Atomically replace an explicitly approved destination or the eligible last page.
 * Preserve ordinary permission bits (0777); do not compare the file's identity or contents.
 * @param image Cached acquired pixels, already rotated as requested.
 * @param path Approved destination or eligible last-page path.
 * @param format Original encoder name (png, jpg or tif).
 * @param quality Original JPEG quality, 1–100; ignored for PNG and TIFF.
 * @param tiffCompression Original TIFF compression (0 or 1).
 * @warning This deliberately replaces external edits at the recorded path.
 * The regular-file checks are not atomic with replacement.
 * @pre The caller owns the target path or has explicit overwrite approval.
 * @return True if the directory was synchronized; false if replacement succeeded but synchronization failed.
 * @throws MissingPage If the target is observed missing.
 * @throws std::runtime_error If the target is not a regular file or replacement fails.
 */
bool replacePage(const QImage& image, const QString& path, const QString& format, int quality, int tiffCompression = 1);
}
