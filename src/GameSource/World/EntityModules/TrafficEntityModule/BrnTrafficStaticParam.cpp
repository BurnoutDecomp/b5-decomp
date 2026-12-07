#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT

#include <cstddef>   // offsetof, for the never-called _AssertLayout pin below

// BrnTraffic::StaticTrafficParam methods. Construct / Initialise are corroborated by the
// LegacySrc reference (SharedClasses/Traffic/BrnTrafficStaticParam.cpp); the six lifecycle and
// accessor methods come from the BURNOUT_X360_ARTIST.XEX disassembly. Each reads or writes
// the packed flag byte mxFlags (+0x03) and asserts its precondition in the asm's order. The
// layout lives in the owning header BrnTrafficStaticParam.h.

// CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE (the original's __FILE__ literal) comes from the header.

namespace BrnTraffic
{
    // Layout pin. NEVER CALLED. The record holds no pointers, one u16 and three bytes, so
    // the console offsets are the host offsets. Offsets read off the raw encodings:
    //   Construct  @0x82751EF8   stb 0xFF,2 ; sth -1,0 ; stb 0,3 ; stb 0xFF,4
    //   Initialise @0x82751F18   stb r4,4 ; sth r5,0 ; stb r6,2 ; stb 1,3
    // Initialise's parameter order is (luVehicleType, luHull, luIndexOnHull) and it stamps
    // mxFlags last.
    void StaticTrafficParam::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(StaticTrafficParam, muHull) == 0x00), "muHull");
        CGS_STATIC_ASSERT((offsetof(StaticTrafficParam, muStaticTrafficIndexOnHull) == 0x02),
                      "muStaticTrafficIndexOnHull");
        CGS_STATIC_ASSERT((offsetof(StaticTrafficParam, mxFlags) == 0x03), "mxFlags");
        CGS_STATIC_ASSERT((offsetof(StaticTrafficParam, muVehicleType) == 0x04), "muVehicleType");
        CGS_STATIC_ASSERT((sizeof(StaticTrafficParam) == 6), "sizeof(StaticTrafficParam)");
    }

    // @0x82751EF8 (LegacySrc reference) - reset to "no vehicle".
    void StaticTrafficParam::Construct()
    {
        muHull = KU_INVALID_HULL;
        muStaticTrafficIndexOnHull = static_cast<u8>(~0);
        mxFlags = 0;
        muVehicleType = static_cast<u8>(~0);
    }

    // @0x82751F18 (LegacySrc reference) - stamp live with a vehicle type, hull and per-hull index.
    void StaticTrafficParam::Initialise(u8 luVehicleType, u16 luHull, u8 luIndexOnHull)
    {
        mxFlags = E_FLAG_ALIVE;
        muVehicleType = luVehicleType;
        muHull = luHull;
        muStaticTrafficIndexOnHull = luIndexOnHull;
    }

    // @ 0x82706BA8 - clear the dying bit. Asserts IsDying() then !IsAlive() (asm order), then
    // mxFlags &= ~0x02 (andi. r11,r11,0xFD).
    void StaticTrafficParam::ClearDying()
    {
        CGS_ASSERT_AT(IsDying(),
            "IsDying()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 161 /* ARTIST 0x82706BE0 */);
        CGS_ASSERT_AT(!IsAlive(),
            "!IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 162 /* ARTIST 0x82706C0C */);
        mxFlags &= static_cast<u8>(~E_FLAG_DYING);
    }

    // GetHull (0x82713D78, lhz @ 0x00) and GetIndexInHull (0x82713DD8, lbz @ 0x02) are header-inline
    // now, as DWARF places their bodies (BrnTrafficStaticParam.h:107 / :114).

    // @ 0x82706CE8 - set the divorced bit. Asserts IsAlive() then !ShouldBeRemoved() (asm
    // order), then mxFlags |= 0x40 (ori r11,r11,0x40).
    void StaticTrafficParam::SetDivorced()
    {
        CGS_ASSERT_AT(IsAlive(),
            "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 191 /* ARTIST 0x82706D20 */);
        CGS_ASSERT_AT(!ShouldBeRemoved(),
            "!ShouldBeRemoved()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 192 /* ARTIST 0x82706D4C */);
        mxFlags |= E_FLAG_DIVORCED;
    }

    // @ 0x82706D88 - set the should-be-removed bit. Asserts IsAlive() then !IsZombie() (asm
    // order), then mxFlags |= 0x10 (ori r11,r11,0x10).
    void StaticTrafficParam::SetShouldBeRemoved()
    {
        CGS_ASSERT_AT(IsAlive(),
            "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 200 /* ARTIST 0x82706DC0 */);
        CGS_ASSERT_AT(!IsZombie(),
            "!IsZombie()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 201 /* ARTIST 0x82706DEC */);
        mxFlags |= E_FLAG_SHOULD_BE_REMOVED;
    }

    // @ 0x82706C48 - set the zombie bit. Asserts IsAlive() then !ShouldBeRemoved() (asm
    // order), then mxFlags |= 0x20 (ori r11,r11,0x20).
    void StaticTrafficParam::SetZombie()
    {
        CGS_ASSERT_AT(IsAlive(),
            "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 182 /* ARTIST 0x82706C80 */);
        CGS_ASSERT_AT(!ShouldBeRemoved(),
            "!ShouldBeRemoved()", CGS_ARTIST_ABS_BRNTRAFFICSTATICPARAM_H_FILE, 183 /* ARTIST 0x82706CAC */);
        mxFlags |= E_FLAG_ZOMBIE;
    }
}
