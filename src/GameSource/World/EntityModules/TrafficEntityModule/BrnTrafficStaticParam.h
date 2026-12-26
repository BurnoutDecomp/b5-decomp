#ifndef BRN_TRAFFIC_STATIC_PARAM_H
#define BRN_TRAFFIC_STATIC_PARAM_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT (the header-inline accessors)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT

// This header's __FILE__ as ARTIST bakes it into the header-inline accessors (0x820BB0C0).
#ifndef CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE
#define CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficStaticParam.h"
#endif

// ---------------------------------------------------------------------------
// BrnTraffic::StaticTrafficParam -- the per-parked-vehicle parameter record, sibling to
// BrnTraffic::Param. DWARF/asm home is this path; the X360 assert strings all cite it.
// Holds the hull it lives on, its index in that hull's static-vehicle list, a packed
// lifecycle flag byte, and the vehicle type.
//
// Layout from the X360 XEX store/load offsets:
//   0x00 muHull (u16)                       -- GetHull: lhz r3, 0(this)
//   0x02 muStaticTrafficIndexOnHull (u8)    -- GetIndexInHull: lbz r3, 2(this)
//   0x03 mxFlags (u8)                       -- all lifecycle bits (lbz/stb 3(this))
//   0x04 muVehicleType (u8)
//
// Flag bit values match BrnTraffic::Param: ClearDying clears 0x02, SetZombie sets 0x20,
// SetShouldBeRemoved sets 0x10, SetDivorced sets 0x40, alive == 0x01.
// ---------------------------------------------------------------------------

namespace BrnTraffic
{
static const u16 KU_INVALID_HULL = 0xFFFF;

class StaticTrafficParam
{
public:
    // mxFlags bit values (X360 asm). IsAlive/IsDying/IsZombie/ShouldBeRemoved are the
    // predicates the lifecycle setters assert against (the assert strings name them).
    enum Flags
    {
        E_FLAG_ALIVE             = 0x01,
        E_FLAG_DYING             = 0x02,
        E_FLAG_SHOULD_BE_REMOVED = 0x10,
        E_FLAG_ZOMBIE            = 0x20,
        E_FLAG_DIVORCED          = 0x40,
    };

    u16 muHull;                    // 0x00
    u8  muStaticTrafficIndexOnHull; // 0x02
    u8  mxFlags;                   // 0x03
    u8  muVehicleType;             // 0x04

    // --- ground-truth lifecycle ---
    void Construct();
    void Initialise(u8 luVehicleType, u16 luHull, u8 luIndexOnHull);

    // --- the 6 functions owned by this TU (X360 retail XEX) ---
    void ClearDying();          // @ 0x82706BA8
    // DWARF BrnTrafficStaticParam.h:59 / :60 / :61 declare the three accessors; their bodies are
    // header-inline after the class (asserts on :107 / :114 / :121, see below), which is why
    // ARTIST's StaticVehicles_CreateNewVehicles carries each assert inline. ARTIST also keeps
    // out-of-line copies of GetHull (0x82713D78) and GetIndexInHull (0x82713DD8).
    u16  GetHull() const;
    u8   GetIndexInHull() const;
    u8   GetVehicleType() const;
    void SetDivorced();         // @ 0x82706CE8
    void SetShouldBeRemoved();  // @ 0x82706D88
    void SetZombie();           // @ 0x82706C48
    void SetDyingState();       // DWARF h:51; inlined in StaticVehicles_KillParam 0x82721D90

    static void _AssertLayout();   // never called; body in the .cpp

    // Predicates the asm inlines into the assert preconditions above.
    bool IsAlive() const;
    bool IsDying() const;
    bool IsZombie() const;
    bool IsDivorced() const;   // DWARF h:42
    bool ShouldBeRemoved() const;
};

// Header-inline accessors (DWARF BrnTrafficStaticParam.h:107 GetHull, :114 GetIndexInHull,
// :121 GetVehicleType; ARTIST's asserts name those lines and this header's path).
inline u16 StaticTrafficParam::GetHull() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 107);
    return muHull;
}

inline u8 StaticTrafficParam::GetIndexInHull() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 114);
    return muStaticTrafficIndexOnHull;
}

inline u8 StaticTrafficParam::GetVehicleType() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 121);
    return muVehicleType;
}
}


namespace BrnTraffic
{

// Lines 129..160 of the header (the PS3 line table has IsAlive on 129 and IsZombie on 141): behind the three accessors above, which ARTIST
// therefore emits a pass later (0x82713D78, 0x82713DD8), and before the setters below, which it emits at once (0x82706BA8..0x82706D88).
inline bool StaticTrafficParam::IsAlive() const
{
    return (mxFlags & E_FLAG_ALIVE) != 0;
}

inline bool StaticTrafficParam::IsDying() const
{
    return (mxFlags & E_FLAG_DYING) != 0;
}

inline bool StaticTrafficParam::ShouldBeRemoved() const
{
    return (mxFlags & E_FLAG_SHOULD_BE_REMOVED) != 0;
}

inline bool StaticTrafficParam::IsZombie() const
{
    return (mxFlags & E_FLAG_ZOMBIE) != 0;
}

inline bool StaticTrafficParam::IsDivorced() const
{
    return (mxFlags & E_FLAG_DIVORCED) != 0;
}

// @ 0x82706BA8 - clear the dying bit. Asserts IsDying() then !IsAlive() (asm order), then
// mxFlags &= ~0x02 (andi. r11,r11,0xFD).
inline void StaticTrafficParam::ClearDying()
{
    CGS_ASSERT_AT(IsDying(),
        "IsDying()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 161 /* ARTIST 0x82706BE0 */);
    CGS_ASSERT_AT(!IsAlive(),
        "!IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 162 /* ARTIST 0x82706C0C */);
    mxFlags &= static_cast<u8>(~E_FLAG_DYING);
}

// ARTIST 0x82721D90..0x82721DCC: the assert names this header's line 170, then the flags keep 0x8C and gain E_FLAG_DYING.
inline void StaticTrafficParam::SetDyingState()
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 170);
    mxFlags &= ~(E_FLAG_ALIVE | E_FLAG_DYING | E_FLAG_SHOULD_BE_REMOVED | E_FLAG_ZOMBIE | E_FLAG_DIVORCED);
    mxFlags |= E_FLAG_DYING;
}

// @ 0x82706C48 - set the zombie bit. Asserts IsAlive() then !ShouldBeRemoved() (asm
// order), then mxFlags |= 0x20 (ori r11,r11,0x20).
inline void StaticTrafficParam::SetZombie()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 182 /* ARTIST 0x82706C80 */);
    CGS_ASSERT_AT(!ShouldBeRemoved(),
        "!ShouldBeRemoved()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 183 /* ARTIST 0x82706CAC */);
    mxFlags |= E_FLAG_ZOMBIE;
}

// @ 0x82706CE8 - set the divorced bit. Asserts IsAlive() then !ShouldBeRemoved() (asm
// order), then mxFlags |= 0x40 (ori r11,r11,0x40).
inline void StaticTrafficParam::SetDivorced()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 191 /* ARTIST 0x82706D20 */);
    CGS_ASSERT_AT(!ShouldBeRemoved(),
        "!ShouldBeRemoved()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 192 /* ARTIST 0x82706D4C */);
    mxFlags |= E_FLAG_DIVORCED;
}

// @ 0x82706D88 - set the should-be-removed bit. Asserts IsAlive() then !IsZombie() (asm
// order), then mxFlags |= 0x10 (ori r11,r11,0x10).
inline void StaticTrafficParam::SetShouldBeRemoved()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 200 /* ARTIST 0x82706DC0 */);
    CGS_ASSERT_AT(!IsZombie(),
        "!IsZombie()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 201 /* ARTIST 0x82706DEC */);
    mxFlags |= E_FLAG_SHOULD_BE_REMOVED;
}

} // namespace BrnTraffic

#endif
