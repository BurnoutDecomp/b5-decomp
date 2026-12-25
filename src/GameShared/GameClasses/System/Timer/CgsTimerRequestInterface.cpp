#include "GameShared/GameClasses/System/Timer/CgsTimerRequestInterface.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/System/Timer/CgsTimer.h"   // CgsSystem::Timer

// CgsSystem::TimerRequests / TimerRequestInterface -- reconstructed from
// BURNOUT_X360_ARTIST.XEX.
//
// Bodied here (DWARF primary file
// GameShared/GameClasses/System/Timer/CgsTimerRequestInterface.cpp):
//   TimerRequests::SetTimestepMultiplier @0x821F4588
//   TimerRequests::GetMultiplier         @0x828D73C0
//   TimerRequests::Append                @0x823A5FB0
//   TimerRequestInterface::ApplyToTimers @0x828D7468

#define CGS_ARTIST_TIMER_REQUEST_H "..\\..\\..\\GameShared\\GameClasses\\System/Timer/CgsTimerRequestInterface.h"
#define CGS_ARTIST_TIMER_REQUEST_H_ABSOLUTE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\timer\\CgsTimerRequestInterface.h"

namespace CgsSystem
{

// @ 0x828D7468 -- start beats stop only by write order (a request with both bits
// set leaves the timer STOPPED, exactly as the X360's sequential stores do); the
// multiplier lands on the timer's chase target.
void TimerRequestInterface::ApplyToTimers(Timer* lpGameTimer, Timer* lpSimTimer) const
{
    if (mGameTimer.IsStartRequested())
        lpGameTimer->Start();
    if (mGameTimer.IsStopRequested())
        lpGameTimer->Stop();
    if (mGameTimer.IsMultiplierRequested())
        lpGameTimer->SetTimeStepMultiplier(mGameTimer.GetMultiplier());

    if (mSimTimer.IsStartRequested())
        lpSimTimer->Start();
    if (mSimTimer.IsStopRequested())
        lpSimTimer->Stop();
    if (mSimTimer.IsMultiplierRequested())
        lpSimTimer->SetTimeStepMultiplier(mSimTimer.GetMultiplier());
}

}

#undef CGS_ARTIST_TIMER_REQUEST_H_ABSOLUTE
#undef CGS_ARTIST_TIMER_REQUEST_H
