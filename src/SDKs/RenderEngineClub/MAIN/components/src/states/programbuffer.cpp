// XDK size optimization: ARTIST compiled the renderengine core (0x82B60000..0x82B64xxx) for
// size (record-form cr0 tests), like the state objects' resource descriptors.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
#include <cstring>
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include <d3dx9.h>

namespace renderengine
{
    // ARTIST 82B608A8 appends the names after the compact descriptor array.
    // A null destination measures the complete table without copying it.
    u32 ProgramBuffer::Xbox2CreateConstantTable(const void* lpFunction, void* lpDestTable, u32* lpTotalSize)
    {
        u32 luTotalSize = 0;
        u32 luCount = 0;
        const D3DXSHADER_CONSTANTTABLE* lpUCodeTable = 0;
        DWORD luUCodeTableSize = 0;

        if (SUCCEEDED(XGMicrocodeGetConstantTable(lpFunction, &lpUCodeTable, &luUCodeTableSize))
            && lpUCodeTable != 0 && lpUCodeTable->Constants != 0)
        {
            luCount = lpUCodeTable->Constants;
            luTotalSize = sizeof(ProgramVariableDescriptor) * luCount;
            const D3DXSHADER_CONSTANTINFO* lpConstants = reinterpret_cast<const D3DXSHADER_CONSTANTINFO*>(
                reinterpret_cast<const char*>(lpUCodeTable) + lpUCodeTable->ConstantInfo);
            ProgramVariableDescriptor* lpVariables = static_cast<ProgramVariableDescriptor*>(lpDestTable);
            char* lpDestName = static_cast<char*>(lpDestTable) + luTotalSize;
            for (u32 luIndex = 0; luIndex < luCount; ++luIndex)
            {
                const char* lpName = reinterpret_cast<const char*>(lpUCodeTable) + lpConstants[luIndex].Name;
                const u32 luNameLength = static_cast<u32>(std::strlen(lpName));
                if (lpDestTable != 0)
                {
                    // ARTIST 82B60950..82B6096C reads the three register words first, then stores the descriptor.
                    const u8 lu8RegisterSet = static_cast<u8>(lpConstants[luIndex].RegisterSet);
                    const u8 lu8RegisterCount = static_cast<u8>(lpConstants[luIndex].RegisterCount);
                    const u8 lu8RegisterIndex = static_cast<u8>(lpConstants[luIndex].RegisterIndex);
                    lpVariables[luIndex].mpcName.muSlot = reinterpret_cast<u32>(lpDestName);
                    lpVariables[luIndex].mu8RegisterIndex = lu8RegisterIndex;
                    lpVariables[luIndex].mu8RegisterSet = lu8RegisterSet;
                    lpVariables[luIndex].mu8RegisterCount = lu8RegisterCount;
                    std::memcpy(lpDestName, lpName, luNameLength + 1);
                }
                luTotalSize += luNameLength + 1;
                lpDestName = static_cast<char*>(lpDestTable) + luTotalSize;
            }
        }

        if (lpTotalSize != 0)
            *lpTotalSize = luTotalSize;
        return luCount;
    }

    // ARTIST 82B634B0 writes a returned descriptor, with separate cached and GPU lanes.
    rw::ResourceDescriptor ProgramBuffer::GetResourceDescriptor(const ProgramBufferParameters& lrParameters)
    {
        ProgramMicrocodeParts lParts;
        u32 luConstantTableSize = 0;
        if (lrParameters.mpFunction != 0)
        {
            XGGetMicrocodeShaderParts(lrParameters.mpFunction, &lParts);
            Xbox2CreateConstantTable(lrParameters.mpFunction, 0, &luConstantTableSize);
        }
        else
        {
            lParts = lrParameters.mMicrocodeParts;
            luConstantTableSize = lrParameters.muConstantTableSize;
        }

        const u32 luProgramSize = lParts.cbCachedPartSize + luConstantTableSize + sizeof(ProgramBufferData);
        rw::ResourceDescriptor lDescriptor(luProgramSize, 16);
        lDescriptor.m_baseResourceDescriptors[2] = rw::BaseResourceDescriptor(lParts.cbPhysicalPartSize, D3DSHADER_ALIGNMENT);
        return lDescriptor;
    }

    // ARTIST 82B62478 constructs the cached header, registers the physical part
    // with the SDK, and installs the trailing named-variable table.
    ProgramBufferData* ProgramBuffer::Initialize(rw::Resource* lpResource, const ProgramBufferParameters* lpParams)
    {
        ProgramMicrocodeParts lParts;
        if (lpParams->mpFunction != 0)
            XGGetMicrocodeShaderParts(lpParams->mpFunction, &lParts);
        else
            lParts = lpParams->mMicrocodeParts;

        ProgramBufferData* lpData = static_cast<ProgramBufferData*>(lpResource->GetMemoryResource());
        void* lpPhysical = lpResource->GetPhysicalMemoryResource();
        std::memset(lpData, 0, sizeof(*lpData));
        lpData->miShaderType = lpParams->miShaderType;
        lpData->muMicrocodeSize = lParts.cbCachedPartSize;
        const u32 luPhysicalSize = lParts.cbPhysicalPartSize;
        lpData->mpPhysicalPart.muSlot = reinterpret_cast<u32>(lpPhysical);
        lpData->mu16Pad6 = 0;
        lpData->muPhysicalSize = luPhysicalSize;
        std::memcpy(lpPhysical, lParts.pPhysicalPart, lParts.cbPhysicalPartSize);

        if (lpParams->miShaderType == 0)
        {
            D3DVertexShader* lpShader = reinterpret_cast<D3DVertexShader*>(lpData + 1);
            if (lpParams->mpFunction != 0)
                XGSetVertexShaderHeader(lpShader, lParts.cbCachedPartSize, &lParts);
            else
                XMemCpy(lpShader, lParts.pCachedPart, lParts.cbCachedPartSize);
            XGRegisterVertexShader(lpShader, lpPhysical);
        }
        else
        {
            D3DPixelShader* lpShader = reinterpret_cast<D3DPixelShader*>(lpData + 1);
            if (lpParams->mpFunction != 0)
                XGSetPixelShaderHeader(lpShader, lParts.cbCachedPartSize, &lParts);
            else
                XMemCpy(lpShader, lParts.pCachedPart, lParts.cbCachedPartSize);
            XGRegisterPixelShader(lpShader, lpPhysical);
        }

        if (lpParams->muConstantTableSize != 0)
        {
            std::memcpy(lpData->GetVariableDescriptors(), lpParams->mpConstantTable, lpParams->muConstantTableSize);
            lpData->mu16NumVariables = static_cast<u16>(lpParams->muNumVariables);
        }
        else
        {
            XGGetMicrocodeShaderParts(lpParams->mpFunction, &lParts);
            u32 luTableSize;
            lpData->mu16NumVariables = static_cast<u16>(Xbox2CreateConstantTable(
                lpParams->mpFunction, lpData->GetVariableDescriptors(), &luTableSize));
        }
        return lpData;
    }

    // ARTIST 82B609B0 fills the native register handle from the named entry.
    bool ProgramBuffer::GetVariableHandleByName(const ProgramBufferData* lpData, const u8* lpName,
                                                ProgramVariableHandle* lpHandle)
    {
        const u32 luCount = lpData->mu16NumVariables;
        // The locals are ours, no build lists any. The table is indexed: ARTIST walks its own pointer (r8, 0x82B60A0C) beside the count.
        const ProgramVariableDescriptor* lpVariables = lpData->GetVariableDescriptors();
        for (u32 luIndex = 0; luIndex < luCount; ++luIndex)
        {
            const ProgramVariableDescriptor* lpVariable = &lpVariables[luIndex];
            if (std::strcmp(lpVariable->mpcName.Get(), reinterpret_cast<const char*>(lpName)) == 0)
            {
                lpHandle->mu8RegisterIndex = lpVariable->mu8RegisterIndex;
                lpHandle->mu8RegisterSet = lpVariable->mu8RegisterSet;
                lpHandle->mu8ShaderType = static_cast<u8>(lpData->miShaderType);
                lpHandle->mu8RegisterCount = lpVariable->mu8RegisterCount;
                return true;
            }
        }
        lpHandle->mu8RegisterCount = 0;
        return false;
    }

    void ProgramBuffer::Release(ProgramBufferData* lpData)
    {
        Device::UnSetResource(lpData);
        lpData->miShaderType = -1;
    }

    // The data is big-endian like the console: nothing to swap (ARTIST 0x82AD5078, called at 0x828A8D1C).
    void ProgramBuffer::EndianSwapUnfix(ProgramBufferData* /*lpData*/)
    {
    }
}
