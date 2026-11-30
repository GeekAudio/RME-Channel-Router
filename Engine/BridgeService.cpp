#include "../Shared/Bridge.hpp"
#include <xpc/xpc.h>
#include <dispatch/dispatch.h>
#include <SystemConfiguration/SystemConfiguration.h>
#include <Security/Security.h>
#include <pwd.h>
#include <new>
namespace {
[[maybe_unused]] bool approvedApplication(xpc_object_t event) {
    auto url=CFURLCreateWithFileSystemPath(nullptr,CFSTR("/Applications/RME Channel Router.app"),kCFURLPOSIXPathStyle,true);
    SecStaticCodeRef installed=nullptr,guestStatic=nullptr;SecCodeRef guest=nullptr;
    CFDictionaryRef installedInfo=nullptr,guestInfo=nullptr;bool allowed=false;
    if(SecStaticCodeCreateWithPath(url,kSecCSDefaultFlags,&installed)==0&&
       SecStaticCodeCheckValidity(installed,kSecCSDefaultFlags,nullptr)==0&&
       SecCodeCreateWithXPCMessage(event,kSecCSDefaultFlags,&guest)==0&&
       SecCodeCheckValidity(guest,kSecCSDefaultFlags,nullptr)==0&&
       SecCodeCopyStaticCode(guest,kSecCSDefaultFlags,&guestStatic)==0&&
       SecCodeCopySigningInformation(installed,kSecCSSigningInformation,&installedInfo)==0&&
       SecCodeCopySigningInformation(guestStatic,kSecCSSigningInformation,&guestInfo)==0) {
        auto first=CFDictionaryGetValue(installedInfo,kSecCodeInfoUnique),second=CFDictionaryGetValue(guestInfo,kSecCodeInfoUnique);
        allowed=first&&second&&CFEqual(first,second);
    }
    if(installedInfo)CFRelease(installedInfo);if(guestInfo)CFRelease(guestInfo);
    if(installed)CFRelease(installed);if(guestStatic)CFRelease(guestStatic);if(guest)CFRelease(guest);CFRelease(url);return allowed;
}
bool authorized(xpc_connection_t peer,xpc_object_t event) {
    uid_t console=0;gid_t group=0;
    auto name=SCDynamicStoreCopyConsoleUser(nullptr,&console,&group);if(name)CFRelease(name);
    auto uid=xpc_connection_get_euid(peer);
#ifdef RME_IPC_TESTING
    return uid==getuid();
#else
    auto audio=getpwnam("_coreaudiod");
    if(uid==0||(audio&&uid==audio->pw_uid))return true;
    return uid==console&&approvedApplication(event);
#endif
}
}
int main(int argc,char** argv) {
    const char* service=rme::kService;
#ifdef RME_IPC_TESTING
    if(argc==2)service=argv[1];
#endif
    void* memory=mmap(nullptr,sizeof(rme::Shared),PROT_READ|PROT_WRITE,MAP_ANON|MAP_SHARED,-1,0);
    if(memory==MAP_FAILED)return 1;
    auto object=xpc_shmem_create(memory,sizeof(rme::Shared));if(!object)return 2;
    new(memory)rme::Shared();
    auto listener=xpc_connection_create_mach_service(service,dispatch_get_main_queue(),XPC_CONNECTION_MACH_SERVICE_LISTENER);
    if(!listener)return 3;
    xpc_connection_set_event_handler(listener,^(xpc_object_t peer){
        if(xpc_get_type(peer)!=XPC_TYPE_CONNECTION)return;
        auto connection=(xpc_connection_t)peer;
        xpc_connection_set_event_handler(connection,^(xpc_object_t event){
            if(xpc_get_type(event)!=XPC_TYPE_DICTIONARY)return;
            auto reply=xpc_dictionary_create_reply(event);if(!reply)return;
            const char* cmd=xpc_dictionary_get_string(event,"command");
            if(cmd&&strcmp(cmd,"map")==0&&authorized(connection,event))xpc_dictionary_set_value(reply,"memory",object);
            else xpc_dictionary_set_string(reply,"error","unauthorized");
            xpc_connection_send_message(connection,reply);xpc_release(reply);
        });
        xpc_connection_resume(connection);
    });
    xpc_connection_resume(listener);dispatch_main();
}
