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
    enum class Kind { attack, release, harmonic } kind=Kind::attack;
    // Independent 256-frame scales preserve quiet decays with two bytes per channel.
    struct Block {
        float scale{};
        int16_t data[2][256]{};
    };
    std::vector<Block> blocks;
    size_t frames{};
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
    size_t size() const noexcept { return blocks.empty() ? left.size() : frames; }
    float at(size_t i,int channel) const noexcept {
        if (blocks.empty()) return (channel ? right : left)[i];
        auto& b=blocks[i/256];
        return b.scale*b.data[channel][i%256];
    }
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
    };
    std::array<Voice, 128> voices{};
    float wave[2049]{}, pad{}, padRate{}, swellRate{};
    bool pedals[16]{};
    const Sample* zones[88][16]{};
    const Sample* releases[88]{};
    const Sample* harmonics[88][3]{};
    bool acoustic{};
    float resonance=1;
    uint64_t time{};

    // Use only free slots for mechanical noises and sympathetic strings.
    void extra(const Sample* sample,int key,int ch,float gain) noexcept {
        if (!sample) return;
        for (auto& v : voices) {
            if (v.sample) continue;
            v={sample,key,ch,false,false,++time};
            v.gain=gain;
            v.step=sample->rate/rate*std::exp2((key-sample->root)/12.);
            v.damping=decay;
            return;
        }
    }
    void damp(Voice& v) noexcept {
        if (!v.sample || v.releasing || v.sample->kind!=Sample::Kind::attack) return;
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

    Voice& acquire() noexcept {
        auto* best = &voices.front();
        for (auto& v : voices) {
            if (!v.sample) return v;
            auto priority = [](const Voice& x) { return x.sample->kind!=Sample::Kind::attack ? -1 : x.releasing ? 0 : x.held ? 2 : 1; };
            if (priority(v) < priority(*best) ||
                (priority(v) == priority(*best) && v.age < best->age)) best = &v;
        }
        // Smooth the discontinuity without adding unbounded extra voices.
        tailL += best->lastL;
        tailR += best->lastR;
        return *best;
    }
public:
    // The immutable bank must outlive playback. Call only while stopped.
    void prepare(const std::vector<Sample>& bank, double hz, float level) {
        rate = hz;
        acoustic=false;
        std::fill_n(releases,88,nullptr);
        for (auto& row:harmonics) std::fill_n(row,3,nullptr);
        for (const auto& s:bank) {
            if (s.root<21 || s.root>108 || s.size()<2) continue;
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
                pedals[ch] = key == 64 && value >= 64;
                if (!pedals[ch])
                    for (auto& v : voices)
                        if (v.channel == ch && !v.held) damp(v);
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
                    if (acoustic)
                        extra(releases[key-21],key,ch,.018f*v.gain*float(std::exp(-.23*v.pos/(v.step*rate))));
                    if (!pedals[ch]) damp(v);
                }
        } else if (type == 144) {
            auto* s = zones[key-21][acoustic ? salamanderLayer(value) : value/8];
            if (!s) return;
            auto& v = acquire();
            v = {s, key, ch, true, false, ++time};
            v.velocity=value;
            v.increment = float(2048*440*std::exp2((key-69)/12.)/rate);
            v.step = s->rate / rate * std::exp2((key-s->root)/12.0);
            v.damping=acoustic ? float(std::exp(-1/(rate*(.035+.055*(108-key)/87.)))) : decay;
            v.gain = acoustic ? .38f*std::sqrt(value/127.f) : .18f*value/127.f;
            if (acoustic) {
                // Open dampers allow octave and twelfth partials to excite other strings.
                int layer=2;
                if (pedals[ch]) extra(harmonics[key-21][layer],key,ch,resonance*v.gain*.85f);
                else for (const auto& other:voices) {
                    if (!other.held || other.channel!=ch) continue;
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
                auto p = size_t(v.pos);
                float f = float(v.pos-p);
                v.envelope = v.releasing ? v.envelope * v.damping : std::min(1.f, v.envelope+attack);
                if (v.releasing && v.envelope < .00001f) { v = {}; break; }
                auto read = [&](int channel) {
                    float x=s.at(p,channel);
                    return (x + f*(s.at(p+1,channel)-x)) * v.gain * v.envelope;
                };
                blend+=padRate*(padTarget-blend);
                v.swell+=swellRate*(1-v.swell);
                auto oscillator=[&](float index){
                    int k=int(index);
                    return wave[k]+(index-k)*(wave[k+1]-wave[k]);
                };
                float amount=s.kind==Sample::Kind::attack ?
                    (acoustic ? .085f : .32f)*v.gain*v.envelope*v.swell*blend : 0.f;
                float a=oscillator(v.phase);
                float b=oscillator(v.phase<1024 ? v.phase*2 : v.phase*2-2048);
                v.phase+=v.increment;
                if(v.phase>=2048) v.phase=std::fmod(v.phase,2048.f);
                left[i] += v.lastL = read(0)+amount*(a+.23f*b);
                right[i] += v.lastR = read(1)+amount*(a-.23f*b);
                v.pos += v.step;
            }
        }
        for (int i = 0; i < frames; ++i) {
            pad+=padRate*(padTarget-pad);
            volume += smooth * (target-volume);
            left[i] *= volume;
            right[i] *= volume;
        }
    }
};
}
