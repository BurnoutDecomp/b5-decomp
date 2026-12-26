#include "GameSource/Director/Utils/BrnVehicleRef.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Utils/BrnVehicleRef.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT (Set's unimplemented/unknown tripwires)

namespace BrnDirector
{
        // DWARF BrnVehicleRef.h:60 returns nothing. ARTIST BehaviourRotateAboutVehicle::Construct 0x8222BF1C stores the
    // cleared flag before the policy's own flags, which a returned `this` holds back.
    void VehicleRef::Construct()
    {
        mbSet = false;
    }

    // @ 0x8252D7F8 (class:BrnDirector::VehicleRef TU) -- bind the reference by kind.
    // Store order per the asm within each case.
    void VehicleRef::Set(EType leType, EActiveRaceCarIndex leRaceCarIndex, u32 luOrdinalDistance)
    {
        switch (leType)
        {
        case E_PLAYER_CAR:
            meType         = E_PLAYER_CAR;
            mbSet          = true;
            muRef          = 0;
            miRaceCarIndex = -1;
            break;

        case E_RACE_CAR:
            SetToRaceCar(leRaceCarIndex);
            break;

        case E_RACE_CAR_NEAREST_PLAYER:
            muRef          = luOrdinalDistance;
            mbSet          = true;
            meType         = E_RACE_CAR_NEAREST_PLAYER;
            miRaceCarIndex = -1;
            break;

        case E_TRAFFIC_VEHICLE:
            CGS_FAIL_AT("not implemented yet", CGS_ARTIST_FILE, 189);   // BrnVehicleRef.h:189 (non-gating)
            break;

        default:
            CGS_FAIL_AT("unknown type", CGS_ARTIST_FILE, 195);          // BrnVehicleRef.h:195 (non-gating)
            break;
        }
    }

    // @ 0x821F2A38 (class:BrnDirector::VehicleRef TU) -- memberwise inequality over
    // the four fields (type, race car, set-flag, ref slot -- the asm's compare order).
    bool VehicleRef::operator!=(const VehicleRef& lrOther) const
    {
        const bool lbEqual = meType == lrOther.meType
            && miRaceCarIndex == lrOther.miRaceCarIndex
            && mbSet == lrOther.mbSet
            && muRef == lrOther.muRef;
        return !lbEqual;
    }
}

#undef CGS_ARTIST_FILE
