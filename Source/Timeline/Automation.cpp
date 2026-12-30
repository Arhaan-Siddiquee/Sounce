#include "Timeline.h"
namespace sounce {
using namespace juce;
namespace {
class Automation final:public Panel {
    Host& host;
    struct Target {String key,label;float low,high;};
    std::vector<Target> targets;
    int index=0,drag=-1;
    Frame span=1;
    Rectangle<int> area()const{return getLocalBounds().withTrimmedLeft(190).reduced(16,20);}
    Lane* lane(){
        if(auto* t=host.track())for(auto& l:t->lanes)if(l.target==targets[index].key)return &l;
        return nullptr;
    }
    juce::Point<float> pixel(sounce::Point p){
        auto a=area();auto& s=targets[index];
        return {a.getX()+float(p.time)/span*a.getWidth(),a.getBottom()-(p.value-s.low)/(s.high-s.low)*a.getHeight()};
    }
    void order(){if(auto* l=lane())std::stable_sort(l->points.begin(),l->points.end(),[](auto a,auto b){return a.time<b.time;});}
public:
    explicit Automation(Host& h):host(h){refresh();}
    void refresh()override{
        targets={{"gain","Volume",0,2},{"pan","Pan",-1,1},{"send","Send",0,1},{"cutoff","Synth cutoff",20,20000}};
        if(auto* t=host.track())for(int j=0;j<(int)t->fx.size();++j)for(auto& spec:catalogue())if(t->fx[j].type==spec.type)
            for(int k=0;k<(int)spec.params.size();++k){
                auto& p=spec.params[k];targets.push_back({"fx"+String(j)+"."+String(k),String(j+1)+" "+spec.type+" / "+p.name,p.low,p.high});
            }
        index=std::clamp(index,0,(int)targets.size()-1);span=std::max(host.project().end(),host.project().right);repaint();
    }
    void paint(Graphics& g)override{
        auto a=area();g.fillAll(Colour(0xff141618));g.setColour(Colour(0xff25272b));g.fillRect(0,0,185,getHeight());
        g.setColour(Colour(0xffe8e8e1));g.setFont(FontOptions(13).withStyle("Bold"));
        g.drawText("MOD   /   AUTOMATION",12,9,170,22,Justification::centredLeft);
        g.setColour(Colour(0xff81d6d4));g.drawFittedText(targets[index].label+"   +",12,35,165,40,Justification::centredLeft,2);
        g.setColour(Colour(0xffa8abad));g.setFont(FontOptions(12));
        g.drawMultiLineText("Click to add a point.\nDrag to shape the curve.\nRight-click to remove.\nShift-drag to draw.",12,92,168,3);
        g.drawText("CLEAR LANE",12,getHeight()-30,160,22,Justification::centredLeft);
        g.setColour(Colours::white.withAlpha(.09f));
        for(int i=0;i<=8;++i){g.drawHorizontalLine(a.getY()+i*a.getHeight()/8,(float)a.getX(),(float)a.getRight());g.drawVerticalLine(a.getX()+i*a.getWidth()/8,(float)a.getY(),(float)a.getBottom());}
        if(auto* l=lane();l&&!l->points.empty()){
            auto prev=pixel(l->points.front());prev.x=(float)a.getX();g.setColour(Colour(0xfff5b04e));
            for(auto p:l->points){auto q=pixel(p);g.drawLine({prev,q},1.8f);g.fillEllipse(q.x-4,q.y-4,8,8);prev=q;}
            g.drawLine(prev.x,prev.y,(float)a.getRight(),prev.y,1.8f);
        }else {g.setColour(Colour(0xffa8abad));g.drawText(host.track()?"Click the grid to automate this parameter":"Select a track",a,Justification::centred);}
    }
    void mouseDown(const MouseEvent& e)override{
        auto* t=host.track();if(!t)return;
        if(e.x<185){
            if(e.y>getHeight()-34){host.beginEdit();std::erase_if(t->lanes,[&](auto& v){return v.target==targets[index].key;});host.changed();return;}
            PopupMenu m;int n=0;for(auto& target:targets)m.addItem(++n,target.label);
            m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[safe=SafePointer<Automation>(this)](int id){if(safe&&id){safe->index=id-1;safe->refresh();}});return;
        }
        auto* l=lane();int picked=-1;
        if(l)for(int i=0;i<(int)l->points.size();++i)if(pixel(l->points[i]).getDistanceFrom(e.position)<9)picked=i;
        if(e.mods.isPopupMenu()){if(picked>=0){host.beginEdit();l->points.erase(l->points.begin()+picked);host.changed();}return;}
        host.beginEdit();
        if(!l){t->lanes.push_back({targets[index].key,{}});l=lane();}
        if(picked<0){picked=(int)l->points.size();l->points.push_back({});}
        drag=picked;mouseDrag(e);
    }
    void mouseDrag(const MouseEvent& e)override{
        auto* l=lane();if(!l||drag<0||drag>=(int)l->points.size())return;
        auto a=area();auto s=targets[index];
        sounce::Point p{Frame(std::clamp(float(e.x-a.getX())/a.getWidth(),0.f,1.f)*span),s.low+(s.high-s.low)*std::clamp(float(a.getBottom()-e.y)/a.getHeight(),0.f,1.f)};
        if(e.mods.isShiftDown()&&std::abs(l->points[drag].time-p.time)>span/200&&l->points.size()<10000){drag=(int)l->points.size();l->points.push_back(p);}
        l->points[drag]=p;host.guide(s.label,String(p.value,2),"Automation over the project range");repaint();
    }
    void mouseUp(const MouseEvent&)override{if(drag>=0){drag=-1;order();host.changed();}}
};
}
std::unique_ptr<Panel> makeAutomation(Host& h){return std::make_unique<Automation>(h);}
}
