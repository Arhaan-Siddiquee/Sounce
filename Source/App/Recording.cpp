#include "Workstation.h"
namespace sounce {
using namespace juce;
void Workstation::handleIncomingMidiMessage(MidiInput*,const MidiMessage& m){
    if(m.getRawDataSize()>3)return;
    engine.midi(midiTrack.load(),m);
    const ScopedLock lock(inboxLock);
    if(inbox.size()<4096)inbox.push_back(m);
}
void Workstation::midi(MidiMessage m){
    engine.midi(midiTrack.load(),m);midiEvent(m,false);
}
void Workstation::midiEvent(MidiMessage m,bool incoming){
    double now=Time::getMillisecondCounterHiRes();
    if(incoming)inTime=now;
    if(!testMode)if(auto* out=engine.devices().getDefaultMidiOutput()){
        if(!incoming||prefs.getBoolValue("thru",false)){out->sendMessageNow(m);outTime=now;}
    }
    if(m.isController()){
        String key="cc"+String(m.getControllerNumber());
        if(learning){prefs.setValue(key,learnTarget);learning=false;guide("MAPPED",key,"Movement now controls the selected parameter.");return;}
        int mapping=prefs.getIntValue(key,0);
        if(mapping&&track()){
            float v=m.getControllerValue()/127.f;beginEdit();
            switch(mapping){
                case 1:track()->gain=v*1.5f;break;case 2:track()->pan=2*v-1;break;
                case 3:track()->send=v;break;case 4:track()->patch.cutoff=20*std::pow(1000.f,v);break;
                case 5:session.master=v*1.5f;break;
            }
            changed();return;
        }
    }
    if(!midiRecording)return;
    Frame pos=std::max<Frame>(0,status().position-performance.start);
    if(m.isNoteOnOrOff()){
        int& index=held[(size_t)m.getNoteNumber()];
        if(index>=0){auto& n=performance.notes[index];n.length=std::max<Frame>(1,pos-n.start);index=-1;}
        if(m.isNoteOn()){index=(int)performance.notes.size();performance.notes.push_back({pos,1,m.getNoteNumber(),m.getFloatVelocity()});}
    }else if(m.isController()||m.isPitchWheel())
        performance.cc.push_back({pos,m.isPitchWheel()?128:m.getControllerNumber(),m.isPitchWheel()?m.getPitchWheelValue():m.getControllerValue()});
    performance.length=std::max(performance.length,pos+1);
}
void Workstation::startRecording(){
    if(!testMode&&!status().power){enable();if(!status().power){showDevice();return;}}
    int index=ti;
    if(!track()||!track()->arm){
        for(int i=0;i<(int)session.tracks.size();++i)if(session.tracks[i].arm){index=i;break;}
    }
    if(index<0||session.tracks[index].kind>=Kind::Bus){
        require(session.tracks.size()<maxTracks,"No free tracks");beginEdit();index=(int)session.tracks.size();
        session.tracks.push_back(newTrack(Kind::Audio,session.nextId()));changed();
    }
    select(index);auto& t=*track();recordId=t.id;
    if(t.kind!=Kind::Audio){
        held.fill(-1);performance=Clip{};performance.name="MIDI take";performance.start=status().position;
        if(session.loop&&(performance.start<session.left||performance.start>=session.right)){seek(session.left);performance.start=session.left;}
        performance.length=1;midiRecording=true;engine.play(true);return;
    }
    if(!testMode){
        auto* device=engine.devices().getCurrentAudioDevice();
        require(device&&!device->getActiveInputChannels().isZero(),"Enable an input channel in Audio before recording.");
    }
    auto root=File(prefs.getValue("recordings",dataDir.getChildFile("Recordings").getFullPathName()));
    require(root.createDirectory().wasOk(),"Cannot access recording folder");
    bool punch=prefs.getBoolValue("punch");
    if(session.loop&&!punch)seek(session.left);
    auto path=root.getNonexistentChildFile("Take-"+Time::getCurrentTime().formatted("%Y%m%d-%H%M%S"),".wav",true);
    auto error=engine.record(path,t.id,punch?session.left:-1,punch?session.right:-1,prefs.getIntValue("count",0));
    require(error.isEmpty(),error);
}
void Workstation::stopRecording(){
    engine.play(false);
    auto it=std::find_if(session.tracks.begin(),session.tracks.end(),[&](auto& t){return t.id==recordId;});
    if(midiRecording){
        midiRecording=false;
        if(it==session.tracks.end()||(performance.notes.empty()&&performance.cc.empty()))return;
        performance.length=std::max(performance.length,status().position-performance.start);
        for(int i:held)if(i>=0){auto& n=performance.notes[i];n.length=std::max<Frame>(1,performance.length-n.start);}
        beginEdit();it->clips.push_back(performance);select(int(it-session.tracks.begin()),(int)it->clips.size()-1);changed();return;
    }
    auto take=engine.finish();if(take.error.isNotEmpty())alert(take.error+"\n"+take.file.getFullPathName());
    if(it==session.tracks.end()||!take.file.existsAsFile())return;
    try {
        auto audio=decode(take.file);auto c=audioClip(audio,take.start);
        auto len=session.right-session.left;
        beginEdit();
        int i=(int)(it-session.tracks.begin());
        if(session.loop&&!prefs.getBoolValue("punch")&&len>0&&c.length>len&&session.tracks.size()+(c.length-1)/len<=maxTracks){
            auto base=*it;auto original=c.length;int n=1;
            for(Frame offset=0;offset<original;offset+=len){
                c.name="Take "+String(n);c.offset=offset;c.length=std::min(len,original-offset);
                if(offset==0)session.tracks[i].clips.push_back(c);
                else {
                    auto tr=newTrack(Kind::Audio,session.nextId());tr.name=base.name+" / "+String(n);
                    tr.gain=base.gain;tr.output=base.output;tr.mute=true;tr.clips.push_back(c);
                    session.tracks.push_back(std::move(tr));
                }
                ++n;
            }
        }else session.tracks[i].clips.push_back(c);
        select(i,(int)session.tracks[i].clips.size()-1);changed();
    }catch(const std::exception& e){alert("Recording kept at "+take.file.getFullPathName()+"\n"+String(e.what()));}
}
void Workstation::showDevice(){
    engine.play(false);
    DialogWindow::LaunchOptions dialog;
    dialog.dialogTitle="Audio & MIDI";dialog.dialogBackgroundColour=Colour(0xff242629);dialog.componentToCentreAround=this;
    auto* panel=new AudioDeviceSelectorComponent(engine.devices(),0,2,0,2,true,true,true,false);
    panel->setSize(580,590);dialog.content.setOwned(panel);dialog.useNativeTitleBar=true;dialog.runModal();
    storeSettings();
    auto s=status();
    if(s.power)try{cloneInserts(session,s.hz,std::max(512,s.block));rebuild();}catch(const std::exception& e){alert(e.what());}
}
void Workstation::preferences(){
    PopupMenu options;
    options.addItem(1,"Project and workflow settings");options.addItem(2,"Default project folder...");options.addItem(3,"Recording folder...");
    options.addItem(4,"Punch between loop markers",true,prefs.getBoolValue("punch"));options.addItem(5,"MIDI thru",true,prefs.getBoolValue("thru"));
    auto pick=options.show();if(!pick)return;
    if(pick>=4){String key=pick==4?"punch":"thru";prefs.setValue(key,!prefs.getBoolValue(key));return;}
    if(pick>=2){FileChooser chooser("Select folder");if(chooser.browseForDirectory())prefs.setValue(pick==2?"folder":"recordings",chooser.getResult().getFullPathName());return;}
    AlertWindow d("Session & defaults","Project metadata and preferences",MessageBoxIconType::NoIcon,this);
    d.addTextEditor("name",session.title,"Title");d.addTextEditor("artist",session.author,"Artist");d.addTextEditor("notes",session.notes,"Notes");
    d.addTextEditor("bpm",prefs.getValue("tempo","120"),"Default BPM");d.addTextEditor("save",prefs.getValue("autosave","60"),"Autosave interval in seconds, zero disables");
    d.addTextEditor("scale",String(int(100*prefs.getDoubleValue("scale",1))),"Interface scale, 80 to 160%");
    d.addComboBox("count",{"None","1 bar","2 bars","3 bars","4 bars"},"Audio count-in");d.getComboBoxComponent("count")->setSelectedItemIndex(prefs.getIntValue("count",0));
    d.addButton("Apply",1,KeyPress(KeyPress::returnKey));d.addButton("Cancel",0,KeyPress(KeyPress::escapeKey));if(!d.runModalLoop())return;
    beginEdit();session.title=d.getTextEditorContents("name").isEmpty()?"Untitled":d.getTextEditorContents("name");
    session.author=d.getTextEditorContents("artist");session.notes=d.getTextEditorContents("notes");
    prefs.setValue("tempo",std::clamp(d.getTextEditorContents("bpm").getIntValue(),30,300));
    prefs.setValue("scale",std::clamp(d.getTextEditorContents("scale").getIntValue(),80,160)/100.);
    prefs.setValue("autosave",std::clamp(d.getTextEditorContents("save").getIntValue(),0,3600));prefs.setValue("count",d.getComboBoxComponent("count")->getSelectedItemIndex());
    prefs.saveIfNeeded();resized();changed();
}
}
