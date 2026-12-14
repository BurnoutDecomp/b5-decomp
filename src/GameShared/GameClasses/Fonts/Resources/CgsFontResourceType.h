#ifndef CGS_FONT_RESOURCE_TYPE_H
#define CGS_FONT_RESOURCE_TYPE_H

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"

namespace CgsResource
{
    // The font resource-type handler -- resource type id 0x21 ("Font"). Reconstructed from the
    // DecFIGS PS3 header (GameShared/GameClasses/Fonts/Resources/CgsFontResourceType.h) and the
    // X360 ARTIST bodies:
    //   GetTypeID         0x82834E50  (=33)
    //   FixUp             0x82835AF0  (rebase glyph arrays + page array; null texture state)
    //   FixDown           0x82835BF8  (inverse, incl. each page pointer)
    //   GetImportPointer  0x82834E60  (import i = the i-th atlas page, mpapTextures[i])
    //   Serialise         0x82835C60  (slot 12 of the vtable at 0x820A0F60)
    //
    // The runtime resource is a CgsResource::Font. Its atlas pages are imported RwRasters, so the
    // pool resolves muNumTexturePages imports into mpapTextures[].
    class FontResourceType : public Type
    {
    public:
        // No user-declared constructor: DWARF lists FontResourceType::FontResourceType() as an implicit member (its dump entry carries the
        // struct's own line, CgsFontResourceType.h:2); ARTIST expands the vtable store inline in RegisterResourceTypes 0x82667EA8.

        virtual uint32_t           GetTypeID() const;
        virtual ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const;
        virtual void               FixDown(void* lpResource, const rw::Resource& lrResource) const;
        virtual void               FixUp(void* lpResource, const rw::Resource& lrResource) const;
        virtual uint32_t           GetImportCount(const void* lpResource) const;
        virtual void               GetImportPointer(const void* lpResource, uint32_t luIndex, uint32_t* lpuOffset, const void** lppValue) const;
        virtual void*              Serialise(const void* lpResource, const rw::Resource& lSerialisedResource,
                                             const ResourceDescriptor& lSerialisedResourceDescriptor) const;

    private:
        void FixUp(void* lpResource, uint32_t luBaseValue) const;
        void FixDown(void* lpResource, uint32_t luBaseValue) const;
    };
}

#endif
