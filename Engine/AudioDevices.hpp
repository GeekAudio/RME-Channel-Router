#pragma once
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#include <CoreAudio/CoreAudio.h>
#include <vector>
#include <string>
#include <stdexcept>
#include "../Shared/ChannelLayout.hpp"
namespace rme {
inline AudioObjectPropertyAddress address(UInt32 selector,UInt32 scope=kAudioObjectPropertyScopeGlobal){return {selector,scope,kAudioObjectPropertyElementMain};}
template<class T>T property(AudioObjectID id,UInt32 selector,UInt32 scope=kAudioObjectPropertyScopeGlobal){T value{};auto a=address(selector,scope);UInt32 n=sizeof(value);if(AudioObjectGetPropertyData(id,&a,0,nullptr,&n,&value))return {};return value;}
inline NSString* stringProperty(AudioObjectID id,UInt32 selector){auto v=property<CFStringRef>(id,selector);return v?CFBridgingRelease(v):@"";}
inline std::vector<AudioObjectID> objects(AudioObjectID id,UInt32 selector,UInt32 scope=kAudioObjectPropertyScopeGlobal){
    auto a=address(selector,scope);UInt32 n=0;if(AudioObjectGetPropertyDataSize(id,&a,0,nullptr,&n)||n>1024*1024)return {};
    std::vector<AudioObjectID> v(n/sizeof(AudioObjectID));if(n&&AudioObjectGetPropertyData(id,&a,0,nullptr,&n,v.data()))return {};v.resize(n/sizeof(AudioObjectID));return v;
}
inline uint32_t channels(AudioDeviceID id,UInt32 scope){
    auto a=address(kAudioDevicePropertyStreamConfiguration,scope);UInt32 n=0;
    if(AudioObjectGetPropertyDataSize(id,&a,0,nullptr,&n)||n<offsetof(AudioBufferList,mBuffers)||n>65536)return 0;
    std::vector<uint8_t> storage(n);auto* b=reinterpret_cast<AudioBufferList*>(storage.data());if(AudioObjectGetPropertyData(id,&a,0,nullptr,&n,b))return 0;
    uint32_t count=0;for(UInt32 i=0;i<b->mNumberBuffers;i++)count+=b->mBuffers[i].mNumberChannels;return count;
}
inline void check(OSStatus status,const char* context){if(status)throw std::runtime_error(std::string(context)+" (Core Audio "+std::to_string(status)+")");}
inline NSString* deviceKey(AudioDeviceID id) {
    auto key = hardwareKey(stringProperty(id,kAudioDevicePropertyDeviceUID).UTF8String,
                           stringProperty(id,kAudioDevicePropertyModelUID).UTF8String,
                           stringProperty(id,kAudioObjectPropertySerialNumber).UTF8String,
                           stringProperty(id,kAudioObjectPropertyName).UTF8String);
    return @(key.c_str());
}
inline NSString* channelName(AudioDeviceID id, UInt32 scope, UInt32 channel) {
    AudioObjectPropertyAddress a{kAudioObjectPropertyElementName,scope,channel};
    CFStringRef name = nullptr;
    UInt32 size = sizeof(name);
    if (AudioObjectGetPropertyData(id,&a,0,nullptr,&size,&name) || !name) return @"";
    return CFBridgingRelease(name);
}
inline std::string devicePairName(AudioDeviceID id, bool input, unsigned pair, unsigned channels) {
    auto scope = input ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput;
    auto first = channelName(id,scope,pair*2+1);
    if (pair*2+1 == channels) return first.length ? first.UTF8String : "CH " + std::to_string(channels);
    return pairLabel(first.UTF8String,
                     channelName(id,scope,pair*2+2).UTF8String,pair);
}
inline HardwareFamily deviceFamily(AudioDeviceID id) {
    return hardwareFamily(stringProperty(id,kAudioObjectPropertyManufacturer).UTF8String,
                          stringProperty(id,kAudioObjectPropertyName).UTF8String,
                          stringProperty(id,kAudioDevicePropertyModelUID).UTF8String,
                          stringProperty(id,kAudioDevicePropertyDeviceUID).UTF8String);
}
inline bool isSelectableHardware(AudioDeviceID id) {
    const auto transport = property<UInt32>(id,kAudioDevicePropertyTransportType);
    if (transport == kAudioDeviceTransportTypeVirtual || transport == kAudioDeviceTransportTypeAggregate ||
        [stringProperty(id,kAudioDevicePropertyDeviceUID) hasPrefix:@"com.geekaudio.rme."]) return false;
    return transport == kAudioDeviceTransportTypeUSB ||
           transport == kAudioDeviceTransportTypeFireWire || transport == kAudioDeviceTransportTypePCI ||
           transport == kAudioDeviceTransportTypeThunderbolt || deviceFamily(id) != HardwareFamily::Other;
}
inline AudioDeviceID findDevice(NSString* uid){for(auto d:objects(kAudioObjectSystemObject,kAudioHardwarePropertyDevices))if(isSelectableHardware(d) && [deviceKey(d) isEqualToString:uid])return d;return 0;}
inline bool floatStreams(AudioDeviceID id,UInt32 scope){
    for(auto s:objects(id,kAudioDevicePropertyStreams,scope)){
        auto f=property<AudioStreamBasicDescription>(s,kAudioStreamPropertyVirtualFormat);
        if(f.mFormatID!=kAudioFormatLinearPCM||!(f.mFormatFlags&kAudioFormatFlagIsFloat)||f.mBitsPerChannel!=32||(f.mFormatFlags&kAudioFormatFlagIsBigEndian))return false;
    }return true;
}
}
