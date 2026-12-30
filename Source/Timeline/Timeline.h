#pragma once
#include "Host.h"
#include <set>
namespace sounce {
using Selection=std::set<std::pair<int,int>>;
void splitClip(Track&,int,Frame);
class Timeline final:public Panel,private juce::Timer {
public:
    explicit Timeline(Host& host):h(host){startTimerHz(25);}
    void refresh() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&,const juce::MouseWheelDetails&) override;
    void edit(Action);
    void reset();
    void zoom(float factor,int pivot);
    bool ripple=false;
    Frame snap(Frame f)const;
private:
    Host& h;
    void timerCallback() override;
    static constexpr int header=204,top=32,row=59;
    double scale=.00145;
    Frame start=0,last=0;
    int first=0, grid=2,drag=0,active=-1;
    Selection selection;
    std::vector<std::pair<std::pair<int,int>,Clip>> originals;
    int x(Frame f) const {return header+int(std::clamp((f-start)*scale,-10000000.,10000000.));}
    Frame time(int px)const {return std::max<Frame>(0,start+Frame((px-header)/scale));}
    Frame step()const;
    bool inside(int t,int c)const;
    void drawClip(juce::Graphics&,Track&,int,int,int);
};
std::unique_ptr<Panel> makeAutomation(Host&);
}
