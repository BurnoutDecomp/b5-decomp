#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsVariableManager.h"

#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"           // DebugManagerConstructParameters (pool sizes + allocator)
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"             // GetUI().GetMenuManager()
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenu.h"           // Menu::AddMenuItem
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsVariable.h"  // Variable::Prepare
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsMenuItemVariable.h"  // MenuItemVariable::Prepare
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                                 // gpDebugPrint, gxMessageFilterFlags
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "rw/core/debug/DebugCriticalSection.h"

#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/Variables/CgsVariableManager.cpp"                                         // CGS_ASSERT

#include <string.h>
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::StrCat
// CgsDev::DebugUI::VariableManager::RegisterVariable - the shared core every typed RegisterVariable
// overload (and DebugComponent, as a friend) funnels into. X360 0x82829A80: resolve the menu path,
// pull a Variable + a MenuItemVariable from their pools, hang the row on the menu, fill the variable
// with the value Variant + name, then bind the row to it. Out-of-pool failures emit the filter-gated
// debug spew and bail.
//
// SetRange/SetStep/SetMetadata/FindVariable + the typed RegisterVariable overloads + the attribute
// setters are the metadata follow-on.

namespace CgsDev
{
    namespace DebugUI
    {
        // X360 CgsVariableManager.cpp:60. Size the three pools from the construct parameters, then
        // Clear each (Construct allocates + element-constructs the backing block; Clear fills the free
        // list). The MenuItemVariable pool is sized 1:1 with the variable pool (each registered
        // variable gets one menu row); the metadata pool has its own size field.
        // X360 0x82829958: each pool is backed by the debug allocator (GetAllocator(), DebugManager
        // +0x8170, read per pool as in MenuManager::Construct). DWARF parameter lpConstructParameters.
        void VariableManager::Construct(const DebugManagerConstructParameters* lpConstructParameters)
        {
            mVariablePool.Construct(lpConstructParameters->miVariablePoolSize, GetAllocator());
            mMenuItemPool.Construct(lpConstructParameters->miVariablePoolSize, GetAllocator());
            mMetadataPool.Construct(lpConstructParameters->miVariableMetadataPoolSize, GetAllocator());

            mVariablePool.Clear();
            mMenuItemPool.Clear();
            mMetadataPool.Clear();
        }

        // X360 CgsVariableManager.cpp:86 is empty: the debug allocator owns the pool backing and is
        // torn down wholesale, so the manager has nothing to release per-pool.
        void VariableManager::Destruct() {  }

        void VariableManager::RegisterVariable(const Variant& lrVariant, const char* lpcPath, const char* lpcName)
        {
            Menu* lpMenu = GetUI().GetMenuManager().CreateMenuPath(lpcPath, 0);
            if (!lpMenu)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "We've run out of debug Menu Memory.\n";
                return;
            }

            Variable* lpVariable = mVariablePool.Allocate();
            if (!lpVariable)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "We've run out of debug variable memory.\n";
                return;
            }

            MenuItemVariable* lpMenuItem = mMenuItemPool.Allocate();
            // ARTIST 0x82829B48: BeginAssert/EndAssert inlined (CgsDevelopmentUnity defines them).
            CGS_ASSERT_AT(lpMenuItem, "lpMenuItem", CGS_ARTIST_FILE, 609);

            lpMenu->AddMenuItem(lpMenuItem);
            lpVariable->Prepare(lrVariant, lpcName);
            lpMenuItem->Prepare(lpVariable);
        }

        Variable* VariableManager::FindVariable(void* lpValue)
        {
            // DWARF CgsVariableManager.cpp local liIndex :677 only; the match is re-read from the pool.
            for (s32 liIndex = 0; liIndex < mVariablePool.GetActiveCount(); ++liIndex)
            {
                if (mVariablePool.GetActiveAt(liIndex)->GetValue().mValue.mpValue == lpValue)
                    return mVariablePool.GetActiveAt(liIndex);
            }
            return 0;
        }

        MenuItemVariable* VariableManager::FindMenuItem(Variable* lpVariable)
        {
            // X360 0x82819C48; DWARF CgsVariableManager.cpp local liIndex :707 only.
            for (s32 liIndex = 0; liIndex < mMenuItemPool.GetActiveCount(); ++liIndex)
            {
                if (mMenuItemPool.GetActiveAt(liIndex)->GetVariable() == lpVariable)
                    return mMenuItemPool.GetActiveAt(liIndex);
            }
            return 0;
        }

        // X360 0x82823380; DWARF CgsVariableManager.cpp locals lacOtherPathAndName :744, liIndex :745,
        // lpMenuItem :749, lpcCompare :758, CgsCore::StrCat inlined twice (as FunctionManager::
        // FindFunctionFromPath).
        Variable* VariableManager::FindVariableFromPath(const char* lpcPathAndName)
        {
            if (*lpcPathAndName == '/')
                ++lpcPathAndName;

            char lacOtherPathAndName[512];
            for (s32 liIndex = 0; liIndex < mMenuItemPool.GetActiveCount(); ++liIndex)
            {
                MenuItemVariable* lpMenuItem = mMenuItemPool.GetActiveAt(liIndex);
                GetUI().GetMenuManager().GetMenuItemPath(lpMenuItem, lacOtherPathAndName, sizeof(lacOtherPathAndName));
                CgsCore::StrCat(lacOtherPathAndName, sizeof(lacOtherPathAndName), "/");
                CgsCore::StrCat(lacOtherPathAndName, sizeof(lacOtherPathAndName), lpMenuItem->GetVariable()->GetName());

                char* lpcCompare = lacOtherPathAndName;
                if (*lpcCompare == '/')
                    ++lpcCompare;
                if (_stricmp(lpcCompare, lpcPathAndName) == 0)
                    return lpMenuItem->GetVariable();
            }
            return 0;
        }

        // DWARF CgsVariableManager.cpp:420 (local lpMetadata only). ARTIST 0x828299E8 lays the arms out as: a null
        // allocation returns at once, a fresh record is prepared and attached, the existing record is last.
        VariableMetadata* VariableManager::SetMetadata(Variable* lpVariable,
            const Variant& lValue, VariableMetadata::Type leType)
        {
            VariableMetadata* lpMetadata = lpVariable->FindMetadata(leType);
            if (!lpMetadata)
            {
                lpMetadata = mMetadataPool.Allocate();
                if (!lpMetadata)
                    return 0;

                lpMetadata->Prepare(lValue, leType);
                lpVariable->AddMetadata(lpMetadata);
                return lpMetadata;
            }

            lpMetadata->mValue = lValue.mValue;
            return lpMetadata;
        }

        void VariableManager::RemoveMetadata(Variable* lpVariable, VariableMetadata::Type leType)
        {
            VariableMetadata* lpMetadata = lpVariable->FindMetadata(leType);
            if (lpMetadata)
            {
                lpVariable->RemoveMetadata(lpMetadata);
                mMetadataPool.Free(lpMetadata);
            }
        }

        void VariableManager::RecycleMetadata(VariableMetadata* lpMetadata)
        {
            if (lpMetadata)
                mMetadataPool.Free(lpMetadata);
        }

        void VariableManager::SetRange(f32* p, f32 a, f32 b) { SetRange(p, Variant(a), Variant(b)); }
        void VariableManager::SetRange(s32* p, s32 a, s32 b) { SetRange(p, Variant(a), Variant(b)); }
        void VariableManager::SetRange(u32* p, u32 a, u32 b) { SetRange(p, Variant(a), Variant(b)); }
        void VariableManager::SetStep(f32* p, f32 v) { SetStep(p, Variant(v)); }
        void VariableManager::SetStep(s32* p, s32 v) { SetStep(p, Variant(v)); }
        void VariableManager::SetStep(u32* p, u32 v) { SetStep(p, Variant(v)); }

        void VariableManager::SetRange(void* lpValue, const Variant& lrMin, const Variant& lrMax)
        {
            Variable* lpVariable = FindVariable(lpValue);
            if (!lpVariable)
                return;
            CGS_ASSERT_AT(lrMin.meType == lpVariable->GetValue().GetDereferenceType(),
                       "lMin.meType == lpVariable->GetValue().GetDereferenceType()", CGS_ARTIST_FILE, 114);
            CGS_ASSERT_AT(lrMax.meType == lpVariable->GetValue().GetDereferenceType(),
                       "lMax.meType == lpVariable->GetValue().GetDereferenceType()", CGS_ARTIST_FILE, 115);
            SetMetadata(lpVariable, lrMin, VariableMetadata::E_TYPE_MIN);
            SetMetadata(lpVariable, lrMax, VariableMetadata::E_TYPE_MAX);
        }

        void VariableManager::SetStep(void* lpValue, const Variant& lrStep)
        {
            Variable* lpVariable = FindVariable(lpValue);
            if (!lpVariable)
                return;
            CGS_ASSERT_AT(lrStep.meType == lpVariable->GetValue().GetDereferenceType(),
                       "lStep.meType == lpVariable->GetValue().GetDereferenceType()", CGS_ARTIST_FILE, 143);
            SetMetadata(lpVariable, lrStep, VariableMetadata::E_TYPE_STEP);
        }

        void VariableManager::SetReadOnly(void* lpValue, bool lbValue)
        {
            Variable* v = FindVariable(lpValue); if (!v) return;
            if (lbValue) SetMetadata(v, Variant(true), VariableMetadata::E_TYPE_READONLY);
            else RemoveMetadata(v, VariableMetadata::E_TYPE_READONLY);
        }

        void VariableManager::SetSaveEnabled(void* lpValue, bool lbValue)
        {
            Variable* v = FindVariable(lpValue); if (!v) return;
            if (lbValue) RemoveMetadata(v, VariableMetadata::E_TYPE_SAVEENABLED);
            else SetMetadata(v, Variant(false), VariableMetadata::E_TYPE_SAVEENABLED);
        }

        void VariableManager::SetVisible(void* lpValue, bool lbValue)
        {
            Variable* v = FindVariable(lpValue); if (!v) return;
            if (lbValue) RemoveMetadata(v, VariableMetadata::E_TYPE_VISIBLE);
            else SetMetadata(v, Variant(false), VariableMetadata::E_TYPE_VISIBLE);
        }

        void VariableManager::SetOptions(s32* lpValue, const StringList* lpOptions)
        {
            Variable* v = FindVariable(lpValue); if (!v) return;
            if (lpOptions) SetMetadata(v, Variant(lpOptions), VariableMetadata::E_TYPE_STRINGLIST);
            else RemoveMetadata(v, VariableMetadata::E_TYPE_STRINGLIST);
        }

        // X360 0x82830368; DWARF CgsVariableManager.cpp locals lpVariable :305, lCallbackVariant :320 /
        // lUserDataVariant :321 / lpMetadataCallback :325, lpMetadataParam :335. The user data is stored only
        // with a callback and a non-null pointer; when it cannot be stored the callback entry is undone.
        void VariableManager::SetChangeCallback(void* lpValue,
            Variant::UValue::VariableCallbackFunction lpChangeCallbackFunction, void* lpUserData)
        {
            Variable* lpVariable = FindVariable(lpValue);
            if (lpVariable)
            {
                if (!lpChangeCallbackFunction)
                {
                    RemoveMetadata(lpVariable, VariableMetadata::E_TYPE_CHANGE_CALLBACK);
                    RemoveMetadata(lpVariable, VariableMetadata::E_TYPE_CHANGE_CALLBACK_PARAM);
                }
                else
                {
                    Variant lCallbackVariant(lpChangeCallbackFunction);
                    Variant lUserDataVariant;
                    lUserDataVariant.SetVoidPointerType(lpUserData);

                    VariableMetadata* lpMetadataCallback =
                        SetMetadata(lpVariable, lCallbackVariant, VariableMetadata::E_TYPE_CHANGE_CALLBACK);
                    if (lpMetadataCallback && lpUserData)
                    {
                        VariableMetadata* lpMetadataParam =
                            SetMetadata(lpVariable, lUserDataVariant, VariableMetadata::E_TYPE_CHANGE_CALLBACK_PARAM);
                        if (!lpMetadataParam)
                        {
                            lpVariable->RemoveMetadata(lpMetadataCallback);
                            mMetadataPool.Free(lpMetadataCallback);
                        }
                    }
                }
            }
        }

        // X360 0x82830478: the select-callback twin of SetChangeCallback (same DWARF shape).
        void VariableManager::SetSelectCallback(void* lpValue,
            Variant::UValue::VariableCallbackFunction lpSelectCallbackFunction, void* lpUserData)
        {
            Variable* lpVariable = FindVariable(lpValue);
            if (lpVariable)
            {
                if (!lpSelectCallbackFunction)
                {
                    RemoveMetadata(lpVariable, VariableMetadata::E_TYPE_SELECT_CALLBACK);
                    RemoveMetadata(lpVariable, VariableMetadata::E_TYPE_SELECT_CALLBACK_PARAM);
                }
                else
                {
                    Variant lCallbackVariant(lpSelectCallbackFunction);
                    Variant lUserDataVariant;
                    lUserDataVariant.SetVoidPointerType(lpUserData);

                    VariableMetadata* lpMetadataCallback =
                        SetMetadata(lpVariable, lCallbackVariant, VariableMetadata::E_TYPE_SELECT_CALLBACK);
                    if (lpMetadataCallback && lpUserData)
                    {
                        VariableMetadata* lpMetadataParam =
                            SetMetadata(lpVariable, lUserDataVariant, VariableMetadata::E_TYPE_SELECT_CALLBACK_PARAM);
                        if (!lpMetadataParam)
                        {
                            lpVariable->RemoveMetadata(lpMetadataCallback);
                            mMetadataPool.Free(lpMetadataCallback);
                        }
                    }
                }
            }
        }

        void VariableManager::SetVariableName(void* lpValue, const char* lpcName)
        {
            Variable* v = FindVariable(lpValue);
            if (v) v->mpcName = lpcName;
        }

        void VariableManager::SetCustomMenuItem(void* lpValue, MenuItemVariable* lpCustom)
        {
            Variable* v = FindVariable(lpValue);
            MenuItemVariable* lpOriginal = v ? FindMenuItem(v) : 0;
            if (!v || !lpOriginal || !lpCustom)
                return;
            lpCustom->Prepare(v);
            GetUI().GetMenuManager().ReplaceMenuItem(lpOriginal, lpCustom);
            mMenuItemPool.Free(lpOriginal);
        }

        // X360 0x82830588; DWARF CgsVariableManager.cpp locals lpVariable :631, lpMetadata :640,
        // lpMenuItem :646. The metadata list is unlinked head first (no RemoveMetadata call: ARTIST
        // stores mpNextMetadata straight into the head, 0x82830600..0x8283061C); the menu item is
        // asserted (:647), removed from its menu, and freed only when it came from this pool.
        void VariableManager::UnregisterVariable(void* lpValue)
        {
            Variable* lpVariable = FindVariable(lpValue);
            if (lpVariable)
            {
                while (lpVariable->mpMetadata)
                {
                    VariableMetadata* lpMetadata = lpVariable->mpMetadata;
                    lpVariable->mpMetadata = lpMetadata->mpNextMetadata;
                    // DecFIGS CgsVariableManager.cpp:642 calls RecycleMetadata.
                    RecycleMetadata(lpMetadata);
                }

                MenuItemVariable* lpMenuItem = FindMenuItem(lpVariable);
                CGS_ASSERT_AT(lpMenuItem, "lpMenuItem", CGS_ARTIST_FILE, 647);

                lpVariable->Release();
                mVariablePool.Free(lpVariable);

                GetUI().GetMenuManager().RemoveMenuItem(lpMenuItem);
                if (mMenuItemPool.IsFromPool(lpMenuItem))
                    mMenuItemPool.Free(lpMenuItem);
            }
        }
    }
}

#undef CGS_ARTIST_FILE
