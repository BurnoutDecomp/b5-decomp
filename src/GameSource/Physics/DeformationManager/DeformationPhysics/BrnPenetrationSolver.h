#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"                       // Vector3, VecFloat, Matrix44Affine
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"   // CgsModule::IOBuffer (base)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT
#include <ppcintrinsics.h>                                // __dcbz128 (the XDK cache-line zero)
#define CGS_ARTIST_BRNPENETRATIONSOLVER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\deformationmanager\\deformationphysics\\BrnPenetrationSolver.h"

// BrnPhysics::Deformation::PenetrationSolver -- the IO buffer the deformation system fills with the
// frame's penetration contacts (car-on-car and car-on-world) plus the per-body transforms/weights, then
// Solve()s to push the interpenetrating bodies apart. Homed at the mirrored DWARF path
// (references/DecFIGS/dwarfdump/.../DeformationPhysics/BrnPenetrationSolver.h; PenetrationContact @ :48,
// PenetrationSolver @ :66).
//
// PenetrationSolver derives CgsModule::IOBuffer (the lock-guarded per-frame IO payload base): the
// deformation producer LockForWrite()s it while accumulating contacts, the solver consumer LockForRead()s
// it. DeformationSensor::AddContactsToPenetrationSolver feeds it (it takes a PenetrationSolver*).
//
// MEMBER LAYOUT is DWARF-authoritative (member sequence + names + types verbatim from the DWARF):
// maObjectTransforms[29], mavfBodyWeighting[29], maVehicleContacts[2016], a 256-byte cache-line padding
// run, maWorldContacts[2016], a second 256-byte padding run, miNumVehicleContacts, miNumWorldContacts.
// The two padding runs (mau8PaddingForCacheLineZeroing / ...2) are REAL DWARF members -- the original
// zeroes the contact arrays a cache line at a time and over-runs the array end by up to a cache line, so
// the padding keeps the following members out of the zeroed range. They are kept by name, not invented.
//
// CAPACITIES are the DWARF named constants (KI_MAX_PENETRATION_BODIES == 29,
// KI_MAX_PENETRATION_CONTACTS == 2016).
//
// Every method but Solve is inline here: DWARF's BrnPenetrationSolver.cpp holds only Solve, and PS3 expands the
// others from this header's lines (:95..:117, :146..:223).

namespace BrnPhysics
{
namespace Deformation
{
    // DWARF BrnPenetrationSolver.h:32-33. Solver capacities.
    static const s32 KI_MAX_PENETRATION_BODIES  = 29;
    static const s32 KI_MAX_PENETRATION_CONTACTS = 2016;

    // DWARF BrnPenetrationSolver.h:48. One penetration contact between two bodies (or a body and the
    // world): the two contact points (one on each body), the shared separating normal, and the indices of
    // the two participating bodies into the solver's per-body transform/weight arrays.
    struct PenetrationContact
    {
        Vector3 mPointOnA;   // DWARF :50  contact point on body A
        Vector3 mPointOnB;   // DWARF :51  contact point on body B
        Vector3 mNormal;     // DWARF :52  shared separating normal
        s32     miIndexA;    // DWARF :53  body-A index into maObjectTransforms / mavfBodyWeighting
        s32     miIndexB;    // DWARF :54  body-B index (-1 / sentinel for world contacts)
    };

    // DWARF BrnPenetrationSolver.h:66. The penetration-resolution IO buffer.
    struct PenetrationSolver : public CgsModule::IOBuffer
    {
    public:
        // ---- lifecycle (DWARF :68/:69) ----------------------------------------------------------
        void Construct();   // DWARF :68
        void Destruct();    // DWARF :69

        // ---- accumulation (DWARF :75/:83/:91) ---------------------------------------------------
        // Register one participating body: its index, world transform, and solver weighting.
        void AddObject(s32 liIndex, Matrix44Affine::InParam lTransform, VecFloat lvfWeighting);   // DWARF :75
        // Append one car-on-car penetration contact.
        void AddVehicleContact(Vector3 lPointOnA, Vector3 lPointOnB, Vector3 lNormal,
                               s32 liIndexA, s32 liIndexB);                              // DWARF :83
        // Append one car-on-world penetration contact.
        void AddWorldContact(Vector3 lPointOnA, Vector3 lPointOnB, Vector3 lNormal,
                             s32 liIndexA, s32 liIndexB);                                // DWARF :91

        // ---- contact access (DWARF :94/:98/:102/:106) -------------------------------------------
        PenetrationContact* GetVehicleContacts() { return maVehicleContacts; }           // DWARF :94
        PenetrationContact* GetWorldContacts() { return maWorldContacts; }             // DWARF :98
        s32 GetNumVehicleContacts() const { return miNumVehicleContacts; }                  // DWARF :102
        s32 GetNumWorldContacts()   const { return miNumWorldContacts; }                  // DWARF :106

        // ---- count setters (DWARF :111/:116) ----------------------------------------------------
        void SetNumVehicleContacts(s32 liNumContacts) { miNumVehicleContacts = liNumContacts; }              // DWARF :111
        void SetNumWorldContacts(s32 liNumContacts) { miNumWorldContacts = liNumContacts; }                // DWARF :116

        // ---- solve (DWARF :120) -----------------------------------------------------------------
        // Resolve all accumulated penetrations, writing updated per-body transforms into
        // maObjectTransforms (read back via GetUpdatedTransform).
        void Solve();                                       // DWARF :120

        // ---- result access (DWARF :124) ---------------------------------------------------------
        const Matrix44Affine* GetUpdatedTransform(s32 liIndex) const;   // DWARF :124

    private:
        // DWARF BrnPenetrationSolver.h:127-136. Member sequence verbatim.
        Matrix44Affine     maObjectTransforms[KI_MAX_PENETRATION_BODIES];   // :127  per-body world transforms
        VecFloat           mavfBodyWeighting[KI_MAX_PENETRATION_BODIES];    // :128  per-body solver weighting

        PenetrationContact maVehicleContacts[KI_MAX_PENETRATION_CONTACTS];  // :130  car-on-car contacts
        u8                 mau8PaddingForCacheLineZeroing[256];             // :131  cache-line zeroing over-run guard
        PenetrationContact maWorldContacts[KI_MAX_PENETRATION_CONTACTS];    // :132  car-on-world contacts
        u8                 mau8PaddingForCacheLineZeroing2[256];            // :133  cache-line zeroing over-run guard

        s32                miNumVehicleContacts;                            // :135  live car-on-car count
        s32                miNumWorldContacts;                              // :136  live car-on-world count
    };

    inline void PenetrationSolver::Construct()
    {
        miNumVehicleContacts = 0;
        miNumWorldContacts   = 0;
    }

    inline void PenetrationSolver::Destruct()
    {
        miNumVehicleContacts = 0;
        miNumWorldContacts   = 0;
    }

    inline void PenetrationSolver::AddObject(s32 liIndex, Matrix44Affine::InParam lTransform, VecFloat lvfWeighting)
    {
        CGS_ASSERT_AT(liIndex < KI_MAX_PENETRATION_BODIES, "liIndex < KI_MAX_PENETRATION_BODIES", CGS_ARTIST_BRNPENETRATIONSOLVER_H_FILE, 167);

        maObjectTransforms[liIndex] = lTransform;
        mavfBodyWeighting[liIndex]  = lvfWeighting;
    }

    inline void PenetrationSolver::AddVehicleContact(Vector3 lPointOnA, Vector3 lPointOnB, Vector3 lNormal,
                                              s32 liIndexA, s32 liIndexB)
    {
        CGS_ASSERT_AT(miNumVehicleContacts < KI_MAX_PENETRATION_CONTACTS,
                   "miNumVehicleContacts < KI_MAX_PENETRATION_CONTACTS", CGS_ARTIST_BRNPENETRATIONSOLVER_H_FILE, 182);

        // The cache-line zero is the XDK intrinsic __dcbz128 (ARTIST 0x825B3DD4 `dcbzl 0x80, slot`): it clears the
        // line two contacts ahead, which is what the DWARF mau8PaddingForCacheLineZeroing members guard. Each
        // field is stored through the array element and the live count is re-read for every store (0x825B3DD8..
        // 0x825B3E2C), the shape of member-wise assignment through `this`.
        __dcbz128(128, &maVehicleContacts[miNumVehicleContacts]);
        maVehicleContacts[miNumVehicleContacts].mPointOnA = lPointOnA;
        maVehicleContacts[miNumVehicleContacts].mPointOnB = lPointOnB;
        maVehicleContacts[miNumVehicleContacts].mNormal   = lNormal;
        maVehicleContacts[miNumVehicleContacts].miIndexA  = liIndexA;
        maVehicleContacts[miNumVehicleContacts].miIndexB  = liIndexB;

        ++miNumVehicleContacts;
    }

    inline void PenetrationSolver::AddWorldContact(Vector3 lPointOnA, Vector3 lPointOnB, Vector3 lNormal,
                                            s32 liIndexA, s32 liIndexB)
    {
        CGS_ASSERT(miNumWorldContacts < KI_MAX_PENETRATION_CONTACTS,
                   "miNumWorldContacts < KI_MAX_PENETRATION_CONTACTS");

        __dcbz128(128, &maWorldContacts[miNumWorldContacts]);
        maWorldContacts[miNumWorldContacts].mPointOnA = lPointOnA;
        maWorldContacts[miNumWorldContacts].mPointOnB = lPointOnB;
        maWorldContacts[miNumWorldContacts].mNormal   = lNormal;
        maWorldContacts[miNumWorldContacts].miIndexA  = liIndexA;
        maWorldContacts[miNumWorldContacts].miIndexB  = liIndexB;

        ++miNumWorldContacts;
    }

    inline const Matrix44Affine* PenetrationSolver::GetUpdatedTransform(s32 liObjectIndex) const
    {
        CGS_ASSERT_AT(liObjectIndex < KI_MAX_PENETRATION_BODIES, "liObjectIndex < KI_MAX_PENETRATION_BODIES",
                      CGS_ARTIST_BRNPENETRATIONSOLVER_H_FILE, 221);   // 0x826221B0..0x826221C8
        return &maObjectTransforms[liObjectIndex];
    }
}
}
