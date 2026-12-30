#include "UI/Sections.h"
namespace sounce::ui {
namespace {
struct Journey {
    const char *title,*start,*next,*finish;
    int scene;
    Kind track;
    int editor;
};
constexpr Journey paths[]{
    {"MAKE A BEAT","Choose a drum track or create one.","Open Steps. Add a kick, a snare and offbeat hats.","Press Play. Try the Heat circuit for extra punch.",1,Kind::Drums,2},
    {"RECORD VOCALS","Set your input in Audio. Connect headphones.","Select an audio track, arm it, then press Record.","Stop to add the take. Open Chains for vocal cleanup.",11,Kind::Audio,0},
    {"MAKE LO-FI","Load the Lo-Fi template or choose a synth.","Open Piano and add a few short chords.","Press Play. Choose Heat and turn up drive slowly.",0,Kind::Synth,1},
    {"ELECTRONIC","Create a drum track or load House.","Open Steps. Add kicks on steps 1, 5, 9 and 13.","Play the loop, then add a synth for the bass.",6,Kind::Drums,2},
    {"AMBIENT","Choose a synth and open Instrument.","Raise release. Draw long notes in Piano.","Open FX and insert a reverb. Blend it in slowly.",8,Kind::Synth,3},
    {"PODCAST","Set your input in Audio. Connect headphones.","Arm an audio track. Record, speak and press Stop.","Open Chains for voice processing before export.",12,Kind::Audio,0},
    {"MIX A SONG","Import a recording or open an existing project.","Play the arrangement. Adjust one level at a time.","Keep the master out of the red, then export.",14,Kind::Audio,0}
};
struct Flow : Panel {
    Host& h;
    int journey=0;
    std::array<Key,std::size(paths)> pathsKeys;
    Key start,quick,edit,help,all;
    explicit Flow(Host& host):h(host){
        for(int i=0;i<(int)pathsKeys.size();i++)
            pathsKeys[i].bind(*this,paths[i].title,[this,i]{journey=i;refresh();});
        start.bind(*this,"",[this]{h.action(Action::Template,paths[journey].scene);},"Start a project from the suggested template",cyan);
        quick.bind(*this,"",[this]{h.action(Action::AddTrack,(int)paths[journey].track);},"Add the recommended channel to this project",cyan);
        edit.bind(*this,"",[this]{h.editor(paths[journey].editor);},"Switch to the recommended editor");
        help.bind(*this,"CHAINS",[this]{h.action(Action::Helpers);},"Choose a starting signal chain");
        all.bind(*this,"TEMPLATES",[this]{
            PopupMenu m;int id=0;for(auto s:templates())m.addItem(++id,s);
            menu(all,m,[this](int i){h.action(Action::Template,i-1);});
        },"Browse all starter projects");
    }
    void refresh() override{
        auto p=paths[journey];
        for(int i=0;i<(int)pathsKeys.size();i++)pathsKeys[i].latch(i==journey);
        start.setButtonText("LOAD  "+templates()[p.scene].toUpperCase());
        quick.setButtonText("+  "+kindName(p.track).toUpperCase());
        edit.setButtonText(p.editor==1?"PIANO":p.editor==2?"STEPS":p.editor==3?"INSTRUMENT":"MIXER");
        repaint();
    }
    void resized() override{
        int n=(getWidth()-20)/7;
        for(int i=0;i<7;i++)pathsKeys[i].setBounds(10+i*n,6,n,31);
        int y=getHeight()-42,x=(getWidth()-816)/2;
        start.setBounds(x,y,215,32);all.setBounds(x+216,y,144,32);quick.setBounds(x+380,y,140,32);
        edit.setBounds(x+521,y,140,32);help.setBounds(x+662,y,154,32);
    }
    void paint(Graphics& g) override{
        gradient(g,getLocalBounds(),plate,bg);
        Rect r=getLocalBounds().reduced(14,44);
        recessed(g,r);r.reduce(10,9);
        auto p=paths[journey];int third=r.getWidth()/3;
        int i=0;for(String line:{p.start,p.next,p.finish}){
            auto part=r.removeFromLeft(third).reduced(14,0);
            text(g,part.removeFromTop(25),String(++i).paddedLeft('0',2),17,oled,Justification::centredLeft,true,true);
            g.setFont(Font(juce::FontOptions(16.f)));g.drawFittedText(line,part,Justification::centredLeft,3);
        }
    }
};
}
std::unique_ptr<Panel> flowPanel(Host& h){return std::make_unique<Flow>(h);}
}
