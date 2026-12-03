#include "guest_api.h"
extern "C" __declspec(dllexport) int BridgeGuestMain(const GuestServices* s) {
 if(!s || s->size<sizeof(GuestServices) || s->version!=1 ||
    !s->clock || !s->log || !s->read || !s->write) return 10;
 auto start=s->clock(s->context);
 if(!start) return 11;
 unsigned char data[32], back[32]{};
 for(unsigned i=0;i<32;++i) data[i]=static_cast<unsigned char>((i*17+9)%251);
 if(s->write(s->context,16,data,32) || s->read(s->context,16,back,32)) return 12;
 for(unsigned i=0;i<32;++i) if(back[i]!=data[i]) return 13;
 if(s->write(s->context,250,data,32)==0) return 14;
 if(s->read(s->context,0xffffffffu,back,32)==0) return 15;
 if(s->clock(s->context)<start) return 16;
 return s->log(s->context,"Guest services OK",17)?17:0;
}
