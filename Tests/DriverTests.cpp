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
    for (auto name : {"Fireface 800", "Fireface UCX II", "Babyface Pro FS", "Digiface AES",
                      "Digiface USB", "Digiface Ravenna", "MADIface XT II", "HDSPe MADI FX",
                      "HDSP 9632", "HDSPe AoX-D", "Hammerfall DSP", "Multiface II", "RayDAT",
                      "USB.IO", "USB.MADI", "RME RPM"}) {
        REQUIRE(hardwareFamily("",name,"","") == HardwareFamily::TotalMix);
    }
    REQUIRE(hardwareFamily("","Class Compliant","ADI-2/4 Pro SE","") == HardwareFamily::RME);
    REQUIRE(hardwareFamily("RME-Audio","ADI-2 DAC FS","","") == HardwareFamily::RME);
    REQUIRE(hardwareFamily("","OctaMic XTC","","") == HardwareFamily::RME);
    REQUIRE(hardwareFamily("","Audio","","de_RME_driver_USBAudioEngine:0") == HardwareFamily::RME);
    REQUIRE(hardwareFamily("","Audio","","RMEUSBDevice-160") == HardwareFamily::RME);
    REQUIRE(hardwareFamily("RME","Digiface USB","","com.geekaudio.rme.input.1") == HardwareFamily::Other);
    REQUIRE(hardwareFamily("ACME","USB Audio","","test:0") == HardwareFamily::Other);
    auto storage=std::make_unique<rme::Shared>();shared.store(storage.get());auto* s=storage.get();
    REQUIRE(devices().empty());
    s->inputs.store(30);s->outputs.store(30);
    s->inputNames[0].store("AN 1/2");s->inputNames[4].store("Mic 9/10");
    s->outputNames[0].store("AN 1/2");s->outputNames[4].store("PH 9/10");
    s->generation.store(42);s->heartbeat.store(mach_absolute_time());s->online.store(1);s->publishClock({mach_absolute_time(),4096,42,44100});
    fallbackHost=mach_absolute_time();
    poll();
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
    s->outputNames[7].store("ADAT 1/2");
    s->metadataVersion.fetch_add(1);poll();
    REQUIRE(endpointName(7)=="RME 播放 · 𝟣𝟧/𝟣𝟨 · ADAT 1/2");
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
    poll();
    REQUIRE(devices().size()==33 && count(true)==16 && count(false)==17);
    REQUIRE(label(16)=="Phones" && label(kPairs+15)=="ADAT 31/32");
    REQUIRE(endpointName(0)=="RME 播放 · ADAT 𝟢𝟣/𝟢𝟤");
    REQUIRE(endpointName(kPairs)=="RME 录制 · ADAT 𝟢𝟣/𝟢𝟤");
    REQUIRE(endpointName(16)=="RME 播放 · Phones 𝟥𝟥/𝟥𝟦");
    for (unsigned n=1;n<16;n++) {
        REQUIRE(endpointName(n-1)<endpointName(n));
        REQUIRE(endpointName(kPairs+n-1)<endpointName(kPairs+n));
    }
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
    s->inputs.store(9);s->outputs.store(0);poll();REQUIRE(devices().size()==5 && label(kPairs+4)=="ADAT 9/10");
    s->inputNames[4].store("Mic 9");
    s->metadataVersion.fetch_add(1);poll();
    REQUIRE(endpointName(kPairs+4)=="RME 录制 · Mic 𝟢𝟫");
    s->inputs.store(0);s->outputs.store(512);poll();REQUIRE(devices().size()==256 && count(true)==0);
    REQUIRE(endpointName(0)=="RME 播放 · 𝟢𝟢𝟣/𝟢𝟢𝟤 · ADAT");
    for (unsigned n=1;n<kPairs;n++) REQUIRE(endpointName(n-1)<endpointName(n));
    s->inputs.store(0);s->outputs.store(0);poll();REQUIRE(devices().empty());
    Float64 sample=0;UInt64 stamp=0,seed=0;REQUIRE(zero(nullptr,100,1,&sample,&stamp,&seed)==0&&sample==4096&&seed==42&&stamp>0);
    // Session IDs and frame tags reject stale or overwritten audio.
    float l=0,r=0;REQUIRE(!s->playback[0].read(43,8192,l,r)&&l==0&&r==0);
    s->playback[0].write(42,8192+kFrames,.75f,-.75f);REQUIRE(!s->playback[0].read(42,8192,l,r));
    s->playback[0].write(42,0,NAN,INFINITY);REQUIRE(s->playback[0].read(42,0,l,r)&&l==0&&r==0);
    s->online.store(0);std::fill(std::begin(data),std::end(data),1.f);
    REQUIRE(io(nullptr,deviceID(kPairs),streamID(kPairs),1,kAudioServerPlugInIOOperationReadInput,frames,&cycle,data,nullptr)==0&&data[0]==0);
    s->online.store(1);s->inputs.store(22);s->outputs.store(22);poll();REQUIRE(devices().size()==22);
    REQUIRE(perform(nullptr,100,96000,nullptr)==0&&format(0).mSampleRate==96000);
    REQUIRE(perform(nullptr,100,0,nullptr)==kAudioDeviceUnsupportedFormatError);
    a={kAudioDevicePropertyNominalSampleRate,kAudioObjectPropertyScopeGlobal,0};Float64 rate=48000;
    REQUIRE(set(nullptr,100,0,&a,0,nullptr,sizeof(rate),&rate)==kAudioDeviceUnsupportedFormatError);
    REQUIRE(get(nullptr,9999,0,&a,0,nullptr,sizeof(rate),&bytes,&rate)==kAudioHardwareBadObjectError);
    REQUIRE(get(nullptr,100,0,&a,0,nullptr,1,&bytes,&rate)==kAudioHardwareBadPropertySizeError);
    // Exercise the same host callbacks used for a hot swap and a rate change.
    s->inputs.store(0);s->outputs.store(0);poll();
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
    // Swap one hidden playback pair for another without changing the device count.
    EndpointMask hidden;
    hidden.set(0);
    hidden.set(kPairs + 1);
    s->hiddenEndpoints.store(hidden);poll();
    REQUIRE(listChanges==3 && devices().size()==15 && !endpoints[0].alive && !endpoints[kPairs+1].alive);
    REQUIRE(endpoints[1].alive && endpoints[kPairs].alive);
    hidden.reset(0);hidden.set(1);
    s->hiddenEndpoints.store(hidden);poll();poll();
    REQUIRE(listChanges==4 && devices().size()==15 && endpoints[0].alive && !endpoints[1].alive);
    a={kAudioPlugInPropertyTranslateUIDToDevice,kAudioObjectPropertyScopeGlobal,0};
    auto hiddenUID=str(uid(1));
    AudioObjectID translated=0;
    REQUIRE(get(nullptr,1,0,&a,sizeof(hiddenUID),&hiddenUID,sizeof(translated),&bytes,&translated)==0 && translated==kAudioObjectUnknown);
    CFRelease(hiddenUID);
    auto visibleUID=str(uid(0));
    REQUIRE(get(nullptr,1,0,&a,sizeof(visibleUID),&visibleUID,sizeof(translated),&bytes,&translated)==0 && translated==deviceID(0));
    CFRelease(visibleUID);
    hidden.set();
    s->hiddenEndpoints.store(hidden);poll();
    REQUIRE(listChanges==5 && devices().empty() && s->online.load()==1 && count(false)==9);
    // A new writer can take over if the previous app exited during a mask update.
    s->hiddenEndpoints.revision.fetch_or(1);poll();
    REQUIRE(listChanges==5 && devices().empty());
    s->hiddenEndpoints.store({});poll();
    REQUIRE(listChanges==6 && devices().size()==17 && endpoints[0].alive && format(0).mSampleRate==96000);
    s->inputs.store(0);s->outputs.store(0);poll();
    REQUIRE(listChanges==7 && devices().empty());
    // Exercise high-rate stereo, asymmetric converter mode and large MADI/AoX-style layouts.
    struct Layout { unsigned inputs, outputs, rate; };
    for (auto layout : std::array<Layout,7>{{{2,2,768000},{0,2,705600},{6,8,192000},
        {12,12,48000},{64,64,48000},{194,196,48000},{512,512,48000}}}) {
        s->inputs.store(layout.inputs);
        s->outputs.store(layout.outputs);
        s->rate.store(layout.rate);
        s->heartbeat.store(mach_absolute_time());
        poll();poll();
        REQUIRE(devices().size()==pairCount(layout.inputs)+pairCount(layout.outputs));
        REQUIRE(endpoints[pairCount(layout.outputs)-1].alive);
        REQUIRE(format(0).mSampleRate==layout.rate);
        Clock clock{};
        REQUIRE(s->clock(clock) && clock.rate==layout.rate);
    }
    REQUIRE(perform(nullptr,100,768001,nullptr)==kAudioDeviceUnsupportedFormatError);
    host=nullptr;
    // Concurrent readers never accept a partially overwritten stereo frame.
    auto history=std::make_unique<rme::History>();std::atomic<bool> done=false;std::atomic<unsigned> bad=0;
    std::thread writer([&]{for(int64_t i=0;i<300000;i++)history->write(7,i,float(i),-float(i));done=true;});
    std::thread reader([&]{int64_t i=0;while(!done.load()){float x,y;if(history->read(7,i,x,y)&&(x!=float(i)||y!=-float(i)))bad++;i=(i+1)%300000;}});
    writer.join();reader.join();REQUIRE(bad.load()==0);
    // Interleaved and planar HAL buffers map to the same channel numbering.
    struct Buffers{UInt32 count;AudioBuffer b[2];} buffers{};float first[8]={1,2,3,4,5,6,7,8},second[4]={9,10,11,12};
    buffers.count=2;buffers.b[0]={2,sizeof(first),first};buffers.b[1]={1,sizeof(second),second};auto* abl=reinterpret_cast<AudioBufferList*>(&buffers);
    ChannelCursor inputs(abl);
    REQUIRE(framesIn(abl)==4 && inputs.next().read(1)==3 && inputs.next().read(1)==4 && inputs.next().read(1)==10);
    REQUIRE(inputs.next().read(0)==0);
    silence(abl);
    ChannelCursor(abl,2).next().add(1,.5f);
    REQUIRE(second[1]==.5f && first[2]==0);
    buffers.b[0].mData=nullptr;
    ChannelCursor skipped(abl);
    REQUIRE(skipped.next().read(0)==0 && skipped.next().read(0)==0 && skipped.next().read(1)==.5f);
    struct WideBuffers { UInt32 count; AudioBuffer b[512]; } wide{};
    float samples[512]{};
    wide.count=512;
    for (unsigned n=0;n<512;++n) wide.b[n]={1,sizeof(float),&samples[n]};
    auto* planar=reinterpret_cast<AudioBufferList*>(&wide);
    ChannelCursor output(planar);
    for (unsigned n=0;n<512;++n) output.next().add(0,float(n));
    for (unsigned n=0;n<512;++n) REQUIRE(samples[n]==float(n));
    REQUIRE(ChannelCursor(planar,511).next().read(0)==511);
    REQUIRE(RMEChannelRouterFactory(nullptr,kAudioServerPlugInTypeUUID)==&pointer);
    std::cout<<"PASS: channel layouts, live endpoint selection and HAL notifications, named routes, device identity, all UFX channels, format validation, multi-reader audio, clocks, stale/NaN rejection, concurrent history, buffer layouts\n";
    shared.store(nullptr);return 0;
}
