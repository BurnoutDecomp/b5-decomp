#ifndef SDKS_PACKAGES_ICE_ICEDATAENUMS_HPP
#define SDKS_PACKAGES_ICE_ICEDATAENUMS_HPP

#include "types.hpp"
#include "SDKs/Packages/ICE/ICEMath.hpp"   // ICEMath::Clamp / RoundFloatToInt (ICEParameter::SetValue)

// ============================================================================
// SDKs/Packages/ICE/ICEDataEnums.hpp
//
// The ICE camera-system value/channel vocabulary: the quantized ICEParameter,
// the ICEValue scalar union, the per-channel ICEChannel, the per-element
// ICEElementDescription, plus the ICE enums (eICESpace / ICEInputType /
// ICEDataType) and category-name constants. This is the canonical mirrored home
// (the DecFIGS DWARF declares all of these in SDKs/Packages/ICE/ICEDataEnums.hpp,
// and the ledger maps ICE::ICEParameter::SetValue to ICEDataEnums.cpp).
//
// GROWN from the minimal ICEParameter-only slice to the full DWARF layout so the
// ICEData.cpp body phase can be reconstructed against a frozen layout. Member
// NAMES/ORDER/TYPES are authoritative from the DWARF; trivial inline-away
// accessors carry bodies, everything substantial is declaration-only (the bodies
// live in ICEData.cpp / sibling TUs, and the per-TU `cl /c` gate does not link).
//
// (DWARF spells the scalars float32_t / int32_t / short int; those are NOT project
// types -> f32 / s32 / s16 / u16, per the type vocabulary in types.hpp.)
// ============================================================================

namespace ICE
{

// ---------------------------------------------------------------------------
// Category-name counts (ICEDataEnums.hpp:26-32, DWARF).
// ---------------------------------------------------------------------------
static const s32 ICE_MAX_GENERIC_CATEGORY_NAMES = 1;
static const s32 ICE_MAX_WORLD_CATEGORY_NAMES   = 2;
static const s32 ICE_MAX_VEHICLE_CATEGORY_NAMES = 2;
static const s32 ICE_MAX_EVENTS_CATEGORY_NAMES  = 2;

// ICEDataEnums.hpp:34 (DWARF). Maximum packed value -- ICEParameter quantizes the
// unit interval [0,1] across the full u16 range, so value 1.0 -> ICE_PARAMETER_MAX.
static const u16 ICE_PARAMETER_MAX = 65535;

// ---------------------------------------------------------------------------
// eICESpace (ICEDataEnums.hpp:41, DWARF). The coordinate / reference space an ICE
// camera take is authored in. Legacy eCamelCase enumerators preserved verbatim
// from the DWARF (engine-facing enum; matching the original API).
// ---------------------------------------------------------------------------
enum eICESpace
{
    eICE_CAR_SPACE             = 0,
    eICE_WORLD_SPACE           = 1,
    eICE_HYBRID_SPACE          = 2,
    eICE_SCENE_SPACE           = 3,
    eICE_CAR2_SPACE            = 4,
    eICE_TRAFFIC_LIGHT_SPACE   = 5,
    eICE_TAKEDOWN_SPACE        = 6,
    eICE_IMPACT_SPACE          = 7,
    eICE_REVERSE_TAKEDOWN_SPACE = 8,
    eICE_GAMEPLAY_SPACE        = 9,
    eICE_HEADING_SPACE         = 10,
    eICE_BYSTANDER_SPACE       = 11,
    eICE_HEADING2_SPACE        = 12,
    eICE_LOOSE_HEADING_SPACE   = 13,
    eICE_NUM_SPACES            = 14
};

// ---------------------------------------------------------------------------
// ICEInputType (ICEDataEnums.hpp:214, DWARF). How an element is driven at edit
// time. Legacy eCamelCase enumerators preserved verbatim from the DWARF.
// ---------------------------------------------------------------------------
enum ICEInputType
{
    eICE_INPUT_BOOL        = 0,
    eICE_INPUT_ANALOG      = 1,
    eICE_INPUT_DISCREET    = 2,
    eICE_INPUT_ACCELERATED = 3,
    eICE_NUM_INPUT_TYPES   = 4
};

// ---------------------------------------------------------------------------
// ICEDataType (ICEDataEnums.hpp:225, DWARF). The stored representation of an
// element's value. Legacy eCamelCase enumerators preserved verbatim.
// ---------------------------------------------------------------------------
enum ICEDataType
{
    eICE_INT            = 0,
    eICE_UINT           = 1,
    eICE_HASH           = 2,
    eICE_FIXED          = 3,
    eICE_FLOAT          = 4,
    eICE_NUM_DATA_TYPES = 5
};

// ICEDataEnums.hpp:176 (DWARF). Free function -- is the given element index a valid
// ICE element. Defined inline below, after eICE_NUM_ELEMENTS: ARTIST holds no out-of-line copy (the universe has no
// function of this name) and expands it in ICEElementDescription::Prepare (0x8252EEF4..0x8252EF04, 0x8252EF74..0x8252EF84).
inline bool IsElementValid(s32 liElement);

// ---------------------------------------------------------------------------
// ICEParameter (ICEDataEnums.hpp:237, DWARF). A unit-interval scalar packed into a
// single u16. GetValue == muPacked / 65535; SetValue == round(clamp(v,0,1)*65535).
//
// Trivial members the compiler inlines away (and which are therefore not separate
// exported TUs) are provided inline here: the float ctor, GetValue, GetPackedPtr,
// the ordering/equality comparison operators, and operator=. Only SetValue(f32) is
// out-of-line, in ICEDataEnums.cpp (the one exported function, @0x8252ACE0).
// Because muPacked is monotonic in the stored value, the comparison operators
// compare muPacked directly.
// ---------------------------------------------------------------------------
struct ICEParameter
{
private:
    u16 muPacked;   // @0x00  quantized value in [0, ICE_PARAMETER_MAX]

public:
    ICEParameter(f32 lfValue)
    {
        SetValue(lfValue);
    }

    f32 GetValue() const
    {
        return (f32)muPacked / (f32)ICE_PARAMETER_MAX;
    }

    // ICEDataEnums.hpp:243. Pack value into [0,1]-quantized u16. DWARF homes SetValue in the header (the
    // unit dump lists it with no per-file .cpp), and ARTIST both calls it (ICETake::MoveParameter
    // 0x8252C908, the forward sweep of EnforceSpacing) and inlines it (the backward sweep) with a
    // standalone copy at 0x8252ACE0: a header-inline member the XDK decides on per site. The clamp is the
    // two fsels ICEMath::Clamp compiles to, the rounding ICEMath::RoundFloatToInt.
    void SetValue(f32 lfParam)
    {
        muPacked = (u16)ICEMath::RoundFloatToInt(ICEMath::Clamp(lfParam, 0.0f, 1.0f) * (f32)ICE_PARAMETER_MAX);
    }

    u16* GetPackedPtr()
    {
        return &muPacked;
    }

    // muPacked is monotonic in the stored value, so ordering on the packed integer
    // is equivalent to ordering on the unit-interval value.
    bool operator<(const ICEParameter& lrOther) const  { return muPacked <  lrOther.muPacked; }
    bool operator>(const ICEParameter& lrOther) const  { return muPacked >  lrOther.muPacked; }
    bool operator>=(const ICEParameter& lrOther) const { return muPacked >= lrOther.muPacked; }
    bool operator<=(const ICEParameter& lrOther) const { return muPacked <= lrOther.muPacked; }
    bool operator==(const ICEParameter& lrOther) const { return muPacked == lrOther.muPacked; }
    bool operator!=(const ICEParameter& lrOther) const { return muPacked != lrOther.muPacked; }

};

// ---------------------------------------------------------------------------
// ICEValue (ICEDataEnums.hpp:265, DWARF). A 4-byte scalar whose raw storage is a
// union reinterpreted as int or float -- the in-memory form an element's value
// takes once decoded. The single member is the union `Value { s32 liInt; f32
// lfFloat; }`. All members are trivial inline-away accessors (read or write one
// union field); none are separate exported TUs, so they carry inline bodies.
//
// GetBool() == (Value.liInt != 0): the bool query just tests the raw 4-byte word
// against zero (true for any non-zero int OR any non-zero-bit float). FLAG: this is
// the natural reading of a union-backed bool query and matches the DWARF's lack of
// any float-compare member; confirm against the body-phase pseudocode if a
// float == 0.0f form ever shows up.
// ---------------------------------------------------------------------------
struct ICEValue
{
private:
    union
    {
        s32 liInt;     // raw int view
        f32 lfFloat;   // raw float view
    } Value;

public:
    ICEValue()                  { Value.liInt = 0; }
    ICEValue(f32 lfValue)       { Set(lfValue); }
    ICEValue(s32 liValue)       { Set(liValue); }
    ICEValue(u32 luValue)       { Value.liInt = (s32)luValue; }

    void Set(s32 liValue)       { Value.liInt = liValue; }
    void Set(f32 lfValue)       { Value.lfFloat = lfValue; }

    bool GetBool() const        { return 0 != Value.liInt; }
    f32  GetFloat() const       { return Value.lfFloat; }
    s32  GetSignedInt() const   { return Value.liInt; }
    u32  GetUnsignedInt() const { return (u32)Value.liInt; }

    ICEValue& operator=(f32 lfValue) { Value.lfFloat = lfValue; return *this; }
    ICEValue& operator=(s32 liValue) { Value.liInt = liValue; return *this; }
    ICEValue& operator=(const ICEValue& lrOther) { Value = lrOther.Value; return *this; }

    bool operator==(const ICEValue& lrOther) const { return Value.liInt == lrOther.Value.liInt; }
    bool operator!=(const ICEValue& lrOther) const { return Value.liInt != lrOther.Value.liInt; }
};

// ---------------------------------------------------------------------------
// ICEChannel (ICEDataEnums.hpp:371, DWARF). One animatable channel of an ICE take:
// a run of keys (indices into the take's key table) and the parameters that drive
// the intervals between them. ICETake embeds an ICEChannel[12] by value.
//
// LAYOUT (DWARF ICEDataEnums.hpp:417-421):
//   @0x00  u16 mu16Keys
//   @0x02  u16 mu16Intervals
//   @0x04  u16 mu16CurrentInterval
//   @0x08  u16* mpKeyIndices         (pointer -- aligned to 4)
//   @0x0C  ICEParameter* mpParameters
//
// Trivial accessors that read/write a member directly carry inline bodies; the
// substantial methods (curve evaluation, spacing enforcement, key/interval
// arithmetic) are declaration-only -- their bodies live in ICEData.cpp / sibling
// TUs. In particular the three ICEData.cpp ICEChannel funcs --
// GetIntervalBracket(u16,...), GetIntervalSize(u16), IsHardCut(u16,s32) -- stay
// declaration-only here; the body phase defines them out-of-line.
// ---------------------------------------------------------------------------
struct ICEChannel
{
private:
    u16           mu16Keys;            // @0x00  number of keys
    u16           mu16Intervals;       // @0x02  number of intervals (keys - 1)
    u16           mu16CurrentInterval; // @0x04  cached current interval
    u16*          mpKeyIndices;        // @0x08  -> key index table
    ICEParameter* mpParameters;        // @0x0C  -> per-interval parameters

public:
    // --- DECLARE-ONLY (bodies in ICEData.cpp / sibling TUs) ---
    void Construct();
    void Prepare();

    // --- Trivial inline-away accessors ---
    s16 GetNumKeys() const            { return (s16)mu16Keys; }
    void SetNumKeys(s16 li16Keys)     { mu16Keys = (u16)li16Keys; }

    s16 GetNumIntervals() const       { return (s16)mu16Intervals; }
    void SetNumIntervals(s16 li16Int) { mu16Intervals = (u16)li16Int; }

    s16 GetCurrentInterval() const          { return (s16)mu16CurrentInterval; }
    void SetCurrentInterval(u16 lu16Interval) { mu16CurrentInterval = lu16Interval; }

    // DWARF ICEDataEnums.hpp:406. ICETake::GetValue (DWARF ICEData.cpp:834) calls it where ARTIST 0x8252F738 tests
    // `GetNumIntervals() > 0`; ICETake::SetParameter 0x82534174..0x82534198 materialises the same test as a bool.
    bool HasData() const              { return GetNumIntervals() > 0; }

    void SetKeyData(u16* lpKeyIndices)              { mpKeyIndices = lpKeyIndices; }
    u16* GetKeyData() const                         { return mpKeyIndices; }
    void SetParameterData(ICEParameter* lpParams)   { mpParameters = lpParams; }
    ICEParameter* GetParameterData() const          { return mpParameters; }

    // The key index at the left edge of an interval (DWARF ICEDataEnums.hpp:387 `int16_t GetKeyIndex(uint16_t)`): interval 0
    // is key 0, an interior interval n reads the stored table entry [n - 1], the final interval is the second-to-last key.
    // No out-of-line X360 symbol: every caller inlines it. ARTIST ICETake::GetIntervalKey 0x8252D730 shows the form: the
    // members are read directly (no sign extension before the `lu16Interval + 1 < mu16Intervals` compare), the table
    // index is `lu16Interval - 1` without a u16 wrap, and the last arm is `mu16Keys - 2` converted to the 16-bit return
    // (extsh). ICETake::GetSlope 0x825303C0, ICEChannel::IsHardCut 0x8252F5C8 and ICETake::SetParameter 0x82530668
    // are its other callers.
    s16  GetKeyIndex(u16 lu16Interval) const
    {
        if (lu16Interval < 1)
            return 0;
        if (lu16Interval + 1 >= mu16Intervals)
            return mu16Keys - 2;
        return mpKeyIndices[lu16Interval - 1];
    }
    void SetIntervalKey(u16 lu16Interval, s16 li16Key);                 // ICEData.cpp

    f32  GetIntervalParameter(u16 lu16Interval) const;
    void SetIntervalParameter(u16 lu16Interval, f32 lfParameter);       // ICEData.cpp

    bool IsHardCut(u16 lu16Interval, s32 liElement) const;   // ICEData.cpp
    bool IsHardCut(s32 liWhichEnd) const { return IsHardCut(mu16CurrentInterval, liWhichEnd); }   // the current interval

    f32  GetIntervalSize(u16 lu16Interval) const;            // ICEData.cpp
    void GetIntervalBracket(u16 lu16Interval, f32* lpfStart, f32* lpfEnd) const; // ICEData.cpp
    f32  GetIntervalSize() const;
    // Header-inline (no ICEData.cpp line in DWARF): ARTIST's copy 0x8252D6B8 is what ICETake::Delete calls, and Delete keeps
    // the interval count in the saved r30 across it.
    void GetIntervalBracket(f32* lpfStart, f32* lpfEnd) const { GetIntervalBracket(mu16CurrentInterval, lpfStart, lpfEnd); }

    f32  GetIntervalEnd() const;
    // ARTIST 0x82531810 is its out-of-line copy (called by ICETake::SetParameter at 0x825341F8).
    // DWARF ICEDataEnums.hpp:402 / :403: the current interval's start is the numbered one's, and the PS3's :403 calls GetIntervalParameter.
    f32  GetIntervalStart() const { return GetIntervalStart(mu16CurrentInterval); }
    f32  GetIntervalStart(u16 lu16CurrentInterval) const { return GetIntervalParameter(lu16CurrentInterval); }
    f32  GetIntervalEnd(u16 lu16Interval) const;

    bool SetParameter(f32 lfParameter, f32* lpfStart, f32* lpfEnd);
    void EnforceSpacing(u16 lu16Interval, f32 lfMinSpacing);
};

// ---------------------------------------------------------------------------
// ICEElementDescription (ICEDataEnums.hpp:293, DWARF). The static schema for one
// ICE element: its tag/display name, channel slot, data type & bit width, default/
// min/max, quantization ranges, edit-input behaviour, and (for discreet types) the
// token table. Not a runtime value -- a description of how to encode/decode one.
//
// Fields IN ORDER (DWARF ICEDataEnums.hpp:313-347). All-public (the DWARF lists no
// access specifier before the members; matched as a plain struct).
//
// Trivial type-predicate / default accessors carry inline bodies; the encode/decode
// /raw machinery is declaration-only (bodies in a sibling TU).
// ---------------------------------------------------------------------------
struct ICEElementDescription
{
    char*        mpTag;            // @0x00  element tag string
    char*        mpDisplayName;    // @0x04  human-readable name
    s32          miChannelNumber;  // @0x08  channel slot this element drives
    ICEDataType  mDataType;        // @0x0C  stored representation
    s32          miDataBits;       // @0x10  bit width of the stored value
    ICEValue     mDefault;         // @0x14  default value
    ICEValue     mMin;             // @0x18  minimum value
    ICEValue     mMax;             // @0x1C  maximum value
    f32          mfQuantSlotsLo;   // @0x20  quantization slot count (low range)
    f32          mfQuantRangeLo;   // @0x24  quantization value span (low range)
    f32          mfQuantSlotsHi;   // @0x28  quantization slot count (high range)
    f32          mfQuantRangeHi;   // @0x2C  quantization value span (high range)
    s32          miCubicLinear;    // @0x30  cubic vs linear interpolation flag
    s32          miTangentScale;   // @0x34  tangent scaling mode
    ICEInputType mInputType;       // @0x38  edit-time input behaviour
    s32          miIncButton;      // @0x3C  increment button id
    s32          miDecButton;      // @0x40  decrement button id
    f32          mfIncDecSpeed;    // @0x44  inc/dec base speed
    f32          mfIncDecAccel;    // @0x48  inc/dec acceleration
    f32          mfIncDecDecel;    // @0x4C  inc/dec deceleration
    char**       mpTokens;         // @0x50  discreet-value token table
    s32          miTokens;         // @0x54  number of tokens

public:
    // --- DECLARE-ONLY (bodies in a sibling TU) ---
    void Prepare();

    // --- Type predicates ---
    // IsFloat is the one X360-attested export (0x8252AD60): returns true for the
    // float-decoding types eICE_FIXED (3) AND eICE_FLOAT (4) -- the asm tests
    // (mDataType==3) || (mDataType==4), NOT just FLOAT. The other two are
    // inline-away (no export); modeled as the clean partition of the 5 data types
    // {INT,UINT}=int, {HASH}=hash, {FIXED,FLOAT}=float. FLAG: IsInt/IsHash grouping
    // is inferred (only IsFloat is asm-verified).
    bool IsFloat() const { return mDataType == eICE_FIXED || mDataType == eICE_FLOAT; }
    bool IsInt() const   { return mDataType == eICE_INT   || mDataType == eICE_UINT; }
    bool IsHash() const  { return mDataType == eICE_HASH; }

    // --- DECLARE-ONLY (encode/decode machinery; bodies elsewhere) ---
    u32  Encode(f32 lfValue) const;
    f32  Decode(u32 luEncoded) const;

    // --- Trivial inline-away default accessors ---
    // ⭐⭐ GetDefaultFloat IS TYPE-AWARE. It has no out-of-line X360 symbol, so its body is
    // recovered from its one inlined call site: the degenerate (no-interval) arm of
    // ICE::ICETake::SetParameter @0x82530668, at 0x82530894-0x825308D8, which reads the
    // description's mDataType (+0xC) BEFORE touching mDefault (+0x14):
    //     0x82530894  lwz    r10, 0xC(r11)    ; mDataType
    //     0x82530898  cmplwi cr6, r10, 1
    //     0x8253089C  blt    cr6, loc_825308C4   ; 0 (INT)      -> integer arm
    //     0x825308A0  cmplwi cr6, r10, 3
    //     0x825308A4  blt    cr6, loc_825308B0   ; 1,2 (UINT,HASH) -> integer arm
    //     0x825308A8  lfs    f0, 0x14(r11)       ; 3,4 (FIXED,FLOAT) -> raw float load
    //     ...
    //     0x825308B0  lwz    r11, 0x14(r11)      ; integer arm: load the stored s32
    //     0x825308B4  extsw  r11, r11
    //     0x825308B8  std / lfd
    //     0x825308D4  fcfid  f0, f0              ; CONVERT it, do not reinterpret it
    //     0x825308D8  frsp   f0, f0
    // (The two integer arms are byte-identical and differ only in stack slot -- one source
    //  expression per branch of the type test, both `(f32)mDefault.GetSignedInt()`.) This is
    // the same IsFloat partition ICETake::GetValueFloat/GetValueInt already apply at both
    // their overloads; only this accessor had been written as a raw union read.
    //
    // ⛔⛔ THE PUN WAS THE ICE TIME_SCALE ZERO (found + fixed 2026-08-28, crash-camera wave).
    // `return mDefault.GetFloat();` reinterprets an INTEGER default's bits as IEEE-754. For
    // element [19] TIME_SCALE (eICE_UINT, DEFAULT = (s32)100) that is 100 * 2^-149 =
    // 1.401e-43, which the UINT round-half-up in SetParameter then stores as mValues[19] = 0.
    // So every take that does not author the TIME channel asked for 0% of real time, and the
    // director's dilation publish had to stay gated behind BRN_DIRECTOR_SLOMO or the game
    // froze at the console's own 0.005 floor. The seed (ICEData.cpp:1665) and the asset port
    // were BOTH innocent: the console memclears mValues too and recovers through exactly this
    // default path.
    // ⭐ CONTROL for "why did nothing else look broken": of the 48 elements, TIME_SCALE is the
    // ONLY *key* element (index < 28, i.e. the only ones this default path serves) with a
    // non-zero integer default. CUBIC_EYE[28]/CUBIC_LOOK[29]/CUBIC_RAWFOCUS[38] also default
    // to (s32)1 but are INTERVAL elements, resampled through GetValue and never through here.
    // Every other integer key element defaults to (s32)0, whose punned bits are also 0.0f --
    // so the bug was observable through one channel only, and it was the TIME channel.
    f32 GetDefaultFloat() const
    {
        switch (mDataType)
        {
            case eICE_INT:
                return ICEMath::IntToFloat(mDefault.GetSignedInt());
            case eICE_UINT:
            case eICE_HASH:
                return ICEMath::IntToFloat(mDefault.GetUnsignedInt());
            default:
                return mDefault.GetFloat();
        }
    }
    s32 GetDefaultSignedInt() const { return mDefault.GetSignedInt(); }

    // --- DECLARE-ONLY (raw element-data access / value get-set; bodies elsewhere) ---
    u32      GetRawInt(u8* lpElementData, s32 liIndex) const;
    void     SetRawInt(u8* lpElementData, s32 liIndex, u32 luValue) const;
    ICEValue GetValue(u8* lpElementData, s32 liIndex) const;
    void     SetValue(u8* lpElementData, s32 liIndex, const ICEValue& lrValue) const;
    // The packed run of liNumElements values, whole 32-bit words (ARTIST expands it: ICETake::ChangeSize 0x8253C1F0..0x8253C208).
    u32      GetDataSize(s32 liNumElements) const { return ((miDataBits * liNumElements + 31) >> 3) & ~3; }
};

// The element schema: eICE_NUM_ELEMENTS descriptions, one per element index. The
// table is statically initialised in ICEData.cpp; it is declared here so every ICE
// TU that walks the schema (the codec, the editor) shares the one definition.
const s32 eICE_NUM_ELEMENTS = 48;
extern ICEElementDescription ICEElementDescriptions[eICE_NUM_ELEMENTS];

// Body shape from ARTIST's expansion in ICEElementDescription::Prepare: `subfic r10,r11,0x2f ; subfe ; addi ; clrlwi r10,r10,24`
// (0x8252EEF4..0x8252EF04) materialises `(u32)liElement <= 0x2F` as a bool before the test.
inline bool IsElementValid(s32 liElement)
{
    return liElement >= 0 && liElement < eICE_NUM_ELEMENTS;
}


// The discrete-value token tables the element schema points at (DWARF ICEDataEnums.cpp:22 / :28 / :46 / :55 / :65 / :73,
// each `extern char *[N]`); defined in ICEDataEnums.cpp.
extern char* ICEBoolNames[2];
extern char* ICESpaceNames[14];
extern char* ICEFadeColorNames[5];
extern char* ICEShakeTypeNames[6];
extern char* BlendCurveNames[4];
extern char* InterpolationMethodNames[2];

// Existing native channel schedule: InitICEDescriptions fills it at stride0xCC;
// JoyHandler 8253E910..8253E940 reads count+4 and key indices+8 for copy toggles.
struct ICEElementChannel
{
    const char* mpName;                  // @0x00  channel name (seeded by loop 1)
    s32         miNumKeyElements;         // @0x04  count of "key" element indices
    s32         maiKeyElements[28];       // @0x08  element indices with desc index <  28
    s32         miNumIntervalElements;    // @0x78  count of "interval" element indices
    s32         maiIntervalElements[20];  // @0x7C  element indices with desc index >= 28
};

extern ICEElementChannel gaICEElementChannels[];
CGS_STATIC_ASSERT((sizeof(ICEElementChannel) == 0xCC), "native ICE channel schedule stride");

} // namespace ICE

#endif // SDKS_PACKAGES_ICE_ICEDATAENUMS_HPP
