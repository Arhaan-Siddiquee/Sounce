#include "Render.h"
#include "Engine.h"
#include <juce_dsp/juce_dsp.h>
namespace sounce {
using namespace juce;
String Analysis::summary()const{
    return String(Decibels::gainToDecibels(peak),1)+" dBFS peak   "+String(Decibels::gainToDecibels(rms),1)+" dB RMS   "+String(lufs,1)+" LUFS";
}
namespace {
// BS.1770 K-weighting followed by overlapping 400 ms windows and two gates.
struct Loudness {
    dsp::IIR::Filter<double> shelf[2],hp[2];
    int window, count=0;
    double sum=0,energy=0;
    std::vector<double> blocks;
    std::array<double,4> quarters{};
    explicit Loudness(int hz):window(hz/10){
        using Coef=dsp::IIR::Coefficients<double>;
        for(int i=0;i<2;++i){
            auto k=std::tan(MathConstants<double>::pi*1681.974450955533/hz);
            double q=.7071752369554196, vh=std::pow(10.,3.999843853973347/20.), vb=std::pow(vh,.4996667741545416);
            shelf[i].coefficients=new Coef(vh+vb*k/q+k*k,2*(k*k-vh),vh-vb*k/q+k*k,1+k/q+k*k,2*(k*k-1),1-k/q+k*k);
            k=std::tan(MathConstants<double>::pi*38.13547087602444/hz);q=.5003270373238773;
            double a0=1+k/q+k*k;
            hp[i].coefficients=new Coef(1.,-2.,1.,1.,2*(k*k-1)/a0,(1-k/q+k*k)/a0);
            shelf[i].reset();hp[i].reset();
        }
    }
    void feed(const AudioBuffer<float>& b,int n,int channels){
        for(int i=0;i<n;++i){
            int qi=(count/window)%4;
            if(count%window==0)quarters[(size_t)qi]=0;
            for(int c=0;c<channels;++c){
                double x=b.getSample(c,i); sum+=x*x;
                double v=hp[c].processSample(shelf[c].processSample(x));quarters[(size_t)qi]+=v*v;
            }
            if(++count>=4*window && count%window==0){
                auto e=(quarters[0]+quarters[1]+quarters[2]+quarters[3])/(4*window);
                if(e>std::pow(10.,(-70+.691)/10))blocks.push_back(e);
            }
        }
    }
    double integrated(){
        double gate=0,mean=0;
        for(int pass=0;pass<2;++pass){
            size_t n=0;mean=0;for(double e:blocks)if(e>gate){mean+=e;++n;}
            if(!n)return -100;mean/=n;gate=.1*mean;
        }
        return -.691+10*std::log10(mean);
    }
};
}
Analysis render(Project p,File file,RenderOptions opt,std::function<bool(float)> progress){
    const int quantum=512;
    p.click=p.loop=false;
    const Frame end=(opt.end?opt.end:p.end())+opt.tail;
    require(opt.hz>=22050&&opt.hz<=192000&&opt.channels>=1&&opt.channels<=2&&end>opt.start,"Invalid render range");
    Frame total=std::llround((end-opt.start)*opt.hz/rate);
    require(total>0&&total*opt.channels*(opt.bits/8)<4000000000LL,"Empty render or file exceeds 4 GB");
    TemporaryFile temp(file);
    WavAudioFormat wav;FlacAudioFormat flac; AudioFormat& format=opt.flac?(AudioFormat&)flac:(AudioFormat&)wav;
    auto options=AudioFormatWriterOptions{}.withSampleRate(opt.hz).withBitsPerSample(opt.bits).withNumChannels(opt.channels);
    std::unique_ptr<OutputStream> stream=temp.getFile().createOutputStream();
    auto writer=format.createWriterFor(stream,options); require(writer!=nullptr,"Cannot create output file");
    AudioBuffer<float> b(2,quantum);Random rng(9345);float factor=1;
    const int passes=opt.normalise?2:1;
    Analysis result; Loudness loud(opt.hz);
    for(int pass=0;pass<passes;++pass){
        Engine engine;engine.prepare(opt.hz,quantum);require(engine.publish(p),"Invalid routing");engine.seek(opt.start);engine.play(true);
        float peak=0;
        for(Frame pos=0;pos<total;pos+=quantum){
            int n=(int)std::min<Frame>(quantum,total-pos);
            if(progress&&!progress((pass+float(pos)/total)/passes))throw std::runtime_error("Render cancelled");
            b.clear();engine.process(nullptr,0,b.getArrayOfWritePointers(),2,n);
            if(opt.channels==1){b.addFrom(0,0,b,1,0,n);b.applyGain(0,0,n,.5f);}
            b.applyGain(0,n,factor);
            for(int c=0;c<opt.channels;++c)peak=std::max(peak,b.getMagnitude(c,0,n));
            if(pass==passes-1){
                for(int c=0;c<opt.channels;++c){
                    auto* d=b.getWritePointer(c);
                    for(int i=0;i<n;++i){
                        if(!std::isfinite(d[i]))throw std::runtime_error("Non-finite mix");
                        if(opt.dither)d[i]+=(rng.nextFloat()-rng.nextFloat())*std::ldexp(1.f,1-opt.bits);
                        d[i]=std::clamp(d[i],-1.f,1.f);
                    }
                }
                loud.feed(b,n,opt.channels);
                require(writer->writeFromAudioSampleBuffer(b,0,n),"Disk write failed");
            }
        }
        result.peak=peak;if(peak>1e-8f)factor=.89125094f/peak;
    }
    writer.reset();
    result.rms=(float)std::sqrt(loud.sum/(total*opt.channels));result.lufs=loud.integrated();
    {
        std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(temp.getFile().createInputStream().release(),true));
        require(reader&&reader->lengthInSamples==total&&reader->sampleRate==opt.hz&&(int)reader->numChannels==opt.channels&&reader->bitsPerSample==(unsigned)opt.bits,"Export metadata mismatch");
        require(reader->read(&b,0,(int)std::min<Frame>(quantum,total),0,true,true)&&reader->read(&b,0,1,total-1,true,true),"Export decode failed");
    }
    require(temp.overwriteTargetFileWithTemporary(),"Cannot replace output file");if(progress)progress(1);return result;
}
}
