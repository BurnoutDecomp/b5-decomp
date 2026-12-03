#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"        // GetUI().GetXManager(), SafeStringCat
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"       // DebugManager::ThreadSafeAquire/RegisterComponent
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"// DebugInterface (RAII manager accessor)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                                     // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                // CgsCore::SPrintf
#include "rw/core/debug/DebugCriticalSection.h"
#include <cstring>

// CgsDev::DebugComponent method bodies. Reconstructed from the X360 ARTIST build (the thin
// per-overload wrappers sub_8282D560 / sub_8282D800 / sub_8282F598 / sub_8282F720, the named
// GetComponentPath 0x82822218 + MakeFullPath 0x828222C8) cross-checked against a real consumer
// (DebugComponentPerfMonCpu::OnActivate 0x82831DC8) and the DecFIGS DWARF.
//
// The pattern every register/set call follows: build a Variant tag for the value, resolve the
// component-relative menu path (GetComponentPath for the leaf form, MakeFullPath for the grouped
// form), then funnel into the shared VariableManager / FunctionManager core reached through
// GetUI(). DebugComponent is a friend of VariableManager, so it calls the private
// (Variant&, path, name) / (void*, Variant&, Variant&) / (void*, Variant&) cores directly - which
// is exactly what the X360 emits (e.g. v6[0]=8 is Variant(bool*) == E_TYPE_PTR_BOOL, v7[0]=2 is
// Variant(s32) == E_TYPE_INT32).
//
// The lifecycle Register (X360 0x828331D8) is reconstructed below: it thread-safe-acquires the
// DebugManager and threads the component onto its list via RegisterComponent / RegisterComponentSimple
// (chosen by IsSimple()). Construct / Destruct are the base two-phase init/teardown hooks; both are
// empty in the original (DecFIGS bare blr bodies, folded into ARTIST's empty 0x8284CB38).
//
// The menu-row helpers share MenuManager's canonical CreateMenuPath/Add/Remove implementation.

namespace CgsDev
{
    // DebugComponent::DebugComponent is compiler-generated: DWARF CgsDebugComponent.h gives the constructor and the
    // copy constructor the struct's own line (h:61) and no body line, and ARTIST has no copy of it. Every derived
    // component's constructor installs only its own vptr; mbActive and mpDebugLinkedListNext are not written.
    // (This replaces an invented user constructor and eleven empty *ConstructorTag imitations of the implicit one.)


    // IsActive is header-inline (DWARF CgsDebugComponent.h:41).




    // ---- lifecycle -----------------------------------------------------------------------------

    // Base two-phase init (CgsDebugComponent.cpp:51): empty in the original. DecFIGS 0xB178C8 is a
    // bare blr, and ARTIST's derived components call the folded blr at 0x8284CB38 for it (e.g.
    // BuddyManagerDebugComponent::Construct at 0x82585664); the constructor leaves mbActive false and
    // mpDebugLinkedListNext null.
    void DebugComponent::Construct()
    {
    }

    // Base teardown (CgsDebugComponent.cpp:79): empty in the original. DecFIGS 0xB178D0 is a bare
    // blr; ARTIST's derived Destructs tail-call the same 0x8284CB38 (e.g. at 0x825856EC).
    void DebugComponent::Destruct()
    {
    }


    // X360 0x828331D8. Thread-safe-acquire the debug manager, then thread this component onto its
    // list - RegisterComponentSimple for a "simple" (flat) component, RegisterComponent for one that
    // wants the full menu hierarchy - keyed on the component's path + name. The lock is released
    // explicitly once registration is done.
    void DebugComponent::Register()
    {
        // DWARF local lDebugInterface (cpp:228): the automatic interface acquires and releases.
        DebugInterface lDebugInterface;

        if (IsSimple())
            lDebugInterface.GetDebugManager().RegisterComponentSimple(this, GetPath(), GetName());
        else
            lDebugInterface.GetDebugManager().RegisterComponent(this, GetPath(), GetName());
    }

    // ---- path resolution -----------------------------------------------------------------------

    // X360 0x82822218. Build the component's own menu path "<path>/<name>" into the caller buffer.
    // GetName() must be non-null (asserted); a null GetPath() degrades to an empty prefix (the X360
    // substitutes the empty string), giving a leading-'/'' path that DebugManager::FindComponentByName
    // tolerates.
    void DebugComponent::GetComponentPath(char* lpcBuffer, s32 liBufferLen) const
    {
        const char* lpcPath = GetPath();
        const char* lpcName = GetName();

        // ARTIST 0x82822264: BeginAssert/EndAssert inlined (CgsDevelopmentUnity defines them).
        CGS_ASSERT_AT(lpcName, "lpcName",
            "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/CgsDebugComponent.cpp", 262);

        if (!lpcPath)
            lpcPath = "";

        CgsCore::SPrintf(lpcBuffer, liBufferLen, "%s/%s", lpcPath, lpcName);
    }

    // X360 0x828222C8. Component path followed by a leaf (a register group), inserting a single '/'
    // separator unless the leaf already starts with one.
    // FLAG: faithful to the ARTIST asm (0x82822328 lbzx r11, r10, r31 with r10 == strlen). The X360
    // scans to one-past-the-null (while (*v8++)) then reads *(v8-1) -- which addresses lpcBuffer[len],
    // i.e. the NUL terminator, NOT the last real char. So the "does the path already end in a
    // separator?" guard always sees 0 (never '\\'/'/'') and the separator is effectively always
    // appended. Previously we read lpcBuffer[len-1] (the last real char), which silently skipped the
    // separator when the path ended in one (e.g. an empty GetName() -> "path/"). Match the target.
    void DebugComponent::MakeFullPath(char* lpcBuffer, s32 liBufferLen, const char* lpcLeaf)
    {
        GetComponentPath(lpcBuffer, liBufferLen);

        if (lpcLeaf)
        {
            const s32 liLength = static_cast<s32>(std::strlen(lpcBuffer));

            if (*lpcLeaf != '\\' && *lpcLeaf != '/' &&
                lpcBuffer[liLength] != '\\' && lpcBuffer[liLength] != '/')
            {
                DebugUI::DebugUI::SafeStringCat(lpcBuffer, "/", liBufferLen);
            }

            DebugUI::DebugUI::SafeStringCat(lpcBuffer, lpcLeaf, liBufferLen);
        }
    }

    // ---- variable registration (grouped form: MakeFullPath weaves in the group) ----------------

    void DebugComponent::RegisterVariable(f32* lpfValue, const char* lpcGroup, const char* lpcName)
    {
        char acPath[256];
        MakeFullPath(acPath, 256, lpcGroup);
        DebugUI::Variant variant(lpfValue);     // E_TYPE_PTR_FLOAT
        GetUI().GetVariableManager().RegisterVariable(variant, acPath, lpcName);
    }

    void DebugComponent::RegisterVariable(s32* lpiValue, const char* lpcGroup, const char* lpcName)
    {
        char acPath[256];
        MakeFullPath(acPath, 256, lpcGroup);
        DebugUI::Variant variant(lpiValue);     // E_TYPE_PTR_INT32 (X360 v7[0] = 6)
        GetUI().GetVariableManager().RegisterVariable(variant, acPath, lpcName);
    }

    void DebugComponent::RegisterVariable(u32* lpuValue, const char* lpcGroup, const char* lpcName)
    {
        char acPath[256];
        MakeFullPath(acPath, 256, lpcGroup);
        DebugUI::Variant variant(lpuValue);     // E_TYPE_PTR_UINT32
        GetUI().GetVariableManager().RegisterVariable(variant, acPath, lpcName);
    }

    void DebugComponent::RegisterVariable(bool* lpbValue, const char* lpcGroup, const char* lpcName)
    {
        char acPath[256];
        MakeFullPath(acPath, 256, lpcGroup);
        DebugUI::Variant variant(lpbValue);     // E_TYPE_PTR_BOOL
        GetUI().GetVariableManager().RegisterVariable(variant, acPath, lpcName);
    }

    // ---- variable registration (leaf form: path is the component's own) ------------------------

    void DebugComponent::RegisterVariable(f32* lpfValue, const char* lpcName)
    {
        char acPath[256];
        GetComponentPath(acPath, 256);
        DebugUI::Variant variant(lpfValue);
        GetUI().GetVariableManager().RegisterVariable(variant, acPath, lpcName);
    }

    void DebugComponent::RegisterVariable(s32* lpiValue, const char* lpcName)
    {
        char acPath[256];
        GetComponentPath(acPath, 256);
        DebugUI::Variant variant(lpiValue);
        GetUI().GetVariableManager().RegisterVariable(variant, acPath, lpcName);
    }

    void DebugComponent::RegisterVariable(u32* lpuValue, const char* lpcName)
    {
        char acPath[256];
        GetComponentPath(acPath, 256);
        DebugUI::Variant variant(lpuValue);
        GetUI().GetVariableManager().RegisterVariable(variant, acPath, lpcName);
    }

    void DebugComponent::RegisterVariable(bool* lpbValue, const char* lpcName)
    {
        char acPath[256];
        GetComponentPath(acPath, 256);
        DebugUI::Variant variant(lpbValue);     // X360 sub_8282D800: v6[0] = 8
        GetUI().GetVariableManager().RegisterVariable(variant, acPath, lpcName);
    }

    // ---- range / step (immediate-valued Variants: X360 v7[0] = 2 == E_TYPE_INT32) --------------

    void DebugComponent::SetRange(f32* lpfValue, f32 lfMin, f32 lfMax)
    {
        DebugUI::Variant maxVariant(lfMax);
        DebugUI::Variant minVariant(lfMin);
        GetUI().GetVariableManager().SetRange(lpfValue, minVariant, maxVariant);
    }

    void DebugComponent::SetRange(s32* lpiValue, s32 liMin, s32 liMax)
    {
        DebugUI::Variant maxVariant(liMax);
        DebugUI::Variant minVariant(liMin);
        GetUI().GetVariableManager().SetRange(lpiValue, minVariant, maxVariant);
    }

    void DebugComponent::SetRange(u32* lpuValue, u32 luMin, u32 luMax)
    {
        DebugUI::Variant maxVariant(luMax);
        DebugUI::Variant minVariant(luMin);
        GetUI().GetVariableManager().SetRange(lpuValue, minVariant, maxVariant);
    }

    void DebugComponent::SetStep(f32* lpfValue, f32 lfStep)
    {
        DebugUI::Variant stepVariant(lfStep);
        GetUI().GetVariableManager().SetStep(lpfValue, stepVariant);
    }

    void DebugComponent::SetStep(s32* lpiValue, s32 liStep)
    {
        DebugUI::Variant stepVariant(liStep);
        GetUI().GetVariableManager().SetStep(lpiValue, stepVariant);
    }

    void DebugComponent::SetStep(u32* lpuValue, u32 luStep)
    {
        DebugUI::Variant stepVariant(luStep);
        GetUI().GetVariableManager().SetStep(lpuValue, stepVariant);
    }

    // ---- per-variable attributes (forwarded straight to the manager) ---------------------------

    void DebugComponent::SetReadOnly(void* lpValue, bool lbReadOnly)
    {
        GetUI().GetVariableManager().SetReadOnly(lpValue, lbReadOnly);
    }

    void DebugComponent::SetSaveEnabled(void* lpValue, bool lbSaveEnabled)
    {
        GetUI().GetVariableManager().SetSaveEnabled(lpValue, lbSaveEnabled);
    }

    void DebugComponent::SetVisible(void* lpValue, bool lbVisible)
    {
        GetUI().GetVariableManager().SetVisible(lpValue, lbVisible);
    }

    void DebugComponent::SetCustomMenuItem(void* lpValue, DebugUI::MenuItemVariable* lpMenuItem)
    {
        GetUI().GetVariableManager().SetCustomMenuItem(lpValue, lpMenuItem);
    }

    void DebugComponent::SetOptions(s32* lpiValue, const DebugUI::StringList* lpStringList)
    {
        GetUI().GetVariableManager().SetOptions(lpiValue, lpStringList);
    }

    void DebugComponent::SetChangeCallback(void* lpValue, DebugUI::Variant::UValue::VariableCallbackFunction lpfCallback, void* lpUserData)
    {
        GetUI().GetVariableManager().SetChangeCallback(lpValue, lpfCallback, lpUserData);
    }

    void DebugComponent::SetSelectCallback(void* lpValue, DebugUI::Variant::UValue::VariableCallbackFunction lpfCallback, void* lpUserData)
    {
        GetUI().GetVariableManager().SetSelectCallback(lpValue, lpfCallback, lpUserData);
    }

    void DebugComponent::SetVariableName(void* lpValue, const char* lpcName)
    {
        GetUI().GetVariableManager().SetVariableName(lpValue, lpcName);
    }

    void DebugComponent::UnregisterVariable(void* lpValue)
    {
        GetUI().GetVariableManager().UnregisterVariable(lpValue);
    }

    // ---- function (action) registration --------------------------------------------------------

    void DebugComponent::RegisterFunction(DebugUI::Function::DebugCallbackFunction lpfCallback, void* lpUserData, const char* lpcGroup, const char* lpcName)
    {
        char acPath[256];
        MakeFullPath(acPath, 256, lpcGroup);
        GetUI().GetFunctionManager().RegisterFunction(lpfCallback, lpUserData, acPath, lpcName);
    }

    void DebugComponent::RegisterFunction(DebugUI::Function::DebugCallbackFunction lpfCallback, void* lpUserData, const char* lpcName)
    {
        char acPath[256];                       // X360 sub_8282F720
        GetComponentPath(acPath, 256);
        GetUI().GetFunctionManager().RegisterFunction(lpfCallback, lpUserData, acPath, lpcName);
    }

    void DebugComponent::UnregisterFunction(DebugUI::Function::DebugCallbackFunction lpfCallback, void* lpUserData)
    {
        GetUI().GetFunctionManager().UnregisterFunction(lpfCallback, lpUserData);
    }

    void DebugComponent::SetFunctionName(DebugUI::Function::DebugCallbackFunction lpfCallback, void* lpUserData, const char* lpcName)
    {
        GetUI().GetFunctionManager().SetFunctionName(lpfCallback, lpUserData, lpcName);
    }

    void DebugComponent::AddMenuItem(const char* lpcName, DebugUI::MenuItem* lpMenuItem)
    {
        char lacPath[256];
        MakeFullPath(lacPath, sizeof(lacPath), lpcName);
        GetUI().GetMenuManager().AddMenuItem(lacPath, lpMenuItem);
    }

    void DebugComponent::AddMenuItem(DebugUI::MenuItem* lpMenuItem)
    {
        char lacPath[256];
        GetComponentPath(lacPath, sizeof(lacPath));
        GetUI().GetMenuManager().AddMenuItem(lacPath, lpMenuItem);
    }

    void DebugComponent::RemoveMenuItem(DebugUI::MenuItem* lpMenuItem)
    {
        GetUI().GetMenuManager().RemoveMenuItem(lpMenuItem);
    }

    // ---- overridable hooks (base defaults; real components override the meaningful ones) --------

    void        DebugComponent::Update()                              {}
    void        DebugComponent::RenderWorld(Debug3DImmediateRender*)  {}
    void        DebugComponent::RenderHUD(Debug2DImmediateRender*)    {}
    const char* DebugComponent::GetName() const                      { return ""; }
    const char* DebugComponent::GetPath() const                      { return ""; }
    bool        DebugComponent::IsSimple() const                     { return false; }
    void        DebugComponent::OnActivate()                          {}
    void        DebugComponent::OnRegister()                          {}

    // ARTIST 0x82831F70: expand the one-shot component row, then open the component menu that its
    // OnActivate registration just created.
    // DWARF (CgsDevelopmentUnity) names only lpThis (cpp:158) and lacFullPath (cpp:165); ARTIST
    // reads mpInstance again after GetComponentPath (0x82831FA8) and inlines the path overload of
    // MenuManager::Open (no ARTIST body of its own).
    void DebugComponent::DebugUISectionCallback(void* lpParam)
    {
        DebugComponent* lpThis = static_cast<DebugComponent*>(lpParam);
        DebugManager::GetInstance()->ActivateComponent(lpThis);

        char lacFullPath[256];
        lpThis->GetComponentPath(lacFullPath, sizeof(lacFullPath));
        DebugManager::GetInstance()->GetUI().GetMenuManager().Open(lacFullPath, 0);
    }
}
