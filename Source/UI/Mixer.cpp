#include "Sections.h"
namespace sounce::ui {
namespace {
struct Channel : Component {
    Host& h;
    int id=-1;
    Key title,mute,solo;
    Dial gain,pan;
    Meter level;
    explicit Channel(Host& host):h(host){
        title.bind(*this,"",[this]{
            auto& tracks=h.project().tracks;
            for(int i=0;i<(int)tracks.size();i++)if(tracks[i].id==id)h.select(i);
        },"Select channel",cyan);
        mute.bind(*this,"M",[this]{if(auto t=track())change(h,[t]{t->mute=!t->mute;});},"Mute",red);
        solo.bind(*this,"S",[this]{if(auto t=track())change(h,[t]{t->solo=!t->solo;});},"Solo");
        gain.fader=true;
        gain.bind(*this,h,gainParam(),[this]{if(auto t=track())return t->gain;return id==0?h.project().master:0.f;},
                  [this](float v){if(auto t=track())t->gain=v;else if(id==0)h.project().master=v;});
        pan.tiny=true;
        pan.bind(*this,h,panParam(),[this]{if(auto t=track())return t->pan;return 0.f;},
                 [this](float v){if(auto t=track())t->pan=v;},white);
    }
    Track* track(){return byId(h,id);}
    void bindTrack(int newId){
        id=newId;
        auto t=track();bool master=id==0;
        setVisible(master||t);if(!isVisible())return;
        title.setButtonText(master?"MASTER":t->name);
        title.setEnabled(!master);title.latch(t && t==h.track());
        for(auto k:{&mute,&solo})k->setVisible(!master);
        pan.setVisible(!master);
        if(t){
            solo.latch(t->solo);mute.latch(t->mute);
            pan.automation=std::any_of(t->lanes.begin(),t->lanes.end(),[](auto& l){return l.target=="pan"&&!l.points.empty();});
        }
        gain.accent=master?amber:Colour(t->colour);
        repaint();
    }
    void resized() override{
        title.setBounds(3,5,getWidth()-6,26);
        auto mid=getWidth()/2;
        mute.setBounds(mid-33,33,24,24);solo.setBounds(mid+9,33,24,24);pan.setBounds(mid-10,29,20,32);
        gain.setBounds(mid-32,61,47,getHeight()-63);
    }
    void paint(Graphics& g) override{
        auto r=getLocalBounds();
        gradient(g,r,plate,bg);g.setColour(black);g.drawRect(r,1);
        g.setColour(gain.accent);g.fillRect(3,2,getWidth()-6,2);
        if(id==0){
            text(g,{0,6,getWidth(),25},"MASTER",12,amber,Justification::centred,true);
            text(g,{0,32,getWidth(),24},db(std::max(level.l,level.r))+" dB",12,white,Justification::centred,false,true);
        }
        meters(g,{getWidth()/2+14,63,16,getHeight()-85},level);
    }
};

struct Mixer : Panel,private juce::Timer {
    Host& h;
    std::array<std::unique_ptr<Channel>,16> strips;
    Channel master;
    int first=0,count=1;
    Meter selectedLevel;
    Rect monitorArea;
    Key prev,next,route,send,pre,phase,mono,arm,monitor,config,add;
    Dial width,amount;
    explicit Mixer(Host& host):h(host),master(h){
        for(auto& c:strips){c=std::make_unique<Channel>(h);addChildComponent(*c);}
        addAndMakeVisible(master);
        prev.bind(*this,"",[this]{first-=count;refresh();},"Previous bank",cyan,Key::Left);
        next.bind(*this,"",[this]{first+=count;refresh();},"Next bank",cyan,Key::Right);
        add.bind(*this,"+ BUS",[this]{h.action(Action::AddTrack,(int)Kind::Bus);},"Create a new mixing bus");
        route.bind(*this,"OUT",[this]{chooseRoute(false);},"Route this channel to master or another channel");
        send.bind(*this,"SEND",[this]{chooseRoute(true);},"Choose a parallel send destination");
        auto toggle=[this](Key& key,String label,bool Track::*member,String help,Colour c=amber){
            key.bind(*this,label,[this,member]{if(auto t=h.track())change(h,[=]{t->*member=!(t->*member);});},help,c);
        };
        toggle(pre,"PRE",&Track::pre,"Tap the send before the channel fader");
        toggle(phase,"INV",&Track::invert,"Invert polarity");
        toggle(mono,"MONO",&Track::mono,"Fold stereo down to mono");
        toggle(arm,"ARM",&Track::arm,"Arm for recording",red);
        toggle(monitor,"INPUT",&Track::monitor,"Listen to the input. Use headphones to prevent feedback.",cyan);
        config.bind(*this,"TRACK",[this]{h.action(Action::TrackMenu);},"Track settings");
        width.bind(*this,h,{"WIDTH","ratio%","0% folds to mono. 100% keeps the original width.",0,2,1},
                   [this]{return h.track()?h.track()->width:1.f;},[this](float v){if(auto t=h.track())t->width=v;});
        amount.bind(*this,h,{"SEND","ratio%","Choose a destination, then turn up the parallel signal.",0,1,0},
                    [this]{return h.track()?h.track()->send:0.f;},[this](float v){if(auto t=h.track())t->send=v;},cyan);
        startTimerHz(24);
    }
    void chooseRoute(bool forSend){
        auto t=h.track();if(!t)return;
        PopupMenu m;int source=t->id;
        int current=forSend?t->sendTo:t->output;
        m.addItem(1,forSend?"Send off":"Master",true,current==0);
        std::vector<int> ids{0};
        for(auto& dest:h.project().tracks)if(dest.id!=source){
            ids.push_back(dest.id);
            m.addItem((int)ids.size(),dest.name,canRoute(h.project(),source,dest.id),current==dest.id);
        }
        menu(forSend?send:route,m,[this,ids,forSend,source](int i){
            auto id=ids[(size_t)i-1];
            if(auto channel=byId(h,source);channel && canRoute(h.project(),source,id))
                change(h,[=]{(forSend?channel->sendTo:channel->output)=id;});
        });
    }
    void timerCallback() override{
        if(!isShowing())return;
        auto st=h.status();
        for(int i=0;i<count && i+first<maxTracks;++i)updateMeter(*strips[i],st.tracks[first+i]);
        updateMeter(master,st.master);
        auto ti=h.selectedTrack();
        auto sample=ti>=0&&ti<maxTracks?st.tracks[ti]:Meter{};
        if(sample.l!=selectedLevel.l||sample.r!=selectedLevel.r||sample.rms!=selectedLevel.rms){
            selectedLevel=sample;
            if(!monitorArea.isEmpty())repaint(monitorArea);
        }
    }
    static void updateMeter(Channel& c,Meter v){
        if(c.level.l==v.l && c.level.r==v.r && c.level.rms==v.rms)return;
        c.level=v;
        if(c.id==0)c.repaint();else c.repaint(c.getWidth()/2+14,63,16,c.getHeight()-85);
    }
    void refresh() override{
        auto& ts=h.project().tracks;
        const int n=(int)ts.size();
        first=juce::jlimit(0,std::max(0,n-count),first);
        int x=0,w=getWidth()-388;
        int actual=std::min(count,n-first);
        for(int i=0;i<(int)strips.size();i++){
            auto& c=*strips[i];
            if(i<actual){
                int end=(w-actual*128>=270)?(i+1)*128:(i+1)*w/actual;
                c.setBounds(x,0,end-x,getHeight());x=end;c.bindTrack(ts[first+i].id);
            }else c.setVisible(false);
        }
        monitorArea=Rect(x,0,w-x,getHeight()).reduced(8,5);
        master.bindTrack(0);master.title.setVisible(false);
        prev.setEnabled(first>0);next.setEnabled(first+count<n);
        auto t=h.track();
        for(auto k:{&route,&send,&pre,&phase,&mono,&arm,&monitor,&config})k->setEnabled(t!=nullptr);
        width.setEnabled(t!=nullptr);amount.setEnabled(t&&t->sendTo!=0);
        auto out=t?byId(h,t->output):nullptr,aux=t?byId(h,t->sendTo):nullptr;
        route.setButtonText("OUT    "+(out?out->name:String("Master")));
        send.setButtonText("SEND   "+(aux?aux->name:String("Off")));
        pre.latch(t&&t->pre);mono.latch(t&&t->mono);phase.latch(t&&t->invert);
        arm.latch(t&&t->arm);monitor.latch(t&&t->monitor);
        timerCallback();repaint();
    }
    void resized() override{
        count=juce::jlimit(1,(int)strips.size(),(getWidth()-388)/83);
        master.setBounds(getWidth()-88,0,88,getHeight());
        int left=getWidth()-381;
        prev.setBounds(left,2,26,26);next.setBounds(left+27,2,26,26);
        add.setBounds(left+164,2,60,26);config.setBounds(left+225,2,60,26);
        route.setBounds(left,51,149,28);send.setBounds(left,80,149,28);
        pre.setBounds(left,109,46,26);phase.setBounds(left+46,109,46,26);mono.setBounds(left+92,109,57,26);
        width.setBounds(left+152,50,66,85);amount.setBounds(left+220,50,66,85);
        arm.setBounds(left,142,67,29);monitor.setBounds(left+68,142,81,29);
        refresh();
    }
    void paint(Graphics& g) override{
        g.fillAll(bg);
        int left=getWidth()-381;
        gradient(g,{left-5,0,298,getHeight()},plate,bg);
        text(g,{left+53,3,111,24},"ROUTING",12,dim,Justification::centred,true);
        auto t=h.track();
        text(g,{left+4,29,278,21},t?t->name+"   /   "+kindName(t->kind):String("Select a channel"),14,t?Colour(t->colour):dim,Justification::centredLeft,true);
        text(g,{left+154,142,130,29},String(t&&t->pre?"PRE-FADER":"POST-FADER"),11.5f,dim);
        if(getHeight()>198){
            text(g,{left,178,286,20},"METER    PEAK   /   WHITE LINE    RMS",11,dim);
            screw(g,left+6,getHeight()-12);screw(g,left+278,getHeight()-12);
        }
        if(monitorArea.getWidth()>235)paintMonitor(g,t);
    }
    void paintMonitor(Graphics& g,Track* t){
        auto r=monitorArea;
        recessed(g,r);r.reduce(14,10);
        if(!t){
            text(g,r,h.project().tracks.empty()?"Add a track to start mixing":"Select a track to see levels",16,oled);
            return;
        }
        auto title=r.removeFromTop(24);
        text(g,title.removeFromRight(80),"dBFS",12,oled,Justification::centredRight,true,true);
        text(g,title,t->name.toUpperCase(),15,oled,Justification::centredLeft,true,true);
        auto labels=r.removeFromTop(22).withTrimmedLeft(37).withTrimmedRight(52);
        for(int d:{-48,-36,-24,-12,0}){
           int x=labels.getX()+(int)(labels.getWidth()*(d+54)/54.f);
           text(g,{x-13,labels.getY(),26,20},String(d),11.5f,dim,Justification::centred,false,true);
        }
        auto bar=[&](String label,float linear){
            auto row=r.removeFromTop(22);
            text(g,row.removeFromLeft(37),label,12,oled,Justification::centredLeft,true,true);
            text(g,row.removeFromRight(52),db(linear),12.5f,linear>1?red:oled,Justification::centredRight,true,true);
            const auto value=juce::Decibels::gainToDecibels(linear);
            for(int i=0;i<54;i++){
                g.setColour(oled.withAlpha(value>i-54?.9f:.13f));
                int x=row.getX()+row.getWidth()*i/54, x2=row.getX()+row.getWidth()*(i+1)/54;
                g.fillRect(x,row.getY()+5,std::max(1,x2-x-1),11);
            }
        };
        bar("L",selectedLevel.l);bar("R",selectedLevel.r);bar("RMS",selectedLevel.rms);
        r.removeFromTop(5);
        g.setColour(oled.withAlpha(.22f));g.fillRect(r.getX(),r.getY(),r.getWidth(),1);
        auto inserts=r.removeFromTop(31);
        text(g,inserts.removeFromLeft(38),"FX",12,dim,Justification::centredLeft,true,true);
        juce::StringArray names;
        for(auto& f:t->fx)names.add(f.bypass?"("+f.type+")":f.type);
        auto dest=byId(h,t->output);
        text(g,inserts,names.isEmpty()?String("Dry"):names.joinIntoString("  >  "),13,oled,Justification::centredLeft,false,true);
        auto outs=r.removeFromTop(21);
        text(g,outs.removeFromLeft(38),"OUT",12,dim,Justification::centredLeft,true,true);
        text(g,outs,dest?dest->name:"Master",13,oled,Justification::centredLeft,false,true);
        if(r.getHeight()>23){
            auto sendDest=byId(h,t->sendTo);
            auto aux=r.removeFromTop(23);
            text(g,aux.removeFromLeft(38),"AUX",12,dim,Justification::centredLeft,true,true);
            text(g,aux,sendDest?sendDest->name+"   "+db(t->send)+" dB":"Off",13,oled,Justification::centredLeft,false,true);
        }
    }
};
}
std::unique_ptr<Panel> mixerPanel(Host& h){return std::make_unique<Mixer>(h);}
}
