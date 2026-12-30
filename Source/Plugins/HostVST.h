#pragma once
#include "Host.h"
#include "Project/Storage.h"
namespace sounce {
struct Insert final:Plugin {
    std::unique_ptr<juce::AudioPluginInstance> instance;
    int frames=512;double hz=48000;
    explicit Insert(String path,String state,double rate,int block);
    ~Insert()override;
    void process(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
    String snapshot();
    std::unique_ptr<juce::AudioProcessorEditor> editor(bool generic);
};
inline Insert* insert(Track& t){return dynamic_cast<Insert*>(t.plugin.get());}
void snapshot(Project&);
void cloneInserts(Project&,double hz,int block);
}
