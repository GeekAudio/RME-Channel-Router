#pragma once
#include <atomic>
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <mach/mach_time.h>

namespace rme {
constexpr uint32_t kMagic = 0x524d4531, kVersion = 3;
constexpr uint32_t kPairs = 256, kFrames = 16384, kPeriod = 512;
constexpr bool supportedSampleRate(uint64_t rate) { return rate >= 8000 && rate <= 768000; }
constexpr const char* kService = "com.geekaudio.RMEChannelRouter.Bridge";
using EndpointMask = std::bitset<kPairs * 2>;
struct SharedEndpointMask {
    std::atomic<uint64_t> revision{0};
    std::array<std::atomic<uint64_t>, kPairs * 2 / 64> words{};

    void store(const EndpointMask& mask) {
        auto writing = revision.fetch_or(1, std::memory_order_acq_rel) | 1;
        for (size_t i = 0; i < words.size(); ++i) {
            uint64_t word = 0;
            for (unsigned bit = 0; bit < 64; ++bit)
                if (mask[i * 64 + bit]) word |= uint64_t{1} << bit;
            words[i].store(word, std::memory_order_release);
        }
        revision.store(writing + 1, std::memory_order_release);
    }

    bool load(EndpointMask& mask) const {
        auto before = revision.load(std::memory_order_acquire);
        if (before & 1) return false;
        for (size_t i = 0; i < words.size(); ++i) {
            auto word = words[i].load(std::memory_order_acquire);
            for (unsigned bit = 0; bit < 64; ++bit)
                mask[i * 64 + bit] = (word >> bit) & 1;
        }
        return revision.load(std::memory_order_acquire) == before;
    }
};
inline double ticksPerSecond() {
    static const double value=[] { mach_timebase_info_data_t t{}; mach_timebase_info(&t);
        return 1e9 * double(t.denom) / double(t.numer); }();
    return value;
}
inline uint64_t pack(float l, float r) {
    uint32_t a,b; memcpy(&a,&l,4); memcpy(&b,&r,4); return uint64_t(a)|(uint64_t(b)<<32);
}
inline void unpack(uint64_t v,float& l,float& r) {
    uint32_t a=uint32_t(v),b=uint32_t(v>>32); memcpy(&l,&a,4); memcpy(&r,&b,4);
}
struct Slot { std::atomic<uint64_t> tag{UINT64_MAX}, stereo{0}; };
static_assert(std::atomic<uint64_t>::is_always_lock_free, "RT audio needs lock-free 64-bit atomics");
struct History {
    Slot slots[kFrames];
    static uint64_t tagFor(uint32_t generation,int64_t frame) {
        return (uint64_t(generation & 0xffff)<<48)|(uint64_t(frame)&0x0000ffffffffffffULL);
    }
    void write(uint32_t generation,int64_t frame,float l,float r) {
        if(frame<0)return;
        auto& s=slots[uint64_t(frame)%kFrames];
        s.tag.store(UINT64_MAX,std::memory_order_release);
        s.stereo.store(pack(std::isfinite(l)?l:0,std::isfinite(r)?r:0),std::memory_order_release);
        s.tag.store(tagFor(generation,frame),std::memory_order_release);
    }
    bool read(uint32_t generation,int64_t frame,float& l,float& r) const {
        l=r=0; if(frame<0)return false;
        const auto& s=slots[uint64_t(frame)%kFrames]; auto tag=tagFor(generation,frame);
        if(s.tag.load(std::memory_order_acquire)!=tag)return false;
        auto v=s.stereo.load(std::memory_order_acquire);
        if(s.tag.load(std::memory_order_acquire)!=tag)return false;
        unpack(v,l,r); return true;
    }
};
struct Clock { uint64_t host=0; int64_t sample=0; uint32_t generation=0,rate=44100; };
struct SharedText {
    static constexpr unsigned kBytes = 192;
    std::atomic<uint32_t> revision{0};
    std::atomic<uint64_t> words[kBytes / 8]{};
    void store(const std::string& value) {
        char bytes[kBytes]{};
        auto length = std::min(value.size(), size_t(kBytes - 1));
        // Do not split a UTF-8 sequence at the end of the fixed storage.
        if (length < value.size())
            while (length && (static_cast<unsigned char>(value[length]) & 0xc0) == 0x80) --length;
        memcpy(bytes, value.data(), length);
        revision.fetch_add(1,std::memory_order_acq_rel);
        for (unsigned i = 0; i < kBytes / 8; ++i) {
            uint64_t word;
            memcpy(&word, bytes + i * 8, 8);
            words[i].store(word, std::memory_order_release);
        }
        revision.fetch_add(1,std::memory_order_release);
    }
    std::string load() const {
        char bytes[kBytes]{};
        for (int attempt=0;attempt<4;++attempt) {
            auto before=revision.load(std::memory_order_acquire);
            if(before&1)continue;
            for (unsigned i=0;i<kBytes/8;++i) {
                auto word=words[i].load(std::memory_order_acquire);
                memcpy(bytes+i*8,&word,8);
            }
            if(revision.load(std::memory_order_acquire)==before)return bytes;
        }
        return {};
    }
};
struct Shared {
    uint32_t magic=kMagic,version=kVersion;
    std::atomic<uint32_t> sequence{0},generation{1},rate{44100},inputs{0},outputs{0},online{0},recordingUsesOutputLabels{1},metadataVersion{0};
    std::atomic<uint64_t> host{0},sample{0},heartbeat{0};
    std::atomic<uint64_t> inputFrames{0},outputFrames{0},missingOutputFrames{0};
    SharedText inputNames[kPairs],outputNames[kPairs];
    History playback[kPairs],recording[kPairs];
    // Output pair IDs occupy the first half; input pair IDs occupy the second.
    SharedEndpointMask hiddenEndpoints;
    void publishClock(const Clock& c) {
        sequence.fetch_add(1,std::memory_order_acq_rel);
        host.store(c.host,std::memory_order_relaxed);sample.store(c.sample,std::memory_order_relaxed);
        sequence.fetch_add(1,std::memory_order_release);
    }
    bool clock(Clock& c) const {
        for(int i=0;i<4;i++) {
            auto a=sequence.load(std::memory_order_acquire);if(a&1)continue;
            c.host=host.load(std::memory_order_relaxed);c.sample=int64_t(sample.load(std::memory_order_relaxed));
            c.generation=generation.load(std::memory_order_acquire);c.rate=rate.load(std::memory_order_acquire);
            if(sequence.load(std::memory_order_acquire)==a)return c.host!=0 && supportedSampleRate(c.rate);
        } return false;
    }
    bool alive() const {
        auto h=heartbeat.load(std::memory_order_acquire),now=mach_absolute_time();
        return online.load(std::memory_order_acquire)&&h&&now>=h&&now-h<ticksPerSecond()*2;
    }
};
class Mapping {
    Shared* ptr_=nullptr; size_t mappedBytes_=0;
public:
    Mapping()=default; Mapping(const Mapping&)=delete; Mapping& operator=(const Mapping&)=delete;
    ~Mapping();
    bool open(const char* service=kService,bool privileged=true);
    void close();
    Shared* get() const{return ptr_;}
};
}
