#include "MidiLearn.h"
#include "BinaryData.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "Bank.h"
#include "Effects.h"
#include "PadEngine.h"
#include "TineEngine.h"
#include "KnobLook.h"
#include <functional>

struct Patch { const char* name; float values[3]; float curve, resonance; pure::Arrangement parts{}; int eq=5; const char* description=""; int padStyle=0; int tineStyle=-1; bool upright=false; };
constexpr Patch patches[]{
    {"Pure Grand",{.5f,.12f,0},1.f,1.f},
    {"Glory Grand",{.31f,.44f,.35f},1.13f,1.3f,{},1,"Warm piano / Analog bed",0},
    {"Intimate",{.18f,.25f,.16f},1.48f,.72f,{},2,"Soft piano / Vocal atmosphere",2},
    {"Presence",{.43f,.62f,.58f},1.07f,1.45f,{},3,"Piano / Luminous shimmer",1},
    {"Majesty",{.76f,.24f,.28f},.79f,.88f,{},4,"Bright piano / Anthem pad",3},
    {"Pure Strings",{.46f,.52f,0},1,0,{0,3,1,.002f,.15f,5,false},5,"Full ensemble  /  Arco vibrato"},
    {"Chamber Strings",{.52f,.23f,0},1.22f,0,{1,3,.92f,.055f,.11f,3,false},5,"Cellos, violas and violins  /  Close room"},
    {"Warm Strings",{.28f,.41f,0},1.09f,0,{1,2,.97f,.19f,.23f,10,false},1,"Cellos and violas  /  Warm sustain"},
    {"High Strings",{.61f,.46f,0},1.04f,0,{2,3,.91f,.11f,.18f,9,false},5,"Violas and violins  /  Upper voices"},
    {"Low Strings",{.39f,.32f,0},.92f,0,{0,1,.94f,.075f,.17f,8,false},2,"Contrabass and cellos  /  Low register"},
    {"Cinematic Strings",{.55f,.62f,0},.85f,0,{0,3,.79f,.16f,.3f,7,false,.54f},4,"Full ensemble  /  Octave layers"},
    {"Glory Strings",{.32f,.56f,.59f},1.06f,0,{0,3,.86f,.24f,.29f,8,false},1,"Warm ensemble  /  Worship pad",0},
    {"Heaven Strings",{.65f,.78f,.82f},1.18f,0,{1,3,.76f,.4f,.38f,8,false,.32f},3,"Airy strings  /  Octaves and pad",1},
    {"Pure Grand + Strings",{.5f,.26f,0},1,1,{0,3,.35f,.28f,.2f,6,true},0,"Natural piano  /  Full strings"},
    {"Glory Grand + Strings",{.31f,.48f,.19f},1.13f,1.3f,{0,3,.49f,.34f,.28f,8,true},1,"Warm piano  /  Strings and pad"},
    {"Intimate Piano + Strings",{.21f,.28f,0},1.48f,.72f,{1,2,.27f,.43f,.19f,9,true},2,"Soft piano  /  Cellos and violas",2},
    {"Majesty Piano + Strings",{.74f,.31f,.06f},.79f,.88f,{0,3,.32f,.13f,.18f,6,true,.28f},4,"Bright piano  /  Octave strings",3},
    {"Glory Worship",{0.31f,0.55f,0.65f},1.f,1.f,{0,3,0.48f,.3f,.35f,8,true},5,"Piano / Ambient layers",0},
    {"Heaven Worship",{0.50f,0.72f,0.70f},1.f,1.f,{2,3,0.35f,.3f,.35f,8,true},5,"Piano / Ambient layers",1},
    {"Intimate Worship",{0.18f,0.40f,0.45f},1.f,1.f,{1,2,0.28f,.3f,.35f,8,true},5,"Piano / Ambient layers",2},
    {"Majesty Worship",{0.76f,0.55f,0.65f},1.f,1.f,{0,3,0.42f,.3f,.35f,8,true},5,"Piano / Ambient layers",3},
    {"Presence Worship",{0.43f,0.62f,0.60f},1.f,1.f,{1,2,0.35f,.3f,.35f,8,true},5,"Piano / Ambient layers",2},
    {"Sunday Morning",{0.50f,0.35f,0.40f},1.f,1.f,{1,3,0.30f,.3f,.35f,8,true},5,"Piano / Ambient layers",0},
    {"Deep Worship",{0.18f,0.70f,0.70f},1.f,1.f,{0,1,0.35f,.3f,.35f,8,true},5,"Piano / Ambient layers",4},
    {"Revival",{0.31f,0.50f,0.65f},1.f,1.f,{0,3,0.50f,.3f,.35f,8,true},5,"Piano / Ambient layers",3},
    {"Holy Atmosphere",{0.60f,0.75f,0.80f},1.f,1.f,{2,3,0.45f,.3f,.35f,8,false},5,"Strings / Ambient pad",1},
    {"Prayer Room",{0.18f,0.65f,0.65f},1.f,1.f,{0,3,0.00f,.3f,.35f,8,true},5,"Piano / Ambient layers",4},
    {"Altar Call",{0.50f,0.50f,0.50f},1.f,1.f,{1,2,0.35f,.3f,.35f,8,true},5,"Piano / Ambient layers",2},
    {"Worship Cinematic",{0.76f,0.70f,0.75f},1.f,1.f,{0,3,0.45f,.3f,.35f,8,true},5,"Piano / Ambient layers",4},
    {"Glory Pad",{.38f,.47f,.92f},1.f,1.f,{0,3,0.00f,.3f,.35f,8,false},5,"Warm analog / Rounded foundational bed",0},
    {"Heaven Pad",{.65f,.66f,.87f},1.f,1.f,{0,3,0.00f,.3f,.35f,8,false},5,"Luminous octave / Glassy shimmer",1},
    {"Presence Pad",{.50f,.58f,.90f},1.f,1.f,{0,3,0.00f,.3f,.35f,8,false},5,"Vocal formants / Soft choir-like texture",2},
    {"Majesty Pad",{.62f,.44f,.85f},1.f,1.f,{0,3,0.00f,.3f,.35f,8,false},5,"Wide synth strings / Anthem swell",3},
    {"Eternal Pad",{.31f,.74f,.89f},1.f,1.f,{0,3,0.00f,.3f,.35f,8,false},5,"Dark ambient / Slow sub-octave bed",4},
    {"Red Concert",{.62f,.18f,0},.91f,1.1f,{},0,"Salamander grand / Balanced stage voicing"},
    {"Red Royal",{.36f,.36f,.12f},1.12f,1.3f,{},1,"Salamander grand / Warm concert voicing"},
    {"Red Velvet",{.21f,.19f,0},1.35f,.8f,{},2,"Salamander grand / Soft ballad voicing"},
    {"Red Bright",{.85f,.17f,0},.78f,.9f,{},4,"Salamander grand / Clear stage attack"},
    {"Vintage Tines",{.48f,.19f,0},1,0,{0,3,0,.3f,.35f,8,false},5,"Modeled electric piano / Vintage bite",0,0},
    {"Velvet Tines",{.30f,.32f,0},1,0,{0,3,0,.3f,.35f,8,false},5,"Modeled electric piano / Round and mellow",0,1},
    {"Stage Tines",{.72f,.16f,0},.9f,0,{0,3,0,.3f,.35f,8,false},4,"Modeled electric piano / Dynamic bark",0,2},
    {"Suitcase EP",{.48f,.28f,0},1,0,{0,3,0,.3f,.35f,8,false},5,"Modeled electric piano / Stereo tremolo",0,3},
    {"Gospel EP",{.66f,.26f,0},.95f,0,{0,3,0,.3f,.35f,8,false},0,"Modeled electric piano / Expressive attack",0,4},
    {"Digital Tines",{.64f,.38f,0},1,0,{0,3,0,.3f,.35f,8,false},5,"Modeled electric piano / Bell harmonics",0,5},
    {"Red Worship",{.44f,.55f,.65f},1,1,{},1,"Acoustic grand / Warm ambient pad",0},
    {"Heaven Tines",{.35f,.58f,.66f},1,0,{0,3,0,.3f,.35f,8,false},5,"Velvet electric piano / Airy pad",1,1},
    {"Gospel Stage",{.67f,.38f,.45f},.95f,0,{0,3,0,.3f,.35f,8,false},0,"Gospel electric piano / Majestic pad",3,4},
    {"Red Atmosphere",{.48f,.73f,.78f},1,0,{0,3,0,.3f,.35f,8,false},5,"Digital electric piano / Expansive pad",4,5},
    {"Red Upright",{.46f,.24f,.15f},1.f,0,{},0,"Sampled Kawai upright / Intimate acoustic tone",0,-1,true}
};
constexpr int patchCount=int(std::size(patches));
constexpr int redStart=34;
static_assert(patchCount<64);
constexpr uint64_t favoriteMask=(uint64_t(1)<<patchCount)-1;

using namespace juce;
static_assert(std::atomic<int>::is_always_lock_free && std::atomic<float>::is_always_lock_free);

class Piano final : public AudioProcessor, private MidiKeyboardStateListener, private Timer {
public:
    pure::Engine engine;
    pure::PadEngine pads;
    pure::TineEngine tines;
    std::shared_ptr<const pure::Bank> bank;
    bool synthetic{};
    std::shared_ptr<const pure::Bank> orchestra=pure::library(true);
    std::shared_ptr<const pure::Bank> uprightBank=pure::library(false,true);
    AudioParameterFloat *level, *tone, *reverb, *pad, *balance, *pianoLevel, *delay;
    pure::MidiLearn learn;
    std::array<AudioProcessorParameter*,7> controls{};
    std::atomic<int> changed{};
    void timerCallback() override {
        // Host and attachment listeners may lock, so notify on the message thread.
        const int mask=changed.exchange(0);
        for(int i=0;i<7;++i)
            if(mask & (1<<i)) controls[i]->sendValueChangedMessageToListeners(controls[i]->getValue());
        if(mask & 128) updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    }
    void controller(int channel,int cc,int value) noexcept {
        const int armed=learn.waiting();
        learn.receive(channel,cc,value,
            [this](int i){return controls[i]->getValue();},
            [this](int i,float v){
                controls[i]->setValue(v);
                changed.fetch_or(1<<i);
            });
        if(armed>=0 && learn.waiting()<0) changed.fetch_or(128);
    }
    std::function<void()> showAudioSettings;
    int lastProgram=-1;
    Effects effects;
    std::atomic<int> selected{};
    std::atomic<uint64_t> favorites{};
    bool available(int index) const {
        if (index<0 || index>=patchCount) return false;
        if(patches[index].upright)return !uprightBank->empty();
        const auto& mix=patches[index].parts;
        return mix.gain==0 || (!orchestra->empty() && (!mix.piano || !synthetic));
    }
    void choose(int index) {
        if (!available(index)) return;
        selected.store(index);
        int i=0;
        for (auto* parameter : {tone,reverb,pad}) {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(patches[index].values[i++]);
            parameter->endChangeGesture();
        }
        for (auto* parameter : {balance,pianoLevel}) {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(static_cast<AudioProcessorParameter*>(parameter)->getDefaultValue());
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
        addParameter(balance = new AudioParameterFloat(ParameterID{"stringsBlend",3},"Strings",0.f,1.f,.5f));
        addParameter(pianoLevel = new AudioParameterFloat(ParameterID{"pianoLevel",4},"Piano",0.f,1.f,1.f));
        addParameter(delay = new AudioParameterFloat(ParameterID{"delay",5},"Delay",0.f,1.f,0.f));
        controls={level,tone,reverb,pad,balance,pianoLevel,delay};
        bank = pure::library();
        synthetic = bank->empty();
        if (synthetic) bank = std::make_shared<const pure::Bank>(pure::fixture());
        keyboard.addListener(this);
        startTimerHz(30);
    }
    ~Piano() override { stopTimer(); keyboard.removeListener(this); }

    void handleNoteOn(MidiKeyboardState*,int,int n,float velocity) override {
        if (n>=21 && n<=108) keys[n-21].store(jlimit(1,127,roundToInt(velocity*127)));
    }
    void handleNoteOff(MidiKeyboardState*,int,int n,float) override {
        if (n>=21 && n<=108) keys[n-21].store(0);
    }
    void prepareToPlay(double hz,int) override {
        engine.prepare(*bank,hz,1);
        pads.prepare(hz);
        tines.prepare(hz);
        engine.mapStrings(*orchestra);
        engine.mapUpright(*uprightBank);
        effects.prepare(hz,tone->get(),reverb->get(),level->get(),delay->get());
        std::fill_n(previous,88,0);
        lastProgram=selected.load();
    }
    void processBlock(AudioBuffer<float>& audio,MidiBuffer& events) override {
        ScopedNoDenormals guard;
        if (silence.exchange(0)) {
            engine.panic();
            pads.panic();
            tines.panic();
            effects.reset();
        }
        if (audio.getNumChannels()<2) { audio.clear(); events.clear(); return; }
        int program=selected.load();
        if(program!=lastProgram) {
            // Do not carry old sustained voices or convolution tails across patches.
            engine.panic(); pads.panic(); tines.panic(); effects.reset();
            lastProgram=program;
        }
        const auto& patch=patches[program];
        engine.arrange(patch.parts);
        engine.selectUpright(patch.upright);
        auto refreshLevels=[&] {
            engine.setBlend(true,2*balance->get());
            engine.setPianoLevel(pianoLevel->get());
            tines.setLevel(pianoLevel->get());
        };
        refreshLevels();
        effects.voice(program<5 ? program : patch.eq);
        engine.setResonance(patch.resonance);
        auto send=[&](int status,int key,int value) {
            if ((status&240)==144 && value>0)
                value=jlimit(1,127,roundToInt(127.f*std::pow(value/127.f,patch.curve)));
            if (patch.parts.piano || patch.parts.gain>0 || (status&240)!=144 || value==0)
                engine.midi(status,key,value);
            if (patch.tineStyle>=0 || (status&240)!=144 || value==0)
                tines.midi(status,key,value,static_cast<pure::TineEngine::Style>(std::max(0,patch.tineStyle)));
            pads.midi(status,key,value,static_cast<pure::PadEngine::Style>(patch.padStyle));
        };
        for (int i=0;i<88;++i) {
            int v = keys[i].load();
            if (v != previous[i]) send(0x9f,i+21,v);
            previous[i] = v;
        }
        int cursor = 0;
        auto until = [&](int end) {
            if (end > cursor) {
                engine.render(audio.getWritePointer(0,cursor),audio.getWritePointer(1,cursor),end-cursor,1,0);
                tines.render(audio.getWritePointer(0,cursor),audio.getWritePointer(1,cursor),end-cursor,pianoLevel->get());
                pads.render(audio.getWritePointer(0,cursor),audio.getWritePointer(1,cursor),end-cursor,pad->get());
                effects.process(audio.getWritePointer(0,cursor),audio.getWritePointer(1,cursor),end-cursor,
                                tone->get(),reverb->get(),level->get(),delay->get());
                cursor = end;
            }
        };
        for (auto event : events) {
            if (event.numBytes != 3) continue;
            until(jlimit(0,audio.getNumSamples(),event.samplePosition));
            if((event.data[0]&240)==176) {
                controller(event.data[0]&15,event.data[1],event.data[2]);
                refreshLevels();
            }
            send(event.data[0],event.data[1],event.data[2]);
        }
        until(audio.getNumSamples());
        voices.store(engine.active()+tines.active()+pads.active());
        events.clear();
    }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        return layout.getMainOutputChannelSet()==AudioChannelSet::stereo();
    }
    void getStateInformation(MemoryBlock& b) override {
        MemoryOutputStream out(b,false);
        for (auto* p : {level,tone,reverb,pad}) out.writeFloat(p->get());
        out.writeInt(selected.load());
        out.writeInt64(static_cast<int64>(favorites.load()));
        out.writeFloat(balance->get());
        out.writeFloat(pianoLevel->get());
        out.writeFloat(delay->get());
        for(int i=0;i<7;++i) out.writeInt(learn.mapping(i));
    }
    void setStateInformation(const void* data,int bytes) override {
        if (bytes!=4 && bytes!=24 && bytes!=28 && bytes!=32 && bytes!=36 && bytes!=68) return;
        pure::MidiLearn::Map map;
        map.fill(-1);
        if(bytes==68) {
            MemoryInputStream extra(data,68,false);
            extra.setPosition(36);
            const float amount=extra.readFloat();
            delay->setValueNotifyingHost(std::isfinite(amount)? jlimit(0.f,1.f,amount):0.f);
            for(auto& code:map) code=extra.readInt();
        } else delay->setValueNotifyingHost(0);
        learn.restore(map);
        MemoryInputStream in(data,static_cast<size_t>(bytes),false);
        for (auto* p : {level,tone,reverb,pad}) {
            float x=in.readFloat();
            if (std::isfinite(x)) p->setValueNotifyingHost(jlimit(0.f,1.f,x));
            if (bytes==4) return;
        }
        int index=in.readInt();
        selected.store(available(index) ? index : 0);
        favorites.store((bytes>=32 ? uint64_t(in.readInt64()) : uint64_t(uint32_t(in.readInt())))&favoriteMask);
        float blend=bytes>=28 ? in.readFloat() : .5f;
        balance->setValueNotifyingHost(std::isfinite(blend) ? jlimit(0.f,1.f,blend) : .5f);
        float pianoMix=bytes>=36 ? in.readFloat() : 1.f;
        pianoLevel->setValueNotifyingHost(std::isfinite(pianoMix) ? jlimit(0.f,1.f,pianoMix) : 1.f);
    }
    const String getName() const override { return "Pure Keys"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 18; }
    void releaseResources() override {}
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int,const String&) override {}
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
};

void pureKeysArmLearn(AudioProcessor& processor,int index) {
    static_cast<Piano&>(processor).learn.arm(index);
}

class Panel final : public Component, private Timer {
    const bool tablet;
    TextButton toggleKeys{"Hide keys"};
    Piano& piano;
    MidiKeyboardComponent keyboard;
    KnobLook knobLook;
    TextButton learnButton{"MIDI Learn"};
    void showLearn() {
        PopupMenu menu;
        if(piano.learn.waiting()>=0) menu.addItem(100,"Cancel learning");
        for(int i : {5,4,3,1,2,6,0}) {
            const int code=piano.learn.mapping(i);
            const String name=i==0 ? String("Master") : piano.controls[i]->getName(32);
            String detail;
            if(code>=0) detail="  /  Ch "+String(code/128+1)+" CC "+String(code%128);
            menu.addItem(i+1,"Learn "+name+detail);
            if(code>=0) menu.addItem(i+11,"Unlearn "+name);
        }
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&learnButton),
            [safe=Component::SafePointer<Panel>(this)](int id){
                if(!safe || id==0) return;
                auto& processor=safe->piano;
                if(id==100) processor.learn.arm(-1);
                else if(id>=11) {
                    processor.learn.forget(id-11);
                    processor.changed.fetch_or(128);
                } else pureKeysArmLearn(processor,id-1);
                safe->timerCallback();
            });
    }
    Slider knobs[7];
    std::unique_ptr<SliderParameterAttachment> attachments[7];
    ComboBox browser;
    TextButton favorite;
    int shown=-1;
    uint64_t marked=~uint64_t(0);
    void syncBrowser() {
        shown=piano.selected.load();
        marked=piano.favorites.load();
        const bool red=shown>=redStart;
        const bool worship=shown>=11 && !red;
        const bool orchestral=shown>=5 && shown<11;
        gold=Colour(red ? 0xfff2e5e6 : worship ? 0xffa9d3f5 : orchestral ? 0xffe2b783 : 0xffedca91);
        muted=Colour(red ? 0xfff0c9cc : worship ? 0xffb9c9db : orchestral ? 0xffd6bda5 : 0xffb8b6b2);
        ink=Colour(red ? 0xff8f1724 : worship ? 0xff10243d : orchestral ? 0xff482b1c : 0xff171719);
        browser.setColour(ComboBox::backgroundColourId,Colour(red ? 0xffad2333 : worship ? 0xff24476b : orchestral ? 0xff68432d : 0xff272627));
        browser.setColour(ComboBox::arrowColourId,gold);
        favorite.setColour(TextButton::buttonColourId,Colour(red ? 0xffad2333 : worship ? 0xff24476b : orchestral ? 0xff68432d : 0xff29292b));
        preview.setColour(TextButton::buttonColourId,gold);
        preview.setColour(TextButton::textColourOffId,ink);
        stop.setColour(TextButton::buttonColourId,Colour(red ? 0xffad2333 : worship ? 0xff24476b : orchestral ? 0xff68432d : 0xff29292b));
        keyboard.setColour(MidiKeyboardComponent::keyDownOverlayColourId,gold.withAlpha(.90f));
        keyboard.setColour(MidiKeyboardComponent::upDownButtonBackgroundColourId,Colour(0xff29292b));
        keyboard.setColour(MidiKeyboardComponent::upDownButtonArrowColourId,gold);
        knobs[3].setEnabled(patches[shown].parts.gain>0);
        knobs[5].setEnabled(patches[shown].parts.piano || patches[shown].tineStyle>=0);
        resized();
        browser.clear(dontSendNotification);
        auto group=[&](const char* title,int first,int end,bool pinned=false) {
            bool started=false;
            for (int i=first;i<end;++i) {
                if (bool(marked&(uint64_t(1)<<i))!=pinned) continue;
                if (!started) browser.addSectionHeading(title);
                started=true;
                String name=patches[i].name;
                if (!piano.available(i))
                    name+=patches[i].upright ? " (install upright)" : piano.orchestra->empty() ? " (install strings)" : " (install piano)";
                browser.addItem(name,i+1);
                browser.setItemEnabled(i+1,piano.available(i));
            }
        };
        group("Favorites",0,patchCount,true);
        group("Piano",0,5);
        group("Orchestral",5,11);
        group("Worship",11,29);
        group("Ambient Pads",29,redStart);
        group("Red Stage",redStart,patchCount);
        browser.setSelectedId(shown+1,dontSendNotification);
        favorite.setButtonText(marked&(uint64_t(1)<<shown) ? "Favorited" : "Favorite");
        favorite.setColour(TextButton::textColourOffId,marked&(uint64_t(1)<<shown) ? gold : Colours::white);
        repaint();
    }
    TextButton preview{"Play chord"}, stop{"All notes off"}, audioSettings{"Audio settings"};
    Colour gold{0xffedca91}, muted{0xffb8b6b2}, ink{0xff171719};
    // Cache an original procedural walnut veneer; no work on the audio thread.
    static Image makeWood() {
        Image image(Image::RGB,1000,632,true);
        for (int y=0;y<632;++y) {
            for (int x=0;x<1000;++x) {
                const float u=float(x), v=float(y);
                const float warp=v+8.f*std::sin(u*.008f+v*.013f)
                    +3.f*std::sin(u*.021f+v*.032f);
                const float rings=std::sin(warp*.23f+2.f*std::sin(warp*.037f));
                const float fine=std::sin(warp*1.7f+std::sin(u*.035f));
                const float pores=std::pow(.5f+.5f*std::sin(warp*2.8f),8.f);
                const float shade=12.f*rings+5.f*fine-9.f*pores
                    +7.f*std::sin(warp*.054f)+5.f*std::sin(u*.004f);
                auto channel=[&](float base,float scale) {
                    return uint8(jlimit(0,255,roundToInt(base+shade*scale)));
                };
                image.setPixelAt(x,y,Colour::fromRGB(channel(89,1.5f),channel(49,1.f),channel(27,.65f)));
            }
        }
        return image;
    }
    const Image wood=makeWood();
    Image stringsArt=ImageCache::getFromMemory(BinaryData::strings_png,BinaryData::strings_pngSize);
    Image artwork = ImageCache::getFromMemory(BinaryData::grand_png,BinaryData::grand_pngSize);
    Image midnightArt = ImageCache::getFromMemory(BinaryData::midnight_png,BinaryData::midnight_pngSize);
    Image redArt=ImageCache::getFromMemory(BinaryData::redstage_jpg,BinaryData::redstage_jpgSize);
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
        const int target=piano.learn.waiting();
        learnButton.setButtonText(target<0 ? String("MIDI Learn") :
            "Move CC: "+(target==0 ? String("Master") : piano.controls[target]->getName(32)));
        audioSettings.setVisible(bool(piano.showAudioSettings));
        if (shown!=piano.selected.load() || marked!=piano.favorites.load()) syncBrowser();
        if (countdown && --countdown==0) audition(false);
        if (active != piano.voices.load()) {
            active = piano.voices.load();
            repaint(790,350,195,70);
        }
    }
public:
    explicit Panel(Piano& p,bool touch) : tablet(touch), piano(p),
        keyboard(p.keyboard,MidiKeyboardComponent::horizontalKeyboard) {
        keyboard.setAvailableRange(21,108);
        keyboard.setScrollButtonsVisible(tablet);
        keyboard.setKeyWidth(tablet ? 36 : 18);
        if(tablet) {
            keyboard.setScrollButtonWidth(52);
            toggleKeys.setColour(TextButton::buttonColourId,Colour(0xff29292b));
            addAndMakeVisible(toggleKeys);
            toggleKeys.onClick=[this]{
                piano.keyboard.allNotesOff(0);
                keyboard.setVisible(!keyboard.isVisible());
                toggleKeys.setButtonText(keyboard.isVisible() ? "Hide keys" : "Show keys");
                repaint();
            };
        }
        keyboard.setOctaveForMiddleC(4);
        keyboard.setColour(MidiKeyboardComponent::whiteNoteColourId,Colour(0xfff3eee4));
        keyboard.setColour(MidiKeyboardComponent::blackNoteColourId,Colour(0xff141416));
        keyboard.setColour(MidiKeyboardComponent::keyDownOverlayColourId,gold.withAlpha(.90f));
        addAndMakeVisible(learnButton);
        learnButton.setName("MIDI Learn");
        learnButton.setColour(TextButton::buttonColourId,Colour(0xff29292b));
        learnButton.onClick=[this]{showLearn();};
        RangedAudioParameter* params[]={p.tone,p.reverb,p.pad,p.balance,p.level,p.pianoLevel,p.delay};
        for (int i=0;i<7;++i) {
            auto& k=knobs[i];
            k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle(Slider::NoTextBox,false,0,0);
            k.setLookAndFeel(&knobLook);
            k.setRotaryParameters(MathConstants<float>::pi*1.25f,MathConstants<float>::pi*2.75f,true);
            k.setName(i==4 ? String("Master") : params[i]->getName(32));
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
        favorite.onClick=[this]{ piano.favorites.fetch_xor(uint64_t(1)<<shown); syncBrowser(); };
        addAndMakeVisible(browser);
        addAndMakeVisible(favorite);
        syncBrowser();
        for (auto* button : {&preview,&stop}) {
            button->setColour(TextButton::buttonColourId,button==&preview ? gold : Colour(0xff29292b));
            button->setColour(TextButton::textColourOffId,button==&preview ? ink : Colours::white);
            addAndMakeVisible(button);
        }
        syncBrowser();
        preview.onClick = [this]{ audition(countdown==0); };
        stop.onClick = [this]{
            audition(false);
            piano.keyboard.allNotesOff(0);
            piano.silence.store(1);
        };

        audioSettings.onClick=[this]{ if(piano.showAudioSettings) piano.showAudioSettings(); };
        addChildComponent(audioSettings);
        addAndMakeVisible(keyboard);
        setSize(1000,632);
        if(tablet) keyboard.setLowestVisibleKey(48);
        startTimerHz(20);
    }
    ~Panel() override {
        stopTimer();
        for (auto& knob : knobs) knob.setLookAndFeel(nullptr);
        piano.keyboard.allNotesOff(0);
    }
    void resized() override {
        keyboard.setBounds(32,498,936,getHeight()-524);
        if(tablet) toggleKeys.setBounds(814,5,150,48);
        preview.setBounds(48,265,132,38);
        stop.setBounds(815,422,145,36);
        browser.setBounds(372,12,256,34);
        favorite.setBounds(190,265,122,38);
        audioSettings.setBounds(815,265,145,38);
        learnButton.setBounds(645,12,144,34);
        if(tablet) {
            for(Component* control : std::array<Component*,6>{&preview,&stop,&browser,&favorite,&audioSettings,&learnButton})
                control->setBounds(control->getBounds().withSizeKeepingCentre(control->getWidth(),48));
            browser.setBounds(280,5,348,48);
        }
        // Dedicated mixer: piano, strings, pad followed by tone, reverb and master.
        constexpr int order[]={3,4,2,1,6,0,5};
        for (int i=0;i<7;++i) {
            int centre=65+order[i]*108;
            knobs[i].setBounds(centre-43,374,86,80);
        }
    }
    void paint(Graphics& g) override {
        g.fillAll(ink);
        const bool wooden=shown>=5 && shown<11;
        const bool red=shown>=redStart;
        const bool ambient=shown>=29 && shown<redStart;
        auto redPanel=[&](int y,int height) {
            ColourGradient finish(Colour(0xffca2639),0.f,float(y),Colour(0xff8c1422),0.f,float(y+height),false);
            finish.addColour(.38,Colour(0xffb71d30));
            g.setGradientFill(finish);
            g.fillRect(0,y,1000,height);
            // Fine, low-contrast horizontal brushing on the red metal shell.
            for(int line=y+1;line<y+height;line+=2) {
                const float alpha=.018f+.014f*std::sin(float(line)*.77f);
                g.setColour(Colours::white.withAlpha(alpha));
                g.drawHorizontalLine(line,0.f,1000.f);
            }
        };
        if (red) redPanel(0,58);
        if (wooden) g.drawImageAt(wood,0,0);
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
        if(!tablet) text("STUDIO   /   WORSHIP",803,17,180,15,muted);
        g.setColour(Colours::black);
        g.fillRect(0,58,1000,286);
        g.saveState();
        g.reduceClipRegion(0,58,1000,286);
        if (red) g.drawImage(redArt,Rectangle<float>(430,58,570,286),RectanglePlacement(RectanglePlacement::centred));
        else g.drawImage(shown>=11 && shown<redStart && patches[shown].parts.piano ? midnightArt : !patches[shown].parts.piano ? stringsArt : artwork,Rectangle<float>(430,65,552,368));
        g.restoreState();
        g.setGradientFill(ColourGradient(Colour(red ? 0xff210b10 : shown>=11 ? 0xff10243d : shown>=5 ? 0xff482b1c : 0xff151414),0,0,Colours::transparentBlack,590,0,false));
        g.fillRect(0,58,600,286);
        if (wooden) {
            g.saveState();
            g.reduceClipRegion(0,58,430,286);
            g.drawImageAt(wood,0,0);
            g.setColour(Colours::black.withAlpha(.22f));
            g.fillRect(0,58,430,286);
            g.restoreState();
        }
        g.setColour(ink);
        g.fillRect(0,344,1000,154);
        if (red) redPanel(344,154);
        if (wooden) {
            g.saveState();
            g.reduceClipRegion(0,344,1000,154);
            g.drawImageAt(wood,0,0);
            g.setColour(Colours::black.withAlpha(.18f));
            g.fillRect(0,344,1000,154);
            g.restoreState();
        }
        g.setColour(Colour(red ? 0xffe45b68 : shown>=11 ? 0xff7596b8 : shown>=5 ? 0xffa87549 : 0xff524637));
        g.drawHorizontalLine(344,0,1000);
        text(red ? "R E D   S T A G E" : ambient ? "A M B I E N T   P A D S" : shown>=11 ? "W O R S H I P" : shown>=5 ? "O R C H E S T R A L" : "P I A N O",48,103,370,15,gold);
        g.setFont(FontOptions(Font::getDefaultSerifFontName(),shown>=13 ? 35.f : shown>=5 ? 46.f : 58.f,Font::plain));
        g.setColour(Colour(red ? 0xffffe7e9 : shown>=11 ? 0xffe0ebf7 : 0xfffff5e6));
        g.drawText(patches[shown].name,46,133,420,73,Justification::centredLeft);
        text(shown>=5 ? String(patches[shown].description) : piano.synthetic ? "Synthetic Test  /  Generated tones" : shown>0 ? String(patches[shown].description) :
             String(int(piano.bank->size())) + " samples  /  Local library",49,209,400,18,muted);
        for (int i=0;i<7;++i) {
            if (!knobs[i].isVisible()) continue;
            int x=knobs[i].getBounds().getCentreX()-57;
            g.setFont(FontOptions(15.f));
            g.setColour(muted.withAlpha(knobs[i].isEnabled()?1.f:.45f));
            g.drawText(knobs[i].getName().toUpperCase(),x,351,114,24,Justification::centred);
            g.setColour(gold.withAlpha(knobs[i].isEnabled()?1.f:.45f));
            g.drawText(String(roundToInt(knobs[i].getValue()*100))+"%",x,452,114,24,Justification::centred);
        }
        g.setColour(Colour(red ? 0xffd85c67 : shown>=11 ? 0xff57718d : shown>=5 ? 0xff89532f : 0xff454346));
        g.drawVerticalLine(773,369,463);
        if(tablet && !keyboard.isVisible())
            text("External MIDI    /    Tap Show keys to play on screen",48,535,860,18,muted);
        text("VOICES",815,375,80,16,muted);
        text(String(active),890,375,92,17,gold);
    }
};
class Editor final : public AudioProcessorEditor {
    const bool tablet;
    Panel panel;
public:
    Editor(Piano& piano,bool touch) : AudioProcessorEditor(piano),tablet(touch),panel(piano,touch) {
        addAndMakeVisible(panel);
        if(tablet) setResizable(true,false);
        setSize(1000,632);
    }
    void paint(Graphics& g) override { g.fillAll(Colour(0xff171719)); }
    void resized() override {
        auto area=getLocalBounds();
       #if JUCE_IOS
        if(auto* display=Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds()))
            area=display->safeAreaInsets.subtractedFrom(area);
       #endif
        if(area.isEmpty()) return;
        const float zoom=std::min(area.getWidth()/1000.f,area.getHeight()/632.f);
        const int h=tablet ? int(area.getHeight()/zoom) : 632;
        panel.setSize(1000,h);
        panel.setTransform(AffineTransform::scale(zoom).translated(
            area.getCentreX()-500*zoom,area.getCentreY()-h*zoom*.5f));
    }
};
AudioProcessorEditor* Piano::createEditor() {
   #if JUCE_IOS
    return new Editor(*this,true);
   #else
    return new Editor(*this,false);
   #endif
}
#if ! JUCE_IOS
AudioProcessorEditor* pureKeysTabletPreview(AudioProcessor& processor) {
    return new Editor(static_cast<Piano&>(processor),true);
}
#endif
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Piano; }

// Called only by the standalone message thread on controller removal.
void pureKeysMidiDisconnected(juce::AudioProcessor* processor) noexcept {
    if(auto* piano=dynamic_cast<Piano*>(processor)) piano->silence.store(1);
}

void pureKeysConfigureAudioSettings(juce::AudioProcessor* processor,std::function<void()> callback) {
    if(auto* piano=dynamic_cast<Piano*>(processor)) piano->showAudioSettings=std::move(callback);
}
