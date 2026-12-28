#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"

// BrnDirector::AllVehicleData -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// ⚠️ THIS TU IS NOT ON THE BUILD LIST. Anything defined here is invisible to the link.
// Keep that in mind before bodying a consumed function in this file.
//
// All that remains here is one out-of-line template anchor. The two distance queries this
// file used to body -- GetSqDistanceOfNearestCarToPlayer @0x82233488 and
// SqDistanceOfNearestOpposingTeamMember @0x822334E0 -- moved INTO
// BrnDirectorAllVehicleData.h on 2026-08-01 (see the block comment there for the asm
// verification and for the honest note that rule 12's assert test does not decide their
// home; the DWARF's two-definition .cpp for this class does). They had been written and
// ledger-complete for some time while every consumer still saw an unresolved external,
// because this file is not compiled -- the same defect the prior wave fixed for
// GetPlayer / GetRaceCar / GetNearestRaceCarIndexToPlayer.
//
// One real bug was found in them on the way (fixed in the header, not merely moved):
// SqDistanceOfNearestOpposingTeamMember read the live count with the raw GetCount()
// instead of GetLength(), dropping the per-iteration CgsArray.h:336 tripwire that the
// X360 asm fires on every pass and that this file's own comment already claimed it kept.

#define CGS_ARTIST_FILE_BRNDIRECTORALLVEHICLEDATA_CPP "..\\..\\..\\GameSource\\Director/Utils/BrnDirectorAllVehicleData.cpp"

namespace BrnDirector {
// DWARF BrnDirectorAllVehicleData.cpp:36.
void AllVehicleData::Construct()
{
    // The members in the order of the PS3 line table (:38..), the matrices last.
    mpTrafficVehicleArray            = 0;
    mpRaceCars                       = 0;
    mePlayerRaceCarIndex             = static_cast<EActiveRaceCarIndex>(0);
    maNearestRaceCarsToPlayer.Clear();
    mUsedRaceCars.UnSetAll();
    mbShouldUpdateNearestRaceCars    = true;
    mbSorteddNearestRaceCarsToPlayer = false;

    mPlayerImpactSpace.SetIdentity();
    mPlayerHeadingSpace.SetIdentity();
    mPlayerLooseHeadingSpace.SetIdentity();
}
}

namespace BrnDirector
{

// DWARF BrnDirectorAllVehicleData.cpp:26 / :27: the two private static blend rates, in this order (ARTIST CRT slots
// 0x82CD00F8 then 0x82CD00FC). Values read from the image: 0.07 = flt_8200D528 (thunk 0x82C48538 -> 0x82FAA950, the
// lagged "loose" frame) and 0.20 = flt_82004744 (thunk 0x82C48560 -> 0x82FAA6D0, the heading frame).
VecFloat AllVehicleData::KVF_LOOSE_HEADING_SPACE_BLEND_AMOUNT(0.07f);
VecFloat AllVehicleData::KVF_HEADING_SPACE_BLEND_AMOUNT(0.20f);

// ============================================================================
// AllVehicleData::Update @0x8221D938 (DWARF .cpp:59) -- take the frame's vehicles, follow the player's car with the three
// reference spaces, and measure every used race car's distance to the player.
// ============================================================================
void AllVehicleData::Update(CgsContainers::BitArray<8u> lUsedRaceCars,
                            const Camera::VehicleInfo*  lpRaceCars,
                            EActiveRaceCarIndex         lePlayerRaceCarIndex,
                            const CgsContainers::Array<BrnTraffic::BrnTrafficIO::TrafficDirectorEntity, 32u>* lpTrafficVehicleArray,
                            const u32*                  lpaVehicleTeams)
{
    mpRaceCars           = lpRaceCars;
    mePlayerRaceCarIndex = lePlayerRaceCarIndex;
    mUsedRaceCars        = lUsedRaceCars;

    CGS_ASSERT_AT(lpTrafficVehicleArray != 0, "lpTrafficVehicleArray != NULL", CGS_ARTIST_FILE_BRNDIRECTORALLVEHICLEDATA_CPP, 66);
    mpTrafficVehicleArray = lpTrafficVehicleArray;

    CGS_ASSERT_AT(mpRaceCars != 0, "mpRaceCars != NULL", CGS_ARTIST_FILE_BRNDIRECTORALLVEHICLEDATA_CPP, 69);
    CGS_ASSERT_AT(mePlayerRaceCarIndex < BrnPhysics::Vehicle::ku8MaxNumRaceCars, "mePlayerRaceCarIndex < BrnPhysics::Vehicle::ku8MaxNumRaceCars", CGS_ARTIST_FILE_BRNDIRECTORALLVEHICLEDATA_CPP, 70);

    // The impact space stands on the ground under the car, and holds still through a crash.
    if (!GetPlayer().mRaceCarState.mbCrashing)
    {
        if (GetPlayer().mRaceCarState.mAboveGroundTestResult.mbValid)
        {
            mPlayerImpactSpace.SetW(GetPlayer().mRaceCarState.mTransform.GetW());
            mPlayerImpactSpace.SetY(GetPlayer().mRaceCarState.mAboveGroundTestResult.mIntersectionNormal);
            mPlayerImpactSpace.SetZ(GetPlayer().mRaceCarState.mTransform.GetZ());
            mPlayerImpactSpace.SetX(rw::math::vpu::Cross(mPlayerImpactSpace.YAxis(), mPlayerImpactSpace.ZAxis()));
            mPlayerImpactSpace.SetX(rw::math::vpu::Normalize(mPlayerImpactSpace.XAxis()));
            mPlayerImpactSpace.SetZ(rw::math::vpu::Cross(mPlayerImpactSpace.XAxis(), mPlayerImpactSpace.YAxis()));
            if (!rw::math::vpu::IsValid(mPlayerImpactSpace))
            {
                mPlayerImpactSpace = GetPlayer().mRaceCarState.mTransform;
            }
        }
        else
        {
            mPlayerImpactSpace.SetW(GetPlayer().mRaceCarState.mTransform.GetW());
        }
    }

    // The two heading spaces turn towards the car's flattened forward, the loose one more slowly.
    const Matrix44Affine& lPlayerTransform = GetPlayer().mRaceCarState.mTransform;
    const Vector3         lFlatPlayerZ(lPlayerTransform.GetZ().X(), rw::math::vpu::GetVecFloat_Zero(), lPlayerTransform.GetZ().Z());
    const Matrix44Affine  lFlatPlayerTransform = Camera::Utils::CreateLookAt(lPlayerTransform.GetW(), lPlayerTransform.GetW() + lFlatPlayerZ);

    VecFloat lUnused;
    mPlayerHeadingSpace.SetW(lPlayerTransform.GetW());
    mPlayerHeadingSpace = rw::math::vpu::SLerp(mPlayerHeadingSpace, lFlatPlayerTransform, KVF_HEADING_SPACE_BLEND_AMOUNT, lUnused);
    mPlayerLooseHeadingSpace.SetW(GetPlayer().mRaceCarState.mTransform.GetW());
    mPlayerLooseHeadingSpace = rw::math::vpu::SLerp(mPlayerLooseHeadingSpace, lFlatPlayerTransform, KVF_LOOSE_HEADING_SPACE_BLEND_AMOUNT, lUnused);

    mbShouldUpdateNearestRaceCars = true;
    maNearestRaceCarsToPlayer.Clear();

    EActiveRaceCarIndex leRaceIndex;
    NearestCarInfo      lTemp;
    for (leRaceIndex = static_cast<EActiveRaceCarIndex>(mUsedRaceCars.GetFirstNonZeroBit()); leRaceIndex != -1;
         leRaceIndex = static_cast<EActiveRaceCarIndex>(mUsedRaceCars.GetNextNonZeroBit(leRaceIndex)))
    {
        CGS_ASSERT_AT(lpaVehicleTeams, "lpaVehicleTeams", CGS_ARTIST_FILE_BRNDIRECTORALLVEHICLEDATA_CPP, 134);
        lTemp.meRaceCarIndex = leRaceIndex;
        lTemp.mfDistance     = rw::math::vpu::MagnitudeSquared(GetPlayer().mRaceCarState.mTransform.GetW() - GetRaceCar(leRaceIndex).mRaceCarState.mTransform.GetW());
        lTemp.miTeam         = lpaVehicleTeams[leRaceIndex];
        maNearestRaceCarsToPlayer.Append(lTemp);
    }
    mbSorteddNearestRaceCarsToPlayer = false;
}

// ----------------------------------------------------------------------------
// Out-of-line anchor KEPT from the earlier slice of this file (the
// BrnDirectorAllVehicleData.cpp FILE TU): forces the Array<NearestCarInfo,8>::
// Append instantiation @0x821FBA48 (Append only -- the X360 instantiated just
// that member for this element type; a whole-class explicit instantiation would
// drag in Contains/FindFirstInstanceOf, which need NearestCarInfo::operator==).
// Append is called by AllVehicleData::Update @0x8221D938 to push each computed
// nearest-car record into the snapshot's fixed 8-slot array.
// ----------------------------------------------------------------------------
void AllVehicleData_AppendNearestCarAnchor(
    AllVehicleData::NearestCarInfoArray& lrArray,
    const AllVehicleData::NearestCarInfo& lrInfo)
{
    lrArray.Append(lrInfo);
}

// ============================================================================
// ✅ RESOLVED (2026-08-01) -- GetPlayer @0x82205C58, GetRaceCar @0x82205DE8 and
// GetNearestRaceCarIndexToPlayer @0x82233380 now live INLINE IN THE HEADER, which is where
// the console had them: every assert in all three cites BrnDirectorAllVehicleData.h
// (:157/:158/:159, :170/:171/:172, :186), and a function whose asserts cite a header was
// defined in that header. Moving GetNearestRaceCarIndexToPlayer out of this .cpp also fixes a
// real defect: this TU is NOT on the build list, so every consumer of it (BehaviourIceAnim,
// the arbitrator states) saw an unresolved external for a function that was already written.
//
// The blocker that had kept GetPlayer/GetRaceCar unbodied was a NAMESPACE FORK, not missing
// asm: `mpRaceCars` was declared `const BrnDirector::VehicleInfo*`, a forward declaration of a
// type that does not exist (the real one is BrnDirector::Camera::VehicleInfo), so the pointee
// was permanently incomplete and indexing it was a hard C2036. The header now names the real
// type. See BrnDirectorAllVehicleData.h for the bodies and their asm provenance.
// ============================================================================

}

// ---- Array<NearestCarInfo,8>::operator[] const (X360 0x821FF4E0) --------------------
// The two const distance queries (now header-inline, see above) index the nearest-car table
// through maNearestRaceCarsToPlayer.GetItem(i) (== const operator[]); the X360 de-inlines the const
// checked accessor out of line. Count word @+0x60 (8*12), the unconstructed tripwire
// (CgsArray.h:556) + dynamic out-of-bounds check (CgsArray.h:557), then &maElements[index] at
// the 12-byte NearestCarInfo stride (slwi/add/slwi == 12*i). Lines 556/557 == the CONST
// operator[] overload (CgsArray.h line map). Force just the const overload the GetItem const
// bodies reach; the non-const copy is not this TU's symbol.
// (Explicit instantiation of the global-namespace Array<T,N> template must sit at global
// scope, not inside namespace BrnDirector.)
template
const BrnDirector::AllVehicleData::NearestCarInfo&
CgsContainers::Array<BrnDirector::AllVehicleData::NearestCarInfo, 8>::operator[](u32) const;
