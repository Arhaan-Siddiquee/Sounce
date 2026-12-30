// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "DesignSystem/Hardware.h"
#include "MIDI/Pattern.h"

namespace sounce::ui {
struct InstrumentRack : Panel {
    Host& h;
    Dial attack,decay,sustain,release,cutoff,resonance,lfo,unison,pitch,start,end,root;
    Key preset,wave,load,reverse,loop,oneShot,plus,minus;
    std::array<Key,5> pads;
    int low=48,held=-1;
    explicit InstrumentRack(Host& host):h(host) {
        auto dial=[&](Dial& d,Param param,auto member,Colour c=amber){
            d.bind(*this,h,param,[this,member]{
                auto* t=h.track();return t?(float)(t->patch.*member):0.f;
            },[this,member](float v){
                auto* t=h.track();if(!t)return;
                if constexpr(std::is_same_v<decltype(member),int Patch::*>) t->patch.*member=juce::roundToInt(v);
                else t->patch.*member=v;
            },c);
        };
        dial(attack,{"Attack","s","Time to reach full level. Lower it for a faster onset.",0,2,.008f},&Patch::attack);
        dial(decay,{"Decay","s","Time to fall to the sustain level.",.001f,2,.14f},&Patch::decay);
        dial(sustain,{"Sustain","ratio%","Level while a note is held.",0,1,.65f},&Patch::sustain);
        dial(release,{"Release","s","Fade time after key release.",.002f,4,.22f},&Patch::release);
        dial(cutoff,{"Cutoff","Hz","Lower to attenuate bright harmonics.",30,20000,4100},&Patch::cutoff,cyan);
        dial(resonance,{"Resonance","ratio%","Emphasise the filter edge.",0,1,.2f},&Patch::resonance,cyan);
        dial(lfo,{"Vibrato","ratio%","Depth of the 5.2 Hz pitch oscillator.",0,1,0},&Patch::lfo,cyan);
        dial(unison,{"Unison","","Stack up to four detuned oscillators.",1,4,1},&Patch::unison,cyan);
        dial(pitch,{"Tune","st","Transpose all voices in semitones.",-24,24,0},&Patch::pitch);
        dial(root,{"Root","MIDI","The key that plays the original sample pitch.",0,127,60},&Patch::root,cyan);
        auto window=[this](Dial& d,bool left) {
            d.bind(*this,h,{left?"Start":"End","ratio%","Drag to trim the playback window.",0,1,left?0.f:1.f},
                [this,left](){auto* t=h.track();return !t?0.f:left?t->patch.begin:t->patch.end;},
                [this,left](float v){if(auto* t=h.track()) {
                    if(left)t->patch.begin=std::clamp(v,0.f,std::max(0.f,t->patch.end-.001f));
                    else t->patch.end=std::clamp(v,std::min(1.f,t->patch.begin+.001f),1.f);
                }},cyan);
        };
        window(start,true);window(end,false);
        preset.bind(*this,"FACTORY",[this]{
            if(!h.track())return;
            int id=h.track()->id;
            PopupMenu m;
            for(int i=0;i<(int)std::size(pattern::presets);++i) m.addItem(i+1,pattern::presets[i].name);
            menu(preset,m,[this,id](int choice){
                if(auto* t=byId(h,id);t && t->kind==Kind::Synth) change(h,[=]{t->patch=pattern::factory(choice-1);});
            });
        },"Choose a complete synthesizer preset.");
        wave.bind(*this,"WAVE",[this]{
            if(!h.track())return;
            int id=h.track()->id;
            PopupMenu m;
            for(int i=0;i<6;++i)m.addItem(i+1,pattern::waves[i],true,h.track()->patch.wave==i);
            menu(wave,m,[this,id](int choice){
                if(auto* t=byId(h,id);t && t->kind==Kind::Synth)change(h,[=]{t->patch.wave=choice-1;});
            });
        },"Choose a band-limited oscillator.",cyan);
        load.bind(*this,"LOAD",[this]{h.action(Action::LoadSample,-1);},"Load a sample and play it from the keys.");
        auto toggle=[this](Key& k,String name,String help,bool Patch::*member) {
            k.bind(*this,name,[this,member]{if(auto* t=h.track())change(h,[=]{t->patch.*member=!(t->patch.*member);});},help,cyan);
        };
        toggle(reverse,"REV","Reverse the current sample window.",&Patch::reverse);
        toggle(loop,"LOOP","Repeat the sample while a key is held.",&Patch::loop);
        toggle(oneShot,"1 SHOT","Play the entire sample regardless of key release.",&Patch::oneShot);
        for(int i=0;i<5;++i)
            pads[(size_t)i].bind(*this,"LOAD",[this,i]{h.action(Action::LoadSample,i);},"Replace this pad with a sample.",cyan);
        minus.bind(*this,"OCT -",[this]{low=std::max(0,low-12);repaint();},"Play a lower octave.");
        plus.bind(*this,"OCT +",[this]{low=std::min(84,low+12);repaint();},"Play a higher octave.");
    }
    void refresh() override {resized();repaint();}
    Rect keyboard() const {return {90,getHeight()-56,getWidth()-180,50};}
    // White keys cover the entire lower row. Accidentals sit above the gaps.
    Rect pianoKey(int i) const {
        constexpr int offsets[]{0,1,1,2,2,3,4,4,5,5,6,6};
        const auto keys=keyboard();
        const auto w=keys.getWidth();
        const int slot=7*(i/12)+offsets[i%12];
        const int x=keys.getX()+slot*w/21;
        if(juce::MidiMessage::isMidiNoteBlack(low+i)) {
            const int width=w/36;
            return {x-width/2,keys.getY(),width,keys.getHeight()*3/5};
        }
        return {x,keys.getY(),keys.getX()+(slot+1)*w/21-x,keys.getHeight()};
    }
    int keyAt(juce::Point<int> point) const {
        if(keyboard().contains(point))
            for(bool blackKey:{true,false})for(int i=0;i<36;++i)
                if(juce::MidiMessage::isMidiNoteBlack(low+i)==blackKey && pianoKey(i).contains(point))
                    return low+i;
        return -1;
    }
    Rect drumPad(int i) const {
        const int w=(getWidth()-145)/5;
        return {10+i*w,11,w-10,getHeight()-65};
    }
    void resized() override {
        const auto* t=h.track();if(!t)return;
        const auto& p=t->patch;
        const bool synth=t->kind==Kind::Synth,kit=t->kind==Kind::Drums,sampler=t->kind==Kind::Sampler;
        for(auto* item:{&wave,&preset})item->setVisible(synth);
        for(auto* item:{&load,&reverse,&loop,&oneShot})item->setVisible(sampler);
        oneShot.setEnabled(!p.loop);
        reverse.latch(p.reverse);loop.latch(p.loop);oneShot.latch(p.oneShot&&!p.loop);
        minus.setVisible(!kit);plus.setVisible(!kit);
        minus.setBounds(8,getHeight()-46,74,30);plus.setBounds(getWidth()-82,getHeight()-46,74,30);
        for(int i=0;i<5;++i) {
            auto& k=pads[(size_t)i];
            k.setVisible(kit);if(!kit)continue;
            auto r=drumPad(i);
            k.setBounds(r.getX(),r.getBottom()+8,r.getWidth(),33);
            k.setButtonText(p.pads[(size_t)i]?p.pads[(size_t)i]->file.getFileName():"LOAD SAMPLE");
        }
        for(auto* d:{&attack,&decay,&sustain,&release})d->setVisible(!kit);
        for(auto* d:{&cutoff,&resonance,&lfo,&unison})d->setVisible(synth);
        for(auto* d:{&start,&end,&root})d->setVisible(sampler);
        if(kit) {pitch.setBounds(getWidth()-130,18,120,getHeight()-36);return;}
        int w=synth?168:250,y=5,high=getHeight()-67;
        wave.setButtonText("OSC   /   "+String(pattern::waves[std::clamp(p.wave,0,5)]).toUpperCase());
        wave.setBounds(12,high/2-8,142,28);
        preset.setBounds(12,high/2+26,142,28);
        load.setBounds(10,high-25,56,28);reverse.setBounds(70,high-25,46,28);
        loop.setBounds(120,high-25,52,28);oneShot.setBounds(176,high-25,64,28);
        const auto step=(getWidth()-w-6)/(synth?9:8);
        for(auto* d:{&attack,&decay,&sustain,&release,&pitch,&cutoff,&resonance,&lfo,&unison,&start,&end,&root}) {
            if(d->isVisible()){d->setBounds(w,y,step,high);w+=step;}
        }
        cutoff.automation=std::any_of(t->lanes.begin(),t->lanes.end(),[](const auto& lane){return lane.target=="cutoff" && !lane.points.empty();});
    }
    void paint(Graphics& g) override {
        auto* t=h.track();if(!t)return;
        const auto& p=t->patch;
        gradient(g,getLocalBounds(),plate,bg);
        if(t->kind==Kind::Drums) {
            for(int i=0;i<5;++i) {
                auto r=drumPad(i);bool active=held==pattern::drumKeys[i];
                recessed(g,r);
                gradient(g,r.reduced(3),active?amber:Colour(0xff44474a),active?amber.darker(.3f):plate,4);
                led(g,r.getX()+17,r.getY()+17,amber,active);
                text(g,r.reduced(12),String(pattern::drumNames[i]).toUpperCase(),18,active?black:white,Justification::centred,true);
                text(g,r.removeFromBottom(36),String("MIDI  ")+String(pattern::drumKeys[i]),12,active?black:dim);
            }
            return;
        }
        if(t->kind==Kind::Synth) {
            text(g,{10,5,148,getHeight()/2-50},"POLY  /  24",15,cyan,Justification::centred,true);
        } else {
            Rect r(10,8,230,getHeight()-106);recessed(g,r);
            if(!p.sample || !p.sample->audio.getNumChannels())text(g,r,"Load audio to play",14,dim);
            else {
                auto& data=p.sample->audio;
                text(g,r.removeFromTop(23).reduced(6,0),p.sample->file.getFileName(),12,white);
                r.reduce(6,6);
                for(int x=0;x<r.getWidth() && data.getNumSamples();++x) {
                    int a=(int)((int64_t)x*data.getNumSamples()/r.getWidth());
                    float m=data.getMagnitude(0,a,std::min({128,std::max(1,data.getNumSamples()/r.getWidth()),data.getNumSamples()-a}));
                    float hgt=std::max(1.f,std::min(1.f,m)*r.getHeight()/2);
                    const auto phase=(float)x/r.getWidth();
                    g.setColour(phase>=p.begin && phase<p.end?cyan:dim.darker(.6f));
                    g.drawVerticalLine(r.getX()+x,r.getCentreY()-hgt,r.getCentreY()+hgt);
                }
            }
        }
        recessed(g,keyboard());
        for(bool dark:{false,true})for(int i=0;i<36;++i) {
            if(juce::MidiMessage::isMidiNoteBlack(low+i)!=dark)continue;
            auto k=pianoKey(i).withTrimmedRight(1).withTrimmedBottom(2);
            if(dark) {
                g.setColour(black.withAlpha(.55f));
                g.fillRoundedRectangle(k.expanded(1).translated(0,2).toFloat(),2);
            }
            const auto keyColour=held==low+i?amber:dark?plate:white;
            gradient(g,k,keyColour.brighter(.07f),keyColour.darker(dark?.55f:.12f),2);
            if(i%12==0)text(g,k.removeFromBottom(16),juce::MidiMessage::getMidiNoteName(low+i,true,true,4),11,black);
        }
    }
    void releaseKey() {
        if(held>=0)h.midi(juce::MidiMessage::noteOff(1,held));
        held=-1;repaint();
    }
    void mouseDown(const MouseEvent& e) override {
        if(!h.track())return;
        if(h.track()->kind==Kind::Drums) {
            for(int i=0;i<5;++i)if(drumPad(i).contains(e.getPosition()))held=pattern::drumKeys[i];
        } else held=keyAt(e.getPosition());
        if(held>=0)h.midi(juce::MidiMessage::noteOn(1,held,.86f));
        repaint();
    }
    void mouseDrag(const MouseEvent& e) override {
        if(!h.track() || h.track()->kind==Kind::Drums || !keyboard().contains(e.getMouseDownPosition()))return;
        int key=keyAt(e.getPosition());
        if(key==held)return;
        releaseKey();held=key;
        if(held>=0)h.midi(juce::MidiMessage::noteOn(1,held,.86f));
    }
    void mouseUp(const MouseEvent&) override {releaseKey();}
};
}
