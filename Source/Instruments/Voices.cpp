// SPDX-License-Identifier: AGPL-3.0-only
#include "Voices.h"
#include <numbers>

namespace sounce {
namespace {
constexpr auto tau = 2.0 * std::numbers::pi;
constexpr int cycle = 2048;
struct Tables {
    // Eight band-limited mip levels. No table allocation or lazy generation in render.
    float wave[6][8][cycle + 1]{};
    Tables() {
        for (int i=0; i<cycle; ++i) {
            const double phase = tau*i/cycle;
            double sum[6]{};
            for (int h=1, m=0; h<=128; ++h) {
                const double s = std::sin(h*phase);
                sum[0] += h == 1 ? s : 0;
                sum[1] += -.55*s/h;
                sum[2] += h%2 ? 1.04*s/h : 0;
                sum[3] += h%2 ? (h%4==1 ? .81 : -.81)*s/(h*h) : 0;
                sum[4] += h<=13 ? (h%2 ? .57 : .24)*s/h : 0;
                if (h==1 || h==3 || h==7 || h==12) sum[5] += (h==1 ? .53 : .15)*s;
                if (h == (1<<m)) {
                    for(int w=0;w<6;++w) wave[w][m][i] = (float)sum[w];
                    ++m;
                }
            }
        }
        for(auto& w:wave) for(auto& table:w) table[cycle]=table[0];
    }
};
const Tables& bank() { static const Tables tables; return tables; }
inline float lookup(const float* table, double phase) noexcept {
    const auto pos = phase*cycle;
    const int i = (int)pos;
    return table[i] + (table[i+1]-table[i])*(float)(pos-i);
}
inline void advance(double& phase, double inc) noexcept {
    phase += inc;
    phase -= std::floor(phase);
}
int padFor(int key) noexcept {
    switch(key) {
        case 35: case 36:return 0;
        case 37: case 38: case 40:return 1;
        case 39:return 2;
        case 42: case 44: case 46:return 3;
        default:return 4;
    }
}
struct Voice {
    uint64_t serial{};
    int key{}, channel{};
    bool held=true, releasing=false;
    float level{}, velocity{}, releaseStep{};
    double samplePos{}, age{};
    std::array<double, 4> phase{};
    float oldNoise{};
    void release(double hz, float seconds) {
        releasing=true;
        releaseStep = level / (float)std::max(1.0, hz * seconds);
    }
    float env(const Patch& p, double hz) noexcept {
        if (releasing) {
            level -= releaseStep;
            if (level<=0) { serial=0; level=0; }
        } else if (age < p.attack) level=(float)(age / std::max(.00001f,p.attack));
        else {
            auto mix = (float)std::clamp((age-p.attack)/std::max(.00001f,p.decay),0.0,1.0);
            level=1+(p.sustain-1)*mix;
        }
        age += 1.0/hz;
        return level;
    }
};
struct LowPass {
    float one{},two{};
    float tick(float x,float a,float g) noexcept {
        const auto band = a*(one + g*(x-two));
        const auto low = two + g*band;
        one=2*band-one;
        two=2*low-two;
        return low;
    }
};
}
struct Voices::Impl {
    std::array<Voice,24> voices{};
    const Tables& tables=bank();
    double hz=rate, lfoPhase=0;
    uint64_t serial{};
    uint32_t seed=1234589;
    float bend{},wheel{},volume=1,expression=1,pan=0,brightness=1;
    bool pedal=false;
    LowPass filters[2];
    void reset() noexcept {
        voices={};
        serial=0; seed=1234589; lfoPhase=0;
        bend=wheel=pan=0;
        volume=expression=brightness=1; pedal=false;
        for (auto& filter:filters) filter={};
    }
    void dispatch(const Track& t,const juce::MidiMessage& m) noexcept {
        const auto& p=t.patch;
        if(m.isNoteOn()) {
            Voice* v=&voices[0];
            for (auto& candidate:voices) {
                if (!candidate.serial) {v=&candidate;break;}
                if (candidate.releasing != v->releasing ? candidate.releasing
                                                        : candidate.serial < v->serial) v=&candidate;
            }
            *v={}; v->serial=++serial;v->key=m.getNoteNumber();v->channel=m.getChannel();
            v->velocity=m.getFloatVelocity();
            v->phase={0,.25,.75,.5};
        } else if (m.isNoteOff()) {
            Voice* oldest=nullptr;
            for (auto& v:voices)
                if (v.serial && v.held && v.key==m.getNoteNumber() && v.channel==m.getChannel()
                    && (!oldest || v.serial<oldest->serial)) oldest=&v;
            if (oldest) {
                oldest->held=false;
                if (!pedal && t.kind!=Kind::Drums && !(t.kind==Kind::Sampler && p.oneShot && !p.loop))
                    oldest->release(hz,p.release);
            }
        } else if (m.isPitchWheel()) bend=(m.getPitchWheelValue()-8192)/4096.f;
        else if (m.isController()) {
            const float value=m.getControllerValue()/127.f;
            switch(m.getControllerNumber()) {
                case 1:wheel=value;break;
                case 7:volume=value;break;
                case 10:pan=(m.getControllerValue()-64)/64.f;break;
                case 11:expression=value;break;
                case 64:
                    pedal=value>=.5f;
                    if(!pedal && t.kind!=Kind::Drums && !(t.kind==Kind::Sampler && p.oneShot && !p.loop))
                        for(auto& v:voices) if (v.serial && !v.held && !v.releasing) v.release(hz,p.release);
                    break;
                case 74:brightness=.04f+value*1.96f;break;
                case 120:reset();break;
                case 123:pedal=false;for (auto& v:voices) if(v.serial) {v.held=false;v.release(hz,.01f);}break;
                default:break;
            }
        }
    }
    float drum(Voice& v,int pad,double tune) noexcept {
        const double t=v.age;
        v.age+=1/hz;
        seed=1664525u*seed+1013904223u;
        const auto noise=(float)(seed>>8)*(2.f/16777216.f)-1.f;
        const float hiss=(noise-v.oldNoise)*.6f;
        v.oldNoise=noise;
        auto sine=[&](double freq,int osc=0){
            advance(v.phase[(size_t)osc],freq*tune/hz);
            return lookup(tables.wave[0][0],v.phase[(size_t)osc]);
        };
        double x=0;
        switch(pad) {
            case 0:x=.88*sine(49+132*std::exp(-t*40))*std::exp(-t*8)+.12*noise*std::exp(-t*320);break;
            case 1:x=.56*sine(182+79*std::exp(-t*55))*std::exp(-t*24)+.6*hiss*std::exp(-t*16);break;
            case 2:{
                const double e=t<.036?std::fmod(t,.012):t-.036;
                x=(.57*hiss+.22*noise)*std::exp(-e*(t<.036?260:17));break;
            }
            case 3:x=(.39*hiss+.11*sine(7393)*sine(4991,1))*std::exp(-t*(v.key==46?13:63));break;
            default:x=.49*sine(397*std::exp2((v.key-45)/12.0)+95*std::exp(-t*120))*std::exp(-t*24)
                           +.16*sine(827,1)*std::exp(-t*56);break;
        }
        if (t>1.2) v.serial=0;
        return (float)x;
    }
    void sample(Voice& v,const Track& t,const Sample& s,double shift,float* l,float* r,int count) noexcept {
        const int size=s.audio.getNumSamples(), channels=s.audio.getNumChannels();
        if(size<1 || channels<1 || s.hz<=0) { v.serial=0;return; }
        const auto& p=t.patch;
        const bool drumPad=t.kind==Kind::Drums;
        int start=drumPad?0:std::clamp((int)(p.begin*size),0,size-1);
        int end=drumPad?size:std::clamp((int)(p.end*size),start+1,size);
        const int len=end-start;
        const double inc=s.hz/hz*shift*std::exp2((drumPad?0:v.key-p.root)/12.0);
        const auto* left=s.audio.getReadPointer(0);
        const auto* right=s.audio.getReadPointer(std::min(1,channels-1));
        const auto index=[&](int i){ return p.reverse && !drumPad ? end-i-1 : start+i; };
        for(int i=0;i<count && v.serial;++i) {
            if(v.samplePos>=len) {
                if(!drumPad && p.loop) v.samplePos=std::fmod(v.samplePos,len);
                else {v.serial=0; break;}
            }
            const int a=(int)v.samplePos;
            const int p1=index(a),p2=index(a+1<len?a+1:(!drumPad&&p.loop?0:a));
            const float frac=(float)(v.samplePos-a);
            const float gain=.7f*v.velocity*(drumPad?1:v.env(p,hz));
            l[i]+=gain*(left[p1]+frac*(left[p2]-left[p1]));
            r[i]+=gain*(right[p1]+frac*(right[p2]-right[p1]));
            v.samplePos+=inc;
        }
    }
    void render(const Track& track,float* outL,float* outR,int count) noexcept {
        // Split into short modulation quanta. Scratch memory does not depend on block size.
        const auto& p=track.patch;
        while(count>0) {
            const int n=std::min(32,count);
            float l[32]{},r[32]{};
            const double modulation=(p.lfo*.38+wheel*.58)*lookup(tables.wave[0][0],lfoPhase);
            advance(lfoPhase,n*5.2/hz);
            const auto shift=std::exp2(std::clamp((p.pitch+bend+modulation)/12.0,-5.0,5.0));
            for(auto& v:voices) {
                if(!v.serial) continue;
                if(track.kind==Kind::Drums) {
                    const int pad=padFor(v.key);
                    if(const auto* hit=p.pads[(size_t)pad].get()) sample(v,track,*hit,shift,l,r,n);
                    else for(int i=0;i<n && v.serial;++i) {
                        float x=.72f*v.velocity*drum(v,pad,shift);
                        l[i]+=x;r[i]+=x;
                    }
                } else if(track.kind==Kind::Sampler) {
                    if(p.sample) sample(v,track,*p.sample,shift,l,r,n); else v.serial=0;
                } else {
                    const double f=440.0*std::exp2((v.key-69)/12.0)*shift/hz;
                    const int unison=std::clamp(p.unison,1,4);
                    int mip=0;
                    while(mip<7 && f*(2<<mip)<.475) ++mip;
                    const auto* table=tables.wave[std::clamp(p.wave,0,5)][mip];
                    const float gain=.34f*v.velocity/std::sqrt((float)unison);
                    for(int i=0;i<n && v.serial;++i) {
                        const float a=gain*v.env(p,hz);
                        for(int j=0;j<unison;++j) {
                            float detune=(float)j-.5f*(unison-1);
                            auto& phase=v.phase[(size_t)j];
                            const auto x=f<.495 ? lookup(table,phase)*a : 0;
                            l[i]+=x*(1-.25f*detune);r[i]+=x*(1+.25f*detune);
                            advance(phase,f*(1+.006*detune));
                        }
                    }
                }
            }
            const float g=(float)std::tan(std::numbers::pi*std::clamp<double>(p.cutoff*brightness,10,hz*.45)/hz);
            const float k=2-1.92f*std::clamp(p.resonance,0.f,1.f);
            const float a=1/(1+g*(g+k));
            for(int i=0;i<n;++i) {
                if(track.kind==Kind::Synth) {
                    l[i]=filters[0].tick(l[i],a,g);r[i]=filters[1].tick(r[i],a,g);
                }
                outL[i]+=l[i]*volume*expression*std::min(1.f,1-pan);
                outR[i]+=r[i]*volume*expression*std::min(1.f,1+pan);
            }
            outL+=n;outR+=n;count-=n;
        }
    }
};
Voices::Voices():impl(std::make_unique<Impl>()){}
Voices::~Voices()=default;
void Voices::prepare(double hz){impl->hz=hz>=8000?hz:rate;reset();}
void Voices::reset() noexcept{impl->reset();}
void Voices::render(const Track& track,juce::AudioBuffer<float>& audio,int n,const juce::MidiBuffer& midi) noexcept {
    if((track.kind!=Kind::Synth && track.kind!=Kind::Sampler && track.kind!=Kind::Drums) || audio.getNumChannels()<2) return;
    n=std::min(n,audio.getNumSamples());
    int offset=0;
    auto span=[&](int end) {
        if(end>offset) impl->render(track,audio.getWritePointer(0,offset),audio.getWritePointer(1,offset),end-offset);
        offset=end;
    };
    for (const auto event:midi) {
        if(event.samplePosition>=n) break;
        if(event.numBytes!=3 || event.samplePosition<offset) continue;
        span(event.samplePosition);
        impl->dispatch(track,event.getMessage());
    }
    span(n);
}
}
