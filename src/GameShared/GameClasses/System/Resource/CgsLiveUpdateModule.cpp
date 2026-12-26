#include "GameShared/GameClasses/System/Resource/CgsLiveUpdateModule.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                   // CGS_ASSERT
#include "GameShared/GameClasses/System/Resource/CgsLiveUpdateModuleIO.h"  // LiveUpdateIO::OutputBuffer (Get/SetStatus)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"    // Events::LoadBundleRequest
#include "GameShared/GameClasses/System/GameTalk/CgsGameTalk.h"            // CgsGameTalk::GameTalk::SendMessage
#include "SDKs/EA/GameTalk/GameTalk.h"                                     // EA::GameTalk::GameTalkMessage

#include "GameShared/GameClasses/Core/CgsStringUtils.h"

#include <cstring>   // strlen
#define CGS_ARTIST_CGSLIVEUPDATEMODULE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsLiveUpdateModule.cpp"
// ============================================================================
// CgsResource::LiveUpdateModule -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//   Construct          @ 0x828E6548
//   Destruct           @ 0x828E6708
//   Release            @ 0x828E6680
//   GameTalkMsgHandler @ 0x828DAF60
//   Update             @ 0x82903128
// See CgsLiveUpdateModule.h for the layout and behaviour overview.
// ============================================================================

namespace CgsResource
{
    // X360 off_830EA3F0 -- the process-wide live-update singleton.
    LiveUpdateModule* LiveUpdateModule::spInstance = 0;

    // ---- Construct @ 0x828E6548 ------------------------------------------------
    void LiveUpdateModule::Construct(CgsGameTalk::GameTalk* lpGameTalk)
    {
        // Only one live-update module may exist at a time.
        CGS_ASSERT_AT(spInstance == 0,
            "spInstance==NULL",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsLiveUpdateModule.cpp", 52 /* ARTIST 0x828E6574 */);


        // Chain the base single-buffered module Construct.
        ModuleSingleBuffered::Construct();

        // Bind + Clear the receiver queue (X360 sets capacity 512, alignment 16, buffer
        // = queue + 0x18, then Clear -- exactly EventReceiverQueue<512,16>::Construct()).
        mReceiverQueue.Construct();

        // Publish the singleton and the reply channel; init the state fields.
        spInstance     = this;
        mpGameTalk     = lpGameTalk;
        miField273     = 0;
        meReleaseStage = 1;
    }

    // The channel's name is read from a pointer variable (.data 0x82F34140 -> "LiveUpdate", 0x828E6640). PROVISIONAL NAME: no
    // build with symbols has this module.
    static const char* gpcLiveUpdateChannel = "LiveUpdate";

    // Raw ARTIST 0x828E65D8: register only on the first prepare pass.
    bool LiveUpdateModule::Prepare()
    {
        switch (static_cast<u32>(miField273))
        {
        default:
            CGS_FAIL_AT("Invalid stage\n", CGS_ARTIST_CGSLIVEUPDATEMODULE_FILE, 102);
            return false;
        case 0:
            miField273 = 0;
            mpGameTalk->RegisterMessageHandler(&LiveUpdateModule::GameTalkMsgHandler, gpcLiveUpdateChannel);
            mReceiverQueue.Clear();
            // Fall through.
        case 1:
            meReleaseStage = 0;
            miUpdateState = 0;
            miField273 = 1;
            return true;
        }
    }

    // ---- Destruct @ 0x828E6708 -------------------------------------------------
    void LiveUpdateModule::Destruct()
    {
        mReceiverQueue.Clear();
        ModuleSingleBuffered::Destruct();
    }

    // ---- Release @ 0x828E6680 --------------------------------------------------
    bool LiveUpdateModule::Release()
    {
        switch (static_cast<u32>(meReleaseStage))
        {
        default:
            CGS_FAIL_AT("Invalid stage\n", CGS_ARTIST_CGSLIVEUPDATEMODULE_FILE, 140);
            return false;
        case 0:
            meReleaseStage = 0;
            mReceiverQueue.Clear();
            // Fall through.
        case 1:
            miField273 = 0;
            meReleaseStage = 1;
            return true;
        }
    }

    // ---- GameTalkMsgHandler @ 0x828DAF60 ---------------------------------------
    // Static EA::GameTalk::MessageHandler. The X360 Hex-Rays mis-resolves the two
    // message reads as CgsNetwork::ServerInterfaceComponent::GetLastError / sub_82837E08;
    // the call sites pass the GameTalkMessage `this` (r3), so they are message accessors:
    // GetNumKeys() (compared == 1) and GetKeyContent("ReplaceResourcesFromFile").
    void LiveUpdateModule::GameTalkMsgHandler(EA::GameTalk::GameTalkMessage* lpMessage)
    {
        if (lpMessage->GetNumKeys() != 1)
            return;

        const char* lpcFileName = lpMessage->GetKeyContent("ReplaceResourcesFromFile");
        if (lpcFileName == 0)
            return;

        // Ignore the request if one is already armed/running (X360: spInstance + 0x44C != 0).
        if (spInstance->miUpdateState != 0)
            return;

        // OUTER guard (asm 0x828DAFAC: bge -> return): an oversized name aborts WITHOUT copying or
        // arming -- leave macFileName/miUpdateState untouched. This is a real early-out, not just an assert.
        if (std::strlen(lpcFileName) >= 256)
            return;

        CgsCore::StrnCpy(spInstance->macFileName, lpcFileName, sizeof(spInstance->macFileName));
        spInstance->miUpdateState = 1;
    }

    // ---- Update @ 0x82903128 ---------------------------------------------------
    void LiveUpdateModule::Update(CgsModule::IOBuffer* lpOutputBuffer)
    {
        LiveUpdateIO::OutputBuffer* lpBuffer =
            static_cast<LiveUpdateIO::OutputBuffer*>(lpOutputBuffer);
        lpBuffer->LockForWrite();

        switch (miUpdateState)
        {
        case 1:
            // Just armed -- start the settle countdown.
            mcUpdateCounter = 0;
            // fall through into the settle/advance path
            // fall through
        case 2:
        {
            mcUpdateCounter = (s8)(mcUpdateCounter + 1);
            miUpdateState   = 2;
            if (mcUpdateCounter < 5)
                break;

            // Settled: push the live-update LoadBundleRequest onto the request queue.
            CgsModule::VariableEventQueue<512, 16>* lpRequestQueue = lpBuffer->Get();

            Events::LoadBundleRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, macFileName, -1, true, false, false);   // DWARF CgsResourceIOEvents.h:129

            // Event type 2 (live-update load-bundle request); element size 148 on the
            // X360 -- use sizeof for the x64 build (the queue stores by byte image).
            const bool lbQueued = lpRequestQueue->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lRequest), 2,
                (s32)sizeof(Events::LoadBundleRequest));
            CGS_ASSERT_AT(lbQueued, "lpRequestQueue->LoadBundle(lBundleLoadRequest)", CGS_ARTIST_CGSLIVEUPDATEMODULE_FILE, 204);

            // fall through into the await-response check
            // fall through
        }
        case 3:
        {
            miUpdateState = 3;

            const s32 liNumResponses = mReceiverQueue.GetCount();
            if (liNumResponses > 0)
            {
                CGS_ASSERT_AT(liNumResponses == 1, "mReceiverQueue.GetLength()==1", CGS_ARTIST_CGSLIVEUPDATEMODULE_FILE, 215);

                // Read the loader's response. The X360 reads the s32 at offset +140 of the
                // first event payload (the BundleLoaderEvent base's miPoolId slot, which the
                // response repurposes as the result code): >= 0 means the replace succeeded.
                const char* lpcResult = "failed";
                const CgsModule::Event* lpResponse;
                s32 liSize;
                mReceiverQueue.GetFirstEvent(&lpResponse, &liSize);
                // ARTIST 0x82903258..0x82903274: the inlined GetFirstEvent's out-pointer is read unconditionally
                // (no result or null test; the empty path leaves it 0).
                const Events::BundleLoaderEvent* lpLoaderResponse =
                    reinterpret_cast<const Events::BundleLoaderEvent*>(lpResponse);
                if (lpLoaderResponse->miPoolId >= 0)
                    lpcResult = "success";

                mReceiverQueue.Clear();
                miUpdateState = 0;

                // Report the outcome back to the authoring tool over GameTalk.
                EA::GameTalk::GameTalkMessage lMessage("LiveUpdate");
                lMessage.AddKeyContent("Result", 0, lpcResult, (s32)std::strlen(lpcResult));
                mpGameTalk->SendMessage("Tool", &lMessage);
            }
            break;
        }
        default:
            break;
        }

        // Publish whether a live-update is still in flight (miUpdateState != 0).
        const bool lbInProgress = miUpdateState != 0;
        lpBuffer->SetStatus(&lbInProgress);

        lpBuffer->UnlockForWrite();
    }
}
