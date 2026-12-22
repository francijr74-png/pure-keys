#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "PadSpace.h"

namespace pure {
// Original, note-following worship pads. Three band-limited wave layers per
// style and key; all tables are prepared off the audio thread.
class PadEngine {
public:
    enum class Style { glory, heaven, presence, majesty, eternal };
private:
    static constexpr int size=512, keys=88, styles=5;
    using Table=std::array<float,size+1>;
    struct Timbre {
        float attack, release, detune, motionHz, motion, layer, ratio, loudness, space, halo, haloRatio, air, cutoff;
    };
    static constexpr Timbre timbres[styles]={
        {.43f,1.10f,.0048f,.11f,.14f,.46f,1.f,.095f,.66f,.22f,1.f,.014f,1050.f}, // velvet analog
        {.90f,1.60f,.0031f,.19f,.25f,.45f,2.f,.088f,.91f,.27f,4.f,.022f,3800.f}, // luminous glass
        {.75f,1.35f,.0023f,.29f,.20f,.63f,1.f,.086f,.77f,.28f,2.f,.042f,2300.f}, // breath/choir
        {.50f,1.30f,.0062f,.09f,.19f,.48f,1.f,.090f,.75f,.39f,2.f,.017f,1750.f}, // cinematic ensemble
        {1.15f,1.90f,.0037f,.065f,.32f,.38f,.5f,.089f,.94f,.40f,2.f,.035f,1250.f} // evolving cloud
    };
    struct Voice {
        bool active{}, held{};
        int key{}, channel{}, style{};
        uint64_t age{};
        float phase{}, left{}, right{}, drift{}, step{}, stepL{}, stepR{}, driftStep{};
        float env{}, velocity{}, attackStep{}, releaseStep{};
        float haloL{}, haloR{}, filterL{}, filterR{}, airLow{}, airHigh{};
        uint32_t noise{1};
    };
    std::array<Voice,64> voices{};
    std::array<std::array<std::array<Table,3>,keys>,styles> waves{};
    Table sine{};
    double rate=48000;
    uint64_t clock{};
    float gain{}, gainSmooth{}, airSlow{}, airFast{}, dcPole{}, dcL{}, dcR{};
    std::array<float,styles> filterPole{};
    PadSpace room;
    static float wrap(float x) noexcept { return x-std::floor(x); }
    static float read(const Table& t,float phase) noexcept {
        float p=phase*size;
        const int i=std::min(size-1,int(p));
        return t[i]+(p-i)*(t[i+1]-t[i]);
    }
    static float formant(float hz,float center,float width) noexcept {
        float d=(hz-center)/width;
        return std::exp(-.5f*d*d);
    }
    static float harmonic(int s,int layer,int h,float hz) noexcept {
        const float n=float(h);
        if(layer==2) {
            // A quiet, separately detuned halo wraps the core rather than another loud saw.
            switch(s) {
                case 0: return h==1?1.f:h==3?.10f:0.f;
                case 1: return h==1?1.f:h==2?.16f:h==3?.04f:0.f;
                case 2: return h==1?.72f:h==2?.38f:h==3?.13f:0.f;
                case 3: return 1.f/std::pow(n,1.8f);
                default: return h==1?1.f:h==2?.22f:0.f;
            }
        }
        switch(s) {
            case 0: // Analog warmth: rounded, gently detuned saw/triangle.
                if(layer==0) return h==1 ? 1.f : .52f/std::pow(n,1.85f);
                return h%2 ? 1.f/(n*n) : .08f/(n*n);
            case 1: // Celestial shimmer: fundamental plus a glassy octave layer.
                if(layer==0) return h==1 ? 1.f : h==2 ? .28f : .035f/n;
                return h==1 ? .85f : h==2 ? .52f : h==3 ? .22f : h==4 ? .18f : .018f/n;
            case 2: { // Vocal synthesis: vowel-like formants follow actual pitch.
                const float a=formant(hz,layer==0?510.f:700.f,225.f);
                const float b=formant(hz,layer==0?1050.f:1400.f,380.f);
                const float c=formant(hz,2450.f,490.f);
                return (h==1?.38f:0.f)+(.85f*a+.37f*b+.045f*c)/std::sqrt(n);
            }
            case 3: // Anthem: broad, band-limited bowed/saw ensemble.
                return (layer==0 ? 1.f : (h%2 ? .95f : .55f))/std::pow(n,layer==0?1.40f:1.65f);
            default: // Dark, spacious bed with restrained upper harmonics.
                if(layer==0) return h==1?1.f:h==2?.08f:h==3?.035f:0.f;
                return h==1?1.f:h==2?.12f:h==3?.025f:0.f;
        }
    }
    void buildTable(Table& table,int style,int layer,float hz) noexcept {
        table.fill(0.f);
        // Leave room for stereo detuning; cap harmonics above Nyquist.
        const int limit=std::clamp(int(rate*.43/hz),0,24);
        for(int h=1;h<=limit;++h) {
            const float weight=harmonic(style,layer,h,h*hz);
            // Slightly different phase for the vocal and shimmer overtones.
            const int offset=(style==1 || style==2) && h>1 ? (h*37)%size : 0;
            for(int i=0;i<size;++i)
                table[i]+=weight*sine[(i*h+offset)%size];
        }
        // Normalize energy (not peak) for consistent perceived pad levels.
        // Leave a silent table silent at extreme registers.
        float power=0;
        for(int i=0;i<size;++i) power+=table[i]*table[i];
        const float rms=std::sqrt(power/size);
        if(rms>.0001f) for(int i=0;i<size;++i) table[i]*=.57f/rms;
        table[size]=table[0];
    }
public:
    void prepare(double hz) noexcept {
        rate=std::max(1.,hz);
        for(int i=0;i<=size;++i) sine[i]=float(std::sin(i*6.283185307179586/size));
        gainSmooth=float(1-std::exp(-1/(rate*.045)));
        airSlow=float(1-std::exp(-6.28318530718*420/rate));
        airFast=float(1-std::exp(-6.28318530718*2900/rate));
        dcPole=float(1-std::exp(-6.28318530718*72/rate));
        for(int s=0;s<styles;++s)filterPole[s]=float(1-std::exp(-6.28318530718*timbres[s].cutoff/rate));
        for(int s=0;s<styles;++s) for(int key=0;key<keys;++key) {
            const float f=float(440*std::exp2((key+21-69)/12.));
            buildTable(waves[s][key][0],s,0,f);
            buildTable(waves[s][key][1],s,1,f*timbres[s].ratio);
            buildTable(waves[s][key][2],s,2,f*timbres[s].haloRatio);
        }
        room.prepare(rate);
        panic();
    }
    void panic() noexcept {voices={};gain=0;clock=0;dcL=dcR=0;room.reset();}
    int active() const noexcept {
        int n=0;for(const auto& v:voices)n+=v.active;return n;
    }
    void midi(int status,int key,int value,Style style=Style::glory) noexcept {
        int ch=status&15,type=status&240;
        if(value<0||value>127) return;
        if(type==176) {
            // Pads follow physical key releases, not piano sustain pedal.
            if(key==120||key==123) {
                for(auto& v:voices) if(v.channel==ch) {
                    v.held=false;if(key==120)v={};
                }
                if(key==120 && active()==0)room.reset();
            }
            return;
        }
        if(key<21||key>108) return;
        if(type==128||(type==144&&!value)) {
            for(auto& v:voices) if(v.active&&v.key==key&&v.channel==ch)v.held=false;
        } else if(type==144) {
            // Retrigger the existing pitch instead of accumulating overlapping pad voices.
            const int s=std::clamp(int(style),0,styles-1);
            for(auto& v:voices) if(v.active && v.key==key && v.channel==ch && v.style==s) {
                v.held=true; v.age=++clock;
                v.velocity=std::sqrt(value/127.f)*((s==4 && key<36)? .5f:1.f);
                return;
            }
            Voice* slot=&voices[0];
            for(auto& v:voices) {
                if(!v.active){slot=&v;break;}
                if((!v.held&&slot->held)||(v.held==slot->held&&
                    (v.env<slot->env||(v.env==slot->env&&v.age<slot->age))))slot=&v;
            }
            const auto& t=timbres[s];
            const float step=float(440*std::exp2((key-69)/12.)/rate);
            // Reduce octave reinforcement on the very bottom notes.
            const float phase=float((key*17+int(clock%31))%97)/97.f;
            const float lowGuard=(s==4 && key<36)? .5f:1.f;
            *slot={true,true,key,ch,s,++clock,phase,phase,wrap(phase+.23f),phase,
                step,step*t.ratio*(1-t.detune),step*t.ratio*(1+t.detune),
                float(t.motionHz/rate),0,
                std::sqrt(value/127.f)*lowGuard,float(1/(rate*t.attack)),float(1/(rate*t.release))};
            slot->haloL=wrap(phase+.31f);slot->haloR=wrap(phase+.73f);
            slot->noise=uint32_t(clock*2654435761u)^uint32_t(key*13579+ch+1);
            if(!slot->noise)slot->noise=1;
        }
    }
    // Adds to the already rendered keyboard audio. No file access or allocation.
    void render(float* l,float* r,int frames,float level) noexcept {
        level=std::clamp(level,0.f,1.f);
        if(active()==0 && !room.active()) { gain=level;dcL=dcR=0; return; }
        for(int i=0;i<frames;++i) {
            gain+=gainSmooth*(level-gain);
            float a=0,b=0,sendL=0,sendR=0;
            for(auto& v:voices) {
                if(!v.active) continue;
                const auto& t=timbres[v.style];
                const bool held=v.held;
                v.env=std::clamp(v.env+(held?v.attackStep:-v.releaseStep),0.f,1.f);
                if(!held&&v.env<=0){v={};continue;}
                if(gain<.00001f) continue; // no oscillator or new room input when pad is muted
                const float env=v.env*v.env*(3-2*v.env);
                v.drift=wrap(v.drift+v.driftStep);
                const float motion=read(sine,v.drift)*t.motion;
                v.phase=wrap(v.phase+v.step);
                v.left=wrap(v.left+v.stepL*(1+.0012f*motion));
                v.right=wrap(v.right+v.stepR*(1-.0012f*motion));
                const auto& w=waves[v.style][v.key-21];
                const float dry=read(w[0],v.phase);
                // Shimmer blooms after the fundamental; the other styles maintain their layer.
                const float blend=t.layer*(v.style==1 ? .18f+.82f*env : 1.f);
                const float amp=t.loudness*env*v.velocity;
                const float pulse=read(sine,wrap(v.drift+.25f));
                v.haloL=wrap(v.haloL+v.step*t.haloRatio*(1-.0022f+.0008f*pulse));
                v.haloR=wrap(v.haloR+v.step*t.haloRatio*(1+.0022f-.0008f*pulse));
                const float bloom=t.halo*env*(.72f+.28f*pulse);
                // Band-limited breath, not an audible hiss or a sampled commercial pad.
                v.noise^=v.noise<<13;v.noise^=v.noise>>17;v.noise^=v.noise<<5;
                const float white=float(v.noise>>8)*(1.f/8388608.f)-1.f;
                v.airLow+=airSlow*(white-v.airLow);
                v.airHigh+=airFast*(white-v.airHigh);
                const float breath=t.air*(v.airHigh-v.airLow)*(1+.5f*motion);
                const float x=dry+blend*(1+motion)*read(w[1],v.left)+bloom*read(w[2],v.haloL)+breath;
                const float y=dry+blend*(1-motion)*read(w[1],v.right)+bloom*read(w[2],v.haloR)-breath*.63f;
                const float pole=std::min(.98f,filterPole[v.style]*(.8f+.2f*env+.12f*pulse));
                v.filterL+=pole*(x-v.filterL);v.filterR+=pole*(y-v.filterR);
                const float direct=1.f-.46f*t.space;
                a+=amp*direct*v.filterL;b+=amp*direct*v.filterR;
                sendL+=amp*t.space*(v.filterL+.27f*bloom*read(w[2],v.haloR));
                sendR+=amp*t.space*(v.filterR+.27f*bloom*read(w[2],v.haloL));
            }
            float wetL=0,wetR=0;
            room.process(sendL,sendR,wetL,wetR);
            a+=wetL;b+=wetR;
            // Keep the low end free for piano, bass and kick, especially on large chords.
            dcL+=dcPole*(a-dcL);dcR+=dcPole*(b-dcR);a-=dcL;b-=dcR;
            // Soft-bound the pad bus, independently of piano/EP transients.
            l[i]+=gain*a/(1+.85f*std::abs(a));r[i]+=gain*b/(1+.85f*std::abs(b));
        }
    }
};
}
