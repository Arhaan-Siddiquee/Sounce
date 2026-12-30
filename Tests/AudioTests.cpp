#include "Engine.h"
#include "DSP/Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <stdexcept>
#include <thread>

namespace sounce {
namespace {
using Buffer=juce::AudioBuffer<float>;
void checkAudio(bool condition,const char* text) {
    if(!condition)throw std::runtime_error(std::string("Audio: ")+text);
}
bool near(float a,float b){return std::abs(a-b)<.00002f;}
Project signal(int n,float amplitude=.25f) {
    Project p;p.master=1;
    auto& t=p.tracks.emplace_back();t.gain=1;
    auto sample=std::make_shared<Sample>();sample->audio.setSize(1,n);
    std::fill_n(sample->audio.getWritePointer(0),n,amplitude);
    auto& c=t.clips.emplace_back();c.sample=sample;c.length=n;
    return p;
}
void render(Engine& engine,Buffer& block,int n) {
    engine.process(nullptr,0,block.getArrayOfWritePointers(),2,n);
}
void checkRouting() {
    auto p=signal(1024);
    p.tracks.resize(3);
    auto& t=p.tracks[0]; t.output=2;t.sendTo=3;t.send=.5f;t.gain=.5f;
    auto& bus=p.tracks[1];bus.id=2;bus.gain=1;bus.kind=Kind::Bus;
    auto& ret=p.tracks[2];ret.id=3;ret.gain=1;ret.kind=Kind::Return;
    Engine e;Buffer block(2,64);
    e.prepare(rate,41);checkAudio(e.publish(p),"valid graph");e.play(true);
    render(e,block,64);
    checkAudio(near(block.getSample(0,3),.1875f),"post send");
    t.pre=true;e.publish(p);render(e,block,64);
    checkAudio(near(block.getSample(1,63),.25f),"pre send");
    ret.output=1;checkAudio(!e.publish(p),"feedback rejection");ret.output=0;
    t.output=999;checkAudio(!e.publish(p),"unknown destination");t.output=2;
    bus.id=1;checkAudio(!e.publish(p),"duplicate id");bus.id=2;
    render(e,block,64);checkAudio(near(block.getSample(1,0),.25f),"invalid update preserves graph");
    t.pre=false;ret.mute=true;t.pan=1;t.invert=true;bus.solo=true;e.publish(p);render(e,block,64);
    checkAudio(near(block.getSample(1,5),-.125f) && near(block.getSample(0,5),0),"solo bus, mute return, polarity, pan");
    bus.mono=true;e.publish(p);render(e,block,64);
    checkAudio(near(block.getSample(0,5),-.0625f),"mono");
    const auto state=e.status();
    checkAudio(near(state.master.rms,.0625f)&&near(state.tracks[1].r,.0625f)&&near(state.scope.back(),-.0625f),"meter and scope");
}
void checkSidechain(){
    auto p=signal(4096,1);auto key=p.tracks[0];key.id=2;
    key.gain=0;key.sendTo=1;key.pre=true;key.send=1;
    p.tracks.push_back(key);
    p.tracks[0].clips[0].gain=.05f;
    auto& fx=p.tracks[0].fx.emplace_back(makeEffect("Sidechain Compressor"));
    fx.p={-20,4,1,100};
    Engine e;e.prepare(rate,256);e.publish(p);e.play(true);
    Buffer b(2,4096);render(e,b,4096);
    checkAudio(near(b.getSample(0,4095),.0088914f),"sidechain gain");
    fx.bypass=true;e.publish(p);e.seek(0);render(e,b,256);
    checkAudio(near(b.getSample(0,0),.05f),"sidechain bypass keeps detector out of program");
}
void checkTransport() {
    auto p=signal(80);p.tracks[0].clips[0].start=8;p.tracks[0].clips[0].fadeIn=8;p.tracks[0].clips[0].fadeOut=8;
    Engine e;Buffer block(2,256);
    e.publish(p);e.prepare(rate,13);e.play(true);
    render(e,block,100);
    checkAudio(near(block.getSample(0,0),0)&&near(block.getSample(0,12),.125f)&&near(block.getSample(0,84),.125f)&&near(block.getSample(0,88),0),"sample accurate placement and fades");
    e.seek(16);e.play(false);render(e,block,8);
    checkAudio(e.status().position==16&&block.getSample(0,0)==0,"pause and seek");
    e.play(true);e.prepare(96000,9);render(e,block,32);
    checkAudio(e.status().position==32&&near(block.getSample(0,30),.25f),"device change keeps state");
    e.prepare(rate,50);
    p.loop=true;p.left=0;p.right=19;e.publish(p);e.seek(0);render(e,block,57);
    checkAudio(e.status().position==0&&near(block.getSample(0,28),block.getSample(0,9))&&near(block.getSample(0,54),.25f),"loop wrap");
    auto media=std::make_shared<Sample>();media->audio.setSize(1,64);
    for(int i=0;i<64;i++)media->audio.setSample(0,i,i*.01f);
    media->hz=24000;auto& c=p.tracks[0].clips[0];c.start=0;c.sample=media;c.offset=4;c.loopLength=10;c.fadeIn=0;
    p.loop=false;e.publish(p);render(e,block,16);
    checkAudio(near(block.getSample(0,1),.025f)&&near(block.getSample(0,6),0),"source interpolation and clip loop");
    p.tracks.clear();p.click=true;e.publish(p);e.seek(0);render(e,block,200);
    checkAudio(block.getMagnitude(0,0,200)>.1f,"metronome");
}
void checkAutomation() {
    auto p=signal(128,.5f);auto& t=p.tracks[0];
    t.lanes={{"gain",{{64,1},{0,0}}},{"pan",{{0,-1},{64,1}}},{"fx0.0",{{0,0},{64,-6.0206f}}}};
    t.fx.push_back(makeEffect("Gain"));
    Engine e;e.prepare(rate,64);e.publish(p);e.play(true);Buffer b(2,128);render(e,b,128);
    checkAudio(near(b.getSample(0,32),.25f)&&near(b.getSample(1,32),.25f)&&near(b.getSample(0,64),0)&&near(b.getSample(1,64),.25f),"automation interpolation and effect modulation");
}
void checkProcessors() {
    checkAudio(catalogue().size()==fx::count,"catalogue count");
    Buffer b(2,4096);
    for(const auto& info:catalogue()){
        auto id=fx::lookup(info.type);
        auto effect=makeEffect(info.type);
        checkAudio(info.params.size()<=4 && effect.type==info.type,"parameter metadata");
        fx::Processor processor(id,rate);
        for(int pass=-1;pass<3;++pass){
            for(size_t j=0;j<info.params.size();++j){
                auto& arg=info.params[j];
                effect.p[j]=pass==1?arg.low:pass==2?arg.high:arg.initial;
            }
            if(pass==-1 && info.params.size()==4 && info.params.back().name=="Mix")effect.p[3]=0;
            if(id==fx::gain&&pass==0)effect.p[0]=-6;
            if(id==fx::matrix&&pass==0)effect.p[1]=.4f;
            for(int ch=0;ch<2;++ch)for(int i=0;i<4096;++i)b.setSample(ch,i,1.2f*std::sin(.06f*i+.4f*ch));
            processor.reset();processor.run(b,effect.p,120);
            double delta=0;
            for(int ch=0;ch<2;++ch)for(int i=0;i<4096;++i) {
                float v=b.getSample(ch,i);
                checkAudio(std::isfinite(v)&&std::abs(v)<500,"effect stability");
                delta+=std::abs(v-1.2f*std::sin(.06f*i+.4f*ch));
            }
            if(pass==-1 && info.params.back().name=="Mix")checkAudio(delta<.001,"dry mix");
            if(pass==0 && delta<.001)throw std::runtime_error(("Effect did not change signal: "+info.type).toStdString());
        }
        auto p=signal(256);
        effect.bypass=true;p.tracks[0].fx.push_back(effect);
        Engine e;e.publish(p);e.play(true);render(e,b,256);
        checkAudio(near(b.getSample(0,200),.25f),"bypass transparency");
    }
    auto lp=makeEffect("Low Pass");lp.p[0]=900;
    checkAudio(filterMagnitude(lp,40,rate)>.99&&filterMagnitude(lp,12000,rate)<.01,"low pass response");
    auto hp=makeEffect("High Pass");hp.p[0]=1000;
    checkAudio(filterMagnitude(hp,50,rate)<.01&&filterMagnitude(hp,8000,rate)>.99,"high pass response");
    fx::Processor echo(fx::delay,rate);b.clear();b.setSample(0,0,1);
    echo.run(b,{10,0,0,1},120);
    checkAudio(near(b.getSample(0,480),1)&&near(b.getSample(0,0),0),"delay timing");
    fx::Processor room(fx::reverb,rate);b.clear();b.setSample(0,0,1);room.run(b,{.2f,.64f,.1f,1},120);
    checkAudio(b.getMagnitude(0,30,4066)>.05f&&b.getMagnitude(1,30,4066)>.05f,"stereo reflections");
    fx::Processor comp(fx::compressor,rate);
    for(int ch=0;ch<2;++ch)std::fill_n(b.getWritePointer(ch),4096,1.f);
    float gr=comp.run(b,{-20,4,.5f,100},120);
    checkAudio(gr>14.9f&&gr<15.1f&&b.getSample(0,4000)<.18f,"compressor ratio");
}
void checkRecorder(){
    Engine e;e.prepare(rate,128);
    auto p=signal(1024);p.tracks[0].clips.clear();p.tracks[0].monitor=true;e.publish(p);
    juce::TemporaryFile path(".wav");const auto file=path.getFile();
    e.seek(1242);
    checkAudio(e.record(file,1).isEmpty(),"start recorder");
    Buffer mono(1,4096),output(2,4096);
    for(int i=0;i<4096;++i)mono.setSample(0,i,.5f*std::sin(.05f*i));
    for(int i=0;i<4;++i)e.process(mono.getArrayOfReadPointers(),1,output.getArrayOfWritePointers(),2,4096);
    checkAudio(near(output.getSample(1,120),mono.getSample(0,120)),"monitor");
    e.play(false);auto result=e.finish();
    checkAudio(result.error.isEmpty()&&result.start==1242&&result.trackId==1,"finish take");
    checkAudio(e.record(file,1).isNotEmpty(),"preserve existing recording");
    std::unique_ptr<juce::AudioFormatReader> reader(juce::WavAudioFormat{}.createReaderFor(file.createInputStream().release(),true));
    checkAudio(reader&&reader->lengthInSamples==16384&&reader->bitsPerSample==24&&reader->numChannels==2&&reader->sampleRate==rate,"recorded WAV format");
    output.clear();
    checkAudio(reader->read(&output,0,4096,12288,true,true)&&near(output.getSample(0,120),mono.getSample(0,120))&&near(output.getSample(1,777),mono.getSample(0,777)),"WAV roundtrip");
}
void checkPunch(){
    Engine e;e.prepare(rate,171);
    Project p;p.tracks.emplace_back();p.bpm=240;p.beats=1;p.loop=true;p.left=0;p.right=96;
    e.publish(p);e.seek(1032);
    juce::TemporaryFile file(".wav");
    checkAudio(e.record(file.getFile(),1,0,190,1).isEmpty(),"begin count-in");
    Buffer mic(1,13000),monitor(2,13000);
    for(int i=0;i<13000;++i)mic.setSample(0,i,.2f*std::sin(i*.051f));
    e.process(mic.getArrayOfReadPointers(),1,monitor.getArrayOfWritePointers(),2,11750);
    checkAudio(e.status().position==0&&e.status().playing&&monitor.getMagnitude(0,0,500)>.1f,"count-in clock");
    e.process(mic.getArrayOfReadPointers(),1,monitor.getArrayOfWritePointers(),2,1150);
    checkAudio(!e.status().playing&&e.status().recording&&e.status().position==190,"sample bounded punch-out");
    auto take=e.finish();
    checkAudio(take.start==0&&take.error.isEmpty(),"punch take position");
    std::unique_ptr<juce::AudioFormatReader> reader(juce::WavAudioFormat{}.createReaderFor(take.file.createInputStream().release(),true));
    checkAudio(reader && reader->lengthInSamples==190 && reader->read(&monitor,0,190,0,true,true)
               && near(monitor.getSample(0,0),mic.getSample(0,250))
               && near(monitor.getSample(0,189),mic.getSample(0,439)),"punch excludes count and post-roll");
    juce::TemporaryFile missing(".wav");
    checkAudio(e.record(missing.getFile(),1,128,256).isEmpty(),"begin interrupted take");
    render(e,monitor,100);
    checkAudio(!e.status().playing&&e.finish().error.isNotEmpty(),"missing input");
}
void checkPublishing(){
    auto p=signal(64);p.loop=true;p.right=64;
    Engine e;e.prepare(rate,64);e.publish(p);e.play(true);
    std::atomic<bool> bad{};
    std::thread thread([&]{
        Buffer b(2,64);
        for(int i=0;i<4000;++i){
            render(e,b,64);auto v=b.getSample(0,42);
            if(!(near(v,.25f)||near(v,.125f)))bad=true;
        }
    });
    for(int i=0;i<1500;++i){p.tracks[0].gain=i%2?.5f:1.f;if(!e.publish(p))bad=true;}
    thread.join();
    checkAudio(!bad,"snapshot exchange");
}
}
void testAudio(){
    checkTransport();checkRouting();checkSidechain();checkAutomation();checkProcessors();checkRecorder();checkPunch();checkPublishing();
}
}
