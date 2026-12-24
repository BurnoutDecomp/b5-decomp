#pragma once

#include "GameShared/GameClasses/Gui/View/CustomRenderer/CgsCustomRenderer.h"
#include "rw/core/base/detail/hosttype.h"   // rw::RGBA

namespace BrnGui
{
    // ARTIST behavior and DecFIGS BrnBlackBarRenderer.h declaration shape.
    class BlackBarRenderer : public CgsGui::CustomRenderComponentInterface
    {
    public:
        void Construct() ;
        void RecvEvent(const CgsModule::Event* lpEvent, s32 liEventType) ;
        CgsID GetID() const ;
        s32 GetNumTextures() const  { return 1; } // ARTIST vtable820CEB08 +28 ->82C296C8.

    private:
        void RenderComponent(CgsGui::ImRendererSet* lpRendererSet) ;

        static rw::RGBA K_BLACK_BAR_COLOUR;   // DWARF BrnBlackBarRenderer.cpp:23, ARTIST 0x82F25BAC

        f32 mfBarHeight;
        bool mbStartedGame;
    };
}
