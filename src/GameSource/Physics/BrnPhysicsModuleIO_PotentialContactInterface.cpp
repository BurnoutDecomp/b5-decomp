#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"         // gpDebugPrint / gxMessageFilterFlags (AddEvent(u32) overflow warning)
#define CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\BrnPhysicsModuleIO.h"
// BrnPhysics::PhysicsModuleIO::PotentialContactInterface member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU bodies the five X360-emitted methods:
//
//   Construct()                @ 0x825A96C8  -- mark IOBuffer constructed, null mpQueue, Construct 14 queues
//   SetConstQueue()            @ 0x825A03C8  write-lock -> store the const source queue pointer
//   AddEvent()                 @ 0x825E72F0  write-lock -> forward into maCustomEventQueues[0].AddEventSafe
//   GetLength() const          @ 0x825A0498  read-lock  -> queue0 live count + mpQueue live count
//   GetEvent(s32) const        @ 0x825A0578  read-lock  -> checked element across mpQueue + custom queues
//
// Lock strings carry the trailing \n per X360 rodata (aNotLockedForRe / aNotLockedForWr);
// the "mpQueue != NULL"/"lpQueue != NULL"/"liIndex < GetLength()" tripwires do NOT.

namespace BrnPhysics
{
namespace PhysicsModuleIO
{
    // X360 0x825A96C8: mark the IOBuffer constructed (stb 1,0), null mpQueue (stw 0,4),
    // then Construct() each of the 14 inline custom PotentialContact queues.
    void PotentialContactInterface::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mpQueue = 0;
        for (s32 liQueue = 0; liQueue < KI_CUSTOM_QUEUE_COUNT; ++liQueue)
        {
            maCustomEventQueues[liQueue].Construct();
        }
    }

}
}
