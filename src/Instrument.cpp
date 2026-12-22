#include "BinaryData.h"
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
    std::atomic<int> voices{}, silence{};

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
        if (silence.exchange(0)) {
            for (int ch=0; ch<16; ++ch) {
                engine.midi(176+ch,120,0);
                engine.midi(176+ch,64,0);
            }
        }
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
        voices.store(engine.active());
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

class Panel final : public AudioProcessorEditor, private Timer {
    Piano& piano;
    MidiKeyboardComponent keyboard;
    Slider volume;
    SliderParameterAttachment attachment;
    TextButton preview{"Play chord"}, stop{"All notes off"};
    const Colour gold{0xffedca91}, muted{0xffb8b6b2}, ink{0xff171719};
    Image artwork = ImageCache::getFromMemory(BinaryData::grand_png,BinaryData::grand_pngSize);
    int countdown{}, active{};
    void audition(bool play) {
        for (int key : {48,55,64,71,74}) {
            if (play) piano.keyboard.noteOn(2,key,.68f);
            else piano.keyboard.noteOff(2,key,0.f);
        }
        countdown = play ? 24 : 0;
        preview.setButtonText(play ? "Stop chord" : "Play chord");
    }
    void timerCallback() override {
        if (countdown && --countdown==0) audition(false);
        if (active != piano.voices.load()) {
            active = piano.voices.load();
            repaint(520,350,240,70);
        }
    }
public:
    explicit Panel(Piano& p) : AudioProcessorEditor(p), piano(p),
        keyboard(p.keyboard,MidiKeyboardComponent::horizontalKeyboard),
        attachment(*p.level,volume) {
        keyboard.setAvailableRange(21,108);
        keyboard.setScrollButtonsVisible(false);
        keyboard.setKeyWidth(18);
        keyboard.setOctaveForMiddleC(4);
        keyboard.setColour(MidiKeyboardComponent::whiteNoteColourId,Colour(0xfff3eee4));
        keyboard.setColour(MidiKeyboardComponent::blackNoteColourId,Colour(0xff141416));
        keyboard.setColour(MidiKeyboardComponent::keyDownOverlayColourId,gold.withAlpha(.90f));
        volume.setSliderStyle(Slider::LinearHorizontal);
        volume.setTextBoxStyle(Slider::NoTextBox,false,0,0);
        volume.setColour(Slider::trackColourId,gold);
        volume.setColour(Slider::backgroundColourId,Colour(0xff484649));
        volume.setColour(Slider::thumbColourId,gold);
        volume.setDoubleClickReturnValue(true,.7);
        volume.setName("Master volume");
        volume.onValueChange = [this]{ repaint(24,350,400,70); };
        for (auto* button : {&preview,&stop}) {
            button->setColour(TextButton::buttonColourId,button==&preview ? gold : Colour(0xff29292b));
            button->setColour(TextButton::textColourOffId,button==&preview ? ink : Colours::white);
            addAndMakeVisible(button);
        }
        preview.onClick = [this]{ audition(countdown==0); };
        stop.onClick = [this]{
            audition(false);
            piano.keyboard.allNotesOff(0);
            piano.silence.store(1);
        };
        addAndMakeVisible(volume);
        addAndMakeVisible(keyboard);
        setSize(1000,556);
        startTimerHz(20);
    }
    ~Panel() override { stopTimer(); piano.keyboard.allNotesOff(0); }
    void resized() override {
        keyboard.setBounds(32,422,936,108);
        preview.setBounds(48,265,132,38);
        stop.setBounds(836,363,132,36);
        volume.setBounds(152,361,210,40);
    }
    void paint(Graphics& g) override {
        g.fillAll(ink);
        auto text = [&](String s,int x,int y,int w,float size,Colour colour) {
            g.setColour(colour);
            g.setFont(FontOptions(size));
            g.drawText(s,x,y,w,24,Justification::centredLeft);
        };
        for (int i=0;i<5;++i) {
            g.setColour(gold);
            float h = 25.f - std::abs(2-i)*6;
            g.fillRoundedRectangle(33.f+i*6,29-h/2,3,h,1.5f);
        }
        text("P U R E   K E Y S",78,17,245,19,gold);
        text("STUDIO   /   WORSHIP",803,17,180,15,muted);
        g.setColour(Colours::black);
        g.fillRect(0,58,1000,286);
        g.saveState();
        g.reduceClipRegion(0,58,1000,286);
        g.drawImage(artwork,Rectangle<float>(430,65,552,368));
        g.restoreState();
        g.setGradientFill(ColourGradient(Colour(0xff151414),0,0,Colours::transparentBlack,590,0,false));
        g.fillRect(0,58,600,286);
        g.setColour(ink);
        g.fillRect(0,344,1000,78);
        g.setColour(Colour(0xff524637));
        g.drawHorizontalLine(344,0,1000);
        text("C U R R E N T   S O U N D",48,103,370,15,gold);
        g.setFont(FontOptions(Font::getDefaultSerifFontName(),58.f,Font::plain));
        g.setColour(Colour(0xfffff5e6));
        g.drawText(piano.synthetic ? "Synthetic Test" : "Stereo Samples",46,133,420,73,Justification::centredLeft);
        text(piano.synthetic ? "Generated tones  /  No piano samples loaded" :
             String(int(piano.bank.size())) + " WAV files  /  Local library",49,209,400,18,muted);
        text("VOLUME",33,369,112,16,muted);
        text(String(roundToInt(volume.getValue()*100))+"%",376,369,72,18,gold);
        text("VOICES",560,369,90,16,muted);
        text(String(active)+"  /  128",648,369,104,18,gold);
    }
};
AudioProcessorEditor* Piano::createEditor() { return new Panel(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Piano; }
