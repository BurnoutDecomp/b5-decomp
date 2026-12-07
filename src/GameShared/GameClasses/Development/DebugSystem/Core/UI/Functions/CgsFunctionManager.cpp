#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Functions/CgsFunctionManager.h"

#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"           // DebugManagerConstructParameters (pool sizes + allocator)
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"             // GetUI().GetMenuManager()
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenu.h"           // Menu::AddMenuItem
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Functions/CgsMenuItemFunction.h"  // MenuItemFunction::Prepare
#include "GameShared/GameClasses/Core/CgsAssert.h"                                         // CGS_ASSERT

#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenu.h"
#include <string.h>
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::StrCat
#define CGS_ARTIST_CGSFUNCTIONMANAGER_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/Functions/CgsFunctionManager.cpp"
// CgsDev::DebugUI::FunctionManager::RegisterFunction - X360 0x8282E7E0: resolve the menu path, pull a
// Function + a MenuItemFunction from their pools, hang the row on the menu, fill the function with
// (callback, userData, name), then bind the row to it.
//
// UnregisterFunction/SetFunctionName/CallFunction/FindFunction are the function-edit follow-on.

namespace CgsDev
{
    namespace DebugUI
    {
        // X360 CgsFunctionManager.cpp:61. Size the function + menu-item pools from the construct
        // parameters (1:1 - each registered function gets one menu row), then Clear each to fill the
        // free lists.
        // Inlined in DebugUI::Construct (ARTIST 0x8282FAE0..0x8282FB30): both pools take GetAllocator()
        // (DebugManager +0x8170, read per pool), as MenuManager::Construct.
        void FunctionManager::Construct(const DebugManagerConstructParameters* lpConstructParameters)
        {
            mFunctionPool.Construct(lpConstructParameters->miFunctionPoolSize, GetAllocator());
            mMenuItemPool.Construct(lpConstructParameters->miFunctionPoolSize, GetAllocator());

            mFunctionPool.Clear();
            mMenuItemPool.Clear();
        }

        // X360 CgsFunctionManager.cpp:83 is empty (the debug allocator owns the pool backing).
        void FunctionManager::Destruct() {}

        void FunctionManager::RegisterFunction(Function::DebugCallbackFunction lpfCallback, void* lpUserData, const char* lpcPath, const char* lpcName)
        {
            Menu* lpMenu = GetUI().GetMenuManager().CreateMenuPath(lpcPath, 0);
            if (!lpMenu)
                return;

            Function* lpFunction = mFunctionPool.Allocate();
            if (!lpFunction)
                return;

            MenuItemFunction* lpMenuItem = mMenuItemPool.Allocate();
            CGS_ASSERT_AT(lpMenuItem, "lpMenuItem", CGS_ARTIST_CGSFUNCTIONMANAGER_FILE, 120);

            lpMenu->AddMenuItem(lpMenuItem);
            lpFunction->Prepare(lpfCallback, lpUserData, lpcName);
            lpMenuItem->Prepare(lpFunction);
        }

        Function* FunctionManager::FindFunction(Function::DebugCallbackFunction lpfCallback, void* lpUserData)
        {
            // DWARF CgsFunctionManager.cpp local liIndex :208 only, GetActiveAt inlined twice.
            for (s32 liIndex = 0; liIndex < mFunctionPool.GetActiveCount(); ++liIndex)
            {
                if (mFunctionPool.GetActiveAt(liIndex)->GetFunction() == lpfCallback &&
                    mFunctionPool.GetActiveAt(liIndex)->GetParameter() == lpUserData)
                    return mFunctionPool.GetActiveAt(liIndex);
            }
            return 0;
        }

        MenuItemFunction* FunctionManager::FindMenuItem(Function* lpFunction)
        {
            for (s32 liIndex = 0; liIndex < mMenuItemPool.GetActiveCount(); ++liIndex)
            {
                if (mMenuItemPool.GetActiveAt(liIndex)->GetFunction() == lpFunction)
                    return mMenuItemPool.GetActiveAt(liIndex);
            }
            return 0;
        }

        // X360 0x82822BC8; DWARF CgsFunctionManager.cpp locals lacOtherPathAndName :297, liIndex :298,
        // lpMenuItem :302, lpcCompare :311, CgsCore::StrCat inlined twice. Each row's full path is its
        // menu path (MenuManager::GetMenuItemPath, inlined) + "/" + the function name.
        Function* FunctionManager::FindFunctionFromPath(const char* lpcPathAndName)
        {
            if (*lpcPathAndName == '/')
                ++lpcPathAndName;

            char lacOtherPathAndName[512];
            for (s32 liIndex = 0; liIndex < mMenuItemPool.GetActiveCount(); ++liIndex)
            {
                MenuItemFunction* lpMenuItem = mMenuItemPool.GetActiveAt(liIndex);
                GetUI().GetMenuManager().GetMenuItemPath(lpMenuItem, lacOtherPathAndName, sizeof(lacOtherPathAndName));
                CgsCore::StrCat(lacOtherPathAndName, sizeof(lacOtherPathAndName), "/");
                CgsCore::StrCat(lacOtherPathAndName, sizeof(lacOtherPathAndName), lpMenuItem->GetFunction()->GetName());

                char* lpcCompare = lacOtherPathAndName;
                if (*lpcCompare == '/')
                    ++lpcCompare;
                if (_stricmp(lpcCompare, lpcPathAndName) == 0)
                    return lpMenuItem->GetFunction();
            }
            return 0;
        }

        // X360 0x82829318; DWARF CgsFunctionManager.cpp local lpFunctionToCall :270. ARTIST calls the
        // function after the assert without testing it again.
        void FunctionManager::CallFunction(const char* lpFunctionName)
        {
            Function* lpFunctionToCall = FindFunctionFromPath(lpFunctionName);
            CGS_ASSERT_AT(lpFunctionToCall, "lpFunctionToCall", CGS_ARTIST_CGSFUNCTIONMANAGER_FILE, 272);
            // DecFIGS CgsFunctionManager.cpp:273 and ARTIST 0x8282936C-0x82829378
            // call the callback directly after the function lookup assertion.
            lpFunctionToCall->mpFunction(lpFunctionToCall->mpParameter);
        }

        // X360 0x82830AA8; DWARF CgsFunctionManager.cpp locals lpFunction :144 / lpMenuItem :151 (the
        // registered row must exist: assert "lpMenuItem" at line 152). The function goes back to its pool
        // before its row leaves the menu.
        void FunctionManager::UnregisterFunction(Function::DebugCallbackFunction lpfCallback, void* lpParameter)
        {
            Function* lpFunction = FindFunction(lpfCallback, lpParameter);
            if (lpFunction)
            {
                MenuItemFunction* lpMenuItem = FindMenuItem(lpFunction);
                CGS_ASSERT_AT(lpMenuItem, "lpMenuItem", CGS_ARTIST_CGSFUNCTIONMANAGER_FILE, 152);
                mFunctionPool.Free(lpFunction);
                GetUI().GetMenuManager().RemoveMenuItem(lpMenuItem);
                mMenuItemPool.Free(lpMenuItem);
            }
        }

        void FunctionManager::SetFunctionName(Function::DebugCallbackFunction lpfCallback,
                                              void* lpUserData, const char* lpcName)
        {
            Function* f = FindFunction(lpfCallback, lpUserData);
            if (f) f->mpcName = lpcName;
        }
    }
}
