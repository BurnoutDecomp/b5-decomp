// AttribSys live link: decode a tool's "AttribSys.xenon" edit message and apply it to the
// loaded attribute data (EditSpecifier / EditRecord / EditTable live here, as in the SDK).
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attriblivelink.h"

#include <cstdlib>   // atoi
#include <cstring>   // strstr, strncpy, strlen, memcpy
#include <xtl.h>     // XMemCpy

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                          // CGS_ASSERT, MessageAt
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                             // CgsCore::SPrintf
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"      // GetAttribSysAllocator / GetEaStlAllocator
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h"   // AttribSysPackageAllocator
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"                   // Attrib::FindCollection
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"            // Attrib::Database
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/vechashmap.h"           // Attrib::Class
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"  // Attrib::StringToKey
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.h"   // Attrib::TypeDesc / Attrib::Array
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h"    // ClassPrivate / Definition / ClassStaticDesc
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.h" // DatabasePrivate::mClasses
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"        // Attrib::Instance / Attrib::Collection
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribute.h"             // Attrib::Attribute / Attrib::Node

#include "SDKs/EATech/include/EASTL/map.h"                                              // eastl::map (EditTable)
#define CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attriblivelink.cpp"

namespace Attrib
{
    // The edit opcode characters, in EditOpCodeLabel order (the terminator matches NUL).
    const char* kEditOpCodes = "=:+-#";

    enum EditOpCodeLabel
    {
        kReplaceLoopOp  = 0,
        kReplaceDataOp  = 1,
        kAddObjectOp    = 2,
        kRemoveObjectOp = 3,
        kShapeObjectOp  = 4,
        kTerminatorOp   = 5,
        kInvalidOp      = 6,
    };

    // Map one message character onto its opcode; kInvalidOp when it is not an opcode.
    static EditOpCodeLabel CharToEditOpCodeLabel(char c)
    {
        const char* ptr = kEditOpCodes;   // DWARF attriblivelink.cpp:27
        while (c != *ptr && *ptr != 0)
            ++ptr;
        if (*ptr != c)
            return kInvalidOp;
        return static_cast<EditOpCodeLabel>(ptr - kEditOpCodes);
    }

    // -----------------------------------------------------------------------------------------
    // EditSpecifier -- the (class, collection, attribute, index) address of one edit. The three
    // keys are the full 64-bit attribute hashes.
    // -----------------------------------------------------------------------------------------
    struct EditSpecifier
    {
    public:
        EditSpecifier(u64 luClassKey, u64 luCollectionKey, u64 luAttribKey, unsigned int luIndex)
            : mClassKey(luClassKey), mCollectionKey(luCollectionKey), mAttribKey(luAttribKey), mIndex(luIndex)
        {
        }

        EditSpecifier(const EditSpecifier& lrOther)
            : mClassKey(lrOther.mClassKey), mCollectionKey(lrOther.mCollectionKey),
              mAttribKey(lrOther.mAttribKey), mIndex(lrOther.mIndex)
        {
        }

        Class*       GetClass() const;
        Collection*  GetCollection() const { return FindCollection(mClassKey, mCollectionKey); }
        u64          GetCollectionKey() const { return mCollectionKey; }
        u64          GetAttribKey() const { return mAttribKey; }
        unsigned int GetIndex() const { return mIndex; }

        bool operator<(const EditSpecifier& lrOther) const
        {
            if (mClassKey == lrOther.mClassKey)
            {
                if (mCollectionKey == lrOther.mCollectionKey)
                {
                    if (mAttribKey == lrOther.mAttribKey)
                    {
                        return mIndex < lrOther.mIndex;
                    }
                    return mAttribKey < lrOther.mAttribKey;
                }
                return mCollectionKey < lrOther.mCollectionKey;
            }
            return mClassKey < lrOther.mClassKey;
        }

        const char* Decode(const char* lpcText);

    private:
        u64          mClassKey;
        u64          mCollectionKey;
        u64          mAttribKey;
        unsigned int mIndex;
    };

    // -----------------------------------------------------------------------------------------
    // EditRecord -- the state of one edited attribute: the original bytes (for revert) and the
    // tool-supplied extra image that pointer fixups may target.
    // -----------------------------------------------------------------------------------------
    struct EditRecord
    {
    public:
        // The op-info value of a record whose data has been replaced (and can be reverted).
        static const unsigned short KU_OPINFO_REPLACED = 7;

        EditRecord()
            : mOpInfo(0), mIsLoopEdit(0), mEditSpec(NULL), mOriginalKey(0), mOriginalLength(0),
              mOriginalRelease(0), mTypeSize(0), mExtraSize(0), mExtraImage(NULL), mOriginalImage(NULL)
        {
        }

        // The copy carries everything but the loop-edit flag, which starts clear.
        EditRecord(const EditRecord& lrOther)
            : mOpInfo(lrOther.mOpInfo), mIsLoopEdit(0), mEditSpec(lrOther.mEditSpec),
              mOriginalKey(lrOther.mOriginalKey), mOriginalLength(lrOther.mOriginalLength),
              mOriginalRelease(lrOther.mOriginalRelease), mTypeSize(lrOther.mTypeSize),
              mExtraSize(lrOther.mExtraSize), mExtraImage(lrOther.mExtraImage),
              mOriginalImage(lrOther.mOriginalImage)
        {
        }

        ~EditRecord();

        void                 SetEditSpecifier(const EditSpecifier& lrSpec) { mEditSpec = &lrSpec; }
        const EditSpecifier& GetEditSpecifier() const { return *mEditSpec; }
        bool                 IsLoopEdit() const { return mIsLoopEdit != 0; }

        EDecodeResult Process(const char* lpcMessage);

    private:
        EDecodeResult ProcessReplace(const char* lpcMessage);
        void          RevertReplace();

        unsigned short       mOpInfo;
        unsigned short       mIsLoopEdit;
        const EditSpecifier* mEditSpec;
        u64                  mOriginalKey;
        unsigned short       mOriginalLength;
        unsigned short       mOriginalRelease;
        unsigned int         mTypeSize;
        unsigned int         mExtraSize;
        unsigned char*       mExtraImage;
        union
        {
            unsigned char* mOriginalImage;
            Array*         mOriginalArray;
            Collection*    mCollection;
        };
    };

    // -----------------------------------------------------------------------------------------
    // EditTable -- every live edit, keyed by its EditSpecifier.
    // -----------------------------------------------------------------------------------------
    struct EditTable : public eastl::map<EditSpecifier, EditRecord, eastl::less<EditSpecifier>, CgsAttribSys::AttribSysPackageAllocator>
    {
    public:
        void* operator new(size_t lnBytes);                              // attriblivelink.cpp:218
        void operator delete(void* lpBlock, size_t lnBytes);             // attriblivelink.cpp:219
    };

    CGS_STATIC_ASSERT(sizeof(EditSpecifier) == 0x20, "ARTIST edit key size");
    CGS_STATIC_ASSERT(sizeof(EditRecord) == 0x28, "ARTIST edit record size");
    CGS_STATIC_ASSERT(sizeof(EditTable) == 0x30, "ARTIST edit table size");
    CGS_STATIC_ASSERT(offsetof(EditTable, mAnchor) == 4, "ARTIST edit table anchor");
    CGS_STATIC_ASSERT(offsetof(EditTable, mnSize) == 0x14, "ARTIST edit table count");
    CGS_STATIC_ASSERT(offsetof(EditTable, mAllocator) == 0x18, "ARTIST edit table allocator");
    CGS_STATIC_ASSERT(sizeof(EditTable::node_type) == 0x58, "ARTIST edit node allocation");
    CGS_STATIC_ASSERT(offsetof(EditTable::node_type, mValue) == 0x10, "ARTIST edit node value");
    CGS_STATIC_ASSERT(offsetof(EditTable::value_type, second) == 0x20, "ARTIST edit record position");
    CGS_STATIC_ASSERT((__alignof(EditTable::node_type) <= CgsAttribSys::AttribSysPackageAllocator::KI_DEFAULT_ALIGNMENT),
                      "Edit nodes use the original unaligned Malloc entry point");

    // -----------------------------------------------------------------------------------------
    // TweakableAttribute -- an attribute cursor that hands out the address of an element.
    // -----------------------------------------------------------------------------------------
    struct TweakableAttribute : public Attribute
    {
    public:
        TweakableAttribute(Attribute& lrAttribute) : Attribute(lrAttribute) {}

        void* GetPointer(unsigned int luIndex) const;
    };

    // The edit table (created by the first message) and the edit callbacks.
    // File-local (DWARF prints them without `extern`): ARTIST reads all three off one base, 0x83011BE0 / BE4 / BE8.
    static EditTable* gLiveLinkEditTable = NULL;                        // attriblivelink.cpp:222
    static void (*gEditNotifier)(const Collection*, u64) = NULL;        // attriblivelink.cpp:237
    static void (*gLoopNotifier)(const Collection*, u64) = NULL;        // attriblivelink.cpp:238

    // The ModifyMemory diagnostic is formatted into this buffer before the length check.
    static char sacModifyMemoryMessage[1024];

    // =========================================================================================

    u64 Attribute::GetType() const
    {
        return mpNode->GetTypeDesc().mType;
    }

    void* TweakableAttribute::GetPointer(unsigned int luIndex) const
    {
        // PS3 attribsys.h:286 .. :289.
        if (mpData != NULL)
        {
            if (luIndex != 0)
                return NULL;
            return mpData;
        }
        return GetInternalPointer(luIndex);
    }

    // Resolve the class this edit addresses in the attribute database (NULL if unregistered).
    Class* EditSpecifier::GetClass() const
    {
        return GetDatabasePrivate()->mClasses.Find(mClassKey);
    }

    // Parse "<class>.<collection>.<attrib>.<index>" up to the opcode character that ends the index (DWARF
    // attriblivelink.cpp:80, locals classname :82, colname :83, attribname :87, indexstr :91, value :95, indexTemp :99,
    // indexLen :100). Returns the opcode position, or NULL if a '.' is missing or the index is longer than 15 characters.
    const char* EditSpecifier::Decode(const char* data)
    {
        const char* classname = data;
        const char* colname = strstr(classname, ".");
        if (colname++ == NULL)
            return NULL;
        mClassKey = StringToKey(classname, static_cast<unsigned int>(colname - classname - 1));

        const char* attribname = strstr(colname, ".");
        if (attribname++ == NULL)
            return NULL;
        mCollectionKey = StringToKey(colname, static_cast<unsigned int>(attribname - colname - 1));

        const char* indexstr = strstr(attribname, ".");
        if (indexstr++ == NULL)
            return NULL;
        mAttribKey = StringToKey(attribname, static_cast<unsigned int>(indexstr - attribname - 1));

        const char* value = indexstr;
        while (CharToEditOpCodeLabel(*value) == kInvalidOp)
            ++value;

        char indexTemp[16];
        unsigned int indexLen = static_cast<unsigned int>(value - indexstr);
        if (indexLen + 1 > sizeof(indexTemp))
            return NULL;
        strncpy(indexTemp, indexstr, indexLen);
        indexTemp[indexLen] = 0;
        mIndex = static_cast<unsigned int>(atoi(indexTemp));
        return value;
    }

    // One hex digit; anything else reads as 0.
    static unsigned char TextToHex(char lcChar)
    {
        if (lcChar >= '0' && lcChar <= '9')
            return static_cast<unsigned char>(lcChar - '0');
        if (lcChar >= 'a' && lcChar <= 'f')
            return static_cast<unsigned char>(lcChar - 'a' + 10);
        if (lcChar >= 'A' && lcChar <= 'F')
            return static_cast<unsigned char>(lcChar - 'A' + 10);
        return 0;
    }

    static void ModifyMemory(unsigned char* dataptr, unsigned int size, const char* info)
    {
        CgsCore::SPrintf(sacModifyMemoryMessage, sizeof(sacModifyMemoryMessage),
                         "DecodeEditMessage data content is too short (%d instead of %d)\n",
                         strlen(info) / 2, size);
        // ARTIST sub_82802F70 0x82802FF8: li r5,0x128 with the file string 0x820D8E30 (this file), after the SPrintf at 0x82802FC8.
        CGS_ASSERT_AT(strlen(info) / 2 >= size, sacModifyMemoryMessage, CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 296);

        // DWARF attriblivelink.cpp:297 index, :299 hiNibbleText, :300 loNibbleText.
        for (unsigned int index = 0; index < size; ++index)
        {
            char hiNibbleText = *info++;
            char loNibbleText = *info++;
            *dataptr++ = static_cast<unsigned char>((TextToHex(hiNibbleText) << 4) | TextToHex(loNibbleText));
        }
    }

    // Find the bytes of the addressed attribute element: through a live instance of the collection when it holds its own
    // copy of the attribute, else through the class definition (the collection's layout block or the class static data).
    // DWARF attriblivelink.cpp:307, locals c :309, dataptr :315, collection :316, instance :320, attrib :323, tAttrib :326,
    // sDesc :345, array :356; the definition goes straight into the reference parameter and ARTIST reads it back at every
    // use (0x8280D414 / 0x8280D420 / 0x8280D470 ...).
    static unsigned char* RetrieveAttribDbDataPointer(const EditSpecifier& editSpec, u64& t, const Definition*& d)
    {
        Class* c = editSpec.GetClass();
        if (c == NULL)
            return NULL;

        d = c->GetDefinition(editSpec.GetAttribKey());
        if (d == NULL)
            return NULL;

        unsigned char* dataptr = NULL;
        Collection* collection = editSpec.GetCollection();
        if (collection != NULL)
        {
            Instance instance(collection, NULL);
            Attribute attrib = instance.Get(editSpec.GetAttribKey());
            if (attrib.IsValid() && attrib.GetLength() != 0 && attrib.GetLength() > editSpec.GetIndex() && !attrib.IsInherited())
            {
                TweakableAttribute tAttrib(attrib);
                dataptr = static_cast<unsigned char*>(tAttrib.GetPointer(editSpec.GetIndex()));
                t = tAttrib.GetType();
            }
        }

        if (dataptr == NULL)
        {
            t = d->GetType();
            if (d->InLayout() && collection != NULL)
            {
                dataptr = static_cast<unsigned char*>(collection->mpData);
                CGS_ASSERT_AT(dataptr != NULL, "Laid out definition but no layout found!\n", CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 340);
                // ARTIST reads the layout size straight off the class (+0x28, 0x8280D470): the Class is its ClassPrivate.
                CGS_ASSERT_AT(d->GetOffset() < static_cast<const ClassPrivate*>(c)->mLayoutSize, "Invalid definition offset in layout!\n", CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 341);
            }
            else if (d->IsStatic())
            {
                const ClassStaticDesc* sDesc = ClassStaticDesc::GetStatic(c->GetKey());
                CGS_ASSERT_AT(sDesc != NULL, "Static definition but no static data found!\n", CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 346);
                CGS_ASSERT_AT(d->GetOffset() < sDesc->mSize, "Invalid definition offset in static data!\n", CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 347);
                dataptr = static_cast<unsigned char*>(sDesc->mStruct);
            }

            if (dataptr != NULL)
            {
                dataptr += d->GetOffset();
                if (d->IsArray())
                {
                    Array* array = reinterpret_cast<Array*>(dataptr);
                    if (array->muNumElements != 0 && array->muNumElements > editSpec.GetIndex())
                        dataptr = static_cast<unsigned char*>(array->GetData(editSpec.GetIndex()));
                    else
                        dataptr = NULL;
                }
            }
        }
        return dataptr;
    }

    // DWARF attriblivelink.cpp:437: symbolic pointer targets are not resolved in this build; ARTIST expands the NULL
    // result in ProcessReplace (0x8280DA7C stores zero for the '&' arm).
    static void* ResolveSymbolicNameToPointer(const char* /*symName*/, unsigned int /*len*/)
    {
        return NULL;
    }

    // Undo a replace: restore the original bytes and drop the extra image.
    void EditRecord::RevertReplace()
    {
        u64 luType = 0;
        const Definition* lpDefinition;
        unsigned char* lpData = RetrieveAttribDbDataPointer(*mEditSpec, luType, lpDefinition);
        if (lpData == NULL)
            return;

        // ARTIST 0x8280DAF4 loads the original assertion location.
        CGS_ASSERT_AT(mOriginalImage != NULL,
            "RevertReplace with no original image.",
            "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attriblivelink.cpp", 1088);
        XMemCpy(lpData, mOriginalImage, mTypeSize);

        if (mExtraImage != NULL)
        {
            CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Free(
                mExtraImage, static_cast<s32>(mExtraSize), "Attrib::EditRecord::ExtraImage");
            mExtraImage = NULL;
            mExtraSize = 0;
        }
    }

    // A replaced record reverts its attribute before it goes; the extra image is freed.
    EditRecord::~EditRecord()
    {
        if (mOriginalImage != NULL && mOpInfo == KU_OPINFO_REPLACED)
        {
            RevertReplace();
        }
        if (mExtraImage != NULL)
        {
            CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Free(
                mExtraImage, static_cast<s32>(mExtraSize), "Attrib::EditRecord::ExtraImage");
        }
    }

    // Dispatch on the opcode character that follows the edit specifier.
    EDecodeResult EditRecord::Process(const char* value)
    {
        // DWARF attriblivelink.cpp:671 / :672.
        EDecodeResult result = kDecodeInvalidOperation;
        EditOpCodeLabel opCodeLabel = CharToEditOpCodeLabel(*value);
        ++value;
        switch (opCodeLabel)
        {
            case kReplaceLoopOp:
                mIsLoopEdit = 1;
                result = ProcessReplace(value);
                break;
            case kReplaceDataOp:
                mIsLoopEdit = 0;
                result = ProcessReplace(value);
                break;
            default:
                break;
        }
        return result;
    }

    // Replace the attribute element's bytes. The payload is
    //     [ "[" <type size> ":" <extra size> ":" <fixup list> "]" ] <hex data> [<hex extra>]
    // where each fixup is "<location>@<target>" (store the address of byte <target>) or
    // "<location>&<name>" / "<location>" (store NULL), comma separated. Locations and targets
    // below the type size index the attribute data, the rest index the extra image. The first
    // replace keeps a copy of the original bytes for revert.
    // DWARF attriblivelink.cpp:937, locals t :939, d :940, destptr :941, typeDesc :945, typeSize :946, tempBuffer / tempPtr
    // :947, fixupPtr :965, extraSize :966, ptrOffset :1016, resolvedPointer :1019, dstOffset :1027, symName :1034.
    EDecodeResult EditRecord::ProcessReplace(const char* msgBody)
    {
        u64 t = 0;
        const Definition* d;
        unsigned char* destptr = RetrieveAttribDbDataPointer(*mEditSpec, t, d);
        if (destptr == NULL)
            return kDecodeCannotFindObject;

        const TypeDesc& typeDesc = Database::Get().GetTypeDesc(t);
        unsigned int typeSize = typeDesc.GetSize();
        char tempBuffer[16];
        char* tempPtr;
        if (mOpInfo == 0)
        {
            mOpInfo = KU_OPINFO_REPLACED;
            if (mOriginalImage == NULL)
            {
                mTypeSize = typeSize;
                // The inlined overload drops its tag, so no build keeps the text that stood here.
                mOriginalImage = static_cast<unsigned char*>(
                    CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Malloc(static_cast<s32>(typeSize), static_cast<const char*>(NULL)));
                XMemCpy(mOriginalImage, destptr, typeSize);
            }
            else
            {
                CGS_ASSERT_AT(typeSize == mTypeSize, "Inconsistent type size found during live link edit.\n", CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 960);
            }
        }
        else
        {
            CGS_ASSERT_AT(typeSize == mTypeSize, "Inconsistent type size found during live link edit.\n", CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 963);
        }

        const char* fixupPtr = "]";
        unsigned int extraSize = 0;
        if (*msgBody == '[')
        {
            fixupPtr = msgBody + 1;
            for (tempPtr = tempBuffer; *fixupPtr != 0 && *fixupPtr != ']' && *fixupPtr != ':' && tempPtr - tempBuffer < 16;)
                *tempPtr++ = *fixupPtr++;
            *tempPtr = 0;
            CGS_ASSERT_AT(static_cast<unsigned int>(atoi(tempBuffer)) == mTypeSize, "Runtime/tooltime type size mismatch during live link edit.\n", CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 974);
            if (*fixupPtr++ != ':')
                return kDecodeMalformedFixupList;

            for (tempPtr = tempBuffer; *fixupPtr != 0 && *fixupPtr != ']' && *fixupPtr != ':' && tempPtr - tempBuffer < 16;)
                *tempPtr++ = *fixupPtr++;
            *tempPtr = 0;
            extraSize = static_cast<unsigned int>(atoi(tempBuffer));
            msgBody = fixupPtr;
            if (*msgBody++ != ':')
                return kDecodeMalformedFixupList;
            fixupPtr = msgBody;
            while (*msgBody != 0 && *msgBody != ']')
                ++msgBody;
            if (*msgBody != ']')
                return kDecodeMalformedFixupList;
            ++msgBody;
        }

        ModifyMemory(destptr, typeSize, msgBody);
        msgBody += typeSize * 2;
        if (extraSize != 0)
        {
            if (extraSize > mExtraSize)
            {
                if (mExtraImage != NULL)
                    CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Free(mExtraImage, static_cast<s32>(mExtraSize), "Attrib::EditRecord::ExtraImage");
                mExtraSize = extraSize;
                mExtraImage = static_cast<unsigned char*>(
                    CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Malloc(static_cast<s32>(extraSize), "Attrib::EditRecord::ExtraImage"));
            }
            ModifyMemory(mExtraImage, extraSize, msgBody);
        }

        while (*fixupPtr != ']')
        {
            for (tempPtr = tempBuffer; *fixupPtr != 0 && *fixupPtr != '@' && *fixupPtr != '&' && *fixupPtr != ']' && tempPtr - tempBuffer < 16;)
                *tempPtr++ = *fixupPtr++;
            *tempPtr = 0;
            unsigned int ptrOffset = static_cast<unsigned int>(atoi(tempBuffer));
            CGS_ASSERT_AT(ptrOffset < mExtraSize + mTypeSize, "Invalid pointer location specified in live link edit message.\n", CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 1017);

            // Offsets below the type size address the attribute data, the rest the extra image (0x8280D920..0x8280D938).
            void** resolvedPointer = reinterpret_cast<void**>((ptrOffset < mTypeSize ? destptr : mExtraImage - mTypeSize) + ptrOffset);
            if (*fixupPtr == '@')
            {
                ++fixupPtr;
                for (tempPtr = tempBuffer; *fixupPtr != 0 && *fixupPtr != ',' && *fixupPtr != ']' && tempPtr - tempBuffer < 16;)
                    *tempPtr++ = *fixupPtr++;
                *tempPtr = 0;
                unsigned int dstOffset = static_cast<unsigned int>(atoi(tempBuffer));
                CGS_ASSERT_AT(dstOffset < mExtraSize + mTypeSize, "Invalid pointer target specified in live link edit message.\n", CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP, 1028);
                *resolvedPointer = (dstOffset < mTypeSize ? destptr : mExtraImage - mTypeSize) + dstOffset;
            }
            else if (*fixupPtr == '&')
            {
                ++fixupPtr;
                const char* symName = fixupPtr;
                while (*fixupPtr != 0 && *fixupPtr != ',' && *fixupPtr != ']')
                    ++fixupPtr;
                *resolvedPointer = ResolveSymbolicNameToPointer(symName, static_cast<unsigned int>(fixupPtr - symName));
            }
            else
            {
                while (*fixupPtr != 0 && *fixupPtr != ',' && *fixupPtr != ']')
                    ++fixupPtr;
                *resolvedPointer = NULL;
            }

            if (*fixupPtr == ',')
                ++fixupPtr;
        }
        return kDecodeSuccessful;
    }

    void* EditTable::operator new(size_t lnBytes)
    {
        return CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Malloc(lnBytes, 0);
    }

    void EditTable::operator delete(void* lpBlock, size_t lnBytes)
    {
        CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Free(lpBlock, lnBytes);
    }

    void SetEditNotifier(void (*lpfnNotifier)(const Collection*, u64))
    {
        gEditNotifier = lpfnNotifier;
    }

    // Apply one message: find (or create) the edit record for the addressed attribute, run
    // its edit, and tell the loop or edit notifier on success.
    // DWARF attriblivelink.cpp:444, locals editSpec :447, value :448, editIter :456, editRecord :466, result :467.
    EDecodeResult DecodeLiveLinkMessage(const char* data)
    {
        EditSpecifier editSpec(0, 0, 0, 0);
        const char* value = editSpec.Decode(data);
        if (value == NULL)
            return kDecodeMalformedObjectName;

        if (gLiveLinkEditTable == NULL)
            gLiveLinkEditTable = new EditTable;

        EditTable::iterator editIter = gLiveLinkEditTable->find(editSpec);
        if (editIter == gLiveLinkEditTable->end())
        {
            editIter = gLiveLinkEditTable->insert(EditTable::value_type(editSpec, EditRecord())).first;
            if (editIter == gLiveLinkEditTable->end())
                return kDecodeUnableToAllocateEditRecord;
            editIter->second.SetEditSpecifier(editIter->first);
        }

        EditRecord& editRecord = editIter->second;
        EDecodeResult result = editRecord.Process(value);
        if (result == kDecodeSuccessful)
        {
            if (editRecord.IsLoopEdit() && gLoopNotifier != NULL)
                gLoopNotifier(editRecord.GetEditSpecifier().GetCollection(), editRecord.GetEditSpecifier().GetAttribKey());
            else if (gEditNotifier != NULL)
                gEditNotifier(editRecord.GetEditSpecifier().GetCollection(), editRecord.GetEditSpecifier().GetAttribKey());
        }
        return result;
    }
}

#undef CGS_ARTIST_FILE_ATTRIBLIVELINK_CPP
