#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribute.h"
#include "attribinstance.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/vechashmap.h"  // Class::GetKey
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   Attrib::Instance::Change              @ 0x8280D1A8
//   Attrib::Instance::ChangeWithDefault   @ 0x8280D258
//   Attrib::Instance::Get                 @ 0x828081B0
//   Attrib::Instance::GetAttributePointer @ 0x82805880
//   Attrib::Instance::GetClass            @ 0x82802F18
//   Attrib::Instance::GetCollection       @ 0x82802F40
//   Attrib::Instance::Instance            @ 0x82802DB8   (Collection*, owner)
//   Attrib::Instance::Instance            @ 0x8280A248   (const RefSpec&, owner)
//   Attrib::Instance::~Instance           @ 0x8280D100
//
// AttribSys SDK (no PC binary / open source present -> reconstructed from the
// console build). An Instance is a ref-counted handle onto an Attrib::Collection.
// Construction/destruction maintain the collection refcount; Change swaps the
// referenced collection; the accessors forward into the collection. Collection
// internals are owned by the SDK and accessed by their recovered field offsets.

namespace Attrib
{
    // Attrib::Instance and Collection are declared in attribinstance.h.

    // Attrib::Instance::Unmodify @ 0x8280D118
    // Drop a "modified" instance back onto its parent/default collection. When the modified
    // flag (muFlags bit0) is set, swap the referenced collection for its parent (Collection
    // +0x0C), re-cache the parent's attribute-data block (or null when there is no parent),
    // AddRef the new collection, release the old one, and clear the modified flag.
    void Instance::Unmodify()
    {
        if ((muFlags & 1u) != 0)
        {
            const Collection* const lpOld = mpCollection;
            mpCollection = lpOld->mpParent;
            if (mpCollection)
            {
                mpAttributeData = mpCollection->mpData;
                mpCollection->AddRef(0);
            }
            else
            {
                mpAttributeData = 0;
            }
            lpOld->Release(0);
            muFlags &= ~1u;
        }
    }

    // Attrib::RefSpec::RefSpec (copy) @ 0x82803560
    // Memberwise-copy the two keys and the resolved collection pointer; if a collection was
    // resolved, AddRef it by bumping its shared refcount (asserting it has not saturated).
    RefSpec::RefSpec(const RefSpec& lrOther)
        : mClassKey(lrOther.mClassKey)
        , mCollectionKey(lrOther.mCollectionKey)
        , mpCollectionPtr(lrOther.mpCollectionPtr)
    {
        if (mpCollectionPtr)
        {
            mpCollectionPtr->HashMap::AddRef();
        }
    }

    Instance::Instance(Collection* lpCollection, void* lpOwner)
        : mpCollection(lpCollection), mpAttributeData(0), mpOwner(lpOwner), muFlags(0)
    {
        if (lpCollection)
        {
            // X360 `lwz r11,0x20(r30); if (!r11) instance[0xC] = 1` -- a collection
            // with NO source vault carries no default layout to fall back on.
            if (lpCollection->mpSource == 0)
                muFlags = 1;
            mpAttributeData = lpCollection->mpData;
            lpCollection->HashMap::AddRef();
        }
    }

    // ------------------------------------------------------------------------
    // Attrib::Instance::Instance(const RefSpec&, void*) @ 0x8280A248
    // ------------------------------------------------------------------------
    // The X360 body, in full:
    //     mr   r31,r3 / mr r3,r4 / mr r29,r5
    //     bl   Attrib__RefSpec__GetCollection      ; r30 = the resolved collection
    //     stw  r29,8(r31)  ; mpOwner
    //     stw  r30,0(r31)  ; mpCollection
    //     stw  r11,4(r31)  ; mpAttributeData = 0
    //     stw  r11,0xC(r31); muFlags         = 0
    //     beq  -> return                          ; null collection: nothing more to do
    //     lwz  r11,0x20(r30) ; if (!collection->mpSource) muFlags = 1
    //     lwz  r11,0x1C(r30) ; mpAttributeData = collection->mpData
    //     lhz  r11,8(r30)    ; bounded ++collection->muRefCount  (attribhashmap.h:622)
    // From 0x8280A264 onward the field initialization/refcount sequence matches the
    // Collection* ctor @0x82802DCC. C++03 has no delegating constructors, so the same
    // native stores and AddRef are stated here after the one RefSpec resolve.
    //
    // ⚠️ The resolve DOUBLE-COUNTS on purpose, and that is the console's behaviour, not a
    // reference: RefSpec::GetCollection AddRefs when it caches a freshly-resolved collection in
    // the ref, and then this ctor AddRefs again for the handle. ~Instance drops the handle's
    // reference; the ref keeps its own until RefSpec::Clean(). Do not "fix" one of the two.
    //
    // DWARF attribsys.h:753 declares `const Attrib::Collection* GetCollection() const` and
    // attribsys.h:534 types mCollection as `const Attrib::Collection*`; the header carries both
    // spellings now, so the resolve needs no cast.
    Instance::Instance(const RefSpec& lrRefSpec, void* lpOwner)
        : mpCollection(lrRefSpec.GetCollection())
        , mpAttributeData(0)
        , mpOwner(lpOwner)
        , muFlags(0)
    {
        if (mpCollection)
        {
            if (mpCollection->mpSource == 0)
                muFlags = 1;
            mpAttributeData = mpCollection->mpData;
            mpCollection->HashMap::AddRef();
        }
    }

    // Copy construct. NOT an X360 out-of-line symbol (the console inlines it everywhere);
    // the PS3 DWARF attests the SDK declares it at attribinstance.cpp:37. The body is
    // DERIVED from the refcount invariant ~Instance @0x8280D100 enforces -- it releases
    // mpCollection unconditionally, so a copy that shared the pointer without taking a
    // reference would give one AddRef and two Releases. Shape and the bounded-AddRef
    // spelling follow the attested sibling RefSpec::RefSpec(const RefSpec&) @0x82803560
    // just above. mpAttributeData is copied rather than re-derived: it is already the
    // source's `collection->mpData` (or its DefaultDataArea override, which re-deriving
    // would throw away).
    Instance::Instance(const Instance& lrOther)
        : mpCollection(lrOther.mpCollection)
        , mpAttributeData(lrOther.mpAttributeData)
        , mpOwner(lrOther.mpOwner)
        , muFlags(lrOther.muFlags)
    {
        if (mpCollection)
        {
            mpCollection->HashMap::AddRef();
        }
    }

    // Attrib::Instance::operator= @ 0x8280DE08
    //     mr r30,r4 / mr r31,r3
    //     lwz r4,0(r30)          ; rhs.mpCollection
    //     bl  Attrib__Instance__Change
    //     lwz r11,8(r30) / stw r11,8(r31)     ; mpOwner = rhs.mpOwner
    //     lwz r11,0xC(r30) / stw r11,0xC(r31) ; muFlags = rhs.muFlags
    //     mr  r3,r31             ; return *this
    // Change() does the whole refcount transition (release the old collection, take a
    // reference on the new one, re-cache mpAttributeData), which is why nothing here
    // touches +4. Note the flag word is copied AFTER Change, so it OVERWRITES the bit0
    // Change just recomputed from the new collection's source vault -- reproduce that;
    // for a right-hand side built over the same collection the two agree anyway.
    Instance& Instance::operator=(const Instance& lrOther)
    {
        Change(lrOther.mpCollection);
        mpOwner = lrOther.mpOwner;
        muFlags = lrOther.muFlags;
        return *this;
    }

    Instance::~Instance()
    {
        if (mpCollection)
            mpCollection->Release(0);
    }

    // DWARF attribsys.h:496 `void Change(const Attrib::Collection*)`; ARTIST 0x8280D1A8 keeps no result.
    void Instance::Change(const Collection* lpNewCollection)
    {
        if (lpNewCollection != mpCollection)
        {
            Unmodify();
            if (mpCollection)
                mpCollection->Release(0);

            bool lbHasDefault = false;
            mpCollection = lpNewCollection;
            if (lpNewCollection)
            {
                lpNewCollection->AddRef(0);
                mpAttributeData = mpCollection->mpData;
                lbHasDefault = (mpCollection->mpSource == 0);
            }

            if (lbHasDefault)
                muFlags |= 1u;
            else
                muFlags &= ~1u;
        }
    }

    // DWARF attribinstance.cpp:331 / attribsys.h:498 `void ChangeWithDefault(const Attrib::RefSpec&)`.
    void Instance::ChangeWithDefault(const RefSpec& lrRefSpec)
    {
        Change(lrRefSpec.GetCollectionWithDefault());
    }

    Attribute Instance::Get(u64 luAttributeKey) const
    {
        return mpCollection ? mpCollection->Get(*this, luAttributeKey) : Attribute();
    }

    // @0x82805880 -- `lwz r3,0(r3); if (!r3) return 0; b Attrib__Collection__GetData`.
    // The branch is a TAIL CALL, so r4 (the 64-bit attribute key) and r5 (the element
    // index) reach Collection::GetData @0x82804FD0 untouched. This is the ONE
    // GetAttributePointer symbol in the image; the no-argument spelling that used to sit
    // beside it was Hex-Rays' view of this same body and is retired.
    void* Instance::GetAttributePointer(u64 luAttributeKey, u32 luIndex) const
    {
        if (!mpCollection)
            return 0;
        return mpCollection->GetData(luAttributeKey, luIndex);
    }

    u64 Instance::GetClass() const
    {
        if (!mpCollection)
            return 0;
        const Class* lpClass = mpCollection->mpClass;
        return lpClass ? lpClass->GetKey() : 0;
    }

    u64 Instance::GetCollection() const
    {
        return mpCollection ? mpCollection->mKey : 0;
    }
}
