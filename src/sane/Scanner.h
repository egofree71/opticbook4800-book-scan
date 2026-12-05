// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <sane/sane.h>
#include <atomic>
#include <mutex>
#include <string>
#include <stdexcept>
#include <vector>
#include <array>
#include <cstdint>
#include <functional>

namespace book {
/// Acquisition modes: interleaved RGB8, Gray8 and packed monochrome (1 bit).
enum class Mode { Color, Gray, Binary };
enum class Button { None, Color, Gray, Binary, Delete };
/// Minimum width and height of a frontend scan selection, in millimeters (half an inch).
inline constexpr double MinimumScanExtentMm = 12.7;
/// Rectangle in physical platen orientation, independent of image rotation.
struct Area {
    double left, top, right, bottom; ///< Coordinates in millimeters, in scanner orientation.
};
/// Settings reapplied before each acquisition; preview overrides mode, dpi and area.
struct Request {
    Mode mode = Mode::Color;
    int dpi = 300; ///< Integer dots per inch, 100–1200 inclusive for final scans.
    int threshold = 129; ///< Backend intensity threshold, 0–255.
    Area area{}; ///< Within platen bounds; each dimension at least MinimumScanExtentMm (rounding tolerance).
    bool preview = false; ///< Full platen, color, 100 dpi; never a numbered page.
    bool adaptiveThreshold = false; ///< Request backend adaptive B&W; fall back to threshold if absent.
};
/// Owned image buffer, independent of the SANE handle; complete on successful acquisition.
struct Frame {
    int width, height, stride, dpi; ///< Pixel dimensions, aligned bytes per row (multiple of 4), acquisition dpi.
    Mode mode; ///< Determines channel count, bit depth and pixel interpretation.
    std::vector<unsigned char> pixels; ///< Top-down rows; interleaved RGB, Gray8 or MSB-first mono (1 = black).
};
/// SANE failure retaining its status for cancellation and recovery guidance.
class ScanError : public std::runtime_error {
public:
    ScanError(const std::string& operation, SANE_Status status);
    SANE_Status status() const noexcept { return status_; }
private:
    SANE_Status status_;
};
/** OpticBook backend or device unavailable; opening may be retried. */
class ScannerNotFound : public std::runtime_error {
public:
    ScannerNotFound() : std::runtime_error("OpticBook 4800 not detected") {}
};
/** Owns one SANE session. Call all methods on one worker thread except requestCancel() and arm().
 * The object must outlive any concurrent cancellation request.
 */
class Scanner {
public:
    Scanner() = default;
    ~Scanner();
    Scanner(const Scanner&) = delete;
    Scanner& operator=(const Scanner&) = delete;
    /**
     * @brief Replace any existing session with the dedicated OpticBook backend.
     *
     * Requires a compatible SANE major version and read-only scan-busy option.
     * On failure, releases any resources acquired during opening.
     * @throws std::exception If initialization, opening or compatibility checks fail.
     */
    void open();
    /// Release the handle and SANE session; safe to call repeatedly on the owner thread.
    void close() noexcept;
    /**
     * @brief Return full platen bounds in millimeters from the geometry descriptors.
     * @pre An open session.
     * @throws std::exception If required descriptors are missing or incompatible.
     */
    Area platen() const;
    /// Detect the optional Boolean B&W control even when inactive in color mode.
    /// An incompatible descriptor is an error; absence allows manual fallback.
    bool supportsAdaptiveThreshold() const;
    bool supportsStandby() const;
    /// Optional read-only completed-worker outcome; false for legacy backends.
    bool lastCycleFailed() const;
    /// Whether the most recent acquire() obtained GOOD from sane_start().
    bool lastRequestStarted() const noexcept { return lastRequestStarted_; }
    /// USB attachment identity; zero means absent. Older backend: 1 if present.
    unsigned connection() const;
    void setStandby(bool armed);
    bool isOpen() const { return handle_ != nullptr; }
    /**
     * @brief Read the four panel options and return at most one event.
     * Priority is Color, Gray, Binary, Delete; other true options read in
     * the same poll are consumed, not queued. DEVICE_BUSY returns None.
     * @pre An open, idle session.
     * @throws std::exception On incompatible options or other SANE errors.
     */
    Button poll();
    /**
     * @brief Read the backend software activity indicator, without USB access.
     * @return True while the backend reports scan activity. False does not
     * establish physical HOME, scanner power or recovery from a hardware fault.
     * @pre An open session; no concurrent acquisition call on this object.
     * @throws std::exception If the required option cannot be read or validated.
     */
    bool busy() const;
    using RowsReceived = std::function<void(Frame&, int)>;
    /**
     * @brief Acquire one complete frame, without returning partial image data.
     * @param request Physical geometry and acquisition settings.
     * @param rows Optional synchronous observer of completed rows (exclusive end).
     * Only rows below the supplied count are valid. The observer may modify the
     * newly completed row in place, but must not modify the frame layout or
     * retain frame references.
     * Called on the acquisition thread, never on the GUI thread.
     * @pre Open session; arm() called before submitting the request.
     * @return A top-down, four-byte-aligned frame in the requested mode
     * (color at 100 dpi for preview).
     * @throws ScanError On SANE failure or cancellation.
     * @throws std::exception On invalid settings, unsupported frame or allocation failure.
     * @warning A cancelled or failed acquisition may leave the backend busy
     * until its worker releases the scanner; query busy() before resuming polling.
     */
    Frame acquire(const Request& request, const RowsReceived& rows = {});
    /// Thread-safe: mark the request cancelled and cancel active SANE acquisition; never close the handle.
    void requestCancel() noexcept;
    /// Thread-safe reset, called once before queuing a new acquisition, never during an existing request.
    void arm() noexcept { cancelled_.store(false); }
private:
    const SANE_Option_Descriptor* findDescriptor(const char* name, SANE_Int& index) const;
    const SANE_Option_Descriptor& descriptor(const char* name, SANE_Int& index) const;
    void setWord(const char* name, SANE_Word value, SANE_Value_Type type);
    void setMode(Mode mode);
    void checkCancel() const;
    bool initialized_ = false;
    bool lastRequestStarted_ = false; ///< Only accessed on the serialized owner thread.
    SANE_Handle handle_ = nullptr;
    std::mutex handleMutex_; // Protects handle lifetime against cancellation.
    std::atomic<bool> cancelled_{false};
    std::atomic<bool> acquiring_{false}; ///< SANE acquisition call interval, not backend activity.
};
}
