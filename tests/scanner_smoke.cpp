// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Offline smoke tests for the OpticBook 4800 SANE contract.
 */
#include "Scanner.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <set>
#include <thread>
#include <stdexcept>
using namespace book;
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
int main() try {
    require(std::getenv("OPTICBOOK4800_SIM_STATE_DIR") != nullptr,"Simulation state directory required");
    Scanner scanner;
    scanner.open();
    require(!scanner.lastCycleFailed(), "Unexpected failure before first cycle");
    require(scanner.connection()!=0,"Open attachment, including legacy backend fallback");
    const bool standbySupported=scanner.supportsStandby();
    if (const auto* expected=std::getenv("OPTICBOOK_TEST_STANDBY"))
        require(standbySupported == (std::string(expected)=="1"), "Unexpected standby capability");
    if (standbySupported) scanner.setStandby(false);
    const bool supported=scanner.supportsAdaptiveThreshold();
    if (const auto* expected=std::getenv("OPTICBOOK_TEST_ADAPTIVE"))
        require(supported == (std::string(expected)=="1"), "Unexpected adaptive capability");
    auto bounds=scanner.platen();
    std::cout << "Platen: " << bounds.right << 'x' << bounds.bottom << " mm\n";
    Request request;
    // Synthetic 30 x 40 mm crop at 300 dpi: floor(mm * dpi / 25.4)
    // gives 354 x 472 pixels for the simulation geometry.
    request.area={1,2,31,42};
    for(auto mode : {Mode::Color,Mode::Gray,Mode::Binary}) {
        request.mode=mode;
        scanner.arm();
        auto frame=scanner.acquire(request);
        require(frame.width==354 && frame.height==472 && frame.pixels.size()==static_cast<size_t>(frame.stride)*frame.height,"Invalid frame");
        require(frame.mode==mode,"Unexpected frame mode");
        std::cout << "Scan: " << static_cast<int>(mode) << ' ' << frame.width << 'x' << frame.height << '\n';
    }
    // A zero manual threshold produces only white; requesting adaptive mode
    // must change that on a supporting backend, but not on an older one.
    request.threshold=0;
    scanner.arm();
    const auto manual=scanner.acquire(request);
    auto white=[](const Frame& f){
        for(int y=0;y<f.height;++y)
            for(int x=0;x<(f.width+7)/8;++x)
                if(f.pixels[size_t(y)*f.stride+x]) return false;
        return true;
    };
    require(white(manual), "Zero manual threshold must be white");
    request.adaptiveThreshold=true;
    scanner.arm();
    const auto automatic=scanner.acquire(request);
    require(white(automatic)!=supported, "Adaptive output or legacy fallback incorrect");
    // Preview and gray must not write either B&W-only option. The next
    // manual scan must explicitly turn adaptive mode off before setting threshold.
    request.mode=Mode::Gray;
    scanner.arm();
    require(scanner.acquire(request).mode==Mode::Gray, "Gray after adaptive failed");
    request.mode=Mode::Binary;
    // Preview overrides the preceding final-page mode and rectangle.
    request.preview=true;
    scanner.arm();
    auto preview=scanner.acquire(request);
    require(preview.dpi==100 && preview.width>800 && preview.height>1100,"Invalid preview");
    std::cout << "Preview: " << preview.width << 'x' << preview.height << '\n';
    request.preview=false;
    request.adaptiveThreshold=false;
    scanner.arm();
    require(white(scanner.acquire(request)), "Manual threshold not restored after adaptive and preview");
    request.threshold=129;
    scanner.arm();
    // Cancellation before start must survive until acquire checks the flag.
    scanner.requestCancel();
    try { scanner.acquire(request); throw std::runtime_error("Cancellation ignored"); }
    catch(const ScanError& e) { require(e.status()==SANE_STATUS_CANCELLED,"Unexpected cancellation status"); }
    require(!scanner.lastRequestStarted(), "Pre-start cancellation reported a new cycle");
    scanner.arm();
    scanner.acquire(request);
    std::cout << "Pre-start cancellation and retry: OK\n";
    // Accept the physical minimum, including subtraction roundoff, but
    // reject requests with either dimension below it before acquisition.
    request.area = {1.23456789, 2, 1.23456789 + 12.7, 2 + 12.7};
    scanner.arm();
    const auto minimum = scanner.acquire(request);
    require(minimum.width >= 149 && minimum.width <= 150 &&
            minimum.height >= 149 && minimum.height <= 150, "Minimum crop rejected");
    for (const Area tooSmall : {Area{1,2,13.6,42}, Area{1,2,31,14.6}}) {
        request.area=tooSmall;
        scanner.arm();
        bool rejected=false;
        try { scanner.acquire(request); }
        catch (const std::invalid_argument&) { rejected=true; }
        require(rejected, "Undersized scan request accepted");
    }
    // Button events are scripted by the isolated integration harness,
    // not obtained from a physical scanner.
    std::set<Button> received;
    for(int i=0;i<48 && received.size()<4;++i) {
        auto button=scanner.poll();
        if(button!=Button::None) received.insert(button);
        std::this_thread::sleep_for(std::chrono::milliseconds(210));
    }
    require(received.size()==4,"Not all scripted buttons received");
    std::cout << "Four physical button events: OK\n";
    if (standbySupported) {
        const auto waitIdle=[&]{
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(20);
            while(scanner.busy()) {
                require(std::chrono::steady_clock::now()<deadline,"Backend release timeout");
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        };
        waitIdle();
        require(!scanner.lastCycleFailed(), "Unexpected cycle error after successful acquisitions");
        require(scanner.connection()!=0,"Rested attachment");
        scanner.setStandby(true);
        scanner.setStandby(true);
        scanner.setStandby(false);
        if(const char* power=std::getenv("OPTICBOOK4800_SIM_POWER_FILE")) {
            const auto initial=scanner.connection();
            { std::ofstream file(power); file << "off\n"; }
            require(scanner.connection()==0,"Missing USB attachment");
            { std::ofstream file(power); file << "on 2\n"; }
            require(scanner.connection()!=0 && scanner.connection()!=initial,"Wake identity");
            scanner.setStandby(false);
            const char* coldArm=std::getenv("OPTICBOOK_TEST_COLD_ARM");
            if (coldArm && std::string(coldArm)=="0") {
                try {
                    scanner.setStandby(true);
                    throw std::runtime_error("Legacy cold arm unexpectedly succeeded");
                } catch (const ScanError& e) {
                    require(e.status()==SANE_STATUS_UNSUPPORTED,"Legacy cold arm refusal");
                }
            } else scanner.setStandby(true);
            scanner.setStandby(false);
        }
        std::cout << "Standby SANE adapter: OK\n";
    }
    scanner.close();
    std::cout << "All smoke checks passed\n";
} catch(const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
