#ifndef CGS_MATERIAL_RESOURCE_TYPE_H
#define CGS_MATERIAL_RESOURCE_TYPE_H

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"

// ShaderConstantsInternal / ShaderConstantsCPU are the on-disk shader-constant blocks
// embedded in a serialised material (relocated by FixUp). They live at global scope in
// GameShared/GameClasses/Graphics/CgsShaderConstants.h (the committed home), so they are
// forward-declared at global scope here.
struct ShaderConstantsInternal;
struct ShaderConstantsCPU;

namespace CgsResource
{
// Resource-type handler for a serialised material (a CgsGraphics::MaterialAssembly image).
// Derives from CgsResource::Type; FixUp/PostFixUp are vtable overrides. PostFixUpShaderConstants
// is a non-virtual helper. Only these three fix-up methods are bodied here; the class's other
// virtuals are homed by their own TUs and are not declared here (nothing in this TU needs them).
//
// The serialised blob operated on by these methods IS a CgsGraphics::MaterialAssembly:
//   +0x00  MaterialTechnique** mappMaterials      (technique table, rebased)
//   +0x08  u8                  mu8NumMaterials     (technique count)
//   +0x09  s8                  mi8NumSamplers
//   +0x0C  Sampler*            mpaSamplers         (20-byte samplers; name @+0, type @+12)
//   +0x10  ShaderConstantsInternal* mpVertexShaderConstants
//   +0x14  ShaderConstantsInternal* mpPixelShaderConstants
//   +0x18  ShaderConstantsCPU*      mpCPUShaderConstants
// Each MaterialTechnique holds a PROGRAM-block pointer @+0 (the program block embeds the
// ShaderConstantHashTable @+0x80) and per-stage constant-binding lists (+0x18 vertex /
// +0x1C pixel) with count bytes (+0x20 vertex / +0x21 pixel) and sampler-binding bookkeeping
// bytes (+0x22 total / +0x23 external / +0x24 list ptr).
class MaterialResourceType : public Type
{
public:
    // The registry id (CgsResourceTypeIds.h E_RESOURCETYPE_MATERIAL = 0x1). The
    // X360 getter is a trivial "return 1" that the linker ICF-folded with the
    // other trivial id getters, so it has no distinct export -- the VALUE is
    // attested by the type-id table. Registration needs it (id-keyed lookup).
    uint32_t GetTypeID() const ;
    // CgsMaterialResourceType.cpp:97 (ARTIST 0x828A9230), :130 and :164 (both expanded in it).
    ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;
    uint32_t GetShaderConstantSerialisedResourceDescriptorSize(ShaderConstantsInternal* lpShaderConstants, uint32_t luCurrentSize) const;
    uint32_t GetCPUShaderConstantsSerialisedResourceDescriptorSize(ShaderConstantsCPU* lpShaderConstants, uint32_t luCurrentSize) const;
    void FixUp(void* lpResource, const rw::Resource& lrResource) const ;
    void PostFixUp(void* lpResource, const rw::Resource& lrResource) const ;

    // Non-virtual helper (X360 0x828A77E8). The ShaderConstantsInternal* argument is
    // DWARF-attested but unused by the body, which reads the block from the material.
    void PostFixUpShaderConstants(void* lpResource, ShaderConstantsInternal* lpShaderConstants, bool lbVertexOrPixel) const;
};

}

#endif // CGS_MATERIAL_RESOURCE_TYPE_H
