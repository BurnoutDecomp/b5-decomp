#pragma once

// CgsResource::ResourceHandle — a handle onto a loaded resource (the resource memory
// plus its source pool entry). Reconstructed from the DecFIGS DWARF; minimal recon of
// the two stored pointers (accessors are inlined / live in their own TUs).
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"   // CgsResource::ID (returned by value)
#include "GameShared/GameClasses/System/Resource/CgsSmallResource.h"   // SmallResource::GetMemoryResource

namespace CgsResource
{
    class Entry;
    struct SmallResource;

    struct ResourceHandle
    {
        void* mpResourceMemory;
        Entry* mpSourceEntry;

        // DWARF h:55 / h:58.
        ResourceHandle() {}
        ResourceHandle(SmallResource* lpResource, Entry* lpSourceEntry) { Construct(lpResource, lpSourceEntry); }

        // CgsResourceHandle.h:93 (DWARF). The resource's identity hash, read from the
        // source pool entry. Out-of-line in the X360 ARTIST build (@0x828D8438); declared
        // here, defined in CgsResourceHandle.cpp.
        ID GetResourceId() const;   SmallResource* GetResource() const { return static_cast<SmallResource*>(mpResourceMemory); }   // DWARF h:64 (Resource = SmallResource, h:59)

        // CgsResourceHandle.h:61 (DWARF Construct(ResourceHandle::Resource*, Entry*)); the
        // inline body sits at h:220-221. DecFIGS Pool::InitManagementData (PS3 0xCE3C5C) runs
        // it inside BaseResourcePtr::Reset (CgsResourcePtr.h:255-262 then CgsResourceHandle.h
        // 221/220, decfigs_inlining); ARTIST Pool::InitManagementData @0x828F5B28 keeps the
        // two stores after Reset's list links.
        void Construct(SmallResource* lpResource, Entry* lpSourceEntry)
        {
            mpResourceMemory = lpResource;
            mpSourceEntry = lpSourceEntry;
        }

        // ADDITIVE GROW (DWARF-attested via the DecFIGS DispatchThreadInputBuffer::Construct
        // call list; the X360 inlines it as the two null stores @0x823C5BB8 +0x9994/+0x9998):
        // drop the handle back to the null state.
        void Clear()
        {
            mpResourceMemory = 0;
            mpSourceEntry = 0;
        }

        // ADDITIVE GROW (ColourCalibrationScreen::Update @0x8246AA28, whose inlined
        // "mColourCalibrationTextureHandle != CgsResource::NULLResourceHandle" assert is
        // this pairwise compare): handles are equal when both stored pointers match.
        // DWARF h:71 IsEqual(const ResourceHandle&) const, with ==/!= in both const and
        // non-const forms (h:75/79/83/87). ARTIST expands `mpFont != NULLResourceHandle`
        // inline as the two cmplw word compares, a bool (li 1 / li 0 / clrlwi) and a branch
        // (Debug2DImmediateRender::CalcTextWidth 0x82824250).
        bool IsEqual(const ResourceHandle& lrOther) const
        {
            return mpResourceMemory == lrOther.mpResourceMemory &&
                   mpSourceEntry == lrOther.mpSourceEntry;
        }
        bool operator==(const ResourceHandle& lrOther) { return IsEqual(lrOther); }
        bool operator==(const ResourceHandle& lrOther) const { return IsEqual(lrOther); }
        // ARTIST tests a second 0/1 value made from the equality (0x8240DD9C..0x8240DDA4 in BrnRendererModule::Render, also in
        // PerfMonGpu::Construct 0x82825BC8 and ColourCalibrationScreen::Update 0x8246AA28).
        bool operator!=(const ResourceHandle& lrOther)
        {
            if (false == IsEqual(lrOther)) return true;
            return false;
        }
        bool operator!=(const ResourceHandle& lrOther) const
        {
            if (false == IsEqual(lrOther)) return true;
            return false;
        }
    };

    // The null handle. DWARF defines it here, so every unit has its own copy (0x83011A50, 0x830393E0); the unoptimised soup tester
    // job keeps its initialiser, 0x82C71050 (CRT slot 0x82CD3244).
    const ResourceHandle NULLResourceHandle(0, 0);

    // ========================================================================
    // CgsResource::SafeResourceHandle<ResourceType> — a typed wrapper over a
    // ResourceHandle. DWARF home: CgsResourceHandle.h:138 (DecFIGS dwarfdump of
    // CgsResourceHandle.h shows it deriving publicly from ResourceHandle and
    // declaring operator->()/operator->() const plus the two pointer-conversion
    // operators). It adds NO data members; the only stored state is the inherited
    // ResourceHandle (mpResourceMemory @+0x00, mpSourceEntry @+0x04).
    //
    // LAYOUT NOTE (X360-authoritative double indirection): the X360 ARTIST build
    // emits every accessor as a DOUBLE dereference of the handle —
    //     lwz r11, 0(this)   ; r11 = mpResourceMemory  (a CgsResource::SmallResource*)
    //     lwz r11, 0(r11)    ; r11 = *(void**)mpResourceMemory  (the main-memory ptr)
    // i.e. mpResourceMemory points at the SmallResource and the accessor returns the
    // SmallResource's first dword (its main-memory resource, SmallResource::
    // GetMemoryResource()) reinterpreted as ResourceType*. The null guard tests that
    // inner pointer ("it has no main memory resource"). GetMemoryResource() is
    // out-of-line (its own TU), so the build inlined it to the raw load reproduced
    // below; modelling it as the direct deref keeps both the semantics and the
    // inline shape. mpResourceMemory is kept as void* (the committed ResourceHandle
    // field type) and reinterpret_cast through.
    //
    // *** FLAG — COMMITTED-TYPE DIVERGENCE (do NOT silently swap) ***
    // GameShared/GameClasses/Fonts/CgsFont.h ALSO defines a
    // CgsResource::SafeResourceHandle<T>, but with a DIFFERENT shape/body:
    //     template<class T> struct SafeResourceHandle { T* mpResource; u32 muSafetyId;
    //         T* operator->() const { return mpResource; } ... };
    // That model is a SINGLE-deref simplification ({resource-ptr, safety-id}) and does
    // NOT match this DWARF/X360 layout (`: public ResourceHandle`, double-deref). The
    // two definitions are an ODR conflict if both headers are pulled into one TU. This
    // BrnParticle facade TU includes ONLY this header (never CgsFont.h), so it compiles
    // cleanly, but the divergence is a real committed-type mismatch that the Fonts
    // group's home should be reconciled against this DWARF-accurate one. Reported as a
    // dep_flag rather than edited here (CgsFont.h is another group's file).
    // ========================================================================
    // ARTIST's baked __FILE__ for this header's asserts: string @0x82011808, read by the out-of-line
    // accessor copies 0x82286698 (operator-> assert line 403), 0x822864A0 (const, 419), 0x82286130
    // (conversion, 490) and 0x822861D8 (const conversion, 505). That is the default; a unit whose ARTIST copy loads
    // the relative spelling `..\..\..\GameShared\GameClasses\System/Resource/CgsResourceHandle.h` (BrnGameUnity:
    // SafeResourceHandle<Font>::operator-> 0x823C1C20, line 403) defines the macro before its includes.
#ifndef CGS_RESOURCE_HANDLE_ASSERT_FILE
#define CGS_RESOURCE_HANDLE_ASSERT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceHandle.h"
#endif

    template <class ResourceType>
    struct SafeResourceHandle : public ResourceHandle
    {
        // DWARF CgsResourceHandle.h:368: assignment from a plain handle copies the handle's two
        // words through ResourceHandle::Construct (PS3 CreditsTextRenderer::Construct 0x400B84:
        // decfigs_inlining attributes the copy to h:370 with Construct's body h:220/221).
        SafeResourceHandle<ResourceType>& operator=(const ResourceHandle& lrHandle)
        {
            Construct(static_cast<SmallResource*>(lrHandle.mpResourceMemory), lrHandle.mpSourceEntry);
            return *this;
        }

        // DWARF h:79 / h:127: the copy assignment is user-declared as well, and copies the two words
        // through ResourceHandle::Construct (ARTIST BrnSimpleParticleArray::AcquireTexture 0x8227E468
        // stores the handle as two lwz / stw pairs where a trivial copy is one ld / std).
        SafeResourceHandle<ResourceType>& operator=(const SafeResourceHandle<ResourceType>& lrHandle)
        {
            Construct(static_cast<SmallResource*>(lrHandle.mpResourceMemory), lrHandle.mpSourceEntry);
            return *this;
        }

        // DWARF h:432 / h:446 / h:460 / h:474: the SafeResourceHandle and ResourceHandle
        // overloads of ==/!= forward to ResourceHandle::IsEqual.
        bool operator==(const SafeResourceHandle<ResourceType>& lrOther) const { return IsEqual(lrOther); }
        bool operator==(const ResourceHandle& lrOther) const { return IsEqual(lrOther); }
        bool operator!=(const SafeResourceHandle<ResourceType>& lrOther) const { return !IsEqual(lrOther); }
        bool operator!=(const ResourceHandle& lrOther) const { return !IsEqual(lrOther); }

        // CgsResourceHandle.h:401 — non-const operator-> (baked assert line 403,
        // "Can not instance resource pointer ...").
        ResourceType* operator->()
        {
            CGS_ASSERT_STREAM_AT(GetResource()->GetMemoryResource() != 0,
                "Can not instance resource pointer - it has no main memory resource\n",
                CGS_RESOURCE_HANDLE_ASSERT_FILE, 403);
            return static_cast<ResourceType*>(GetResource()->GetMemoryResource());
        }

        // CgsResourceHandle.h:417 — const operator-> (baked assert line 419,
        // "Can not instance resource pointer ...").
        const ResourceType* operator->() const
        {
            CGS_ASSERT_STREAM_AT(GetResource()->GetMemoryResource() != 0,
                "Can not instance resource pointer - it has no main memory resource\n",
                CGS_RESOURCE_HANDLE_ASSERT_FILE, 419);
            return static_cast<ResourceType*>(GetResource()->GetMemoryResource());
        }

        // CgsResourceHandle.h:488 — non-const conversion to ResourceType* (baked
        // assert line 490, "Can not get resource pointer ...").
        operator ResourceType*()
        {
            CGS_ASSERT_STREAM_AT(GetResource()->GetMemoryResource() != 0,
                "Can not get resource pointer - it has no main memory resource\n",
                CGS_RESOURCE_HANDLE_ASSERT_FILE, 490);
            return static_cast<ResourceType*>(GetResource()->GetMemoryResource());
        }

        // CgsResourceHandle.h:503 — const conversion to const ResourceType* (baked
        // assert line 505, "Can not get resource pointer ...").
        operator const ResourceType*() const
        {
            CGS_ASSERT_STREAM_AT(GetResource()->GetMemoryResource() != 0,
                "Can not get resource pointer - it has no main memory resource\n",
                CGS_RESOURCE_HANDLE_ASSERT_FILE, 505);
            return static_cast<ResourceType*>(GetResource()->GetMemoryResource());
        }

        // Convenience accessors (the debug-font path uses these; grown here per the
        // CgsResourcePtr_CgsResource_Font.cpp DEP_FLAG so CgsFont.h can drop its private handle and reuse
        // this one). A null handle has no resource memory; Get() null-safely follows the double-deref.
        bool IsNull() const { return mpResourceMemory == 0; }
        ResourceType* Get() const
        {
            return mpResourceMemory ? *reinterpret_cast<ResourceType* const*>(mpResourceMemory) : 0;
        }
    };
}
