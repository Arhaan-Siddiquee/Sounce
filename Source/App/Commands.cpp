#include "Workstation.h"
namespace sounce {
using namespace juce;
void browseLibrary(Host&,PropertiesFile&,std::function<void(File)>,AudioDeviceManager*);
void Workstation::action(Action a,int arg){
    try {
        if(busy){guide("MEDIA","BUSY","Finish the active import before starting another command.");return;}
        if(status().recording&&a!=Action::Record&&a!=Action::PlayPause&&a!=Action::Stop){guide("REC","ACTIVE","Stop the take to use this command.");return;}
        auto* t=track();auto* c=clip();
        auto add=[&](Kind kind){
            require(session.tracks.size()<maxTracks,"Track limit reached");beginEdit();
            session.tracks.push_back(newTrack(kind,session.nextId()));select((int)session.tracks.size()-1);changed();
        };
        switch(a){
            case Action::New:if(mayClose()){
                Project p;p.title="Untitled";p.bpm=prefs.getDoubleValue("tempo",120);p.right=p.beat()*16;
                p.tracks.push_back(newTrack(Kind::Audio,1));setSession(p);
            }break;
            case Action::Template:if(mayClose())setSession(makeTemplate(arg));break;
            case Action::Open:load(choose("Open Sounce session","*.sounce;*.bak"));break;
            case Action::Save:case Action::SaveAs:save(a==Action::SaveAs);break;
            case Action::Archive:{
                auto f=choose("Portable session","*.zip",true,".zip");
                if(f!=File{}){snapshot(session);archiveProject(session,f);guide("ARCHIVE","READY",f.getFileName());}break;
            }
            case Action::Recover:load(recovery,true);break;
            case Action::Recent:recent();break;
            case Action::Relink:relink();break;
            case Action::Export:chooseExport();break;
            case Action::ExportMidi:{auto f=choose("Save MIDI","*.mid",true,".mid");if(f!=File{})writeMidi(session,f);break;}
            case Action::ImportMidi:{auto f=choose("Open MIDI","*.mid;*.midi");if(f!=File{})filesDropped({f.getFullPathName()},0,0);break;}
            case Action::Import:case Action::LoadSample:loadAudio(choose("Choose audio","*.wav;*.aiff;*.aif;*.flac;*.ogg;*.mp3"),a==Action::Import?-2:arg);break;
            case Action::Library:engine.play(false);browseLibrary(*this,prefs,[this](File f){filesDropped({f.getFullPathName()},0,0);},&engine.devices());break;
            case Action::Settings:showDevice();break;
            case Action::Power:if(status().power){storeSettings();engine.power(false);}else enable();break;
            case Action::Undo:case Action::Redo:
                if(history.move(session,a==Action::Undo)){tempo=session.bpm;changed();}break;
            case Action::PlayPause:
                if(status().recording){stopRecording();break;}
                if(!testMode&&!status().power){enable();if(!status().power){showDevice();break;}}
                engine.play(!status().playing);break;
            case Action::Stop:
                if(status().recording)stopRecording();else {engine.play(false);seek(0);}break;
            case Action::Record:if(status().recording)stopRecording();else startRecording();break;
            case Action::Tap:{
                double at=Time::getMillisecondCounterHiRes(),elapsed=at-lastTap;lastTap=at;
                if(elapsed>=200&&elapsed<=2000){beginEdit();session.bpm=std::round(60000/elapsed);changed();}break;
            }
            case Action::Home:seek(0);break;
            case Action::End:seek(session.end());break;
            case Action::Split:case Action::Duplicate:case Action::Delete:
                if(c)timeline.edit(a);
                else if(t&&a==Action::Duplicate){
                    require(session.tracks.size()<maxTracks,"Track limit reached");auto copy=*t;copy.id=session.nextId();copy.name+=" copy";copy.arm=false;
                    if(auto* v=insert(copy))copy.plugin=std::make_shared<Insert>(copy.pluginPath,v->snapshot(),v->hz,v->frames);
                    beginEdit();session.tracks.push_back(copy);select((int)session.tracks.size()-1);changed();
                }else if(t&&a==Action::Delete){
                    int id=t->id;beginEdit();session.tracks.erase(session.tracks.begin()+ti);
                    for(auto& tr:session.tracks){if(tr.output==id)tr.output=0;if(tr.sendTo==id)tr.sendTo=0;}
                    select(std::max(0,ti-1));changed();
                }break;
            case Action::NextTransient:{
                auto at=status().position;Frame next=std::numeric_limits<Frame>::max();
                if(t)for(auto& item:t->clips){
                    if(item.start>at)next=std::min(next,item.start);
                    if(item.end()<=at)continue;
                    for(auto& n:item.notes)if(auto f=item.start+n.start-item.offset;f>at)next=std::min(next,f);
                    if(!item.sample||!item.sample->audio.getNumSamples())continue;
                    auto& audio=item.sample->audio;double r=item.sample->hz/rate;
                    float prev=0;
                    for(Frame i=std::max<Frame>(0,(Frame)((at-item.start+item.offset)*r));i+128<audio.getNumSamples();i+=128){
                        auto when=item.start-item.offset+(Frame)(i/r);if(when>=item.end()||when>=next)break;
                        float peak=audio.getMagnitude(0,(int)i,128);
                        if(when>at+480&&peak>.08f&&peak>prev*2){next=when;break;}prev=peak;
                    }
                }
                if(next<std::numeric_limits<Frame>::max())seek(next);break;
            }
            case Action::AddTrack:add((Kind)std::clamp(arg,0,6));break;
            case Action::TrackMenu:trackMenu(arg<0);break;
            case Action::ClipMenu:clipMenu(arg<0);break;
            case Action::AddClip:{
                if(!t||t->kind==Kind::Audio){action(Action::Import);break;}
                require(t->kind<Kind::Bus,"Create a synth, drum or sampler track for MIDI.");
                Clip pattern;pattern.start=timeline.snap(status().position);pattern.length=session.beat()*session.beats;
                beginEdit();t->clips.push_back(pattern);select(ti,(int)t->clips.size()-1);changed();editor(t->kind==Kind::Drums?2:1);break;
            }
            case Action::PluginMenu:pluginMenu();break;
            case Action::Presets:presets();break;
            case Action::Actions:commandMenu();break;
            case Action::Help:case Action::Guides:guided();break;
            case Action::Helpers:helpers();break;
            case Action::Preferences:preferences();break;
            case Action::Learn:{
                PopupMenu m;int i=0;for(auto name:{"Track gain","Track pan","Track send","Cutoff","Master gain","Clear mappings"})m.addItem(++i,name);
                int v=m.show();if(v==6){for(int k=0;k<128;k++)prefs.removeValue("cc"+String(k));learning=false;}
                else if(v){learning=true;learnTarget=v;guide("LEARN","WAITING","Move a MIDI controller to assign this control.");}break;
            }
        }
    }catch(const std::exception& e){alert(e.what());}
}
void Workstation::trackMenu(bool add){
    auto* t=track();PopupMenu m,sub;for(int i=0;i<7;++i)sub.addItem(100+i,kindName((Kind)i));
    if(add||!t)m=sub;
    else{
        m.addSectionHeader(t->name);m.addItem(1,"Rename");m.addItem(2,"Duplicate");m.addItem(3,"Delete track");
        m.addItem(4,"Arm for recording",true,t->arm);m.addItem(5,"Input monitoring",true,t->monitor);
        PopupMenu colors;int n=0;for(auto s:{"Sea","Amber","Coral","Violet","Sage","Ice","Silver"})colors.addItem(20+n++,s);
        m.addSubMenu("Colour",colors);m.addSubMenu("Add track",sub);m.addItem(6,"Control group...");m.addItem(7,"Adjust group gain...");
        m.addItem(8,"Move up",ti>0);m.addItem(9,"Move down",ti+1<(int)session.tracks.size());
        m.addItem(10,"VST3 insert...");m.addItem(11,"New clip...");
    }
    int v=m.show();if(!v)return;
    if(v>=100){action(Action::AddTrack,v-100);return;}
    if(!t)return;
    if(v==2||v==3){select(ti);action(v==2?Action::Duplicate:Action::Delete);return;}
    if(v==10||v==11){action(v==10?Action::PluginMenu:Action::AddClip);return;}
    beginEdit();
    if(v==1){auto s=textInput("Rename","Track name",t->name);if(s.isNotEmpty())t->name=s;}
    if(v==4)t->arm=!t->arm;
    if(v==5)t->monitor=!t->monitor;
    if(v>=20)t->colour=newTrack((Kind)(v-20),1).colour;
    if(v==6)t->group=std::clamp(textInput("Control group","Group number, zero to ungroup",String(t->group)).getIntValue(),0,99);
    if(v==7){
        require(t->group>0,"Assign a control group first");float db=std::clamp(textInput("Group gain","Relative gain in dB","0").getFloatValue(),-48.f,12.f);
        for(auto& tr:session.tracks)if(tr.group==t->group)tr.gain=std::min(2.f,tr.gain*Decibels::decibelsToGain(db));
    }
    if(v==8||v==9){int j=ti+(v==8?-1:1);std::swap(session.tracks[ti],session.tracks[j]);select(j,ci);}
    changed();
}
void Workstation::clipMenu(bool ruler){
    PopupMenu m;auto* c=clip();auto* t=track();auto pos=status().position;
    if(!ruler&&c){
        m.addSectionHeader(c->name);m.addItem(1,"Split at playhead");m.addItem(2,"Duplicate");m.addItem(3,"Delete");m.addItem(4,"Loop source",true,c->loopLength!=0);
        m.addItem(5,"Clip gain...");m.addItem(6,"Fade in and out...");m.addItem(7,"Crossfade overlaps");m.addItem(8,"Rename clip...");
        m.addItem(9,"Move to playhead");m.addItem(10,"Set loop range to clip");m.addItem(11,"Piano roll",!c->sample);
        PopupMenu tracks;for(int i=0;i<(int)session.tracks.size();++i)if(i!=ti&&session.tracks[i].kind==t->kind)tracks.addItem(i+100,session.tracks[i].name);
        if(tracks.getNumItems())m.addSubMenu("Move to track",tracks);m.addSeparator();
    }
    m.addItem(12,"Add marker here");m.addItem(13,"Name loop region");m.addItem(14,"Set loop start here");m.addItem(15,"Set loop end here");
    m.addItem(16,"New clip");m.addItem(17,"Ripple delete",true,timeline.ripple);
    PopupMenu marks;int j=0;for(auto& a:session.markers)marks.addItem(200+j++,a.name);if(j)m.addSubMenu("Go to marker",marks);
    int v=m.show();if(!v)return;
    if(v>=200){seek(session.markers[(size_t)(v-200)].time);return;}
    if(v<=3){action(v==1?Action::Split:v==2?Action::Duplicate:Action::Delete);return;}
    if(v==11){editor(1);return;}if(v==16){action(Action::AddClip);return;}if(v==17){timeline.ripple=!timeline.ripple;timeline.repaint();return;}
    beginEdit();
    if(v==4)c->loopLength=c->loopLength?0:c->length+c->offset;
    if(v==5){auto val=textInput("Clip gain","Gain in dB",String(Decibels::gainToDecibels(c->gain),2));if(val.isNotEmpty())c->gain=Decibels::decibelsToGain(std::clamp(val.getFloatValue(),-90.f,24.f));}
    if(v==6){auto val=textInput("Fades","Each fade in milliseconds","15");if(val.isNotEmpty())c->fadeIn=c->fadeOut=std::min<Frame>(c->length/2,(Frame)(48*std::clamp(val.getDoubleValue(),0.,600000.)));}
    if(v==7)for(auto& other:t->clips)if(&other!=c){auto* a=c;auto* b=&other;if(a->start>b->start)std::swap(a,b);if(a->end()>b->start&&a->end()<=b->end())a->fadeOut=b->fadeIn=a->end()-b->start;}
    if(v==8){auto val=textInput("Clip","Name",c->name);if(val.isNotEmpty())c->name=val;}
    if(v==9)c->start=timeline.snap(pos);
    if(v==10){session.left=c->start;session.right=c->end();session.loop=true;}
    if(v==12||v==13){auto str=textInput("Location","Name",v==12?"Marker":"Region");if(str.isNotEmpty())session.markers.push_back({v==12?pos:session.left,v==12?0:session.right-session.left,str});}
    if(v==14){session.left=pos;session.right=std::max(pos+1,session.right);}
    if(v==15)session.right=std::max(session.left+1,pos);
    if(v>=100){auto& tr=session.tracks[v-100];tr.clips.push_back(*c);t->clips.erase(t->clips.begin()+ci);select(v-100,(int)tr.clips.size()-1);}
    changed();
}
void Workstation::recent(){
    auto files=StringArray::fromLines(prefs.getValue("recent"));PopupMenu m;int i=0;
    for(auto& file:files)if(file.isNotEmpty())m.addItem(++i,file,File(file).existsAsFile());
    if(!i){guide("RECENT","EMPTY","Save your first project to pin its path here.");return;}
    if(auto result=m.show())load(File(files[result-1]));
}
void Workstation::relink(){
    std::map<String,Media> resolved;
    auto fix=[&](Media& a){
        if(!a||a->audio.getNumSamples()>0)return;
        auto path=a->file.getFullPathName();
        if(!resolved.count(path)){
            FileChooser ch("Find "+a->file.getFileName(),document.getParentDirectory(),"*.wav;*.aiff;*.aif;*.ogg;*.flac;*.mp3");
            resolved[path]=ch.browseForFileToOpen()?decode(ch.getResult()):a;
        }
        a=resolved[path];
    };
    auto copy=session;
    for(auto& t:copy.tracks){fix(t.patch.sample);for(auto& pad:t.patch.pads)fix(pad);for(auto& c:t.clips)fix(c.sample);}
    if(resolved.empty()){guide("MEDIA","ONLINE","All media loaded.");return;}
    beginEdit();session=std::move(copy);changed();
}
void Workstation::commandMenu(){
    auto term=textInput("Actions","Filter by name, or enter * for all actions","*");if(term.isEmpty())return;
    PopupMenu m;int j=0;
    for(auto& c:commands){++j;if(term=="*"||c.title.containsIgnoreCase(term))m.addItem(j,c.title+"     "+c.key);}
    if(!m.getNumItems()){guide("ACTIONS","NO MATCH","Try a shorter search.");return;}
    int n=m.show();if(!n)return;auto& cmd=commands[n-1];
    PopupMenu op;op.addItem(1,"Run "+cmd.title);op.addItem(2,"Assign shortcut");op.addItem(3,"Clear shortcut");
    int v=op.show();if(v==1){action(cmd.action);return;}
    if(v==2||v==3){
        auto desc=v==2?textInput("Shortcut","Example  ctrl + shift + k",cmd.key):String{};
        if(v==2){
            auto k=KeyPress::createFromDescription(desc);require(k.isValid(),"Invalid shortcut");
            for(auto& other:commands)if(&other!=&cmd&&other.key.isNotEmpty())require(KeyPress::createFromDescription(other.key)!=k,"Already used by "+other.title);
        }
        cmd.key=desc;prefs.setValue("key"+String((int)cmd.action),desc);
    }
}
}
