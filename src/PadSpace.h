#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace pure {
// A dedicated stereo diffuse room for the pads only. Eight delay lines,
// orthonormal Hadamard feedback, frequency-dependent decay and slow modulation.
// Fixed storage: no allocation, locks or file I/O during rendering.
class PadSpace {
    static constexpr int count=8, capacity=32768, mask=capacity-1;
    struct Line {
        std::array<float,capacity> buffer{};
        unsigned pos{};
        float delay{}, phase{}, modStep{}, depth{}, feedback{}, low{};
    };
    std::array<Line,count> lines{};
    double rate=48000;
    float pole{}, tailLimit{};
    int remaining{};
    static constexpr float scale=.3535533905932738f;
public:
    void prepare(double hz) noexcept {
        rate=std::max(1.,hz);
        constexpr float ms[]={31.7f,37.1f,43.9f,53.3f,61.7f,71.9f,83.3f,97.1f};
        for(int i=0;i<count;++i) {
            auto& d=lines[i];
            d.delay=std::clamp(float(rate*ms[i]*.001),4.f,float(capacity-4));
            d.depth=std::min(float(rate*(.00024+.00005*i)),std::min(d.delay-2.f,capacity-2.f-d.delay));
            d.modStep=float((.071+.019*i)/rate);
            d.feedback=float(std::exp(-6.907755*d.delay/(rate*3.0)));
        }
        pole=float(1-std::exp(-6.283185307179586*2800/rate));
        tailLimit=float(5.5*rate);
        reset();
    }
    void reset() noexcept {
        for(int i=0;i<count;++i){
            auto& d=lines[i];d.buffer.fill(0);d.pos=0;d.low=0;d.phase=float(i)/count;
        }
        remaining=0;
    }
    bool active() const noexcept {return remaining>0;}
    void process(float inL,float inR,float& wetL,float& wetR) noexcept {
        wetL=wetR=0;
        if(std::abs(inL)+std::abs(inR)>1e-6f)remaining=int(tailLimit);
        else if(remaining>0 && --remaining==0) { reset(); return; }
        if(remaining==0)return;
        float a[count]{};
        constexpr int signL[]={1,1,-1,-1,1,1,-1,-1};
        constexpr int signR[]={1,-1,1,-1,1,-1,1,-1};
        for(int i=0;i<count;++i){
            auto& d=lines[i];
            d.phase+=d.modStep;if(d.phase>=1)d.phase-=1;
            const float triangle=1.f-4.f*std::abs(d.phase-.5f);
            const float delay=d.delay+d.depth*triangle;
            const unsigned n=unsigned(delay);
            const float frac=delay-float(n);
            const float x=d.buffer[(d.pos-n)&mask], y=d.buffer[(d.pos-n-1)&mask];
            const float read=x+(y-x)*frac;
            d.low+=pole*(read-d.low);
            if(std::abs(d.low)<1e-18f)d.low=0;
            // HF damping yields a longer, less metallic low-mid tail.
            a[i]=d.feedback*(.17f*read+.83f*d.low);
            wetL+=signL[i]*read;wetR+=signR[i]*read;
        }
        // 8-way energy-preserving feedback matrix.
        for(int stride=1;stride<count;stride*=2)
            for(int base=0;base<count;base+=2*stride)
                for(int j=0;j<stride;++j) {
                    const float x=a[base+j],y=a[base+j+stride];
                    a[base+j]=x+y;a[base+j+stride]=x-y;
                }
        for(int i=0;i<count;++i){
            auto& d=lines[i];
            const float mid=.5f*(inL+inR),side=.5f*(inL-inR);
            const float injection=.31f*(signL[i]*mid+signR[i]*side);
            const float v=a[i]*scale+injection;
            d.buffer[d.pos]=std::abs(v)>1e-18f?v:0.f;
            d.pos=(d.pos+1)&mask;
        }
        wetL*=.35f;wetR*=.35f;
    }
};
}
