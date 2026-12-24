#include "GameSource/GameState/BrnGameStateSharedIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateSharedIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// =============================================================================
// BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface
//
// The per-mode "set up all event starts" interface: a fixed Array<EventStart,175>
// keyed by event index. Direct twin of SpecificGameModeEventInterface (same 175
// capacity, same linear-scan-then-Append shape); the EventStart element is 48 bytes.
//
//   AddEventStart    X360 0x82361398
//
// X360-authoritative behaviour. The original streamed the dynamic
// "Array container out of space, Length: <n>, Capacity: <c>" message into the assert
// buffer; the equivalent static CGS_ASSERT condition is used here (the same condition the
// generic Array<T,N>::Append asserts), matching the project's container assert convention.
// =============================================================================

namespace BrnGameState
{
namespace GameStateModuleIO
{

// X360 0x82361398 - linear-scan AddEventStart (DWARF BrnGameStateSharedIO.h:844, asserts :1723 /
// :1728). Its ONE caller, GameStateModule::SendSetUpAllEventStartsMessage @0x823759D0, names every
// argument at its call setup 0x82375C7C..0x82375CAC (see the EventStart banner in
// BrnGameStateSharedIO.h).
void
SetUpAllEventStartsInterface::AddEventStart(u32 luJunctionID, s32 luEventID, BrnTraffic::LightTriggerId lTrafficLightTriggerId,
                                            Vector3 lPosition, BrnWorld::ECounty leCounty, u16 lu16SectionIndex)
{
    // Linear scan of the live elements for a record already keyed to this junction id. ARTIST
    // re-reads the checked length on every pass (the :336 constructed-assert sits inside the loop)
    // and calls GetItem for the key test and for the event-id assert.
    u32 luEventIndex;                // DWARF BrnGameStateSharedIO.h:1355
    EventStart lNewEventStart;       // DWARF :1356
    for (luEventIndex = 0; luEventIndex < maEventStarts.GetLength(); ++luEventIndex)
    {
        if (maEventStarts.GetItem(luEventIndex).GetJunctionID() == luJunctionID)
        {
            // Found: the event id must match the one already recorded.
            CGS_ASSERT_AT(luEventID == maEventStarts.GetItem(luEventIndex).GetEventID(),
                       "luEventID == maEventStarts.GetItem( luEventIndex ).GetEventID()", CGS_ARTIST_FILE, 1723);
            return;
        }
    }

    // Not found: assert room then build a fresh record from the caller's fields and append it.
    CGS_ASSERT_AT(maEventStarts.GetLength() < maEventStarts.GetSize(),
               "maEventStarts.GetLength() < maEventStarts.GetCapacity()", CGS_ARTIST_FILE, 1728);

    lNewEventStart.Construct(luJunctionID, luEventID, lTrafficLightTriggerId, lPosition, leCounty, lu16SectionIndex);
    maEventStarts.Append(lNewEventStart);
}

} // namespace GameStateModuleIO
} // namespace BrnGameState

#undef CGS_ARTIST_FILE
