#include "Sections.h"
#include "Oled.h"
namespace sounce::ui {
namespace {
struct Studio : Panel, private juce::Timer {
    Host& h;
    Panel& timeline;
    Panel& midi;
    Panel& automation;
    std::unique_ptr<Panel> mixer,rack,flow;
    Oled display;
    Key power,settings,file,save,open,audioImport,render,undo,redo,home,play,stop,record,loop,click,tap,signature,library,actions;
    Key flowKey,heatKey,fxKey,modKey,presets,plugins,tools,help;
    std::array<Key,4> pages;
    Dial tempo,level,pan,main;
    int page=0,lastStudio=0;
    int consoleBottom=175,divider=465;
    juce::Image finish;
    Status previous;
    int refreshTicks=0;
    Studio(Host& host,Panel& arrangement,Panel& notes,Panel& lanes):
        h(host),timeline(arrangement),midi(notes),automation(lanes),mixer(mixerPanel(h)),rack(rackPanel(h)),flow(flowPanel(h)),display(h){
        setOpaque(true);
        for(auto p:{&timeline,&midi,&automation,mixer.get(),rack.get(),flow.get()})addChildComponent(*p);
        addAndMakeVisible(timeline);addAndMakeVisible(display);
        auto act=[this](Action a){return [this,a]{h.action(a);};};
        power.bind(*this,"",act(Action::Power),"Audio engine power",cyan,Key::Power);
        settings.bind(*this,"AUDIO",act(Action::Settings),"Audio and MIDI devices");
        file.bind(*this,"FILE",[this]{projectMenu();},"Project menu");
        save.bind(*this,"SAVE",act(Action::Save),"Save project   Ctrl+S",cyan);
        open.bind(*this,"OPEN",act(Action::Open),"Open project   Ctrl+O",cyan);
        audioImport.bind(*this,"IMPORT",act(Action::Import),"Import audio");
        render.bind(*this,"EXPORT",act(Action::Export),"Render audio");
        undo.bind(*this,"",act(Action::Undo),"Undo   Ctrl+Z",amber,Key::Undo);
        redo.bind(*this,"",act(Action::Redo),"Redo   Ctrl+Y",amber,Key::Redo);
        home.bind(*this,"|<",act(Action::Home),"Return to start   Home");
        play.bind(*this,"",act(Action::PlayPause),"Play / Pause   Space",amber,Key::Start);
        stop.bind(*this,"",act(Action::Stop),"Stop",white,Key::Stop);
        record.bind(*this,"",act(Action::Record),"Record   R",red,Key::Rec);
        loop.bind(*this,"LOOP",[this]{change(h,[this]{h.project().loop=!h.project().loop;});},"Loop the timeline range");
        click.bind(*this,"CLICK",[this]{change(h,[this]{h.project().click=!h.project().click;});},"Metronome");
        tap.bind(*this,"TAP",act(Action::Tap),"Tap tempo");
        signature.bind(*this,"4/4",[this]{meterMenu();},"Time signature");
        library.bind(*this,"LIBRARY",act(Action::Library),"Browse audio files");
        actions.bind(*this,"ACTIONS",act(Action::Actions),"Search actions and shortcuts");
        flowKey.bind(*this,"FLOW",[this]{showPage(page==7?lastStudio:7);},"Switch between guided Flow and Studio");
        heatKey.bind(*this,"HEAT",[this]{showPage(6);},"Drive and saturation");
        fxKey.bind(*this,"FX",[this]{showPage(4);},"Channel effects chain");
        modKey.bind(*this,"MOD",[this]{showPage(5);},"Automation lanes");
        const String names[]={"MIXER","PIANO ROLL","STEPS","INSTRUMENT"};
        for(int i=0;i<4;i++)pages[i].bind(*this,names[i],[this,i]{showPage(i);},names[i],cyan);
        presets.bind(*this,"PRESETS",act(Action::Presets),"Instrument and chain presets");
        plugins.bind(*this,"VST3",act(Action::PluginMenu),"External plug-ins");
        tools.bind(*this,"TOOLS",[this]{toolsMenu();},"Tools and settings");
        help.bind(*this,"HELP",act(Action::Help),"User guide");
        tempo.bind(*this,h,{"TEMPO","BPM","Drag to change speed. Shift-drag for small changes.",30,300,120},
            [this]{return (float)h.project().bpm;},[this](float v){h.project().bpm=std::round(v*10)/10;});
        level.bind(*this,h,gainParam(),[this]{return h.track()?h.track()->gain:0.f;},[this](float v){if(auto t=h.track())t->gain=v;},cyan);
        pan.bind(*this,h,panParam(),[this]{return h.track()?h.track()->pan:0.f;},[this](float v){if(auto t=h.track())t->pan=v;},cyan);
        main.bind(*this,h,gainParam("MASTER"),[this]{return h.project().master;},[this](float v){h.project().master=v;});
        showPage(0);startTimerHz(24);
    }
    void projectMenu(){
        PopupMenu m;
        auto item=[&](Action a,String name){m.addItem(1+(int)a,name);};
        item(Action::New,"New project");item(Action::Open,"Open project...");item(Action::Recent,"Recent projects");
        PopupMenu sub;int i=0;for(auto s:templates())sub.addItem(100+(i++),s);m.addSubMenu("New from template",sub);
        m.addSeparator();item(Action::Save,"Save");item(Action::SaveAs,"Save as...");item(Action::Archive,"Archive project...");
        item(Action::Recover,"Recover autosave");item(Action::Relink,"Relink media...");
        m.addSeparator();item(Action::Import,"Import audio...");item(Action::ImportMidi,"Import MIDI...");
        item(Action::Export,"Render audio...");item(Action::ExportMidi,"Export MIDI...");
        menu(file,m,[this](int id){if(id>=100)h.action(Action::Template,id-100);else h.action((Action)(id-1));});
    }
    void toolsMenu(){
        PopupMenu m;
        auto item=[&](Action a,String name){m.addItem(1+(int)a,name);};
        item(Action::Preferences,"Preferences");item(Action::Settings,"Audio and MIDI devices");
        item(Action::Learn,"MIDI Learn");item(Action::Helpers,"Audio processing helpers");
        item(Action::Guides,"Workflow guides");item(Action::TrackMenu,"Selected track");item(Action::ClipMenu,"Selected clip");
        menu(tools,m,[this](int id){h.action((Action)(id-1));});
    }
    void meterMenu(){
        PopupMenu m;
        for(int d:{2,4,8,16}){
            PopupMenu sub;
            for(int n=1;n<=16;n++)sub.addItem(d*100+n,String(n)+"/"+String(d),true,h.project().beats==n&&h.project().denominator==d);
            m.addSubMenu("Beats in "+String(d),sub);
        }
        menu(signature,m,[this](int i){change(h,[this,i]{h.project().beats=i%100;h.project().denominator=i/100;});});
    }
    void showPage(int p) override{
        if(p<0||p>7)return;
        page=p;if(page!=7)lastStudio=page;
        mixer->setVisible(page==0);
        midi.setVisible(page>=1&&page<=3);
        automation.setVisible(page==5);rack->setVisible(page==4||page==6);
        flow->setVisible(page==7);
        if(midi.isVisible())midi.showPage(page);
        if(rack->isVisible())rack->showPage(page);
        refresh();
    }
    void guidance(String n,String v,String guide) override{display.guidance(n,v,guide);}
    void refresh() override{
        auto& project=h.project();auto t=h.track();
        for(auto k:{&level,&pan})k->setEnabled(t!=nullptr);
        auto automated=[&](String target){
            return t&&std::any_of(t->lanes.begin(),t->lanes.end(),[&](auto& lane){return lane.target==target&&!lane.points.empty();});
        };
        level.automation=automated("gain");pan.automation=automated("pan");
        loop.latch(project.loop);click.latch(project.click);
        signature.setButtonText(String(project.beats)+"/"+String(project.denominator));
        flowKey.latch(page==7);heatKey.latch(page==6);fxKey.latch(page==4);modKey.latch(page==5);
        for(int i=0;i<4;i++)pages[i].latch(page==i);
        for(auto p:{&timeline,&midi,&automation,mixer.get(),rack.get(),flow.get()})if(p->isVisible())p->refresh();
        repaint();
    }
    void timerCallback() override{
        if(!isShowing())return;
        auto s=h.status();
        if(s.playing!=previous.playing){
            play.icon=s.playing?Key::Pause:Key::Start;play.latch(s.playing);
        }
        record.latch(s.recording);power.latch(s.power);save.latch(s.dirty);
        if(s.playing||s.recording||s.position!=previous.position||s.scope!=previous.scope||refreshTicks%8==0)display.repaint();
        if(refreshTicks++%6==0 || s.midiIn!=previous.midiIn || s.midiOut!=previous.midiOut){
            repaint(0,0,getWidth()-100,27);repaint(0,getHeight()-22,getWidth(),22);
        }
        previous=std::move(s);
    }
    void resized() override{
        int w=getWidth(),height=getHeight();
        consoleBottom=juce::jlimit(175,204,height/5+27);
        int dockHeight=juce::jlimit(214,312,(height-30)*31/100);
        divider=height-23-dockHeight-38;
        timeline.setBounds(12,consoleBottom,w-24,divider-consoleBottom);
        for(auto p:{&midi,&automation,mixer.get(),rack.get(),flow.get()})p->setBounds(12,divider+38,w-24,dockHeight);
        settings.setBounds(w-110,0,68,27);power.setBounds(w-41,0,32,27);
        int consoleHeight=consoleBottom-76,brand=juce::jlimit(248,330,w*23/100),dials=juce::jlimit(342,485,w/3);
        display.setBounds(brand+12,33,w-brand-dials-41,consoleHeight-5);
        auto mode=Rect(24,consoleBottom-85,brand-26,35);int modeW=mode.getWidth()/4;
        for(auto k:{&flowKey,&heatKey,&fxKey,&modKey})k->setBounds(mode.removeFromLeft(modeW));
        auto d=Rect(w-dials-20,32,dials,consoleHeight-3);
        for(auto k:{&tempo,&level,&pan,&main})k->setBounds(d.removeFromLeft(dials/4));
        auto line=Rect(16,consoleBottom-41,w-32,35);
        auto place=[&](Key& key,int start,int end){
            key.setBounds(line.getX()+line.getWidth()*start/1000,line.getY(),line.getWidth()*end/1000-line.getWidth()*start/1000,line.getHeight());
        };
        place(file,0,50);place(open,50,104);place(save,104,161);place(audioImport,168,239);place(render,242,310);
        place(undo,324,357);place(redo,357,390);place(home,411,447);place(play,447,492);
        place(stop,492,537);place(record,537,582);place(loop,589,645);place(click,645,701);place(tap,701,745);
        place(signature,745,794);place(library,837,912);place(actions,912,1000);
        auto nav=Rect(16,divider+3,w-32,32);
        for(auto& k:pages)k.setBounds(nav.removeFromLeft(juce::jlimit(94,126,w/11)));
        for(auto k:{&help,&tools,&plugins,&presets})k->setBounds(nav.removeFromRight(juce::jlimit(77,101,w/14)));
        if(finish.isValid())return;
        finish=juce::Image(juce::Image::RGB,512,256,true);
        juce::Random rng(6581);
        for(int y=0;y<finish.getHeight();++y){
            int row=rng.nextInt(3)-1;
            for(int x=0;x<finish.getWidth();++x){
                int c=40+row+rng.nextInt(4)-2;
                finish.setPixelAt(x,y,Colour::fromRGB((juce::uint8)c,(juce::uint8)(c+1),(juce::uint8)(c+4)));
            }
        }
    }
    void statusStrip(Graphics& g,const Status& s){
        auto w=getWidth();int x=14;
        auto section=[&](String label,String value,int width,Colour c=white){
            auto r=Rect(x,2,width-5,23);x+=width;
            int n=label.length()*7+7;
            text(g,r.removeFromLeft(n),label,11.5f,dim,Justification::centredLeft,true);
            text(g,r,value,12.5f,c,Justification::centredLeft,false,true);
        };
        led(g,x,13,cyan,s.power);x+=11;
        auto variableSpace=w-110-x-555;
        section("I/O",s.device.isEmpty()?"OFFLINE":s.device,variableSpace*40/100,s.power?cyan:dim);
        section("IN",s.input.isEmpty()?"-":s.input,variableSpace*28/100);
        section("OUT",s.output.isEmpty()?"-":s.output,variableSpace*32/100);
        section("RATE",s.hz>0?String(s.hz/1000,1)+" kHz":"-",116);
        section("BUF",s.block>0?String(s.block):"-",79);
        text(g,{x,1,54,24},"MIDI",12,dim,Justification::centredLeft,true);
        led(g,x+40,13,amber,s.midiIn);led(g,x+53,13,cyan,s.midiOut);x+=73;
        section("CPU",String(s.cpu*100,1)+"%",92,s.cpu>.8f?red:white);
        section("RAM",s.memoryMB>0?String(juce::roundToInt(s.memoryMB))+" MB":"-",106);
        text(g,{x,1,82,24},s.dirty?"MODIFIED":"SAVED",11.5f,s.dirty?amber:dim,Justification::centred,true);
    }
    void paint(Graphics& g) override{
        g.fillAll(bg);
        if(finish.isValid()){g.setTiledImageFill(finish,0,0,1);g.fillRect(getLocalBounds());}
        int w=getWidth();
        g.setColour(black);g.fillRect(0,0,w,28);g.fillRect(0,getHeight()-22,w,22);
        auto s=h.status();
        statusStrip(g,s);
        g.setColour(white.withAlpha(.1f));g.fillRect(0,28,w,1);
        auto top=Rect(25,32,display.getX()-44,consoleBottom-120);
        int cx=top.getCentreX()-100,cy=top.getCentreY();
        // Offset machined bars form an original S monogram.
        g.setColour(white);
        for(int i=0;i<3;i++){
            float x=(float)cx+(i==1?0:4),y=cy-14.f+i*10;
            juce::Path p;p.startNewSubPath(x+5,y);p.lineTo(x+34,y);p.lineTo(x+29,y+6);p.lineTo(x,y+6);p.closeSubPath();g.fillPath(p);
        }
        g.setFont(Font(juce::FontOptions(34.f,Font::bold).withKerningFactor(.06f)));
        g.drawFittedText("SOUNCE",{cx+46,cy-24,169,48},Justification::centredLeft,1);
        screw(g,11,41);screw(g,w-12,41);
        g.setColour(black);g.fillRect(12,consoleBottom-46,w-24,1);
        g.fillRect(10,consoleBottom-2,w-20,2);g.fillRect(10,divider,w-20,2);
        g.fillRect(10,divider+35,w-20,2);
        Rect title(pages.back().getRight()+6,divider+2,presets.getX()-pages.back().getRight()-12,32);
        auto selected=h.track();String context=selected?selected->name:"No track selected";
        String names[]={"MIXER","PIANO","SEQ","SYNTH","FX","AUTOMATION","HEAT","FLOW"};
        text(g,title,page==7?"FLOW    /    CHOOSE A WORKFLOW":"STUDIO    /    "+names[page]+"    /    "+context.toUpperCase(),12,selected?Colour(selected->colour):dim,Justification::centred,true);
        auto footer=Rect(12,getHeight()-22,w-24,22);
        text(g,footer.removeFromRight(195),String(s.xruns)+" XRUN   /   "+String((juce::int64)s.position)+" FR",11.5f,s.xruns?red:dim,Justification::centredRight,false,true);
        text(g,footer,s.message.isNotEmpty()?s.message:"Space  Play / pause     R  Record     S  Split     Ctrl + wheel  Zoom     Shift + drag  Fine control",12.5f,dim,Justification::centredLeft);
    }
};
}
}
namespace sounce {
std::unique_ptr<Panel> makeStudio(Host& h,Panel& timeline,Panel& midi,Panel& automation){
    return std::make_unique<ui::Studio>(h,timeline,midi,automation);
}
}
