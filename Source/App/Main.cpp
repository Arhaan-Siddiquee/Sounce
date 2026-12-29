#include <juce_audio_utils/juce_audio_utils.h>
class App : public juce::JUCEApplication {
 public:
 const juce::String getApplicationName() override {return "Sounce";}
 const juce::String getApplicationVersion() override {return "0.1.0";}
 void initialise(const juce::String& args) override {
   if(args=="--self-test") {quit();return;}
   window=std::make_unique<juce::DocumentWindow>("Sounce",juce::Colour(0xff212123),7);
   window->centreWithSize(1300,820); window->setVisible(true);
 }
 void shutdown() override {window.reset();}
 std::unique_ptr<juce::DocumentWindow> window;
};
START_JUCE_APPLICATION(App)
