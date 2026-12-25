#include "GameShared/GameClasses/Network/Debug Components/CgsNetworkPlayerManagerDebugComponent.h"

#include <cstdlib>                                                                    // qsort
#include "GameShared/GameClasses/Core/CgsAssert.h"                                    // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"                          // CgsDev::StrStream
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"          // CgsDev::DebugUI::StringList
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                  // CgsNetwork::PlayerManager
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"                  // CgsNetwork::NetworkPlayer (GetRegisteredSendMessage)
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h"            // CgsNetwork::Message
#include "GameShared/GameClasses/Network/Packeting/CgsCompressionAndEncryptionUtils.h" // bandwidth ledger lookup
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // CgsDev::Debug2DImmediateRender (DrawBar: DrawLine + GetVirtualScreenSize + RGBA/Vector2)
#include "rw/math/vpu/vector2_operation.h"                                              // vpu::operator- / operator* (DrawBar)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::PlayerManagerDebugComponent::_QSortMessageAndMax  @ 0x8287F370
//   CgsNetwork::PlayerManagerDebugComponent::OnActivate           @ 0x8287F278
//   CgsNetwork::PlayerManagerDebugComponent::DrawRow              @ 0x82893B50
//   CgsNetwork::PlayerManagerDebugComponent::RenderHUD            @ 0x82893C88
//   CgsNetwork::PlayerManagerDebugComponent::DrawBar              @ 0x8288BA28

// The three shared debug-HUD draw helpers DrawBar dispatches to. They live in their own TUs (the
// X360 bl's them directly); declared here so the compile gate sees their shape, mirroring the
// sibling DebugComponent reconstructions.
//
//   Debug2DImmediateRender::DrawText(text, x, y, scale, colour) (X360 0x82824048, which IDA names
//     "MaybeDrawText"): packs (x, y) into a Vector2 and calls the Vector2 overload.

namespace CgsNetwork
{
    // DWARF CgsNetworkPlayerManagerDebugComponent.cpp:26/27: the graph scale the bandwidth bars
    // start with (kbps at full width) and the budget they are coloured against
    // (ARTIST .rdata 0x820E9584 / 0x820E9648).
    const f32 KF_MAX_BANDWIDTH_ON_GRAPH = 256.0f;
    const f32 KF_MAX_BANDWIDTH          = 128.0f;

    namespace
    {
        // Exact two-entry ARTIST table at 0x820E964C. The console data has no null-name terminator;
        // the registered range is 0..1. Keep the original table extent instead of appending a row.
        const CgsDev::DebugUI::StringList KA_AVERAGE_TYPES[2] =
        {
            { CompressionAndEncryptionUtils::E_AVERAGE_OVER_SECOND, "Average Over Last Second" },
            { CompressionAndEncryptionUtils::E_MAX_OVER_SECOND, "Maximum Over Second"      },
        };
    }

    void PlayerManagerDebugComponent::Construct(PlayerManager* lpPlayerManager)
    {
        CgsDev::DebugComponent::Construct();
        mpPlayerManager               = lpPlayerManager;
        Register();
        mbDrawBandwidthUsage          = false;
        mbShowUsedRegisteredMessages  = false;
        miAverageType                 = 0;
        mfMaxBandwidthForGraph        = KF_MAX_BANDWIDTH_ON_GRAPH;
        mfMaxBandwidth                = KF_MAX_BANDWIDTH;
    }

    void PlayerManagerDebugComponent::Prepare()
    {
        mfMaxBandwidthForGraph        = KF_MAX_BANDWIDTH_ON_GRAPH;
        mfMaxBandwidth                = KF_MAX_BANDWIDTH;
        mbDrawBandwidthUsage          = false;
        mbShowUsedRegisteredMessages  = false;
        miAverageType                 = 0;
    }

    void PlayerManagerDebugComponent::Release()
    {
        mfMaxBandwidthForGraph        = KF_MAX_BANDWIDTH_ON_GRAPH;
        mfMaxBandwidth                = KF_MAX_BANDWIDTH;
        mbDrawBandwidthUsage          = false;
        mbShowUsedRegisteredMessages  = false;
        miAverageType                 = 0;
    }

    void PlayerManagerDebugComponent::Destruct()
    {
        mfMaxBandwidthForGraph        = KF_MAX_BANDWIDTH_ON_GRAPH;
        mfMaxBandwidth                = KF_MAX_BANDWIDTH;
        mpPlayerManager               = 0;
        mbDrawBandwidthUsage          = false;
        mbShowUsedRegisteredMessages  = false;
        miAverageType                 = 0;
        CgsDev::DebugComponent::Destruct();
    }

    // qsort comparator: descending order by miMaxBytes (larger first).
    // X360 0x8287F370 -- reads the int32 field at +4 (miMaxBytes) of each MessageTypeAndMax.
    //   lwz r11,4(r3); lwz r10,4(r4); cmpw cr6,r11,r10 (SIGNED)
    //   ble ->L1; else return -1        (r11 > r10  -> -1)
    //   L1: li r3,1; bltlr cr6           (r11 < r10  ->  1)
    //       li r3,0; blr                 (r11 == r10 ->  0)
    int PlayerManagerDebugComponent::_QSortMessageAndMax(const void* lpA, const void* lpB)
    {
        const s32 liMaxA = static_cast<const MessageTypeAndMax*>(lpA)->miMaxBytes;
        const s32 liMaxB = static_cast<const MessageTypeAndMax*>(lpB)->miMaxBytes;

        if (liMaxA > liMaxB)
        {
            return -1;
        }
        if (liMaxA < liMaxB)
        {
            return 1;
        }
        return 0;
    }

    // ================================================================================================
    // OnActivate  @ 0x8287F278
    // ------------------------------------------------------------------------------------------------
    // Register the bandwidth-HUD debug-menu surface: the two on-screen toggles, the graph/absolute
    // max-bandwidth floats (the graph max clamped to [10, 3000] in steps of 10), and the "Measurement
    // Type" enum (instant vs running average), whose option labels come from KA_AVERAGE_TYPES.
    // The X360 sub_8282D800/D6B0/D720/F598 helpers are the RegisterVariable / SetRange overloads.
    // ================================================================================================
    void PlayerManagerDebugComponent::OnActivate()
    {
        RegisterVariable(&mbDrawBandwidthUsage, "Draw Bandwidth usage on screen");
        RegisterVariable(&mbShowUsedRegisteredMessages, "Show Used registered messages");

        RegisterVariable(&mfMaxBandwidthForGraph, "Max bandwidth for graph");
        SetRange(&mfMaxBandwidthForGraph, 10.0f, 3000.0f);
        SetStep(&mfMaxBandwidthForGraph, 10.0f);

        RegisterVariable(&mfMaxBandwidth, "Max bandwidth");

        RegisterVariable(&miAverageType, "Measurement Type");
        SetRange(&miAverageType, 0, 1);
        SetOptions(&miAverageType, KA_AVERAGE_TYPES);
    }

    // ================================================================================================
    // DrawRow  @ 0x82893B50
    // ------------------------------------------------------------------------------------------------
    // Build one message-type row's label into a stack StrStream, then forward it (with the row's
    // max byte count converted to kbps) to DrawBar. Message-type 0 is the ACK/NACK aggregate,
    // message-type 44 is the packet headers row, and everything else names its registered send
    // message via the message's vtable name slot.
    // ================================================================================================
    void PlayerManagerDebugComponent::DrawRow(s32 liBarIndex, s32 liMessageType, s32 liBytesUsedForMessage,
                                              NetworkPlayer* lpNetworkPlayer,
                                              CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        char lacBuffer[128];
        CgsDev::StrStream lStringStream(lacBuffer, sizeof(lacBuffer));

        if (liMessageType != 0)
        {
            if (liMessageType != 44)
            {
                lStringStream << lpNetworkPlayer->GetRegisteredSendMessage(liMessageType)->GetName();
            }
            else
            {
                lStringStream << "HEADERS";
            }
        }
        else
        {
            lStringStream << "ACK / NACKS";
        }

        lStringStream << " (kbps)\n";

        DrawBar(liBarIndex, lacBuffer, 0.0f, mfMaxBandwidth, mfMaxBandwidthForGraph,
                BytesToKiloBits(liBytesUsedForMessage), lpDisplay);
    }

    // ================================================================================================
    // RenderHUD  @ 0x82893C88
    // ------------------------------------------------------------------------------------------------
    // The network bandwidth overlay. When mbDrawBandwidthUsage is set it draws four aggregate bars
    // (the CompAndEnc application total plus the three DirtySock send tallies). When
    // mbShowUsedRegisteredMessages is set it then lists the first remote player's per-message-type
    // byte usage -- sorted largest-first in running-average mode, or in message-type order in instant
    // mode -- skipping the empty rows.
    //
    // Bandwidth counts use the all-players row. The first remote player provides the message names.
    // ================================================================================================
    void PlayerManagerDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        s32 liBarIndex = 0;
        s32 liMessageType;
        s32 liAppUsed;

        const CompressionAndEncryptionUtils::ESendRecvBandwidth meBandwidthType =
            CompressionAndEncryptionUtils::E_SEND_BANDWIDTH;
        const s32 miPlayerIndex = CompressionAndEncryptionUtils::KI_ALL_PLAYERS;

        if (mbDrawBandwidthUsage)
        {
            // Bar 0: the CompAndEnc application bandwidth = the "all message types" aggregate cell
            // (last-second average, send direction, all players, all message types).
            liAppUsed = mCompressionUtils.GetBandwidthUsedInBytes(
                CompressionAndEncryptionUtils::E_AVERAGE_OVER_SECOND, meBandwidthType, miPlayerIndex,
                CompressionAndEncryptionUtils::KE_ALL_MESSAGE_TYPES);
            DrawBar(0, "CompAndEnc Application Bandwidth (kpbs)", 0.0f,
                    mfMaxBandwidth, mfMaxBandwidthForGraph, BytesToKiloBits(liAppUsed), lpDisplay);

            // PS3 lines :230..:232: each tally is read in the bar's own statement.
            DrawBar(1, "DirtySock Application Bandwidth (kpbs)", 0.0f,
                    mfMaxBandwidth, mfMaxBandwidthForGraph,
                    BytesToKiloBits(mpPlayerManager->GetTotalBytesSentToDirtySock()), lpDisplay);

            DrawBar(2, "DirtySock Actual Bandwidth (kbps)", 0.0f,
                    mfMaxBandwidth, mfMaxBandwidthForGraph,
                    BytesToKiloBits(mpPlayerManager->GetTotalBytesSent()), lpDisplay);

            DrawBar(3, "DirtySock Estimated Bandwidth with estimated overhead (kbps)", 0.0f,
                    mfMaxBandwidth, mfMaxBandwidthForGraph,
                    BytesToKiloBits(mpPlayerManager->GetTotalBytesSentWithOverhead()), lpDisplay);

            liBarIndex = 4;
        }

        if (mbShowUsedRegisteredMessages)
        {
            NetworkPlayerID lPlayerID = -1;
            if (mpPlayerManager->GetNextRemotePlayerID(&lPlayerID))
            {
                NetworkPlayer* lpNetworkPlayer = mpPlayerManager->GetPlayerByID(lPlayerID);
                CGS_ASSERT_AT(lpNetworkPlayer != 0, "lpNetworkPlayer", "..\\..\\..\\GameShared\\GameClasses\\Network/Debug Components/CgsNetworkPlayerManagerDebugComponent.cpp", 246);

                if (miAverageType == CompressionAndEncryptionUtils::E_AVERAGE_OVER_SECOND)
                {
                    // Instant view: draw each message type in order, skipping the empty ones.
                    for (liMessageType = 0; liMessageType <= 44; ++liMessageType)
                    {
                        const s32 liBytesUsedForMessage = mCompressionUtils.GetBandwidthUsedInBytes(
                            static_cast<CompressionAndEncryptionUtils::EAverageType>(miAverageType), meBandwidthType,
                            miPlayerIndex, liMessageType);
                        if (liBytesUsedForMessage > 0)
                        {
                            DrawRow(liBarIndex, liMessageType, liBytesUsedForMessage, lpNetworkPlayer, lpDisplay);
                            ++liBarIndex;
                        }
                    }
                }
                else
                {
                    // Running-average view: collect each message type's max byte count, sort them
                    // largest-first, then draw the non-empty rows in that order.
                    MessageTypeAndMax laTypeAndMax[45];
                    for (liMessageType = 0; liMessageType <= 44; ++liMessageType)
                    {
                        laTypeAndMax[liMessageType].meMessageType = static_cast<EMessageType>(liMessageType);
                        laTypeAndMax[liMessageType].miMaxBytes = mCompressionUtils.GetBandwidthUsedInBytes(
                            static_cast<CompressionAndEncryptionUtils::EAverageType>(miAverageType), meBandwidthType,
                            miPlayerIndex, liMessageType);
                    }

                    qsort(laTypeAndMax, 44, sizeof(MessageTypeAndMax), _QSortMessageAndMax);

                    for (s32 liIndex = 0; liIndex <= 44; ++liIndex)
                    {
                        if (laTypeAndMax[liIndex].miMaxBytes <= 0)
                        {
                            break;
                        }
                        DrawRow(liBarIndex, laTypeAndMax[liIndex].meMessageType, laTypeAndMax[liIndex].miMaxBytes,
                                lpNetworkPlayer, lpDisplay);
                        ++liBarIndex;
                    }
                }
            }
        }
    }

    // ================================================================================================
    // DrawBar  @ 0x8288BA28
    // ------------------------------------------------------------------------------------------------
    // Draw one labelled bandwidth bar for HUD row liBarIndex: the row label (top line), a filled bar whose
    // length is the value's fraction of the graph's full scale, the numeric value beneath the label,
    // and a vertical marker line at the target threshold.
    //
    // Names and locals are DWARF's (CgsNetworkPlayerManagerDebugComponent.cpp:317-366). Rows are 30px
    // tall: the label sits at y = index*15*2 + 50 (ARTIST 0x8288BB84..0x8288BB88), the value and the bar
    // on the line 15px below. The bar spans (screen - 100) * (actual / max) from the 50px left margin
    // (0x8288BA74..0x8288BB04); it is red once actual >= target and green below (0x8288BB14..0x8288BB48).
    // The marker line is at (screen - 100) * (target / max) (0x8288BC24..0x8288BC84), start (x, row y),
    // end (x, bottom y) (DrawLine's v1 / v2 at 0x8288BCB8 / 0x8288BCC0). lfMinValue is never read.
    //
    // The 100.0 inset is subtracted from the x lane as a VecFloat (DWARF operator-<VectorAxisX>, ARTIST
    // 0x8288BAB8..0x8288BAF0: stfs 100 + three zero words, lvx128, vspltw, vsubfp).
    // ================================================================================================
    void PlayerManagerDebugComponent::DrawBar(s32 liBarIndex, const char* lpBarText, f32 lfMinValue,
                                              f32 lfTargetValue, f32 lfMaxValue, f32 lfActualValue,
                                              CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        // DWARF CgsNetworkPlayerManagerDebugComponent.cpp:317-319; values read from the image:
        // 50.0f 0x820138DC, 100.0f 0x820049E0, 15.0f 0x820EEA40.
        // ARTIST reloads 50.0 and 15.0 at each use (0x8288BB6C, 0x8288BB94, 0x8288BBBC, 0x8288BBFC) and keeps 100.0 in
        // f25 (0x8288BA5C): the first two are static constants.
        static const f32 KI_MIN_OFFSET = 50.0f;
        const f32        KI_BAR_WIDTH  = 100.0f;
        static const f32 KI_TEXT_WIDTH = 15.0f;

        f32 lfBandwidthAsFractionOfMax = lfActualValue / lfMaxValue;
        Vector2 lfScreenSize = lpDisplay->GetVirtualScreenSize();
        f32 lfUpperBarPosition =
            (lfScreenSize.X() - KI_BAR_WIDTH) * lfBandwidthAsFractionOfMax;
        char lacBuffer[128];
        CgsDev::StrStream lStringStream(lacBuffer, sizeof(lacBuffer));
        CgsDev::RGBA lColour;
        CgsDev::RGBA lWhite(255, 255, 255, 255);

        // Green under the target, red from it on (ARTIST 0x8288BB3C bge -> 0xFF0000FF).
        if (lfActualValue < lfTargetValue)
        {
            lColour = rw::RGBA(0, 128, 0, 255);
        }
        else
        {
            lColour = rw::RGBA(255, 0, 0, 255);
        }

        lpDisplay->DrawText(lpBarText, KI_MIN_OFFSET,
                            KI_MIN_OFFSET + (liBarIndex * KI_TEXT_WIDTH) + (liBarIndex * KI_TEXT_WIDTH),
                            KI_TEXT_WIDTH, lWhite);
        lpDisplay->DrawBox(KI_MIN_OFFSET,
                           KI_MIN_OFFSET + (liBarIndex * KI_TEXT_WIDTH) + ((liBarIndex + 1) * KI_TEXT_WIDTH),
                           lfUpperBarPosition + KI_MIN_OFFSET,
                           KI_MIN_OFFSET + ((liBarIndex + 1) * KI_TEXT_WIDTH) + ((liBarIndex + 1) * KI_TEXT_WIDTH),
                           lColour);
        lStringStream << lfActualValue << "\n";
        lpDisplay->DrawText(lacBuffer, KI_MIN_OFFSET,
                            KI_MIN_OFFSET + (liBarIndex * KI_TEXT_WIDTH) + ((liBarIndex + 1) * KI_TEXT_WIDTH),
                            KI_TEXT_WIDTH, lWhite);

        f32 lfTargetLineXPosScreenSpace =
            (lfScreenSize.X() - KI_BAR_WIDTH) * (lfTargetValue / lfMaxValue);
        Vector2 lLineStart(lfTargetLineXPosScreenSpace,
                           KI_MIN_OFFSET + (liBarIndex * KI_TEXT_WIDTH) + ((liBarIndex + 1) * KI_TEXT_WIDTH));
        Vector2 lLineFinish(lfTargetLineXPosScreenSpace,
                            KI_MIN_OFFSET + ((liBarIndex + 1) * KI_TEXT_WIDTH) + ((liBarIndex + 1) * KI_TEXT_WIDTH));
        lpDisplay->DrawLine(lLineStart, lLineFinish, rw::RGBA(0, 0, 255, 255));
    }
}
