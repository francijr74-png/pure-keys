#pragma once
#include "Fixture.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace pure {
// Read Salamander-style attack names such as A0v1.wav and D#4v16.wav.
inline std::vector<Sample> load(const juce::File& folder) {
    std::vector<Sample> bank;
    juce::WavAudioFormat wav;
    int64_t remaining = 384LL * 1024 * 1024;
    for (auto file : folder.findChildFiles(juce::File::findFiles, false, "*.wav")) {
        auto name = file.getFileNameWithoutExtension();
        int root = 21;
        while (root <= 108 && juce::MidiMessage::getMidiNoteName(root,true,true,4)
               != name.upToFirstOccurrenceOf("v",false,false)) ++root;
        auto suffix = name.fromFirstOccurrenceOf("v",false,false);
        int layer = suffix.getIntValue();
        if (root > 108 || layer < 1 || layer > 16 || suffix != juce::String(layer)) continue;
        auto input = file.createInputStream();
        if (!input) return {};
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(input.release(), true));
        if (!reader || reader->numChannels != 2 || reader->sampleRate <= 0 ||
            reader->lengthInSamples < 2 || reader->lengthInSamples > remaining/8) return {};
        int count = int(reader->lengthInSamples);
        Sample s{root, layer, reader->sampleRate, {}, {}};
        s.left.resize(count);
        s.right.resize(count);
        float* channels[]{s.left.data(), s.right.data()};
        if (!reader->read(channels, 2, 0, count)) return {};
        for (int i=0; i<count; ++i)
            if (!std::isfinite(s.left[i]) || !std::isfinite(s.right[i])) return {};
        remaining -= count*8LL;
        bank.push_back(std::move(s));
    }
    return bank;
}
}
