// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief SANE session, targeted option access and validated single-frame acquisition.
 */
#include "Scanner.h"
#include <sane/saneopts.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace book {
namespace {
void check(SANE_Status status, const char* operation) {
    if (status != SANE_STATUS_GOOD) throw ScanError(operation, status);
}
const char* modeName(Mode mode) {
    switch (mode) {
    case Mode::Color: return SANE_VALUE_SCAN_MODE_COLOR;
    case Mode::Gray: return SANE_VALUE_SCAN_MODE_GRAY;
    case Mode::Binary: return SANE_VALUE_SCAN_MODE_LINEART;
    }
    throw std::invalid_argument("Invalid scan mode");
}
}
ScanError::ScanError(const std::string& operation, SANE_Status status)
    : std::runtime_error(operation + ": " + sane_strstatus(status)), status_(status) {}
bool Scanner::busy() const {
    SANE_Int index;
    const auto& d = descriptor("scan-busy", index);
    if (d.type != SANE_TYPE_BOOL || d.size != sizeof(SANE_Word) ||
        !SANE_OPTION_IS_ACTIVE(d.cap) || SANE_OPTION_IS_SETTABLE(d.cap))
        throw std::runtime_error("Invalid scan-busy option; update the OpticBook 4800 driver");
    SANE_Word value = SANE_FALSE;
    check(sane_control_option(handle_, index, SANE_ACTION_GET_VALUE, &value, nullptr), "Read scanner activity");
    return value != SANE_FALSE;
}
bool Scanner::lastCycleFailed() const {
    SANE_Int index;
    const auto* d = findDescriptor("last-cycle-failed", index);
    if (!d) return false;
    if (d->type != SANE_TYPE_BOOL || d->size != sizeof(SANE_Word) ||
        !SANE_OPTION_IS_ACTIVE(d->cap) || SANE_OPTION_IS_SETTABLE(d->cap) ||
        !(d->cap & SANE_CAP_SOFT_DETECT))
        throw std::runtime_error("Unexpected last-cycle-failed option");
    SANE_Word value = SANE_FALSE;
    check(sane_control_option(handle_, index, SANE_ACTION_GET_VALUE, &value, nullptr), "Read scanner cycle result");
    return value != SANE_FALSE;
}
Scanner::~Scanner() { close(); }
void Scanner::open() {
    close();
    SANE_Int version = 0;
    check(sane_init(&version, nullptr), "Initialize SANE");
    initialized_ = true;
    try {
        if (SANE_VERSION_MAJOR(version) != SANE_CURRENT_MAJOR)
            throw std::runtime_error("Unsupported SANE API version");
        std::lock_guard<std::mutex> lock(handleMutex_);
        // A dedicated frontend needs only this backend; global SANE discovery
        // would initialize unrelated backends on every offline retry.
        const auto status = sane_open("opticbook4800", &handle_);
        if (status == SANE_STATUS_INVAL) throw ScannerNotFound();
        check(status, "Open OpticBook 4800");
        busy(); // Require the matching driver before allowing acquisitions.
    } catch (...) { close(); throw; }
}
void Scanner::close() noexcept {
    std::lock_guard<std::mutex> lock(handleMutex_);
    lastRequestStarted_ = false;
    if (handle_) { sane_close(handle_); handle_ = nullptr; }
    if (initialized_) { sane_exit(); initialized_ = false; }
}
const SANE_Option_Descriptor* Scanner::findDescriptor(const char* name, SANE_Int& index) const {
    if (!handle_) throw std::runtime_error("Scanner is not open");
    // Option zero is the option count, not an application setting. Resolve by name
    // rather than depending on the backend's descriptor indices.
    for (index = 1;; ++index) {
        const auto* d = sane_get_option_descriptor(handle_, index);
        if (!d) break;
        if (d->name && std::strcmp(d->name, name) == 0) return d;
    }
    return nullptr;
}
const SANE_Option_Descriptor& Scanner::descriptor(const char* name, SANE_Int& index) const {
    if (const auto* d = findDescriptor(name, index)) return *d;
    throw std::runtime_error(std::string("Missing SANE option: ") + name + "; update the OpticBook 4800 driver");
}
bool Scanner::supportsAdaptiveThreshold() const {
    SANE_Int index;
    const auto* d = findDescriptor("adaptive-threshold", index);
    if (!d) return false;
    if (d->type != SANE_TYPE_BOOL || d->size != sizeof(SANE_Word) ||
        !SANE_OPTION_IS_SETTABLE(d->cap) || !(d->cap & SANE_CAP_SOFT_DETECT))
        throw std::runtime_error("Unexpected adaptive-threshold option");
    return true;
}
bool Scanner::supportsStandby() const {
    for (const char* name : {"standby-arm", "standby-disarm"}) {
        SANE_Int index;
        const auto* d = findDescriptor(name, index);
        if (!d) return false;
        if (d->type != SANE_TYPE_BUTTON || d->size != 0 ||
            !SANE_OPTION_IS_ACTIVE(d->cap) || !SANE_OPTION_IS_SETTABLE(d->cap) ||
            !(d->cap & SANE_CAP_SOFT_DETECT))
            throw std::runtime_error("Unexpected standby button option");
    }
    return true;
}
unsigned Scanner::connection() const {
    SANE_Int index;
    const auto* d = findDescriptor("scanner-connection", index);
    // Legacy backend: preserve its prior open-handle behavior, without
    // rediscovering every configured SANE backend on each panel poll.
    if (!d) return 1u;
    if (d->type != SANE_TYPE_INT || d->size != sizeof(SANE_Word) ||
        !SANE_OPTION_IS_ACTIVE(d->cap) || SANE_OPTION_IS_SETTABLE(d->cap))
        throw std::runtime_error("Unexpected scanner-connection option");
    SANE_Word value = 0;
    check(sane_control_option(handle_, index, SANE_ACTION_GET_VALUE, &value, nullptr), "Detect scanner");
    if (value < 0) throw std::runtime_error("Invalid USB attachment identity");
    return static_cast<unsigned>(value);
}
void Scanner::setStandby(bool armed) {
    SANE_Int index;
    const auto& d = descriptor(armed ? "standby-arm" : "standby-disarm", index);
    if (d.type != SANE_TYPE_BUTTON || d.size != 0 ||
        !SANE_OPTION_IS_ACTIVE(d.cap) || !SANE_OPTION_IS_SETTABLE(d.cap) ||
        !(d.cap & SANE_CAP_SOFT_DETECT))
        throw std::runtime_error("Unexpected standby button option");
    // This is a separate idle operation, not a cancelled acquisition.
    check(sane_control_option(handle_, index, SANE_ACTION_SET_VALUE, nullptr, nullptr),
          armed ? "Arm standby timer" : "Disarm standby timer");
}
Area Scanner::platen() const {
    auto range = [this](const char* name) {
        SANE_Int index;
        const auto& d = descriptor(name, index);
        if (d.type != SANE_TYPE_FIXED || d.unit != SANE_UNIT_MM || d.constraint_type != SANE_CONSTRAINT_RANGE || !d.constraint.range)
            throw std::runtime_error("Unexpected scanner geometry descriptor");
        return *d.constraint.range;
    };
    const auto x = range("tl-x"), y = range("tl-y");
    return {SANE_UNFIX(x.min), SANE_UNFIX(y.min), SANE_UNFIX(x.max), SANE_UNFIX(y.max)};
}
void Scanner::setWord(const char* name, SANE_Word value, SANE_Value_Type type) {
    checkCancel();
    SANE_Int index, info = 0;
    const auto& d = descriptor(name, index);
    if (d.type != type || d.size != sizeof(value) || !SANE_OPTION_IS_ACTIVE(d.cap) || !SANE_OPTION_IS_SETTABLE(d.cap))
        throw std::runtime_error(std::string("Unexpected writable option: ") + name);
    const auto requested = value;
    check(sane_control_option(handle_, index, SANE_ACTION_SET_VALUE, &value, &info), name);
    // Descriptors are rediscovered on every access, including after RELOAD_OPTIONS.
    if (value != requested || (info & SANE_INFO_INEXACT))
        throw std::runtime_error(std::string("Backend adjusted option: ") + name);
}
void Scanner::setMode(Mode mode) {
    SANE_Int index, info = 0;
    const auto& d = descriptor("mode", index);
    if (d.type != SANE_TYPE_STRING || d.size <= 0 || !SANE_OPTION_IS_ACTIVE(d.cap) ||
        !SANE_OPTION_IS_SETTABLE(d.cap) || d.constraint_type != SANE_CONSTRAINT_STRING_LIST ||
        !d.constraint.string_list)
        throw std::runtime_error("Unexpected mode option");
    const auto offers = [&](const char* name) {
        for (auto entry = d.constraint.string_list; *entry; ++entry)
            if (std::strcmp(*entry, name) == 0) return true;
        return false;
    };
    const char* text = modeName(mode);
    // Older OpticBook 4800 backends advertise this nonstandard name. Select
    // from the descriptor, not by retrying a failed SET or changing the UI.
    if (mode == Mode::Binary && !offers(text)) text = "Black & White";
    if (!offers(text) || std::strlen(text) >= static_cast<size_t>(d.size))
        throw std::runtime_error("Requested scan mode is not available");
    std::vector<char> value(static_cast<size_t>(d.size), 0);
    std::strcpy(value.data(), text);
    check(sane_control_option(handle_, index, SANE_ACTION_SET_VALUE, value.data(), &info), "Set mode");
    if ((info & SANE_INFO_INEXACT) || std::strncmp(value.data(), text, value.size()) != 0)
        throw std::runtime_error("Backend adjusted mode");
}
Button Scanner::poll() {
    const std::array<const char*,4> names{"button-color", "button-gray", "button-bw", "button-delete"};
    const std::array<Button,4> buttons{Button::Color, Button::Gray, Button::Binary, Button::Delete};
    // Read all four event options even after the first event: do not leave a
    // second simultaneous press pending for an unintended later operation.
    Button event = Button::None;
    for (size_t i=0; i<names.size(); ++i) {
        SANE_Int index;
        const auto& d = descriptor(names[i], index);
        if (d.type != SANE_TYPE_BOOL || d.size != sizeof(SANE_Word) || !SANE_OPTION_IS_ACTIVE(d.cap))
            throw std::runtime_error("Unexpected button descriptor");
        SANE_Word value = SANE_FALSE;
        const auto status = sane_control_option(handle_, index, SANE_ACTION_GET_VALUE, &value, nullptr);
        if (status == SANE_STATUS_DEVICE_BUSY) return Button::None;
        check(status, names[i]);
        if (value == SANE_TRUE && event == Button::None) event = buttons[i];
    }
    return event;
}
void Scanner::requestCancel() noexcept {
    cancelled_.store(true);
    std::lock_guard<std::mutex> lock(handleMutex_);
    if (handle_ && acquiring_.load()) sane_cancel(handle_);
}
void Scanner::checkCancel() const {
    if (cancelled_.load()) throw ScanError("Scan cancelled", SANE_STATUS_CANCELLED);
}
Frame Scanner::acquire(const Request& request, const RowsReceived& rows) {
    lastRequestStarted_ = false;
    checkCancel();
    const Area bounds = platen();
    const Area area = request.preview ? bounds : request.area;
    // Allow floating-point roundoff at the frontend minimum, not an out-of-bounds crop.
    if (!(area.left >= bounds.left && area.top >= bounds.top && area.right <= bounds.right && area.bottom <= bounds.bottom && area.right-area.left >= MinimumScanExtentMm - 1e-9 &&
          area.bottom-area.top >= MinimumScanExtentMm - 1e-9))
        throw std::invalid_argument("Invalid scan rectangle");
    const Mode mode = request.preview ? Mode::Color : request.mode;
    const int dpi = request.preview ? 100 : request.dpi;
    if (dpi < 100 || dpi > 1200 || request.threshold < 0 || request.threshold > 255)
        throw std::invalid_argument("Invalid scan settings");
    setMode(mode);
    setWord("resolution", dpi, SANE_TYPE_INT);
    if (mode == Mode::Binary) {
        const bool supported = supportsAdaptiveThreshold();
        const bool adaptive = supported && request.adaptiveThreshold;
        // Set the mode first, then the adaptive option: it changes whether
        // the manual threshold descriptor is active. Never write an inactive option.
        if (supported) setWord("adaptive-threshold", adaptive ? SANE_TRUE : SANE_FALSE, SANE_TYPE_BOOL);
        if (!adaptive) setWord("threshold", request.threshold, SANE_TYPE_INT);
    }
    setWord("preview", request.preview ? SANE_TRUE : SANE_FALSE, SANE_TYPE_BOOL);
    // Move the top-left corner out of the way before changing the bottom-right
    // corner, so a new crop cannot transiently invert the previous rectangle.
    setWord("tl-x", SANE_FIX(bounds.left), SANE_TYPE_FIXED);
    setWord("tl-y", SANE_FIX(bounds.top), SANE_TYPE_FIXED);
    setWord("br-x", SANE_FIX(area.right), SANE_TYPE_FIXED);
    setWord("br-y", SANE_FIX(area.bottom), SANE_TYPE_FIXED);
    setWord("tl-x", SANE_FIX(area.left), SANE_TYPE_FIXED);
    setWord("tl-y", SANE_FIX(area.top), SANE_TYPE_FIXED);
    checkCancel();
    // SANE 1.06 §4.4 requires cancel even after EOF. This guard also covers failures.
    struct EndScan { Scanner& scanner; ~EndScan() {
        std::lock_guard<std::mutex> lock(scanner.handleMutex_);
        sane_cancel(scanner.handle_); scanner.acquiring_.store(false);
    } } end{*this};
    SANE_Parameters expected{};
    check(sane_get_parameters(handle_, &expected), "Read requested scan parameters");
    // Publish the active flag before rechecking cancellation. With seq_cst
    // atomics either this check sees a concurrent request or requestCancel()
    // sees the active flag and calls sane_cancel(). The GUI repeats cancellation
    // across sane_start because the backend can reset its cancellation channel.
    acquiring_.store(true);
    checkCancel();
    check(sane_start(handle_), "Start scan");
    lastRequestStarted_ = true;
    checkCancel();
    SANE_Parameters p{};
    check(sane_get_parameters(handle_, &p), "Read scan parameters");
    // Reject an unexpected geometry rather than silently saving a different crop.
    if (p.pixels_per_line != expected.pixels_per_line || p.lines != expected.lines)
        throw std::runtime_error("Backend frame dimensions differ from requested parameters");
    const int channels = mode == Mode::Color ? 3 : 1;
    const int depth = mode == Mode::Binary ? 1 : 8;
    if (p.format != (channels == 3 ? SANE_FRAME_RGB : SANE_FRAME_GRAY) || p.depth != depth || !p.last_frame || p.pixels_per_line <= 0 || p.lines <= 0 || p.pixels_per_line > 20000 || p.lines > 20000)
        throw std::runtime_error("Unsupported frame parameters");
    const int payload = depth == 1 ? (p.pixels_per_line+7)/8 : p.pixels_per_line*channels;
    if (p.bytes_per_line < payload || p.bytes_per_line > payload+4096)
        throw std::runtime_error("Invalid frame stride");
    // QImage's external buffer uses four-byte-aligned rows. Bound the allocation
    // to 600 MiB independently of the backend's reported dimensions and padding.
    const int stride = (payload+3)&~3;
    const size_t total = static_cast<size_t>(stride)*p.lines;
    if (total > 600ULL*1024*1024) throw std::runtime_error("Image exceeds supported allocation limit");
    Frame result{p.pixels_per_line,p.lines,stride,dpi,mode,std::vector<unsigned char>(total)};
    // Read each row directly into the final aligned buffer, discarding backend padding.
    std::array<unsigned char,4096> padding{};
    auto readExact = [&](unsigned char* target, int count) {
        while (count > 0) {
            checkCancel();
            SANE_Int got = 0;
            check(sane_read(handle_, target, count, &got), "Read image");
            if (got <= 0 || got > count) throw std::runtime_error("Invalid image read length");
            target += got; count -= got;
        }
    };
    for (int y=0; y<p.lines; ++y) {
        readExact(result.pixels.data()+static_cast<size_t>(y)*stride, payload);
        readExact(padding.data(), p.bytes_per_line-payload);
        if (rows) rows(result, y+1);
    }
    // A complete byte count is not sufficient: require the explicit SANE EOF
    // so trailing bytes or a final backend error cannot be mistaken for success.
    unsigned char extra = 0;
    SANE_Int got = 0;
    const auto status = sane_read(handle_, &extra, 1, &got);
    if (status != SANE_STATUS_EOF || got != 0) {
        if (status != SANE_STATUS_GOOD) check(status, "Finish image");
        throw std::runtime_error("Unexpected data after complete image");
    }
    checkCancel();
    return result;
}
}
