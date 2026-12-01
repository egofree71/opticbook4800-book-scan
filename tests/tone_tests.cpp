/** @file
 * @brief Synthetic tonal correction fixtures, including identity and row padding.
 */
#include "Tone.h"
#include <array>
#include <stdexcept>
#include <iostream>
using namespace book;
void require(bool ok,const char* message) { if(!ok) throw std::runtime_error(message); }
int main() try {
    std::array<unsigned char,260> row{};
    for(int i=0;i<256;++i) row[i]=i;
    row[256]=219;
    const auto original=row;
    ToneCurve({},false).applyRow(row.data(),256);
    require(row==original,"Neutral grayscale changed bytes");
    ToneCurve({200,0,0,0},false).applyRow(row.data(),256);
    require(row[0]==0 && row[64]==128 && row[255]==255 && row[256]==219,"Gamma or padding");
    row=original;
    ToneCurve({100,100,0,0},false).applyRow(row.data(),256);
    require(row[0]==128 && row[127]>=254 && row[255]==255,"Positive brightness or clipping");
    row=original;
    ToneCurve({100,0,50,0},false).applyRow(row.data(),256);
    require(row[0]==0 && row[64]<=1 && row[128]>=128 && row[128]<=129 && row[192]==255,"Contrast curve");
    std::array<unsigned char,8> rgb{255,0,0,100,100,100,17,99};
    const auto raw=rgb;
    ToneCurve({},true).applyRow(rgb.data(),2);
    require(rgb==raw,"Neutral RGB changed bytes");
    ToneCurve({100,0,0,-100},true).applyRow(rgb.data(),2);
    require(rgb==std::array<unsigned char,8>{77,77,77,100,100,100,17,99},"Desaturation or padding");
    row=original;
    ToneCurve({100,0,0,-100},false).applyRow(row.data(),256);
    require(row==original,"Saturation affected grayscale");
    std::cout<<"Tone tests passed\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
