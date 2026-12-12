#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHeader.h"
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiGeometryObjects.h"
namespace CgsGui
{
    // Qualified calls below: CgsGuiUnity also holds CgsResource::Relocate (CgsGuiGeometryObjects.cpp), which ADL would find.
    template<class T> static T* Relocate(T* p, u32 luBaseValue)
    {
        // Cast evidence: the stored words are serialised file offsets, not pointers yet (ARTIST 0x828559EC / 0x828559F4
        // `add r3,r7,r4`), so the relocation is integer arithmetic on the raw value, as CgsGuiHudMessage.cpp's FixUp.
        return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(p) + luBaseValue);
    }
    // DWARF CgsAptDataHeader.cpp:66. ARTIST has no out-of-line copy: every caller (AptDataHeaderType::FixUp
    // 0x828559D8) expands it, so this member is part of the CgsGuiUnity build.
    void AptDataHeader::FixUp(u32 luBaseValue)
    {
        mpGeomStruct = CgsGui::Relocate(mpGeomStruct, luBaseValue);
        mpConstData = CgsGui::Relocate(mpConstData, luBaseValue);
        mpAptData = CgsGui::Relocate(mpAptData, luBaseValue);
        mpacMovieName = CgsGui::Relocate(mpacMovieName, luBaseValue);
        mpGeomStruct->FixUp(luBaseValue);
    }
    // DWARF CgsAptDataHeader.cpp:33 (inlined into AptDataHeaderType::FixDown 0x8285D980 the same way).
    void AptDataHeader::FixDown(u32 luBaseValue, bool lbEndianSwap)
    {
        mpGeomStruct->FixDown(luBaseValue, lbEndianSwap);
        mpacMovieName = CgsGui::Relocate(mpacMovieName, 0u - luBaseValue);
        mpAptData = CgsGui::Relocate(mpAptData, 0u - luBaseValue);
        mpConstData = CgsGui::Relocate(mpConstData, 0u - luBaseValue);
        mpGeomStruct = CgsGui::Relocate(mpGeomStruct, 0u - luBaseValue);
    }
}
