#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

struct Effects {
    juce::Reverb room;
    juce::SmoothedValue<float> tone, wet, level;
    float low[2]{}, pole{};

    void reset() noexcept {
        low[0]=low[1]=0;
        room.reset();
    }
    void prepare(double rate,float t,float w,float gain) {
        juce::Reverb::Parameters params;
        params.roomSize=.78f;
        params.damping=.52f;
        params.dryLevel=0;
        params.wetLevel=.33f;
        room.setParameters(params);
        room.setSampleRate(rate);
        pole=float(1-std::exp(-6283.185/rate));
        tone.reset(rate,.08);
        wet.reset(rate,.08);
        level.reset(rate,.01);
        tone.setCurrentAndTargetValue(t);
        wet.setCurrentAndTargetValue(w);
        level.setCurrentAndTargetValue(gain);
        reset();
    }
    void process(float* left,float* right,int frames,float t,float w,float gain) noexcept {
        tone.setTargetValue(t);
        wet.setTargetValue(w);
        level.setTargetValue(gain);
        float l[256],r[256];
        for (int base=0;base<frames;base+=256) {
            int count=std::min(256,frames-base);
            for (int i=0;i<count;++i) {
                float tilt=1.9f*(tone.getNextValue()-.5f);
                auto filter=[&](float x,int ch){
                    low[ch]+=pole*(x-low[ch]);
                    return x+tilt*(x-low[ch]);
                };
                l[i]=left[base+i]=filter(left[base+i],0);
                r[i]=right[base+i]=filter(right[base+i],1);
            }
            room.processStereo(l,r,count);
            for (int i=0;i<count;++i) {
                float mix=wet.getNextValue(), master=level.getNextValue();
                left[base+i]=(left[base+i]+mix*l[i])*master;
                right[base+i]=(right[base+i]+mix*r[i])*master;
            }
        }
    }
};
