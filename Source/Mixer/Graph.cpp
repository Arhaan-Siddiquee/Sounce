#include "Graph.h"
#include <numbers>

namespace sounce::mixer {
namespace {
int find(const Project& p,int id) {
    for(size_t i=0;i<p.tracks.size();i++) if(p.tracks[i].id==id) return int(i);
    return -1;
}
float control(const Lane* lane, double pos, float fallback) noexcept {
    if(!lane)return fallback;
    const auto& pts=lane->points;
    auto next=std::upper_bound(pts.begin(),pts.end(),pos,[](double p,const Point& v){return p<v.time;});
    if(next==pts.begin())return pts.front().value;
    if(next==pts.end())return pts.back().value;
    const auto& prev=*(next-1);
    return float(prev.value+(next->value-prev.value)*(pos-prev.time)/(next->time-prev.time));
}
bool sameEvents(const Track& a,const Track& b) {
    if(a.clips.size()!=b.clips.size())return false;
    for(size_t i=0;i<a.clips.size();++i) {
        auto& x=a.clips[i];auto& y=b.clips[i];
        if(x.start!=y.start || x.length!=y.length || x.offset!=y.offset || x.loopLength!=y.loopLength ||
           x.notes.size()!=y.notes.size() || x.cc.size()!=y.cc.size()) return false;
        for(size_t k=0;k<x.notes.size();++k) {
            const auto& m=x.notes[k];const auto& n=y.notes[k];
            if(m.key!=n.key||m.start!=n.start||m.length!=n.length||m.velocity!=n.velocity)return false;
        }
        for(size_t k=0;k<x.cc.size();++k) {
            const auto& m=x.cc[k];const auto& n=y.cc[k];
            if(m.time!=n.time||m.number!=n.number||m.value!=n.value)return false;
        }
    }
    return true;
}
void clipAudio(const Clip& c,Block& block,double pos,double step) noexcept {
    const auto n=block.getNumSamples();
    if(!c.sample || c.start>=pos+n*step || c.end()<=pos)return;
    const auto& src=c.sample->audio;
    if(src.getNumSamples()==0 || src.getNumChannels()==0)return;
    const float* l=src.getReadPointer(0);
    const float* r=src.getReadPointer(src.getNumChannels()>1?1:0);
    float* left=block.getWritePointer(0);float* right=block.getWritePointer(1);
    const double scale=c.sample->hz/rate;
    for(int i=0;i<n;++i) {
        const auto age=pos+i*step-c.start;
        if(age<0 || age>=c.length)continue;
        double source=age+c.offset;
        if(c.loopLength>0) source=std::fmod(source,double(c.loopLength));
        const double at=source*scale;
        if(!(at>=0 && at<src.getNumSamples()))continue;
        const int a=int(at),b=std::min(a+1,src.getNumSamples()-1);
        const float frac=float(at-a);
        float gain=c.gain;
        if(age<c.fadeIn) gain*=float(age/c.fadeIn);
        if(c.length-age<c.fadeOut) gain*=float((c.length-age)/c.fadeOut);
        left[i]+=(l[a]+frac*(l[b]-l[a]))*gain;
        right[i]+=(r[a]+frac*(r[b]-r[a]))*gain;
    }
}
}

bool Graph::compile(const Project& p,double sampleRate,int block,const Graph* previous) {
    if(p.tracks.size()>maxTracks || !std::isfinite(p.bpm)||p.bpm<1||p.bpm>1000 ||
        p.beats<1 || p.denominator<1 || !std::isfinite(p.master) || p.beat()<1)return false;
    project=p;hz=sampleRate;quantum=block;
    const int n=int(p.tracks.size());
    std::array<int,maxTracks> incoming{};
    bool solo=false;
    channels.resize(n);
    for(int i=0;i<n;++i) {
        auto& c=channels[i];auto& t=project.tracks[i];
        if(t.id<1 || find(project,t.id)!=i || t.fx.size()>maxFx || t.clips.size()>32768)return false;
        c.index=i;c.output=find(project,t.output); c.send=find(project,t.sendTo);
        if((t.output && c.output<0)||(t.sendTo && c.send<0))return false;
        for(int to:{c.output,c.send})if(to>=0)++incoming[to];
        solo|=t.solo;
        const int prev=previous?find(previous->project,t.id):-1;
        const auto* old=prev>=0?&previous->channels[prev]:nullptr;
        const auto* prior=prev>=0?&previous->project.tracks[prev]:nullptr;
        // Only immutable fields from the previous graph are read on this thread.
        // Shared processors and buffers are dereferenced by the rendering thread only.
        c.audio=old ? old->audio : std::make_shared<Block>(2,quantum);
        if(t.kind==Kind::Synth || t.kind==Kind::Drums || t.kind==Kind::Sampler) {
            if(prior && t.kind==prior->kind && t.patch.sample==prior->patch.sample &&
               t.patch.pads==prior->patch.pads && sameEvents(t,*prior)){
                c.voices=old->voices;c.chase=false;
            } else {
                c.voices=std::make_shared<Voices>();c.voices->prepare(hz);
            }
        }
        for(size_t j=0;j<t.fx.size();++j) {
            auto& e=t.fx[j];auto id=fx::lookup(e.type);
            auto& insert=c.inserts.emplace_back();
            if(id==fx::count) continue;
            if(id==fx::keyCompressor && !c.key && std::any_of(p.tracks.begin(),p.tracks.end(),[&](const Track& src){return src.sendTo==t.id;}))
                c.key=(old && old->key)?old->key:std::make_shared<Block>(2,quantum);
            if(old && old->inserts.size()>j && old->inserts[j].processor && old->inserts[j].processor->id==id)
                insert.processor=old->inserts[j].processor;
            else insert.processor=std::make_shared<fx::Processor>(id,hz);
        }
        for(auto& lane:t.lanes) {
            if(lane.points.empty())continue;
            for(auto& value:lane.points)if(!std::isfinite(value.value))return false;
            std::stable_sort(lane.points.begin(),lane.points.end(),[](auto& a,auto& b){return a.time<b.time;});
            auto key=lane.target;
            if(key=="gain")c.gain=&lane;
            if(key=="pan")c.pan=&lane;
            if(key=="send")c.amount=&lane;
            if(key=="cutoff")c.cutoff=&lane;
            for(int j=0;j<int(c.inserts.size());++j)for(int k=0;k<4;++k)
                if(key=="fx"+juce::String(j)+"."+juce::String(k))c.inserts[j].controls[k]=&lane;
        }
    }
    for(int i=0;i<n;++i)if(!incoming[i])order.push_back(i);
    for(size_t i=0;i<order.size();++i) {
        auto& c=channels[order[i]];
        for(int dest:{c.output,c.send}) if(dest>=0 && --incoming[dest]==0)order.push_back(dest);
    }
    if(int(order.size())!=n)return false;
    if(solo) {
        std::array<bool,maxTracks> upstream{},downstream{};
        for(int i=0;i<n;++i)upstream[i]=downstream[i]=project.tracks[i].solo;
        for(int i:order) {
            auto& c=channels[i];
            if(downstream[i])for(int to:{c.output,c.send}) if(to>=0)downstream[to]=true;
        }
        for(auto it=order.rbegin();it!=order.rend();++it) {
            auto& c=channels[*it];
            for(int to:{c.output,c.send}) if(to>=0 && upstream[to])upstream[*it]=true;
            c.audible=upstream[*it] || downstream[*it];
        }
    }
    return true;
}

Meter measure(const Block& buffer) noexcept {
    auto n=buffer.getNumSamples();
    float l=buffer.getRMSLevel(0,0,n),r=buffer.getRMSLevel(1,0,n);
    return {buffer.getMagnitude(0,0,n),buffer.getMagnitude(1,0,n),std::sqrt((l*l+r*r)*.5f)};
}

void Graph::reset(bool clearFx) noexcept {
    for(auto& c:channels) {
        c.chase=true;
        if(c.voices)c.voices->reset();
        if(clearFx) for(auto& insert:c.inserts) if(insert.processor)insert.processor->reset();
    }
}

void Graph::render(Block& master,const float* inL,const float* inR,double pos,bool playing,
                   juce::MidiBuffer& midi,const Event* events,int eventCount,bool panic,
                   Meter* meters,float& reduction) noexcept {
    const int n=master.getNumSamples();
    const double step=rate/hz;
    for(auto& c:channels) {
        c.audio->clear(0,n);
        if(c.key)c.key->clear(0,n);
    }
    master.clear();
    reduction=0;
    for(int i:order) {
        auto& c=channels[i];auto& t=project.tracks[i];
        Block block(c.audio->getArrayOfWritePointers(),2,n);
        if(playing)for(const auto& clip:t.clips)clipAudio(clip,block,pos,step);
        if(t.monitor && inL) {
            block.addFrom(0,0,inL,n);block.addFrom(1,0,inR?inR:inL,n);
        }
        if(c.voices || t.plugin){
            midi.clear();
            if(panic || c.chase)midi.addEvent(juce::MidiMessage::allSoundOff(1),0);
            if(playing)schedule(t,pos,step,n,midi,c.chase);
            for(int k=0;k<eventCount;++k)if(events[k].id==t.id)
                midi.addEvent(events[k].data.data(),events[k].bytes,0);
            if(c.cutoff)t.patch.cutoff=control(c.cutoff,pos,t.patch.cutoff);
            if(c.voices)c.voices->render(t,block,n,midi);
            if(t.plugin)t.plugin->process(block,midi);
        }
        c.chase=false;
        if(!c.audible || t.mute){meters[i]={}; continue;}
        for(size_t j=0;j<t.fx.size();++j) {
            const auto& insert=c.inserts[j];auto& e=t.fx[j];
            if(e.bypass || !insert.processor)continue;
            auto params=e.p;
            for(int k=0;k<4;++k)params[k]=control(insert.controls[k],pos,params[k]);
            reduction=std::max(reduction,insert.processor->run(block,params,project.bpm,c.key.get()));
        }
        auto* l=block.getWritePointer(0);auto* r=block.getWritePointer(1);
        auto* send=c.send<0?nullptr:channels[c.send].audio.get();
        if(send && channels[c.send].key)send=channels[c.send].key.get();
        auto* sl=send?send->getWritePointer(0):nullptr;auto* sr=send?send->getWritePointer(1):nullptr;
        const float width=t.mono?0:std::clamp(t.width,0.f,3.f);
        for(int k=0;k<n;++k) {
            const auto time=playing?pos+step*k:pos;
            float g=std::clamp(control(c.gain,time,t.gain),0.f,8.f);
            float pan=std::clamp(control(c.pan,time,t.pan),-1.f,1.f);
            float mid=.5f*(l[k]+r[k]),side=.5f*(l[k]-r[k])*width;
            float a=(mid+side)*(t.invert?-1:1),b=(mid-side)*(t.invert?-1:1);
            l[k]=a*g*std::min(1.f,1-pan);r[k]=b*g*std::min(1.f,1+pan);
            if(send) {
                const float amount=std::clamp(control(c.amount,time,t.send),0.f,1.f);
                sl[k]+=amount*(t.pre?a:l[k]);sr[k]+=amount*(t.pre?b:r[k]);
            }
        }
        meters[i]=measure(block);
        auto& dest=c.output<0 ? master : *channels[c.output].audio;
        dest.addFrom(0,0,l,n);dest.addFrom(1,0,r,n);
    }
    if(playing && project.click) {
        double beat=double(project.beat());
        for(int k=0;k<n;++k) {
            const double t=pos+step*k;
            const double within=std::fmod(t,beat)/rate;
            if(within>.035)continue;
            double pitch=int64_t(t/beat)%project.beats==0?1650:990;
            float tick=float(.22*std::sin(2*std::numbers::pi*pitch*within)*std::exp(-145*within));
            master.addSample(0,k,tick);master.addSample(1,k,tick);
        }
    }
    for(int ch=0;ch<2;++ch) {
        auto* data=master.getWritePointer(ch);
        for(int k=0;k<n;++k) data[k]=std::isfinite(data[k]) ? data[k]*project.master : 0;
    }
}
}
