#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModule.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/Resources/CgsGuiResourceModule.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf
#include "GameShared/GameClasses/Containers/CgsHash.h"    // CgsContainers::CgsHash::CalculateHash
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"       // CgsResource::ID::HashString
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h" // LoadBundleRequest / UnloadBundleRequest / AcquireResourceRequest

#include <cstdlib>   // qsort
#include <cstring>   // strlen

// CgsGui::GuiResourceModule -- reconstructed from BURNOUT_X360_ARTIST.XEX (source
// CgsGuiResourceModule.cpp; the DecFIGS DWARF supplies every member/enum/local name and
// the PS3 build's line numbers, which the X360 baked asserts match one-for-one).
//
// THIS TU's functions (X360 addresses):
//   Construct                     0x8284FC08     Prepare                    0x8284FC88
//   Release                       0x8284FD90     Destruct                   0x8284FE50
//   Update                        0x8285F7A8     ProcessIncomingLoadRequests 0x828581A8
//   AddToBundleLoadQueue          0x82848090     SortBundleQueue            0x82848068
//   IsBundleQueuedToLoad          0x82848450     PopFromBundleLoadQueue     0x82848468
//   LoadBundle                    0x8285E7C0     UnloadBundle               0x8285E8C8
//   RequestResource               0x8285E9A8     HasPendingResourceRequests 0x8284EF48
//   LoadBundleForMissingResources 0x8285F708     ParseForAcquiredResources  0x8284FE88
//   ParseUnloaded                 0x8284FFE8     operator++(EReleaseStage&) 0x82847190
//
// Protocol (the module dispatch the whole GUI bundle IO rides):
//   requests in : GuiEventLoadRequest(39) records drained from InputBuffer::mLoadRequests
//                 -> AddToBundleLoadQueue -> maBundlesToLoad (sorted by type).
//   the machine : START loads PERSISTENTAPT + GUITEXTURES.BIN fire-and-forget, then per
//                 batch of <=5 pending records: acquire-by-id first (type-4 request); the
//                 misses get their container bundle file loaded (type-2 request) and are
//                 re-acquired; unloads ride type-3 requests matched back by path hash.
//                 Every outgoing request carries &mReceiverQueue as the reply target; the
//                 WAIT stage completes when the receiver count equals the issued count.
//   notify out  : SEND_NOTIFICATIONS posts GuiEventLoadNotification (queue type 14, with
//                 the resolved ResourceHandle) / GuiEventUnloadNotification (16) onto the
//                 OutputBuffer for the FSM controller / view chain to consume.
//
// The X360-baked assert file/line pairs are discarded per project convention (CGS_ASSERT
// supplies __FILE__/__LINE__); the streamed-StrStream assert forms are collapsed to their
// attested message literals, as the sibling CgsPoolModule.cpp TU does.
// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/Resources/CgsGuiResourceModule.cpp".

namespace CgsGui
{
    // The per-request-type path/name format-template table. DWARF CgsGuiResourceModule.cpp:29
    // names it (`const char* KAAC_RESOURCE_TEMPLATES[]`); the strings below are the X360 rdata
    // table @0x82F330C8 (24 slots; GuiAptPath/GuiAptSDPath are the binary's names for slots
    // 2/3), dumped from the ARTIST database. Dual use, exactly as the X360 reads it:
    //   - RequestResource formats [meResourceType] with the bundle name -> the resource-id
    //     string that is hashed (CgsResource::ID::HashString) for the acquire request.
    //   - AddToBundleLoadQueue / Update's START stage store the CONTAINER type's slot as the
    //     record's mpcPathToBundle -> LoadBundle/UnloadBundle format it into the file path.
    // ARTIST numbering note: the ARTIST enum drifted +1 from the PS3 DecFIGS enum from the
    // apt family onward (an extra apt slot at 6) -- the same drift the committed
    // BrnGuiViewModule.cpp / CgsGuiViewModule.cpp consumers pin (types 4..7 apt, 12 text,
    // 16 font). Values are therefore commented with their ARTIST roles, not the PS3 names.
    // DWARF CgsGuiResourceModule.cpp:29 declares `const char *[23] KAAC_RESOURCE_TEMPLATES` (internal linkage, pointers
    // not const): ARTIST reloads each slot from .data (0x82F330C8, 24 slots) where a `const char* const` table folds.
    static const char* KAAC_RESOURCE_TEMPLATES[24] =
    {
        "",                                  // [ 0] START
        "%s.bundle",                         // [ 1] plain bundle (container for type 11)
        "GuiApt\\%s.bundle",                 // [ 2] HD apt bundle   (X360 global GuiAptPath)
        "GuiAptSD\\%s.bundle",               // [ 3] SD apt bundle   (X360 global GuiAptSDPath)
        "%s.swf",                            // [ 4] apt movie
        "%s.swf",                            // [ 5] apt loading-screen movie
        "%s.swf",                            // [ 6] apt movie (ARTIST-only slot; the +1 drift)
        "%s.swf",                            // [ 7] apt persistent movie
        "%s.BUNDLE",                         // [ 8] HD flapt bundle
        "%sSD.BUNDLE",                       // [ 9] SD flapt bundle
        "%s",                                // [10] flapt persistent movie
        "%s",                                // [11] texture (GUITEXTURES.BIN loads verbatim)
        "%s.lang",                           // [12] localised text
        "Language\\%s.bundle",               // [13] localised-text bundle (container for 12)
        "Language\\Fonts\\%s.font",          // [14] HD font bundle
        "Language\\FontsSD\\%s.font",        // [15] SD font bundle
        "%s",                                // [16] font data
        "Fsm\\%s.dat",
        "%s",                                // [18] fsm (the LuaCode resource; id = hash of the bare name)
        "PostFx\\%s.pfx",                    // [19] pfx bundle (container for type 20)
        "PostFx\\%s",                        // [20] pfx
        "PostFx/colourcubedictionary.bin",   // [21] pfx colour-cube dictionary (container for 22)
        "%s",                                // [22] pfx colour cube
        "",                                  // [23] DONE
    };

    // X360 0x82847190: post-increment the release stage, dev-asserting it never runs past DONE. The assert is the
    // header's line 236 (ARTIST li r5,0xec) with the header's own path.
    GuiResourceModule::EReleaseStage operator++(GuiResourceModule::EReleaseStage& leEnumIndex, int)
    {
        const GuiResourceModule::EReleaseStage leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<GuiResourceModule::EReleaseStage>(leEnumIndex + 1);
        CGS_ASSERT_AT(leEnumIndex <= GuiResourceModule::E_RELEASESTAGE_DONE,
                      "leEnumIndex <= GuiResourceModule::E_RELEASESTAGE_DONE",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\gui\\model\\Resources/CgsGuiResourceModule.h",
                      236);
        return leOldEnumIndex;
    }

    // X360 0x8284FC08. Base construct, bind the receiver queue (the X360 inlines
    // EventReceiverQueue<8192,16>::Construct: buffer ptr / capacity 0x2000 / alignment 16 /
    // Clear), then seed the counters and stages. meAcquireStage is NOT seeded here -- Prepare
    // arms it (the X360 leaves +0x230 untouched until Prepare's DONE stage).
    void GuiResourceModule::Construct(bool lHighDef)
    {
        CgsModule::ModuleSingleBuffered::Construct();

        mReceiverQueue.Construct();

        mbHighDef                      = lHighDef;
        mNumWaitingResourceAllocations = 0;
        miNumBundlesToLoad             = 0;
        miNumPendingResources          = 0;
        mePrepareStage                 = E_PREPARESTAGE_START;
        meReleaseStage                 = E_RELEASESTAGE_DONE;
        mbIsNewModule                  = true;
    }

    // X360 0x8284FC88. Staged prepare with fallthrough: each stage stamps itself then runs;
    // only a false base-manager Prepare suspends the walk (re-entry resumes at MANAGER).
    bool GuiResourceModule::Prepare(s32 liAptPersistentBundleBank,
                                    s32 liAptStreamedBundleBank,
                                    s32 liFontBundleBank,
                                    s32 liFSMBundleBank,
                                    s32 liLanguageBundleBank,
                                    s32 liTexturesBundlePoolId,
                                    s32 liGlobalTexturePoolId)
    {
        switch (mePrepareStage)
        {
            case E_PREPARESTAGE_START:
                mePrepareStage = E_PREPARESTAGE_START;
                // fall through
            case E_PREPARESTAGE_MANAGER:
                mePrepareStage = E_PREPARESTAGE_MANAGER;
                if (!CgsModule::ModuleSingleBuffered::Prepare())
                    return false;
                // fall through
            case E_PREPARESTAGE_RECEIVERQUEUE:
                mePrepareStage = E_PREPARESTAGE_RECEIVERQUEUE;
                mReceiverQueue.Clear();
                // fall through
            case E_PREPARESTAGE_BANKID:
                miAptStreamedBundleBank   = liAptStreamedBundleBank;
                miAptPersistentBundleBank = liAptPersistentBundleBank;
                miFontBundleBank          = liFontBundleBank;
                miFSMBundleBank           = liFSMBundleBank;
                miLanguageBundleBank      = liLanguageBundleBank;
                mePrepareStage            = E_PREPARESTAGE_BANKID;
                miTexturesBundlePoolId    = liTexturesBundlePoolId;
                miGlobalTexturePoolId     = liGlobalTexturePoolId;
                // fall through
            case E_PREPARESTAGE_DONE:
                meReleaseStage = E_RELEASESTAGE_START;
                meAcquireStage = E_ACQUIRESTAGE_START;
                mePrepareStage = E_PREPARESTAGE_DONE;
                return true;

            default:
                CGS_FAIL_AT(
                    "Unknown prepare stage", CGS_ARTIST_FILE, 191 /* ARTIST 0x8284FD68 */);

                return false;
        }
    }

    // X360 0x8284FD90. START clears the receiver queue then advances; MANAGER releases the
    // base; a completed walk (and a Release on an already-DONE module) resets the stage to
    // START and reports success (`li r11,0 / stw r11,0(r30)` -- the X360 tail store).
    bool GuiResourceModule::Release()
    {
        switch (meReleaseStage)
        {
            case E_RELEASESTAGE_START:
                mReceiverQueue.Clear();
                meReleaseStage++;
                // fall through
            case E_RELEASESTAGE_MANAGER:
                if (!CgsModule::ModuleSingleBuffered::Release())
                    break;
                meReleaseStage++;
                // fall through
            case E_RELEASESTAGE_DONE:
                meReleaseStage = E_RELEASESTAGE_START;
                return true;

            default:
                CGS_FAIL_AT("Unknown release stage", CGS_ARTIST_FILE, 241);
                break;
        }

        return false;
    }

    // X360 0x8284FE50.
    void GuiResourceModule::Destruct()
    {
        mReceiverQueue.Clear();
        CgsModule::ModuleSingleBuffered::Destruct();
    }

    // X360 0x828581A8. Every record in the input buffer's load-request queue is a
    // GuiEventLoadRequest (the X360 does not test the queue id); a DONE machine is kicked
    // back to the initial-request stage unconditionally at the tail.
    void GuiResourceModule::ProcessIncomingLoadRequests(InputBuffer* lpInput)
    {
        // DWARF CgsGuiResourceModule.cpp:692 lpLoadRequestQueue, :693 lStrStream (the streamed assert, ARTIST 0x8285823C),
        // :695 lpLoadRequest, :696 lpEvent, :697 liSize, :698 liId. GetNextEvent writes the next event straight into
        // lpEvent (ARTIST 0x8285826C..0x8285827C passes &lpEvent as both the source slot and the result slot).
        const InputBuffer::GuiEventQueue* lpLoadRequestQueue = lpInput->GetLoadRequests();
        CGS_ASSERT_STREAM_AT(lpLoadRequestQueue != 0,
                   "Invalid load request queue in GuiResourceModule::ProcessIncomingLoadRequests", CGS_ARTIST_FILE, 694);

        const CgsModule::Event* lpEvent;   // ARTIST stores nothing into the two slots before the call (0x8285823C..0x82858250)
        s32 liSize;
        s32 liId = lpLoadRequestQueue->GetFirstEvent(&lpEvent, &liSize);
        while (lpEvent != 0)
        {
            const GuiEventLoadRequest* lpLoadRequest = static_cast<const GuiEventLoadRequest*>(lpEvent);
            AddToBundleLoadQueue(lpLoadRequest);
            liId = lpLoadRequestQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
        }

        if (meAcquireStage == E_ACQUIRESTAGE_DONE)
            meAcquireStage = E_AQUIRESTAGE_INITIAL_REQUEST_RESOURCES;
    }

    // X360 0x82848090. Build the queue record: bare-name hash (or the carried resource id
    // for nameless records), the CONTAINER type's path template, the routed bank id; insert
    // + keep the queue sorted ascending by type (PopFromBundleLoadQueue pops the tail, so
    // higher-numbered types service first). Case values are the ARTIST enum (see the
    // template table note); the assert messages name the original's AddBundleToQueue.
    void GuiResourceModule::AddToBundleLoadQueue(const GuiEventLoadRequest* lpRequest)
    {
        // DWARF CgsGuiResourceModule.cpp:760 lStrStream (the streamed assert, ARTIST 0x828480D0), :762 lpBundleToLoad.
        // A named bundle leaves the record's resource id alone (ARTIST 0x8284817C jumps past that store).
        CGS_ASSERT_STREAM_AT(lpRequest != 0, "Invalid load request sent to GuiResourceModule::AddBundleToQueue", CGS_ARTIST_FILE, 761);

        GuiBundleToLoad* lpBundleToLoad = &maBundlesToLoad[miNumBundlesToLoad];

        if (lpRequest->mpacFileToLoad != 0)
        {
            lpBundleToLoad->mpcBundleNameToLoad    = lpRequest->mpacFileToLoad;
            lpBundleToLoad->muBundleNameToLoadHash = CgsContainers::CgsHash::CalculateHash(lpRequest->mpacFileToLoad);
        }
        else
        {
            lpBundleToLoad->mpcBundleNameToLoad    = 0;
            lpBundleToLoad->muResourceId           = lpRequest->muResourceId;
            lpBundleToLoad->muBundleNameToLoadHash = 0;
        }

        // The statements follow the PS3 line table (CgsGuiResourceModule.cpp:776..:783) and ARTIST 0x8284818C..0x828481B8:
        // type, request id, load/unload, the two flags, then the switch. ARTIST stores nothing else into the record
        // here (no unload hash, no resource handle), so the PC-era zeroing of those fields is gone.
        lpBundleToLoad->meResourceType       = lpRequest->meRequestType;
        lpBundleToLoad->muRequestId          = lpRequest->muLoadRequestId;
        lpBundleToLoad->meLoadUnload         = lpRequest->meLoadUnload;
        lpBundleToLoad->mbParsed             = false;
        lpBundleToLoad->mbLoaded             = false;

        // The case groups follow ARTIST's source order (jump table 0x828481D8: 18, 16, 11, 4..6, 7, 10, 12, 20, 22).
        switch (static_cast<s32>(lpBundleToLoad->meResourceType))
        {
            case 18:   // fsm -> the fsm bundle (the flow-controller load path)
                lpBundleToLoad->mpcPathToBundle = KAAC_RESOURCE_TEMPLATES[17];
                lpBundleToLoad->miBundleBank    = miFSMBundleBank;
                break;
            case 16:   // font data -> the HD/SD font bundle
                lpBundleToLoad->mpcPathToBundle = mbHighDef ? KAAC_RESOURCE_TEMPLATES[14]
                                                     : KAAC_RESOURCE_TEMPLATES[15];
                lpBundleToLoad->miBundleBank    = miFontBundleBank;
                break;
            case 11:   // texture -> plain bundle, textures pool
                lpBundleToLoad->mpcPathToBundle = KAAC_RESOURCE_TEMPLATES[1];
                lpBundleToLoad->miBundleBank    = miTexturesBundlePoolId;
                break;
            case 4:    // streamed apt movies -> the HD/SD apt bundle
            case 5:
            case 6:
                lpBundleToLoad->mpcPathToBundle = mbHighDef ? KAAC_RESOURCE_TEMPLATES[2]
                                                     : KAAC_RESOURCE_TEMPLATES[3];
                lpBundleToLoad->miBundleBank    = miAptStreamedBundleBank;
                break;
            case 7:    // persistent apt -> the HD/SD apt bundle, persistent bank
                lpBundleToLoad->mpcPathToBundle = mbHighDef ? KAAC_RESOURCE_TEMPLATES[2]
                                                     : KAAC_RESOURCE_TEMPLATES[3];
                lpBundleToLoad->miBundleBank    = miAptPersistentBundleBank;
                break;
            case 10:   // persistent flapt -> the HD/SD flapt bundle, persistent bank
                lpBundleToLoad->mpcPathToBundle = (mbHighDef == true) ? KAAC_RESOURCE_TEMPLATES[8]
                                                               : KAAC_RESOURCE_TEMPLATES[9];
                lpBundleToLoad->miBundleBank    = miAptPersistentBundleBank;
                break;
            case 12:   // localised text -> the language bundle; the record keeps the carried id
                lpBundleToLoad->mpcPathToBundle = KAAC_RESOURCE_TEMPLATES[13];
                lpBundleToLoad->miBundleBank    = miLanguageBundleBank;
                lpBundleToLoad->muResourceId    = lpRequest->muResourceId;
                break;
            case 20:   // pfx -> the pfx bundle (shares the fsm bank)
                lpBundleToLoad->mpcPathToBundle = KAAC_RESOURCE_TEMPLATES[19];
                lpBundleToLoad->miBundleBank    = miFSMBundleBank;
                break;
            case 22:   // pfx colour cube -> the colour-cube dictionary
                lpBundleToLoad->mpcPathToBundle = KAAC_RESOURCE_TEMPLATES[21];
                lpBundleToLoad->miBundleBank    = miGlobalTexturePoolId;
                break;
            default:
                CGS_FAIL_AT("Unexpected resource type in GuiResourceModule::AddBundleToQueue", CGS_ARTIST_FILE, 902);
                break;
        }

        ++miNumBundlesToLoad;
        CGS_ASSERT_STREAM_AT(miNumBundlesToLoad <= KI_MAX_BUNDLES_TO_LOAD,
                   "Trying to load too many bundles at once in GuiResourceModule::AddBundleToQueue", CGS_ARTIST_FILE, 909);

        std::qsort(maBundlesToLoad, static_cast<size_t>(miNumBundlesToLoad),
                   sizeof(GuiBundleToLoad), &GuiResourceModule::SortBundleQueue);
    }

    // X360 0x82848068. Ascending by request type (the X360 compares the +0x18 field).
    s32 GuiResourceModule::SortBundleQueue(const void* lpLeft, const void* lpRight)
    {
        const GuiBundleToLoad* lpBundleLeft  = static_cast<const GuiBundleToLoad*>(lpLeft);
        const GuiBundleToLoad* lpBundleRight = static_cast<const GuiBundleToLoad*>(lpRight);
        if (lpBundleLeft->meResourceType > lpBundleRight->meResourceType)
            return 1;
        if (lpBundleLeft->meResourceType < lpBundleRight->meResourceType)
            return -1;
        return 0;
    }

    // X360 0x82848450.
    bool GuiResourceModule::IsBundleQueuedToLoad()
    {
        // ARTIST 0x82848450..0x82848464: `li r3,1 ; cmpwi ; bgtlr ; li r3,0` -- two returns, not one expression.
        if (miNumBundlesToLoad > 0)
        {
            return true;
        }
        return false;
    }

    // X360 0x82848468. Pops the tail record by value.
    GuiResourceModule::GuiBundleToLoad GuiResourceModule::PopFromBundleLoadQueue()
    {
        CGS_ASSERT_AT(miNumBundlesToLoad > 0,
            "miNumBundlesToLoad > 0", CGS_ARTIST_FILE, 949 /* ARTIST 0x82848498 */);

        --miNumBundlesToLoad;
        return maBundlesToLoad[miNumBundlesToLoad];
    }

    // X360 0x8285E7C0. Format the container path from the record's template, post the
    // LoadBundleRequest (queue type 2; X360 payload 148 -- the pointer member widens on
    // x64) with this module's receiver queue as the reply target, and count it outstanding.
    void GuiResourceModule::LoadBundle(const GuiBundleToLoad& lBundle, OutputBuffer* lpOutput)
    {
        // DWARF CgsGuiResourceModule.cpp:967 (lStrStream), :969 (lacBundleName), :975 (lBundleRequest).
        CGS_ASSERT_STREAM_AT(lpOutput != 0, "Invalid output buffer in GuiResourceModule::LoadBundle", CGS_ARTIST_FILE, 969);

        char lacBundleName[128];
        CgsCore::SPrintf(lacBundleName, 128, lBundle.mpcPathToBundle, lBundle.mpcBundleNameToLoad);

        CgsResource::Events::LoadBundleRequest lBundleRequest;
        lBundleRequest.Construct(&mReceiverQueue, static_cast<s32>(lBundle.meResourceType), lacBundleName,
                                 lBundle.miBundleBank, false, false, false);
        lpOutput->GetResourceRequestQueue()->LoadBundle(lBundleRequest);
        ++mNumWaitingResourceAllocations;
    }

    // X360 0x8285E8C8. Format the container path, stamp the record's full-path hash (the
    // key ParseUnloaded matches the completion by), post the UnloadBundleRequest (queue
    // type 3; X360 payload 144), then the unload-request notification, and count it.
    void GuiResourceModule::UnloadBundle(GuiBundleToLoad& lBundle, OutputBuffer* lpOutput)
    {
        // DWARF CgsGuiResourceModule.cpp: lacBundleName, lBundleUnloadRequest, lUnloadRequestNotification.
        char lacBundleName[128];
        CgsCore::SPrintf(lacBundleName, 128, lBundle.mpcPathToBundle, lBundle.mpcBundleNameToLoad);

        lBundle.muUnloadFileNameHash = CgsContainers::CgsHash::CalculateHash(
            lacBundleName, static_cast<int>(std::strlen(lacBundleName)));

        CgsResource::Events::UnloadBundleRequest lBundleUnloadRequest;
        lBundleUnloadRequest.Construct(&mReceiverQueue, static_cast<s32>(lBundle.meResourceType), lacBundleName,
                                       lBundle.miBundleBank, false);
        lpOutput->GetResourceRequestQueue()->UnloadBundle(lBundleUnloadRequest);

        GuiEventUnloadRequestNotification lUnloadRequestNotification;
        lUnloadRequestNotification.meRequestType   = lBundle.meResourceType;
        lUnloadRequestNotification.muLoadRequestId = lBundle.muRequestId;
        lUnloadRequestNotification.muFileNameHash  = lBundle.muBundleNameToLoadHash;
        lpOutput->AddUnloadRequestNotification(&lUnloadRequestNotification);

        ++mNumWaitingResourceAllocations;
    }

    // X360 0x8285E9A8. Post the acquire-by-id request (queue type 4; X360 payload 24): the
    // localised-text type (12) and nameless records carry their resource id directly;
    // everything else hashes the type's templated name. ARTIST8285EA90/A8 stores
    // the full ID; the shared request contains no refcount-policy flag.
    void GuiResourceModule::RequestResource(const GuiBundleToLoad& lBundle, OutputBuffer* lpOutput)
    {
        // DWARF CgsGuiResourceModule.cpp:1048 (lStrStream), :1050 (lResourceRequest), :1054 (lacResourceName), :1068 (lId).
        CGS_ASSERT_STREAM_AT(lpOutput != 0, "Invalid output buffer in GuiResourceModule::RequestResource", CGS_ARTIST_FILE, 1050);

        CgsResource::Events::AcquireResourceRequest lResourceRequest;
        if (static_cast<s32>(lBundle.meResourceType) != 12 && lBundle.mpcBundleNameToLoad != 0)
        {
            char lacResourceName[128];
            CgsCore::SPrintf(lacResourceName, 128,
                             KAAC_RESOURCE_TEMPLATES[static_cast<s32>(lBundle.meResourceType)],
                             lBundle.mpcBundleNameToLoad);
            // The bundle entry ids are the zero-extended 32-bit name hash (verified against
            // the PC repack: FSM\BRNLEGALFSM.BUNDLE's LuaCode entry id == HashString("BRNLEGALFSM")).
            lResourceRequest.Construct(&mReceiverQueue, static_cast<s32>(lBundle.muRequestId), lBundle.miBundleBank,
                                       lacResourceName);
        }
        else
        {
            CgsResource::ID lId;
            lId.SetHash(lBundle.muResourceId);
            lResourceRequest.Construct(&mReceiverQueue, static_cast<s32>(lBundle.muRequestId), lBundle.miBundleBank, lId);
        }
        lpOutput->GetResourceRequestQueue()->AcquireResource(lResourceRequest);
        ++mNumWaitingResourceAllocations;
    }

    // X360 0x8284EF48. Clears the outgoing request queue (the downstream modules consumed
    // this frame's records), then reports whether responses are still outstanding: the
    // issued count vs the receiver queue's received count (X360 +0x254 vs +0x1184 --
    // +0x1184 is mReceiverQueue's miCount field).
    bool GuiResourceModule::HasPendingResourceRequests(OutputBuffer* lpOutput)
    {
        lpOutput->GetResourceRequestQueue()->Clear();
        return mReceiverQueue.GetLength() != mNumWaitingResourceAllocations;
    }

    // X360 0x8285F708. Every pending LOAD record that did not acquire directly gets its
    // container bundle file loaded.
    void GuiResourceModule::LoadBundleForMissingResources(OutputBuffer* lpOutput)
    {
        // DWARF CgsGuiResourceModule.cpp:276 liPendingResourceIndex, :279 lBundle (const reference).
        for (s32 liPendingResourceIndex = 0; liPendingResourceIndex < miNumPendingResources; ++liPendingResourceIndex)
        {
            const GuiBundleToLoad& lBundle = maBundlesPending[liPendingResourceIndex];
            if (!lBundle.mbLoaded && lBundle.meLoadUnload == E_GUI_RESOURCEREQUEST_LOAD)
            {
                CGS_ASSERT_AT(lBundle.mbParsed == false,
                    "lBundle.mbParsed == false", CGS_ARTIST_FILE, 283 /* ARTIST 0x8285F768 */);

                LoadBundle(lBundle, lpOutput);
            }
        }
    }

    // X360 0x8284FE88. Walk the receiver queue's type-4 acquire responses: each matches the
    // first unparsed pending LOAD record with the same request id; a response whose handle
    // is not the default (null) handle marks the record parsed+loaded and stores the handle
    // (the X360 compares against its zero-initialised module-static default handle at
    // 0x8305F174/78 -- the null handle on the x64 build).
    void GuiResourceModule::ParseForAcquiredResources()
    {
        // DWARF CgsGuiResourceModule.cpp:301 lpResponse, :302 liSize, :303 liEventId, :304 lpAcquireResponse, :305
        // liResponseEventId, :320 liPendingResourceIndex, :323 lBundle (const). GetFirstEvent carries the count test
        // (ARTIST 0x8284FE9C is its one compare; a GetLength guard before it was a second one), the response is the
        // resource system's own AcquireResourceResponse (+0x18 handle, CgsResourceIOEvents.h), and the handle is tested
        // against the module's NULLResourceHandle copy (0x8305F174, ARTIST 0x8284FF6C..0x8284FF94).
        const CgsModule::Event* lpResponse;
        s32 liSize;
        s32 liEventId = mReceiverQueue.GetFirstEvent(&lpResponse, &liSize);
        while (lpResponse != 0)
        {
            if (liEventId == 4)
            {
                const CgsResource::Events::AcquireResourceResponse* lpAcquireResponse =
                    static_cast<const CgsResource::Events::AcquireResourceResponse*>(lpResponse);
                s32 liResponseEventId = lpAcquireResponse->GetEventId();

                for (s32 liPendingResourceIndex = 0; liPendingResourceIndex < miNumPendingResources; ++liPendingResourceIndex)
                {
                    GuiBundleToLoad& lBundle = maBundlesPending[liPendingResourceIndex];
                    if (!lBundle.mbParsed &&
                        lBundle.meLoadUnload == E_GUI_RESOURCEREQUEST_LOAD &&
                        liResponseEventId == static_cast<s32>(lBundle.muRequestId))
                    {
                        CGS_ASSERT_AT(lBundle.mbLoaded == false, "lBundle.mbLoaded == false", CGS_ARTIST_FILE, 329);
                        if (!(lpAcquireResponse->GetHandle() == CgsResource::NULLResourceHandle))
                        {
                            lBundle.mbParsed        = true;
                            lBundle.mbLoaded        = true;
                            lBundle.mResourceHandle = lpAcquireResponse->GetHandle();
                        }
                        break;
                    }
                }
            }

            liEventId = mReceiverQueue.GetNextEvent(lpResponse, &lpResponse, &liSize);
        }
    }

    // X360 0x8284FFE8. Walk the receiver queue's type-3 unload completions: hash the
    // response's file path (the X360 reads the string at the BundleLoaderEvent's X360 +9
    // macFileName slot) and mark the matching pending UNLOAD record parsed + unloaded
    // (`stb 1 / stb 0` onto mbParsed/mbLoaded in the X360 body).
    void GuiResourceModule::ParseUnloaded()
    {
        // GetFirstEvent already carries the length test (ARTIST 0x8284FFFC..0x82850004 is its one compare); a
        // GetLength guard before it was a second compare.
        // DWARF CgsGuiResourceModule.cpp:364..369 lpResponse / liSize / liEventId / lpUnloadResponse /
        // luUnloadBundleNameHash, :384 liPendingResourceIndex, :387 lBundle.
        const CgsModule::Event* lpResponse = 0;
        s32 liSize = 0;
        s32 liEventId = mReceiverQueue.GetFirstEvent(&lpResponse, &liSize);
        while (lpResponse != 0)
        {
            if (liEventId == 3)
            {
                const CgsResource::Events::UnloadBundleResponse* lpUnloadResponse =
                    static_cast<const CgsResource::Events::UnloadBundleResponse*>(lpResponse);

                const u32 luUnloadBundleNameHash = CgsContainers::CgsHash::CalculateHash(
                    lpUnloadResponse->GetFileName(),
                    static_cast<int>(std::strlen(lpUnloadResponse->GetFileName())));

                for (s32 liPendingResourceIndex = 0; liPendingResourceIndex < miNumPendingResources; ++liPendingResourceIndex)
                {
                    GuiBundleToLoad& lBundle = maBundlesPending[liPendingResourceIndex];
                    if (lBundle.meLoadUnload == E_GUI_RESOURCEREQUEST_UNLOAD &&
                        lBundle.muUnloadFileNameHash == luUnloadBundleNameHash)
                    {
                        lBundle.mbParsed = true;
                        lBundle.mbLoaded = false;
                        break;
                    }
                }
            }

            liEventId = mReceiverQueue.GetNextEvent(lpResponse, &lpResponse, &liSize);
        }
    }

    // ARTIST8285F7A8: process one acquire stage, then unlock the output buffer.
    void GuiResourceModule::Update(InputBuffer* lpInput, OutputBuffer* lpOutput)
    {
        CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", CGS_ARTIST_FILE, 425);
        CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", CGS_ARTIST_FILE, 426);

        lpInput->LockForRead();
        lpOutput->LockForWrite();

        ProcessIncomingLoadRequests(lpInput);
        lpInput->UnlockForRead();

        switch (meAcquireStage)
        {
            case E_ACQUIRESTAGE_START:
            {
                // The boot loads: PERSISTENTAPT (type 7, persistent apt bank) and
                // GUITEXTURES.BIN (type 11, textures pool), fire-and-forget (never enter
                // the pending set -- they are counted and waited on only).
                miNumPendingResources          = 0;
                mNumWaitingResourceAllocations = 0;

                // DWARF CgsGuiResourceModule.cpp:441 lBundle; ARTIST 0x8285F8A0..0x8285F910 writes only the name, path,
                // type and bank into it (no zeroing of the rest of the record), in the order path (0xB4), bank (0xC4),
                // name (0xA0), type (0xB8) (0x8285F8A4..0x8285F8CC, then 0x8285F8EC..0x8285F900).
                GuiBundleToLoad lBundle;
                lBundle.mpcPathToBundle     = mbHighDef ? KAAC_RESOURCE_TEMPLATES[2]
                                                        : KAAC_RESOURCE_TEMPLATES[3];
                lBundle.miBundleBank        = miAptPersistentBundleBank;
                lBundle.mpcBundleNameToLoad = "PERSISTENTAPT";
                lBundle.meResourceType      = static_cast<ResourceRequestTypes>(7);
                LoadBundle(lBundle, lpOutput);

                lBundle.mpcPathToBundle     = KAAC_RESOURCE_TEMPLATES[11];
                lBundle.miBundleBank        = miTexturesBundlePoolId;
                lBundle.mpcBundleNameToLoad = "GUITEXTURES.BIN";
                lBundle.meResourceType      = static_cast<ResourceRequestTypes>(11);
                LoadBundle(lBundle, lpOutput);

                meAcquireStage   = E_ACQUIRESTAGE_WAIT;
                meAfterWaitStage = E_AQUIRESTAGE_INITIAL_REQUEST_RESOURCES;
                break;
            }

            case E_ACQUIRESTAGE_WAIT:
                if (!HasPendingResourceRequests(lpOutput))
                    meAcquireStage = meAfterWaitStage;
                break;

            case E_AQUIRESTAGE_INITIAL_REQUEST_RESOURCES:
            {
                miNumPendingResources          = 0;
                mNumWaitingResourceAllocations = 0;
                mReceiverQueue.Clear();

                for (; IsBundleQueuedToLoad(); ++miNumPendingResources)
                {
                    if (miNumPendingResources >= KI_MAX_RESOURCES_WITHOUT_WAITING)
                        break;

                    GuiBundleToLoad lBundle = PopFromBundleLoadQueue();
                    if (lBundle.meLoadUnload == E_GUI_RESOURCEREQUEST_LOAD)
                        RequestResource(lBundle, lpOutput);
                    else
                        UnloadBundle(lBundle, lpOutput);
                    maBundlesPending[miNumPendingResources] = lBundle;
                }

                if (miNumPendingResources == 0)
                {
                    meAcquireStage = E_ACQUIRESTAGE_DONE;
                }
                else
                {
                    meAfterWaitStage = E_AQUIRESTAGE_LOAD_BUNDLES;
                    meAcquireStage   = E_ACQUIRESTAGE_WAIT;
                }
                break;
            }

            case E_AQUIRESTAGE_LOAD_BUNDLES:
                mNumWaitingResourceAllocations = 0;
                ParseForAcquiredResources();
                LoadBundleForMissingResources(lpOutput);
                ParseUnloaded();
                mReceiverQueue.Clear();
                if (mNumWaitingResourceAllocations == 0)
                {
                    meAcquireStage = E_AQUIRESTAGE_SEND_NOTIFICATIONS;
                }
                else
                {
                    meAfterWaitStage = E_AQUIRESTAGE_REQUEST_RESOURCE_AFTER_BUNDLE_LOAD;
                    meAcquireStage   = E_ACQUIRESTAGE_WAIT;
                }
                break;

            case E_AQUIRESTAGE_REQUEST_RESOURCE_AFTER_BUNDLE_LOAD:
                mNumWaitingResourceAllocations = 0;
                mReceiverQueue.Clear();
                for (s32 liPendingResourceIndex = 0; liPendingResourceIndex < miNumPendingResources; ++liPendingResourceIndex)
                {
                    GuiBundleToLoad& lBundle = maBundlesPending[liPendingResourceIndex];
                    if (!lBundle.mbParsed && !lBundle.mbLoaded)
                        RequestResource(lBundle, lpOutput);
                }
                meAcquireStage   = E_ACQUIRESTAGE_WAIT;
                meAfterWaitStage = E_AQUIRESTAGE_REQUEST_REMAINING_RESOURCES;
                break;

            case E_AQUIRESTAGE_REQUEST_REMAINING_RESOURCES:
                ParseForAcquiredResources();
                meAcquireStage = E_AQUIRESTAGE_SEND_NOTIFICATIONS;
                // fall through (the X360 falls straight into the notification sweep)
            case E_AQUIRESTAGE_SEND_NOTIFICATIONS:
            {
                // DWARF CgsGuiResourceModule.cpp:617 liPendingResourceIndex, :620 lBundle, :626 lResourceHandle, :627 / :628
                // lStrStream (the two streamed asserts, ARTIST 0x8285FBCC / 0x8285FC0C), :631 lLoadedEvent, :644
                // lResourceUnloaded. ARTIST 0x8285FBB8..0x8285FC5C copies the handle (one 8-byte ld / std) before it tests it.
                for (s32 liPendingResourceIndex = 0; liPendingResourceIndex < miNumPendingResources; ++liPendingResourceIndex)
                {
                    GuiBundleToLoad& lBundle = maBundlesPending[liPendingResourceIndex];

                    CGS_ASSERT_AT(lBundle.mbParsed, "lBundle.mbParsed", CGS_ARTIST_FILE, 623);
                    if (lBundle.meLoadUnload == E_GUI_RESOURCEREQUEST_LOAD)
                    {
                        CgsResource::ResourceHandle lResourceHandle = lBundle.mResourceHandle;
                        void* const* lppResourceMemory =
                            reinterpret_cast<void* const*>(lResourceHandle.GetResource());
                        CGS_ASSERT_STREAM_AT(lppResourceMemory != 0,
                                   "Invalid resource in GuiResourceModule::ParseResource", CGS_ARTIST_FILE, 628);
                        CGS_ASSERT_STREAM_AT(*lppResourceMemory != 0,
                                   "Invalid memory resource in GuiResourceModule::ParseResource", CGS_ARTIST_FILE, 629);

                        GuiEventLoadNotification lLoadedEvent;
                        lLoadedEvent.mResourceHandle = lResourceHandle;
                        lLoadedEvent.muLoadRequestId = lBundle.muRequestId;
                        lLoadedEvent.meRequestType   = lBundle.meResourceType;
                        lpOutput->AddLoadNotification(&lLoadedEvent);

                        lBundle.mbParsed = true;
                    }
                    else
                    {
                        GuiEventUnloadNotification lResourceUnloaded;
                        lResourceUnloaded.meRequestType   = lBundle.meResourceType;
                        lResourceUnloaded.muLoadRequestId = lBundle.muRequestId;
                        lResourceUnloaded.muFileNameHash  = lBundle.muBundleNameToLoadHash;
                        lpOutput->AddUnloadNotification(&lResourceUnloaded);

                        lBundle.mbParsed = true;
                    }
                }
                meAcquireStage = E_AQUIRESTAGE_INITIAL_REQUEST_RESOURCES;
                break;
            }

            case E_ACQUIRESTAGE_DONE:
                break;

            default:
                CGS_FAIL_AT("Invalid state in GuiResourceModule::Update", CGS_ARTIST_FILE, 671);
                break;
        }

        lpOutput->UnlockForWrite();
    }
}

#undef CGS_ARTIST_FILE
