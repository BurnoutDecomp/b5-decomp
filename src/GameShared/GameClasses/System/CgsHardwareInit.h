#pragma once

#include "types.hpp"
namespace EA { namespace Jobs { class JobScheduler; } }
namespace CgsMemory { class HeapMallocCoreAllocator; }

namespace CgsSystem
{
    // CgsHardwareInit.h:135; ARTIST loader Construct passes the shared
    // HardwareInit scheduler at830EA650 to DecompressionJobInterface.
    EA::Jobs::JobScheduler* JobManager();
    static const s32 knHardwarePathMaxLength = 1024;

    class HardwareInit
    {
    public:
        // X360: argc/argv plus the (always-null on xbox) working-/fopen-dir overrides.
        static void InitializeHardware(s32 lnArgc, char** lapcArgv,
                                       const char* lpcWorkingDirOverride,
                                       const char* lpcFOpenDirOverride);

        // ARTIST 0x828D6138: unconditional unsupported assertion on X360; preserve it for PC callers.
        // This declaration does not enable or start job workers.
        static void EnableJobThread();

        static char* GetWorkingDirectory() { return macRootPath; }
        // ARTIST828D60F8 returns the native DVD root literal at82046464.
        static char* GetFOPENDirectory();

        static void ReleaseHardware();

        static bool IsAlreadyRunning();

        // Out of line: BrnGameModule::OnEndOfUpdateFrame calls it (ARTIST 0x823DC41C, folded onto 0x827E2F38 `li r3,0; blr`).
        static bool IsHardwareWantingToShutdown();

        static bool IsGuideOnScreen() { return mbIsGuideOnScreen; }

        // Out of line (CgsHardwareInitPS3.cpp): ARTIST 0x828D6118 / 0x828D6108 are real functions its callers call.
        static bool HasDetectedAutomatedTestingFile();

        static char* GetAutoScriptToRun();

        static char* GetTitleIDFromCommandLine() { return macTitleIdFromCmdLine; }

        static bool IsHardDiskAvailable();

    private:
        friend EA::Jobs::JobScheduler* JobManager();
        static char macRootPath[knHardwarePathMaxLength];

        static char macAutoTestScriptToRun[64];

        static char macTitleIdFromCmdLine[10];

        static EA::Jobs::JobScheduler mJobManager;

        static char macJobManagerBuffer[400 * 1024]; // 400 KB buffer for job manager

        static CgsMemory::HeapMallocCoreAllocator mJobManagerAllocator;

        static volatile bool mbHardwareRequestsShutdown;

        static bool mbIsGuideOnScreen;

        static bool mbHasDetectedAutomaticTestingFile;

        static bool DetermineIsPartyEditionVersion();

    };

    // CgsHardwareInit.h:135. Header-inline in the original: ARTIST has no out-of-line copy
    // and every caller loads the scheduler's address directly (e.g. BrnPostFx::BeginTintBlend
    // 0x823F8468 `lis r11,-0x7cf1; addi r3,r11,-0x59b0` == &HardwareInit::mJobManager
    // 0x830EA650).
    inline EA::Jobs::JobScheduler* JobManager()
    {
        return &HardwareInit::mJobManager;
    }
}
