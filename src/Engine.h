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
};

class Engine {
    struct Voice {
        const Sample* sample{};
        int key{}, channel{};
        bool held{}, releasing{};
        uint64_t age{};
        double pos{}, step{};
        float phase{}, increment{}, swell{};
        float gain{}, envelope{}, lastL{}, lastR{};
    };
    std::array<Voice, 128> voices{};
    float wave[2049]{}, pad{}, padRate{}, swellRate{};
    bool pedals[16]{};
    const Sample* zones[88][16]{};
    uint64_t time{};
    double rate = 48000;
    float attack{}, decay{}, smooth{}, volume{}, tailL{}, tailR{};

    Voice& acquire() noexcept {
        auto* best = &voices.front();
        for (auto& v : voices) {
            if (!v.sample) return v;
            auto priority = [](const Voice& x) { return x.releasing ? 0 : x.held ? 2 : 1; };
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
                    int cost = 16 * std::abs(n-s.root) + std::abs(l-s.layer);
                    if (cost < best && s.left.size() >= 2 && s.left.size() == s.right.size()) {
                        zone = &s;
                        best = cost;
                    }
                }
            }
    }

    void midi(int status, int key, int value) noexcept {
        int ch = status & 15, type = status & 240;
        if (value < 0 || value > 127) return;
        if (type == 176) {
            if (key == 64 || key == 121) {
                pedals[ch] = key == 64 && value >= 64;
                if (!pedals[ch])
                    for (auto& v : voices)
                        if (v.channel == ch && !v.held) v.releasing = true;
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
                    v.releasing = !pedals[ch];
                }
        } else if (type == 144) {
            auto* s = zones[key-21][value/8];
            if (!s) return;
            auto& v = acquire();
            v = {s, key, ch, true, false, ++time};
            v.increment = float(2048*440*std::exp2((key-69)/12.)/rate);
            v.step = s->rate / rate * std::exp2((key-s->root)/12.0);
            v.gain = .18f * value / 127.f;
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
                if (v.pos >= s.left.size()-1) { v = {}; break; }
                auto p = size_t(v.pos);
                float f = float(v.pos-p);
                v.envelope = v.releasing ? v.envelope * decay : std::min(1.f, v.envelope+attack);
                if (v.releasing && v.envelope < .00001f) { v = {}; break; }
                auto read = [&](const auto& a) {
                    return (a[p] + f*(a[p+1]-a[p])) * v.gain * v.envelope;
                };
                blend+=padRate*(padTarget-blend);
                v.swell+=swellRate*(1-v.swell);
                auto oscillator=[&](float index){
                    int k=int(index);
                    return wave[k]+(index-k)*(wave[k+1]-wave[k]);
                };
                float amount=.32f*v.gain*v.envelope*v.swell*blend;
                float a=oscillator(v.phase);
                float b=oscillator(v.phase<1024 ? v.phase*2 : v.phase*2-2048);
                v.phase+=v.increment;
                if(v.phase>=2048) v.phase=std::fmod(v.phase,2048.f);
                left[i] += v.lastL = read(s.left)+amount*(a+.23f*b);
                right[i] += v.lastR = read(s.right)+amount*(a-.23f*b);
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
