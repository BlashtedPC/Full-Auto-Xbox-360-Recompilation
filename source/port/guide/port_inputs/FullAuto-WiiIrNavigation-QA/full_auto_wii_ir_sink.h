#ifndef FULL_AUTO_PRIVATE_WII_IR_SINK_H
#define FULL_AUTO_PRIVATE_WII_IR_SINK_H
#include <SDL3/SDL_stdinc.h>
#define FULL_AUTO_WII_IR_SINK_PROPERTY "full_auto.private.wii.ir.sink.v1"
#define FULL_AUTO_WII_IR_SINK_ABI 0x46415731u
typedef struct FullAutoWiiIrSinkV1
{
    Uint32 abi;
    Uint32 length;
    void *userdata;
    // The buffer is borrowed until return. Copy quickly and do not call any SDL APIs.
    // The owner must clear the property before destroying this immutable registration or userdata.
    void (SDLCALL *receive)(void *userdata, Uint32 joystick_id, Uint64 stamp_ns,
                           const Uint8 *report, unsigned length);
} FullAutoWiiIrSinkV1;
#endif

