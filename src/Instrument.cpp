#include <juce_audio_utils/juce_audio_utils.h>
#include "Bank.h"

using namespace juce;
static_assert(std::atomic<int>::is_always_lock_free && std::atomic<float>::is_always_lock_free);

class Piano final : public AudioProcessor, private MidiKeyboardStateListener {
public:
    pure::Engine engine;
    std::vector<pure::Sample> bank;
    bool synthetic{};
    AudioParameterFloat* level;
    MidiKeyboardState keyboard;
    std::array<std::atomic<int>,88> keys{};
    int previous[88]{};

    Piano() : AudioProcessor(BusesProperties().withOutput("Main",AudioChannelSet::stereo(),true)) {
        addParameter(level = new AudioParameterFloat(ParameterID{"volume",1},"Volume",0.f,1.f,.7f));
        bank = pure::load(File::getSpecialLocation(File::userMusicDirectory).getChildFile("Pure Keys/Samples"));
        synthetic = bank.empty();
        if (synthetic) bank = pure::fixture();
        keyboard.addListener(this);
    }
    ~Piano() override { keyboard.removeListener(this); }

    void handleNoteOn(MidiKeyboardState*,int,int n,float velocity) override {
        if (n>=21 && n<=108) keys[n-21].store(jlimit(1,127,roundToInt(velocity*127)));
    }
    void handleNoteOff(MidiKeyboardState*,int,int n,float) override {
        if (n>=21 && n<=108) keys[n-21].store(0);
    }
    void prepareToPlay(double hz,int) override {
        engine.prepare(bank,hz,level->get());
        std::fill_n(previous,88,0);
    }
    void processBlock(AudioBuffer<float>& audio,MidiBuffer& events) override {
        ScopedNoDenormals guard;
        if (audio.getNumChannels()<2) { audio.clear(); events.clear(); return; }
        for (int i=0;i<88;++i) {
            int v = keys[i].load();
            if (v != previous[i]) engine.midi(0x9f,i+21,v);
            previous[i] = v;
        }
        int cursor = 0;
        float gain = level->get();
        auto until = [&](int end) {
            if (end > cursor) {
                engine.render(audio.getWritePointer(0,cursor),audio.getWritePointer(1,cursor),end-cursor,gain);
                cursor = end;
            }
        };
        for (auto event : events) {
            if (event.numBytes != 3) continue;
            until(jlimit(0,audio.getNumSamples(),event.samplePosition));
            engine.midi(event.data[0],event.data[1],event.data[2]);
        }
        until(audio.getNumSamples());
        events.clear();
    }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        return layout.getMainOutputChannelSet()==AudioChannelSet::stereo();
    }
    void getStateInformation(MemoryBlock& b) override { MemoryOutputStream(b,false).writeFloat(level->get()); }
    void setStateInformation(const void* data,int bytes) override {
        if (bytes==4) {
            float x=MemoryInputStream(data,4,false).readFloat();
            if (std::isfinite(x)) level->setValueNotifyingHost(jlimit(0.f,1.f,x));
        }
    }
    const String getName() const override { return "Pure Keys"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1; }
    void releaseResources() override {}
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int,const String&) override {}
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
};

class Panel final : public AudioProcessorEditor {
    Piano& piano;
    MidiKeyboardComponent keyboard;
    Slider volume;
    SliderParameterAttachment attachment;
    const Colour gold{0xffe3c593};
public:
    explicit Panel(Piano& p) : AudioProcessorEditor(p), piano(p),
        keyboard(p.keyboard,MidiKeyboardComponent::horizontalKeyboard),
        attachment(*p.level,volume) {
        keyboard.setAvailableRange(21,108);
        keyboard.setScrollButtonsVisible(false);
        keyboard.setKeyWidth(18);
        keyboard.setColour(MidiKeyboardComponent::keyDownOverlayColourId,gold.withAlpha(.85f));
        volume.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        volume.setTextBoxStyle(Slider::NoTextBox,false,0,0);
        volume.setColour(Slider::rotarySliderFillColourId,gold);
        volume.setColour(Slider::thumbColourId,Colours::white);
        volume.setName("Volume");
        addAndMakeVisible(volume);
        addAndMakeVisible(keyboard);
        setSize(984,360);
    }
    ~Panel() override { piano.keyboard.allNotesOff(0); }
    void resized() override {
        keyboard.setBounds(24,226,936,110);
        volume.setBounds(828,62,112,112);
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff141416));
        g.setColour(gold);
        g.setFont(16.f);
        g.drawText("P U R E    K E Y S",32,22,300,26,Justification::centredLeft);
        g.drawText("VOLUME",818,170,132,22,Justification::centred);
        g.drawHorizontalLine(207,24,960);
        g.setColour(Colour(0xfff5efe6));
        g.setFont(FontOptions(Font::getDefaultSerifFontName(),42.f,Font::plain));
        g.drawText(piano.synthetic ? "Synthetic Test" : "Stereo Samples",32,76,740,60,Justification::centredLeft);
        g.setFont(16.f);
        g.setColour(gold);
        g.drawText(piano.synthetic ? "Generated tones   /   No piano recordings loaded" :
                   String(int(piano.bank.size())) + " WAV files   /   Local library",
                   34,142,720,26,Justification::centredLeft);
    }
};
AudioProcessorEditor* Piano::createEditor() { return new Panel(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Piano; }
