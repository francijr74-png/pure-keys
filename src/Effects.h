#pragma once
#include <juce_dsp/juce_dsp.h>

struct Effects {
    using Convolver=juce::dsp::Convolution;
    Convolver room{Convolver::NonUniform{512}};
    juce::SmoothedValue<float> tone,wet,level,echo;
    juce::AudioBuffer<float> history;
    int head{}, filled{};

    // Parallel constant-Q bands. Vary only their gains during program changes.
    struct Band {
        float a1{},a2{},b{},x[2]{},y[2]{};
        juce::SmoothedValue<float> amount;
        void prepare(double rate,double hz,double q) {
            double w=juce::MathConstants<double>::twoPi*hz/rate;
            double alpha=std::sin(w)/(2*q);
            a1=float(-2*std::cos(w)/(1+alpha));
            a2=float((1-alpha)/(1+alpha));
            b=float(alpha/(1+alpha));
            amount.reset(rate,.08);
        }
        float apply(float in,int ch) noexcept {
            float out=b*in+x[ch];
            x[ch]=y[ch]-a1*out;
            y[ch]=-b*in-a2*out;
            return out;
        }
    } bands[3];
    float low[2]{}, pole{};

    void voice(int preset) noexcept {
        // 180 Hz body, 720 Hz boxiness, 3.2 kHz hammer or bow detail, in dB.
        static constexpr float db[][3]={{.6f,-1,.6f},{1.6f,-1.4f,-.7f},{1,-.6f,-2.2f},
                                        {-.8f,-1.6f,.3f},{-1.2f,-1,2},{.7f,-1.5f,-1}};
        for (int i=0;i<3;++i)
            bands[i].amount.setTargetValue(juce::Decibels::decibelsToGain(db[preset][i])-1);
    }
    void reset() noexcept {
        low[0]=low[1]=0;
        for (auto& band:bands)
            for (int ch=0;ch<2;++ch) band.x[ch]=band.y[ch]=0;
        room.reset();
        head=filled=0;
    }
    void prepare(double rate,float t,float w,float gain,float delay=0) {
        history.setSize(2,std::max(1,int(rate*.375)));
        echo.reset(rate,.04);
        echo.setCurrentAndTargetValue(delay);
        // Deterministic stereo model of a concert hall, with sparse early
        // reflections and a diffuse, progressively darker late field.
        juce::AudioBuffer<float> ir(2,int(rate*2.6));
        ir.clear();
        juce::Random noise(381029);
        for (int ch=0;ch<2;++ch) {
            auto* data=ir.getWritePointer(ch);
            for (float time : {.017f,.023f,.031f,.042f,.053f,.067f,.081f})
                data[int((time+noise.nextFloat()*.004)*rate)]=.18f*std::exp(-time*14);
            float filtered=0;
            for (int i=int(.038*rate);i<ir.getNumSamples();++i) {
                float sec=float(i/rate-.038);
                float k=float(1-std::exp(-48000*std::exp(-1.7*sec)/rate));
                filtered+=k*(2*noise.nextFloat()-1-filtered);
                data[i]+=filtered*.022f*float(std::sqrt(48000/rate))*
                         std::min(1.f,sec*25)*std::exp(-3.1f*sec);
            }
        }
        room.loadImpulseResponse(std::move(ir),rate,Convolver::Stereo::yes,
                                 Convolver::Trim::no,Convolver::Normalise::no);
        room.prepare({rate,256,2});
        bands[0].prepare(rate,180,.72);
        bands[1].prepare(rate,720,1.1);
        bands[2].prepare(rate,3200,.9);
        pole=float(1-std::exp(-6283.185/rate));
        tone.reset(rate,.08);
        wet.reset(rate,.08);
        level.reset(rate,.01);
        tone.setCurrentAndTargetValue(t);
        wet.setCurrentAndTargetValue(w);
        level.setCurrentAndTargetValue(gain);
        reset();
    }
    void process(float* left,float* right,int frames,float t,float w,float gain,float delay=0) noexcept {
        echo.setTargetValue(delay);
        auto* dl=history.getWritePointer(0);
        auto* dr=history.getWritePointer(1);
        const int length=history.getNumSamples();
        tone.setTargetValue(t);
        wet.setTargetValue(w);
        level.setTargetValue(gain);
        float l[256],r[256];
        for (int base=0;base<frames;base+=256) {
            int count=std::min(256,frames-base);
            for (int i=0;i<count;++i) {
                float tilt=1.9f*(tone.getNextValue()-.5f);
                float a[3];
                for (int j=0;j<3;++j) a[j]=bands[j].amount.getNextValue();
                auto filter=[&](float x,int ch){
                    float shaped=x;
                    for (int j=0;j<3;++j) shaped+=a[j]*bands[j].apply(x,ch);
                    low[ch]+=pole*(shaped-low[ch]);
                    return shaped+tilt*(shaped-low[ch]);
                };
                l[i]=left[base+i]=filter(left[base+i],0);
                r[i]=right[base+i]=filter(right[base+i],1);
            }
            float* channels[]{l,r};
            juce::dsp::AudioBlock<float> block(channels,2,size_t(count));
            room.process(juce::dsp::ProcessContextReplacing<float>(block));
            for (int i=0;i<count;++i) {
                float mix=wet.getNextValue(), master=level.getNextValue();
                const float amount=echo.getNextValue();
                const float a=filled==length ? dl[head] : 0.f;
                const float b=filled==length ? dr[head] : 0.f;
                dl[head]=amount*left[base+i]+.32f*b;
                dr[head]=amount*right[base+i]+.32f*a;
                filled=std::min(length,filled+1);
                if(++head==length) head=0;
                left[base+i]=(left[base+i]+mix*l[i]+.48f*amount*a)*master;
                right[base+i]=(right[base+i]+mix*r[i]+.48f*amount*b)*master;
            }
        }
    }
};
