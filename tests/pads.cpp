#include "PadEngine.h"
#include <array>
#include <cmath>
#include <iostream>
#include <algorithm>
#include <memory>
#include <vector>

int main() {
    auto owner=std::make_unique<pure::PadEngine>();
    auto& pad=*owner;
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
    constexpr std::array<double,10> bins{110,220,440,660,880,1100,1320,1760,1980,2200};
    std::array<std::array<double,bins.size()>,5> fingerprints{};
    for(int style=0;style<5;++style) {
        pad.panic();
        if(block(1)!=0) return 1;
        auto s=static_cast<pure::PadEngine::Style>(style);
        pad.midi(0x90,57,100,s);
        for(int i=0;i<150;++i) if(block(1)<0) return 2;
        if(block(1)<1) return 3;
        double stereo=0, energy=0;
        std::array<double,bins.size()> re{},im{};
        for(int b=0;b<100;++b) {
            if(block(1)<0)return 8;
            for(size_t i=0;i<l.size();++i){
                const double x=(l[i]+r[i])*.5;
                stereo+=std::abs(l[i]-r[i]);energy+=std::abs(l[i])+std::abs(r[i]);
                for(size_t k=0;k<bins.size();++k){
                    const double a=6.283185307179586*bins[k]*(b*l.size()+i)/48000.;
                    re[k]+=x*std::cos(a);im[k]+=x*std::sin(a);
                }
            }
        }
        if(stereo<energy*.025) return 9;
        auto& f=fingerprints[style];
        double sum=0;
        for(size_t k=0;k<f.size();++k){f[k]=std::hypot(re[k],im[k]);sum+=f[k];}
        if(sum<1)return 10;
        for(auto& x:f)x/=sum;
        pad.midi(0xb0,64,127);
        pad.midi(0x80,57,0);
        // Even while the piano sustain pedal stays depressed, released pad
        // notes must fade. Reverb remains briefly audible, not sustained forever.
        for(int i=0;i<215;++i) if(block(1)<0) return 4;
        if(pad.active()!=0 || block(1)<.00001) return 5;
        for(int i=0;i<600;++i) if(block(1)<0) return 15;
        if(block(1)>1e-5) return 16;
        pad.midi(0xb0,64,0);
    }
    // Compare normalized harmonic signatures, independent of gain/reverb.
    double closest=2;
    for(size_t i=0;i<fingerprints.size();++i)for(size_t j=i+1;j<fingerprints.size();++j){
        double distance=0;
        for(size_t k=0;k<bins.size();++k)distance+=std::abs(fingerprints[i][k]-fingerprints[j][k]);
        closest=std::min(closest,distance);
    }
    std::cout<<"Closest pad spectral distance: "<<closest<<"\n";
    if(closest<.12) return 11;
    for(double rate:{44100.,96000.}){
        pad.prepare(rate);
        for(int style=0;style<5;++style){
            pad.panic();
            for(int key=21;key<=108;++key)
                pad.midi(0x90,key,100,static_cast<pure::PadEngine::Style>(style));
            if(pad.active()!=64)return 12;
            for(int i=0;i<20;++i) if(block(1)<0)return 13;
            pad.midi(0xb0,120,0);
            if(pad.active()!=0||block(1)!=0)return 14;
        }
    }
    pad.prepare(48000);
    // Duplicate note-ons and rapid repeated chords cannot accumulate pad voices.
    for(int i=0;i<12;++i) {
        for(int key:{60,64,67}) pad.midi(0x90,key,100);
        if(pad.active()!=3) return 25;
        block(1);
    }
    for(int key:{60,64,67}) pad.midi(0x80,key,0);
    pad.midi(0xb0,64,127);
    for(int i=0;i<220;++i) block(1);
    if(pad.active()!=0) return 26;
    pad.panic();
    pad.midi(0x90,60,100);
    for(int i=0;i<100;++i) if(block(0)!=0)return 20;
    for(int i=0;i<30;++i) if(block(1)<0)return 21;
    if(block(1)<1)return 22; // live pad knob can introduce a held note
    for(int i=0;i<100;++i) if(block(0)<0)return 23;
    if(block(0)>1e-5)return 24;
    pad.panic();
    // The pad-only room must create a diffuse tail, with separate left/right output.
    for(double rate:{44100.,48000.,96000.,192000.}) {
        auto room=std::make_unique<pure::PadSpace>();
        room->prepare(rate);
        double early=0,late=0,stereo=0;
        for(int i=0;i<int(rate*3);++i){
            float l=0,r=0; room->process(i==0?1.f:0.f,i==0?.5f:0.f,l,r);
            if(!std::isfinite(l)||!std::isfinite(r))return 17;
            const double e=l*l+r*r;
            if(i<int(rate*.5))early+=e;
            if(i>=int(rate*2))late+=e;
            stereo+=std::abs(l-r);
        }
        if(!(early>late && late>1e-8 && stereo>.01))return 18;
        room->reset();float l=1,r=1;room->process(0,0,l,r);
        if(l!=0||r!=0||room->active())return 19;
    }
    std::cout<<"Pad tests passed: distinct spectra, stereo, pedal-independent release, repeated chords, voice exhaustion and diffuse room tail\\n";
}
