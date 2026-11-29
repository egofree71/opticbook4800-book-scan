#pragma once
#include <sane/sane.h>
#include <atomic>
#include <mutex>
#include <string>
#include <stdexcept>
#include <vector>
#include <array>
#include <cstdint>

namespace book {
enum class Mode { Color, Gray, Binary };
enum class Button { None, Color, Gray, Binary, Delete };
struct Area {
    double left, top, right, bottom; ///< Coordinates in millimeters, in scanner orientation.
};
struct Request {
    Mode mode = Mode::Color;
    int dpi = 300;
    int threshold = 128; ///< Backend intensity threshold, 0–255.
    Area area{};
    bool preview = false;
};
struct Frame {
    int width, height, stride, dpi;
    Mode mode;
    std::vector<unsigned char> pixels; ///< Top-down rows, padded to four-byte alignment; mono MSB first, 1 = black.
};
class ScanError : public std::runtime_error {
public:
    ScanError(const std::string& operation, SANE_Status status);
    SANE_Status status() const noexcept { return status_; }
private:
    SANE_Status status_;
};
/** Owns one SANE session. Call all methods on one worker thread except requestCancel().
 * The object must outlive any concurrent cancellation request.
 */
class Scanner {
public:
    Scanner() = default;
    ~Scanner();
    Scanner(const Scanner&) = delete;
    Scanner& operator=(const Scanner&) = delete;
    void open();
    void close() noexcept;
    Area platen() const;
    Button poll();
    /** Acquire one complete frame. No partial image is returned on failure. */
    Frame acquire(const Request& request);
    /** Thread-safe: cancellation only, never closes the handle. */
    void requestCancel() noexcept;
    /** Reset cancellation before submitting a new acquisition, while idle. */
    void arm() noexcept { cancelled_.store(false); }
private:
    const SANE_Option_Descriptor& descriptor(const char* name, SANE_Int& index) const;
    void setWord(const char* name, SANE_Word value, SANE_Value_Type type);
    void setMode(Mode mode);
    void checkCancel() const;
    bool initialized_ = false;
    SANE_Handle handle_ = nullptr;
    std::mutex handleMutex_; // Protects handle lifetime against cancellation.
    std::atomic<bool> cancelled_{false};
    std::atomic<bool> acquiring_{false};
};
}
