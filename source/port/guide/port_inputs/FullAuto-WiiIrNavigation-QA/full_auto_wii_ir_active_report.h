#ifndef FULL_AUTO_PRIVATE_WII_IR_ACTIVE_REPORT_H
#define FULL_AUTO_PRIVATE_WII_IR_ACTIVE_REPORT_H
#include <SDL3/SDL_stdinc.h>
#define FULL_AUTO_WII_IR_REPORT_PROPERTY "full_auto.private.wii.ir.report-owner.v1"
#define FULL_AUTO_WII_IR_REPORT_ABI 0x46415732u
typedef struct FullAutoWiiIrReportOwnerV1 {
    Uint32 abi;
    Uint32 length;
    void *userdata;
    // Only the exact driver-owned completed camera transition publishes these
    // two scalar values. No SDL re-entry, I/O or source discovery here.
    bool (SDLCALL *expected)(void *userdata, Uint32 joystick_id, Uint8 *report, Uint8 *phase);
} FullAutoWiiIrReportOwnerV1;
#endif
