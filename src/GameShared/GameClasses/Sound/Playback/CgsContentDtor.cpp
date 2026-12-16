// ============================================================================
// CgsContentDtor.cpp -- CgsSound::Playback::Content out-of-line destructor.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x82692A70
//   (CgsSound::Playback::Content::`vector deleting destructor')
//     bl  Content::~Content(this);        // base source dtor (out-of-line symbol)
//     if (a2 & 1) operator delete(this);  // (vector-)deleting tail (host delete)
//
// The compiler synthesises the deleting thunk from the out-of-line class dtor, so
// only the source-level ~Content() body is hand-written here. It asserts the
// content state before Object::~Object() asserts the reference count.
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/CgsContent.h"
#include "GameShared/GameClasses/Sound/Playback/CgsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "rw/rwcore_structs.h"
#define CGS_ARTIST_CGSCONTENT_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsContent.h"
namespace CgsSound
{
namespace Playback
{
    void* Content::operator new(size_t luClientSize, Factory& arFactory,
                                const ContentSpec& /*akrContentSpec*/)
    {
        // Environment::Allocate (DWARF CgsEnvironment.h:506, header-inline, no allocator assert): the PS3 body
        // (CgsObject.cpp:43..49) reads the allocator at +0x30 through that member (CgsEnvironment.h:509) and
        // builds the descriptor with the (size, alignment) helper (resourceallocator.h:181); ARTIST 0x826C0788
        // loads the allocator directly and passes "Content" (0x820B2C3C) with alignment 4.
        return arFactory.GetEnvironment().Allocate(static_cast<u32>(luClientSize), 4, "Content");
    }
    void Content::operator delete(void* lpMemory, Factory& arFactory,
                                  const ContentSpec& /*akrContentSpec*/)
    {
        if (lpMemory)
            arFactory.GetEnvironment().GetAllocator()->Free(lpMemory);
    }

    Content::~Content()
    {
        // ARTIST 0x82680B2C..0x82680B38 compares the whole state byte.
        CGS_ASSERT_AT(mu8ContentState == E_CONTENT_STATE_UNLOADED,
                   "Destroying content while it's still loaded. This is a Bad thing.", CGS_ARTIST_CGSCONTENT_H_FILE, 360);
        // ARTIST 0x82680B5C..0x82680B90 installs Object's vtable and asserts refcount
        // at CgsObject.h:104 once, in the compiler-emitted Object::~Object() call.
    }

    void Content::OnAttach(Voice& arVoice, Slot& arSlot)
    {
        // Two increments: ARTIST 0x826A23C8 branches a non-zero count straight to the shared
        // `addi` (0x826A23EC) and only the DoLoad path reloads the count first.
        if (mu16LoadCount == 0)
        {
            if (DoLoad())
                ++mu16LoadCount;
        }
        else
        {
            ++mu16LoadCount;
        }

        if (GetContentState() == E_CONTENT_STATE_LOADED)
            arSlot.HandleAttach(arVoice);
        else
            arSlot.PendingAttach();
    }
}
}
