#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
namespace sounce {
using Frame = int64_t;
constexpr double rate = 48000.0; // project clock, independent of device
constexpr int maxTracks = 48, maxFx = 6;
struct Sample {
    juce::File file;
    double hz = rate;
    juce::AudioBuffer<float> audio;
};
using Media = std::shared_ptr<const Sample>;
struct Note { Frame start=0, length=6000; int key=60; float velocity=0.8f; };
struct CC { Frame time=0; int number=1, value=0; }; // 128 is pitch wheel (0..16383)
struct Clip {
    juce::String name="Pattern";
    Frame start=0, length=96000, offset=0, fadeIn=0, fadeOut=0, loopLength=0;
    float gain=1;
    Media sample;
    std::vector<Note> notes;
    std::vector<CC> cc;
    Frame end() const {return start+length;}
};
enum class Kind { Audio, Synth, Drums, Sampler, Bus, Return, Folder };
struct Patch {
    int wave=1, unison=1, root=60;
    float attack=.008f, decay=.14f, sustain=.65f, release=.22f, cutoff=4100, resonance=.2f, lfo=0, pitch=0, begin=0, end=1;
    bool reverse=false, loop=false, oneShot=false;
    Media sample;
    std::array<Media, 5> pads{};
};
struct Effect { juce::String type; bool bypass=false; std::array<float,4> p{}; };
struct Point { Frame time=0; float value=0; };
struct Lane { juce::String target; std::vector<Point> points; }; // gain (linear), pan, send, cutoff, fx0.0 etc
struct Plugin {
    virtual ~Plugin()=default;
    virtual void process(juce::AudioBuffer<float>&, juce::MidiBuffer&)=0;
};
struct Track {
    juce::String name="Audio";
    Kind kind=Kind::Audio;
    uint32_t colour=0xff80d4ce;
    int id=1, output=0, sendTo=0, group=0; // ids, 0=master/no send/ungrouped
    float gain=.8f, pan=0, width=1, send=0;
    bool mute=false, solo=false, invert=false, mono=false, pre=false, arm=false, monitor=false;
    Patch patch;
    std::vector<Clip> clips;
    std::vector<Effect> fx;
    std::vector<Lane> lanes;
    juce::String pluginPath, pluginState;
    std::shared_ptr<Plugin> plugin;
};
struct Marker { Frame time=0, length=0; juce::String name; };
struct Project {
    juce::String title="Untitled", author, notes;
    double bpm=120;
    int beats=4, denominator=4;
    float master=.85f;
    bool loop=false, click=false;
    Frame left=0, right=384000;
    std::vector<Track> tracks;
    std::vector<Marker> markers;
    Frame beat() const {return (Frame) std::llround(rate*60/bpm*4/denominator);}
    Frame end() const {Frame e=0; for(auto& t:tracks) for(auto& c:t.clips)e=std::max(e,c.end());return e;}
    int nextId() const {int i=1;for(auto& t:tracks)i=std::max(i,t.id+1);return i;}
};
struct Meter { float l=0,r=0,rms=0; };
struct Status {
    Frame position=0; bool playing=false, recording=false, power=false;
    float cpu=0, memoryMB=0, reduction=0;
    int block=0, xruns=0; double hz=0;
    juce::String device, input, output, message;
    bool midiIn=false,midiOut=false, dirty=false;
    Meter master;
    std::array<Meter,maxTracks> tracks{};
    std::array<float,1024> scope{};
};
struct Param { juce::String name, unit, guide; float low=0, high=1, initial=0; };
struct FxInfo { juce::String type, category; std::vector<Param> params; };
const std::vector<FxInfo>& catalogue();
Effect makeEffect(juce::String type);
double filterMagnitude(const Effect&, double hz, double sampleRate);
const juce::StringArray& templates();
Project makeTemplate(int index);
juce::String kindName(Kind);
inline Track newTrack(Kind k,int id) {
    Track t; t.kind=k;t.id=id;t.name=kindName(k)+" "+juce::String(id);
    constexpr uint32_t colours[]={0xff88ccc8,0xffe5b56e,0xffe68568,0xffaf9acb,0xff88b18c,0xffa6bce6,0xffaeaeb5};
    t.colour=colours[(int)k];return t;
}
}
