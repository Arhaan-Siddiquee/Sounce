#pragma once
#include "Engine.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <thread>
#include <numbers>

namespace sounce::audio {
// Single producer on the device thread, single consumer on a disk thread.
// A WAV header checkpoint roughly every second leaves a playable prefix on interruption.
class Recorder final {
    static constexpr uint32_t capacity=1u<<19;
    std::array<std::vector<float>,2> ring;
    std::atomic<uint32_t> write{},read{};
    std::atomic<bool> closing{},overflow{},failed{},interrupted{};
    std::unique_ptr<juce::AudioFormatWriter> writer;
    std::thread disk;
    uint32_t skip{};
    int64_t countLength{},countAt{},captured{},target=-1;
    Frame beat{};
    int beats{};
    Frame startAt{},finishAt{};
    bool exact=false,armed=false;
    Take take;
    double hz;
    bool started=false;
    int latency;
    void drain() {
        uint32_t mark=0;
        for(;;) {
            const bool done=closing.load();
            const uint32_t r=read.load(std::memory_order_relaxed),pending=write.load()-r;
            if(pending==0) {
                if(done)break;
                std::this_thread::sleep_for(std::chrono::milliseconds(3));
                continue;
            }
            const uint32_t offset=r%capacity;
            const uint32_t n=std::min({pending,capacity-offset,8192u});
            const float* data[]={ring[0].data()+offset,ring[1].data()+offset};
            if(!writer->writeFromFloatArrays(data,2,int(n))) {failed=true;break;}
            read.store(r+n);
            if((mark+=n)>=hz) {writer->flush();mark=0;}
        }
        writer->flush();
    }
public:
    Recorder(const juce::File& file,int trackId,double sampleRate,int latencySamples,
             const Project& project,Frame punchIn,Frame punchOut,int bars)
        :beat(project.beat()),beats(project.beats),startAt(punchIn),finishAt(punchOut),
         exact(punchIn>=0 || punchOut>=0 || bars>0),take{file,trackId,0,{}},hz(sampleRate),latency(latencySamples) {
        countLength=std::llround(double(beat)*beats*bars*hz/rate);
    }
    bool begin(double& pos) noexcept {
        if(armed)return false;
        armed=true;
        if(startAt>=0)pos=double(startAt);
        if(finishAt>=0)target=std::max<int64_t>(0,std::llround((finishAt-pos)*hz/rate));
        return true;
    }
    bool bounded()const noexcept {return target>=0;}
    bool complete()const noexcept{return bounded()&&captured>=target;}
    Frame punchEnd()const noexcept{return finishAt;}
    int constrain(int n)const noexcept{
        if(!bounded()||complete())return n;
        return int(std::min<int64_t>(n,target-captured+(started?int64_t(skip):latency)));
    }
    bool counting()const noexcept{return countAt<countLength;}
    int countSize(int n)const noexcept{return int(std::min<int64_t>(n,countLength-countAt));}
    void click(juce::AudioBuffer<float>& out) noexcept {
        for(int i=0;i<out.getNumSamples();++i) {
            const double position=countAt++*rate/hz;
            const double t=std::fmod(position,double(beat))/rate;
            if(t>.035)continue;
            double frequency=int64_t(position/beat)%beats==0?1650.:990.;
            float value=float(.22*std::sin(2*std::numbers::pi*frequency*t)*std::exp(-145*t));
            for(int ch=0;ch<2;++ch)out.addSample(ch,i,value);
        }
    }
    ~Recorder(){close();}
    juce::String open() {
        if(take.file.exists())return "Recording destination already exists.";
        auto file=take.file.createOutputStream();
        if(!file || !file->openedOk())return "Cannot create the recording file.";
        std::unique_ptr<juce::OutputStream> stream=std::move(file);
        writer=juce::WavAudioFormat{}.createWriterFor(stream,juce::AudioFormatWriterOptions{}
            .withSampleRate(hz).withNumChannels(2).withBitsPerSample(24));
        if(!writer)return "Cannot initialise WAV encoder.";
        for(auto& channel:ring)channel.resize(capacity);
        disk=std::thread([this]{drain();});
        return {};
    }
    void interrupt() noexcept {interrupted=true;}
    void capture(const float* l,const float* r,int samples,double position) noexcept {
        if(!l || interrupted || overflow || failed){if(!l)interrupted=true;return;}
        if(!started){
            const double at=position-(exact ? 0 : latency*rate/hz);
            take.start=std::max(Frame(0),Frame(std::llround(at)));
            skip=exact?uint32_t(latency):uint32_t(std::max(0.,std::round(-at*hz/rate)));
            started=true;
        }
        const uint32_t trim=std::min(skip,uint32_t(samples));skip-=trim;
        uint32_t count=uint32_t(samples)-trim;
        if(bounded())count=uint32_t(std::min<int64_t>(count,target-captured));
        captured+=count;
        const uint32_t w=write.load(std::memory_order_relaxed);
        if(count>capacity-(w-read.load())) {overflow=true;return;}
        const uint32_t offset=w%capacity,first=std::min(count,capacity-offset);
        for(int ch=0;ch<2;++ch){
            auto* src=(ch&&r?r:l)+trim;
            std::copy_n(src,first,ring[ch].data()+offset);
            std::copy_n(src+first,count-first,ring[ch].data());
        }
        write.store(w+count);
    }
    Take close(){
        if(disk.joinable()) {closing=true;disk.join();writer.reset();}
        if(failed)take.error="Disk write failed. A partial WAV may be recoverable.";
        else if(overflow)take.error="Recording buffer overrun. Only a continuous prefix was saved.";
        else if(interrupted)take.error="Input interrupted or device changed. Check the partial recording.";
        else if(!started || !captured)take.error="No input samples were captured.";
        return take;
    }
    bool problem() const noexcept{return interrupted||failed||overflow;}
};
}
