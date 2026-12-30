#include "DesignSystem/Hardware.h"
#include <stdexcept>
namespace sounce {
namespace {
struct FakeHost : Host {
    Project p;
    Panel* studio=nullptr;
    int trackIndex=0,edits=0,commits=0,guides=0;
    Action last=Action::New;
    Project& project() override{return p;}
    int selectedTrack() const override{return trackIndex;}
    int selectedClip() const override{return -1;}
    void select(int i,int) override{trackIndex=i;studio->refresh();}
    void beginEdit() override{edits++;}
    void changed() override{commits++;studio->refresh();}
    void action(Action a,int) override{last=a;}
    Status status() const override{return {};}
    void seek(Frame) override{}
    void midi(juce::MidiMessage) override{}
    void guide(juce::String n,juce::String v,juce::String d) override{guides++;studio->guidance(n,v,d);}
    void editor(int page) override{studio->showPage(page);}
};
struct TestPanel : Panel {
    int page=-1;
    void showPage(int p) override{page=p;}
    void refresh() override{}
};
void check(bool ok,const char* description){if(!ok)throw std::runtime_error(description);}
ui::Key* locate(juce::Component& parent,const juce::String& label){
    for(auto* c:parent.getChildren())if(c->isVisible()){
        if(auto k=dynamic_cast<ui::Key*>(c);k&&k->getButtonText()==label)return k;
        if(auto k=locate(*c,label))return k;
    }
    return nullptr;
}
}
void testUI(){
    FakeHost host;
    host.p.tracks={newTrack(Kind::Audio,1),newTrack(Kind::Bus,2),newTrack(Kind::Return,3)};
    auto& channel=host.p.tracks.front();
    channel.output=2;host.p.tracks[1].sendTo=3;
    check(!ui::canRoute(host.p,3,1),"Feedback through send was allowed");
    check(!ui::canRoute(host.p,1,1),"A channel may not send to itself");
    check(ui::canRoute(host.p,1,3)&&ui::canRoute(host.p,3,0),"Valid route rejected");
    TestPanel timeline,notes,automation;
    auto studio=makeStudio(host,timeline,notes,automation);
    host.studio=studio.get();
    studio->setSize(1100,740);studio->refresh();
    auto press=[&](juce::String s){
        auto k=locate(*studio,s);check(k&&k->isEnabled()&&k->onClick,"Expected a functioning key");k->onClick();
    };
    press("LOOP");check(host.p.loop,"Loop did not change the project");
    press("M");check(channel.mute,"Mixer mute failed");press("M");
    press("SAVE");check(host.last==Action::Save,"Save command was not forwarded");
    press("STEPS");check(notes.isVisible()&&notes.page==2,"Wrong editor selected");
    press("MOD");check(automation.isVisible()&&!notes.isVisible(),"Automation page did not switch");
    press("FLOW");check(!automation.isVisible(),"Flow page did not open");
    press("FLOW");check(automation.isVisible(),"Studio page was lost");
    channel.fx={makeEffect("Saturation"),makeEffect("EQ")};
    channel.lanes={{"fx0.0",{{0,1}}},{"fx1.1",{{0,2}}}};
    press("FX");press("BYPASS");check(channel.fx[0].bypass,"Insert bypass failed");
    press("REMOVE");check(channel.fx.size()==1&&channel.lanes.size()==1&&channel.lanes[0].target=="fx0.1","FX automation was orphaned");
    press("HEAT");press("SATURATION");check(channel.fx.size()==2&&channel.fx[1].type=="Saturation","Heat circuit failed");
    ui::Dial test;
    test.bind(*studio,host,ui::panParam(),[&]{return channel.pan;},[&](float v){channel.pan=v;});
    int before=host.edits;
    test.apply(-1,true);check(channel.pan==-1,"Knob minimum was exceeded");
    test.apply(2,false);check(channel.pan==1&&host.edits==before+1&&host.guides>0,"Knob gesture or OLED feedback failed");
    test.apply(.5f,true);check(channel.pan==0,"Pan did not centre");
    test.setEnabled(false);test.apply(1,true);check(channel.pan==0,"Disabled dial changed parameter");
    studio->setSize(1440,900);
    for(int i=0;i<=7;i++){
        studio->showPage(i);
        check(timeline.isVisible()&&timeline.getHeight()>200,"Arrangement hidden by editor");
    }
}
}
