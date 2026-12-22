#pragma once
#include "Fixture.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <mutex>

namespace pure {
using Bank=std::vector<Sample>;
inline int rootOf(const juce::String& name) {
    for (int note=21;note<=108;++note)
        if (juce::MidiMessage::getMidiNoteName(note,true,true,4)==name) return note;
    return -1;
}

inline Bank load(const juce::File& folder,bool strings=false) {
    Bank bank;
    juce::WavAudioFormat wav;
    juce::FlacAudioFormat flac;
    int64_t remaining=1792LL*1024*1024;
    int attacks=0;
    auto files=folder.findChildFiles(juce::File::findFiles,false,"*.flac;*.wav");
    files.sort();
    for (auto file : files) {
        auto name=file.getFileNameWithoutExtension();
        Sample s{};
        if (strings) {
            auto fields=juce::StringArray::fromTokens(name,"_","");
            if (fields.size()!=3 || !fields[0].startsWith("S")) continue;
            int desk=fields[0].substring(1).getIntValue();
            s.root=fields[1].getIntValue();
            if (desk<0 || desk>3 || s.root>108 || (fields[2]!="0" && fields[2]!="1")) continue;
            s.layer=desk*2+fields[2].getIntValue();
            s.kind=Sample::Kind::bowed;
        } else if (name=="pedalD1" || name=="pedalD2" || name=="pedalU1" || name=="pedalU2") {
            s.kind=Sample::Kind::pedal;
            s.root=60;
            s.layer=(name[5]=='D' ? 2 : 0)+name.substring(6).getIntValue()-1;
        } else if (name.startsWith("rel")) {
            int index=name.substring(3).getIntValue();
            if (index<1 || index>88 || name!="rel"+juce::String(index)) continue;
            s.root=20+index;
            s.kind=Sample::Kind::release;
        } else if (name.startsWith("harm")) {
            s.kind=Sample::Kind::harmonic;
            s.layer=name.startsWith("harmV3") ? 3 : name.startsWith("harmL") ? 2 : 1;
            s.root=rootOf(name.substring(s.layer==3 ? 6 : 5));
        } else {
            s.root=rootOf(name.upToFirstOccurrenceOf("v",false,false));
            auto suffix=name.fromFirstOccurrenceOf("v",false,false);
            s.layer=suffix.getIntValue();
            if (s.layer<1 || s.layer>16 || suffix!=juce::String(s.layer)) continue;
        }
        if (s.root<21) continue;
        auto input=file.createInputStream();
        if (!input) return {};
        juce::AudioFormat* format=&wav;
        if (file.hasFileExtension("flac")) format=&flac;
        std::unique_ptr<juce::AudioFormatReader> reader(format->createReaderFor(input.release(),true));
        if (!reader || reader->numChannels!=2 || reader->sampleRate<=0 ||
            reader->lengthInSamples<2 || reader->lengthInSamples>12000000) return {};
        int count=int(reader->lengthInSamples);
        remaining-=int64_t((count+255)/256)*sizeof(Sample::Block);
        if (remaining<0) return {};
        s.rate=reader->sampleRate;
        s.left.resize(count);
        s.right.resize(count);
        float* channels[]{s.left.data(),s.right.data()};
        if (!reader->read(channels,2,0,count)) return {};
        for (int i=0;i<count;++i)
            if (!std::isfinite(s.left[i]) || !std::isfinite(s.right[i])) return {};
        s.compact();
        if (s.kind==Sample::Kind::attack) ++attacks;
        bank.push_back(std::move(s));
    }
    if (strings) {
        bool mapped[8]{};
        for (auto& s:bank) mapped[s.layer]=true;
        for (bool found:mapped) if (!found) return {};
    } else if (!attacks) return {};
    return bank;
}

// Called only during construction. Keep one decoded library per loaded module.
inline std::shared_ptr<const Bank> library(bool strings=false) {
    static std::mutex mutex;
    static std::weak_ptr<const Bank> cache[2];
    std::lock_guard lock(mutex);
    if (auto existing=cache[strings].lock()) return existing;
    auto path=juce::SystemStats::getEnvironmentVariable(strings ? "PURE_KEYS_STRINGS" : "PURE_KEYS_SAMPLES",{});
    auto folder=path.isEmpty() ? juce::File::getSpecialLocation(juce::File::userMusicDirectory)
        .getChildFile(strings ? "Pure Keys/Pure Strings" : "Pure Keys/Samples") : juce::File(path);
    auto result=std::make_shared<const Bank>(load(folder,strings));
    cache[strings]=result;
    return result;
}
}
