#include "BinaryData.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "Bank.h"
#include "Effects.h"
#include "KnobLook.h"

struct Patch { const char* name; float values[3]; float curve, resonance; };
constexpr Patch patches[]{
    {"Pure Grand",{.5f,.12f,0},1.f,1.f},
    {"Glory Grand",{.31f,.44f,.19f},1.13f,1.3f},
    {"Intimate",{.18f,.19f,0},1.48f,.72f},
    {"Presence",{.43f,.62f,.76f},1.07f,1.45f},
    {"Majesty",{.76f,.24f,.06f},.79f,.88f},
    {"Pure Strings",{.46f,.52f,0},1.f,0.f}
};

using namespace juce;
static_assert(std::atomic<int>::is_always_lock_free && std::atomic<float>::is_always_lock_free);

class Piano final : public AudioProcessor, private MidiKeyboardStateListener {
public:
    pure::Engine engine;
    std::shared_ptr<const pure::Bank> bank;
    bool synthetic{};
    std::shared_ptr<const pure::Bank> orchestra=pure::library(true);
    AudioParameterFloat *level, *tone, *reverb, *pad;
    Effects effects;
    std::atomic<int> selected{}, favorites{};
    void choose(int index) {
        selected.store(index);
        int i=0;
        for (auto* parameter : {tone,reverb,pad}) {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(patches[index].values[i++]);
            parameter->endChangeGesture();
        }
    }
    MidiKeyboardState keyboard;
    std::array<std::atomic<int>,88> keys{};
    int previous[88]{};
    std::atomic<int> voices{}, silence{};

    Piano() : AudioProcessor(BusesProperties().withOutput("Main",AudioChannelSet::stereo(),true)) {
        addParameter(level = new AudioParameterFloat(ParameterID{"volume",1},"Volume",0.f,1.f,.7f));
        addParameter(tone = new AudioParameterFloat(ParameterID{"tone",2},"Tone",0.f,1.f,.5f));
        addParameter(reverb = new AudioParameterFloat(ParameterID{"reverb",2},"Reverb",0.f,1.f,.12f));
        addParameter(pad = new AudioParameterFloat(ParameterID{"pad",2},"Pad",0.f,1.f,0.f));
        bank = pure::library();
        synthetic = bank->empty();
        if (synthetic) bank = std::make_shared<const pure::Bank>(pure::fixture());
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
        engine.prepare(*bank,hz,1);
        engine.mapStrings(*orchestra);
        effects.prepare(hz,tone->get(),reverb->get(),level->get());
        std::fill_n(previous,88,0);
    }
    void processBlock(AudioBuffer<float>& audio,MidiBuffer& events) override {
        ScopedNoDenormals guard;
        if (silence.exchange(0)) {
            engine.panic();
            effects.reset();
        }
        if (audio.getNumChannels()<2) { audio.clear(); events.clear(); return; }
        int program=selected.load();
        const auto& patch=patches[program];
        engine.useStrings(program==5);
        effects.voice(program);
        engine.setResonance(patch.resonance);
        auto send=[&](int status,int key,int value) {
            if ((status&240)==144 && value>0)
                value=jlimit(1,127,roundToInt(127.f*std::pow(value/127.f,patch.curve)));
            engine.midi(status,key,value);
        };
        for (int i=0;i<88;++i) {
            int v = keys[i].load();
            if (v != previous[i]) send(0x9f,i+21,v);
            previous[i] = v;
        }
        int cursor = 0;
        float blend = pad->get();
        auto until = [&](int end) {
            if (end > cursor) {
                engine.render(audio.getWritePointer(0,cursor),audio.getWritePointer(1,cursor),end-cursor,1,blend);
                cursor = end;
            }
        };
        for (auto event : events) {
            if (event.numBytes != 3) continue;
            until(jlimit(0,audio.getNumSamples(),event.samplePosition));
            send(event.data[0],event.data[1],event.data[2]);
        }
        until(audio.getNumSamples());
        effects.process(audio.getWritePointer(0),audio.getWritePointer(1),audio.getNumSamples(),
                        tone->get(),reverb->get(),level->get());
        voices.store(engine.active());
        events.clear();
    }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        return layout.getMainOutputChannelSet()==AudioChannelSet::stereo();
    }
    void getStateInformation(MemoryBlock& b) override {
        MemoryOutputStream out(b,false);
        for (auto* p : {level,tone,reverb,pad}) out.writeFloat(p->get());
        out.writeInt(selected.load());
        out.writeInt(favorites.load());
    }
    void setStateInformation(const void* data,int bytes) override {
        if (bytes!=4 && bytes!=24) return;
        MemoryInputStream in(data,static_cast<size_t>(bytes),false);
        for (auto* p : {level,tone,reverb,pad}) {
            float x=in.readFloat();
            if (std::isfinite(x)) p->setValueNotifyingHost(jlimit(0.f,1.f,x));
            if (bytes==4) return;
        }
        selected.store(jlimit(0,orchestra->empty() ? 4 : 5,in.readInt()));
        favorites.store(in.readInt()&63);
    }
    const String getName() const override { return "Pure Keys"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8; }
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
    KnobLook knobLook;
    Slider knobs[4];
    std::unique_ptr<SliderParameterAttachment> attachments[4];
    ComboBox browser;
    TextButton favorite;
    int shown=-1, marked=-1;
    void syncBrowser() {
        shown=piano.selected.load();
        marked=piano.favorites.load();
        browser.clear(dontSendNotification);
        for (int group : {1,0}) {
            if ((group && !marked) || (!group && marked==63)) continue;
            browser.addSectionHeading(group ? "Favorites" : "Presets");
            for (int i=0;i<6;++i)
                if (((marked>>i)&1)==group) {
                    bool missing=i==5 && piano.orchestra->empty();
                    browser.addItem(missing ? "Pure Strings (install library)" : patches[i].name,i+1);
                    browser.setItemEnabled(i+1,!missing);
                }
        }
        browser.setSelectedId(shown+1,dontSendNotification);
        favorite.setButtonText(marked&(1<<shown) ? "Favorited" : "Favorite");
        favorite.setColour(TextButton::textColourOffId,marked&(1<<shown) ? gold : Colours::white);
        repaint();
    }
    TextButton preview{"Play chord"}, stop{"All notes off"};
    const Colour gold{0xffedca91}, muted{0xffb8b6b2}, ink{0xff171719};
    Image stringsArt=ImageCache::getFromMemory(BinaryData::strings_png,BinaryData::strings_pngSize);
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
        if (shown!=piano.selected.load() || marked!=piano.favorites.load()) syncBrowser();
        if (countdown && --countdown==0) audition(false);
        if (active != piano.voices.load()) {
            active = piano.voices.load();
            repaint(790,350,195,70);
        }
    }
public:
    explicit Panel(Piano& p) : AudioProcessorEditor(p), piano(p),
        keyboard(p.keyboard,MidiKeyboardComponent::horizontalKeyboard) {
        keyboard.setAvailableRange(21,108);
        keyboard.setScrollButtonsVisible(false);
        keyboard.setKeyWidth(18);
        keyboard.setOctaveForMiddleC(4);
        keyboard.setColour(MidiKeyboardComponent::whiteNoteColourId,Colour(0xfff3eee4));
        keyboard.setColour(MidiKeyboardComponent::blackNoteColourId,Colour(0xff141416));
        keyboard.setColour(MidiKeyboardComponent::keyDownOverlayColourId,gold.withAlpha(.90f));
        RangedAudioParameter* params[]={p.tone,p.reverb,p.pad,p.level};
        for (int i=0;i<4;++i) {
            auto& k=knobs[i];
            k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle(Slider::NoTextBox,false,0,0);
            k.setLookAndFeel(&knobLook);
            k.setRotaryParameters(MathConstants<float>::pi*1.25f,MathConstants<float>::pi*2.75f,true);
            k.setName(params[i]->getName(32));
            k.onValueChange=[this]{ repaint(20,344,760,137); };
            attachments[i]=std::make_unique<SliderParameterAttachment>(*params[i],k);
            k.setDoubleClickReturnValue(true,params[i]->getDefaultValue());
            addAndMakeVisible(k);
        }
        browser.setName("Preset browser");
        browser.setColour(ComboBox::backgroundColourId,Colour(0xff272627));
        browser.setColour(ComboBox::arrowColourId,gold);
        browser.onChange=[this]{
            int index=browser.getSelectedId()-1;
            if (index>=0) { piano.choose(index); syncBrowser(); }
        };
        favorite.setColour(TextButton::buttonColourId,Colour(0xff29292b));
        favorite.onClick=[this]{ piano.favorites.fetch_xor(1<<shown); syncBrowser(); };
        addAndMakeVisible(browser);
        addAndMakeVisible(favorite);
        syncBrowser();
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

        addAndMakeVisible(keyboard);
        setSize(1000,632);
        startTimerHz(20);
    }
    ~Panel() override {
        stopTimer();
        for (auto& knob : knobs) knob.setLookAndFeel(nullptr);
        piano.keyboard.allNotesOff(0);
    }
    void resized() override {
        keyboard.setBounds(32,498,936,108);
        preview.setBounds(48,265,132,38);
        stop.setBounds(815,422,145,36);
        browser.setBounds(372,12,256,34);
        favorite.setBounds(190,265,122,38);
        for (int i=0;i<4;++i) knobs[i].setBounds(60+i*186,370,100,90);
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
        g.drawImage(shown==5 ? stringsArt : artwork,Rectangle<float>(430,65,552,368));
        g.restoreState();
        g.setGradientFill(ColourGradient(Colour(0xff151414),0,0,Colours::transparentBlack,590,0,false));
        g.fillRect(0,58,600,286);
        g.setColour(ink);
        g.fillRect(0,344,1000,154);
        g.setColour(Colour(0xff524637));
        g.drawHorizontalLine(344,0,1000);
        text("P R E S E T",48,103,370,15,gold);
        g.setFont(FontOptions(Font::getDefaultSerifFontName(),58.f,Font::plain));
        g.setColour(Colour(0xfffff5e6));
        g.drawText(patches[shown].name,46,133,420,73,Justification::centredLeft);
        text(shown==5 ? "Chamber orchestra  /  Arco vibrato" : piano.synthetic ? "Synthetic Test  /  Generated tones" :
             String(int(piano.bank->size())) + " samples  /  Local library",49,209,400,18,muted);
        for (int i=0;i<4;++i) {
            int x=34+i*186;
            g.setFont(FontOptions(15.f));
            g.setColour(muted);
            g.drawText(knobs[i].getName().toUpperCase(),x,351,152,24,Justification::centred);
            g.setColour(gold);
            g.drawText(String(roundToInt(knobs[i].getValue()*100))+"%",x,452,152,24,Justification::centred);
        }
        g.setColour(Colour(0xff454346));
        g.drawVerticalLine(773,369,463);
        text("VOICES",815,375,80,16,muted);
        text(String(active)+" / 128",890,375,92,17,gold);
    }
};
AudioProcessorEditor* Piano::createEditor() { return new Panel(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Piano; }
