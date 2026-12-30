#pragma once
#include "DSP/Processor.h"
#include "Voices.h"

namespace sounce::mixer {
using Block=juce::AudioBuffer<float>;
struct Event {
    int id{}, bytes{};
    std::array<juce::uint8,3> data{};
};
struct Insert {
    std::shared_ptr<fx::Processor> processor;
    std::array<const Lane*,4> controls{};
};
struct Channel {
    std::shared_ptr<Voices> voices;
    std::vector<Insert> inserts;
    std::shared_ptr<Block> audio,key;
    int index=0,output=-1,send=-1;
    bool audible=true,chase=true;
    const Lane *gain=nullptr,*pan=nullptr,*amount=nullptr,*cutoff=nullptr;
};
struct Graph {
    Project project;
    std::vector<Channel> channels;
    std::vector<int> order;
    int quantum=512;
    double hz=rate;
    bool compile(const Project&,double hz,int block,const Graph* previous);
    void reset(bool clearFx) noexcept;
    void render(Block& master, const float* inL,const float* inR,double pos,bool playing,
                juce::MidiBuffer& midi,const Event* events,int eventCount,bool panic,
                Meter* meters,float& reduction) noexcept;
};
Meter measure(const Block&) noexcept;
}
