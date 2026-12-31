#ifndef CGS_RESOURCE_PTR_H
#define CGS_RESOURCE_PTR_H

#include "types.hpp"
#include <cstddef>
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"
#include "GameShared/GameClasses/System/Resource/CgsSmallResource.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT_STREAM
#include "GameShared/GameClasses/Development/CgsStrStream.h"         // the streamed assert messages
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"                    // EA::Thread::ThreadId (_mUThreadId)

// CgsResource::BaseResourcePtr / ResourcePtr<T>: a typed, relinkable view of a pool resource.
//
// Declarator lines are the DecFIGS DWARF's (CgsResourcePtr.h: BaseResourcePtr h:65, NULLResourcePtr
// h:149, ResourcePtr<T> h:160, its members h:417 .. h:711). ResourcePtr<T>'s members are defined
// out of the class, inline; the accessors that check the main-memory resource stream their message
// through the assert buffer on the line ARTIST bakes (file string @0x82007258 / 0x8201AE48):
// operator-> 544, const operator-> 563, GetMemoryResource 581, const GetMemoryResource 599,
// operator* 618. ARTIST keeps an out-of-line copy of operator-> (e.g.
// ResourcePtr<BrnAI::AISectionsData>::operator-> @0x82324FA0: the streamed assert, then the cached
// word) and calls it.

namespace CgsResource
{
    // Native value/link/handle layout. ARTIST copies three resource words at 0/4/8,
    // links at C/10 and the source handle at 14/18. DecFIGS names the trailing
    // mpThis member; native ResourcePtr arrays and owners require a 32-byte stride.
    template <class Type> struct ResourcePtr;





































    struct BaseResourcePtr
    {
        friend class Pool;
        friend struct Entry;
        template <class Type> friend struct ResourcePtr;
        // CgsResourcePtr.cpp:98; reads mHandle.mpSourceEntry in place (ARTIST 0x828E3668).
        friend CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lLhs, const BaseResourcePtr& lPointer);
    public:
        BaseResourcePtr();
        ~BaseResourcePtr();

        // DWARF h:76, header-inline: no per-file dump defines it and ARTIST has no function of the name (the
        // universe lists none); CgsDebugPoolTextures' count loops expand the three-word copy in place
        // (CountInstancesThatUseTexture 0x828E5C68: the first word kept, the other two stored to the stack).
        void GetResource(SmallResource* lpResource) const { *lpResource = mResourceMemory; }
        // DWARF h:80 / h:84, header-inline: ARTIST has no function of either name (the universe lists none) and its
        // callers read the handle's two words straight out of the pointer (RCEntityActiveRaceCarOutputInterface::
        // SetDeformationModelResourcePtr 0x822A1200: `addi r10, r28, 0x14 ; lwz r9, 0(r10) ; lwz r10, 4(r10)`).
        void GetResourceHandle(ResourceHandle* lpHandle) const { *lpHandle = mHandle; }
        ResourceHandle GetResourceHandle() const { return mHandle; }
        void SetResource(const SmallResource* lpResource);
        bool IsEqual(const SmallResource* lpResource) const;

    protected:
        // DWARF h:111; the body (h:255-262 in DecFIGS) hands the handle to
        // ResourceHandle::Construct (see CgsResourceHandle.h).
        void Reset()
        {
            mpNext = this;
            mpPrev = this;
#ifdef CGS_RESOURCE_PTR_SETS_THIS
            // ARTIST keeps this store in its two optimised job units only: the vehicle job (0x82C71ACC) and the contact generator
            // job (0x82C71D14). The switch's name is ours.
            mpThis = this;
#endif
            mHandle.Construct(&mResourceMemory, 0);
        }
        void RemoveFromCurrentList();
        void AddToNewList(BaseResourcePtr* lpList);
        void CreateFromPointer(const BaseResourcePtr* lpOther);
        void CreateFromHandle(const ResourceHandle* lpHandle);
        void Propogate();











        SmallResource mResourceMemory; // +00 cached main/system/local resources
        BaseResourcePtr* mpNext;       // +0C intrusive alias ring
        BaseResourcePtr* mpPrev;       // +10
        ResourceHandle mHandle;        // +14 source SmallResource and Entry



        BaseResourcePtr* mpThis;       // +1C; set by the constructor in the job units only (see Reset)

        // DWARF :107, set to the start-up thread (ARTIST 0x82C6FA98 -> 0x830EA878).
        static EA::Thread::ThreadId _mUThreadId;

        static void AssertNativeLayout()
        {
            CGS_STATIC_ASSERT((sizeof(SmallResource) == 12), "X360 three resource words");
            CGS_STATIC_ASSERT((sizeof(BaseResourcePtr) == 32), "X360 resource pointer stride");
            CGS_STATIC_ASSERT((offsetof(BaseResourcePtr, mResourceMemory) == 0), "ARTIST cached resource");
            CGS_STATIC_ASSERT((offsetof(BaseResourcePtr, mpNext) == 0x0C), "ARTIST next alias");
            CGS_STATIC_ASSERT((offsetof(BaseResourcePtr, mpPrev) == 0x10), "ARTIST previous alias");
            CGS_STATIC_ASSERT((offsetof(BaseResourcePtr, mHandle) == 0x14), "ARTIST source handle");
            CGS_STATIC_ASSERT((offsetof(BaseResourcePtr, mpThis) == 0x1C), "native trailing member");
        }
    };

    // DWARF CgsResourcePtr.h:69; header-inline. ARTIST inlines it at its call sites (e.g.
    // FactoryNew<GenericRwacWaveContent> 0x826DD768..0x826DD784) and keeps one out-of-line copy
    // (0x82204E20, called by the dynamic initializer 0x82C71080). SmallResource's constructor clears every
    // lane, then main memory again (CgsSmallResourcePS3.h:220..222). mpThis (+1C) is not initialized.
    inline BaseResourcePtr::BaseResourcePtr()
    {
        Reset();    // PS3: every constructor's row runs h:255, 256, 262 and CgsResourceHandle.h:220, 221, Reset's own lines
    }

    // DWARF CgsResourcePtr.h:92 (IsEqual(const ResourceHandle::Resource*) const); header-inline.
    // ARTIST keeps an out-of-line copy (0x8227D298: rw::operator== inlined, then `!= 0`) and
    // inlines it inside loops (ICEList::GetICETakeData 0x8267BE10, PFXNodeFader::LookupColourCube
    // 0x82504314).
    inline bool BaseResourcePtr::IsEqual(const SmallResource* lpResource) const
    {
        return ((mResourceMemory == *lpResource) != 0);
    }

    // DWARF CgsResourcePtr.h:115; header-inline, PS3 h:358 to :367.
    inline void BaseResourcePtr::RemoveFromCurrentList()
    {
        if (mpNext != 0)
        {
            mpNext->mpPrev = mpPrev;
        }
        if (mpPrev != 0)
        {
            mpPrev->mpNext = mpNext;
        }
        mpNext = this;
        mpPrev = this;
    }

    // DWARF CgsResourcePtr.h:72 declares ~BaseResourcePtr and no .cpp dump defines it: it is
    // header-inline. ARTIST expands it inline where a by-value ResourcePtr dies
    // (RaceCarStreamer::OnGraphicsLoaded 0x822CC8F4..0x822CC920) and keeps one out-of-line copy
    // at 0x821F1E18: unlink from the alias ring, then re-self-link.
    inline BaseResourcePtr::~BaseResourcePtr()
    {
        RemoveFromCurrentList();
    }






    // DecFIGS CgsResourcePtr.h:149 defines this namespace-scope const in the
    // header. Its internal linkage gives each translation unit its own sentinel;
    // ARTIST TrafficEntity and TrafficCarStreamer use different instances.
    const BaseResourcePtr NULLResourcePtr;









    template <class Type>
    struct ResourcePtr : public BaseResourcePtr
    {
    public:
        inline ResourcePtr();
        inline ResourcePtr(const ResourcePtr<Type>& lrOther);
        inline ResourcePtr(const BaseResourcePtr& lrOther);
        inline ResourcePtr(const ResourceHandle& lrHandle);

        inline ResourcePtr<Type>& operator=(const ResourcePtr<Type>& lrOther);
        inline ResourcePtr<Type>& operator=(const BaseResourcePtr& lrOther);
        inline ResourcePtr<Type>& operator=(const ResourceHandle& lrHandle);

        bool HasMemoryResource() const { return mResourceMemory.m_baseResources[0] != 0; }
        // Name ours (as ResourceHandle::IsNull; no build names it). ARTIST builds the bool before testing it: 0x82336388, 0x823A0904, 0x82386868.
        bool IsNull() const { if (mResourceMemory.m_baseResources[0] == 0) return true; return false; }

        inline Type* operator->();
        inline const Type* operator->() const;
        inline Type* GetMemoryResource();
        inline const Type* GetMemoryResource() const;
        inline Type& operator*();
        inline const Type& operator*() const;

        inline bool operator==(const ResourcePtr<Type>& lrOther) const;
        inline bool operator==(const BaseResourcePtr& lrOther) const;
        inline bool operator==(const ResourceHandle& lrHandle) const;
        inline bool operator!=(const ResourcePtr<Type>& lrOther) const;
        inline bool operator!=(const BaseResourcePtr& lrOther) const;
        inline bool operator!=(const ResourceHandle& lrHandle) const;
    };

































































































































































































































    template <class Type>
    inline
    ResourcePtr<Type>::ResourcePtr()
    {
    }



















    // ARTIST 0x82307094..0x823070D4 copies the source handle into a by-value argument.
    template <class Type>
    inline
    ResourcePtr<Type>::ResourcePtr(const ResourcePtr<Type>& lrOther)
    {
        CreateFromHandle(&lrOther.mHandle);
    }

    template <class Type>
    inline
    ResourcePtr<Type>::ResourcePtr(const BaseResourcePtr& lrOther)
    {
        CreateFromHandle(&lrOther.mHandle);
    }











    template <class Type>
    inline
    ResourcePtr<Type>::ResourcePtr(const ResourceHandle& lrHandle)
    {
        CreateFromHandle(&lrHandle);
    }











    template <class Type>
    inline ResourcePtr<Type>&
    ResourcePtr<Type>::operator=(const ResourcePtr<Type>& lrOther)
    {
        CreateFromHandle(&lrOther.mHandle);
        return *this;
    }











    template <class Type>
    inline ResourcePtr<Type>&
    ResourcePtr<Type>::operator=(const BaseResourcePtr& lrOther)
    {
        CreateFromHandle(&lrOther.mHandle);
        return *this;
    }











    template <class Type>
    inline ResourcePtr<Type>&
    ResourcePtr<Type>::operator=(const ResourceHandle& lrHandle)
    {
        CreateFromHandle(&lrHandle);
        return *this;
    }


    // ARTIST used two source spellings for this header: the lowercase absolute form (string 0x8201AE48, the
    // one most units load, e.g. 0x828072E0 / 0x822C8268 / 0x824FBBF0 / 0x824FBDD8) and the GameShared-relative
    // form (string 0x82007258, e.g. 0x826AAD48 / 0x82324F00 / 0x8267A4E8). A translation unit selects the
    // relative spelling when its original bodies establish it (CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS, or
    // CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS_FOR(Type) to select it per instantiated type inside one unity);
    // every other unit gets the absolute spelling. The assert's file argument is never `__FILE__`: the
    // original passed a literal, and the tree's own path would link a string ARTIST does not hold.
#define CGS_RESOURCE_PTR_RELATIVE_ASSERT_FILE "..\\..\\..\\GameShared\\GameClasses\\System/Resource/CgsResourcePtr.h"
#define CGS_RESOURCE_PTR_ABSOLUTE_ASSERT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourcePtr.h"
#if defined(CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS)
#define CGS_RESOURCE_PTR_ASSERT_FILE CGS_RESOURCE_PTR_RELATIVE_ASSERT_FILE
#else
#define CGS_RESOURCE_PTR_ASSERT_FILE CGS_RESOURCE_PTR_ABSOLUTE_ASSERT_FILE
#endif

#if defined(CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS_FOR)
    template <class Actual, class Expected>
    struct ResourcePtrAssertTypeMatches
    {
        static const bool value = false;
    };

    template <class Type>
    struct ResourcePtrAssertTypeMatches<Type, Type>
    {
        static const bool value = true;
    };

#define CGS_RESOURCE_PTR_ASSERT_FILE_FOR(Type) \
    (CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS_FOR(Type) ? CGS_RESOURCE_PTR_RELATIVE_ASSERT_FILE : CGS_RESOURCE_PTR_ASSERT_FILE)
#else
#define CGS_RESOURCE_PTR_ASSERT_FILE_FOR(Type) CGS_RESOURCE_PTR_ASSERT_FILE
#endif

    template <class Type>
    inline Type*
    ResourcePtr<Type>::operator->()
    {

        CGS_ASSERT_STREAM_AT(mResourceMemory.GetMemoryResource(),
            "Can not instance resource pointer - it has no main memory resource\n",
            CGS_RESOURCE_PTR_ASSERT_FILE_FOR(Type), 544);
        return static_cast<Type*>(mResourceMemory.GetMemoryResource());
    }

    template <class Type>
    inline const Type*
    ResourcePtr<Type>::operator->() const
    {

        CGS_ASSERT_STREAM_AT(mResourceMemory.GetMemoryResource(),
            "Can not instance resource pointer - it has no main memory resource\n",
            CGS_RESOURCE_PTR_ASSERT_FILE_FOR(Type), 563);
        return static_cast<const Type*>(mResourceMemory.GetMemoryResource());
    }

    template <class Type>
    inline Type*
    ResourcePtr<Type>::GetMemoryResource()
    {

        CGS_ASSERT_STREAM_AT(mResourceMemory.GetMemoryResource(),
            "Can not instance resource pointer - it has no main memory resource\n",
            CGS_RESOURCE_PTR_ASSERT_FILE_FOR(Type), 581);
        return static_cast<Type*>(mResourceMemory.GetMemoryResource());
    }

    template <class Type>
    inline const Type*
    ResourcePtr<Type>::GetMemoryResource() const
    {




        CGS_ASSERT_STREAM_AT(mResourceMemory.GetMemoryResource(),
            "Can not instance resource pointer - it has no main memory resource\n",
            CGS_RESOURCE_PTR_ASSERT_FILE_FOR(Type), 599);
        return static_cast<const Type*>(mResourceMemory.GetMemoryResource());
    }








    // operator*: ARTIST's two out-of-line copies, ResourcePtr<VehicleListResource>::operator* 0x82665E88 (absolute
    // spelling, string 0x8201AE48) and ResourcePtr<Registry>::operator* 0x826A7F10 (relative spelling, string
    // 0x82007258), both bake `li r5,0x27d` = line 637 before CgsDev::Assert::FireAssert, with the message
    // "Can not dereference resource pointer - it has no main memory resource\n" (0x820A1CC8). DWARF declares the
    // member at h:612 (every ResourcePtr<T> dump), which would put the assert at 618 by the +6 the sibling
    // accessors show (544 / 563 / 581 / 599); ARTIST's own lines decide: 637.
    template <class Type>
    inline Type&
    ResourcePtr<Type>::operator*()
    {
        CGS_ASSERT_STREAM_AT(mResourceMemory.GetMemoryResource(),
            "Can not dereference resource pointer - it has no main memory resource\n",
            CGS_RESOURCE_PTR_ASSERT_FILE_FOR(Type), 637);
        return *static_cast<Type*>(mResourceMemory.GetMemoryResource());
    }
























    template <class Type>
    inline bool
    ResourcePtr<Type>::operator==(const BaseResourcePtr& lrOther) const
    {
        return lrOther.IsEqual(&mResourceMemory);
    }










































    template <class Type>
    inline bool
    ResourcePtr<Type>::operator!=(const BaseResourcePtr& lrOther) const
    {
        return !lrOther.IsEqual(&mResourceMemory);
    }



























    // The const overload is not in DWARF's member list (only the non-const operator* is declared); the tree's
    // existing const instantiations (CgsResourcePtr_DataListResources.cpp for ARTIST 0x82665E88, BrnGameDataModule)
    // keep it, and it asserts on the same line ARTIST bakes for operator*.
    template <class Type>
    inline const Type&
    ResourcePtr<Type>::operator*() const
    {
        CGS_ASSERT_STREAM_AT(mResourceMemory.GetMemoryResource(),
            "Can not dereference resource pointer - it has no main memory resource\n",
            CGS_RESOURCE_PTR_ASSERT_FILE_FOR(Type), 637);
        return *static_cast<const Type*>(mResourceMemory.GetMemoryResource());
    }

#undef CGS_RESOURCE_PTR_ASSERT_FILE_FOR
#undef CGS_RESOURCE_PTR_ASSERT_FILE
#undef CGS_RESOURCE_PTR_ABSOLUTE_ASSERT_FILE
#undef CGS_RESOURCE_PTR_RELATIVE_ASSERT_FILE
}
#endif
