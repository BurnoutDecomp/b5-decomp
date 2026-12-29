#include "SDKs/Packages/MassiveAd/MassiveAdClient3Record.h"

// ===========================================================================
// MassiveAdClient3::CMassiveRecord -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// SHAPE and BODIES both from the X360 asm (no reference / DecFIGS). Stores reproduced
// member-for-member; see MassiveAdClient3Record.h for the layout. The class
// installs its own vftable (off_82187BB8) over the CMassiveBaseObject slot --
// modelled by the virtual destructor, so no vftable store is written by hand.
// ===========================================================================

namespace MassiveAdClient3
{

// The interaction-record payloads listed in mInteractionRecords are polymorphic
// objects whose first vtable slot is the vector deleting destructor. The X360
// teardown calls it as `(**data)(data, 1)` -- load the vtable, call slot 0 with
// (this, 1) BY NAME rather than a raw vtable dereference. The type (with the data
// fields CMassiveAsset::ReportImpressions also reads) is defined once in the
// header so the record TU and the asset TU share it; the listed pointers are kept
// as void* in each list node (the X360 keeps an untyped owner pointer).

// ---------------------------------------------------------------------------
// CMassiveRecord::CMassiveRecord @ 0x82BDD6D0
//
//   CMassiveBaseObject::CMassiveBaseObject(this, "CMassiveRecord");
//   this[5] = a3;  this[6] = a4;  this[7] = a2;     -> mnField14/mnField18/mnType
//   *this = &off_82187BB8;                           -> install vftable (virtual dtor)
//   CMassiveRecordImpression(this + 0x20, 2);        -> mImpression0(index 2)
//   CMassiveRecordImpression(this + 0x80, 1);        -> mImpression1(index 1)
//   this[56..60] = 0;                                -> mnFieldE0 + empty list
//
// The two embedded impressions are constructed via the member-init list (X360
// indices 2 then 1). mInteractionRecords default-constructs empty; the X360
// `stw 0, 0xE0..0xF0` zeroes mnFieldE0 and the list's four slots, which is what
// the (empty) members already are -- the explicit zero-init below mirrors the
// X360 stores for the non-class field.
// ---------------------------------------------------------------------------
CMassiveRecord::CMassiveRecord(CMassiveAsset* pAsset, int nField14, int nField18)
    : CMassiveBaseObject("CMassiveRecord")
    , mnField14(nField14)        // this[5] = a3
    , mnField18(nField18)        // this[6] = a4
    , mpAsset(pAsset)
    , mImpression0(2)            // CMassiveRecordImpression(this+0x20, 2)
    , mImpression1(1)            // CMassiveRecordImpression(this+0x80, 1)
    , mpCurrentImpression(0)
    , mInteractionRecords()      // this[57..60] = 0 (empty list)
{
}

// ---------------------------------------------------------------------------
// CMassiveRecord::~CMassiveRecord (chained by the scalar deleting destructor
// @ 0x82BDD828)
//
// The X360 destructor tears down the interaction records before the embedded
// impressions and the base are destroyed (the latter run as member/base dtors).
// RemoveInteractionRecords is the explicit teardown step; the two impression
// members and the CMassiveBaseObject base unwind automatically afterwards.
// ---------------------------------------------------------------------------
CMassiveRecord::~CMassiveRecord()
{
    RemoveInteractionRecords();
}

// ---------------------------------------------------------------------------
// CMassiveRecord::RemoveInteractionRecords @ 0x82BDD568
//
//   list = &mInteractionRecords;            (a1 + 228 == +0xE4)
//   list->GoToStart();
//   while ( list->GetCurr() ) {             (*(a1 + 236) == +0xEC)
//       data = list->GetCurrData();
//       if ( data ) (**data)(data, 1);      virtual vector-deleting dtor
//       list->GoToNext();
//   }
//   list->RemoveAll();                      (void: xmassiveadclient.lib's CodeView)
// ---------------------------------------------------------------------------
void CMassiveRecord::RemoveInteractionRecords()
{
    mInteractionRecords.GoToStart();
    while ( mInteractionRecords.GetCurr() )
    {
        InteractionRecord* lpData = static_cast<InteractionRecord*>( mInteractionRecords.GetCurrData() );
        if ( lpData )
            lpData->mpVTable->mpfnVectorDeletingDestructor( lpData, 1 );
        mInteractionRecords.GoToNext();
    }

    mInteractionRecords.RemoveAll();
}

// ---------------------------------------------------------------------------
// CMassiveRecord::Reset @ 0x82BDD7A8
//
// Resets both embedded impression accumulators in place (each keeps its parent-
// record pointer; see CMassiveRecordImpression::Reset for the per-slot clear),
// then tail-calls RemoveInteractionRecords to empty the interaction list. The
// X360 inlines the two impression clears (one at +0x34.., one at +0x94..) before
// the branch into RemoveInteractionRecords; reproduced here BY NAME.
// ---------------------------------------------------------------------------
void CMassiveRecord::Reset()
{
    mImpression0.Reset(mImpression0.mnParentRecord);
    mImpression1.Reset(mImpression1.mnParentRecord);
    RemoveInteractionRecords();
}

} // namespace MassiveAdClient3
