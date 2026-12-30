#include "Sections.h"
namespace sounce {
double filterMagnitude(const Effect&,double,double);
namespace ui {
namespace {
const FxInfo* info(const String& type){
    for(auto& f:catalogue())if(f.type==type)return &f;
    return nullptr;
}
void moveLanes(Track& t,int from,int to){
    auto& lanes=t.lanes;
    std::erase_if(lanes,[&](Lane& l){
        if(!l.target.startsWith("fx"))return false;
        auto slot=l.target.substring(2).getIntValue(),next=slot;
        if(slot==from){
            if(to<0)return true;
            next=to;
        }else if(to<0 && slot>from)--next;
        else if(to>=0 && slot==to)next=from;
        l.target="fx"+String(next)+"."+l.target.fromFirstOccurrenceOf(".",false,false);
        return false;
    });
}
struct Rack : Panel {
    Host& h;
    int selected=0,trackId=-1;
    bool heat=false;
    std::array<Key,maxFx> slots;
    std::array<Dial,4> knobs;
    std::vector<std::unique_ptr<Key>> colours;
    Key add,bypass,prev,next,remove,presets,plugins,helpers;
    explicit Rack(Host& host):h(host){
        for(int i=0;i<maxFx;i++)slots[i].bind(*this,"",[this,i]{selected=i;refresh();},"Select insert",cyan);
        add.bind(*this,"+ INSERT",[this]{chooseFx();},"Insert a processor",cyan);
        bypass.bind(*this,"BYPASS",[this]{if(auto fx=current())change(h,[fx]{fx->bypass=!fx->bypass;});},"Keep settings and bypass processing",red);
        prev.bind(*this,"",[this]{move(-1);},"Move earlier in chain",amber,Key::Left);
        next.bind(*this,"",[this]{move(1);},"Move later in chain",amber,Key::Right);
        remove.bind(*this,"REMOVE",[this]{
            if(auto t=h.track();t&&current())change(h,[&]{moveLanes(*t,selected,-1);t->fx.erase(t->fx.begin()+selected);});
        },"Remove this effect and its automation",red);
        presets.bind(*this,"PRESETS",[this]{h.action(Action::Presets);},"Save or recall a preset");
        plugins.bind(*this,"VST3",[this]{h.action(Action::PluginMenu);},"Manage external plug-ins");
        helpers.bind(*this,"CHAINS",[this]{h.action(Action::Helpers);},"Processing helpers and starter chains");
        for(auto& f:catalogue())if(f.category=="Character"){
            auto k=std::make_unique<Key>();
            k->bind(*this,f.type.toUpperCase(),[this,name=f.type]{selectCharacter(name);},"Select a drive character");
            colours.push_back(std::move(k));
        }
    }
    Effect* current(){
        auto t=h.track();return t && selected>=0 && selected<(int)t->fx.size()?&t->fx[selected]:nullptr;
    }
    void move(int delta){
        auto t=h.track();int other=selected+delta;
        if(!t||!current()||other<0||other>=(int)t->fx.size())return;
        change(h,[&]{moveLanes(*t,selected,other);std::swap(t->fx[selected],t->fx[other]);selected=other;});
    }
    void chooseFx(){
        if(!h.track())return;
        PopupMenu m;
        juce::StringArray categories;
        for(auto& fx:catalogue())categories.addIfNotAlreadyThere(fx.category);
        for(auto& cat:categories){
            PopupMenu sub;int id=0;
            for(auto& fx:catalogue()){id++;if(fx.category==cat)sub.addItem(id,fx.type);}
            m.addSubMenu(cat,sub);
        }
        menu(add,m,[this,id=h.track()->id](int index){
            if(auto t=byId(h,id);t && t==h.track() && t->fx.size()<maxFx)
                change(h,[&]{selected=(int)t->fx.size();t->fx.push_back(makeEffect(catalogue()[(size_t)index-1].type));});
        });
    }
    int characterIndex(){
        if(auto t=h.track())for(int i=0;i<(int)t->fx.size();i++)
            if(auto f=info(t->fx[i].type); f && f->category=="Character")return i;
        return -1;
    }
    void selectCharacter(String name){
        auto t=h.track();if(!t)return;
        int index=characterIndex();
        if(index<0 && t->fx.size()>=maxFx)return;
        change(h,[&]{
            if(index<0){selected=(int)t->fx.size();t->fx.push_back(makeEffect(name));}
            else {selected=index;t->fx[index].type=name;}
        });
    }
    void showPage(int p) override{heat=p==6;refresh();}
    void refresh() override{
        auto t=h.track();int count=t?(int)t->fx.size():0;
        if(!t||t->id!=trackId){trackId=t?t->id:-1;selected=0;}
        selected=heat?characterIndex():juce::jlimit(0,std::max(0,count-1),selected);
        for(int i=0;i<maxFx;i++){
            auto& k=slots[i];k.setVisible(!heat);k.setEnabled(i<count);
            k.latch(i==selected && i<count);
            k.setButtonText(i<count?String(i+1)+"    "+t->fx[i].type+(t->fx[i].bypass?"   / OFF":""):String(i+1)+"    -");
        }
        for(auto& k:colours){
            k->setVisible(heat);k->setEnabled(t && (count<maxFx||selected>=0));
            k->latch(current()&&current()->type.toUpperCase()==k->getButtonText());
        }
        add.setVisible(!heat);add.setEnabled(t && count<maxFx);
        bypass.setEnabled(current());bypass.latch(current() && current()->bypass);
        remove.setEnabled(current());prev.setEnabled(selected>0);next.setEnabled(current() && selected<count-1);
        for(auto k:{&plugins,&presets,&helpers})k->setEnabled(t!=nullptr);
        auto f=current()?info(current()->type):nullptr;
        for(int i=0;i<(int)knobs.size();i++){
            auto& k=knobs[i];
            if(!f||i>=(int)f->params.size()){k.setVisible(false);continue;}
            auto target="fx"+String(selected)+"."+String(i);
            k.automation=std::any_of(t->lanes.begin(),t->lanes.end(),[&](auto& l){return l.target==target&&!l.points.empty();});
            k.bind(*this,h,f->params[i],[this,i]{return current()?current()->p[i]:0.f;},
                   [this,i](float v){if(auto fx=current())fx->p[i]=v;},heat?amber:cyan);
        }
        resized();repaint();
    }
    void resized() override{
        int left=heat?300:226;
        int n=std::max(1,(int)colours.size()/2+(int)colours.size()%2);
        int step=std::min(38,(getHeight()-36)/n);
        for(int i=0;i<(int)colours.size();i++)colours[i]->setBounds(8+(i/n)*142,31+(i%n)*step,140,step);
        for(int i=0;i<maxFx;i++)slots[i].setBounds(8,30+i*((getHeight()-34)/6),207,(getHeight()-34)/6);
        add.setBounds(110,2,105,27);
        int right=getWidth()-220;
        int total=0;for(auto& k:knobs)if(k.isVisible())total++;
        if(total>0){
            int w=std::min(136,(right-left)/total),start=left+(right-left-w*total)/2;
            for(int i=0;i<total;i++)knobs[i].setBounds(start+i*w,34,w,getHeight()-73);
        }
        int x=(left+right)/2-140;
        prev.setBounds(x,getHeight()-34,32,30);next.setBounds(x+33,getHeight()-34,32,30);
        bypass.setBounds(x+77,getHeight()-34,100,30);remove.setBounds(x+182,getHeight()-34,95,30);
        presets.setBounds(right+4,getHeight()-35,78,30);
        plugins.setBounds(right+83,getHeight()-35,53,30);helpers.setBounds(right+137,getHeight()-35,77,30);
    }
    void paint(Graphics& g) override{
        gradient(g,getLocalBounds(),plate,bg);
        int left=heat?300:226,right=getWidth()-220;
        text(g,{12,4,heat?270:96,23},heat?"CHARACTER   /   DRIVE CIRCUIT":"FX CHAIN",13,dim,Justification::centredLeft,true);
        g.setColour(black);g.fillRect(left,0,2,getHeight());
        auto fx=current();auto t=h.track();
        text(g,{left+5,3,right-left-10,26},t?t->name.toUpperCase()+"    /    "+(fx?fx->type.toUpperCase():String("BYPASS")):"NO CHANNEL",15,white,Justification::centred,true);
        if(!fx){
            String line=!t?"Select a track on the timeline.":heat?(t->fx.size()>=maxFx?"Remove one insert to add a character.":"Choose a character circuit on the left."):"Click + INSERT to choose a processor.";
            text(g,{left+12,42,right-left-24,getHeight()-85},line,17,dim);
        }
        Rect display(right+7,10,205,getHeight()-56);
        recessed(g,display);display.reduce(10,8);
        text(g,display.removeFromTop(23),fx?fx->type.toUpperCase():"SIGNAL PATH",13,oled,Justification::centredLeft,true,true);
        auto st=h.status();
        if(fx && filterMagnitude(*fx,1000,st.hz>0?st.hz:rate)>=0){
            text(g,display.removeFromBottom(19),"20 Hz          20 kHz",11.5f,oled,Justification::centred,false,true);
            g.setColour(oled.withAlpha(.2f));g.drawHorizontalLine(display.getCentreY(),(float)display.getX(),(float)display.getRight());
            juce::Path path;
            for(int i=0;i<display.getWidth();i++){
                double freq=20*std::pow(1000.,i/(double)display.getWidth());
                auto decibels=juce::Decibels::gainToDecibels(filterMagnitude(*fx,freq,st.hz>0?st.hz:rate));
                auto y=(float)(display.getCentreY()-juce::jlimit(-1.,1.,decibels/30.)*display.getHeight()*.5);
                if(i==0)path.startNewSubPath((float)display.getX(),y);else path.lineTo((float)(display.getX()+i),y);
            }
            g.setColour(oled);g.strokePath(path,juce::PathStrokeType(1.6f));
        }else{
            if(t)for(int i=0;i<(int)t->fx.size();i++)text(g,display.removeFromTop(17),String(i+1)+(i==selected?" > ":"   ")+t->fx[i].type,12,t->fx[i].bypass?dim:oled,Justification::centredLeft,false,true);
            if(!t||t->fx.empty())text(g,display,"DRY",15,oled);
        }
    }
};
}
std::unique_ptr<Panel> rackPanel(Host& h){return std::make_unique<Rack>(h);}
}
}
