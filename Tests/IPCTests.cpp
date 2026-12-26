#include "../Shared/Bridge.hpp"
#include <xpc/xpc.h>
#include <iostream>
int main(int argc,char** argv){
    if(argc!=2)return 2;
    rme::Mapping first,second;
    if(!first.open(argv[1],false)||!second.open(argv[1],false)){std::cerr<<"Failed to map XPC memory\n";return 1;}
    rme::EndpointMask hidden, received;
    hidden.set(0);hidden.set(rme::kPairs + 255);
    first.get()->hiddenEndpoints.store(hidden);
    if(!second.get()->hiddenEndpoints.load(received)||received!=hidden)return 1;
    first.get()->recording[14].write(14,12345,.25f,-.5f);
    float l=0,r=0;if(!second.get()->recording[14].read(14,12345,l,r)||l!=.25f||r!=-.5f)return 1;
    first.close();if(!second.get()->recording[14].read(14,12345,l,r))return 1;
    auto c=xpc_connection_create_mach_service(argv[1],nullptr,0);xpc_connection_set_event_handler(c,^(xpc_object_t){});xpc_connection_resume(c);
    auto req=xpc_dictionary_create(nullptr,nullptr,0);xpc_dictionary_set_string(req,"command","not-a-command");
    auto reply=xpc_connection_send_message_with_reply_sync(c,req);
    if(!reply||xpc_get_type(reply)!=XPC_TYPE_DICTIONARY||xpc_dictionary_get_value(reply,"memory"))return 1;
    xpc_release(reply);xpc_release(req);xpc_connection_cancel(c);xpc_release(c);
    std::cout<<"PASS: XPC shared audio memory, independently mapped clients, lifetime, invalid commands\n";
}
