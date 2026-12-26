#pragma once
#include "AudioDevices.hpp"
#include "../Shared/Bridge.hpp"
#include "../Shared/AudioBuffer.hpp"
#include <sys/file.h>
namespace rme {
class PhysicalBridge {
    bool outputLabels_=true,ownsBridge_=false;Mapping mapping_;AudioDeviceIOProcID io_=nullptr;int lockFD_=-1;
    EndpointMask hiddenEndpoints_;
    bool anchored_=false;double firstSample_=0;int64_t counter_=0;uint32_t generation_=1;
    const double ticks_=ticksPerSecond();
    static OSStatus callback(AudioDeviceID,const AudioTimeStamp*,const AudioBufferList* in,const AudioTimeStamp* it,AudioBufferList* out,const AudioTimeStamp* ot,void* context){
        static_cast<PhysicalBridge*>(context)->process(in,it,out,ot);return 0;
    }
    void process(const AudioBufferList* in,const AudioTimeStamp* it,AudioBufferList* out,const AudioTimeStamp* ot){
        auto* s=mapping_.get();if(!s)return;silence(out);
        uint32_t inf=framesIn(in),outf=framesIn(out);
        const auto valid = kAudioTimeStampHostTimeValid | kAudioTimeStampSampleTimeValid;
        if (!inputCount || !it || (it->mFlags & valid) != valid) it = ot;
        if (!it || (it->mFlags & valid) != valid) return;
        if(!anchored_){firstSample_=it->mSampleTime;anchored_=true;}
        auto frame=int64_t(std::llround(it->mSampleTime-firstSample_));
        if(frame<0||frame<counter_){s->online.store(0);return;} // A discontinuity is handled by the control queue.
        counter_=frame;
        s->publishClock({it->mHostTime,frame,generation_,rate});
        s->heartbeat.store(mach_absolute_time(),std::memory_order_release);s->online.store(1,std::memory_order_release);
        ChannelCursor inputs(in);
        for (uint32_t p=0; p<pairCount(inputCount); ++p) {
            auto left = inputs.next();
            auto right = p*2+1 < inputCount ? inputs.next() : left;
            for (uint32_t f=0; f<inf; ++f)
                s->recording[p].write(generation_,frame+f,left.read(f),right.read(f));
        }
        int64_t outputFrame=frame;
        if(ot&&(ot->mFlags&kAudioTimeStampHostTimeValid))outputFrame+=int64_t(std::llround((double(ot->mHostTime)-double(it->mHostTime))*rate/ticks_));
        uint64_t missing=0;
        ChannelCursor outputs(out);
        for (uint32_t p=0; p<pairCount(outputCount); ++p) {
            auto left = outputs.next();
            auto right = outputs.next();
            bool mono = p*2+1 == outputCount;
            for (uint32_t f=0; f<outf; ++f) {
                float l=0,r=0;
                if (!s->playback[p].read(generation_,outputFrame+f,l,r)) missing++;
                left.add(f, mono ? (l+r)*0.5f : l);
                if (!mono) right.add(f,r);
            }
        }
        limit(out);s->inputFrames.fetch_add(inf,std::memory_order_relaxed);s->outputFrames.fetch_add(outf,std::memory_order_relaxed);s->missingOutputFrames.fetch_add(missing,std::memory_order_relaxed);
    }
public:
    AudioDeviceID device=0;uint32_t inputCount=0,outputCount=0,rate=44100;
    ~PhysicalBridge(){stop();}
    Shared* shared()const{return mapping_.get();}
    void setHiddenEndpoints(const EndpointMask& hidden) {
        hiddenEndpoints_ = hidden;
        if (ownsBridge_ && shared()) shared()->hiddenEndpoints.store(hiddenEndpoints_);
    }
    void setRecordingLabels(bool value) {
        outputLabels_ = value;
        if (ownsBridge_) {
            const bool alias = value && deviceFamily(device) == HardwareFamily::TotalMix;
            if (auto* s = mapping_.get(); s && s->recordingUsesOutputLabels.exchange(alias) != alias)
                s->metadataVersion.fetch_add(1);
        }
    }
    bool running()const{return io_!=nullptr;}
    void start(AudioDeviceID id){
        stop();device=id;
        inputCount=channels(id,kAudioObjectPropertyScopeInput);outputCount=channels(id,kAudioObjectPropertyScopeOutput);
        rate=uint32_t(std::llround(property<Float64>(id,kAudioDevicePropertyNominalSampleRate)));
        if(!isSelectableHardware(id)||(!inputCount&&!outputCount)||inputCount>kPairs*2||outputCount>kPairs*2)throw std::runtime_error("不支持此设备的通道布局（每个方向支持 0 至 512 路，按立体声配对）。");
        if(!supportedSampleRate(rate)||!floatStreams(id,kAudioObjectPropertyScopeInput)||!floatStreams(id,kAudioObjectPropertyScopeOutput))throw std::runtime_error("设备需要提供 8–768 kHz 的 Float32 PCM 音频流。");
        NSString* path=[NSTemporaryDirectory() stringByAppendingPathComponent:@"com.geekaudio.rme.engine.lock"];
        lockFD_=open(path.fileSystemRepresentation,O_RDWR|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);
        if(lockFD_<0||flock(lockFD_,LOCK_EX|LOCK_NB)){stop();throw std::runtime_error("另一个 RME Channel Router 实例正在运行。");}
        ownsBridge_=true;
        if(!mapping_.open()){stop();throw std::runtime_error("无法连接音频桥。请使用完整安装包安装 App 与驱动，并从“应用程序”启动。");}
        auto* s=mapping_.get();s->online.store(0);s->heartbeat.store(0);s->host.store(0);
        generation_=(s->generation.fetch_add(1)+1)&0xffff;if(!generation_)generation_=1;s->generation.store(generation_);
        for (unsigned p = 0; p < pairCount(inputCount); ++p) s->inputNames[p].store(devicePairName(id,true,p,inputCount));
        for (unsigned p = 0; p < pairCount(outputCount); ++p) s->outputNames[p].store(devicePairName(id,false,p,outputCount));
        s->recordingUsesOutputLabels.store(outputLabels_ && deviceFamily(id) == HardwareFamily::TotalMix);
        s->hiddenEndpoints.store(hiddenEndpoints_);
        s->inputs.store(inputCount);
        s->outputs.store(outputCount);
        s->rate.store(rate);
        s->metadataVersion.fetch_add(1);
        s->inputFrames.store(0);s->outputFrames.store(0);s->missingOutputFrames.store(0);
        anchored_=false;counter_=0;
        try{check(AudioDeviceCreateIOProcID(device,callback,this,&io_),"创建 RME 音频桥");check(AudioDeviceStart(device,io_),"启动 RME 音频桥");}catch(...){stop();throw;}
    }
    void stop(){
        if(io_){AudioDeviceStop(device,io_);AudioDeviceDestroyIOProcID(device,io_);io_=nullptr;}
        if (ownsBridge_) {
            if (auto* s = mapping_.get()) {
                s->online.store(0);
                s->heartbeat.store(0);
                s->inputs.store(0);
                s->outputs.store(0);
                s->metadataVersion.fetch_add(1);
            }
        }
        ownsBridge_=false;
        if(lockFD_>=0){flock(lockFD_,LOCK_UN);close(lockFD_);lockFD_=-1;}
    }
};
}
