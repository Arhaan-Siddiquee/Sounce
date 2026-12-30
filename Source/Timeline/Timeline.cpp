#include "Timeline.h"
namespace sounce {
using namespace juce;
namespace {
const Colour bg(0xff131517), ink(0xffe8e8e1), dim(0xff969da0), amber(0xfff5b04e), cyan(0xff81d6d4), red(0xfff56a5e);
const char* grids[]={"FREE","1/4","1/8","1/16","1/8 T","BAR"};
void label(Graphics& g,String s,int x,int y,int w,int ht,Colour colour,float size=12,bool centre=false){
    g.setColour(colour);g.setFont(FontOptions(size).withStyle("Bold"));
    g.drawText(s,x,y,w,ht,centre?Justification::centred:Justification::centredLeft,true);
}
void key(Graphics& g,String s,int x,int y,int w,Colour c,bool on){
    g.setColour(Colours::black);g.fillRoundedRectangle((float)x,y+1.f,(float)w,19,3);
    g.setColour(on?c.darker(1.1f):Colour(0xff303236));g.fillRoundedRectangle(x+1.f,(float)y,w-2.f,18,3);
    g.setColour((on?c:ink).withAlpha(.25f));g.drawHorizontalLine(y+1,x+3.f,x+w-3.f);
    label(g,s,x,y,w,19,on?ink:dim,11,true);
}
}
void splitClip(Track& t,int index,Frame pos){
    auto& c=t.clips.at((size_t)index);
    if(pos<=c.start||pos>=c.end())return;
    auto next=c;next.offset+=pos-c.start;
    if(next.loopLength)next.offset%=next.loopLength;
    next.length=c.end()-pos;next.start=pos;next.fadeIn=0;
    c.length=pos-c.start;c.fadeOut=0;t.clips.push_back(std::move(next));
}
bool Timeline::inside(int t,int c)const{
    auto& ts=h.project().tracks;return t>=0&&t<(int)ts.size()&&c>=0&&c<(int)ts[t].clips.size();
}
Frame Timeline::step()const{
    auto b=h.project().beat();const Frame steps[]={1,b,b/2,b/4,b/3,b*h.project().beats};return std::max<Frame>(1,steps[grid]);
}
Frame Timeline::snap(Frame f)const{return std::max<Frame>(0,(f+step()/2)/step()*step());}
void Timeline::reset(){start=first=drag=0;selection.clear();originals.clear();scale=std::clamp((getWidth()-header-24.)/std::max<double>(1,h.project().right*1.06),.00005,.02);refresh();}
void Timeline::refresh(){
    if(!selection.count({h.selectedTrack(),h.selectedClip()}))selection.clear();
    std::erase_if(selection,[this](auto s){return !inside(s.first,s.second);});
    if(h.clip())selection.emplace(h.selectedTrack(),h.selectedClip());
    int visible=std::max(1,(getHeight()-top)/row);
    int t=h.selectedTrack();
    if(t!=active){active=t;if(t>=first+visible)first=t-visible+1;else if(t<first)first=std::max(t,0);}
    first=std::clamp(first,0,std::max(0,(int)h.project().tracks.size()-visible));repaint();
}
void Timeline::timerCallback(){
    auto st=h.status();int before=x(last);last=st.position;
    if(st.playing&&(x(last)>getWidth()||x(last)<header)){start=last;repaint();}
    else if(before!=x(last)){repaint(before-6,0,13,getHeight());repaint(x(last)-6,0,13,getHeight());}
    if(st.playing||st.power)repaint(header-12,top,12,getHeight());
}
void Timeline::drawClip(Graphics& g,Track& t,int ti,int ci,int y){
    auto& c=t.clips[ci];int a=x(c.start),b=x(c.end());if(b<header||a>getWidth())return;
    bool sel=selection.count({ti,ci})!=0;
    auto col=Colour(t.colour);auto r=Rectangle<int>(a,y+3,std::max(3,b-a-2),row-6);
    Graphics::ScopedSaveState clipState(g);g.reduceClipRegion(r);
    g.setColour(col.interpolatedWith(bg,sel?.53f:.75f));g.fillRect(r);
    g.setColour(col.withAlpha(sel?.9f:.58f));g.fillRect(r.removeFromTop(15));
    label(g,c.name, std::max(a,header)+6,y+3,b-std::max(a,header)-10,15,bg,11);
    g.setColour(col.brighter(.18f));int mid=y+36;
    if(c.sample){
        auto& buf=c.sample->audio;
        if(buf.getNumSamples()==0)label(g,"OFFLINE   /   RELINK MEDIA",a+8,y+22,220,20,red);
        else for(int px=std::max(header,a);px<std::min(getWidth(),b);++px){
            Frame elapsed=std::max<Frame>(0,time(px)-c.start),src=elapsed+c.offset;
            if(c.loopLength>0)src%=c.loopLength;
            auto begin=(Frame)(src*c.sample->hz/rate);
            if(begin>=buf.getNumSamples())continue;
            int count=std::min(buf.getNumSamples()-(int)begin,std::max(1,int(c.sample->hz/(rate*scale))));
            auto* samples=buf.getReadPointer(0,(int)begin);float lo=0,hi=0;
            for(int i=0;i<count;i+=std::max(1,count/48)){lo=std::min(lo,samples[i]);hi=std::max(hi,samples[i]);}
            float gain=c.gain*16*std::min({1.f,c.fadeIn?float(elapsed)/c.fadeIn:1.f,c.fadeOut?float(c.length-elapsed)/c.fadeOut:1.f});
            g.drawVerticalLine(px,mid-std::min(17.f,hi*gain)-.5f,mid-std::max(-17.f,lo*gain)+.5f);
        }
    }else{
        int low=127,high=0;for(auto n:c.notes){low=std::min(low,n.key);high=std::max(high,n.key);}
        Frame len=c.loopLength?c.loopLength:c.length+c.offset;
        Frame base=c.start-c.offset;if(len>0)base+=std::max<Frame>(0,(start-base)/len)*len;
        for(int round=0;round<256&&base<c.end()&&x(base)<getWidth();++round,base+=len){
            for(auto n:c.notes){
                int left=std::max(a,x(base+n.start)),right=std::min(b,x(base+n.start+n.length));
                if(right<=left)continue;
                g.setColour(col.withAlpha(.3f+.7f*std::clamp(n.velocity,0.f,1.f)));
                g.fillRect(left,y+21+(high-n.key)*28/std::max(1,high-low),std::max(1,right-left-1),3);
            }
            if(!c.loopLength)break;
        }
    }
    g.setColour(ink.withAlpha(.75f));
    if(c.fadeIn)g.drawLine((float)a,y+54.f,(float)x(c.start+c.fadeIn),y+18.f);
    if(c.fadeOut)g.drawLine((float)x(c.end()-c.fadeOut),y+18.f,(float)b,y+54.f);
    if(sel){g.setColour(ink);g.drawRect(a,y+3,std::max(3,b-a-2),row-6,1);g.fillRect(a+2,y+5,5,5);g.fillRect(b-9,y+5,5,5);}
}
void Timeline::paint(Graphics& g){
    auto& p=h.project();g.fillAll(bg);auto stat=h.status();
    g.setColour(Colour(0xff232529));g.fillRect(0,0,getWidth(),top);
    key(g,"+ TRACK",5,6,59,cyan,true);key(g,grids[grid],68,6,44,cyan,grid!=0);key(g,"RIPPLE",116,6,48,amber,ripple);key(g,"FIT",168,6,31,ink,false);
    Frame bar=p.beat()*p.beats, tick=grid?step():p.beat();
    while(tick*scale<10)tick*=2;
    for(Frame f=start/tick*tick;f<=time(getWidth());f+=tick){
        int px=x(f);if(px<header)continue;
        g.setColour(ink.withAlpha(f%bar==0?.14f:.047f));g.drawVerticalLine(px,top,(float)getHeight());
    }
    Frame skip=bar;while(skip*scale<40)skip*=2;
    for(Frame f=start/skip*skip;f<=time(getWidth());f+=skip)if(x(f)>=header){
        label(g,String((int)(f/bar+1)),x(f)+5,3,46,21,ink);g.setColour(dim);g.drawVerticalLine(x(f),19,30);
    }
    g.setColour(p.loop?amber:dim);int a=std::max(header,x(p.left)),b=std::min(getWidth(),x(p.right));
    if(b>a)g.fillRect(a,top-4,b-a,2);
    for(auto& m:p.markers)if(x(m.time)>=header){
        g.setColour(amber);g.drawVerticalLine(x(m.time),0,(float)getHeight());
        label(g,m.name,x(m.time)+20,3,140,20,amber);
        if(m.length){g.setColour(amber.withAlpha(.08f));g.fillRect(x(m.time),top,x(m.time+m.length)-x(m.time),getHeight()-top);}
    }
    for(int i=first,y=top;i<(int)p.tracks.size()&&y<getHeight();++i,y+=row){
        auto& t=p.tracks[i];auto col=Colour(t.colour);bool sel=i==h.selectedTrack();
        g.setColour(sel?col.withAlpha(.08f):ink.withAlpha(i%2?.025f:0.f));g.fillRect(0,y,getWidth(),row);
        g.setColour(sel?Colour(0xff33363a):Colour(0xff24262a));g.fillRect(0,y,header,row);
        g.setColour(col);g.fillRect(0,y+1,4,row-2);
        label(g,String(i+1).paddedLeft('0',2),11,y+4,22,20,col,12);label(g,t.name,35,y+3,150,22,ink,14);
        key(g,"M",10,y+29,24,amber,t.mute);key(g,"S",37,y+29,24,cyan,t.solo);key(g,"R",64,y+29,24,red,t.arm);
        key(g,"IN",91,y+29,28,red,t.monitor);label(g,kindName(t.kind).toUpperCase(),125,y+29,65,18,dim,10);
        auto meter=stat.tracks[(size_t)i];float peak=std::max(meter.l,meter.r);
        g.setColour(bg);g.fillRect(header-10,y+6,5,row-12);g.setColour(peak>=1?red:cyan);int size=int((row-12)*std::clamp(peak,0.f,1.f));g.fillRect(header-10,y+row-6-size,5,size);
        g.setColour(Colours::black);g.drawHorizontalLine(y+row-1,0,(float)getWidth());
        Graphics::ScopedSaveState state(g);g.reduceClipRegion(header,y,getWidth()-header,row);
        if(t.clips.empty())label(g,t.kind==Kind::Audio?"Drop audio or arm a take":(t.kind<=Kind::Sampler?"Double-click to write a pattern":"Bus  /  "+String(t.id)),header+15,y,300,row,dim,12);
        for(int j=0;j<(int)t.clips.size();++j)drawClip(g,t,i,j,y);
    }
    if(p.tracks.empty())label(g,"Drop audio here or use + TRACK to start",0,top,getWidth(),getHeight()-top,dim,17,true);
    int px=x(stat.position);if(px>=header&&px<getWidth()){
        g.setColour(stat.recording?red:amber);g.drawVerticalLine(px,0,(float)getHeight());
        Path flag;flag.addTriangle(px-5.f,0,px+5.f,0,(float)px,9);g.fillPath(flag);
    }
}
void Timeline::mouseDown(const MouseEvent& e){
    auto& p=h.project();int ti=(e.y-top)/row+first;auto f=time(e.x);
    if(e.y<top){
        if(e.x<header){
            if(e.x<66)h.action(Action::TrackMenu,-1);
            else if(e.x<114)grid=(grid+1)%6;
            else if(e.x<166)ripple=!ripple;
            else reset();
            repaint();return;
        }
        if(e.mods.isPopupMenu()){h.seek(snap(f));h.action(Action::ClipMenu,-1);}
        else if(e.mods.isShiftDown()){h.beginEdit();p.left=snap(f);p.right=std::max(p.left+p.beat(),p.right);p.loop=true;h.changed();}
        else if(e.mods.isAltDown()){h.beginEdit();p.right=std::max(p.left+1,snap(f));p.loop=true;h.changed();}
        else {h.seek(f);drag=6;}
        return;
    }
    if(ti>=(int)p.tracks.size()){h.seek(f);return;}
    auto& t=p.tracks[ti];
    if(e.x<header){
        h.select(ti);
        if(e.mods.isPopupMenu()){h.action(Action::TrackMenu,ti);return;}
        if((e.y-top)%row>=27&&e.x>=9&&e.x<120){
            h.beginEdit();auto& flag=e.x<36?t.mute:e.x<63?t.solo:e.x<90?t.arm:t.monitor;flag=!flag;h.changed();
        }
        return;
    }
    int ci=(int)t.clips.size()-1;while(ci>=0&&(f<t.clips[ci].start||f>=t.clips[ci].end()))--ci;
    if(!e.mods.isShiftDown()&&!selection.count({ti,ci}))selection.clear();
    if(ci>=0)selection.emplace(ti,ci);
    h.select(ti,ci);
    if(ci<0)h.seek(snap(f));
    if(e.mods.isPopupMenu()){h.action(Action::ClipMenu,ci);return;}
    if(ci<0)return;
    auto& c=t.clips[ci];bool topHandle=(e.y-top)%row<17;
    drag=e.mods.isAltDown()?5:e.x-x(c.start)<9?(topHandle?3:1):x(c.end())-e.x<10?(topHandle?4:2):7;
    originals.clear();for(auto pair:selection)if(inside(pair.first,pair.second))originals.push_back({pair,p.tracks[pair.first].clips[pair.second]});
    h.beginEdit();
}
void Timeline::mouseDoubleClick(const MouseEvent& e){
    if(e.y<top)return;
    if(e.x<header){if(h.track())h.action(Action::TrackMenu,h.selectedTrack());return;}
    if(auto* c=h.clip()){if(!c->sample)h.editor(1);else h.action(Action::ClipMenu,h.selectedClip());}
    else if(h.track())h.action(Action::AddClip);
}
void Timeline::mouseDrag(const MouseEvent& e){
    if(!drag)return;if(drag==6){h.seek(time(e.x));return;}
    Frame d=Frame(e.getDistanceFromDragStartX()/scale);
    for(auto& [pair,c]:originals){
        auto [i,j]=pair;if(!inside(i,j))continue;
        auto& dest=h.project().tracks[i].clips[j];dest=c;
        if(drag==7)dest.start=snap(c.start+d);
        if(drag==5)dest.offset=std::max<Frame>(0,c.offset-d);
        if(drag==1){dest.start=std::clamp(snap(c.start+d),std::max<Frame>(0,c.start-c.offset),c.end()-1);dest.offset+=dest.start-c.start;dest.length=c.end()-dest.start;}
        if(drag==2)dest.length=std::max<Frame>(1,snap(c.end()+d)-c.start);
        if(drag==3)dest.fadeIn=std::clamp(c.fadeIn+d,Frame(0),c.length);
        if(drag==4)dest.fadeOut=std::clamp(c.fadeOut-d,Frame(0),c.length);
        dest.fadeIn=std::min(dest.fadeIn,dest.length);dest.fadeOut=std::min(dest.fadeOut,dest.length);
    }
    h.changed();
}
void Timeline::mouseUp(const MouseEvent&){drag=0;originals.clear();}
void Timeline::zoom(float factor,int pivot){
    auto centre=time(pivot);scale=std::clamp(scale*factor,.00001,.25);
    start=std::max<Frame>(0,centre-Frame((pivot-header)/scale));repaint();
}
void Timeline::mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w){
    if(e.mods.isCommandDown()||e.mods.isCtrlDown())zoom(std::pow(2.f,w.deltaY*2),std::max(header,e.x));
    else if(e.mods.isShiftDown()||std::abs(w.deltaX)>.01)start=std::max<Frame>(0,start-Frame((w.deltaX+w.deltaY)*500/scale));
    else first=std::clamp(first+(w.deltaY<0?1:-1),0,std::max(0,(int)h.project().tracks.size()-1));
    repaint();
}
void Timeline::edit(Action a){
    refresh();if(selection.empty())return;h.beginEdit();int next=-1;
    for(auto it=selection.rbegin();it!=selection.rend();++it){
        auto [i,j]=*it;auto& t=h.project().tracks[i];auto c=t.clips[j];
        if(a==Action::Delete){
            t.clips.erase(t.clips.begin()+j);
            if(ripple)for(auto& other:t.clips)if(other.start>=c.end())other.start-=c.length;
        }else if(a==Action::Duplicate){c.start=c.end();t.clips.push_back(c);if(i==h.selectedTrack())next=(int)t.clips.size()-1;}
        else if(a==Action::Split){splitClip(t,j,h.status().position);if(i==h.selectedTrack())next=j;}
    }
    selection.clear();h.select(h.selectedTrack(),next);h.changed();
}
}
