#ifndef BRN_ROUTE_H
#define BRN_ROUTE_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // GetNode's streamed assert
#include "types.hpp"
#include "BrnCommonTypes.h"
#include "rw/math/vpu/vector2_operation.h"   // Vector2 operator!= (AddNode)
#include <cstddef>

namespace BrnAI
{
// DecFIGS BrnRoute.h:50..89; ARTIST AddNode @827642A0 and the AStar/
// extrapolated-route producers attest scalar 16-byte records, aligned to four.
// The final byte is ordinary tail padding, not a fourth vector component.
struct RouteNode
{
    f32 mfPositionX;
    f32 mfPositionZ;
    f32 mfDistanceLeft;
    u16 muSectionIndex;
    u8  muPortalIndex;

    // Inlined in ARTIST BuildRoute @8277F930 and ProcessExtrapolatedRoute @8278C4C8.
    void Construct(f32 lfX, f32 lfZ, u16 luSectionIndex, u8 luPortalIndex)
    {
        mfPositionX = lfX;
        mfPositionZ = lfZ;
        muSectionIndex = luSectionIndex;
        muPortalIndex = luPortalIndex;
        mfDistanceLeft = 0.0f;
    }
    f32 GetPositionX() const { return mfPositionX; }
    f32 GetPositionZ() const { return mfPositionZ; }
    Vector2 GetPosition() const { return Vector2(mfPositionX, mfPositionZ); }
    Vector3 GetPositionWithZeroY() const { return Vector3(mfPositionX, 0.0f, mfPositionZ); }   // DWARF h:69; w lane int 0 (ARTIST 0x82773704)
    u16 GetSectionIndex() const { return muSectionIndex; }
    u8 GetPortalIndex() const { return muPortalIndex; }
    f32 GetDistanceLeft() const { return mfDistanceLeft; }
    void SetDistanceLeft(f32 lfDistance) { mfDistanceLeft = lfDistance; }

    // Existing native readers use these names for the same original scalars.
    f32 GetX() const { return GetPositionX(); }
    f32 GetY() const { return GetPositionZ(); }
    f32 GetDistanceToCheckpoint() const { return GetDistanceLeft(); }
};

// ARTIST has 320 scalar nodes, then the three words at 1400/1404/1408.
// DecFIGS names RouteNode[320], not an aligned SIMD vector array. The extent
// is 140C: AICar's Aggressiveness and RouteResponse's owner id follow there.
struct Route
{
    static const s32 KI_MAX_NODES = 320;
    enum Status
    {
        E_STATUS_UNINITIALISED = 0,
        E_STATUS_COMPLETE = 1,
        E_STATUS_PARTIAL = 2,
        E_STATUS_BLOCKED = 3,
    };

    void Construct() // DecFIGS :113, PS3 h:256..:258; inlined in AIModule::OnModeStart 0x82791FB4
    {
        meStatus = E_STATUS_UNINITIALISED;
        miNodeCount = 0;
        miDefaultStartNode = 0;
    }
    void Construct(const Route* lpRoute); // ARTIST 82767B28; DecFIGS :124
    bool Prepare(s32 liDefaultStartNode); // ARTIST 82767B98
    // DecFIGS BrnRoute.h:120. ARTIST OnModeEnd 0x8277BBE4–0x8277BBE8.
    void Destruct()
    {
        meStatus = E_STATUS_UNINITIALISED;
        miNodeCount = 0;
    }
    // ARTIST 827642A0; DecFIGS :128. Header-inline: the PS3 line table puts the body at BrnRoute.h:289..:294.
    bool AddNode(const RouteNode& lrNode)
    {
        if (miNodeCount < KI_MAX_NODES)
        {
            // A node at the last node's position is not stored again (vcmpeqfp. at 0x82764314 over the two positions).
            if ((miNodeCount == 0) || (lrNode.GetPosition() != maNodes[miNodeCount - 1].GetPosition()))
            {
                maNodes[miNodeCount] = lrNode;
                ++miNodeCount;
            }
            return true;
        }

        return false;
    }

    s32 GetNodeCount() const { return miNodeCount; }
    s32 GetDefaultStartNode() const { return miDefaultStartNode; }
    Status GetStatus() const { return meStatus; }
    // DecFIGS :148, header-inline (PS3 lines BrnRoute.h:339..:342): a blocked route has no nodes.
    void SetStatus(Status leStatus)
    {
        meStatus = leStatus;
        if (leStatus == E_STATUS_BLOCKED)
        {
            miNodeCount = 0;
        }
    }
    const RouteNode* GetNode(s32 liNodeIndex) const; // ARTIST8230F4D0
    // DecFIGS BrnRoute.h:151. An empty route has no distance: ARTIST's RaceBalancingRoute::Prepare assert text is just
    // "lpRoute->GetDistance() != 0.0f" (BrnRaceBalancingRoute.cpp:58) yet tests the node count first, and
    // BridgeWorldToGameState 0x823E5508..0x823E551C reads the count, then maNodes[0] or 0.0f (f31).
    f32 GetDistance() const { return (GetNodeCount() > 0) ? maNodes[0].GetDistanceLeft() : 0.0f; }

    RouteNode maNodes[KI_MAX_NODES];
    s32 miNodeCount;
    s32 miDefaultStartNode;
    Status meStatus;

private:
    static void _AssertLayout();
};
}

namespace BrnAI {
// ARTIST8230F4D0: report an invalid index, then return the indexed node.
inline const RouteNode* Route::GetNode(s32 liNodeIndex) const
{
    if (liNodeIndex < 0 || liNodeIndex >= miNodeCount)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        lStream << "Error accesing route node: index = " << liNodeIndex
                << ", node count = " << miNodeCount << "\n";
        CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
            CGS_ASSERT_LOCATION("..\\..\\..\\GameSource\\World/AI/Route/BrnRoute.h", 325));
        CgsDev::Assert::EndAssert();
    }
    return &maNodes[liNodeIndex];
}
}

#endif
