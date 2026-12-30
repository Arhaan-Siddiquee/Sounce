#include "Workstation.h"
#include <fstream>
#if JUCE_WINDOWS
 #include <windows.h>
 #include <psapi.h>
#endif
namespace sounce {
using namespace juce;
namespace {
double now(){return Time::getMillisecondCounterHiRes();}
float resident(){
   #if JUCE_WINDOWS
    PROCESS_MEMORY_COUNTERS mem{};
    if(GetProcessMemoryInfo(GetCurrentProcess(),&mem,sizeof(mem)))return float(mem.WorkingSetSize/1048576.);
   #elif JUCE_LINUX
    std::ifstream f("/proc/self/statm");double count,pages;
    if(f>>count>>pages)return float(pages*4096/1048576.);
   #endif
    return 0;
}
void retime(Project& p,double ratio){
    auto scale=[&](Frame v){return Frame(std::llround(v*ratio));};
    for(auto& t:p.tracks){
        for(auto& c:t.clips){
            c.start=scale(c.start);
            if(c.sample)continue;
            c.offset=scale(c.offset);c.length=std::max<Frame>(1,scale(c.length));c.loopLength=scale(c.loopLength);
            for(auto& n:c.notes){n.start=scale(n.start);n.length=std::max<Frame>(1,scale(n.length));}
            for(auto& e:c.cc)e.time=scale(e.time);
        }
        for(auto& l:t.lanes)for(auto& pt:l.points)pt.time=scale(pt.time);
    }
    p.left=scale(p.left);p.right=std::max(p.left+1,scale(p.right));
    for(auto& m:p.markers){m.time=scale(m.time);m.length=scale(m.length);}
}
}
Workstation::Workstation(bool testing):
    dataDir((testing?File::getSpecialLocation(File::tempDirectory):File::getSpecialLocation(File::userApplicationDataDirectory)).getChildFile(testing?"SounceQA":"Sounce")),
    recovery(dataDir.getChildFile("Recovery.sounce")),
    prefs(dataDir.getChildFile("settings.xml"),PropertiesFile::Options{}),testMode(testing),timeline(*this){
    dataDir.createDirectory();setWantsKeyboardFocus(true);setOpaque(true);
    commands={{Action::PlayPause,"Play or pause","spacebar"},{Action::Record,"Record","r"},{Action::Stop,"Stop","escape"},
      {Action::Split,"Split at playhead","s"},{Action::Undo,"Undo","ctrl + z"},{Action::Redo,"Redo","ctrl + y"},
      {Action::Save,"Save","ctrl + s"},{Action::SaveAs,"Save as","ctrl + shift + s"},{Action::Delete,"Delete selection","delete"},
      {Action::Duplicate,"Duplicate selection","ctrl + d"},{Action::Home,"Return to start","home"},{Action::End,"Go to end","end"},
      {Action::NextTransient,"Next transient","tab"},{Action::Open,"Open project","ctrl + o"},{Action::New,"New project","ctrl + n"},
      {Action::Import,"Import audio","ctrl + i"},{Action::Export,"Export mix or stems","ctrl + e"},{Action::Settings,"Audio and MIDI","ctrl + ,"},
      {Action::Actions,"Find an action","ctrl + k"},{Action::Help,"Help","F1"},{Action::Library,"Library","ctrl + l"},
      {Action::AddClip,"New pattern","ctrl + m"},{Action::TrackMenu,"Track settings","ctrl + t"},
      {Action::ClipMenu,"Clip settings","ctrl + b"},{Action::Preferences,"Preferences",""},{Action::Presets,"Presets",""},
      {Action::Helpers,"Audio helpers",""},{Action::PluginMenu,"VST3",""},{Action::Guides,"Guided workflows",""},
      {Action::Archive,"Archive session",""},{Action::Recover,"Restore recovery file",""},{Action::Relink,"Relink missing media",""},
      {Action::ImportMidi,"Import MIDI",""},{Action::ExportMidi,"Export MIDI",""},{Action::Learn,"MIDI learn",""}};
    for(auto& c:commands)c.key=prefs.getValue("key"+String((int)c.action),c.key);
    session=makeTemplate(0);tempo=session.bpm;ti=0;ci=session.tracks.empty()||session.tracks[0].clips.empty()?-1:0;
    notes=makeMidiEditor(*this);automation=makeAutomation(*this);studio=makeStudio(*this,timeline,*notes,*automation);
    addAndMakeVisible(*studio);setSize(1440,900);timeline.reset();rebuild();
    if(!testMode){
        tips=std::make_unique<TooltipWindow>(this,650);
        enable();engine.devices().addMidiInputDeviceCallback({},this);
        if(recovery.existsAsFile())guide("RECOVERY","AVAILABLE","File > Recover autosave to reopen the last unsaved session.");
        startTimerHz(50);
    }
}
Workstation::~Workstation(){
    stopTimer();io.removeAllJobs(true,-1);
    if(!testMode){engine.devices().removeMidiInputDeviceCallback({},this);storeSettings();engine.power(false);}
    studio.reset();
}
void Workstation::enable(){
    auto xml=prefs.getXmlValue("devices");
    auto error=engine.power(true,xml.get());physical=error.isEmpty();
    if(!physical)guide("AUDIO","OFFLINE",error+"  Use AUDIO to choose an output.");
}
void Workstation::storeSettings(){
    if(auto state=engine.devices().createStateXml())prefs.setValue("devices",state.get());
    prefs.saveIfNeeded();
}
void Workstation::resized(){
    if(!studio)return;
    float scale=std::min({getWidth()/1100.f,getHeight()/740.f,(float)prefs.getDoubleValue("scale",1.0)});
    scale=std::max(.1f,scale);studio->setTransform(AffineTransform::scale(scale));studio->setBounds(0,0,(int)std::ceil(getWidth()/scale),(int)std::ceil(getHeight()/scale));
}
void Workstation::guide(String name,String value,String tip){if(studio)studio->guidance(name,value,tip);}
void Workstation::alert(String s){
    feedback=s;feedbackUntil=now()+5500;
    guide("SOUNCE","NOTICE",s);
    if(!testMode)AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"Sounce",s);
}
Status Workstation::status()const{
    auto s=engine.status();s.dirty=dirty;s.memoryMB=memory;s.midiIn=now()-inTime<180;s.midiOut=now()-outTime<180;
    if(midiRecording)s.recording=true;
    if(feedbackUntil>now())s.message=feedback;return s;
}
void Workstation::select(int i,int c){
    ti=(i>=0&&i<(int)session.tracks.size())?i:-1;ci=c;if(!clip())ci=-1;
    midiTrack=track()?track()->id:0;
    if(studio)studio->refresh();
}
void Workstation::beginEdit(){history.push(session);}
void Workstation::rebuild(){
    if(!engine.publish(session)){
        if(history.move(session,true)){tempo=session.bpm;engine.publish(session);}
        alert("Invalid routing or processor chain. The last edit was rejected.");
    }
    select(ti,ci);
}
void Workstation::changed(){
    if(session.bpm!=tempo){retime(session,tempo/session.bpm);tempo=session.bpm;}
    if(!dirty)saveDue=now()+1000*prefs.getIntValue("autosave",60);
    dirty=true;rebuild();
}
void Workstation::setSession(Project p,File file,bool unsaved){
    engine.play(false);
    require(engine.publish(p),"The project contains an invalid route or processor chain");
    engine.seek(0);history={};compare.reset();document=file;session=std::move(p);tempo=session.bpm;dirty=unsaved;
    ++generation;saveDue=now()+60000;
    select(0,0);timeline.reset();studio->refresh();
}
bool Workstation::mayClose(){
    if(busy){guide("BUSY","WAIT","Allow the current file operation to finish.");return false;}
    if(status().recording){stopRecording();return false;}
    if(!dirty)return true;
    int choice=AlertWindow::showYesNoCancelBox(MessageBoxIconType::QuestionIcon,"Unsaved session","Save changes to "+session.title+"?","Save","Discard","Cancel");
    if(choice==1)return save(false);
    if(choice==2){recovery.deleteFile();return true;}return false;
}
String Workstation::textInput(String caption,String question,String initial){
    AlertWindow dialog(caption,question,MessageBoxIconType::NoIcon,this);
    dialog.addTextEditor("value",initial);dialog.addButton("OK",1,KeyPress(KeyPress::returnKey));dialog.addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
    return dialog.runModalLoop()==1?dialog.getTextEditorContents("value").trim():String{};
}
File Workstation::choose(String caption,String wildcard,bool writing,String ext){
    auto base=File(prefs.getValue("folder",File::getSpecialLocation(File::userDocumentsDirectory).getFullPathName()));
    if(writing)base=base.getChildFile(File::createLegalFileName(session.title)+ext);
    FileChooser chooser(caption,base,wildcard);
    if(!(writing?chooser.browseForFileToSave(true):chooser.browseForFileToOpen()))return {};
    auto f=chooser.getResult();
    if(writing&&ext.isNotEmpty()&&!f.hasFileExtension(ext)){
        f=f.withFileExtension(ext);
        if(f.exists()&&!AlertWindow::showOkCancelBox(MessageBoxIconType::WarningIcon,"Replace file?",f.getFullPathName(),"Replace","Cancel"))return {};
    }
    return f;
}
void Workstation::remember(File file){
    auto list=StringArray::fromLines(prefs.getValue("recent"));list.removeString(file.getFullPathName());list.insert(0,file.getFullPathName());list.removeRange(10,list.size());
    prefs.setValue("recent",list.joinIntoString("\n"));prefs.saveIfNeeded();
}
bool Workstation::save(bool as){
    try{
        auto file=as||document==File{}?choose("Save session","*.sounce",true,".sounce"):document;
        if(file==File{})return false;
        snapshot(session);saveProject(session,file);
        document=file;remember(file);recovery.deleteFile();dirty=false;guide("PROJECT","SAVED",file.getFileName());return true;
    }catch(const std::exception& e){alert(e.what());return false;}
}
void Workstation::load(File file,bool recover){
    if(file==File{}||busy)return;
    busy=true;guide("PROJECT","READING",file.getFileName());
    io.addJob([safe=SafePointer<Workstation>(this),file,recover](){
        Project project;String error;StringArray absent;
        try{project=openProject(file,absent);}catch(const std::exception& e){error=e.what();}
        MessageManager::callAsync([safe,p=std::move(project),file,recover,absent,error]()mutable{
            if(!safe)return;auto& w=*safe;w.busy=false;
            if(error.isNotEmpty()){w.alert(error);return;}
            if(!w.mayClose())return;
            try{
                for(auto& t:p.tracks)t.monitor=false;
                w.setSession(std::move(p),recover?File{}:file,recover);w.missing=absent;
                if(!recover)w.remember(file);
                if(!absent.isEmpty())w.alert("Offline media. Use File > Relink media.\n"+absent.joinIntoString("\n"));
                else if(std::any_of(w.session.tracks.begin(),w.session.tracks.end(),[](auto& t){return t.pluginPath.isNotEmpty();}))
                    w.alert("External inserts open offline. Choose FX > VST3 > Restore on each trusted track before rendering.");
                else w.guide("PROJECT","OPEN",file.getFileName());
            }catch(const std::exception& e){w.alert(e.what());}
        });
    });
}
void Workstation::addMedia(Media sample,int mode,int dest){
    if(mode!=-2){
        auto* t=track();if(!t)return;beginEdit();
        if(mode==-1)t->patch.sample=sample;else if(mode>=0&&mode<5)t->patch.pads[(size_t)mode]=sample;
        changed();return;
    }
    bool create=dest<0||dest>=(int)session.tracks.size()||session.tracks[dest].kind!=Kind::Audio;
    require(!create||session.tracks.size()<maxTracks,"Track limit reached");beginEdit();
    if(create){
        dest=(int)session.tracks.size();auto t=newTrack(Kind::Audio,session.nextId());t.name=sample->file.getFileNameWithoutExtension();session.tracks.push_back(t);
    }
    auto& t=session.tracks[dest];t.clips.push_back(audioClip(sample,timeline.snap(status().position)));
    session.right=std::max(session.right,t.clips.back().end());
    select(dest,(int)t.clips.size()-1);changed();
}
void Workstation::loadAudio(File f,int mode){
    if(f==File{}||busy)return;
    auto id=track()?track()->id:-1;busy=true;guide("MEDIA","DECODING",f.getFileName());
    io.addJob([safe=SafePointer<Workstation>(this),f,mode,id]{
        String error;Media sample;try{sample=decode(f);}catch(const std::exception& e){error=e.what();}
        MessageManager::callAsync([safe,error,sample,id,mode]{
            if(!safe)return;auto& w=*safe;w.busy=false;
            if(error.isNotEmpty()){w.alert(error);return;}
            int i=0;for(auto& t:w.session.tracks){if(t.id==id)break;++i;}
            if(mode!=-2)w.select(i,w.ci);
            try{w.addMedia(sample,mode,i);}catch(const std::exception& e){w.alert(e.what());}
        });
    });
}
void Workstation::filesDropped(const StringArray& paths,int,int){
    if(paths.isEmpty()||busy)return;File f(paths[0]);
    if(f.hasFileExtension("sounce"))load(f);
    else if(f.hasFileExtension("mid;midi")){
        try{require(session.tracks.size()<maxTracks,"Track limit reached");auto t=readMidi(f,session.bpm,session.nextId());beginEdit();session.tracks.push_back(t);select((int)session.tracks.size()-1,0);changed();editor(1);}catch(const std::exception& e){alert(e.what());}
    }else loadAudio(f);
}
void Workstation::timerCallback(){
    std::vector<MidiMessage> batch;
    {const ScopedLock lock(inboxLock);batch.swap(inbox);}
    for(auto& m:batch)midiEvent(m,true);
    static int count=0;if(++count%50==0)memory=resident();
    if(status().recording&&!status().playing)stopRecording();
    if(!busy&&dirty&&now()>saveDue&&prefs.getIntValue("autosave",60)>0&&!status().recording){
        saveDue=now()+prefs.getIntValue("autosave",60)*1000;
        try{snapshot(session);saveProject(session,recovery,false,false);}
        catch(const std::exception& e){alert("Autosave failed. "+String(e.what()));}
    }
}
bool Workstation::keyPressed(const KeyPress& key){
    for(auto& c:commands)if(c.key.isNotEmpty()&&KeyPress::createFromDescription(c.key)==key){action(c.action);return true;}
    return false;
}
}
