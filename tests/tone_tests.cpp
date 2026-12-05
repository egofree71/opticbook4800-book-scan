// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Synthetic tonal correction fixtures, including identity and row padding.
 */
#include "Tone.h"
#include <array>
#include <algorithm>
#include <string_view>
#include <cmath>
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
    require(row[0]==16 && row[64]==128 && row[255]==255 && row[256]==219,"Gamma or padding");
    row=original;
    ToneCurve({100,100,0,0},false).applyRow(row.data(),256);
    require(row[0]==255 && row[127]==255 && row[255]==255,"Positive brightness or clipping");
    row=original;
    ToneCurve({100,0,50,0},false).applyRow(row.data(),256);
    require(row[0]==0 && row[64]<=1 && row[128]>=128 && row[128]<=129 && row[192]==255,"Contrast curve");
    std::array<unsigned char,8> rgb{255,0,0,100,100,100,17,99};
    const auto raw=rgb;
    ToneCurve({},true).applyRow(rgb.data(),2);
    require(rgb==raw,"Neutral RGB changed bytes");
    ToneCurve({100,0,0,-100},true).applyRow(rgb.data(),2);
    require(rgb==std::array<unsigned char,8>{128,128,128,100,100,100,17,99},"Desaturation or padding");
    row=original;
    ToneCurve({100,0,0,-100},false).applyRow(row.data(),256);
    require(row==original,"Saturation affected grayscale");
    // Complete synthetic tables from the independent mathematical model.
    struct Fixture { ToneSettings settings; std::string_view hex; };
    const Fixture fixtures[]{
        {{120,15,35,0},
         "030303030303030304070a0c0e10131517191b1d1f21232527282a2c2e303233"
         "3537393a3c3e3f4143444648494b4d4e5052535556585a5b5d5e606163646668"
         "696b6c6e6f7172747577787a7b7d7e808183848587888a8b8d8e909192949597"
         "989a9b9c9e9fa1a2a3a5a6a8a9aaacadafb0b1b3b4b5b7b8babbbcbebfc0c2c3"
         "c4c6c7c8cacbcdcecfd1d2d3d5d6d7d9dadbdcdedfe0e2e3e4e6e7e8eaebecee"
         "eff0f1f3f4f5f7f8f9fafcfdfeffffffffffffffffffffffffffffffffffffff"
         "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
         "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"},
        {{200,0,0,0},
         "1010171c2024272a2d303235373a3c3e4042444647494b4d4e50515354565759"
         "5a5c5d5e60616264656667696a6b6c6d6f7071727374757677797a7b7c7d7e7f"
         "80818283848586878788898a8b8c8d8e8f9091919293949596979798999a9b9c"
         "9c9d9e9fa0a0a1a2a3a4a4a5a6a7a7a8a9aaaaabacadadaeafb0b0b1b2b3b3b4"
         "b5b5b6b7b7b8b9bababbbcbcbdbebebfc0c0c1c2c2c3c4c4c5c6c6c7c7c8c9c9"
         "cacbcbcccccdcececfd0d0d1d1d2d3d3d4d4d5d6d6d7d7d8d9d9dadadbdcdcdd"
         "dddededfe0e0e1e1e2e2e3e4e4e5e5e6e6e7e7e8e9e9eaeaebebececededeeee"
         "eff0f0f1f1f2f2f3f3f4f4f5f5f6f6f7f7f8f8f9f9fafafbfbfcfcfdfdfefeff"},
        {{160,-20,50,0},
         "0808080808080808080808080808080808080808080808080808080808080808"
         "0808080808080808080808080808080808080808080808080808080808080808"
         "0808080808080808080808080808080808080808080808080808080808080808"
         "080808080808080808080808080808080808080c13181d22262a2d3134373a3d"
         "404346484b4e505355575a5c5e61636567696b6e70727476787a7c7d7f818385"
         "87898a8c8e9092939597989a9c9e9fa1a2a4a6a7a9abacaeafb1b2b4b5b7b9ba"
         "bcbdbfc0c2c3c4c6c7c9cacccdcfd0d1d3d4d6d7d8dadbdcdedfe1e2e3e5e6e7"
         "e9eaebeceeeff0f2f3f4f6f7f8f9fbfcfdfeffffffffffffffffffffffffffff"},
        {{100,30,0,0},
         "4d4e4f505152535455565758595a5b5c5d5e5f606162636465666768696a6b6c"
         "6d6e6f707172737475767778797a7b7c7d7e7f808182838485868788898a8b8c"
         "8d8e8f909192939495969798999a9b9c9d9e9fa0a1a2a3a4a5a6a7a8a9aaabac"
         "adaeafb0b1b2b3b4b5b6b7b8b9babbbcbdbebfc0c1c2c3c4c5c6c7c8c9cacbcc"
         "cdcecfd0d1d2d3d4d5d6d7d8d9dadbdcdddedfe0e1e2e3e4e5e6e7e8e9eaebec"
         "edeeeff0f1f2f3f4f5f6f7f8f9fafbfcfdfeffffffffffffffffffffffffffff"
         "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
         "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"},
        {{100,-30,0,0},
         "0000000000000000000000000000000000000000000000000000000000000000"
         "0000000000000000000000000000000000000000000000000000000000000000"
         "000000000000000000000000000102030405060708090a0b0c0d0e0f10111213"
         "1415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30313233"
         "3435363738393a3b3c3d3e3f404142434445464748494a4b4c4d4e4f50515253"
         "5455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f70717273"
         "7475767778797a7b7c7d7e7f808182838485868788898a8b8c8d8e8f90919293"
         "9495969798999a9b9c9d9e9fa0a1a2a3a4a5a6a7a8a9aaabacadaeafb0b1b2b3"},
        {{100,0,60,0},
         "0000000000000000000000000000000000000000000000000000000000000000"
         "0000000000000000000000000000000000000000000000000000000000000000"
         "00000000000000000000000000010306080b0d101215171a1c1f212426292b2e"
         "303335383a3d3f424447494c4e515356585b5d606265676a6c6f717476797b7e"
         "808385888a8d8f929497999c9ea1a3a6a8abadb0b2b5b7babcbfc1c4c6c9cbce"
         "d0d3d5d8dadddfe2e4e7e9eceef1f3f6f8fbfdffffffffffffffffffffffffff"
         "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
         "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"},
        {{100,0,-60,0},
         "4d4d4e4e4e4f4f50505051515252525353545454555556565657575858585959"
         "5a5a5a5b5b5c5c5c5d5d5e5e5e5f5f6060606161626262636364646465656666"
         "66676768686869696a6a6a6b6b6c6c6c6d6d6e6e6e6f6f707070717172727273"
         "737474747575767676777778787879797a7a7a7b7b7c7c7c7d7d7e7e7e7f7f80"
         "8080818182828283838484848585868686878788888889898a8a8a8b8b8c8c8c"
         "8d8d8e8e8e8f8f90909091919292929393949494959596969697979898989999"
         "9a9a9a9b9b9c9c9c9d9d9e9e9e9f9fa0a0a0a1a1a2a2a2a3a3a4a4a4a5a5a6a6"
         "a6a7a7a8a8a8a9a9aaaaaaababacacacadadaeaeaeafafb0b0b0b1b1b2b2b2b3"},
        {{100,0,100,0},
         "0000000000000000000000000000000000000000000000000000000000000000"
         "0000000000000000000000000000000000000000000000000000000000000000"
         "0000000000000000000000000000000000000000000000000000000000000000"
         "0000000000000000000000000000000000000000000000000000000000000000"
         "00ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
         "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
         "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
         "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"},
        {{100,0,-100,0},
         "8080808080808080808080808080808080808080808080808080808080808080"
         "8080808080808080808080808080808080808080808080808080808080808080"
         "8080808080808080808080808080808080808080808080808080808080808080"
         "8080808080808080808080808080808080808080808080808080808080808080"
         "8080808080808080808080808080808080808080808080808080808080808080"
         "8080808080808080808080808080808080808080808080808080808080808080"
         "8080808080808080808080808080808080808080808080808080808080808080"
         "8080808080808080808080808080808080808080808080808080808080808080"},
    };
    auto nibble=[](char c){ return c<='9'?c-'0':c-'a'+10; };
    for(const auto& fixture:fixtures) {
        row=original;
        ToneCurve(fixture.settings,false).applyRow(row.data(),256);
        require(fixture.hex.size()==512,"Reference table length");
        for(int i=0;i<256;++i)
            require(row[i]==16*nibble(fixture.hex[2*i])+nibble(fixture.hex[2*i+1]),"Reference LUT mismatch");
        require(row[256]==219,"Reference LUT touched padding");
    }
    // Include every gamma value and both endpoints of the other controls.
    for(int g=1;g<=400;++g) for(int b:{-100,-30,0,15,100})
        for(int c:{-100,-60,0,35,60,99,100}) {
            row=original;
            ToneCurve({g,b,c,0},false).applyRow(row.data(),256);
            require(std::is_sorted(row.begin(),row.begin()+256),"Non-monotone LUT");
            require(row[256]==219,"LUT touched padding");
        }
    row=original;
    ToneCurve({1,0,0,0},false).applyRow(row.data(),256);
    require(row[0]==0 && row[128]==0 && row[255]==255,"Minimum gamma");
    row=original;
    ToneCurve({400,0,0,0},false).applyRow(row.data(),256);
    require(row[0]==64 && row[255]==255,"Maximum gamma");
    row=original;
    ToneCurve({100,-100,0,0},false).applyRow(row.data(),256);
    require(row[0]==0 && row[254]==0 && row[255]==1,"Negative brightness endpoint");
    // Out-of-range settings behave exactly like their clamped values.
    auto table=[&](ToneSettings settings){
        auto values=original;
        ToneCurve(settings,false).applyRow(values.data(),256);
        return values;
    };
    require(table({0,0,0,0})==table({1,0,0,0}) && table({-5,0,0,0})==table({1,0,0,0}) &&
            table({1000,0,0,0})==table({400,0,0,0}) && table({100,150,0,0})==table({100,100,0,0}) &&
            table({100,-150,0,0})==table({100,-100,0,0}) &&
            table({100,0,-150,0})==table({100,0,-100,0}) && table({100,0,150,0})==table({100,0,100,0}),
            "Tone settings not clamped");
    // The gamma floor rounds to one level from gamma 0.89 up to 0.99 and
    // vanishes at the identity, as in the reference tables.
    require(table({88,-100,0,0})[0]==0 && table({89,-100,0,0})[0]==1 &&
            table({95,-100,0,0})[0]==1 && table({99,-100,0,0})[0]==1 && table({100,-100,0,0})[0]==0,
            "Gamma floor below identity");
    // Exact midrange-pivot saturation, including half-level ties and both signs.
    std::array<unsigned char,7> pair{200,100,50,10,200,90,77};
    ToneCurve({100,0,0,50},true).applyRow(pair.data(),1);
    ToneCurve({100,0,0,-50},true).applyRow(pair.data()+3,1);
    require(pair==std::array<unsigned char,7>{238,88,13,58,153,98,77},"Reference saturation values");
    std::array<unsigned char,7> clamped{130,128,126,130,128,126,9};
    ToneCurve({100,0,0,500},true).applyRow(clamped.data(),1);
    ToneCurve({100,0,0,-500},true).applyRow(clamped.data()+3,1);
    require(clamped==std::array<unsigned char,7>{132,128,124,128,128,128,9},"Saturation not clamped");
    // Common gain at the gamut boundary keeps channel ordering and hue,
    // rather than clipping just the largest channel.
    std::array<unsigned char,5> saturated{250,150,100,17,99};
    ToneCurve({100,0,0,100},true).applyRow(saturated.data(),1);
    require(saturated==std::array<unsigned char,5>{255,148,95,17,99},"Gamut-limited saturation");
    for(int s:{-100,-50,0,50,100}) for(int r=0;r<=255;r+=17)
        for(int g=0;g<=255;g+=17) for(int b=0;b<=255;b+=17) {
            std::array<unsigned char,3> p{static_cast<unsigned char>(r),static_cast<unsigned char>(g),static_cast<unsigned char>(b)};
            const auto input=p;
            ToneCurve({100,0,0,s},true).applyRow(p.data(),1);
            const int lo=std::min({r,g,b}), hi=std::max({r,g,b});
            const int outLo=*std::min_element(p.begin(),p.end()), outHi=*std::max_element(p.begin(),p.end());
            require(std::abs(outLo+outHi-lo-hi)<=1,"HSL lightness changed");
            if(lo==hi || s==0) require(p==input,"Neutral color changed");
            if(s==-100) require(outLo==outHi,"Desaturation not gray");
            if(hi>lo && outHi>outLo) for(int i=0;i<3;++i) {
                require(std::abs((int(p[i])-outLo)*(hi-lo)-(int(input[i])-lo)*(outHi-outLo))<=2*(hi-lo),"Hue changed beyond rounding");
            }
        }
    std::cout<<"Tone tests passed\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
