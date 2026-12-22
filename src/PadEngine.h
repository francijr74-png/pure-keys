#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pure {
class PadEngine {
public:
    enum class Style { glory, heaven, presence, majesty, eternal };
private:
    struct Voice {
        bool active{}, held{};
        int key{}, channel{};
        uint64_t age{};
        float phase{}, drift{}, step{}, env{}, velocity{};
        Style style{};
    };
    std::array<Voice,64> voices{};
    std::array<float,2049> wave{};
    std::array<bool,16> pedal{};
    double rate=48000;
    uint64_t clock{};
    float gain{};
    static float wrap(float x) noexcept { return x-std::floor(x); }
    float osc(float phase) const noexcept {
        float p=wrap(phase)*2048.f;
        int i=std::min(2047,int(p));
        return wave[i]+(p-i)*(wave[i+1]-wave[i]);
    }
public:
    void prepare(double hz) noexcept {
        rate=std::max(1.,hz);
        for(int i=0;i<=2048;++i) wave[i]=float(std::sin(i*6.283185307179586/2048));
        panic();
    }
    void panic() noexcept { voices={}; pedal={}; gain=0; clock=0; }
    void midi(int status,int key,int value,Style style=Style::glory) noexcept {
        int ch=status&15, type=status&240;
        if(value<0 || value>127) return;
        if(type==176) {
            if(key==64 || key==121) pedal[ch]=key==64 && value>=64;
            if(key==120 || key==123) {
                pedal[ch]=false;
                for(auto& v:voices) if(v.channel==ch) {
                    v.held=false;
                    if(key==120) v={};
                }
            }
            return;
        }
        if(key<21 || key>108) return;
        if(type==128 || (type==144 && !value)) {
            for(auto& v:voices) if(v.active && v.key==key && v.channel==ch) v.held=false;
        } else if(type==144) {
            Voice* slot=&voices[0];
            for(auto& v:voices) {
                if(!v.active) { slot=&v; break; }
                if((!v.held && slot->held) || (v.held==slot->held && v.age<slot->age)) slot=&v;
            }
            *slot={true,true,key,ch,++clock,0.f,0.f,float(440*std::exp2((key-69)/12.)/rate),0.f,std::sqrt(value/127.f),style};
        }
    }
    // Additive stereo output; fixed storage, no allocations or locks in render.
    void render(float* l,float* r,int frames,float level) noexcept {
        constexpr float rise[]={.26f,.55f,.65f,.35f,.95f};
        constexpr float fall[]={1.4f,2.1f,1.7f,2.4f,3.f};
        constexpr float octave[]={.22f,.42f,.10f,.25f,.32f};
        constexpr float fifth[]={.10f,.18f,.04f,.20f,.16f};
        float smooth=float(1-std::exp(-1/(rate*.04)));
        level=std::clamp(level,0.f,1.f);
        for(int i=0;i<frames;++i) {
            gain+=smooth*(level-gain);
            float a=0,b=0;
            for(auto& v:voices) {
                if(!v.active) continue;
                int s=int(v.style);
                bool held=v.held || pedal[v.channel];
                v.env=std::clamp(v.env+float(held ? 1/(rate*rise[s]) : -1/(rate*fall[s])),0.f,1.f);
                if(!held && v.env<=0) { v={}; continue; }
                v.phase=wrap(v.phase+v.step);
                v.drift=wrap(v.drift+float((.12+.04*s)/rate));
                float mod=osc(v.drift);
                float p=v.phase;
                float core=osc(p);
                float upper=v.step*2<.45f ? octave[s]*osc(2*p) : 0.f;
                float harmonic=v.step*3<.45f ? fifth[s]*osc(3*p) : 0.f;
                float width=.035f+.015f*s;
                float amp=.085f*v.env*v.velocity;
                a+=amp*(core+upper+harmonic+.35f*osc(p+width*mod));
                b+=amp*(core+upper+harmonic+.35f*osc(p-width*mod));
            }
            l[i]+=gain*a/(1+.9f*std::abs(a)); r[i]+=gain*b/(1+.9f*std::abs(b));
        }
    }
};
}
