#include "GameShared/GameClasses/Graphics/Dispatch/CgsTextureScopeTable.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstring>
#include <new>

#define CGS_ARTIST_TEXTURE_SCOPE_TABLE_H "..\\..\\..\\GameShared\\GameClasses\\Graphics\\Dispatch\\CgsTextureScopeTable.h"

namespace CgsGraphics
{
    TextureScopeTable gTextureScopeTable;

    // ARTIST827EC180: the allocated name copy is an original side effect, while
    // the entry itself retains the supplied name pointer. Cache+18 survives.
    void TextureScopeTable::AddTexturePurpose(TexturePurpose lePurpose, const char* lpName, TextureScope leScope)
    {
        CGS_ASSERT_AT((lePurpose < E_MAX_TEXTURE_PURPOSES) && (lePurpose >= E_TEXTURE_PURPOSE_NONE),
            "( lePurpose < E_MAX_TEXTURE_PURPOSES ) && ( lePurpose >= E_TEXTURE_PURPOSE_NONE )",
            CGS_ARTIST_TEXTURE_SCOPE_TABLE_H, 242);
        // DecFIGS CgsTextureScopeTable.h:244 names the allocation's only local.
        // ARTIST 0x827EC1F8 calls operator new[], as in ShaderConstantTable's name copy.
        char* lpHeapName = static_cast<char*>(::operator new[](std::strlen(lpName) + 1));
        std::strcpy(lpHeapName, lpName);

        mTextureScopeElements[lePurpose].SetPurposeName(lpName);
        mTextureScopeElements[lePurpose].SetPurpose(lePurpose);
        mTextureScopeElements[lePurpose].SetScope(leScope);
        mTextureScopeElements[lePurpose].SetTexture(0);
        mTextureScopeElements[lePurpose].SetTextureState(0);
        mTextureScopeElements[lePurpose].SetDispatchBinPointer(0, false);
    }

    // ARTIST827EC260: seven purposes and their original per-purpose scopes.
    TextureScopeTable::TextureScopeTable()
    {
        AddTexturePurpose(E_TEXTURE_PURPOSE_NONE, "none", E_TEXTURE_SCOPE_OBJECT);
        AddTexturePurpose(E_TEXTURE_PURPOSE_AMBIENT_OCCLUSION_MAP, "AmbientOcclusionMap", E_TEXTURE_SCOPE_OBJECT);
        AddTexturePurpose(E_TEXTURE_PURPOSE_SHADOW_MAP_0, "shadowMap", E_TEXTURE_SCOPE_GLOBAL);
        AddTexturePurpose(E_TEXTURE_PURPOSE_GLASS_FRACTURE_PERSISTENT, "glassFractureTexturePersistent", E_TEXTURE_SCOPE_GLOBAL);
        AddTexturePurpose(E_TEXTURE_PURPOSE_ENVIRONMENT_MAP, "environmentMap", E_TEXTURE_SCOPE_GLOBAL);
        AddTexturePurpose(E_TEXTURE_PURPOSE_GLASS_FRACTURE, "glassFractureTexture", E_TEXTURE_SCOPE_GLOBAL);
        AddTexturePurpose(E_TEXTURE_PURPOSE_SHADOW_MAP_ANISO, "shadowMapAniso", E_TEXTURE_SCOPE_GLOBAL);
    }
}

#undef CGS_ARTIST_TEXTURE_SCOPE_TABLE_H
