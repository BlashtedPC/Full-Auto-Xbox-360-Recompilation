#ifndef FULL_AUTO_WII_IR_TRANSPORT_WIRE_H
#define FULL_AUTO_WII_IR_TRANSPORT_WIRE_H
#include <SDL3/SDL_stdinc.h>
#include "wii_ir_report_guard.h"
#define FULL_AUTO_WII_IR_TRANSPORT_PROPERTY "full_auto.private.wii.ir.transport.v1"
#define FULL_AUTO_WII_IR_TRANSPORT_ABI 0x46415733u
enum FullAutoWiiCameraKind { FA_WII_CAMERA_FLAG=1, FA_WII_CAMERA_REGISTER=2, FA_WII_CAMERA_MODE=3 };
typedef struct FullAutoWiiIrRequest {
    Uint32 sequence;
    Uint32 register_address;
    Uint8 kind, report, count;
    Uint8 value[9];
} FullAutoWiiIrRequest;
typedef struct FullAutoWiiIrTransportV1 {
    Uint32 abi;
    Uint32 length;
    void *userdata;
    // These callbacks are borrowed for one synchronous copy only. They must
    // not call SDL or send I/O. Driver supplies one exclusive output slot.
    bool (SDLCALL *next)(void*,Uint32,Uint64,Uint64,Uint8,Uint8,FullAutoWiiIrRequest*);
    void (SDLCALL *queued)(void*,Uint32,Uint32,bool);
    void (SDLCALL *reply)(void*,Uint32,Uint64,Uint64,const Uint8*,Uint8);
} FullAutoWiiIrTransportV1;
static inline bool FullAuto_WiiCameraPayload(const FullAutoWiiIrRequest *r,
        Uint8 stock,enum FullAutoWiiIrExtension extension,bool active_owner) {
    if(!r||!r->sequence||!active_owner||
       (extension!=FA_WII_IR_BARE&&extension!=FA_WII_IR_NUNCHUK))return false;
    if(r->kind==FA_WII_CAMERA_FLAG)
        return !r->register_address&&r->count==1&&
            (r->report==0x13||r->report==0x1a)&&(r->value[0]==0x02||r->value[0]==0x06);
    if(r->kind==FA_WII_CAMERA_MODE) {
        if(r->register_address||r->count!=1||r->report!=0x12)return false;
        if(r->value[0]==stock)return stock==0x30||stock==0x31||stock==0x32||stock==0x35;
        return FullAuto_WiiIrExpected(stock,r->value[0],extension,FA_WII_IR_AWAITING_FRAME,0,1)==r->value[0];
    }
    if(r->kind!=FA_WII_CAMERA_REGISTER||r->report!=0x16)return false;
    switch(r->register_address){
    case 0xb00000:return r->count==9;
    case 0xb0001a:return r->count==2;
    case 0xb00030:return r->count==1&&(r->value[0]==0x01||r->value[0]==0x08);
    case 0xb00033:return r->count==1&&r->value[0]==(extension==FA_WII_IR_BARE?3:1);
    default:return false;
    }
}
#endif
