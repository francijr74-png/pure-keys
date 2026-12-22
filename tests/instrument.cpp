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
    MemoryBlock state;
    p->getStateInformation(state);
    p->getParameters()[0]->setValueNotifyingHost(0);
    p->setStateInformation(state.getData(),int(state.getSize()));
    CHECK(std::abs(p->getParameters()[0]->getValue()-.7f)<.0001f);
    if (argc==2) {
        std::unique_ptr<AudioProcessorEditor> editor(p->createEditor());
        auto image=editor->createComponentSnapshot(editor->getLocalBounds());
        FileOutputStream output{File(argv[1])};
        CHECK(output.openedOk() && output.setPosition(0));
        output.truncate();
        CHECK(PNGImageFormat().writeImageToStream(image,output));
        TextButton* preview=nullptr;
        TextButton* stop=nullptr;
        for (auto* child : editor->getChildren()) {
            if (auto* button=dynamic_cast<TextButton*>(child)) {
                if (button->getButtonText()=="Play chord") preview=button;
                if (button->getButtonText()=="All notes off") stop=button;
            }
        }
        CHECK(preview && stop);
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
