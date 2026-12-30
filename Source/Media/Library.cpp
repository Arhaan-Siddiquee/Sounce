#include "Library.h"
#include "DesignSystem/Hardware.h"
#include <map>
#include <mutex>
namespace sounce {
namespace {
using namespace juce;
using ui::Key;
using ui::Rect;
using ui::text;

File startingFolder(PropertiesFile& prefs) {
    const auto saved=prefs.getValue("libraryRoot");
    if(File::isAbsolutePath(saved) && File(saved).isDirectory())return File(saved);
    auto music=File::getSpecialLocation(File::userMusicDirectory);
    return music.isDirectory()?music:File::getSpecialLocation(File::userHomeDirectory);
}

// The file list checks filters on a worker thread. Keep the query independent of GUI lifetime.
class SampleFilter final : public FileFilter {
    mutable std::mutex lock;
    String query;
    std::map<String,String> tags;
public:
    explicit SampleFilter(PropertiesFile& prefs):FileFilter("Supported audio and MIDI") {
        if(auto xml=prefs.getXmlValue("libraryTags"))
            for(auto* item:xml->getChildIterator())tags[item->getStringAttribute("path")]=item->getStringAttribute("value");
    }
    bool isFileSuitable(const File& f)const override {
        if(!f.hasFileExtension("wav;wave;aif;aiff;aifc;flac;mp3;ogg;mid;midi"))return false;
        std::lock_guard guard(lock);
        if(query.isEmpty()||f.getFileName().containsIgnoreCase(query))return true;
        auto i=tags.find(f.getFullPathName());
        return i!=tags.end() && i->second.containsIgnoreCase(query);
    }
    bool isDirectorySuitable(const File&)const override{return true;}
    void search(String s){std::lock_guard guard(lock);query=s.trim();}
    String getTag(const File& f){
        std::lock_guard guard(lock);
        auto i=tags.find(f.getFullPathName());return i!=tags.end()?i->second:String();
    }
    void setTag(const File& f,String s){
        std::lock_guard guard(lock);
        if(s.trim().isEmpty())tags.erase(f.getFullPathName());
        else tags[f.getFullPathName()]=s.trim();
    }
    void save(PropertiesFile& prefs){
        XmlElement xml("tags");
        for(auto& [path,tag]:tags){
            auto* item=xml.createNewChildElement("tag");item->setAttribute("path",path);item->setAttribute("value",tag);
        }
        prefs.setValue("libraryTags",&xml);
    }
};

struct Library final : Component, private FileBrowserListener, private Timer, private ChangeListener {
    PropertiesFile& prefs;
    AudioDeviceManager* devices;
    SampleFilter filter;
    FileBrowserComponent files;
    AudioFormatManager formats;
    AudioThumbnailCache cache{8};
    AudioThumbnail wave{512,formats,cache};
    TimeSliceThread stream{"Sounce preview read-ahead"};
    ThreadPool loader{1};
    AudioTransportSource transport;
    AudioSourcePlayer player;
    std::shared_ptr<AudioFormatReaderSource> reader;
    TextEditor search,tags;
    Key play,stop,use,bookmark,locations,pin,close;
    File selected,chosen;
    String metadata;
    StringArray favorites;
    int request=0;
    bool attached=false;
    std::atomic<int> latest{0};

    Library(PropertiesFile& props,AudioDeviceManager* manager):
        prefs(props),devices(manager),filter(props),
        files(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::filenameBoxIsReadOnly,
              startingFolder(prefs),&filter,nullptr) {
        formats.registerBasicFormats();
        stream.startThread();
        if(auto xml=prefs.getXmlValue("libraryFavorites"))
            for(auto* f:xml->getChildIterator())favorites.addIfNotAlreadyThere(f->getStringAttribute("path"));
        files.setFilenameBoxLabel("File");
        files.addListener(this);wave.addChangeListener(this);addAndMakeVisible(files);
        for(auto* edit:{&search,&tags}){
            edit->setColour(TextEditor::backgroundColourId,ui::black);
            edit->setColour(TextEditor::textColourId,ui::white);
            edit->setColour(TextEditor::focusedOutlineColourId,ui::cyan);
            edit->setFont(Font(FontOptions(15.f)));
            addAndMakeVisible(*edit);
        }
        search.setTextToShowWhenEmpty("Search this folder by name or tag",ui::dim);
        search.onTextChange=[this]{filter.search(search.getText());files.refresh();};
        tags.setTextToShowWhenEmpty("Tags for this file",ui::dim);
        tags.onTextChange=[this]{if(selected!=File())filter.setTag(selected,tags.getText());};
        play.bind(*this,"PLAY",[this]{preview();},"Play or pause the selected file",ui::amber);
        stop.bind(*this,"STOP",[this]{transport.stop();transport.setPosition(0);repaint();},"Rewind preview");
        bookmark.bind(*this,"FAVORITE",[this]{if(selected!=File())toggle(selected);},"Favorite this recording",ui::amber);
        locations.bind(*this,"FAVORITES",[this]{openFavorite();},"Browse favorite files and folders");
        pin.bind(*this,"PIN FOLDER",[this]{toggle(files.getRoot());},"Save or remove this folder",ui::cyan);
        use.bind(*this,"IMPORT",[this]{accept();},"Import into your project",ui::cyan);
        close.bind(*this,"CLOSE",[this]{dismiss();},"Return without importing");
        if(devices && devices->getCurrentAudioDevice()){
            transport.setGain(.45f);
            player.setSource(&transport);devices->addAudioCallback(&player);attached=true;
        }
        setSize(866,574);
        controls();startTimerHz(20);
    }
    ~Library()override{
        stopTimer();wave.removeChangeListener(this);files.removeListener(this);
        ++latest;
        if(attached)devices->removeAudioCallback(&player);
        player.setSource(nullptr);
        transport.setSource(nullptr);reader.reset();
        stream.stopThread(3000);loader.removeAllJobs(true,-1);
        prefs.setValue("libraryRoot",files.getRoot().getFullPathName());
        XmlElement xml("favorites");
        for(auto& path:favorites)xml.createNewChildElement("item")->setAttribute("path",path);
        prefs.setValue("libraryFavorites",&xml);filter.save(prefs);
    }
    void dismiss(){if(auto* d=findParentComponentOfClass<DialogWindow>())d->exitModalState();}
    void accept(){
        if(selected.existsAsFile() && (reader||selected.hasFileExtension("mid;midi"))){chosen=selected;dismiss();}
    }
    void controls(){
        bool file=selected!=File();
        bool ready=reader!=nullptr && attached;
        play.setEnabled(ready);stop.setEnabled(ready);
        tags.setEnabled(file);bookmark.setEnabled(file);
        bookmark.latch(file&&favorites.contains(selected.getFullPathName()));
        pin.latch(favorites.contains(files.getRoot().getFullPathName()));
        use.setEnabled(file && (reader||selected.hasFileExtension("mid;midi")));
        locations.setEnabled(!favorites.isEmpty());
        repaint();
    }
    void toggle(const File& f){
        auto name=f.getFullPathName();
        if(favorites.contains(name))favorites.removeString(name);else favorites.add(name);
        controls();
    }
    void openFavorite(){
        PopupMenu menu,remove;
        for(int i=0;i<favorites.size();++i){
            auto label=favorites[i];menu.addItem(i+1,label);
            remove.addItem(i+favorites.size()+1,label);
        }
        menu.addSeparator();menu.addSubMenu("Remove favorite",remove);
        ui::menu(locations,menu,[this](int id){
            if(id>favorites.size()){favorites.remove(id-favorites.size()-1);controls();return;}
            File f(favorites[id-1]);
            if(!f.exists()){metadata="Favorite unavailable. Check the drive or remove it.";repaint();return;}
            search.setText("",false);filter.search({});
            files.deselectAllFiles();files.setRoot(f.isDirectory()?f:f.getParentDirectory());files.refresh();
            if(f.existsAsFile())files.setFileName(f.getFileName());
        });
    }
    void selectionChanged()override{select(files.getSelectedFile(0));}
    void browserRootChanged(const File&)override{select({});controls();}
    void fileClicked(const File& f,const MouseEvent&)override{if(f.existsAsFile())select(f);}
    void fileDoubleClicked(const File& f)override{
        if(f.existsAsFile()&&filter.isFileSuitable(f)){chosen=f;dismiss();}
    }
    void select(const File& f){
        if(f==selected)return;
        transport.stop();transport.setSource(nullptr);reader.reset();wave.clear();
        ++request;latest=request;
        selected=f.existsAsFile()&&filter.isFileSuitable(f)?f:File();
        tags.setText(filter.getTag(selected),false);metadata.clear();controls();
        if(selected==File())return;
        if(f.hasFileExtension("mid;midi")){
            metadata="Standard MIDI  /  "+File::descriptionOfSizeInBytes(f.getSize())+"  /  Import to edit notes";
            return;
        }
        metadata="Reading file...";
        loader.addJob([this,f,id=request,safe=SafePointer<Library>(this)]{
            if(latest!=id)return;
            std::unique_ptr<AudioFormatReader> source(formats.createReaderFor(f));
            String details="Unavailable or unsupported audio";
            std::shared_ptr<AudioFormatReaderSource> audio;
            if(source && source->sampleRate>0 && source->lengthInSamples>0 && source->numChannels>0){
                details=source->getFormatName()+"  /  "+String(source->numChannels)+" ch  /  "
                    +String(source->sampleRate/1000,1)+" kHz  /  "+String(source->bitsPerSample)+" bit  /  "
                    +String(source->lengthInSamples/source->sampleRate,2)+" s  /  "+File::descriptionOfSizeInBytes(f.getSize());
                audio=std::make_shared<AudioFormatReaderSource>(source.release(),true);
            }
            if(latest!=id)return;
            MessageManager::callAsync([safe,audio,details,id,f]{
                if(!safe||safe->request!=id)return;
                auto& panel=*safe;
                panel.reader=audio;panel.metadata=details;
                if(audio){
                    if(panel.attached)
                        panel.transport.setSource(audio.get(),32768,&panel.stream,audio->getAudioFormatReader()->sampleRate,2);
                    panel.wave.setSource(new FileInputSource(f));
                }
                panel.controls();
            });
        });
    }
    void preview(){
        if(!reader||!attached)return;
        if(transport.isPlaying())transport.stop();
        else{
            if(transport.hasStreamFinished())transport.setPosition(0);
            transport.start();
        }
    }
    Rect region() const{return {17,getHeight()-186,getWidth()-34,100};}
    void mouseDown(const MouseEvent& e)override{
        if(reader&&attached&&region().contains(e.getPosition())){
            transport.setPosition((e.x-region().getX())*transport.getLengthInSeconds()/region().getWidth());
            repaint(region());
        }
    }
    void timerCallback()override{
        if(play.active!=transport.isPlaying()){
            play.latch(transport.isPlaying());play.setButtonText(play.active?"PAUSE":"PLAY");repaint(region());
        }
        if(transport.isPlaying())repaint(region());
    }
    void changeListenerCallback(ChangeBroadcaster*)override{repaint(region());}
    void resized()override{
        int w=getWidth(),height=getHeight();
        locations.setBounds(14,11,115,33);pin.setBounds(130,11,116,33);
        search.setBounds(255,13,w-270,28);
        files.setBounds(13,52,w-26,height-275);
        tags.setBounds(16,height-77,w-171,27);bookmark.setBounds(w-149,height-81,133,33);
        play.setBounds(14,height-43,92,33);stop.setBounds(107,height-43,92,33);
        use.setBounds(w-136,height-43,122,33);close.setBounds(w-249,height-43,112,33);
    }
    void paint(Graphics& g) override{
        g.fillAll(ui::plate);
        auto r=region();
        text(g,{18,r.getY()-32,getWidth()-36,30},selected==File()?"Select a recording or MIDI file":selected.getFileName(),15,ui::white,Justification::centredLeft,true);
        ui::recessed(g,r);r.reduce(8,5);
        text(g,r.removeFromTop(21),metadata,13,ui::oled,Justification::centredLeft,false,true);
        if(reader&&wave.getTotalLength()>0){
            g.setColour(ui::oled);wave.drawChannels(g,r,0,wave.getTotalLength(),1);
            if(attached){
                auto t=transport.getCurrentPosition()/wave.getTotalLength();
                g.setColour(ui::amber);g.fillRect(r.getX()+roundToInt(t*r.getWidth()),r.getY(),2,r.getHeight());
            }
        }
        text(g,{206,getHeight()-42,getWidth()-458,30},attached?"Click the waveform to seek. Double-click a file to import.":"Enable audio to audition recordings.",13,ui::dim);
    }
};
}
void browseLibrary(Host& host,juce::PropertiesFile& prefs,std::function<void(juce::File)> load,juce::AudioDeviceManager* devices){
    if(host.status().recording){host.guide("LIBRARY","RECORDING","Stop recording before auditioning a file.");return;}
    juce::File selected;
    {
        Library library(prefs,devices);
        juce::DialogWindow::LaunchOptions options;
        options.dialogTitle="Sounce   /   Media library";
        options.dialogBackgroundColour=ui::plate;
        options.escapeKeyTriggersCloseButton=true;options.resizable=false;
        options.content.setNonOwned(&library);
        options.runModal();
        selected=library.chosen;
    }
    if(selected!=juce::File())load(selected);
}
}
