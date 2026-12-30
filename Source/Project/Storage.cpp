#include "Storage.h"
#include "Voices.h"
#include <set>
namespace sounce {
using namespace juce;
String kindName(Kind k){
    static const char* names[]={"Audio","Synth","Drums","Sampler","Bus","Return","Folder"};
    return names[std::clamp((int)k,0,6)];
}
Media decode(File file){
    AudioFormatManager formats; formats.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> r(formats.createReaderFor(file));
    require(r && r->sampleRate>=1000 && r->sampleRate<=768000 && r->lengthInSamples>0 && r->numChannels>0,"Cannot decode "+file.getFileName());
    require(r->lengthInSamples<=100000000,"Audio exceeds 100 million frames per file");
    auto sample=std::make_shared<Sample>();
    sample->file=file;sample->hz=r->sampleRate; sample->audio.setSize((int)std::min(2u,r->numChannels),(int)r->lengthInSamples);
    require(r->read(&sample->audio,0,(int)r->lengthInSamples,0,true,true),"Read failed");
    for(int ch=0;ch<sample->audio.getNumChannels();++ch){
        auto* data=sample->audio.getWritePointer(ch);
        for(int n=0;n<sample->audio.getNumSamples();++n) if(!std::isfinite(data[n]))data[n]=0;
    }
    return sample;
}
Clip audioClip(Media a,Frame start){
    Clip c;c.name=a->file.getFileNameWithoutExtension();c.sample=a;c.start=start;
    c.length=std::max<Frame>(1,std::llround(a->audio.getNumSamples()*rate/a->hz));return c;
}
namespace {
constexpr Frame limit=Frame(48000)*86400*7;
struct Codec {
    bool reading,portable;
    File folder;
    StringArray missing;
    std::map<String,Media> cache;
    std::map<String,String> copied;
    int64 total=0;
    template<class T> void field(var& obj, const char* key,T& x) {
        if(!reading){
            if constexpr(std::is_same_v<T,Frame>||std::is_same_v<T,uint32_t>)obj.getDynamicObject()->setProperty(key,(int64)x);
            else if constexpr(std::is_same_v<T,float>)obj.getDynamicObject()->setProperty(key,(double)x);
            else obj.getDynamicObject()->setProperty(key,x);
            return;
        }
        require(obj.hasProperty(key),"Missing property "+String(key));
        auto v=obj[key];
        if constexpr(std::is_same_v<T,String>){require(v.isString(),"Expected text");x=v.toString();}
        else if constexpr(std::is_same_v<T,bool>){require(v.isBool(),"Expected boolean");x=(bool)v;}
        else {
            require((v.isInt()||v.isInt64()||v.isDouble())&&std::isfinite((double)v)&&std::abs((double)v)<1e12,"Invalid "+String(key));
            if constexpr(std::is_integral_v<T>) {
                require((double)v>=double(std::numeric_limits<T>::lowest())&&(double)v<=double(std::numeric_limits<T>::max()),"Integer out of range");
                x=static_cast<T>((int64)v);
            } else x=static_cast<T>((double)v);
        }
    }
    template<class T,class F> void list(var& obj,const char* name,std::vector<T>& values,int cap,F fn){
        if(reading){
            auto* a=obj[name].getArray(); require(a && a->size()<=cap,"Invalid "+String(name));
            values.resize((size_t)a->size());int n=0;
            for(auto& v:*a){require(v.isObject(),"Invalid entry");auto item=v;fn(item,values[(size_t)n++]);}
        }else{
            require((int)values.size()<=cap,"Too many "+String(name));
            Array<var> a;for(auto& x:values){var item(new DynamicObject);fn(item,x);a.add(item);}
            obj.getDynamicObject()->setProperty(name,a);
        }
    }
    void asset(var& o,const char* key,Media& media){
        String path;
        if(!reading && media){
            auto f=media->file;path=f.getFullPathName();
            require(path.isNotEmpty(),"Cannot save unnamed sample");
            if(portable && f.existsAsFile()){
                auto dest=folder.getChildFile("Media");
                require(dest.createDirectory().wasOk(),"Cannot create media directory");
                if(!copied.count(path)){
                    auto copy=dest.getChildFile(f.getFileName());
                    if(copy!=f && copy.exists() && !copy.hasIdenticalContentTo(f))copy=copy.getNonexistentSibling();
                    if(!copy.exists()) {
                        TemporaryFile tmp(copy);
                        require(f.copyFileTo(tmp.getFile()) && tmp.overwriteTargetFileWithTemporary(),"Cannot copy "+path);
                    }
                    copied[path]="Media/"+copy.getFileName();
                }
                path=copied[path];
            }
        }
        field(o,key,path);
        if(!reading||path.isEmpty())return;
        auto file=folder.getChildFile(path);
        if(!cache.count(path)){
            try {cache[path]=decode(file);}
            catch(const std::exception&){auto empty=std::make_shared<Sample>();empty->file=file;cache[path]=empty;missing.add(file.getFullPathName());}
            total+=cache[path]->audio.getNumSamples();
            require(total<400000000,"Project exceeds the decoded media budget");
        }
        media=cache.at(path);
    }
#define F(x) field(o,#x,v.x)
#define RANGE(x,a,b) F(x); require(v.x>=(a)&&v.x<=(b),"Invalid " #x)
    void patch(var& o,Patch& v){
        RANGE(wave,0,5);RANGE(unison,1,4);RANGE(root,0,127);RANGE(attack,0,60);RANGE(decay,0,60);RANGE(sustain,0,1);RANGE(release,0,60);
        RANGE(cutoff,1,100000);RANGE(resonance,0,2);RANGE(lfo,0,100);RANGE(pitch,-120,120);RANGE(begin,0,1);RANGE(end,0,1);F(reverse);F(loop);F(oneShot);
        asset(o,"instrumentSample",v.sample);
        for(int i=0;i<5;++i)asset(o,("pad"+String(i)).toRawUTF8(),v.pads[(size_t)i]);
    }
    void track(var& o,Track& v){
        F(name);int kind=(int)v.kind;field(o,"kind",kind);require(kind>=0&&kind<=6,"Invalid track type");v.kind=Kind(kind);
        F(colour);RANGE(id,1,1000000);F(output);F(sendTo);F(group);RANGE(gain,0,32);RANGE(pan,-1,1);RANGE(width,0,4);RANGE(send,0,8);
        F(mute);F(solo);F(invert);F(mono);F(pre);F(arm);F(monitor);F(pluginPath);F(pluginState);
        patch(o,v.patch);
        list(o,"clips",v.clips,20000,[&](var& o,Clip& v){
            F(name);RANGE(start,0,limit);RANGE(length,1,limit);RANGE(offset,0,limit);RANGE(fadeIn,0,limit);RANGE(fadeOut,0,limit);RANGE(loopLength,0,limit);RANGE(gain,0,64);
            asset(o,"source",v.sample);
            list(o,"notes",v.notes,200000,[&](var& o,Note& v){RANGE(start,0,limit);RANGE(length,1,limit);RANGE(key,0,127);RANGE(velocity,0,1);});
            list(o,"cc",v.cc,200000,[&](var& o,CC& v){RANGE(time,0,limit);RANGE(number,0,128);RANGE(value,0,16383);});
        });
        list(o,"fx",v.fx,maxFx,[&](var& o,Effect& v){
            F(type);F(bypass);
            const auto& all=catalogue();
            auto it=std::find_if(all.begin(),all.end(),[&](auto& info){return info.type==v.type;});
            require(it!=all.end(),"Unsupported processor "+v.type);
            for(int j=0;j<4;++j){auto& p=v.p[(size_t)j];field(o,("p"+String(j)).toRawUTF8(),p);
                if(j<(int)it->params.size()){auto& spec=it->params[(size_t)j];p=std::clamp(p,spec.low,spec.high);}}
        });
        list(o,"automation",v.lanes,64,[&](var& o,Lane& v){
            F(target); list(o,"points",v.points,100000,[&](var& o,Point& v){RANGE(time,0,limit);RANGE(value,-100000,100000);});
            std::stable_sort(v.points.begin(),v.points.end(),[](auto a,auto b){return a.time<b.time;});
        });
    }
    void project(var& o,Project& v){
        int version=1;field(o,"version",version);require(version==1,"Unsupported project version");
        F(title);F(author);F(notes);RANGE(bpm,20,400);RANGE(beats,1,32);RANGE(denominator,1,32);RANGE(master,0,8);F(loop);F(click);RANGE(left,0,limit);RANGE(right,1,limit);
        require(v.right>v.left,"Invalid loop range");
        std::set<int> ids;
        list(o,"tracks",v.tracks,maxTracks,[&](var& t,Track& tr){track(t,tr);require(ids.insert(tr.id).second,"Duplicate track ID");});
        list(o,"markers",v.markers,10000,[&](var& o,Marker& v){RANGE(time,0,limit);RANGE(length,0,limit);F(name);});
    }
#undef RANGE
#undef F
};
}
void saveProject(Project p,File file,bool backup,bool portable){
    require(file.getParentDirectory().createDirectory().wasOk(),"Cannot create folder");
    Codec codec{false,portable,file.getParentDirectory()}; var doc(new DynamicObject);codec.project(doc,p);
    TemporaryFile temp(file);auto data=JSON::toString(doc,true,15);
    require(temp.getFile().replaceWithText(data) && temp.getFile().loadFileAsString()==data,"Project write failed");
    if(backup && file.existsAsFile()){
        auto previous=file.getSiblingFile(file.getFileName()+".bak");
        TemporaryFile b(previous);require(file.copyFileTo(b.getFile())&&b.overwriteTargetFileWithTemporary(),"Cannot update backup");
    }
    require(temp.overwriteTargetFileWithTemporary(),"Cannot replace project");
}
Project openProject(File file,StringArray& missing){
    require(file.existsAsFile()&&file.getSize()<64000000,"Manifest missing or too large");
    auto doc=JSON::parse(file);require(doc.isObject(),"Invalid project JSON");
    Project p;Codec codec{true,false,file.getParentDirectory()};codec.project(doc,p);missing=codec.missing;return p;
}
void archiveProject(Project p, File dest){
    auto root=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("Sounce","",false);
    struct Cleanup {File f; ~Cleanup(){f.deleteRecursively();}} cleanup{root};
    auto manifest=root.getChildFile("Session.sounce");saveProject(p,manifest,false);
    StringArray missing;openProject(manifest,missing);require(missing.isEmpty(),"Relink missing media first");
    ZipFile::Builder z;for(auto f:root.findChildFiles(File::findFiles,true))z.addFile(f,4,f.getRelativePathFrom(root).replaceCharacter('\\','/'));
    TemporaryFile tmp(dest);
    {FileOutputStream out(tmp.getFile());require(out.openedOk()&&z.writeToStream(out,nullptr),"Archive failed");out.flush();require(out.getStatus().wasOk(),"Archive write failed");}
    require(tmp.overwriteTargetFileWithTemporary(),"Cannot save archive");
}
}
