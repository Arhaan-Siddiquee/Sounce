#pragma once
#include "Model.h"
#include <juce_audio_utils/juce_audio_utils.h>
namespace sounce {
enum class Action { New, Open, Save, SaveAs, Export, Import, Settings, Power, Undo, Redo, PlayPause, Stop, Record, Tap, Home, End, Split, Duplicate, Delete, NextTransient, AddTrack, TrackMenu, ClipMenu, AddClip, Template, LoadSample, PluginMenu, Presets, Actions, Help, Library, Recent, Recover, Archive, ExportMidi, ImportMidi, Learn, Guides, Helpers, Preferences, Relink };
struct Host {
    virtual ~Host()=default;
    virtual Project& project()=0;  // UI thread ONLY
    virtual int selectedTrack() const=0; // index or -1
    virtual int selectedClip() const=0;
    virtual void select(int track,int clip=-1)=0;
    virtual void beginEdit()=0; // before first mutation, once per gesture
    virtual void changed()=0; // publish after mutation (during drag as well)
    virtual void action(Action,int argument=0)=0; // AddTrack uses Kind, Template zero based, LoadSample uses -1 sampler or 0..4 pad
    virtual Status status() const=0;
    virtual void seek(Frame)=0;
    virtual void midi(juce::MidiMessage)=0;
    virtual void guide(juce::String name, juce::String value, juce::String help)=0;
    virtual void editor(int page)=0; // 0 mixer,1 piano,2 steps,3 instrument,4 fx,5 automation,6 heat
    Track* track(){auto& ts=project().tracks;int i=selectedTrack();return i>=0 && i<(int)ts.size()?&ts[(size_t)i]:nullptr;}
    Clip* clip(){auto* t=track();int i=selectedClip();return t && i>=0 && i<(int)t->clips.size()?&t->clips[(size_t)i]:nullptr;}
};
struct Panel : juce::Component {
    virtual void refresh()=0; // called by lead on project, selection or structural change. never destroy active controls in callbacks
    virtual void showPage(int){}
    virtual void guidance(juce::String,juce::String,juce::String){}
};
std::unique_ptr<Panel> makeStudio(Host&, Panel& timeline, Panel& midiEditor, Panel& automation);
std::unique_ptr<Panel> makeMidiEditor(Host&);
void testUI();
void testMidi();
void testAudio();
}
