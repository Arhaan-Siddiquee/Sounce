#pragma once
#include "Host.h"
namespace sounce {
void browseLibrary(Host&, juce::PropertiesFile&, std::function<void(juce::File)>, juce::AudioDeviceManager*);
}
