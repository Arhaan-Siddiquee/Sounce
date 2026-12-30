#include "Engine.h"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <numbers>

namespace sounce {
// Timed path includes all scheduling, DSP, meters and snapshots. No UI, driver,
// storage or plug-ins. Half the tracks replay source audio and half synthesize.
void benchmarkAudio(){
    using Clock=std::chrono::steady_clock;
    constexpr int block=256, seconds=4;
    auto source=std::make_shared<Sample>();
    source->audio.setSize(2,int(rate*seconds));
    for(int ch=0;ch<2;++ch)for(int i=0;i<source->audio.getNumSamples();++i) {
        source->audio.setSample(ch,i,float(.4*std::sin(2*std::numbers::pi*(330+ch*50)*i/rate)));
    }
    std::cout<<"tracks,sample_rate,block,peak,render_s,audio_s,wall_ratio,worst_block_ms,budget_ms,late_blocks\n";
    for(int hz:{48000,96000})for(int n:{8,16,32}){
        Project project;project.master=.9f;
        for(int i=0;i<n;++i) {
            auto& t=project.tracks.emplace_back();
            t.kind=i%2?Kind::Synth:Kind::Audio;t.id=i+1;
            t.gain=1.f/n;t.pan=(i%7-3)/6.f;
            t.fx={makeEffect("EQ"),makeEffect("Compressor")};
            if(i%4==0)t.fx.push_back(makeEffect("Delay"));
            auto& c=t.clips.emplace_back();c.length=Frame(seconds*rate);
            if(i%2) {
                for(int k=0;k<seconds*2;++k)c.notes.push_back({k*24000,22000,48+i,.8f});
            }else c.sample=source;
        }
        Engine engine;engine.prepare(hz,block);
        if(!engine.publish(project))throw std::runtime_error("Benchmark routing rejected");
        juce::AudioBuffer<float> buf(2,block);
        const double budget=double(block)/hz;
        float peak=0;
        double worst=0;
        int late=0;
        engine.play(true);
        const auto start=Clock::now();
        for(int offset=0;offset<seconds*hz;offset+=block) {
            const int nSamples=std::min(block,seconds*hz-offset);
            auto t=Clock::now();
            engine.process(nullptr,0,buf.getArrayOfWritePointers(),2,nSamples);
            double elapsed=std::chrono::duration<double>(Clock::now()-t).count();
            worst=std::max(worst,elapsed);late+=int(elapsed>budget);
            peak=std::max(peak,buf.getMagnitude(0,nSamples));
        }
        double duration=std::chrono::duration<double>(Clock::now()-start).count();
        if(!std::isfinite(peak)||peak<=0)throw std::runtime_error("Benchmark generated invalid audio");
        std::cout<<n<<','<<hz<<','<<block<<','<<peak<<','<<duration<<','<<seconds<<','
                 <<duration/seconds<<','<<worst*1000<<','<<budget*1000<<','<<late<<std::endl;
    }
}
}
