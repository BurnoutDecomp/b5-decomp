#include "GameSource/Physics/PropManager/SharedIO/BrnPropInputInterface.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

// The original defined these four enqueue bodies in BrnPropInputInterface.h (ARTIST bakes that
// header's path and lines into their asserts, e.g. 0x822CCDEC li r5,311); they are emitted out
// of line here.
#define BRN_PROPINPUTINTERFACE_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\PropManager/SharedIO/BrnPropInputInterface.h"

// ===========================================================================
// BrnPhysics::Props::PropInputInterface enqueue bodies, reconstructed store-for-
// store from BURNOUT_X360_ARTIST.XEX. Each builds a prop-event payload inline in
// the X360 store order and appends it to the matching embedded EventQueue.
// ===========================================================================

namespace BrnPhysics
{
namespace Props
{
    // @0x822CCB60  PropInputInterface::AddPropInstance
    //   Enqueues an add-physical-prop request. Asserts the entity is a prop and NOT a
    //   part, and that the physical slot is in [0, KU_MAX_PHYSICAL_PROPS). Builds an
    //   AddPhysicalPropEvent inline (Matrix44Affine transform first, then the packed
    //   fields in the store order the X360 emits) and appends it to mAddPropQueue.
    //   DWARF sig (BrnPropInputInterface.h:74):
    //     AddPropInstance(PropEntityID, int32_t iPropTypeId, int32_t iSlot,
    //                     Matrix44Affine, bool bAddExtraComOffset, BrnWorld::EPropState).
    void PropInputInterface::AddPropInstance(
            BrnWorld::PropEntityID lEntityId,
            s32                    liPropTypeId,
            s32                    liSlot,
            Matrix44Affine         lTransform,
            bool                   lbAddExtraComOffset,
            BrnWorld::EPropState   leState)
    {
        lEntityId.AssertIsProp();   // BrnPropEntityID.h:278
        CGS_ASSERT_AT(!lEntityId.IsPart(), "!lEntityId.IsPart()", BRN_PROPINPUTINTERFACE_H_FILE, 253);
        CGS_ASSERT_AT(liSlot >= 0, "liSlot >= 0", BRN_PROPINPUTINTERFACE_H_FILE, 254);
        CGS_ASSERT_AT(liSlot < static_cast<s32>(BrnPhysics::Props::KU_MAX_PHYSICAL_PROPS),
                      "liSlot < static_cast< int32_t > ( BrnPhysics::Props::KU_MAX_PHYSICAL_PROPS )",
                      BRN_PROPINPUTINTERFACE_H_FILE, 255);

        AddPhysicalPropEvent lEvent;
        lEvent.mEntityId           = lEntityId;
        lEvent.miPropTypeId        = static_cast<s16>(liPropTypeId);
        lEvent.miSlot              = static_cast<s16>(liSlot);
        lEvent.mTransform          = lTransform;
        lEvent.meState             = leState;
        lEvent.mbAddExtraComOffset = lbAddExtraComOffset;

        mAddPropQueue.AddEvent(lEvent);
    }

    // @0x822CCCA0  PropInputInterface::AddPartInstance
    //   Enqueues an add-physical-part request. Asserts the entity is a prop AND is a
    //   part (nonzero part-index). Builds an AddPhysicalPartEvent inline (transform
    //   first, then the packed fields in the X360 store order) and appends it to
    //   mAddPartQueue (this+0xFB0). DWARF sig (BrnPropInputInterface.h:82):
    //     AddPartInstance(PropEntityID, int32_t iPropTypeId, int32_t iPartId,
    //                     Matrix44Affine, int32_t iSlot).
    void PropInputInterface::AddPartInstance(
            BrnWorld::PropEntityID lEntityId,
            s32                    liPropTypeId,
            s32                    liPartId,
            Matrix44Affine         lTransform,
            s32                    liSlot)
    {
        lEntityId.AssertIsProp();   // BrnPropEntityID.h:278
        CGS_ASSERT_AT(lEntityId.IsPart(), "lEntityId.IsPart()", BRN_PROPINPUTINTERFACE_H_FILE, 283);

        AddPhysicalPartEvent lEvent;
        lEvent.mEntityId    = lEntityId;
        lEvent.miPropTypeId = static_cast<s16>(liPropTypeId);
        lEvent.miPartId     = static_cast<s16>(liPartId);
        lEvent.mTransform   = lTransform;
        lEvent.miSlot       = static_cast<s16>(liSlot);

        mAddPartQueue.AddEvent(lEvent);
    }

    // @0x822CCE20  PropInputInterface::RemovePartInstance
    //   Enqueues a remove-physical-part request. Asserts the entity is a prop AND is a
    //   part, then appends an 8-byte RemovePhysicalPartEvent (EntityId + physical index)
    //   to mRemovePartQueue (this+0x28CC). DWARF sig (BrnPropInputInterface.h:92):
    //     RemovePartInstance(PropEntityID, int32_t iPhysicalIndex).
    void PropInputInterface::RemovePartInstance(BrnWorld::PropEntityID lEntityId,
                                                s32 liPhysicalIndex)
    {
        lEntityId.AssertIsProp();   // BrnPropEntityID.h:278
        CGS_ASSERT_AT(lEntityId.IsPart(), "lEntityId.IsPart()", BRN_PROPINPUTINTERFACE_H_FILE, 331);

        RemovePhysicalPartEvent lEvent;
        lEvent.mEntityId       = lEntityId;
        lEvent.miPhysicalIndex = liPhysicalIndex;

        mRemovePartQueue.AddEvent(lEvent);
    }

    // @0x822CCD88  PropInputInterface::RemovePropInstance
    //   The whole-prop twin of RemovePartInstance directly above, and its exact mirror in
    //   the asm -- same two tripwires with the part-index test INVERTED, same 8-byte event,
    //   different queue. Asserts the entity is a prop and is NOT a part, then appends a
    //   RemovePhysicalPropEvent { EntityId, physical index } to mRemovePropQueue (the
    //   console's `addi r3, r30, 0x1F60` seat; reached by name here).
    //
    //   The "!lEntityId.IsPart()" assert bakes this interface's OWN header path
    //   (gamesource/physics/PropManager/SharedIO/BrnPropInputInterface.h:311 == 0x137),
    //   not BrnPropEntityID.h -- which is how the two same-texted tripwires in the prop
    //   code are told apart.
    //
    //   Called by BrnWorld::PropCellManager::RemovePropFromSim @0x822DFF48.
    //   DWARF sig (BrnPropInputInterface.h:87): RemovePropInstance(PropEntityID, int32_t).
    void PropInputInterface::RemovePropInstance(BrnWorld::PropEntityID lEntityId,
                                                s32 liPhysicalIndex)
    {
        lEntityId.AssertIsProp();   // BrnPropEntityID.h:278
        CGS_ASSERT_AT(!lEntityId.IsPart(), "!lEntityId.IsPart()", BRN_PROPINPUTINTERFACE_H_FILE, 311);

        RemovePhysicalPropEvent lEvent;
        lEvent.mEntityId       = lEntityId;
        lEvent.miPhysicalIndex = liPhysicalIndex;

        mRemovePropQueue.AddEvent(lEvent);
    }

    // PropInputInterface::Append (DWARF h:57) is header-inline now (BrnPropInputInterface.h).
}
}
