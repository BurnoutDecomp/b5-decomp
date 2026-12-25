#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x822C9F68 references 0x8201AE48.
#include "GameSource/World/EntityModules/WorldEntityModule/PVSModule/BrnPVSModule.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleSingleBufferedTemplate.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"   // GameDataIO::GameDataAssetEvent
#define CGS_ARTIST_BRNPVSMODULE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\worldentitymodule\\PVSModule/BrnPVSModule.h"
#include "rw/math/vpu/vector2_operation.h"                    // Magnitude, Normalize, Dot, Select (Vector2)
#define CGS_ARTIST_BRNPVSMODULE_FILE_ABSOLUTE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/WorldEntityModule/PVSModule/BrnPVSModule.cpp"
// ============================================================================
// Reconstructed from BURNOUT_X360_ARTIST.XEX -- BrnWorld::PVSModule.
//
//   PVSModule()              @ 0x827E4CC8
//   Construct()              @ 0x822C3F50
//   Prepare()                @ 0x82302E00
//   Update()                 @ 0x822EE050
//   Release()                @ 0x822A8AD8
//   GetInputInterface()      @ 0x822BAF78
//   GetOutputInterface()     @ 0x822BAFF0
//   GetGameDataRequestInt()  @ 0x822BB068
//
// The three interface getters each read the base ModuleSingleBuffered's
// GetInputStructure()/GetOutputStructure() into r31 and, on null, fire TWO streamed
// asserts (the inlined template tripwire "lpBuffer != NULL"
// CgsModuleSingleBufferedTemplate.h:73/82, then the PVS-level "lpInputBuffer" /
// "lpOutputBuffer" BrnPVSModule.h:122/130/138). CGS_ASSERT supplies __FILE__/__LINE__
// itself; the baked file/line are not reproduced.
// ============================================================================
namespace BrnWorld
{
f32 mfCentreZoneBaseScore         = 100.0f;
f32 mfImmediateZoneBaseScore      = 10.0f;
f32 mfSecondaryZoneBaseScore      = 9.8f;
f32 mfDirectionalScoreMultiplier = 1.0f;

    // X360 0x827E4CC8. The asm: set the base vtable, construct the two base RWMutexes
    // (this+0x10, this+0x118; RWMutex(NULL, true)), set the PVSModule vtable, clear the
    // flag byte (stb 0 @ +0x1B58), then run BaseResourcePtr's empty-state initialiser
    // (@ +0x1D78: three zero words then three self-pointers then a zero word). The base
    // and member constructors handle the mutexes, the buffers and the resource pointer. The stage
    // members and mbDebugRestrictZoneLists have no initialiser (nothing is stored at +0x1D70 /
    // +0x1D74 / +0x1FB0; Construct @0x822C3F50 seeds them).
    PVSModule::PVSModule()
        : mZoneList()
        , mReceiverQueue()
    {
    }

    // X360 0x822C3F50.
    //   ModuleSingleBuffered::Construct(this)
    //   *(this+0x1D74) = 2                    meReleaseStage  = E_RELEASESTAGE_DONE
    //   *(this+0x1D70) = 0                    mePrepareStage  = E_PREPARESTAGE_START
    //   *(recv+0x10) = 512; *(recv+0x14) = 16; *(recv+0x00) = recv+0x18; Clear(recv)
    //                                         == EventReceiverQueue<512,16>::Construct
    //   *(this+0x1FB0) = 0 (stb)              mbCurrentZoneOnly = false
    void PVSModule::Construct()
    {
        CgsModule::ModuleSingleBuffered::Construct();

        meReleaseStage = E_RELEASESTAGE_DONE;    // stw 2, 0x1D74
        mePrepareStage = E_PREPARESTAGE_START;   // stw 0, 0x1D70

        mReceiverQueue.Construct();              // miCapacity 512 / miAlignment 16 / buffer = +0x18, then Clear

        mbDebugRestrictZoneLists = false;         // stb 0, 0x1FB0
    }

    // X360 0x82302E00. The PVS data load stage machine.
    bool PVSModule::Prepare()
    {
        PVSIO::OutputBuffer* lpOutputBuffer = 0;

        // Past the module stage the output buffer is taken for write up-front and reset, so
        // that every early-out below leaves an empty response/request pair behind.
        if ( mePrepareStage > E_PREPARESTAGE_MODULE )
        {
            lpOutputBuffer = SafeLockOutputForWrite();
            lpOutputBuffer->mOutputInterface.mGetZoneResponseQueue.Clear();                      // stw 0, 8(buffer)
            lpOutputBuffer->mGameDataRequestInterface.mRequestQueue.Clear(); // VariableEventQueue<512,16>::Clear @ +0x1718
        }

        switch ( mePrepareStage )
        {
            case E_PREPARESTAGE_START:
            case E_PREPARESTAGE_MODULE:
            {
                mePrepareStage = E_PREPARESTAGE_MODULE;

                if ( !CgsModule::ModuleSingleBuffered::Prepare() )
                {
                    break;
                }
            }
            // fall through

            case E_PREPARESTAGE_REQUEST:
            {
                mePrepareStage = E_PREPARESTAGE_REQUEST;

                // The module stage did not take the lock; take it now (the X360 calls the
                // template's SafeLockOutputForWrite @0x822AA000 here) and reset the buffer.
                if ( lpOutputBuffer == 0 )
                {
                    lpOutputBuffer = SafeLockOutputForWrite();
                    lpOutputBuffer->mOutputInterface.mGetZoneResponseQueue.Clear();
                    lpOutputBuffer->mGameDataRequestInterface.mRequestQueue.Clear();
                }

                lpOutputBuffer->mGameDataRequestInterface.LoadPVS( &mReceiverQueue, 0, KI_PVS_POOL_ID );
                mReceiverQueue.Clear();
            }
            // fall through

            case E_PREPARESTAGE_WAITING:
            {
                mePrepareStage = E_PREPARESTAGE_WAITING;

                if ( mReceiverQueue.GetLength() < 1 )
                {
                    break;
                }

                {
                    const CgsModule::Event* lpEventData = 0;
                    s32 liEventSize = 0;
                    s32 liEventType = mReceiverQueue.GetFirstEvent( &lpEventData, &liEventSize );

                    while ( lpEventData != 0 )
                    {
                        // ARTIST 0x82302F5C lays the failing arm out first (`beq` over it into the handle copy).
                        if ( liEventType != KI_EVENT_GET_PVS )
                        {
                            CgsDev::Assert::BeginAssert();
                            CgsDev::Assert::FireAssert( "Invalid event received\n",
                                CGS_ASSERT_LOCATION(CGS_ARTIST_BRNPVSMODULE_FILE_ABSOLUTE, 155) );
                            CgsDev::Assert::EndAssert();
                        }
                        else
                        {
                            const BrnResource::GameDataIO::GameDataAssetEvent* lpAssetEvent =
                                reinterpret_cast<const BrnResource::GameDataIO::GameDataAssetEvent*>( lpEventData );

                            // ld r11,0x20(event) -> the acquired ZoneList's ResourceHandle.
                            const CgsResource::ResourceHandle lHandle = static_cast<const BrnResource::GameDataIO::GetPVSResponse*>(lpAssetEvent)->GetPVSHandle();
                            mZoneList = lHandle;
                        }

                        liEventType = mReceiverQueue.GetNextEvent( lpEventData, &lpEventData, &liEventSize );
                    }
                }

                mReceiverQueue.Clear();
            }
            // fall through

            case E_PREPARESTAGE_DONE:
            {
                PVSIO::OutputBuffer* lpDoneBuffer = static_cast<PVSIO::OutputBuffer*>( LockOutputForWrite() );
                lpDoneBuffer->mOutputInterface.mGetZoneResponseQueue.Clear();
                lpDoneBuffer->mGameDataRequestInterface.mRequestQueue.Clear();
                lpDoneBuffer->mOutputInterface.muTotalZones = mZoneList->GetTotalZones();   // stw zoneList->+0x10, 0x1710(buffer)
                UnlockOutputForWrite();

                // The X360 leaves the machine ready to re-run from the module stage and arms
                // the release machine (stw 1,0x1D70 / stw 0,0x1D74).
                mePrepareStage = E_PREPARESTAGE_MODULE;
                meReleaseStage = E_RELEASESTAGE_START;

                UnlockOutputForWrite();   // the up-front lock taken at the top of the function
                return true;
            }

            default:
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert( "Invalid Stage\n",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_BRNPVSMODULE_FILE_ABSOLUTE, 200) );
                CgsDev::Assert::EndAssert();
                break;
            }
        }

        if ( lpOutputBuffer != 0 )
        {
            UnlockOutputForWrite();
        }
        return false;
    }

    // X360 0x822A8AD8.
    bool PVSModule::Release()
    {
        // The modules' resumable-stage switch (LegacySrc BrnTriggerEntityModule.cpp shape; ARTIST
        // 0x822A8AD8): a failed base Release breaks out to the shared `return false`, DONE owns the
        // success tail, the default asserts (line 257) and falls out.
        switch (meReleaseStage)
        {
            case E_RELEASESTAGE_START:
            {
            }
            // fall through
            case E_RELEASESTAGE_MODULE:
            {
                meReleaseStage = E_RELEASESTAGE_MODULE;

                if (!CgsModule::ModuleSingleBuffered::Release())
                {
                    break;
                }
            }
            // fall through
            case E_RELEASESTAGE_DONE:
            {
                meReleaseStage = E_RELEASESTAGE_MODULE;
                mePrepareStage = E_PREPARESTAGE_START;
                return true;
            }
            break;

            default:
            {
                CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_BRNPVSMODULE_FILE_ABSOLUTE, 257);
            }
        }
        return false;
    }

    // =========================================================================
    // X360 0x822EE050, DWARF BrnPVSModule.cpp:288 -- the PVS query.
    //
    // For every GetZoneRequest queued this frame: resolve the request position to a Zone
    // through the loaded ZoneList (using the previous reply's zone index as the search
    // hint), then publish one GetZoneResponse describing the centre zone plus, unless
    // mbDebugRestrictZoneLists is set, all of its safe and unsafe neighbours. When the
    // request carries a velocity every zone also gets a score: the centre's base score, or
    // max(0, dot(unit(centre - position), unit(velocity))) times the multiplier on top of
    // the immediate / secondary base score.
    // =========================================================================
    void PVSModule::Update()
    {
        PVSIO::OutputBuffer* lpOutput = static_cast<PVSIO::OutputBuffer*>( LockOutputForWrite() );   // DWARF :297
        PVSIO::InputBuffer*  lpInput  = static_cast<PVSIO::InputBuffer*>( LockInputForRead() );      // :298

        lpOutput->Clear();

        PVSIO::InputInterface*  lpInputInterface  = lpInput->GetInputInterface();                    // :293
        PVSIO::OutputInterface* lpOutputInterface = lpOutput->GetOutputInterface();                  // :294

        for ( s32 liIndex = 0; liIndex < lpInputInterface->GetZoneRequestQueue()->GetLength(); liIndex++ )   // :308
        {
            const PVSIO::GetZoneRequest& lRequest = lpInputInterface->GetZoneRequestQueue()->GetEvent( liIndex );   // :312

            // The query runs on the ground plane: world X and Z (the vperm control 0x82CDA450).
            rw::math::vpu::Vector2 lZonePos;                                                         // :315
            lZonePos.Set( lRequest.GetLocation().X(), lRequest.GetLocation().Z() );

            const CgsSceneManager::Zone* lpZone =
                mZoneList->GetFirstZoneForPoint( lZonePos, lRequest.GetLookupIndex() );              // :317

            PVSIO::GetZoneResponse lResponse;                                                        // :320

            if ( lpZone )
            {
                s32 liNextEntry, liCurrentNeighbour;                                                 // :323
                const CgsSceneManager::Zone* lapZones[ PVSIO::GetZoneResponse::KI_MAX_ZONES ];       // :326

                lapZones[ 0 ] = lpZone;

                if ( !mbDebugRestrictZoneLists )
                {
                    lResponse.Construct( lRequest.GetUserId(),
                                         lpZone->GetNumSafeNeighbours() + lpZone->GetNumUnsafeNeighbours() + 1,
                                         static_cast<s32>( lpZone - mZoneList->GetZones() ) );
                    lResponse.SetZone( 0, lpZone->GetId(), true, true, true );

                    liNextEntry = 1;

                    for ( liCurrentNeighbour = 0; liCurrentNeighbour < lpZone->GetNumSafeNeighbours(); liCurrentNeighbour++ )
                    {
                        const CgsSceneManager::Neighbour* lpNeighbour =
                            lpZone->GetSafeNeighbour( static_cast<s16>( liCurrentNeighbour ) );      // :348

                        lapZones[ liNextEntry ] = lpNeighbour->GetZone();

                        lResponse.SetZone( liNextEntry, lpNeighbour->GetZone()->GetId(), true,
                                           lpNeighbour->IsFlagSet( CgsSceneManager::Neighbour::E_NEIGHBOURFLAG_RENDER ),
                                           lpNeighbour->IsFlagSet( CgsSceneManager::Neighbour::E_NEIGHBOURFLAG_IMMEDIATE ) );
                        liNextEntry++;
                    }

                    for ( liCurrentNeighbour = 0; liCurrentNeighbour < lpZone->GetNumUnsafeNeighbours(); liCurrentNeighbour++ )
                    {
                        const CgsSceneManager::Neighbour* lpNeighbour =
                            lpZone->GetUnsafeNeighbour( static_cast<s16>( liCurrentNeighbour ) );    // :366

                        lapZones[ liNextEntry ] = lpNeighbour->GetZone();

                        lResponse.SetZone( liNextEntry, lpNeighbour->GetZone()->GetId(), false,
                                           lpNeighbour->IsFlagSet( CgsSceneManager::Neighbour::E_NEIGHBOURFLAG_RENDER ),
                                           lpNeighbour->IsFlagSet( CgsSceneManager::Neighbour::E_NEIGHBOURFLAG_IMMEDIATE ) );
                        liNextEntry++;
                    }
                }
                else
                {
                    lResponse.Construct( lRequest.GetUserId(), 1, static_cast<s32>( lpZone - mZoneList->GetZones() ) );
                    lResponse.SetZone( 0, lpZone->GetId(), true, true, true );
                }

                bool    lbCheckVel;                                                                  // :393
                Vector3 lVelocity;                                                                   // :394
                lRequest.GetVelocity( lVelocity, &lbCheckVel );
                rw::math::vpu::Vector2 lVelocity2D( lVelocity.X(), lVelocity.Z() );                  // :396

                if ( lbCheckVel )
                {
                    rw::math::vpu::VecFloat   lSpeed = rw::math::vpu::Magnitude( lVelocity2D );      // :400
                    rw::math::vpu::MaskScalar lValid = rw::math::vpu::CompGreaterThan( lSpeed, rw::math::vpu::GetVecFloat_Zero() );   // :401
                    rw::math::vpu::Vector2    lDir   = rw::math::vpu::Select( lValid,                // :402
                                                                              lVelocity2D * rw::math::vpu::Reciprocal( lSpeed ),
                                                                              rw::math::vpu::GetVector2_Zero() );

                    lResponse.SetZoneBias( 0, mfCentreZoneBaseScore );

                    for ( s32 liIndex = 1; liIndex < lResponse.GetZoneCount(); liIndex++ )           // :408
                    {
                        f32 lfTotalScore;                                                            // :411

                        if ( lResponse.IsZoneImmediateNeighbour( liIndex ) )
                        {
                            lfTotalScore = mfImmediateZoneBaseScore;
                        }
                        else
                        {
                            lfTotalScore = mfSecondaryZoneBaseScore;
                        }

                        rw::math::vpu::Vector2  lCentre;                                                                  // :426
                        lCentre = lapZones[ liIndex ]->CalculateCentre();
                        rw::math::vpu::Vector2  lCentreDir = rw::math::vpu::Normalize( lCentre - lZonePos );              // :427
                        rw::math::vpu::VecFloat lfScore    = rw::math::vpu::Max( rw::math::vpu::GetVecFloat_Zero(),       // :428
                                                                                 rw::math::vpu::Dot( lCentreDir, lDir ) );

                        lResponse.SetZoneBias( liIndex, lfTotalScore + static_cast<f32>( lfScore ) * mfDirectionalScoreMultiplier );   // PS3 line :431
                    }
                }
            }
            else
            {
                lResponse.Construct( lRequest.GetUserId(), 0, -1 );
            }

            lpOutputInterface->GetZoneResponseQueue()->AddEvent( lResponse );
        }

        lpOutputInterface->SetTotalZones( mZoneList->GetTotalZones() );
        lpInput->Clear();

        UnlockInputForRead();
        UnlockOutputForWrite();
    }

    // ARTIST 0x822BAF78: both tripwires run on the same null path.
    PVSIO::InputInterface* PVSModule::GetInputInterface()
    {
        PVSIO::InputBuffer* lpInputBuffer = static_cast<PVSIO::InputBuffer*>(GetInputStructure());
        if (!lpInputBuffer)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpBuffer != NULL",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 73));
            CgsDev::Assert::EndAssert();
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpInputBuffer",
                CGS_ASSERT_LOCATION(CGS_ARTIST_BRNPVSMODULE_FILE, 122));
            CgsDev::Assert::EndAssert();
        }
        return lpInputBuffer->GetInputInterface();
    }

    // ARTIST 0x822BAFF0: OutputInterface begins at the buffer base.
    PVSIO::OutputInterface* PVSModule::GetOutputInterface()
    {
        PVSIO::OutputBuffer* lpOutputBuffer = static_cast<PVSIO::OutputBuffer*>(GetOutputStructure());
        if (!lpOutputBuffer)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpBuffer != NULL",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 82));
            CgsDev::Assert::EndAssert();
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpOutputBuffer",
                CGS_ASSERT_LOCATION(CGS_ARTIST_BRNPVSMODULE_FILE, 130));
            CgsDev::Assert::EndAssert();
        }
        return lpOutputBuffer->GetOutputInterface();
    }

    // ARTIST 0x822BB068: after the same null diagnostics, return base + 0x1718.
    BrnResource::GameDataIO::RequestInterface<512>* PVSModule::GetGameDataRequestInt()
    {
        PVSIO::OutputBuffer* lpOutputBuffer = static_cast<PVSIO::OutputBuffer*>(GetOutputStructure());
        if (!lpOutputBuffer)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpBuffer != NULL",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 82));
            CgsDev::Assert::EndAssert();
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpOutputBuffer",
                CGS_ASSERT_LOCATION(CGS_ARTIST_BRNPVSMODULE_FILE, 138));
            CgsDev::Assert::EndAssert();
        }
        return &lpOutputBuffer->mGameDataRequestInterface;
    }

}

// ============================================================================
// Explicit instantiation of the module's SafeLockOutputForWrite() @ 0x822AA000.
//   The X360 build emitted this template method out-of-line (IDA symbol truncated
//   to "In"). asm: r31 = LockOutputForWrite(); if null, fire the single
//   "lpBuffer != NULL" tripwire (CgsModuleSingleBufferedTemplate.h:64 baked path);
//   return r31 reinterpret_cast<PVSIO::OutputBuffer*>. Called by
//   BrnWorld::PVSModule::Prepare. The generic body is inline in
//   CgsModuleSingleBufferedTemplate.h (SafeLockOutputForWrite == LockOutputForWrite +
//   one CGS_ASSERT(lpBuffer,"lpBuffer != NULL") + return); this TU forces the
//   per-instantiation emission for <PVSIO::InputBuffer, PVSIO::OutputBuffer>.
// ============================================================================
template BrnWorld::PVSIO::OutputBuffer*
CgsModule::ModuleSingleBufferedTemplate<BrnWorld::PVSIO::InputBuffer,
                                        BrnWorld::PVSIO::OutputBuffer>::SafeLockOutputForWrite();

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNPVSMODULE_FILE
#undef CGS_ARTIST_BRNPVSMODULE_FILE_ABSOLUTE
