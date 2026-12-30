// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Model.h"

namespace sounce::pattern {
inline constexpr int drumKeys[]{36,38,39,42,45};
inline constexpr const char* drumNames[]{"Kick","Snare","Clap","Hat","Perc"};
inline constexpr const char* waves[]{"Sine","Saw","Square","Triangle","Reed","Glass"};
inline Frame extent(const Clip& clip) {
    return clip.loopLength>0 ? clip.loopLength : clip.length + clip.offset;
}
inline Frame snap(Frame value, Frame grid) { return ((value + grid/2)/grid)*grid; }
inline void quantize(Clip& clip,Frame grid,float swing) {
    for(auto& note:clip.notes) {
        auto t=snap(note.start,grid);
        if(t>=extent(clip)) t=std::max<Frame>(0,(extent(clip)-1)/grid*grid);
        if(t/grid%2) t+=(Frame)(grid*swing);
        note.start=std::clamp(t,Frame{0},std::max<Frame>(0,extent(clip)-1));
    }
}
inline void loosen(Clip& clip,Frame grid,uint32_t seed) {
    auto noise=[&](){ seed=1664525u*seed+1013904223u;return (int)(seed>>16)/32768.f-1.f; };
    for(auto& note:clip.notes) {
        note.start=std::clamp(note.start+(Frame)(noise()*grid*.06f),Frame{0},std::max<Frame>(0,extent(clip)-1));
        note.velocity=std::clamp(note.velocity+noise()*.07f,.04f,1.f);
    }
}
struct Factory {
    const char* name;
    int wave, voices;
    float attack, decay, sustain, release, cutoff, resonance, lfo;
};
inline constexpr Factory presets[]{
    {"Felt keys",4,1,.006f,.45f,.18f,.34f,2600,.14f,.09f},
    {"Sub pulse",0,1,.003f,.13f,.76f,.12f,880,.18f,0},
    {"Tin pluck",5,1,.001f,.21f,.03f,.13f,6200,.2f,.06f},
    {"Velvet",3,3,.13f,.31f,.7f,.55f,1950,.12f,.15f},
    {"Relay",1,2,.004f,.14f,.35f,.15f,1830,.32f,.05f},
    {"Rush",1,4,.018f,.16f,.72f,.12f,5200,.27f,.1f},
    {"Box bass",2,1,.005f,.36f,.27f,.14f,620,.34f,0},
    {"Drift",5,2,.58f,.38f,.78f,1.6f,3040,.07f,.27f},
    {"Stage",4,3,.24f,.19f,.8f,.97f,2750,.25f,.08f},
    {"Wire",3,1,.001f,.19f,.08f,.18f,4100,.05f,.05f}
};
inline Patch factory(int index) {
    const auto& f=presets[index];
    Patch p; p.wave=f.wave;p.unison=f.voices;
    p.attack=f.attack;p.decay=f.decay;p.sustain=f.sustain;p.release=f.release;
    p.cutoff=f.cutoff;p.resonance=f.resonance;p.lfo=f.lfo;
    return p;
}
}
