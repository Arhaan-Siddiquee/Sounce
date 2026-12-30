#include "Project/Storage.h"
#include "Voices.h"
namespace sounce {
using namespace juce;
Track readMidi(File f,double bpm,int id){
    MidiFile mid; FileInputStream input(f);
    require(input.openedOk() && f.getSize()<32000000 && mid.readFrom(input),"Cannot open MIDI file");
    auto ppq=mid.getTimeFormat();
    if(ppq<=0)mid.convertTimestampTicksToSeconds();
    auto frame=[&](double t){return std::max<Frame>(0,std::llround(t*rate*(ppq>0?60.0/bpm/ppq:1.0)));};
    Track tr=newTrack(Kind::Synth,id);tr.name=f.getFileNameWithoutExtension();Clip c;c.name=tr.name;c.length=1;
    for(int n=0;n<mid.getNumTracks();++n){
        auto& seq=*mid.getTrack(n);
        for(int i=0;i<seq.getNumEvents();++i){
            auto m=seq.getEventPointer(i)->message;auto a=frame(m.getTimeStamp());
            if(m.isNoteOn()){
                auto len=frame(seq.getTimeOfMatchingKeyUp(i))-a;
                if(len<=0)len=(Frame)(rate*15/bpm);
                c.notes.push_back({a,len,m.getNoteNumber(),m.getFloatVelocity()});
                c.length=std::max(c.length,a+len);
            } else if(m.isController()||m.isPitchWheel()){
                c.cc.push_back({a,m.isPitchWheel()?128:m.getControllerNumber(),m.isPitchWheel()?m.getPitchWheelValue():m.getControllerValue()});
                c.length=std::max(c.length,a+1);
            }
        }
    }
    require(!c.notes.empty()||!c.cc.empty(),"No notes or controllers found");
    std::stable_sort(c.notes.begin(),c.notes.end(),[](auto& a,auto& b){return a.start<b.start;});
    std::stable_sort(c.cc.begin(),c.cc.end(),[](auto& a,auto& b){return a.time<b.time;});
    tr.clips.push_back(std::move(c));return tr;
}
void writeMidi(const Project& p, File f){
    MidiFile out;out.setTicksPerQuarterNote(960);MidiMessageSequence tempo;
    tempo.addEvent(MidiMessage::tempoMetaEvent((int)std::round(60000000/p.bpm)));
    tempo.addEvent(MidiMessage::timeSignatureMetaEvent(p.beats,p.denominator));out.addTrack(tempo);
    bool any=false;
    for(auto& t:p.tracks){
        MidiMessageSequence seq;
        auto place=[&](MidiMessage m,Frame time){m.setTimeStamp(double(time)*p.bpm*960/(60*rate));seq.addEvent(m);};
        for(auto& c:t.clips)if(!c.sample){
            auto step=c.loopLength>0?c.loopLength:c.length+c.offset;
            require(step>0&&(c.length/step+1)*(c.notes.size()+c.cc.size())<2000000,"Too many MIDI repeats");
            for(Frame base=c.start-c.offset+(c.offset/step)*step;base<c.end();base+=step){
                for(auto note:c.notes){
                    auto a=std::max(c.start,base+note.start), b=std::min({c.end(),base+step,base+note.start+note.length});
                    if(b>a){place(MidiMessage::noteOn(1,note.key,note.velocity),a);place(MidiMessage::noteOff(1,note.key),b);}
                }
                for(auto e:c.cc)if(base+e.time>=c.start&&base+e.time<c.end()&&e.time<step)
                    place(e.number==128?MidiMessage::pitchWheel(1,e.value):MidiMessage::controllerEvent(1,e.number,e.value),base+e.time);
            }
        }
        if(seq.getNumEvents()){any=true;out.addTrack(seq);}
    }
    require(any,"No MIDI events to export");TemporaryFile temp(f);
    {FileOutputStream stream(temp.getFile());require(stream.openedOk()&&out.writeTo(stream),"MIDI export failed");stream.flush();require(stream.getStatus().wasOk(),"Disk write failed");}
    MidiFile check;{FileInputStream stream(temp.getFile());require(check.readFrom(stream)&&check.getNumTracks()==out.getNumTracks(),"MIDI verification failed");}
    require(temp.overwriteTargetFileWithTemporary(),"Cannot replace MIDI file");
}
}
