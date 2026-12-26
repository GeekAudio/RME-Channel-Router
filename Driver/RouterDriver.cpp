#include <CoreAudio/AudioServerPlugIn.h>
#include <CoreAudio/AudioHardware.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <dispatch/dispatch.h>
#include <array>
#include <vector>
#include <mutex>
#include "../Shared/Bridge.hpp"
#include "../Shared/ChannelLayout.hpp"

namespace {
using namespace rme;
AudioServerPlugInHostRef host=nullptr;
Mapping memory;
std::atomic<Shared*> shared{nullptr};
std::atomic<UInt32> refs{1};
struct Endpoint { std::atomic<uint32_t> rate{44100},running{0}; std::atomic<bool> pending{false},alive{false}; };
Endpoint endpoints[kPairs*2];
std::mutex deviceListMutex;
EndpointMask publishedDevices;
std::array<std::string, kPairs * 2> publishedNames;
dispatch_source_t timer=nullptr;
uint64_t fallbackHost=0;
const double ticks=ticksPerSecond();
AudioObjectID deviceID(unsigned n){return 100+n*2;}
AudioObjectID streamID(unsigned n){return deviceID(n)+1;}
int endpoint(AudioObjectID id){return id>=100&&id<100+kPairs*4?int((id-100)/2):-1;}
bool isDevice(AudioObjectID id){return endpoint(id)>=0&&!(id&1);}
bool input(unsigned n){return n>=kPairs;}
unsigned pair(unsigned n){return n%kPairs;}
bool rightScope(unsigned n,AudioObjectPropertyScope scope){return scope==kAudioObjectPropertyScopeGlobal||scope==(input(n)?kAudioObjectPropertyScopeInput:kAudioObjectPropertyScopeOutput);}
unsigned count(bool in){auto* s=shared.load();return s?std::min(kPairs,pairCount(in?s->inputs.load():s->outputs.load())):0;}
std::vector<AudioObjectID> devices(){
    std::lock_guard lock(deviceListMutex);
    std::vector<AudioObjectID> list;
    for(unsigned n=0;n<kPairs*2;n++)if(publishedDevices[n])list.push_back(deviceID(n));
    return list;
}
std::string uid(unsigned n){return "com.geekaudio.rme."+std::string(input(n)?"input.":"output.")+std::to_string(pair(n)+1);}
std::string label(unsigned n) {
    auto* s=shared.load();
    unsigned p=pair(n);
    if(s) {
        bool useInput=input(n) && !(s->recordingUsesOutputLabels.load() && p<count(false));
        auto name=(useInput?s->inputNames[p]:s->outputNames[p]).load();
        if(!name.empty())return name;
    }
    return pairLabel("","",p);
}
std::string channelNumber(unsigned channel, unsigned width) {
    // HAL only exposes plain strings. The sans-serif digits U+1D7E2–U+1D7EB
    // have equal advances in Sound Settings and an unmarked zero.
    static constexpr const char* digits[] = {"𝟢","𝟣","𝟤","𝟥","𝟦","𝟧","𝟨","𝟩","𝟪","𝟫"};
    auto number = std::to_string(channel);
    if (number.size() < width) number.insert(0, width - number.size(), '0');
    std::string result;
    for (char digit : number) result += digits[digit - '0'];
    return result;
}
std::string channelName(unsigned n, unsigned channels, unsigned width, bool portFirst) {
    unsigned first = pair(n) * 2 + 1;
    std::string range = channelNumber(first, width);
    std::string suffix = " " + std::to_string(first);
    if (first != channels) {
        range += "/" + channelNumber(first + 1, width);
        suffix += "/" + std::to_string(first + 1);
    }
    auto name = label(n);
    // Preserve port-local numbering, e.g. UFX hardware channels 15/16 are ADAT 1/2.
    if (name.size() > suffix.size() && name.ends_with(suffix)) name.resize(name.size() - suffix.size());
    return portFirst ? name + " " + range : range + " · " + name;
}
// Prefer a common left edge for the port names. For mixed layouts such as
// UFX, lead with hardware numbers if alphabetical order would move a port.
void updateNames(bool recording, unsigned channels, unsigned width) {
    const unsigned base = recording ? kPairs : 0;
    const unsigned end = base + std::min(kPairs, pairCount(channels));
    const char* prefix = recording ? "RME 录制 · " : "RME 播放 · ";
    bool ordered = true;
    for (unsigned n = base; n < end; ++n) {
        publishedNames[n] = prefix + channelName(n, channels, width, true);
        if (n > base && publishedNames[n] <= publishedNames[n-1]) ordered = false;
    }
    if (!ordered) {
        for (unsigned n = base; n < end; ++n)
            publishedNames[n] = prefix + channelName(n, channels, width, false);
    }
}
std::string endpointName(unsigned n) {
    std::lock_guard lock(deviceListMutex);
    return publishedNames[n];
}
CFStringRef str(const std::string& s){return CFStringCreateWithCString(nullptr,s.c_str(),kCFStringEncodingUTF8);}
AudioStreamBasicDescription format(unsigned n){
    AudioStreamBasicDescription f{};f.mSampleRate=endpoints[n].rate.load();f.mFormatID=kAudioFormatLinearPCM;
    f.mFormatFlags=kAudioFormatFlagsNativeFloatPacked;f.mBytesPerPacket=f.mBytesPerFrame=8;f.mFramesPerPacket=1;f.mChannelsPerFrame=2;f.mBitsPerChannel=32;return f;
}
void changed(AudioObjectID id,std::initializer_list<AudioObjectPropertySelector> selectors,AudioObjectPropertyScope scope=kAudioObjectPropertyScopeGlobal){
    if(!host)return;std::vector<AudioObjectPropertyAddress> a;for(auto s:selectors)a.push_back({s,scope,kAudioObjectPropertyElementMain});
    host->PropertiesChanged(host,id,UInt32(a.size()),a.data());
}
void poll(){
    if(!shared.load()&&memory.open())shared.store(memory.get());
    auto* s=shared.load();if(!s)return;
    static uint32_t oldMetadata=0;
    static unsigned oldInputs=0, oldOutputs=0;
    static EndpointMask lastHidden;
    EndpointMask hidden;
    if (s->hiddenEndpoints.load(hidden)) lastHidden = hidden;
    auto metadata=s->metadataVersion.load();
    auto inputs=s->inputs.load(), outputs=s->outputs.load();
    auto ni=pairCount(inputs), no=pairCount(outputs);
    bool namesChanged = metadata != oldMetadata || inputs != oldInputs || outputs != oldOutputs;
    auto rate=s->rate.load();
    bool valid=supportedSampleRate(rate);
    bool bridgeAlive=s->alive();
    EndpointMask next;
    for(unsigned n=0;n<kPairs*2;n++){
        next[n] = pair(n)<(input(n)?ni:no) && !lastHidden[n];
    }
    EndpointMask previous;
    EndpointMask aliveChanges;
    {
        std::lock_guard lock(deviceListMutex);
        if (namesChanged) {
            unsigned width = std::max(inputs, outputs) > 99 ? 3 : 2;
            updateNames(false, outputs, width);
            updateNames(true, inputs, width);
        }
        previous = publishedDevices;
        for (unsigned n=0; n<kPairs*2; n++) {
            auto& e = endpoints[n];
            // New objects must report their hardware rate and liveness on the first host query.
            if (next[n] && !previous[n] && valid) e.rate.store(rate);
            bool alive = next[n] && bridgeAlive && e.rate.load()==rate;
            aliveChanges[n] = e.alive.exchange(alive)!=alive;
        }
        publishedDevices = next;
    }
    if(next!=previous)
        changed(kAudioObjectPlugInObject,{kAudioPlugInPropertyDeviceList,kAudioObjectPropertyOwnedObjects});
    for(unsigned n=0;n<kPairs*2;n++){
        auto& e=endpoints[n];
        if(!next[n])continue;
        if(aliveChanges[n] && previous[n])changed(deviceID(n),{kAudioDevicePropertyDeviceIsAlive});
        if(namesChanged && previous[n]){
            changed(deviceID(n),{kAudioObjectPropertyName});
            changed(streamID(n),{kAudioObjectPropertyName});
        }
        if(host && valid && e.rate.load()!=rate && !e.pending.exchange(true))
            if(host->RequestDeviceConfigurationChange(host,deviceID(n),rate,nullptr)!=0)e.pending.store(false);
    }
    oldMetadata=metadata;
    oldInputs=inputs;
    oldOutputs=outputs;
}
OSStatus initialize(AudioServerPlugInDriverRef,AudioServerPlugInHostRef h){
    host=h;fallbackHost=mach_absolute_time();
    if(memory.open())shared.store(memory.get());
    if(auto* s=shared.load())for(auto& e:endpoints)e.rate.store(s->rate.load());
    timer=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,0,dispatch_get_global_queue(QOS_CLASS_UTILITY,0));
    dispatch_source_set_timer(timer,dispatch_time(DISPATCH_TIME_NOW,0),NSEC_PER_SEC/2,NSEC_PER_SEC/20);
    dispatch_source_set_event_handler(timer,^{poll();});dispatch_resume(timer);return 0;
}
OSStatus create(AudioServerPlugInDriverRef,CFDictionaryRef,const AudioServerPlugInClientInfo*,AudioObjectID*){return kAudioHardwareUnsupportedOperationError;}
OSStatus destroy(AudioServerPlugInDriverRef,AudioObjectID){return kAudioHardwareUnsupportedOperationError;}
OSStatus client(AudioServerPlugInDriverRef,AudioObjectID id,const AudioServerPlugInClientInfo*){return isDevice(id)?0:kAudioHardwareBadObjectError;}
OSStatus perform(AudioServerPlugInDriverRef,AudioObjectID id,UInt64 action,void*){
    if(!isDevice(id))return kAudioHardwareBadObjectError;
    auto& e=endpoints[endpoint(id)];if(!supportedSampleRate(action)){e.pending.store(false);return kAudioDeviceUnsupportedFormatError;}
    // The host re-queries the formats when this configuration transaction returns.
    e.rate.store(uint32_t(action));e.pending.store(false);
    return 0;
}
OSStatus abortChange(AudioServerPlugInDriverRef,AudioObjectID id,UInt64,void*){if(!isDevice(id))return kAudioHardwareBadObjectError;endpoints[endpoint(id)].pending.store(false);return 0;}
OSStatus get(AudioServerPlugInDriverRef,AudioObjectID,pid_t,const AudioObjectPropertyAddress*,UInt32,const void*,UInt32,UInt32*,void*);
Boolean has(AudioServerPlugInDriverRef d,AudioObjectID id,pid_t pid,const AudioObjectPropertyAddress* a){
    if(!a)return false;UInt32 size=0;return get(d,id,pid,a,0,nullptr,0,&size,nullptr)==0;
}
OSStatus settable(AudioServerPlugInDriverRef d,AudioObjectID id,pid_t pid,const AudioObjectPropertyAddress* a,Boolean* out){
    if(!out||!a)return kAudioHardwareIllegalOperationError;if(!has(d,id,pid,a))return kAudioHardwareUnknownPropertyError;
    *out=(isDevice(id)&&a->mSelector==kAudioDevicePropertyNominalSampleRate)||(!isDevice(id)&&endpoint(id)>=0&&(a->mSelector==kAudioStreamPropertyVirtualFormat||a->mSelector==kAudioStreamPropertyPhysicalFormat||a->mSelector==kAudioStreamPropertyIsActive));return 0;
}
OSStatus sizeOf(AudioServerPlugInDriverRef d,AudioObjectID id,pid_t p,const AudioObjectPropertyAddress* a,UInt32 q,const void* v,UInt32* size){return get(d,id,p,a,q,v,0,size,nullptr);}
template<class T> OSStatus value(const T& v,UInt32 cap,UInt32* size,void* out){*size=sizeof(T);if(!out)return 0;if(cap<sizeof(T))return kAudioHardwareBadPropertySizeError;memcpy(out,&v,sizeof(T));return 0;}
template<class T> OSStatus list(const T* data,size_t count,UInt32 cap,UInt32* size,void* out){
    *size=UInt32(count*sizeof(T));if(!out)return 0;auto copied=std::min(count,size_t(cap/sizeof(T)));*size=UInt32(copied*sizeof(T));if(copied)memcpy(out,data,*size);return 0;
}
OSStatus stringValue(CFStringRef text,UInt32 cap,UInt32* size,void* out){auto status=value(text,cap,size,out);if(!out||status)CFRelease(text);return status;}
OSStatus get(AudioServerPlugInDriverRef,AudioObjectID id,pid_t,const AudioObjectPropertyAddress* a,UInt32 qualifierSize,const void* qualifier,UInt32 cap,UInt32* size,void* out){
    if(!a||!size)return kAudioHardwareIllegalOperationError;
    if(id!=kAudioObjectPlugInObject&&endpoint(id)<0)return kAudioHardwareBadObjectError;
    int n=endpoint(id);bool dev=isDevice(id),plug=id==kAudioObjectPlugInObject;
    auto v=[&](auto x){return value(x,cap,size,out);};
    auto text=[&](const std::string& s){return stringValue(str(s),cap,size,out);};
    auto empty=[&](){return list<AudioObjectID>(nullptr,0,cap,size,out);};
    switch(a->mSelector){
    case kAudioObjectPropertyBaseClass:return v(AudioClassID(plug?kAudioObjectClassID:dev?kAudioObjectClassID:kAudioObjectClassID));
    case kAudioObjectPropertyClass:return v(AudioClassID(plug?AudioClassID(kAudioPlugInClassID):dev?AudioClassID(kAudioDeviceClassID):AudioClassID(kAudioStreamClassID)));
    case kAudioObjectPropertyOwner:return v(AudioObjectID(plug?kAudioObjectUnknown:dev?kAudioObjectPlugInObject:deviceID(n)));
    case kAudioObjectPropertyName:return text(plug?"RME Channel Router":endpointName(n));
    case kAudioObjectPropertyManufacturer:return text("GeekAudio");
    case kAudioObjectPropertyCustomPropertyInfoList:return empty();
    case kAudioObjectPropertyOwnedObjects:
        if(plug){auto d=devices();return list(d.data(),d.size(),cap,size,out);}if(dev&&rightScope(n,a->mScope)){auto s=streamID(n);return list(&s,1,cap,size,out);}return empty();
    }
    if(plug){switch(a->mSelector){
    case kAudioPlugInPropertyBundleID:return text("com.geekaudio.RMEChannelRouter.Driver");
    case kAudioPlugInPropertyDeviceList:{auto d=devices();return list(d.data(),d.size(),cap,size,out);}
    case kAudioPlugInPropertyTranslateUIDToDevice:{AudioObjectID found=kAudioObjectUnknown;
        if(qualifier&&qualifierSize==sizeof(CFStringRef)){auto wanted=*static_cast<const CFStringRef*>(qualifier);for(auto d:devices()){auto u=str(uid(endpoint(d)));if(wanted&&CFEqual(wanted,u))found=d;CFRelease(u);}}return v(found);}
    case kAudioPlugInPropertyResourceBundle:return text("");
    default:return kAudioHardwareUnknownPropertyError;
    }}
    if(dev){switch(a->mSelector){
    case kAudioDevicePropertyDeviceUID:return text(uid(n));
    case kAudioDevicePropertyModelUID:return text("com.geekaudio.RMEChannelRouter.StereoPair");
    case kAudioDevicePropertyTransportType:return v(UInt32(kAudioDeviceTransportTypeVirtual));
    case kAudioDevicePropertyRelatedDevices:{auto d=deviceID(n);return list(&d,1,cap,size,out);}
    case kAudioDevicePropertyClockDomain:return v(UInt32(0x524d4501));
    case kAudioDevicePropertyDeviceIsAlive:return v(UInt32(endpoints[n].alive.load()));
    case kAudioDevicePropertyDeviceIsRunning:return v(UInt32(endpoints[n].running.load()>0));
    case kAudioDevicePropertyDeviceCanBeDefaultDevice:
    case kAudioDevicePropertyDeviceCanBeDefaultSystemDevice:return v(UInt32(rightScope(n,a->mScope)));
    case kAudioDevicePropertyLatency:return v(UInt32(kPeriod*2));
    case kAudioDevicePropertySafetyOffset:return v(UInt32(kPeriod));
    case kAudioDevicePropertyStreams:if(rightScope(n,a->mScope)){auto s=streamID(n);return list(&s,1,cap,size,out);}return empty();
    case kAudioObjectPropertyControlList:return empty();
    case kAudioDevicePropertyNominalSampleRate:return v(Float64(endpoints[n].rate.load()));
    case kAudioDevicePropertyAvailableNominalSampleRates:{double r=endpoints[n].rate.load();return v(AudioValueRange{r,r});}
    case kAudioDevicePropertyIsHidden:return v(UInt32(0));
    case kAudioDevicePropertyZeroTimeStampPeriod:return v(UInt32(kPeriod));
    case kAudioDevicePropertyClockIsStable:return v(UInt32(1));
    case kAudioDevicePropertyClockAlgorithm:return v(UInt32(kAudioDeviceClockAlgorithmRaw));
    case kAudioDevicePropertyPreferredChannelsForStereo:{UInt32 c[2]={1,2};return list(c,2,cap,size,out);}
    case kAudioDevicePropertyPreferredChannelLayout:{
        AudioChannelLayout layout{};layout.mChannelLayoutTag=kAudioChannelLayoutTag_Stereo;
        constexpr UInt32 bytes=offsetof(AudioChannelLayout,mChannelDescriptions);*size=bytes;if(!out)return 0;if(cap<bytes)return kAudioHardwareBadPropertySizeError;memcpy(out,&layout,bytes);return 0;}
    case kAudioDevicePropertyIcon:{auto url=CFURLCreateWithFileSystemPath(nullptr,CFSTR("/System/Library/CoreServices/CoreTypes.bundle/Contents/Resources/GenericSpeakerIcon.icns"),kCFURLPOSIXPathStyle,false);auto status=v(url);if(!out||status)CFRelease(url);return status;}
    default:return kAudioHardwareUnknownPropertyError;
    }}
    switch(a->mSelector){
    case kAudioStreamPropertyIsActive:return v(UInt32(1));
    case kAudioStreamPropertyDirection:return v(UInt32(input(n)));
    case kAudioStreamPropertyTerminalType:return v(UInt32(input(n)?kAudioStreamTerminalTypeMicrophone:kAudioStreamTerminalTypeSpeaker));
    case kAudioStreamPropertyStartingChannel:return v(UInt32(1));
    case kAudioStreamPropertyLatency:return v(UInt32(0));
    case kAudioStreamPropertyVirtualFormat:
    case kAudioStreamPropertyPhysicalFormat:return v(format(n));
    case kAudioStreamPropertyAvailableVirtualFormats:
    case kAudioStreamPropertyAvailablePhysicalFormats:{AudioStreamRangedDescription r{};r.mFormat=format(n);r.mSampleRateRange={r.mFormat.mSampleRate,r.mFormat.mSampleRate};return v(r);}
    default:return kAudioHardwareUnknownPropertyError;
    }
}
OSStatus set(AudioServerPlugInDriverRef,AudioObjectID id,pid_t,const AudioObjectPropertyAddress* a,UInt32,const void*,UInt32 size,const void* data){
    if(!a||!data)return kAudioHardwareIllegalOperationError;int n=endpoint(id);if(n<0)return kAudioHardwareBadObjectError;
    if(isDevice(id)&&a->mSelector==kAudioDevicePropertyNominalSampleRate){if(size!=sizeof(Float64))return kAudioHardwareBadPropertySizeError;return *static_cast<const Float64*>(data)==endpoints[n].rate.load()?0:kAudioDeviceUnsupportedFormatError;}
    if(!isDevice(id)&&(a->mSelector==kAudioStreamPropertyPhysicalFormat||a->mSelector==kAudioStreamPropertyVirtualFormat)){
        if(size!=sizeof(AudioStreamBasicDescription))return kAudioHardwareBadPropertySizeError;
        auto f=format(n),wanted=*static_cast<const AudioStreamBasicDescription*>(data);
        return wanted.mSampleRate==f.mSampleRate&&wanted.mFormatID==f.mFormatID&&wanted.mFormatFlags==f.mFormatFlags&&wanted.mChannelsPerFrame==2&&wanted.mBytesPerFrame==8&&wanted.mBytesPerPacket==8&&wanted.mFramesPerPacket==1&&wanted.mBitsPerChannel==32?0:kAudioDeviceUnsupportedFormatError;
    }
    if(!isDevice(id)&&a->mSelector==kAudioStreamPropertyIsActive){if(size!=sizeof(UInt32))return kAudioHardwareBadPropertySizeError;return *static_cast<const UInt32*>(data)==1?0:kAudioHardwareUnsupportedOperationError;}
    return kAudioHardwareUnknownPropertyError;
}
OSStatus start(AudioServerPlugInDriverRef,AudioObjectID id,UInt32){if(!isDevice(id))return kAudioHardwareBadObjectError;auto n=endpoint(id);if(!endpoints[n].alive.load())return kAudioHardwareNotRunningError;endpoints[n].running.fetch_add(1);return 0;}
OSStatus stop(AudioServerPlugInDriverRef,AudioObjectID id,UInt32){if(!isDevice(id))return kAudioHardwareBadObjectError;auto& r=endpoints[endpoint(id)].running;auto old=r.load();while(old&&!r.compare_exchange_weak(old,old-1)){}return 0;}
OSStatus zero(AudioServerPlugInDriverRef,AudioObjectID id,UInt32,Float64* sample,UInt64* hostTime,UInt64* seed){
    if(!isDevice(id)||!sample||!hostTime||!seed)return kAudioHardwareBadObjectError;
    Clock c{};auto* s=shared.load();
    if(s&&s->alive()&&s->clock(c)){
        auto rounded=c.sample-int64_t(c.sample%kPeriod);*sample=rounded;*hostTime=c.host-uint64_t((c.sample-rounded)*ticks/c.rate);*seed=c.generation;
    }else{auto now=mach_absolute_time();double period=ticks/endpoints[endpoint(id)].rate.load()*kPeriod;auto count=uint64_t((now-fallbackHost)/period);*sample=count*kPeriod;*hostTime=fallbackHost+uint64_t(count*period);*seed=0;}
    return 0;
}
OSStatus will(AudioServerPlugInDriverRef,AudioObjectID id,UInt32,UInt32 op,Boolean* yes,Boolean* inplace){
    if(!isDevice(id)||!yes||!inplace)return kAudioHardwareBadObjectError;*yes=input(endpoint(id))?op==kAudioServerPlugInIOOperationReadInput:op==kAudioServerPlugInIOOperationWriteMix;*inplace=true;return 0;
}
OSStatus begin(AudioServerPlugInDriverRef,AudioObjectID id,UInt32,UInt32,UInt32,const AudioServerPlugInIOCycleInfo*){return isDevice(id)?0:kAudioHardwareBadObjectError;}
OSStatus io(AudioServerPlugInDriverRef,AudioObjectID id,AudioObjectID stream,UInt32,UInt32 op,UInt32 frames,const AudioServerPlugInIOCycleInfo* cycle,void* buffer,void*){
    if(!isDevice(id)||stream!=streamID(endpoint(id))||!cycle||!buffer||frames>kFrames)return kAudioHardwareIllegalOperationError;
    int n=endpoint(id);auto* samples=static_cast<float*>(buffer);auto* s=shared.load();bool in=input(n);
    if((in&&op!=kAudioServerPlugInIOOperationReadInput)||(!in&&op!=kAudioServerPlugInIOOperationWriteMix))return kAudioHardwareUnsupportedOperationError;
    if(!s||!endpoints[n].alive.load()||!s->alive()||pair(n)>=count(in)||endpoints[n].rate.load()!=s->rate.load()){if(in)memset(buffer,0,frames*8);return 0;}
    auto time=in?cycle->mInputTime.mSampleTime:cycle->mOutputTime.mSampleTime;
    if(!std::isfinite(time)||time<0||time>double(INT64_MAX-kFrames)){if(in)memset(buffer,0,frames*8);return 0;}
    auto frame=int64_t(std::llround(time));auto gen=s->generation.load();auto& history=in?s->recording[pair(n)]:s->playback[pair(n)];
    for(UInt32 i=0;i<frames;i++)if(in)history.read(gen,frame+i,samples[i*2],samples[i*2+1]);else history.write(gen,frame+i,samples[i*2],samples[i*2+1]);
    return 0;
}
extern AudioServerPlugInDriverInterface interface;
AudioServerPlugInDriverInterface* pointer=&interface;
HRESULT query(void*,REFIID uuid,LPVOID* out){
    if(!out)return E_POINTER;*out=nullptr;auto u=CFUUIDCreateFromUUIDBytes(nullptr,uuid);
    bool match=CFEqual(u,IUnknownUUID)||CFEqual(u,kAudioServerPlugInDriverInterfaceUUID);CFRelease(u);
    if(!match)return E_NOINTERFACE;refs.fetch_add(1);*out=&pointer;return S_OK;
}
ULONG addRef(void*){return refs.fetch_add(1)+1;}
ULONG release(void*){auto v=refs.load();while(v>1&&!refs.compare_exchange_weak(v,v-1)){}return v>1?v-1:1;}
AudioServerPlugInDriverInterface interface={nullptr,query,addRef,release,initialize,create,destroy,client,client,perform,abortChange,has,settable,sizeOf,get,set,start,stop,zero,will,begin,io,begin};
}
extern "C" __attribute__((visibility("default"))) void* RMEChannelRouterFactory(CFAllocatorRef,CFUUIDRef type){return type&&CFEqual(type,kAudioServerPlugInTypeUUID)?&pointer:nullptr;}
