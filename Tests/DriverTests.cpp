#include "../Driver/RouterDriver.cpp"
#include "../Shared/AudioBuffer.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <thread>
#define REQUIRE(x) do { if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": " #x "\n";return 1;} } while(0)
namespace {
unsigned listChanges=0, rateRequests=0;
OSStatus noteChange(AudioServerPlugInHostRef,AudioObjectID object,UInt32 n,const AudioObjectPropertyAddress* addresses) {
    for(UInt32 i=0;i<n;++i)
        if(object==kAudioObjectPlugInObject && addresses[i].mSelector==kAudioPlugInPropertyDeviceList)++listChanges;
    return 0;
}
OSStatus requestRate(AudioServerPlugInHostRef,AudioObjectID id,UInt64 action,void*) {
    ++rateRequests;
    return perform(nullptr,id,action,nullptr);
}
}
int main(){
    auto storage=std::make_unique<rme::Shared>();shared.store(storage.get());auto* s=storage.get();
    REQUIRE(devices().empty());
    s->inputs.store(30);s->outputs.store(30);
    s->inputNames[0].store("AN 1/2");s->inputNames[4].store("Mic 9/10");
    s->outputNames[0].store("AN 1/2");s->outputNames[4].store("PH 9/10");
    s->generation.store(42);s->heartbeat.store(mach_absolute_time());s->online.store(1);s->publishClock({mach_absolute_time(),4096,42,44100});
    fallbackHost=mach_absolute_time();
    for(auto& e:endpoints)e.alive.store(true);
    auto d=devices();REQUIRE(d.size()==30);
    UInt32 bytes=0;AudioObjectPropertyAddress a{kAudioPlugInPropertyDeviceList,kAudioObjectPropertyScopeGlobal,0};
    REQUIRE(sizeOf(nullptr,1,0,&a,0,nullptr,&bytes)==0&&bytes==30*sizeof(AudioObjectID));
    for(unsigned direction=0;direction<2;direction++)for(unsigned p=0;p<15;p++){
        unsigned n=direction*kPairs+p;auto id=deviceID(n),stream=streamID(n);
        a={kAudioDevicePropertyStreams,direction?kAudioObjectPropertyScopeInput:kAudioObjectPropertyScopeOutput,0};
        AudioObjectID got=0;REQUIRE(get(nullptr,id,0,&a,0,nullptr,sizeof(got),&bytes,&got)==0&&got==stream);
        a.mScope=direction?kAudioObjectPropertyScopeOutput:kAudioObjectPropertyScopeInput;
        REQUIRE(sizeOf(nullptr,id,0,&a,0,nullptr,&bytes)==0&&bytes==0);
        a={kAudioStreamPropertyPhysicalFormat,kAudioObjectPropertyScopeGlobal,0};AudioStreamBasicDescription f{};
        REQUIRE(get(nullptr,stream,0,&a,0,nullptr,sizeof(f),&bytes,&f)==0&&f.mChannelsPerFrame==2&&f.mSampleRate==44100&&f.mBytesPerFrame==8);
        REQUIRE(set(nullptr,stream,0,&a,0,nullptr,sizeof(f),&f)==0);f.mChannelsPerFrame=1;
        REQUIRE(set(nullptr,stream,0,&a,0,nullptr,sizeof(f),&f)==kAudioDeviceUnsupportedFormatError);
        a={kAudioObjectPropertyName,kAudioObjectPropertyScopeGlobal,0};CFStringRef name=nullptr;
        REQUIRE(get(nullptr,id,0,&a,0,nullptr,sizeof(name),&bytes,&name)==0&&name);CFRelease(name);
        REQUIRE(start(nullptr,id,8)==0);REQUIRE(start(nullptr,id,9)==0);REQUIRE(endpoints[n].running.load()==2);
        REQUIRE(stop(nullptr,id,8)==0&&stop(nullptr,id,9)==0&&stop(nullptr,id,9)==0&&endpoints[n].running.load()==0);
    }
    REQUIRE(label(kPairs)=="AN 1/2");REQUIRE(label(kPairs+4)=="PH 9/10");
    s->recordingUsesOutputLabels.store(0);REQUIRE(label(kPairs+4)=="Mic 9/10");s->recordingUsesOutputLabels.store(1);
    // Every pair carries a distinct signal, including Main and both phones pairs.
    constexpr unsigned frames=128;float data[frames*2]{};AudioServerPlugInIOCycleInfo cycle{};
    cycle.mOutputTime.mSampleTime=8192;cycle.mInputTime.mSampleTime=8192;
    for(unsigned p=0;p<15;p++){
        for(unsigned i=0;i<frames;i++){data[i*2]=float(p+1)/32;data[i*2+1]=-float(p+1)/32;}
        REQUIRE(io(nullptr,deviceID(p),streamID(p),1,kAudioServerPlugInIOOperationWriteMix,frames,&cycle,data,nullptr)==0);
        for(unsigned i=0;i<frames;i++){
            float l,r;REQUIRE(s->playback[p].read(42,8192+i,l,r)&&l==float(p+1)/32&&r==-float(p+1)/32);
            s->recording[p].write(42,8192+i,l,r);
        }
        memset(data,0,sizeof(data));REQUIRE(io(nullptr,deviceID(kPairs+p),streamID(kPairs+p),1,kAudioServerPlugInIOOperationReadInput,frames,&cycle,data,nullptr)==0);
        REQUIRE(data[0]==float(p+1)/32&&data[1]==-float(p+1)/32);
        // Two recording clients reading the same time must see identical audio.
        float duplicate[frames*2]{};REQUIRE(io(nullptr,deviceID(kPairs+p),streamID(kPairs+p),2,kAudioServerPlugInIOOperationReadInput,frames,&cycle,duplicate,nullptr)==0);
        REQUIRE(memcmp(duplicate,data,sizeof(data))==0);
    }
    // A Digiface has no capture endpoint corresponding to its Phones playback pair.
    s->inputs.store(32);s->outputs.store(34);
    for(unsigned p=0;p<16;p++){
        auto name=pairLabel("ADAT "+std::to_string(2*p+1),"ADAT "+std::to_string(2*p+2),p);
        s->inputNames[p].store(name);s->outputNames[p].store(name);
    }
    s->outputNames[16].store(pairLabel("Phones L","Phones R",16));
    REQUIRE(devices().size()==33 && count(true)==16 && count(false)==17);
    REQUIRE(label(16)=="Phones" && label(kPairs+15)=="ADAT 31/32");
    std::fill(std::begin(data),std::end(data),0.25f);
    REQUIRE(io(nullptr,deviceID(16),streamID(16),1,kAudioServerPlugInIOOperationWriteMix,frames,&cycle,data,nullptr)==0);
    float pl,pr; REQUIRE(s->playback[16].read(42,8192,pl,pr) && pl==.25f && pr==.25f);
    s->recording[16].write(42,8192,.75f,.75f);
    REQUIRE(io(nullptr,deviceID(kPairs+16),streamID(kPairs+16),1,kAudioServerPlugInIOOperationReadInput,frames,&cycle,data,nullptr)==0 && data[0]==0);
    REQUIRE(resolvePair({"ADAT 1/2","Phones"},16,"Phones")==1);
    REQUIRE(resolvePair({"ADAT 1/2","Phones"},1,"ADAT 3/4")==-1);
    REQUIRE(resolvePair({"Out","Out"},5,"Out")==-1);
    REQUIRE(hardwareKey("usb:0","model","","UFX")!=hardwareKey("usb:0","model","","Digiface"));
    REQUIRE(hardwareKey("usb:0","model","1","A")==hardwareKey("usb:0","model","1","B"));
    REQUIRE(pairLabel("","",2)=="CH 5/6");
    s->inputs.store(9);s->outputs.store(0);REQUIRE(devices().size()==5 && label(kPairs+4)=="ADAT 9/10");
    s->inputs.store(0);s->outputs.store(512);REQUIRE(devices().size()==256 && count(true)==0);
    s->inputs.store(0);s->outputs.store(0);REQUIRE(devices().empty());
    Float64 sample=0;UInt64 stamp=0,seed=0;REQUIRE(zero(nullptr,100,1,&sample,&stamp,&seed)==0&&sample==4096&&seed==42&&stamp>0);
    // Session IDs and frame tags reject stale or overwritten audio.
    float l=0,r=0;REQUIRE(!s->playback[0].read(43,8192,l,r)&&l==0&&r==0);
    s->playback[0].write(42,8192+kFrames,.75f,-.75f);REQUIRE(!s->playback[0].read(42,8192,l,r));
    s->playback[0].write(42,0,NAN,INFINITY);REQUIRE(s->playback[0].read(42,0,l,r)&&l==0&&r==0);
    s->online.store(0);std::fill(std::begin(data),std::end(data),1.f);
    REQUIRE(io(nullptr,deviceID(kPairs),streamID(kPairs),1,kAudioServerPlugInIOOperationReadInput,frames,&cycle,data,nullptr)==0&&data[0]==0);
    s->online.store(1);s->inputs.store(22);s->outputs.store(22);REQUIRE(devices().size()==22);
    REQUIRE(perform(nullptr,100,96000,nullptr)==0&&format(0).mSampleRate==96000);
    REQUIRE(perform(nullptr,100,0,nullptr)==kAudioDeviceUnsupportedFormatError);
    a={kAudioDevicePropertyNominalSampleRate,kAudioObjectPropertyScopeGlobal,0};Float64 rate=48000;
    REQUIRE(set(nullptr,100,0,&a,0,nullptr,sizeof(rate),&rate)==kAudioDeviceUnsupportedFormatError);
    REQUIRE(get(nullptr,9999,0,&a,0,nullptr,sizeof(rate),&bytes,&rate)==kAudioHardwareBadObjectError);
    REQUIRE(get(nullptr,100,0,&a,0,nullptr,1,&bytes,&rate)==kAudioHardwareBadPropertySizeError);
    // Exercise the same host callbacks used for a hot swap and a rate change.
    AudioServerPlugInHostInterface fakeHost{};
    fakeHost.PropertiesChanged=noteChange;
    fakeHost.RequestDeviceConfigurationChange=requestRate;
    host=&fakeHost;
    s->inputs.store(32);s->outputs.store(34);s->rate.store(48000);
    s->heartbeat.store(mach_absolute_time());poll();
    REQUIRE(listChanges==1 && rateRequests==0 && format(16).mSampleRate==48000);
    s->inputs.store(16);s->outputs.store(18);s->rate.store(96000);poll();poll();
    REQUIRE(listChanges==2 && rateRequests==17 && format(8).mSampleRate==96000);
    REQUIRE(!endpoints[16].alive && endpoints[8].alive);
    s->inputs.store(0);s->outputs.store(0);poll();
    REQUIRE(listChanges==3 && devices().empty());
    host=nullptr;
    // Concurrent readers never accept a partially overwritten stereo frame.
    auto history=std::make_unique<rme::History>();std::atomic<bool> done=false;std::atomic<unsigned> bad=0;
    std::thread writer([&]{for(int64_t i=0;i<300000;i++)history->write(7,i,float(i),-float(i));done=true;});
    std::thread reader([&]{int64_t i=0;while(!done.load()){float x,y;if(history->read(7,i,x,y)&&(x!=float(i)||y!=-float(i)))bad++;i=(i+1)%300000;}});
    writer.join();reader.join();REQUIRE(bad.load()==0);
    // Interleaved and planar HAL buffers map to the same channel numbering.
    struct Buffers{UInt32 count;AudioBuffer b[2];} buffers{};float first[8]={1,2,3,4,5,6,7,8},second[4]={9,10,11,12};
    buffers.count=2;buffers.b[0]={2,sizeof(first),first};buffers.b[1]={1,sizeof(second),second};auto* abl=reinterpret_cast<AudioBufferList*>(&buffers);
    REQUIRE(rme::framesIn(abl)==4&&rme::channelSample(abl,1,0)==3&&rme::channelSample(abl,1,1)==4&&rme::channelSample(abl,1,2)==10);
    rme::silence(abl);rme::addChannel(abl,1,2,.5f);REQUIRE(second[1]==.5f&&first[2]==0);
    REQUIRE(RMEChannelRouterFactory(nullptr,kAudioServerPlugInTypeUUID)==&pointer);
    std::cout<<"PASS: UFX 15+15, Digiface 17+16, named routes, one-way/odd/512ch layouts, device identity, all UFX channels, format validation, multi-reader audio, clocks, stale/NaN rejection, concurrent history, buffer layouts\n";
    shared.store(nullptr);return 0;
}
