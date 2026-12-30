#include "Processor.h"
#include <complex>
#include <numbers>
namespace sounce {
using namespace fx;
namespace {
constexpr float tau = 2 * std::numbers::pi_v<float>;
float db(float x) noexcept { return std::pow(10.f, x * .05f); }
float bounded(float x, float lo, float hi) noexcept { return std::clamp(x,lo,hi); }

std::vector<FxInfo> buildCatalogue() {
    const Param mix{"Mix","","Blend the processed sound with the dry input.",0,1,1};
    const Param output{"Output","dB","Match the level before comparing bypass.",-24,12,0};
    const Param release{"Release","ms","Higher values keep gain changes smoother.",5,1800,120};
    const Param threshold{"Threshold","dB","Lower this to engage compression sooner.",-60,0,-18};
    const Param ratio{"Ratio",":1","Higher ratios suppress peaks more strongly.",1,20,4};
    const Param freq{"Frequency","Hz","Set the transition or centre frequency.",20,20000,1100};
    const Param q{"Q","","Higher values narrow the response.",.1f,12,.7071f};
    const Param speed{"Speed","Hz","Modulation cycles per second.",.05f,16,.5f};
    const Param depth{"Depth","","Increase modulation strength.",0,1,.45f};
    const Param feedback{"Feedback","","Raise this for longer repeats.",0,.94f,.32f};
    const Param time{"Time","ms","Time before the first repeat.",1,1500,290};
    const Param spaceMix{"Mix","","Keep low to leave room for the source.",0,1,.25f};
    std::vector<FxInfo> v;
    for (auto name: {"Clean Boost","Saturation","Soft Clipping","Hard Clipping","Mid Drive",
                     "Rough Crunch","Classic Distortion","Round Fuzz","High Gain","Tape"})
        v.push_back({name,"Character",{{"Drive","dB","Push the input into the gain stage.",0,36,6},
                                      {"Colour","","Tilt the sound toward lows or highs.",-1,1,0},output,mix}});
    for (auto name: {"Low Pass","High Pass","Band Pass","Notch","EQ","Low Shelf","High Shelf"}) {
        Param f=freq;
        if (v.size()==highPass) f.initial=100;
        Param p=v.size()>=eq ? Param{"Gain","dB","Cut or boost this band.",-24,24,3}
                             : Param{"Drive","dB","Apply soft drive before the filter.",0,24,0};
        v.push_back({name,"EQ",{f,q,p,mix}});
    }
    for (auto name: {"Compressor","Multiband Compressor"})
        v.push_back({name,"Dynamics",{threshold,ratio,{"Attack","ms","Allow transients through with slower attack.",.05f,150,6},release}});
    v.push_back({"Limiter","Dynamics",{{"Ceiling","dB","Set the maximum sample peak.",-24,0,-1},release,{"Input","dB","Push peaks toward the ceiling.",0,30,3}}});
    const Param floor{"Threshold","dB","Quiet signals below this level are attenuated.",-80,0,-38};
    v.push_back({"Noise Gate","Dynamics",{floor,{"Range","dB","Set attenuation below threshold.",0,96,60},release,mix}});
    v.push_back({"Expander","Dynamics",{floor,ratio,release,mix}});
    v.push_back({"Transient Shaper","Dynamics",{{"Attack","","Accentuate or soften the leading edge.",-1,1,.4f},
                                               {"Body","","Adjust sustained sound.",-1,1,0},release,mix}});
    v.push_back({"Auto Gain","Dynamics",{{"Target","dB","Set the approximate peak envelope target.",-36,-3,-12},
                                        {"Max gain","dB","Limit amplification of quiet passages.",0,24,9},release,mix}});
    for (auto name: {"Delay","Ping Pong","Sync Delay","Multi Tap"}) {
        auto t=time;
        if (v.size()==sync) t={"Time","beats","Quarter notes per repeat, synced to project tempo.",.0625f,1,.5f};
        v.push_back({name,"Time",{t,feedback,{"Damping","","Darken the repeats.",0,.98f,.3f},spaceMix}});
    }
    v.push_back({"Reverb","Time",{{"Size","","Spread reflections in time.",0,1,.48f},
                                  {"Decay","","Raise to lengthen the tail.",.1f,.97f,.72f},
                                  {"Damping","","Soften high frequencies.",0,.95f,.35f},spaceMix}});
    for (auto name: {"Chorus","Flanger","Phaser"}) v.push_back({name,"Time",{speed,depth,feedback,spaceMix}});
    for (auto name: {"Tremolo","Vibrato"}) v.push_back({name,"Time",{speed,depth,{"Stereo","","Offset right modulation.",0,1,.3f},mix}});
    v.push_back({"Bitcrusher","Utility",{{"Bits","bits","Reduce sample precision.",2,20,7},{"Hold","samples","Repeat each quantized sample.",1,64,2},output,mix}});
    v.push_back({"Stereo Imager","Utility",{{"Width","","Zero folds down to mono.",0,2,1.25f},output}});
    v.push_back({"Gain","Utility",{{"Gain","dB","Adjust level before the next insert.",-60,24,0}}});
    v.push_back({"Channel Mixer","Utility",{{"L to L","","Left contribution to left.",-1,1,1},{"R to L","","Right contribution to left.",-1,1,0},
                                          {"L to R","","Left contribution to right.",-1,1,0},{"R to R","","Right contribution to right.",-1,1,1}}});
    v.push_back({"Polarity Inversion","Utility",{{"L invert","","Set above halfway to invert left.",0,1,1},{"R invert","","Set above halfway to invert right.",0,1,1}}});
    v.push_back({"Pitch Shift","Utility",{{"Shift","st","Shift pitch without changing transport speed.",-12,12,5},
                                         {"Window","ms","Longer windows favour low notes.",20,110,55},output,mix}});
    Param keyThreshold=threshold;
    keyThreshold.guide="Route sends here as detector only. No sends uses the track.";
    v.push_back({"Sidechain Compressor","Dynamics",{keyThreshold,ratio,{"Attack","ms","Short attacks duck the sound quickly.",.05f,150,6},release}});
    return v;
}

struct Coeff {
    double b0,b1,b2,a1,a2;
};
Coeff design(Id id, const std::array<float,4>& p,double hz) noexcept {
    const double w=tau*std::min<double>(p[0]/hz,.48), c=std::cos(w), s=std::sin(w);
    const double a=s/(2*p[1]), A=std::pow(10.,p[2]/40.), k=2*std::sqrt(A)*a;
    auto norm=[](double x,double y,double z,double d,double e,double f) {return Coeff{x/d,y/d,z/d,e/d,f/d};};
    switch(id) {
    case lowPass: return norm((1-c)*.5,1-c,(1-c)*.5,1+a,-2*c,1-a);
    case highPass:return norm((1+c)*.5,-1-c,(1+c)*.5,1+a,-2*c,1-a);
    case bandPass:return norm(a,0,-a,1+a,-2*c,1-a);
    case notch:return norm(1,-2*c,1,1+a,-2*c,1-a);
    case eq:return norm(1+a*A,-2*c,1-a*A,1+a/A,-2*c,1-a/A);
    case lowShelf:return norm(A*((A+1)-(A-1)*c+k),2*A*((A-1)-(A+1)*c),A*((A+1)-(A-1)*c-k),
                              (A+1)+(A-1)*c+k,-2*((A-1)+(A+1)*c),(A+1)+(A-1)*c-k);
    default:return norm(A*((A+1)+(A-1)*c+k),-2*A*((A-1)+(A+1)*c),A*((A+1)+(A-1)*c-k),
                        (A+1)-(A-1)*c+k,2*((A-1)-(A+1)*c),(A+1)-(A-1)*c-k);
    }
}
}

const std::vector<FxInfo>& catalogue(){static const auto v=buildCatalogue();return v;}
Id fx::lookup(const juce::String& type) {
    for(int i=0; i<count; ++i) if(catalogue()[i].type==type) return static_cast<Id>(i);
    return count;
}
Effect makeEffect(juce::String type) {
    Effect e{type};
    auto id=lookup(type);
    if(id==count) {e.bypass=true;return e;}
    size_t i=0;
    for(auto& p:catalogue()[id].params) e.p[i++]=p.initial;
    return e;
}

double filterMagnitude(const Effect& effect,double hz,double sampleRate) {
    const auto id=lookup(effect.type);
    if(id<lowPass || id>highShelf || sampleRate<=0) return -1;
    if(effect.bypass) return 1;
    auto b=design(id,effect.p,sampleRate);
    auto z=std::polar(1.,-tau*hz/sampleRate);
    auto h=(b.b0+b.b1*z+b.b2*z*z)/(1.+b.a1*z+b.a2*z*z);
    return std::abs(1.+double(effect.p[3])*(h-1.));
}

Processor::Processor(Id id_,double hz) : id(id_),sr(float(hz)) {
    float seconds=0;
    if(id>=delay && id<=multiTap) seconds=(id==sync? 3.f : 1.5f);
    if(id==reverb || id==pitch) seconds=.12f;
    if(id==chorus || id==flanger || id==vibrato) seconds=.04f;
    if(seconds>0) for(auto& l:line) l.resize(size_t(seconds*sr)+4);
}
void Processor::reset() noexcept {
    index=valid=hold=0;
    phase=level=reduction=0;
    for(auto& v:envelope)v=0;
    for(auto& s:states)s={};
}
float Processor::read(int ch,float age) const noexcept {
    const auto n=int(line[ch].size());
    age=bounded(age,1,float(n-2));
    int i=int(age);
    if(i>valid) return 0;
    const float frac=age-i;
    int at=index-i; if(at<0) at+=n;
    float a=line[ch][at], b=i>=valid ? 0 : line[ch][at==0?n-1:at-1];
    return a+(b-a)*frac;
}

float Processor::run(juce::AudioBuffer<float>& buf,std::array<float,4> p,double bpm,
                     const juce::AudioBuffer<float>* key) noexcept {
    const auto& info=catalogue()[id];
    for(size_t j=0;j<info.params.size();++j) {
        const auto& arg=info.params[j];
        p[j]=std::isfinite(p[j]) ? bounded(p[j],arg.low,arg.high) : arg.initial;
    }
    const bool compression=id==compressor || id==multiband || id==keyCompressor;
    const bool dynamics=(id>=compressor && id<=leveller) || id==keyCompressor;
    const float mix=(info.params.size()==4 && id!=matrix && !compression)?p[3]:1;
    const bool keyed=id==keyCompressor && key!=nullptr;
    const auto* keyL=keyed?key->getReadPointer(0):nullptr;
    const auto* keyR=keyed?key->getReadPointer(1):nullptr;
    if(mix==0)return 0;
    float* x[2]={buf.getWritePointer(0),buf.getWritePointer(1)};
    auto speed=[this](float ms){return 1.f-std::exp(-1000/(ms*sr));};
    auto pole=[this](float hz){return 1.f-std::exp(-tau*hz/sr);};
    const auto b=id>=lowPass&&id<=highShelf ? design(id,p,sr) : Coeff{};
    const float pre=(id<lowPass || dynamics || id==gain)?db(p[0]):1,post=(id<eq||id==limiter||id==crusher||id==pitch)?db(p[2]):1,low=pole(190),high=pole(3400);
    const float rel=speed(id==limiter?p[1]:(compression?p[3]:std::max(1.f,p[2])));
    const float att=speed(compression?p[2]:1);
    const float length=float(sr*(id==sync ? 60.*p[0]/std::max(20.,bpm) : p[0]/1000.));
    const float window=p[1]*.001f*sr;
    const float step=id==pitch ? (1-std::exp2(p[0]/12))/window : p[0]/sr;
    const float factor=(id==crusher?std::exp2(std::round(p[0])-1):1);
    const float scale=(id==imager? db(p[1]):1);
    const float floor=(id==gate?db(-p[1]):0),maxBoost=(id==leveller?db(p[1]):1);
    reduction=0;
    for(int i=0;i<buf.getNumSamples();++i) {
        const float in[2]={x[0][i],x[1][i]};
        float out[2]={};
        if(dynamics) {
            float bands[3][2]{};
            int bandsUsed=id==multiband ? 3:1;
            for(int ch=0;ch<2;++ch) {
                auto& s=states[ch];
                if(id==multiband) {
                    s.low+=low*(in[ch]-s.low); s.high+=high*(in[ch]-s.high);
                    bands[0][ch]=s.low; bands[1][ch]=s.high-s.low; bands[2][ch]=in[ch]-s.high;
                } else bands[0][ch]=in[ch]*(id==limiter?post:1);
            }
            for(int k=0;k<bandsUsed;++k){
                const float peak=keyed ? std::max(std::abs(keyL[i]),std::abs(keyR[i]))
                                       : std::max(std::abs(bands[k][0]),std::abs(bands[k][1]));
                float& env=envelope[k];
                env+=(peak-env)*(peak>env ? (id==limiter?1:att) : rel);
                float g=1;
                if(id==limiter) g=std::min(1.f,pre/std::max(1e-9f,env));
                else if(compression) {
                    if(env>pre)g=std::pow(pre/env,1.f-1.f/p[1]);
                } else if(id==gate) {
                    float target=env>pre ? 1:floor;
                    level+=(target-level)*(target>level?att:rel);
                    g=level;
                } else if(id==expander) {
                    if(env<pre)g=std::pow(env/pre,p[1]-1);
                } else if(id==transient) {
                    level+=rel*(env-level);
                    float edge=std::max(0.f,env-level)/(env+.0001f);
                    g=1+p[0]*edge+p[1]*(1-edge);
                } else {
                    float target=env<.0001f ? 1.f : std::min(maxBoost,pre/env);
                    level+=rel*(target-1-level);
                    g=1+level;
                }
                reduction=std::max(reduction,1-g);
                for(int ch=0;ch<2;++ch)out[ch]+=bands[k][ch]*g;
            }
        } else for(int ch=0;ch<2;++ch) {
            auto& s=states[ch];float v=in[ch];
            if(id<lowPass){
                s.bass+=low*(v-s.bass); s.air+=high*(v-s.air);
                float u=pre*(v+p[1]*(v-s.air-s.bass));
                switch(id){
                case boost: v=u; break;
                case saturation:v=std::tanh(u);break;
                case soft:v=u/(1+std::abs(u));break;
                case hard:v=bounded(u,-1,1);break;
                case mid:v=std::tanh(u+2*pre*(s.air-s.bass));break;
                case crunch:v=bounded(u*(u<0?.72f:1.6f),-.74f,.9f);break;
                case classic:v=.64f*std::atan(2.8f*u);break;
                case fuzz:v=std::copysign(1.f-std::exp(-std::abs(u)*3),u);break;
                case highGain:v=std::tanh(4*std::tanh(u)-.15f*s.last);s.last=v;break;
                case tape:s.last+=high*(std::tanh(u+.14f*s.last)-s.last);v=s.last;break;
                default:break;
                }
                v*=post;
            } else if(id<=highShelf) {
                if(id<eq && p[2]>.001f)v=std::tanh(v*post);
                float y=float(b.b0*v+s.z1);
                s.z1=float(b.b1*v-b.a1*y+s.z2); s.z2=float(b.b2*v-b.a2*y);v=y;
            } else if(id>=delay && id<=reverb) {
                float wet;
                if(id==reverb) {
                    float len=(.34f+.65f*p[0])*sr;
                    wet=.25f*(read(ch,len*.037f)+read(ch,len*.051f)+read(1-ch,len*.071f)+read(ch,len*.097f));
                } else if(id==multiTap) {
                    wet=.5f*read(ch,length)+.3f*read(ch,length*.5f)+.2f*read(ch,length*.75f);
                } else wet=read(ch,length);
                s.last+=(1-p[2])*(wet-s.last);
                float feedback=s.last;
                if(id==pingPong) feedback=read(1-ch,length);
                line[ch][index]=bounded(v+feedback*p[1],-8,8); v=s.last;
            } else if(id>=chorus && id<=vibrato) {
                float osc=.5f+.5f*std::sin(tau*(phase+(id>=tremolo?p[2]*.5f:.25f)*ch));
                if(id==tremolo) v*=1-p[1]*osc;
                else if(id==phaser) {
                    const float a=.94f-.83f*osc*p[1];
                    v+=s.last*p[2];
                    for(float& state:s.ap){float y=state-a*v;state=v+a*y;v=y;}
                    s.last=v;
                } else {
                    const float d=id==chorus ? .011f+.016f*osc*p[1] : .0006f+.006f*osc*p[1];
                    const float y=read(ch,d*sr);
                    line[ch][index]=bounded(v+(id==vibrato?0:y*p[2]),-8,8);v=y;
                }
            } else if(id==crusher) {
                if(hold==0)s.held=std::round(v*factor)/factor;
                v=s.held*post;
            } else if(id==imager) {
                float midSample=.5f*(in[0]+in[1]);
                v=(midSample+p[0]*(v-midSample))*scale;
            } else if(id==gain)v*=pre;
            else if(id==matrix)v=p[ch*2]*in[0]+p[ch*2+1]*in[1];
            else if(id==polarity)v*=p[ch]>.5f?-1:1;
            else if(id==pitch && std::abs(p[0])>.00001f) {
                const float w=.5f-.5f*std::cos(phase*tau), other=phase<.5f ? phase+.5f:phase-.5f;
                line[ch][index]=v;
                v=post*(w*read(ch,1+phase*window)+(1-w)*read(ch,1+other*window));
            }
            out[ch]=v;
        }
        for(int ch=0;ch<2;++ch) {
            const float v=in[ch]+mix*(out[ch]-in[ch]);
            x[ch][i]=std::isfinite(v)?v:0;
        }
        if(!line[0].empty()){
            int n=int(line[0].size());
            index=(index+1==n?0:index+1);valid=std::min(valid+1,n);
        }
        if((id>=chorus&&id<=vibrato)||id==pitch) { phase+=step;phase-=std::floor(phase); }
        if(id==crusher && ++hold>=int(p[1]))hold=0;
    }
    return reduction>0?-20*std::log10(std::max(.0001f,1-reduction)):0;
}
}
