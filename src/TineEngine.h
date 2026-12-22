#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pure {
// Original tine synthesis: damped partials, velocity-dependent FM and stereo tremolo.
// No samples, heap allocation, locks or third-party sound data.
class TineEngine {
public:
    enum class Style { vintage, velvet, stage, suitcase, gospel, digital };
private:
    struct Voice {
        bool active{}, held{};
        int key{}, channel{}, style{};
        uint64_t age{};
        float phase{}, step{}, amp{}, env{}, bark{}, decay{}, release{}, transient{}, attack{};
    };
    std::array<Voice,48> voices{};
    std::array<bool,16> pedal{};
    std::array<float,2049> wave{};
    double rate=48000;
    uint64_t clock{};
    float lfo{}, gain=1, gainStep{};
    static float wrap(float x) noexcept {return x-std::floor(x);}
    float osc(float phase) const noexcept {
        float p=wrap(phase)*2048.f;
        int i=std::min(2047,int(p));
        return wave[i]+(p-i)*(wave[i+1]-wave[i]);
    }
public:
    void prepare(double hz) noexcept {
        rate=std::max(1.,hz);
        for(int i=0;i<=2048;++i) wave[i]=float(std::sin(i*6.283185307179586/2048));
        gainStep=float(1-std::exp(-1/(rate*.04)));
        panic();
    }
    void panic() noexcept { voices={}; pedal={}; clock=0; lfo=0; gain=1; }
    void setLevel(float level) noexcept { if(active()==0) gain=std::clamp(level,0.f,1.f); }
    int active() const noexcept {
        int n=0; for(auto& v:voices) n+=v.active; return n;
    }
    void midi(int status,int key,int value,Style style=Style::vintage) noexcept {
        int ch=status&15,type=status&240;
        if(value<0 || value>127) return;
        if(type==176) {
            if(key==64 || key==121) pedal[ch]=key==64 && value>=64;
            if(key==120 || key==123) {
                pedal[ch]=false;
                for(auto& v:voices) if(v.channel==ch) {
                    v.held=false; if(key==120) v={};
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
                if(!v.active) {slot=&v; break;}
                if((!v.held && slot->held) || (v.held==slot->held && v.age<slot->age)) slot=&v;
            }
            const int s=int(style);
            constexpr float seconds[]={2.8f,3.8f,2.3f,3.3f,2.4f,4.2f};
            constexpr float bite[]={.65f,.25f,1.15f,.55f,.92f,1.3f};
            const float vel=value/127.f, step=float(440*std::exp2((key-69)/12.)/rate);
            const float duration=seconds[s]*std::clamp(1.3f-(key-36)*.012f,.45f,1.6f);
            *slot={true,true,key,ch,s,++clock,0,step,.22f*std::pow(vel,1.25f),1,
                bite[s]*vel*vel,float(std::exp(-1/(rate*duration))),
                float(std::exp(-1/(rate*.065))),1,0};
        }
    }
    void render(float* l,float* r,int frames,float level=1.f) noexcept {
        level=std::clamp(level,0.f,1.f);
        if(active()==0) { gain=level; return; }
        constexpr float depths[]={.06f,.12f,.02f,.55f,.16f,.24f};
        constexpr float overtones[]={.16f,.08f,.24f,.12f,.22f,.32f};
        const float transientDecay=float(std::exp(-1/(rate*.16)));
        const float attackStep=float(1/(rate*.003));
        for(int i=0;i<frames;++i) {
            gain+=gainStep*(level-gain);
            lfo=wrap(lfo+float(4.8/rate));
            const float trem=osc(lfo);
            float a=0,b=0;
            for(auto& v:voices) {
                if(!v.active) continue;
                const bool held=v.held || pedal[v.channel];
                v.env*=held ? v.decay : v.release;
                if(v.env<.0001f) {v={};continue;}
                v.attack=std::min(1.f,v.attack+attackStep);
                v.transient*=transientDecay;
                v.phase=wrap(v.phase+v.step);
                const int s=v.style;
                const float p=v.phase;
                // Reduce high-register modulation to avoid excessive folded harmonics.
                const float fm= v.step*8<.45f ? v.bark*(.025f+.13f*v.transient)*osc(2*p) : 0.f;
                const float second=v.step*2<.45f ? overtones[s]*osc(2*p) : 0.f;
                const float bell=v.step*5<.45f ? (.06f+.14f*v.bark)*v.transient*osc(5*p) : 0.f;
                const float raw=osc(p+fm)+second+bell;
                const float out=raw/(1+.12f*std::abs(raw))*v.amp*v.env*v.attack;
                const float pan=depths[s]*trem;
                a+=out*(1+pan);b+=out*(1-pan);
            }
            l[i]+=gain*a/(1+.65f*std::abs(a));
            r[i]+=gain*b/(1+.65f*std::abs(b));
        }
    }
};
}
