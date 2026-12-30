#include <sstream>
#include "Workstation.h"
#include <iostream>
#include <fstream>
namespace sounce {
using namespace juce;
void acceptance();
class MainWindow final:public DocumentWindow {
public:
    explicit MainWindow(bool smoke):DocumentWindow("Sounce",Colour(0xff1c1d20),allButtons){
        setUsingNativeTitleBar(true);setResizable(true,false);setResizeLimits(940,630,8192,5120);
        auto* desk=new Workstation(smoke);
        setContentOwned(desk,true);
        if(auto* display=Desktop::getInstance().getDisplays().getPrimaryDisplay()){
            auto r=display->userBounds.toNearestInt();
            centreWithSize(std::min(1440,r.getWidth()-36),std::min(900,r.getHeight()-60));
        }else centreWithSize(1280,800);
        setVisible(true);desk->grabKeyboardFocus();
    }
    void closeButtonPressed()override{JUCEApplication::getInstance()->systemRequestedQuit();}
    Workstation& desk(){return *static_cast<Workstation*>(getContentComponent());}
};
class App final:public JUCEApplication,private Timer {
    std::unique_ptr<MainWindow> window;
    LookAndFeel_V4 skin;
public:
    const String getApplicationName()override{return "Sounce";}
    const String getApplicationVersion()override{return "0.1.0";}
    bool moreThanOneInstanceAllowed()override{return false;}
    void initialise(const String& args)override{
        skin.setColourScheme(LookAndFeel_V4::getDarkColourScheme());
        skin.setColour(TextButton::buttonOnColourId,Colour(0xff366969));
        skin.setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff366969));
        LookAndFeel::setDefaultLookAndFeel(&skin);
        try {
            if(args=="--self-test"||args=="--benchmark"||args=="--screenshots"){
                if(args=="--benchmark"){
                    std::ostringstream buffer;auto* prior=std::cout.rdbuf(buffer.rdbuf());
                    try{benchmarkAudio();}catch(...){std::cout.rdbuf(prior);throw;}
                    std::cout.rdbuf(prior);std::cout<<buffer.str();
                    File::getCurrentWorkingDirectory().getChildFile("benchmark.csv").replaceWithText(buffer.str());
                }else if(args=="--screenshots"){
                    Workstation w(true);w.checkGui(File::getCurrentWorkingDirectory());
                }else acceptance();
                std::cout<<"PASS "<<args<<std::endl;quit();return;
            }
            window=std::make_unique<MainWindow>(args=="--smoke");
            if(args=="--smoke")startTimer(900);
            else if(args.isNotEmpty())anotherInstanceStarted(args);
        }catch(const std::exception& e){
            std::cerr<<"Sounce failed: "<<e.what()<<std::endl;
            File::getCurrentWorkingDirectory().getChildFile("sounce-failure.log").replaceWithText(e.what());
            setApplicationReturnValue(1);quit();
        }
    }
    void timerCallback()override{stopTimer();if(!window||!window->isShowing()||!window->desk().isShowing())setApplicationReturnValue(2);quit();}
    void anotherInstanceStarted(const String& args)override{
        if(!window)return;window->toFront(true);auto path=args.trim().unquoted();
        if(File::isAbsolutePath(path)&&File(path).existsAsFile())window->desk().filesDropped({path},0,0);
    }
    void systemRequestedQuit()override{if(!window||window->desk().mayClose())quit();}
    void shutdown()override{window.reset();LookAndFeel::setDefaultLookAndFeel(nullptr);}
};
}
START_JUCE_APPLICATION(sounce::App)
