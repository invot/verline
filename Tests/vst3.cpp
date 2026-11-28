// Loads the packaged binary through the VST3 ABI, independent of the plugin's
// processor class. This checks the DLL, factory, bus setup, and actual audio.
// MSVC's Windows headers otherwise define max(a,b), which expands even in
// std::max calls. MinGW's standard-library headers already suppress it.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/vst/ivstcomponent.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivsthostapplication.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace Steinberg;
using namespace Steinberg::Vst;
namespace {
int failures=0;
void check(bool ok,const char* text){std::printf("%s %s\n",ok?"[ok]":"[FAIL]",text);if(!ok)++failures;}
struct Host final:IHostApplication {
    tresult PLUGIN_API queryInterface(const TUID id,void** out) override {
        if(!std::memcmp(id,IHostApplication_iid,16)||!std::memcmp(id,FUnknown_iid,16)){*out=static_cast<IHostApplication*>(this);return kResultOk;}*out=nullptr;return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override{return 1;}
    uint32 PLUGIN_API release() override{return 1;}
    tresult PLUGIN_API getName(String128 name) override {const char16_t text[]=u"Verline verification host";std::copy(std::begin(text),std::end(text),name);return kResultOk;}
    tresult PLUGIN_API createInstance(TUID,TUID,void** obj) override{*obj=nullptr;return kNoInterface;}
};
}
int main(int argc,char** argv){
    if(argc<2){std::fprintf(stderr,"Usage: VerlineVST3Check path/to/verline.vst3/Contents/x86_64-win/verline.vst3\n");return 1;}
    auto dll=LoadLibraryA(argv[1]);check(dll!=nullptr,"VST3 DLL and dependencies load");if(!dll){std::printf("Windows loader error %lu\n",GetLastError());return 1;}
    auto init=reinterpret_cast<bool(*)()>(GetProcAddress(dll,"InitDll"));auto exitDll=reinterpret_cast<bool(*)()>(GetProcAddress(dll,"ExitDll"));
    if(init)check(init(),"VST3 InitDll succeeds");
    auto getFactory=reinterpret_cast<IPluginFactory*(*)()>(GetProcAddress(dll,"GetPluginFactory"));check(getFactory!=nullptr,"GetPluginFactory export exists");if(!getFactory)return 1;
    auto* factory=getFactory();check(factory!=nullptr&&factory->countClasses()>=2,"factory exposes processor and controller");if(!factory)return 1;
    Host host;
    for(int i=0;i<factory->countClasses();++i){
        PClassInfo info{};check(factory->getClassInfo(i,&info)==kResultOk,"factory class metadata available");std::printf("  %s / %s\n",info.name,info.category);
        if(std::strcmp(info.category,kVstAudioEffectClass)!=0)continue;
        IComponent* component=nullptr;
        check(factory->createInstance(info.cid,IComponent_iid,reinterpret_cast<void**>(&component))==kResultOk&&component,"audio component instantiates");if(!component)continue;
        check(component->initialize(&host)==kResultOk,"component initializes with host context");
        check(component->getBusCount(kAudio,kInput)==1&&component->getBusCount(kAudio,kOutput)==1,"one input and output audio bus");
        IAudioProcessor* audio=nullptr;
        check(component->queryInterface(IAudioProcessor_iid,reinterpret_cast<void**>(&audio))==kResultOk&&audio,"audio processor interface available");
        if(audio){
            for(int channels:{1,2}){
                SpeakerArrangement arrangement=channels==1?SpeakerArr::kMono:SpeakerArr::kStereo;
                check(audio->setBusArrangements(&arrangement,1,&arrangement,1)==kResultOk,"mono/stereo arrangement accepted");
                ProcessSetup setup{kRealtime,kSample32,256,48000};
                check(audio->setupProcessing(setup)==kResultOk,"host processing setup accepted");
                component->activateBus(kAudio,kInput,0,true);component->activateBus(kAudio,kOutput,0,true);
                check(component->setActive(true)==kResultOk,"component activates");audio->setProcessing(true);
                std::array<float,256> inL{},inR{},outL{},outR{};float* ins[]{inL.data(),inR.data()},*outs[]{outL.data(),outR.data()};
                AudioBusBuffers in,out;in.numChannels=out.numChannels=channels;in.channelBuffers32=ins;out.channelBuffers32=outs;
                ProcessData data;data.processMode=kRealtime;data.symbolicSampleSize=kSample32;data.numSamples=256;data.numInputs=data.numOutputs=1;data.inputs=&in;data.outputs=&out;
                bool valid=true;float peak=0;
                for(int block=0;block<120;++block){for(int j=0;j<256;++j)inL[size_t(j)]=inR[size_t(j)]=.3f*std::sin(float((block*256+j)*.057));valid=valid&&audio->process(data)==kResultOk;for(float v:outL){valid=valid&&std::isfinite(v);peak=std::max(peak,std::abs(v));}}
                check(valid&&peak>.01f&&peak<1,"loaded VST3 processes audible bounded audio");
                check(audio->getLatencySamples()==0,"loaded VST3 reports zero latency");
                audio->setProcessing(false);component->setActive(false);
            }
            audio->release();
        }
        component->terminate();component->release();
    }
    factory->release();if(exitDll)exitDll();FreeLibrary(dll);
    std::printf("%d VST3 ABI failures\n",failures);return failures?1:0;
}
