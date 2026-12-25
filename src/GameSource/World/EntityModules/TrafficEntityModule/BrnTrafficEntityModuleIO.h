#pragma once

// BrnTraffic::BrnTrafficIO IO buffers (TrafficEntityModule shared IO), from the DecFIGS DWARF
// (GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h) with member
// offsets pinned by the X360 retail XEX.
//
// The InputBuffer_* buffers are what the world/physics/race-car bridges fill for the traffic
// module to drain; the OutputBuffer_* buffers are what the traffic module produces. Members
// homed in other TUs are embedded by value using their real committed types where those exist,
// or as FLAGged opaque stand-ins sized to the X360 spans so the pinned offsets stay exact.

#include <cstring>
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "GameShared/GameClasses/Containers/CgsArray.h"
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"   // RequestInterface<4096>
#include "GameSource/Replays/BrnReplayRequestInterface.h"
#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                                   // CgsModule::IOBuffer
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficAIInterfaces.h"    // TrafficAIInterface
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficSoundInterfaces.h" // TrafficSoundOutputInterface (OutputBuffer_PostPhysics @+3632)

// ---- InputBuffer_PreScene member/parameter type homes ----
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"                 // CgsSystem::TimerStatusInterface
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntity{Active,Global}RaceCarOutputInterface, RCEntityPlayerResetInterface
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarToTrafficInterface.h"          // RaceCarToTrafficInterface (InputBuffer_PostScene member)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficNetworkInterfaces.h"           // TrafficNetworkInputInterface

// ---- InputBuffer_PrePhysics member type homes ----
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                                 // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"            // SceneManagerIO::PotentialContact (80B)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventOutOverlapPair.h"   // SceneManagerIO::OutOverlapPair (24B)

// ---- InputBuffer_PostScene / InputBuffer_PostPhysics member type homes ----
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleTrafficIOInterfaces.h"     // BrnWorld::CrashIO::TrafficOutputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"        // VehicleOutputInterface, VehicleManagerOutputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"         // OutputBuffer_PrePhysics::VehicleInputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEffectsInputInterface.h"  // OutputBuffer_PrePhysics::VehicleEffectsInputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h"   // OutputBuffer_PrePhysics::VehicleDriverInputInterface
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h" // DeformationOutputInterfaceForEntityModules
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"                       // ContactSpyInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                          // CgsModule::VariableEventQueue<N,16>
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                                       // CgsGui::GuiEventQueueBase<N,16> (GuiEventInputQueue)
#include "GameSource/World/EntityModules/PropEntityModule/SharedIO/BrnPropToTrafficInterface.h" // BrnWorld::PropEntityIO::PropToTrafficInterface (InputBuffer_PrePhysics member)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h"            // CgsSceneManager::SceneManagerIO::InSceneUpdateInterface (the two OutputBuffer scene seats)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_CoarseQuery.h"            // CgsSceneManager::SceneManagerIO::SceneCoarseQueryQueue (OutputBuffer_PostScene seat)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficDirectorInterfaces.h" // TrafficDirectorOutputInterface (OutputBuffer_PostPhysics @+6208)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficTypeInterface.h"      // TrafficTypeResponse (OutputBuffer_PostPhysics @+830144)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficToRaceCarInterface.h"  // TrafficToRaceCarInterface_PreScene (OutputBuffer_PreScene @+818784)
#include "GameSource/World/EntityModules/TriggerEntityModule/SharedIO/BrnTriggerEntityModuleInputInterface.h" // BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface (OutputBuffer_PreScene @+819328)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficGuiInterface.h"    // ScoringVehicleArray (OutputBuffer_PreScene @+951456)

// ---- OutputBuffer_PreDispatch member type home ----
// BrnTraffic::VehicleRenderInfo is stored by value inside an Array<...,64>, so the complete type
// must come in. Its committed home is BrnTrafficEntityModule.h; the DWARF's own home is
// BrnTrafficVehicle.h:159, so narrow this include if the record ever moves there. Not a cycle:
// nothing in BrnTrafficEntityModule.h's transitive closure includes this IO header.
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"  // BrnTraffic::VehicleRenderInfo

// ---- InputBuffer_Dispatch member type homes (pointer slots) ----
// BrnBlobbyShadowBuffer and BrnSubmissionInterface are nested classes, so they cannot be
// forward-declared; the real headers come in.
#include "GameSource/Graphics/BrnBlobbyShadowManager.h"   // BrnBlobbyShadowManager::BrnBlobbyShadowBuffer
#include "GameSource/Graphics/BrnCoronaManager.h"         // BrnCoronaManager::BrnSubmissionInterface
#include "GameSource/GameState/BrnGameEvents.h"           // BrnGameState::GameStateModuleIO::GameEventQueue
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#include <cstddef>   // offsetof

// This header's __FILE__ as ARTIST's copies hold it: the traffic unity's accessors carry the absolute spelling (0x827109E0..0x82712390),
// the ones the world-module bridge unity emits the relative one.
#define CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficEntityModuleIO.h"
#define CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
// Pointer-only uses in InputBuffer_Dispatch (forward-declaration exception (b)): including
// CgsDispatcher.h / BrnShadowMap.h here would pull the renderer and shadow-cascade tail into
// every includer, and BrnWorldModule.h reaches this header.
namespace CgsGraphics { class DispatchFrame; }
namespace BrnWorld { struct ShadowMap; }

namespace BrnTraffic
{
namespace BrnTrafficIO
{
    // ============================================================================
    // InputBuffer_Dispatch
    // ============================================================================
    // The traffic module's generate-dispatch-lists input buffer.
    // WorldModule::BridgeWorldModuleToEntityModules_Render fills it through the four setters;
    // TrafficEntityModule::GenerateDispatchLists drains it through the four getters.
    //
    // Console layout, provenance only (every access below goes by name):
    //   base    CgsModule::IOBuffer   1-byte status FlagSet8, then pad
    //   +0x8014 dispatch frame
    //   +0x8018 blobby-shadow buffer
    //   +0x801C corona-submission interface
    //   +0x8020 shadow map
    // All four are POINTERS, not u32 handles: the X360 accessors are a bare lwzx/stwx because a
    // console pointer is 32 bits, and the only producer
    // (WorldModule::BridgeWorldModuleToEntityModules_Render @0x827ABE28) stores real pointers
    // into every one. Modelling them as u32 truncates a host pointer.
    //
    // The original scene-result queue precedes four host-width pointers.
    // ARTIST 8275CF40 constructs that queue; 827BB138 returns it for writing.
    // Its pointer-free storage keeps the original capacity on the native host.
    class InputBuffer_Dispatch : public CgsModule::IOBuffer
    {
    public:
        typedef CgsModule::VariableEventQueue<32768, 16> SceneResultQueue;
        // X360 0x827120D8: read-lock; return the dispatch frame (console word @this+0x8014).
        CgsGraphics::DispatchFrame* GetDispatchFrame() const;

        // WorldModule::GenerateDispatchLists @0x827D1CE8 seeds the frustum result through this
        // pipe (X360 accessor sub_827BB138; VariableEventQueue<32768,16>, as the siblings are).
        SceneResultQueue* GetSceneResultQueue();
        // X360 0x827A0EC0: write-lock; set the dispatch frame (console word @this+0x8014).
        void SetDispatchFrame(CgsGraphics::DispatchFrame* lpDispatchFrame);
        // X360 0x82712188 (Hex-Rays "G"): read-lock; return the blobby-shadow buffer (this+0x8018).
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* GetBlobbyShadowBuffer() const;
        // X360 0x827A0F70: write-lock; set the blobby-shadow buffer (this+0x8018).
        void SetBlobbyShadowBuffer(BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBlobbyShadowBuffer);
        // X360 0x82712238 (Hex-Rays "GetCor"): read-lock; return the corona-submission interface (this+0x801C).
        BrnCoronaManager::BrnSubmissionInterface* GetCoronaSubmissionInterface() const;
        // X360 0x827A1020: write-lock; set the corona-submission interface (this+0x801C).
        void SetCoronaSubmissionInterface(BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface);
        // X360 0x827122E8: read-lock; return the shadow map (console word @this+0x8020).
        BrnWorld::ShadowMap* GetShadowMap() const;
        // X360 0x827A10D0: write-lock; set the shadow map (console word @this+0x8020).
        void SetShadowMap(BrnWorld::ShadowMap* lpShadowMap);

        // Without this, CreateIOBuffer<InputBuffer_Dispatch> runs only the inherited
        // CgsModule::IOBuffer::Construct and the four pointer slots below arrive holding the
        // previous IO-stack tenant's bytes. Body in
        // BrnTrafficEntityModuleIO_InputBuffer_Dispatch.cpp.
        void Construct();   // X360 0x8275CF40

        static void _AssertLayout();

    private:
        SceneResultQueue                              mSceneResultQueue;                // DWARF :490, ARTIST +4
        CgsGraphics::DispatchFrame*                    mpDispatchFrame;                   // console +0x8014
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* mpBlobbyShadowBuffer;              // console +0x8018
        BrnCoronaManager::BrnSubmissionInterface*      mpCoronaSubmissionInterface;       // console +0x801C
        BrnWorld::ShadowMap*                           mpShadowMap;                       // console +0x8020
    };

    // ============================================================================
    // InputBuffer_PreScene  (DWARF BrnTrafficEntityModuleIO.h:143)
    // ============================================================================
    // The traffic module's pre-scene input buffer. WorldModule::BridgeInputToEntityModules fills
    // the timer and network members; WorldModule::BridgeRaceCarModuleToTrafficModule_PreScene
    // fills the two race-car interfaces.
    class InputBuffer_PreScene : public CgsModule::IOBuffer
    {
    public:
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface ActiveRaceCarOutputInterface;   // DWARF :85
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface GlobalRaceCarOutputInterface;   // DWARF :86

        // X360 0x82710B30 -- read-lock; returns &mTimerStatusInterface (this + 4).
        // X360 0x82761538 -- run by CreateIOBuffer<InputBuffer_PreScene> @0x827B8800. Binds the
        // network hull queue to its inline storage and clears the other three interfaces.
        void Construct();                                                                                              // DWARF :147

        const CgsSystem::TimerStatusInterface* GetTimerStatusInterface() const;                                       // DWARF :150
        // X360 0x8279FAD8 -- write-lock; field-copies the source timer status into +4 (operator=).
        void SetTimerStatusInterface(const CgsSystem::TimerStatusInterface* lpTimerStatusInterface);                  // DWARF :151
        // X360 0x82710BD8, IDA-unnamed. Identified by its own baked assert
        // (FireAssert "Not locked for reading", BrnTrafficEntityModuleIO.h line 157) followed by
        // `addi r3, r28, 0x40`, i.e. this+0x40 == mActiveRaceCarOutputInterface, the same member
        // the 0x8279FBE8 setter writes. Callers: PreSceneUpdate @0x8274A968,
        // GenerateNearbyParkedTrafficOutput @0x8271FA18,
        // GeneratePotentialLeapedAndStompedCarsOutput @0x8271F298, UpdateCollidableVehicles
        // @0x827302C8.
        const ActiveRaceCarOutputInterface* GetActiveRaceCarOutputInterface() const;                                  // DWARF :153
        // X360 0x8279FBE8 -- write-lock; flat 10480B member copy into +64.
        void SetActiveRaceCarOutputInterface(const ActiveRaceCarOutputInterface* lpInterface);                        // DWARF :154
        // X360 0x8279FCA0 -- write-lock; flat 2416B member copy into +10544.
        void SetGlobalRaceCarOutputInterface(const GlobalRaceCarOutputInterface* lpInterface);                        // DWARF :157
        // X360 0x827ACD28 -- write-lock; clear+append the hull queue, copy mbDiverged into +12960.
        void SetTrafficNetworkInputInterface(const TrafficNetworkInputInterface* lpTrafficNetworkInputInterface);     // DWARF :160
        // X360 0x82710C80 (IDA `BrnTraffic::BrnTrafficIO::InputBuf`) -- read-lock (baked 163); returns
        // &mTrafficNetworkInputInterface (+0x32A0). Caller: TrafficEntityModule::HandleIncomingNetworkData.
        const TrafficNetworkInputInterface* GetTrafficNetworkInputInterface() const;                                  // DWARF :159

        // DWARF BrnTrafficEntityModuleIO.h:162 / :163 (adjacent lines: one-line header inlines).
        // WorldModule::EntityModulePreSceneUpdate @0x827BD1F0 stores the time of day into +13072
        // (source: EnvironmentManager::mfCurrTimeOfDay) as a plain float store: ARTIST's inlined
        // setter (0x827BD3A4) has no lock assert, so the caller's LockBuffersForIO is the guard.
        f32  GetTimeOfDay_Seconds() const { return mfTimeOfDay_Seconds; }
        void SetTimeOfDay_Seconds(f32 lfTimeOfDay_Seconds) { mfTimeOfDay_Seconds = lfTimeOfDay_Seconds; }

        static void _AssertLayout();

    private:
        CgsSystem::TimerStatusInterface mTimerStatusInterface;          // DWARF :167  @ +4     (48B)
        ActiveRaceCarOutputInterface    mActiveRaceCarOutputInterface;  // DWARF :168  @ +64    (10480B)
        GlobalRaceCarOutputInterface    mGlobalRaceCarOutputInterface;  // DWARF :169  @ +10544 (2416B)
        TrafficNetworkInputInterface    mTrafficNetworkInputInterface;  // DWARF :170  @ +12960
        f32                             mfTimeOfDay_Seconds;            // DWARF :171
    };

    // ============================================================================
    // InputBuffer_PostScene  (DWARF BrnTrafficEntityModuleIO.h:221)
    // ============================================================================
    // The traffic module's post-scene input buffer. WorldModule::BridgeCrashModuleToTrafficModule_
    // PostScene fills the crash-traffic output interface; BridgeRaceCarModuleToTrafficModule_PreScene
    // fills the active-race-car interface.
    //
    // X360-pinned offsets:
    //   mCrashTrafficOutputInterface  (TrafficOutputInterface)               @ 8     (8-aligned after status)
    //   mActiveRaceCarOutputInterface (RCEntityActiveRaceCarOutputInterface) @ 1648  (0x670; 16-aligned)
    //   mRaceCarToTrafficInterface    (RaceCarToTrafficInterface)            follows
    //
    // mRaceCarToTrafficInterface is the REAL race-car -> traffic interface
    // (BrnRaceCarToTrafficInterface.h), not a placeholder: PostSceneUpdate republishes its two
    // flags and its showtime density scale into the module every frame, so a 1-byte stand-in
    // here read three fields out of whatever followed the member.
    class InputBuffer_PostScene : public CgsModule::IOBuffer
    {
    public:
        typedef BrnWorld::CrashIO::TrafficOutputInterface                             CrashTrafficOutputInterface; // DWARF :250
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface ActiveRaceCarOutputInterface; // :240
        typedef BrnWorld::RaceCarEntityModuleIO::RaceCarToTrafficInterface            RaceCarToTrafficInterface;    // :241

        // :225 -- the buffer bring-up CreateIOBuffer<T> runs. Without it all four embedded
        // queues (two in the crash-traffic interface, two in the race-car-to-traffic one) keep
        // whatever the IO stack's previous tenant left, and the first setter Clear+Appends onto
        // a NULL mpEvents.
        void Construct();
        const CrashTrafficOutputInterface* GetCrashTrafficOutputInterface() const;     // :228 (0x82710F20)
        void SetCrashTrafficOutputInterface(const CrashTrafficOutputInterface*);        // :229 (0x827ACDE8)
        const ActiveRaceCarOutputInterface* GetActiveRaceCarOutputInterface() const;   // :231
        void SetActiveRaceCarOutputInterface(const ActiveRaceCarOutputInterface*);      // :232 (0x8279FEA8)
        const RaceCarToTrafficInterface* GetRaceCarToTrafficInterface() const;         // :234 (0x82711070) read-lock; return &mRaceCarToTrafficInterface (this+12128)
        // :235 -- write-lock; per-queue Clear+Append of the source's two rival queues, then the
        // two scalars. Producer: WorldModule::BridgeRaceCarModuleToTrafficModule_PostScene.
        void SetRaceCarToTrafficInterface(const RaceCarToTrafficInterface*);

    private:
        CrashTrafficOutputInterface   mCrashTrafficOutputInterface;    // :239 @8
        ActiveRaceCarOutputInterface  mActiveRaceCarOutputInterface;   // :240 @1648 (0x670)
        RaceCarToTrafficInterface     mRaceCarToTrafficInterface;      // :241
    };

    // ============================================================================
    // InputBuffer_PrePhysics  (DWARF BrnTrafficEntityModuleIO.h:330)
    // ============================================================================
    // The traffic module's pre-physics input buffer. Member sequence and names from the DWARF
    // (:330-364); byte offsets pinned by the three X360 setter bodies (0x827A9DE0 / 0x827A9E98 /
    // 0x827A0158):
    //   +0        IOBuffer status flag (1-byte FlagSet base)
    //   +16       mPotentialContactQueue  EventQueue<PotentialContact,2048>  (addi this,0x10)
    //   +163872   mOverlapPairsQueue      EventQueue<OutOverlapPair,128>     (this+0x28020)
    //   +166960   mSceneResultQueue       OutSceneQueryResultsQueue<32768> (not set here; opaque pad)
    //   +199744   mPlayerResetInterface   RCEntityPlayerResetInterface (32B) (this+0x30C40)
    //   +199776   mPropToTrafficInterface PropToTrafficInterface (not set here; opaque placeholder)
    class InputBuffer_PrePhysics : public CgsModule::IOBuffer
    {
    public:
        typedef CgsModule::EventQueue<CgsSceneManager::SceneManagerIO::PotentialContact, 2048> PotentialContactQueue; // :91
        typedef CgsModule::EventQueue<CgsSceneManager::SceneManagerIO::OutOverlapPair, 128>    OverlapPairsQueue;     // :92
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityPlayerResetInterface                  RCEntityPlayerResetInterface; // :104

        // The seat is X360-attested, not inferred: InputBuffer_PrePhysics::Construct @0x827615F8
        // builds this member's two queues at +0x30C60 / +0x30CEC (199776 / 199916), and the
        // 140-byte gap is exactly sizeof(EventQueue<TrafficLightKnockDownEvent,32>) == 12 + 32*4.
        // It must stay the real type: BridgePropModuleToTrafficModule_PrePhysics @0x827AEA70
        // Clear()s and Append()s both queues, so a 1-byte placeholder here is a ~140-byte write
        // past the member with the ring's miLength read out of foreign memory.
        typedef BrnWorld::PropEntityIO::PropToTrafficInterface PropToTrafficInterface;   // :299

        // @0x827615F8 (DWARF :274) -- the buffer bring-up CreateIOBuffer<T> runs. Without it the
        // base IOBuffer::Construct runs instead and
        // BridgeSceneContactsToTrafficModule_PrePhysics dies on 'mpEvents != NULL' inside
        // SetOverlapPairsQueue.
        void  Construct();
        const PotentialContactQueue* GetPotentialContactQueue() const;                           // :277
        void  SetPotentialContactQueue(const PotentialContactQueue* lpPotentialContactQueue);    // :278 W (0x827A9DE0)

        const OverlapPairsQueue* GetOverlapPairsQueue() const;                                   // :280
        void  SetOverlapPairsQueue(const OverlapPairsQueue* lpOverlapPairsQueue);                // :281 W (0x827A9E98)

        const RCEntityPlayerResetInterface* GetPlayerResetInterface() const;                     // :283
        void  SetPlayerResetInterface(const RCEntityPlayerResetInterface* lpPlayerResetInterface); // :284 W (0x827A0158)

        typedef CgsModule::VariableEventQueue<32768, 16> SceneResultQueue;                       // :296

        // :291 -- write-lock; &mSceneResultQueue (console +166960). The scene query-results
        // fan-out (WorldModule::BridgeSceneQueryResultsToTrafficModule_PrePhysics) Appends the
        // scene output's results ring onto it every frame.
        SceneResultQueue*       GetSceneResultQueue();
        const SceneResultQueue* GetSceneResultQueue() const;

        const PropToTrafficInterface* GetPropToTrafficInterface() const;                         // :289 (0x827113B8) read-lock; &member (this+199776)
        PropToTrafficInterface*       GetPropToTrafficInterface();                               // :290 (0x827A02D0) write-lock; &member (this+199776)

        static void _AssertLayout();

    private:
        PotentialContactQueue        mPotentialContactQueue;                                     // :294 (offset 16)
        OverlapPairsQueue            mOverlapPairsQueue;                                          // :295 (offset 163872)
        // The named type is what lets the console's third Construct leg
        // (VariableEventQueue<32768,16>::Construct(this+0x28C30)) have an expression; as an
        // opaque span its mbIsConstructed/miFirstEventOffset kept whatever the previous IO-stack
        // tenant left. Size-neutral: VariableEventQueue<BUFSIZE,ALIGN> is pointer-free
        // (bool + char[BUFSIZE] + three s32), so its host sizeof is 32,784, the span it replaces.
        SceneResultQueue             mSceneResultQueue;                                           // :296 (offset 166960)
        RCEntityPlayerResetInterface mPlayerResetInterface;                                       // :298 (offset 199744, 32B)
        PropToTrafficInterface       mPropToTrafficInterface;                                     // :299 (offset 199776, real type)
    };

    // ============================================================================
    // InputBuffer_PostPhysics  (DWARF BrnTrafficEntityModuleIO.h:459)
    // ============================================================================
    // The traffic module's post-physics input buffer. The physics and race-car bridges publish
    // per-frame snapshots through WorldModule::BridgePhysicsModuleToTrafficModule_PostPhysics
    // (and BridgeRaceCarModuleToTrafficModule_PreScene for the active-race-car member), calling
    // the five write-lock setters below. Each tests the write-lock bit, fires the non-gating
    // "Not locked for writing" assert, then copies the source into the matching member.
    //
    // The DWARF (:459-499) names every member; the X360 accessor/store offsets pin them:
    //   +0x10    (16)     mVehicleOutputInterface                     (:370)
    //   +0xEC30  (60464)  mVehicleManagerOutputInterface              (:372)
    //   +0x128C0 (75968)  mActiveRaceCarOutputInterface               (:374; X360 XMemCpy 0x28F0 == 10480)
    //   +0x151B0 (86448)  mDeformationOutputInterfaceForEntityModules (:375)
    //   +0x19EF0 (106224) mContactSpyInterface                        (:376; single-word copy)
    //
    // Offsets are not static_asserted: the SIMD and queue aggregates widen on the 64-bit host, so
    // host sizes cannot reproduce the 32-bit X360 offsets. mSceneResultQueue is an opaque
    // by-value stand-in sized to its X360 span; adopt the named queue type when its home lands.
    class InputBuffer_PostPhysics : public CgsModule::IOBuffer
    {
    public:
        typedef BrnPhysics::Vehicle::VehicleOutputInterface        VehicleOutputInterface;        // :82
        typedef BrnPhysics::Vehicle::VehicleManagerOutputInterface VehicleManagerOutputInterface; // :83
        typedef BrnPhysics::Deformation::DeformationOutputInterfaceForEntityModules DeformationOutputInterfaceForEntityModules; // :106
        typedef BrnPhysics::ContactSpy::ContactSpyInterface        ContactSpyInterface;           // :108
        // :374 spells the member type as InputBuffer_PreScene::ActiveRaceCarOutputInterface, itself a
        // typedef for RCEntityActiveRaceCarOutputInterface (DWARF :144). Use the real type directly.
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface ActiveRaceCarOutputInterface;

        // Size-neutral: 13328 is both the X360 span and the host sizeof
        // (VariableEventQueue<13312,16> is pointer-free). WorldModule::BridgeActionsToTrafficModule
        // @0x827ABFF0 AddEvents into this slot for 22 game-action ids; as an opaque blob the queue
        // could never be Constructed and the first delivered action fired "Not Constructed"
        // (CgsVariableEventQueue.h:454 / :728). Naming the type lets Construct() below build it.
        typedef CgsModule::VariableEventQueue<13312, 16> GameActionQueueStorage; // :373 span +0xEC30+sizeof(VMOI) .. +0x128C0

        // Size-neutral in the same way: VariableEventQueue<32768,16> is pointer-free, so its
        // host sizeof is 32,784 -- the span the opaque stand-in occupied. Naming it lets
        // Construct() below build it and lets the scene-query bridge Append onto it.
        typedef CgsModule::VariableEventQueue<32768, 16> SceneResultQueue;       // :371

        // The X360 CreateIOBuffer<T> runs T::Construct after the stack alloc; the PC template only
        // placement-news, so WorldModule::Update / UpdateForBootUpVideo call this explicitly.
        void Construct();

        // X360 0x827A9F50 (:347): write-lock; mVehicleOutputInterface = *src.
        void SetVehicleOutputInterface(const VehicleOutputInterface* lpVehicleOutputInterface);
        // X360 0x827AA000 (:353): write-lock; mVehicleManagerOutputInterface = *src.
        void SetVehicleManagerOutputInterface(const VehicleManagerOutputInterface* lpVehicleManagerOutputInterface);
        // X360 0x82711850, IDA-unnamed. Read-lock test, FireAssert "Not locked for reading"
        // (BrnTrafficEntityModuleIO.h line 362), then `addis r3,r28,1 ; addi r3,r3,0x28C0` ==
        // this+0x128C0 == 75968 == mActiveRaceCarOutputInterface, the member the 0x827A06C0
        // setter writes. Distinct from InputBuffer_PreScene's :153 getter: different buffer,
        // member offset and assert line. Consumers are UpdateRaceCarHulls and PostPhysicsUpdate's
        // local-player position/direction refresh.
        const ActiveRaceCarOutputInterface* GetActiveRaceCarOutputInterface() const;   // :358 (0x82711850)
        // X360 0x827A06C0 (:359): write-lock; mActiveRaceCarOutputInterface = *src (X360 XMemCpy 0x28F0 == 10480).
        void SetActiveRaceCarOutputInterface(const ActiveRaceCarOutputInterface* lpActiveRaceCarOutputInterface);
        // X360 0x827AA0B8 (:362): write-lock; mDeformationOutputInterfaceForEntityModules = *src.
        void SetDeformationOutputInterfaceForEntityModules(const DeformationOutputInterfaceForEntityModules* lpDeformationOutputInterface);
        // X360 0x827118F8 (:365, IDA-unnamed `BrnTraffic::BrnTraffi`): read-lock test, "Not locked
        // for reading" @ BrnTrafficEntityModuleIO.h:365, then `addi r3, this, 0x151B0` == 86448 ==
        // &mDeformationOutputInterfaceForEntityModules. Sole consumer: PostPhysicsUpdate
        // @0x8274E898, feeding ProcessDeformationData. Body in
        // BrnTrafficEntityModuleIO_InputBuffer_Getters.cpp.
        const DeformationOutputInterfaceForEntityModules* GetDeformationOutputInterfaceForEntityModules() const;
        // X360 0x827A0778 (:366): write-lock; mContactSpyInterface = *src (single-word copy).
        void SetContactSpyInterface(const ContactSpyInterface* lpContactSpyInterface);
        // X360 0x827119A0 (IDA-unnamed `sub_827119A0`, DWARF :365 `GetContactSpyInterface`):
        // read-lock test (`lbz r11,0(this) ; rlwinm r11,r11,28,31,31`), the streamed "Not locked
        // for reading" assert at this header's line 369 (0x171), then `addis r3,r28,2 ;
        // addi r3,r3,-0x6110` == this+0x19EF0 == 106224 == &mContactSpyInterface. Sole caller:
        // TrafficEntityModule::HandleContactPoints @0x827342DC. Body in
        // BrnTrafficEntityModuleIO_InputBuffer_Getters.cpp.
        const ContactSpyInterface* GetContactSpyInterface() const;

        // Read/write getters (bodies in BrnTrafficEntityModuleIO_InputBuffer_Getters.cpp).
        const VehicleOutputInterface*        GetVehicleOutputInterface() const;        // :346 (0x827115B0) &member (this+16)
        const VehicleManagerOutputInterface* GetVehicleManagerOutputInterface() const; // :352 (0x82711700) &member (this+60464)
        const GameActionQueueStorage*        GetGameActionQueue() const;               // :355 (0x827117A8) read-lock; &member (this+62640)
        GameActionQueueStorage*              GetGameActionQueue();                      // :356 (0x827A0618) write-lock; &member (this+62640)

        // Write-lock; &mSceneResultQueue. The second leg of the scene query-results fan-out
        // (WorldModule::BridgeSceneQueryResultsToTrafficModule_PrePhysics) Appends the same
        // results ring onto this buffer's copy.
        SceneResultQueue*       GetSceneResultQueue();
        const SceneResultQueue* GetSceneResultQueue() const;

    private:
        VehicleOutputInterface                     mVehicleOutputInterface;                       // :370  X360 +0x10
        SceneResultQueue                           mSceneResultQueue;                             // :371
        VehicleManagerOutputInterface              mVehicleManagerOutputInterface;                // :372  X360 +0xEC30
        GameActionQueueStorage                     mGameActionQueue;                              // :373
        ActiveRaceCarOutputInterface               mActiveRaceCarOutputInterface;                 // :374  X360 +0x128C0 (10480 B)
        DeformationOutputInterfaceForEntityModules mDeformationOutputInterfaceForEntityModules;   // :375  X360 +0x151B0
        ContactSpyInterface                        mContactSpyInterface;                          // :376  X360 +0x19EF0
    };

    // ============================================================================
    // OutputBuffer_PostScene  (DWARF :291; X360 Construct @ 0x82761830)
    // ============================================================================
    // X360 member offsets (from Construct @ 0x82761830 store displacements):
    //   +0      IOBuffer status flag (*a1 = 1)
    //   +4      mSceneCoarseQueryQueue  (VariableEventQueue<16384,16>::Construct(a1+4))
    //   +16416  mTrafficAIInterface     (GetTrafficAIInterface returns a1+16416; its Construct is
    //           inlined: count, rival queue at +61488, the two array counts)
    //   +63424  mTrafficToRaceCarInterface_PostScene (read accessor; Construct does not touch it)
    //
    // mSceneCoarseQueryQueue is the SceneManager coarse-query input queue
    // (InputBuffer_Query::InSmCoarseQueryQueue == InCoarseQueryQueue<16384>, a
    // VariableEventQueue<16384,16> subclass that adds NO data members). The X360 places it at
    // offset 4, right after the 1-byte IOBuffer status, and the real queue type is itself
    // 4-aligned (it carries no SIMD member and no alignas), so naming it keeps that seat.
    // mTrafficAIInterface (alignas 16) then lands at 16416 (16400 queue ends at 16404, padded
    // up to the next 16-boundary), matching the console.
    struct OutputBuffer_PostScene : public CgsModule::IOBuffer
    {
        // The real coarse-query queue (sizeof(VariableEventQueue<16384,16>)
        // == 1 + 16384 + 12 -> round to 4 == 16400), the same span the sized blob that stood
        // here occupied. WorldModule::BridgeTrafficModuleToSceneModule_PostScene Appends it
        // into the scene query input buffer's own coarse queue every frame.
        typedef CgsSceneManager::SceneManagerIO::SceneCoarseQueryQueue SceneCoarseQueryQueue;

        // DWARF :187 -- the trailing traffic->race-car post-scene interface. The DWARF spells
        // it as a 1-byte placeholder (muDUMMY); Construct leaves it alone. Modelled as the
        // DWARF 1-byte struct (this TU only takes its address, never its interior).
        struct TrafficToRaceCarInterface_PostScene { u8 muDUMMY; };

        void Construct();                                                                  // :249
        const SceneCoarseQueryQueue* GetSceneCoarseQueryQueue() const;                     // :252
        SceneCoarseQueryQueue*       GetSceneCoarseQueryQueue();                            // :253
        const TrafficAIInterface*    GetTrafficAIInterface() const;                        // :255
        TrafficAIInterface*          GetTrafficAIInterface();                              // :256 W (0x827111C0)
        const TrafficToRaceCarInterface_PostScene* GetTrafficToRaceCarInterface_PostScene() const; // :258 R (0x827A00B0)
        // :259 W -- DECLARATION ONLY, deliberately. No out-of-line body exists in the X360 image
        // (see the ladder + the scan note in BrnTrafficEntityModuleIO.cpp): the console never
        // called the write twin, so nothing was emitted for it, and no caller exists here either.
        TrafficToRaceCarInterface_PostScene*       GetTrafficToRaceCarInterface_PostScene();

    private:
        SceneCoarseQueryQueue               mSceneCoarseQueryQueue;                // :263 (offset 4)
        TrafficAIInterface                  mTrafficAIInterface;                   // :264 (offset 16416)
        TrafficToRaceCarInterface_PostScene mTrafficToRaceCarInterface_PostScene;  // :265
    };

    // ============================================================================
    // OutputBuffer_PostPhysics  (DWARF BrnTrafficEntityModuleIO.h :459+, post-physics output buffer)
    // ============================================================================
    // The post-physics output buffer the traffic module produces and WorldModule::
    // BridgeEntityModulesToOutput_PostPhysics drains.
    //
    // Every member below is named and placed by OutputBuffer_PostPhysics::Construct @0x82761908.
    // That address has no per-address JSON under .ida-exports/ (an export-run gap, not a missing
    // function); its name comes from CreateIOBuffer<OutputBuffer_PostPhysics> @0x827B79D0's
    // xrefs_from. Construct, store for store:
    //   stb 1,0(this)                                          IOBuffer status
    //   CrashIO::TrafficInputInterface::Construct     this+8        mCrashTrafficInputInterface
    //   TrafficNetworkOutputInterface::Construct      this+0xDA0    mNetworkInterface        (3488)
    //   sth 0,0xE30(this)                             this+0xE30    mTrafficSoundOutputInterface (3632)
    //   stw 0,0x2650(this)                            (inside mTrafficDirectorOutputInterface)
    //   VariableEventQueue<1536,16>::Construct        this+0x2660   mGameEventQueue          (9824)
    //   InSceneUpdateInterface::Construct             this+0x2C70   mSceneInputInterface     (11376)
    //   VariableEventQueue<4096,16>::Construct+Clear  this+0xCAB90  mResourceRequestInterface(830672)
    //   11x stw 0 stride 4                            this+0xCBCE0  mReplayRequestInterface (11 pointers)
    //   EventQueue<TrafficTypeResponse,32>::Construct this+0xCAAC0  mTrafficTypeResponseQueue(830144)
    //   VariableEventQueue<32768,16>::Construct       this+0xCBD0C  mGuiEventQueue           (834828)
    // CreateIOBuffer allocates 0xD3D20 == 867,616 bytes, closing the last span exactly
    // (867616 - 834828 == 32,788 == sizeof(VariableEventQueue<32768,16>) rounded to 4).
    //
    // X360 ACCESSOR MAP (read = bit 4 IsBufferLockedForReading; write = bit 3):
    //   +8      mCrashTrafficInputInterface      read 0x827A0830 (baked 391) / write 0x82711A48 (392)
    //   +3488   mNetworkInterface                read 0x827A08D8 (baked 394)
    //   +3632   mTrafficSoundOutputInterface     read 0x827A0980 (baked 397) / write 0x82711B98 (398)
    //   +6208   mTrafficDirectorOutputInterface  read 0x827A0A28 (baked 400)
    //   +9824   mGameEventQueue                  read 0x827A0AD0 (baked 403) / write 0x82711CE8 (404)
    //   +834784 mReplayRequestInterface          read 0x827A0B78 (baked 406) / write 0x82711D90 (407)
    //   +11376  mSceneInputInterface             read 0x827A0C20 (baked 409)
    //   +830144 mTrafficTypeResponseQueue        read 0x827A0CC8 (baked 412)
    //   +830672 mResourceRequestInterface        read 0x827A0D70 (baked 415)
    //   +834828 mGuiEventQueue                   read 0x827A0E18 (baked 418) / write 0x82712030 (419)
    //
    // mSceneInputInterface is at +11376, NOT at +834784. The DecFIGS line ladder suggests +834784
    // (its read accessors bake 391/394/.../418 in threes and DecFIGS declares
    // GetSceneInputInterface at :402), but the X360 header carries one accessor pair DecFIGS does
    // not, for the +834784 member, which displaces every later slot by one. Two witnesses settle
    // it: Construct calls InSceneUpdateInterface::Construct on this+11376, the only
    // InSceneUpdateInterface-typed member the DWARF gives this class; and 11376 + 818768 (the
    // console sizeof of that aggregate) == 830144, the next member exactly, while +834784 has
    // only 44 bytes before +834828. Getting this wrong makes InSceneUpdateInterface::Append read
    // 25 mpEvents/miLength pairs out of foreign memory.
    //
    // The member order follows ARTIST. The replay request type is attested by both accessors
    // and the registration and forwarding callers.
    class OutputBuffer_PostPhysics : public CgsModule::IOBuffer
    {
    public:
        // DWARF :416 / :94 -- the crash module's traffic input interface (real committed type).
        typedef BrnWorld::CrashIO::TrafficInputInterface CrashTrafficInputInterface;
        // DWARF :420 -- `typedef GameEventQueue GameEventQueue`, the game-state module's queue
        // (a VariableEventQueue<1536,16>; Construct puts it at +9824). Posted to with AddGameEvent.
        typedef BrnGameState::GameStateModuleIO::GameEventQueue GameEventQueue;
        // DWARF :421 spells the member `OutputBuffer_Prepare::SceneInputInterface`, which is the
        // scene manager's InSceneUpdateInterface -- Construct-attested at +11376.
        typedef CgsSceneManager::SceneManagerIO::InSceneUpdateInterface SceneInputInterface;
        // DWARF :422 / BrnTrafficTypeInterface.h:51.
        typedef CgsModule::EventQueue<TrafficTypeResponse, 32> TrafficTypeResponseQueue;
        // DWARF :423 -- the same 4096-slot request pipe OutputBuffer_Prepare owns.
        typedef BrnResource::GameDataIO::RequestInterface<4096> ResourceRequestInterface;
        // DWARF :424 -- Construct proves the shape (VariableEventQueue<32768,16> @ +834828),
        // the same instantiation every other GuiEventInputQueue in the tree is.
        typedef CgsGui::GuiEventQueueBase<32768, 16> GuiEventInputQueue;   // DWARF CgsModelModuleIO.h:22
        // ARTIST passes this member to RegisterSerialiser at 0x8274EEDC.
        typedef BrnReplays::ReplayIO::RequestInterface ReplayRequestInterface;

        // @0x82761908 -- run by CreateIOBuffer<OutputBuffer_PostPhysics> @0x827B79D0.
        void Construct();

        // +8   read/write mCrashTrafficInputInterface.
        const CrashTrafficInputInterface* GetCrashTrafficInputInterface() const;  // 0x827A0830 (baked 391)
        CrashTrafficInputInterface*       GetCrashTrafficInputInterface();        // 0x82711A48 (baked 392)
        // +3488 read mNetworkInterface.
        const TrafficNetworkOutputInterface* GetNetworkInterface() const;         // 0x827A08D8 (baked 394)
        // The write half, X360 sub_82711AF0 (baked 395): write-lock, this + 0xDA0. Its only caller is
        // TrafficEntityModule::GenerateNetworkUpdateEvents @0x827287A8 (four calls).
        TrafficNetworkOutputInterface*       GetNetworkInterface();               // 0x82711AF0 (baked 395)
        // +3632 read/write mTrafficSoundOutputInterface (real SharedIO type).
        const TrafficSoundOutputInterface* GetTrafficSoundOutputInterface() const; // 0x827A0980 (baked 397)
        TrafficSoundOutputInterface*       GetTrafficSoundOutputInterface();       // 0x82711B98 (baked 398)
        // +6208 read mTrafficDirectorOutputInterface.
        const TrafficDirectorOutputInterface* GetTrafficDirectorOutputInterface() const; // 0x827A0A28 (baked 400)
        // The write half of the +6208 pair, which the accessor map above was missing: same
        // member, write-lock test, baked 401 -- the slot between the sound write getter (398)
        // and the game-event read getter (403). Producer:
        // TrafficEntityModule::ProcessNearbyTrafficSceneQueryResults.
        TrafficDirectorOutputInterface*       GetTrafficDirectorOutputInterface();       // (baked 401)
        // +9824 read/write mGameEventQueue.
        const GameEventQueue* GetGameEventQueue() const;                          // 0x827A0AD0 (baked 403)
        GameEventQueue*       GetGameEventQueue();                                // 0x82711CE8 (baked 404)
        // +834784 read/write mReplayRequestInterface.
        const ReplayRequestInterface* GetReplayRequestInterface() const;        // 0x827A0B78 (baked 406)
        ReplayRequestInterface*       GetReplayRequestInterface();              // 0x82711D90 (baked 407)
        // +11376 read mSceneInputInterface -- the leg
        // WorldModule::BridgeEntityModulesToScene_PostPhysics @0x827AB608 calls.
        const SceneInputInterface* GetSceneInputInterface() const;                // 0x827A0C20 (baked 409)
        // The write half. X360 sub_82711E38 (baked 410); its only xref is
        // TrafficEntityModule::GenerateSceneUpdateEvents @0x8273B568.
        SceneInputInterface*       GetSceneInputInterface();                      // 0x82711E38 (baked 410)
        // +830144 read mTrafficTypeResponseQueue.
        const TrafficTypeResponseQueue* GetTrafficTypeResponseQueue() const;      // 0x827A0CC8 (baked 412)
        // The WRITE half of the +830144 pair, DWARF BrnTrafficEntityModuleIO.h:120
        // (`OutputBuffer_PostPhysics::TrafficTypeResponseQueue* GetTrafficTypeResponseQueue()`).
        // X360 sub_82711EE0 -- an IDA name-truncation ("BrnTraffic::BrnTr"), not a hole.
        // Which of the pair is which is settled by the LOCK BIT, not by the address range:
        //   0x82711EE0  rlwinm r11, r11, 0x1d, 0x1f, 0x1f   -> status>>3 == locked for WRITING
        //   0x827A0CC8  rlwinm r11, r11, 0x1c, 0x1f, 0x1f   -> status>>4 == locked for READING
        // and its epilogue is `addis r3, r28, 0xd / addi r3, r3, -0x5540` == this + 830144.
        // ⭐ THIS IS THE ONE TrafficEntityModule::PostPhysicsUpdate CALLS @0x8274EEB4, one
        // instruction before it hands the result to ProcessTrafficTypeRequests -- the const
        // twin could not be used there, because that buffer is LockForWrite()-held at the time
        // and the read-lock tripwire would fire on every frame that answers a traffic-type query.
        TrafficTypeResponseQueue*       GetTrafficTypeResponseQueue();            // 0x82711EE0 (baked 413)
        // +830672 read mResourceRequestInterface.
        const ResourceRequestInterface* GetResourceRequestInterface() const;      // 0x827A0D70 (baked 415)
        // The write half. X360 sub_82711F88, whose only xref is UpdateStreaming @0x82748848: it
        // asserts IsBufferLockedForWriting (baked line 416) and returns `this + 830672`, the same
        // mResourceRequestInterface the const getter above returns. The console offset is
        // provenance for which member, never arithmetic in the body.
        ResourceRequestInterface*       GetResourceRequestInterface();            // 0x82711F88 (baked 416)
        // +834828 read/write mGuiEventQueue.
        const GuiEventInputQueue* GetGuiEventQueue() const;                       // 0x827A0E18 (baked 418)
        GuiEventInputQueue*       GetGuiEventQueue();                             // 0x82712030 (baked 419)

        static void _AssertLayout();

    private:
        // Members in the console's ascending-offset order. The offsets are provenance; every
        // access goes by name and no host offset is pinned.
        u8                             maStatusPad[7];                     // +1..+7 (force +8)
        CrashTrafficInputInterface     mCrashTrafficInputInterface;        // console +8      :416
        TrafficNetworkOutputInterface  mNetworkInterface;                  // console +3488   :417
        TrafficSoundOutputInterface    mTrafficSoundOutputInterface;       // console +3632   :418
        TrafficDirectorOutputInterface mTrafficDirectorOutputInterface;    // console +6208   :419
        GameEventQueue                 mGameEventQueue;                    // console +9824   :420
        SceneInputInterface            mSceneInputInterface;               // console +11376  :421
        TrafficTypeResponseQueue       mTrafficTypeResponseQueue;          // console +830144 :422
        ResourceRequestInterface       mResourceRequestInterface;          // console +830672 :423
        ReplayRequestInterface         mReplayRequestInterface;             // console +834784 (X360-only)
        GuiEventInputQueue             mGuiEventQueue;                     // console +834828 :424
    };

    // ============================================================================
    // OutputBuffer_PreScene  (DWARF :185+, pre-scene output buffer)
    // ============================================================================
    // Laid out from its own Construct @0x82761790, store for store:
    //   stb 1,0(this)                                     IOBuffer status
    //   InSceneUpdateInterface::Construct   this+0x10      mSceneInputInterface     (+16)
    //   7x std 0 stride 8 from this+0xC7E60, then stw 0 at +0x1C0/+0x204/+0x208/+0x20C and four
    //     stfs flt_82001CC0 at +0x210..+0x21C                mTrafficToRaceCarInterface_PreScene
    //                                                        (+818784, and 819328-818784 == 544)
    //   VariableEventQueue<131072,16>::Construct  this+0xC8080   mTriggerManagementInputInterface
    //                                                            add queue        (+819328)
    //   InRemoveTriggerEvent<256>::Construct      this+0xE8090   its remove queue (+950416
    //                                                            == 819328 + 131088)
    //   stwx 0, this, 0xE8720                     this+951072    mPotentialScorees's count (:209;
    //                                                            not modelled -- see below)
    //
    // X360 ACCESSOR MAP (baked source line in brackets; uniform +4 skew off the DecFIGS lines):
    //   +16     mSceneInputInterface                read 0x8279FD58 [186] (DWARF :182)
    //   +818784 mTrafficToRaceCarInterface_PreScene  read 0x827BB090 [189] (:185)
    //                                                write 0x82710DD0 [190] (:186)
    //   +819328 mTriggerManagementInputInterface     read 0x8279FE00 [192] (:188)
    //                                                write 0x82710E78 [193] (:189)
    // Accessor 0x827A00B0 belongs to OutputBuffer_PostScene, not here: it bakes line 262, which
    // is that buffer's ladder (256 -> +4, 259 -> +16416, 262 -> +63424), and +63424 falls inside
    // this buffer's scene-interface span [16, 818784).
    //
    // mPotentialScorees (:209) is the buffer's last member: the 656-byte score-target array at
    // console +951456 (the allocation is 952112 == 951456 + 656), whose count word Construct
    // zeroes at +952096 (== 951456 + 20 * 32). The world's pre-scene traffic-info bridge copies
    // the whole array out as the GUI traffic-car-info event. Its producer is AddPotentialScoree
    // (:198, X360 0x8271D2E8), whose one caller is
    // TrafficEntityModule::GeneratePotentialLeapedAndStompedCarsOutput @0x8271F298.
    class OutputBuffer_PreScene : public CgsModule::IOBuffer
    {
    public:
        // DWARF :206 spells the member `OutputBuffer_Prepare::SceneInputInterface` == the scene
        // manager's InSceneUpdateInterface (Construct-attested at +16).
        typedef CgsSceneManager::SceneManagerIO::InSceneUpdateInterface SceneInputInterface;
        // DWARF :207 -- the committed SharedIO type, adopted by typedef. It is pointer-free, so
        // its host sizeof is the console span [818784, 819328), 544 bytes, as _AssertLayout pins.
        typedef BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_PreScene TrafficToRaceCarInterface_PreScene;
        // DWARF :208 / :89 -- the real committed trigger-management aggregate (its two queues are
        // exactly the pair Construct builds at +819328 and +819328+131088).
        typedef BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface TriggerManagementInputInterface;

        // @0x82761790 -- run by CreateIOBuffer<OutputBuffer_PreScene> @0x827B6330.
        void Construct();

        // +16 read -- the leg WorldModule::BridgeEntityModulesToSceneModule_PreScene @0x827AB490
        // calls (its first merge, 0x827AB570).
        const SceneInputInterface* GetSceneInputInterface() const;                              // 0x8279FD58 [186]
        // The write half. X360 sub_82710D28, IDA-unnamed: it tests the write-lock bit
        // (`(*a1 >> 3) & 1`), fires FireAssert "Not locked for writing" (baked line 187) and
        // returns `a1 + 16` == mSceneInputInterface, the same member the const getter returns
        // (Construct @0x82761790 calls InSceneUpdateInterface::Construct on this+0x10). Callers:
        // GenerateCrashedVehicleEvents @0x82720030, KillDyingVehicleEntity @0x8272EB40,
        // CreateNewVehicleEntities @0x8272FA30, UpdateCollidableVehicles @0x827302C8.
        SceneInputInterface*       GetSceneInputInterface();                                    // 0x82710D28 [187]
        // +818784 read/write.
        const TrafficToRaceCarInterface_PreScene* GetTrafficToRaceCarInterface_PreScene() const; // 0x827BB090 [189]
        TrafficToRaceCarInterface_PreScene*       GetTrafficToRaceCarInterface_PreScene();       // 0x82710DD0 [190]
        // +819328 read/write.
        const TriggerManagementInputInterface* GetTriggerManagementInputInterface() const;       // 0x8279FE00 [192]
        TriggerManagementInputInterface*       GetTriggerManagementInputInterface();             // 0x82710E78 [193]

        // :198 -- X360 0x8271D2E8 (an export hole; read with tools/re/ppcdis.py). Stage one
        // scorable traffic car for the GUI: append while the array has room, else overwrite the
        // first stored car at least as far away. Body in BrnTrafficEntityModuleIO.cpp.
        void AddPotentialScoree(Vector3 lPosition, f32 lfDistanceSquared, s32 liVehicleScore,
                                s32 liScoreMultiplier, u16 luVehicleIndex);

        // :202 -- +951456 read. A header inline on the console: the world's pre-scene
        // traffic-info bridge reaches the array with a bare displacement and no lock check.
        const ScoringVehicleArray* GetPotentialScorees() const { return &mPotentialScorees; }

        static void _AssertLayout();

    private:
        u8                                 maStatusPadTo16[16 - 1];                       // +1..+15 (force +16)
        SceneInputInterface                mSceneInputInterface;                          // console +16     :206
        TrafficToRaceCarInterface_PreScene mTrafficToRaceCarInterface_PreScene;           // console +818784 :207
        TriggerManagementInputInterface    mTriggerManagementInputInterface;              // console +819328 :208
        ScoringVehicleArray                mPotentialScorees;                             // console +951456 :209
    };

    // ============================================================================
    // The PRE-DISPATCH pair -- the traffic render seam.
    // ============================================================================
    //
    // Both interiors are X360-attested from the allocators, not inferred:
    //
    //   CreateIOBuffer<InputBuffer_PreDispatch>  @0x827B7250
    //       IOBufferStack::Alloc( stack, 0xA50 /* 2640 */, tag )
    //   InputBuffer_PreDispatch::Construct       @0x8275CEE8
    //       stb  r9(=1), 0(r3)             -- IOBuffer::Construct (status)
    //       stw  r10(=0), 0xA48(r3)        -- +2632
    //       stvx128 v0, r3, r8(=16)        -- a 16-byte {0,0,0,0} store at +16
    //         (v0 is three stfs of flt_82001CC0 plus a zero word; flt_82001CC0 is
    //          0.0f, proven by DepthOfField::SetParams @0x821F1AC8 using that same
    //          address as the right-hand side of "lfBlurriness >= 0.0f")
    //     => a 16-byte Vector3 at +16, then an Array whose ELEMENTS start at +32
    //        and whose live-count word lands at +2632. 2632 - 32 == 2600 == 650 * 4
    //        == sizeof(EntityId) * 650. Total 2636, rounded to the 2640 allocated.
    //
    //   CreateIOBuffer<OutputBuffer_PreDispatch> @0x827B7320
    //       IOBufferStack::Alloc( stack, 0x308 /* 776 */, tag )
    //   OutputBuffer_PreDispatch::Construct      @0x8275CF28
    //       stb r11(=1), 0(r3) ; stw r10(=0), 0x304(r3)      -- +772
    //   OutputBuffer_PreDispatch::Clear          @0x82755BB8
    //       stw r11(=0), 0x304(r3)                            -- +772
    //     => one Array whose elements start at +4 and whose count word is at +772.
    //        772 - 4 == 768 == 64 * 12 == sizeof(VehicleRenderInfo) * 64, and
    //        4 + 772 == 776 exactly. Corroborated by the consumer:
    //        WorldModule::GenerateDispatchLists @0x827D1CE8 computes the array it
    //        passes to CalculateVehicleLODs as `addi r22, r19, 4` (r19 == buffer).
    //
    // Member names are DWARF-exact (dwarfdump .../BrnTrafficEntityModuleIO.h):
    //   InputBuffer_PreDispatch  : Vector3 mCameraPosition                       (:444)
    //                              Array<CgsSceneManager::EntityId,650u> maTrafficEntityIds (:445)
    //                              Construct (:439), Clear (:442)
    //   OutputBuffer_PreDispatch : Array<BrnTraffic::VehicleRenderInfo,64u> maTrafficRenderInfos (:457)
    //                              Construct (:452), Clear (:455)
    //
    // NO Get*() ACCESSORS EXIST ON EITHER BUFFER AND NONE MAY BE ADDED. The DWARF
    // (structs at :436 and :449) lists exactly four methods between the pair, the two
    // Constructs and the two Clears, and emits both data members outside any access
    // label, i.e. public. The X360 ledger carries only those same three symbols
    // (OutputBuffer_PreDispatch::Clear plus the two Constructs). Consumers therefore
    // read the members directly, which is what the console does inline with no call:
    //     lpInput->mCameraPosition            // camera position     (:444)
    //     lpInput->maTrafficEntityIds         // visible-entity list (:445)
    //     lpOutput->maTrafficRenderInfos      // render-info array   (:457)
    // The two Set* writers below de-inline WorldModule::GenerateDispatchLists' own
    // stores; they are the only non-DWARF surface here and need no read-side twin.
    //
    // HOST LAYOUT: every member of both buffers is pointer-free (a Vector3, a 4-byte
    // EntityId array, a 12-byte VehicleRenderInfo array), so the console spans do
    // survive to x64 and _AssertLayout pins them as pointer-invariant facts. The one
    // difference is the leading status byte: CgsModule::IOBuffer is a 1-byte FlagSet8,
    // so the explicit pads below reproduce the console's start-of-payload alignment.
    //
    // Neither buffer holds an EventQueue, VariableEventQueue or RequestInterface, but
    // both hold an Array<T,N>, which is unusable until its count word leaves the
    // KI_UNCONSTRUCTED(-1) sentinel. The console's Construct writes that word for both
    // (the +2632 and +772 stores above), and so does each Construct() below.
    // ------------------------------------------------------------------------
    class InputBuffer_PreDispatch : public CgsModule::IOBuffer
    {
    public:
        // @0x8275CEE8 -- run by CreateIOBuffer<InputBuffer_PreDispatch> @0x827B7250.
        void Construct();

        // DWARF :442. Not separately exported (the console inlines it). Empty means "no visible
        // entities", i.e. the Array's count word back to 0, the same store Construct makes.
        void Clear();

        static void _AssertLayout();

        // PUBLIC, per the DWARF -- the traffic module reads them directly.
        u8                                     maStatusPadTo16[16 - 1];   // +1..+15 (force the Vector3 to +16)
        Vector3                                mCameraPosition;           // console +16    :444
        CgsContainers::Array<CgsSceneManager::EntityId, 650u> maTrafficEntityIds;        // console +32    :445
    };

    class OutputBuffer_PreDispatch : public CgsModule::IOBuffer
    {
    public:
        // @0x8275CF28 -- run by CreateIOBuffer<OutputBuffer_PreDispatch> @0x827B7320.
        void Construct();

        // @0x82755BB8 -- `*(this + 772) = 0`, i.e. maTrafficRenderInfos.Clear().
        void Clear();

        static void _AssertLayout();

        // PUBLIC, per the DWARF. Producer: TrafficEntityModule::PreDispatchUpdate @0x8274D900.
        // Consumers: WorldModule::CalculateVehicleLODs (writes VehicleRenderInfo::mLOD) and
        // TrafficEntityModule::GenerateDispatchLists @0x8273B280.
        CgsContainers::Array<BrnTraffic::VehicleRenderInfo, 64u> maTrafficRenderInfos;   // console +4     :457
    };
    // OutputBuffer_Prepare  (DWARF :2/:115, prepare/boot output buffer)
    // ============================================================================
    // Owns the scene-input interface (@16, read 0x8279F988 [baked 126] / write 0x827109E0) and the
    // 4096-slot resource-request interface (@818784, read 0x8279FA30 [baked 129] / write 0x82710A88).
    //
    // The scene-input seat must stay the real type. As an untyped, never-Constructed byte block
    // it is what WorldModule::BridgeTrafficModuleToSceneModule_Prepare @0x827AB300
    // reinterpret_casts to the 25-queue aggregate and Appends into, reading 25 mpEvents/miLength
    // pairs out of whatever the IO stack's previous tenant left. The type is attested, not
    // inferred: OutputBuffer_Prepare::Construct @0x82761740 calls
    // InSceneUpdateInterface::Construct(this+0x10), and 16 + 818768 == 818784, the next member.
    class OutputBuffer_Prepare : public CgsModule::IOBuffer
    {
    public:
        typedef CgsSceneManager::SceneManagerIO::InSceneUpdateInterface SceneInputInterface;  // :12
        // The real pipe, needed by the WorldModule::Prepare /
        // BridgeTrafficResourceRequestsToOutput consumers.
        typedef BrnResource::GameDataIO::RequestInterface<4096> ResourceRequestInterface;

        // @0x82761740 -- run by CreateIOBuffer<OutputBuffer_Prepare> @0x827B5C70. Without it the
        // base IOBuffer::Construct runs alone and the aggregate's 25 queues keep a foreign
        // mpEvents.
        void Construct();

        // +16 read/write.
        const SceneInputInterface* GetSceneInputInterface() const;      // 0x8279F988 [baked 126]
        SceneInputInterface*       GetSceneInputInterface();            // 0x827109E0
        // +818784 read/write.
        const ResourceRequestInterface* GetResourceRequestInterface() const; // 0x8279FA30 [baked 129]
        ResourceRequestInterface*       GetResourceRequestInterface();       // 0x82710A88 (:130)

        static void _AssertLayout();

    private:
        u8                       maStatusPadTo16[16 - 1];                     // +1..+15
        SceneInputInterface      mSceneInputInterface;                        // console +16
        // No pad here: the seat holds the real aggregate, whose host sizeof already exceeds the
        // 818,768-byte console span (its queues carry an 8-byte mpEvents where the console has
        // 4). Adding the pad as well would waste 818 KB.
        ResourceRequestInterface mResourceRequestInterface;                   // console +818784
    };

    // ============================================================================
    // OutputBuffer_PrePhysics  (DWARF :403, pre-physics output buffer)
    // ============================================================================
    // All three interfaces must stay real types.
    // WorldModule::BridgeEntityModulesToPhysicsModule_PrePhysics @0x827AAEC0 reads all three and
    // merges them into the physics input, and VehicleDriverInputInterface::Append alone moves
    // 5,284 bytes, so a 1-byte stand-in is a ~5.3 KB heap overrun on the first frame.
    //
    // Three witnesses agree on the layout:
    //  (1) BrnTrafficIO::OutputBuffer_PrePhysics::Construct @0x827618A0, read instruction for
    //      instruction: status byte at +0; VehicleInputInterface::Construct(this+16);
    //      CreateAirRamEvent<20>::Construct(this+142192); CreateSpinEvent<10>::Construct(
    //      this+143488); the two effect counters at +142200/+143496 zeroed;
    //      VehicleDriverInputInterface::Construct(this+143984); `stbx 0` at +149280.
    //  (2) the DecFIGS DWARF for this very class (BrnTrafficEntityModuleIO.h:324..327):
    //      mVehicleInputInterface, mVehicleEffectsInterface, mVehicleDriverInterface,
    //      `bool mbPlayingShowtime` -- the +149280 byte, with GetPlayingShowtime/
    //      SetPlayingShowtime declared at :319/:320.
    //  (3) arithmetic against the race-car pre-physics buffer, which holds the same three
    //      interface types: 142192-16 == 142176 == sizeof(VehicleInputInterface);
    //      143984-142192 == 1792 == sizeof(VehicleEffectsInputInterface); and 143488-142192
    //      == 1296 == the air-ram -> spin gap the bridge's own `Append(x+0x510)` pair uses.
    //
    // No offsetof static_assert here: VehicleInputInterface's embedded queues carry widened
    // pointers on x64, so a console byte offset would fail on a layout that is right. Parity is
    // by named member and sequence.
    class OutputBuffer_PrePhysics : public CgsModule::IOBuffer
    {
    public:
        // DWARF :79/:80/:81 -- the real physics-side types, the same three the race-car
        // pre-physics buffer owns.
        typedef BrnPhysics::Vehicle::VehicleInputInterface        VehicleInputInterface;        // :79
        typedef BrnPhysics::Vehicle::VehicleEffectsInputInterface VehicleEffectsInputInterface; // :80
        typedef BrnPhysics::Vehicle::VehicleDriverInputInterface  VehicleDriverInputInterface;  // :81

        // @0x827618A0 (DWARF :307). Bodied in BrnTrafficEntityModuleIO.cpp.
        void Construct();

        const VehicleInputInterface*        GetVehicleInputInterface() const;   // :310 R (0x827A0378, +16)
        VehicleInputInterface*              GetVehicleInputInterface();         // :311 W
        const VehicleEffectsInputInterface* GetVehicleEffectsInterface() const; // :313 R (0x827A0420, +142192)
        VehicleEffectsInputInterface*       GetVehicleEffectsInterface();       // :314 W
        const VehicleDriverInputInterface*  GetVehicleDriverInterface() const;  // :316 R (0x827A04C8, +143984)
        VehicleDriverInputInterface*        GetVehicleDriverInterface();        // :317 W (0x82711508)

        // DWARF :319/:320. The +149280 byte Construct zeroes. Inline here because the console has
        // no out-of-line symbol for either.
        bool GetPlayingShowtime() const   { return mbPlayingShowtime; }
        void SetPlayingShowtime(bool lb)  { mbPlayingShowtime = lb; }

    private:
        u8                           maStatusPadTo16[16 - 1];        // +1..+15 (status byte is the base)
        VehicleInputInterface        mVehicleInputInterface;         // :324  console +16
        VehicleEffectsInputInterface mVehicleEffectsInterface;       // :325  console +142192
        VehicleDriverInputInterface  mVehicleDriverInterface;        // :326  console +143984
        bool                         mbPlayingShowtime;              // :327  console +149280
    };
}
}

namespace BrnTraffic
{
namespace BrnTrafficIO
{

// ------------------------------------------------------------------------
// X360 0x82711850 (IDA `sub_82711850`): InputBuffer_PostPhysics::
// GetActiveRaceCarOutputInterface() const.  DWARF :358.
//
// The traffic module reads the player car through this getter in three places:
// UpdateRaceCarHulls @0x82721460 (the sim-box centre), PostPhysicsUpdate @0x8274E6D0's tail
// (meLocalPlayerIndex / mLocalPlayerPosition / mLocalPlayerDirection), and
// StaticVehicles_CreateNewVehicles @0x827229F0's online-only proximity reject.
//
// Body (0x82711860..0x827118EC):
//     lbz    r11, 0(r28) ; extrwi r11,r11,1,27      ; IsBufferLockedForReading (bit 4)
//     bne -> tail
//     ... BeginAssert / "Not locked for reading\n" /
//         FireAssert(msg, "d:\\p4\\...\\BrnTrafficEntityModuleIO.h", 362) / EndAssert
//     addis  r3, r28, 1 ; addi r3, r3, 0x28C0       ; == this + 0x128C0 == 75968
// 75968 is mActiveRaceCarOutputInterface's console offset, the same destination the
// 0x827A06C0 setter's XMemCpy(0x28F0) writes. Not static_asserted: the members ahead of it
// (VehicleOutputInterface, the two queues, VehicleManagerOutputInterface) carry SIMD
// aggregates and pointers that widen on the 64-bit host.
// ------------------------------------------------------------------------
inline const InputBuffer_PostPhysics::ActiveRaceCarOutputInterface*
InputBuffer_PostPhysics::GetActiveRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 362);
    return &mActiveRaceCarOutputInterface;
}

// X360 0x82711268 (27 insns, :280): read-lock tripwire then `return this + 163872`
// (`addis r3,this,3 ; addi r3,r3,-0x7FE0` == +0x28020 == &mOverlapPairsQueue). The queue
// itself is Constructed above and refilled every pre-physics frame by the LIVE bridge
// WorldModule::BridgeSceneContactsToTrafficModule_PrePhysics @0x827ABC50; this getter was
// the only thing missing, and it is TrafficEntityModule::BuildPotentialCollisionList's
// sole blocker. The displacement is reached BY NAME here (host layout differs).
inline const InputBuffer_PrePhysics::OverlapPairsQueue* InputBuffer_PrePhysics::GetOverlapPairsQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 284);
    return &mOverlapPairsQueue;
}

// X360 0x827A02D0 (:290): write-lock; return &mPropToTrafficInterface (this+199776).
inline InputBuffer_PrePhysics::PropToTrafficInterface* InputBuffer_PrePhysics::GetPropToTrafficInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 294);
    return &mPropToTrafficInterface;
}

// X360 0x827113B8 (:289): read-lock; return &mPropToTrafficInterface (this+199776).
inline const InputBuffer_PrePhysics::PropToTrafficInterface* InputBuffer_PrePhysics::GetPropToTrafficInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 293);
    return &mPropToTrafficInterface;
}

// The read-lock twin (the module's own drain side).
inline const InputBuffer_PrePhysics::SceneResultQueue* InputBuffer_PrePhysics::GetSceneResultQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n",
                         CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 290);
    return &mSceneResultQueue;
}

// write-lock tripwire then return &mSceneResultQueue (console +166960). Sole
// producer: WorldModule::BridgeSceneQueryResultsToTrafficModule_PrePhysics.
// Streamed asserts at the header's lines 291 (this write-lock overload, ARTIST 0x827A0228, which bakes
// the relative path spelling) and 290 (the read-lock overload below, 0x82711310, absolute spelling):
// the XDK keeps both out of line as ARTIST does.
inline InputBuffer_PrePhysics::SceneResultQueue* InputBuffer_PrePhysics::GetSceneResultQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 291);
    return &mSceneResultQueue;
}

// ------------------------------------------------------------------------
// X360 0x82710BD8 (IDA `sub_82710BD8`): InputBuffer_PreScene::
// GetActiveRaceCarOutputInterface() const.  DWARF :153.
//
// TrafficEntityModule::PreSceneUpdate's E_STARTINGUPSTATE_WAITING_FOR_PLAYER arm tests
// `lpInput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive()`. Without this the module
// never leaves WAITING_FOR_PLAYER, so POPULATING never runs and no parked car is created.
//
// Body, instruction for instruction (0x82711850's twin shape):
//     lbz    r11, 0(r28) ; extrwi r11,r11,1,27      ; IsBufferLockedForReading (bit 4)
//     bne -> tail
//     ... BeginAssert / StrStream "Not locked for reading\n" /
//         FireAssert(msg, "d:\\p4\\...\\BrnTrafficEntityModuleIO.h", 157) / EndAssert
//     addi   r3, r28, 0x40                          ; return &mActiveRaceCarOutputInterface
// The +0x40 tail is what fixes the member: mActiveRaceCarOutputInterface is @64 here
// (static_asserted in _AssertLayout above and written by the 0x8279FBE8 setter below).
// ------------------------------------------------------------------------
inline const InputBuffer_PreScene::ActiveRaceCarOutputInterface*
InputBuffer_PreScene::GetActiveRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 157);
    return &mActiveRaceCarOutputInterface;
}

// X360 0x82710B30: GetTimerStatusInterface() const. Read-lock (status bit 4,
// IsBufferLockedForReading -- the X360 tests `extrwi r11,r11,1,27`), then return
// &mTimerStatusInterface (the X360 tail `addi r3,this,4` == this+4). DWARF spells the
// full name GetTimerStatusInterface returning const CgsSystem::TimerStatusInterface*
// (BrnTrafficEntityModuleIO.h:150); the dossier's 'GetTimerS' is a truncated Hex-Rays symbol.
inline const CgsSystem::TimerStatusInterface* InputBuffer_PreScene::GetTimerStatusInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 154);
    return &mTimerStatusInterface;
}

// X360 0x82710C80 (IDA `BrnTraffic::BrnTrafficIO::InputBuf`, DWARF :159): read-lock
// (`rlwinm r11,r11,0x1c,0x1f,0x1f`, status bit 4; baked line 163); return
// &mTrafficNetworkInputInterface (`addi r3,r28,0x32a0`). Its only caller is
// TrafficEntityModule::HandleIncomingNetworkData @0x82741AF8.
inline const TrafficNetworkInputInterface* InputBuffer_PreScene::GetTrafficNetworkInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 163);
    return &mTrafficNetworkInputInterface;
}

// X360 0x82711A48 (:392): write-lock; return &mCrashTrafficInputInterface (this + 8).
inline OutputBuffer_PostPhysics::CrashTrafficInputInterface* OutputBuffer_PostPhysics::GetCrashTrafficInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 392);
    return &mCrashTrafficInputInterface;
}

// X360 0x827A0830 (:387): read-lock; return &mCrashTrafficInputInterface (this + 8).
inline const OutputBuffer_PostPhysics::CrashTrafficInputInterface* OutputBuffer_PostPhysics::GetCrashTrafficInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 391);
    return &mCrashTrafficInputInterface;
}

// X360 0x82711CE8 (baked 404): write-lock; return &mGameEventQueue (this + 9824).
// Producers: BrnTraffic::TrafficEntityModule::HandleExternalRequests / ::PostPhysicsUpdate.
inline OutputBuffer_PostPhysics::GameEventQueue* OutputBuffer_PostPhysics::GetGameEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 404);
    return &mGameEventQueue;
}

// X360 0x827A0AD0 (baked 403): read-lock; return &mGameEventQueue (this + 9824).
inline const OutputBuffer_PostPhysics::GameEventQueue* OutputBuffer_PostPhysics::GetGameEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 403);
    return &mGameEventQueue;
}

// X360 0x82712030 (baked 419): write-lock; return &mGuiEventQueue (this + 834828).
inline OutputBuffer_PostPhysics::GuiEventInputQueue* OutputBuffer_PostPhysics::GetGuiEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 419);
    return &mGuiEventQueue;
}

// X360 0x827A0E18 (baked 418): read-lock; return &mGuiEventQueue (this + 834828).
inline const OutputBuffer_PostPhysics::GuiEventInputQueue* OutputBuffer_PostPhysics::GetGuiEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 418);
    return &mGuiEventQueue;
}

// X360 0x82711AF0 (baked 395): write-lock (`rlwinm r11,r11,0x1d,0x1f,0x1f`, status bit 3);
// return &mNetworkInterface (`addi r3,r28,0xda0`, this + 3488). The producer is
// TrafficEntityModule::GenerateNetworkUpdateEvents @0x827287A8, which takes it four times: once
// per race car for the active-hull table, once for the divergence byte, once for the hull
// broadcast and once for the data hash.
inline TrafficNetworkOutputInterface* OutputBuffer_PostPhysics::GetNetworkInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 395);
    return &mNetworkInterface;
}

// X360 0x827A08D8 (baked 394): read-lock; return &mNetworkInterface (this + 3488).
inline const TrafficNetworkOutputInterface* OutputBuffer_PostPhysics::GetNetworkInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 394);
    return &mNetworkInterface;
}

// X360 0x82711D90 (baked 407): write-lock; same member (this + 834784).
inline OutputBuffer_PostPhysics::ReplayRequestInterface* OutputBuffer_PostPhysics::GetReplayRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 407);
    return &mReplayRequestInterface;
}

// X360 0x827A0B78 (baked 406): read-lock; return the replay request interface (this + 834784).
inline const OutputBuffer_PostPhysics::ReplayRequestInterface* OutputBuffer_PostPhysics::GetReplayRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 406);
    return &mReplayRequestInterface;
}

// X360 0x82711F88 (baked 416): write-lock; return &mResourceRequestInterface (this + 830672).
// TrafficEntityModule::UpdateStreaming @0x82748848 is its only caller, and appends the
// traffic streamer's own GameData request queue into it.
inline OutputBuffer_PostPhysics::ResourceRequestInterface* OutputBuffer_PostPhysics::GetResourceRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 416);
    return &mResourceRequestInterface;
}

// X360 0x827A0D70 (baked 415): read-lock; return &mResourceRequestInterface (this + 830672).
inline const OutputBuffer_PostPhysics::ResourceRequestInterface* OutputBuffer_PostPhysics::GetResourceRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 415);
    return &mResourceRequestInterface;
}

// X360 sub_82711E38 (baked 410): write-lock; return &mSceneInputInterface (this + 11376).
// GenerateSceneUpdateEvents @0x8273B568 is its only caller.
inline OutputBuffer_PostPhysics::SceneInputInterface* OutputBuffer_PostPhysics::GetSceneInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 410);
    return &mSceneInputInterface;
}

// X360 0x827A0C20 (baked 409): read-lock; return &mSceneInputInterface (this + 11376).
// The leg WorldModule::BridgeEntityModulesToScene_PostPhysics @0x827AB608 calls first
// (0x827AB6C0). Two witnesses put the aggregate here rather than at the 44-byte +834784 seat:
// Construct @0x82761908 builds it with InSceneUpdateInterface::Construct(this+0x2C70), and
// 11376 + 818768 == 830144, the next member.
inline const OutputBuffer_PostPhysics::SceneInputInterface* OutputBuffer_PostPhysics::GetSceneInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 409);
    return &mSceneInputInterface;
}

// (baked 401): write-lock; return &mTrafficDirectorOutputInterface (this + 6208). The
// write twin of the getter above, sitting between the sound (398) and game-event (404)
// write getters in the ladder. Producer:
// BrnTraffic::TrafficEntityModule::ProcessNearbyTrafficSceneQueryResults.
inline TrafficDirectorOutputInterface* OutputBuffer_PostPhysics::GetTrafficDirectorOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 401);
    return &mTrafficDirectorOutputInterface;
}

// X360 0x827A0A28 (baked 400): read-lock; return &mTrafficDirectorOutputInterface (this+6208).
// Not mGameEventQueue: its epilogue is `addi r3,r28,0x1840` == +6208, the director interface's
// seat (Construct's `stw 0,0x2650` lands inside that span), while the game-event queue's read
// accessor is 0x827A0AD0 (baked 403) at +0x2660 == 9824.
inline const TrafficDirectorOutputInterface* OutputBuffer_PostPhysics::GetTrafficDirectorOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 400);
    return &mTrafficDirectorOutputInterface;
}

// X360 0x82711B98 (:394): write-lock; return &mTrafficSoundOutputInterface (this + 3632).
// Producer: BrnTraffic::TrafficEntityModule::ProcessNearbyTrafficSceneQueryResults.
inline TrafficSoundOutputInterface* OutputBuffer_PostPhysics::GetTrafficSoundOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 398);
    return &mTrafficSoundOutputInterface;
}

// X360 0x827A0980 (:391, wave35 reconciliation -- const read overload of the +3632 member):
// read-lock; return &mTrafficSoundOutputInterface (this + 3632).
inline const TrafficSoundOutputInterface* OutputBuffer_PostPhysics::GetTrafficSoundOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 397);
    return &mTrafficSoundOutputInterface;
}

// X360 0x82711EE0 (baked 413): write-lock; return &mTrafficTypeResponseQueue (this + 830144,
// `addis r3, r28, 0xd / addi r3, r3, -0x5540`). The write half of the +830144 pair; its lock
// test is `rlwinm r11, r11, 0x1d, 0x1f, 0x1f` (status>>3 == IsBufferLockedForWriting), which
// is what separates it from the read twin at 0x827A0CC8 (>>4). Sole console consumer:
// TrafficEntityModule::PostPhysicsUpdate @0x8274EEB4, feeding ProcessTrafficTypeRequests.
inline OutputBuffer_PostPhysics::TrafficTypeResponseQueue* OutputBuffer_PostPhysics::GetTrafficTypeResponseQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 413);
    return &mTrafficTypeResponseQueue;
}

// X360 0x827A0CC8 (baked 412): read-lock; return &mTrafficTypeResponseQueue (this + 830144).
inline const OutputBuffer_PostPhysics::TrafficTypeResponseQueue* OutputBuffer_PostPhysics::GetTrafficTypeResponseQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 412);
    return &mTrafficTypeResponseQueue;
}

// read-lock; return &mSceneCoarseQueryQueue (this + 4). Sole
// consumer: WorldModule::BridgeTrafficModuleToSceneModule_PostScene, which merges the
// queue into the scene query input buffer's coarse queue.
inline const OutputBuffer_PostScene::SceneCoarseQueryQueue* OutputBuffer_PostScene::GetSceneCoarseQueryQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n",
                         "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h", 256);
    return &mSceneCoarseQueryQueue;
}

// X360 0x82711118: write-lock; return &mSceneCoarseQueryQueue (this + 4, first member).
inline OutputBuffer_PostScene::SceneCoarseQueryQueue* OutputBuffer_PostScene::GetSceneCoarseQueryQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 257);
    return &mSceneCoarseQueryQueue;
}

// X360 0x827A0008 (:255): read-lock; return &mTrafficAIInterface (this + 16416).
inline const TrafficAIInterface* OutputBuffer_PostScene::GetTrafficAIInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 259);
    return &mTrafficAIInterface;
}

// X360 0x827111C0: write-lock; return this + 16416. Its producer
// (ConvertSceneResultsToTrafficDataForAI @0x82728518) reads the entity count at the
// interface's offset 0 and memcpy's 176-byte TrafficAIEntity records onto the active list.
inline TrafficAIInterface* OutputBuffer_PostScene::GetTrafficAIInterface()
{
    // The offset is load-bearing here, and pinned from inside the member so offsetof can see
    // the private ones. The coarse-query queue precedes it at status+4 (the console's status
    // word is 4 bytes to our 1-byte FlagSet), and the 16-aligned interface still lands at 16416.
    CGS_STATIC_ASSERT((offsetof(OutputBuffer_PostScene, mTrafficAIInterface) == 16416),
                  "mTrafficAIInterface @16416");
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 260);
    return &mTrafficAIInterface;
}

// X360 0x82711508 (:317): write-lock; return &mVehicleDriverInterface (this + 143984).
inline OutputBuffer_PrePhysics::VehicleDriverInputInterface* OutputBuffer_PrePhysics::GetVehicleDriverInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 321);
    return &mVehicleDriverInterface;
}

// X360 0x827A04C8 (:316): read-lock; return &mVehicleDriverInterface (this + 143984).
inline const OutputBuffer_PrePhysics::VehicleDriverInputInterface* OutputBuffer_PrePhysics::GetVehicleDriverInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 320);
    return &mVehicleDriverInterface;
}

// X360 0x82711460: write-lock, followed by &mVehicleInputInterface at this + 16.
inline OutputBuffer_PrePhysics::VehicleInputInterface* OutputBuffer_PrePhysics::GetVehicleInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n",
                        CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 315);
    return &mVehicleInputInterface;
}

// X360 0x827A0378 (:310): read-lock; return &mVehicleInputInterface (this + 16).
inline const OutputBuffer_PrePhysics::VehicleInputInterface* OutputBuffer_PrePhysics::GetVehicleInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 314);
    return &mVehicleInputInterface;
}

// X360 sub_82710D28 (baked 187): write-lock; return &mSceneInputInterface (this+16). The
// producer side of the scene seat, i.e. the interface
// TrafficEntityModule::CreateNewVehicleEntities calls AddEntity on.
inline OutputBuffer_PreScene::SceneInputInterface*
OutputBuffer_PreScene::GetSceneInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 187);
    return &mSceneInputInterface;
}

// X360 0x8279FD58 (baked 186, DWARF :182): read-lock; return &mSceneInputInterface
// (this+16). The leg WorldModule::BridgeEntityModulesToSceneModule_PreScene @0x827AB490 calls
// first (0x827AB570).
inline const OutputBuffer_PreScene::SceneInputInterface*
OutputBuffer_PreScene::GetSceneInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 186);
    return &mSceneInputInterface;
}

// X360 0x82710DD0 (baked 190, DWARF :186): write-lock; same member (this+818784).
inline OutputBuffer_PreScene::TrafficToRaceCarInterface_PreScene*
OutputBuffer_PreScene::GetTrafficToRaceCarInterface_PreScene()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 190);
    return &mTrafficToRaceCarInterface_PreScene;
}

// X360 0x827BB090 (baked 189, DWARF :185): read-lock; return
// &mTrafficToRaceCarInterface_PreScene (this+818784). Caller: WorldModule::Update's pre-scene
// snapshot (BrnWorldModule.cpp:2519), which copies the whole 544-byte block.
inline const OutputBuffer_PreScene::TrafficToRaceCarInterface_PreScene*
OutputBuffer_PreScene::GetTrafficToRaceCarInterface_PreScene() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 189);
    return &mTrafficToRaceCarInterface_PreScene;
}

// X360 0x82710E78 (baked 193, DWARF :189): write-lock; same member (this+819328).
inline OutputBuffer_PreScene::TriggerManagementInputInterface*
OutputBuffer_PreScene::GetTriggerManagementInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 193);
    return &mTriggerManagementInputInterface;
}

// X360 0x8279FE00 (baked 192, DWARF :188): read-lock; return
// &mTriggerManagementInputInterface (this+819328).
inline const OutputBuffer_PreScene::TriggerManagementInputInterface*
OutputBuffer_PreScene::GetTriggerManagementInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 192);
    return &mTriggerManagementInputInterface;
}

// X360 0x82710A88 (:130): write-lock; return &mResourceRequestInterface (this + 818784).
inline OutputBuffer_Prepare::ResourceRequestInterface* OutputBuffer_Prepare::GetResourceRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 130);
    return &mResourceRequestInterface;
}

// X360 0x8279FA30 (:125): read-lock; return &mResourceRequestInterface (this + 818784).
inline const OutputBuffer_Prepare::ResourceRequestInterface* OutputBuffer_Prepare::GetResourceRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 129);
    return &mResourceRequestInterface;
}

// X360 0x827109E0: write-lock; return &mSceneInputInterface (this + 16).
inline OutputBuffer_Prepare::SceneInputInterface* OutputBuffer_Prepare::GetSceneInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 127);
    return &mSceneInputInterface;
}

// X360 0x8279F988: read-lock; return &mSceneInputInterface (this + 16).
inline const OutputBuffer_Prepare::SceneInputInterface* OutputBuffer_Prepare::GetSceneInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 126);
    return &mSceneInputInterface;
}

} // namespace BrnTrafficIO
} // namespace BrnTraffic

namespace BrnTraffic
{
namespace BrnTrafficIO
{

// X360 0x827119A0 (IDA leaves it `sub_827119A0`; DWARF :365 GetContactSpyInterface) --
// read-lock (`lbz r11,0(this) ; rlwinm r11,r11,28,31,31`), "Not locked for reading" @
// BrnTrafficEntityModuleIO.h:369, then `addis r3,r28,2 ; addi r3,r3,-0x6110` == 106224 ==
// &mContactSpyInterface. Consumer: TrafficEntityModule::HandleContactPoints @0x827342DC.
inline const InputBuffer_PostPhysics::ContactSpyInterface* InputBuffer_PostPhysics::GetContactSpyInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 369);
    return &mContactSpyInterface;
}

// X360 0x827A0618 (:356) -- write-lock; return &mGameActionQueue (this+0xF4B0 == 62640).
// Producers: WorldModule::BridgeActionsToTrafficModule / UpdateForBootUpVideo.
inline InputBuffer_PostPhysics::GameActionQueueStorage* InputBuffer_PostPhysics::GetGameActionQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h", 360);
    return &mGameActionQueue;
}

// X360 0x827117A8 (:355) -- read-lock; return &mGameActionQueue (this+0xF4B0 == 62640).
// Consumer: TrafficEntityModule::HandleExternalRequests.
inline const InputBuffer_PostPhysics::GameActionQueueStorage* InputBuffer_PostPhysics::GetGameActionQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 359);
    return &mGameActionQueue;
}

// The read-lock twin (the module's own drain side).
inline const InputBuffer_PostPhysics::SceneResultQueue* InputBuffer_PostPhysics::GetSceneResultQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 353);
    return &mSceneResultQueue;
}

// Write-lock; return &mSceneResultQueue. Producer:
// WorldModule::BridgeSceneQueryResultsToTrafficModule_PrePhysics, the second of its two
// Appends of the same scene query-results ring.
// Streamed 'Not locked for writing' at the header's line 354 (ARTIST 0x827A0570, relative path spelling).
inline InputBuffer_PostPhysics::SceneResultQueue* InputBuffer_PostPhysics::GetSceneResultQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 354);
    return &mSceneResultQueue;
}

// X360 0x82711700 (:352) -- read-lock; return &mVehicleManagerOutputInterface (this+0xEC30 == 60464).
// Consumers: TrafficEntityModule::HandleExternalResponses / HandleResetRaceCarEvents / PostPhysicsUpdate.
inline const InputBuffer_PostPhysics::VehicleManagerOutputInterface* InputBuffer_PostPhysics::GetVehicleManagerOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 356);
    return &mVehicleManagerOutputInterface;
}

// X360 0x827115B0 (:346) -- read-lock; return &mVehicleOutputInterface (this+0x10 == 16).
// Consumers: TrafficEntityModule::ProcessNearbyTrafficSceneQueryResults / HandleExternalResponses.
inline const InputBuffer_PostPhysics::VehicleOutputInterface* InputBuffer_PostPhysics::GetVehicleOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 350);
    return &mVehicleOutputInterface;
}

// (:231) -- read-lock; return &mActiveRaceCarOutputInterface (this+1648). Consumers:
// TrafficEntityModule::PostNearbyTrafficSceneQueryRequest / AIPostSceneQueryRequests.
inline const InputBuffer_PostScene::ActiveRaceCarOutputInterface* InputBuffer_PostScene::GetActiveRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 235);
    return &mActiveRaceCarOutputInterface;
}

// X360 0x82710F20 (:228) -- read-lock; return &mCrashTrafficOutputInterface (this+8).
// Consumers: TrafficEntityModule::HandleCrashingNetworkTraffic / CleanUpCrashedVehicles.
inline const InputBuffer_PostScene::CrashTrafficOutputInterface* InputBuffer_PostScene::GetCrashTrafficOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 232);
    return &mCrashTrafficOutputInterface;
}

// X360 0x82711070 (:234) -- read-lock; return &mRaceCarToTrafficInterface (this+0x2F60 == 12128).
// Consumer: TrafficEntityModule::PostSceneUpdate.
inline const InputBuffer_PostScene::RaceCarToTrafficInterface* InputBuffer_PostScene::GetRaceCarToTrafficInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 238);
    return &mRaceCarToTrafficInterface;
}

} // namespace BrnTrafficIO
} // namespace BrnTraffic

namespace BrnTraffic
{
namespace BrnTrafficIO
{

// X360 0x82712188 (Hex-Rays "G", asm-line :488) -- read-lock; return the blobby-shadow
// buffer (console word @this+0x8018).
inline BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* InputBuffer_Dispatch::GetBlobbyShadowBuffer() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 488);
    return mpBlobbyShadowBuffer;
}

// X360 0x82712238 (Hex-Rays "GetCor", asm-line :491) -- read-lock; return the corona-
// submission interface (console word @this+0x801C).
inline BrnCoronaManager::BrnSubmissionInterface* InputBuffer_Dispatch::GetCoronaSubmissionInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 491);
    return mpCoronaSubmissionInterface;
}

// X360 0x827120D8 (asm-line :482) -- read-lock; return the dispatch frame (console word @this+0x8014).
inline CgsGraphics::DispatchFrame* InputBuffer_Dispatch::GetDispatchFrame() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 482);
    return mpDispatchFrame;
}

// X360 0x827122E8 (asm-line :494) -- read-lock; return the shadow map (console word @this+0x8020).
inline BrnWorld::ShadowMap* InputBuffer_Dispatch::GetShadowMap() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 494);
    return mpShadowMap;
}

} // namespace BrnTrafficIO
} // namespace BrnTraffic

namespace BrnTraffic
{
namespace BrnTrafficIO
{

// X360 0x8271D2E8 (DWARF :198 `void AddPotentialScoree(Vector3, float32_t, int32_t, int32_t,
// uint16_t)`; an export hole, read with tools/re/ppcdis.py). Registers: v1 lPosition, f1
// lfDistanceSquared (it takes the r4 slot), r5 liVehicleScore, r6 liScoreMultiplier, r7
// luVehicleIndex. One caller: TrafficEntityModule::GeneratePotentialLeapedAndStompedCarsOutput
// (0x8271F8FC). r31 = this + 0xE84A0 (+951456) == mPotentialScorees.
//   0x8271D31C..0x8271D358  IsFull() -- the constructed assert (CgsArray.h 0x150) then
//                           `cmplwi count, 0x14 ; beq full`
//   0x8271D360              not full: Grow() @0x827094F0 (its own two asserts), -> store
//   0x8271D368..0x8271D3BC  full: GetLength() (the same constructed assert) read ONCE into
//                           r29, then i = 0 .. r29 (signed): operator[](i) @0x8270C170,
//                           `fcmpu f31, f0(+0x10) ; ble found` -- the first stored car at
//                           least as far away as the new one is overwritten; none -> return
//   0x8271D3D4              found: operator[](i) again
//   0x8271D3E0              `cmplwi r3, 0 ; beq return` -- the NULL test on lpData
//   0x8271D3EC..0x8271D404  stfs +0x10 ; stvx128 +0 ; sth +0x16 ; sth +0x18 ; sth +0x14
//   0x8271D408              `cmpw extsh(score), score ; beq` else assert
//                           "(int32_t) lpData->miScore == liVehicleScore" (0x820BD414,
//                           BrnTrafficEntityModuleIO.h line 0x226)
inline void OutputBuffer_PreScene::AddPotentialScoree(Vector3 lPosition, f32 lfDistanceSquared,
                                               s32 liVehicleScore, s32 liScoreMultiplier,
                                               u16 luVehicleIndex)
{
    VehicleScoreData* lpData = 0;

    if (!mPotentialScorees.IsFull())
    {
        lpData = mPotentialScorees.Grow();
    }
    else
    {
        const s32 liLength = static_cast<s32>(mPotentialScorees.GetLength());
        for (s32 liIndex = 0; liIndex < liLength; ++liIndex)
        {
            // 0x8271D3AC `fcmpu f31, f0 ; ble found` -- ble is "not greater", taken on an
            // unordered compare, so a NaN distance (new or stored) takes the slot.
            if (!(lfDistanceSquared > mPotentialScorees[static_cast<u32>(liIndex)].mfDistanceSquared))
            {
                lpData = &mPotentialScorees[static_cast<u32>(liIndex)];
                break;
            }
        }
    }

    if (lpData)
    {
        lpData->mfDistanceSquared = lfDistanceSquared;
        lpData->mPosition         = lPosition;
        lpData->miMultiplier      = static_cast<s16>(liScoreMultiplier);
        lpData->muVehicleIndex    = luVehicleIndex;
        lpData->miScore           = static_cast<s16>(liVehicleScore);
        CGS_ASSERT_AT(static_cast<s32>(lpData->miScore) == liVehicleScore,
                      "(int32_t) lpData->miScore == liVehicleScore",
                      CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 550);
    }
}

} // namespace BrnTrafficIO
} // namespace BrnTraffic


namespace BrnTraffic { namespace BrnTrafficIO {
    // X360 0x8279FAD8: SetTimerStatusInterface. Write-lock (status bit 3), then copy the source
    // timer status into mTimerStatusInterface (this+4). The X360 body copies field-for-field in two
    // 6-field blocks (word@0, float@4, float@8, byte@0xC, word@0x10, float@0x14 -- at base and
    // base+0x18): that is CgsSystem::TimerStatusInterface::operator= (two CgsSystem::TimerStatus,
    // 24B each, 48B total), NOT a raw 48-byte memcpy (which would drag the bool's trailing pad).
    // DWARF :151 (param const CgsSystem::TimerStatusInterface*).
    inline void InputBuffer_PreScene::SetTimerStatusInterface(
        const CgsSystem::TimerStatusInterface* lpTimerStatusInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 155);
        mTimerStatusInterface = *lpTimerStatusInterface;
    }

    // X360 0x8279FBE8: SetActiveRaceCarOutputInterface. Write-lock (status bit 3), then
    // XMemCpy the 10480-byte race-car output payload into mActiveRaceCarOutputInterface (this+0x40).
    // The X360 XMemCpy(this+0x40, src, 0x28F0) is the flat member copy == the committed
    // RCEntityActiveRaceCarOutputInterface::operator= (mirrors UpdateOutputBuffer::
    // SetActiveRaceCarOutputInterface). DWARF :154; element type RCEntityActiveRaceCarOutputInterface.
    inline void InputBuffer_PreScene::SetActiveRaceCarOutputInterface(
        const ActiveRaceCarOutputInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 158);
        mActiveRaceCarOutputInterface = *lpInterface;
    }

    // X360 0x8279FCA0: SetGlobalRaceCarOutputInterface. Write-lock (status bit 3), then
    // XMemCpy the 2416-byte global race-car output payload into mGlobalRaceCarOutputInterface
    // (this+0x2930). XMemCpy(this+0x2930, src, 0x970) == the flat member copy modelled as the
    // committed RCEntityGlobalRaceCarOutputInterface::operator=. DWARF :157.
    inline void InputBuffer_PreScene::SetGlobalRaceCarOutputInterface(
        const GlobalRaceCarOutputInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 161);
        mGlobalRaceCarOutputInterface = *lpInterface;
    }

    // X360 0x827ACD28: SetTrafficNetworkInputInterface. Write-lock (status bit 3). r31 = this+0x32A0
    // (&mTrafficNetworkInputInterface, whose mActivateHullQueue is at offset 0). `stw 0,8(r31)`
    // zeroes the queue's miLength (BaseEventQueue::miLength @+8) == Clear(); then Append merges the
    // source queue; then `lbz/stb 0x6C` copies mbDiverged (@ +0x6C, right after the 108-byte
    // EventQueue<ActivateHullEvent,8>). DWARF :160.
    inline void InputBuffer_PreScene::SetTrafficNetworkInputInterface(
        const TrafficNetworkInputInterface* lpTrafficNetworkInputInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 164);
        // The interface's implicit copy assignment (DWARF BrnWorldBridgesUnity lists its
        // operator= inlined): EventQueue::operator= (Clear + Append), then mbDiverged.
        mTrafficNetworkInputInterface = *lpTrafficNetworkInputInterface;
    }

    // BrnTraffic::BrnTrafficIO::InputBuffer_PostScene::SetActiveRaceCarOutputInterface @ 0x8279FEA8.
    // Write-lock (status bit 3), then block-copies the source active-race-car output interface into
    // the embedded member (X360 XMemCpy(this+0x670, src, 0x28F0) == a 10480-byte copy into
    // &mActiveRaceCarOutputInterface). Producer: WorldModule::BridgeRaceCarModuleToTrafficModule_PreScene.
    inline void InputBuffer_PostScene::SetActiveRaceCarOutputInterface(
            const InputBuffer_PostScene::ActiveRaceCarOutputInterface* lpInterface)
    {
        // The 1648 offset is load-bearing (the X360 memcpy dest is this+0x670); pinned so offsetof
        // can see the private member. sizeof(RCEntityActiveRaceCarOutputInterface) == 0x28F0 == 10480.
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PostScene, mActiveRaceCarOutputInterface) == 1648),
                      "mActiveRaceCarOutputInterface @1648");
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 236);
        mActiveRaceCarOutputInterface = *lpInterface;   // header-inline operator=: XMemCpy (0x8279FF50)
    }

    // BrnTraffic::BrnTrafficIO::InputBuffer_PostScene::SetCrashTrafficOutputInterface @ 0x827ACDE8.
    // Write-lock (status bit 3), then refreshes the embedded crash-traffic output interface from the
    // source: for EACH of its two event queues the X360 zeroes miLength (@+8, i.e. Clear()) then
    // Appends the source queue's live events. queue1 = mCleanupTrafficEventQueue (this+8), queue2 =
    // mStartCrashingNetworkTrafficQueue (this+0x518). Producer: WorldModule::BridgeCrashModuleToTrafficModule_PostScene.
    inline void InputBuffer_PostScene::SetCrashTrafficOutputInterface(
            const InputBuffer_PostScene::CrashTrafficOutputInterface* lpInterface)
    {
        // mCrashTrafficOutputInterface is the first buffer member (X360 places it at this+8, right
        // after the 1-byte IOBuffer status). Pinned so the +8 base of both queues is exact.
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PostScene, mCrashTrafficOutputInterface) == 8),
                      "mCrashTrafficOutputInterface @8");
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 233);

        // The implicit TrafficOutputInterface::operator= (the DWARF type declares none): each queue's
        // EventQueue::operator= (length store + BaseEventQueue::Append, CgsEventQueue.h:194) on the queue's
        // own this (ARTIST 0x827ACE84 `addi r31, r26, 8`, 0x827ACE98 `addi r3, r31, 0x510` before each store).
        mCrashTrafficOutputInterface = *lpInterface;
    }

    inline void InputBuffer_PrePhysics::SetPotentialContactQueue(const PotentialContactQueue* lpPotentialContactQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 282);
        mPotentialContactQueue = *lpPotentialContactQueue;   // EventQueue::operator= (DWARF CgsEventQueue.h:194): Clear + Append
    }

    // X360 0x827A9E98: write-lock; reset the queue then merge the source overlap-pair queue
    // onto it. The X360 stores 0 to miLength (&mOverlapPairsQueue+8) then forwards to
    // BaseEventQueue<OutOverlapPair>::Append (committed instantiation @0x827A6FE8, 24B stride).
    inline void InputBuffer_PrePhysics::SetOverlapPairsQueue(const OverlapPairsQueue* lpOverlapPairsQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 285);
        mOverlapPairsQueue = *lpOverlapPairsQueue;   // EventQueue::operator= (DWARF CgsEventQueue.h:194): Clear + Append
    }

    // X360 0x827A0158: write-lock; copy the 32-byte race-car player-reset interface into the
    // buffer (the X360 does 4 QWORD load/store pairs -> a whole-struct assignment; the struct is
    // 32B: alignas(16) Vector3 mRestPos + bool, padded up).
    inline void InputBuffer_PrePhysics::SetPlayerResetInterface(const RCEntityPlayerResetInterface* lpPlayerResetInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 288);
        mPlayerResetInterface = *lpPlayerResetInterface;
    }

    // X360 0x827A00B0 (asserts BrnTrafficEntityModuleIO.h:262, DWARF :258): read-lock tripwire
    // then `addis r3,this,1 ; addi r3,r3,-0x840` == this + 63424 == &mTrafficToRaceCarInterface_
    // PostScene (the member after the 47,008-byte mTrafficAIInterface at +16416). The tripwire is
    // the standard non-gating one: the console falls through and returns the member either way.
    //
    // Its ONE xref in the image is WorldModule::BridgeTrafficToRaceCar_PrePhysics @0x827A51F0
    // (`bl BrnTraffic__BrnTrafficIO__O` at 0x827A5258, whose r3 goes straight into
    // RaceCarEntityModuleIO::InputBuffer_PrePhysics::SetTrafficToRaceCarInterface_PostScene) --
    // i.e. this getter WAS the last unresolved external keeping that bridge's home TU,
    // World/Bridges/WorldBridgeEntityModulesToEntityModules.cpp, off the build list.
    inline const OutputBuffer_PostScene::TrafficToRaceCarInterface_PostScene*
    OutputBuffer_PostScene::GetTrafficToRaceCarInterface_PostScene() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 262);
        return &mTrafficToRaceCarInterface_PostScene;
    }

    // X360 0x827A0420 (:313): read-lock; return &mVehicleEffectsInterface (this + 142192).
    inline const OutputBuffer_PrePhysics::VehicleEffectsInputInterface* OutputBuffer_PrePhysics::GetVehicleEffectsInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 317);
        return &mVehicleEffectsInterface;
    }
}}


namespace BrnTraffic { namespace BrnTrafficIO {
    // ARTIST 827BB138: write-lock assertion followed by the named queue address.
    inline InputBuffer_Dispatch::SceneResultQueue* InputBuffer_Dispatch::GetSceneResultQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 486);
        return &mSceneResultQueue;
    }

    // X360 0x827A0EC0 (asm-line :483) -- write-lock; set the dispatch frame (console word @this+0x8014).
    inline void InputBuffer_Dispatch::SetDispatchFrame(CgsGraphics::DispatchFrame* lpDispatchFrame)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 483);
        mpDispatchFrame = lpDispatchFrame;
    }

    // X360 0x827A0F70 (asm-line :489) -- write-lock; set the blobby-shadow buffer (console word @this+0x8018).
    inline void InputBuffer_Dispatch::SetBlobbyShadowBuffer(
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBlobbyShadowBuffer)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 489);
        mpBlobbyShadowBuffer = lpBlobbyShadowBuffer;
    }

    // X360 0x827A1020 (asm-line :492) -- write-lock; set the corona-submission interface (console word @this+0x801C).
    inline void InputBuffer_Dispatch::SetCoronaSubmissionInterface(
        BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 492);
        mpCoronaSubmissionInterface = lpCoronaSubmissionInterface;
    }

    // X360 0x827A10D0 (asm-line :495) -- write-lock; set the shadow map (console word @this+0x8020).
    inline void InputBuffer_Dispatch::SetShadowMap(BrnWorld::ShadowMap* lpShadowMap)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 495);
        mpShadowMap = lpShadowMap;
    }
}}


namespace BrnTraffic { namespace BrnTrafficIO {
    // InputBuffer_PostScene::SetRaceCarToTrafficInterface (:235) -- write-lock tripwire
    // ("Not locked for writing"), then publish the source interface onto the member seat
    // (+12128): Clear+Append on each of the two rival queues, then the flag word and the
    // showtime density scale. Those four stores live in RaceCarToTrafficInterface::operator=,
    // where the queues are members. Producer:
    // WorldModule::BridgeRaceCarModuleToTrafficModule_PostScene.
    inline void InputBuffer_PostScene::SetRaceCarToTrafficInterface(const RaceCarToTrafficInterface* lpRaceCarToTrafficInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 239);
        mRaceCarToTrafficInterface = *lpRaceCarToTrafficInterface;
    }

    // X360 0x827118F8 (:365, IDA truncates the symbol to `BrnTraffic::BrnTraffi`) -- read-lock
    // (`lbz r11,0(this); extrwi 1,27`); return &mDeformationOutputInterfaceForEntityModules
    // (`addi r3, r31, 0x151B0` == 86448). Consumer: TrafficEntityModule::PostPhysicsUpdate
    // @0x8274E898, whose result goes straight into ProcessDeformationData's r4.
    inline const InputBuffer_PostPhysics::DeformationOutputInterfaceForEntityModules*
    InputBuffer_PostPhysics::GetDeformationOutputInterfaceForEntityModules() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_ABS, 365);
        return &mDeformationOutputInterfaceForEntityModules;
    }
}}


namespace BrnTraffic { namespace BrnTrafficIO {
    // X360 0x827A9F50 (:347): write-lock; VehicleOutputInterface::operator= on this+0x10.
    inline void InputBuffer_PostPhysics::SetVehicleOutputInterface(const VehicleOutputInterface* lpVehicleOutputInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 351);
        mVehicleOutputInterface = *lpVehicleOutputInterface;
    }

    // X360 0x827AA000 (:353): write-lock; VehicleManagerOutputInterface::operator= on this+0xEC30.
    inline void InputBuffer_PostPhysics::SetVehicleManagerOutputInterface(const VehicleManagerOutputInterface* lpVehicleManagerOutputInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 357);
        mVehicleManagerOutputInterface = *lpVehicleManagerOutputInterface;
    }

    // X360 0x827A06C0 (:359): write-lock; XMemCpy(this+0x128C0, src, 0x28F0 == 10480) reversed
    // into RCEntityActiveRaceCarOutputInterface::operator=.
    inline void InputBuffer_PostPhysics::SetActiveRaceCarOutputInterface(const ActiveRaceCarOutputInterface* lpActiveRaceCarOutputInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 363);
        mActiveRaceCarOutputInterface = *lpActiveRaceCarOutputInterface;
    }

    // X360 0x827AA0B8 (:362): write-lock; DeformationOutputInterfaceForEntityModules::operator= on this+0x151B0.
    inline void InputBuffer_PostPhysics::SetDeformationOutputInterfaceForEntityModules(const DeformationOutputInterfaceForEntityModules* lpDeformationOutputInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 366);
        mDeformationOutputInterfaceForEntityModules = *lpDeformationOutputInterface;
    }

    // X360 0x827A0778 (:366): write-lock; single-word store of the source into mContactSpyInterface
    // (this+0x19EF0). ContactSpyInterface is a 4-byte type, so the store is the whole memberwise copy.
    inline void InputBuffer_PostPhysics::SetContactSpyInterface(const ContactSpyInterface* lpContactSpyInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNTRAFFICENTITYMODULEIO_H_REL, 370);
        mContactSpyInterface = *lpContactSpyInterface;
    }
}}
