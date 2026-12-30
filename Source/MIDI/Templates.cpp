// SPDX-License-Identifier: AGPL-3.0-only
#include "MIDI/Pattern.h"

namespace sounce {
namespace {
// Each row defines the kit, pitched pattern and voicing for a two-bar phrase.
// The strings are independent 16-step grids, x is an accent and o is a ghost.
struct Scene {
    const char* name;
    int bpm, root, patch, bass;
    float swing;
    const char *kick,*back,*hat,*perc,*keys;
    int intervals[4];
};
constexpr Scene scenes[]{
    {"Lo-Fi",78,48,0,1,.17f,"x.....o...x....o","....x.......x...","x.o.x...x.o...o.",".......o.......o","x.....o...x.....",{0,5,3,-2}},
    {"Boom Bap",91,50,4,6,.21f,"x..o..x...o..x..","....x......ox...","x.o.x.o.x.o.x.o.","..o.......o.....","..x....o..x...o.",{0,-2,5,3}},
    {"Trap",142,46,2,1,.04f,"x....o.x..x.....","........x.......","x.xox.x.x.x.xooo","..o...........o.","x..o..x..o..x...",{0,0,7,3}},
    {"Rage",154,47,5,6,0,"x..o..x..x...o..","........x....o..","x.x.x..ox.x.xo.o","....o......o....","x.x....xx.x..o..",{0,3,-2,5}},
    {"Hip-Hop",95,51,9,1,.14f,"x......xx..o....","....x.......x..o","x...x...x.o.x.o.","...o......x.....","x....o.x..x.....",{0,-5,3,-2}},
    {"EDM",128,50,5,6,0,"x...x...x...x...","....x.......x...","..x...x...x...xo","...o.......o....","..x...x...x..o.x",{0,7,5,3}},
    {"House",124,49,0,6,.07f,"x...x...x...x...","....x.......x...","..x.o.x...x.o.x.","...o...o.....x..","..x..o....x..o..",{0,5,-2,3}},
    {"Techno",134,45,4,6,.02f,"x...x...x...x...","....o.......x...","o.x.o.xoo.x.o.x.","...x..o..x....o.","...x..x..o..x..o",{0,0,1,0}},
    {"Ambient",65,53,7,3,0,"x...............","................","......o.........",".............o..","x...............",{0,7,5,3}},
    {"Cinematic",84,50,8,3,0,"x.......o..x....","............o...","................","......o.......x.","x.......o.......",{0,-2,5,7}},
    {"Acoustic",108,52,9,0,.06f,"x.......o.......","....o.......o...","..o...o...o...o.","...x.......o....","x.o..ox.x.o..ox.",{0,5,7,3}},
    {"Vocal recording",100,48,0,1,.04f,"x.......x.......","....o.......o...","..o...o...o...o.","................","x.....o.x.......",{0,5,3,7}},
    {"Podcast",92,53,9,1,.09f,"x.......o.......","....o.......o...","..o.......o.....",".......o.......x","x...o..ox...o...",{0,7,3,5}},
    {"Voiceover",72,50,3,1,0,"................","................","................","..o.......o.....","x.......o.......",{0,5,3,7}},
    {"Minimal Electronic",118,49,2,1,.12f,"x...o...x...x...","....o.......x...","..x...o...x...o.","...o.....o....x.","...o..x....o..x.",{0,7,-2,0}}
};
Effect effect(const char* name,float value) {
    auto fx=makeEffect(name);fx.p[0]=value;return fx;
}
}
const juce::StringArray& templates() {
    static const auto names=[](){juce::StringArray result;for(auto& s:scenes) result.add(s.name);return result;}();
    return names;
}
Project makeTemplate(int index) {
    Project project;
    if(index<0 || index>=(int)std::size(scenes)) return project;
    const auto& s=scenes[index];
    bool recording=index>=11 && index<=13;
    project.title=s.name;project.bpm=s.bpm;
    const Frame bar=project.beat()*project.beats;
    project.left=0;project.right=bar*4;project.loop=!recording;
    if(recording) {
        auto voice=newTrack(Kind::Audio,project.nextId());
        voice.name=index==11?"Lead vocal":index==12?"Host":"Narration";voice.arm=true;
        voice.fx={effect("High Pass",78),effect("Noise Gate",-49),effect("Compressor",-18)};
        project.tracks.push_back(voice);
        if(index==12) {
            voice.id=project.nextId();voice.name="Guest";voice.arm=false;
            project.tracks.push_back(voice);
        }
    }
    const int id=project.nextId();
    auto drums=newTrack(Kind::Drums,id),keys=newTrack(Kind::Synth,id+1),bass=newTrack(Kind::Synth,id+2);
    auto bus=newTrack(Kind::Bus,id+3);bus.name=recording?"Cue bed":"Music";
    bus.gain=recording?.32f:.9f;bus.fx={effect("Compressor",-12)};
    keys.name=pattern::presets[s.patch].name;
    keys.patch=pattern::factory(s.patch);keys.gain=.52f;
    keys.fx={effect("Reverb",index==8?.83f:.32f)};
    if(index==2 || index==7 || index==14) keys.fx.insert(keys.fx.begin(),effect("Delay",45000.f/s.bpm));
    drums.name="Five pads";drums.gain=index==8?.18f:.72f;
    drums.fx={effect("Saturation",index==0?4.f:1.f)};
    bass.name="Foundation";bass.colour=0xff8cbfbd;bass.gain=.78f;
    bass.patch=pattern::factory(s.bass);
    for(auto* track:{&drums,&keys,&bass}) {
        track->output=bus.id;
        Clip c;c.name=track->name;c.length=recording?bar*2:bar*4;c.loopLength=bar*2;
        track->clips.push_back(c);
    }
    const char* lanes[]{s.kick,s.back,s.hat,s.perc};
    const int hits[]{36,index==2 || index==6 || index==5?39:38,42,45};
    for(int i=0;i<32;++i) {
        const int step=i%16;
        auto time=bar*i/16+(Frame)((i%2)*s.swing*bar/16);
        int root=s.root+s.intervals[i/8];
        for(int lane=0;lane<4;++lane) {
            const auto note=lanes[lane][step];
            if(note=='.') continue;
            float v=note=='x'?.88f:.49f;
            if(lane==2) v*=.77f;
            drums.clips[0].notes.push_back({time,bar/22,hits[lane],v});
        }
        if(i==30 && !recording && index!=8) drums.clips[0].notes.push_back({time,bar/16,39,.45f});
        if(s.keys[step]!='.') {
            float v=s.keys[step]=='x'?.77f:.49f;
            const int size=index==8 || index==9 || index==13?14:index==3 || index==7?2:4;
            for(int delta:{0,3,7}) {
                const auto key=root+delta+(i>=16 && delta==0?12:0);
                keys.clips[0].notes.push_back({time,bar*size/16,key,v});
            }
        }
        if(i%8==0 || (i%8==6 && !recording && index!=8 && index!=9))
            bass.clips[0].notes.push_back({time,bar*(i%8?2:6)/16,root-12+(i%8?7:0),.84f});
    }
    project.tracks.insert(project.tracks.end(),{drums,keys,bass,bus});
    project.markers.push_back({0,0,recording?"Intro":"A"});
    project.markers.push_back({bar*2,0,recording?"Voice":"Repeat"});
    return project;
}
}
