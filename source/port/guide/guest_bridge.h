#pragma once



#include <cstdint>



#include <rex/kernel/title_runtime.h>

#include <rex/ppc/context.h>

#include <rex/ppc/recompiled_code.h>



#include "backend.h"



namespace full_auto {

uint8_t* GuestAddress(uint32_t address, uint32_t size = 1);

uint8_t* GuestOutput(uint32_t address, uint32_t size);

uint32_t GuestAllocate(uint32_t size);

void GuestFree(uint32_t address);

uint32_t GuestTitleId();

void GuestNotify(uint32_t id, uint32_t value);

void GuestSignalEvent(uint32_t handle);

void GuestComplete(const PPCContext& caller, uint32_t overlap, uint32_t result,

                   uint32_t extended = 0, uint32_t length = 0);

void PublishGuestAccount(const rexglue_guide::LiveSnapshot& account);

enum class GuestGuidePage { kNone, kAccount, kFriends, kHomeSignIn, kHomeConnection, kDownloadContent, kGamercard, kPlayerReview, kNotifications };
// A clicked pop-up opens the Guide on this page.
void RequestGuestGuidePage(GuestGuidePage page);

GuestGuidePage TakeGuestGuideRequest();
// The player whose card the game last asked to see (kGamercard).
uint64_t GuestGamercardXuid();

unsigned RouteHomeXboxLive(uint32_t native_result);

bool IsFullAutoFrontEnd();

bool IsFullAutoFrontEndPaintActive();

bool IsFullAutoRaceScene();
// Presses Start on the player's pad for the title, so it opens its own pause menu.
void PressTitleStart();
// One menu step, given to the game as a stick flick: positive is up, or right when sideways.
void StepTitleStick(int steps,bool sideways=false);
// A lobby or online race is open. Defined with the sessions (GuestBridge.cmake).
bool InOnlineSession();
// Takes this game's hosted lobby off the server as it closes.
void CloseHostedLobby();

bool IsFullAutoCreditsIntro();

bool TakeFullAutoMenuRelaunch();

void ResetFullAutoFrontEnd();

void FullAutoIntroContext(bool focused);

bool FullAutoIntroInput(unsigned key,bool down,bool repeat,bool blocked);

}  // namespace full_auto

