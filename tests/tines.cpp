#include "TineEngine.h"
#include <array>
#include <cmath>
#include <iostream>
int main(){
    pure::TineEngine ep;
    std::array<float,480> l{},r{};
    auto block=[&](float gain=1.f){
        l.fill(0);r.fill(0);ep.render(l.data(),r.data(),int(l.size()),gain);
        double energy=0;for(unsigned i=0;i<l.size();++i){
            if(!std::isfinite(l[i])||!std::isfinite(r[i])) return -1.;
            energy+=l[i]*l[i]+r[i]*r[i];
        }return energy;
    };
    for(double rate:{44100.,48000.,96000.}){
        ep.prepare(rate);
        for(int style=0;style<6;++style){
            auto s=static_cast<pure::TineEngine::Style>(style);
            ep.panic();ep.midi(0x90,60,35,s);auto soft=block();
            ep.panic();ep.midi(0x90,60,110,s);auto loud=block();
            if(!(soft>0 && loud>soft*3)) return 1;
            ep.midi(0xb0,64,127);ep.midi(0x80,60,0);
            for(int i=0;i<30;++i) if(block()<0) return 2;
            if(block()<.01) return 3;
            ep.midi(0xb0,64,0);
            for(int i=0;i<200;++i) if(block()<0) return 4;
            if(ep.active()!=0) return 5;
        }
        for(int n=21;n<=108;++n) ep.midi(0x90,n,100);
        if(ep.active()!=48 || block()<0) return 6;
        ep.midi(0xb0,120,0);
        if(ep.active()!=0 || block()!=0) return 7;
    }
    ep.prepare(48000);
    ep.setLevel(0);
    ep.midi(0x90,60,100);
    if(block(0)!=0) return 8;
    for(int i=0;i<30;++i) if(block(1)<0) return 9;
    if(block(1)<=.00001) return 10;
    std::cout<<"Tine tests passed\n";
}
