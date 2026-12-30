#include "HostVST.h"
namespace sounce {
using namespace juce;
Insert::Insert(String path,String state,double sampleRate,int block):frames(block),hz(sampleRate){
    require(File::isAbsolutePath(path)&&path.endsWithIgnoreCase(".vst3")&&File(path).exists(),"Select an installed VST3 bundle");
    AudioPluginFormatManager manager;
    manager.addFormat(std::make_unique<VST3PluginFormat>());
    OwnedArray<PluginDescription> descriptions;
    manager.getFormat(0)->findAllTypesForFile(descriptions,path);
    require(!descriptions.isEmpty(),"No compatible VST3 class found");
    String error;
    instance=manager.createPluginInstance(*descriptions[0],hz,frames,error);
    require(instance!=nullptr,"VST3 load failed "+error);
    instance->disableNonMainBuses();
    auto layout=instance->getBusesLayout();
    if(!layout.inputBuses.isEmpty())layout.inputBuses.getReference(0)=AudioChannelSet::stereo();
    if(!layout.outputBuses.isEmpty())layout.outputBuses.getReference(0)=AudioChannelSet::stereo();
    require(instance->setBusesLayout(layout)&&instance->getTotalNumInputChannels()<=2&&instance->getTotalNumOutputChannels()==2,"This insert requires stereo output");
    instance->setRateAndBufferSizeDetails(hz,frames);instance->prepareToPlay(hz,frames);
    if(state.isNotEmpty()){
        MemoryBlock buf;require(buf.fromBase64Encoding(state),"Invalid plug-in preset");
        instance->setStateInformation(buf.getData(),(int)buf.getSize());
    }
}
Insert::~Insert(){if(instance)instance->releaseResources();}
void Insert::process(AudioBuffer<float>& audio,MidiBuffer& midi){
    if(audio.getNumSamples()>frames)return;
    const ScopedTryLock lock(instance->getCallbackLock());
    if(lock.isLocked()&&!instance->isSuspended())instance->processBlock(audio,midi);
}
String Insert::snapshot(){
    MemoryBlock b;const ScopedLock lock(instance->getCallbackLock());instance->getStateInformation(b);return b.toBase64Encoding();
}
std::unique_ptr<AudioProcessorEditor> Insert::editor(bool generic){
    if(!generic&&instance->hasEditor())if(auto* e=instance->createEditorAndMakeActive())return std::unique_ptr<AudioProcessorEditor>(e);
    return std::make_unique<GenericAudioProcessorEditor>(*instance);
}
void snapshot(Project& p){for(auto& t:p.tracks)if(auto* live=insert(t))t.pluginState=live->snapshot();}
void cloneInserts(Project& p,double hz,int block){
    snapshot(p);
    for(auto& t:p.tracks)if(t.plugin)t.plugin=std::make_shared<Insert>(t.pluginPath,t.pluginState,hz,block);
}
}
