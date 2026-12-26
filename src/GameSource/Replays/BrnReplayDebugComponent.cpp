// BrnReplays::DebugComponent -- in-game replay debug overlay.
// Reconstructed from the X360 ARTIST build (BrnReplayDebugComponent.cpp functions,
// see BrnReplayDebugComponent.h for the recovered layout + offset provenance).
//
// SOURCE-OF-TRUTH: X360 ARTIST pseudocode+asm (behaviour), DecFIGS DWARF (shape).
//
// The X360 overlay reaches the immediate renderer through two compiler-inlined
// helpers the pseudocode shows as raw outlined funcs:
//   MaybeDrawText(render, text, &pos, x, y, scale, ..., colour) @0x82824048
//       == render->DrawText(text, x, y, scale, colour)   (builds Vector2{x,y})
//   sub_8281C3E0(render, x0, y0, x1, y1, ..., colour)     @0x8281C3E0
//       == render->DrawBox(x0, y0, x1, y1, colour)  (scalar min/max wrapper)
// Both are re-inlined here as the named CgsDev::Debug2DImmediateRender primitives.
//
// The X360 lazy-init globals (`if((flags&bit)==0){flags|=bit; gColour=VALUE;}`) are
// the compiler's thread-safe one-time init of file-scope const colours/metrics; they
// are de-optimised here into the named KU_/KF_ constants below.

#include "GameSource/Replays/BrnReplayDebugComponent.h"
#include "rw/rwcore_structs.h"
#include "GameSource/Replays/BrnReplayModule.h"
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"   // live serialiser snapshot getters
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "BrnCommonTypes.h"   // Vector2 (rw::math::vpu) for DrawLine endpoints
#include "rw/math/vpu/vector2_operation.h"   // vpu::operator+ (RenderGraph: DrawLine endpoints)
#include "rw/math/fpu/scalar_operation.h"    // rw::math::fpu::Clamp (RenderGraph)

#include <cstdio>
#include <cstring>

namespace BrnReplays
{
    using CgsDev::RGBA;
    using CgsDev::Debug2DImmediateRender;

    // --- recovered overlay palette + layout metrics (de-optimised lazy globals) ---
    // Packed 0xAABBGGRR-style u32 colours read off the X360 lazy-init stores.
    static const RGBA KU_COL_MAIN_BG(0, 64, 41, 0);   // main-window background (flt_82FFA7E0 path: 0x78FFFFFF semi-transp white frame is separate)
    static const RGBA KU_COL_WINDOW_FRAME(255, 255, 255, 120); // RenderHUD frame fill (dword_82FFA7E0)
    static const RGBA KU_COL_LABEL(110, 50, 50, 255); // status/serialiser label (dword_82FFA778/784/7D4)
    static const RGBA KU_COL_VALUE(50, 50, 50, 255); // status/serialiser value (dword_82FFA774/780/7D0)

    // Block-view per-state colours (RenderWrite/ReadStreamBlocks lazy-init table).
    static const RGBA KU_COL_BLOCK_EMPTY(150, 150, 150, 100); // dword_82FFA7A0 / 82FFA7BC
    static const RGBA KU_COL_BLOCK_KEYFRAME(150, 150, 0, 100); // dword_82FFA79C / 82FFA7B8
    static const RGBA KU_COL_BLOCK_NORMAL(150, 0, 150, 100); // dword_82FFA798 / 82FFA7B4
    static const RGBA KU_COL_BLOCK_CURRENT(0, 200, 0, 100); // dword_82FFA794 / 82FFA7B0
    static const RGBA KU_COL_BLOCK_FIRST(0, 0, 200, 100); // dword_82FFA790 / 82FFA7AC (lis 0x64C8)
    static const RGBA KU_COL_BLOCK_VOID(150, 0, 0, 100); // dword_82FFA78C / 82FFA7A8

    // DWARF: file-scope statics (non-const pointer arrays, .data 0x82F2A56C / 0x82F2A57C).
    static const char* KAC_STATE_NAMES[4] = { "IDLE", "RECORDING", "PLAYING", "RESTORING" };
    static const char* KAC_STREAM_STAGE_NAMES[5] = { "CLOSED", "OPENING", "OPEN", "HEADER", "CLOSING" };

    // Layout metrics (virtual-screen units). RenderTitle/Status/Serialisers spacing.
    static const f32 KF_TEXT_SCALE      = 12.0f;   // flt_82013FB0 title scale (small text == 5.0f via flt_8200426C below)
    static const f32 KF_TEXT_SCALE_SMALL = 5.0f;   // flt_8200426C
    static const f32 KF_LINE_HEIGHT     = 20.0f;   // flt_820054CC title line advance
    static const f32 KF_VALUE_INDENT    = 70.0f;   // flt_820051BC label->value column gap
    static const f32 KF_WINDOW_PAD      = 5.0f;

    // Stream-block grid tunables (Render{Write,Read}StreamBlocks @0x8264EFF8/0x8264F390).
    // The per-cell loop steps a byte cursor by 0x18 (24) from 0 until it reaches 0xA8C0
    // (43200), i.e. exactly 1800 cells (0xA8C0 / 0x18 == 0x708 == 1800).
    static const s32 KI_STREAM_CELLS    = 1800;    // == 0x708 (cell count == loop trips)
    static const s32 KI_STREAM_CELL_STRIDE = 24;   // 0x18 byte stride between block records
    static const s32 KI_STREAM_LOOP_BOUND  = 43200;// 0xA8C0 cursor bound (1800 * 24)

    // Original ARTIST data: columns at 82F2A684/69C=100; paired geometry words
    // at 82F2A670..680 and 82F2A688..698 are 4,5,4,5,1 (height,x,width,y,base).
    // Both grids therefore have 18 rows, 6-unit spacing and 4x4 cells; no stream-null gate.
    static const s32 KI_STREAM_COLUMNS   = 100;
    static const f32 KF_STREAM_CELL_BASE = 1.0f;
    static const f32 KF_STREAM_CELL_GAP  = 4.0f;
    static const f32 KF_STREAM_ORIGIN_X  = 5.0f;
    static const f32 KF_STREAM_ORIGIN_Y  = 5.0f;
    static const f32 KF_STREAM_CELL_EXTRA_H = 4.0f;
    static const f32 KF_STREAM_CELL_STEP = KF_STREAM_CELL_BASE * 2.0f + KF_STREAM_CELL_GAP;

    // ----------------------------------------------------------------------------
    // Construct @0x82652978 -- store the module + allocator, allocate the per-
    // serialiser record ring + the three usage graphs, zero the running counters.
    // (The X360 calls the base CgsDev::DebugComponent constructor first; it is an
    //  ICF-folded no-op in this build.)
    // ----------------------------------------------------------------------------
    void DebugComponent::Construct(ReplayModule* lpReplayModule, rw::IResourceAllocator* lpAllocator)
    {
        CgsDev::DebugComponent::Construct();   // ARTIST 0x82652990: the base's empty body, folded at 0x8284CB38

        mpReplayModule   = lpReplayModule;
        mpAllocator       = lpAllocator;
        miMaxSerialisers  = KI_NUM_SERIALISERS;
        miCurrSerialisers = 0;
        mbShowHud         = false;
        miWriteSlotsUsed  = 0;
        miWriteBufferUsed = 0;

        // ARTIST 826529B4..82652B3C allocates lane zero of four real
        // five-lane descriptors: one 0x294-byte info block and three 0x51C-byte
        // graphs, all aligned 16, other lanes {0,1}, null allocation name.
        // rw::IResourceAllocator::AllocateMemoryResource (ARTIST 0x823FF7D0) is inlined here: each site builds the
        // five-lane descriptor on the stack (ld / std of the size / alignment pair at 0x82652A38 ...).
        mpSerialisers = static_cast<DebugSerialiserInfo*>(
            lpAllocator->AllocateMemoryResource(sizeof(DebugSerialiserInfo) * KI_NUM_SERIALISERS, 16u, 0));
        mpWriteSlotsUsedGraph = static_cast<DebugGraph*>(
            lpAllocator->AllocateMemoryResource(sizeof(DebugGraph), 16u, 0));
        mpWriteBufferUsedGraph = static_cast<DebugGraph*>(
            lpAllocator->AllocateMemoryResource(sizeof(DebugGraph), 16u, 0));
        mpReadGraph = static_cast<DebugGraph*>(
            lpAllocator->AllocateMemoryResource(sizeof(DebugGraph), 16u, 0));
        mpWriteSlotsUsedGraph->mBuffer.Construct();
        mpWriteBufferUsedGraph->mBuffer.Construct();
        mpReadGraph->mBuffer.Construct();
    }

    void DebugComponent::Destruct()
    {
        CgsDev::DebugComponent::Destruct();
    }

    // ----------------------------------------------------------------------------
    // RenderHUD @0x8265A848 -- draw the overlay once mbShowHud is set. The X360
    // measures the window first (RenderMainWindow with a null render target), draws
    // the frame fill behind it, then renders it for real.
    // ----------------------------------------------------------------------------
    void DebugComponent::RenderHUD(Debug2DImmediateRender* lpRender)
    {
        CgsDev::DebugComponent::RenderHUD(lpRender);

        if (!mbShowHud)
            return;

        // DWARF BrnReplayDebugComponent.cpp:97..99 (lMin, lMax, lBGColour). The colour is a function-local static:
        // ARTIST tests and sets bit 0 of the guard word 0x82FFA7E4 and stores 0x78FFFFFF (RGBA(255, 255, 255, 120))
        // to 0x82FFA7E0 on first use (0x8265A874..0x8265A894), then loads it for DrawBox (0x8265A8B0).
        Vector2f lMin;
        Vector2f lMax;
        static RGBA lBGColour(255, 255, 255, 120);
        // Measurement pass: no draw target, just accumulate the window extents.
        RenderMainWindow(0, &lMin, &lMax);

        // Frame fill behind the window.
        lpRender->DrawBox(lMin.X(), lMin.Y(),
                          lMax.X(), lMax.Y(),
                          lBGColour);

        // Real draw pass.
        RenderMainWindow(lpRender, &lMin, &lMax);
    }

    void DebugComponent::Update()
    {
        // X360: empty in this build (no own Update body beyond the base).
    }

    // ----------------------------------------------------------------------------
    // RenderMainWindow @0x82656FE0 -- lay out the overlay sections top to bottom,
    // advancing the running cursor and accumulating the min/max window extents.
    // The cursor starts at (250,100) and each section returns the height it used.
    // ----------------------------------------------------------------------------
    void DebugComponent::RenderMainWindow(Debug2DImmediateRender* lpRenderer, Vector2f* lpOutMinExtent, Vector2f* lpOutMaxExtent)
    {
        // DWARF BrnReplayDebugComponent.cpp:115..117: lMin, lMax, lOrigin; the origin is set once (Vector2Template::Set,
        // 250 / 100 = ARTIST 0x82004A24 / 0x820049E0) and only its Y advances by each panel's height (one stfs per panel,
        // 0x82657034 / 0x82657050 / 0x8265707C).
        Vector2f lMin;
        Vector2f lMax;
        Vector2f lOrigin;
        // 250.0f = 0x82004A24, 100.0f = 0x820049E0
        lOrigin.Set(250.0f, 100.0f);

        lOrigin.SetY(lOrigin.Y() + RenderTitle(lpRenderer, lOrigin, &lMin, &lMax));
        lOrigin.SetY(lOrigin.Y() + RenderStatus(lpRenderer, lOrigin, &lMin, &lMax));

        if (mpReplayModule->GetState() == E_STREAM_STATE_RECORDING)
        {
            lOrigin.SetY(lOrigin.Y() + RenderWriteStreamStatus(lpRenderer, lOrigin, &lMin, &lMax));
        }

        lOrigin.SetY(lOrigin.Y() + RenderSerialisers(lpRenderer, lOrigin, &lMin, &lMax));

        if (mpReplayModule->GetState() == E_STREAM_STATE_RECORDING && mpReplayModule->GetStreamStage() == E_STREAM_STAGE_OPEN)
        {
            RenderWriteStreamBlocks(lpRenderer, lOrigin, &lMin, &lMax);
        }
        else if (mpReplayModule->GetState() == E_STREAM_STATE_PLAYING && mpReplayModule->GetStreamStage() == E_STREAM_STAGE_OPEN)
        {
            RenderReadStreamBlocks(lpRenderer, lOrigin, &lMin, &lMax);
        }

        *lpOutMinExtent = lMin;
        *lpOutMaxExtent = lMax;
    }
    // ----------------------------------------------------------------------------
    // RenderTitle @0x8264EA08 -- the window header. Initialises the min/max extents
    // to the cursor, sizes the title box (100 wide, 20 tall), draws the label, and
    // returns the title line height (20).
    // ----------------------------------------------------------------------------
    f32 DebugComponent::RenderTitle(Debug2DImmediateRender* lpRenderer, const Vector2f& lOrigin,
                                    Vector2f* lpOutMinExtent, Vector2f* lpOutMaxExtent)
    {
        // Every number is a pooled literal in ARTIST: 100 (0x820049E0), 20 (0x820054CC, also the returned height),
        // 5 (0x8200426C, the text offset), 12 (0x82013FB0, the title scale); the label colour is the immediate
        // 0xFF32326E (0x8264EA2C / 0x8264EA3C), i.e. RGBA(110, 50, 50, 255) built here, not the .data static.
        *lpOutMinExtent = lOrigin;
        *lpOutMaxExtent = Vector2f(lOrigin.X() + 100.0f, lOrigin.Y() + 20.0f);

        // DebugComponent::DrawText (DWARF BrnReplayDebugComponent.cpp:584, null-checks the renderer): its RGBA argument is
        // built before the test, as ARTIST's hoisted `lis r8` / `ori r8` (0x8264EA2C / 0x8264EA3C) shows.
        // 5.0f = 0x8200426C, 12.0f = 0x82013FB0 (the title scale)
        DrawText(lpRenderer, "Replay Debug Component",
                 lOrigin.X() + 5.0f, lOrigin.Y() + 5.0f,
                 12.0f, RGBA(110, 50, 50, 255));
        // 20.0f = 0x820054CC (the title line height, returned in f31)
        return 20.0f;
    }
    // ----------------------------------------------------------------------------
    // RenderStatus @0x8264EAA8 -- "State: <name>" and "Stream Stage: <name>" rows.
    // ----------------------------------------------------------------------------
    f32 DebugComponent::RenderStatus(Debug2DImmediateRender* lpRenderer, const Vector2f& lOrigin,
                                     Vector2f* lpOutMinExtent, Vector2f* lpOutMaxExtent)
    {
        // DWARF BrnReplayDebugComponent.cpp:169..180. The three metrics and the two colours are function-local statics
        // (.data 0x82F2A63C = 14.0 / 0x82F2A640 = 5.0 / 0x82F2A644 = 12.0; the colours 0x82FFA778 = 0xFF32326E and
        // 0x82FFA774 = 0xFF323232 behind the guard word 0x82FFA77C, 0x8264EAD0..0x8264EB24).
        Vector2f lMin(lOrigin);
        Vector2f lMax;
        f32 lfXPos;
        f32 lfYPos;
        // lfTopY 5.0f = 0x82F2A640, lfYInterval 14.0f = 0x82F2A63C, lfTextSize 12.0f = 0x82F2A644 (.data)
        static f32 lfTopY = 5.0f;
        static f32 lfYInterval = 14.0f;
        static f32 lfTextSize = 12.0f;
        static RGBA lHeaderColour(110, 50, 50, 255);
        static RGBA lTextColour(50, 50, 50, 255);

        // 5.0f = 0x8200426C (the pooled literal for X), 70.0f = 0x820051BC (label -> value column), 200.0f = 0x8201A1F0.
        lfXPos = lOrigin.X() + 5.0f;
        lfYPos = lOrigin.Y() + lfTopY;

        // DebugComponent::DrawText (DWARF BrnReplayDebugComponent.cpp:584) null-checks the renderer itself; its colour
        // arguments are loaded before each test (ARTIST 0x8264EB34 / 0x8264EB78 / 0x8264EBBC / 0x8264EBEC).
        DrawText(lpRenderer, "State: ", lfXPos, lfYPos, lfTextSize, lHeaderColour);
        // 70.0f = 0x820051BC
        DrawText(lpRenderer, KAC_STATE_NAMES[mpReplayModule->GetState()],
                 lfXPos + 70.0f, lfYPos, lfTextSize, lTextColour);

        lfYPos += lfYInterval;
        DrawText(lpRenderer, "Stream Stage: ", lfXPos, lfYPos, lfTextSize, lHeaderColour);
        // 70.0f = 0x820051BC
        DrawText(lpRenderer, KAC_STREAM_STAGE_NAMES[mpReplayModule->GetStreamStage()],
                 lfXPos + 70.0f, lfYPos, lfTextSize, lTextColour);

        // 200.0f = 0x8201A1F0, 5.0f = 0x8200426C
        lMax.Set(lfXPos + 200.0f, lfYPos + lfYInterval + 5.0f);
        if (lpOutMinExtent)
        {
            *lpOutMinExtent = Vector2f(rw::math::fpu::Min(lMin.X(), lpOutMinExtent->X()),
                                       rw::math::fpu::Min(lMin.Y(), lpOutMinExtent->Y()));
        }
        if (lpOutMaxExtent)
        {
            *lpOutMaxExtent = Vector2f(rw::math::fpu::Max(lMax.X(), lpOutMaxExtent->X()),
                                       rw::math::fpu::Max(lMax.Y(), lpOutMaxExtent->Y()));
        }
        return lfYPos + lfYInterval - lOrigin.Y();
    }
    // ----------------------------------------------------------------------------
    // RenderWriteStreamStatus @0x82652BA0 -- write index / stall count + the three
    // usage graphs (slots-used / buffer-used / read).
    // ----------------------------------------------------------------------------
    f32 DebugComponent::RenderWriteStreamStatus(Debug2DImmediateRender* lpRenderer, const Vector2f& lOrigin,
                                                Vector2f* lpOutMinExtent, Vector2f* lpOutMaxExtent)
    {
        // DWARF BrnReplayDebugComponent.cpp:214..227 (_compile/BrnReplayUnity.cpp:1520): the metrics and the two
        // colours are function-local statics, as in RenderStatus (.data 0x82F2A6AC = 5.0 lfTopY, 0x82F2A6A8 = 14.0
        // lfYInterval, 0x82F2A6A4 = 400.0 lfGraphWidth, 0x82F2A6A0 = 20.0 lfGraphHeight, 0x82F2A6B0 = 12.0
        // lfTextSize; the colours 0x82FFA7D4 = 0xFF32326E and 0x82FFA7D0 = 0xFF323232 behind the guard word
        // 0x82FFA7D8, 0x82652BC8..0x82652C24).
        Vector2f lMin(lOrigin);
        Vector2f lMax;
        f32 lfXPos;
        f32 lfYPos;
        static f32 lfTopY = 5.0f;          // 0x82F2A6AC
        static f32 lfYInterval = 14.0f;    // 0x82F2A6A8
        static f32 lfGraphWidth = 400.0f;  // 0x82F2A6A4
        static f32 lfGraphHeight = 20.0f;  // 0x82F2A6A0
        static f32 lfTextSize = 12.0f;     // 0x82F2A6B0
        static RGBA lHeaderColour(110, 50, 50, 255);
        static RGBA lTextColour(50, 50, 50, 255);

        // 5.0f = 0x8200426C, 70.0f = 0x820051BC (label -> value column), 200.0f = 0x8201A1F0
        lfXPos = lOrigin.X() + 5.0f;
        lfYPos = lOrigin.Y() + lfTopY;

        DrawText(lpRenderer, "Write Index: ", lfXPos, lfYPos, lfTextSize, lHeaderColour);
        DrawInt32(lpRenderer, mpReplayModule->GetWriteIndex(), lfXPos + 70.0f, lfYPos, lfTextSize, lTextColour);   // 70.0f = 0x820051BC

        lfYPos += lfYInterval;
        DrawText(lpRenderer, "Stalls: ", lfXPos, lfYPos, lfTextSize, lHeaderColour);
        DrawInt32(lpRenderer, mpReplayModule->GetWriteStalls(), lfXPos + 70.0f, lfYPos, lfTextSize, lTextColour);   // 70.0f = 0x820051BC

        lfYPos += lfYInterval;
        lfYPos += RenderGraph(lpRenderer, mpWriteSlotsUsedGraph, Vector2f(lfXPos, lfYPos), Vector2f(lfGraphWidth, lfGraphHeight));
        lfYPos += lfYInterval;
        lfYPos += RenderGraph(lpRenderer, mpWriteBufferUsedGraph, Vector2f(lfXPos, lfYPos), Vector2f(lfGraphWidth, lfGraphHeight));
        lfYPos += lfYInterval;
        lfYPos += RenderGraph(lpRenderer, mpReadGraph, Vector2f(lfXPos, lfYPos), Vector2f(lfGraphWidth, lfGraphHeight));
        lfYPos += lfYInterval;

        // 200.0f = 0x8201A1F0, 5.0f = 0x8200426C
        lMax.Set(lfXPos + 200.0f, lfYPos + 5.0f);
        if (lpOutMinExtent)
        {
            *lpOutMinExtent = Vector2f(rw::math::fpu::Min(lMin.X(), lpOutMinExtent->X()),
                                       rw::math::fpu::Min(lMin.Y(), lpOutMinExtent->Y()));
        }
        if (lpOutMaxExtent)
        {
            *lpOutMaxExtent = Vector2f(rw::math::fpu::Max(lMax.X(), lpOutMaxExtent->X()),
                                       rw::math::fpu::Max(lMax.Y(), lpOutMaxExtent->Y()));
        }
        return lfYPos - lOrigin.Y();
    }
    // ----------------------------------------------------------------------------
    // RenderReadStreamStatus @ (declared in DWARF; render dispatch routes through
    // RenderWriteStreamStatus on X360 for both -- kept as a thin wrapper).
    // ----------------------------------------------------------------------------
    f32 DebugComponent::RenderReadStreamStatus(Debug2DImmediateRender* lpRender, const Vector2f& lrv2Pos,
                                               Vector2f* lpv2Min, Vector2f* lpv2Max)
    {
        return RenderWriteStreamStatus(lpRender, lrv2Pos, lpv2Min, lpv2Max);
    }

    // ----------------------------------------------------------------------------
    // RenderSerialisers @0x8264ECA0 -- a column-headed table of every registered
    // serialiser (id / name / static size / buffer size / buffer used).
    // ----------------------------------------------------------------------------
    f32 DebugComponent::RenderSerialisers(Debug2DImmediateRender* lpRenderer, const Vector2f& lOrigin,
                                          Vector2f* lpOutMinExtent, Vector2f* lpOutMaxExtent)
    {
        // DWARF BrnReplayDebugComponent.cpp:319..362 (_compile/BrnReplayUnity.cpp:660): lMin, lMax, lacBuffer, the metrics
        // lfTopY / lfYInterval / lafXOffsets[6] / lfHeaderSize / lfTextSize and the two colours are function-local statics
        // (.data 0x82F2A654 = 5.0, 0x82F2A64C = 14.0, 0x82F2A658.. = 5, 150, 75, 75, 75, 75, 0x82F2A650 = 13.0,
        // 0x82F2A648 = 12.0; the colours 0x82FFA784 = 0xFF32326E and 0x82FFA780 = 0xFF323232 behind the guard word
        // 0x82FFA788, 0x8264ECC8..0x8264ED1C).
        Vector2f lMin;
        Vector2f lMax;
        char lacBuffer[256];
        static f32 lfTopY = 5.0f;                                                       // 0x82F2A654
        static f32 lfYInterval = 14.0f;                                                 // 0x82F2A64C
        static f32 lafXOffsets[6] = { 5.0f, 150.0f, 75.0f, 75.0f, 75.0f, 75.0f };      // 0x82F2A658 .. 0x82F2A66C
        static f32 lfHeaderSize = 13.0f;                                                // 0x82F2A650
        static f32 lfTextSize = 12.0f;                                                  // 0x82F2A648
        static RGBA lHeaderColour(110, 50, 50, 255);
        static RGBA lTextColour(50, 50, 50, 255);
        f32 lfXPos;
        f32 lfYPos;
        s32 liOffsetIndex = 0;

        // 5.0f = 0x8200426C
        lfXPos = lOrigin.X() + lafXOffsets[liOffsetIndex++];
        lfYPos = lOrigin.Y() + lfTopY;
        lMin.Set(lfXPos - 5.0f, lfYPos - 5.0f);

        DrawText(lpRenderer, "ID", lfXPos, lfYPos, lfHeaderSize, lHeaderColour);
        lfXPos += lafXOffsets[liOffsetIndex++];
        DrawText(lpRenderer, "Name", lfXPos, lfYPos, lfHeaderSize, lHeaderColour);
        lfXPos += lafXOffsets[liOffsetIndex++];
        DrawText(lpRenderer, "Static Size", lfXPos, lfYPos, lfHeaderSize, lHeaderColour);
        lfXPos += lafXOffsets[liOffsetIndex++];
        DrawText(lpRenderer, "Buffer Size", lfXPos, lfYPos, lfHeaderSize, lHeaderColour);
        lfXPos += lafXOffsets[liOffsetIndex++];
        DrawText(lpRenderer, "Buffer Used", lfXPos, lfYPos, lfHeaderSize, lHeaderColour);
        lfXPos += lafXOffsets[liOffsetIndex++];
        lfYPos += lfYInterval;

        for (s32 liIndex = 0; liIndex < miCurrSerialisers; ++liIndex)
        {
            const DebugSerialiserInfo& lInfo = mpSerialisers[liIndex];

            liOffsetIndex = 0;
            lfXPos = lOrigin.X() + lafXOffsets[liOffsetIndex++];
            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%d", lInfo.meId);
            DrawText(lpRenderer, lacBuffer, lfXPos, lfYPos, lfTextSize, lTextColour);
            lfXPos += lafXOffsets[liOffsetIndex++];
            DrawText(lpRenderer, lInfo.macName, lfXPos, lfYPos, lfTextSize, lTextColour);
            lfXPos += lafXOffsets[liOffsetIndex++];
            DrawDataSize(lpRenderer, lInfo.miStaticBufferSize, lfXPos, lfYPos, lfTextSize, lTextColour);
            lfXPos += lafXOffsets[liOffsetIndex++];
            DrawDataSize(lpRenderer, lInfo.miBufferSize, lfXPos, lfYPos, lfTextSize, lTextColour);
            lfXPos += lafXOffsets[liOffsetIndex++];
            DrawDataSize(lpRenderer, lInfo.miBufferUsed, lfXPos, lfYPos, lfTextSize, lTextColour);
            lfXPos += lafXOffsets[liOffsetIndex++];
            lfYPos += lfYInterval;
        }

        lMax.Set(lfXPos + 5.0f, lfYPos + 5.0f);   // 5.0f = 0x8200426C
        if (lpOutMinExtent)
        {
            *lpOutMinExtent = Vector2f(rw::math::fpu::Min(lMin.X(), lpOutMinExtent->X()),
                                       rw::math::fpu::Min(lMin.Y(), lpOutMinExtent->Y()));
        }
        if (lpOutMaxExtent)
        {
            *lpOutMaxExtent = Vector2f(rw::math::fpu::Max(lMax.X(), lpOutMaxExtent->X()),
                                       rw::math::fpu::Max(lMax.Y(), lpOutMaxExtent->Y()));
        }
        return lfYPos - lOrigin.Y();
    }
    // ----------------------------------------------------------------------------
    // RenderGraph @0x8264F728 -- draw the graph's bounding box then plot its ring
    // samples as a line strip, mapping each sample into the box by (value-min)/(max-min).
    //
    // On DWARF's locals (_compile/BrnReplayUnity.cpp:1467, BrnReplayDebugComponent.cpp:663..693):
    // lBackColour / lLineColour are function-local statics (guard word 0x82FFA7CC bits 1 / 2, values
    // 0x64009600 at 0x82FFA7C8 and 0x64000096 at 0x82FFA7C4); lVal0Pos / lVal1Pos are vpu Vector2s
    // zeroed with SetZero (vspltisw 0, 0x8264F814) whose X and Y are set per segment, and DrawLine
    // adds the box origin to each (vaddfp128, 0x8264F9B0 / 0x8264F9B8).
    //   * the X-axis denominator is the ring CAPACITY-1 (lwz 0x10C(graph); addi -1,
    //     0x8264F874 / 0x8264F884), re-read for every segment;
    //   * each sample is fetched through CgsContainers::RingBuffer<float>::operator[]
    //     (graph+0x108, idx; 0x8264F850 / 0x8264F864), the newer sample (liIndex + 1) first;
    //   * the normalised value is (value - mfMin) / (mfMax - mfMin) with no zero test (0x8264F8D0)
    //     and clamped through rw::math::fpu::Clamp (the two fsel pairs, 0x8264F918 / 0x8264F96C).
    // ----------------------------------------------------------------------------
    f32 DebugComponent::RenderGraph(Debug2DImmediateRender* lpRenderer, DebugGraph* lpGraph,
                                    const Vector2f& lOrigin, const Vector2f& lSize)
    {
        static RGBA lBackColour(0, 150, 0, 100);
        static RGBA lLineColour(150, 0, 0, 100);

        if (lpRenderer)
        {
            lpRenderer->DrawBox(Vector2(lOrigin.X(), lOrigin.Y()), Vector2(lSize.X(), lSize.Y()), lBackColour);

            if (lpGraph->mBuffer.GetLength() != 0)
            {
                f32 lfVal0;
                f32 lfVal1;
                Vector2 lVal0Pos;
                Vector2 lVal1Pos;
                lVal0Pos.SetZero();
                lVal1Pos.SetZero();

                // 2.0f = 0x82001D9C, 1.0f = 0x82001C98, 0.0f = 0x82001CC0
                for (s32 liIndex = lpGraph->mBuffer.GetLength() - 2; liIndex >= 0; --liIndex)
                {
                    lfVal0 = lpGraph->mBuffer[liIndex + 1];
                    lfVal1 = lpGraph->mBuffer[liIndex];
                    f32 lfVal0Scaled = rw::math::fpu::Clamp((lfVal0 - lpGraph->mfMin) / (lpGraph->mfMax - lpGraph->mfMin), 0.0f, 1.0f);
                    f32 lfVal1Scaled = rw::math::fpu::Clamp((lfVal1 - lpGraph->mfMin) / (lpGraph->mfMax - lpGraph->mfMin), 0.0f, 1.0f);
                    lVal0Pos.SetX(static_cast<f32>(liIndex + 1) / static_cast<f32>(lpGraph->mBuffer.GetMaxLength() - 1) * (lSize.X() - 2.0f) + 1.0f);
                    lVal1Pos.SetX(static_cast<f32>(liIndex) / static_cast<f32>(lpGraph->mBuffer.GetMaxLength() - 1) * (lSize.X() - 2.0f) + 1.0f);
                    lVal0Pos.SetY((1.0f - lfVal0Scaled) * (lSize.Y() - 2.0f) + 1.0f);
                    lVal1Pos.SetY((1.0f - lfVal1Scaled) * (lSize.Y() - 2.0f) + 1.0f);
                    lpRenderer->DrawLine(Vector2(lOrigin.X(), lOrigin.Y()) + lVal0Pos,
                                         Vector2(lOrigin.X(), lOrigin.Y()) + lVal1Pos, lLineColour);
                }
            }
        }
        return lSize.Y();
    }

    // ----------------------------------------------------------------------------
    // ClearGraph is inlined in OnActivate 8264F9F8: clear name[0], min/max
    // and the three ring cursors. Sample payload, pointer and capacity remain.
    // ----------------------------------------------------------------------------
    void DebugComponent::ClearGraph(DebugGraph* lpGraph)
    {
        lpGraph->mfMin = 0.0f;
        lpGraph->macName[0] = '\0';
        lpGraph->mfMax = 0.0f;
        lpGraph->mBuffer.Clear();
    }

    // ----------------------------------------------------------------------------
    // RenderWriteStreamBlocks @0x8264EFF8 -- the per-frunk block grid for the write stream: every one of the
    // 1800 ring slots is a box, coloured by its state in the stream header.
    // ----------------------------------------------------------------------------
    f32 DebugComponent::RenderWriteStreamBlocks(Debug2DImmediateRender* lpRenderer, const Vector2f& lOrigin,
                              Vector2f* lpOutMinExtent, Vector2f* lpOutMaxExtent)
    {
        // DWARF BrnReplayDebugComponent.cpp:405..456 (_compile/BrnReplayUnity.cpp): the six metrics and the six colours are
        // function-local statics (.data 0x82F2A670..0x82F2A684 for the metrics, the colours' guard word behind them), as in RenderStatus.
        static f32 _lfBlockWidth = 4.0f;    // 0x82F2A678
        static f32 _lfBlockHeight = 4.0f;   // 0x82F2A670
        static f32 _lfBlockBorder = 1.0f;   // 0x82F2A680
        static s32 _liBlocksPerRow = 100;   // 0x82F2A684
        static f32 _lfXOffset = 5.0f;       // 0x82F2A674
        static f32 _lfYOffset = 5.0f;       // 0x82F2A67C
        static RGBA lUnusedColour(150, 150, 150, 100);
        static RGBA lKeyFrameColour(150, 150, 0, 100);
        static RGBA lStdFrameColour(150, 0, 150, 100);
        static RGBA lCurrFrameColour(0, 200, 0, 100);
        static RGBA lFirstFrameColour(0, 0, 200, 100);
        static RGBA lVoidFrameColour(150, 0, 0, 100);

        s32 liNumWholeRows = KI_MAX_FRUNKS / _liBlocksPerRow;
        s32 liFinalRowWidth = KI_MAX_FRUNKS % _liBlocksPerRow;
        s32 liNumRows = liNumWholeRows;
        if (liFinalRowWidth != 0)
        {
            liNumRows += 1;
        }
        // 2.0f = 0x82001D9C. ARTIST forms ONE total (border * 2 + width, 0x8264F510) and strides both axes with it. Both totals are written out over the width: one shared value.
        f32 lfTotalBlockWidth = _lfBlockBorder * 2.0f + _lfBlockWidth;
        f32 lfTotalBlockHeight = _lfBlockBorder * 2.0f + _lfBlockWidth;
        f32 lfWidth = _liBlocksPerRow * lfTotalBlockWidth;
        f32 lfHeight = liNumRows * lfTotalBlockHeight;
        Vector2f lMin(lOrigin.X() + _lfXOffset, lOrigin.Y() + _lfYOffset);
        Vector2f lMax(lMin.X() + lfWidth, lMin.Y() + lfHeight);
        if (lpOutMinExtent)
        {
            *lpOutMinExtent = Vector2f(rw::math::fpu::Min(lMin.X(), lpOutMinExtent->X()),
                                       rw::math::fpu::Min(lMin.Y(), lpOutMinExtent->Y()));
        }
        if (lpOutMaxExtent)
        {
            *lpOutMaxExtent = Vector2f(rw::math::fpu::Max(lMax.X(), lpOutMaxExtent->X()),
                                       rw::math::fpu::Max(lMax.Y(), lpOutMaxExtent->Y()));
        }

        if (lpRenderer)
        {
            StreamHeader* lpHeader = mpReplayModule->GetWriteStream()->mpStreamHeader;
            for (s32 liBlockIndex = 0; liBlockIndex < KI_MAX_FRUNKS; ++liBlockIndex)
            {
                s32 liBlockXIndex = liBlockIndex % _liBlocksPerRow;
                s32 liBlockYIndex = liBlockIndex / _liBlocksPerRow;
                f32 lfBlockXCoord = liBlockXIndex * lfTotalBlockWidth + lOrigin.X() + _lfXOffset;
                f32 lfBlockYCoord = liBlockYIndex * lfTotalBlockHeight + lOrigin.Y() + _lfYOffset;
                RGBA lBlockColour;
                if (lpHeader != 0 && lpHeader->mpFrameOffsets != 0 && lpHeader->IsFrunkInStream(liBlockIndex))
                {
                    if (liBlockIndex == mpReplayModule->GetWriteIndex())
                    {
                        lBlockColour = lCurrFrameColour;
                    }
                    else if (liBlockIndex == lpHeader->miFirstFrunk)
                    {
                        lBlockColour = lFirstFrameColour;
                    }
                    else if (lpHeader->mpFrameOffsets[liBlockIndex].mxFlags & KU_FLAG_VOID)
                    {
                        lBlockColour = lVoidFrameColour;
                    }
                    else if (lpHeader->mpFrameOffsets[liBlockIndex].mxFlags & KU_FLAG_KEYFRAME)
                    {
                        lBlockColour = lKeyFrameColour;
                    }
                    else
                    {
                        lBlockColour = lStdFrameColour;
                    }
                }
                else
                {
                    lBlockColour = lUnusedColour;
                }
                lpRenderer->DrawBox(lfBlockXCoord, lfBlockYCoord, lfBlockXCoord + _lfBlockWidth, lfBlockYCoord + _lfBlockHeight,
                                    lBlockColour);
            }
        }
        return lMax.Y() - lMin.Y();
    }
    // ----------------------------------------------------------------------------
    // RenderReadStreamBlocks @0x8264F390 -- the per-frunk block grid for the read stream: every one of the
    // 1800 ring slots is a box, coloured by its state in the stream header.
    // ----------------------------------------------------------------------------
    f32 DebugComponent::RenderReadStreamBlocks(Debug2DImmediateRender* lpRenderer, const Vector2f& lOrigin,
                              Vector2f* lpOutMinExtent, Vector2f* lpOutMaxExtent)
    {
        // DWARF BrnReplayDebugComponent.cpp:493..544 (_compile/BrnReplayUnity.cpp): the six metrics and the six colours are
        // function-local statics (.data 0x82F2A688..0x82F2A69C for the metrics, the colours' guard word behind them), as in RenderStatus.
        static f32 _lfBlockWidth = 4.0f;    // 0x82F2A690
        static f32 _lfBlockHeight = 4.0f;   // 0x82F2A688
        static f32 _lfBlockBorder = 1.0f;   // 0x82F2A698
        static s32 _liBlocksPerRow = 100;   // 0x82F2A69C
        static f32 _lfXOffset = 5.0f;       // 0x82F2A68C
        static f32 _lfYOffset = 5.0f;       // 0x82F2A694
        static RGBA lUnusedColour(150, 150, 150, 100);
        static RGBA lKeyFrameColour(150, 150, 0, 100);
        static RGBA lStdFrameColour(150, 0, 150, 100);
        static RGBA lCurrFrameColour(0, 200, 0, 100);
        static RGBA lFirstFrameColour(0, 0, 200, 100);
        static RGBA lVoidFrameColour(150, 0, 0, 100);

        s32 liNumWholeRows = KI_MAX_FRUNKS / _liBlocksPerRow;
        s32 liFinalRowWidth = KI_MAX_FRUNKS % _liBlocksPerRow;
        s32 liNumRows = liNumWholeRows;
        if (liFinalRowWidth != 0)
        {
            liNumRows += 1;
        }
        // 2.0f = 0x82001D9C. ARTIST forms ONE total (border * 2 + width, 0x8264F510) and strides both axes with it. Both totals are written out over the width: one shared value.
        f32 lfTotalBlockWidth = _lfBlockBorder * 2.0f + _lfBlockWidth;
        f32 lfTotalBlockHeight = _lfBlockBorder * 2.0f + _lfBlockWidth;
        f32 lfWidth = _liBlocksPerRow * lfTotalBlockWidth;
        f32 lfHeight = liNumRows * lfTotalBlockHeight;
        Vector2f lMin(lOrigin.X() + _lfXOffset, lOrigin.Y() + _lfYOffset);
        Vector2f lMax(lMin.X() + lfWidth, lMin.Y() + lfHeight);
        if (lpOutMinExtent)
        {
            *lpOutMinExtent = Vector2f(rw::math::fpu::Min(lMin.X(), lpOutMinExtent->X()),
                                       rw::math::fpu::Min(lMin.Y(), lpOutMinExtent->Y()));
        }
        if (lpOutMaxExtent)
        {
            *lpOutMaxExtent = Vector2f(rw::math::fpu::Max(lMax.X(), lpOutMaxExtent->X()),
                                       rw::math::fpu::Max(lMax.Y(), lpOutMaxExtent->Y()));
        }

        if (lpRenderer)
        {
            StreamHeader* lpHeader = mpReplayModule->GetReadStream()->mpStreamHeader;
            for (s32 liBlockIndex = 0; liBlockIndex < KI_MAX_FRUNKS; ++liBlockIndex)
            {
                s32 liBlockXIndex = liBlockIndex % _liBlocksPerRow;
                s32 liBlockYIndex = liBlockIndex / _liBlocksPerRow;
                f32 lfBlockXCoord = liBlockXIndex * lfTotalBlockWidth + lOrigin.X() + _lfXOffset;
                f32 lfBlockYCoord = liBlockYIndex * lfTotalBlockHeight + lOrigin.Y() + _lfYOffset;
                RGBA lBlockColour;
                if (lpHeader != 0 && lpHeader->mpFrameOffsets != 0 && lpHeader->IsFrunkInStream(liBlockIndex))
                {
                    if (liBlockIndex == mpReplayModule->GetReadBlockStart())
                    {
                        lBlockColour = lCurrFrameColour;
                    }
                    else if (liBlockIndex == lpHeader->miFirstFrunk)
                    {
                        lBlockColour = lFirstFrameColour;
                    }
                    else if (lpHeader->mpFrameOffsets[liBlockIndex].mxFlags & KU_FLAG_VOID)
                    {
                        lBlockColour = lVoidFrameColour;
                    }
                    else if (lpHeader->mpFrameOffsets[liBlockIndex].mxFlags & KU_FLAG_KEYFRAME)
                    {
                        lBlockColour = lKeyFrameColour;
                    }
                    else
                    {
                        lBlockColour = lStdFrameColour;
                    }
                }
                else
                {
                    lBlockColour = lUnusedColour;
                }
                lpRenderer->DrawBox(lfBlockXCoord, lfBlockYCoord, lfBlockXCoord + _lfBlockWidth, lfBlockYCoord + _lfBlockHeight,
                                    lBlockColour);
            }
        }
        return lMax.Y() - lMin.Y();
    }
    // ----------------------------------------------------------------------------
    // DrawText @0x8264BD08-region helper -- thin forward to the renderer.
    // ----------------------------------------------------------------------------
    void DebugComponent::DrawText(Debug2DImmediateRender* lpRender, const char* lpcText,
                                  f32 lfX, f32 lfY, f32 lfScale, RGBA lColour)
    {
        if (lpRender)
            lpRender->DrawText(lpcText, lfX, lfY, lfScale, lColour);
    }

    // ----------------------------------------------------------------------------
    // DrawInt32 @0x8264BB70 -- "%d" format then draw (if a render target is set).
    // ----------------------------------------------------------------------------
    void DebugComponent::DrawInt32(Debug2DImmediateRender* lpRender, s32 liValue,
                                   f32 lfX, f32 lfY, f32 lfScale, RGBA lColour)
    {
        char lacBuffer[256];
        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%d", liValue);
        if (lpRender)
            lpRender->DrawText(lacBuffer, lfX, lfY, lfScale, lColour);
    }

    // ----------------------------------------------------------------------------
    // DrawDataSize @0x8264BC08 -- format a byte count as "%dMB, %dKB, %dB" /
    // "%dKB, %dB" / "%dB" depending on magnitude, then draw.
    // ----------------------------------------------------------------------------
    void DebugComponent::DrawDataSize(Debug2DImmediateRender* lpRender, s32 liBytes,
                                      f32 lfX, f32 lfY, f32 lfScale, RGBA lColour)
    {
        // DWARF BrnReplayDebugComponent.cpp:615..:623: lacBuffer, the three size constants and liMB / liKB / liB.
        // ARTIST 0x8264BC28..0x8264BC6C: liMB = bytes / MB (srawi 20 + addze), liKB = (bytes - (liMB << 20)) / 1024,
        // liB = bytes - (((liMB << 10) + liKB) << 10).
        const s32 KI_MB_SIZE = 1024 * 1024;
        const s32 KI_KB_SIZE = 1024;
        const s32 KI_B_SIZE  = 1;

        const s32 liMB = liBytes / KI_MB_SIZE;
        const s32 liKB = (liBytes - liMB * KI_MB_SIZE) / KI_KB_SIZE;
        const s32 liB  = (liBytes - (liMB * KI_KB_SIZE + liKB) * KI_KB_SIZE) / KI_B_SIZE;

        char lacBuffer[256];
        if (liMB > 0)
            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%dMB, %dKB, %dB", liMB, liKB, liB);
        else if (liKB > 0)
            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%dKB, %dB", liKB, liB);
        else
            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%dB", liB);

        if (lpRender)
            lpRender->DrawText(lacBuffer, lfX, lfY, lfScale, lColour);
    }

    // ----------------------------------------------------------------------------
    // DrawFraction @0x8264B...-region -- "<num>/<den>" then draw.
    // ----------------------------------------------------------------------------
    void DebugComponent::DrawFraction(Debug2DImmediateRender* lpRender, s32 liNumerator, s32 liDenominator,
                                      f32 lfX, f32 lfY, f32 lfScale, RGBA lColour)
    {
        char lacBuffer[256];
        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%d/%d", liNumerator, liDenominator);
        if (lpRender)
            lpRender->DrawText(lacBuffer, lfX, lfY, lfScale, lColour);
    }

    // ----------------------------------------------------------------------------
    // PreUpdateRecord @0x8264BD08 -- snapshot every live serialiser into the record
    // array the overlay renders. The X360 walks all KI_NUM_SERIALISERS module slots,
    // copying each present serialiser's name + sizes into the next free record.
    // ----------------------------------------------------------------------------
    void DebugComponent::PreUpdateRecord()
    {
        miCurrSerialisers = 0;

        for (s32 liId = 0; liId < KI_NUM_SERIALISERS; ++liId)
        {
            // X360-only body (the PS3 twin is an empty function and DWARF lists no locals). ARTIST reads the
            // module's serialiser slot again for every field (0x8264BD78 / 0x8264BF60 ...), so the source is not
            // cached in a local; the record address is formed once (0x8264BD9C) and kept.
            if (!mpReplayModule->mapSerialisers[liId])
                continue;

            DebugSerialiserInfo& lrDst = mpSerialisers[miCurrSerialisers];

            // The inlined CgsCore::StrCpy (CgsStringUtils.h:65, ARTIST 0x8264BDCC..0x8264BF3C): it asserts the
            // source name fits the 32-byte record, then copies it to record+0x1C.
            CgsCore::StrCpy(lrDst.macName, DebugSerialiserInfo::KI_MAX_NAME_LENGTH, mpReplayModule->mapSerialisers[liId]->GetName());

            // Field copies re-derived from PreUpdateRecord @0x8264BD08. The record packs
            // the live serialiser's fields differently (live src offset -> record dst):
            lrDst.meMode             = mpReplayModule->mapSerialisers[liId]->meMode;              // src+0x00 -> dst+0x00
            lrDst.miBufferSize       = mpReplayModule->mapSerialisers[liId]->miBufferSize;        // src+0x0C -> dst+0x04
            lrDst.miBufferUsed       = mpReplayModule->mapSerialisers[liId]->miBufferUsed;        // src+0x10 -> dst+0x0C
            lrDst.miBufferRead       = mpReplayModule->mapSerialisers[liId]->miBufferRead;        // src+0x14 -> dst+0x10
            lrDst.meId               = mpReplayModule->mapSerialisers[liId]->meId;                // src+0x28 -> dst+0x14
            lrDst.meContext          = mpReplayModule->mapSerialisers[liId]->meContext;           // src+0x2C -> dst+0x18
            lrDst.miStaticBufferSize = mpReplayModule->mapSerialisers[liId]->miStaticBufferSize;  // src+0x24 -> dst+0x08

            ++miCurrSerialisers;
        }
    }

    // ----------------------------------------------------------------------------
    // PostUpdateRecord @0x82652E38 -- while recording with the streams open, reset the three usage
    // graphs' range to 0..100 and push the write stream's current ring usage into each. DWARF
    // BrnReplayDebugComponent.cpp:757..770 (PS3 line sequence): the state and stage tests, the graph
    // limits (:761 / :762), lfValue (:764) from GetBufferUsage (:769), Push (:770). The X360 stream
    // reports three values through one callee (0x82650BC0, three result slots 0x50 / 0x54 / 0x58(r1)
    // pushed to the +0x2C / +0x30 / +0x34 graphs), so lfValue has two siblings here.
    // ----------------------------------------------------------------------------
    void DebugComponent::PostUpdateRecord()
    {
        if (mpReplayModule->GetState() == E_STREAM_STATE_RECORDING && mpReplayModule->GetStreamStage() == E_STREAM_STAGE_OPEN)
        {
            // 0.0f = 0x82001CC0, 100.0f = 0x820049E0
            mpWriteSlotsUsedGraph->mfMin = 0.0f;
            mpWriteSlotsUsedGraph->mfMax = 100.0f;   // 0x820049E0
            mpWriteBufferUsedGraph->mfMin = 0.0f;
            mpWriteBufferUsedGraph->mfMax = 100.0f;   // 0x820049E0
            mpReadGraph->mfMin = 0.0f;
            mpReadGraph->mfMax = 100.0f;   // 0x820049E0

            // PROVISIONAL NAMES lfSecondaryValue / lfTertiaryValue: DWARF lists lfValue only (PS3 reads one value).
            // DWARF's callee is DiskWriteStream::GetBufferUsage() returning one float32_t (BrnReplayDiskWriteStream.h:111),
            // so it shows no record or array of results to take the form from. ARTIST's X360 callee 0x82650BC0 takes
            // three result addresses (r4 / r5 / r6 = 0x50 / 0x54 / 0x58(r1), storage the call itself requires) and the
            // second and third are pushed to the other two graphs (Push calls 0x82652ECC / 0x82652EDC / 0x82652EEC): the names stay provisional.
            f32 lfValue;
            f32 lfSecondaryValue;
            f32 lfTertiaryValue;
            mpReplayModule->GetWriteStream()->mpStream->GetBufferUsage(&lfValue, &lfSecondaryValue, &lfTertiaryValue);
            mpWriteSlotsUsedGraph->mBuffer.Push(&lfValue);
            mpWriteBufferUsedGraph->mBuffer.Push(&lfSecondaryValue);
            mpReadGraph->mBuffer.Push(&lfTertiaryValue);
        }
    }

    // ----------------------------------------------------------------------------
    // OnActivate @0x8264F9F8 -- register the overlay's menu items (the Show HUD /
    // auto-start toggles + the six action buttons) and clear the three usage graphs.
    // ----------------------------------------------------------------------------
    void DebugComponent::OnActivate()
    {
        CGS_ASSERT_STREAM_AT(mpReplayModule != 0, "No replay module\n", "..\\..\\..\\GameSource\\Replays/BrnReplayDebugComponent.cpp", 788);

        RegisterVariable(&mbShowHud, "Show HUD");
        RegisterVariable(mpReplayModule->GetAutoStartFlagPtr(), "Enable auto-start");

        RegisterFunction(&DebugComponent::StartPlayingCB,      this, "Start Playing");
        RegisterFunction(&DebugComponent::StopPlayingCB,       this, "Stop Playing");
        RegisterFunction(&DebugComponent::StartRecordingCB,    this, "Start Recording");
        RegisterFunction(&DebugComponent::StopRecordingCB,     this, "Stop Recording");
        RegisterFunction(&DebugComponent::MarkActionReplayCB,  this, "Mark Action Replay");
        RegisterFunction(&DebugComponent::StartActionReplayCB, this, "Start/Stop Action Replay");

        ClearGraph(mpWriteSlotsUsedGraph);
        ClearGraph(mpWriteBufferUsedGraph);
        ClearGraph(mpReadGraph);
    }

    // ----------------------------------------------------------------------------
    // Action callbacks @0x8264BFF0..0x8264C048 -- each sets a one-shot request flag
    // on the replay module. The void* user-data is the owning DebugComponent.
    // ----------------------------------------------------------------------------
    void DebugComponent::StartPlayingCB(void* lpUserData)
    {
        static_cast<DebugComponent*>(lpUserData)->mpReplayModule->RequestStartPlaying();
    }
    void DebugComponent::StopPlayingCB(void* lpUserData)
    {
        static_cast<DebugComponent*>(lpUserData)->mpReplayModule->RequestStopPlaying();
    }
    void DebugComponent::StartRecordingCB(void* lpUserData)
    {
        static_cast<DebugComponent*>(lpUserData)->mpReplayModule->RequestStartRecording();
    }
    void DebugComponent::StopRecordingCB(void* lpUserData)
    {
        static_cast<DebugComponent*>(lpUserData)->mpReplayModule->RequestStopRecording();
    }
    void DebugComponent::MarkActionReplayCB(void* lpUserData)
    {
        static_cast<DebugComponent*>(lpUserData)->mpReplayModule->RequestMarkActionReplay();
    }
    void DebugComponent::StartActionReplayCB(void* lpUserData)
    {
        static_cast<DebugComponent*>(lpUserData)->mpReplayModule->RequestStartActionReplay();
    }
    void DebugComponent::AutoStartChangeCB(void* /*lpUserData*/, void* /*lpValue*/)
    {
        // X360: no-op forwarder in this build (the bool is driven directly by the menu).
    }
}
