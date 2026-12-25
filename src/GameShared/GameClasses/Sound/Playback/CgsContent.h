#ifndef CGS_SOUND_PLAYBACK_CONTENT_H
#define CGS_SOUND_PLAYBACK_CONTENT_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h" // Entity (ContentSpec base)
#include "GameShared/GameClasses/Sound/Playback/CgsObject.h"   // Object (canonical DWARF home -- fold done, see the note below)
#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h" // EContentLoadMethod (IContentLoadService's selector)

#include <cstddef> // size_t

// This header's path as ARTIST's copies of its inline functions assert it (string 0x820AAAAC).
#define CGS_ARTIST_CGSCONTENT_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsContent.h"

namespace CgsSound
{
namespace Playback
{

    // Forward declaration -- ContentSpec::GetContentType returns a resolved
    // ContentType (full home in CgsDataStructures.h).
    struct ContentType;
    enum EContentState
    {
        E_CONTENT_STATE_INVALID = 0,
        E_CONTENT_STATE_UNLOADED = 1,
        E_CONTENT_STATE_LOADING = 2,
        E_CONTENT_STATE_LOADED = 3,
        E_CONTENT_STATE_UNLOADING = 4,
        E_CONTENT_STATE_COUNT = 5,
        E_CONTENT_STATE_CHANGED = 128
    };

    enum EContentRemoveState
    {
        E_CONTENT_REMOVE_INVALID = 0,
        E_CONTENT_REMOVE_ALIVE = 1,
        E_CONTENT_REMOVE_REMOVING = 2,
        E_CONTENT_REMOVE_REMOVED = 3
    };

    struct Content;

    // DWARF CgsContent.h:70 -- the content-load service interface (one virtual).
    // The playback Module derives it as its SECOND interface base (console
    // sub-object +0x22C); each new Content's mpLoadService is wired to exactly
    // this sub-object by Module::CreateContent, and Content load requests come
    // back through DoServiceContentLoadRequest (the Module's override
    // @0x826F9F88 posts a resource request into its output buffer). The u32
    // ident param is the DWARF's Module::StreamBuffer::Ident (typedef u32,
    // CgsCommon.h:91), spelled u32 here to avoid the Module-header cycle.
    struct IContentLoadService
    {
        // CgsContent.h:81 (the only virtual, slot 0 after the compiler-emitted
        // vtable head; declared pure -- no base body exists in the X360 image).
        virtual bool DoServiceContentLoadRequest(u32 lu32Ident,
                                                 EContentLoadMethod leMethod,
                                                 const char* lpcName,
                                                 void* lpUserData) = 0;
    };

    // (2026-08-25, audio-faithfulness wave 3): the former TU-local rival
    // `class Factory { GetContentDisposer(); }` + ContentDisposer +
    // ContentDisposeRequest trio is RETIRED -- it was an invented model of
    // Content::DoDispose's tail, which (like Factory::DoDispose @0x826AD450) is the
    // owning environment's rw ALLOCATOR taking the carve back. The real Factory
    // (CgsFactory.h) is forward-declared here (`Factory& mFactory` is held by
    // reference only); DoDispose is bodied out-of-line in CgsObject.cpp where the
    // full Factory/Environment/rw surface is includable without a header cycle.
    class Factory;

    // CgsDataStructures.h:425 (DWARF). ContentSpec : public Entity. The serialised
    // content specification: a resolved ContentType* (+8), the packed load
    // method/time bytes, and an inline full-path buffer beginning at +0x10 (the
    // X360 GetPath()/GetPathZone read `this + 16`). Members pinned BY NAME +
    // SEQUENCE (host-width FLAG: the pointer member widens on the 64-bit host).
    struct ContentSpec : public Entity
    {
        // The interned type-name the Registry keys a ContentSpec entity on. FLAG
        // (ADDITIVE home-grow, by-name): Registry::GetEntity<ContentSpec> compares a
        // slot's mTypeName against this per-type static Name (the X360 word
        // dword_830080B8). DECLARED here for the lookup; its interned DEFINITION lives
        // in CgsDataStructures.cpp beside the other Entity subclasses' type names.
        static const Name SK_TYPE_NAME;

        // '|' path-zone separator (DWARF CgsDataStructures.h:1792 / :430).
        static const char SK_PATH_SEPERATOR = '|';

        // @ 0x826927C8. Return the resolved ContentType (assert present + resolved).
        // @ 0x826928C8. Copy the au32Zone'th '|'-separated path zone into apcPathOut.
        const ContentType& GetContentType() const;
        bool GetPathZone(u32 au32Zone, char* apcPathOut, size_t auMaxLen) const;

        // The inline full path (starts at +0x10; the X360 reads `this + 16`).
        const char* GetPath() const { return macFullPath; }

        const ContentType* mpContentType;   // (+0x8)  resolved content type
        u16                mu16PathLength;   // (+0xC)  full-path byte length
        u8                 mu8LoadMethod;    // (+0xE)
        u8                 mu8LoadTime;      // (+0xF)
        char               macFullPath[1];   // (+0x10) inline '|'-joined path buffer
    };

    // Object: the CONDUCTOR fold from CgsObject.h's note is DONE (2026-08-25,
    // audio-faithfulness wave 3) -- this header's private simplified copy is deleted
    // and the single canonical CgsSound::Playback::Object (CgsObject.h, DWARF home,
    // with Acquire/Release/GetRefCount and the out-of-line asserting ~Object
    // @0x826916F0 bodied in CgsObject.cpp) is included at the top of this file.

    class Voice;   // fwd -- Content attach/detach hooks take a Voice + Slot.
    class Slot;

    struct Content : public Object
    {
        // DWARF CgsContent.h:93 / :94 -- the wave-data and reverb-IR content class names (ARTIST 0x82C65210 / 0x82C65240,
        // "~Content::SK_..~"; defined in CgsObject.cpp).
        static const Name SK_WAVE_DATA_CLASS;
        static const Name SK_REVERB_IR_DATA_CLASS;

        static void* operator new(size_t luClientSize, Factory& arFactory,
                                  const ContentSpec& akrContentSpec);
        static void operator delete(void* lpMemory, Factory& arFactory,
                                    const ContentSpec& akrContentSpec);

        Content(Factory& lFactory, const ContentSpec& lContentSpec, u32 lu32Ident);
        virtual ~Content();

        // The spec this content was created from (read by Slot::Attach to match the
        // slot's authored ContentClass). ADDITIVE grow (by-name accessor).
        const ContentSpec& GetContentSpec() const { return mContentSpec; }

        // @0x82692AC0. Validate the caller's expected lifecycle state, then
        // dispatch the concrete content's DoGetData hook.
        void* GetData(EContentState aeExpectedState);

        // @ 0x826A2458. Drop a load reference when detached from a voice slot;
        // commits the unload (via DoUnload) on the last reference, then hands off to
        // Slot::HandleDetach. Bodied in CgsObject.cpp.
        void OnDetach(Voice& arVoice, Slot& arSlot);

        // Attach hook the detach path uses. FLAG (DEFER): declared-only -- bodied in
        // its own Content TU. OnAttach takes a load reference.
        void OnAttach(Voice& arVoice, Slot& arSlot);

        // DWARF CgsContent.h:492. The owning factory, by name (the X360 reads
        // Content+0x08; ContentLoader's allocator walk goes through here).
        Factory& GetFactory() { return mFactory; }

        // Publish a resolved content state (E_CONTENT_STATE_*), setting the CHANGED
        // flag as required. FLAG (DEFER): declared-only -- bodied in its own Content TU
        // (X360 CgsSound::Playback::Content::SetContentState). Reached from
        // ContentLoader<>::UpdateResourceModuleLoading on the FINISHED transition.
        // DWARF CgsContent.h:135, body at h:462 (inline: ARTIST inlines it into
        // ContentLoader<>::Unload and keeps an out-of-line copy for UpdateResourceModuleLoading).
        // The state is compared signed against GetContentState() (cmpw at 0x82680C98) and
        // stored with the CHANGED bit inserted (rlwimi at 0x82680CA4).
        void SetContentState(EContentState leContentState)
        {
            CGS_ASSERT_AT(!(leContentState & E_CONTENT_STATE_CHANGED),
                       "!(leContentState & E_CONTENT_STATE_CHANGED)", CGS_ARTIST_CGSCONTENT_H_FILE, 462);
            if (GetContentState() != leContentState)
                mu8ContentState = static_cast<u8>(leContentState | E_CONTENT_STATE_CHANGED);
        }

        // DWARF CgsContent.h:215 (local lbResult :217), header-inline; ARTIST keeps an
        // out-of-line copy (0x82680AA8, called by Environment::~Environment 0x826D77D8): while
        // the content is loaded, repeat its DoOnPreUnload hook (vtable +0x14) until it agrees,
        // then mark it unloaded (PS3 Environment::~Environment 0x851D14 inlines the same loop).
        void StallUnload()
        {
            bool lbResult;
            do
            {
                lbResult = (E_CONTENT_STATE_LOADED == mu8ContentState) ? DoOnPreUnload() : true;
            } while (!lbResult);
            mu8ContentState = E_CONTENT_STATE_UNLOADED;
        }

        // DWARF CgsContent.h:393 (non-const). ARTIST materialises it in BeginRemove
        // (0x82680CE0 subfic/subfe/clrlwi: the load count is above one).
        bool IsAttached()
        {
            return mu16LoadCount > 1;
        }

        // @ 0x82680CC8, DWARF CgsContent.h:536 (void). Enter the remove lifecycle and ask the
        // concrete content implementation to begin unloading.
        void BeginRemove()
        {
            CGS_ASSERT_AT(!IsAttached(), "!IsAttached()", CGS_ARTIST_CGSCONTENT_H_FILE, 538);
            mu8RemoveState = E_CONTENT_REMOVE_REMOVING;
            DoUnload();
        }

        // DWARF CgsContent.h:431. The X360 inlines this masked byte read at
        // Slot::Update @0x82693B10 before committing a pending attachment.
        EContentState GetContentState() const
        {
            // ARTIST masks with ~E_CONTENT_STATE_CHANGED (rlwinm 0,25,23 at 0x82680C94).
            return static_cast<EContentState>(mu8ContentState & ~E_CONTENT_STATE_CHANGED);
        }

        // DWARF CgsContent.h:445 / :452 -- the CHANGED-bit pair (test / clear of
        // the mu8ContentState 0x80 bit). The environment's UpdateContent
        // @0x826C00B8 drives the clear each frame after the per-content tick.
        bool HasContentStateChanged() const
        {
            return (mu8ContentState & E_CONTENT_STATE_CHANGED) != 0;
        }
        void AcknowledgeContentStateChange()
        {
            mu8ContentState &= 0x7Fu;
        }

        // DWARF CgsContent.h:500 -- wire the owning load service (the playback
        // Module's IContentLoadService base sub-object; Module::CreateContent's
        // console `stw +0x14` store).
        void SetLoadService(IContentLoadService* lpLoadService)
        {
            mpLoadService = lpLoadService;
        }

        // DecFIGS CgsContent.h:165. ARTIST 0x826DCC48 reads the typed service at +0x14.
        IContentLoadService* GetLoadService() { return mpLoadService; }

        // @ 0x82680BA8 (bodied in CgsObject.cpp, phase B4). The base per-frame
        // tick the environment's UpdateContent drives: re-issue DoLoad when the
        // load count dropped to zero, virtual DoUpdate(dt), then commit the
        // REMOVING -> REMOVED transition once the content is back to UNLOADED.
        void Update(f32 af32DeltaTime);

        // FLAG (committed-home DEFECT corrected to match DWARF ground truth):
        // CgsContent.h DWARF (line 141/301) declares Content::DoDispose() returning
        // *void*, matching Object::DoDispose() (CgsObject.h:27, also void). The prior
        // commit declared it `int`, which is an ILLEGAL non-covariant override of the
        // void base method -- the class did not compile once instantiated as a full
        // hierarchy (no .cpp had included this header before the CgsSound-RWAC-content
        // group). This is a return-type correction proven by DWARF; it changes NO
        // layout/offset/sizeof and adds no member, so it is safe under the
        // grow-additively rule. Not a semantic change -- the X360 method is void.
        virtual void DoDispose();

        // The full DWARF virtual set in DECLARATION ORDER == vtable order
        // ([0] ~Content, [1] DoDispose :141, [2] DoLoad :259, [3] DoUnload :267,
        //  [4] DoOnPostLoad :271, [5] DoOnPreUnload :274, [6] DoUpdate :278,
        //  [7] DoGetData :281) -- completed 2026-08-25 (audio-faithfulness wave 3;
        // DoUnload was previously declared NON-virtual here, breaking the
        // GenericRwac/Splicer/AEMS subclass overrides, and the missing slots forced
        // ContentLoader into raw vtable-index dispatch). DoOnPostLoad keeps its
        // inline base default (return true); the others are FLAG (DEFER)
        // declared-only base slices bodied in their own TUs.
        virtual bool  DoLoad() = 0;
        virtual bool  DoUnload() = 0;
        virtual bool  DoOnPostLoad();
        virtual bool  DoOnPreUnload();
        virtual void  DoUpdate(f32 af32DeltaTime) = 0;
        virtual void* DoGetData() = 0;

        Factory& mFactory;
        const ContentSpec& mContentSpec;
        u32 mIdent;
        IContentLoadService* mpLoadService;   // (retyped from void* phase B4 -- the DWARF :496 type)
        u32 mu32DataSize;
        u16 mu16LoadCount;
        u8 mu8ContentState;
        u8 mu8RemoveState;
    };

    inline Content::Content(Factory& lFactory, const ContentSpec& lContentSpec, u32 lu32Ident)
        : Object(),
          mFactory(lFactory),
          mContentSpec(lContentSpec),
          mIdent(lu32Ident),
          mpLoadService(0),
          mu32DataSize(0),
          mu16LoadCount(0),
          mu8ContentState(E_CONTENT_STATE_UNLOADED),
          mu8RemoveState(E_CONTENT_REMOVE_ALIVE)
    {
    }

    // ~Content() is defined OUT-OF-LINE in CgsContentDtor.cpp so the compiler emits
    // the single Content::~Content symbol the X360 vector-deleting destructor
    // (@0x82692A70) and the subclass dtors call. (Was inline; moved for Wave-6 item
    // 76 -- the load-count / ref-count asserts move with it. No layout change.)

    // Content::DoDispose is bodied OUT-OF-LINE in CgsObject.cpp (2026-08-25 wave 3;
    // was header-inline against the invented disposer trio above): snapshot the
    // owning factory, run the non-deleting virtual destructor, then hand the carve
    // back through the factory's environment allocator.

    inline bool Content::DoOnPostLoad()
    {
        return true;
    }

    inline bool Content::DoOnPreUnload()
    {
        return true;
    }
}
}

namespace CgsSound { namespace Playback {
    inline Content::~Content()
    {
        // ARTIST 0x82680B2C..0x82680B38 compares the whole state byte.
        CGS_ASSERT_AT(mu8ContentState == E_CONTENT_STATE_UNLOADED,
                   "Destroying content while it's still loaded. This is a Bad thing.", CGS_ARTIST_CGSCONTENT_H_FILE, 360);
        // ARTIST 0x82680B5C..0x82680B90 installs Object's vtable and asserts refcount
        // at CgsObject.h:104 once, in the compiler-emitted Object::~Object() call.
    }
}}

#ifndef CGS_ARTIST_CGSDATASTRUCTURES_H_FILE
#define CGS_ARTIST_CGSDATASTRUCTURES_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsDataStructures.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsSound { namespace Playback {
// @ 0x826927C8. Return the resolved ContentType this spec points at.
inline const ContentType& ContentSpec::GetContentType() const
{
    CGS_ASSERT_AT(mpContentType, "mpContentType", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1824);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpContentType) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name(reinterpret_cast<uintptr_t>(mpContentType)) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1825);
    return *mpContentType;
}

// @ 0x826928C8. Copy the au32Zone'th '|'-separated zone of the full path into
// apcPathOut (capacity auMaxLen, NUL-terminated). Returns true on success, false if
// the requested zone doesn't exist or won't fit.
// The original body is a header inline in CgsDataStructures.h (asserts h:1883/h:1886); the
// locals are the DWARF's (lpFullPath h:1885, luLen h:1888, lpNext h:1889, lu32I h:1891). Each
// skipped zone steps lpNext past its separator before shortening luLen (0x8269295C..0x82692970).
inline bool ContentSpec::GetPathZone(u32 lu32Zone, char* lpPathOut, size_t luMaxLen) const
{
    CGS_ASSERT_AT(lpPathOut, "lpPathOut", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1883);

    const char* lpFullPath = GetPath();
    CGS_ASSERT_AT(lpFullPath, "lpFullPath", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1886);

    size_t luLen = mu16PathLength;
    const char* lpNext;

    // Skip past lu32Zone leading zones, each terminated by SK_PATH_SEPERATOR ('|').
    for (u32 lu32I = 0; lu32I < lu32Zone; ++lu32I)
    {
        lpNext = strchr(lpFullPath, SK_PATH_SEPERATOR);
        if (!lpNext)
            return false;

        ++lpNext;
        luLen -= lpNext - lpFullPath;
        lpFullPath = lpNext;
    }

    // The zone runs until the next separator (or the end of the path).
    lpNext = strchr(lpFullPath, SK_PATH_SEPERATOR);
    if (lpNext)
        luLen = lpNext - lpFullPath;

    if (luLen > luMaxLen - 1)
        return false;

    strncpy(lpPathOut, lpFullPath, luLen);
    lpPathOut[luLen] = 0;
    return true;
}
}}

namespace CgsSound { namespace Playback {
inline void* Content::GetData(EContentState aeExpectedState)
{
    // DWARF CgsContent.h:530 local lStrStream. ARTIST 0x82692AD0..0x82692B98: the raw state byte (lbz 0x1e, no mask) compared
    // signed (cmpw) with the argument; the message streams "Content : ", the content spec's inline path (spec + 0x10, 0x820AE3F4
    // and the null-substituting operator<<) and a newline (0x82001CC4).
    CGS_ASSERT_STREAM_AT(aeExpectedState == mu8ContentState,
                         "Content : " << GetContentSpec().macFullPath << "\n", CGS_ARTIST_CGSCONTENT_H_FILE, 530);
    return DoGetData();
}
}}

#endif
