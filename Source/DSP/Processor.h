#pragma once
#include "Model.h"

namespace sounce {
double filterMagnitude(const Effect&, double hz, double sampleRate);

namespace fx {
enum Id {
    boost, saturation, soft, hard, mid, crunch, classic, fuzz, highGain, tape,
    lowPass, highPass, bandPass, notch, eq, lowShelf, highShelf,
    compressor, multiband, limiter, gate, expander, transient, leveller,
    delay, pingPong, sync, multiTap, reverb, chorus, flanger, phaser, tremolo, vibrato,
    crusher, imager, gain, matrix, polarity, pitch, keyCompressor, count
};
Id lookup(const juce::String& type);

class Processor {
public:
    Processor(Id, double hz);
    void reset() noexcept;
    float run(juce::AudioBuffer<float>&, std::array<float,4> params, double bpm,
              const juce::AudioBuffer<float>* key=nullptr) noexcept;
    const Id id;
private:
    const float sr;
    struct State {
        float z1{}, z2{}, bass{}, air{}, peak{}, held{}, last{}, low{}, high{};
        float ap[4]{};
    };
    State states[2]{};
    float phase{}, envelope[3]{}, level{}, reduction{};
    int index{}, valid{}, hold{};
    std::array<std::vector<float>,2> line;
    float read(int ch, float age) const noexcept;
};
}
}
