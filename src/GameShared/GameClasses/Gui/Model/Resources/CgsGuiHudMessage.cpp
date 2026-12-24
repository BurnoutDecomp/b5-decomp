#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiHudMessage.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"   // ARTIST: 0x82CD2D30
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"   // 0x82CD2D34..0x82CD2D40
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x82846528
//   (CgsGui::GuiHudMessageResource::FixUp)
//
// Behaviour-faithful to the X360 pseudocode. FixUp is a load-time pointer
// relocation: it rebases the resource's message-table pointer by `delta`, then walks
// the `count` entries that begin at that rebased base and adds `delta` to each.
//
//   int v3 = result[2];              // miHudMessageCount
//   *result += a2;                   // mppHudMessageData += delta
//   for (i = 0; i < result[2]; ++i)  // v4 steps by 4 == the CONSOLE pointer width
//       *(u32*)(*result + v4) += a2;
//   return result;
//
// (The pseudocode re-reads result[2] as the loop bound each iteration; count is not
// mutated, so a fixed bound is equivalent.)
//
// ⭐ [gateui r4] CE-3: THIS TU NO LONGER FORKS THE TYPE. Until round 4 it declared its
// OWN `namespace CgsGui { struct GuiHudMessageResource { u32 mppHudMessageData; ... } }`
// with a 4-byte pointer slot, while `CgsGuiHudMessage.h` -- the declaration
// `BrnHudMessageController.h` and every real consumer sees -- declares the same
// fully-qualified type with an 8-byte `GuiHudMessageData**`. Two definitions of one
// class in one program (verify_r3_fix3hud NOTE-6). The HEADER is the correct one: the
// shipped `build/game/HUDMESSAGES.HM` was measured byte for byte and its slot at the
// resource base is an EIGHT-byte one (`80 00 00 00 00 00 00 00`), with the 250 record
// offsets that follow spaced by the HOST `sizeof(GuiHudMessageData)` == 0x170. So the
// file is already transcoded to native-8 and the console's `v4 += 4` stride becomes the
// host pointer stride here -- expressed as an array subscript on the real member type,
// never as a byte count.
//
// The delta is likewise widened: on the console it is a 32-bit `int` only because its
// pointers are. See CgsGuiHudMessageType.cpp, which now passes GetLoadBase64 (the
// StreetDataResourceType / LanguageResourceType precedent).

namespace CgsGui
{
    // Original target table8206F290, four rows and no sentinel.
    const CgsDev::DebugUI::StringList KAC_HUD_MESSAGE_GROUP_NAMES[4] =
    {
        { 0, "All Messages" },
        { 1, "Live Revenge" },
        { 2, "Dirty Tricks" },
        { 3, "Main Game Mode Messages" },
    };

    // DWARF CgsGuiHudMessage.cpp:36 `void FixUp(uint32_t luBaseAddress)`, local liHudMessageIter; ARTIST 0x82846528
    // reads miHudMessageCount at each loop test (0x82846564: lwz r9,8(r3)) -- the count is no hoisted local.
    void GuiHudMessageResource::FixUp(uint32_t luBaseAddress)
    {
        // `*result += a2` -- the stored value is a serialised FILE OFFSET, not yet a
        // pointer, so the rebase is deliberately pointer arithmetic on the raw value.
        // Cast evidence: the stored words are serialised file offsets, not pointers yet (ARTIST 0x82846534
        // `add r10,r10,r4`, 0x8284655C `add r8,r8,r4`), so the rebase is integer arithmetic on the raw value.
        mppHudMessageData = reinterpret_cast<GuiHudMessageData**>(
            reinterpret_cast<uintptr_t>(mppHudMessageData) + luBaseAddress);

        for (int32_t liHudMessageIter = 0; liHudMessageIter < miHudMessageCount; ++liHudMessageIter)
        {
            // Same evidence: the entry is a serialised offset until this add (0x8284655C).
            mppHudMessageData[liHudMessageIter] = reinterpret_cast<GuiHudMessageData*>(reinterpret_cast<uintptr_t>(mppHudMessageData[liHudMessageIter]) + luBaseAddress);
        }
    }

    // DWARF CgsGuiHudMessage.cpp:37 `void FixDown(uint32_t luBaseAddress, bool lbEndianSwap)`, local liHudMessageIter
    // (:47). ARTIST has no standalone copy: HudMessageResourceType::FixDown 0x828465E8 expands it (the entries
    // first, read through the still-rebased table, then the table pointer). The endian flag has no work on the
    // big-endian target.
    void GuiHudMessageResource::FixDown(uint32_t luBaseAddress, bool lbEndianSwap)
    {
        (void)lbEndianSwap;

        // Cast evidence: the entries are subtracted as raw words (ARTIST 0x82846614 `subf r7,r8,r7`), as FixUp's add.
        for (int32_t liHudMessageIter = 0; liHudMessageIter < miHudMessageCount; ++liHudMessageIter)
        {
            mppHudMessageData[liHudMessageIter] = reinterpret_cast<GuiHudMessageData*>(reinterpret_cast<uintptr_t>(mppHudMessageData[liHudMessageIter]) - luBaseAddress);
        }

        // Cast evidence: the table pointer goes back to the serialised offset (ARTIST 0x8284662C `subf r11,r8,r11`).
        mppHudMessageData = reinterpret_cast<GuiHudMessageData**>(reinterpret_cast<uintptr_t>(mppHudMessageData) - luBaseAddress);
    }
}
