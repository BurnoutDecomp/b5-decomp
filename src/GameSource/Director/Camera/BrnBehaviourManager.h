#include "GameSource/Director/Camera/Utils/BrnTempBoostResponder.h"
#include "GameSource/Director/Camera/Utils/BrnSpeedResponder.h"
#include "GameSource/Director/SharedIO/BrnDirectorControllerInfo.h"
#ifndef GAMESOURCE_DIRECTOR_CAMERA_BRN_BEHAVIOUR_MANAGER_H
#define GAMESOURCE_DIRECTOR_CAMERA_BRN_BEHAVIOUR_MANAGER_H
#define CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE "..\\..\\..\\GameSource\\Director/Camera/BrnBehaviourManager.h"
#include "types.hpp"
#include <cstddef>                                                   // offsetof (_BehaviourManagerAssertLayout)
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT (BehaviourHandle::Prepare)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"          // ARTIST assert locations
#include "GameShared/GameClasses/Containers/CgsArray.h"              // Array<T,N>
#include "GameShared/GameClasses/Containers/CgsBitArray.h"           // CgsContainers::BitArray<N>
#include "GameShared/GameClasses/Containers/CgsObjectPool.h"         // CgsContainers::ObjectPool<T,N,TIndex>
#include "GameSource/Director/Utils/BrnAbstractPool.h"               // BrnDirector::AbstractPool<>, AbstractPoolVoidHandle
#include "GameSource/Director/Camera/Camera.h"                       // BrnDirector::Camera::Camera (mCamera, by value)
// ARTIST's director and ICE tables run K_TRIANGLE_NORMAL_TOLERANCE right after KVF_GRAVITY (0x82CD007C / 0x82CD0080, 0x82CD10BC / 0x82CD10C0).
// They follow the camera headers: both units' .rdata has KF_ASPECTRATIO_WIDESCREEN and the two slow motion factors
// (0x82001774..0x8200177C, 0x8207A950..0x8207A958) before krMPS2MPH (Wheel.h, 0x82001780, 0x8207A95C).
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"
#include "GameSource/Director/Camera/BrnCameraValidityAccount.h"     // ValidityAccount (per-frame mask reset)
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"       // BehaviourHelperIndex
#include "GameSource/Director/Camera/BrnBehaviourParameterBank.h"    // Camera::BehaviourParameterBank (:325, by value)
#include "GameSource/Director/Camera/Behaviours/Behaviour.h"         // Camera::Behaviour -- the pooled objects'
                                                                     //   BASE: every helper dispatch goes
                                                                     //   through its vtable
#include "GameSource/Director/Camera/Utils/BrnCameraTweaker.h"       // Utils::Tweaker (TweakerHelper::mTweaker)
// ARTIST's ICE unity holds the traffic constants this header brings (0x82CD10C0..0x82CD111C).
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"

// Camera behaviour pools, handles and frame dispatch. ARTIST controls behavior
// and native layout; DecFIGS supplies member names and declaration shape.
// The two storage pools are AbstractPool<250,8,Vector4> and <100,20,Vector4>.
// Native pool sizes and offsets are checked below. Remaining member ordering
// checks do not certify the complete manager layout.

namespace BrnDirector
{
// Forward declarations -- referenced only in pointer/reference positions in the
// declaration-only method set, so no include of their (heavy) homes is needed here.
class ArbitratorState;                 // CheckNoBehavioursAreAllocatedByState / debug owner
class Moment;                          // BehaviourHelper debug owner
class DirectorResourceManager;         // Prepare/Set/GetDirectorResourceManager
struct DebugPrinter;                   // Update/SceneQuery debug printer arg
class DebugComponent;                  // the director debug page (friend of BehaviourManager)
// (BehaviourSharedInfo / BehaviourSharedPrepareReleaseInfo now come from the canonical
//  Camera/Behaviours/Behaviour.h included above -- they live in BrnDirector::Camera, not
//  BrnDirector, so the old BrnDirector-scope forward declaration here was a DIFFERENT
//  type that could never have bound to the real one.)
// ControllerInfo is shared with DirectorIO.                 // UpdateAllBehaviours arg
// (CollisionPolicySharedInfo is BrnDirector::CAMERA::CollisionPolicySharedInfo -- DWARF
//  BrnCollisionPolicy.h:54 -- and is forward-declared in that namespace below. The BrnDirector-scope
//  declaration that stood here named a different, never-defined type; retired 2026-09-25.)

namespace Camera
{
    // The per-frame block the scene-query pair takes (BrnCollisionPolicy.h is its home).
    struct CollisionPolicySharedInfo;

    // Forward declarations of the manager + its lock interface, named in method signatures
    // (by ptr/ref) of the helper types declared just below.
    class BehaviourManager;
    class BehaviourControllerLockInterface;
    class BehaviourParameterBank;   // the per-named-behaviour parameter bank (own slice header)

    // ------------------------------------------------------------------------
    // Complete declaration is in Behaviours/BrnBehaviourInterpolate.h.
    class BehaviourInterpolate;

    // ------------------------------------------------------------------------
    // Original pool selected by each ARTIST template instantiation. Used below
    // to check that reconstructed types still fit the same native size class.
    class  BehaviourAftertouchCam;
    class  BehaviourAftertouchCrash;
    class  BehaviourBystanderCam;
    class  BehaviourDebugFlyWorld;
    class  BehaviourDebugOrbitPlayer;
    class  BehaviourFailsafe;
    class  BehaviourFixedCam;
    class  BehaviourGameplayBumper;
    class  BehaviourGameplayExternal;
    class  BehaviourGyroCam;
    class  BehaviourHeliCam;
    class  BehaviourIceAnim;
    class  BehaviourLooseAttachment;
    struct BehaviourPassengerCam;
    class  BehaviourRenderMetrics;
    class  BehaviourRig;
    class  BehaviourRoadRunner;
    class  BehaviourRotateAboutVehicle;
    class  BehaviourSpirallingDeathcam;

    enum EBehaviourPool
    {
        E_BEHAVIOUR_POOL_SMALL,   // BehaviourManager::mSmallBehaviourPool (console AbstractPool<100,20,Vector4>)
        E_BEHAVIOUR_POOL_LARGE    // BehaviourManager::mLargeBehaviourPool (console AbstractPool<250,8,Vector4>)
    };

    template <typename TBehaviour> struct ConsoleBehaviourPool;

    //                                                                                                          AllocateBehaviour<>  AllocateVoid<>
    template <> struct ConsoleBehaviourPool<BehaviourFailsafe>           { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_LARGE; };  // @0x82259100  @0x82253C08
    template <> struct ConsoleBehaviourPool<BehaviourGameplayBumper>     { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_LARGE; };  // @0x82253250  @0x8224BAB8
    template <> struct ConsoleBehaviourPool<BehaviourGameplayExternal>   { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_LARGE; };  // @0x82258E28  @0x82253820
    template <> struct ConsoleBehaviourPool<BehaviourIceAnim>            { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_LARGE; };  // @0x82263428  @0x82259710
    template <> struct ConsoleBehaviourPool<BehaviourAftertouchCam>      { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82263370  @0x82259608
    template <> struct ConsoleBehaviourPool<BehaviourAftertouchCrash>    { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82258ED8  @0x82253920
    template <> struct ConsoleBehaviourPool<BehaviourBystanderCam>       { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82259048  @0x82253B10
    template <> struct ConsoleBehaviourPool<BehaviourDebugFlyWorld>      { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82230690  @0x82214750
    template <> struct ConsoleBehaviourPool<BehaviourDebugOrbitPlayer>   { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x822305D8  @0x82214668
    template <> struct ConsoleBehaviourPool<BehaviourFixedCam>           { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82259268  @0x82253E10
    template <> struct ConsoleBehaviourPool<BehaviourGyroCam>            { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x822634D8  @0x822597F8
    template <> struct ConsoleBehaviourPool<BehaviourHeliCam>            { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82230748  @0x82214838
    template <> struct ConsoleBehaviourPool<BehaviourInterpolate>        { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82258D70  @0x82253728
    template <> struct ConsoleBehaviourPool<BehaviourLooseAttachment>    { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x822591B0  @0x82253D18
    template <> struct ConsoleBehaviourPool<BehaviourPassengerCam>       { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82230800  @0x82214920
    template <> struct ConsoleBehaviourPool<BehaviourRenderMetrics>      { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x8224B770  @0x82230A80
    template <> struct ConsoleBehaviourPool<BehaviourRig>                { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82258F90  @0x82253A18
    template <> struct ConsoleBehaviourPool<BehaviourRoadRunner>         { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x8224B6B8  @0x82230998
    template <> struct ConsoleBehaviourPool<BehaviourRotateAboutVehicle> { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x82259320  @0x82253F08
    template <> struct ConsoleBehaviourPool<BehaviourSpirallingDeathcam> { static const EBehaviourPool KE_POOL = E_BEHAVIOUR_POOL_SMALL; };  // @0x822593D8  @0x82254000

    // BehaviourHandle<TBehaviour> is DEFINED below BehaviourManager (it names the manager's
    // nested HelperPool / BehaviourHelper by value). Forward-declared here so the manager's
    // own signatures can take it by reference.
    template <typename TBehaviour> class BehaviourHandle;

    // ------------------------------------------------------------------------
    // BehaviourManager -- the owner of all live camera behaviours and the per-state
    // allocation book-keeping. Full layout from the DWARF (members reconstructed verbatim;
    // see file header). All methods DECLARATION-ONLY.
    // ------------------------------------------------------------------------
    class BehaviourManager
    {
    public:
        // --- nested helper structs (DWARF BrnBehaviourManager.h:241 / :353) -----------

        // One live-behaviour slot held in the manager's ObjectPool. DWARF member shape
        // (BrnBehaviourManager.h:309..:313): the type-erased pool handle, the slot's camera
        // (by value), and the two debug owners.
        struct BehaviourHelper
        {
            // -- methods (DWARF BrnBehaviourManager.h:254..:304) -- DECLARATION-ONLY --
            bool                          Prepare(AbstractPoolVoidHandle lHandle);
            bool                          Update(const BehaviourSharedInfo& lrSharedInfo);
            bool                          PostCollisionUpdate(const BehaviourSharedInfo& lrSharedInfo);
            bool                          Release();
            void                          GenerateSceneQueries(const CollisionPolicySharedInfo& lrSharedInfo);
            void                          ProcessSceneQueryResults(const CollisionPolicySharedInfo& lrSharedInfo);
            // DWARF h:286/290, defined in the class: ARTIST has no out-of-line body and stores
            // straight into +0x170/+0x174 (NewBehaviour<BehaviourRig> 0x82260F60, 0x82260F98).
            void                          SetDebugArbitratorStateOwner(const ArbitratorState* lpOwner) { mpDebugArbitratorStateOwner = lpOwner; }
            void                          SetMomentOwner(const Moment* lpOwner) { mpDebugMomentOwner = lpOwner; }
            const ArbitratorState*        GetDebugArbitratorStateOwner() const { return mpDebugArbitratorStateOwner; }
            const Moment*                 GetDebugMomentOwner() const { return mpDebugMomentOwner; }
            const Camera&                 GetCamera() const { return mCamera; }
            Camera&                       GetCamera()       { return mCamera; }

            // The pooled behaviour this slot owns. X360: every dispatch site loads the
            // helper's FIRST word (`lwz r3, 0(helper)`) -- that word is
            // mBehaviourPoolHandle.mpObject, the AbstractPool slot the behaviour was
            // constructed into. Named so no consumer reads the helper head as a pointer.
            Behaviour*                    GetBehaviour()       { return static_cast<Behaviour*>(mBehaviourPoolHandle.Get()); }
            const Behaviour*              GetBehaviour() const { return static_cast<const Behaviour*>(mBehaviourPoolHandle.Get()); }

            // The type-erased pool handle itself (ReleaseBehaviours hands the slot back
            // through it).
            AbstractPoolVoidHandle&       GetPoolHandle()      { return mBehaviourPoolHandle; }

            s32                           GetBehaviourSize() const;
            const char*                   GetDebugFullName(char lacFullNameOut[64]) const;

            // -- layout (DWARF BrnBehaviourManager.h:309..:313) --
            AbstractPoolVoidHandle mBehaviourPoolHandle;          // +0x00  type-erased pool handle (0x10)
            Camera                 mCamera;                       // the slot's camera (by value)
            const ArbitratorState* mpDebugArbitratorStateOwner;   // debug: owning arbitrator state
            const Moment*          mpDebugMomentOwner;            // debug: owning moment
        };

        // The 28-slot live-behaviour pool type. Named because a BehaviourHandle stores a
        // POINTER to its owning manager's pool (see BehaviourHandle::mpHelperPool).
        typedef CgsContainers::ObjectPool<BehaviourHelper, 28, BehaviourHelperIndex> HelperPool;

        // The number of behaviour slots (the bound every BitArray<28> / Array<...,28> and
        // every CgsBitArray.h:203 index assert in this class uses).
        enum { KI_MAX_BEHAVIOURS = 28 };

        // The two behaviour-storage pools (DWARF :322 / :323). Console types, from the mangled
        // AllocateVoid siblings: AbstractPool<250,8,Vector4> (?$AbstractPool@$0PK@$07..., eight
        // 4000-byte slots) and AbstractPool<100,20,Vector4> (?$AbstractPool@$0GE@$0BE@..., twenty
        // 1600-byte slots); BehaviourManager::Prepare @0x8223DBE0 refills 8 and 20. The SLOT COUNTS
        // are behaviour and are the console's.
        //
        static const u32 KU_LARGE_BEHAVIOUR_POOL_UNITS         = 250u;
        static const u32 KU_LARGE_BEHAVIOUR_POOL_SLOTS         = 8u;
        static const u32 KU_SMALL_BEHAVIOUR_POOL_UNITS         = 100u;
        static const u32 KU_SMALL_BEHAVIOUR_POOL_SLOTS         = 20u;

        typedef BrnDirector::AbstractPool<KU_LARGE_BEHAVIOUR_POOL_UNITS, KU_LARGE_BEHAVIOUR_POOL_SLOTS,
                                          rw::math::vpu::Vector4> LargeBehaviourPool;
        typedef BrnDirector::AbstractPool<KU_SMALL_BEHAVIOUR_POOL_UNITS, KU_SMALL_BEHAVIOUR_POOL_SLOTS,
                                          rw::math::vpu::Vector4> SmallBehaviourPool;

        // The single attached camera-tweaker slot (DWARF BrnBehaviourManager.h:353..:356).
        struct TweakerHelper
        {
            bool                 mbAttached;            // +0x00  slot occupied
            BehaviourHelperIndex mBehaviourHelperIndex; // the behaviour being tweaked
            Utils::Tweaker       mTweaker;              // the live tweaker the behaviour maps onto
        };

        // --- manager API (DWARF BrnBehaviourManager.h:96..:378) -- DECLARATION-ONLY -----

        void Construct();
        bool Prepare();
        bool Release();
        void Destruct();

        void PrepareBehaviours(const DirectorResourceManager* lpResourceManager);
        void UpdateAllBehaviours(bool lbPaused, BehaviourSharedInfo& lrSharedInfo,
                                 const ControllerInfo& lrControllerInfo, bool lbArg,
                                 DebugPrinter& lrDebugPrinter);
        void GenerateSceneQueries(bool lbPaused, const CollisionPolicySharedInfo& lrSharedInfo,
                                  DebugPrinter& lrDebugPrinter);
        void ProcessSceneQueryResults(bool lbPaused, const CollisionPolicySharedInfo& lrSharedInfo,
                                      DebugPrinter& lrDebugPrinter);
        void PostCollisionUpdateAllBehaviours(bool lbPaused, BehaviourSharedInfo& lrSharedInfo,
                                              const ControllerInfo& lrControllerInfo, bool lbArg,
                                              DebugPrinter& lrDebugPrinter);
        void ReleaseBehaviours();

        const DirectorResourceManager* GetDirectorResourceManager() const { return mpDirectorResourceManager; }
        // Inlined into MainDirector::Construct with its assert (ARTIST 0x8225B510..0x8225B548).
        void SetDirectorResourceManager(const DirectorResourceManager* lpDirectorResourceManager)
        {
            CGS_ASSERT_AT(lpDirectorResourceManager != 0, "lpDirectorResourceManager != NULL",
                          "..\\..\\..\\GameSource\\Director/Camera/BrnBehaviourManager.h", 168);
            mpDirectorResourceManager = lpDirectorResourceManager;
        }

        // X360-attested debug check that the given state holds no behaviours at release time.
        // The committed arbitrator states call this with `this` (an ArbitratorState*).
        void CheckNoBehavioursAreAllocatedByState(ArbitratorState* lpArbitratorState);
        // Overload used by the ICE / arbitrator slice call sites that pass an opaque owner
        // (the manager only uses it as an owner key). Kept so existing `CheckNo...(this)`
        // call sites that pass a non-ArbitratorState `this` still resolve.
        void CheckNoBehavioursAreAllocatedByState(const void* lpState);

        void DetachAllTweakers();
        // DWARF BrnBehaviourManager.h:185 declares it in the header and no .cpp dump holds a body; ARTIST has no
        // out-of-line copy and expands it in CameraReference::GetCamera (0x8223EBC0..0x8223EBD8: the pool address,
        // the out-of-line ObjectPool operator[], the slot's camera at +0x10).
        const Camera& GetCameraFromBehaviour(BehaviourHelperIndex lBehaviourHelperIndex) const
        {
            return mBehaviourHelperPool[lBehaviourHelperIndex].GetCamera();
        }

        // The per-handle manager-side hold book-keeping. X360-attested:
        //   SetBehaviourUsedByHandle   @0x8224B054 (from BehaviourHandle::Prepare)
        //   UnSetBehaviourUsedByHandle @0x822194B0 (from the arbitrator states' Release)
        // DWARF h:217 / h:220 take the BehaviourHelperIndex by value (ARTIST uses r4 as the
        // index directly); the arbitrator states' u32 allocation keys convert through its
        // int32_t constructor.
        void SetBehaviourUsedByHandle(BehaviourHelperIndex lBehaviourHelperIndex);
        void UnSetBehaviourUsedByHandle(BehaviourHelperIndex lBehaviourHelperIndex);

        // The per-named-behaviour parameter bank (the DWARF :325 mBehaviourParameterBank
        // sub-object, X360 manager +0x12530). X360-attested consumers:
        // SharedCameraContainer::Prepare @0x82263D50 and ArbStateRoaming::Update
        // @0x82264518 (both addis/addi manager+0x12530 then fixed offsets into the bank).
        // ⭐ BODIED 2026-08-02: the bank's two gameplay-camera blocks + the latched car key
        // are homed (BrnBehaviourParameterBank.h), so the member below is the real type and
        // this returns it. The rest of the bank is still un-modelled -- see that header.
        const BehaviourParameterBank& GetBehaviourParameterBank() const { return mBehaviourParameterBank; }
        // The write-side overload the main director's attribute pump seeds through
        // (ProcessNewVehicleEvents / UpdateAttribSys). FLAG: the non-const spelling is ours;
        // the console reaches the same storage by inlined displacement off the DIRECTOR.
        BehaviourParameterBank&       GetBehaviourParameterBank()       { return mBehaviourParameterBank; }

        // The director records these three values in ARTIST 0x822754B4..0x82275518.
        const Utils::TempCameraBoostResponder& GetTempCameraBoostResponder() const { return mTempCameraBoostResponder; }
        const Utils::SpeedResponder& GetSpeedResponder() const { return mSpeedResponder; }
        f32 GetLastHandbrakeTime() const { return mfLastHandbrakeTime; }

        void LockBehaviourForInterpolation(BehaviourHelperIndex lFrom, BehaviourHelperIndex lTo);
        void UnlockBehaviourForInterpolation(BehaviourHelperIndex lFrom, BehaviourHelperIndex lTo);
        void SetBehaviourUpdatesDuringPause(BehaviourHelperIndex lHelper, bool lbUpdatesDuringPause);
        void SetupBehaviourControllerLockInterface(BehaviourControllerLockInterface& lrInterface,
                                                   const BehaviourHandle<BehaviourInterpolate>& lrHandle);

        // X360-attested (BrnBehaviourManager.h:517): is the behaviour a handle owns (identified
        // by its allocation key) still queued for its first Prepare. The committed arbitrator
        // states call this with the handle's u32 allocation key.
        bool IsBehaviourWaitingToPrepare(u32 luAllocationKey) const;

        void DebugDumpToTTY() const;

        // --- consumer-driven convenience API (existing committed call sites) ------------
        // These wrap the manager's allocation entry points in the named forms the committed
        // ICE movie-player and arbitrator states already invoke. Bodied in the .cpp.

        // Allocate a fresh BehaviourInterpolate into lrHandle (ICE movie-player blend in/out).
        // The three trailing arguments are NewBehaviour<>'s own {owning arbitrator state,
        // owning moment, debug ref-count limit}; the committed call sites pass {0, 0, 1}.
        void NewBehaviourInterpolate(BehaviourHandle<BehaviourInterpolate>& lrHandle,
                                     void* lpOwningState, const void* lpOwner, s32 liRefLimit);
        // Release the behaviour a handle owns (leaves the handle ready to Clear()).
        void ReleaseBehaviour(BehaviourHandle<BehaviourInterpolate>& lrHandle);
        // Whether a behaviour keeps updating while the game is paused (handle overload).
        void SetBehaviourUpdatesDuringPause(BehaviourHandle<BehaviourInterpolate>& lrHandle,
                                            bool lbUpdatesDuringPause);

        // RETIRED (2026-07-29): `GetBehaviourSlotFromHandle<T>(u32, u32) -> T**` used to sit
        // here as a declaration-only stand-in for a resolution nobody could write. It is now
        // BehaviourHandle::GetHelper() + BehaviourHelper::GetBehaviour(): the console's
        // `BrnDirec(handle[+8], handle[+4])` is an ObjectPool::operator[] on the manager's
        // helper pool, and the `T**` was the helper's FIRST WORD taken by address -- i.e.
        // mBehaviourPoolHandle.mpObject. No pointer-to-pointer fiction is needed.

        // Reserve a slot for a fresh TBehaviour from its behaviour pool and hand back the
        // four-word type-erased pool handle. X360-attested template family
        // (BehaviourManager::AllocateBehaviour<TBehaviour> @0x82263370 and its 19 siblings): each
        // instantiation reads ONE pool -- the many-slot small pool (mSmallBehaviourPool) or one of
        // the few large slots (mLargeBehaviourPool) -- and the pool is the one the console's
        // sibling names, from ConsoleBehaviourPool<TBehaviour> (see the table above the class).
        // Asserts the chosen pool has a free slot (dumping the manager's behaviour table first
        // when exhausted), then returns pool.AllocateVoid<TBehaviour>().
        // Out-of-line template body below (needs the pool members complete). The concrete
        // instantiations are emitted by BrnBehaviourManager.cpp (one per behaviour type).
        template <typename TBehaviour>
        const AbstractPoolVoidHandle AllocateBehaviour();

        // Allocate a fresh TBehaviour into lrHandle, owned by lpOwningState. The
        // BrnDirector::Camera::BehaviourManager::NewBehaviour<TBehaviour> family the arbitrator
        // states drive; generic over the handle type so the states' own 5-word BehaviourHandle<>
        // binds as well as this header's interpolator handle. DECLARATION-ONLY.
        // (3rd param: the arbitrator call sites pass 0 there; MomentHitTraffic::Update
        // @0x82271EA0 passes the owning MOMENT pointer in that register (r6) -- typed
        // const void* so both shapes bind to the one X360 symbol family.)
        template <typename TBehaviour, typename THandle>
        void NewBehaviour(THandle& lrHandle, void* lpOwningState, const void* lpOwner, s32 liArgB);

        // ⭐ THE BODIED OVERLOAD (X360 BehaviourManager::NewBehaviour<TBehaviour> --
        // @0x822580F8 for BehaviourRoadRunner and its 15 byte-identical siblings). Selected by
        // overload resolution whenever the handle is the SHARED BehaviourHandle<TBehaviour>
        // above; the generic THandle form (declaration-only, unchanged) still binds the
        // arbitrator states' own nested five-word handle copies, so nothing regresses.
        // Body out-of-line below, where BehaviourHelper / the pools are complete.
        template <typename TBehaviour>
        void NewBehaviour(BehaviourHandle<TBehaviour>& lrHandle, void* lpOwningState,
                          const void* lpOwner, s32 liRefLimit);

        // BrnDirector::Camera::BehaviourManager::NewBehaviour @0x82267418 (DWARF BrnBehaviourManager.cpp:619):
        // the ATTRIBUTE-driven factory, a plain member (the symbol carries no template arguments). r3 =
        // manager, r4 = lParametersRef (the shot's RefSpec), r5 = lpHandle, r6 = lpDebugStateOwner,
        // r7 = lpDebugMomentOwner, r8 = liRefLimit. The RefSpec's class key picks the behaviour the helper
        // allocates (aftertouchcam / iceanim / proceduralshot); body in
        // BrnBehaviourManager_NewBehaviourFromShot.cpp. Callers: ArbStateDriveThru::Prepare @0x8226E938,
        // MomentHardStop::Update @0x82271438.
        void NewBehaviour(const Attrib::RefSpec& lParametersRef, BehaviourHandle<Behaviour>* lpHandle,
                          const ArbitratorState* lpDebugStateOwner, const Moment* lpDebugMomentOwner,
                          s32 liRefLimit);

    private:
        void RefCountLogDump(const BehaviourHelperIndex& lrHelper) const;
        void AttachTweaker(BehaviourHelperIndex lHelper);
        void DetachTweaker(BehaviourHelperIndex lHelper);

    private:
        // ===== LAYOUT (DWARF BrnBehaviourManager.h:322..:369, reconstructed verbatim) =====
        // Original declared order, with recovered component types.

        // +console 0x0 / 0x7D40  the two behaviour-storage pools (DWARF :322 / :323; the types and
        // capacities are defined by the native constants above).
        LargeBehaviourPool mLargeBehaviourPool;                                            // :322
        SmallBehaviourPool mSmallBehaviourPool;                                            // :323

        // +console 0xFAB0 (64176)  the live-behaviour helper pool (DWARF :324).
        HelperPool mBehaviourHelperPool;                                                   // :324

        // ⭐ RETYPED 2026-08-02 (camera parameter-chain wave) from OpaqueSub<0> to the real
        // BrnDirector::Camera::BehaviourParameterBank (DWARF :325). The bank now carries its
        // two gameplay-camera Parameters blocks + the latched car attribs key -- the three
        // slots the whole chase/bumper camera chain turns on, and its record holds all 48
        // named blocks; see BrnBehaviourParameterBank.h. The other FLAGGED
        // OpaqueSub<> members in this class are untouched.
        BehaviourParameterBank mBehaviourParameterBank;                                    // :325

        // The four 28-bit book-keeping sets (DWARF :327..:331). The X360 indexes these as
        // 64-bit fields (CgsBitArray.h:203 assert) -- one u64 field per BitArray<28>.
        CgsContainers::BitArray<28u> mBehaviourNeedsPreparingFlags;                        // :327
        CgsContainers::BitArray<28u> mBehaviourNeedsReleasingFlags;                        // :328
        CgsContainers::BitArray<28u> mBehaviourUpdateDuringPauseFlags;                     // :329
        CgsContainers::BitArray<28u> mBehaviourUsedByHandleFlags;                          // :331

        // Per-behaviour reference counts + the debug ref-count audit log (DWARF :333..:338).
        CgsContainers::Array<s32, 28u> mBehaviourRefCounts;                                // :333
        CgsContainers::Array<CgsContainers::Array<BehaviourHelperIndex, 28u>, 28u>
                                       mDebugBehaviourRefCountIndexLog;                     // :337
        CgsContainers::Array<s32, 28u> mDebugBehaviourRefCountLimits;                       // :338

        // Camera responders and rotation state (DecFIGS :346..:350).
        Utils::TempCameraBoostResponder mTempCameraBoostResponder;                                            // :346
        Utils::SpeedResponder mSpeedResponder;                                                      // :347
        Utils::Camera2DRotationController mRotationController;          // Camera2DRotationController             // :349
        Utils::CameraSphericalRotationController mSphericalRotationController; // CameraSphericalRotationController      // :350

        // The single attached-tweaker slot (DWARF :359).
        TweakerHelper mTweakerHelper;                                                      // :359

        // +console 0x16348 (90952), count word +0x16458 (91064)  the active helper-index table
        // (DWARF :362). This array drives every iterate-all-behaviours loop in the asm.
        CgsContainers::Array<BehaviourHelperIndex, 28u> mBehaviourHelperIndexArray;        // :362

        const DirectorResourceManager* mpDirectorResourceManager;                          // :364
        f32                            mfLastHandbrakeTime;                                // :366
        bool                           mbDebugDisplayAllCameras;                           // :369

        // Out-of-line template body access.
        template <typename> friend class BehaviourHandle;
        friend void _BehaviourManagerAssertLayout();

        // The director debug page registers mbDebugDisplayAllCameras.
        friend class BrnDirector::DebugComponent;
    };

    // ------------------------------------------------------------------------
    // BehaviourHandle<TBehaviour> -- a typed handle to a behaviour owned by a
    // BehaviourManager. Five-word layout pinned from the X360 BehaviourHandle::Prepare
    // @0x8224AFF0 / ::Release @0x8222DD00 asm: mbAllocated(+0x00), mBehaviourHelperIndex(+0x04),
    // mpHelperPool(+0x08), mpManager(+0x0C), mpBehaviour(+0x10). The arbitrator/moment
    // states inline-duplicate this same five-word layout as their own nested types
    // (BrnArbStateRankUp.h etc.); those nested copies are distinct types, left untouched.
    //
    // ⭐ THE +0x08 WORD IS NOW IDENTIFIED, and it was BUG CLASS (a) -- a 4-byte serialized
    // slot holding a POINTER. NewBehaviour<BehaviourRoadRunner> @0x822580F8 calls the
    // handle's Prepare as
    //     Prepare(r4 = lHelperID, r5 = manager + 64176, r6 = manager)
    // where `manager + 64176` is &mBehaviourHelperPool, and every later resolution is
    //     BrnDirec( handle[+0x08], handle[+0x04] )   == mBehaviourHelperPool[lHelperID]
    // i.e. an ObjectPool::operator[] with the pool taken from the handle. So +0x04 is the
    // BehaviourHelperIndex (the manager APIs' "allocation key" IS the helper index) and
    // +0x08 is the owning pool POINTER. Modelled as a real typed pointer here -- on x64 a
    // u32 would have truncated it.
    // ------------------------------------------------------------------------
    template <typename TBehaviour>
    class BehaviourHandle
    {
    public:
        // No constructor: DWARF BrnBehaviourManager.h:389.. declares none (Construct() at :513
        // initialises), and ARTIST's in-place construction of a moment that owns a handle
        // stores only the moment's vtable (AllocateVoid<MomentBystanderSeesAction> 0x8222E970).

        bool IsAllocated() const { return mbAllocated; }
        BehaviourManager* GetManager() const { return mpManager; }
        // No GetBehaviour(): DWARF BrnBehaviourManager.h:389.. gives the handle only Get() (:574) and Get() const
        // (:585), both resolving through the helper pool; mpBehaviour has no accessor.

        // Allocate this handle onto a freshly-reserved behaviour. X360-attested
        // (BehaviourHandle::Prepare @0x8224AFF0). Always returns true. Body out-of-line below
        // (needs BehaviourManager complete).
        bool Prepare(BehaviourHelperIndex lHelperIndex,
                     BehaviourManager::HelperPool* lpHelperPool,
                     BehaviourManager* lpManager);

        // The pool slot this handle names. X360 `BrnDirec(handle[+8], handle[+4])`.
        BehaviourManager::BehaviourHelper& GetHelper() const;
        TBehaviour* Get();
        // DWARF BrnBehaviourManager.h:585 (X360 line 600): the const overload resolves through the
        // helper pool too (InterpolaterHelper::HasFinished 0x822086F4 `bl ObjectPool::operator[]`).
        const TBehaviour* Get() const;

        // Drop the manager-side hold and clear the handle. X360-attested
        // (BehaviourHandle::Release @0x8222DD00). Always returns true. Body out-of-line below.
        bool Release();

        // Is the behaviour this handle owns still queued for its first Prepare. X360-attested:
        // every BehaviourHandle<TBehaviour>::IsBehaviourWaitingToPrepare() instantiation is byte-identical
        //   BrnDirector::Camera::BehaviourGyroCam   @0x82212510
        //   BrnDirector::Camera::BehaviourIceAnim   @0x822128A0
        //   BrnDirector::Camera::BehaviourInterpo   @0x82212150
        //   BrnDirector::Camera::BehaviourLooseAt   @0x82212A68
        //   BrnDirector::Camera::BehaviourRoadRun   @0x82212AC8
        //   BrnDirector::Camera::BehaviourRotateA   @0x82212B98
        // (the truncated symbols collapse the per-behaviour-type instantiations of this one
        // template member). Asserts the handle is allocated, then forwards the handle's
        // allocation key to the manager. Body out-of-line below (needs BehaviourManager complete).
        bool IsBehaviourWaitingToPrepare() const;

        // The boolean negation of IsBehaviourWaitingToPrepare() -- "has the behaviour finished waiting and
        // is it ready to Prepare". X360-attested BrnDirector::Camera::BehaviourAfterto @0x8222D0E8
        // (the `IsBehaviourWaitingToPrepare(...) == 0` tail). Body out-of-line below.
        bool IsBehaviourPrepared() const;

        // Camera embedded in the allocated behaviour's helper pool slot.
        // DecFIGS BrnBehaviourManager.h:596 names the const reference accessor.
        const Camera& GetCamera() const;

        // DWARF BrnBehaviourManager.h:513 Construct(). Every inlined ARTIST copy stores
        // mbIsAllocated, then +0x10, +0x0C, +0x08, +0x04 (MomentTumbling::Construct
        // 0x8225ED70..0x8225ED80), the order written here.
        void Construct()
        {
            mbAllocated           = false;
            mpBehaviour           = 0;
            mpManager             = 0;
            mpHelperPool          = 0;
            mBehaviourHelperIndex = 0;
        }

        // ADDITIVE GROW (SharedCameraContainer::GetGameplayCameraHelperIndex @0x82219718):
        // the manager-facing BehaviourHelperIndex this handle passes to the manager's
        // BehaviourHelperIndex-taking APIs. X360-attested: the de-inlined per-type accessors
        // (sub_822122F0 / sub_822124A0) assert the handle is allocated then return its +0x04
        // word -- the same word the committed call sites hand to SetBehaviourUpdatesDuringPause
        // / IsBehaviourWaitingToPrepare (see the key-vs-index naming FLAG on those manager
        // members: the DWARF types this word as a BehaviourHelperIndex).
        BehaviourHelperIndex GetBehaviourHelperIndex() const
        {
            CGS_ASSERT_AT(mbAllocated, "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 643);
            return mBehaviourHelperIndex;
        }

        // ADDITIVE GROW (SharedCameraContainer::Prepare @0x82263D50): whether the owned
        // behaviour keeps updating while the game is paused. X360-attested handle-level
        // wrapper (BrnBehaviourManager.h:676): assert the handle is allocated ("IsAllocated()",
        // line 676), then forward the handle's +0x04 word to the manager's
        // SetBehaviourUpdatesDuringPause. Body out-of-line below (needs BehaviourManager
        // complete).
        void SetUpdatesDuringPause(bool lbUpdatesDuringPause);

        // DWARF BrnBehaviourManager.h:640 / :651 (X360 asserts at :654 / :665): record the
        // owning arbitrator state / moment on this handle's helper slot. Inlined into every
        // NewBehaviour<T> (e.g. 0x82260F50..0x82260F98: IsAllocated, operator[], one store).
        void SetDebugArbitratorStateOwner(const ArbitratorState* lpOwner)
        {
            CGS_ASSERT_AT(IsAllocated(), "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 654);
            GetHelper().SetDebugArbitratorStateOwner(lpOwner);
        }

        void SetDebugMomentOwner(const Moment* lpOwner)
        {
            CGS_ASSERT_AT(IsAllocated(), "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 665);
            GetHelper().SetMomentOwner(lpOwner);
        }

        // ADDITIVE GROW (the BehaviourHandle<BehaviourRig> instantiation TU): attach /
        // detach the manager's authoring tweaker to the behaviour this handle owns.
        // X360-attested handle-level wrappers (BrnBehaviourManager.h:623 / :633 --
        // BehaviourHandle<BehaviourRig>::AttachTweaker @0x82212608, DetachTweaker
        // @0x82212668): assert allocated, then forward the +0x04 word to the manager.
        // The X360 calls the manager's AttachTweaker out-of-line but INLINES
        // DetachTweaker's internals (the mTweakerHelper current-index compare @+0x158E4
        // + lock-byte clear @+0x158E0 + helper-pool (+0xFAB0) slot flag-byte clear at
        // slot +0xA) -- expressed here as the declared manager call. Bodies out-of-line
        // below (need BehaviourManager complete).
        void AttachTweaker();
        void DetachTweaker();

    private:
        bool                          mbAllocated;     // +0x00  owns a behaviour
        BehaviourHelperIndex          mBehaviourHelperIndex; // +0x04  the allocated slot
        BehaviourManager::HelperPool* mpHelperPool;    // +0x08  the owning manager's helper pool
        BehaviourManager*             mpManager;       // +0x0C  owning manager
        TBehaviour*                   mpBehaviour;     // +0x10  resolved behaviour

        friend class BehaviourManager;
    };

    // ------------------------------------------------------------------------
    // ARTIST instantiations select one native pool by object size. The compiler
    // folds this constant branch; the evidence table checks reconstructed sizes.
    //
    // DWARF BrnBehaviourManager.h:1115 `const AbstractPoolVoidHandle AllocateBehaviour<T>()`
    // with the local lVoidHandle (:1118). ARTIST builds AllocateVoid's result in a stack
    // temporary and copies its four words into the returned handle
    // (AllocateBehaviour<BehaviourHeliCam> 0x822307B4..0x822307D8): the handle is assigned,
    // then returned.
    template <typename TBehaviour>
    inline const AbstractPoolVoidHandle BehaviourManager::AllocateBehaviour()
    {
        CGS_STATIC_ASSERT((sizeof(TBehaviour) <= sizeof(LargeBehaviourPool::Bucket)),
                          "behaviour exceeds the native large bucket");
        CGS_STATIC_ASSERT((ConsoleBehaviourPool<TBehaviour>::KE_POOL ==
            (sizeof(TBehaviour) <= sizeof(SmallBehaviourPool::Bucket)
                ? E_BEHAVIOUR_POOL_SMALL : E_BEHAVIOUR_POOL_LARGE)),
            "behaviour size differs from its ARTIST pool");
        AbstractPoolVoidHandle lVoidHandle;
        if (sizeof(TBehaviour) <= sizeof(SmallBehaviourPool::Bucket))
        {
            if (mSmallBehaviourPool.IsFull())
            {
                DebugDumpToTTY();
                CGS_FAIL_AT("Ran out of slots when trying to allocate a small behaviour", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 1137);
            }
            lVoidHandle = mSmallBehaviourPool.AllocateVoid<TBehaviour>();
        }
        else
        {
            if (mLargeBehaviourPool.IsFull())
            {
                DebugDumpToTTY();
                CGS_FAIL_AT("Ran out of slots when trying to allocate a large behaviour", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 1148);
            }
            lVoidHandle = mLargeBehaviourPool.AllocateVoid<TBehaviour>();
        }
        return lVoidHandle;
    }

    // ------------------------------------------------------------------------
    // BehaviourControllerLockInterface -- the per-behaviour lock interface the manager hands
    // to a behaviour so it can lock/unlock an interpolation pair (DWARF BrnBehaviourManager.h:460).
    //
    // ⭐ THE TWO PUBLIC ACCESSORS ARE BODIED HERE, AS HEADER INLINES (2026-08-01). Neither has
    // a standalone symbol in BURNOUT_X360_ARTIST.XEX and neither carries an assert of its own;
    // every call site expands them in place, so the expansion IS the definition. The one at
    // CameraReference::Prepare @0x82252484 is the whole function:
    //     lwz r5, 0x164(reference)  ; the CameraReference's mBehaviourHelperIndex  -> arg 2
    //     lwz r4, 0(interface)      ; interface +0x00 == mCurrentBehaviourHelper   -> arg 1
    //     lwz r3, 4(interface)      ; interface +0x04 == mpBehaviourManager        -> this
    //     bl  BehaviourManager::LockBehaviourForInterpolation
    // and CameraReference::Release @0x8225252C is the identical shape into Unlock.
    //
    // That expansion pins THREE things at once, none of which were previously attested:
    //   * the two member offsets modelled below (+0x00 helper index, +0x04 manager),
    //   * the ARGUMENT ORDER of the manager's two-argument pair -- the interface's OWN helper
    //     (the behaviour doing the locking) is lFrom, the passed-in helper is lTo; the
    //     manager's assert messages (" is trying to lock ") confirm it from the other side,
    //   * that the manager's pair is what these forward to (there is no third function).
    // ------------------------------------------------------------------------
    class BehaviourControllerLockInterface
    {
    public:
        // The interpolating behaviour (mCurrentBehaviourHelper, stamped by the manager before
        // each dispatch) takes / drops a lock on lHelper's behaviour so the pool cannot recycle
        // it while it is being interpolated from or to.
        void LockBehaviourForInterpolation(BehaviourHelperIndex lHelper) const
        {
            mpBehaviourManager->LockBehaviourForInterpolation(mCurrentBehaviourHelper, lHelper);
        }

        void UnlockBehaviourForInterpolation(BehaviourHelperIndex lHelper) const
        {
            mpBehaviourManager->UnlockBehaviourForInterpolation(mCurrentBehaviourHelper, lHelper);
        }

    private:
        void Construct(BehaviourManager* lpManager);
        void SetBehaviourHelperIndex(BehaviourHelperIndex lHelper);

        BehaviourHelperIndex mCurrentBehaviourHelper;   // +0x00  the helper being locked
        BehaviourManager*    mpBehaviourManager;        // the owning manager

        friend class BehaviourManager;
    };

    // ------------------------------------------------------------------------
    // ⭐ BehaviourManager::NewBehaviour<TBehaviour> @0x822580F8 -- allocate a fresh behaviour
    // into lrHandle and hand it to the pool helper that will drive it.
    //
    // This is the function the whole director camera stack was waiting on: it is the ONLY
    // path by which a Camera::Behaviour ever comes into existence, and it could not be
    // written until the Behaviour base was homed, because it dispatches that base's vtable
    // (through BehaviourHelper::Prepare) and stores the two owners into the helper interior.
    //
    // X360 shape (line numbers are this header's own, quoted by the console's asserts):
    //     lHelperID = mBehaviourHelperPool.AllocateObject();
    //     assert(lHelperID >= 0);                                              // :782
    //     assert(liRefLimit >= 0);                                             // :784
    //     assert(!mBehaviourNeedsPreparingFlags.IsBitSet(lHelperID));          // :786
    //     assert(!mBehaviourUsedByHandleFlags.IsBitSet(lHelperID));            // :788
    //     assert(mBehaviourRefCounts[lHelperID] == 0);                         // :789
    //     mBehaviourNeedsPreparingFlags.SetBit(lHelperID);                     // manager +84656
    //     mBehaviourUpdateDuringPauseFlags.UnSetBit(lHelperID);                // manager +84672
    //     mBehaviourHelperIndexArray.Append(lHelperID);                        // manager +90952
    //     mDebugBehaviourRefCountLimits[lHelperID] = liRefLimit;               // manager +88056
    //     mDebugBehaviourRefCountIndexLog[lHelperID].Clear();                  // count word +112
    //     lrHelper = mBehaviourHelperPool[lHelperID];
    //     assert(lrHelper.Prepare(AllocateBehaviour<BehaviourClass>()));       // :810
    //     lrHandle.Prepare(lHelperID, &mBehaviourHelperPool, this);
    //     assert(lrHandle.IsAllocated());                                      // :654
    //     lrHandle.GetHelper().mpDebugArbitratorStateOwner = lpOwningState;    // helper +0x170
    //     assert(lrHandle.IsAllocated());                                      // :665
    //     lrHandle.GetHelper().mpDebugMomentOwner          = lpOwner;          // helper +0x174
    //
    // The two trailing stores go through a RE-RESOLUTION of the helper from the handle in the
    // console (`BrnDirec(*(a2+8), *(a2+4))`), which is what identified the handle's +0x08 word
    // as the pool pointer. Reproduced with the same shape (GetHelper()) rather than reusing
    // the local reference, so the dependency stays visible.
    //
    // NOTE: the third argument is typed `void*` by the declaration above because the console
    // symbol is shared between the arbitrator states (which pass `this`, an ArbitratorState*)
    // and the moments (which pass 0 there and the Moment* in the fourth slot).
    // ------------------------------------------------------------------------
    template <typename TBehaviour>
    inline void BehaviourManager::NewBehaviour(BehaviourHandle<TBehaviour>& lrHandle,
                                               void* lpOwningState, const void* lpOwner,
                                               s32 liRefLimit)
    {
        const BehaviourHelperIndex lHelperID = mBehaviourHelperPool.AllocateObject();

        CGS_ASSERT_AT(static_cast<s32>(lHelperID) >= 0, "lHelperID >= 0", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 782);
        CGS_ASSERT_AT(liRefLimit >= 0, "liRefLimit >= 0", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 784);
        CGS_ASSERT_AT(!mBehaviourNeedsPreparingFlags.IsBitSet(static_cast<u32>(lHelperID)),
                   "!mBehaviourNeedsPreparingFlags.IsBitSet(lHelperID)", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 786);
        CGS_ASSERT_AT(!mBehaviourNeedsReleasingFlags.IsBitSet(static_cast<u32>(lHelperID)),
                   "!mBehaviourNeedsReleasingFlags.IsBitSet(lHelperID)", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 787);
        CGS_ASSERT_AT(!mBehaviourUsedByHandleFlags.IsBitSet(static_cast<u32>(lHelperID)),
                   "!mBehaviourUsedByHandleFlags.IsBitSet(lHelperID)", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 788);
        CGS_ASSERT_AT(mBehaviourRefCounts[static_cast<u32>(lHelperID)] == 0,
                   "mBehaviourRefCounts[lHelperID] == 0", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 789);

        mBehaviourNeedsPreparingFlags.SetBit(static_cast<u32>(lHelperID));
        mBehaviourUpdateDuringPauseFlags.UnSetBit(static_cast<u32>(lHelperID));

        mBehaviourHelperIndexArray.Append(lHelperID);

        mDebugBehaviourRefCountLimits[static_cast<u32>(lHelperID)]   = liRefLimit;
        mDebugBehaviourRefCountIndexLog[static_cast<u32>(lHelperID)].Clear();

        BehaviourHelper& lrHelper = mBehaviourHelperPool[lHelperID];
        const bool lbHelperPrepared = lrHelper.Prepare(AllocateBehaviour<TBehaviour>());
        CGS_ASSERT_AT(lbHelperPrepared,
                   "lrHelper.Prepare(AllocateBehaviour<BehaviourClass>())", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 810);
        (void)lbHelperPrepared;

        lrHandle.Prepare(lHelperID, &mBehaviourHelperPool, this);

        lrHandle.SetDebugArbitratorStateOwner(static_cast<const ArbitratorState*>(lpOwningState));
        lrHandle.SetDebugMomentOwner(static_cast<const Moment*>(lpOwner));
    }

    // ------------------------------------------------------------------------
    // BehaviourHandle::GetHelper -- the pool slot this handle names. X360
    // `BrnDirec(handle[+0x08], handle[+0x04])` == ObjectPool::operator[] on the manager's
    // helper pool with the handle's helper index.
    // ------------------------------------------------------------------------
    template <typename TBehaviour>
    inline BehaviourManager::BehaviourHelper& BehaviourHandle<TBehaviour>::GetHelper() const
    {
        return (*mpHelperPool)[mBehaviourHelperIndex];
    }

    template <typename TBehaviour>
    inline TBehaviour* BehaviourHandle<TBehaviour>::Get()
    {
        CGS_ASSERT_AT(IsAllocated(), "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 589);
        return static_cast<TBehaviour*>(GetHelper().GetPoolHandle().Get());
    }

    template <typename TBehaviour>
    inline const TBehaviour* BehaviourHandle<TBehaviour>::Get() const
    {
        CGS_ASSERT_AT(IsAllocated(), "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 600);
        return static_cast<const TBehaviour*>(GetHelper().GetPoolHandle().Get());
    }

    // ------------------------------------------------------------------------
    // BehaviourHandle::Prepare @0x8224AFF0 -- bind this handle onto a freshly-reserved
    // behaviour. Defined out-of-line here, where BehaviourManager is complete.
    // ------------------------------------------------------------------------
    template <typename TBehaviour>
    inline bool BehaviourHandle<TBehaviour>::Prepare(BehaviourHelperIndex lHelperIndex,
                                                     BehaviourManager::HelperPool* lpHelperPool,
                                                     BehaviourManager* lpManager)
    {
        if (mbAllocated)
        {
            mpManager->UnSetBehaviourUsedByHandle(mBehaviourHelperIndex);
            mpHelperPool  = 0;
            mpManager     = 0;
            mpBehaviour   = 0;
            mbAllocated   = false;
        }

        mBehaviourHelperIndex = lHelperIndex;
        mpHelperPool          = lpHelperPool;
        mpManager             = lpManager;
        mbAllocated           = true;

        mpManager->SetBehaviourUsedByHandle(mBehaviourHelperIndex);

        CGS_ASSERT_AT(mbAllocated, "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 589);   // the inlined Get()

        // The console's `mpBehaviour = *GetBehaviourSlotFromHandle<T>(pool, index)` -- the
        // dereference is the helper's FIRST word, i.e. the pooled object. Taken from the
        // type-erased pool handle (a plain `void*` on both sides) rather than through the
        // helper's Behaviour* accessor, because most behaviour classes have not been re-based
        // onto the canonical Camera::Behaviour yet (see the NewBehaviour<> instantiation note
        // in the .cpp) and a Behaviour* -> TBehaviour* downcast would not compile for them.
        mpBehaviour = static_cast<TBehaviour*>(GetHelper().GetPoolHandle().Get());
        return true;
    }

    // ------------------------------------------------------------------------
    // BehaviourHandle::Release @0x8222DD00 -- drop the manager-side hold and clear the handle.
    // ------------------------------------------------------------------------
    template <typename TBehaviour>
    inline bool BehaviourHandle<TBehaviour>::Release()
    {
        if (mbAllocated)
        {
            mpManager->UnSetBehaviourUsedByHandle(mBehaviourHelperIndex);
            mpHelperPool  = 0;
            mpManager     = 0;
            mpBehaviour   = 0;
            mbAllocated   = false;
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // BehaviourHandle::SetUpdatesDuringPause (SharedCameraContainer::Prepare @0x82263D50,
    // inlined) -- assert the handle is allocated (BrnBehaviourManager.h:676), then forward
    // the handle's +0x04 word and the flag to the owning manager's
    // SetBehaviourUpdatesDuringPause (X360: lwz r3,0xC(handle); lwz r4,4(handle); li r5,flag).
    // ------------------------------------------------------------------------
    template <typename TBehaviour>
    inline void BehaviourHandle<TBehaviour>::SetUpdatesDuringPause(bool lbUpdatesDuringPause)
    {
        CGS_ASSERT_AT(mbAllocated, "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 676);
        mpManager->SetBehaviourUpdatesDuringPause(mBehaviourHelperIndex, lbUpdatesDuringPause);
    }

    // ------------------------------------------------------------------------
    // BehaviourHandle::AttachTweaker @0x82212608 / DetachTweaker @0x82212668 (the
    // BehaviourHandle<BehaviourRig> instantiation; BrnBehaviourManager.h:623/:633) --
    // assert allocated, then forward the handle's allocation key to the manager's
    // tweaker attach/detach. (The X360 inlines DetachTweaker's manager internals into
    // the handle body; the declared manager call is the named-helper de-opt.)
    // ------------------------------------------------------------------------
    template <typename TBehaviour>
    inline void BehaviourHandle<TBehaviour>::AttachTweaker()
    {
        CGS_ASSERT_AT(mbAllocated, "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 623);
        mpManager->AttachTweaker(mBehaviourHelperIndex);
    }

    template <typename TBehaviour>
    inline void BehaviourHandle<TBehaviour>::DetachTweaker()
    {
        CGS_ASSERT_AT(mbAllocated, "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 633);
        mpManager->DetachTweaker(mBehaviourHelperIndex);
    }

    // ------------------------------------------------------------------------
    // BehaviourHandle::IsBehaviourWaitingToPrepare @0x82212510 (and its byte-identical siblings) --
    // is the owned behaviour still queued for its first Prepare. The X360 asm asserts the
    // handle is allocated (assert text "mbIsAllocated", BrnBehaviourManager.h:517), then loads
    // mBehaviourHelperIndex (+0x04) and mpManager (+0x0C) and tail-calls the manager's
    // IsBehaviourWaitingToPrepare(u32). The dynamic gpcMessageBuffer assert is folded to
    // CGS_ASSERT per the project rule; the manager query side effect is preserved exactly.
    // ------------------------------------------------------------------------
    template <typename TBehaviour>
    inline bool BehaviourHandle<TBehaviour>::IsBehaviourWaitingToPrepare() const
    {
        CGS_ASSERT_AT(mbAllocated, "mbIsAllocated", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 517);
        return mpManager->IsBehaviourWaitingToPrepare(mBehaviourHelperIndex);
    }

    // ------------------------------------------------------------------------
    // BehaviourHandle::IsBehaviourPrepared @0x8222D0E8 (BrnDirector::Camera::BehaviourAfterto) --
    // the boolean negation of IsBehaviourWaitingToPrepare(): same allocated assert, then returns
    // `IsBehaviourWaitingToPrepare(...) == 0` (the asm's clrlwi/cntlzw/extrwi boolean tail).
    // ------------------------------------------------------------------------
    template <typename TBehaviour>
    inline bool BehaviourHandle<TBehaviour>::IsBehaviourPrepared() const
    {
        CGS_ASSERT_AT(mbAllocated, "mbIsAllocated", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 517);
        return mpManager->IsBehaviourWaitingToPrepare(mBehaviourHelperIndex) == false;
    }

    // ARTIST 0x821FCEE0 and its typed siblings look up the helper by the
    // handle's pool and key, then return BehaviourHelper::mCamera at +0x10.
    template <typename TBehaviour>
    inline const Camera& BehaviourHandle<TBehaviour>::GetCamera() const
    {
        CGS_ASSERT_AT(mbAllocated, "IsAllocated()", CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE, 610);
        return GetHelper().GetCamera();
    }

    // ------------------------------------------------------------------------
    // Native pool prefix and declaration-order checks. Later component offsets
    // still require complete native layout recovery.
    inline void _BehaviourManagerAssertLayout()
    {
        typedef BehaviourManager BM;

        CGS_STATIC_ASSERT((sizeof(BM::LargeBehaviourPool::Bucket) == 4000), "ARTIST large bucket");
        CGS_STATIC_ASSERT((sizeof(BM::SmallBehaviourPool::Bucket) == 1600), "ARTIST small bucket");
        CGS_STATIC_ASSERT((sizeof(BM::LargeBehaviourPool) == 0x7D40), "ARTIST large pool");
        CGS_STATIC_ASSERT((sizeof(BM::SmallBehaviourPool) == 0x7D70), "ARTIST small pool");
        CGS_STATIC_ASSERT((offsetof(BM, mLargeBehaviourPool) == 0), "ARTIST large pool base");
        CGS_STATIC_ASSERT((offsetof(BM, mSmallBehaviourPool) == 0x7D40), "ARTIST small pool base");
        CGS_STATIC_ASSERT((offsetof(BM, mBehaviourHelperPool) == 0xFAB0), "ARTIST helper pool base");

        // DWARF member order (BrnBehaviourManager.h:322 -> :369), pinned as strictly-increasing
        // offsets. These order checks supplement the native pool prefix gates.
        CGS_STATIC_ASSERT((offsetof(BM, mLargeBehaviourPool)            <  offsetof(BM, mSmallBehaviourPool)),            "BM order: large<small pool");
        CGS_STATIC_ASSERT((offsetof(BM, mSmallBehaviourPool)            <  offsetof(BM, mBehaviourHelperPool)),          "BM order: small pool<helper pool");
        CGS_STATIC_ASSERT((offsetof(BM, mBehaviourHelperPool)          <  offsetof(BM, mBehaviourParameterBank)),       "BM order: helper pool<param bank");
        CGS_STATIC_ASSERT((offsetof(BM, mBehaviourParameterBank)       <  offsetof(BM, mBehaviourNeedsPreparingFlags)), "BM order: param bank<prep flags");
        CGS_STATIC_ASSERT((offsetof(BM, mBehaviourNeedsPreparingFlags) <  offsetof(BM, mBehaviourNeedsReleasingFlags)), "BM order: prep<release flags");
        CGS_STATIC_ASSERT((offsetof(BM, mBehaviourNeedsReleasingFlags) <  offsetof(BM, mBehaviourUpdateDuringPauseFlags)), "BM order: release<pause flags");
        CGS_STATIC_ASSERT((offsetof(BM, mBehaviourUpdateDuringPauseFlags) < offsetof(BM, mBehaviourUsedByHandleFlags)), "BM order: pause<used flags");
        CGS_STATIC_ASSERT((offsetof(BM, mBehaviourUsedByHandleFlags)   <  offsetof(BM, mBehaviourRefCounts)),           "BM order: used flags<ref counts");
        CGS_STATIC_ASSERT((offsetof(BM, mBehaviourRefCounts)           <  offsetof(BM, mDebugBehaviourRefCountIndexLog)), "BM order: ref counts<index log");
        CGS_STATIC_ASSERT((offsetof(BM, mDebugBehaviourRefCountIndexLog) < offsetof(BM, mDebugBehaviourRefCountLimits)), "BM order: index log<ref limits");
        CGS_STATIC_ASSERT((offsetof(BM, mDebugBehaviourRefCountLimits) <  offsetof(BM, mTempCameraBoostResponder)),     "BM order: ref limits<boost responder");
        CGS_STATIC_ASSERT((offsetof(BM, mTempCameraBoostResponder)     <  offsetof(BM, mSpeedResponder)),               "BM order: boost<speed responder");
        CGS_STATIC_ASSERT((offsetof(BM, mSpeedResponder)               <  offsetof(BM, mRotationController)),           "BM order: speed responder<2D rot");
        CGS_STATIC_ASSERT((offsetof(BM, mRotationController)           <  offsetof(BM, mSphericalRotationController)),  "BM order: 2D rot<spherical rot");
        CGS_STATIC_ASSERT((offsetof(BM, mSphericalRotationController)  <  offsetof(BM, mTweakerHelper)),                "BM order: spherical rot<tweaker helper");
        CGS_STATIC_ASSERT((offsetof(BM, mTweakerHelper)                <  offsetof(BM, mBehaviourHelperIndexArray)),    "BM order: tweaker helper<helper index array");
        CGS_STATIC_ASSERT((offsetof(BM, mBehaviourHelperIndexArray)    <  offsetof(BM, mpDirectorResourceManager)),     "BM order: helper index array<resource mgr");
        CGS_STATIC_ASSERT((offsetof(BM, mpDirectorResourceManager)     <  offsetof(BM, mfLastHandbrakeTime)),           "BM order: resource mgr<handbrake time");
        CGS_STATIC_ASSERT((offsetof(BM, mfLastHandbrakeTime)           <  offsetof(BM, mbDebugDisplayAllCameras)),      "BM order: handbrake time<display-all flag");

        // The reused-by-name helper pool stores BehaviourHelper by value: its element type must
        // begin with the type-erased pool handle (DWARF :309), the anchor every pool body reads.
        CGS_STATIC_ASSERT((offsetof(BM::BehaviourHelper, mBehaviourPoolHandle) == 0), "BehaviourHelper: pool handle at +0");
        CGS_STATIC_ASSERT((offsetof(BM::BehaviourHelper, mpDebugArbitratorStateOwner) < offsetof(BM::BehaviourHelper, mpDebugMomentOwner)),
                      "BehaviourHelper: arb-state owner before moment owner");
    }
}
} // namespace BrnDirector

namespace CgsContainers
{
    // ARTIST BehaviourManager::BehaviourManager 0x827E26A8 stores the pools' vtable pointers and leaves the three
    // free queues alone (BehaviourManager::Prepare fills them).
    template <> inline ObjectPool<rw::math::vpu::Vector4[250], 8, s32>::ObjectPool() {}
    template <> inline ObjectPool<rw::math::vpu::Vector4[100], 20, s32>::ObjectPool() {}
    template <> inline ObjectPool<BrnDirector::Camera::BehaviourManager::BehaviourHelper, 28,
                                  BrnDirector::Camera::BehaviourHelperIndex>::ObjectPool() {}
}

#ifndef CGS_ARTIST_BRNBEHAVIOURMANAGER_H_FILE
#define CGS_ARTIST_BRNBEHAVIOURMANAGER_H_FILE "..\\..\\..\\GameSource\\Director/Camera/BrnBehaviourManager.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnDirector { namespace Camera {
    inline bool BehaviourManager::IsBehaviourWaitingToPrepare(u32 luAllocationKey) const
    {
        const BehaviourHelperIndex lBehaviourIndex(static_cast<s32>(luAllocationKey));

        CGS_ASSERT_AT(mBehaviourHelperPool.IsObjectAllocated(lBehaviourIndex),
                   "mBehaviourHelperPool.IsObjectAllocated(lBehaviourIndex)", CGS_ARTIST_BRNBEHAVIOURMANAGER_H_FILE, 218);

        return mBehaviourNeedsPreparingFlags.IsBitSet(luAllocationKey);
    }
}}

#endif // GAMESOURCE_DIRECTOR_CAMERA_BRN_BEHAVIOUR_MANAGER_H

#undef CGS_ARTIST_BRNBEHAVIOURMANAGER_FILE
