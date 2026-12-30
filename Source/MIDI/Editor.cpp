// SPDX-License-Identifier: AGPL-3.0-only
#include "Instruments/InstrumentRack.h"

namespace sounce {
namespace {
using namespace ui;
struct Editor final : Panel, private juce::Timer {
    Host& h;
    InstrumentRack rack;
    Key create,choose,prev,next,lower,higher,grid,quant,swing,human,lane;
    int page=1, low=48, subdivision=4, controller=-1, focus=-1, audition=-1;
    Frame first=0;
    int lastId=-1,lastClip=-1;
    uint32_t seed=7269;
    enum class Drag { Idle, Move, Length, Velocity, Control };
    Drag drag=Drag::Idle;
    bool began=false;
    Note initial;
    explicit Editor(Host& host):h(host),rack(host) {
        addChildComponent(rack);
        create.bind(*this,"NEW",[this]{
            if(!instrument()) h.action(Action::AddTrack,(int)(page==2?Kind::Drums:Kind::Synth));
            if(instrument() && !h.clip()) h.action(Action::AddClip);
        },"Create a playable pattern.");
        choose.bind(*this,"CLIP",[this]{
            auto* t=h.track();if(!t)return;
            const int id=t->id;PopupMenu m;
            for(int i=0;i<(int)t->clips.size();++i)
                m.addItem(i+1,String(i+1)+"   "+t->clips[(size_t)i].name,true,h.selectedClip()==i);
            m.addSeparator();m.addItem((int)t->clips.size()+1,"New pattern at playhead");
            menu(choose,m,[this,id](int i){
                if(auto* target=h.track();target && target->id==id) {
                    if(i>(int)target->clips.size()) h.action(Action::AddClip);
                    else h.select(h.selectedTrack(),i-1);
                }
            });
        },"Select or insert a pattern.",cyan);
        prev.bind(*this,"",[this]{first=std::max<Frame>(0,first-span());refresh();},"Previous steps",cyan,Key::Left);
        next.bind(*this,"",[this]{first+=span();refresh();},"Next steps",cyan,Key::Right);
        lower.bind(*this,"-12",[this]{transposeView(-12);},"Show a lower octave.");
        higher.bind(*this,"+12",[this]{transposeView(12);},"Show a higher octave.");
        grid.bind(*this,"GRID",[this]{
            PopupMenu m;
            for(int v:{1,2,3,4,6,8}) m.addItem(v,String(v)+(v==3||v==6?"  triplet":"")+" per beat",true,subdivision==v);
            menu(grid,m,[this](int v){subdivision=v;first=0;refresh();});
        },"Set the step size in divisions per beat.");
        quant.bind(*this,"QUANTIZE",[this]{straighten(0);},"Snap the notes in this pattern to the grid.");
        swing.bind(*this,"SWING",[this]{
            PopupMenu m;
            for(int v:{50,54,58,62,66,70})m.addItem(v,String(v)+(v==50?"%   Straight":"%"));
            menu(swing,m,[this](int v){straighten((v-50)/50.f);});
        },"Delay every second step to shift the groove.");
        human.bind(*this,"HUMANIZE",[this]{
            if(auto* c=h.clip()) change(h,[&]{pattern::loosen(*c,step(),++seed);});
        },"Vary timing and velocity within a small range.");
        lane.bind(*this,"VELOCITY",[this]{
            PopupMenu m;m.addItem(1,"Velocity",true,controller==-1);
            for(int cc:{1,7,10,11,64,74,128})m.addItem(cc+2,label(cc),true,cc==controller);
            PopupMenu extra;
            for(int cc=0;cc<120;++cc)extra.addItem(cc+2,label(cc),true,cc==controller);
            m.addSubMenu("Other controllers",extra);
            menu(lane,m,[this](int i){controller=i-2;refresh();});
        },"Choose the lower editing lane.",cyan);
        startTimerHz(20);
    }
    bool instrument() const {
        auto* t=h.track();
        return t && (t->kind==Kind::Drums || t->kind==Kind::Sampler || t->kind==Kind::Synth);
    }
    bool kit() const {return h.track() && h.track()->kind==Kind::Drums && page==2;}
    static String label(int cc) {
        switch(cc) {
            case -1:return "VELOCITY";
            case 1:return "MODULATION";
            case 7:return "VOLUME";
            case 10:return "PAN";
            case 11:return "EXPRESSION";
            case 64:return "SUSTAIN";
            case 74:return "BRIGHTNESS";
            case 128:return "PITCH BEND";
            default:return "CC "+String(cc);
        }
    }
    Frame step() const {return std::max<Frame>(1,(Frame)std::llround((double)h.project().beat()/subdivision));}
    Frame span() const {return (Frame)std::llround((double)h.project().beat()*16/subdivision);}
    void straighten(float amount) {
        if(auto* c=h.clip())change(h,[&]{pattern::quantize(*c,step(),amount);});
    }
    int rows() const {return page==2?5:12;}
    void transposeView(int v){low=std::clamp(low+v,0,128-rows());repaint();}
    Rect surface() const {return {82,53,getWidth()-92,std::max(1,getHeight()-98)};}
    Rect footer() const {return {82,getHeight()-40,getWidth()-92,35};}
    int keyFor(int row) const {return kit()?pattern::drumKeys[row]:low+rows()-1-row;}
    int rowFor(int key) const {
        for(int row=0;row<rows();++row)if(keyFor(row)==key)return row;
        return -1;
    }
    int rowAt(int y) const {return std::clamp((y-surface().getY())*rows()/surface().getHeight(),0,rows()-1);}
    int xFor(Frame t) const {
        return surface().getX()+(int)std::clamp(std::round((double)(t-first)*surface().getWidth()/span()),-100000.,100000.);
    }
    Frame timeAt(int x) const {
        return first+(Frame)std::llround((double)(x-surface().getX())*span()/std::max(1,surface().getWidth()));
    }
    Frame stepAt(int col) const {return first+col*span()/16;}
    int colAt(int x) const {return std::clamp((x-surface().getX())*16/std::max(1,surface().getWidth()),0,15);}
    Rect rowBounds(int index) const {
        auto r=surface();
        int y=r.getY()+index*r.getHeight()/rows();
        return {r.getX(),y,r.getWidth(),r.getY()+(index+1)*r.getHeight()/rows()-y};
    }
    Rect noteBounds(const Note& note) const {
        int row=rowFor(note.key);if(row<0)return {};
        auto r=rowBounds(row);
        const int x=xFor(note.start);
        return Rect{x,r.getY(),std::max(4,xFor(note.start+note.length)-x),r.getHeight()-1}.getIntersection(surface());
    }
    int hit(const Clip& c,int x,int y,bool velocity=false) const {
        int best=-1;Frame distance=step();
        for(int i=(int)c.notes.size()-1;i>=0;--i) {
            const auto& n=c.notes[(size_t)i];
            if(velocity) {
                Frame delta=std::abs(timeAt(x)-n.start);
                if(delta<distance || (delta==distance && i==focus)) {best=i;distance=delta;}
            } else if(page==1 ? noteBounds(n).contains(x,y)
                            : n.key==keyFor(rowAt(y)) && std::abs(n.start-stepAt(colAt(x)))<=step()/2) return i;
        }
        return best;
    }
    void timerCallback() override {
        if(isShowing() && page!=3 && h.clip())repaint();
    }
    void showPage(int which) override {
        page=which;low=std::clamp(low,0,128-rows());refresh();
    }
    void refresh() override {
        auto* t=h.track();auto* c=h.clip();
        if(!t || t->id!=lastId || h.selectedClip()!=lastClip) {
            lastId=t?t->id:-1;lastClip=h.selectedClip();
            drag=Drag::Idle;focus=-1;first=0;
            if(c && !c->notes.empty()) {
                low=std::clamp((c->notes.front().key/12)*12,0,128-rows());
                first=c->notes.front().start/span()*span();
            }
        }
        const bool valid=instrument();
        rack.setVisible(valid && page==3);
        if(rack.isVisible())rack.refresh();
        const bool visible=valid && page!=3 && c;
        create.setVisible(!valid || (page!=3 && !c));
        create.setButtonText(valid?"NEW PATTERN":page==2?"+ DRUMS":"+ SYNTH");
        choose.setVisible(valid && page!=3);choose.setButtonText(c?c->name:"CHOOSE CLIP");
        for(auto* key:{&prev,&next,&lower,&higher,&grid,&quant,&swing,&human,&lane})key->setVisible(visible);
        lower.setEnabled(!kit());higher.setEnabled(!kit());
        grid.setButtonText("GRID  /  "+String(subdivision));
        lane.setButtonText(label(controller));
        if(visible) {
            const auto last=std::max<Frame>(0,pattern::extent(*c)-1);
            first=std::clamp(first,Frame{0},last/span()*span());
            prev.setEnabled(first>0);next.setEnabled(first+span()<=last);
        }
        resized();repaint();
    }
    void resized() override {
        rack.setBounds(getLocalBounds());
        create.setBounds(getWidth()/2-75,getHeight()/2+8,150,32);
        Rect bar(7,4,getWidth()-14,30);
        auto add=[&](Key& k,int width){k.setBounds(bar.removeFromLeft(width).reduced(2,1));};
        add(choose,149);add(prev,35);add(next,35);bar.removeFromLeft(85);
        add(lower,43);add(higher,43);add(grid,87);add(quant,90);add(swing,75);add(human,92);add(lane,116);
    }
    void paint(Graphics& g) override {
        gradient(g,getLocalBounds(),plate,bg);
        auto* c=h.clip();
        if(page==3 && instrument())return;
        if(!instrument() || !c) {
            text(g,{0,getHeight()/2-35,getWidth(),32},!instrument()?"Select an instrument channel or create one":"Choose a clip above or create a pattern",15,dim);
            return;
        }
        const auto size=pattern::extent(*c);
        text(g,{227,5,82,28},String(1+first/span())+"  /  "+String((size+span()-1)/span()),13,cyan,Justification::centred,true,true);
        text(g,{872,5,getWidth()-882,28},page==1?"Draw  /  Drag  /  Right-click to erase":"Tap a step  /  Scroll to set velocity",12,dim,Justification::centredRight);
        const auto board=surface(),bottom=footer();
        recessed(g,board.expanded(2));recessed(g,bottom);
        for(int i=0;i<rows();++i) {
            auto key=keyFor(i);
            auto row=rowBounds(i);
            const bool dark=juce::MidiMessage::isMidiNoteBlack(key);
            Rect cap(9,row.getY(),69,row.getHeight()-1);
            g.setColour(audition==key?amber:kit()?plate:dark?black:white);
            g.fillRect(cap);
            text(g,cap,kit()?String(pattern::drumNames[i]).toUpperCase():juce::MidiMessage::getMidiNoteName(key,true,true,4),
                 kit()?12:11,audition==key?black:dark||kit()?white:black,Justification::centred,true);
            if(page==1) {
                g.setColour(dark?black:Colour(0xff212427));g.fillRect(row.withTrimmedBottom(1));
            } else for(int j=0;j<16;++j) {
                const int x=xFor(stepAt(j));
                Rect cell(x,row.getY(),xFor(stepAt(j+1))-x,row.getHeight());
                gradient(g,cell.reduced(2,2),j/subdivision%2?plate:Colour(0xff3b3e42),bg,2);
            }
        }
        for(int i=0;i<16;++i) {
            const bool beat=i%subdivision==0;
            int x=xFor(stepAt(i)),w=xFor(stepAt(i+1))-x;
            text(g,{x,35,w,16},String(i+1),12,beat?white:dim,Justification::centred,beat,true);
            g.setColour(dim.withAlpha(beat?.36f:.12f));
            g.drawVerticalLine(x,(float)board.getY(),(float)bottom.getBottom());
        }
        for(int i=0;i<(int)c->notes.size();++i) {
            const auto& n=c->notes[(size_t)i];
            if(n.start>=first+span() || n.start+n.length<first)continue;
            Colour ink=(i==focus?cyan:amber).withMultipliedBrightness(.55f+.45f*n.velocity);
            if(page==1) {
                auto r=noteBounds(n);if(!r.isEmpty()){
                    g.setColour(ink);g.fillRoundedRectangle(r.toFloat(),2);
                    if(r.getWidth()>12){g.setColour(black.withAlpha(.45f));g.fillRect(r.getRight()-5,r.getY()+2,2,r.getHeight()-4);}
                }
            } else if(int row=rowFor(n.key);row>=0) {
                const int col=juce::roundToInt((double)(n.start-first)*16/span());
                if(col>=0 && col<16) {
                    auto r=rowBounds(row);int x=xFor(stepAt(col));
                    Rect cell(x,r.getY(),xFor(stepAt(col+1))-x,r.getHeight());
                    gradient(g,cell.reduced(3,2),ink,ink.darker(.35f),2);
                    if(i==focus) text(g,cell,String(juce::roundToInt(127*n.velocity)),11,black);
                }
            }
            if(controller==-1 && n.start>=first) {
                const int hgt=juce::roundToInt(n.velocity*bottom.getHeight());
                g.setColour(ink);g.fillRect(xFor(n.start),bottom.getBottom()-hgt,5,hgt);
            }
        }
        if(controller>=0) {
            const int limit=controller==128?16383:127;
            if(controller==128) {g.setColour(dim);g.drawHorizontalLine(bottom.getCentreY(),(float)bottom.getX(),(float)bottom.getRight());}
            for(auto& cc:c->cc)if(cc.number==controller && cc.time>=first && cc.time<first+span()) {
                int hgt=2+std::clamp(cc.value,0,limit)*(bottom.getHeight()-2)/limit;
                g.setColour(cyan);g.fillRect(xFor(cc.time),bottom.getBottom()-hgt,6,hgt);
            }
        }
        text(g,{9,bottom.getY(),69,bottom.getHeight()},controller==-1?"VEL":controller==128?"BEND":"CC "+String(controller),12,cyan);
        if(size<first+span()) {
            int x=xFor(size);g.setColour(black.withAlpha(.7f));g.fillRect(x,board.getY(),board.getRight()-x,bottom.getBottom()-board.getY());
        }
        auto pos=h.status().position;
        if(pos>=c->start && pos<c->end() && size>0) {
            Frame local=(pos-c->start+c->offset)%size;
            if(local>=first && local<first+span()){
                g.setColour(cyan);g.fillRect(xFor(local),board.getY(),2,bottom.getBottom()-board.getY());
            }
        }
    }
    void updateLane(Clip& c,const MouseEvent& e) {
        const auto point=stepAt(colAt(e.x));
        if(point>=pattern::extent(c))return;
        const float value=std::clamp((float)(footer().getBottom()-e.y)/footer().getHeight(),0.f,1.f);
        if(controller==-1) {
            if(focus>=0 && focus<(int)c.notes.size()) {
                auto& n=c.notes[(size_t)focus];
                n.velocity=std::max(1.f/127,value);
                h.guide("Velocity",String(juce::roundToInt(127*n.velocity)),"Drag vertically to change note velocity.");
            }
        } else {
            auto& events=c.cc;
            std::erase_if(events,[&](const CC& cc){return cc.number==controller && cc.time>=point && cc.time<stepAt(colAt(e.x)+1);});
            if(!e.mods.isPopupMenu()) {
                const int raw=juce::roundToInt(value*(controller==128?16383:127));
                events.push_back({point,controller,raw});
                std::stable_sort(events.begin(),events.end(),[](const CC& a,const CC& b){return a.time<b.time;});
                h.guide(label(controller),String(raw),"Drag to draw values. Right-click to erase.");
            }
        }
        h.changed();repaint();
    }
    void playKey(int k,float velocity) {
        if(audition>=0)h.midi(juce::MidiMessage::noteOff(1,audition));
        audition=k;
        if(k>=0)h.midi(juce::MidiMessage::noteOn(1,k,velocity));
        repaint();
    }
    void mouseDown(const MouseEvent& e) override {
        auto* c=h.clip();if(!c || page==3 || !instrument())return;
        const auto size=pattern::extent(*c);if(size<=0)return;
        drag=Drag::Idle;began=false;
        const auto pt=e.getPosition();
        if(footer().contains(pt)) {
            if(controller==-1) {
                int index=hit(*c,e.x,e.y,true);if(index<0)return;
                focus=index;drag=Drag::Velocity;
            }else drag=Drag::Control;
            h.beginEdit();updateLane(*c,e);return;
        }
        if(e.y<surface().getY() || e.y>=surface().getBottom())return;
        const int key=keyFor(rowAt(e.y));
        if(e.x<surface().getX()) {playKey(key,.85f);return;}
        if(!surface().contains(pt))return;
        const auto start=stepAt(colAt(e.x));
        if(start>=size)return;
        auto& notes=c->notes;
        focus=hit(*c,e.x,e.y);
        if(focus>=0 && (e.mods.isPopupMenu() || page==2)) {
            h.beginEdit();notes.erase(notes.begin()+focus);focus=-1;h.changed();repaint();return;
        }
        if(e.mods.isPopupMenu())return;
        if(focus<0) {
            h.beginEdit();began=true;
            notes.push_back({start,std::min(size-start,step()),key,.82f});
            focus=(int)notes.size()-1;initial=notes.back();drag=page==1?Drag::Length:Drag::Idle;
            h.changed();
        } else {
            initial=notes[(size_t)focus];
            drag=noteBounds(initial).getRight()-e.x<=7?Drag::Length:Drag::Move;
        }
        playKey(initial.key,initial.velocity);
    }
    void mouseDrag(const MouseEvent& e) override {
        auto* c=h.clip();if(!c || drag==Drag::Idle)return;
        if(drag==Drag::Velocity || drag==Drag::Control){updateLane(*c,e);return;}
        if(focus<0 || focus>=(int)c->notes.size())return;
        if(!began){h.beginEdit();began=true;}
        auto& note=c->notes[(size_t)focus];
        const auto size=pattern::extent(*c);
        if(drag==Drag::Move) {
            const Frame delta=timeAt(e.x)-timeAt(e.getMouseDownX());
            auto t=initial.start+delta;if(!e.mods.isAltDown())t=pattern::snap(std::max<Frame>(0,t),step());
            note.start=std::clamp(t,Frame{0},std::max<Frame>(0,size-note.length));
            note.key=keyFor(rowAt(e.y));
            if(note.key!=audition)playKey(note.key,note.velocity);
        } else {
            auto end=timeAt(e.x);
            if(!e.mods.isAltDown())end=std::max(note.start+step(),pattern::snap(std::max<Frame>(0,end),step()));
            note.length=std::max<Frame>(1,std::min(size,end)-note.start);
        }
        h.changed();repaint();
    }
    void mouseUp(const MouseEvent&) override {drag=Drag::Idle;playKey(-1,0);}
    void mouseWheelMove(const MouseEvent& e,const juce::MouseWheelDetails& wheel) override {
        auto* c=h.clip();if(!c || page==3 || !instrument() || wheel.deltaY==0)return;
        const auto index=surface().contains(e.getPosition())?hit(*c,e.x,e.y):-1;
        if(index>=0) {
            focus=index;h.beginEdit();auto& v=c->notes[(size_t)index].velocity;
            v=std::clamp(v+std::copysign(.04f,wheel.deltaY),.01f,1.f);h.changed();
        }else if(!kit())transposeView(wheel.deltaY>0?1:-1);
        repaint();
    }
};
}
std::unique_ptr<Panel> makeMidiEditor(Host& h){return std::make_unique<Editor>(h);}
}
