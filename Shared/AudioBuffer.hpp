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
struct ChannelBuffer {
    float* data = nullptr;
    UInt32 stride = 0;
    UInt32 frames = 0;
    float read(UInt32 frame) const {
        if (frame >= frames) return 0;
        float value = data[frame * stride];
        return std::isfinite(value) ? value : 0;
    }
    void add(UInt32 frame, float value) const {
        if (frame < frames) data[frame * stride] += value;
    }
};
// Walk the hardware channels once per callback. Even buffers disabled by
// the audio host occupy their original positions in the channel order.
class ChannelCursor {
    const AudioBufferList* list_;
    UInt32 buffer_ = 0;
    UInt32 offset_;
public:
    explicit ChannelCursor(const AudioBufferList* list, UInt32 start = 0) : list_(list), offset_(start) {}
    ChannelBuffer next() {
        while (list_ && buffer_ < list_->mNumberBuffers) {
            const auto& buffer = list_->mBuffers[buffer_];
            auto stride = buffer.mNumberChannels;
            if (offset_ >= stride) {
                offset_ -= stride;
                ++buffer_;
                continue;
            }
            auto channel = offset_++;
            auto frames = buffer.mDataByteSize / sizeof(float) / stride;
            if (!buffer.mData || !frames) return {};
            return {static_cast<float*>(buffer.mData) + channel, stride, UInt32(frames)};
        }
        return {};
    }
};
inline void silence(AudioBufferList* b) {
    if(b)for(UInt32 i=0;i<b->mNumberBuffers;i++)if(b->mBuffers[i].mData)memset(b->mBuffers[i].mData,0,b->mBuffers[i].mDataByteSize);
}
inline void limit(AudioBufferList* b) {
    if(b)for(UInt32 i=0;i<b->mNumberBuffers;i++)if(auto* p=static_cast<float*>(b->mBuffers[i].mData))
        for(uint32_t n=0;n<b->mBuffers[i].mDataByteSize/sizeof(float);n++)p[n]=std::isfinite(p[n])?std::clamp(p[n],-1.f,1.f):0;
}
}
