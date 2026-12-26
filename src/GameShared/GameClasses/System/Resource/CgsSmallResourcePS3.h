#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"               // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Development/CgsStrStream.h"       // CgsDev::StrStream
#include "rw/rwcore_structs.h"                                        // rw::BaseResourceDescriptor(s)<N> (complete templates)
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"  // CgsResource::ResourceDescriptor (= rw::BaseResourceDescriptors<5>)
#include "GameShared/GameClasses/System/Resource/CgsSmallResource.h" // EMemCategory + forward decls (umbrella)

// The console in-memory resource descriptor: a compact, 3-pool form of the serialised rw
// resource descriptor. This file is named after its DecFIGS *PS3* DWARF source (which
// defines SmallResourceDescriptor / SmallResource); the X360 ARTIST target has no DWARF
// (IDA only), but the X360 IDA confirms the 3-pool shape used here.
//
// SmallResourceDescriptor derives from rw::BaseResourceDescriptors<3> -- one (size,
// alignment) pair per in-memory pool (main / graphics-system / graphics-local) -- which
// is distinct from the SERIALISED CgsResource::ResourceDescriptor (<5>, the on-disk
// memory categories). It carries no data of its own; the base supplies the three
// descriptor entries. Convert*RWDescriptor map between the 3-pool runtime form and the
// 5-entry serialised form.
//
// Reconstructed from the DecFIGS PS3 DWARF (CgsSmallResourcePS3.h). Method bodies are
// reconstructed when the Pool/ScratchPool load path that calls them is brought up.

namespace CgsResource
{
    // CgsSmallResourcePS3.h:28 - the three in-memory pools a console resource spans.
    enum ESmallResourceMemType
    {
        E_MEMTYPE_MAINMEMORY      = 0,
        E_MEMTYPE_GRAPHICS_SYSTEM = 1,
        E_MEMTYPE_GRAPHICS_LOCAL  = 2,
        E_MEMTYPE_NUMTYPES        = 3,
    };

    // DWARF CgsSmallResourcePS3.h:36. ARTIST 0x820F7024 holds exactly the two populated X360 mappings {0, 2} (0x820F702C is
    // already the next table); its users index it with no bounds check (0x828ED678..0x828ED688, 0x828FED28..).
    const s32 kaiResourceToRWResourceMap[] = { 0, 2 };

    // DWARF CgsSmallResourcePS3.h:60. ARTIST 0x820F702C: {0x82001718, 0x8200170C, 0x82001704}, read by
    // AllocateMemoryForResource (0x828FDD50) and DebugPrintAllocListSet (0x828DA6D8..).
    const char* const SMALL_RESOURCE_TYPE_NAMES[3] = { "MAIN", "PHYSICAL", "DUMMY" };

    // CgsSmallResourcePS3.h:80
    struct SmallResourceDescriptor : public rw::BaseResourceDescriptors<3>
    {
        // RECONCILE: the X360 spells these as nested typedefs of the serialised rw
        // descriptor (ResourceDescriptor::MemoryResourceDescriptor /
        // ::GraphicsSystemResourceDescriptor / ::GraphicsLocalResourceDescriptor). The
        // generated vendor rw header does not expose those nested names; each is the
        // descriptor element type rw::BaseResourceDescriptor (one size/align pair) and
        // is layout-identical, so they are aliased to it directly here.
        typedef rw::BaseResourceDescriptor SmallMemoryDescriptor;
        typedef rw::BaseResourceDescriptor SmallGraphicsSystemDescriptor;
        typedef rw::BaseResourceDescriptor SmallGraphicsLocalDescriptor;

        // :84. The main-memory descriptor defaults to the identity descriptor {0, 1}: a default-
        // constructed local copies that temporary into lane 0 (ARTIST 0x82514630..0x82514678 in
        // GuiModule::UpdateCarPoolValidation: the {0,1} temp at +0x58 is loaded as one doubleword and
        // stored into the descriptor), and the other two lanes keep BaseResourceDescriptor's own {0, 1}.
        SmallResourceDescriptor(const SmallMemoryDescriptor& lrMemoryDescriptor = SmallMemoryDescriptor())
        {
            m_baseResourceDescriptors[E_MEMTYPE_MAINMEMORY] = lrMemoryDescriptor;
        }
        SmallResourceDescriptor(u32 luSize, u32 luAlignment);                      // :90
        // :96. Header-inline (DWARF lists the constructor under CgsSmallResourcePS3.h:96 with no .cpp
        // home): the base's {0, 1} entries, then the out-of-line CreateFromRWDescriptor 0x826661F8
        // (DoCreatePoolRequest 0x82905124..0x8290514C).
        SmallResourceDescriptor(const ResourceDescriptor& lrDescriptor)
        {
            CreateFromRWDescriptor(lrDescriptor);
        }

        void CreateFromRWDescriptor(const ResourceDescriptor& lrDescriptor);      // :103
        // :127. Header-inline: ARTIST expands it at 0x828ED6A4..0x828ED6C8 and 0x828FED48..0x828FED6C and holds no copy.
        // RW lanes 0 and 2 carry the two populated descriptors; the other three become the identity {0, 1}.
        void ConvertToRWDescriptor(ResourceDescriptor& lrDescriptor) const
        {
            lrDescriptor.m_baseResourceDescriptors[0] = m_baseResourceDescriptors[0];
            lrDescriptor.m_baseResourceDescriptors[2] = m_baseResourceDescriptors[1];
            lrDescriptor.m_baseResourceDescriptors[3].SetAlignment(1);
            lrDescriptor.m_baseResourceDescriptors[3].SetSize(0);
            lrDescriptor.m_baseResourceDescriptors[4].SetAlignment(1);
            lrDescriptor.m_baseResourceDescriptors[4].SetSize(0);
            lrDescriptor.m_baseResourceDescriptors[1].SetAlignment(1);
            lrDescriptor.m_baseResourceDescriptors[1].SetSize(0);
        }

        const SmallMemoryDescriptor&         GetMemoryResourceDescriptor() const;          // :147
        SmallMemoryDescriptor&               GetMemoryResourceDescriptor() { return m_baseResourceDescriptors[E_MEMTYPE_MAINMEMORY]; }   // :153
        const SmallGraphicsSystemDescriptor& GetGraphicsSystemResourceDescriptor() const; // :160
        SmallGraphicsSystemDescriptor&       GetGraphicsSystemResourceDescriptor();        // :166
        const SmallGraphicsLocalDescriptor&  GetGraphicsLocalResourceDescriptor() const;  // :172
        SmallGraphicsLocalDescriptor&        GetGraphicsLocalResourceDescriptor();         // :178

        u32 GetSize() const { return m_baseResourceDescriptors[E_MEMTYPE_MAINMEMORY].GetSize(); }   // :184
        u32 GetAlignment() const;   // :190
    };

    // CgsSmallResourcePS3.h:216 - the in-memory resource itself: one base pointer per
    // in-memory pool (main / graphics-system / graphics-local), i.e. the 3-pool form of
    // rw::Resource. Carries no data of its own (the base supplies the three pointers).
    // This is what ResourceHandle::Resource resolves to (the Pool's mResource is one).
    struct SmallResource : public rw::BaseResources<3>
    {
        // RECONCILE: the PS3 DWARF spells these via BaseResources<6>::BaseResource (the
        // element type); the vendor rw template's element is a raw void*, used directly.
        typedef void* SmallMemoryResource;
        typedef void* SmallGraphicsSystemResource;
        typedef void* SmallGraphicsLocalResource;

        // :220. The three lanes start at zero (BaseResources<3>) and the main-memory lane takes the
        // argument, which defaults to a null temporary (the `stw r30, 0x58(r1)` pair at ARTIST
        // 0x82514634 / 0x82514678 in GuiModule::UpdateCarPoolValidation).
        SmallResource(const SmallMemoryResource& lrMemoryResource = SmallMemoryResource())
        {
            m_baseResources[E_MEMTYPE_MAINMEMORY] = lrMemoryResource;
        }
        // :226. Header-inline: zeroed lanes, then the out-of-line CreateFromRWResource 0x828EB6E8
        // (DoCreatePoolRequest 0x82905114..0x82905120).
        SmallResource(const rw::Resource& lrResource)
        {
            CreateFromRWResource(lrResource);
        }
        // DWARF CgsSmallResourcePS3.h:233 takes the rw::Resource; its const lane accessors return by value (cmpwi at 0x828EB70C).
        void CreateFromRWResource(const rw::Resource& lrResource);    // :233
        // CgsSmallResourcePS3.h:246. ARTIST writes every RenderWare lane.
        void ConvertToRWResource(rw::Resource& lrResource)
        {
            lrResource.m_baseResources[0] = m_baseResources[0];
            lrResource.m_baseResources[2] = m_baseResources[1];
            lrResource.m_baseResources[3] = 0;
            lrResource.m_baseResources[4] = 0;
            lrResource.m_baseResources[1] = 0;
        }
        // Header-inline (DWARF CgsSmallResourcePS3.h:258/264; ARTIST has no out-of-line
        // copy). The const one returns the lane by value: every ARTIST const ResourcePtr
        // accessor (e.g. operator-> const @0x8246E2F8, line 563) tests that value with a
        // signed cmpwi where the non-const ones (by reference) use cmplwi.
        SmallMemoryResource GetMemoryResource() const { return m_baseResources[E_MEMTYPE_MAINMEMORY]; }
        SmallMemoryResource& GetMemoryResource() { return m_baseResources[E_MEMTYPE_MAINMEMORY]; }
        SmallGraphicsSystemResource GetGraphicsSystemResource() const;     // :270
        SmallGraphicsSystemResource& GetGraphicsSystemResource();          // :276
        SmallGraphicsLocalResource  GetGraphicsLocalResource() const;      // :282
        SmallGraphicsLocalResource& GetGraphicsLocalResource();            // :288

        // :294. Header-inline: 52 ARTIST units hold their own copy of the name table this reads, and none emits a body.
        const char* GetResourceTypeName(u32 luType) { return SMALL_RESOURCE_TYPE_NAMES[luType]; }
    };

    // The two conversions from the RenderWare form. Their asserts name this header (CgsSmallResourceX360.h in ARTIST, lines 200..202 and
    // 101..103), so their bodies stand here: a caller that sees them lets the source and the result share a stack slot
    // (DoCreatePoolRequest 0x829050C8 / 0x82905124, both at 0x90(r1)).
    // ARTIST 0x828EB6E8: lanes 0 and 2 carry the two populated resources; the other three must be empty.
    inline void SmallResource::CreateFromRWResource(const rw::Resource& lrResource)
    {
        CGS_ASSERT_STREAM_AT(lrResource.GetUninitializedResource() == 0,
            "Can not convert from rw resource with unitialized memory\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsSmallResourceX360.h", 200);
        CGS_ASSERT_STREAM_AT(lrResource.GetDisposableUninitializedResource() == 0,
            "Can not convert from rw resource with unitialized memory\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsSmallResourceX360.h", 201);
        CGS_ASSERT_STREAM_AT(lrResource.GetDisposableResource() == 0,
            "Can not convert from rw resource with unitialized memory\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsSmallResourceX360.h", 202);
        m_baseResources[0] = lrResource.GetMemoryResource();   // main      <- rw[0]
        m_baseResources[1] = lrResource.GetPhysicalMemoryResource();   // graphics  <- rw[2]
    }

    // ARTIST 0x826661F8: lanes 0 and 2 again; an unused lane must have no size and an alignment of at most 1.
    inline void SmallResourceDescriptor::CreateFromRWDescriptor(const ResourceDescriptor& lrDescriptor)
    {
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[3].m_size == 0 && lrDescriptor.m_baseResourceDescriptors[3].m_alignment <= 1u,
            "Can not convert from rw descriptor with unitialized memory\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsSmallResourceX360.h", 101);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[4].m_size == 0 && lrDescriptor.m_baseResourceDescriptors[4].m_alignment <= 1u,
            "Can not convert from rw descriptor with unitialized memory\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsSmallResourceX360.h", 102);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[1].m_size == 0 && lrDescriptor.m_baseResourceDescriptors[1].m_alignment <= 1u,
            "Can not convert from rw descriptor with unitialized memory\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsSmallResourceX360.h", 103);
        m_baseResourceDescriptors[0] = lrDescriptor.m_baseResourceDescriptors[0];   // main     <- serialised[0]
        m_baseResourceDescriptors[1] = lrDescriptor.m_baseResourceDescriptors[2];   // graphics <- serialised[2]
    }
}
