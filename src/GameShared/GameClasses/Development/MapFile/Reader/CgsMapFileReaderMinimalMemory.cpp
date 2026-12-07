#include "GameShared/GameClasses/Development/MapFile/Reader/CgsMapFileReaderMinimalMemory.h"
#include "GameShared/GameClasses/Development/StackUnpick/CgsStackUnpick.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "rw/core/stdc/util.h"

namespace CgsDev
{
namespace MapFile
{
    // ARTIST827E6028/2C inlines exactly the derived vptr and async=true stores.
    // The remaining fields retain their incoming storage until Prepare.
    MinimalMemoryReader::MinimalMemoryReader()
        : mbAsycronous(true)
    {
    }

    void MinimalMemoryReader::SetAsyncronousMode(bool lbAsynchronous)
    {
        mbAsycronous = lbAsynchronous;
    }

    // ARTIST828271C8: header reads and gap subtraction retain native uint32
    // arithmetic. A failed open leaves the ten cache heads empty and finished.
    void MinimalMemoryReader::Prepare(const char* lpcMapFileName, StackUnpickBase* lpCallstack)
    {
        Reader::Prepare(lpcMapFileName, lpCallstack);
        mbFinished = true;
        for (s32 liIndex = 0; liIndex < KI_MAX_STACK_RESULTS; ++liIndex)
            maacStackNames[liIndex][0] = '\0';

        pFileHandle = std::fopen(lpcMapFileName, "rb");
        if (pFileHandle)
        {
            // DecFIGS cpp:71-82 types this view of the on-disk header. ARTIST
            // 0x828272DC-0x828272F8 treats the unfixed record pointer as a file offset.
            MapFileHeader* lpMapFile = reinterpret_cast<MapFileHeader*>(maReadBuffer);
            const u32 luSize = std::fread(lpMapFile, 1, sizeof(*lpMapFile), pFileHandle);
            lpMapFile->CheckVersion();
            static_cast<StackUnpickX360*>(lpCallstack)->ComputeAdjustedStack(lpMapFile->mBaseAddress);
            const u32 luRecordOffset = reinterpret_cast<uintptr_t>(lpMapFile->mpRecordArray) - luSize;
            if (luRecordOffset)
                std::fread(lpMapFile, 1, luRecordOffset, pFileHandle);

            mbFinished = false;
            ReadRecords();
            if (!mbAsycronous)
            {
                while (!mbFinished)
                    ReadRecords();
            }
        }
    }

    // ARTIST8281AEE8: a finished reader performs no further file operation.
    void MinimalMemoryReader::Update()
    {
        if (!mbFinished)
            ReadRecords();
    }

    // ARTIST8281A5A8. Close sees the finished flag already raised; its callback
    // may change reader state before pFileHandle is cleared. Each record resolves
    // only the first matching unresolved frame, among the original ten slots.
    void MinimalMemoryReader::ReadRecords()
    {
        const u32 luMaxRecords = KI_BUFFER_SIZE / sizeof(Record);
        const u32 luReadSize = luMaxRecords * sizeof(Record);
        const u32 luSize = std::fread(maReadBuffer, 1, luReadSize, pFileHandle);
        const u32 luNumRecords = luSize / sizeof(Record);
        if (luSize != luReadSize)
        {
            mbFinished = true;
            std::fclose(pFileHandle);
            pFileHandle = 0;
        }

        // DecFIGS cpp:167-205 names these locals and the Min and StrCpy
        // calls. ARTIST walks 0x80-byte Records from the buffer at this+0x11.
        Record* lpRecordsArray = reinterpret_cast<Record*>(maReadBuffer);
        for (u32 luRecord = 0; luRecord < luNumRecords; ++luRecord)
        {
            const u32 luMaxStack = rw::core::stdc::Min(KI_MAX_STACK_RESULTS, mpCallstack->GetStackSize());
            for (u32 luStackIndex = 0; luStackIndex < luMaxStack; ++luStackIndex)
            {
                if (!maacStackNames[luStackIndex][0])
                {
                    const TargetPtr lAddress = mpCallstack->GetStackAddress(luStackIndex);
                    if (lAddress >= lpRecordsArray[luRecord].mAddress &&
                        lAddress < lpRecordsArray[luRecord].mAddress + lpRecordsArray[luRecord].muSize)
                    {
                        CgsCore::StrCpy(maacStackNames[luStackIndex], KI_NAME_LENGTH, lpRecordsArray[luRecord].macName);
                        break;
                    }
                }
            }
        }
    }

    // ARTIST82820C70. The lower-bound assertion continues to the native indexed
    // read; the upper bound and empty-cache cases return null.
    const char* MinimalMemoryReader::GetStackEntryName(s32 liIndex)
    {
        // ARTIST 0x82820C8C: BeginAssert/EndAssert inlined (CgsDevelopmentUnity defines them).
        CGS_ASSERT_AT(liIndex >= 0, "liIndex >= 0",
            "..\\..\\..\\GameShared\\GameClasses\\Development/MapFile/Reader/CgsMapFileReaderMinimalMemory.cpp", 135);
        if (liIndex >= KI_MAX_STACK_RESULTS || maacStackNames[liIndex][0] == '\0')
            return 0;
        return maacStackNames[liIndex];
    }
}
}
