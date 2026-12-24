#include "GameShared/GameClasses/Sound/Playback/CgsObject.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// CgsSound::Playback::Object out-of-line members.
//
// Reconstructed from the X360 vector-deleting-destructor at 0x826916F0:
//
//   *a1 = off_820AA908;            // install the Object vtable (compiler thunk)
//   if (a1[1])                     // a1[1] == mu32RefCount
//       assert("0 == mu32RefCount",
//              "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsObject.h",
//              104);
//   if (a2 & 1) operator delete(a1);   // deleting-flavour frees storage
//
// The vtable install and the (a2 & 1) `operator delete` belong to the
// compiler-generated deleting-destructor thunk, not to the source-level
// destructor body. The source ~Object() is exactly the one assert below
// (CgsObject.h:104). MSVC re-synthesises its own deleting thunk from this
// out-of-line dtor, so it is faithful without hand-writing the thunk.
namespace CgsSound
{
namespace Playback
{

// Object::Release (ARTIST COMDAT 0x82680938) is defined in CgsObject.h (DWARF CgsObject.h:115).

}
}

// ARTIST 0x826AC970 snapshots the factory before destruction, then returns
// the content allocation through the factory environment.
#include "GameShared/GameClasses/Sound/Playback/CgsContent.h"
#include "GameShared/GameClasses/Sound/Playback/CgsFactory.h"
#include "rw/rwcore_structs.h"
#define CGS_ARTIST_FILE_CGSCONTENT_H "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsContent.h"

namespace CgsSound
{
namespace Playback
{

// DWARF CgsContent.h:93 / :94 (ARTIST initialisers 0x82C65210 / 0x82C65240 -> .bss 0x83008354 / 0x83005FBC).
const Name Content::SK_WAVE_DATA_CLASS("~Content::SK_WAVE_DATA_CLASS~");
const Name Content::SK_REVERB_IR_DATA_CLASS("~Content::SK_REVERB_IR_DATA_CLASS~");

void* Content::GetData(EContentState aeExpectedState)
{
    // DWARF CgsContent.h:530 local lStrStream. ARTIST 0x82692AD0..0x82692B98: the raw state byte (lbz 0x1e, no mask) compared
    // signed (cmpw) with the argument; the message streams "Content : ", the content spec's inline path (spec + 0x10, 0x820AE3F4
    // and the null-substituting operator<<) and a newline (0x82001CC4).
    CGS_ASSERT_STREAM_AT(aeExpectedState == mu8ContentState,
                         "Content : " << GetContentSpec().macFullPath << "\n", CGS_ARTIST_FILE_CGSCONTENT_H, 530);
    return DoGetData();
}

void Content::DoDispose()
{
    // Snapshot the owning factory BEFORE destroying ourselves.
    Factory& lrFactory = mFactory;

    // Non-deleting virtual destroy (the vtbl[0](this, 0) dispatch).
    this->~Content();

    lrFactory.GetEnvironment().Free(this);
}

// ---------------------------------------------------------------------------
// Content::Update  @ 0x82680BA8  (bodied 2026-08-25, faithful-audio-engine
// phase B4 -- the base per-frame tick Environment::UpdateContent drives)
//   if (!mu16LoadCount && DoLoad()) ++mu16LoadCount;    // vtbl slot [2]
//   DoUpdate(dt);                                        // vtbl slot [6]
//   if (REMOVING && state == UNLOADED) removeState = REMOVED;
// ---------------------------------------------------------------------------
void Content::Update(f32 af32DeltaTime)
{
    if (mu16LoadCount == 0 && DoLoad())
        ++mu16LoadCount;

    DoUpdate(af32DeltaTime);

    if (mu8RemoveState == E_CONTENT_REMOVE_REMOVING &&
        mu8ContentState == E_CONTENT_STATE_UNLOADED)
    {
        mu8RemoveState = E_CONTENT_REMOVE_REMOVED;
    }
}

} // namespace Playback
} // namespace CgsSound

#undef CGS_ARTIST_FILE_CGSCONTENT_H
