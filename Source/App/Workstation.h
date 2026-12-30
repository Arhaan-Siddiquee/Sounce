#pragma once
#include "Engine.h"
#include "Plugins/HostVST.h"
#include "Timeline/Timeline.h"
#include "Rendering/Render.h"
namespace sounce {
struct Command {Action action;String title,key;};
class Workstation final:public juce::Component, public Host, public juce::FileDragAndDropTarget,
                         private juce::Timer,private juce::MidiInputCallback {
public:
    explicit Workstation(bool testing=false);
    ~Workstation()override;
    bool mayClose();
    void resized() override;
    bool keyPressed(const juce::KeyPress&)override;
    bool isInterestedInFileDrag(const juce::StringArray&)override{return true;}
    void filesDropped(const juce::StringArray&,int,int)override;
    Project& project()override{return session;}
    int selectedTrack()const override{return ti;}
    int selectedClip()const override{return ci;}
    void select(int,int=-1)override;
    void beginEdit()override;
    void changed()override;
    void action(Action,int=0)override;
    Status status()const override;
    void seek(Frame f)override{engine.seek(f);timeline.repaint();}
    void midi(juce::MidiMessage)override;
    void guide(String,String,String)override;
    void editor(int page)override{studio->showPage(page);}
    void setSession(Project,File file={},bool dirty=false);
    void addMedia(Media,int mode=-2,int dest=-1);
    void checkGui(File);
private:
    void timerCallback()override;
    void handleIncomingMidiMessage(juce::MidiInput*,const juce::MidiMessage&)override;
    void rebuild();
    void alert(String);
    void load(File,bool recover=false);
    void remember(File);
    bool save(bool as);
    void loadAudio(File,int mode=-2);
    void chooseExport();
    void showDevice();
    void preferences();
    void trackMenu(bool add);
    void clipMenu(bool ruler);
    void helpers();
    void presets();
    void library();
    void pluginMenu();
    void commandMenu();
    void midiEvent(juce::MidiMessage,bool incoming);
    void startRecording();
    void stopRecording();
    void enable();
    void storeSettings();
    void recent();
    void relink();
    void guided();
    juce::String textInput(String caption,String question,String initial);
    File choose(String caption,String pattern,bool writing=false,String extension={});
    File dataDir,recovery,document;
    juce::PropertiesFile prefs;
    bool testMode=false, dirty=false,busy=false,physical=false,learning=false;
    bool midiRecording=false;
    int ti=-1,ci=-1,recordId=0,learnTarget=0;
    std::atomic<int> midiTrack{0};
    double inTime=0,outTime=0,lastTap=0,tempo=120,saveDue=0;
    float memory=0;
    String feedback;double feedbackUntil=0;
    int generation=0;
    std::vector<Command> commands;
    History history;
    Project session;
    Engine engine;
    Timeline timeline;
    std::unique_ptr<Panel> notes,automation,studio;
    std::unique_ptr<juce::TooltipWindow> tips;
    juce::ThreadPool io{1};
    juce::StringArray missing;
    std::optional<Track> compare;
    juce::CriticalSection inboxLock;
    std::vector<juce::MidiMessage> inbox;
    Clip performance;std::array<int,128> held{};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Workstation)
};
}
