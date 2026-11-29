#include <xtl.h>
#include <xbdm.h>
#include "GameShared/GameClasses/Development/StackUnpick/CgsStackUnpick.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstring>
#include <string.h>

namespace CgsDev
{
    // DecFIGS CgsStackUnpick.cpp:206 and :231 name the base's clear/count methods.
    // ARTIST 0x82819118 inlines both across native capture and rebasing.
    void StackUnpickBase::Clear()
    {
        miNumStackAddresses = 0;
        for (s32 liIndex = 0; liIndex < KI_MAX_STACK_ADDRESSES; ++liIndex)
        {
            maAdjustedStack[liIndex] = 0;
            maStack[liIndex] = 0;
        }
    }

    void StackUnpickBase::CalcStackSize()
    {
        miNumStackAddresses = 0;
        while (miNumStackAddresses < KI_MAX_STACK_ADDRESSES && maStack[miNumStackAddresses])
            ++miNumStackAddresses;
    }

    uintptr_t StackUnpickBase::GetStackAddress(s32 liIndex) const
    {
        if (liIndex < 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("liIndex >= 0",
                CGS_ASSERT_LOCATION("..\\..\\..\\GameShared\\GameClasses\\Development/StackUnpick/CgsStackUnpick.cpp", 74));
            CgsDev::Assert::EndAssert();
        }
        if (liIndex >= miNumStackAddresses)
            return 0;
        return maAdjustedStack[liIndex];
    }

    void StackUnpickBase::RemoveFirstItemInStack()
    {
        if (miNumStackAddresses > 0)
        {
            for (s32 liIndex = 0; liIndex < miNumStackAddresses - 1; ++liIndex)
            {
                maAdjustedStack[liIndex] = maAdjustedStack[liIndex + 1];
                maStack[liIndex] = maStack[liIndex + 1];
            }
            --miNumStackAddresses;
            maAdjustedStack[miNumStackAddresses] = 0;
            maStack[miNumStackAddresses] = 0;
        }
    }

    // ARTIST 0x828191CC loads the initialized map base at 0x82F31FEC.
    uintptr_t guCallstackMapBase = 0x00400000u;

    // ARTIST82819118: actual XDK capture, count, rebasing and first-frame removal.
    // The original returns true even when capture/rebasing clears the stack.
    bool StackUnpickX360::Prepare()
    {
        Clear();
        const HRESULT lResult = DmCaptureStackBackTrace(KI_MAX_STACK_ADDRESSES,
            reinterpret_cast<PVOID*>(maStack));
        if (FAILED(lResult))
        {
            Clear();
            return true;
        }
        CalcStackSize();
        if (!ComputeAdjustedStack(guCallstackMapBase))
        {
            Clear();
            return true;
        }
        RemoveFirstItemInStack();
        return true;
    }

    // ARTIST828173D8: use the native executable path and module walk. Do not
    // replace the walk with a host module handle or synthesize stack addresses.
    bool StackUnpickX360::ComputeAdjustedStack(uintptr_t luBaseAddress)
    {
        // ARTIST initializes the module cursor and fallback base before copying the stack.
        PDM_WALK_MODULES lpWalk = 0;
        uintptr_t luModuleBase = 0x82000000u;
        std::memcpy(maAdjustedStack, maStack, sizeof(maStack));
        DM_XBE lXbe;
        std::memset(&lXbe, 0, sizeof(lXbe));
        if (FAILED(DmGetXbeInfo(0, &lXbe)))
        {
            Clear();
            return true;
        }
        const char* lpcName = std::strrchr(lXbe.LaunchPath, '\\');
        if (!lpcName)
            lpcName = lXbe.LaunchPath;
        if (*lpcName == '\\')
            ++lpcName;
        DMN_MODLOAD lModule;
        HRESULT lResult = DmWalkLoadedModules(&lpWalk, &lModule);
        while (lResult == XBDM_NOERR)
        {
            if (_stricmp(lModule.Name, lpcName) == 0)
                luModuleBase = reinterpret_cast<uintptr_t>(lModule.BaseAddress);
            lResult = DmWalkLoadedModules(&lpWalk, &lModule);
        }
        if (lResult != XBDM_ENDOFLIST)
            return false;
        DmCloseLoadedModules(lpWalk);
        for (s32 liIndex = 0; liIndex < miNumStackAddresses; ++liIndex)
        {
            const uintptr_t luAddress = maAdjustedStack[liIndex];
            if (luAddress && luAddress >= luModuleBase)
                maAdjustedStack[liIndex] = luAddress - luModuleBase + luBaseAddress;
        }
        return true;
    }
}
