#include <float.h>
// BrnSatNavIcon.cpp
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The out-of-line BrnGui::CrashNavMapIcon
// members the X360 emits as real functions:
//   operator=                 @0x8244BA18 -- the implicit copy-assign (both bases, then the members)
//   Construct`adjustor{144}'  @0x827DD610 -- the compiler's thunk for the map-icon vtable's Construct slot
//   Construct                 @0x824481A8 -- the constructor (this = the element)
//
// The icon's inline Set*/Get* mutators stay in the header (the X360 emits them inline at
// the call sites).

#include "GameSource/Gui/SatNav/BrnSatNavIcon.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"           // [H3c] CGS_ASSERT (the Construct/Prepare asserts)
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"            // [H3c] BrnFlapt::FileRef (Prepare)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"      // [F3] CgsCore::SPrintf (the Update commit)

#include <cfloat>    // [H3c] FLT_MAX poison (Construct @0x82448340 stores 3.4028235e38)
#define CGS_ARTIST_BRNSATNAVICON_FILE "..\\..\\..\\GameSource\\Gui/SatNav/BrnSatNavIcon.cpp"
namespace BrnGui
{

// @ 0x82F25A00 -- the per-IconState Flapt animation-label table SatNavMapIcon::SetState
// indexes (53 entries, E_ICONSTATE_COUNT). Strings read off the X360 image (H3b
// h3b_dump.txt); repeated pointers in the image (e.g. the five "Invisible" rows) are
// faithful -- those states share a label.
const char* const gaSatNavStateLabels[MapIconBrnBase::E_ICONSTATE_COUNT] =
{
    "Invisible",                        //  0 E_ICONSTATE_INVISIBLE
    "Offline_Player_Yellow",            //  1 E_ICONSTATE_PLAYER_OFFLINE
    "Player_Yellow",                    //  2 E_ICONSTATE_PLAYER_ONLINE
    "Player_Yellow",                    //  3 E_ICONSTATE_PLAYER_YELLOW
    "Player_Red",                       //  4
    "Player_Blue",                      //  5
    "Player_Pink",                      //  6
    "Player_Green",                     //  7
    "Player_Orange",                    //  8
    "Player_Purple",                    //  9
    "Player_Cyan",                      // 10
    "Player_White",                     // 11
    "Player_Gray",                      // 12
    "Player_Black",                     // 13
    "Offline_Rival_Red",                // 14 E_ICONSTATE_RIVAL
    "Rival_Yellow",                     // 15
    "Rival_Red",                        // 16
    "Rival_Blue",                       // 17
    "Rival_Pink",                       // 18
    "Rival_Green",                      // 19
    "Rival_Orange",                     // 20
    "Rival_Purple",                     // 21
    "Rival_Cyan",                       // 22
    "Rival_White",                      // 23
    "Rival_Gray",                       // 24
    "Rival_Black",                      // 25
    "SatNav_Landmark",                  // 26
    "SatNav_LandmarkBeaten",            // 27
    "SatNav_TrackedLandmark",           // 28
    "SatNav_TrackedLandmarkBeaten",     // 29
    "SatNav_FinSmallLandmark",          // 30
    "SatNav_PendingFinSmallLandmark",   // 31
    "SatNav_StartLandmark",             // 32
    "SatNav_PendingLandmark",           // 33
    "CrashNav_landmarkFin",             // 34
    "CrashNav_landmarkStart",           // 35
    "Invisible",                        // 36 E_ICONSTATE_CRASHNAV_JUNKYARD
    "Invisible",                        // 37 E_ICONSTATE_CRASHNAV_BODYSHOP
    "Invisible",                        // 38 E_ICONSTATE_CRASHNAV_GAS_STATION
    "Invisible",                        // 39 E_ICONSTATE_CRASHNAV_PAINT_SHOP
    "CrashNav_landmarkFin",             // 40 E_ICONSTATE_SATNAV_FREEBURN_CHALLENGE
    "SatNav_JunkyardSmall",             // 41
    "SatNav_AutoPartSmall",             // 42 E_ICONSTATE_SATNAV_CAR_PARK
    "SatNav_BodyShopSmall",             // 43
    "SatNav_GasStationSmall",           // 44
    "SatNav_PaintShopSmall",            // 45
    "CrashNav_StartPoint",              // 46
    "CrashNav_FinishPoint",             // 47
    "CrashNav_Checkpoint",              // 48
    "PreRace_StartPoint",               // 49
    "PreRace_FinishPoint",              // 50
    "invisible",                        // 51 E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_START_POINT
    "invisible",                        // 52 E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_FINISH_POINT
};

// @ 0x82448310
void CrashNavMapIcon::SetIconText(const char* lpcText, bool lbAlreadyLocalised)
{
    // Nested tests: three tail calls on the field (ARTIST forms &mIconText once, @0x82448314).
    if (lpcText != 0)
    {
        if (lbAlreadyLocalised)
            mIconText.SetLocalisedText(lpcText, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
        else
            mIconText.SetText(lpcText);
    }
    else
    {
        mIconText.SetText("");
    }
}

// @ 0x824481A8 [F3 2026-08-29 LANDED] -- the crash-nav icon's constructor. Every offset in the X360 body is
// element-relative, so `this` is the CrashNavMapIcon itself (the GuiComponent base at +0): CrashNavMapIcon::Construct
// overrides the slot-0 virtual of both bases, and the map-icon vtable holds the 8-byte `Construct'adjustor{144}'`
// 0x827DD610 (`addi r3,r3,-0x90 ; b 0x824481A8`) that the compiler emits for it.
//
//   asserts        name / state interface non-null           (:146 / :147 on the console)
//   0x824482B8     CgsGui::GuiComponent::Construct(this, name, iface, parentName)
//   0x824482DC     (**(this+0xC4))(this+0xC4, "Icon", iface, this+4)
//                    -- the embedded TextField's OWN virtual Construct (slot 0), parented
//                       to the element's composed name (this+4 == macName, which the base
//                       Construct has just filled in).
//   0x824482E4     stw   0,        0xB8   -> meState             = 0 (INVISIBLE)
//   0x824482F4     stfs  flt_82001CC0,  0xB0   -> mfRotationInRadians = 0.0f
//   0x824482F8/FC  stb   1,        0x1EC/0x1ED -> mbIsDirty / mbDirtyIconState
//   0x82448304     stfs  flt_820037C8,  0xB4   -> mfAlpha             = -1.0f
//
// Both float constants were read out of the image (0x82001CC0 == 0x00000000 == 0.0f,
// 0x820037C8 == 0xBF800000 == -1.0f). The -1.0f alpha is the SAME poison Update tests against
// (`if (mfAlpha > -1.0f)`). Store order is the console's, not "tidied".
void CrashNavMapIcon::Construct(const char* lpcName,
                                CgsGui::StateInterface* lpStateInterface,
                                const char* lpcParentName)
{
    CGS_ASSERT_STREAM_AT(lpcName != 0,
    "Invalid name passed to CrashNavMapIcon::Construct()", CGS_ARTIST_BRNSATNAVICON_FILE, 146);            // :146 (non-gating)
    CGS_ASSERT_STREAM_AT(lpStateInterface != 0,
    "Invalid StateInterface passed to CrashNavMapIcon::Construct()", CGS_ARTIST_BRNSATNAVICON_FILE, 147);  // :147 (non-gating)

    CgsGui::GuiComponent::Construct(lpcName, lpStateInterface, lpcParentName);

    mIconText.Construct("Icon", lpStateInterface, GetName());

    meState             = MapIconBrnBase::E_ICONSTATE_INVISIBLE;   // stw 0, 0xB8
    mfRotationInRadians = 0.0f;                                    // stfs flt_82001CC0, 0xB0
    mbIsDirty           = true;                                    // stb 1, 0x1EC
    mbDirtyIconState    = true;                                    // stb 1, 0x1ED
    mfAlpha             = -1.0f;                                   // stfs flt_820037C8, 0xB4
}

// ======================= H3c: the sat-nav icon-pool bind surface =======================

// @ 0x82448340 -- the pool-bind constructor (this = the icon; the X360 constructs the
// HOSTING FlaptIconComponent at `this - 32`, then poisons the icon's cached transform
// state so the first real Set* always pushes through to the clip).
void SatNavMapIcon::Construct(const char* lpcName, CgsGui::StateInterface* lpStateInterface,
                              const char* lpcParentName)
{
    CGS_ASSERT_STREAM_AT(lpcName != 0,
    "Invalid name passed to SatNavMapIcon::Construct()", CGS_ARTIST_BRNSATNAVICON_FILE, 291);            // :291 (non-gating)
    CGS_ASSERT_STREAM_AT(lpStateInterface != 0,
    "Invalid StateInterface passed to SatNavMapIcon::Construct()", CGS_ARTIST_BRNSATNAVICON_FILE, 292);  // :292 (non-gating)

    FlaptIconComponent::Construct(lpcName, lpStateInterface, lpcParentName);

    mIconText.SetInvalid();                       // X360 stw 0 @+0x30/+0x34/+0x38
    mfRotationInRadians = FLT_MAX;          // X360 stfs FLT_MAX @+0x20 (flt_8204F664)
    mfAlpha             = -1.0f;                  // X360 stfs -1.0 @+0x24 (flt_820037C8)
    meState             = E_ICONSTATE_COUNT;      // X360 stw 53 @+0x28
}

// @ 0x82448488 -- the pool-bind Prepare (this = the ELEMENT; IDA labels it
// "SatNavMapIcon::Prepare" but the X360 call site passes icon-32). Bind the named clip,
// then reset the embedded icon through its own virtuals: the direct state=COUNT store
// forces SetState(INVISIBLE) to fire the "Invisible" label jump; SetRotation(0) and
// SetPosition(zero) push the reset transform to the freshly-bound clip.
void SatNavMapIcon::Prepare(const char* lacName, const BrnFlapt::FileRef& lFile)
{
    FlaptIconComponent::Prepare(lacName, lFile, 0);

    // X360 order: stw 53 -> icon state, then the four virtual resets.
    MapIconBrnBase::SetState(MapIconBrnBase::E_ICONSTATE_COUNT);   // the raw store (no label jump)
    SetRotation(0.0f);
    SetAlpha(0.0f);
    SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);
    Vector2 lv2Zero;
    lv2Zero.SetZero();
    SetPosition(lv2Zero);
}

// ================== [F3 2026-08-29] the crash-nav icon COMMIT ==================
// @ 0x8244F5D0 -- CrashNavMapIcon::Update. Store-for-store from the asm:
//
//   r11 = meState                                            (lwz 0x28(this))
//   r28 = r11                                                (the apt_state label index)
//   states 1..25 and 36..39 take the 0x8244F60C arm: label index forced to 0
//     ("Invisible") and mbDirtyIconState raised -- the crash-nav component does NOT draw
//     the player/rival colour icons (1..25) or the crash-nav drive-through icons (36..39)
//     itself; a sibling renderer owns them. Transcribed as the console has it.
//   state 0 (INVISIBLE) skips the transform block entirely (both branches fall through
//     the `beq -> 0x8244F728` / `cmpwi r28,0; beq` tests) and only the state commit runs.
//   every other state (26..35, 40..52) publishes the transform block, then clears
//     mbIsDirty (`stb r27, 0x15C`, r27 == 0).
//   finally, if mbDirtyIconState, publish "apt_state" NON-immediate and clear the flag.
//
// The four view-state writes go to the HOSTING component (`addi r29, r31, -0x90`).
// Constants: 57.29578 == flt_82054BD8 (radians -> degrees); the alpha gate compares
// against flt_820037C8 == -1.0 (the poison Construct seeds); "%3.3f" is the shared format
// pointer r30 all four SPrintf calls reuse; the buffer is 64 bytes (`li r4, 0x40`).
//
// FLAG (constant provenance): the first two apt variable names are exported as
// `unk_820550C4` / `unk_820550C8` -- unnamed .rdata, four bytes apart, taking the
// formatted position lanes icon+0x10 (x) and icon+0x14 (y) in that order, immediately
// before the named "_rotation" and "_alpha". "_x" / "_y" is the apt member vocabulary
// every sibling component in the tree already uses for exactly this pair (see
// BrnRivalTableCell.cpp:94 and BrnLicenseComponent.cpp:717), and a 4-byte gap fits
// "_x\0" / "_y\0" exactly -- but the strings themselves were NOT read out of the image
// here. Re-read them off the XEX before treating them as pinned.
void CrashNavMapIcon::Update()
{
    // PS3 line table (BrnSatNavIcon.cpp:197..:236): the state is read once (:197); the player / rival colours (1..25) and the
    // crash-nav drive-through icons (36..39) are not drawn by this component, so the first arm raises the dirty flag and
    // REWRITES leState to INVISIBLE (:203 / :205), which is the label the closing "apt_state" update then publishes; every
    // other non-invisible state publishes the transform (:209..:229), DWARF's lacText (:211) and lfDegreeAngle (:220).
    IconState leState = meState;
    s32 liLabelIndex = leState;

    if ((leState <= E_ICONSTATE_RIVAL_BLACK && leState != E_ICONSTATE_INVISIBLE) ||
        (leState >= E_ICONSTATE_CRASHNAV_JUNKYARD && leState <= E_ICONSTATE_CRASHNAV_PAINT_SHOP))
    {
        liLabelIndex = 0;                          // 0x8244F60C: mr r28, r27 (r27 == 0)

        if (leState != E_ICONSTATE_INVISIBLE)
        {
            mbDirtyIconState = true;               // 0x8244F61C: stb 1, 0x15D(this)
        }
    }
    else if (liLabelIndex != 0)
    {
        char lacText[64];

        CgsCore::SPrintf(lacText, 64, "%3.3f", float(mv2Position.X()));            // icon+0x10
        AddOutputAptViewState("_x", lacText, true);

        CgsCore::SPrintf(lacText, 64, "%3.3f", float(mv2Position.Y()));            // icon+0x14
        AddOutputAptViewState("_y", lacText, true);

        float lfDegreeAngle = mfRotationInRadians * 57.29578f;              // icon+0x20, flt_82054BD8
        CgsCore::SPrintf(lacText, 64, "%3.3f", lfDegreeAngle);
        AddOutputAptViewState("_rotation", lacText, true);

        if (mfAlpha > -1.0f)                                                // icon+0x24
        {
            CgsCore::SPrintf(lacText, 64, "%3.3f", mfAlpha);
            AddOutputAptViewState("_alpha", lacText, true);
        }

        mbIsDirty = false;                         // 0x8244F724: stb r27, 0x15C(this)
    }

    if (mbDirtyIconState)
    {
        AddOutputAptViewState("apt_state", gaSatNavStateLabels[liLabelIndex],
                                           false);   // li r6, 0 -- NOT immediate
        mbDirtyIconState = false;
    }
}

} // namespace BrnGui
