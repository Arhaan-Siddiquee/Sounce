#pragma once
#include "Model.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <map>
#include <stdexcept>
namespace sounce {
using juce::File;
using juce::String;
inline void require(bool ok, String msg) {if(!ok)throw std::runtime_error(msg.toStdString());}
Media decode(File);
Clip audioClip(Media,Frame start);
void saveProject(Project, File manifest, bool backup=true, bool portable=true);
Project openProject(File,juce::StringArray& missing);
void archiveProject(Project,File);
void writeMidi(const Project&,File);
Track readMidi(File,double bpm,int id);
struct History {
    std::vector<Project> past,future;
    void push(const Project& p) {
        if(past.size()>=60) past.erase(past.begin());
        past.push_back(p); future.clear();
    }
    bool move(Project& p, bool undo){
        auto& src=undo?past:future;
        auto& dst=undo?future:past;
        if(src.empty()) return false;
        dst.push_back(std::move(p));p=std::move(src.back());src.pop_back();return true;
    }
};
}
