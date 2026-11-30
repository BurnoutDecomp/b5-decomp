#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"   // CgsDev::RGBA (packed u32 colour)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"               // CgsModule::Event (empty queued-event base)

// CgsDev::Internal debug-draw records - the byte-image event structs the CgsDev debug renderer
// queues into its VariableEventQueue<16384,16> and replays each frame. Each Draw* publisher fills
// one of these, then hands it to VariableEventQueue<16384,16>::AddEventSafe<CInEventDrawX>(&rec, id)
// which forwards sizeof(CInEventDrawX) as the record size; the dispatcher walks the queue and casts
// each event image back to its record type. All derive from the empty CgsModule::Event base (the
// queue's common event type), so the empty-base optimisation makes sizeof(record) == the packed
// field image the X360 stores - which is exactly the byte count each AddEventSafe instance bakes in.
//
// Layout (field names/order/types) is DWARF-authoritative from the DecFIGS header
// (references/DecFIGS/dwarfdump/.../Render/CgsDebugRenderCommon.h). sizeof of each record is
// cross-checked below against the size immediate (li r6) baked into that record's AddEventSafe
// instance in BURNOUT_X360_ARTIST.XEX (addresses noted per struct). f32 and RGBA are both 4 bytes,
// so the records are dense (no interior padding).

namespace CgsDev
{
    namespace Internal
    {
        // --- 2D (screen-space) records ---

        // AddEventSafe @ 0x82828418, size 0x10 (16). Text with the character bytes carried by a
        // preceding STRING event.
        struct CInEventDrawText2D : public CgsModule::Event
        {
            f32  mfX;
            f32  mfY;
            f32  mfSize;
            RGBA mColour;
        };

        // (No dedicated AddEventSafe instance in this <16384,16> queue's todo set; kept here as the
        // canonical home for the 2D line record used by DebugRender::Draw2DLine / Dispatch2D.)
        struct CInEventDrawLine2D : public CgsModule::Event
        {
            f32  mfX1;
            f32  mfY1;
            f32  mfX2;
            f32  mfY2;
            RGBA mColour;
        };

        // AddEventSafe @ 0x82828588, size 0x14 (20). Screen rect stored as origin + extent.
        struct CInEventDrawBox2D : public CgsModule::Event
        {
            f32  mfX;
            f32  mfY;
            f32  mfWidth;
            f32  mfHeight;
            RGBA mColour;
        };

        // Screen-space frame stored as origin + extent, exactly like the box record.
        struct CInEventDrawFrame2D : public CgsModule::Event
        {
            f32  mfX;
            f32  mfY;
            f32  mfWidth;
            f32  mfHeight;
            RGBA mColour;
        };

        // --- 3D (world-space) records ---

        // AddEventSafe @ 0x82828640, size 0x14 (20).
        struct CInEventDrawText : public CgsModule::Event
        {
            f32  mfX;
            f32  mfY;
            f32  mfZ;
            f32  mfSize;
            RGBA mColour;
        };

        // AddEventSafe @ 0x828286F8, size 0x1C (28).
        struct CInEventDrawLine : public CgsModule::Event
        {
            f32  mfX1;
            f32  mfY1;
            f32  mfZ1;
            f32  mfX2;
            f32  mfY2;
            f32  mfZ2;
            RGBA mColour;
        };

        struct CInEventDrawPoint : public CgsModule::Event
        {
            f32  mfX;
            f32  mfY;
            f32  mfZ;
            RGBA mColour;
        };

        // AddEventSafe @ 0x828287B0, size 0x34 (52). Four world-space corners.
        struct CInEventDrawQuad : public CgsModule::Event
        {
            f32  mfX1;
            f32  mfY1;
            f32  mfZ1;
            f32  mfX2;
            f32  mfY2;
            f32  mfZ2;
            f32  mfX3;
            f32  mfY3;
            f32  mfZ3;
            f32  mfX4;
            f32  mfY4;
            f32  mfZ4;
            RGBA mColour;
        };

        struct CInEventDrawAngle : public CgsModule::Event
        {
            f32  mfX;
            f32  mfY;
            f32  mfZ;
            f32  mfAngle;
            RGBA mColour;
        };

        // AddEventSafe @ 0x82828868, size 0x30 (48). Full basis (at/up/right) + position; no colour.
        struct CInEventDrawAxis : public CgsModule::Event
        {
            f32 mfAtX;
            f32 mfAtY;
            f32 mfAtZ;
            f32 mfUpX;
            f32 mfUpY;
            f32 mfUpZ;
            f32 mfRtX;
            f32 mfRtY;
            f32 mfRtZ;
            f32 mfPosX;
            f32 mfPosY;
            f32 mfPosZ;
        };

        // AddEventSafe @ 0x82828920, size 0x14 (20).
        struct CInEventDrawSphere : public CgsModule::Event
        {
            f32  mfX;
            f32  mfY;
            f32  mfZ;
            f32  mfRadius;
            RGBA mColour;
        };

        // AddEventSafe @ 0x828289D8, size 0x14 (20).
        struct CInEventDrawSolidSphere : public CgsModule::Event
        {
            f32  mfX;
            f32  mfY;
            f32  mfZ;
            f32  mfRadius;
            RGBA mColour;
        };

        struct CInEventDrawHollowSphere : public CgsModule::Event
        {
            f32  mfX;
            f32  mfY;
            f32  mfZ;
            f32  mfRadius;
            RGBA mColour;
        };

        // AddEventSafe @ 0x82828A90, size 0x20 (32). Position + facing direction + radius.
        struct CInEventDrawCircle : public CgsModule::Event
        {
            f32  mfPosX;
            f32  mfPosY;
            f32  mfPosZ;
            f32  mfDirX;
            f32  mfDirY;
            f32  mfDirZ;
            f32  mfRadius;
            RGBA mColour;
        };

        // AddEventSafe @ 0x82828B48, size 0x4C (76). Oriented box: position + at/up/right basis +
        // inf/sup corner offsets.
        struct CInEventDrawBox : public CgsModule::Event
        {
            f32  mfPosX;
            f32  mfPosY;
            f32  mfPosZ;
            f32  mfAtX;
            f32  mfAtY;
            f32  mfAtZ;
            f32  mfUpX;
            f32  mfUpY;
            f32  mfUpZ;
            f32  mfRtX;
            f32  mfRtY;
            f32  mfRtZ;
            f32  mfInfX;
            f32  mfInfY;
            f32  mfInfZ;
            f32  mfSupX;
            f32  mfSupY;
            f32  mfSupZ;
            RGBA mColour;
        };

        struct CInEventDrawBoxAA : public CgsModule::Event
        {
            f32  mfInfX;
            f32  mfInfY;
            f32  mfInfZ;
            f32  mfSupX;
            f32  mfSupY;
            f32  mfSupZ;
            RGBA mColour;
        };

        // AddEventSafe @ 0x82828C00, size 0x4C (76). Same layout as CInEventDrawBox (filled solid).
        struct CInEventDrawSolidBox : public CgsModule::Event
        {
            f32  mfPosX;
            f32  mfPosY;
            f32  mfPosZ;
            f32  mfAtX;
            f32  mfAtY;
            f32  mfAtZ;
            f32  mfUpX;
            f32  mfUpY;
            f32  mfUpZ;
            f32  mfRtX;
            f32  mfRtY;
            f32  mfRtZ;
            f32  mfInfX;
            f32  mfInfY;
            f32  mfInfZ;
            f32  mfSupX;
            f32  mfSupY;
            f32  mfSupZ;
            RGBA mColour;
        };

        struct CInEventDrawSolidBoxAA : public CgsModule::Event
        {
            f32  mfInfX;
            f32  mfInfY;
            f32  mfInfZ;
            f32  mfSupX;
            f32  mfSupY;
            f32  mfSupZ;
            RGBA mColour;
        };

        // AddEventSafe @ 0x82828CB8, size 0x1C (28). Two world-space endpoints.
        struct CInEventDrawArrow : public CgsModule::Event
        {
            f32  mfX1;
            f32  mfY1;
            f32  mfZ1;
            f32  mfX2;
            f32  mfY2;
            f32  mfZ2;
            RGBA mColour;
        };

        struct CInEventDrawSolidArrow : public CgsModule::Event
        {
            f32  mfX1;
            f32  mfY1;
            f32  mfZ1;
            f32  mfX2;
            f32  mfY2;
            f32  mfZ2;
            RGBA mColour;
        };

        struct CInEventDrawCylinder : public CgsModule::Event
        {
            f32  mfX1;
            f32  mfY1;
            f32  mfZ1;
            f32  mfX2;
            f32  mfY2;
            f32  mfZ2;
            f32  mfRadius;
            RGBA mColour;
        };

        struct CInEventDrawCapsule : public CgsModule::Event
        {
            f32  mfX1;
            f32  mfY1;
            f32  mfZ1;
            f32  mfX2;
            f32  mfY2;
            f32  mfZ2;
            f32  mfRadius;
            RGBA mColour;
        };

        struct CInEventDrawTriangle : public CgsModule::Event
        {
            f32  mfX1;
            f32  mfY1;
            f32  mfZ1;
            f32  mfX2;
            f32  mfY2;
            f32  mfZ2;
            f32  mfX3;
            f32  mfY3;
            f32  mfZ3;
            RGBA mColour;
        };

        // sizeof cross-check: each == the size immediate baked into its AddEventSafe instance.
        CGS_STATIC_ASSERT((sizeof(CInEventDrawText2D)     == 0x10), "CInEventDrawText2D must be 16 bytes (AddEventSafe li r6,0x10)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawLine2D)     == 0x14), "CInEventDrawLine2D must be 20 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawBox2D)      == 0x14), "CInEventDrawBox2D must be 20 bytes (AddEventSafe li r6,0x14)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawFrame2D)    == 0x14), "CInEventDrawFrame2D must be 20 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawText)       == 0x14), "CInEventDrawText must be 20 bytes (AddEventSafe li r6,0x14)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawLine)       == 0x1C), "CInEventDrawLine must be 28 bytes (AddEventSafe li r6,0x1C)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawPoint)      == 0x10), "CInEventDrawPoint must be 16 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawQuad)       == 0x34), "CInEventDrawQuad must be 52 bytes (AddEventSafe li r6,0x34)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawAngle)      == 0x14), "CInEventDrawAngle must be 20 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawAxis)       == 0x30), "CInEventDrawAxis must be 48 bytes (AddEventSafe li r6,0x30)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawSphere)     == 0x14), "CInEventDrawSphere must be 20 bytes (AddEventSafe li r6,0x14)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawSolidSphere) == 0x14), "CInEventDrawSolidSphere must be 20 bytes (AddEventSafe li r6,0x14)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawHollowSphere) == 0x14), "CInEventDrawHollowSphere must be 20 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawCircle)     == 0x20), "CInEventDrawCircle must be 32 bytes (AddEventSafe li r6,0x20)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawBox)        == 0x4C), "CInEventDrawBox must be 76 bytes (AddEventSafe li r6,0x4C)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawBoxAA)      == 0x1C), "CInEventDrawBoxAA must be 28 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawSolidBox)   == 0x4C), "CInEventDrawSolidBox must be 76 bytes (AddEventSafe li r6,0x4C)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawSolidBoxAA) == 0x1C), "CInEventDrawSolidBoxAA must be 28 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawArrow)      == 0x1C), "CInEventDrawArrow must be 28 bytes (AddEventSafe li r6,0x1C)");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawSolidArrow) == 0x1C), "CInEventDrawSolidArrow must be 28 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawCylinder)   == 0x20), "CInEventDrawCylinder must be 32 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawCapsule)    == 0x20), "CInEventDrawCapsule must be 32 bytes");
        CGS_STATIC_ASSERT((sizeof(CInEventDrawTriangle)   == 0x28), "CInEventDrawTriangle must be 40 bytes");

        // One debug-draw command handed across a data stream: the event image, its size and id,
        // and which of the buffered renderer's queues (2D or world) it belongs to. 16 bytes on
        // the console (event pointer +0x00, size +0x04, id +0x08, 2D flag +0x0C).
        struct DebugStreamInputEntry
        {
            void* mpEventData;
            s32   miEventSize;
            s32   miEventId;
            bool  mbIs2D;
        };

        // One stream result: up to KI_ENTRIES_PER_INPUT commands and the count in use.
        struct DebugStreamInput
        {
            static const s32 KI_ENTRIES_PER_INPUT = 15;

            DebugStreamInputEntry mEntries[KI_ENTRIES_PER_INPUT];
            s32                   miNumEntries;
            // ReadResult copies the 256-byte page stride set at ARTIST 82820CE8.
            // Fifteen 16-byte entries and the count occupy the first 244 bytes.
            u8                    mau8PagePadding[12];
        };
        CGS_STATIC_ASSERT(sizeof(DebugStreamInput) == 256, "ARTIST debug stream page size");
    }
}
