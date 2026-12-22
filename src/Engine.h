#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace pure {
struct Sample {
    int root, layer;
    double rate;
    std::vector<float> left, right;
    enum class Kind { attack, release, harmonic, pedal, bowed } kind=Kind::attack;
    // Independent 256-frame scales preserve quiet decays with two bytes per channel.
    struct Block {
        float scale{};
        int16_t data[2][256]{};
    };
    std::vector<Block> blocks;
    size_t frames{};
    int loopStart{},loopEnd{}; // optional upright sustain loop, in source frames
    void compact() {
        frames=left.size();
        blocks.resize((frames+255)/256);
        for (size_t start=0; start<frames; start+=256) {
            auto& b=blocks[start/256];
            auto end=std::min(frames,start+256);
            float peak=1e-12f;
            for (size_t i=start;i<end;++i)
                peak=std::max({peak,std::abs(left[i]),std::abs(right[i])});
            b.scale=peak/32767;
            for (size_t i=start;i<end;++i) {
                b.data[0][i-start]=int16_t(std::round(left[i]/b.scale));
                b.data[1][i-start]=int16_t(std::round(right[i]/b.scale));
            }
        }
        std::vector<float>().swap(left);
        std::vector<float>().swap(right);
    }
    // Four-point Catmull-Rom interpolation, with linear endpoints.
    float interpolate(double pos,int ch) const noexcept {
        if (pos>=size()-1) return 0;
        auto i=size_t(pos);
        float f=float(pos-i), b=at(i,ch), c=at(i+1,ch);
        if (!i || i+2>=size()) return b+f*(c-b);
        float a=at(i-1,ch), d=at(i+2,ch);
        return b+.5f*f*(c-a+f*(2*a-5*b+4*c-d+f*(3*(b-c)+d-a)));
    }
    size_t size() const noexcept { return blocks.empty() ? left.size() : frames; }
    float at(size_t i,int channel) const noexcept {
        if (blocks.empty()) return (channel ? right : left)[i];
        auto& b=blocks[i/256];
        return b.scale*b.data[channel][i%256];
    }
};

// Desks run from contrabass (0) through cello, viola and violin (3).
struct Arrangement {
    int first=0, last=3;
    float gain=0, rise=.002f, release=.15f, overlap=5;
    bool piano=true;
    float octave=0;
};

class Engine {
    struct Voice {
        const Sample* sample{};
        int key{}, channel{};
        bool held{}, releasing{};
        uint64_t age{};
        double pos{}, step{};
        float phase{}, increment{}, swell{};
        float gain{}, envelope{}, lastL{}, lastR{}, damping{};
        int velocity{};
        const Sample* neighbour{};
        float mix{}, primary=1, holdGain=1;
        float bowAttack{}, stringLevel=1;
        bool adjustable{}, upright{};
        float pianoLevel=1;
        double loopStart{}, loopEnd{}, overlap{};
    };
    std::array<Voice, 128> voices{};
    float wave[2049]{}, pad{}, padRate{}, swellRate{};
    bool pedals[16]{}, strings{};
    Arrangement mix;
    float blendTarget=1, pianoTarget=1;
    bool worship{};
    int depth[16]{}, pedalVariation[2]{};
    const Sample* noises[2][2]{};
    const Sample* sections[4][2][88]{};
    const Sample* zones[88][16]{};
    const Sample* uprightZones[88][2]{};
    bool uprightSelected{};
    const Sample* releases[88]{};
    const Sample* harmonics[88][3]{};
    bool acoustic{};
    float resonance=1;
    uint64_t time{};

    // Two octaves of damped string modes driven by the actual bridge signal.
    struct Mode { float cosine{},sine{},real{},imag{}; };
    Mode modes[24]{};
    float freeDecay{},mutedDecay{},coupling{};
    void ring(float* left,float* right,int frames) noexcept {
        if (!acoustic || strings || uprightSelected) return;
        if(pianoTarget==0) { for(auto& m:modes) m.real=m.imag=0; return; }
        int pressure=*std::max_element(depth,depth+16);
        bool open[24]{};
        for (const auto& v:voices)
            if (v.sample && v.held && v.sample->kind==Sample::Kind::attack)
                open[(v.key+24)%24]=true;
        float loss=mutedDecay+(freeDecay-mutedDecay)*std::min(1.f,pressure/64.f);
        for (int k=0;k<24;++k) {
            auto& m=modes[k];
            if (!pressure && !open[k] && std::abs(m.real)+std::abs(m.imag)<1e-8f) continue;
            float decayFactor=open[k] ? freeDecay : loss;
            float excitation=coupling*resonance*(open[k] ? 1.f : pressure/127.f);
            for (int i=0;i<frames;++i) {
                float re=m.real*m.cosine-m.imag*m.sine;
                m.imag=decayFactor*(m.real*m.sine+m.imag*m.cosine);
                m.real=decayFactor*re+(left[i]+right[i])*excitation;
                left[i]+=m.real*(k%2 ? .65f : 1.f);
                right[i]+=m.real*(k%2 ? 1.f : .65f);
            }
        }
    }

    // Use only free slots for mechanical noises and sympathetic strings.
    void extra(const Sample* sample,int key,int ch,float gain) noexcept {
        if (!sample) return;
        for (auto& v : voices) {
            if (v.sample) continue;
            v={sample,key,ch,false,false,++time};
            v.gain=gain;
            v.pianoLevel=pianoTarget;
            v.step=sample->rate/rate*std::exp2((key-sample->root)/12.);
            v.damping=decay;
            return;
        }
    }
    void damp(Voice& v) noexcept {
        if (!v.sample) return;
        if (v.sample->kind==Sample::Kind::bowed) { v.releasing=true; return; }
        if (v.sample->kind!=Sample::Kind::attack) return;
        if (v.upright) {v.releasing=true; return;}
        if (acoustic) {
            float fraction=std::min(1.f,depth[v.channel]/63.f);
            double seconds=(.035+.055*(108-v.key)/87.)*(1+7*fraction*fraction);
            v.damping=float(std::exp(-1/(rate*seconds)));
        }
        if (v.releasing) return;
        if (acoustic && v.key>=89) return;
        v.releasing=true;
        if (!acoustic) return;
        double seconds=v.pos/(v.step*rate);
        int layer=v.velocity<45 ? 0 : 1;
        extra(harmonics[v.key-21][layer],v.key,v.channel,
              float(resonance*v.gain*.68*std::exp(-seconds*.6)));
    }

    double rate = 48000;
    float attack{}, decay{}, smooth{}, volume{}, tailL{}, tailR{};

    void playSections(int key,int pitch,int ch,int velocity,float gain) noexcept {
        constexpr int edges[]={40,54,68};
        float dynamic=std::clamp((velocity-32)/80.f,0.f,1.f);
        for (int desk=mix.first;desk<=mix.last;++desk) {
            float part=1;
            if (desk>mix.first)
                part=std::min(part,.5f+.5f*(pitch-edges[desk-1])/mix.overlap);
            if (desk<mix.last)
                part=std::min(part,.5f+.5f*(edges[desk]-pitch)/mix.overlap);
            if (part<=0) continue;
            for (int layer=0;layer<2;++layer) {
                auto* s=sections[desk][layer][pitch-21];
                float weight=part*(layer ? dynamic : 1-dynamic);
                if (!s || weight<=0) continue;
                auto& v=acquire();
                // Keep the original note for key-up, including octave doublings.
                v={s,key,ch,true,false,++time};
                v.step=s->rate/rate*std::exp2((pitch-s->root)/12.);
                v.increment=float(2048*440*std::exp2((pitch-69)/12.)/rate);
                v.gain=.52f*gain*std::sqrt(weight*velocity/127.f);
                v.adjustable=worship;
                v.stringLevel=worship ? blendTarget : 1;
                v.bowAttack=float(1/(rate*mix.rise));
                v.damping=float(std::exp(-1/(rate*mix.release)));
                v.loopStart=.24*s->size();
                v.loopEnd=.74*s->size();
                v.overlap=.09*s->size();
            }
        }
    }

    Voice& acquire() noexcept {
        auto* best = &voices.front();
        for (auto& v : voices) {
            if (!v.sample) return v;
            auto priority = [](const Voice& x) { return x.sample->kind!=Sample::Kind::attack && x.sample->kind!=Sample::Kind::bowed ? -1 : x.releasing ? 0 : x.held ? 2 : 1; };
            if (priority(v) < priority(*best) ||
                (priority(v) == priority(*best) && v.age < best->age)) best = &v;
        }
        // Smooth the discontinuity without adding unbounded extra voices.
        tailL += best->lastL;
        tailR += best->lastR;
        return *best;
    }
public:
    void setBlend(bool enabled,float level) noexcept {
        worship=enabled;
        blendTarget=std::clamp(level,0.f,2.f);
    }
    void setPianoLevel(float level) noexcept { pianoTarget=std::clamp(level,0.f,1.f); }
    void arrange(Arrangement next) noexcept {
        if (mix.piano!=next.piano) for (auto& m:modes) m.real=m.imag=0;
        strings=!next.piano;
        mix=next;
    }
    void useStrings(bool enabled) noexcept {
        arrange(enabled ? Arrangement{0,3,1,.002f,.15f,5,false} : Arrangement{});
    }
    void selectUpright(bool enabled) noexcept {
        if(uprightSelected!=enabled)for(auto& m:modes)m.real=m.imag=0;
        uprightSelected=enabled;
    }
    void mapUpright(const std::vector<Sample>& samples) noexcept {
        for(auto& row:uprightZones)std::fill_n(row,2,nullptr);
        for(auto& s:samples){
            if(s.root<21||s.root>108||s.layer<1||s.layer>2||s.size()<2)continue;
            for(int key=21;key<=108;++key){
                auto& zone=uprightZones[key-21][s.layer-1];
                if(!zone||std::abs(key-s.root)<std::abs(key-zone->root))zone=&s;
            }
        }
    }
    void mapStrings(const std::vector<Sample>& samples) noexcept {
        for (auto& section:sections)
            for (auto& layer:section) std::fill_n(layer,88,nullptr);
        for (const auto& s:samples) {
            if (s.kind!=Sample::Kind::bowed || s.layer<0 || s.layer>=8 || s.size()<16) continue;
            auto& layer=sections[s.layer/2][s.layer%2];
            for (int i=0;i<88;++i)
                if (!layer[i] || std::abs(i+21-s.root)<std::abs(i+21-layer[i]->root)) layer[i]=&s;
        }
    }
    // The immutable bank must outlive playback. Call only while stopped.
    void prepare(const std::vector<Sample>& bank, double hz, float level) {
        rate = hz;
        freeDecay=float(std::exp(-1/(rate*.46)));
        mutedDecay=float(std::exp(-1/(rate*.026)));
        coupling=float(.38/rate);
        for (int k=0;k<24;++k) {
            double a=6.283185307179586*440*std::exp2((k+48-69)/12.)/rate;
            modes[k]={float(std::cos(a)),float(std::sin(a))};
        }
        acoustic=false;
        uprightSelected=false;
        std::fill_n(depth,16,0);
        for (auto& pair:noises) std::fill_n(pair,2,nullptr);
        std::fill_n(releases,88,nullptr);
        for (auto& row:harmonics) std::fill_n(row,3,nullptr);
        for (const auto& s:bank) {
            if (s.root<21 || s.root>108 || s.size()<2) continue;
            if (s.kind==Sample::Kind::pedal && s.layer>=0 && s.layer<4)
                noises[s.layer/2][s.layer%2]=&s;
            if (s.kind==Sample::Kind::release) {
                releases[s.root-21]=&s;
                acoustic=true;
            }
            if (s.kind==Sample::Kind::harmonic && s.layer>=1 && s.layer<=3) {
                for (int k=21;k<90;++k) {
                    auto& h=harmonics[k-21][s.layer-1];
                    if (std::abs(k-s.root)<=2 && (!h || std::abs(k-h->root)>std::abs(k-s.root))) h=&s;
                }
            }
        }
        pad=0;
        padRate=float(1-std::exp(-1/(hz*.04)));
        swellRate=float(1-std::exp(-1/(hz*.35)));
        for(int i=0;i<=2048;++i) wave[i]=float(std::sin(i*6.283185307179586/2048));
        voices = {};
        std::fill_n(pedals, 16, false);
        tailL = tailR = 0;
        volume = level;
        attack = float(1 / (.002 * hz));
        decay = float(std::exp(-1 / (.025 * hz)));
        smooth = float(1 - std::exp(-1 / (.004 * hz)));
        for (int n = 21; n <= 108; ++n)
            for (int l = 1; l <= 16; ++l) {
                auto& zone = zones[n-21][l-1];
                zone = nullptr;
                int best = 10000;
                for (const auto& s : bank) {
                    if (s.kind!=Sample::Kind::attack) continue;
                    int cost = 16 * std::abs(n-s.root) + std::abs(l-s.layer);
                    if (cost < best && s.size() >= 2 && s.left.size() == s.right.size()) {
                        zone = &s;
                        best = cost;
                    }
                }
            }
    }

    static int salamanderLayer(int velocity) noexcept {
        constexpr int ceilings[]={26,34,36,43,46,50,56,64,72,80,88,96,104,112,120};
        return int(std::lower_bound(std::begin(ceilings),std::end(ceilings),velocity)-ceilings);
    }
    void setResonance(float amount) noexcept { resonance=amount; }
    bool hasReleases() const noexcept { return acoustic; }

    void midi(int status, int key, int value) noexcept {
        int ch = status & 15, type = status & 240;
        if (value < 0 || value > 127) return;
        if (type == 176) {
            if (key == 64 || key == 121) {
                bool wasDown=pedals[ch];
                depth[ch]=key==64 ? value : 0;
                pedals[ch]=depth[ch]>=64;
                if (!strings && !uprightSelected && key==64 && wasDown!=pedals[ch]) {
                    int down=pedals[ch] ? 1 : 0;
                    int variant=pedalVariation[down];
                    pedalVariation[down]^=1;
                    extra(noises[down][variant],60,ch,.032f);
                }
                for (auto& v:voices) {
                    if (!v.sample || v.channel!=ch || v.held) continue;
                    if (!pedals[ch] || v.sample->kind==Sample::Kind::bowed) damp(v);
                    else if (!wasDown && acoustic && !v.upright && v.releasing &&
                             v.sample->kind==Sample::Kind::attack && v.envelope>.025f) {
                        // Recapture the remaining energy without restarting the attack.
                        v.holdGain=v.envelope;
                        v.releasing=false;
                    }
                }
            } else if (key == 123 || key == 120) {
                for (auto& v : voices)
                    if (v.channel == ch) {
                        v.held = false;
                        v.releasing = true;
                        if (key == 120) v = {};
                    }
            }
            return;
        }
        if (key < 21 || key > 108) return;
        if (type == 128 || (type == 144 && !value)) {
            for (auto& v : voices)
                if (v.key == key && v.channel == ch && v.held) {
                    v.held = false;
                    if (acoustic && !v.upright && v.sample->kind==Sample::Kind::attack)
                        extra(releases[key-21],key,ch,.018f*v.gain*float(std::exp(-.23*v.pos/(v.step*rate))));
                    if (!pedals[ch] || v.sample->kind==Sample::Kind::bowed) damp(v);
                }
        } else if (type == 144) {
            if (mix.gain>0) {
                playSections(key,key,ch,value,mix.gain);
                if (mix.octave>0 && key>=36 && key<=84) {
                    int doubled=key<60 ? key+12 : key-12;
                    playSections(key,doubled,ch,value,mix.gain*mix.octave);
                }
                if (!mix.piano) return;
            }
            if(uprightSelected) {
                const int layer=value>80 ? 1 : 0;
                const auto* s=uprightZones[key-21][layer];
                if(!s)return;
                auto& v=acquire();
                v={s,key,ch,true,false,++time};
                v.upright=true;v.velocity=value;v.pianoLevel=pianoTarget;
                v.step=s->rate/rate*std::exp2((key-s->root)/12.);
                v.increment=float(2048*440*std::exp2((key-69)/12.)/rate);
                v.gain=.34f*std::sqrt(value/127.f);
                v.damping=float(std::exp(-1/(rate*.105)));
                if(s->loopStart>0 && s->loopEnd>s->loopStart+256 && size_t(s->loopEnd)<s->size()-1){
                    v.loopStart=s->loopStart;v.loopEnd=s->loopEnd;v.overlap=128;
                }
                return;
            }
            int index=acoustic ? salamanderLayer(value) : value/8;
            auto* s = zones[key-21][index];
            if (!s) return;
            auto& v = acquire();
            v = {s, key, ch, true, false, ++time};
            v.velocity=value;v.pianoLevel=pianoTarget;
            if (acoustic) {
                // Crossfade within two velocity steps on each side of a boundary.
                int adjacent=salamanderLayer(std::min(127,value+2));
                if (adjacent==index) adjacent=salamanderLayer(std::max(1,value-2));
                auto* other=zones[key-21][adjacent];
                if (other && other!=s && other->root==s->root && other->rate==s->rate) {
                    int direction=adjacent>index ? 1 : -1;
                    float weight=salamanderLayer(value+direction)==index ? .125f : .375f;
                    v.neighbour=other;
                    v.mix=std::sqrt(weight);
                    v.primary=std::sqrt(1-weight);
                }
            }
            v.increment = float(2048*440*std::exp2((key-69)/12.)/rate);
            v.step = s->rate / rate * std::exp2((key-s->root)/12.0);
            v.damping=acoustic ? float(std::exp(-1/(rate*(.035+.055*(108-key)/87.)))) : decay;
            v.gain = acoustic ? .38f*std::sqrt(value/127.f) : .18f*value/127.f;
            if (acoustic) {
                // Open dampers allow octave and twelfth partials to excite other strings.
                int layer=2;
                if (pedals[ch]) extra(harmonics[key-21][layer],key,ch,resonance*v.gain*.85f);
                else for (const auto& other:voices) {
                    if (!other.held || other.upright || other.channel!=ch || other.sample->kind!=Sample::Kind::attack) continue;
                    int interval=std::abs(key-other.key);
                    if (interval==12 || interval==19 || interval==24) {
                        extra(harmonics[other.key-21][layer],other.key,ch,resonance*v.gain*.4f);
                        break;
                    }
                }
            }
        }
    }

    void panic() noexcept {
        voices={};
        for (auto& m:modes) m.real=m.imag=0;
        std::fill_n(depth,16,0);
        tailL=tailR=0;
        std::fill_n(pedals,16,false);
    }

    int active() const noexcept {
        return int(std::count_if(voices.begin(), voices.end(), [](auto& v){ return v.sample; }));
    }

    void render(float* left, float* right, int frames, float target, float padTarget=0) noexcept {
        for (int i = 0; i < frames; ++i) {
            left[i] = tailL;
            right[i] = tailR;
            tailL *= .97f;
            tailR *= .97f;
        }
        // Traverse each active sample contiguously. Skip idle slots once per segment.
        for (auto& v : voices) {
            if (!v.sample) continue;
            const auto& s = *v.sample;
            float blend=pad;
            for (int i = 0; i < frames; ++i) {
                if (v.pos >= s.size()-1) { v = {}; break; }
                if (v.loopEnd && v.pos>=v.loopEnd) v.pos-=v.loopEnd-v.loopStart-v.overlap;
                v.envelope = v.releasing ? v.envelope * v.damping : std::min(v.holdGain, v.envelope+(v.bowAttack>0 ? v.bowAttack : attack));
                if (v.releasing && v.envelope < .00001f) { v = {}; break; }
                if (v.adjustable) v.stringLevel+=padRate*(blendTarget-v.stringLevel);
                if(s.kind!=Sample::Kind::bowed) v.pianoLevel+=padRate*(pianoTarget-v.pianoLevel);
                auto read = [&](int channel) {
                    float x=s.interpolate(v.pos,channel);
                    if (v.neighbour)
                        x=v.primary*x+v.mix*v.neighbour->interpolate(v.pos,channel);
                    if (v.loopEnd && v.pos>v.loopEnd-v.overlap) {
                        double offset=v.pos-v.loopEnd+v.overlap;
                        float t=float(offset/v.overlap);
                        x=std::sqrt(1-t)*x+std::sqrt(t)*s.interpolate(v.loopStart+offset,channel);
                    }
                    return x*v.gain*v.envelope*v.stringLevel*v.pianoLevel;
                };
                blend+=padRate*(padTarget-blend);
                v.swell+=swellRate*(1-v.swell);
                auto oscillator=[&](float index){
                    int k=int(index);
                    return wave[k]+(index-k)*(wave[k+1]-wave[k]);
                };
                float amount=s.kind==Sample::Kind::bowed ? .05f*v.gain*v.envelope*v.swell*blend : s.kind==Sample::Kind::attack ?
                    (acoustic ? .085f : .32f)*v.gain*v.envelope*v.swell*blend : 0.f;
                float a=oscillator(v.phase);
                float b=oscillator(v.phase<1024 ? v.phase*2 : v.phase*2-2048);
                v.phase+=v.increment;
                if(v.phase>=2048) v.phase=std::fmod(v.phase,2048.f);
                left[i] += v.lastL = read(0)+amount*v.pianoLevel*v.stringLevel*(a+.23f*b);
                right[i] += v.lastR = read(1)+amount*v.pianoLevel*v.stringLevel*(a-.23f*b);
                v.pos += v.step;
            }
        }
        ring(left,right,frames);
        for (int i = 0; i < frames; ++i) {
            pad+=padRate*(padTarget-pad);
            volume += smooth * (target-volume);
            left[i] *= volume;
            right[i] *= volume;
        }
    }
};
}
