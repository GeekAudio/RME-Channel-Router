#pragma once
#import <CoreAudio/CATapDescription.h>
#import <CoreAudio/AudioHardwareTapping.h>
#include "AudioDevices.hpp"
#include "../Shared/AudioBuffer.hpp"
#include <dlfcn.h>
#include <libproc.h>
#include <set>
namespace rme {
template<class FindOwner>
NSString* applicationOwner(pid_t pid, NSString* processBundle, FindOwner findOwner) {
    // WebKit may be launched by launchd rather than by the application it serves.
    if ([processBundle hasPrefix:@"com.apple.WebKit."]) {
        using ResponsiblePID = pid_t(*)(pid_t);
        static const auto responsiblePID = reinterpret_cast<ResponsiblePID>(
            dlsym(RTLD_DEFAULT,"responsibility_get_pid_responsible_for_pid"));
        if (responsiblePID)
            if (NSString* owner = findOwner(responsiblePID(pid))) return owner;
    }
    for (int depth = 0; depth < 16 && pid > 1; ++depth) {
        if (NSString* owner = findOwner(pid)) return owner;
        struct proc_bsdinfo info{};
        if (proc_pidinfo(pid,PROC_PIDTBSDINFO,0,&info,sizeof(info)) != sizeof(info)) break;
        pid = info.pbi_ppid;
    }
    return nil;
}

inline NSArray<NSNumber*>* processObjects(NSString* bundle){
    NSMutableSet<NSNumber*>* roots=[NSMutableSet set];
    for(NSRunningApplication* app in NSWorkspace.sharedWorkspace.runningApplications)if([app.bundleIdentifier isEqualToString:bundle])[roots addObject:@(app.processIdentifier)];
    NSMutableArray<NSNumber*>* result=[NSMutableArray array];
    for(auto object:objects(kAudioObjectSystemObject,kAudioHardwarePropertyProcessObjectList)){
        auto pid=property<pid_t>(object,kAudioProcessPropertyPID);if(pid<=1||pid==getpid())continue;
        NSString* processBundle=stringProperty(object,kAudioProcessPropertyBundleID);
        bool match=[processBundle isEqualToString:bundle] ||
            (roots.count && applicationOwner(pid,processBundle,[&](pid_t candidate) {
                return [roots containsObject:@(candidate)] ? bundle : nil;
            }));
        if(match)[result addObject:@(object)];
    }
    return [result sortedArrayUsingSelector:@selector(compare:)];
}

inline NSArray<NSString*>* playingApplicationBundles() {
    NSMutableDictionary<NSNumber*,NSString*>* roots = [NSMutableDictionary dictionary];
    NSMutableSet<NSString*>* applications = [NSMutableSet set];
    for (NSRunningApplication* app in NSWorkspace.sharedWorkspace.runningApplications) {
        NSString* bundle = app.bundleIdentifier;
        if (app.activationPolicy != NSApplicationActivationPolicyRegular || !bundle) continue;
        roots[@(app.processIdentifier)] = bundle;
        [applications addObject:bundle];
    }
    NSMutableSet<NSString*>* playing = [NSMutableSet set];
    for (auto object : objects(kAudioObjectSystemObject,kAudioHardwarePropertyProcessObjectList)) {
        if (!property<UInt32>(object,kAudioProcessPropertyIsRunningOutput)) continue;
        auto pid = property<pid_t>(object,kAudioProcessPropertyPID);
        if (pid <= 1 || pid == getpid()) continue;
        NSString* bundle = stringProperty(object,kAudioProcessPropertyBundleID);
        NSString* owner = [applications containsObject:bundle] ? bundle :
            applicationOwner(pid,bundle,[&](pid_t candidate) { return roots[@(candidate)]; });
        if (owner) [playing addObject:owner];
    }
    return [playing.allObjects sortedArrayUsingSelector:@selector(compare:)];
}
class ProcessRoute {
    AudioObjectID tap_=0;AudioDeviceID aggregate_=0;AudioDeviceIOProcID io_=nullptr;
    CATapDescription* description_=nil;NSArray<NSNumber*>* processes_=nil;
    uint32_t tapChannel_=0,outputChannel_=0;bool mono_=false;std::atomic<float> gain_{1};
    static OSStatus callback(AudioDeviceID,const AudioTimeStamp*,const AudioBufferList* in,const AudioTimeStamp*,AudioBufferList* out,const AudioTimeStamp*,void* c){
        auto* self=static_cast<ProcessRoute*>(c);silence(out);auto frames=std::min(framesIn(in),framesIn(out));float gain=self->gain_.load();
        ChannelCursor inputs(in, self->tapChannel_), outputs(out, self->outputChannel_);
        auto inputLeft = inputs.next(), inputRight = inputs.next();
        auto outputLeft = outputs.next(), outputRight = outputs.next();
        for (uint32_t f=0; f<frames; ++f) {
            float l = gain * inputLeft.read(f), r = gain * inputRight.read(f);
            outputLeft.add(f,self->mono_ ? (l+r)*0.5f : l);
            if (!self->mono_) outputRight.add(f,r);
        }
        limit(out);return 0;
    }
public:
    std::string bundle,outputName;int savedPair=0,pair=0;std::string error;
    ~ProcessRoute(){stop();}
    bool active()const{return io_!=nullptr;}
    void stop(){
        // Stop reading first: MutedWhenTapped immediately restores the original audio path.
        if(io_){AudioDeviceStop(aggregate_,io_);AudioDeviceDestroyIOProcID(aggregate_,io_);io_=nullptr;}
        if(aggregate_){AudioHardwareDestroyAggregateDevice(aggregate_);aggregate_=0;}
        if(tap_){AudioHardwareDestroyProcessTap(tap_);tap_=0;}description_=nil;processes_=nil;
    }
    void setGain(float value){gain_.store(std::clamp(value,0.f,1.f));}
    void start(AudioDeviceID device,int target,float gain,NSArray<NSNumber*>* processes){
        stop();pair=target;setGain(gain);error.clear();if(!processes.count)return;
        auto outputs=channels(device,kAudioObjectPropertyScopeOutput);
        if(target<0||uint32_t(target*2)>=outputs)throw std::runtime_error("目标输出通道当前不可用。");
        try{
            description_=[[CATapDescription alloc] initStereoMixdownOfProcesses:processes];
            description_.name=[@"RME Router · " stringByAppendingString:@(bundle.c_str())];description_.privateTap=YES;description_.muteBehavior=CATapMutedWhenTapped;
            if(@available(macOS 26.0,*))description_.processRestoreEnabled=NO;
            check(AudioHardwareCreateProcessTap(description_,&tap_),"创建应用音频分流（请允许系统音频录制）");
            auto tapFormat=property<AudioStreamBasicDescription>(tap_,kAudioTapPropertyFormat);
            if(tapFormat.mChannelsPerFrame!=2||tapFormat.mBitsPerChannel!=32||!(tapFormat.mFormatFlags&kAudioFormatFlagIsFloat))throw std::runtime_error("进程音频不是受支持的立体声 Float32 格式。");
            NSString* physicalUID=stringProperty(device,kAudioDevicePropertyDeviceUID);
            NSString* tapUID=stringProperty(tap_,kAudioTapPropertyUID);
            NSDictionary* config=@{@kAudioAggregateDeviceNameKey:@"RME Router Private Route",@kAudioAggregateDeviceUIDKey:NSUUID.UUID.UUIDString,
                @kAudioAggregateDeviceIsPrivateKey:@YES,@kAudioAggregateDeviceIsStackedKey:@NO,
                @kAudioAggregateDeviceMainSubDeviceKey:physicalUID,@kAudioAggregateDeviceClockDeviceKey:physicalUID,
                @kAudioAggregateDeviceSubDeviceListKey:@[@{@kAudioSubDeviceUIDKey:physicalUID}],
                @kAudioAggregateDeviceTapListKey:@[@{@kAudioSubTapUIDKey:tapUID,@kAudioSubTapDriftCompensationKey:@YES,@kAudioSubTapDriftCompensationQualityKey:@(kAudioAggregateDriftCompensationHighQuality)}],
                @kAudioAggregateDeviceTapAutoStartKey:@YES};
            check(AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)config,&aggregate_),"创建应用输出设备");
            auto totalInputs=channels(aggregate_,kAudioObjectPropertyScopeInput);
            if(totalInputs!=channels(device,kAudioObjectPropertyScopeInput)+2||channels(aggregate_,kAudioObjectPropertyScopeOutput)!=outputs||!floatStreams(aggregate_,kAudioObjectPropertyScopeInput)||!floatStreams(aggregate_,kAudioObjectPropertyScopeOutput))throw std::runtime_error("应用输出设备的通道布局不匹配。");
            tapChannel_=totalInputs-2;outputChannel_=target*2;mono_=outputChannel_+1==outputs;
            check(AudioDeviceCreateIOProcID(aggregate_,callback,this,&io_),"创建应用路由回调");check(AudioDeviceStart(aggregate_,io_),"启动应用路由");processes_=processes;
        }catch(...){stop();throw;}
    }
    void refresh(AudioDeviceID device,float gain){
        auto p=processObjects(@(bundle.c_str()));setGain(gain);
        if([p isEqualToArray:processes_]&&active())return;
        start(device,pair,gain,p);
    }
};
}
