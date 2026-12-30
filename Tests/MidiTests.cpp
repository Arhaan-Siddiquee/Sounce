// SPDX-License-Identifier: AGPL-3.0-only
#include "Voices.h"
#include "MIDI/Pattern.h"
#include <stdexcept>

namespace sounce {
void testMidi() {
    using juce::MidiBuffer;
    using M=juce::MidiMessage;
    auto require=[](bool valid,const char* why){if(!valid)throw std::runtime_error(why);};
    Track track; track.kind=Kind::Synth;
    Clip c; c.start=12;c.length=180;c.offset=20;c.loopLength=100;
    c.notes={{15,10,52,.6f},{30,7,54,.8f}};
    track.clips={c};
    MidiBuffer midi;
    midi.ensureSize(100000);
    schedule(track,0,1,200,midi,false);
    const int expected[]{12,17,22,29,107,117,122,129};
    int i=0;
    for(auto m:midi) {
        require(i<8 && m.samplePosition==expected[i],"MIDI slip, repeat or trim");
        require(m.getMessage().isNoteOn()==(i%2==0),"MIDI on/off pairing");
        ++i;
    }
    require(i==8,"MIDI event count");
    midi.clear();schedule(track,24,1,6,midi,true);
    require(midi.getNumEvents()==2 && midi.getFirstEventTime()==0 && midi.getLastEventTime()==5,"Seek chase");
    c.start=0;c.length=48000;c.loopLength=c.offset=0;c.notes={{128,128,66,.7f}};c.cc={{44,1,121},{50,128,14567}};
    track.clips={c};
    midi.clear();schedule(track,0,1,128,midi,false);
    require(midi.getNumEvents()==2 && midi.getLastEventTime()==50,"Block edge");
    midi.clear();schedule(track,128,1,128,midi,false);
    require(midi.getNumEvents()==1 && midi.getFirstEventTime()==0,"Next block trigger");
    midi.clear();schedule(track,165,1,128,midi,true);
    require(midi.getNumEvents()==4 && midi.getLastEventTime()==91,"CC and pitch chase");
    i=0;
    for(int block=0;block<40;++block) {
        midi.clear();schedule(track,block*9*48000.0/44100,48000.0/44100,9,midi,false);
        i+=midi.getNumEvents();
    }
    require(i==4,"Non-integer device clock");
    auto swing=c;pattern::quantize(swing,128,.25f);
    require(swing.notes[0].start==160,"Swing");
    pattern::loosen(swing,128,45);
    require(swing.notes[0].start>=152 && swing.notes[0].start<=168 && swing.notes[0].velocity!=.7f,"Humanize");

    Voices synth;synth.prepare(48000);
    juce::AudioBuffer<float> block(2,4096);
    auto play=[&](const Track& t,int key,float v,bool chord=false) {
        midi.clear();midi.addEvent(M::noteOn(1,key,v),32);
        if(chord)midi.addEvent(M::noteOn(1,key+7,v),512);
        synth.reset();block.clear();synth.render(t,block,4096,midi);
        require(block.getMagnitude(0,32)==0,"Note started before trigger");
        const float peak=block.getMagnitude(0,4096);
        require(std::isfinite(peak) && peak>.00001f && peak<3,"Invalid instrument signal");
        return block.getRMSLevel(0,0,4096);
    };
    for(int w=0;w<6;++w) {
        track.patch.wave=w;
        const float soft=play(track,64,.25f), loud=play(track,64,1.f), chord=play(track,64,1.f,true);
        require(loud>soft*3.5f && chord>loud,"Wavetable velocity and polyphony");
    }
    track.patch.release=.003f;
    midi.clear();midi.addEvent(M::controllerEvent(1,64,127),0);midi.addEvent(M::noteOff(1,64),10);
    midi.addEvent(M::noteOff(1,71),10);midi.addEvent(M::controllerEvent(1,64,0),2000);
    block.clear();synth.render(track,block,4096,midi);
    require(block.getRMSLevel(0,600,600)>.01f && block.getMagnitude(3600,400)<.0001f,"Sustain pedal release");
    track.kind=Kind::Drums;
    for(auto key:pattern::drumKeys) require(play(track,key,1.f)>.005f,"Kit pad");
    auto sample=std::make_shared<Sample>();
    sample->audio.setSize(1,4);sample->hz=48000;
    for(i=0;i<4;++i)sample->audio.setSample(0,i,(float)i*.2f);
    track.patch.pads[0]=sample;play(track,36,1.f);
    require(block.getSample(1,35)>.41f && block.getSample(0,36)==0,"Pad sample substitution");
    track.kind=Kind::Sampler;track.patch.sample=sample;track.patch.attack=0;track.patch.sustain=1;
    track.patch.reverse=true;track.patch.loop=true;track.patch.begin=.25f;
    play(track,60,1.f);
    require(std::abs(block.getSample(0,32)-.42f)<.0001f && std::abs(block.getSample(1,35)-.42f)<.0001f,
            "Reverse and sample window loop");
    track.patch.loop=false;track.patch.reverse=false;track.patch.begin=0;
    play(track,72,1.f);require(block.getSample(1,33)>.27f && block.getSample(0,34)==0,"Sampler octave mapping");
    track.patch.oneShot=true;
    midi.clear();midi.addEvent(M::noteOn(1,60,1.f),0);midi.addEvent(M::noteOff(1,60),1);
    synth.reset();block.clear();synth.render(track,block,4096,midi);
    require(block.getSample(0,3)>.41f,"One-shot gate");
    require(templates().size()==15,"Factory list");
    for(i=0;i<templates().size();++i) {
        auto project=makeTemplate(i);
        bool sound=false;
        for(auto& t:project.tracks) {
            if(t.clips.empty())continue;
            midi.clear();synth.reset();block.clear();
            schedule(t,0,1,4096,midi,true);
            synth.render(t,block,4096,midi);
            sound |= block.getMagnitude(0,4096)>.00001f;
        }
        require(sound && project.end()>0 && project.title==templates()[i],"Playable factory project");
    }
}
}
