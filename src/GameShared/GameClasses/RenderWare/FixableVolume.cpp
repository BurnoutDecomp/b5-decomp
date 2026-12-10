#include "GameShared/GameClasses/RenderWare/FixableVolume.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\renderware\\FixableVolume.cpp"
// ARTIST FixUp 828A87A0 and FixDown 828A8830 store the converted word
// before reporting unsupported types. The serialized type id occupies mpVTable's
// slot until FixUp (DWARF's `vType` local carries it).

namespace BrnPhysics
{
namespace Props
{
    void FixableVolume::FixUp()
    {
        // DWARF FixableVolume.cpp:52 `rw::collision::VolumeType vType`. FixUp runs over the serialised block, where the
        // vtable slot still holds the type id (the sibling resource types' FixDown stores it the same way).
        const rw::collision::VolumeType vType = static_cast<rw::collision::VolumeType>(reinterpret_cast<uintptr_t>(mpVTable));
        mpVTable = rw::collision::gVolumeVTable[vType];
        // ARTIST 0x828A87CC..0x828A87E4: the same five-entry jump table as FixDown, one break per case label.
        switch (vType)
        {
            case 1: break;
            case 2: break;
            case 3: break;
            case 4: break;
            case 5: break;
            default:
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("Unsupported type\n", CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 92));
                CgsDev::Assert::EndAssert();
                return;
        }
    }

    void FixableVolume::FixDown()
    {
        // DWARF FixableVolume.cpp:106 `rw::collision::VolumeType vType`; the serialised block keeps the type id in the
        // vtable slot (ClusteredMeshResourceType::FixDown stores it the same way).
        const rw::collision::VolumeType vType = GetType();
        mpVTable = reinterpret_cast<rw::collision::Volume::VTable*>(vType);
        // ARTIST 0x828A8850..0x828A8868: a five-entry jump table (`addi r10,r11,-1 ; cmplwi r10,4 ; bctr`),
        // every entry the common exit 0x828A88A0, so each case label carries its own break.
        switch (vType)
        {
            case 1: break;
            case 2: break;
            case 3: break;
            case 4: break;
            case 5: break;
            default:
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("Unsupported type\n", CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 156));
                CgsDev::Assert::EndAssert();
                return;
        }
    }
}
}

#undef CGS_ARTIST_FILE
