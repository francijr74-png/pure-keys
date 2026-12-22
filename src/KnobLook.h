#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

class KnobLook final : public juce::LookAndFeel_V4 {
    // Generate one shared, oversampled reflection map for all four metal caps.
    static juce::Image makeCap() {
        constexpr int size=160;
        juce::Image image(juce::Image::ARGB,size,size,true);
        for (int y=0;y<size;++y) {
            for (int x=0;x<size;++x) {
                float dx=x-79.5f, dy=y-79.5f;
                float radius=std::hypot(dx,dy);
                if (radius>=80) continue;
                float angle=std::atan2(dy,dx);
                float light=192+50*std::cos(4*angle+.54f)-17*std::sin(angle)
                            +7*std::cos(2.2f*radius)+30*std::exp(-radius*.19f);
                if (radius>75) light=155+88*std::sin(angle+.35f);
                auto grey=juce::uint8(juce::jlimit(0,255,juce::roundToInt(light)));
                image.setPixelAt(x,y,juce::Colour::fromRGB(grey,grey,grey));
            }
        }
        return image;
    }
    const juce::Image cap=makeCap();

public:
    void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float value,
                          float start,float end,juce::Slider& slider) override {
        using namespace juce;
        const Point<float> c(x+w*.5f,y+h*.5f);
        float r=.47f*float(std::min(w,h));
        float angle=start+value*(end-start);
        auto box=[&](float scale) {
            return Rectangle<float>(2*r*scale,2*r*scale).withCentre(c);
        };
        auto ray=[&](float a,float from,float to,float width) {
            g.drawLine({c.getPointOnCircumference(r*from,a),
                        c.getPointOnCircumference(r*to,a)},width);
        };
        for (int i=0;i<=30;++i) {
            bool major=i%5==0;
            g.setColour(major ? Colour(0xffd3cfc9) : Colour(0xff918f90));
            ray(start+(end-start)*i/30.f,.86f,major ? 1.f : .95f,major ? 1.8f : 1.2f);
        }
        g.setGradientFill(ColourGradient(Colour(0xd0000000),c.x,c.y+5,
                                         Colours::transparentBlack,c.x+r*.88f,c.y+5,true));
        g.fillEllipse(box(.88f).translated(0,5));
        g.setColour(Colour(0xff060607));
        g.fillEllipse(box(.80f));
        Path grip;
        for (int i=0;i<144;++i) {
            float a=MathConstants<float>::twoPi*i/144;
            auto point=c.getPointOnCircumference(r*(.716f+.035f*std::cos(12*a)),a+angle);
            if (i==0) grip.startNewSubPath(point);
            else grip.lineTo(point);
        }
        grip.closeSubPath();
        ColourGradient bevel(Colour(0xff919195),c.x-13,c.y-28,Colour(0xff101011),c.x+13,c.y+28,false);
        bevel.addColour(.21,Colour(0xff464649));
        bevel.addColour(.55,Colour(0xff222225));
        g.setGradientFill(bevel);
        g.fillPath(grip);
        g.setColour(Colour(0xff0c0c0d));
        g.strokePath(grip,PathStrokeType(1.2f));
        g.fillEllipse(box(.55f));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(cap,box(.51f));
        g.setColour(Colours::black);
        ray(angle,.51f,.812f,5.2f);
        g.setColour(slider.isMouseOverOrDragging() || slider.hasKeyboardFocus(false)
                    ? Colour(0xffffd395) : Colours::white);
        ray(angle,.535f,.795f,3.4f);
    }
};
