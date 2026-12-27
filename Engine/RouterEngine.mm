#import <Foundation/Foundation.h>
#include "RouterEngine.h"
#include "PhysicalBridge.hpp"
#include "ProcessRoute.hpp"
#include <map>
#include <memory>
namespace {
using namespace rme;
PhysicalBridge bridge;
std::map<std::string,std::unique_ptr<ProcessRoute>> routes;
std::map<std::string,float> gains;
std::vector<std::string> outputNames;
NSString* selectedUID=@"";
bool outputLabels=true;bool desired=false;std::string engineError;
char* result(const std::string& s){return s.empty()?nullptr:strdup(s.c_str());}
void stopRoutes(){for(auto& [_,route]:routes)route->stop();}
void bindOutput(ProcessRoute& route) {
    auto target=resolvePair(outputNames,route.savedPair,route.outputName);
    if (route.pair!=target) route.stop();
    route.pair=target;
}
void refreshRoute(ProcessRoute& route,float gain) {
    if(route.pair<0)throw std::runtime_error("已分配的输出通道在当前声卡布局中不可用。");
    route.refresh(bridge.device,gain);
    route.error.clear();
}
void refreshRoutes(){
    for(auto& [key,route]:routes){try{refreshRoute(*route,gains[key]);}catch(const std::exception& e){route->error=e.what();}}
}
NSArray* pairList(AudioDeviceID id, bool in, unsigned count, unsigned aliasOutputs = 0) {
    NSMutableArray* pairs=[NSMutableArray array];
    for(uint32_t p=0;p<pairCount(count)&&p<kPairs;p++){
        bool useAlias = in && p < pairCount(aliasOutputs);
        std::string name = devicePairName(id,in && !useAlias,p,useAlias ? aliasOutputs : count);
        [pairs addObject:@{@"id":@(p),@"name":@(name.c_str()),@"firstChannel":@(p*2+1),@"width":@(std::min(2u,count-2*p))}];
    }return pairs;
}
}
extern "C" char* RME_CopySnapshot(void){@autoreleasepool {
    NSMutableArray* devices=[NSMutableArray array];
    NSMutableDictionary* endpoints=[NSMutableDictionary dictionary];
    for(auto d:objects(kAudioObjectSystemObject,kAudioHardwarePropertyDevices)){
        NSString* uid=stringProperty(d,kAudioDevicePropertyDeviceUID);
        if ([uid hasPrefix:@"com.geekaudio.rme."]) {
            bool alive = property<UInt32>(d,kAudioDevicePropertyDeviceIsAlive) != 0;
            bool inUse = alive && property<UInt32>(d,kAudioDevicePropertyDeviceIsRunningSomewhere) != 0;
            endpoints[uid] = @{@"alive":@(alive), @"inUse":@(inUse)};
            continue;
        }
        if(!isSelectableHardware(d))continue;
        auto inputs = channels(d,kAudioObjectPropertyScopeInput);
        auto outputs = channels(d,kAudioObjectPropertyScopeOutput);
        if (!inputs && !outputs) continue;
        auto family = deviceFamily(d);
        bool mixer = family == HardwareFamily::TotalMix;
        [devices addObject:@{
            @"id":@(d), @"uid":deviceKey(d), @"legacyUID":uid,
            @"isRME":@(family != HardwareFamily::Other), @"usesTotalMix":@(mixer),
            @"name":stringProperty(d,kAudioObjectPropertyName),
            @"rate":@(property<Float64>(d,kAudioDevicePropertyNominalSampleRate)),
            @"inputChannels":@(inputs), @"outputChannels":@(outputs),
            @"inputs":pairList(d,true,inputs,mixer && outputLabels ? outputs : 0),
            @"outputs":pairList(d,false,outputs)
        }];
    }
    NSMutableArray* states=[NSMutableArray array];for(const auto& [key,route]:routes)[states addObject:@{@"bundleID":@(key.c_str()),@"pair":@(route->pair),@"active":@(route->active()),@"error":@(route->error.c_str())}];
    NSDictionary* driverInfo=[NSDictionary dictionaryWithContentsOfFile:@"/Library/Audio/Plug-Ins/HAL/RMEChannelRouter.driver/Contents/Info.plist"];
    bool installed=[driverInfo[@"RMEBridgeABI"] unsignedIntValue]==kVersion &&[[NSFileManager defaultManager] fileExistsAtPath:@"/Library/PrivilegedHelperTools/com.geekaudio.RMEChannelRouter.Bridge"];
    auto* s=bridge.shared();
    NSDictionary* snapshot=@{
        @"devices":devices, @"virtualDevices":@(endpoints.count), @"endpoints":endpoints,
        @"driverInstalled":@(installed), @"running":@(bridge.running()&&s&&s->alive()),
        @"desired":@(desired), @"error":@(engineError.c_str()), @"routes":states,
        @"playingBundles":playingApplicationBundles(),
        @"inputFrames":@(s?s->inputFrames.load():0), @"outputFrames":@(s?s->outputFrames.load():0)
    };
    NSData* data=[NSJSONSerialization dataWithJSONObject:snapshot options:NSJSONWritingSortedKeys error:nil];if(!data)return nullptr;return strdup([[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding].UTF8String);
}}
extern "C" char* RME_Start(const char* uid){@autoreleasepool {
    try{
        stopRoutes();bridge.stop();selectedUID=uid?@(uid):@"";desired=true;
        auto device=findDevice(selectedUID);if(!device)throw std::runtime_error("未找到所选声卡，请检查设备连接。");
        bridge.start(device);
        outputNames.clear();
        for (unsigned p=0;p<pairCount(bridge.outputCount);++p)
            outputNames.push_back(devicePairName(device,false,p,bridge.outputCount));
        for(auto& [_,route]:routes)bindOutput(*route);
        engineError.clear();refreshRoutes();return nullptr;
    }catch(const std::exception& e){engineError=e.what();return result(engineError);}
}}
extern "C" void RME_Stop(void){desired=false;stopRoutes();bridge.stop();engineError.clear();}
extern "C" char* RME_SetRoute(const char* bid,int pair,const char* outputName,float gain){@autoreleasepool {
    if(!bid||!*bid)return result("缺少应用标识。");std::string key=bid;
    if(pair<0){routes.erase(key);gains.erase(key);return nullptr;}
    if(pair>=int(kPairs)||!std::isfinite(gain))return result("无效的通道或音量。");
    if([@(bid) isEqualToString:NSBundle.mainBundle.bundleIdentifier])return result("不能将路由器本身作为音源。");
    try{
        if(!routes.contains(key)){auto r=std::make_unique<ProcessRoute>();r->bundle=key;r->pair=pair;routes[key]=std::move(r);}
        auto& route=routes[key];route->savedPair=pair;route->outputName=outputName?outputName:"";
        gains[key]=gain;
        route->error.clear();if(bridge.running()){bindOutput(*route);refreshRoute(*route,gain);}return nullptr;
    }catch(const std::exception& e){routes[key]->error=e.what();return result(e.what());}
}}
extern "C" void RME_Tick(void){@autoreleasepool {
    if(!desired)return;
    auto id=findDevice(selectedUID);
    if(!id){stopRoutes();bridge.stop();engineError="声卡已断开，接回后将自动恢复。";return;}
    bool changed=!bridge.running()||bridge.device!=id||bridge.rate!=uint32_t(std::llround(property<Float64>(id,kAudioDevicePropertyNominalSampleRate)))||bridge.inputCount!=channels(id,kAudioObjectPropertyScopeInput)||bridge.outputCount!=channels(id,kAudioObjectPropertyScopeOutput);
    if(!changed&&bridge.shared()&&!bridge.shared()->alive())changed=true;
    if(changed){auto e=RME_Start(selectedUID.UTF8String);RME_Free(e);}else refreshRoutes();
}}
extern "C" void RME_SetRecordingLabels(int value){outputLabels=value!=0;bridge.setRecordingLabels(outputLabels);}
extern "C" void RME_SetHiddenChannels(const int32_t* playback, size_t playbackCount,
                                     const int32_t* recording, size_t recordingCount) {
    EndpointMask hidden;
    for (size_t i = 0; i < playbackCount; ++i)
        if (playback[i] >= 0 && playback[i] < int32_t(kPairs)) hidden.set(playback[i]);
    for (size_t i = 0; i < recordingCount; ++i)
        if (recording[i] >= 0 && recording[i] < int32_t(kPairs)) hidden.set(kPairs + recording[i]);
    bridge.setHiddenEndpoints(hidden);
}
extern "C" void RME_Free(char* s){free(s);}
