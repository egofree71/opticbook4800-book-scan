/** @file
 * @brief Offline smoke tests for the OpticBook 4800 SANE contract.
 */
#include "Scanner.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <set>
#include <thread>
#include <stdexcept>
using namespace book;
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
int main() try {
    require(std::getenv("OPTICBOOK4800_SIM_STATE_DIR") != nullptr,"Simulation state directory required");
    Scanner scanner;
    scanner.open();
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
    // Preview overrides the preceding final-page mode and rectangle.
    request.preview=true;
    scanner.arm();
    auto preview=scanner.acquire(request);
    require(preview.dpi==100 && preview.width>800 && preview.height>1100,"Invalid preview");
    std::cout << "Preview: " << preview.width << 'x' << preview.height << '\n';
    request.preview=false;
    scanner.arm();
    // Cancellation before start must survive until acquire checks the flag.
    scanner.requestCancel();
    try { scanner.acquire(request); throw std::runtime_error("Cancellation ignored"); }
    catch(const ScanError& e) { require(e.status()==SANE_STATUS_CANCELLED,"Unexpected cancellation status"); }
    scanner.arm();
    scanner.acquire(request);
    std::cout << "Pre-start cancellation and retry: OK\n";
    // Synthetic minimum-width crop reproduces floating-point subtraction
    // slightly below 1 mm; the tolerance must not reject it.
    request.area = {1.23456789, 2, 2.23456789, 3};
    scanner.arm();
    auto tiny = scanner.acquire(request);
    require(tiny.width > 0 && tiny.height > 0, "Minimum crop rejected");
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
    scanner.close();
    std::cout << "All smoke checks passed\n";
} catch(const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
