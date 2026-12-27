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

inline Bank load(const juce::File& folder,bool strings=false,bool upright=false,bool compactPiano=false) {
    Bank bank;
    juce::WavAudioFormat wav;
    juce::FlacAudioFormat flac;
    int64_t remaining=(upright?256LL:1792LL)*1024*1024;
    int attacks=0;
    auto files=folder.findChildFiles(juce::File::findFiles,false,"*.flac;*.wav");
    files.sort();
    // Do not thin sparse user banks or change their pitch coverage.
    compactPiano=compactPiano && files.size()>=480 && folder.getChildFile("rel1.flac").existsAsFile();
    for (auto file : files) {
        auto name=file.getFileNameWithoutExtension();
        Sample s{};
        if (upright) {
            auto suffix=name.fromFirstOccurrenceOf("v",false,false);
            if(suffix!="L"&&suffix!="H")continue;
            s.root=rootOf(name.upToFirstOccurrenceOf("v",false,false));
            s.layer=suffix=="L"?1:2;
            struct Loop {const char* name;int first,last;};
            static constexpr Loop loops[]={{"A0vL",244730,333808},{"C1vL",325127,471187},{"D#1vL",412198,566248},{"F#1vL",335793,486976},{"A1vL",348550,524031},{"C2vL",397535,510386},{"D#2vL",425067,585179},{"F#2vL",327987,438561},{"A2vL",240292,361157},{"C3vL",137735,212674},{"D#3vL",188513,255624},{"F#3vL",134294,213980},{"A3vL",173690,283676},{"C4vL",199374,354248},{"D#4vL",111422,184757},{"F#4vL",151730,255601},{"A0vH",226952,310216},{"B0vH",238766,332736},{"C1vH",306378,424657},{"D#1vH",345735,461796},{"F#1vH",240705,351556},{"A1vH",332232,442432},{"B1vH",256475,366932},{"C2vH",256636,376577},{"D#2vH",288169,398441},{"F#2vH",250236,393511},{"B2vH",238940,341297},{"C3vH",196763,307070},{"D#3vH",162986,240314},{"F#3vH",194343,265634},{"A3vH",120679,186801},{"B3vH",163021,227577},{"D#4vH",151896,217597},{"F#4vH",138527,185330}};
            for(auto& loop:loops)if(name==loop.name){s.loopStart=loop.first;s.loopEnd=loop.last;break;}
        } else if (strings) {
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
        // Keep both dynamic extremes and all release, resonance and pedal recordings.
        if (compactPiano && !upright && !strings && s.kind==Sample::Kind::attack) {
            const bool keep=s.layer<=8 ? s.layer%2==1 : s.layer%2==0;
            if (!keep) continue;
        }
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
    } else if(upright) {
        if(attacks!=66)return {};
        for(int n=21;n<=108;++n)for(int layer=1;layer<=2;++layer){
            bool near=false;for(auto& s:bank)if(s.layer==layer && std::abs(s.root-n)<=3)near=true;
            if(!near)return {};
        }
    } else if (!attacks) return {};
    return bank;
}

// Called only during construction. Keep one decoded library per loaded module.
inline std::shared_ptr<const Bank> library(bool strings=false,bool upright=false) {
    static std::mutex mutex;
    static std::weak_ptr<const Bank> cache[3];
    std::lock_guard lock(mutex);
    const int slot=upright?2:strings?1:0;
    if (auto existing=cache[slot].lock()) return existing;
    auto path=juce::SystemStats::getEnvironmentVariable(upright ? "PURE_KEYS_UPRIGHT" : strings ? "PURE_KEYS_STRINGS" : "PURE_KEYS_SAMPLES",{});
   #if JUCE_IOS
    const auto base=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    const bool compactPiano=juce::SystemStats::getMemorySizeInMegabytes()<5500;
   #else
    const auto base=juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("Pure Keys");
    constexpr bool compactPiano=false;
   #endif
    auto folder=path.isEmpty() ? base.getChildFile(upright ? "Pure Upright" : strings ? "Pure Strings" : "Samples") : juce::File(path);
    auto result=std::make_shared<const Bank>(load(folder,strings,upright,compactPiano));
    cache[slot]=result;
    return result;
}
}
