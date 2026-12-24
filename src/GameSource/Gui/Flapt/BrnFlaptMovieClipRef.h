#ifndef BRN_FLAPT_MOVIE_CLIP_REF_H
#define BRN_FLAPT_MOVIE_CLIP_REF_H

#include "types.hpp"
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "rw/math/vpu/vector2_operation.h"
#include "BrnCommonTypes.h"   // Vector2, Vector4, VecFloat (the transform accessors take these by value)

// ============================================================================
// GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h
//
// BrnFlapt::MovieClipRef -- a lightweight, returned-by-value handle onto a live
// MovieClipInstance plus the Im2dTransform that positions it. Reconstructed from
// BURNOUT_X360_ARTIST.XEX; member names/types/shape taken from the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h) and
// gated on the X360 ledger.
//
// Layout (two pointers, proven by every X360 accessor: `lwz 0(this)` reads
// mpMovieClipInst, `lwz 4(this)` reads mpTransform):
//   +0x00  mpMovieClipInst : the referenced live MovieClipInstance
//   +0x04  mpTransform     : its Im2dTransform (null for a root clip; the
//                            transform-mutating accessors assert it non-null)
//
// This is the single declaration home for the type so the various MovieClipRef
// TUs share one definition (no ODR fork).
//
// The navigation, lookup and playback forwarders are in BrnFlaptMovieClipRef.cpp; the transform accessors are inline here.
// ============================================================================

#ifndef CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE
#define CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipRef.h"   // 0x8204D3A0
#endif

namespace BrnFlapt
{
    // Used by-pointer only below; real declarations live in their home headers
    // (BrnFlaptMovieClipInstance.h, BrnFlaptTextFieldRef.h, CgsGuiShared).
    struct MovieClipInstance;
    struct TextFieldRef;
    struct TriggerParameters;

    struct MovieClipRef
    {
        // ---- validity ------------------------------------------------------
        // ADDITIVE GROW (BrnGui::BaseOverlayState::SetupOverlayComponents
        // @0x824B18B8, which inlines both: the `lwz 0(ref)` null-check behind the
        // "true == lpTransitionMovieClipRef->IsValid( )" assert text, and the
        // paired zero stores of BaseOverlayState's reset path; DWARF declares both
        // on MovieClipRef -- BrnFlaptMovieClipRef.h:15). A ref is valid when it
        // points at a live instance; SetInvalid clears both handles.
        // DWARF BrnFlaptMovieClipRef.h:61: header-inline (the finders inline it); its null assert is ARTIST's
        // line 217 of this header under the baked absolute path (FindChildMovieClip 0x8246B9FC).
        void Construct(BrnFlapt::MovieClipInstance* lpMovieClipInst, CgsGraphics::Im2dTransform* lpTransform)
        {
            CGS_ASSERT_AT(lpMovieClipInst != 0, "lpMovieClipInst", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flapt\\BrnFlaptMovieClipRef.h", 217);
            mpMovieClipInst = lpMovieClipInst;
            mpTransform = lpTransform;
        }
        bool IsValid() const   { return NULL != mpMovieClipInst; }

        // DWARF BrnFlaptMovieClipRef.h:99 (header-inline): the clip's current frame, one-based. ARTIST inlines it
        // into BoostMessageSlot::Update as `lhz 0x28(clip); addi 1` (0x82420F08) with no null assert.
        s32 GetCurrentFrameOneBased() const { return mpMovieClipInst->GetCurrentFrame() + 1; }
        void SetInvalid()      { mpMovieClipInst = NULL; mpTransform = NULL; }

        // ---- named-child lookups -------------------------------------------
        // FindChildMovieClip @ 0x8246C740 : hash lpcName, forward to the
        // instance, which writes the located child's MovieClipRef into lpOutRef
        // (sret modeled, per the module house style, as a written-into buffer).
        void ResetTimeline()
        {
            CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipRef.h", 272);
            mpMovieClipInst->ResetTimeline();
        }
        MovieClipRef FindChildMovieClip(const char* lpcName) const;

        // FindChildMovieClipOnFrame @ 0x8246C8B0 : as above, restricted to the
        // children present on the instance's current frame.
        MovieClipRef FindChildMovieClipOnFrame(const char* lpcName) const;

        // FindChildTextField @ 0x8246C7F8 returns the named child text-field handle.
        TextFieldRef FindChildTextField(const char* lpcName) const;

        // TryFindChildComponentRecursively @ 0x8246C968 : depth-first search for
        // a named component; on a hit writes lpOutMovieClipRef and returns true.
        bool TryFindChildComponentRecursively(const char* lpcName,
                                              MovieClipRef* lpOutMovieClipRef) const;

        // GetParent @ 0x8246CA40 : return a MovieClipRef onto the parent clip
        // (by value into lpOutRef).
        MovieClipRef GetParent() const;

        // ---- visibility ----------------------------------------------------
        // SetVisible @ 0x8246CA80 : set/clear the referenced clip instance's
        // visible flag (bit 0x02 of its flags byte) and return this Ref. Bodied
        // in BrnFlaptMovieClipInstance.cpp.
        MovieClipRef* SetVisible(bool lbVisible);

        // ---- timeline playback ---------------------------------------------
        // GotoAndPlayLabel @ 0x8246F388 : jump to a pre-hashed label and play.
        void GotoAndPlayLabel(u32 luLabelHash, const char* lpcDEBUGName) const;

        // GotoAndPlayLabel @ 0x8246F3E8 : hash lpcLabel, jump to it and play (the
        // string-keyed counterpart to the hash form above; bodied in its own sibling
        // TU). Used by FlaptAnimatorComponent::Run to play each controlled clip.
        void GotoAndPlayLabel(const char* lpcLabel) const;

        // GotoAndStopLabel @ 0x8246F498 : hash lpcLabel, jump to it and stop.
        void GotoAndStopLabel(const char* lpcLabel) const;

        // ---- trigger callbacks ---------------------------------------------
        // SetFrameTriggerCallback @ 0x8246CAB8 : install a per-frame callback.
        // lpCallback is MovieClipInstance::FrameTriggerCallback (void(*)(void*,
        // u16)); modeled as void* here to avoid pulling the instance header into
        // this widely-included declaration home -- the .cpp forwards the typed
        // pointer through.
        void SetFrameTriggerCallback(void* lpCallback, void* lpUserData) const;

        // GetTriggerParameters @ 0x8246CAB0 : the referenced clip's current
        // trigger parameters (tail-call forward to the instance).
        const TriggerParameters* GetTriggerParameters();

        // ---- transform accessors -------------------------------------------
        // Header-inline: the PS3 build expands every one, ARTIST's copies sit in the GUI component unity (0x8240E588..0x82428518) and
        // 0x827DD618, and their asserts name this header.

        // ARTIST 0x8241DFC0.
        void SetPosition(const rw::math::vpu::Vector2 lPosition)
        {
            CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 288);
            CGS_ASSERT_STREAM_AT(mpTransform != 0, "NULL transform ptr in MovieClipRef; probably trying to access transform on a root movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 289);
            mpTransform->mOriginXYZ.Set(lPosition.GetX(), lPosition.GetY(),
                                        rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero());
        }

        // ARTIST 0x8241E228.
        void SetPositionY(const VecFloat lPositionY)
        {
            CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 343);
            CGS_ASSERT_STREAM_AT(mpTransform != 0, "NULL transform ptr in MovieClipRef; probably trying to access transform on a root movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 344);
            mpTransform->mOriginXYZ.Set(VecFloat(mpTransform->mOriginXYZ.GetX()), lPositionY,
                                        rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero());
        }

        // ARTIST 0x8241E0D0: a flat colour. Both alpha lanes are kept.
        void SetColour(const rw::math::vpu::Vector4 lv4RGBAColour)
        {
            CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 304);
            CGS_ASSERT_AT(mpTransform != 0, "mpTransform", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 305);
            mpTransform->mColourScale.SetX(VecFloat(0.0f));
            mpTransform->mColourScale.SetY(VecFloat(0.0f));
            mpTransform->mColourScale.SetZ(VecFloat(0.0f));
            mpTransform->mColourShift.SetX(lv4RGBAColour.GetX());
            mpTransform->mColourShift.SetY(lv4RGBAColour.GetY());
            mpTransform->mColourShift.SetZ(lv4RGBAColour.GetZ());
        }

        // ARTIST 0x8241E340.
        rw::math::vpu::Vector2 GetPosition() const
        {
            CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 358);
            CGS_ASSERT_STREAM_AT(mpTransform != 0, "NULL transform ptr in MovieClipRef; probably trying to access transform on a root movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 359);
            rw::math::vpu::Vector2 lPosition(mpTransform->mOriginXYZ.GetX(), mpTransform->mOriginXYZ.GetY());
            return lPosition;
        }

        // ARTIST 0x827DD618: right = (cos, sin), up = (-sin, cos).
        void SetRotation(const f32 lfRotation)
        {
            CGS_ASSERT_AT(mpMovieClipInst != 0, "NULL != mpMovieClipInst", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flapt\\BrnFlaptMovieClipRef.h", 497);
            CGS_ASSERT_STREAM_AT(mpTransform != 0, "NULL transform ptr in MovieClipRef; probably trying to access transform on a root movieclip", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flapt\\BrnFlaptMovieClipRef.h", 498);
            f32 lfCosRotation = rw::math::vpu::Cos(VecFloat(lfRotation));
            f32 lfSinRotation = rw::math::vpu::Sin(VecFloat(lfRotation));
            mpTransform->mRightUp.Set(lfCosRotation, lfSinRotation, -lfSinRotation, lfCosRotation);
        }

        // ARTIST 0x82428518: both basis directions are normalised, then scaled.
        void SetSizeScale(const rw::math::vpu::Vector2 lv2NewSizeScale)
        {
            CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 434);
            CGS_ASSERT_STREAM_AT(mpTransform != 0, "NULL transform ptr in MovieClipRef; probably trying to access transform on a root movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 435);
            rw::math::vpu::Vector2 lXAxis(mpTransform->mRightUp.GetX(), mpTransform->mRightUp.GetY());
            rw::math::vpu::Vector2 lYAxis(mpTransform->mRightUp.GetZ(), mpTransform->mRightUp.GetW());
            lXAxis = rw::math::vpu::Normalize(lXAxis);
            lYAxis = rw::math::vpu::Normalize(lYAxis);
            lXAxis = lXAxis * VecFloat(lv2NewSizeScale.GetX());
            lYAxis = lYAxis * VecFloat(lv2NewSizeScale.GetY());
            mpTransform->mRightUp.Set(lXAxis.GetX(), lXAxis.GetY(), lYAxis.GetX(), lYAxis.GetY());
        }

        // ARTIST 0x8240E588.
        void SetColourScale(const rw::math::vpu::Vector4 lv4NewColourScale)
        {
            CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 394);
            CGS_ASSERT_STREAM_AT(mpTransform != 0, "NULL transform ptr in MovieClipRef; probably trying to access transform on a root movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPREF_H_FILE, 395);
            mpTransform->mColourScale = lv4NewColourScale;
        }

        BrnFlapt::MovieClipInstance* mpMovieClipInst;   // +0x00
        CgsGraphics::Im2dTransform*  mpTransform;       // +0x04
    };
}

#endif // BRN_FLAPT_MOVIE_CLIP_REF_H
