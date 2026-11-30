#pragma once
#include <CoreAudio/CoreAudio.h>
#include <algorithm>
#include <cmath>
#include <cstring>
namespace rme {
inline uint32_t framesIn(const AudioBufferList* b) {
    if(!b||!b->mNumberBuffers)return 0;
    for(UInt32 i=0;i<b->mNumberBuffers;i++)if(b->mBuffers[i].mData&&b->mBuffers[i].mNumberChannels)
        return b->mBuffers[i].mDataByteSize/(sizeof(float)*b->mBuffers[i].mNumberChannels);
    return 0;
}
inline float channelSample(const AudioBufferList* b,uint32_t frame,uint32_t channel) {
    if(!b)return 0;
    for(UInt32 i=0;i<b->mNumberBuffers;i++) {
        const auto& x=b->mBuffers[i];
        if(channel<x.mNumberChannels) {
            auto index=uint64_t(frame)*x.mNumberChannels+channel;
            if(!x.mData||index>=x.mDataByteSize/sizeof(float))return 0;
            float value=static_cast<const float*>(x.mData)[index];return std::isfinite(value)?value:0;
        }channel-=x.mNumberChannels;
    }return 0;
}
inline void addChannel(AudioBufferList* b,uint32_t frame,uint32_t channel,float value) {
    if(!b)return;
    for(UInt32 i=0;i<b->mNumberBuffers;i++) {
        auto& x=b->mBuffers[i];
        if(channel<x.mNumberChannels) {
            auto index=uint64_t(frame)*x.mNumberChannels+channel;
            if(x.mData&&index<x.mDataByteSize/sizeof(float))static_cast<float*>(x.mData)[index]+=value;
            return;
        }channel-=x.mNumberChannels;
    }
}
inline void silence(AudioBufferList* b) {
    if(b)for(UInt32 i=0;i<b->mNumberBuffers;i++)if(b->mBuffers[i].mData)memset(b->mBuffers[i].mData,0,b->mBuffers[i].mDataByteSize);
}
inline void limit(AudioBufferList* b) {
    if(b)for(UInt32 i=0;i<b->mNumberBuffers;i++)if(auto* p=static_cast<float*>(b->mBuffers[i].mData))
        for(uint32_t n=0;n<b->mBuffers[i].mDataByteSize/sizeof(float);n++)p[n]=std::isfinite(p[n])?std::clamp(p[n],-1.f,1.f):0;
}
}
