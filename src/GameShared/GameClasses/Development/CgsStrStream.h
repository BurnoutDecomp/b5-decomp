#pragma once

#include "types.hpp"
#include "rw/core/stdc/stdc.h"
// rwcore before rwmath (<rw/core/libcore.h> then <rw/math/libmath.h>); the tree has no CgsCore.h, so this first-parsed header
// stands in for it. It holds rw::BASERESOURCE_BASERESOURCETYPENAMES (DWARF resourcetarget.h:55), emitted ahead of the rwmath
// constants (ARTIST 0x820DE370..0x820DE380, SMALL_FLOAT at 0x820DE388).
#include "rw/rwcore_structs.h"
#include "SDKs/EATech/include/rw/math/vpu/vector4.h"
#include "rw/math/vpu/types.h"   // rw::math::vpu::Matrix44Affine (operator<<(Matrix44Affine), DWARF CgsStrStream.h:1119)

// CgsDev::StrStreamBase - the engine's formatting text stream. Values are streamed in with
// operator<<; the scalar/format overloads render the value into a temp buffer (printf-style,
// via the KAC_* formats) and forward it to the virtual char* sink, which each concrete stream
// implements (StrStream -> a fixed char buffer; the debug-log stream -> debug output). The
// current PrintMode controls integer formatting (decimal / hex / hex-once). Reconstructed from
// the DecFIGS DWARF (Development/CgsStrStream.h/.cpp); the X360 lays Reset and Append at vtable+0 and vtable+4 and
// the call sites do `stream << "text" << value`.
// DWARF CgsStrStream.cpp declares only AppendFormat (:91) and Matches (:68): every operator<<
// and both Append64Int helpers are defined in this header (h:519-693, h:812/:844).
namespace CgsDev
{
    enum PrintMode
    {
        E_PRINTMODE_DECIMAL = 0,
        E_PRINTMODE_HEX     = 1,
        E_PRINTMODE_HEXONCE = 2,
    };

    struct StrStreamBase
    {
        StrStreamBase() { StrStreamBase::Reset(); }
        virtual void Reset();

        // Text insertion replaces null with <NULLSTRING> and calls the virtual Append sink.
        StrStreamBase& operator<<(const char* lpcText)
        {
            if (lpcText)
                Append(lpcText);
            else
                Append("<NULLSTRING>");
            return *this;
        }

        // DWARF CgsStrStream.h:708: operator<<(Vector2). ARTIST's out-of-line copy is 0x82449768.
        StrStreamBase& operator<<(rw::math::vpu::Vector2::InParam lVec)
        {
            const f32 lfX = lVec.GetX();
            const f32 lfY = lVec.GetY();
            AppendFormat(KAC_VECTOR2, lfX, lfY);
            return *this;
        }

        StrStreamBase& operator<<(rw::math::vpu::Vector4::InParam lVec)
        {
            const f32 lfX = lVec.X();
            const f32 lfY = lVec.Y();
            const f32 lfZ = lVec.Z();
            const f32 lfW = lVec.W();
            AppendFormat(KAC_VECTOR4, lfX, lfY, lfZ, lfW);
            return *this;
        }

        // DWARF CgsStrStream.h:718: operator<<(Vector3), the vector passed by value. ARTIST keeps one
        // out-of-line copy (0x82203F70, which spills the register and hands the three components to
        // AppendFormat as doubles) and BrnNetworkPlayer's update-message logs call it.
        StrStreamBase& operator<<(rw::math::vpu::Vector3::InParam lVec)
        {
            // DWARF CgsStrStream.h:720-722 declares the three float32_t components.
            const f32 lfX = lVec.X();
            const f32 lfY = lVec.Y();
            const f32 lfZ = lVec.Z();
            AppendFormat(KAC_VECTOR3, lfX, lfY, lfZ);
            return *this;
        }

        // DWARF CgsStrStream.h:1119 (declared at StrStreamBase, body at h:759..:776 in the _compile dump):
        // operator<<(const Matrix44Affine& lMat), the _compile entry's parameter (a by-value one makes PropInstance::SetTransform\r\n        // copy the matrix where ARTIST passes its own address, 0x825DE588), with the sixteen float32_t locals lf00..lf33 (h:761-776).
        // ARTIST keeps one out-of-line copy, 0x821F0FC0 (the matrix by address in r4): it spills each row
        // to the stack, reads the three lanes of each row, and hands AppendFormat KAC_MATRIX44 (pointer
        // 0x82F31970) with the sixteen values as doubles; the fourth column is the constants 0.0
        // (0x82001CA8, rows 0..2) and 1.0 (0x82001CA0, row 3), which is what an affine matrix's
        // implicit (0, 0, 0, 1) column prints.
        StrStreamBase& operator<<(rw::math::vpu::Matrix44Affine::InParam lMat)
        {
            const f32 lf00 = lMat.GetElem(0, 0);
            const f32 lf01 = lMat.GetElem(0, 1);
            const f32 lf02 = lMat.GetElem(0, 2);
            const f32 lf03 = 0.0f;
            const f32 lf10 = lMat.GetElem(1, 0);
            const f32 lf11 = lMat.GetElem(1, 1);
            const f32 lf12 = lMat.GetElem(1, 2);
            const f32 lf13 = 0.0f;
            const f32 lf20 = lMat.GetElem(2, 0);
            const f32 lf21 = lMat.GetElem(2, 1);
            const f32 lf22 = lMat.GetElem(2, 2);
            const f32 lf23 = 0.0f;
            const f32 lf30 = lMat.GetElem(3, 0);
            const f32 lf31 = lMat.GetElem(3, 1);
            const f32 lf32 = lMat.GetElem(3, 2);
            const f32 lf33 = 1.0f;
            AppendFormat(KAC_MATRIX44, lf00, lf01, lf02, lf03, lf10, lf11, lf12, lf13,
                         lf20, lf21, lf22, lf23, lf30, lf31, lf32, lf33);
            return *this;
        }

        // DWARF CgsStrStream.h:617. ARTIST inlines it (ProgressionDebugComponent::DrawTextWithOffsets 0x8235A238..0x8235A250:
        // KAC_CHAR at 0x82F31954, the character sign-extended).
        StrStreamBase& operator<<(char lcChar)
        {
            AppendFormat(KAC_CHAR, lcChar);
            return *this;
        }

        // Formatting overloads (render then forward to the sink).
        // DWARF CgsStrStream.h:534 / :559: both are defined in the header. ARTIST holds out-of-line
        // copies (s32 0x821F0E50, u32 0x821F0EC8) that most sites call, and inlines them inside loops
        // (e.g. OutputQueueContents 0x82230CC8: a call before its loop, four inline copies in it): the
        // XDK's own decision for a plain inline member under the original if-form asserts (D12).
        StrStreamBase& operator<<(s32 liInt)
        {
            switch (meCurrentPrintMode)
            {
            case E_PRINTMODE_DECIMAL:
                AppendFormat(KAC_INTEGER, liInt);
                break;
            case E_PRINTMODE_HEXONCE:
            case E_PRINTMODE_HEX:
                AppendFormat(KAC_HEX, liInt);
                meCurrentPrintMode = meCurrentPrintMode == E_PRINTMODE_HEXONCE ? E_PRINTMODE_DECIMAL : meCurrentPrintMode;
                break;
            }
            return *this;
        }
        StrStreamBase& operator<<(u32 liUInt)
        {
            switch (meCurrentPrintMode)
            {
            case E_PRINTMODE_DECIMAL:
                AppendFormat(KAC_UNSIGNED, liUInt);
                break;
            case E_PRINTMODE_HEXONCE:
            case E_PRINTMODE_HEX:
                AppendFormat(KAC_HEX, liUInt);
                meCurrentPrintMode = meCurrentPrintMode == E_PRINTMODE_HEXONCE ? E_PRINTMODE_DECIMAL : meCurrentPrintMode;
                break;
            }
            return *this;
        }
        // DWARF CgsStrStream.h:584, union UFloatInt (h:598-600) / lFloatInt (h:602) in the hex arm.
        // ARTIST 0x821F0F40: KAC_FLOAT with the value promoted for the vararg call (stfd/ld r5),
        // KAC_HEX with the float's bits read back through the stack union (stfs/lwz r5).
        StrStreamBase& operator<<(f32 lfReal)
        {
            switch (meCurrentPrintMode)
            {
            case E_PRINTMODE_DECIMAL:
                AppendFormat(KAC_FLOAT, lfReal);
                break;
            case E_PRINTMODE_HEXONCE:
            case E_PRINTMODE_HEX:
                {
                    union UFloatInt
                    {
                        f32 mfReal;
                        s32 miInt;
                    };
                    UFloatInt lFloatInt;
                    lFloatInt.mfReal = lfReal;
                    AppendFormat(KAC_HEX, lFloatInt.miInt);
                    meCurrentPrintMode = meCurrentPrintMode == E_PRINTMODE_HEXONCE ? E_PRINTMODE_DECIMAL : meCurrentPrintMode;
                }
                break;
            }
            return *this;
        }
        // DWARF CgsStrStream.h:625, local leSavedPrintMode (h:627).
        StrStreamBase& operator<<(void* lpPointer)
        {
            const PrintMode leSavedPrintMode = meCurrentPrintMode;
            *this << E_PRINTMODE_HEX << reinterpret_cast<u32>(lpPointer) << leSavedPrintMode;
            return *this;
        }
        // DWARF CgsStrStream.h:635: defined in the header. ARTIST has no out-of-line copy and
        // stores the mode straight into meCurrentPrintMode at each site (e.g. RaceCarStreamer::
        // OnResourceUnloading 0x822A18F4 `stw r11,4(r31)`).
        StrStreamBase& operator<<(PrintMode lePrintMode)
        {
            meCurrentPrintMode = lePrintMode;
            return *this;
        }
        // The signed twin is ARTIST's (copy 0x828E0518, its hexadecimal arm calls the signed Append64IntHex 0x828D6030); DWARF
        // has the unsigned one alone.
        StrStreamBase& operator<<(s64 li64Int)
        {
            switch (meCurrentPrintMode)
            {
            case E_PRINTMODE_DECIMAL:
                Append64IntDecimal(li64Int);
                break;
            case E_PRINTMODE_HEXONCE:
            case E_PRINTMODE_HEX:
                Append64IntHex(li64Int);
                meCurrentPrintMode = meCurrentPrintMode == E_PRINTMODE_HEXONCE ? E_PRINTMODE_DECIMAL : meCurrentPrintMode;
                break;
            }
            return *this;
        }
        // DWARF CgsStrStream.h:668 (ARTIST copy 0x82203EE8: Append64IntDecimal inline, Append64IntHex
        // called at 0x821F1138).
        StrStreamBase& operator<<(u64 lu64Int)
        {
            switch (meCurrentPrintMode)
            {
            case E_PRINTMODE_DECIMAL:
                Append64IntDecimal(lu64Int);
                break;
            case E_PRINTMODE_HEXONCE:
            case E_PRINTMODE_HEX:
                Append64IntHex(lu64Int);
                meCurrentPrintMode = meCurrentPrintMode == E_PRINTMODE_HEXONCE ? E_PRINTMODE_DECIMAL : meCurrentPrintMode;
                break;
            }
            return *this;
        }
        // DWARF CgsStrStream.h:693. PS3 0x33823C hands KAC_TRUE / KAC_FALSE straight to the virtual
        // Append (vtable+4), without operator<<(const char*)'s null check.
        StrStreamBase& operator<<(bool lbValue)
        {
            if (lbValue)
                Append(KAC_TRUE);
            else
                Append(KAC_FALSE);
            return *this;
        }

        // 0x82817720 - render a printf-style format into a 256-byte stack buffer and forward the
        // result to the virtual char* sink (the X360 StrStreamBase::AppendFormat). The X360 asserts
        // the formatted length did not exceed the buffer (CgsStringUtils.h copy guard); we keep that
        // bounds intent with the CGS_ASSERT machinery. The vararg pass-through forwards to vsnprintf.
        void AppendFormat(const char* lpcFormat, ...);

    protected:
        explicit StrStreamBase(PrintMode leMode) : meCurrentPrintMode(leMode) {}
        virtual void Append(const char* lpcText) = 0;

        // DWARF CgsStrStream.h:812, local lacNumber[22] (h:822).
        void Append64IntDecimal(u64 lu64Int)
        {
            char lacNumber[22];
            rw::core::stdc::ConvertI64ToA(static_cast<s64>(lu64Int), lacNumber, 10);
            Append(lacNumber);
        }
        // DWARF CgsStrStream.h:844, locals lA / lB (h:847/:848); ARTIST copy 0x821F1138.
        void Append64IntHex(u64 lu64Int)
        {
            const u32 lA = static_cast<u32>(lu64Int >> 32);
            const u32 lB = static_cast<u32>(lu64Int);
            AppendFormat(KAC_PADDED_HEX, lA);
            AppendFormat(KAC_PADDED_HEX_NO_PREFIX, lB);
        }

        // ARTIST 0x828D6030: the signed halves (sradi 0x828D604C, extsw 0x828D6064); names from the unsigned body.
        void Append64IntHex(s64 li64Int)
        {
            const s32 lA = static_cast<s32>(li64Int >> 32);
            const s32 lB = static_cast<s32>(li64Int);
            AppendFormat(KAC_PADDED_HEX, lA);
            AppendFormat(KAC_PADDED_HEX_NO_PREFIX, lB);
        }

        PrintMode meCurrentPrintMode;   // DWARF CgsStrStream.h:159

    private:
        // DWARF CgsStrStream.h:163-179; ARTIST .data 0x82F3193C..0x82F31974 in this order.
        static const char* KAC_INTEGER;
        static const char* KAC_UNSIGNED;
        static const char* KAC_HEX;
        static const char* KAC_PADDED_HEX;
        static const char* KAC_PADDED_HEX_NO_PREFIX;
        static const char* KAC_FLOAT;
        static const char* KAC_CHAR;
        static const char* KAC_TRUE;
        static const char* KAC_FALSE;
        static const char* KAC_VECTOR2;
        static const char* KAC_VECTOR3;
        static const char* KAC_VECTOR4;
        static const char* KAC_MATRIX33;
        static const char* KAC_MATRIX44;
        static const char* KAC_LF;
        static const s32 KI_FORMAT_BUFFER_SIZE;
    };

    // CgsDev::StrStream - a StrStreamBase that appends into a caller-supplied fixed char buffer
    // (used to build assert/log messages on the stack).
    struct StrStream : public StrStreamBase
    {
        // DWARF CgsStrStream.h:455; PS3 line table :457 / :458 / :460: the two members, then the terminator through the member.
        // Written through the parameter instead, the terminator changes the operand order of later adds in the function
        // (DrawTextWithOffsets 0x8235A2C4, ModelResourceType::FixUp 0x828A8658).
        StrStream(char* lpcBuffer, s32 liBufferSize)
        {
            mpcCharBuffer = lpcBuffer;
            miBufferSize = liBufferSize;

            mpcCharBuffer[0] = '\0';
        }

        // ARTIST's inline assert setup constructs the stream directly in decimal mode.
        StrStream(char* lpcBuffer, s32 liBufferSize, PrintMode leMode)
            : StrStreamBase(leMode)
        {
            mpcCharBuffer = lpcBuffer;
            miBufferSize = liBufferSize;

            mpcCharBuffer[0] = '\0';
        }

        char* GetBuffer() { return mpcCharBuffer; }

        // 0x82815E68 - clear the caller-supplied buffer back to the empty string and reset the
        // formatting mode to decimal (X360 CgsDev::StrStream::Reset: `*(this+4)=0` resets
        // meCurrentPrintMode, `*(this+8)` is the buffer whose first byte is zeroed). Called between
        // successive label builds in the debug HUD. Defined in CgsStrStream.cpp (DWARF
        // CgsStrStream.cpp:129): ARTIST calls it out of line (MomentController::UpdateAllMoments
        // 0x82239E94).
        virtual void Reset();

    protected:
        // 0x82815E80 - the buffer sink: append text to mpcCharBuffer without overflowing it (X360
        // CgsDev::StrStream::Append - walk to the NUL then strncat with the remaining room
        // miBufferSize - used). operator<<(const char*) forwards here; exposed by name because the
        // X360 streams the assert/HUD label text through this method.
        virtual void Append(const char* lpcText);


    private:
        char* mpcCharBuffer;
        s32   miBufferSize;
    };

    // CgsDev::SimpleStrStream - a StrStreamBase that owns an INLINE fixed char buffer (256 bytes),
    // used to build short debug strings on the stack/in a member without a caller-supplied buffer
    // (e.g. BrnGameState::StuntManagerDebugComponent::maStrStreams[3], BrnAI::BuzzBy::DrawBuzzTimer).
    // Distinct vtable from StrStreamBase (X360 off_82014B00) - it overrides the char* sink to append
    // into macCharBuffer. Object size = 264B (0x108): StrStreamBase (vtable@0 + meCurrentPrintMode@4 = 8B) +
    // macCharBuffer[256]@+0x08, matching the X360 ctor stride. KI_BUFFER_SIZE / accessors + the
    // scalar overloads (int32_t @969, float32_t @1025) are from DWARF CgsStrStream.h.
    struct SimpleStrStream : public StrStreamBase
    {
        SimpleStrStream();

        StrStreamBase& operator<<(const char* lpcText);
        StrStreamBase& operator<<(s32 liValue);
        StrStreamBase& operator<<(u32 luValue);
        StrStreamBase& operator<<(f32 lfValue);
        StrStreamBase& operator<<(bool lbValue);

        char* GetBuffer() { return macCharBuffer; }

        // 0x82815EB8 - clear the inline buffer to the empty string and reset the formatting mode
        // to decimal. Defined in CgsStrStream.cpp (its DWARF home; ARTIST's debug callers call it,
        // e.g. BrnAI::BuzzBy::DrawBuzzTimer 0x82766E54). Called between the three score cells of
        // each debug-HUD table row.
        virtual void Reset();

    protected:
        virtual void Append(const char* lpcText);

    private:
        static const char* KAC_SIMPLE_FLOAT;      // DWARF CgsStrStream.h:299
        static const char* KAC_SIMPLE_VECTOR2;    // :300
        static const char* KAC_SIMPLE_VECTOR3;    // :301
        static const char* KAC_SIMPLE_VECTOR4;    // :302
        static const char* KAC_SIMPLE_MATRIX33;   // :303
        static const char* KAC_SIMPLE_MATRIX44;   // :304
        static const s32 KI_BUFFER_SIZE = 256;   // DWARF CgsStrStream.h:306
        char macCharBuffer[KI_BUFFER_SIZE];
    };

    // DWARF CgsStrStream.h:487, header-inline: ARTIST inlines it in its debug callers (the base's
    // vtable store and Reset call, then SimpleStrStream's vtable and its Reset's two stores:
    // BrnAI::BuzzBy::DrawBuzzTimer 0x82766E18..0x82766E48); out-of-line copy 0x8229F610.
    inline SimpleStrStream::SimpleStrStream()
    {
        macCharBuffer[0] = '\0';
        meCurrentPrintMode = E_PRINTMODE_DECIMAL;
    }

    // DWARF CgsStrStream.h:962, header-inline (out-of-line copy 0x8229F6C8): the base's null check
    // and virtual Append.
    inline StrStreamBase& SimpleStrStream::operator<<(const char* lpcText)
    {
        return StrStreamBase::operator<<(lpcText);
    }

    // DWARF CgsStrStream.h:969, header-inline (ARTIST has no out-of-line copy; BuzzBy::DrawBuzzTimer
    // 0x82766E80 calls the base's operator<<(s32) 0x821F0E50 directly).
    inline StrStreamBase& SimpleStrStream::operator<<(s32 liValue)
    {
        return StrStreamBase::operator<<(liValue);
    }

    // DWARF CgsStrStream.h:976, header-inline: RouteMapDebugComponent::DrawDeadEndsInMap 0x8278D63C..0x8278D66C.
    inline StrStreamBase& SimpleStrStream::operator<<(u32 luValue)
    {
        return StrStreamBase::operator<<(luValue);
    }

    // DWARF CgsStrStream.h:1025, header-inline (no ARTIST out-of-line copy): two decimals in decimal mode, the base's
    // formatting otherwise (AIDebugComponent::DrawAIStatesOnCar 0x8277EE80..0x8277EEB0).
    inline StrStreamBase& SimpleStrStream::operator<<(f32 lfValue)
    {
        if (meCurrentPrintMode == E_PRINTMODE_DECIMAL)
        {
            AppendFormat(KAC_SIMPLE_FLOAT, lfValue);
        }
        else
        {
            StrStreamBase::operator<<(lfValue);
        }

        return *this;
    }

    // DWARF `SimpleStrStream::operator<<(bool)` (BrnWorldAIUnity), header-inline: DrawAIStatesOnCar 0x8277F0E8..0x8277F118.
    inline StrStreamBase& SimpleStrStream::operator<<(bool lbValue)
    {
        return StrStreamBase::operator<<(lbValue);
    }
}
