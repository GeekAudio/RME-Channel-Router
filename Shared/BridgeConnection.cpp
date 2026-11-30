#include "Bridge.hpp"
#include <xpc/xpc.h>
#include <dispatch/dispatch.h>
namespace rme {
Mapping::~Mapping(){close();}
void Mapping::close(){if(ptr_)munmap(ptr_,mappedBytes_);ptr_=nullptr;mappedBytes_=0;}
bool Mapping::open(const char* service,bool privileged) {
    if(ptr_)return true;
    auto q=dispatch_queue_create("com.geekaudio.rme.ipc",DISPATCH_QUEUE_SERIAL);
    auto c=xpc_connection_create_mach_service(service,q,privileged?XPC_CONNECTION_MACH_SERVICE_PRIVILEGED:0);
    if(!c){dispatch_release(q);return false;}
    xpc_connection_set_event_handler(c,^(xpc_object_t){});xpc_connection_resume(c);
    auto request=xpc_dictionary_create(nullptr,nullptr,0);xpc_dictionary_set_string(request,"command","map");
    auto done=dispatch_semaphore_create(0);
    __block Shared* mapped=nullptr;__block size_t bytes=0;
    // A bounded connection attempt, never called by an audio callback.
    xpc_connection_send_message_with_reply(c,request,q,^(xpc_object_t reply){
        if(xpc_get_type(reply)==XPC_TYPE_DICTIONARY) {
            auto object=xpc_dictionary_get_value(reply,"memory");void* p=nullptr;
            if(object&&xpc_get_type(object)==XPC_TYPE_SHMEM) {
                auto size=xpc_shmem_map(object,&p);
                if(size>=sizeof(Shared)&&size<=sizeof(Shared)+16384&&p) {
                    auto* s=static_cast<Shared*>(p);
                    if(s->magic==kMagic&&s->version==kVersion){mapped=s;bytes=size;}else munmap(p,size);
                }else if(p&&size)munmap(p,size);
            }
        }
        dispatch_semaphore_signal(done);
    });
    // Cancellation drains the callback before releasing its captured state.
    bool arrived=dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC))==0;
    xpc_connection_cancel(c);
    if(!arrived)dispatch_semaphore_wait(done,DISPATCH_TIME_FOREVER);
    ptr_=mapped;mappedBytes_=bytes;
    xpc_release(request);xpc_release(c);dispatch_release(done);dispatch_release(q);return ptr_!=nullptr;
}
}
