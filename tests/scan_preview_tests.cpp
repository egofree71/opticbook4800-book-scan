// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Synthetic display sampling tests, without scanner or file I/O.
 */
#include "LiveImage.h"
#include "Page.h"
#include "Tone.h"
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
        LiveImage preview;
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
    // Preview corrections affect completed samples only, with no changes to
    // the raw frame, the neutral placeholder or an already published snapshot.
    for (auto settings : {defaultToneSettings(true), ToneSettings{160,-20,50,50}}) {
        Frame raw{2,3,8,100,Mode::Color,{13,42,85,100,150,200,9,9,
                                         90,120,180,40,200,80,9,9,
                                         10,30,70,220,120,180,9,9}};
        const auto original=raw.pixels;
        const ToneCurve curve(settings,true);
        LiveImage corrected;
        corrected.append(raw,1,&curve);
        const auto snapshot=corrected.image();
        require(snapshot.pixel(0,1)==qRgb(220,220,220),"Preview curve changed placeholder");
        corrected.append(raw,3,&curve);
        require(raw.pixels==original,"Preview curve changed raw frame");
        require(snapshot.pixel(0,1)==qRgb(220,220,220),"Corrected preview snapshot changed");
        for(int y=0;y<3;++y) {
            auto expected=original;
            curve.applyRow(expected.data()+y*raw.stride,raw.width);
            for(int x=0;x<2;++x) {
                const auto* p=expected.data()+y*raw.stride+3*x;
                const auto pixel=qRgb(p[0],p[1],p[2]);
                require(corrected.image().pixel(x,y)==pixel,"Progressive preview tone mismatch");
                if(y==0) require(snapshot.pixel(x,y)==pixel,"First preview snapshot not corrected");
            }
        }
    }
    Frame large{2400,3600,2400,1200,Mode::Gray,std::vector<unsigned char>(2400*3600,123)};
    LiveImage bounded;
    bounded.append(large,1800);
    require(bounded.image().size()==QSize(800,1200),"Unbounded display buffer");
    require(bounded.image().pixel(0,599)==qRgb(123,123,123) && bounded.image().pixel(0,600)==qRgb(220,220,220),"Downsample row boundary");
    std::cout << "Display sampling, packed mono, snapshot isolation, orientation and memory bound passed\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
