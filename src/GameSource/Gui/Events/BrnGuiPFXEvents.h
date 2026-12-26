#ifndef BRN_GUI_PFX_EVENTS_H
#define BRN_GUI_PFX_EVENTS_H

#include "types.hpp"
#include <cstddef>
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"   // CgsGui::GuiEvent<N>
#include "GameSource/Gui/PFX/BrnGuiPFXHooks.h"        // BrnGui::KI_MAX_PFX_ID_LENGTH

// =============================================================================
// The GUI post-FX hook events (DecFIGS DWARF BrnGuiEventTypeDefs.h:5966..6049, field
// names; ARTIST ids and field ORDER from the readers -- the two builds disagree on the
// start event's order, and the shipped image decides):
//
//   495 GuiPFXHookEvent                 Director -> GUI   start a hook   (EffectsArbitrator::StartHook
//                                        @0x8250B618 reads the GUID at +0, the six maxima at
//                                        +4..+27, the name at +28; 64 bytes)
//   496 GuiPFXHookStopEvent             Director -> GUI   stop a hook    (GUID +0, name +4; 40 bytes)
//   497 GuiEvent<497>                   Director -> GUI   stop the menu hook (no payload)
//   498 GuiPFXStartBackgroundHookEvent  Director -> GUI   (GUID +0, name +4, maximum weight +40; 44 bytes)
//   499 GuiPFXStopBackgroundHookEvent   Director -> GUI   (GUID +0, name +4; 40 bytes)
//   500 GuiEvent<500>                   Director -> GUI   "enumerate your hooks" (no payload)
//   501 GuiPFXHookEnumeration           GUI -> Director   the reply: hook count + one name pointer
//                                        per hook (the PFXHook records start with their name,
//                                        so the console stores the hook pointers themselves)
//
// All are posted by BrnGameModule::BridgeDirectorToGui @0x823DD5C0 out of the director
// camera's CameraEffects requests, except 501 which EffectsArbitrator::EventUpdate posts
// back and BridgeGuiToDirector hands to EffectInterface::Update.
// =============================================================================
namespace BrnGui
{
    typedef char HookNameString[KI_MAX_PFX_ID_LENGTH + 1];   // BrnGuiPFXHooks.h:37 -- 33 bytes

    class GuiPFXHookEvent : public CgsModule::Event
    {
    public:
        s32 GetEventType() const { return 495; }
        u32            muGuid;                        // :5966  +0x00
        f32            mfMaximumBloomWeight;          // :5968  +0x04
        f32            mfMaximumVignetteWeight;       // :5969  +0x08
        f32            mfMaximumBlurWeight;           // :5970  +0x0C
        f32            mfMaximumDepthOfFieldWeight;   // :5971  +0x10
        f32            mfMaximum2DTintWeight;         // :5972  +0x14
        f32            mfMaximum3DTintWeight;         // :5973  +0x18
        HookNameString macName;                       // :5967  +0x1C

        // DWARF BrnGuiEventTypeDefs.h:5977..:5982; ARTIST 0x823DD960..0x823DD974.
        void Construct()
        {
            mfMaximumBloomWeight        = 1.0f;
            mfMaximumVignetteWeight     = 1.0f;
            mfMaximumBlurWeight         = 1.0f;
            mfMaximumDepthOfFieldWeight = 1.0f;
            mfMaximum2DTintWeight       = 1.0f;
            mfMaximum3DTintWeight       = 1.0f;
        }

        u8             maPad3D[3];
    };

    class GuiPFXHookStopEvent : public CgsModule::Event
    {
    public:
        s32 GetEventType() const { return 496; }
        u32            muGuid;                        // :6012  +0x00
        HookNameString macName;                       // :6013  +0x04
        u8             maPad25[3];
    };

    struct GuiPFXStopMenuHookEvent : public CgsGui::GuiEvent<497> {};

    class GuiPFXStartBackgroundHookEvent : public CgsModule::Event
    {
    public:
        s32 GetEventType() const { return 498; }
        u32            muGuid;                        // :5989  +0x00
        HookNameString macName;                       // :5990  +0x04
        u8             maPad25[3];
        f32            mfMaximumWeight;               // :5991  +0x28
    };

    class GuiPFXStopBackgroundHookEvent : public CgsModule::Event
    {
    public:
        s32 GetEventType() const { return 499; }
        u32            muGuid;                        // :5997  +0x00
        HookNameString macName;                       // :5998  +0x04
        u8             maPad25[3];
    };

    struct GuiPFXHookEnumerationRequest : public CgsGui::GuiEvent<500> {};

    // Original commands are their complete payload objects. Flatten the
    // original empty GuiEvent base; no synthetic GUI prefix occupies storage.
    CGS_STATIC_ASSERT((sizeof(GuiPFXHookEvent) == 64 &&
                  offsetof(GuiPFXHookEvent, muGuid) == 0 &&
                  offsetof(GuiPFXHookEvent, mfMaximumBloomWeight) == 4 &&
                  offsetof(GuiPFXHookEvent, macName) == 28), "PFX495 native record");
    CGS_STATIC_ASSERT((sizeof(GuiPFXHookStopEvent) == 40 &&
                  offsetof(GuiPFXHookStopEvent, macName) == 4), "PFX496 native record");
    CGS_STATIC_ASSERT((sizeof(GuiPFXStartBackgroundHookEvent) == 44 &&
                  offsetof(GuiPFXStartBackgroundHookEvent, mfMaximumWeight) == 40),
                  "PFX498 native record");
    CGS_STATIC_ASSERT((sizeof(GuiPFXStopBackgroundHookEvent) == 40 &&
                  offsetof(GuiPFXStopBackgroundHookEvent, macName) == 4),
                  "PFX499 native record");
    CGS_STATIC_ASSERT((sizeof(GuiPFXStopMenuHookEvent) == 1 &&
                  sizeof(GuiPFXHookEnumerationRequest) == 1), "PFX command tags");

    // ARTIST8250C4E8 publishes404 bytes: count followed by100 pointers,
    // with no in-payload GUI header. Host pointer alignment/width is native.
    struct GuiPFXHookEnumeration : public CgsModule::Event
    {
        s32         miHookNameCount;                  // :6048
        const char* mapHookNames[100];                // :6049
        s32 GetEventType() const { return 501; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiPFXHookEnumeration) == 101 * sizeof(const char*)),
                  "PFX enumeration is count plus100 native pointers");
}

#endif
