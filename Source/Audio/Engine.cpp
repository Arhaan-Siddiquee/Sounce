#include "Engine.h"
#include "Mixer/Graph.h"
#include "Recorder.h"
#include <mutex>
#include <thread>

namespace sounce {
namespace {
using mixer::Graph;
using mixer::Block;
using mixer::Event;
using audio::Recorder;

struct AtomicMeter {
    std::atomic<float> l{},r{},rms{};
    void assign(const Meter& m) noexcept {
        l.store(m.l,std::memory_order_relaxed);
        r.store(m.r,std::memory_order_relaxed);
        rms.store(m.rms,std::memory_order_relaxed);
    }
    Meter read() const noexcept {return {l.load(),r.load(),rms.load()};}
};

// Bounded multi-producer queue. Each producer commits its slot after claiming it.
// The consumer never waits for an unfinished claim.
struct Inbox {
    static constexpr uint32_t capacity=512;
    struct Slot { std::atomic<bool> ready{}; Event event; };
    std::array<Slot,capacity> slots{};
    std::atomic<uint32_t> head{},tail{};
    std::atomic<bool> panic{};
    void push(int id,const juce::MidiMessage& message) noexcept {
        auto size=message.getRawDataSize();
        if(size<1 || size>3)return;
        auto w=head.load();
        for(int attempt=0;attempt<16;++attempt) {
            if(w-tail.load()>=capacity)break;
            if(!head.compare_exchange_strong(w,w+1))continue;
            auto& slot=slots[w%capacity];
            slot.event.id=id;
            slot.event.bytes=size;
            std::copy_n(message.getRawData(),size,slot.event.data.data());
            slot.ready=true;
            return;
        }
        panic=true;
    }
    int pop(Event* events) noexcept {
        int n=0;
        auto r=tail.load();
        while(n<int(capacity)) {
            auto& slot=slots[r%capacity];
            if(!slot.ready)break;
            events[n++]=slot.event;
            slot.ready=false;
            ++r;
        }
        tail=r;
        return n;
    }
};
}

struct Engine::Impl final:juce::AudioIODeviceCallback {
    // One render thread. An odd epoch spans its entire read-side critical section.
    // Deletion on the publishing thread occurs only after that reader exits.
    std::atomic<uint64_t> epoch{};
    std::atomic<Graph*> active{};
    std::unique_ptr<Graph> graph;
    std::vector<std::pair<uint64_t,std::unique_ptr<Graph>>> retired;
    std::mutex control;
    Project project;
    std::unique_ptr<juce::AudioDeviceManager> manager;
    std::unique_ptr<juce::XmlElement> lastDevice;
    bool registered=false;
    std::atomic<bool> enabled{},running{},deviceError{},pluginError{};
    std::atomic<int> latency{},block{512},drops{};
    std::atomic<double> hz{rate};
    std::atomic<Frame> position{},jump{-1};
    std::atomic<bool> stopRequested{};
    std::atomic<float> reduction{};
    std::atomic<Recorder*> recording{};
    std::unique_ptr<Recorder> writer;
    std::array<AtomicMeter,maxTracks> meters{};
    AtomicMeter master;
    std::array<std::atomic<float>,1024> scope{};
    std::atomic<int> scopeEnd{};
    Block sum{2,512};
    juce::MidiBuffer midi;
    Inbox inbox;
    std::array<Event,Inbox::capacity> events{};
    double cursor=0;
    bool wasPlaying=false;

    Impl() {
        midi.ensureSize(100000);
        install(project,false);
    }
    ~Impl(){
        if(manager) {
            if(registered)manager->removeAudioCallback(this);
            manager->closeAudioDevice();
        }
        stopRecording();
    }
    bool install(const Project& next,bool reuse) {
        auto fresh=std::make_unique<Graph>();
        if(!fresh->compile(next,hz.load(),block.load(),reuse?graph.get():nullptr))return false;
        if(&next!=&project)project=next;
        // Reserve before publication so an allocation failure cannot invalidate active.
        if(retired.capacity()<=retired.size())retired.reserve(retired.size()*2+1);
        active.store(fresh.get());
        auto stamp=epoch.load();
        std::erase_if(retired,[stamp](const auto& pair){return stamp!=pair.first;});
        if(graph && (stamp&1u))retired.emplace_back(stamp,std::move(graph));
        graph=std::move(fresh);
        return true;
    }
    // Configuration is serialized by JUCE against its own callbacks. Offline callers
    // configure before rendering. This lock is never acquired by the render path.
    void prepare(double sr,int size) {
        std::lock_guard lock(control);
        hz=std::isfinite(sr)?std::clamp(sr,8000.,768000.):rate;
        block=std::clamp(size,1,65536);
        sum.setSize(2,block.load());
        install(project,false);
        wasPlaying=false;
    }
    Take stopRecording(){
        if(!writer)return {};
        recording=nullptr;
        auto stamp=epoch.load();
        if(stamp&1u)while(stamp==epoch.load())std::this_thread::yield();
        return std::exchange(writer,nullptr)->close();
    }
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override {
        prepare(device->getCurrentSampleRate(),device->getCurrentBufferSizeSamples());
        latency=std::max(0,device->getOutputLatencyInSamples()+device->getInputLatencyInSamples());
        deviceError=false;enabled=true;
    }
    void audioDeviceStopped() override {
        enabled=false;
        std::lock_guard lock(control);
        if(writer){writer->interrupt();running=false;}
    }
    void audioDeviceError(const juce::String&) override {deviceError=true;}
    void audioDeviceIOCallbackWithContext(const float* const* input,int inputs,float* const* output,
                                         int outputs,int samples,const juce::AudioIODeviceCallbackContext&) override {
        render(input,inputs,output,outputs,samples);
    }

    void render(const float* const* input,int inputs,float* const* output,int outputs,int samples) {
        if(samples<=0)return;
        juce::ScopedNoDenormals noDenormals;
        epoch.fetch_add(1);
        struct Guard {std::atomic<uint64_t>& e; ~Guard(){e.fetch_add(1);}} guard{epoch};
        auto& g=*active.load();
        auto* rec=recording.load();
        bool playing=running.load();
        const Frame requested=jump.exchange(-1);
        if(requested>=0)cursor=double(requested);
        const bool startRecording=rec && playing && rec->begin(cursor);
        const auto stopped=stopRequested.exchange(false);
        if(requested>=0 || startRecording || stopped || (wasPlaying&&!playing))g.reset(true);
        else if(!wasPlaying && playing)g.reset(false);
        wasPlaying=playing;
        const float* l=nullptr; const float* r=nullptr;
        for(int i=0;input && i<inputs;++i)if(input[i]) {
            if(!l)l=input[i];else {r=input[i];break;}
        }
        int first=-1,second=-1;
        for(int i=0;output && i<outputs;++i)if(output[i]){
            if(first<0)first=i;
            else if(second<0)second=i;
            else std::fill_n(output[i],samples,0.f);
        }
        int numEvents=inbox.pop(events.data());
        bool panic=inbox.panic.exchange(false);
        if(panic) {++drops;numEvents=0;}
        int start=0;
        const double step=rate/g.hz;
        const double left=double(g.project.left),right=double(g.project.right);
        const bool loop=playing && (!rec || !rec->bounded()) && g.project.loop && left>=0 && right>left;
        std::array<Meter,maxTracks> peaks{};
        Meter masterPeaks;
        float maxReduction=0;
        int write=scopeEnd.load();
        while(start<samples) {
            int n=std::min(g.quantum,samples-start);
            const bool countIn=playing && rec && rec->counting();
            if(countIn)n=rec->countSize(n);
            else if(rec && playing)n=rec->constrain(n);
            if(loop && !countIn) {
                if(cursor>=right-1.e-7){
                    cursor=left+std::fmod(std::max(0.,cursor-right),right-left);
                    g.reset(false);
                }
                n=std::min(n,int(std::clamp(std::ceil((right-cursor)/step-1e-8),1.,double(n))));
            }
            if(rec && playing && !countIn)rec->capture(l?l+start:nullptr,r?r+start:nullptr,n,cursor);
            Block mix(sum.getArrayOfWritePointers(),2,n);
            std::array<Meter,maxTracks> now{};
            float gr=0;
            try{
                g.render(mix,l?l+start:nullptr,r?r+start:nullptr,cursor,playing && !countIn,
                         midi,events.data(),numEvents,panic,now.data(),gr);
                if(countIn)rec->click(mix);
            }catch(...){
                pluginError=true;mix.clear();running=false;
            }
            auto combine=[samples,n](Meter& acc,const Meter& value){
                acc.l=std::max(acc.l,value.l);acc.r=std::max(acc.r,value.r);
                acc.rms+=value.rms*value.rms*n/samples;
            };
            for(size_t i=0;i<g.channels.size();++i)combine(peaks[i],now[i]);
            combine(masterPeaks,mixer::measure(mix));
            maxReduction=std::max(maxReduction,gr);
            numEvents=0;panic=false;
            const auto* a=mix.getReadPointer(0);const auto* b=mix.getReadPointer(1);
            for(int i=0;i<n;++i){
                float mono=(a[i]+b[i])*.5f;
                if(first>=0)output[first][start+i]=second<0?mono:a[i];
                if(second>=0)output[second][start+i]=b[i];
                scope[write].store(mono,std::memory_order_relaxed);
                write=(write+1)%int(scope.size());
            }
            start+=n;
            if(playing && !countIn)cursor+=n*step;
            if(rec && playing && (rec->complete() || rec->problem())){
                if(rec->complete())cursor=double(rec->punchEnd());
                playing=false;running=false;
                g.reset(true);
            }
            if(countIn && !rec->counting())g.reset(false);
        }
        if(loop && (!rec || !rec->counting()) && cursor>=right-1.e-7) {
            cursor=left+std::fmod(std::max(0.,cursor-right),right-left);
            g.reset(false);
        }
        position=Frame(std::llround(cursor));
        scopeEnd=write;
        for(size_t i=0;i<peaks.size();++i) {
            peaks[i].rms=std::sqrt(peaks[i].rms); meters[i].assign(peaks[i]);
        }
        masterPeaks.rms=std::sqrt(masterPeaks.rms);
        master.assign(masterPeaks);reduction=maxReduction;
    }
};

Engine::Engine():impl(std::make_unique<Impl>()){}
Engine::~Engine()=default;
juce::AudioDeviceManager& Engine::devices(){
    if(!impl->manager)impl->manager=std::make_unique<juce::AudioDeviceManager>();
    return *impl->manager;
}
juce::String Engine::power(bool on,const juce::XmlElement* settings){
    auto& m=devices();auto& d=*impl;
    if(!on) {
        play(false);
        if(auto state=m.createStateXml())d.lastDevice=std::move(state);
        if(d.registered){m.removeAudioCallback(&d); d.registered=false;}
        m.closeAudioDevice();d.enabled=false;
        return {};
    }
    if(d.enabled)return {};
    auto error=m.initialise(2,2,settings?settings:d.lastDevice.get(),true);
    if(error.isNotEmpty())error=m.initialiseWithDefaultDevices(0,2);
    if(!d.registered){m.addAudioCallback(&d);d.registered=true;}
    if(error.isNotEmpty())return error;
    if(!m.getCurrentAudioDevice())return "No audio device. Choose an output in settings.";
    return {};
}
bool Engine::publish(const Project& p) {
    std::lock_guard lock(impl->control);
    return impl->install(p,true);
}
void Engine::prepare(double sampleRate,int blockSize){impl->prepare(sampleRate,blockSize);}
void Engine::seek(Frame at){impl->jump=std::max(Frame(0),at);}
void Engine::play(bool on){
    if(!on)impl->stopRequested=true;
    impl->running=on;
}
void Engine::process(const float* const* in,int inputs,float* const* out,int outputs,int n) {
    impl->render(in,inputs,out,outputs,n);
}
void Engine::midi(int trackId,const juce::MidiMessage& message) {impl->inbox.push(trackId,message);}
juce::String Engine::record(juce::File file,int trackId,Frame punchIn,Frame punchOut,int countInBars) {
    auto& d=*impl;
    std::lock_guard lock(d.control);
    if(d.writer)return "A recording is already active.";
    if(std::none_of(d.project.tracks.begin(),d.project.tracks.end(),[&](auto& t){return t.id==trackId;}))
        return "Select a recording track.";
    if(countInBars<0 || countInBars>16)return "Count-in must be 0 to 16 bars.";
    const Frame begin=punchIn>=0?punchIn:std::max(d.jump.load(),d.position.load());
    if(punchOut>=0 && punchOut<=begin)return "Punch-out must follow punch-in.";
    auto rec=std::make_unique<Recorder>(file,trackId,d.hz.load(),d.latency.load(),d.project,punchIn,punchOut,countInBars);
    auto error=rec->open();
    if(error.isNotEmpty())return error;
    d.writer=std::move(rec);d.recording=d.writer.get();play(true);
    return {};
}
Take Engine::finish(){std::lock_guard lock(impl->control);return impl->stopRecording();}
Status Engine::status() const {
    Status s;auto& d=*impl;
    s.position=d.position.load();
    auto requested=d.jump.load(); if(requested>=0)s.position=requested;
    s.playing=d.running;s.recording=d.recording.load()!=nullptr;s.power=d.enabled;
    s.hz=d.hz;s.block=d.block;s.xruns=d.drops;
    if(d.manager)if(auto* device=d.manager->getCurrentAudioDevice()){
        s.device=device->getName();
        auto setup=d.manager->getAudioDeviceSetup();
        s.input=setup.inputDeviceName;s.output=setup.outputDeviceName;
        s.cpu=float(d.manager->getCpuUsage());
        s.xruns+=std::max(0,d.manager->getXRunCount());
    }
    s.master=d.master.read();s.reduction=d.reduction;
    for(size_t i=0;i<s.tracks.size();++i)s.tracks[i]=d.meters[i].read();
    auto end=d.scopeEnd.load();
    for(size_t i=0;i<s.scope.size();++i)s.scope[i]=d.scope[(end+i)%s.scope.size()].load(std::memory_order_relaxed);
    if(d.deviceError)s.message="Audio device error";
    if(d.pluginError)s.message="Processor error. Check the plug-in chain.";
    if(d.writer && d.writer->problem())s.message="Recording interrupted. Stop and inspect the WAV.";
    return s;
}
}
