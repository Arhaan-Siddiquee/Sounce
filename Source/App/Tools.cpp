#include "Workstation.h"
namespace sounce {
using namespace juce;
namespace {
bool confirm(String title,String detail){
    AlertWindow d(title,detail,MessageBoxIconType::WarningIcon);d.addButton("Continue",1);d.addButton("Cancel",0,KeyPress(KeyPress::escapeKey));return d.runModalLoop()!=0;
}
void compareChain(Track& t,std::optional<Track>& previous){
    if(previous){std::swap(t.fx,previous->fx);std::swap(t.patch,previous->patch);std::swap(t.lanes,previous->lanes);}
    else previous=t;
}
}
void Workstation::presets(){
    auto* t=track();require(t!=nullptr,"Select a track");
    auto folder=dataDir.getChildFile("Presets");folder.createDirectory();
    auto files=folder.findChildFiles(File::findFiles,false,"*.sounce");files.sort();
    auto fav=StringArray::fromLines(prefs.getValue("presetStars"));
    PopupMenu menu;menu.addItem(1,"Save instrument and FX chain...");menu.addItem(2,"Find a preset...",!files.isEmpty());
    menu.addItem(3,"Manage presets...",!files.isEmpty());menu.addItem(4,compare?"Swap with previous (A/B)":"Remember for A/B");
    PopupMenu stars,all;int i=100;
    for(auto& f:files){auto name=f.getFileNameWithoutExtension();all.addItem(i,name);if(fav.contains(name))stars.addItem(i,name);++i;}
    if(stars.getNumItems())menu.addSubMenu("Favorites",stars);if(all.getNumItems())menu.addSubMenu("User presets",all);
    menu.addItem(5,"Factory processing chains...");
    int id=menu.show();if(!id)return;
    if(id==1){
        auto name=File::createLegalFileName(textInput("Save preset","Use a category prefix, e.g. Bass - Silk",t->name));if(name.isEmpty())return;
        Project p;p.title=name;auto tr=newTrack(t->kind,1);tr.patch=t->patch;tr.fx=t->fx;p.tracks.push_back(tr);
        saveProject(p,folder.getNonexistentChildFile(name,".sounce",true));guide("PRESET","SAVED",name);return;
    }
    if(id==4){beginEdit();compareChain(*t,compare);changed();return;}
    if(id==5){helpers();return;}
    if(id==2||id==3){
        String query=id==2?textInput("Find preset","Part of the name",""):String{};
        PopupMenu list;int n=0;for(auto& f:files){if(f.getFileName().containsIgnoreCase(query))list.addItem(100+n,f.getFileNameWithoutExtension());++n;}
        if(!list.getNumItems()){guide("PRESET","NO MATCH",query);return;}
        auto selected=list.show();if(!selected)return;
        if(id==3){
            auto f=files[selected-100];auto name=f.getFileNameWithoutExtension();
            PopupMenu ops;ops.addItem(1,"Favorite",true,fav.contains(name));ops.addItem(2,"Rename");ops.addItem(3,"Duplicate");ops.addItem(4,"Delete");
            int op=ops.show();if(!op)return;
            if(op==1){if(fav.contains(name))fav.removeString(name);else fav.add(name);}
            if(op==2){auto value=File::createLegalFileName(textInput("Rename","Preset",name));if(value.isNotEmpty()&&value!=name){
                auto to=folder.getChildFile(value+".sounce");require(!to.exists()&&f.moveFileTo(to),"Cannot rename preset");
                if(fav.contains(name)){fav.removeString(name);fav.add(value);}}}
            if(op==3)require(f.copyFileTo(f.getNonexistentSibling()),"Duplicate failed");
            if(op==4&&confirm("Delete preset?",name)){require(f.deleteFile(),"Cannot remove preset");fav.removeString(name);}
            prefs.setValue("presetStars",fav.joinIntoString("\n"));return;
        }
        id=selected;
    }
    if(id>=100){
        StringArray offline;auto p=openProject(files[id-100],offline);require(offline.isEmpty()&&!p.tracks.empty(),"Preset media unavailable");
        auto& other=p.tracks.front();beginEdit();compare=*t;
        t->fx=other.fx;if(t->kind==other.kind)t->patch=other.patch;
        std::erase_if(t->lanes,[](auto& l){return l.target.startsWith("fx");});changed();
    }
}
void Workstation::helpers(){
    auto* t=track();require(t,"Choose a track first");
    PopupMenu m;int index=0;for(auto s:{"Auto gain staging","Vocal cleanup","Podcast voice","Mastering starter","Locate silence in selected clip","Compare last processing chain (A/B)","Analyze selected recording"})m.addItem(++index,s);
    int id=m.show();if(!id)return;
    if(id==5||id==7){
        auto* c=clip();require(c&&c->sample&&c->sample->audio.getNumSamples(),"Select an online recording.");
        auto& b=c->sample->audio;const int n=b.getNumSamples();double hz=c->sample->hz;
        int first=std::clamp((int)std::min(double(n),c->offset*hz/rate),0,n);
        int stop=std::min(n,first+(int)std::min(double(n),c->length*hz/rate));require(stop>first,"Clip is beyond the sample");
        if(id==7){
            auto rms=b.getRMSLevel(0,first,stop-first)*c->gain;auto pk=b.getMagnitude(first,stop-first)*c->gain;
            float last=(float)prefs.getDoubleValue("lastRms",0);prefs.setValue("lastRms",rms);
            auto db=[](float v){return String(Decibels::gainToDecibels(v),1);};
            AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Clip analysis",db(pk)+" dBFS peak\n"+db(rms)+" dB RMS (first channel)\nPrevious RMS   "+db(last)+" dB");return;
        }
        beginEdit();int start=-1,found=0;
        for(int i=first;i<=stop&&found<256;i+=std::min(256,std::max(1,stop-i))){
            bool quiet=i<stop&&b.getMagnitude(i,std::min(256,stop-i))<.00316f;
            if(quiet&&start<0)start=i;
            if(!quiet&&start>=0){
                if(i-start>=.20*hz){session.markers.push_back({c->start+(Frame)((start-first)*rate/hz),(Frame)((i-start)*rate/hz),"Silence"});++found;}
                start=-1;
            }
            if(i==stop)break;
        }
        changed();guide("SILENCE",String(found),"Regions below -50 dBFS lasting at least 200 ms.");return;
    }
    beginEdit();
    if(id==6){compareChain(*t,compare);changed();return;}
    compare=*t;
    if(id==1){require(t->fx.size()<maxFx,"No free FX slot");t->fx.push_back(makeEffect("Auto Gain"));}
    else {
        t->fx.clear();std::erase_if(t->lanes,[](auto& l){return l.target.startsWith("fx");});
        auto add=[&](String name,float v){auto f=makeEffect(name);f.p[0]=v;t->fx.push_back(f);};
        if(id==2||id==3){add("High Pass",id==2?82:68);add("Noise Gate",-52);add("Compressor",id==2?-18:-23);add("Limiter",-2);}
        else {add("High Pass",26);add("Compressor",-10);add("Limiter",-1);}
    }
    changed();editor(4);
}
void Workstation::pluginMenu(){
    auto* t=track();require(t,"Select a track first");
    auto blocked=StringArray::fromLines(prefs.getValue("blockedVST"));
    auto favorites=StringArray::fromLines(prefs.getValue("favoriteVST"));favorites.removeEmptyStrings();
    auto path=t->pluginPath;auto* live=insert(*t);
    PopupMenu menu;
    if(live)menu.addSectionHeader(live->instance->getName()+"   /   "+String(live->instance->getLatencySamples())+" samples");
    menu.addItem(1,"Open VST3 file...");menu.addItem(2,"Discover in folder...");menu.addItem(3,"Restore saved insert",!live&&path.isNotEmpty());
    menu.addItem(4,"Plugin editor",live);menu.addItem(5,"Parameter controls",live);
    menu.addItem(6,"Unload and clear",path.isNotEmpty());menu.addItem(7,"Favorite",live,favorites.contains(path));menu.addItem(8,"Clear crash blacklist",!blocked.isEmpty());
    menu.addItem(9,"Programs...",live&&live->instance->getNumPrograms()>0);
    int n=100;for(auto& f:favorites)menu.addItem(n++,File(f).getFileNameWithoutExtension());
    int id=menu.show();if(!id)return;
    if(id==4||id==5){
        auto view=live->editor(id==5);DialogWindow::LaunchOptions opts;
        opts.dialogTitle=live->instance->getName();opts.dialogBackgroundColour=Colour(0xff202225);opts.content.setNonOwned(view.get());
        opts.useNativeTitleBar=true;opts.resizable=false;opts.runModal();dirty=true;return;
    }
    if(id==6){beginEdit();t->plugin.reset();t->pluginPath.clear();t->pluginState.clear();changed();return;}
    if(id==7){if(favorites.contains(path))favorites.removeString(path);else favorites.add(path);prefs.setValue("favoriteVST",favorites.joinIntoString("\n"));return;}
    if(id==8){prefs.removeValue("blockedVST");return;}
    if(id==9){PopupMenu programs;for(int i=0;i<live->instance->getNumPrograms();++i)programs.addItem(i+1,live->instance->getProgramName(i).isEmpty()?String(i+1):live->instance->getProgramName(i));
        if(int k=programs.show()){live->instance->setCurrentProgram(k-1);dirty=true;}return;}
    if(id==1){FileChooser ch("Select a trusted VST3",{},"*.vst3");if(!ch.browseForFileToOpen())return;path=ch.getResult().getFullPathName();}
    if(id==2){
        FileChooser ch("Choose a VST3 directory");if(!ch.browseForDirectory())return;
        auto list=ch.getResult().findChildFiles(File::findFilesAndDirectories,true,"*.vst3");
        require(!list.isEmpty(),"No VST3 files in this directory.");list.sort();
        auto term=textInput("Discover","Filter names or use * for all","*");if(term.isEmpty())return;
        PopupMenu matches;int i=0;for(auto& file:list){++i;if(term=="*"||file.getFileName().containsIgnoreCase(term))matches.addItem(i,file.getFileNameWithoutExtension()+"  /  "+file.getParentDirectory().getFileName());}
        require(matches.getNumItems(),"No matching plugins");int picked=matches.show();if(!picked)return;path=list[picked-1].getFullPathName();
    }
    if(id>=100)path=favorites[id-100];
    require(!blocked.contains(path),"Previous load failed. Clear the blacklist only after checking the plugin.");
    if(!confirm("Load native plugin?","Only open trusted VST3 software. It will execute in the Sounce process.\n"+path))return;
    engine.play(false);snapshot(session);saveProject(session,recovery,false,false);
    blocked.add(path);prefs.setValue("blockedVST",blocked.joinIntoString("\n"));prefs.saveIfNeeded();
    auto s=status();auto v=std::make_shared<Insert>(path,id==3?t->pluginState:String{},s.hz>0?s.hz:rate,std::max(s.block,512));
    blocked.removeString(path);prefs.setValue("blockedVST",blocked.joinIntoString("\n"));prefs.saveIfNeeded();
    beginEdit();t->plugin=v;t->pluginPath=path;t->pluginState=v->snapshot();changed();
    guide("VST3",v->instance->getName(),v->instance->getPluginDescription().category+"   "+String(v->instance->getLatencySamples())+" sample latency");
}
void Workstation::guided(){
    PopupMenu m;m.addItem(1,"Open Flow guides");m.addItem(2,"Timeline shortcuts");m.addItem(3,"Recording");m.addItem(4,"About Sounce");m.addItem(5,"Open documentation");
    switch(m.show()){
        case 1:editor(7);return;
        case 2:AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Arrangement","Space plays. S splits. Ctrl+D duplicates. Shift selects multiple clips. Drag edges to trim and top corners to fade. Alt-drag slips. Ctrl+wheel zooms. Shift+wheel scrolls. Shift-click and Alt-click on the ruler set loop bounds. Right-click for regions. Ctrl+K searches commands.");return;
        case 3:AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Recording","Select Audio to configure an input. Arm an audio track and press R. Use headphones for monitoring. Select an instrument track and press R to record MIDI. Set audio count-in and punch under Tools > Preferences.");return;
        case 4:AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Sounce 0.1.0  /  Preview","Native audio workstation. AGPL-3.0-only. No warranty. See the accompanying license, source and notices. Save frequently, especially before loading third-party plug-ins.");return;
        case 5:{auto readme=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("README.md");if(readme.exists())readme.revealToUser();else URL("https://github.com/Arhaan-Siddiquee/Sounce#readme").launchInDefaultBrowser();return;}
    }
}
}
