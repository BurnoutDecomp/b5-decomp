#include "GameShared/GameClasses/System/FileSystem/CgsFileRW.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

// ARTIST's file string for the BaseFile asserts (0x820F94D8, CgsFile.cpp:41).
#define CGS_ARTIST_FILE_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\filesystem\\CgsFile.cpp"

namespace CgsFileSystem
{
    // DWARF CgsFile.cpp:39 / :64 / :84 / :105. ARTIST keeps no copy of any of these: FileSystem::Construct 0x829033C0
    // (the assert at CgsFile.cpp:41, `li r5,0x29`, and the eight stores of every file in its 16-file loop), Prepare
    // 0x828F04E8, Release 0x82903880 and Destruct 0x828E8A88 expand them. The statement order is the PS3 line table's
    // (CgsFile.cpp:43..:50 for Construct: access, state, name, seek position, pending count, log, file system, index;
    // :66..:70, :87..:91 and :108..:112 for the resets), and none of the four takes the futex: File::Construct (CgsFileRW.cpp:45)
    // holds it around the BaseFile call.
    void BaseFile::Construct(FileSystem* lpFileSystem, FileLog* lpLog, s32 liIndex)
    {
        CGS_ASSERT_AT(lpLog != 0, "lpLog", CGS_ARTIST_FILE_CPP, 41);
        meFileAccess = E_FILEACCESS_CLOSED;
        meFileState = E_FILESTATE_CLOSED;
        mpcFileName = 0;
        muSeekPosition = 0;
        muPendingOperationCount = 0;
        mpLog = lpLog;
        mpFileSystem = lpFileSystem;
        miIndex = liIndex;
    }
    void BaseFile::Prepare()
    {
        meFileAccess = E_FILEACCESS_CLOSED;
        meFileState = E_FILESTATE_CLOSED;
        mpcFileName = 0;
        muSeekPosition = 0;
        muPendingOperationCount = 0;
    }
    void BaseFile::Release()
    {
        CGS_ASSERT_AT(static_cast<FileState>(meFileAccess) == E_FILESTATE_CLOSED,
                      "static_cast<CgsFileSystem::FileState> ( meFileAccess ) == E_FILESTATE_CLOSED", CGS_ARTIST_FILE_CPP, 86);
        meFileAccess = E_FILEACCESS_CLOSED;
        meFileState = E_FILESTATE_CLOSED;
        mpcFileName = 0;
        muSeekPosition = 0;
        muPendingOperationCount = 0;
    }
    void BaseFile::Destruct()
    {
        CGS_ASSERT_AT(static_cast<FileState>(meFileAccess) == E_FILESTATE_CLOSED,
                      "static_cast< CgsFileSystem::FileState >(meFileAccess) == E_FILESTATE_CLOSED", CGS_ARTIST_FILE_CPP, 107);
        meFileAccess = E_FILEACCESS_CLOSED;
        meFileState = E_FILESTATE_CLOSED;
        mpcFileName = 0;
        muSeekPosition = 0;
        muPendingOperationCount = 0;
    }
    // DWARF CgsFileRW.cpp:43..:50: the futex guard (:45), the BaseFile call (:47), then the handle (:49) and cache id (:50).
    void File::Construct(FileSystem* lpFileSystem, FileLog* lpLog, s32 liIndex)
    {
        FileFutexHelper lGuard(mFutex);
        BaseFile::Construct(lpFileSystem, lpLog, liIndex);
        mpHandle = 0;
        muCacheId = 0xffffffffu;
    }
}
