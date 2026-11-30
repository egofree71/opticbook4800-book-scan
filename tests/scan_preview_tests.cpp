/** @file
 * @brief Synthetic display sampling tests, without scanner or file I/O.
 */
#include "ScanPreview.h"
#include "Page.h"
#include <QTransform>
#include <iostream>
#include <stdexcept>
using namespace book;
void require(bool ok,const char* message) { if(!ok) throw std::runtime_error(message); }
int main() try {
    for (auto mode:{Mode::Color,Mode::Gray,Mode::Binary}) {
        const int stride=mode==Mode::Color?16:mode==Mode::Gray?8:4;
        Frame frame{5,3,stride,300,mode,std::vector<unsigned char>(stride*3,0)};
        if (mode==Mode::Color) { frame.pixels[0]=13; frame.pixels[1]=42; frame.pixels[2]=85; }
        else if (mode==Mode::Gray) frame.pixels[0]=13;
        else frame.pixels[0]=0x80;
        ScanPreview preview;
        preview.append(frame,1);
        auto snapshot=preview.image();
        const auto first=mode==Mode::Color?qRgb(13,42,85):mode==Mode::Gray?qRgb(13,13,13):qRgb(0,0,0);
        require(snapshot.pixel(0,0)==first && snapshot.pixel(0,1)==qRgb(220,220,220),"Partial row or neutral region");
        if (mode==Mode::Binary) require(snapshot.pixel(1,0)==qRgb(255,255,255),"MSB-first mono polarity");
        preview.append(frame,3);
        require(snapshot.pixel(0,1)==qRgb(220,220,220),"Published snapshot changed");
        auto full=toImage(std::move(frame));
        for (auto rotation:{Rotation::None,Rotation::Right,Rotation::Left,Rotation::Odd,Rotation::Even}) {
            for (int number:{1,2}) {
                auto oriented=full;
                rotatePage(oriented,rotation,number);
                const int degrees=rotationDegrees(rotation,number);
                const auto display=preview.image().transformed(QTransform().rotate(degrees));
                require(display.size()==oriented.size(),"Display orientation dimensions");
                for (int y=0;y<display.height();++y) for(int x=0;x<display.width();++x)
                    require(display.pixel(x,y)==oriented.pixel(x,y),"Display and final orientation differ");
            }
        }
    }
    Frame large{2400,3600,2400,1200,Mode::Gray,std::vector<unsigned char>(2400*3600,123)};
    ScanPreview bounded;
    bounded.append(large,1800);
    require(bounded.image().size()==QSize(800,1200),"Unbounded display buffer");
    require(bounded.image().pixel(0,599)==qRgb(123,123,123) && bounded.image().pixel(0,600)==qRgb(220,220,220),"Downsample row boundary");
    std::cout << "Display sampling, packed mono, snapshot isolation, orientation and memory bound passed\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
