#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptObjectController.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptObjectController.cpp"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"            // CGS_ASSERT, Begin/Fire/EndAssert
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (dynamic assert message)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"   // CgsGui::GuiComponent::GetName
#include "SDKs/EATech/include/Apt/AptString/EAString.h"       // EAStringC (AptNativeString) temporary
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"      // AptBoolean::Create

// CgsGui::ObjectController - the apt display-object control bridge.
// Reconstructed from BURNOUT_X360_ARTIST.XEX (CgsAptObjectController.cpp):
//   ~ObjectController        @ 0x8284A5F0
//   Register                 @ 0x8284A610
//   UnRegister               @ 0x8284A728
//   GetName                  @ 0x8284A838
//   AttachController         @ 0x8284A8E0
//   GetObjectValue           @ 0x8284A9F0
//   SetObjectVariableBoolean @ 0x8284ADD8
//
// Notes on the X360 idioms de-optimized here:
//   - The Begin/Fire/EndAssert triplet + the streamed/plain assert string folds to
//     CGS_ASSERT(cond,"msg"); the one assert that streams the component name is kept
//     as an explicit StrStream build (the same dynamic-message form the X360 emits).
//   - The X360 builds an EAStringC from the key on the stack, calls the static
//     AptExtObject::Get/SetVariable, then drops the temporary's internal refcount.
//     That whole sequence is the codegen of a plain `EAStringC lKey(lpacKey)` local;
//     it is reconstructed as such (the ctor InitFromBuffer / dtor DecreaseInternalRef
//     are the inlined temporary lifetime).
//   - The "component is on the stage" assert reads the bound AptValue's packed type/
//     flag word (mnValueData) and tests its display-object bit. The bit is accessed
//     through the named union member, not a raw offset poke.

namespace CgsGui
{
    // CgsAptObjectController.h:199 - apt extension hash-table sizing (the iNumMembers
    // an ObjectController reserves when it constructs its AptExtObject base).
    const s32 ObjectController::KI_NUM_HASHTABLE_ENTRIES = 1;

    // The bound apt reference's packed type/flag word bit the X360 tests to confirm
    // the component is a live on-stage display object before driving it. The X360
    // reads `mnValueData >> 27 & 1`; expressed here as a named mask on the AptValue
    // type/flag word so no raw offset is used.
    static const u32 KU_APT_ONSTAGE_FLAG_MASK = 1u << 27;

    // X360 0x8284A5F0. Clear the controller state, then the AptExtObject base
    // destructor runs (emitted by the compiler as the base-dtor tail call).
    ObjectController::~ObjectController()
    {
        mbRegistered         = false;
        mpControlledObject   = 0;
        mpComponentReference = 0;
    }

    // X360 0x8284A838. Return the controlled component's name.
    const char* ObjectController::GetName()
    {
        CGS_ASSERT_STREAM_AT(mpControlledObject != 0, "Invalid component in GetName", CGS_ARTIST_FILE, 104);
        return mpControlledObject->GetName();
    }

    // X360 0x8284A610. Register this object as an apt extension.
    void ObjectController::Register()
    {
        CGS_ASSERT_STREAM_AT(mpControlledObject != 0, "Cannot register ourselves without knowing which GuiComponent we're attached to", CGS_ARTIST_FILE, 67);

        CGS_ASSERT_STREAM_AT(!mbRegistered, "This object is already registered. Please UnRegister() first", CGS_ARTIST_FILE, 68);

        AptRegisterExtension(this);
        mbRegistered = true;
    }

    // X360 0x8284A728. Tear down the apt-extension registration.
    void ObjectController::UnRegister()
    {
        CGS_ASSERT_STREAM_AT(mpControlledObject != 0, "Not target object", CGS_ARTIST_FILE, 84);
        CGS_ASSERT_STREAM_AT(mbRegistered, "This object is not registered.", CGS_ARTIST_FILE, 85);

        mbRegistered = false;
        AptUnRegisterExtension(this);
    }

    // X360 0x8284A8E0. Bind the apt-side component reference.
    void ObjectController::AttachController(AptValue* lpComponentReference)
    {
        CGS_ASSERT_AT(lpComponentReference != 0, "Invalid reference", CGS_ARTIST_FILE, 119);
        CGS_ASSERT_AT(lpComponentReference != 0 &&
                       (lpComponentReference->mnValueData & KU_APT_ONSTAGE_FLAG_MASK) != 0,
                   "Invalid AptValue", CGS_ARTIST_FILE, 120);

        mpComponentReference = lpComponentReference;
    }

    // X360 0x8284A9F0. Look the named ActionScript variable up on the bound reference.
    AptValue* ObjectController::GetObjectValue(const char* lpacKey)
    {
        // DWARF CgsAptObjectController.cpp:138 / :139 / :146 / :150 lStrStream (the streamed asserts, ARTIST 0x8284AA30 /
        // 0x8284AA94 / 0x8284ABB4).
        CGS_ASSERT_STREAM_AT(lpacKey != 0, "Invalid key", CGS_ARTIST_FILE, 138);
        CGS_ASSERT_STREAM_AT(mpComponentReference != 0,
                             "This controller has not been set up yet (Key : " << lpacKey << ")",
                             CGS_ARTIST_FILE, 139);

        if (!mpComponentReference->getIsDefined())
        {
            if (mpControlledObject != 0)
            {
                CGS_FAIL_STREAM_AT("Component is not on the stage so can't be controlled : "
                                   << mpControlledObject->GetName() << "\n", CGS_ARTIST_FILE, 146);
            }
            else
            {
                CGS_FAIL_STREAM_AT("Component is not on the stage so can't be controlled : Name Unavailable\n",
                                   CGS_ARTIST_FILE, 150);
            }
        }

        EAStringC lKey(lpacKey);
        return GetVariable(mpComponentReference, &lKey);
    }

    // GetObjectVariableFloat (X360 0x824E23E0) is header-inline: see CgsAptObjectController.h:269.

    // The two stage coordinates, _y read first as the console reads them, packed into the
    // low lanes with the upper two zeroed.
    Vector2 ObjectController::GetPos()
    {
        const f32 lfPosY = GetPosY();
        const f32 lfPosX = GetPosX();

        Vector2 lv2Pos(lfPosX, lfPosY);
        return lv2Pos;
    }

    // X360 0x8284ADD8. Set the named ActionScript boolean variable on the reference.
    void ObjectController::SetObjectVariableBoolean(const char* lpacVariable, bool lbValue)
    {
        // ARTIST 0x8284AE6C / 0x8284AED0 / 0x8284AF40: three streamed asserts (lines 194..196); the third reads the
        // reference's defined bit through the accessor with no null test (0x8284AED8..0x8284AEE4).
        CGS_ASSERT_STREAM_AT(lpacVariable != 0, "Invalid variable information", CGS_ARTIST_FILE, 194);
        CGS_ASSERT_STREAM_AT(mpComponentReference != 0, "This controller has not been set up yet", CGS_ARTIST_FILE, 195);
        CGS_ASSERT_STREAM_AT(mpComponentReference->getIsDefined(),
                             "Invalid AptValue -- trying to set a reference that isn't defined", CGS_ARTIST_FILE, 196);

        EAStringC lVariable(lpacVariable);
        AptBoolean* lpBooleanValue = AptBoolean::Create(lbValue);
        SetVariable(mpComponentReference, &lVariable, lpBooleanValue);
    }
}

// FOLDED FROM CgsAptObjectController_wS34_00.cpp
// CgsAptObjectController_wS34_00.cpp -- ObjectController::SetObjectVariableFloat
// (CgsAptObjectController.cpp family), reconstructed from the console image.

#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptObjectController.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT
#include "SDKs/EATech/include/Apt/AptString/EAString.h"   // EAStringC temporary
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"    // AptFloat::Create

namespace CgsGui
{
    // set the named ActionScript float variable on the bound apt reference.
    // The float twin of SetObjectVariableBoolean: same three asserts, AptFloat payload.
    void ObjectController::SetObjectVariableFloat(const char* lpacVariable, f32 lfValue)
    {
        // The float twin of the boolean setter above: the same three streamed asserts at lines 173..175.
        CGS_ASSERT_STREAM_AT(lpacVariable != 0, "Invalid variable information", CGS_ARTIST_FILE, 173);
        CGS_ASSERT_STREAM_AT(mpComponentReference != 0, "This controller has not been set up yet", CGS_ARTIST_FILE, 174);
        CGS_ASSERT_STREAM_AT(mpComponentReference->getIsDefined(),
                             "Invalid AptValue -- trying to set a reference that isn't defined", CGS_ARTIST_FILE, 175);

        EAStringC lVariable(lpacVariable);
        AptFloat* lpFloatValue = AptFloat::Create(lfValue);
        SetVariable(mpComponentReference, &lVariable, lpFloatValue);
    }
}

#undef CGS_ARTIST_FILE
