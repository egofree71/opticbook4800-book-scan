// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Exercises Scanner's defensive acquisition contract with bounded,
 * synthetic SANE responses. All session and acquisition calls are intercepted;
 * neither an installed backend nor a physical scanner is accessed.
 */
#include "Scanner.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <unistd.h>

using namespace book;

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

struct ReadFault {
    size_t afterBytes; ///< Trigger after this many bytes have been delivered.
    SANE_Status status;
    int length; ///< Reported length only; faulty responses never write pixels.
};

struct Plan {
    SANE_Parameters before{}, after{};
    SANE_Status beforeStatus = SANE_STATUS_GOOD, startStatus = SANE_STATUS_GOOD,
                afterStatus = SANE_STATUS_GOOD, resolutionStatus = SANE_STATUS_GOOD;
    bool adjustResolution = false;
    std::optional<ReadFault> fault;
    std::vector<unsigned char> wire; ///< Small synthetic payload including backend row padding.
};

Plan validPlan(Mode mode = Mode::Color) {
    Plan plan;
    // Intentionally unaligned payloads; the packed mono row spans two bytes.
    const int width = mode == Mode::Binary ? 9 : 5;
    const int payload = mode == Mode::Color ? 15 : mode == Mode::Gray ? 5 : 2;
    plan.before = plan.after = {mode == Mode::Color ? SANE_FRAME_RGB : SANE_FRAME_GRAY,
                               SANE_TRUE, payload + 2, width, 3, mode == Mode::Binary ? 1 : 8};
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < payload; ++x)
            plan.wire.push_back(static_cast<unsigned char>(1 + y * 32 + x));
        plan.wire.insert(plan.wire.end(), 2, 0xff);
    }
    return plan;
}

struct Fixture {
    Plan plan;
    bool initialized = false, opened = false, active = false;
    int initCalls = 0, openCalls = 0, closeCalls = 0, exitCalls = 0;
    int parameterCalls = 0, startCalls = 0, readCalls = 0, eofCalls = 0, cancelCalls = 0;
    size_t bytesRead = 0;
    bool cycleOption = false, cycleFailed = false;
    const char* binaryName = "Lineart";
    bool bothBinaryNames = false;
    std::string selectedMode;
    int modeWrites = 0;

    void resetAcquisition(Plan next) {
        require(!active, "Previous acquisition still active");
        plan = std::move(next);
        parameterCalls = startCalls = readCalls = eofCalls = cancelCalls = 0;
        bytesRead = 0;
        modeWrites = 0;
        selectedMode.clear();
    }
} fixture;

const SANE_Range geometry{SANE_FIX(0), SANE_FIX(100), 0};
SANE_Option_Descriptor option(const char* name, SANE_Value_Type type, int size, int cap,
                              const SANE_Range* range = nullptr) {
    SANE_Option_Descriptor result{};
    result.name = name;
    result.type = type;
    result.size = size;
    result.cap = cap;
    if (range) {
        result.unit = SANE_UNIT_MM;
        result.constraint_type = SANE_CONSTRAINT_RANGE;
        result.constraint.range = range;
    }
    return result;
}
constexpr int writable = SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT;
const std::array<SANE_Option_Descriptor, 10> descriptors{
    option("scan-busy", SANE_TYPE_BOOL, sizeof(SANE_Word), SANE_CAP_SOFT_DETECT),
    option("mode", SANE_TYPE_STRING, 32, writable),
    option("resolution", SANE_TYPE_INT, sizeof(SANE_Word), writable),
    option("preview", SANE_TYPE_BOOL, sizeof(SANE_Word), writable),
    option("tl-x", SANE_TYPE_FIXED, sizeof(SANE_Word), writable, &geometry),
    option("tl-y", SANE_TYPE_FIXED, sizeof(SANE_Word), writable, &geometry),
    option("br-x", SANE_TYPE_FIXED, sizeof(SANE_Word), writable, &geometry),
    option("br-y", SANE_TYPE_FIXED, sizeof(SANE_Word), writable, &geometry),
    option("threshold", SANE_TYPE_INT, sizeof(SANE_Word), writable),
    option("last-cycle-failed", SANE_TYPE_BOOL, sizeof(SANE_Word), SANE_CAP_SOFT_DETECT)
};

bool validHandle(SANE_Handle handle) { return fixture.opened && handle == &fixture; }

Request request(Mode mode = Mode::Color) {
    Request result;
    result.mode = mode;
    result.dpi = 100;
    result.area = {0, 0, 20, 20};
    return result;
}

void verifyRow(const Frame& frame, const Plan& plan, int row) {
    const int payload = plan.after.bytes_per_line - 2;
    const int expectedStride = frame.mode == Mode::Color ? 16 : frame.mode == Mode::Gray ? 8 : 4;
    require(frame.stride == expectedStride, "Frontend row alignment");
    const size_t imageOffset = static_cast<size_t>(row) * frame.stride;
    const size_t wireOffset = static_cast<size_t>(row) * plan.after.bytes_per_line;
    for (int x = 0; x < payload; ++x)
        require(frame.pixels.at(imageOffset + x) == plan.wire.at(wireOffset + x), "Incorrect row payload");
    for (int x = payload; x < frame.stride; ++x)
        require(frame.pixels.at(imageOffset + x) == 0, "Backend padding leaked into aligned frame");
}

void validAcquisition(Scanner& scanner, Mode mode = Mode::Color) {
    const auto plan = validPlan(mode);
    fixture.resetAcquisition(plan);
    scanner.arm();
    int rows = 0;
    const auto frame = scanner.acquire(request(mode), [&](Frame& partial, int completed) {
        require(completed == ++rows, "Row observer is not monotonic");
        verifyRow(partial, plan, completed - 1);
    });
    require(frame.width == plan.after.pixels_per_line && frame.height == 3 &&
            frame.dpi == 100 && frame.mode == mode && rows == 3 &&
            frame.pixels.size() == static_cast<size_t>(frame.stride) * frame.height,
            "Unexpected completed frame");
    for (int row = 0; row < frame.height; ++row) verifyRow(frame, plan, row);
    require(fixture.parameterCalls == 2 && fixture.startCalls == 1 &&
            fixture.bytesRead == plan.wire.size() && fixture.eofCalls == 1 && fixture.cancelCalls == 1 &&
            !scanner.busy(), "Successful acquisition did not reach EOF and cancel");
    require(scanner.lastRequestStarted(), "Successful start not recorded");
}

void failedAcquisition(const char* name, Plan plan, const char* diagnostic,
                       std::optional<SANE_Status> status = std::nullopt,
                       int starts = 1, int rowsExpected = 0, int cancels = 1) {
    fixture = {};
    try {
        Scanner scanner;
        scanner.open();
        fixture.resetAcquisition(std::move(plan));
        scanner.arm();
        int rows = 0;
        std::optional<Frame> result;
        bool rejected = false;
        try {
            result = scanner.acquire(request(), [&](Frame&, int completed) {
                require(completed == ++rows, "Unexpected row observer sequence");
            });
        } catch (const ScanError& error) {
            require(status && error.status() == *status, "Unexpected SANE status");
            require(std::string(error.what()).find(diagnostic) != std::string::npos, "Unexpected SANE diagnostic");
            rejected = true;
        } catch (const std::exception& error) {
            require(!status && std::string(error.what()).find(diagnostic) != std::string::npos,
                    "Unexpected validation diagnostic");
            rejected = true;
        }
        require(rejected && !result, "Invalid acquisition returned a frame");
        require(fixture.startCalls == starts && fixture.cancelCalls == cancels &&
                rows == rowsExpected && !scanner.busy(), "Incorrect cleanup or completed rows");
        require(scanner.lastRequestStarted() == (starts != 0 && fixture.plan.startStatus == SANE_STATUS_GOOD),
                "Incorrect request start outcome");
        if (!fixture.plan.fault) require(fixture.readCalls == 0, "Read began before parameter validation");
        require(scanner.isOpen() && fixture.closeCalls == 0 && fixture.exitCalls == 0,
                "Acquisition closed the reusable session");
        // Cancellation after a failure must not reach SANE: the active flag
        // has been cleared. The next arm/acquire must work on the same handle.
        scanner.requestCancel();
        require(fixture.cancelCalls == cancels, "Failed acquisition left the active flag set");
        validAcquisition(scanner);
        scanner.close();
        scanner.close();
        require(!scanner.isOpen() && fixture.initCalls == 1 && fixture.openCalls == 1 &&
                fixture.closeCalls == 1 && fixture.exitCalls == 1 && !fixture.initialized,
                "Session not released exactly once");
    } catch (const std::exception& error) {
        throw std::runtime_error(std::string(name) + ": " + error.what());
    }
    std::cout << name << " passed\n";
}

template<class Mutation>
void parameters(const char* name, const char* diagnostic, Mutation mutate, bool both = false) {
    auto plan = validPlan();
    mutate(plan.after);
    if (both) plan.before = plan.after;
    failedAcquisition(name, std::move(plan), diagnostic);
}

void readFailure(const char* name, size_t afterBytes, SANE_Status returned, int length,
                 const char* diagnostic, std::optional<SANE_Status> status = std::nullopt,
                 int rows = 0) {
    auto plan = validPlan();
    plan.fault = ReadFault{afterBytes, returned, length};
    failedAcquisition(name, std::move(plan), diagnostic, status, 1, rows);
}
}

extern "C" {
SANE_Status __wrap_sane_init(SANE_Int* version, SANE_Auth_Callback) {
    if (fixture.initialized) return SANE_STATUS_INVAL;
    fixture.initialized = true;
    ++fixture.initCalls;
    *version = SANE_VERSION_CODE(SANE_CURRENT_MAJOR, 0, 0);
    return SANE_STATUS_GOOD;
}
void __wrap_sane_exit() {
    ++fixture.exitCalls;
    fixture.initialized = false;
}
SANE_Status __wrap_sane_get_devices(const SANE_Device***, SANE_Bool) { return SANE_STATUS_UNSUPPORTED; }
SANE_Status __wrap_sane_open(SANE_String_Const name, SANE_Handle* handle) {
    if (!fixture.initialized || fixture.opened || std::strcmp(name, "opticbook4800") != 0)
        return SANE_STATUS_INVAL;
    fixture.opened = true;
    ++fixture.openCalls;
    *handle = &fixture;
    return SANE_STATUS_GOOD;
}
void __wrap_sane_close(SANE_Handle handle) {
    if (validHandle(handle)) {
        ++fixture.closeCalls;
        fixture.opened = false;
    }
}
const SANE_Option_Descriptor* __wrap_sane_get_option_descriptor(SANE_Handle handle, SANE_Int index) {
    if (!validHandle(handle) || index < 1 || static_cast<size_t>(index) > descriptors.size()) return nullptr;
    if (static_cast<size_t>(index) == descriptors.size() && !fixture.cycleOption) return nullptr;
    if (index == 2) {
        static SANE_Option_Descriptor mode;
        static SANE_String_Const names[5];
        mode = descriptors[1];
        names[0] = "Color";
        names[1] = "Gray";
        names[2] = fixture.binaryName;
        names[3] = fixture.bothBinaryNames ? "Black & White" : nullptr;
        names[4] = nullptr;
        mode.constraint_type = SANE_CONSTRAINT_STRING_LIST;
        mode.constraint.string_list = names;
        mode.size = fixture.bothBinaryNames || (fixture.binaryName &&
            std::strcmp(fixture.binaryName, "Black & White") == 0) ? 14 : 8;
        return &mode;
    }
    return &descriptors[static_cast<size_t>(index - 1)];
}
SANE_Status __wrap_sane_control_option(SANE_Handle handle, SANE_Int index, SANE_Action action,
                                     void* value, SANE_Int* info) {
    const auto* descriptor = __wrap_sane_get_option_descriptor(handle, index);
    if (!descriptor || !value) return SANE_STATUS_INVAL;
    if (info) *info = 0;
    if (std::strcmp(descriptor->name, "scan-busy") == 0 && action == SANE_ACTION_GET_VALUE) {
        *static_cast<SANE_Word*>(value) = fixture.active ? SANE_TRUE : SANE_FALSE;
        return SANE_STATUS_GOOD;
    }
    if (std::strcmp(descriptor->name, "last-cycle-failed") == 0 && action == SANE_ACTION_GET_VALUE) {
        *static_cast<SANE_Word*>(value) = fixture.cycleFailed ? SANE_TRUE : SANE_FALSE;
        return SANE_STATUS_GOOD;
    }
    if (action != SANE_ACTION_SET_VALUE || !SANE_OPTION_IS_SETTABLE(descriptor->cap)) return SANE_STATUS_INVAL;
    if (std::strcmp(descriptor->name, "mode") == 0) {
        ++fixture.modeWrites;
        fixture.selectedMode = static_cast<const char*>(value);
        for (auto name = descriptor->constraint.string_list; *name; ++name)
            if (fixture.selectedMode == *name) return SANE_STATUS_GOOD;
        return SANE_STATUS_INVAL;
    }
    if (std::strcmp(descriptor->name, "resolution") == 0) {
        if (fixture.plan.adjustResolution && info) *info = SANE_INFO_INEXACT;
        return fixture.plan.resolutionStatus;
    }
    return SANE_STATUS_GOOD;
}
SANE_Status __wrap_sane_get_parameters(SANE_Handle handle, SANE_Parameters* p) {
    if (!validHandle(handle)) return SANE_STATUS_INVAL;
    ++fixture.parameterCalls;
    *p = fixture.active ? fixture.plan.after : fixture.plan.before;
    return fixture.active ? fixture.plan.afterStatus : fixture.plan.beforeStatus;
}
SANE_Status __wrap_sane_start(SANE_Handle handle) {
    if (!validHandle(handle) || fixture.active) return SANE_STATUS_INVAL;
    ++fixture.startCalls;
    fixture.active = fixture.plan.startStatus == SANE_STATUS_GOOD;
    return fixture.plan.startStatus;
}
SANE_Status __wrap_sane_read(SANE_Handle handle, SANE_Byte* data, SANE_Int maxLength, SANE_Int* length) {
    // Bounded even if a read-loop guard regresses. No faulty reply writes beyond
    // the actual requested buffer; only status and reported length are varied.
    *length = 0;
    if (!validHandle(handle) || !fixture.active || maxLength <= 0 || ++fixture.readCalls > 128)
        return SANE_STATUS_IO_ERROR;
    const auto& plan = fixture.plan;
    if (plan.fault && fixture.bytesRead >= plan.fault->afterBytes) {
        *length = plan.fault->length;
        return plan.fault->status;
    }
    if (fixture.bytesRead == plan.wire.size()) {
        ++fixture.eofCalls;
        return SANE_STATUS_EOF;
    }
    const size_t count = std::min({static_cast<size_t>(maxLength), size_t{4}, plan.wire.size() - fixture.bytesRead});
    std::copy_n(plan.wire.data() + fixture.bytesRead, count, data);
    fixture.bytesRead += count;
    *length = static_cast<SANE_Int>(count);
    return SANE_STATUS_GOOD;
}
void __wrap_sane_cancel(SANE_Handle handle) {
    if (validHandle(handle)) {
        ++fixture.cancelCalls;
        fixture.active = false;
    }
}
}

int main() try {
    // Also bound direct invocation outside CTest.
    ::alarm(30);
    {
        Scanner scanner;
        scanner.open();
        require(!scanner.lastCycleFailed(), "Legacy backend without cycle status");
        fixture.cycleOption = true;
        require(!scanner.lastCycleFailed(), "Initial cycle status");
        fixture.cycleFailed = true;
        require(scanner.lastCycleFailed(), "Failed cycle status hidden");
        fixture.cycleFailed = false;
        require(!scanner.lastCycleFailed(), "Successful cycle status");
        fixture.cycleOption = false;
        for (auto mode : {Mode::Color, Mode::Gray, Mode::Binary}) validAcquisition(scanner, mode);
        require(fixture.selectedMode == "Lineart" && fixture.modeWrites == 1, "Standard binary name");
        fixture.binaryName = "Black & White";
        validAcquisition(scanner, Mode::Binary);
        require(fixture.selectedMode == "Black & White" && fixture.modeWrites == 1, "Legacy binary name");
        fixture.binaryName = "Lineart";
        fixture.bothBinaryNames = true;
        validAcquisition(scanner, Mode::Binary);
        require(fixture.selectedMode == "Lineart" && fixture.modeWrites == 1, "Prefer standard name");
        fixture.bothBinaryNames = false;
        fixture.binaryName = nullptr;
        fixture.resetAcquisition(validPlan(Mode::Binary));
        scanner.arm();
        bool refused = false;
        try { scanner.acquire(request(Mode::Binary)); }
        catch (const std::exception& error) {
            refused = std::string(error.what()).find("Requested scan mode is not available") != std::string::npos;
        }
        require(refused && fixture.modeWrites == 0 && fixture.startCalls == 0, "Missing binary mode refused before start");
        fixture.binaryName = "Lineart";
        scanner.close();
    }
    require(fixture.closeCalls == 1 && fixture.exitCalls == 1, "Valid session cleanup");
    std::cout << "RGB, grayscale and packed mono with short reads and row padding passed\n";

    const char* different = "Backend frame dimensions differ";
    const char* unsupported = "Unsupported frame parameters";
    parameters("changed width", different, [](auto& p) { ++p.pixels_per_line; });
    parameters("changed height", different, [](auto& p) { ++p.lines; });
    parameters("zero width", unsupported, [](auto& p) { p.pixels_per_line = 0; }, true);
    parameters("zero height", unsupported, [](auto& p) { p.lines = 0; }, true);
    parameters("negative width", unsupported, [](auto& p) { p.pixels_per_line = -1; }, true);
    parameters("unknown height", unsupported, [](auto& p) { p.lines = -1; }, true);
    parameters("excessive width", unsupported, [](auto& p) { p.pixels_per_line = 20001; }, true);
    parameters("excessive height", unsupported, [](auto& p) { p.lines = 20001; }, true);
    parameters("wrong format", unsupported, [](auto& p) { p.format = SANE_FRAME_GRAY; });
    parameters("planar format", unsupported, [](auto& p) { p.format = SANE_FRAME_RED; });
    parameters("unsupported depth", unsupported, [](auto& p) { p.depth = 16; });
    parameters("multiple frames", unsupported, [](auto& p) { p.last_frame = SANE_FALSE; });
    parameters("short stride", "Invalid frame stride", [](auto& p) { p.bytes_per_line = 14; });
    parameters("negative stride", "Invalid frame stride", [](auto& p) { p.bytes_per_line = -1; });
    parameters("excess padding", "Invalid frame stride", [](auto& p) { p.bytes_per_line = 15 + 4097; });
    parameters("allocation limit", "Image exceeds supported allocation limit", [](auto& p) {
        // 60,000 * 10,486 bytes exceeds 600 MiB, with otherwise admissible geometry.
        p.pixels_per_line = 20000; p.lines = 10486; p.bytes_per_line = 60000;
    }, true);

    auto plan = validPlan();
    plan.resolutionStatus = SANE_STATUS_ACCESS_DENIED;
    failedAcquisition("option error", plan, "resolution", SANE_STATUS_ACCESS_DENIED, 0, 0, 0);
    plan = validPlan();
    plan.adjustResolution = true;
    failedAcquisition("adjusted option", plan, "Backend adjusted option: resolution", {}, 0, 0, 0);
    plan = validPlan();
    plan.beforeStatus = SANE_STATUS_IO_ERROR;
    failedAcquisition("requested parameters error", plan, "Read requested scan parameters", SANE_STATUS_IO_ERROR, 0);
    plan = validPlan();
    plan.startStatus = SANE_STATUS_DEVICE_BUSY;
    failedAcquisition("start error", plan, "Start scan", SANE_STATUS_DEVICE_BUSY);
    plan = validPlan();
    plan.afterStatus = SANE_STATUS_IO_ERROR;
    failedAcquisition("actual parameters error", plan, "Read scan parameters", SANE_STATUS_IO_ERROR);

    readFailure("zero read", 0, SANE_STATUS_GOOD, 0, "Invalid image read length");
    readFailure("negative read", 0, SANE_STATUS_GOOD, -1, "Invalid image read length");
    readFailure("excess read length", 0, SANE_STATUS_GOOD, 16, "Invalid image read length");
    readFailure("early EOF", 17, SANE_STATUS_EOF, 0, "Read image", SANE_STATUS_EOF, 1);
    readFailure("read I/O error", 17, SANE_STATUS_IO_ERROR, 0, "Read image", SANE_STATUS_IO_ERROR, 1);
    readFailure("read cancelled", 17, SANE_STATUS_CANCELLED, 0, "Read image", SANE_STATUS_CANCELLED, 1);
    readFailure("no final EOF", 51, SANE_STATUS_GOOD, 0, "Unexpected data after complete image", {}, 3);
    readFailure("excess trailing data", 51, SANE_STATUS_GOOD, 1, "Unexpected data after complete image", {}, 3);
    readFailure("EOF with data", 51, SANE_STATUS_EOF, 1, "Finish image", SANE_STATUS_EOF, 3);
    readFailure("final I/O error", 51, SANE_STATUS_IO_ERROR, 0, "Finish image", SANE_STATUS_IO_ERROR, 3);
    ::alarm(0);
    std::cout << "Scanner defensive validations and session recovery passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
