#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"
#include "GameShared/GameClasses/Memory/MemoryMap/CgsMemoryMap.h"
#include "ppmalloc/EAGeneralAllocator.h"

namespace rw { struct IResourceAllocator; }

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnResource::DebugComponent::OnActivate @ 0x826626A8
//   BrnResource::DebugComponent::Update              @ 0x82666F38
//   BrnResource::DebugComponent::RenderHUD           @ 0x82662008
//   BrnResource::DebugComponent::InterpolateColours  @ 0x82661410
//
// The debug component is embedded in BrnResource::GameDataModule. The resource
// allocator statistics row and report callback follow the DecFIGS member shape;
// Their producer/reader chain uses the original GameDataModule memory map and
// allocator registry.

namespace BrnResource
{
    class GameDataModule;

    class DebugComponent
        : public CgsDev::DebugComponent
    {
    public:
        // DWARF BrnResourceDebugComponent.h:48 lists the constructor with no declaration line (implicit).

        struct MemTypeInfo
        {
            s32 miSize;
            s32 miCurrUsed;
            s32 miMaxUsed;
            f32 mfColInterp;

            // DWARF BrnResourceDebugComponent.h:85: header-inline. ARTIST expands it in Update's fade loop (the stored
            // maximum follows a new peak and restarts the colour transition).
            void UpdateMax()
            {
                if (miCurrUsed > miMaxUsed)
                {
                    mfColInterp = 1.0f;
                    miMaxUsed = miCurrUsed;
                }
            }
        };

        struct AllocatorInfo
        {
            CgsMemory::MemoryMap::EAllocatorType meAllocatorType;
            char macName[128];
            MemTypeInfo mMainMemInfo;
            MemTypeInfo mVideoMemInfo;
        };

        struct GenAllocUsage
        {
            u32 muAllocated;
            u32 muFree;
        };

        // X360 GameDataModule::Construct initializes this component inline;
        // DecFIGS preserves the two-argument typed constructor shape.
        void Construct(GameDataModule* lpModule, rw::IResourceAllocator* lpAllocator);

        // DecFIGS declaration and ARTIST vtable slots for the original stats reader/HUD.
        void RenderHUD(CgsDev::Debug2DImmediateRender* lpRender) ;
        void Update() ;

        // X360 0x827DD200; DecFIGS declares this accessor const.
        const char* GetName() const  { return "GameDataModule"; }

        // X360 0x826626A8. Registers the Show HUD flag and the two read-only
        // event-slot counters under this component's own path.
        void OnActivate() ;

        // DWARF h:106, body h:144..:151 (header-inline; ARTIST's out-of-line copy is 0x82661410): lfInterp weighs lCol0,
        // its complement lCol1; each channel is rounded to nearest.
        CgsDev::RGBA InterpolateColours(CgsDev::RGBA lCol0, CgsDev::RGBA lCol1, f32 lfInterp)
        {
            f32 lfInterp0 = lfInterp;
            f32 lfInterp1 = 1.0f - lfInterp;
            u8 luRed = static_cast<u8>(lCol0.GetRed() * lfInterp0 + lCol1.GetRed() * lfInterp1 + 0.5f);
            u8 luGreen = static_cast<u8>(lCol0.GetGreen() * lfInterp0 + lCol1.GetGreen() * lfInterp1 + 0.5f);
            u8 luBlue = static_cast<u8>(lCol0.GetBlue() * lfInterp0 + lCol1.GetBlue() * lfInterp1 + 0.5f);
            u8 luAlpha = static_cast<u8>(lCol0.GetAlpha() * lfInterp0 + lCol1.GetAlpha() * lfInterp1 + 0.5f);
            return CgsDev::RGBA(luRed, luGreen, luBlue, luAlpha);
        }

    private:
        // ARTIST 0x826627A8 passes this address as GeneralAllocator::ReportHeap's
        // callback; the first argument is the block record (the PPC callback ABI
        // has no component `this` parameter).
        static bool GeneralAllocatorReportCB(const EA::Allocator::GeneralAllocator::BlockInfo* lpBlockInfo,
                                             void* lpContext);

        GameDataModule*          mpModule;
        rw::IResourceAllocator*  mpAllocator;
        bool                     mbShowHud;
        // X360 +0x18 is an allocator-owned buffer containing 67 rows (164 bytes
        // each); only 24 allocator records are visited by Update.
        AllocatorInfo*           mpAllocatorInfo;
        s32                      miGameDataSlotsUsed;
        s32                      miGameDataSlotsFree;
    };

    CGS_STATIC_ASSERT((sizeof(DebugComponent::AllocatorInfo) == 164),
                  "ARTIST AllocatorInfo rows use a 0xA4 byte stride");
}
