#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/ScriptInterface/CgsScriptInterface.h"
#include <string.h>   // _stricmp, strstr, strchr, strncpy, memcpy, strlen
#include <stdlib.h>   // atoi

#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                       // CgsCore::SPrintf / StrCpy
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"              // DebugManager (singleton, component API)
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"            // DebugComponent::IsActive
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"                // DebugUI accessors (managers, log window, SafeStringCat)
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsVariable.h"     // Variable
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsVariableManager.h"  // VariableManager::FindVariableFromPath
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Functions/CgsFunction.h"     // Function
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Functions/CgsFunctionManager.h"  // FunctionManager::FindFunctionFromPath
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsMenuItemVariable.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Functions/CgsMenuItemFunction.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Windows/CgsLogWindow.h"      // LogWindow::Print
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "rw/core/debug/host.h"                                                              // rw::core::debug::host file I/O

// CgsDev::DebugUI::ScriptInterface - script command runner.
//
// NOTE ON SCOPE (updated wave D): the former blockers are RESOLVED -
//   * KA_COMMAND_TABLE (X360 rodata @ 0x820DC198, 12 {handler, name, help} triples + null
//     terminator) was recovered with headless IDA from the local ARTIST database; it is declared
//     in the header and defined alongside ExecuteScriptCommand / ScriptCommand_Help.
//   * MenuManager::FindMenu (DWARF :85, X360 0x82819DB0) and MenuManager::OpenWindowFromPath
//     (DWARF :115) are declared in CgsMenuManager.h.
//   * The window-list walk / component-list walk / menu-item-pool walk the asm inlines are
//     modelled by name through DebugUI::mWindowList, DebugManager::mComponentList and
//     VariableManager::mMenuItemPool via ScriptInterface friend declarations (dwarfdump never
//     surfaces DW_TAG_friend; the access is attested by the inlined asm in ScriptCommand_Window
//     0x828318A8 / SaveState 0x82832660).
// The remaining functions land here: ExecuteScriptCommand, ScriptCommand_Help, ScriptCommand_Save
// (the 0x82833110 tail-call thunk the exporter skipped), ScriptCommand_Window, SaveState.

namespace CgsDev
{
    namespace DebugUI
    {

        // -- the built-in command table ----------------------------------------------------------
        //
        // X360 ARTIST rodata @ 0x820DC198: 12 {handler, name, help} triples (stride 12 = three
        // 4-byte pointers) followed by an all-zero terminator @0x820DC228. Both ExecuteScriptCommand
        // and ScriptCommand_Help walk it until the handler slot is null. Names starting with '*'
        // are hidden from the HELP listing.
        ScriptInterface::ScriptCommand ScriptInterface::KA_COMMAND_TABLE[] =
        {
            { ScriptCommand_Window,            "*WINDOW",   "<PATH> <X> <Y> [PINNED] - Open window position" },
            { ScriptCommand_IncrementVariable, "INCREMENT", "<PATH/VAR> - Increment a variable" },
            { ScriptCommand_DecrementVariable, "DECREMENT", "<PATH/VAR> - Decrement a variable" },
            { ScriptCommand_Help,              "HELP",      " - Displays help" },
            { ScriptCommand_SetVariable,       "SET",       "<PATH/VAR> <VAL> - Set a variable" },
            { ScriptCommand_Function,          "CALL",      "<PATH/FUNC> - Call a function" },
            { ScriptCommand_Save,              "SAVE",      "<FILE> - Save UI state" },
            { ScriptCommand_Exec,              "EXEC",      "<FILE> - Execute the given script file" },
            { ScriptCommand_ActivateComponent, "COMPONENT", "<PATH/NAME> - Activate the debug component" },
            { ScriptCommand_Print,             "PRINT",     "<MESSAGE> - Display a message on the console" },
            { ScriptCommand_Alias,             "ALIAS",     "<ALIAS> <PATH/NAME> - Create a shortcut alias" },
            { ScriptCommand_Bind,              "BIND",      "<Fx> <CMD> - Bind F1-F12 to a command" },
            { 0,                         0,     0 },
        };

        // ARTIST inlines this initialization into DebugUI::Construct (0x8282FB40..0x8282FB80):
        // clear both target pointers and the first alias byte for all 40 aliases, then clear the
        // first byte of each of the twelve 128-byte F-key bindings.
        void ScriptInterface::Construct()
        {
            for (s32 liIndex = 0; liIndex < KI_MAX_ALIASES; ++liIndex)
            {
                maAliasTable[liIndex].mpVariable = 0;
                maAliasTable[liIndex].mpFunction = 0;
                maAliasTable[liIndex].macAlias[0] = '\0';
            }
            for (s32 liIndex = 0; liIndex < KI_MAX_BINDINGS; ++liIndex)
                maBindingTable[liIndex].macBinding[0] = '\0';
        }

        // DecFIGS names the folded ARTIST body: F1 begins at SpecialKey value 5, and the twelve
        // consecutive values index the binding table directly.
        void ScriptInterface::Update(CgsDev::DebugController::SpecialKey leSpecialKey)
        {
            // ARTIST 0x82834354-0x82834360 joins the two bounds with an "or": every key passes here.
            if (leSpecialKey >= CgsDev::DebugController::E_KEY_F1 || leSpecialKey < CgsDev::DebugController::E_KEY_F12)
            {
                s32 liBinding = leSpecialKey - CgsDev::DebugController::E_KEY_F1;
                if (liBinding >= 0 && liBinding < KI_MAX_BINDINGS)
                    Execute(maBindingTable[liBinding].macBinding);
            }
        }

        // -- alias / variable / function lookup -------------------------------------------------

        ScriptInterface::Alias* ScriptInterface::FindAlias(const char* lpcAlias)
        {
            for (s32 liCommandIndex = 0; liCommandIndex < KI_MAX_ALIASES; ++liCommandIndex)
            {
                if (_stricmp(maAliasTable[liCommandIndex].macAlias, lpcAlias) == 0)
                    return &maAliasTable[liCommandIndex];
            }
            return 0;
        }

        Variable* ScriptInterface::FindVariable(const char* lpcPath, bool lbCheckAliases)
        {
            if (lbCheckAliases)
            {
                Alias* lpAlias = FindAlias(lpcPath);
                if (lpAlias && lpAlias->mpVariable)
                    return lpAlias->mpVariable;
            }
            return GetUI().GetVariableManager().FindVariableFromPath(lpcPath);
        }

        Function* ScriptInterface::FindFunction(const char* lpcPath, bool lbCheckAliases)
        {
            if (lbCheckAliases)
            {
                Alias* lpAlias = FindAlias(lpcPath);
                if (lpAlias && lpAlias->mpFunction)
                    return lpAlias->mpFunction;
            }
            return GetUI().GetFunctionManager().FindFunctionFromPath(lpcPath);
        }

        // @ 0x828237E0 (DWARF CgsScriptInterface.cpp:319; locals lpMenuItemVariable :328, lpMenuItemFunction :342).
        void ScriptInterface::GetAliasString(Alias* lpAlias, char* lpcStringOut, s32 liSize)
        {
            lpcStringOut[0] = '\0';

            if (lpAlias->mpVariable)
            {
                MenuItemVariable* lpMenuItemVariable = GetUI().GetVariableManager().FindMenuItem(lpAlias->mpVariable);
                if (lpMenuItemVariable)
                {
                    GetUI().GetMenuManager().GetMenuItemPath(lpMenuItemVariable, lpcStringOut, liSize);
                    CgsCore::StrCat(lpcStringOut, liSize, "/");
                    CgsCore::StrCat(lpcStringOut, liSize, lpMenuItemVariable->GetVariable()->GetName());
                }
            }
            else if (lpAlias->mpFunction)
            {
                MenuItemFunction* lpMenuItemFunction = GetUI().GetFunctionManager().FindMenuItem(lpAlias->mpFunction);
                if (lpMenuItemFunction)
                {
                    GetUI().GetMenuManager().GetMenuItemPath(lpMenuItemFunction, lpcStringOut, liSize);
                    CgsCore::StrCat(lpcStringOut, liSize, "/");
                    CgsCore::StrCat(lpcStringOut, liSize, lpMenuItemFunction->GetFunction()->GetName());
                }
            }
        }

        void ScriptInterface::OutputMessage(const char* lpcMessage)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << lpcMessage;
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "\n";
            GetUI().GetLogWindow().Print(lpcMessage);
        }

        bool ScriptInterface::CreateAlias(const char* lpcAlias, const char* lpcPath)
        {
            if (strlen(lpcAlias) >= KU_MAX_ALIAS_LENGTH)
            {
                char lacMessage[100];
                CgsCore::SPrintf(lacMessage, sizeof(lacMessage), "Alias too long. Max %d", KU_MAX_ALIAS_LENGTH);
                OutputMessage(lacMessage);
                return false;
            }

            if (strlen(lpcAlias) == 0 || strstr(lpcAlias, "\t \n\r"))
            {
                OutputMessage("Invalid alias name - no spaces");
                return false;
            }

            // Reuse an existing alias of the same name, else claim the first free slot.
            Alias* lpAlias = FindAlias(lpcAlias);
            if (lpAlias)
            {
                lpAlias->mpVariable = 0;
                lpAlias->mpFunction = 0;
                lpAlias->macAlias[0] = 0;
            }
            else
            {
                s32 liIndex;
                for (liIndex = 0; liIndex < KI_MAX_ALIASES; ++liIndex)
                {
                    if (!maAliasTable[liIndex].macAlias[0])
                    {
                        lpAlias = &maAliasTable[liIndex];
                        break;
                    }
                }
            }

            if (!lpAlias)
            {
                OutputMessage("Too many aliases");
                return false;
            }

            CgsCore::StrCpy(lpAlias->macAlias, KU_MAX_ALIAS_LENGTH, lpcAlias);

            // Resolve the alias target: a function first, otherwise a variable.
            lpAlias->mpFunction = FindFunction(lpcPath, false);
            if (!lpAlias->mpFunction)
                lpAlias->mpVariable = FindVariable(lpcPath, false);

            if (!lpAlias->mpVariable && !lpAlias->mpFunction)
            {
                OutputMessage("Unknown alias value");
                lpAlias->macAlias[0] = 0;
                return false;
            }
            return true;
        }

        // -- command execution ------------------------------------------------------------------

        void ScriptInterface::Execute(const char* lpcCommandString)
        {
            char lacBuffer[256];
            if (lpcCommandString)
            {
                strncpy(lacBuffer, lpcCommandString, 255);
                lacBuffer[255] = 0;
            }
            else
            {
                lacBuffer[0] = 0;
            }

            // Normalise carriage returns to spaces.
            for (char* lpcCleanup = lacBuffer; *lpcCleanup; ++lpcCleanup)
            {
                if (*lpcCleanup == '\r')
                    *lpcCleanup = ' ';
            }

            // Skip leading whitespace.
            char* lpcRead = lacBuffer;
            while (*lpcRead == ' ' || *lpcRead == '\t')
                ++lpcRead;

            // Ignore comments and empty lines.
            if (*lpcRead == ';' || !*lpcRead)
                return;

            char* lpcScriptCommand = lpcRead;

            // Consume the command word (up to the first space / tab / end).
            while (*lpcRead != ' ')
            {
                if (*lpcRead == '\t' || !*lpcRead)
                    break;
                ++lpcRead;
            }

            if (*lpcRead)
            {
                // Terminate the command word at its separator.
                *lpcRead = 0;
                ++lpcRead;
            }
            while (*lpcRead == ' ' || *lpcRead == '\t')
                ++lpcRead;

            const char* lpacScriptParameters[KI_MAX_PARAMETERS];
            s32 liParameterCount = 0;
            while (*lpcRead && liParameterCount < KI_MAX_PARAMETERS)
            {
                bool lbQuote = (*lpcRead == '"');
                if (lbQuote)
                    ++lpcRead;

                lpacScriptParameters[liParameterCount++] = lpcRead;

                if (lbQuote)
                {
                    while (*lpcRead && *lpcRead != '"')
                        ++lpcRead;
                    if (*lpcRead)
                        *lpcRead++ = 0;
                }

                while (*lpcRead && *lpcRead != ' ' && *lpcRead != '\t' && *lpcRead != ',')
                    ++lpcRead;

                if (*lpcRead)
                {
                    *lpcRead = 0;
                    ++lpcRead;
                }

                while (*lpcRead == ' ' || *lpcRead == '\t')
                    ++lpcRead;
            }

            // Pad the unused parameter slots with the shared empty string.
            for (s32 liCount = liParameterCount; liCount < KI_MAX_PARAMETERS; ++liCount)
                lpacScriptParameters[liCount] = "";

            ExecuteScriptCommand(lpcScriptCommand, lpacScriptParameters, liParameterCount);
        }

        // DWARF CgsScriptInterface.cpp:488-506: locals lacBuffer, lacLine, liFile, uint32_t liSize, and
        // lpcEnd in the loop; ARTIST 0x82833778 tests the read count unsigned (cmplwi).
        void ScriptInterface::ExecuteScript(const char* lpcFileName)
        {
            char lacBuffer[512];
            char lacLine[256];

            int liFile = rw::core::debug::host::Open(lpcFileName, 1);
            if (liFile < 0)
            {
                CgsCore::SPrintf(lacBuffer, 512, "Cannot open %s", lpcFileName);
                OutputMessage(lacBuffer);
                return;
            }

            u32 liSize = rw::core::debug::host::Read(liFile, lacBuffer, 511);
            lacBuffer[liSize] = 0;

            while (liSize)
            {
                // Locate the end of the current line.
                char* lpcEnd = lacBuffer;
                while (*lpcEnd != '\n' && *lpcEnd)
                    ++lpcEnd;

                if (*lpcEnd == '\n')
                {
                    *lpcEnd++ = 0;
                }
                else if (*lpcEnd && lpcEnd != lacBuffer)
                {
                    // Buffer filled without a line feed - the line is too long to process.
                    OutputMessage("line too long or missing LF at end of file. aborting!");
                    break;
                }
                // else: a complete final line with no trailing line feed - process it below.

                strncpy(lacLine, lacBuffer, 255);
                lacLine[255] = 0;
                Execute(lacLine);

                // Shift the unconsumed remainder to the front of the buffer, then top it back up.
                liSize = strlen(lpcEnd);
                memcpy(lacBuffer, lpcEnd, liSize);
                lacBuffer[liSize] = 0;
                liSize += rw::core::debug::host::Read(liFile, &lacBuffer[liSize], 511 - liSize);
                lacBuffer[liSize] = 0;
            }

            rw::core::debug::host::Close(liFile);
        }

        void ScriptInterface::ExecuteScriptCommand(const char* lpcCommand, const char** lppcParameters, s32 liParameterCount)
        {
            // Built-in command first: a case-insensitive match on the command word.
            for (s32 liCommandIndex = 0; KA_COMMAND_TABLE[liCommandIndex].mpFunction; ++liCommandIndex)
            {
                if (_stricmp(lpcCommand, KA_COMMAND_TABLE[liCommandIndex].mpcName) == 0)
                {
                    KA_COMMAND_TABLE[liCommandIndex].mpFunction(this, lppcParameters, liParameterCount);
                    return;
                }
            }

            // Otherwise a user alias, then a debug component name.
            if (!ExecuteScriptAlias(lpcCommand, lppcParameters, liParameterCount))
            {
                if (!ExecuteScriptComponent(lpcCommand, lppcParameters, liParameterCount))
                    OutputMessage("Unknown command");
            }
        }

        // D19 (2026-12-04): ARTIST calls the out-of-line body at 0x8283349C. The split XDK
        // object inlines it after Select is recovered, losing the exact ExecuteScriptCommand.
        __declspec(noinline) bool ScriptInterface::ExecuteScriptAlias(const char* lpcCommand,
            const char** lppcParametersArray, s32 liParameterCount)
        {
            Alias* lpAlias = FindAlias(lpcCommand);
            if (lpAlias)
            {
                if (lpAlias->mpFunction)
                {
                    lpAlias->mpFunction->Select();
                    return true;
                }
                else if (lpAlias->mpVariable)
                {
                    if (liParameterCount >= 1)
                        lpAlias->mpVariable->SetValueFromString(lppcParametersArray[0]);
                    else
                    {
                        char lacBuf[100];
                        lpAlias->mpVariable->GetValueAsString(lacBuf, sizeof(lacBuf));
                        OutputMessage(lacBuf);
                    }
                    return true;
                }
            }
            return false;
        }

        // DWARF CgsScriptInterface.h:144 declares a plain member.
        // Inlining directive, verified baseline (D19 amendment 2026-12-04). ARTIST keeps this member
        // out of line (0x82833028, 108 B) and its only caller, ExecuteScriptCommand, calls it
        // (0x828334BC, after the ExecuteScriptAlias call at 0x8283349C); no inlined copy exists. The
        // XDK inlines the single-site body into ExecuteScriptCommand. Satisfies ExecuteScriptCommand
        // 0x82833420. Replace by a faithful form once one passes both checks.
        __declspec(noinline) bool ScriptInterface::ExecuteScriptComponent(const char* lpcCommand, const char** lppcParameters, s32 liParameterCount)
        {
            (void)lppcParameters;
            (void)liParameterCount;

            // DWARF cpp:833 scopes only lpComponent: the manager is fetched again for the activation
            // (ARTIST 0x8283303C / 0x8283305C read DebugManager::mpInstance twice).
            DebugComponent* lpComponent = GetDebugManager().FindComponentByName(lpcCommand);
            if (!lpComponent || lpComponent->IsActive())
                return false;

            GetDebugManager().ActivateComponent(lpComponent);
            return true;
        }

        // -- built-in command handlers ----------------------------------------------------------

        void ScriptInterface::ScriptCommand_ActivateComponent(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            (void)liParameterCount;

            DebugManager* lpManager = DebugManager::GetInstance();
            DebugComponent* lpComponent = lpManager->FindComponentByName(*lppcParameters);
            if (!lpComponent)
            {
                lpThis->OutputMessage("Component not found");
                return;
            }
            if (!lpComponent->IsActive())
                lpManager->ActivateComponent(lpComponent);
        }

        void ScriptInterface::ScriptCommand_Alias(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            if (liParameterCount < 1)
            {
                lpThis->OutputMessage("expecting at least 1 parameter");
                return;
            }

            if (liParameterCount == 1)
            {
                Alias* lpAlias = lpThis->FindAlias(lppcParameters[0]);
                if (!lpAlias)
                {
                    lpThis->OutputMessage("Alias not found");
                    return;
                }

                char lacValue[256];
                lpThis->GetAliasString(lpAlias, lacValue, 256);

                char lacMessage[256];
                CgsCore::SPrintf(lacMessage, 256, "%s: %s", lpAlias->macAlias, lacValue);
                lpThis->OutputMessage(lacMessage);
            }
            else
                lpThis->CreateAlias(lppcParameters[0], lppcParameters[1]);
        }

        void ScriptInterface::ScriptCommand_Bind(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            if (liParameterCount < 1)
            {
                lpThis->OutputMessage("expecting at least 1 parameter");
                return;
            }

            const char* lpcFunctionKey = lppcParameters[0];
            if (lpcFunctionKey[0] == 'F' || lpcFunctionKey[0] == 'f')
            {
                s32 liBindingIndex = atoi(lpcFunctionKey + 1) - 1;
                if (liBindingIndex >= 0 && liBindingIndex < KI_MAX_BINDINGS)
                {
                    if (liParameterCount == 1)
                    {
                        char lacMessage[256];
                        CgsCore::SPrintf(lacMessage, 256, "F%s: %s", lpcFunctionKey + 1, lpThis->maBindingTable[liBindingIndex].macBinding);
                        lpThis->OutputMessage(lacMessage);
                    }
                    else
                    {
                        lpThis->maBindingTable[liBindingIndex].macBinding[0] = 0;
                        for (s32 liParameter = 1; liParameter < liParameterCount; ++liParameter)
                        {
                            if (strchr(lppcParameters[liParameter], ' '))
                            {
                                DebugUI::SafeStringCat(lpThis->maBindingTable[liBindingIndex].macBinding, "\"", KU_MAX_BINDING_LENGTH);
                                DebugUI::SafeStringCat(lpThis->maBindingTable[liBindingIndex].macBinding, lppcParameters[liParameter], KU_MAX_BINDING_LENGTH);
                                DebugUI::SafeStringCat(lpThis->maBindingTable[liBindingIndex].macBinding, "\" ", KU_MAX_BINDING_LENGTH);
                            }
                            else
                            {
                                DebugUI::SafeStringCat(lpThis->maBindingTable[liBindingIndex].macBinding, lppcParameters[liParameter], KU_MAX_BINDING_LENGTH);
                                DebugUI::SafeStringCat(lpThis->maBindingTable[liBindingIndex].macBinding, " ", KU_MAX_BINDING_LENGTH);
                            }
                        }
                    }
                    return;
                }
            }

            lpThis->OutputMessage("invalid function key: F1-F12");
        }

        void ScriptInterface::ScriptCommand_DecrementVariable(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            if (liParameterCount != 1)
            {
                lpThis->OutputMessage("Expected 1 parameters");
                return;
            }

            Variable* lpVariable = lpThis->FindVariable(*lppcParameters, true);
            if (!lpVariable)
            {
                lpThis->OutputMessage("Variable not found");
                return;
            }
            lpVariable->Decrement();
        }

        void ScriptInterface::ScriptCommand_Exec(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            (void)liParameterCount;
            lpThis->ExecuteScript(*lppcParameters);
        }

        void ScriptInterface::ScriptCommand_Function(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            (void)liParameterCount;

            const char* lpcPath = *lppcParameters;

            Function* lpFunction = 0;
            Alias* lpAlias = lpThis->FindAlias(lpcPath);
            if (lpAlias)
                lpFunction = lpAlias->mpFunction;

            if (!lpFunction)
            {
                lpFunction = lpThis->GetUI().GetFunctionManager().FindFunctionFromPath(lpcPath);
                if (!lpFunction)
                {
                    lpThis->OutputMessage("Function not found");
                    return;
                }
            }

            Function::DebugCallbackFunction lpfCallback = lpFunction->GetFunction();
            if (lpfCallback)
                lpfCallback(lpFunction->GetParameter());
        }

        void ScriptInterface::ScriptCommand_Help(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            (void)lppcParameters;
            (void)liParameterCount;

            lpThis->OutputMessage("Available Commands:");

            char lacMessage[256];
            for (s32 liCommandIndex = 0; KA_COMMAND_TABLE[liCommandIndex].mpFunction; ++liCommandIndex)
            {
                // A leading '*' marks a command that is hidden from the help listing.
                if (KA_COMMAND_TABLE[liCommandIndex].mpcName[0] != '*')
                {
                    CgsCore::SPrintf(lacMessage, 256, "  %s %s", KA_COMMAND_TABLE[liCommandIndex].mpcName, KA_COMMAND_TABLE[liCommandIndex].mpcHelp);
                    lpThis->OutputMessage(lacMessage);
                }
            }
        }

        void ScriptInterface::ScriptCommand_IncrementVariable(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            if (liParameterCount != 1)
            {
                lpThis->OutputMessage("Expected 1 parameters");
                return;
            }

            Variable* lpVariable = lpThis->FindVariable(*lppcParameters, true);
            if (!lpVariable)
            {
                lpThis->OutputMessage("Variable not found");
                return;
            }
            lpVariable->Increment();
        }

        void ScriptInterface::ScriptCommand_Print(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            (void)liParameterCount;
            lpThis->GetUI().GetLogWindow().Print(*lppcParameters);
        }

        void ScriptInterface::ScriptCommand_Save(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            (void)liParameterCount;
            lpThis->SaveState(*lppcParameters);
        }

        void ScriptInterface::ScriptCommand_SetVariable(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            if (liParameterCount != 2)
            {
                lpThis->OutputMessage("Expected 2 parameters");
                return;
            }

            Variable* lpVariable = lpThis->FindVariable(*lppcParameters, true);

            if (!lpVariable)
            {
                char lacMessage[256];
                CgsCore::SPrintf(lacMessage, 256, "Variable %s not found", *lppcParameters);
                lpThis->OutputMessage(lacMessage);
                return;
            }

            if (lpVariable->IsReadOnly())
            {
                char lacMessage[256];
                CgsCore::SPrintf(lacMessage, 256, "Variable %s is read only", *lppcParameters);
                lpThis->OutputMessage(lacMessage);
            }
            else
            {
                lpVariable->SetValueFromString(lppcParameters[1]);
            }
        }

    }  // namespace DebugUI
}  // namespace CgsDev

// FOLDED FROM CgsScriptInterface_part_window_savestate.cpp
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/ScriptInterface/CgsScriptInterface.h"

#include <string.h>   // _stricmp, strlen
#include <stdlib.h>   // atoi

#include "GameShared/GameClasses/Core/CgsAssert.h"                                              // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                         // CgsCore::SPrintf / StrCat
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"                // DebugManager (singleton, component list)
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"              // DebugComponent::IsActive / GetComponentPath
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"                  // DebugUI (window list, managers)
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsWindow.h"                   // Window
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenu.h"                // Menu::GetPath
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuManager.h"         // MenuManager::FindMenu / OpenWindowFromPath
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsVariable.h"       // Variable
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsVariableManager.h"// VariableManager (mMenuItemPool)
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsMenuItemVariable.h"// MenuItemVariable::GetVariable
#include "rw/core/debug/host.h"                                                                 // rw::core::debug::host file I/O

// The day of the build, for the head of the saved script. As with an assert's file and line, a matching build takes what ARTIST
// recorded (0x8200537C), any other build its own day.
#if defined(CGS_MATCH_ASSERT_LOCATIONS) && CGS_MATCH_ASSERT_LOCATIONS
#define CGS_BUILD_DATE "Jan 30 2008"
#else
#define CGS_BUILD_DATE __DATE__
#endif

// CgsDev::DebugUI::ScriptInterface - the *WINDOW command handler and the whole-state serialiser.
// Split out of CgsScriptInterface.cpp (which holds the other bodies) so the two halves could be
// landed independently; both are members of the same class and share its header.
//
//   ScriptCommand_Window (X360 ARTIST 0x828318A8)
//   SaveState            (X360 ARTIST 0x82832660)

namespace CgsDev
{
    namespace DebugUI
    {

        // *WINDOW <PATH> <X> <Y> [PINNED] - move an already-open debug window to a screen position,
        // opening it from its menu path first if it is not on the window stack yet.
        void ScriptInterface::ScriptCommand_Window(ScriptInterface* lpThis, const char** lppcParameters, s32 liParameterCount)
        {
            // The parameter-count complaint is routed through the singleton's own script interface
            // (the X360 loads DebugManager::mpInstance here rather than using lpThis).
            if (liParameterCount < 3)
            {
                DebugManager::GetInstance()->GetUI().GetScriptInterface().OutputMessage("invalid parameters");
                return;
            }

            const char* lpcWindowPath = lppcParameters[0];
            f32 lfX = (f32)atoi(lppcParameters[1]);
            f32 lfY = (f32)atoi(lppcParameters[2]);

            // Every trailing parameter must be the PINNED keyword.
            bool lbPinned = false;
            for (s32 liParameter = 3; liParameter < liParameterCount; ++liParameter)
            {
                if (_stricmp(lppcParameters[liParameter], "PINNED") != 0)
                {
                    char lacBuf[256];
                    CgsCore::SPrintf(lacBuf, sizeof(lacBuf), "%s - unknown parameter", lppcParameters[liParameter]);
                    lpThis->OutputMessage(lacBuf);
                    return;
                }
                lbPinned = true;
            }

            // Already open: just reposition it (no pin handling on this path).
            Window* lpWindow = GetUI().mWindowList.GetFirst();
            for (; lpWindow; lpWindow = GetUI().mWindowList.GetNext(lpWindow))
            {
                char lacPath[256];
                lpWindow->GetMenuPath(lacPath, sizeof(lacPath));
                if (_stricmp(lacPath, lpcWindowPath) == 0)
                {
                    lpWindow->SetPosition(lfX, lfY);
                    lpWindow->ClampToScreen();
                    return;
                }
            }

            lpWindow = GetUI().GetMenuManager().OpenWindowFromPath(lpcWindowPath);
            if (lpWindow)
            {
                lpWindow->SetPosition(lfX, lfY);
                lpWindow->ClampToScreen();
                if (lbPinned && !lpWindow->IsPinned())
                    lpWindow->TogglePin();
            }
            else
            {
                GetUI().GetScriptInterface().OutputMessage("window not found:");
                GetUI().GetScriptInterface().OutputMessage(lpcWindowPath);
            }
        }

        // Serialise the whole debug-UI state back out as a script the EXEC command can replay:
        // active components, every saveable variable, the aliases, the F-key bindings and the open
        // windows. Every record is formatted into lacBuffer and written without its terminator -
        // except the trailing blank line, which writes the NUL too.
        void ScriptInterface::SaveState(const char* lpcFileName)
        {
            int liIndex;
            char lacLine[512];
            const DebugManager& lDebugManager = *DebugManager::GetInstance();

            int liFile = rw::core::debug::host::Open(lpcFileName, 50);
            if (liFile < 0)
            {
                OutputMessage("Cannot open file");
                return;
            }

            CgsCore::SPrintf(lacLine, sizeof(lacLine), ";\n; DebugUI state script. Generated from build %s\n;\n\n\n", CGS_BUILD_DATE);
            rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));

            // -- the registered components that are currently active --
            CgsCore::SPrintf(lacLine, sizeof(lacLine), "; active components\n");
            rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));

            // DWARF :581 puts lpComponent in the function's own scope: a while loop, not a for loop's variable.
            DebugComponent* lpComponent = lDebugManager.mComponentList.GetFirst();
            while (lpComponent)
            {
                if (lpComponent->IsActive())
                {
                    char lacBuffer[256];
                    lpComponent->GetComponentPath(lacBuffer, sizeof(lacBuffer));
                    CgsCore::SPrintf(lacLine, sizeof(lacLine), "COMPONENT \"%s\"\n", lacBuffer);
                    rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));
                }

                lpComponent = lDebugManager.mComponentList.GetNext(lpComponent);
            }

            // -- every registered variable that is neither read-only nor save-disabled --
            CgsCore::SPrintf(lacLine, sizeof(lacLine), "\n; all variables\n");
            rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));

            for (liIndex = 0; liIndex < GetUI().GetVariableManager().mMenuItemPool.GetActiveCount(); ++liIndex)
            {
                MenuItemVariable* lpMenuItemVariable = GetUI().GetVariableManager().mMenuItemPool.GetActiveAt(liIndex);
                // ARTIST 0x82832898–0x828328A8 supplies the original file and line.
                CGS_ASSERT_AT(lpMenuItemVariable, "lpMenuItemVariable",
                    "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/ScriptInterface/CgsScriptInterface.cpp", 612);

                if (lpMenuItemVariable->GetVariable()->IsReadOnly() || !lpMenuItemVariable->GetVariable()->IsSaveEnabled())
                    continue;

                // The variable's full script path is its menu's path plus its own name.
                char lacPath[256];
                GetUI().GetMenuManager().GetMenuItemPath(lpMenuItemVariable, lacPath, sizeof(lacPath));

                CgsCore::StrCat(lacPath, sizeof(lacPath), "/");
                CgsCore::StrCat(lacPath, sizeof(lacPath), lpMenuItemVariable->GetVariable()->GetName());

                char lacValue[256];
                lpMenuItemVariable->GetVariable()->GetValueAsString(lacValue, sizeof(lacValue));
                CgsCore::SPrintf(lacLine, sizeof(lacLine), "SET \"%s\" \"%s\"\n", lacPath, lacValue);
                rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));
            }

            // -- the alias table --
            CgsCore::SPrintf(lacLine, sizeof(lacLine), "\n; all aliases\n");
            rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));

            for (liIndex = 0; liIndex < KI_MAX_ALIASES; ++liIndex)
            {
                Alias* lpAlias = &maAliasTable[liIndex];
                if (lpAlias->macAlias[0])
                {
                    char lacPath[256];
                    GetAliasString(lpAlias, lacPath, sizeof(lacPath));
                    if (strlen(lacPath) != 0)
                    {
                        CgsCore::SPrintf(lacLine, sizeof(lacLine), "ALIAS %s \"%s\"\n", lpAlias->macAlias, lacPath);
                        rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));
                    }
                }
            }

            // -- the F1-F12 key bindings --
            CgsCore::SPrintf(lacLine, sizeof(lacLine), "\n; all bindings\n");
            rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));

            for (liIndex = 0; liIndex < KI_MAX_BINDINGS; ++liIndex)
            {
                Binding* lpBinding = &maBindingTable[liIndex];
                if (lpBinding->macBinding[0])
                {
                    CgsCore::SPrintf(lacLine, sizeof(lacLine), "BIND F%d %s\n", liIndex + 1, lpBinding->macBinding);
                    rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));
                }
            }

            // -- the open windows, as *WINDOW commands --
            CgsCore::SPrintf(lacLine, sizeof(lacLine), "\n; all windows\n");
            rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));

            for (Window* lpWindow = GetUI().mWindowList.GetFirst();
                 lpWindow;
                 lpWindow = GetUI().mWindowList.GetNext(lpWindow))
            {
                char lacPath[256];
                lpWindow->GetMenuPath(lacPath, sizeof(lacPath));
                if (lacPath[0])
                {
                    CgsCore::SPrintf(lacLine, sizeof(lacLine), "*WINDOW \"%s\" %d %d", lacPath,
                                     (s32)lpWindow->GetX(), (s32)lpWindow->GetY());
                    if (lpWindow->IsPinned())
                        CgsCore::StrCat(lacLine, sizeof(lacLine), " PINNED");
                    CgsCore::StrCat(lacLine, sizeof(lacLine), "\n");
                    rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine));
                }
            }

            // The trailing blank line is written WITH its terminator (the X360 passes strlen + 1).
            CgsCore::SPrintf(lacLine, sizeof(lacLine), "\n\n");
            rw::core::debug::host::Write(liFile, lacLine, strlen(lacLine) + 1);

            rw::core::debug::host::Close(liFile);
        }

    }  // namespace DebugUI
}  // namespace CgsDev

#undef CGS_BUILD_DATE
