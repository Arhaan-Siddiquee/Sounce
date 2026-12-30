#pragma once
#include "DesignSystem/Hardware.h"
#include <juce_dsp/juce_dsp.h>
namespace sounce::ui {
struct Oled : Component, juce::SettableTooltipClient {
    Host& h;
    int page=0;
    String name,value,guide;
    double hideAt=0;
    juce::dsp::FFT fft{10};
    std::array<float,2048> bins{};
    explicit Oled(Host& host):h(host){
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip("Click to cycle between scope, spectrum, clip and gain reduction.");
    }
    void mouseDown(const MouseEvent&) override{page=(page+1)%4;hideAt=0;repaint();}
    void guidance(String n,String v,String help){
        name=n;value=v;guide=help;hideAt=juce::Time::getMillisecondCounterHiRes()+2900;repaint();
    }
    void scope(Graphics& g,Rect r,const Status& st){
        g.setColour(oled.withAlpha(.16f));
        for(int i=1;i<8;i++)g.fillRect(r.getX()+i*r.getWidth()/8,r.getY(),1,r.getHeight());
        for(int i=1;i<4;i++)g.fillRect(r.getX(),r.getY()+i*r.getHeight()/4,r.getWidth(),1);
        g.setColour(oled);
        float centre=(float)r.getCentreY();
        if(page==0){
            juce::Path p;
            for(int i=0;i<1024;i++){
                float x=r.getX()+i*r.getWidth()/1024.f;
                float y=centre-juce::jlimit(-1.f,1.f,st.scope[i])*(r.getHeight()/2.f-1);
                if(i==0)p.startNewSubPath(x,y);else p.lineTo(x,y);
            }
            g.strokePath(p,juce::PathStrokeType(1.25f));
        }else if(page==1){
            for(int i=0;i<1024;i++)bins[i]=st.scope[i]*(.5f-.5f*std::cos(i*juce::MathConstants<float>::twoPi/1023.f));
            fft.performFrequencyOnlyForwardTransform(bins.data(),true);
            int bars=r.getWidth()/4;
            for(int i=0;i<bars;i++){
                int start=(int)std::pow(512.f,(float)i/bars),end=(int)std::pow(512.f,(float)(i+1)/bars);
                float v=*std::max_element(bins.begin()+start,bins.begin()+std::max(start+1,end))/256;
                int height=juce::roundToInt(juce::jlimit(0.f,1.f,1+juce::Decibels::gainToDecibels(v)/80)*r.getHeight());
                g.fillRect(r.getX()+i*4,r.getBottom()-height,3,std::max(1,height));
            }
        }else if(page==2){
            auto c=h.clip();
            if(!c||!c->sample||!c->sample->audio.getNumSamples()){
                text(g,r,"Select an audio clip",13,oled);return;
            }
            auto& src=*c->sample;
            const double step=(double)c->length/r.getWidth();
            for(int i=0;i<r.getWidth();i++){
                float peak=0;
                for(int j=0;j<24;++j){
                    auto frame=c->offset+(Frame)((i+j/24.)*step);
                    if(c->loopLength>0)frame%=c->loopLength;
                    auto index=(Frame)(frame*src.hz/rate);
                    if(index>=0 && index<src.audio.getNumSamples())peak=std::max(peak,std::abs(src.audio.getSample(0,(int)index)*c->gain));
                }
                auto height=std::min(1.f,peak)*r.getHeight()*.5f;
                g.drawVerticalLine(r.getX()+i,centre-height,centre+height+.5f);
            }
        }else{
            float gr=std::max(0.f,st.reduction);
            text(g,r.removeFromTop(r.getHeight()/2),String(gr,1)+" dB",19,oled,Justification::centred,true,true);
            auto bar=r.reduced(4,4);
            for(int i=0;i<36;i++){
                g.setColour(oled.withAlpha(gr>i?1.f:.12f));
                g.fillRect(bar.getRight()-(i+1)*bar.getWidth()/36,bar.getY(),std::max(1,bar.getWidth()/36-2),bar.getHeight());
            }
        }
    }
    void paint(Graphics& g) override{
        auto st=h.status();auto& project=h.project();
        auto r=getLocalBounds();recessed(g,r);r.reduce(11,8);
        auto left=r.removeFromLeft(juce::jlimit(131,188,r.getWidth()*36/100));
        auto top=left.removeFromTop(17),bottom=left.removeFromBottom(16);
        String state=st.recording?"REC":st.playing?"PLAY":"STOP";
        text(g,top,state+"    "+String(project.bpm,1)+" BPM",13,oled,Justification::centredLeft,true,true);
        auto beat=st.position/project.beat();
        auto bars=String((juce::int64)(1+beat/project.beats)).paddedLeft('0',3);
        auto beats=String((int)(1+beat%project.beats));
        auto sub=String((int)(1+(st.position%project.beat())*4/project.beat()));
        text(g,left,bars+"."+beats+"."+sub,juce::jlimit(21,32,left.getWidth()/5),white,Justification::centredLeft,true,true);
        text(g,bottom,project.title,13,oled,Justification::centredLeft,false,true);
        g.setColour(oled.withAlpha(.3f));g.fillRect(r.getX(),r.getY(),1,r.getHeight());r.removeFromLeft(11);
        const String labels[]={"SCOPE","SPECTRUM","CLIP WAVE","REDUCTION"};
        if(juce::Time::getMillisecondCounterHiRes()<hideAt){
            auto title=r.removeFromTop(20);
            text(g,title.removeFromRight(title.getWidth()*2/5),value,14,white,Justification::centredRight,true,true);
            text(g,title,name.toUpperCase(),14,white,Justification::centredLeft,true,true);
            g.setColour(oled);g.setFont(Font(juce::FontOptions(13.5f)));
            g.drawFittedText(guide,r,Justification::centredLeft,3,.86f);
        }else{
            auto title=r.removeFromTop(17);
            text(g,title.removeFromRight(90),db(std::max(st.master.l,st.master.r))+" dB",12.5f,oled,Justification::centredRight,false,true);
            text(g,title,labels[page]+"   "+String(page+1)+"/4",12.5f,oled,Justification::centredLeft,true,true);
            scope(g,r.reduced(1,2),st);
        }
        g.setColour(black.withAlpha(.09f));for(int y=4;y<getHeight()-4;y+=3)g.fillRect(5,y,getWidth()-10,1);
    }
};
}
