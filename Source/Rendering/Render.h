#pragma once
#include "Project/Storage.h"
namespace sounce {
struct RenderOptions {
    int hz=48000,bits=24,channels=2;
    bool flac=false,normalise=false,dither=false;
    Frame start=0,end=0,tail=0;
};
struct Analysis {float peak=0,rms=0;double lufs=-100;String summary()const;};
Analysis render(Project, File, RenderOptions, std::function<bool(float)> progress={});
}
