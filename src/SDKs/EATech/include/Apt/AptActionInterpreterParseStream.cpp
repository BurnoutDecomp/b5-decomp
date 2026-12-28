// ARTIST 0x82AF3440: native four-byte action operand relocation.
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"
#include "SDKs/EATech/include/Apt/AptConstFile.h"
#include "SDKs/EATech/include/Apt/AptScriptFunction1.h"
#include "SDKs/EATech/include/Apt/AptScriptFunction2.h"
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h"
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"
#include "SDKs/EATech/include/Apt/AptValue/AptLookup.h"
#include "SDKs/EATech/include/Apt/AptValue/AptRegister.h"
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h"

extern AptValue* gpUndefinedValue;

namespace
{
    // The two-word operand records and constant table are identified by the
    // loads/stores in ARTIST 0x82AF3540. Names describe their observed roles.
    union AptParsedValueSlot { int32_t mnIndex; AptValue* mpValue; };
    struct AptParsedValueList { int32_t mnCount; AptParsedValueSlot* mpValues; };
    struct AptParsedConstant { int32_t mnType; union { int32_t mnValue; float mfValue; const char* mpString; }; };
    struct AptParsedUrl { const char* mpUrl; const char* mpTarget; };
    struct AptParsedTry { int32_t mnTryLength, mnCatchLength, mnFinallyLength; uint8_t maFlagsAndRegister[4]; const char* mpCatchName; };
    CGS_STATIC_ASSERT((sizeof(AptParsedValueSlot) == 4), "ARTIST value slot");
    CGS_STATIC_ASSERT((sizeof(AptParsedValueList) == 8), "ARTIST value list");
    CGS_STATIC_ASSERT((sizeof(AptParsedConstant) == 8), "ARTIST constant record");
    CGS_STATIC_ASSERT((sizeof(AptParsedUrl) == 8), "ARTIST URL record");
    CGS_STATIC_ASSERT((sizeof(AptParsedTry) == 20), "ARTIST try record");

    unsigned char* AlignActionOperand(unsigned char* p)
    { return reinterpret_cast<unsigned char*>((reinterpret_cast<uintptr_t>(p) + 3u) & ~static_cast<uintptr_t>(3u)); }

    // Expanded at each of its uses in ARTIST (0x82AF3518, 0x82AF3558, 0x82AF35B4, 0x82AF35EC, 0x82AF37F4, ...).
    template <class T> __forceinline T* Resolved(T* p, uintptr_t base)
    {
        return p ? reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(p) + base) : 0;
    }

    template <class T> __forceinline T* Unresolved(T* p, uintptr_t base)
    {
        return p ? reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(p) - base) : 0;
    }

    // A pointer of an operand record becomes an address on load and an offset again on release. Each way stores it
    // (one load, one shared store: 0x82AF3518..0x82AF3538). Expanded at each of its uses in ARTIST.
    template <class T> __forceinline void Relocate(T*& p, uintptr_t base, int bUnresolve)
    {
        if (bUnresolve)
            p = Unresolved(p, base);
        else
            p = Resolved(p, base);
    }

    // The value of one record of the constant table. Expanded in the one place that asks (0x82AF359C..0x82AF3768).
    __forceinline AptValue* CreateConstant(AptConstFile* pContext, int nIndex)
    {
        AptValue* pValue = 0;

        // The constant's own string is an offset from the constant file.
        #define APT_PARSED_CONSTANT reinterpret_cast<AptParsedConstant*>(pContext->mnSecondaryOffset)[nIndex]
        if (APT_PARSED_CONSTANT.mnType == 1)
        {
            APT_PARSED_CONSTANT.mpString = Resolved(APT_PARSED_CONSTANT.mpString, reinterpret_cast<uintptr_t>(pContext));
            pValue = StringPool::GetFromPool(APT_PARSED_CONSTANT.mpString);
            APT_PARSED_CONSTANT.mpString = Unresolved(APT_PARSED_CONSTANT.mpString, reinterpret_cast<uintptr_t>(pContext));
        }
        else if (APT_PARSED_CONSTANT.mnType == 6)
        {
            if (APT_PARSED_CONSTANT.mfValue == 0.0f)
                pValue = AptInteger::Create(0);
            else
                pValue = AptFloat::Create(APT_PARSED_CONSTANT.mfValue);
        }
        else if (APT_PARSED_CONSTANT.mnType == 7)
        {
            pValue = AptInteger::Create(APT_PARSED_CONSTANT.mnValue);
        }
        else if (APT_PARSED_CONSTANT.mnType == 8)
        {
            pValue = AptLookup::GetPoolEntry(APT_PARSED_CONSTANT.mnValue);
        }
        else if (APT_PARSED_CONSTANT.mnType == 5)
        {
            pValue = AptBoolean::Create(APT_PARSED_CONSTANT.mnValue != 0);
        }
        else if (APT_PARSED_CONSTANT.mnType == 4)
        {
            pValue = AptRegister::GetFileEntry(APT_PARSED_CONSTANT.mnValue);
        }
        else if (APT_PARSED_CONSTANT.mnType == 3)
        {
            pValue = gpUndefinedValue;
        }
        #undef APT_PARSED_CONSTANT
        return pValue;
    }
}

void AptActionInterpreter::_parseStream(unsigned char* pStream, uintptr_t nBase,
                                        AptConstFile* pContext, int32_t* pnValueCount)
{
    const int bUnresolve = pContext == 0;
    if (!bUnresolve)
        gpValuesToRelease->ReleaseValues();

    unsigned char* pc = pStream;
    for (int nOpcode = *pc++; nOpcode != 0; nOpcode = *pc++)
    {
        switch (nOpcode)
        {
        case 0xA2: case 0xAE: case 0xAF: case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB5:
            pc += 1;
            break;

        case 0xA3: case 0xB6:
            pc += 2;
            break;

        case 0x8B: case 0x8C: case 0xA1: case 0xA4: case 0xA5: case 0xA6: case 0xA7:
        {
            pc = AlignActionOperand(pc);
            const char** ppString = reinterpret_cast<const char**>(pc);
            pc += sizeof(*ppString);
            Relocate(*ppString, nBase, bUnresolve);
            break;
        }

        case 0x88: case 0x96:
        {
            pc = AlignActionOperand(pc);
            AptParsedValueList* pList = reinterpret_cast<AptParsedValueList*>(pc);
            pc += sizeof(*pList);
            if (!bUnresolve)
                pList->mpValues = Resolved(pList->mpValues, nBase);
            if (bUnresolve)
            {
                for (int i = 0; i < pList->mnCount; ++i)
                {
                    AptValue* pValue = pList->mpValues[i].mpValue;
                    if (pValue->isString())
                        StringPool::RemoveFromPool(pValue->c_string());
                    else
                        pValue->Release();
                    pList->mpValues[i].mnIndex = *pnValueCount;
                    ++*pnValueCount;
                }
            }
            else
            {
                for (int i = 0; i < pList->mnCount; ++i)
                {
                    const int nIndex = pList->mpValues[i].mnIndex;
                    ++*pnValueCount;

                    AptValue* pValue = CreateConstant(pContext, nIndex);

                    pList->mpValues[i].mpValue = pValue;
                    if (!pValue->isString())
                        pValue->AddRef();
                    if (i % 16 == 0)
                        gpValuesToRelease->ReleaseValues();
                }
            }
            if (bUnresolve)
                pList->mpValues = Unresolved(pList->mpValues, nBase);
            break;
        }

        // Six opcodes with one four-byte operand; ARTIST keeps one copy of their code (0x82AF3810).
        case 0x81:
            pc = AlignActionOperand(pc) + 4;
            break;

        case 0x87:
            pc = AlignActionOperand(pc) + 4;
            break;

        case 0x99:
            pc = AlignActionOperand(pc) + 4;
            break;

        case 0x9D:
            pc = AlignActionOperand(pc) + 4;
            break;

        case 0x9F:
            pc = AlignActionOperand(pc) + 4;
            break;

        case 0xB8:
            pc = AlignActionOperand(pc) + 4;
            break;

        case 0x83:
        {
            pc = AlignActionOperand(pc);
            AptParsedUrl* pUrl = reinterpret_cast<AptParsedUrl*>(pc);
            pc += sizeof(*pUrl);
            Relocate(pUrl->mpUrl, nBase, bUnresolve);
            Relocate(pUrl->mpTarget, nBase, bUnresolve);
            break;
        }

        case 0x9B:
        {
            pc = AlignActionOperand(pc);
            AptScriptFunction1ByteCode* pFunction = reinterpret_cast<AptScriptFunction1ByteCode*>(pc);
            pc += offsetof(AptScriptFunction1ByteCode, maByteCode);
            Relocate(pFunction->mpName, nBase, bUnresolve);
            if (!bUnresolve)
                pFunction->mppArgumentNames = Resolved(pFunction->mppArgumentNames, nBase);
            for (int i = 0; i < pFunction->mnNumArguments; ++i)
            {
                // Written out here: ARTIST addresses the entry by array and offset for the load and the store alike
                // (0x82AF38F8, 0x82AF3918).
                if (bUnresolve)
                    pFunction->mppArgumentNames[i] = Unresolved(pFunction->mppArgumentNames[i], nBase);
                else
                    pFunction->mppArgumentNames[i] = Resolved(pFunction->mppArgumentNames[i], nBase);
            }
            if (bUnresolve)
            {
                pFunction->mppArgumentNames = Unresolved(pFunction->mppArgumentNames, nBase);
                pFunction->mConstantPool.mnCount = static_cast<int32_t>(0x98765432u);
                pFunction->mConstantPool.mppEntries = reinterpret_cast<AptValue**>(0x12345678u);
            }
            break;
        }

        case 0x94:
        {
            pc = AlignActionOperand(pc);
            int32_t* pnLength = reinterpret_cast<int32_t*>(pc);
            pc += sizeof(*pnLength);
            if (bUnresolve)
                *pnLength = *pnLength - reinterpret_cast<intptr_t>(pc);
            else
                *pnLength = *pnLength + reinterpret_cast<intptr_t>(pc);
            break;
        }

        case 0x8E:
        {
            pc = AlignActionOperand(pc);
            AptScriptFunction2ByteCode* pFunction = reinterpret_cast<AptScriptFunction2ByteCode*>(pc);
            pc += offsetof(AptScriptFunction2ByteCode, maByteCode);
            Relocate(pFunction->mpName, nBase, bUnresolve);
            if (!bUnresolve)
                pFunction->mpArgTable = Resolved(pFunction->mpArgTable, nBase);
            for (int i = 0; i < pFunction->mnNumArguments; ++i)
            {
                Relocate(pFunction->mpArgTable[i].mpName, nBase, bUnresolve);
            }
            if (bUnresolve)
            {
                pFunction->mpArgTable = Unresolved(pFunction->mpArgTable, nBase);
                pFunction->mConstantPool.mnCount = static_cast<int32_t>(0x98765432u);
                pFunction->mConstantPool.mppEntries = reinterpret_cast<AptValue**>(0x12345678u);
            }
            break;
        }

        case 0x8F:
        {
            pc = AlignActionOperand(pc);
            AptParsedTry* pTry = reinterpret_cast<AptParsedTry*>(pc);
            pc += sizeof(*pTry);
            if (!(pTry->maFlagsAndRegister[0] & 4))   // a name, not a register
            {
                Relocate(pTry->mpCatchName, nBase, bUnresolve);
            }
            break;
        }

        case 0x77: case 0xB4: case 0xB7:
            pc += 4;
            break;
        }

        if (!bUnresolve)
            gpValuesToRelease->ReleaseValues();
    }
}
