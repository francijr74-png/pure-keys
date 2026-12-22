#include <juce_audio_processors/juce_audio_processors.h>
#include "Bank.h"
#include <iostream>

using namespace juce;
#define CHECK(x) do { if (!(x)) { std::cerr << "Failed line " << __LINE__ << " " #x << '\n'; return 1; } } while(false)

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
        for (auto* child : editor->getChildren()) {
            if (auto* list=dynamic_cast<ComboBox*>(child)) presets=list;
            if (auto* button=dynamic_cast<TextButton*>(child)) {
                if (button->getButtonText()=="Favorite") favorite=button;
                if (button->getButtonText()=="Play chord") preview=button;
                if (button->getButtonText()=="All notes off") stop=button;
            }
        }
        CHECK(preview && stop && presets && favorite);
        CHECK(presets->getNumItems()==5);
        if (argc==3) {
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
                for (int block=0;block<300;++block) {
                    int notes[]={48,55,64,71,74};
                    if (block<50 && block%10==0)
                        midi.addEvent(MidiMessage::noteOn(1,notes[block/10],.8f),0);
                    if (block==175)
                        for (int n:notes) midi.addEvent(MidiMessage::noteOff(1,n),0);
                    p->processBlock(audio,midi);
                    CHECK(audio.getMagnitude(0,512)<1);
                    CHECK(writer->writeFromAudioSampleBuffer(audio,0,512));
                }
            }
            midi.addEvent(MidiMessage::noteOn(1,60,.6f),0);
            p->processBlock(audio,midi);
        }
        presets->setSelectedId(4,sendNotificationSync);
        CHECK(p->getParameters()[3]->getValue()>.6f);
        CHECK(std::abs(p->getParameters()[0]->getValue()-.7f)<.0001f);
        favorite->onClick();
        CHECK(presets->getItemId(0)==4);
        MemoryBlock saved;
        p->getStateInformation(saved);
        favorite->onClick();
        presets->setSelectedId(2,sendNotificationSync);
        p->setStateInformation(saved.getData(),int(saved.getSize()));
        MemoryBlock restored;
        p->getStateInformation(restored);
        CHECK(saved==restored);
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
