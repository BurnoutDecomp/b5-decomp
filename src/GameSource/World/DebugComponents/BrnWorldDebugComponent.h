#pragma once

#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"

namespace BrnDirector { namespace Camera { namespace Utils { struct DebugController; } } }
namespace BrnWorldIO { typedef BrnDirector::Camera::Utils::DebugController DebugController; }
struct WorldModule;   // global scope, DWARF BrnWorldModule.h:124

namespace CgsDev
{
    struct Debug2DImmediateRender;
    struct Debug3DImmediateRender;
}

namespace BrnWorld
{
    // Paradise's world-module development panel: graphics/ShaderLOD controls,
    // collision-world requests, the AI-player switch and the vehicle cannon HUD.
    // Declaration shape and member order are from the DecFIGS DWARF; behaviour is
    // reconstructed from the X360 ARTIST routines in BrnWorldDebugComponent.cpp.
    class WorldDebugComponent : public CgsDev::DebugComponent
    {
    public:
        WorldDebugComponent()
            {} // the base CgsDev::DebugComponent constructor is compiler-generated (DWARF h:61)

        void Construct(WorldModule* lpWorldModule);
        void Update(const BrnDirector::Camera::Utils::DebugController* lpDebugController);

        void RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay) ;
        void RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay) ;

        bool HaveDebugController() const { return mbHaveDebugController; }
        bool GetWantsDebugControllerFocus() const { return HaveDebugController(); }

        // [PC HARNESS, NOT X360] BRN_AI_DRIVES_PLAYER. On the console the debug menu flips
        // mbAIDrivesPlayer and the registered-variable callback AIDrivesPlayerChanged
        // @0x827B1FC0 applies it (maeCarControls[player] = 2, mbAIPlayerInvulnerable = false).
        // A harness run has no debug menu, so WorldModule::HarnessArmAIDrivesPlayer flips the
        // SAME member and runs the SAME callback through this entry. Nothing else calls it.
        void HarnessSetAIDrivesPlayer(bool lbEnabled);

    protected:
        const char* GetName() const ;
        bool IsSimple() const ;
        void OnActivate() ;
        void OnRegister() ;

    private:
        void DrawVehicleGun(CgsDev::Debug3DImmediateRender* lpDisplay) const;
        void DrawTarget(CgsDev::Debug3DImmediateRender* lpDisplay) const;
        void DrawInactiveMessage(CgsDev::Debug2DImmediateRender* lpDisplay) const;
        void DrawActiveMessage(CgsDev::Debug2DImmediateRender* lpDisplay) const;

        void PrimeGun();
        void UnPrimeGun();
        void FireGun();

        static void ClearStoredFile(void* lpThis);
        static void UnPrimeGunCallback(void* lpThis);
        static void PrimeGunCallback(void* lpThis);
        static void FireGunCallback(void* lpThis);
        static void TriggerCollWorldValidate(void* lpThis);
        static void TriggerCollWorldInvalidate(void* lpThis);
        static void AIDrivesPlayerChanged(void* lpValue, void* lpThis);

        WorldModule* mpWorldModule;
        bool mbShowTarget;
        bool mbHaveDebugController;
        bool mbVehicleGunIsPrimed;
        Vector3 mVehiclePosition;
        Vector3 mVehicleDirection;
        f32 mfVehicleVelocity;
        bool mbAIDrivesPlayer;

        // DWARF h:112-122: private class-static constants, defined in the .cpp (cpp:31-41).
        static const f32 KF_MPS_TO_MPH;
        static const f32 KF_MPH_TO_MPS;

        static const f32 KF_TEXT_POSITION_SCREEN_X;
        static const f32 KF_TEXT_POSITION_SCREEN_Y;
        static const f32 KF_TEXT_HEIGHT;
        static const f32 KF_TEXT_LINE_HEIGHT;

        static const f32 KF_VELOCITY_MIN;
        static const f32 KF_VELOCITY_MAX;
        static const f32 KF_VELOCITY_STEP;

        static const char KAC_INACTIVE_TEXT[2][255];
        static char KAC_ACTIVE_TEXT[5][255];
    };
}
