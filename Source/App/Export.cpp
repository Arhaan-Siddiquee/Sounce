#include "Workstation.h"
namespace sounce {
using namespace juce;
namespace {
struct Job {Project p; File file; RenderOptions options;};
class Queue final:public ThreadWithProgressWindow {
public:
    Queue():ThreadWithProgressWindow("Sounce  /  Offline render",true,true,-1){}
    std::vector<Job> jobs;
    String error,summary;
    void run()override{
        try{
            int n=0;
            for(auto& j:jobs){
                if(threadShouldExit())return;
                setStatusMessage(j.file.getFileName());
                auto result=render(j.p,j.file,j.options,[&](float amount){setProgress((n+amount)/jobs.size());return !threadShouldExit();});
                ++n;summary<<j.file.getFileName()<<"   "<<result.summary()<<"\n";
            }
        }catch(const std::exception& e){error=e.what();}
    }
};
}
void Workstation::chooseExport(){
    require(session.end()>0,"Add a recording or MIDI pattern before rendering.");
    for(auto& t:session.tracks){
        require(t.pluginPath.isEmpty()||t.plugin,"Restore or remove the offline VST3 on "+t.name+" before export.");
        auto online=[](const Media& sample){return !sample||sample->audio.getNumSamples()>0;};
        for(auto& c:t.clips)require(online(c.sample),"Relink offline clip "+c.name);
        require(online(t.patch.sample),"Relink the instrument sample on "+t.name);
        for(auto& a:t.patch.pads)require(online(a),"Relink drum samples on "+t.name);
    }
    AlertWindow d("Render audio","Each output is decoded and checked before replacing the destination.",MessageBoxIconType::NoIcon,this);
    auto menu=[&](String key,String name,StringArray entries,int def=0){
        d.addComboBox(key,entries,name);d.getComboBoxComponent(key)->setSelectedItemIndex(def);
    };
    StringArray ranges{"Entire session","Loop range","Selected track","All track stems","Named regions"};
    menu("range","Source",ranges);
    menu("format","Encoding",{"WAV 16-bit","WAV 24-bit","WAV 32-bit float","FLAC 16-bit","FLAC 24-bit"},1);
    menu("hz","Sample rate",{"44100","48000","88200","96000","192000"},1);
    menu("channels","Channels",{"Stereo","Mono"});
    menu("level","Output",{"Unchanged","Normalize to -1 dBFS","TPDF dither","Normalize and dither"});
    menu("tail","Tail",{"None","1 second","3 seconds","6 seconds"});
    d.addButton("Render",1,KeyPress(KeyPress::returnKey));d.addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
    if(!d.runModalLoop())return;
    auto get=[&](String key){return d.getComboBoxComponent(key)->getSelectedItemIndex();};
    auto kind=get("range"),encoding=get("format");
    int bits[]={16,24,32,16,24};int tails[]={0,1,3,6};
    RenderOptions opt;opt.hz=d.getComboBoxComponent("hz")->getText().getIntValue();opt.channels=2-get("channels");opt.bits=bits[encoding];
    opt.flac=encoding>=3;opt.normalise=(get("level")&1)!=0;opt.dither=get("level")>=2&&opt.bits!=32;opt.tail=tails[get("tail")]*48000;
    if(kind==1){opt.start=session.left;opt.end=session.right;}
    String ext=opt.flac?".flac":".wav";
    Queue q;File dest;
    if(kind>=3){
        FileChooser ch("Select destination for batch");if(!ch.browseForDirectory())return;
        dest=ch.getResult().getNonexistentChildFile(File::createLegalFileName(session.title)+" exports","",true);
        require(dest.createDirectory().wasOk(),"Cannot create render directory");
    }else{dest=choose("Render mix","*"+ext,true,ext);if(dest==File{})return;}
    auto add=[&](int selected, String name, RenderOptions o){
        auto p=session;
        if(selected>=0)for(int i=0;i<(int)p.tracks.size();++i){p.tracks[i].solo=i==selected;if(i==selected)p.tracks[i].mute=false;}
        auto file=kind<3?dest:dest.getChildFile(String((int)q.jobs.size()+1).paddedLeft('0',2)+" "+File::createLegalFileName(name)+ext);
        q.jobs.push_back({std::move(p),file,o});
    };
    if(kind==3){for(int i=0;i<(int)session.tracks.size();++i)add(i,session.tracks[i].name,opt);}
    else if(kind==4){for(auto& m:session.markers)if(m.length>0){opt.start=m.time;opt.end=m.time+m.length;add(-1,m.name,opt);}}
    else {require(kind!=2||track(),"Select a track");add(kind==2?ti:-1,{},opt);}
    require(!q.jobs.empty(),"Create named regions from the ruler before using this range.");
    engine.play(false);
    for(auto& j:q.jobs)cloneInserts(j.p,opt.hz,512);
    if(!q.runThread())return;
    require(q.error.isEmpty(),q.error);
    AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Export verified",q.summary.substring(0,900));
}
}
