#pragma once
#include "Model.h"
#include <juce_audio_devices/juce_audio_devices.h>
namespace sounce {
struct Take { juce::File file; int trackId=0; Frame start=0; juce::String error; };
void benchmarkAudio();
class Engine {
public:
    Engine(); ~Engine();
    juce::AudioDeviceManager& devices();
    juce::String power(bool on, const juce::XmlElement* settings=nullptr);
    bool publish(const Project&); // false for invalid graph. copy+prepare outside audio thread
    void seek(Frame);
    void play(bool);
    Status status() const;
    juce::String record(juce::File wav,int trackId,Frame punchIn=-1,Frame punchOut=-1,int countInBars=0);
    Take finish();
    void midi(int trackId, const juce::MidiMessage&);
    // Null backend & offline rendering, no device. Use separate instance for export.
    void prepare(double sampleRate,int blockSize);
    void process(const float* const* input,int inputs,float* const* output,int outputs,int samples);
private:
    struct Impl; std::unique_ptr<Impl> impl;
};
}
