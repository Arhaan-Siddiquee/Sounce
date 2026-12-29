#pragma once
#include "Model.h"
namespace sounce {
class Voices {
public:
    Voices(); ~Voices();
    void prepare(double hz);
    void reset() noexcept;
    // adds to stereo buffer starting at zero, n samples. MIDI offsets are relative to this block
    void render(const Track&,juce::AudioBuffer<float>&,int n,const juce::MidiBuffer&) noexcept;
private:
    struct Impl; std::unique_ptr<Impl> impl;
};
void schedule(const Track&,double position,double framesPerSample,int n,juce::MidiBuffer&,bool chase) noexcept;
}
