// SPDX-License-Identifier: AGPL-3.0-only
#include "Host.h"
#include <stdexcept>

namespace sounce {
namespace {
struct EditorFixture final : Host {
    Project p;
    int notesOn=0,notesOff=0,edits=0,publishes=0,lastKey=-1;
    std::unique_ptr<Panel> panel;
    Project& project() override{return p;}
    int selectedTrack() const override{return 0;}
    int selectedClip() const override{return 0;}
    void select(int,int) override{}
    void beginEdit() override{++edits;}
    void changed() override{++publishes;panel->refresh();}
    void action(Action,int) override{}
    Status status() const override{return {};}
    void seek(Frame) override{}
    void midi(juce::MidiMessage event) override{
        notesOn+=event.isNoteOn();notesOff+=event.isNoteOff();
        if(event.isNoteOn())lastKey=event.getNoteNumber();
    }
    void guide(juce::String,juce::String,juce::String) override{}
    void editor(int page) override{panel->showPage(page);}
};
}
void testMidiEditor() {
    EditorFixture host;
    auto& track=host.p.tracks.emplace_back();
    track.kind=Kind::Synth;
    auto& clip=track.clips.emplace_back();
    host.panel=makeMidiEditor(host);
    auto* panel=host.panel.get();
    panel->setSize(1116,240);panel->setVisible(true);host.editor(1);
    auto mouse=[&](int x,int y,bool right=false,int downX=0,int downY=0) {
        auto now=juce::Time::getCurrentTime();
        auto xy=juce::Point<float>((float)x,(float)y);
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),xy,
            juce::ModifierKeys(right?juce::ModifierKeys::rightButtonModifier:juce::ModifierKeys::leftButtonModifier),
            1,0,0,0,0,panel,panel,now,downX?juce::Point<float>((float)downX,(float)downY):xy,now,1,downX!=0);
    };
    auto click=[&](int x,int y,bool right=false){
        auto e=mouse(x,y,right);panel->mouseDown(e);panel->mouseUp(e);
    };
    auto gesture=[&](int x,int y,int x2,int y2) {
        panel->mouseDown(mouse(x,y));panel->mouseDrag(mouse(x2,y2,false,x,y));panel->mouseUp(mouse(x2,y2));
    };
    auto check=[](bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);};
    click(95,60);
    check(clip.notes.size()==1 && clip.notes[0].key==59 && clip.notes[0].start==0,"Draw piano note");
    gesture(144,60,210,60);
    check(clip.notes[0].length==12000,"Resize note");
    gesture(95,60,159,72);
    check(clip.notes[0].key==58 && clip.notes[0].start==6000,"Move note");
    click(150,221);
    check(clip.notes[0].velocity<.5f,"Velocity lane");
    click(159,72,true);check(clip.notes.empty(),"Erase piano note");
    track.kind=Kind::Drums;host.editor(2);
    click(170,63);check(clip.notes.size()==1 && clip.notes[0].key==36 && clip.notes[0].start==6000,"Drum step");
    click(170,63);check(clip.notes.empty(),"Clear drum step");
    check(host.notesOn==5 && host.notesOff==5,"Audition note balance");
    check(host.edits==7 && host.publishes>=7,"Undo gesture boundaries");
    track.kind=Kind::Synth;host.editor(3);
    auto* rack=panel->getComponentAt(132,200);
    check(rack && rack!=panel,"Instrument keyboard is hidden");
    rack->mouseDown(mouse(132,194));check(host.lastKey==49,"Black key hit area");
    rack->mouseDrag(mouse(132,225,false,132,194));check(host.lastKey==48,"Glissando onto a white key");
    rack->mouseUp(mouse(132,225));check(host.notesOn==host.notesOff,"Release preview after glissando");
    for(auto kind:{Kind::Synth,Kind::Drums,Kind::Sampler}) {
        track.kind=kind;
        for(auto page:{1,2,3}) {
            host.editor(page);
            // Inspect only completed CPU surfaces. Direct2D can defer painting until
            // the graphics context is released, and text rasterization varies by OS.
            juce::Image canvas(juce::Image::RGB,1116,240,true,juce::SoftwareImageType{});
            {
                juce::Graphics graphics(canvas);
                panel->paintEntireComponent(graphics,true);
            }
            juce::Image::BitmapData bitmap(canvas,juce::Image::BitmapData::readOnly);
            int painted=0,highlights=0;
            for(int y=0;y<bitmap.height;y+=3)for(int x=0;x<bitmap.width;x+=3){
                auto pixel=bitmap.getPixelColour(x,y);
                int intensity=pixel.getRed()+pixel.getGreen()+pixel.getBlue();
                painted+=intensity>12;
                highlights+=intensity>320;
            }
            check(painted>20000,"Editor background did not cover the view");
            check(highlights>100,"Editor controls and content did not render");
        }
    }
}
}
