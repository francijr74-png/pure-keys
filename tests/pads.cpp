#include "PadEngine.h"
#include <array>
#include <cmath>
#include <iostream>
int main() {
    pure::PadEngine pad;
    pad.prepare(48000);
    std::array<float,480> l{},r{};
    auto block=[&](float level) {
        l.fill(0); r.fill(0);
        pad.render(l.data(),r.data(),int(l.size()),level);
        double energy=0, stereo=0;
        for(size_t i=0;i<l.size();++i) {
            if(!std::isfinite(l[i]) || !std::isfinite(r[i])) return -1.;
            energy+=std::abs(l[i])+std::abs(r[i]);
            stereo+=std::abs(l[i]-r[i]);
        }
        return energy+stereo;
    };
    for(int style=0;style<5;++style) {
        pad.panic();
        if(block(1)!=0) return 1;
        pad.midi(0x90,60,100,static_cast<pure::PadEngine::Style>(style));
        for(int i=0;i<150;++i) if(block(1)<0) return 2;
        if(block(1)<1) return 3;
        pad.midi(0xb0,64,127);
        pad.midi(0x80,60,0);
        for(int i=0;i<350;++i) if(block(1)<0) return 4;
        if(block(1)<1) return 5;
        pad.midi(0xb0,64,0);
        for(int i=0;i<350;++i) if(block(1)<0) return 6;
        if(block(1)>1e-5) return 7;
    }
    std::cout<<"Pad tests passed\n";
}
