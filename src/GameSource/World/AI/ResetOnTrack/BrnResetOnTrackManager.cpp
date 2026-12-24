
#define CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/ResetOnTrack/BrnResetOnTrackManager.cpp"
#define CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_H "..\\..\\..\\GameSource\\World/AI/ResetOnTrack/BrnResetOnTrackManager.h"
#define CGS_ARTIST_FILE_CGSARRAY_H "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsArray.h"
#include <xtl.h>
#include "GameSource/World/AI/ResetOnTrack/BrnResetOnTrackManager.h"
#include "GameSource/World/AI/ResetOnTrack/BrnResetOnTrackDebugComponent.h"
#include "GameSource/World/AI/BrnAICar.h"                                 // AICar (the array element)
#include "GameSource/World/AI/SharedIO/BrnAIModuleResultInterface.h"      // AIModuleResultInterface
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // gpDebugPrint
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameSource/World/AI/BrnAIPortal.h"
#include "GameSource/World/AI/Route/BrnRoute.h"
#include "GameSource/Math/BrnMathUtils.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS (ARTIST .data 0x82F31928)
#include "rw/math/fpu/trig.h"                             // rw::math::fpu::DegToRad
#include "SDKs/EATech/include/rw/math/vpu/trig.h"          // rw::math::vpu::Cos (XMVectorCos)
#include "rw/math/vpu/vector3_operation.h"
#include <cmath>
#include "GameSource/World/AI/BrnAIUtils.h"                            // Convert3DVectorTo2D
#include "rw/math/vpu/vector2_operation.h"
#include "SharedClasses/World/BrnCollisionTag.h"   // BrnWorld::KI_INVALID_SECTION_INDEX (DWARF h:45)
#include "GameSource/World/AI/RacingLine/BrnRacingLineGenerator.h"     // ExtrapolateRoute* + ExtrapolatedIndexArray
#include "GameSource/World/AI/Route/BrnRouteMapModule.h"               // BrnAI::SectionAndPortalIndices
#include "SharedClasses/AI/AISectionsResourceType.h"                   // AISection / AISectionsData
#include <math.h>   // sqrtf

// BrnAI::ResetOnTrackManager out-of-line members: Construct (@0x82791A48) and GetAICar
// (@0x82765878), plus the file-scope static perf-mon handles.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\World/AI/ResetOnTrack/BrnResetOnTrackManager.h".


namespace BrnAI
{

namespace
{
        XMVECTOR WidthDot(XMVECTOR value)
        {
            XMVECTOR square = __vmulfp(value, value);
            return __vaddfp(__vspltw(square, 0), __vspltw(square, 1));
        }

        XMVECTOR WidthReciprocalRoot(XMVECTOR value)
        {
            const XMVECTOR one = XMVectorReplicate(1.0f);
            const XMVECTOR half = XMVectorReplicate(0.5f);
            XMVECTOR estimate = __vrsqrtefp(value);
            for (s32 i = 0; i < 2; ++i)
            {
                XMVECTOR square = __vmulfp(estimate, estimate);
                XMVECTOR scaled = __vmulfp(estimate, half);
                estimate = __vmaddfp(scaled, __vnmsubfp(value, square, one), estimate);
            }
            return estimate;
        }

        f32 WidthLength(XMVECTOR edge)
        {
            XMVECTOR dot = WidthDot(edge);
            XMVECTOR zero = XMVectorZero();
            return __vsel(__vmulfp(dot, WidthReciprocalRoot(dot)), zero, __vcmpeqfp(zero, dot)).x;
        }

        f32 WidthDirectionDot(XMVECTOR direction, XMVECTOR edge)
        {
            XMVECTOR normal = __vmulfp(edge, WidthReciprocalRoot(WidthDot(edge)));
            XMVECTOR product = __vmulfp(direction, normal);
            return __vaddfp(__vspltw(product, 0), __vspltw(product, 1)).x;
        }

}
    // File-scope static perf-mon handles (DWARF BrnResetOnTrackManager.h:349-351;
    // X360 dword_82F3026C / dword_82F30274 / dword_82F30270).
    s32 ResetOnTrackManager::miInitialCoordinatesPM;
    s32 ResetOnTrackManager::muAvoidHNGPM;
    s32 ResetOnTrackManager::muTestLineHNGPM;

    // The class statics (DWARF BrnResetOnTrackManager.h:301..:327). Definition order: the PS3 symbol table's
    // addresses, which run backwards; the values are ARTIST's .rdata 0x820C4814..0x820C4850 in that order.
    const f32 ResetOnTrackManager::KF_VEHICLE_BOUNDING_SPHERE_RADIUS          = 3.0f;     // 0x820C4814
    const s32 ResetOnTrackManager::KI_SWEEP_MAX_ATTEMP_COUNT                  = 3;        // 0x820C4818
    const f32 ResetOnTrackManager::KF_SWEEP_DISTANCE                          = 2.0f;     // 0x820C481C
    const f32 ResetOnTrackManager::KF_LOOK_AHEAD_MIN_DISTANCE                 = 6.0f;     // 0x820C4820
    const f32 ResetOnTrackManager::KF_CENTRAL_RESERVATION_OFFSET              = 0.3f;     // 0x820C4824
    const f32 ResetOnTrackManager::KF_RECENT_RESET_TIMEOUT                    = 3.0f;     // 0x820C4828
    const f32 ResetOnTrackManager::KF_NEAR_PLAYER_RESET_AHEAD_DISTANCE        = 160.0f;   // 0x820C482C
    const f32 ResetOnTrackManager::KF_RESET_AHEAD_VARIABILITY                 = 40.0f;    // 0x820C4830
    const f32 ResetOnTrackManager::KI_NEAR_PLAYER_RESET_BEHIND_DISTANCE_CLOSE = 10.0f;    // 0x820C4834
    const f32 ResetOnTrackManager::KI_NEAR_PLAYER_RESET_BEHIND_DISTANCE_FAR   = 50.0f;    // 0x820C4838
    const f32 ResetOnTrackManager::KF_MAX_RESET_DISTANCE                      = 200.0f;   // 0x820C483C
    const f32 ResetOnTrackManager::KF_CAR_WIDTH                               = 2.5f;     // 0x820C4840
    const f32 ResetOnTrackManager::KF_CAR_LENGTH                              = 4.5f;     // 0x820C4844
    const f32 ResetOnTrackManager::KF_MIN_SIDEWAYS_SEPERATION                 = 15.0f;    // 0x820C4848
    const f32 ResetOnTrackManager::KF_TOO_CLOSE_TO_JOIN_FROM_SIDE             = 100.0f;   // 0x820C484C
    const f32 ResetOnTrackManager::KF_JUNCTION_START_RATIO                    = 0.0f;     // 0x820C4850

    // DWARF BrnResetOnTrackManager.h:316, a class static the PS3 build also sets at start-up: 30 mph (0x82CD2770's
    // initialiser 0x82C69188: 0x82F31928 * 30.0f into 0x8300D77C). ARTIST defines it before :312.
    const f32 ResetOnTrackManager::K_SLOW_ENOUGH_FOR_DISTANT_RESET = CgsCore::KF_MPH_TO_MPS * 30.0f;

    // DWARF BrnResetOnTrackManager.h:312, the class static (slot 0x82CD2774, initialiser 0x82C691A8: vspltisw 31 /
    // vslw128 sign mask, vxor128 after `bl XMVectorCos` on the splatted angle 1.91986 rad = 110 deg). It precedes
    // :58/:60 in ARTIST's _cinit table.
    const f32 ResetOnTrackManager::KF_CAR_ROUTE_DIRECTION_TOLERANCE = -rw::math::vpu::Cos(rw::math::vpu::VecFloat(rw::math::fpu::DegToRad(110.0f)));

    // DWARF BrnResetOnTrackManager.cpp:57.
    const f32 KF_RESET_SIDE_STEP = 8.0f;   // 0x820C4854

    // DWARF BrnResetOnTrackManager.cpp:58/:60 (namespace BrnAI): the two dynamic-initialised cosines that precede
    // :65/:66 in ARTIST's _cinit table (slots 0x82CD2778 / 0x82CD277C, initialisers 0x82C69210 / 0x82C69260), each
    // `bl XMVectorCos` (0x821F06B0) on a splatted angle:
    //   :58 .bss 0x8300D7A8 =  Cos(0.349066 rad = 20 deg) (angle 0x8201ED84)
    //   :60 .bss 0x8300D780 =  Cos(0.698132 rad = 40 deg) (angle 0x820C8C30)
    // The slot before them, 0x82CD2774 (-Cos(110 deg) -> 0x8300D98C), is the class static defined above.
    const f32 KF_ANGLE_TO_JOIN_FROM_SIDE_ROAD     = rw::math::vpu::Cos(rw::math::vpu::VecFloat(rw::math::fpu::DegToRad(20.0f)));
    const f32 KF_ASSUMED_FOV_FOR_RESET_AHEAD      = rw::math::vpu::Cos(rw::math::vpu::VecFloat(rw::math::fpu::DegToRad(40.0f)));

    // DWARF BrnResetOnTrackManager.cpp:61 / :62.
    const f32 KF_TOO_CLOSE_DISTANCE         = 50.0f;    // 0x820C4858
    const f32 KF_TOO_CLOSE_TO_SPAWN_IN_VIEW = 100.0f;   // 0x820C485C

    // DWARF BrnResetOnTrackManager.cpp:65/:66 (namespace BrnAI). ARTIST dynamic-initialised globals read by
    // ProcessResetOnTrackRequest's switch: 60 and 140 mph in m/s,
    // .data 0x8300D6EC (initialiser 0x82C692B0: lfs 0x82F31928 * lfs 0x820C4158 == 60.0f) and
    // .data 0x8300D770 (initialiser 0x82C692D0: 0x82F31928 * lfs 0x82013FBC == 140.0f).
    const f32 KF_JUMP_RESET_SPEED_SLOW = CgsCore::KF_MPH_TO_MPS * 60.0f;
    const f32 KF_JUMP_RESET_SPEED_FAST = CgsCore::KF_MPH_TO_MPS * 140.0f;

    // DWARF BrnResetOnTrackManager.cpp:67 / :811.
    const f32 KF_MIN_RESET_DISTANCE_BEHIND = -25.0f;    // 0x820C4860
    const f32 KF_START_OUT_OF_RANGE        = 2000.0f;   // 0x820C4864

    // Never called; pins the request-queue offset from inside the class (offsetof on a private
    // member is only legal within class scope).
    void ResetOnTrackManager::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(ResetOnTrackManager, mResetOnTrackRequestQueue) == 0x000),
                      "ROT queue offset drift");

        // ADDITIVE 2026-09-03 (aiwave A11). The two helper nodes stopped being `u8[0x10]` blobs
        // and became RouteNode -- the DWARF's own type for them (BrnResetOnTrackManager.h:340 /
        // :341). These pins are what make that a RENAME rather than a re-layout: RouteNode is
        // {f32,f32,f32,u16,u16} == 16 bytes at align 4, so it drops into exactly the seats the
        // 1-aligned blobs occupied, immediately after the 16-aligned mRandom.
        //
        // ⚠️ THE PINS ARE RELATIVE, NOT ABSOLUTE, AND THAT IS THE POINT. The banner in
        // BrnResetOnTrackManager.h quotes the CONSOLE's offsets (mHelperNodeNext @0x520,
        // mHelperNodePrev @0x530, the debug component @0x540, footprint 0xDB0); on THIS host the
        // same members sit 0x20 further along (measured: mRandom @0x510, mHelperNodeNext @0x540,
        // sizeof 0xDD0), because mpAISectionData is a ResourcePtr whose two pointers widen 4->8.
        // That gap is pre-existing and correct -- the object is never memcpy'd from console bytes
        // and nothing indexes it by a console stride. Pinning the console numbers here would have
        // pinned a lie; pinning the SPACING catches the only thing that could actually break
        // (a member sneaking in between, or RouteNode's alignment shifting the pair).
        CGS_STATIC_ASSERT((sizeof(RouteNode) == 0x10), "RouteNode is the console's 16-byte node");
        CGS_STATIC_ASSERT((offsetof(ResetOnTrackManager, mHelperNodePrev) -
                          offsetof(ResetOnTrackManager, mHelperNodeNext) == 0x10),
                      "ROT helper nodes must be adjacent 16-byte RouteNodes");
        CGS_STATIC_ASSERT((offsetof(ResetOnTrackManager, mResetOnTrackDebugComponent) -
                          offsetof(ResetOnTrackManager, mHelperNodePrev) == 0x10),
                      "ROT debug component follows mHelperNodePrev immediately");
        CGS_STATIC_ASSERT((offsetof(ResetOnTrackManager, mHelperNodeNext) -
                          offsetof(ResetOnTrackManager, mRandom) == 0x30),
                      "ROT helper nodes follow mRandom immediately (no padding, no new member)");
    }

    // =============================================================================================
    // Construct @0x82791A48   -- the ONLY construction site of this object in the whole image is
    // BrnAI::AIModule::Prepare @0x82798070 stage 3.
    //
    // Store-for-store against the X360 body (offsets are this-relative, r30 == this):
    //   0x82791A5C..0x82791C58   the mRandom (+0x4F0) prime: seed 0xC87CD8C91AD0891B, slot 0 =
    //                            1.0f, then seven AddRandomFloatToBuffer draws through the
    //                            0x5851F42D4C957F2D LCG, then ++muOldestBufferIndex. That whole
    //                            unrolled blob IS CgsNumeric::Random::Construct inlined -- the
    //                            committed body in CgsRandom.h is the same sequence.
    //   0x82791C5C  stw r31, 0x230(this)   mResetOnTrackRequestQueue.Clear()   (miCount = 0)
    //   0x82791C60..0x82791C70               mRecentResets.Construct(): mpData = this+0x260,
    //                            capacity 8, position/count/... = 0
    //   0x82791C74  bl CreateFromHandle(this+0x360, lAISectionData+0x14)
    //                            == mpAISectionData = lAISectionData (the committed
    //                            ResourcePtr::operator=(const ResourcePtr&) idiom exactly:
    //                            rebind from the SOURCE's {mpThis, muThreadId} pair)
    //   0x82791C7C  stw r28,  0x380(this)  mpaAICars = lpaAICars
    //   0x82791C84  stw r31,  0x388(this)  miResetCount = 0
    //   0x82791C94  stw -1,   0x384(this)  mePlayerGlobalRaceCarIndex = -1
    //   0x82791C80..0x82791CF4               the embedded ResetOnTrackDebugComponent's own
    //                            Construct(owner), inlined: owner @+0xC, two 16-deep ring
    //                            buffers (@+0x10 -> data +0x30, @+0x530 -> data +0x550), a
    //                            7-byte flag block @+0x858..0x85E, two zero words @+0x850/0x854
    //                            and 60 @+0x860
    //   0x82791CF8  bl CgsDev::DebugComponent::Register(this + 0x540)
    //   0x82791CFC..             the three "ROT, ..." PerfMonCpu::AddMonitor registrations
    //   tail                     the by-value lAISectionData parameter's ~ResourcePtr (the
    //                            intrusive-list unlink + self-link) -- emitted by the compiler
    //                            here, not written out.
    //
    // The embedded debug component now has its named typed layout. Register publishes it after
    // the complete two-ring-buffer initialization, matching the original order. The three
    // monitor handles are also registered here because the X360 body stores their AddMonitor
    // results in the manager's static handles.
    // =============================================================================================
    void ResetOnTrackManager::Construct(CgsResource::ResourcePtr<AISectionsData> lAISectionData,
                                        AICar* lpaAICars)
    {
        mRandom.Construct();

        mResetOnTrackRequestQueue.Clear();
        mRecentResets.Construct();

        mpAISectionData = lAISectionData;

        mpaAICars                  = lpaAICars;
        mePlayerGlobalRaceCarIndex = static_cast<EGlobalRaceCarIndex>(-1);
        miResetCount               = 0;

        mResetOnTrackDebugComponent.Construct(this);
        mResetOnTrackDebugComponent.Register();

        miInitialCoordinatesPM = CgsDev::PerfMonCpu::AddMonitor(
            "ROT, Initial coordinates", CgsDev::E_PMP_7, false, 1.0f, true);
        muAvoidHNGPM = CgsDev::PerfMonCpu::AddMonitor(
            "ROT, avoid obstacles", CgsDev::E_PMP_7, false, 1.0f, true);
        muTestLineHNGPM = CgsDev::PerfMonCpu::AddMonitor(
            "ROT, test HNG", CgsDev::E_PMP_7, false, 1.0f, true);
    }

    // X360 0x82765878. Private helper; called by 17 sites (PlayerIsLookingBackwards,
    // ComputeInitialCoordinatesStandard, ResetAwayFromPlayer, ...).
    //
    // Two range asserts (E_GLOBAL_RACE_CAR_INDEX_0 <= index < E_GLOBAL_RACE_CAR_INDEX_COUNT ==
    // 35), then return &mpaAICars[index]: the X360 forms 0x1560*index + mpaAICars
    // (sizeof(AICar) == 0x1560 == 5472). AICar is opaque here (its full layout is another TU's),
    // so the element address is computed by the X360-attested byte stride rather than by
    // pointer subscript on the incomplete type -- the result is the same &mpaAICars[index].
    //
    // ⚠️ CORRECTION 2026-08-26 (aimodule wave) -- THE PREVIOUS NOTE HERE WAS WRONG, AND IT WAS
    // WRONG IN THE EXPENSIVE DIRECTION: it asserted "an x64 AICar is not 0x1560 bytes" and told
    // the next wave to rewrite this as `&mpaAICars[index]`. MEASURED, not reasoned:
    //     sizeof(BrnAI::AICar) == 5472 == 0x1560 on this host, exactly the console stride.
    // The committed BrnAICar.h is an explicitly-padded reproduction of the 32-bit layout whose
    // last member ends at 0x1551, and Vector3's 16-byte alignment rounds the object to 0x1560.
    // So the console constant below is byte-correct here and must NOT be "fixed".
    // ⛔ It is correct BY ACCIDENT OF THAT PAD MODEL, not by construction -- carve a pointer out
    // of one of BrnAICar.h's pads and it stops being true, silently, because every address the
    // wrong pitch produces is still inside the allocation. That is why BrnAICar.h now carries a
    // `static_assert(sizeof(AICar) == 0x1560)`: the compile gate is the tripwire, and if it ever
    // fires THEN this becomes `&mpaAICars[index]`.
    // ⚠️ CORRECTED 2026-08-26 (aicar_reset wave): the note that used to end this block said
    // "AIModule::Prepare passes this manager a NULL array today, so every caller of this helper
    // is unreachable until the array lands". THE ARRAY LANDED -- AIModule::maAICars[35] is a real
    // member and Prepare stage 3 passes it. This helper now returns a real object every call.
    AICar* ResetOnTrackManager::GetAICar(EGlobalRaceCarIndex leGlobalRaceCarIndex)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0",
                CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_H, 419 /* ARTIST 0x827658A4 */);

        CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_H, 420 /* ARTIST 0x827658C8 */);


        static const u32 KU_AI_CAR_STRIDE = 0x1560;  // sizeof(AICar) == 5472 (X360-attested)
        return reinterpret_cast<AICar*>(
            reinterpret_cast<u8*>(mpaAICars) + KU_AI_CAR_STRIDE * static_cast<u32>(leGlobalRaceCarIndex));
    }

    // ---------------------------------------------------------------------------------------------
    // Update @0x8279A890
    //
    //   0x8279A8A4  assert(mResetOnTrackRequestQueue.miCount != -1)   (CgsArray.h:336)
    //   0x8279A8CC  liPending = mResetOnTrackRequestQueue.GetCount()  -- READ BEFORE anything else
    //   0x8279A8D4  mePlayerGlobalRaceCarIndex = lePlayer             (stw  this+900)
    //   0x8279A8F0  mCamera = lCamera       (`addi r3, r25, 0x390 ; bl Camera::operator=`, r4 = r7)
    //   0x8279A8E4  if (mRecentResets.GetLength() > 0
    //                   && lfTime - mRecentResets[len-1].mfTime > 3.0f)  mRecentResets.Pop()
    //   0x8279A930  if (liPending > 0) {
    //                 idx = liPending - 1;                            -- THE NEWEST, ONE PER FRAME
    //                 req = &mResetOnTrackRequestQueue[idx];
    //                 car = GetAICar(mePlayerGlobalRaceCarIndex);
    //                 if (req->index == mePlayerGlobalRaceCarIndex && req->type != 1) <streamed assert>
    //                 if (req->type == 1) goto PROCESS;               (:138)
    //                 section = car->muBestSectionIndex; if (0x7FFF) section = muDefaultSectionIndex;
    //                 if (section != 0x7FFF) { PROCESS:
    //                     ProcessResetOnTrackRequest(req, lpResults, lfTime);
    //                     mResetOnTrackRequestQueue.Erase(idx); } }
    //   0x8279A9F8  for each of the 35 AI cars (`for (i = 0; i < 191520; i += 5472)`):
    //                 if (car->meCarState == 0 || == 1)
    //                     if (car-><+0x1543> || (!car-><+0x1541> && !car->mbIsCrashing
    //                                            && !UpdateResetOnTrackSectionUsingRoute(car)))
    //                         UpdateResetOnTrackSectionUsingCurrentSection(car);
    //
    // ⭐⭐ ONE REQUEST PER FRAME, AND IT IS THE NEWEST (LIFO). There is no loop around the drain
    // -- the console takes index `count - 1` and Erases it. Reproduced exactly; a "drain the whole
    // queue" loop would be a behaviour change dressed as a tidy-up.
    // ⭐ THE TYPE-1 SHORT CIRCUIT IS WHY A CRASHED PLAYER GETS SERVICED AT ALL. Every other type
    // is gated behind the AI car having a usable section index, which no car has on this build;
    // type 1 (STANDARD -- what the crash exit sends) skips that gate entirely.
    // ⭐ `mResetOnTrackRequestQueue.GetCount()` is latched BEFORE the ring aging, exactly as the
    // console latches r29 at 0x8279A8CC. Nothing between them changes it, but the order is the
    // console's.
    //
    void ResetOnTrackManager::Update(AIModuleResultInterface* lpResults,
                                     EGlobalRaceCarIndex lePlayer,
                                     f32 lfTime,
                                     BrnDirector::Camera::Camera lCamera)
    {
        CGS_ASSERT_AT(mResetOnTrackRequestQueue.GetCount() != -1,
                   "Array used before Construct/Clear was called", CGS_ARTIST_FILE_CGSARRAY_H, 336);   // CgsArray.h:336

        const s32 liLength = mResetOnTrackRequestQueue.GetCount();

        mePlayerGlobalRaceCarIndex = lePlayer;
        mCamera = lCamera;   // 0x8279A8EC -> 0x8279A8F0 (crash parity G08-D2)

        // Age the recent-reset ring: when the NEWEST entry is more than 3 s old, drop the OLDEST.
        if (mRecentResets.GetLength() > 0)
        {
            const f32 lfRecentTime = mRecentResets[static_cast<u32>(mRecentResets.GetLength() - 1)].mfTime;
            if ((lfTime - lfRecentTime) > 3.0f)
            {
                mRecentResets.Pop(0);
            }
        }

        if (liLength > 0)
        {
            const AIModuleIO::ResetOnTrackRequest* lpRequest = &mResetOnTrackRequestQueue[static_cast<u32>(liLength - 1)];

            // Called for its two range asserts and to have the pointer ready for the section read
            // below; the read itself is type-gated (2026-09-03: it is a real read now).
            const AICar* lpPlayerCar = GetAICar(mePlayerGlobalRaceCarIndex);

            // BrnResetOnTrackManager.cpp:138, ARTIST 0x8279A9A4..0x8279AA28: streamed assert; the pieces are
            // the strings 0x820C8B88, 0x820C8B50 and 0x820C8B6C, each followed by its value.
            CGS_ASSERT_STREAM_AT(!(lpRequest->GetGlobalRaceCarIndex() == mePlayerGlobalRaceCarIndex
                                   && lpRequest->GetResetType() != E_RESET_TYPE_STANDARD),
                                 "lpRequest->GetGlobalRaceCarIndex()=" << lpRequest->GetGlobalRaceCarIndex()
                                 << "mePlayerGlobalRaceCarIndex=" << mePlayerGlobalRaceCarIndex
                                 << "lpRequest->GetResetType()=" << lpRequest->GetResetType(),
                                 CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 138);

            // ⭐⭐ 2026-09-03 (aiwave A11): THE CONSOLE'S OWN GATE, RESTORED.
            // X360 0x8279A8F0..0x8279A910: `lhz r37, 0x1534(car)` (muBestSectionIndex), falling
            // back to `lhz 0x1532` (muDefaultSectionIndex) when it holds the invalid sentinel,
            // then `if (section != 0x7FFF) PROCESS`. The car it reads is the PLAYER'S AI car,
            // not the requesting one -- every non-STANDARD strategy places relative to the
            // player, so no player section means no frame of reference. A STANDARD request
            // skips the gate (0x8279AA30 `beq`).
            if (lpRequest->GetResetType() == E_RESET_TYPE_STANDARD
                || lpPlayerCar->GetBestSectionIndex() != AICar::KI_INVALID_SECTION_INDEX)
            {
                ProcessResetOnTrackRequest(&mResetOnTrackRequestQueue[static_cast<u32>(liLength - 1)], lpResults, lfTime);
                mResetOnTrackRequestQueue.Erase(static_cast<u32>(liLength - 1));
            }
        }

        for (EGlobalRaceCarIndex leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;
             leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT; ++leGlobalRaceCarIndex)
        {
            AICar* lpAIcar = GetAICar(leGlobalRaceCarIndex);
            if (lpAIcar->IsActive() && (lpAIcar->mbIsInShowtime || (!lpAIcar->mbIsInAir && !lpAIcar->mbIsCrashing
                && !UpdateResetOnTrackSectionUsingRoute(lpAIcar))))
                UpdateResetOnTrackSectionUsingCurrentSection(lpAIcar);
        }
    }

    // =============================================================================================
    // ⭐⭐⭐ THE PUMP  (aicar_reset wave 2026-08-26)
    // =============================================================================================
    // Three functions -- Update, ProcessResetOnTrackRequest, ComputeResetOnTrack -- plus the one
    // placement strategy the CRASH EXIT actually asks for (ComputeInitialCoordinatesStandard,
    // reset type 1). Together they turn a queued ResetOnTrackRequest into a published
    // ResetOnTrackResult, which is the last thing standing between a wrecked car and
    // ActiveRaceCar::RequestPlaceOnTrack.
    //
    // ⚠⚠ THE PARAGRAPH THIS REPLACES IS 2026-08-26 HISTORY AND ITS HEADLINE IS NOW FALSE.
    // It said "on this build every request resolves to ResetOnTrackResult::E_STATE_FAILURE", and
    // it was true then for two independent reasons that have BOTH since gone away:
    //   * every AICar was E_AI_CAR_STATE_INACTIVE, because StoreDrivenCarData / SortTrafficInto-
    //     AICars / UpdateCars / AICar::Update were all absent. They have landed; the boot log
    //     shows the player car IN_RANGE and the rivals OUT_OF_RANGE, i.e. ACTIVE either way;
    //   * six of the seven placement strategies had no bodies. They have them now (aiwave A11).
    // ⭐ THE FAILURE ARM IS STILL THE CONSOLE'S DESIGNED FALLBACK, not an error path:
    // RaceCarEntityModule::ProcessResetOnTrackResultQueue answers a FAILURE by calling
    // ActiveRaceCar::GetResetCoords -- the car's own four-deep "last places I was on the road"
    // ring -- and that is what recovers a CRASHED car whose AI pose could not be computed. What
    // it cannot do is place a car that has never been on the road: a rival being put on the
    // STARTING GRID has an empty ring, which is why the type-6 strategy had to be real.
    // =============================================================================================

    // ---------------------------------------------------------------------------------------------
    // PushResetOnTrackRequest @0x82783CE8
    //
    //   0x82783D10  for (luIndex = 0; luIndex < mResetOnTrackRequestQueue.GetLength(); ++luIndex)
    //   0x82783D4C    if (queue[luIndex].meGlobalRaceCarIndex == lpRequest->meGlobalRaceCarIndex)
    //   0x82783D6C      queue[luIndex] = *lpRequest      (four `lwz`/`stw` pairs, +0/+4/+8/+0xC)
    //                   return
    //   0x82783D9C  if (luIndex >= 0x23) FireAssert("Overflow in ResetOnTrackManager request
    //                                                queue", BrnResetOnTrackManager.cpp:187)
    //   0x82783DCC  return Array<ResetOnTrackRequest,35>::Append(lpRequest)
    //
    // ⭐⭐⭐ THE SCAN IS A **DE-DUPLICATOR KEYED ON THE GLOBAL RACE CAR INDEX**, AND ITS ABSENCE WAS
    // THE `Array container out of space` OVERFLOW (aiwave A11, 2026-09-03). The whole reset pump is
    // built on RE-SENDING: RaceCarEntityModule::SendResetOnTrackRequests @0x822CE178 deliberately
    // does NOT clear mbToBeResetOnTrack (only the RESULT side does, at ProcessResetOnTrackResult-
    // Queue's `stb r19, 0x90(r31)`), so every unanswered car re-posts its request EVERY FRAME. The
    // manager drains exactly ONE request per frame (Update takes index count-1 and Erases it), so
    // with five rivals waiting the queue grows by four a frame -- and with this scan missing it
    // filled all 35 slots in ~75 frames and fired the container assert. WITH the scan the queue
    // holds at most one entry per car, i.e. at most 35 by construction, which is exactly why the
    // console's own overflow assert below can never fire on a 35-car world.
    // ⇒ the SENDER is console-correct and must NOT be given a "pending" latch; the de-dup lives
    // here. The X360 compares only the FIRST DWORD of the record (`lwz r11, 0(r29)` vs
    // `lwz r10, 0(r3)`), which is ResetOnTrackRequest::meGlobalRaceCarIndex (+0x00), and then
    // overwrites all four words -- so a newer request for the same car REPLACES the older one
    // rather than queueing behind it.
    // ---------------------------------------------------------------------------------------------
    void ResetOnTrackManager::PushResetOnTrackRequest(const AIModuleIO::ResetOnTrackRequest* lpRequest)
    {
        u32 luIndex = 0;
        for (; luIndex < mResetOnTrackRequestQueue.GetLength(); ++luIndex)
        {
            if (mResetOnTrackRequestQueue[luIndex].GetGlobalRaceCarIndex() ==
                lpRequest->GetGlobalRaceCarIndex())
            {
                mResetOnTrackRequestQueue[luIndex] = *lpRequest;
                return;
            }
        }

        CGS_ASSERT_AT(luIndex < 0x23u, "Overflow in ResetOnTrackManager request queue", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 187);   // :187

        mResetOnTrackRequestQueue.Append(*lpRequest);
    }

    // ---------------------------------------------------------------------------------------------
    // ProcessResetOnTrackRequest @0x82799D38
    //
    //   0x82799D54  if (ComputeResetOnTrack(&coords, lpRequest))
    //   0x82799D68     AICar* car = GetAICar(lpRequest->GetGlobalRaceCarIndex())
    //   0x82799DB4     switch (car-><+0x14D0>)   -- 20 cases picking a DIRECTION OVERRIDE and a
    //                     reset SPEED; the default arm takes lpRequest->GetResetSpeed()
    //   0x82799F5C     result = { coords.mPosition, <direction>, E_STATE_SUCCESS,
    //                             lpRequest->GetGlobalRaceCarIndex(), <speed> }
    //                  AIModuleIO::ResetOnTrackResult queue .AddEvent(&result)
    //   0x82799F80     if (lpRequest->GetResetType() != 1)
    //                     car->{mfWrongWayTime(+0x14F4) = 0, +0x1408 = 0, +0x1400 = 0,
    //                           muBestSectionIndex(+0x1534) = muDefaultSectionIndex(+0x1532) = 0x7FFF}
    //   0x82799FB4     mRecentResets.Push({ coords.mPosition, lfTime })
    //                else
    //   0x82799FD0     result = { 0, 0, E_STATE_FAILURE, lpRequest->GetGlobalRaceCarIndex(),
    //                             lpRequest->GetResetSpeed() }
    //                  AIModuleIO::ResetOnTrackResult queue .AddEvent(&result)
    //   0x8279A000  ++miResetCount                                    (stw  this+904 == 0x388)
    //   0x8279A014  assert(queue->mpEvents != NULL) ; assert(queue->miMaxLength > 0)
    //   0x8279A05C  ResetOnTrackDebugComponent::PushResetInfo(this + 1344, lpRequest, queue)
    //
    // ⭐ THE FAILURE RECORD CARRIES THE REQUEST'S OWN SPEED, NOT ZERO. Its consumer
    // (ProcessResetOnTrackResultQueue) subtracts a constant and clamps at zero before handing it
    // to RequestPlaceOnTrack, so writing a zero here would discard the requested reset speed
    // with nothing to show for it -- the recovered car would be placed stationary.
    //
    void ResetOnTrackManager::ProcessResetOnTrackRequest(const AIModuleIO::ResetOnTrackRequest* lpRequest,
                                                        AIModuleResultInterface* lpResultInterface,
                                                        f32 lfTime)
    {
        ResetData lResetData;

        if (ComputeResetOnTrack(&lResetData, lpRequest))
        {
            AICar* lpCar = GetAICar(lpRequest->GetGlobalRaceCarIndex());
            f32 lfResetSpeed;
            // ARTIST 82799D84 jump table (cases 1..19, defaults to the request's own speed @0x82799E04..0x8279A098).
            switch (lpCar->meResetSpeedType)
            {
            case E_RESET_SPEED_TYPE_NONE: case E_RESET_SPEED_TYPE_NONE_AND_IGNORE: lfResetSpeed = 0; break;
            case E_RESET_SPEED_TYPE_SLOW: lfResetSpeed = KF_JUMP_RESET_SPEED_SLOW; break;
            case E_RESET_SPEED_TYPE_SLOW_NORTH_FACE:
                { lfResetSpeed = KF_JUMP_RESET_SPEED_SLOW; lResetData.mDirection.Set(0.0f, 0.0f, -1.0f); } break;
            case E_RESET_SPEED_TYPE_SLOW_SOUTH_FACE:
                { lfResetSpeed = KF_JUMP_RESET_SPEED_SLOW; lResetData.mDirection.Set(0.0f, 0.0f, 1.0f); } break;
            case E_RESET_SPEED_TYPE_SLOW_EAST_FACE:
                { lfResetSpeed = KF_JUMP_RESET_SPEED_SLOW; lResetData.mDirection.Set(-1.0f, 0.0f, 0.0f); } break;
            case E_RESET_SPEED_TYPE_SLOW_WEST_FACE:
                { lfResetSpeed = KF_JUMP_RESET_SPEED_SLOW; lResetData.mDirection.Set(1.0f, 0.0f, 0.0f); } break;
            case E_RESET_SPEED_TYPE_FAST: lfResetSpeed = KF_JUMP_RESET_SPEED_FAST; break;
            case E_RESET_SPEED_TYPE_SLOW_REVERSE: case E_RESET_SPEED_TYPE_REVERSE_AND_IGNORE_SLOW:
                lfResetSpeed = KF_JUMP_RESET_SPEED_SLOW; lResetData.mDirection = -lResetData.mDirection; break;
            case E_RESET_SPEED_TYPE_STOP_REVERSE: case E_RESET_SPEED_TYPE_REVERSE_AND_IGNORE:
                lfResetSpeed = 0; lResetData.mDirection = -lResetData.mDirection; break;
            case E_RESET_SPEED_TYPE_STOP_NORTH_FACE:
                { lfResetSpeed = 0; lResetData.mDirection.Set(0.0f, 0.0f, -1.0f); } break;
            case E_RESET_SPEED_TYPE_STOP_SOUTH_FACE:
                { lfResetSpeed = 0; lResetData.mDirection.Set(0.0f, 0.0f, 1.0f); } break;
            case E_RESET_SPEED_TYPE_STOP_EAST_FACE:
                { lfResetSpeed = 0; lResetData.mDirection.Set(-1.0f, 0.0f, 0.0f); } break;
            case E_RESET_SPEED_TYPE_STOP_WEST_FACE: case E_RESET_SPEED_TYPE_WEST_AND_IGNORE:
                { lfResetSpeed = 0; lResetData.mDirection.Set(1.0f, 0.0f, 0.0f); } break;
            case E_RESET_SPEED_TYPE_STOP_NORTH_EAST_FACE:
                { lfResetSpeed = 0; lResetData.mDirection.Set(-0.707f, 0.0f, 0.707f); } break;   // x 0x820C8B2C, z 0x82011C14
            case E_RESET_SPEED_TYPE_STOP_SOUTH_WEST_FACE:
                { lfResetSpeed = 0; lResetData.mDirection.Set(0.707f, 0.0f, -0.707f); } break;   // x 0x82011C14, z 0x820C8B2C
            default: lfResetSpeed = lpRequest->GetResetSpeed(); break;
            }
            lpResultInterface->AddResetOnTrackResult(AIModuleIO::ResetOnTrackResult::E_STATE_SUCCESS,
                                             lpRequest->GetGlobalRaceCarIndex(),
                                             lfResetSpeed,
                                             lResetData.mPosition,
                                             lResetData.mDirection);

            if (lpRequest->GetResetType() != E_RESET_TYPE_STANDARD)
            {
                lpCar->mfWrongWayTime = 0.0f;
                lpCar->GetRoute()->meStatus = Route::E_STATUS_UNINITIALISED;
                lpCar->GetRoute()->miNodeCount = 0;
                lpCar->muBestSectionIndex = AICar::KI_INVALID_SECTION_INDEX;
                lpCar->muDefaultSectionIndex = AICar::KI_INVALID_SECTION_INDEX;
            }

            RecentResetEntry lRecentResetEntry;
            lRecentResetEntry.mfTime    = lfTime;
            lRecentResetEntry.mPosition = lResetData.mPosition;
            mRecentResets.Push(&lRecentResetEntry);
        }
        else
        {
            // The console zeroes both vectors with a single `vspltisw v0, 0` and stores the
            // request's OWN speed (0x82799FD0..0x8279A154).
            lpResultInterface->AddResetOnTrackResult(AIModuleIO::ResetOnTrackResult::E_STATE_FAILURE,
                                             lpRequest->GetGlobalRaceCarIndex(),
                                             lpRequest->GetResetSpeed(),
                                             rw::math::vpu::GetVector3_Zero(), rw::math::vpu::GetVector3_Zero());
        }

        ++miResetCount;

        // 0x8279A164..0x8279A1C8: the first queued result (GetEvent(0): the two asserts of
        // CgsBaseEventQueue.h:272/274 sit at 0x8279A178/0x8279A1A0).
        mResetOnTrackDebugComponent.PushResetInfo(lpRequest, &lpResultInterface->GetResetOnTrackResultQueue()->GetEvent(0));
    }

    // ---------------------------------------------------------------------------------------------
    // ComputeResetOnTrack @0x82797D78
    //
    //   0x82797D90  assert(lpRequest != NULL)                (BrnResetOnTrackManager.cpp:383)
    //   0x82797DA0  StartMonitor(miInitialCoordinatesPM)
    //   0x82797DB4  switch (lpRequest->GetResetType())
    //       1  ComputeInitialCoordinatesStandard(out, lpRequest->GetGlobalRaceCarIndex())
    //       2  ResetFixedDistanceBehindPlayer(out, lpRequest->GetResetDistance())
    //       3  PlayerIsLookingBackwards() ? ResetAheadFromSideTurnings(out)
    //                                     : ResetFixedDistanceBehindPlayer(out, distance)
    //       4  ResetFixedDistanceAheadOfPlayer(out, distance)
    //       5  ResetAheadFromSideTurnings(out)
    //       6  ResetFixedDistanceBehindPlayerAtStartOfRace(out, distance)
    //       7  ResetAwayFromPlayer(out)
    //       default  FireAssert("Bad reset type used !\n")     (:443)
    //   0x82797E88  StopMonitor
    //   0x82797E94  if (!found) return false
    //               return (type == 5) ? true : AvoidObstacles(lpRequest, out)
    //
    // ⭐ TYPE 1 IS WHAT THE CRASH EXIT SENDS; TYPE 6 IS WHAT THE STARTING GRID SENDS.
    // RaceCarEntityModule::ProcessRaceCarCrashCompleteEvents builds its RequestResetOnTrack with
    // type 1 for the player (type 3 only for an AI car in a game mode with flag 0x80000000), and
    // RaceCarEntityModule::PlaceRaceCarOnLoad @0x822CE588 sends every OPPONENT a type 6 with a
    // negative distance. Both arms are live.
    //
    // ⭐⭐ 2026-09-03 (aiwave A11): THE SIX NON-STANDARD STRATEGIES AND AvoidObstacles ARE REAL.
    // The block that stood here said all seven were parked "over the same absent AI section-data
    // readers"; every one of those readers has since landed (AISectionsData::GetAISection,
    // AISection::GetPortal/PassesThrough, Portal::GetBoundaryLine, BoundaryLine::GetInterp/
    // GetLength, RacingLineGenerator::ExtrapolateRoute*), and BrnAICar.h now names the five AICar
    // members they read. The bodies live in BrnResetOnTrackManager.cpp and
    // BrnResetOnTrackManager_AvoidObstacles.cpp. ResetAheadFromSideTurnings (type 5) is real
    // since 2026-09-22 (crash parity G07-D2, with ScanForwardsAndAlongJunction and
    // InterpolatePositionFromAngle); PlayerIsLookingBackwards is the leaf that still reports
    // itself parked until the camera reaches this object.
    // The original "ROT, Initial coordinates" monitor brackets the reset-type strategy
    // dispatch. Its registration and handle assignment are restored in Construct above.
    // ---------------------------------------------------------------------------------------------
    bool ResetOnTrackManager::ComputeResetOnTrack(ResetData* lpOutCoords,
                                                  const AIModuleIO::ResetOnTrackRequest* lpRequest)
    {
        CGS_ASSERT_AT(lpRequest != 0, "lpRequest != NULL", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 383);   // BrnResetOnTrackManager.cpp:383
        if (lpRequest == 0)
        {
            return false;
        }

        bool lbFoundCoordinates = false;

        CgsDev::PerfMonCpu::StartMonitor(miInitialCoordinatesPM);
        switch (lpRequest->GetResetType())
        {
            case E_RESET_TYPE_STANDARD:
            {
                lbFoundCoordinates =
                    ComputeInitialCoordinatesStandard(lpOutCoords,
                                                      lpRequest->GetGlobalRaceCarIndex());
                break;
            }

            case E_RESET_TYPE_BEHIND_PLAYER:
            {
                lbFoundCoordinates =
                    ResetFixedDistanceBehindPlayer(lpOutCoords, lpRequest->GetResetDistance());
                break;
            }

            case E_RESET_TYPE_BEHIND_PLAYER_ROAD_RAGE:
            {
                // The console latches the distance into f31 BEFORE the branch (0x82797E5C), so the
                // `looking backwards` arm still consumes it -- kept as one expression here.
                if (PlayerIsLookingBackwards())
                {
                    lbFoundCoordinates = ResetAheadFromSideTurnings(lpOutCoords);
                }
                else
                {
                    lbFoundCoordinates =
                        ResetFixedDistanceBehindPlayer(lpOutCoords, lpRequest->GetResetDistance());
                }
                break;
            }

            case E_RESET_TYPE_AHEAD_PLAYER_ON_COMING:
            {
                lbFoundCoordinates =
                    ResetFixedDistanceAheadOfPlayer(lpOutCoords, lpRequest->GetResetDistance());
                break;
            }

            case E_RESET_TYPE_FROM_TURNINGS_ROAD_RAGE:
            {
                lbFoundCoordinates = ResetAheadFromSideTurnings(lpOutCoords);
                break;
            }

            case E_RESET_TYPE_BEHIND_PLAYER_RACE_START:
            {
                // ⭐ The THIRD argument is the REQUESTING car's global index (X360 0x82797EB0
                // `lwz r6, 0(r25)`), not the player's -- it is what gives each rival its own side
                // of the starting grid. r5 is unset at the call site because f1 burns it.
                lbFoundCoordinates =
                    ResetFixedDistanceBehindPlayerAtStartOfRace(lpOutCoords,
                                                                lpRequest->GetResetDistance(),
                                                                lpRequest->GetGlobalRaceCarIndex());
                break;
            }

            case E_RESET_TYPE_AWAY_FROM_PLAYER:
            {
                lbFoundCoordinates = ResetAwayFromPlayer(lpOutCoords);
                break;
            }

            default:
            {
                CGS_FAIL("Bad reset type used !\n");   // :443
                lbFoundCoordinates = false;
                break;
            }
        }

        CgsDev::PerfMonCpu::StopMonitor(miInitialCoordinatesPM);

        if (!lbFoundCoordinates)
        {
            return false;
        }

        if (lpRequest->GetResetType() == E_RESET_TYPE_FROM_TURNINGS_ROAD_RAGE)
        {
            return true;
        }

        // ⭐ 2026-09-03 (aiwave A11): AvoidObstacles @0x827941E0 is REAL now
        // (BrnResetOnTrackManager_AvoidObstacles.cpp). It is not a tidy-up: it carries the
        // console's own "is the AI even modelling this car" gate, so its answer IS
        // ComputeResetOnTrack's answer for six of the seven reset types.
        return AvoidObstacles(lpRequest, lpOutCoords);
    }

    // ARTIST 82783DD8: project the last good position onto the stored recovery
    // section, apply its authored lateral bias, and reject distant stale sections.
    bool ResetOnTrackManager::ComputeInitialCoordinatesStandard(ResetData* lpResetData, EGlobalRaceCarIndex leGlobalRaceCarIndex)
    {
        const AICar* lpAICar = GetAICar(leGlobalRaceCarIndex);
        const u16 luResetSectionIndex = lpAICar->GetResetOnTrackSectionIndex();
        Vector3 lStartPortalPosition;
        Vector3 lEndPortalPosition;
        Vector3 lPosition;
        Vector3 lDirection;
        const AISection* lpAISection;

        if (!lpAICar->IsActive())
        {
            return false;
        }

        if (luResetSectionIndex == AICar::KI_INVALID_SECTION_INDEX)
        {
            return false;
        }

        lpAISection = mpAISectionData->GetAISection(luResetSectionIndex);
        lStartPortalPosition = lpAISection->GetPortal(lpAICar->GetResetOnTrackStartPortal())->GetPosition();
        lEndPortalPosition = lpAISection->GetPortal(lpAICar->GetResetOnTrackEndPortal())->GetPosition();

        CGS_ASSERT_AT(lpAISection != 0, "lpAISection != NULL", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 503);
        CGS_ASSERT_AT(!rw::math::vpu::IsSimilar(lStartPortalPosition, lEndPortalPosition),
                      "!RwMath::IsSimilar( lStartPortalPosition, lEndPortalPosition )", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 504);

        lDirection = rw::math::vpu::Normalize(lEndPortalPosition - lStartPortalPosition);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lDirection), "RwMath::IsValid( lDirection )", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 510);

        lPosition = ComputeNearestPositionInSegment(lpAICar->GetLastGoodPosition(), lStartPortalPosition, lEndPortalPosition);

        if (lpAISection->IsSplit())
        {
            const Vector3 lRightVector = rw::math::vpu::Cross(lDirection, rw::math::vpu::GetVector3_YAxis());
            lPosition += lRightVector * KF_CENTRAL_RESERVATION_OFFSET * ComputeAISectionWidth(lpAISection, BrnMath::Flatten(lDirection));
        }

        // Too far from where the car last drove.
        if (BrnMath::MagnitudeSquared2D(lpAICar->GetLastGoodPosition() - lPosition) > KF_MAX_RESET_DISTANCE * KF_MAX_RESET_DISTANCE)
        {
            return false;
        }

        lpResetData->mpAISection = lpAISection;
        lpResetData->mPosition = lPosition;
        lpResetData->mDirection = lDirection;
        return true;
    }

    // ARTIST 82768908: projection onto a finite 3D portal segment.
    Vector3 ResetOnTrackManager::ComputeNearestPositionInSegment(Vector3 lPosition, Vector3 lStart, Vector3 lEnd)
    {
        using namespace rw::math::vpu;
        // tolerance 2^-16 = flt_820C3B40 (0x37800000), splatted at 0x82768944..60
        CGS_ASSERT_AT(!IsSimilar(lStart, lEnd, rw::math::vpu::VecFloat(1.5258789e-5f)), "!RwMath::IsSimilar( lLineStart, lLineEnd )", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 666);
        const ::Vector3 segment = lEnd - lStart;
        const ::Vector3 direction = Normalize(segment);
        const f32 distance = Dot(direction, lPosition - lStart);
        // NaN polarity (FX-AINAN2): `fcmpu distance, 0.0 ; ble -> return lStart` @0x82768A08/
        // 0x82768A0C is TAKEN on an unordered compare, so a NaN distance (a NaN position, or the
        // vrsqrtefp of a zero segment) answers the segment START; `distance <= 0` let it through
        // to `lStart + direction * NaN`. The end test (`vcmpgefp.` all-true @0x82768A3C) is false
        // for a NaN on both spellings.
        if (!(distance > 0.0f)) return lStart;
        if (distance * distance >= MagnitudeSquared(segment)) return lEnd;
        return lStart + direction * distance;
    }

    bool ResetOnTrackManager::UpdateResetOnTrackSectionUsingRoute(AICar* lpAICar)
    {
        using namespace rw::math::vpu;
        if (!lpAICar->HasValidRoute() || lpAICar->GetRoute()->GetNodeCount() < 2 || static_cast<s32>(lpAICar->meRouteFindingStyle) != 1) return false;
        u16 luRouteNodeIndex = static_cast<u16>(lpAICar->miNextRouteNodeIndex);
        if (luRouteNodeIndex == 0) luRouteNodeIndex = 1;
        const RouteNode* lpPrevNode = lpAICar->GetRoute()->GetNode(luRouteNodeIndex-1);
        const RouteNode* lpNextNode = lpAICar->GetRoute()->GetNode(luRouteNodeIndex);
        const u16 luSectionIndex = lpNextNode->muSectionIndex;
        const AISection* lpAISection = mpAISectionData->GetAISection(luSectionIndex);
        if (lpAISection->mu8NumPortals < 2 || lpAISection->IsInAir() || (lpAISection->mx8Flags & 0x02)) return false;   // DWARF call list: IsInAir only; 0x02 = KX_SECTION_FLAG_NO_RESET (AISectionsData.h:60)
        const u8 luEndPortal = lpNextNode->muPortalIndex;
        u8 luStartPortal = 255;
        for (s32 liPortalIndex = 0; liPortalIndex < lpAISection->mu8NumPortals; ++liPortalIndex)
            if (lpAISection->GetPortal(liPortalIndex)->GetLinkSectionIndex() == lpPrevNode->muSectionIndex) { luStartPortal = static_cast<u8>(liPortalIndex); break; }
        if (luStartPortal == 255 || luEndPortal == luStartPortal) return false;
        const ::Vector3 lPosition0 = lpAISection->GetPortal(luStartPortal)->GetPosition();
        const ::Vector3 lPosition1 = lpAISection->GetPortal(luEndPortal)->GetPosition();
        if (lpAICar->mbIsPlayer && !(Dot(lPosition1-lPosition0, lpAICar->GetVelocityDirection()) > KF_CAR_ROUTE_DIRECTION_TOLERANCE)) return false;
        lpAICar->UpdateResetOnTrackSection(static_cast<EResetSpeedType>(0), luSectionIndex, luStartPortal, luEndPortal);
        return true;
    }

    // ARTIST 82786338: reset pairs may redirect off-road/special sections;
    // ordinary sections need exactly two usable portals.
    void ResetOnTrackManager::UpdateResetOnTrackSectionUsingCurrentSection(AICar* lpAICar)
    {
        using namespace rw::math::vpu;
        u16 luCurrentSectionIndex = lpAICar->muBestSectionIndex;
        bool lbIsOverwrittenSection = false;
        bool lbUseOverwrittenSection = false;
        if (luCurrentSectionIndex == AICar::KI_INVALID_SECTION_INDEX) return;
        const SectionResetPair* lpSectionResetPair = 0;
        EResetSpeedType leResetSpeedType = static_cast<EResetSpeedType>(0);
        s32 liNumGoodPortalsFound = 0;
        u8 luFirstGoodPortalIndex = 0;
        u8 luSecondGoodPortalIndex = 1;
        for (s32 liJumpPairIndex = 0; liJumpPairIndex < mpAISectionData->GetSectionResetPairCount(); ++liJumpPairIndex)
        {
            lpSectionResetPair = mpAISectionData->GetSectionResetPair(liJumpPairIndex);
            if (luCurrentSectionIndex == lpSectionResetPair->muStartSectionIndex)
            {
                if (!lpAICar->mbIsInResetPairSection || lpSectionResetPair->IgnoreForSubsequentPairs())
                {
                    lbUseOverwrittenSection = true;
                    lpAICar->SetInResetPairSection(true);                                 // ARTIST 0x82786468
                    luCurrentSectionIndex = lpSectionResetPair->muResetSectionIndex;
                }
                lbIsOverwrittenSection = true;
                break;
            }
        }
        lpAICar->SetInResetPairSection(lbIsOverwrittenSection);                          // ARTIST 0x82786478
        const AISection* lpAISection = mpAISectionData->GetAISection(luCurrentSectionIndex);
        if (!lbUseOverwrittenSection)
        {
            for (u8 luPortalIndex = 0; luPortalIndex < lpAISection->mu8NumPortals; ++luPortalIndex)
            {
                const Portal* lpPortal = lpAISection->GetPortal(luPortalIndex);
                const AISection* lpLinkSection = mpAISectionData->GetAISection(lpPortal->GetLinkSectionIndex());
                if (!lpLinkSection->IsUnsuitableForResetOnTrackLink() || lpAISection->IsUnsuitableForResetOnTrackLink() || lpAICar->mbIsInShowtime)
                {
                    if (liNumGoodPortalsFound == 0) luFirstGoodPortalIndex = luPortalIndex; else luSecondGoodPortalIndex = luPortalIndex;
                    ++liNumGoodPortalsFound;
                }
            }
        }
        bool lbPortalsFound = (liNumGoodPortalsFound == 2);
        if (!((lpAICar->mbIsInShowtime && lbPortalsFound) || lbUseOverwrittenSection
              || (!lpAISection->IsInAir() && !(lpAISection->mx8Flags & 0x02) && lbPortalsFound)))   // ARTIST 0x827865C0..0x82786610; 0x02 = KX_SECTION_FLAG_NO_RESET (AISectionsData.h:60)
            return;
        const ::Vector3 lPosition0 = lpAISection->GetPortal(luFirstGoodPortalIndex)->GetPosition();
        const ::Vector3 lPosition1 = lpAISection->GetPortal(luSecondGoodPortalIndex)->GetPosition();
        CGS_ASSERT_AT(luFirstGoodPortalIndex != luSecondGoodPortalIndex, "luFirstGoodPortalIndex != luSecondGoodPortalIndex", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 2514);
        ::Vector3 lCarDirection;
        if (lbUseOverwrittenSection) lCarDirection = Normalize(lpAICar->GetPosition() - lpAISection->GetMiddle());
        else lCarDirection = lpAICar->GetVelocityDirection();
        if (lbUseOverwrittenSection)
        {
            CGS_ASSERT_AT(lpSectionResetPair, "lpSectionResetPair", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 2529);
            leResetSpeedType = lpSectionResetPair->GetResetSpeed();
        }
        u8 luStartPortal;
        u8 luEndPortal;
        if (Dot(lPosition1 - lPosition0, lCarDirection) > 0.0f)
        {
            luStartPortal = luFirstGoodPortalIndex;
            luEndPortal = luSecondGoodPortalIndex;
        }
        else
        {
            luStartPortal = luSecondGoodPortalIndex;
            luEndPortal = luFirstGoodPortalIndex;
        }
        lpAICar->UpdateResetOnTrackSection(leResetSpeedType, luCurrentSectionIndex, luStartPortal, luEndPortal);
    }

    // ARTIST 82778250: the packed XZ corners form four oriented edges.
    f32 ResetOnTrackManager::ComputeAISectionWidth(const AISection* lpSection, Vector2 lDirection)
    {
        const AISection::Vector2* corners = lpSection->mpaCorners;
        const Vector2 c0(corners[0].x, corners[0].y);
        const Vector2 c1(corners[1].x, corners[1].y);
        const Vector2 c2(corners[2].x, corners[2].y);
        const Vector2 c3(corners[3].x, corners[3].y);
        XMVECTOR v0 = __lvx(&c0, 0), v1 = __lvx(&c1, 0);
        XMVECTOR v2 = __lvx(&c2, 0), v3 = __lvx(&c3, 0);
        XMVECTOR a = __vsubfp(v1, v0), b = __vsubfp(v2, v1);
        XMVECTOR direction = lDirection.mV;
        f32 da = std::fabs(WidthDirectionDot(direction, a));
        f32 db = std::fabs(WidthDirectionDot(direction, b));
        f32 first, second;
        if (da > db)
        {
            first = WidthLength(b);
            second = WidthLength(__vsubfp(v0, v3));
        }
        else
        {
            first = WidthLength(a);
            second = WidthLength(__vsubfp(v3, v2));
        }
        return (first + second) * 0.5f;
    }

}

#undef CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_H
#undef CGS_ARTIST_FILE_CGSARRAY_H

// The reset placement strategies and the helpers they share (DWARF lines 700..2200, in that order).
namespace BrnAI
{
bool ResetOnTrackManager::PlayerIsLookingBackwards()
{
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);

    // No DWARF entry covers this function. ARTIST evaluates the camera's At row first (it stays in v127 across the
    // AICar::GetDirection call, 0x82778030), takes the VMX Dot (vmsum3fp128 0x82778040) and compares one lane as a
    // float (`lfs f13,0x50(r1) ; fcmpu cr6,f13,f0` 0x8277804C / 0x82778058), so the VecFloat is read out as a float.
    return rw::math::vpu::Dot(lpPlayerAICar->GetDirection(), mCamera.GetTransform().At()).GetFloat() < 0.0f;
}

void ResetOnTrackManager::EnsureAIIsDrivingSameDirectionAsPlayer(const AICar* lpPlayerAICar,
                                                                 ResetData* lpResetData)
{
    // No DWARF entry covers this function (ARTIST 0x82778088): the Dot stays a VecFloat and the test is the VMX record
    // compare against a splatted zero (`vcmpgtfp. v0,v0,v13` 0x827780E8), the sign flip the SDK's unary minus
    // (`vspltisw -1 ; vslw ; vxor`, 0x827780FC..0x82778108).
    if (rw::math::vpu::Dot(lpPlayerAICar->GetDirection(), lpResetData->mDirection) < 0.0f)
    {
        lpResetData->mDirection = -lpResetData->mDirection;
    }
}

bool ResetOnTrackManager::ConvertNodesToPositionAndDirection(const RouteNode* lpPrevNode, const RouteNode* lpNextNode,
                                                             f32 lfRoadSide, f32 lfResetDistance, ResetData* lpResetData)
{
    if (lpPrevNode == 0 || lpNextNode == 0)
    {
        return false;
    }

    CGS_ASSERT_AT(lpPrevNode != lpNextNode, "lpPrevNode != lpNextNode", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 708);

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "Converting nodes to position & direction\n";
    }

    const AISection* lpPrevSection = mpAISectionData->GetAISection(lpPrevNode->GetSectionIndex());
    const AISection* lpNextSection = mpAISectionData->GetAISection(lpNextNode->GetSectionIndex());
    lpResetData->mpAISection = lpNextSection;

    Vector3 lNextPortalPosition;
    Vector3 lPrevPortalPosition;
    Vector3 lDirection;

    const Portal* lPrevPortal = lpPrevSection->GetPortal(lpPrevNode->GetPortalIndex());
    const Portal* lNextPortal = lpNextSection->GetPortal(lpNextNode->GetPortalIndex());

    const BoundaryLine* lpPrevBoundaryLine = lPrevPortal->GetBoundaryLine(0);
    const BoundaryLine* lpNextBoundaryLine = lNextPortal->GetBoundaryLine(0);

    const Vector2 l2DBoundaryOut = lpPrevBoundaryLine->GetInterp(lfRoadSide);
    const Vector2 l2DBoundaryIn = lpNextBoundaryLine->GetInterp(lfRoadSide);

    if (rw::math::vpu::IsSimilar(l2DBoundaryIn, l2DBoundaryOut))
    {
        return false;
    }

    Convert2DVectorTo3D(l2DBoundaryOut, lPrevPortal->GetPosition().Y(), lPrevPortalPosition);
    Convert2DVectorTo3D(l2DBoundaryIn, lNextPortal->GetPosition().Y(), lNextPortalPosition);

    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);
    lpResetData->mPosition = DeterminePositionBetweenNodes(lPrevPortalPosition, lNextPortalPosition, lpPlayerAICar, lfResetDistance);

    CGS_ASSERT_AT(!rw::math::vpu::IsSimilar(lNextPortalPosition, lPrevPortalPosition),
                  "!RwMath::IsSimilar( lNextPortalPosition, lPrevPortalPosition )", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 758);
    lDirection = lNextPortalPosition - lPrevPortalPosition;
    lpResetData->mDirection = rw::math::vpu::Normalize(lDirection);

    return true;
}

bool ResetOnTrackManager::ResetAwayFromPlayer(ResetData* lpResetData)
{
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);
    Vector3 lPlayerPosition;
    lPlayerPosition = lpPlayerAICar->GetPosition();

    // Ten draws for a section whose middle is far enough away.
    for (s32 liRepeats = 0; liRepeats < 10; ++liRepeats)
    {
        const s32 liIndex = static_cast<s32>(lpPlayerAICar->GetRandomNumber() * mpAISectionData->GetAISectionCount());
        const AISection* lpSection = mpAISectionData->GetAISection(liIndex);
        Vector3 lResetPosition;
        lResetPosition = lpSection->GetMiddle();
        const f32 lfSeperation = rw::math::vpu::Magnitude(lResetPosition - lPlayerPosition);

        if (lfSeperation > KF_START_OUT_OF_RANGE)
        {
            lpResetData->mpAISection = lpSection;
            lpResetData->mPosition = lResetPosition;
            lpResetData->mDirection.Set(1.0f, 0.0f, 0.0f);
            return true;
        }
    }

    return false;
}

bool ResetOnTrackManager::ResetFixedDistanceBehindPlayer(ResetData* lpResetData,
                                                         f32 lfResetDistance)
{
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);

    // Both node slots are cleared ahead of the section test (ARTIST 0x8279065C `li r11,0`, the stw pair 0x82790664 /
    // 0x82790668, before the first `lhz`).
    const RouteNode* lpPrevNode = 0;
    const RouteNode* lpNextNode = 0;

    u16 luSection = lpPlayerAICar->muBestSectionIndex;
    if (luSection == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        luSection = lpPlayerAICar->muDefaultSectionIndex;
    }
    if (luSection == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        return false;
    }

    if (!ScanBackwardsAlongExtrapolatedRoute(lpPrevNode, lpNextNode, lfResetDistance,
                                             eExtrapolateType_RoadRage))
    {
        return ResetAwayFromPlayer(lpResetData);
    }

    if (!ConvertNodesToPositionAndDirection(lpPrevNode, lpNextNode, 0.5f, lfResetDistance,
                                            lpResetData))
    {
        return false;
    }

    lpResetData->mpAISection =
        mpAISectionData.operator->()->GetAISection(lpNextNode->muSectionIndex);

    // The two dev-log lines, each gated on bit 0 of gxMessageFilterFlags (`ld ; clrldi 63 ; cmpldi ; beq`,
    // 0x82790714..0x82790728 and 0x82790760..0x8279076C): the direction before and the pose after
    // Ensure*. Strings 0x820C7F80 "<AI> Inital direction " (sic), 0x820C7F60 "<AI> Car trying to start at ",
    // 0x820C7F54 " facing ", 0x82001CC4 "\n"; the vectors go out through operator<<(Vector3) 0x82203F70.
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "<AI> Inital direction " << lpResetData->mDirection << "\n";
    }

    EnsureAIIsDrivingSameDirectionAsPlayer(lpPlayerAICar, lpResetData);

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "<AI> Car trying to start at " << lpResetData->mPosition << " facing "
                                   << lpResetData->mDirection << "\n";
    }
    return true;
}

bool ResetOnTrackManager::ResetFixedDistanceAheadOfPlayer(ResetData* lpResetData,
                                                          f32 lfResetDistance)
{
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);

    // Both node slots are cleared ahead of the section test (ARTIST 0x827907FC `li r11,0` and the two stw at
    // 0x82790804 / 0x82790808 sit before the first `lhz`).
    const RouteNode* lpPrevNode = 0;
    const RouteNode* lpNextNode = 0;

    if (lpPlayerAICar->GetBestSectionIndex() == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        return false;
    }

    if (!ScanForwardsAlongExtrapolatedRoute(lpPrevNode, lpNextNode, lfResetDistance))
    {
        return ResetAwayFromPlayer(lpResetData);
    }

    if (!ConvertNodesToPositionAndDirection(lpPrevNode, lpNextNode, 0.5f, lfResetDistance,
                                            lpResetData))
    {
        return false;
    }

    lpResetData->mpAISection =
        mpAISectionData.operator->()->GetAISection(lpNextNode->muSectionIndex);

    EnsureAIIsDrivingSameDirectionAsPlayer(lpPlayerAICar, lpResetData);

    // The direction is reversed with the SDK's unary minus: `vspltisw -1 ; vslw` builds the sign mask and a vxor flips
    // all four lanes (ARTIST 0x827908C8..0x827908DC).
    lpResetData->mDirection = -lpResetData->mDirection;
    return true;
}

bool ResetOnTrackManager::ResetFixedDistanceBehindPlayerAtStartOfRace(ResetData* lpResetData,
                                                                      f32 lfResetDistance,
                                                                      EGlobalRaceCarIndex leCarIndex)
{
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);

    u16 luSection = lpPlayerAICar->muBestSectionIndex;
    if (luSection == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        luSection = lpPlayerAICar->muDefaultSectionIndex;
    }
    if (luSection == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        return false;
    }

    const RouteNode* lpPrevNode = 0;
    const RouteNode* lpNextNode = 0;

    if (!ScanBackwardsAlongExtrapolatedRoute(lpPrevNode, lpNextNode, lfResetDistance,
                                             eExtrapolateType_RaceStart))
    {
        return ResetNearRoutelessPlayer(lpResetData);
    }

    const f32 lfRoadSide = GetRoadSideForStartingLine(lpNextNode, static_cast<s32>(leCarIndex));

    if (!ConvertNodesToPositionAndDirection(lpPrevNode, lpNextNode, lfRoadSide, lfResetDistance,
                                            lpResetData))
    {
        return false;
    }

    lpResetData->mpAISection =
        mpAISectionData.operator->()->GetAISection(lpNextNode->muSectionIndex);
    return true;
}

f32 ResetOnTrackManager::GetRoadSideForStartingLine(const RouteNode* lpNextNode, s32 liRaceCarIndex)
{
    const AISection* lpNextSection = mpAISectionData->GetAISection(lpNextNode->GetSectionIndex());
    const Portal* lNextPortal = lpNextSection->GetPortal(lpNextNode->GetPortalIndex());
    const BoundaryLine* lpNextBoundaryLine = lNextPortal->GetBoundaryLine(0);
    const float lfRoadWidth = lpNextBoundaryLine->GetLength();

    if (lfRoadWidth == 0.0f)
    {
        return 0.5f;
    }

    f32 lfInterp = mRandom.RandomFloat(-1.0f, 1.0f) + KF_RESET_SIDE_STEP / lfRoadWidth;
    lfInterp = rw::math::fpu::Clamp(lfInterp, -0.25f, 0.25f);

    // Odd cars start on the other side of the road.
    if ((liRaceCarIndex & 1) != 0)
    {
        return 0.5f - lfInterp;
    }
    return lfInterp + 0.5f;
}

bool ResetOnTrackManager::ResetAheadFromSideTurnings(ResetData* lpResetData)
{
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);

    u16 luSection = lpPlayerAICar->muBestSectionIndex;
    if (luSection == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        luSection = lpPlayerAICar->muDefaultSectionIndex;
    }
    if (luSection == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        return false;
    }

    if (ScanForwardsAndAlongJunction(lpResetData))
    {
        return true;
    }

    f32 lfResetDistance = lpPlayerAICar->GetRandomNumber() * KF_RESET_AHEAD_VARIABILITY +
                          KF_NEAR_PLAYER_RESET_AHEAD_DISTANCE;

    const RouteNode* lpPrevNode = 0;
    const RouteNode* lpNextNode = 0;

    if (!ScanForwardsAlongExtrapolatedRoute(lpPrevNode, lpNextNode, lfResetDistance))
    {
        if (PlayerIsLookingBackwards())
        {
            return false;
        }

        lfResetDistance = KF_MIN_RESET_DISTANCE_BEHIND;
        if (!ScanBackwardsAlongExtrapolatedRoute(lpPrevNode, lpNextNode, lfResetDistance,
                                                 eExtrapolateType_RoadRage))
        {
            return ResetAwayFromPlayer(lpResetData);
        }
    }

    if (!ConvertNodesToPositionAndDirection(lpPrevNode, lpNextNode, 0.5f, lfResetDistance,
                                            lpResetData))
    {
        return ResetAwayFromPlayer(lpResetData);
    }

    EnsureAIIsDrivingSameDirectionAsPlayer(lpPlayerAICar, lpResetData);

    lpResetData->mpAISection =
        mpAISectionData.operator->()->GetAISection(lpNextNode->muSectionIndex);
    return true;
}

bool ResetOnTrackManager::ResetNearRoutelessPlayer(ResetData* lpResetData)
{
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);
    const u16 liResetOnTrackIndex = lpPlayerAICar->GetResetOnTrackSectionIndex();

    if (liResetOnTrackIndex == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "<AI> routeless fail\n";
        }
        return false;
    }

    Vector3 lNextPortal;
    Vector3 lPrevPortal;

    lpResetData->mpAISection = mpAISectionData->GetAISection(liResetOnTrackIndex);
    lPrevPortal = lpResetData->mpAISection->GetPortal(lpPlayerAICar->GetResetOnTrackStartPortal())->GetPosition();
    lNextPortal = lpResetData->mpAISection->GetPortal(lpPlayerAICar->GetResetOnTrackEndPortal())->GetPosition();

    CGS_ASSERT_AT(!rw::math::vpu::IsSimilar(lNextPortal, lPrevPortal),
                  "!RwMath::IsSimilar( lNextPortal, lPrevPortal )", CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE, 1199);

    lpResetData->mPosition = lPrevPortal;
    lpResetData->mDirection = rw::math::vpu::Normalize(lNextPortal - lPrevPortal);

    Vector3 lPlayerRelativePosition = lpResetData->mPosition - lpPlayerAICar->GetPosition();
    if (!rw::math::vpu::IsZero(lPlayerRelativePosition))
    {
        lPlayerRelativePosition = rw::math::vpu::Normalize(lPlayerRelativePosition);
    }

    const f32 lfAheadness = rw::math::vpu::Dot(lPlayerRelativePosition, lpPlayerAICar->GetDirection());
    if (lfAheadness > 0.0f)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "<AI> Car tried to start ahead of player. Forced behind instead.\n";
        }

        const f32 KF_DISTANCE_BEHIND_PLAYER = 20.0f;   // DWARF :1228, 0x820C4890
        lpResetData->mPosition = lpPlayerAICar->GetPosition() - lpPlayerAICar->GetDirection() * KF_DISTANCE_BEHIND_PLAYER;
    }

    return true;
}

bool ResetOnTrackManager::ScanBackwardsAlongExtrapolatedRoute(const RouteNode*& lpPrevNode, const RouteNode*& lpNextNode,
                                                              f32 lfResetDistance, EExtrapolateType leExtrapolateType)
{
    ExtrapolatedIndexArray lGeneratedForwardIndices;
    ExtrapolatedIndexArray lGeneratedIndices;
    Vector2 lPlayerPosition;
    Vector2 lPlayerDirection;
    s32 liForwardSectionsGenerated;
    s32 liSectionsGenerated;
    s32 liResetNodeIndex;
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);

    lGeneratedIndices.Construct(16);
    lGeneratedForwardIndices.Construct(16);

    Convert3DVectorTo2D(lpPlayerAICar->GetDirection(), lPlayerDirection);
    Convert3DVectorTo2D(lpPlayerAICar->GetPosition(), lPlayerPosition);

    liForwardSectionsGenerated = RacingLineGenerator::ExtrapolateRouteForwards(
        1, lpPlayerAICar->GetBestSectionIndex(), lPlayerDirection, lPlayerPosition,
        mpAISectionData.GetMemoryResource(), lGeneratedForwardIndices);

    const u32 luExtrapolationLength = (leExtrapolateType == eExtrapolateType_RaceStart) ? 16 : 8;
    liSectionsGenerated = RacingLineGenerator::ExtrapolateRouteBackwards(
        luExtrapolationLength, lpPlayerAICar->GetBestSectionIndex(), lPlayerDirection, lPlayerPosition,
        mpAISectionData.GetMemoryResource(), lGeneratedIndices);
    liSectionsGenerated += liForwardSectionsGenerated;

    if (liSectionsGenerated > 1)
    {
        u32 luNextAISectionIndex;
        u32 luNextAIPortalIndex;

        if (liForwardSectionsGenerated != 0)
        {
            luNextAISectionIndex = lGeneratedForwardIndices[0].muSection;
            luNextAIPortalIndex = lGeneratedForwardIndices[0].muPortal;
            liResetNodeIndex = 0;
        }
        else
        {
            luNextAISectionIndex = lGeneratedIndices[0].muSection;
            luNextAIPortalIndex = lGeneratedIndices[0].muPortal;
            liResetNodeIndex = 1;
        }

        lpPrevNode = 0;
        lpNextNode = 0;

        f32 lfBestSeparation = 0.0f;

        for (; liResetNodeIndex < liSectionsGenerated - 1; ++liResetNodeIndex)
        {
            Vector2 lNextPosition;
            Vector2 lPrevPosition;
            const u32 luPrevAISectionIndex = lGeneratedIndices[liResetNodeIndex].muSection;
            const u32 luPrevAIPortalIndex = lGeneratedIndices[liResetNodeIndex].muPortal;
            const AISection* lpNextSection = mpAISectionData->GetAISection(luNextAISectionIndex);
            const AISection* lpPrevSection = mpAISectionData->GetAISection(luPrevAISectionIndex);

            lNextPosition = lpNextSection->GetPortal(static_cast<u8>(luNextAIPortalIndex))->GetPosition2D();
            lPrevPosition = lpPrevSection->GetPortal(static_cast<u8>(luPrevAIPortalIndex))->GetPosition2D();

            const f32 lfSeparationFromPlayer = rw::math::vpu::Dot(lPlayerDirection, lPrevPosition - lPlayerPosition);

            if (!(lfSeparationFromPlayer > lfBestSeparation))
            {
                lfBestSeparation = lfSeparationFromPlayer;

                mHelperNodeNext.Construct(lNextPosition.X(), lNextPosition.Y(), static_cast<u16>(luNextAISectionIndex), static_cast<u8>(luNextAIPortalIndex));
                mHelperNodePrev.Construct(lPrevPosition.X(), lPrevPosition.Y(), static_cast<u16>(luPrevAISectionIndex), static_cast<u8>(luPrevAIPortalIndex));
                lpNextNode = &mHelperNodeNext;
                lpPrevNode = &mHelperNodePrev;

                if (lfSeparationFromPlayer < lfResetDistance)
                {
                    if (!rw::math::vpu::IsSimilar(lpPrevNode->GetPosition(), lpNextNode->GetPosition()))
                    {
                        return true;
                    }
                }
                else
                {
                    luNextAISectionIndex = luPrevAISectionIndex;
                    luNextAIPortalIndex = luPrevAIPortalIndex;
                }
            }
        }

        // The road ran out: a road rage reset accepts the best pair, once it is out of sight.
        if (leExtrapolateType == eExtrapolateType_RoadRage && lpNextNode != 0 && lpPrevNode != 0)
        {
            const f32 KF_CLOSE_ENOUGH_TO_BE_VISIBLE = -10.0f;   // DWARF :1430, 0x82013A7C
            if (lfBestSeparation < KF_CLOSE_ENOUGH_TO_BE_VISIBLE)
            {
                return true;
            }
        }
    }

    return false;
}

bool ResetOnTrackManager::ScanForwardsAlongExtrapolatedRoute(const RouteNode*& lpPrevNode, const RouteNode*& lpNextNode,
                                                             f32 lfResetDistance)
{
    ExtrapolatedIndexArray lGeneratedIndices;
    Vector2 lPlayerPosition;
    Vector2 lPlayerDirection;
    s32 liSectionsGenerated;
    s32 liResetNodeIndex;
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);

    lGeneratedIndices.Construct(16);

    Convert3DVectorTo2D(lpPlayerAICar->GetDirection(), lPlayerDirection);
    Convert3DVectorTo2D(lpPlayerAICar->GetPosition(), lPlayerPosition);

    liSectionsGenerated = RacingLineGenerator::ExtrapolateRouteForwards(
        16, lpPlayerAICar->GetBestSectionIndex(), lPlayerDirection, lPlayerPosition,
        mpAISectionData.GetMemoryResource(), lGeneratedIndices);

    if (liSectionsGenerated > 1)
    {
        u32 luNextAISectionIndex = lGeneratedIndices[0].muSection;
        u32 luNextAIPortalIndex = lGeneratedIndices[0].muPortal;

        for (liResetNodeIndex = 1; liResetNodeIndex < liSectionsGenerated - 1; ++liResetNodeIndex)
        {
            Vector2 lNextPosition;
            Vector2 lPrevPosition;
            const u32 luPrevAISectionIndex = lGeneratedIndices[liResetNodeIndex].muSection;
            const u32 luPrevAIPortalIndex = lGeneratedIndices[liResetNodeIndex].muPortal;
            const AISection* lpNextSection = mpAISectionData->GetAISection(luNextAISectionIndex);
            const AISection* lpPrevSection = mpAISectionData->GetAISection(luPrevAISectionIndex);

            if (!lpNextSection->IsAIShortcut() && !lpNextSection->IsShortcut())
            {
                lNextPosition = lpNextSection->GetPortal(static_cast<u8>(luNextAIPortalIndex))->GetPosition2D();
                lPrevPosition = lpPrevSection->GetPortal(static_cast<u8>(luPrevAIPortalIndex))->GetPosition2D();

                mHelperNodeNext.Construct(lNextPosition.X(), lNextPosition.Y(), static_cast<u16>(luNextAISectionIndex), static_cast<u8>(luNextAIPortalIndex));
                mHelperNodePrev.Construct(lPrevPosition.X(), lPrevPosition.Y(), static_cast<u16>(luPrevAISectionIndex), static_cast<u8>(luPrevAIPortalIndex));
                lpNextNode = &mHelperNodeNext;
                lpPrevNode = &mHelperNodePrev;

                const f32 lfSeparationFromPlayer = rw::math::vpu::Dot(lPlayerDirection, lPrevPosition - lPlayerPosition);

                if (lfSeparationFromPlayer > lfResetDistance)
                {
                    if (!rw::math::vpu::IsSimilar(lpPrevNode->GetPosition(), lpNextNode->GetPosition()))
                    {
                        return true;
                    }
                }
                else
                {
                    luNextAISectionIndex = luPrevAISectionIndex;
                    luNextAIPortalIndex = luPrevAIPortalIndex;
                }
            }
        }
    }

    return false;
}

Vector3 ResetOnTrackManager::InterpolatePositionFromAngle(Vector2 lPlayerPosition, Vector2 lPlayerDirection,
                                                          Vector3 lEntranceNodePosition, Vector3 lExitNodePosition,
                                                          f32 lfAngleToJoin)
{
    Vector2 lVectorFromPlayer = BrnMath::Flatten(lEntranceNodePosition) - lPlayerPosition;
    if (rw::math::vpu::IsZero(lVectorFromPlayer))
    {
        return lExitNodePosition;
    }
    lVectorFromPlayer = rw::math::vpu::Normalize(lVectorFromPlayer);
    const f32 lfEntranceDot = rw::math::vpu::Abs(rw::math::vpu::Dot(lVectorFromPlayer, lPlayerDirection));

    lVectorFromPlayer = BrnMath::Flatten(lExitNodePosition) - lPlayerPosition;
    if (rw::math::vpu::IsZero(lVectorFromPlayer))
    {
        return lExitNodePosition;
    }
    lVectorFromPlayer = rw::math::vpu::Normalize(lVectorFromPlayer);
    const f32 lfExitDot = rw::math::vpu::Abs(rw::math::vpu::Dot(lVectorFromPlayer, lPlayerDirection));

    const f32 lfRange = lfExitDot - lfEntranceDot;
    if (lfRange == 0.0f)
    {
        return lExitNodePosition;
    }

    const f32 lfUse = lfAngleToJoin - lfEntranceDot;
    const f32 lfInterp = lfUse / lfRange;
    if (lfInterp < 0.0f)
    {
        return lEntranceNodePosition;
    }
    if (lfInterp > 1.0f)
    {
        return lExitNodePosition;
    }

    return rw::math::vpu::Lerp(lEntranceNodePosition, lExitNodePosition, rw::math::vpu::VecFloat(lfInterp));
}

bool ResetOnTrackManager::ScanForwardsAndAlongJunction(ResetData* lpResetData)
{
    s32 liLastNodeIndex;
    const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);
    const Route* lpRoute = lpPlayerAICar->GetRoute();
    s32 liPlayerNextNodeIndex = lpPlayerAICar->GetNextRouteNodeIndex();

    if (liPlayerNextNodeIndex > 0)
    {
        --liPlayerNextNodeIndex;
    }
    liLastNodeIndex = lpRoute->GetNodeCount() - 1;

    // Drawn and never used, on the console too.
    const f32 lfResetAheadDistance = lpPlayerAICar->GetRandomNumber() * KF_RESET_AHEAD_VARIABILITY + KF_NEAR_PLAYER_RESET_AHEAD_DISTANCE;
    (void)lfResetAheadDistance;

    s32 liResetNodeIndex;
    bool lbJunctionFound = false;
    const AISection* lpJunctionSection;
    const AISection* lpEntrySection = 0;
    const RouteNode* lpNextNode;

    for (liResetNodeIndex = liPlayerNextNodeIndex; liResetNodeIndex < liLastNodeIndex; ++liResetNodeIndex)
    {
        lpNextNode = lpRoute->GetNode(liResetNodeIndex);
        const s32 liCurrentSectionIndex = lpNextNode->GetSectionIndex();
        lpJunctionSection = mpAISectionData->GetAISection(liCurrentSectionIndex);
        const f32 lfDistanceFromCar = rw::math::vpu::Magnitude(lpPlayerAICar->GetPosition() - lpJunctionSection->GetMiddle());

        if (!(lfDistanceFromCar < KF_TOO_CLOSE_TO_JOIN_FROM_SIDE) && lpJunctionSection->IsJunction())
        {
            lbJunctionFound = true;
            break;
        }
        lpEntrySection = lpJunctionSection;
    }

    if (!lbJunctionFound || lpEntrySection == 0)
    {
        return false;
    }

    const Vector2 lJunctionMiddle = BrnMath::Flatten(lpJunctionSection->GetMiddle());

    ++liResetNodeIndex;
    if (liResetNodeIndex >= lpRoute->GetNodeCount())
    {
        return false;
    }

    const s32 liNextSectionIndex = lpRoute->GetNode(liResetNodeIndex)->GetSectionIndex();
    const AISection* lpSectionAfterJunction = mpAISectionData->GetAISection(liNextSectionIndex);
    const Vector2 lSectionAfterJunctionMiddle = BrnMath::Flatten(lpSectionAfterJunction->GetMiddle());

    Vector2 lfRouteDirection = lSectionAfterJunctionMiddle - lJunctionMiddle;
    if (rw::math::vpu::IsZero(lfRouteDirection))
    {
        return false;
    }
    lfRouteDirection = rw::math::vpu::Normalize(lfRouteDirection);

    // The side road that runs back into the junction.
    s32 liPortal;
    f32 lfBestAheadness = 0.0f;
    const AISection* lpSideRouteSection = 0;
    Vector3 lDirection3D;
    Vector3 lEntranceNodePosition;
    lEntranceNodePosition.SetZero();

    for (liPortal = 0; liPortal < lpJunctionSection->GetPortalCount(); ++liPortal)
    {
        const AISection* lpNeighbourAISection =
            mpAISectionData->GetAISection(lpJunctionSection->GetPortal(static_cast<u8>(liPortal))->GetLinkSectionIndex());

        if (lpNeighbourAISection == lpEntrySection || lpNeighbourAISection->IsShortcut())
        {
            continue;
        }

        const Vector2 lNeighboutMiddle = BrnMath::Flatten(lpNeighbourAISection->GetMiddle());
        Vector2 lExitDirection = lJunctionMiddle - lNeighboutMiddle;
        if (rw::math::vpu::IsZero(lExitDirection))
        {
            continue;
        }

        lExitDirection = rw::math::vpu::Normalize(lExitDirection);
        f32 lfAheadness = rw::math::vpu::Dot(lfRouteDirection, lExitDirection);
        if (lfAheadness < 0.0f)
        {
            continue;
        }

        lfAheadness = rw::math::vpu::Abs(lfAheadness);
        if (lfAheadness > lfBestAheadness)
        {
            lfBestAheadness = lfAheadness;
            lpSideRouteSection = lpNeighbourAISection;
            lEntranceNodePosition = lpJunctionSection->GetPortal(static_cast<u8>(liPortal))->GetPosition();
        }
    }

    if (lpSideRouteSection == 0)
    {
        return false;
    }

    // Out along it until the join point leaves the player's 20 degree cone.
    s32 liSideScan;
    const s32 KI_SIDE_SCAN_BAIL_OUT = 10;
    const AISection* lpNextSideRouteSection;
    const Vector2 lPlayerDirection = BrnMath::Flatten(lpPlayerAICar->GetDirection());
    Vector3 lExitNodePosition;
    lExitNodePosition.SetZero();

    for (liSideScan = 0; liSideScan < KI_SIDE_SCAN_BAIL_OUT; ++liSideScan)
    {
        f32 lfBestDistanceToMiddle = 0.0f;
        lpNextSideRouteSection = 0;

        for (liPortal = 0; liPortal < lpSideRouteSection->GetPortalCount(); ++liPortal)
        {
            const AISection* lpNeighbourAISection =
                mpAISectionData->GetAISection(lpSideRouteSection->GetPortal(static_cast<u8>(liPortal))->GetLinkSectionIndex());

            if (lpNeighbourAISection != lpJunctionSection)
            {
                const Vector2 lNeighbourMiddle = BrnMath::Flatten(lpNeighbourAISection->GetMiddle());
                const f32 lfDistanceToJunction = rw::math::vpu::Magnitude(lNeighbourMiddle - lJunctionMiddle);

                if (lfDistanceToJunction > lfBestDistanceToMiddle)
                {
                    lfBestDistanceToMiddle = lfDistanceToJunction;
                    lpNextSideRouteSection = lpNeighbourAISection;
                    lExitNodePosition = lpSideRouteSection->GetPortal(static_cast<u8>(liPortal))->GetPosition();
                }
            }
        }

        if (lpNextSideRouteSection == 0)
        {
            return false;
        }
        lpSideRouteSection = lpNextSideRouteSection;

        Vector2 lVectorFromPlayer = BrnMath::Flatten(lExitNodePosition - lpPlayerAICar->GetPosition());
        if (!rw::math::vpu::IsZero(lVectorFromPlayer))
        {
            lVectorFromPlayer = rw::math::vpu::Normalize(lVectorFromPlayer);
            const f32 lfOffset = rw::math::vpu::Abs(rw::math::vpu::Dot(lVectorFromPlayer, lPlayerDirection));
            if (lfOffset < KF_ANGLE_TO_JOIN_FROM_SIDE_ROAD)
            {
                break;
            }
            lEntranceNodePosition = lExitNodePosition;
        }
    }

    lpResetData->mPosition = InterpolatePositionFromAngle(BrnMath::Flatten(lpPlayerAICar->GetPosition()), lPlayerDirection,
                                                          lEntranceNodePosition, lExitNodePosition, KF_ANGLE_TO_JOIN_FROM_SIDE_ROAD);

    // Not where the player would see it pop in.
    if (rw::math::vpu::Magnitude(lpResetData->mPosition - lpPlayerAICar->GetPosition()) < KF_TOO_CLOSE_DISTANCE)
    {
        return false;
    }

    f32 lfAheadness;
    Vector3 lRelativePosition = lpResetData->mPosition - lpPlayerAICar->GetPosition();
    const f32 lfSeparation = rw::math::vpu::Magnitude(lRelativePosition);
    if (!rw::math::vpu::IsZero(lRelativePosition))
    {
        lRelativePosition = rw::math::vpu::Normalize(lRelativePosition);
    }
    lfAheadness = rw::math::vpu::Dot(lRelativePosition, lpPlayerAICar->GetDirection());

    if (lfAheadness < KF_ASSUMED_FOV_FOR_RESET_AHEAD && lfSeparation < KF_TOO_CLOSE_TO_SPAWN_IN_VIEW)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Pop up prevented\n";
        }
        return false;
    }

    lDirection3D = lEntranceNodePosition - lExitNodePosition;
    lpResetData->mDirection = lDirection3D;
    if (!rw::math::vpu::IsZero(lDirection3D))
    {
        lpResetData->mpAISection = lpNextSideRouteSection;
        lpResetData->mDirection = rw::math::vpu::Normalize(lDirection3D);
        return true;
    }

    return false;
}

Vector3 ResetOnTrackManager::DeterminePositionBetweenNodes(Vector3 lPrevPortalPosition,
                                                           Vector3 lNextPortalPosition,
                                                           const AICar* lpPlayerAICar,
                                                           f32 lfResetDistance)
{
    Vector2 lPlayerDirection;
    Vector2 lPlayerPosition;
    lPlayerDirection.SetZero();
    lPlayerPosition.SetZero();
    Convert3DVectorTo2D(lpPlayerAICar->GetPosition(), lPlayerPosition);
    Convert3DVectorTo2D(lpPlayerAICar->GetDirection(), lPlayerDirection);

    Vector2 lRelativePosition = BrnMath::Flatten(lPrevPortalPosition) - lPlayerPosition;
    const f32 lfSeparationFromPrev = rw::math::vpu::Dot(lRelativePosition, lPlayerDirection);

    lRelativePosition = BrnMath::Flatten(lNextPortalPosition) - lPlayerPosition;
    const f32 lfSeparationFromNext = rw::math::vpu::Dot(lRelativePosition, lPlayerDirection);

    const f32 lfGap = lfSeparationFromNext - lfSeparationFromPrev;
    f32 lfStep = lfResetDistance - lfSeparationFromPrev;
    if (lfGap == 0.0f)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "<AI> Nodes in same place\n";
        }
        return lPrevPortalPosition;
    }

    lfStep /= lfGap;

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "Lerping " << lfStep << " from " << lfSeparationFromPrev
                                   << " to " << lfSeparationFromNext << "\n";
    }

    if (lfStep < 0.0f)
    {
        return lPrevPortalPosition;
    }
    if (lfStep > 1.0f)
    {
        return lNextPortalPosition;
    }

    return rw::math::vpu::Lerp(lPrevPortalPosition, lNextPortalPosition, rw::math::vpu::VecFloat(lfStep));
}

}   // namespace BrnAI

#undef CGS_ARTIST_UNITY_BRNRESETONTRACKMANAGER_CPP_FILE
