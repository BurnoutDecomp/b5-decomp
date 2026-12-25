#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupListSpatialMap.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoup.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupList.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupSpacialNode.h"

#define CGS_ARTIST_SPATIAL_MAP_BUILD_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\Primitives/PolygonSoup/CgsPolygonSoupListSpatialMap.cpp"

// CgsGeometric::PolygonSoupListSpatialMap::BuildSpacialPartition, ARTIST 0x82841740 (9,020 bytes),
// DWARF CgsPolygonSoupListSpatialMap.cpp:167. Locals and their scopes are DWARF's; the statement order is
// the PS3 line table's (line numbers below); every message and assert line is read from ARTIST.
//
// It builds a uniform quadtree over XZ with the full extent in Y. Level L is a (1 << L) x (1 << L) grid of
// nodes laid out [liX * width + liZ]; a node's four children in the next level are (2X, 2Z), (2X+1, 2Z),
// (2X, 2Z+1), (2X+1, 2Z+1). The bottom level's nodes index the leaves instead (one leaf per polygon soup),
// filled in two passes: count, then store. Every box is then refitted from the bottom level up, starting
// from the node's own centre, so a node without children collapses to a point.
// The grid pass gives the bottom nodes four child indices too, so the counting pass adds to that four (0x828421C8
// stores it, 0x82842F58..0x82842F60 increments it) and every bottom array has four entries to spare.

namespace CgsGeometric
{
    void PolygonSoupListSpatialMap::BuildSpacialPartition(CgsMemory::LinearMalloc* lpAllocator, s32 liNumLevels, s32 liQueryBufferSize)
    {
        CGS_ASSERT_STREAM_AT(lpAllocator != NULL, "No allocator specified\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 172);
        CGS_ASSERT_STREAM_AT(liNumLevels >= 1 && liNumLevels <= KI_MAX_LEVELS, "Num levels must be between 1 and 8\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 173);

        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "Building spacial partition\n";
        }

        s32 liSoupList;
        s32 liTotalSoups;
        s32 liLevelSize;
        s32 liLevelIndex;
        s32 liSoupIndex;
        s32 liLevelWidth;
        PolygonSoupSpacialNode* lpNodes;
        s32 liNode;
        PolygonSoupLeafNode* lpLeafNodes;
        Vector3 lMin;
        Vector3 lMax;

        lMin.SetZero();
        lMax.SetZero();

        lpAllocator->SetAlignment(16);

        // :196, one leaf per polygon soup.
        liTotalSoups = 0;
        for (liSoupList = 0; liSoupList < miNumSoupLists; ++liSoupList)
        {
            liTotalSoups += GetPolySoupList(liSoupList)->GetNumPolygonSoups();
        }

        // :202, one grid of nodes per level.
        for (liLevelIndex = 0, liLevelSize = 1; liLevelIndex < liNumLevels; ++liLevelIndex, liLevelSize *= 4)
        {
            mapParentNodes[liLevelIndex] = lpAllocator->MallocArray<PolygonSoupSpacialNode>(liLevelSize);
            maiParentNodeCounts[liLevelIndex] = liLevelSize;
            CGS_ASSERT_STREAM_AT(mapParentNodes[liLevelIndex] != NULL, "Failed to allocate parent node array " << liLevelIndex << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 206);
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "Allocated parent node level " << liLevelIndex << ", Used: " << lpAllocator->GetUsage() << ", Free: " << lpAllocator->GetFreeMemory() << "\n";
            }
        }

        lpLeafNodes = lpAllocator->MallocArray<PolygonSoupLeafNode>(liTotalSoups);
        miLeafNodeCount = liTotalSoups;
        CGS_ASSERT_STREAM_AT(lpLeafNodes != NULL, "Failed to allocate " << liTotalSoups << " leaf nodes\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 213);
        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "Allocated " << liTotalSoups << " leaf nodes, Used: " << lpAllocator->GetUsage() << ", Free: " << lpAllocator->GetFreeMemory() << "\n";
        }

        // :218, fill the leaves and grow the world box. The leaves are counted again (0x82841E48, 0x82841F74).
        liTotalSoups = 0;
        for (liSoupList = 0; liSoupList < miNumSoupLists; ++liSoupList)
        {
            const PolygonSoupList* lpList = GetPolySoupList(liSoupList);
            for (liSoupIndex = 0; liSoupIndex < lpList->GetNumPolygonSoups(); ++liSoupIndex)
            {
                PolygonSoupLeafNode& lNode = lpLeafNodes[liTotalSoups];
                lNode.mBox = lpList->GetAxisAlignedBox(liSoupIndex);
                lNode.mpPolygonSoup = lpList->GetPolygonSoup(liSoupIndex);
                lNode.mu16PolygonSoupSize = lNode.mpPolygonSoup->mu16SoupSize;
                ++liTotalSoups;
                lMin = rw::math::vpu::Min(lNode.mBox.GetMin(), lMin);
                lMax = rw::math::vpu::Max(lNode.mBox.GetMax(), lMax);
            }
        }

        Vector3 lBoxSize;

        // :243, lay out every level's grid and its child indices.
        for (liLevelIndex = 0, liLevelWidth = 1; liLevelIndex < liNumLevels; ++liLevelIndex, liLevelWidth *= 2)
        {
            lBoxSize = Vector3((lMax.GetX() - lMin.GetX()) / static_cast<f32>(liLevelWidth),
                               lMax.GetY() - lMin.GetY(),
                               (lMax.GetZ() - lMin.GetZ()) / static_cast<f32>(liLevelWidth));

            PolygonSoupSpacialNode* lpNode = mapParentNodes[liLevelIndex];
            for (s32 liX = 0; liX < liLevelWidth; ++liX)
            {
                for (s32 liZ = 0; liZ < liLevelWidth; ++liZ)
                {
                    Vector3 lBoxMin = Vector3(lMin.GetX() + lBoxSize.GetX() * static_cast<f32>(liX),
                                              lMin.GetY(),
                                              lMin.GetZ() + lBoxSize.GetZ() * static_cast<f32>(liZ));
                    Vector3 lBoxMax = lBoxMin + lBoxSize;
                    lpNode->mu16NumIndices = 4;
                    lpNode->mpaIndices = lpAllocator->MallocArray<u16>(4);
                    lpNode->mBox.Set(lBoxMin, lBoxMax);
                    s32 liSubLevelWidth = liLevelWidth * 2;
                    lpNode->mpaIndices[0] = static_cast<u16>((liX * 2) * liSubLevelWidth + (liZ * 2));
                    lpNode->mpaIndices[1] = static_cast<u16>((liX * 2 + 1) * liSubLevelWidth + (liZ * 2));
                    lpNode->mpaIndices[2] = static_cast<u16>((liX * 2) * liSubLevelWidth + (liZ * 2 + 1));
                    lpNode->mpaIndices[3] = static_cast<u16>((liX * 2 + 1) * liSubLevelWidth + (liZ * 2 + 1));
                    CGS_ASSERT_STREAM_AT(lpNode->mpaIndices[0] < liSubLevelWidth * liSubLevelWidth, "Index 0 is out of range: Index=" << lpNode->mpaIndices[0] << ", Level Size=" << liSubLevelWidth * liSubLevelWidth << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 268);
                    CGS_ASSERT_STREAM_AT(lpNode->mpaIndices[1] < liSubLevelWidth * liSubLevelWidth, "Index 1 is out of range: Index=" << lpNode->mpaIndices[1] << ", Level Size=" << liSubLevelWidth * liSubLevelWidth << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 269);
                    CGS_ASSERT_STREAM_AT(lpNode->mpaIndices[2] < liSubLevelWidth * liSubLevelWidth, "Index 2 is out of range: Index=" << lpNode->mpaIndices[2] << ", Level Size=" << liSubLevelWidth * liSubLevelWidth << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 270);
                    CGS_ASSERT_STREAM_AT(lpNode->mpaIndices[3] < liSubLevelWidth * liSubLevelWidth, "Index 3 is out of range: Index=" << lpNode->mpaIndices[3] << ", Level Size=" << liSubLevelWidth * liSubLevelWidth << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 271);
                    ++lpNode;
                }
            }
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "Allocated indices for level " << liLevelIndex << ", Used: " << lpAllocator->GetUsage() << ", Free: " << lpAllocator->GetFreeMemory() << "\n";
            }
        }

        // :282, bucket the leaves into the bottom level.
        liLevelWidth = 1 << (liNumLevels - 1);
        liLevelSize = liLevelWidth * liLevelWidth;
        lBoxSize = Vector3((lMax.GetX() - lMin.GetX()) / static_cast<f32>(liLevelWidth),
                           lMax.GetY() - lMin.GetY(),
                           (lMax.GetZ() - lMin.GetZ()) / static_cast<f32>(liLevelWidth));
        lpNodes = mapParentNodes[liNumLevels - 1];

        for (liSoupIndex = 0; liSoupIndex < liTotalSoups; ++liSoupIndex)
        {
            s32 liX = static_cast<s32>(static_cast<f32>((lpLeafNodes[liSoupIndex].mBox.GetCentrePos().GetX() - lMin.GetX()) / lBoxSize.GetX()));
            s32 liZ = static_cast<s32>(static_cast<f32>((lpLeafNodes[liSoupIndex].mBox.GetCentrePos().GetZ() - lMin.GetZ()) / lBoxSize.GetZ()));
            liNode = liX * liLevelWidth + liZ;
            CGS_ASSERT_STREAM_AT(liX >= 0 && liX < liLevelWidth, "X is out of range: liX=" << liX << ", liLevelWidth=" << liLevelWidth << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 296);
            CGS_ASSERT_STREAM_AT(liZ >= 0 && liZ < liLevelWidth, "Z is out of range: liZ=" << liZ << ", liLevelWidth=" << liLevelWidth << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 297);
            CGS_ASSERT_STREAM_AT(liNode >= 0 && liNode < liLevelSize, "Node Index is out of range: liNode=" << liNode << ", liLevelSize=" << liLevelSize << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 298);
            ++lpNodes[liNode].mu16NumIndices;
        }

        for (liNode = 0; liNode < liLevelSize; ++liNode)
        {
            if (lpNodes[liNode].mu16NumIndices != 0)
            {
                lpNodes[liNode].mpaIndices = lpAllocator->MallocArray<u16>(lpNodes[liNode].mu16NumIndices);
                CGS_ASSERT_STREAM_AT(lpNodes[liNode].mpaIndices != NULL, "Failed to allocate indices for bottom level node\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 311);
                lpNodes[liNode].mu16NumIndices = 0;
            }
        }

        for (liSoupIndex = 0; liSoupIndex < liTotalSoups; ++liSoupIndex)
        {
            s32 liX = static_cast<s32>(static_cast<f32>((lpLeafNodes[liSoupIndex].mBox.GetCentrePos().GetX() - lMin.GetX()) / lBoxSize.GetX()));
            s32 liZ = static_cast<s32>(static_cast<f32>((lpLeafNodes[liSoupIndex].mBox.GetCentrePos().GetZ() - lMin.GetZ()) / lBoxSize.GetZ()));
            liNode = liX * liLevelWidth + liZ;
            CGS_ASSERT_STREAM_AT(liX >= 0 && liX < liLevelWidth, "X is out of range: liX=" << liX << ", liLevelWidth=" << liLevelWidth << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 323);
            CGS_ASSERT_STREAM_AT(liZ >= 0 && liZ < liLevelWidth, "Z is out of range: liZ=" << liZ << ", liLevelWidth=" << liLevelWidth << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 324);
            CGS_ASSERT_STREAM_AT(liNode >= 0 && liNode < liLevelSize, "Node Index is out of range: liNode=" << liNode << ", liLevelSize=" << liLevelSize << "\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 325);
            lpNodes[liNode].mpaIndices[lpNodes[liNode].mu16NumIndices] = static_cast<u16>(liSoupIndex);
            ++lpNodes[liNode].mu16NumIndices;
        }
        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "Allocated bottom level indices, Used: " << lpAllocator->GetUsage() << ", Free: " << lpAllocator->GetFreeMemory() << "\n";
        }

        // :336, refit the bottom level to its leaves.
        lpNodes = mapParentNodes[liNumLevels - 1];
        liLevelSize = 1 << ((liNumLevels - 1) * 2);
        for (liNode = 0; liNode < liLevelSize; ++liNode)
        {
            Vector3 lBoxMin = lpNodes[liNode].mBox.GetCentrePos();
            Vector3 lBoxMax = lpNodes[liNode].mBox.GetCentrePos();
            for (u16 luSubNode = 0; luSubNode < lpNodes[liNode].mu16NumIndices; ++luSubNode)
            {
                lBoxMin = rw::math::vpu::Min(lBoxMin, lpLeafNodes[lpNodes[liNode].mpaIndices[luSubNode]].mBox.mMin);
                lBoxMax = rw::math::vpu::Max(lBoxMax, lpLeafNodes[lpNodes[liNode].mpaIndices[luSubNode]].mBox.mMax);
            }
            lpNodes[liNode].mBox.SetMin(lBoxMin);
            lpNodes[liNode].mBox.SetMax(lBoxMax);
        }

        // :358, then every level above it to its child nodes.
        for (liLevelIndex = liNumLevels - 2, liLevelSize = 1 << ((liNumLevels - 2) * 2); liLevelIndex >= 0; --liLevelIndex, liLevelSize /= 4)
        {
            lpNodes = mapParentNodes[liLevelIndex];
            for (liNode = 0; liNode < liLevelSize; ++liNode)
            {
                Vector3 lBoxMin = lpNodes[liNode].mBox.GetCentrePos();
                Vector3 lBoxMax = lpNodes[liNode].mBox.GetCentrePos();
                u16 luSubNode;
                PolygonSoupSpacialNode* lpSubNodes = mapParentNodes[liLevelIndex + 1];
                for (luSubNode = 0; luSubNode < lpNodes[liNode].mu16NumIndices; ++luSubNode)
                {
                    lBoxMin = rw::math::vpu::Min(lBoxMin, lpSubNodes[lpNodes[liNode].mpaIndices[luSubNode]].mBox.mMin);
                    lBoxMax = rw::math::vpu::Max(lBoxMax, lpSubNodes[lpNodes[liNode].mpaIndices[luSubNode]].mBox.mMax);
                }
                lpNodes[liNode].mBox.SetMin(lBoxMin);
                lpNodes[liNode].mBox.SetMax(lBoxMax);
            }
        }

        mapQueryBuffers[0] = lpAllocator->MallocArray<u16>(liQueryBufferSize);
        CGS_ASSERT_STREAM_AT(mapQueryBuffers[0] != NULL, "Failed to allocate query buffer 0\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 382);
        mapQueryBuffers[1] = lpAllocator->MallocArray<u16>(liQueryBufferSize);
        CGS_ASSERT_STREAM_AT(mapQueryBuffers[1] != NULL, "Failed to allocate query buffer 0\n", CGS_ARTIST_SPATIAL_MAP_BUILD_FILE, 384);

        // ARTIST leaves mpOutputQueryBuffer alone here (0x8284393C..0x82843944).
        miNumLevels = liNumLevels;
        mpLeafNodes = lpLeafNodes;
        miQueryBufferSize = liQueryBufferSize;
        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "Spacial map complete, Used: " << lpAllocator->GetUsage() << ", Free: " << lpAllocator->GetFreeMemory() << "\n";
        }
    }
}

#undef CGS_ARTIST_SPATIAL_MAP_BUILD_FILE
