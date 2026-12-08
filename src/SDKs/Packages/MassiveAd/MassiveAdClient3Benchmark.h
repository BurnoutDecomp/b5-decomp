#pragma once

// ===========================================================================
// MassiveAdClient3::CMassiveBenchmark -- a tiny running-totals accumulator the
// MassiveAd client uses to benchmark a zone session (vendor middleware). It
// derives the polymorphic CMassiveBaseObject (MassiveAdClient3.h) like every
// other MassiveAd client object and adds three running counters.
//
// There is NO LegacySrc reference source and NO DecFIGS dwarfdump for this subsystem;
// SHAPE and BODIES are both reconstructed from the X360 ARTIST.XEX pseudocode +
// disassembly. Per-function X360 addresses:
//     MassiveAdClient3::CMassiveBenchmark::CMassiveBenchmark   @ 0x82BD38E8
//     MassiveAdClient3::CMassiveBenchmark::AddData             @ 0x82BD38A8
//     MassiveAdClient3::CMassiveBenchmark::Reset               @ 0x82BD38D0
//     MassiveAdClient3::CMassiveBenchmark::`vector deleting destructor' @ 0x82BD3940
//
// Per the naming convention the vendor SDK identifiers (the MassiveAdClient3
// namespace and the CMassiveBenchmark class / its methods) are PRESERVED
// VERBATIM -- external middleware API, not project-owned code.
//
// Layout (members BY NAME over the 0x14-byte CMassiveBaseObject base; the X360
// stores at +0x14/+0x18/+0x1C are reproduced by member name, not asserted on the
// 64-bit host where the base is wider):
//     +0x14  m_uTotalData  (a1[5]; AddData adds its first sample arg here)
//     +0x18  m_uTotalTime  (a1[6]; AddData adds its second sample arg here)
//     +0x1C  m_uCount      (a1[7]; AddData increments by one per call)
// The member names, the unsigned type and the public access are the XDK's xmassiveadclient.lib
// CodeView of the class.
// ===========================================================================

#include "SDKs/Packages/MassiveAd/MassiveAdClient3.h"

namespace MassiveAdClient3
{

class CMassiveBenchmark : public CMassiveBaseObject
{
    // CMassiveZoneManager::Tick @ 0x82BD3130 reads the CLIENT CORE's embedded
    // benchmark counters directly on the X360 (`lwz r6/r7/r10, 0x3C/0x40/0x44`
    // off the Instance() result = this subobject's +0x14/+0x18/+0x1C) to pass
    // the bandwidth-usage triple into CRequestEnterZone/CRequestExitZone::
    // CreateRequest; the counters are public members.
public:
    // @ 0x82BD38E8. Chains the base ctor ("CMassiveBenchMark"), installs this
    // class's vftable (off_821859F4 -- modelled by the virtual dtor), and zeroes
    // all three counters.
    CMassiveBenchmark();

    // @ 0x82BD3940 (vector deleting destructor). Rewrites the vftable and chains
    // the base dtor; the deleting thunk frees via the base operator delete when
    // its low bit is set.
    virtual ~CMassiveBenchmark();

    // @ 0x82BD38A8. Accumulates one sample: m_uTotalData += uData, m_uTotalTime +=
    // uTime, ++m_uCount. The XDK's xmassiveadclient.lib CodeView declares it
    // `void AddData(unsigned int, unsigned int)` (ARTIST's leaf leaves r3 untouched).
    void AddData(unsigned int uData, unsigned int uTime);

    // @ 0x82BD38D0. Zeroes all three counters (CodeView: `void Reset()`).
    void Reset();

    // The counters are public members named by the library's CodeView (type unsigned int,
    // +0x14 / +0x18 / +0x1C).
    unsigned int m_uTotalData;  // +0x14
    unsigned int m_uTotalTime;  // +0x18
    unsigned int m_uCount;      // +0x1C
};

} // namespace MassiveAdClient3
