#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Bank.h"
#include <iostream>

using namespace juce;
#define CHECK(x) do { if (!(x)) { std::cerr << "Failed line " << __LINE__ << " " #x << '\n'; return 1; } } while(false)

AudioProcessorEditor* pureKeysTabletPreview(AudioProcessor&);
void pureKeysArmLearn(AudioProcessor&,int);

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    TemporaryFile temp;
    auto dir = temp.getFile();
    CHECK(dir.createDirectory().wasOk());
    for (int layer : {1,16}) {
        File f = dir.getChildFile("D#4v"+String(layer)+".wav");
        auto stream = f.createOutputStream();
        CHECK(stream);
        WavAudioFormat wav;
        std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(),48000,2,16,{},0));
        CHECK(writer);
        stream.release();
        AudioBuffer<float> data(2,512);
        for (int i=0;i<512;++i) {
            data.setSample(0,i,.03f*layer);
            data.setSample(1,i,-.25f);
        }
        CHECK(writer->writeFromAudioSampleBuffer(data,0,512));
    }
    auto bank = pure::load(dir);
    CHECK(bank.size()==2 && bank.front().root==63);
    pure::Engine e;
    e.prepare(bank,48000,1);
    e.midi(144,63,127);
    float l[128],r[128];
    e.render(l,r,128,1);
    CHECK(l[127]>.08f && r[127]<-.04f);
    CHECK(dir.getChildFile("A0v2.wav").replaceWithText("invalid"));
    CHECK(pure::load(dir).empty());
    CHECK(dir.deleteRecursively());

    std::unique_ptr<AudioProcessor> p(createPluginFilter());
    if (SystemStats::getEnvironmentVariable("PURE_KEYS_VERIFY","")=="1") {
        const auto folder=SystemStats::getEnvironmentVariable("PURE_KEYS_SAMPLES","");
        if(folder.isNotEmpty()) {
            auto compact=pure::load(File(folder),false,false,true);
            CHECK(compact.size()==401);
            size_t total=0;
            for(auto& s:compact) total+=s.blocks.size()*sizeof(pure::Sample::Block);
            std::cout<<"Compact bank bytes "<<total<<"\n";
            CHECK(total<700ULL*1024*1024);
            e.prepare(compact,48000,1);
            for(int note=21;note<=108;++note) {
                e.panic();
                e.midi(144,note,100);
                CHECK(e.active()>0);
            }
        }
        auto samples=pure::library();
        int counts[5]{};
        for (auto& sample:*samples) ++counts[int(sample.kind)];
        std::cout<<"Attack, release, harmonic counts "<<counts[0]<<" "<<counts[1]<<" "<<counts[2]<<"\n";
        CHECK(counts[0]==480 && counts[1]==88 && counts[2]==69 && counts[3]==4);
        e.prepare(*samples,48000,1);
        CHECK(e.hasReleases());
        for (int note=21;note<=108;++note) {
            int seen=-1;
            for (int v=1;v<=127;++v) {
                int index=pure::Engine::salamanderLayer(v);
                if (index==seen) continue;
                CHECK(index==seen+1);
                seen=index;
                e.panic();
                e.midi(144,note,v);
                float peak=0;
                for (int i=0;i<20;++i) {
                    e.render(l,r,128,1);
                    for (float x:l) peak=std::max(peak,std::abs(x));
                }
                CHECK(peak>0 && std::isfinite(peak));
            }
            CHECK(seen==15);
        }
    }
    p->prepareToPlay(48000,512);
    AudioBuffer<float> audio(2,512);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1,60,1.f),128);
    p->processBlock(audio,midi);
    CHECK(audio.getMagnitude(0,128)==0);
    CHECK(audio.getMagnitude(128,384)>0);
    CHECK(midi.isEmpty());
    // Compare each control against the same dry, sustained note.
    auto render=[&](int parameter) {
        for (int i=1;i<4;++i)
            p->getParameters()[i]->setValueNotifyingHost(i==parameter ? 1.f : (i==1 ? .5f : 0.f));
        p->prepareToPlay(48000,512);
        midi.addEvent(MidiMessage::noteOn(1,60,.75f),0);
        for (int i=0;i<32;++i) p->processBlock(audio,midi);
        return AudioBuffer<float>(audio);
    };
    auto dry=render(0);
    for (int i=1;i<4;++i) {
        auto changed=render(i);
        changed.addFrom(0,0,dry,0,0,512,-1.f);
        CHECK(changed.getMagnitude(0,0,512)>.00001f);
    }
    render(0);
    p->getParameters()[2]->setValueNotifyingHost(.12f);
    MemoryBlock state;
    p->getStateInformation(state);
    p->getParameters()[0]->setValueNotifyingHost(0);
    p->setStateInformation(state.getData(),int(state.getSize()));
    CHECK(std::abs(p->getParameters()[0]->getValue()-.7f)<.0001f);
    // A held note survives CC capture. Recreate the processor from host state.
    auto cc=[&](int channel,int value) {
        midi.addEvent(MidiMessage::controllerEvent(channel,21,value),32);
        p->processBlock(audio,midi);
    };
    pureKeysArmLearn(*p,0);
    midi.addEvent(MidiMessage::noteOn(1,60,.7f),0);
    cc(3,0);
    CHECK(audio.getMagnitude(32,480)>0);
    MemoryBlock mapped;
    p->getStateInformation(mapped);
    p->releaseResources();
    p.reset(createPluginFilter());
    p->setStateInformation(mapped.getData(),int(mapped.getSize()));
    p->prepareToPlay(48000,512);
    cc(2,89);
    cc(3,0);
    CHECK(p->getParameters()[0]->getValue()==.7f);
    cc(3,89);
    cc(3,105);
    CHECK(std::abs(p->getParameters()[0]->getValue()-.83f)<.0001f);
    cc(3,127);
    CHECK(p->getParameters()[0]->getValue()==1.f);
    p->setStateInformation(state.getData(),36);
    cc(3,89);
    cc(3,105);
    CHECK(p->getParameters()[0]->getValue()==.7f);
    CHECK(p->getParameters()[6]->getValue()==0);
    // Introduce the pad under a held note with piano muted, then fade it out.
    p->getParameters()[5]->setValueNotifyingHost(0);
    p->getParameters()[2]->setValueNotifyingHost(0);
    p->prepareToPlay(48000,512);
    pureKeysArmLearn(*p,3);
    midi.addEvent(MidiMessage::noteOn(1,60,.75f),0);
    cc(3,0);
    cc(3,0);
    cc(3,127);
    for(int i=0;i<100;++i) p->processBlock(audio,midi);
    CHECK(audio.getMagnitude(0,512)>.00001f);
    cc(3,0);
    for(int i=0;i<200;++i) p->processBlock(audio,midi);
    CHECK(audio.getMagnitude(0,512)<.00001f);
    p->setStateInformation(state.getData(),int(state.getSize()));
    p->prepareToPlay(48000,512);
    if(argc>=2) {
        std::unique_ptr<AudioProcessorEditor> tablet(pureKeysTabletPreview(*p));
        auto* panel=tablet->getChildComponent(0);
        TextButton* toggle=nullptr;
        MidiKeyboardComponent* keys=nullptr;
        for(auto* child:panel->getChildren()) {
            if(auto* b=dynamic_cast<TextButton*>(child); b && b->getButtonText()=="Hide keys") toggle=b;
            if(auto* k=dynamic_cast<MidiKeyboardComponent*>(child)) keys=k;
        }
        CHECK(toggle && keys && keys->getKeyWidth()==36);
        for(auto size:{Point<int>(1024,768),Point<int>(1194,834),Point<int>(1366,1024)}) {
            tablet->setSize(size.x,size.y);
            for(auto* child:panel->getChildren()) {
                if(!child->isVisible()) continue;
                auto bounds=tablet->getLocalArea(child,child->getLocalBounds());
                CHECK(tablet->getLocalBounds().contains(bounds) && bounds.getHeight()>=44);
            }
        }
        toggle->onClick();
        CHECK(!keys->isVisible());
        toggle->onClick();
        CHECK(keys->isVisible());
        const auto path=SystemStats::getEnvironmentVariable("PURE_KEYS_TABLET_SCREENSHOT","");
        if(path.isNotEmpty()) {
            FileOutputStream shot{File(path)};
            CHECK(shot.openedOk() && shot.setPosition(0));
            shot.truncate();
            CHECK(PNGImageFormat().writeImageToStream(tablet->createComponentSnapshot(tablet->getLocalBounds()),shot));
        }
    }
    if (argc>=2) {
        std::unique_ptr<AudioProcessorEditor> editor(p->createEditor());
        auto image=editor->createComponentSnapshot(editor->getLocalBounds());
        FileOutputStream output{File(argv[1])};
        CHECK(output.openedOk() && output.setPosition(0));
        output.truncate();
        CHECK(PNGImageFormat().writeImageToStream(image,output));
        ComboBox* presets=nullptr;
        TextButton* favorite=nullptr;
        TextButton* preview=nullptr;
        TextButton* stop=nullptr;
        for (auto* child : editor->getChildComponent(0)->getChildren()) {
            if (auto* list=dynamic_cast<ComboBox*>(child)) presets=list;
            if (auto* button=dynamic_cast<TextButton*>(child)) {
                if (button->getButtonText()=="Favorite") favorite=button;
                if (button->getButtonText()=="Play chord") preview=button;
                if (button->getButtonText()=="All notes off") stop=button;
            }
        }
        CHECK(preview && stop && presets && favorite);
        CHECK(presets->getNumItems()==49);
        const auto stringsPath=SystemStats::getEnvironmentVariable("PURE_KEYS_STRINGS_SCREENSHOT","");
        if(stringsPath.isNotEmpty()) {
            CHECK(presets->isItemEnabled(6));
            presets->setSelectedId(6,sendNotificationSync);
            FileOutputStream shot{File(stringsPath)};
            CHECK(shot.openedOk() && shot.setPosition(0));
            shot.truncate();
            CHECK(PNGImageFormat().writeImageToStream(editor->createComponentSnapshot(editor->getLocalBounds()),shot));
            presets->setSelectedId(1,sendNotificationSync);
        }
        CHECK(p->getParameters().size()==7);
        CHECK(p->getParameters()[4]->getName(32)=="Strings");
        CHECK(p->getParameters()[5]->getName(32)=="Piano");
        presets->setSelectedId(1,sendNotificationSync);
        stop->onClick(); p->processBlock(audio,midi);
        p->getParameters()[5]->setValueNotifyingHost(0.f);
        midi.addEvent(MidiMessage::noteOn(1,60,.75f),0);
        for(int i=0;i<20;++i) p->processBlock(audio,midi);
        CHECK(audio.getMagnitude(0,512)<.00001f);
        p->getParameters()[5]->setValueNotifyingHost(1.f);
        for(int i=0;i<20;++i) p->processBlock(audio,midi);
        CHECK(audio.getMagnitude(0,512)>.00001f);
        stop->onClick(); p->processBlock(audio,midi);
        CHECK(presets->isItemEnabled(49)==!pure::library(false,true)->empty());
        // Standalone ambient presets must be audible without any sample library.
        for(int id=30;id<=34;++id) {
            CHECK(presets->isItemEnabled(id));
            stop->onClick();p->processBlock(audio,midi);
            presets->setSelectedId(id,sendNotificationSync);
            midi.addEvent(MidiMessage::noteOn(1,60,.75f),128);
            float peak=0;
            for(int i=0;i<160;++i) {
                p->processBlock(audio,midi);
                CHECK(std::isfinite(audio.getMagnitude(0,512)));
                peak=std::max(peak,audio.getMagnitude(0,512));
            }
            CHECK(peak>.01f && peak<1.f);
        }
        stop->onClick();p->processBlock(audio,midi);
        presets->setSelectedId(1,sendNotificationSync);
        // All Red Stage programs must produce a finite audible signal without external EP samples.
        for (int id=35;id<=48;++id) {
            CHECK(presets->isItemEnabled(id));
            stop->onClick();
            p->processBlock(audio,midi);
            presets->setSelectedId(id,sendNotificationSync);
            midi.addEvent(MidiMessage::noteOn(1,60,.7f),128);
            float peak=0;
            for(int i=0;i<24;++i) {
                p->processBlock(audio,midi);
                CHECK(std::isfinite(audio.getMagnitude(0,512)));
                peak=std::max(peak,audio.getMagnitude(0,512));
            }
            CHECK(peak>.005f && peak<1.f);
        }
        stop->onClick();p->processBlock(audio,midi);
        presets->setSelectedId(1,sendNotificationSync);
        if (argc>=3) {
            auto stream=File(argv[2]).createOutputStream();
            CHECK(stream && stream->setPosition(0));
            stream->truncate();
            WavAudioFormat format;
            std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,16,{},0));
            CHECK(writer);
            stream.release();
            stop->onClick();
            p->processBlock(audio,midi);
            for (int patch=1;patch<=5;++patch) {
                presets->setSelectedId(patch,sendNotificationSync);
                // Identical four-chord phrase with pedal lifts, then two seconds of decay.
                constexpr int chords[][6]={{38,57,62,66,69,76},{35,54,59,62,69,74},
                                           {31,50,59,62,66,71},{38,57,62,66,69,74}};
                constexpr int velocities[]={81,68,77,86,78,102};
                for (int block=0;block<750;++block) {
                    int bar=block/140, beat=block%140;
                    if (bar<4) {
                        if (beat==0 || beat==136)
                            midi.addEvent(MidiMessage::controllerEvent(1,64,beat==0 ? 127 : 0),0);
                        for (int i=0;i<6;++i) {
                            int note=chords[bar][i];
                            if (beat==i*9)
                                midi.addEvent(MidiMessage::noteOn(1,note,uint8(velocities[i]+bar*3)),0);
                            if (beat==90+i*3) midi.addEvent(MidiMessage::noteOff(1,note),0);
                        }
                    }
                    p->processBlock(audio,midi);
                    CHECK(audio.getMagnitude(0,512)<1);
                    CHECK(writer->writeFromAudioSampleBuffer(audio,0,512));
                }
            }
            midi.addEvent(MidiMessage::noteOn(1,60,.6f),0);
            p->processBlock(audio,midi);
        }
        if (argc==5) {
            CHECK(presets->isItemEnabled(6));
            CHECK(pure::library(true)->size()==100);
            stop->onClick();
            p->processBlock(audio,midi);
            presets->setSelectedId(6,sendNotificationSync);
            FileOutputStream shot{File(argv[3])};
            CHECK(shot.openedOk() && shot.setPosition(0));
            shot.truncate();
            CHECK(PNGImageFormat().writeImageToStream(editor->createComponentSnapshot(editor->getLocalBounds()),shot));
            auto stream=File(argv[4]).createOutputStream();
            CHECK(stream && stream->setPosition(0));
            stream->truncate();
            WavAudioFormat format;
            std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,16,{},0));
            CHECK(writer);
            stream.release();
            constexpr int harmony[][5]={{38,45,57,66,76},{35,47,54,62,74},{31,43,59,66,71},
                {33,52,57,64,73},{30,50,57,66,69},{31,47,55,62,71},{33,45,57,64,76},{38,50,57,66,74}};
            float peak=0;
            for (int block=0;block<1875;++block) {
                int bar=block/200,beat=block%200;
                if (bar<8) for (int part=0;part<5;++part) {
                    int n=harmony[bar][part];
                    if (beat==3*part)
                        midi.addEvent(MidiMessage::noteOn(1,n,uint8(55+part*7+(bar%4)*6)),0);
                    if (beat==193+part)
                        midi.addEvent(MidiMessage::noteOff(1,n),0);
                }
                p->processBlock(audio,midi);
                peak=std::max(peak,audio.getMagnitude(0,512));
                CHECK(writer->writeFromAudioSampleBuffer(audio,0,512));
            }
            CHECK(peak>.01f && peak<1);
            presets->setSelectedId(1,sendNotificationSync);
            midi.addEvent(MidiMessage::noteOn(1,60,.6f),0);
            p->processBlock(audio,midi);
        }
        if (argc==6) {
            File folder(argv[5]);
            CHECK(folder.createDirectory().wasOk());
            for (int id=6;id<=17;++id) {
                CHECK(presets->isItemEnabled(id));
                stop->onClick();
                p->processBlock(audio,midi);
                presets->setSelectedId(id,sendNotificationSync);
                auto name=presets->getText();
                CHECK(name.isNotEmpty());
                bool stringsEnabled=false;
                for (auto* child:editor->getChildComponent(0)->getChildren())
                    if (child->getName()=="Strings") stringsEnabled=child->isVisible() && child->isEnabled();
                CHECK(stringsEnabled);
                if (id==11 || id==15 || id==16) {
                    FileOutputStream shot(folder.getChildFile(name+".png"));
                    CHECK(shot.openedOk() && shot.setPosition(0));
                    shot.truncate();
                    CHECK(PNGImageFormat().writeImageToStream(editor->createComponentSnapshot(editor->getLocalBounds()),shot));
                }
                auto stream=folder.getChildFile(name+".wav").createOutputStream();
                CHECK(stream && stream->setPosition(0));
                stream->truncate();
                WavAudioFormat format;
                std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,16,{},0));
                CHECK(writer);
                stream.release();
                constexpr int harmony[][5]={{38,45,57,66,76},{35,47,54,62,74},
                                             {31,43,59,66,71},{38,50,57,66,74}};
                int shift=id==9 ? 12 : id==10 ? -12 : 0;
                float peak=0;
                for (int block=0;block<1125;++block) {
                    int bar=block/220,beat=block%220;
                    if (bar<4) for (int part=0;part<5;++part) {
                        int n=harmony[bar][part]+shift;
                        if (beat==6*part)
                            midi.addEvent(MidiMessage::noteOn(1,n,uint8(61+part*6+bar*5)),0);
                        if (beat==202+part)
                            midi.addEvent(MidiMessage::noteOff(1,n),0);
                    }
                    p->processBlock(audio,midi);
                    peak=std::max(peak,audio.getMagnitude(0,512));
                    CHECK(writer->writeFromAudioSampleBuffer(audio,0,512));
                }
                std::cout<<name<<" peak "<<peak<<std::endl;
                CHECK(peak>.01f && peak<1);
            }
            p->getParameters()[4]->setValueNotifyingHost(.27f);
            MemoryBlock savedMix;
            p->getStateInformation(savedMix);
            p->getParameters()[4]->setValueNotifyingHost(.9f);
            p->setStateInformation(savedMix.getData(),int(savedMix.getSize()));
            CHECK(std::abs(p->getParameters()[4]->getValue()-.27f)<.001f);
            midi.addEvent(MidiMessage::noteOn(1,60,.65f),0);
            p->processBlock(audio,midi);
        }
        presets->setSelectedId(4,sendNotificationSync);
        // Presence's tuned preset values are Tone .43, Reverb .62 and Pad .58.
        CHECK(std::abs(p->getParameters()[1]->getValue()-.43f)<.0001f);
        CHECK(std::abs(p->getParameters()[2]->getValue()-.62f)<.0001f);
        CHECK(std::abs(p->getParameters()[3]->getValue()-.58f)<.0001f);
        CHECK(std::abs(p->getParameters()[0]->getValue()-.7f)<.0001f);
        favorite->onClick();
        CHECK(presets->getItemId(0)==4);
        p->getParameters()[5]->setValueNotifyingHost(.73f);
        MemoryBlock saved;
        p->getStateInformation(saved);
        favorite->onClick();
        presets->setSelectedId(2,sendNotificationSync);
        p->setStateInformation(saved.getData(),int(saved.getSize()));
        MemoryBlock restored;
        p->getStateInformation(restored);
        CHECK(saved==restored);
        CHECK(std::abs(p->getParameters()[5]->getValue()-.73f)<.0001f);
        // State restore must produce audio on a fresh MIDI note; preceding preset checks stop all notes.
        midi.addEvent(MidiMessage::noteOn(1,60,.75f),0);
        p->processBlock(audio,midi);
        CHECK(audio.getMagnitude(0,512)>0);
        stop->onClick();
        p->processBlock(audio,midi);
        CHECK(audio.getMagnitude(0,512)==0);
        preview->onClick();
        p->processBlock(audio,midi);
        CHECK(audio.getMagnitude(0,512)>0);
        stop->onClick();
        p->processBlock(audio,midi);
        CHECK(audio.getMagnitude(0,512)==0);
    }
    p->releaseResources();
    std::cout<<"Stereo WAV and processor checks passed\n";
}
