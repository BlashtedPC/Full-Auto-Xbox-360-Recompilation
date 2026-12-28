#ifndef FULL_AUTO_WII_IR_REPORT_GUARD_H
#define FULL_AUTO_WII_IR_REPORT_GUARD_H
#include <stdint.h>
enum FullAutoWiiIrExtension { FA_WII_IR_BARE=0, FA_WII_IR_NUNCHUK=1, FA_WII_IR_OTHER=2 };
enum FullAutoWiiIrPhase { FA_WII_IR_IDLE=0, FA_WII_IR_AWAITING_FRAME=1, FA_WII_IR_ACTIVE=2 };
// Receive-side guard only. No command bytes, pairing, memory/register
// writes or mode activation. Unobserved extension/multiplexer stays stock.
static inline uint8_t FullAuto_WiiIrExpected(uint8_t stock,uint8_t requested,
    enum FullAutoWiiIrExtension ext,enum FullAutoWiiIrPhase phase,int motion_plus,int owner_current) {
    if (!owner_current || motion_plus ||
        (phase!=FA_WII_IR_AWAITING_FRAME && phase!=FA_WII_IR_ACTIVE))
        return stock;
    if (ext==FA_WII_IR_BARE && (stock==0x30 || stock==0x31 || stock==0x35) && requested==0x33)
        return requested;
    if (ext==FA_WII_IR_NUNCHUK && (stock==0x32 || stock==0x35) && requested==0x37)
        return requested;
    return stock;
}
static inline int FullAuto_WiiIrPacketSize(uint8_t report) {
    if(report==0x33)return 18;
    if(report==0x36 || report==0x37)return 22;
    return 0;
}
#endif
