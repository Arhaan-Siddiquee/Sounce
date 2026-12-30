#include "App/Workstation.h"
#include <iostream>
namespace sounce {
using namespace juce;
void testMidiEditor();
void Workstation::checkGui(File target){
    engine.prepare(48000,256);select(0,0);engine.play(true);
    AudioBuffer<float> b(2,256);
    for(int i=0;i<136;++i)engine.process(nullptr,0,b.getArrayOfWritePointers(),2,256);
    require(status().playing&&status().position>0,"Transport not running");
    for(int page=0;page<=7;++page){
        editor(page);auto image=createComponentSnapshot(getLocalBounds(),true,1.0f,SoftwareImageType{});
        require(image.isValid()&&image.getWidth()==1440&&image.getHeight()==900,"Studio layout");
        if(target!=File{}){
            auto png=target.getChildFile("Sounce-"+String(page)+".png");png.deleteFile();FileOutputStream stream(png);
            require(stream.openedOk()&&PNGImageFormat{}.writeImageToStream(image,stream),"Screenshot");
        }
    }
    engine.play(false);
}
void acceptance(){
    std::cout<<"Engine and DSP"<<std::endl;testAudio();
    std::cout<<"MIDI and editors"<<std::endl;testMidi();testMidiEditor();testUI();
    auto folder=File::getSpecialLocation(File::tempDirectory).getChildFile("SounceTest-"+Uuid().toString());
    require(folder.createDirectory().wasOk(),"Create test folder");
    struct Cleanup{File file;~Cleanup(){file.deleteRecursively();}}cleanup{folder};
    auto f=[&](String name){return folder.getChildFile(name);};
    StringArray missing;
    for(int i=0;i<templates().size();++i){
        auto templateFile=f("Template.sounce");auto p=makeTemplate(i);saveProject(p,templateFile,false);
        auto copy=openProject(templateFile,missing);require(copy.title==p.title&&copy.end()==p.end()&&copy.tracks.size()==p.tracks.size(),"Template round trip");
    }
    std::cout<<"Offscreen studio"<<std::endl;
    {
        Workstation w(true);w.checkGui({});
        w.action(Action::New);w.action(Action::AddTrack,(int)Kind::Synth);w.action(Action::AddClip);
        require(w.clip()&&w.track()->kind==Kind::Synth,"Host create clip");w.action(Action::Duplicate);
        require(w.track()->clips.size()==2,"Clip copy");w.action(Action::Undo);require(w.track()->clips.size()==1,"Undo");
        w.action(Action::Redo);require(w.track()->clips.size()==2,"Redo");
    }
    std::cout<<"Record test signal"<<std::endl;
    auto file=f("Portable/Project.sounce");
    {
        Project p;auto& t=p.tracks.emplace_back();t.arm=true;
        auto wav=f("Input.wav");Engine engine;engine.prepare(rate,256);require(engine.publish(p),"Publish record graph");
        require(engine.record(wav,1).isEmpty(),"Arm disk writer");
        AudioBuffer<float> signal(2,256),output(2,256);
        for(int n=0;n<192;++n){
            for(int i=0;i<256;++i)for(int c=0;c<2;++c)
                signal.setSample(c,i,float(.2*std::sin((n*256+i)*.046)));
            engine.process(signal.getArrayOfReadPointers(),2,output.getArrayOfWritePointers(),2,256);
        }
        engine.play(false);auto take=engine.finish();require(take.error.isEmpty()&&take.file==wav,"Capture finalization");
        auto audio=decode(wav);require(audio->audio.getNumSamples()==49152&&audio->audio.getMagnitude(0,49152)>.19f,"Disk capture");
        Workstation desk(true);desk.setSession(p);desk.addMedia(audio,-2,0);desk.seek(24576);desk.action(Action::Split);
        require(desk.track()->clips.size()==2&&desk.track()->clips.back().offset==24576,"Split preserves source offset");
        desk.beginEdit();auto& channel=*desk.track();channel.fx.push_back(makeEffect("Saturation"));channel.fx[0].p[0]=9;
        channel.lanes={{"gain",{{0,.4f},{24000,.6f}}}};desk.changed();
        desk.action(Action::AddTrack,(int)Kind::Synth);desk.seek(0);desk.action(Action::AddClip);
        desk.clip()->notes.push_back({0,12000,59,.65f});desk.clip()->cc.push_back({0,1,61});desk.changed();
        auto mix=desk.project();mix.title="Original";saveProject(mix,file);mix.title="Reopened";saveProject(mix,file);
        writeMidi(mix,f("Loop.mid"));auto midi=readMidi(f("Loop.mid"),mix.bpm,3);
        require(midi.clips[0].notes.size()==1&&midi.clips[0].notes[0].key==59,"MIDI file round trip");
        require(wav.deleteFile(),"Remove original test audio");
    }
    std::cout<<"Reopen and render"<<std::endl;
    auto restored=openProject(file,missing);
    require(missing.isEmpty()&&restored.title=="Reopened"&&restored.tracks.size()==2,"Portable load");
    require(restored.tracks[0].fx[0].p[0]==9&&restored.tracks[0].lanes[0].points.size()==2&&restored.tracks[1].clips[0].notes.size()==1,"Session state");
    require(openProject(f("Portable/Project.sounce.bak"),missing).title=="Original","Rolling backup");
    saveProject(restored,f("Recovery.sounce"),false,false);require(openProject(f("Recovery.sounce"),missing).end()==restored.end(),"Autosave");
    archiveProject(restored,f("Project.zip"));require(ZipFile(f("Project.zip")).getNumEntries()==2,"Archive contents");
    auto wav=f("Master.wav");auto result=render(restored,wav,{});
    require(result.peak>.03f&&result.rms>.005f&&result.lufs>-90,"Non-silent stereo render");
    auto master=decode(wav);require(master->audio.getNumChannels()==2&&master->audio.getNumSamples()==restored.end(),"Decoded WAV metadata");
    Project playback;playback.tracks.emplace_back().clips.push_back(audioClip(master,0));
    Engine e;e.prepare(44100,512);require(e.publish(playback),"Reimport master");e.play(true);
    AudioBuffer<float> output(2,512);e.process(nullptr,0,output.getArrayOfWritePointers(),2,512);
    require(output.getMagnitude(0,512)>.01f,"Playback of exported audio");
    RenderOptions opt;opt.normalise=opt.dither=opt.flac=true;opt.bits=16;opt.channels=1;opt.hz=44100;opt.start=12000;opt.end=36000;
    auto norm=render(restored,f("Mono.flac"),opt);auto mono=decode(f("Mono.flac"));
    require(mono->audio.getNumSamples()==22050&&mono->audio.getNumChannels()==1&&std::abs(norm.peak-.89125)<.001,"FLAC range and normalization");
    bool cancel=false;auto size=wav.getSize();try{render(restored,wav,{},[](float){return false;});}catch(...){cancel=true;}
    require(cancel&&wav.getSize()==size,"Cancelled render preserves file");
    require(f("Portable/Media/Input.wav").deleteFile(),"Simulate missing media");auto offline=openProject(file,missing);require(missing.size()==1&&offline.tracks[0].clips[0].sample->audio.getNumSamples()==0,"Offline references");
    bool corrupt=false;file.replaceWithText("{\"version\":99}");try{openProject(file,missing);}catch(...){corrupt=true;}
    require(corrupt,"Future project version rejected");
    std::cout<<"Round trip verified, "<<result.summary()<<std::endl;
}
}
