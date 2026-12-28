#include "rw/audio/core/ibase.h" // LinearAlloc
#include "rw/audio/core/EaLayer3Dec.h"

#include "rw/audio/core/CMpegBase.h"
#include "rw/audio/core/CMpegLayer3Base.h"
#include "rw/audio/core/EALayer3Core.h"
#include "rw/audio/core/MixKernels.h"
#include "rw/audio/core/PlugIn.h"

#include <cstddef>
#include <cstring>
#include <new>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

namespace
{

#include "EaLayer3Tables.inl"

const usize kCoreAlignment = 16;

usize AlignCore(usize address)
{
    return (address + kCoreAlignment - 1) & ~(kCoreAlignment - 1);
}


} // namespace

CGS_STATIC_ASSERT(sizeof(HuffTable) == 8, "ARTIST Huffman descriptor stride");
CGS_STATIC_ASSERT(sizeof(GranuleInfo) == 0x18, "PDB GranuleInfo size");
CGS_STATIC_ASSERT(sizeof(Layer3ScaleFactors) == 0x7C, "PDB Layer3ScaleFactors size");
CGS_STATIC_ASSERT(sizeof(CMpegBase) == 0x50, "ARTIST MPEG base layout");
CGS_STATIC_ASSERT(offsetof(CMpegBase, mOpened) == 0x17, "ARTIST MPEG open flag");
CGS_STATIC_ASSERT(offsetof(CMpegBase, mResetSynthRequired) == 0x34, "ARTIST MPEG synth reset");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mHuffTables) == 0x50, "ARTIST Huffman descriptors");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mGranuleInfo) == 0x154, "ARTIST granule side information");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mScaleFactors) == 0x1B4, "ARTIST scale factors");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mpTwoToNegativeQuarterPower) == 0x2AC, "ARTIST global gain");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mpPrevBlockX4) == 0x2C0, "ARTIST hybrid history");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mpIs_pos) == 0x2C8, "ARTIST intensity-stereo positions");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mpK) == 0x2D0, "ARTIST intensity-stereo scale pairs");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mTwoToNegativeQuarterPowerTableSize) == 0x2D8, "ARTIST Huffman scale");
CGS_STATIC_ASSERT(sizeof(EALayer3Core) == 0x2DC, "ARTIST core instance size");
CGS_STATIC_ASSERT(sizeof(Decoder) == 0x34, "ARTIST decoder base size");
CGS_STATIC_ASSERT(sizeof(EaLayer3DecBase) == 0x58, "ARTIST core table offset");

// ARTIST 0x82B92E60
u32 EaLayer3DecBase::GetSize(u32 numChannels, u32 *pAlignment)
{
    *pAlignment = 16;
    return sizeof(EaLayer3DecBase) + (numChannels + 1) / 2 * sizeof(EALayer3Core *);
}

// ARTIST 0x82B953A0. The core pointers lie behind this object; the cores share one block.
bool EaLayer3DecBase::CreateInstance(Decoder *pDecoder, char version)
{
    EaLayer3DecBase *self = static_cast<EaLayer3DecBase *>(pDecoder);

    self->mVersion = version;
    self->mRemainingSamples = 0;
    self->mpEncodedSample = 0;
    self->mTotalChannels = self->mucChannelCount;
    self->mNumEaLayer3CoreInstances = (self->mTotalChannels + 1) / 2;
    // The table follows the object with no rounding, as GetSize counts it. ARTIST reads the count again behind the store
    // through the reference (0x82B953E4).
    u32 memBlock = reinterpret_cast<u32>(self) + sizeof(EaLayer3DecBase);
    LinearAlloc(self->mppEaLayer3Core, memBlock, sizeof(EALayer3Core *) * self->mNumEaLayer3CoreInstances, 1);
    unsigned int bytes = 0;

    for (s32 i = 0; i < self->mNumEaLayer3CoreInstances; ++i)
        bytes = AlignCore(bytes) + sizeof(EALayer3Core);

    u32 storage = reinterpret_cast<u32>(
        self->mpSystemUseGetSystemAccessor->Alloc(bytes, "EALayer3Core Instances", kCoreAlignment, 0));

    for (s32 i = 0; i < self->mNumEaLayer3CoreInstances; ++i)
    {
        const s32 numChannels = i == self->mTotalChannels / 2 ? 1 : 2;
        LinearAlloc(self->mppEaLayer3Core[i], storage, sizeof(EALayer3Core), kCoreAlignment);

        std::memset(self->mppEaLayer3Core[i], 0, sizeof(EALayer3Core));
        self->mppEaLayer3Core[i] = new (self->mppEaLayer3Core[i]) EALayer3Core(numChannels);
    }

    self->mNewFeed = false;
    self->mSkipSamples = 0;
    self->mLatency = MPEG_AUDIO_LAYER_LATENCY[3];
    return true;
}

// ARTIST 0x82B8AB50, the release callback of the three EALayer3 v2 descriptors (0x82F8932C, 0x82F89348, 0x82F89364): the
// cores share the block that the first one starts.
void EaLayer3DecBase::ReleaseEvent(Decoder *pDecoder)
{
    EaLayer3DecBase *self = static_cast<EaLayer3DecBase *>(pDecoder);

    if (self->mppEaLayer3Core[0])
    {
        for (s32 i = 0; i < self->mNumEaLayer3CoreInstances; ++i)
            self->mppEaLayer3Core[i]->~EALayer3Core();

        self->mpSystemUseGetSystemAccessor->Free(self->mppEaLayer3Core[0], 0);
    }
}

CMpegBase::CMpegBase()
{
    mResetSynthRequired = 0;
    mOpened = 0;
    muHeaderWord = 0;
    mpPolySynthHistory = 0;
    mpPolySynthWork = 0;
}


// -------------------------------------------------------------------------------------
// AllocateSynth @0x82B8BFF0
// Allocate the poly-phase synthesis history block (2304 bytes per channel) through the
// shared rwaudio System allocator, store it at mpPolySynthHistory and zero it. Returns 0
// on success, -1 when the allocation fails. (The pointer is stored unconditionally, before
// the null check, matching the asm.)
// -------------------------------------------------------------------------------------
s32 CMpegBase::AllocateSynth(s32 iChannelCount)
{
    const s32 liSize = iChannelCount * 2304;

    void *pHistory = System::GetInstance()->Alloc(liSize, "PolySynthHistoryF", 16, 0);
    mpPolySynthHistory = pHistory;

    if (!pHistory)
        return -1;

    XMemSet(pHistory, 0, liSize);
    return 0;
}

// The constant tables stand in the image's order (0x821591F0 .. 0x82159B2F), between the functions whose string literals
// the image holds between them: CreateInstance, AllocateSynth, then AllocateHybrid.

// ARTIST 0x821591F0
const HuffEntry gHuffTableCount0[64] =
{
    { 11, 6 }, { 15, 6 }, { 13, 6 }, { 14, 6 }, { 7, 6 }, { 5, 6 }, { 9, 5 }, { 9, 5 },
    { 6, 5 }, { 6, 5 }, { 3, 5 }, { 3, 5 }, { 10, 5 }, { 10, 5 }, { 12, 5 }, { 12, 5 },
    { 2, 4 }, { 2, 4 }, { 2, 4 }, { 2, 4 }, { 1, 4 }, { 1, 4 }, { 1, 4 }, { 1, 4 },
    { 4, 4 }, { 4, 4 }, { 4, 4 }, { 4, 4 }, { 8, 4 }, { 8, 4 }, { 8, 4 }, { 8, 4 },
    { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 },
    { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 },
    { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 },
    { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 },
};

// ARTIST 0x82159270
const HuffEntry gHuffTableCount1[16] =
{
    { 15, 4 }, { 14, 4 }, { 13, 4 }, { 12, 4 }, { 11, 4 }, { 10, 4 }, { 9, 4 }, { 8, 4 },
    { 7, 4 }, { 6, 4 }, { 5, 4 }, { 4, 4 }, { 3, 4 }, { 2, 4 }, { 1, 4 }, { 0, 4 },
};

// The escape bits by table number (0x82159290).
const u8 CMpegLayer3Base::sHuffTableLinearBits[32] =
{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 2, 3, 4, 6, 8, 10, 13, 4, 5, 6, 7, 8, 9, 11, 13,
};

HuffCountTable CMpegLayer3Base::sHuffCountTables[2]; // 0x82F89378

// ARTIST 0x82B93A98
CMpegLayer3Base::CMpegLayer3Base()
{
    mpTwoToNegativeQuarterPower = sTwoToNegativeQuarterPower;
    mTwoToNegativeQuarterPowerTableSize = sizeof(sTwoToNegativeQuarterPower);
    mpLoadedTwoToNegativeQuarterPower = 0;
    HuffmanTableSetup();
    mpLoadedTableSelect[0] = 0;
    mpLoadedTableSelect[1] = 0;
    mpLoadedTableSelect[2] = 0;
}

// ARTIST 0x82B8C068
void CMpegLayer3Base::HuffmanTableSetup()
{
#define SET_TABLE(slot, table) \
    mHuffTables[slot].tableSize = sizeof(kHuffman##table); \
    mHuffTables[slot].pEntries = kHuffman##table
    mHuffTables[0].tableSize = 0;
    mHuffTables[0].pEntries = 0;
    SET_TABLE(1, 1);
    SET_TABLE(2, 2);
    SET_TABLE(3, 3);
    mHuffTables[4].tableSize = 0;
    mHuffTables[4].pEntries = 0;
    SET_TABLE(5, 5);
    SET_TABLE(6, 6);
    SET_TABLE(7, 7);
    SET_TABLE(8, 8);
    SET_TABLE(9, 9);
    SET_TABLE(10, 10);
    SET_TABLE(11, 11);
    SET_TABLE(12, 12);
    SET_TABLE(13, 13);
    mHuffTables[14].tableSize = 0;
    mHuffTables[14].pEntries = 0;
    SET_TABLE(15, 15);
    SET_TABLE(16, 16);
    SET_TABLE(17, 16);
    SET_TABLE(18, 16);
    SET_TABLE(19, 16);
    SET_TABLE(20, 16);
    SET_TABLE(21, 16);
    SET_TABLE(22, 16);
    SET_TABLE(23, 16);
    SET_TABLE(24, 24);
    SET_TABLE(25, 24);
    SET_TABLE(26, 24);
    SET_TABLE(27, 24);
    SET_TABLE(28, 24);
    SET_TABLE(29, 24);
    SET_TABLE(30, 24);
    SET_TABLE(31, 24);
#undef SET_TABLE
}

// ARTIST 0x82B8C200
s32 CMpegLayer3Base::AllocateHybrid(s32 numChannels)
{
    const s32 bytes = numChannels * 2304;
    mpPrevBlockX4 = static_cast<f32 (*)[8][18][4]>(
        System::GetInstance()->Alloc(bytes, "MP3HybridHistory", 16, 0));
    if (!mpPrevBlockX4)
        return -1;
    XMemSet(mpPrevBlockX4, 0, bytes);
    return 0;
}

// The global gain: 256 floats at 0x82159300. The zeros ARTIST holds before them (0x821592C4..0x821592FF) and the start of
// the unit's constants at a multiple of 128 (0x82156600) show a table aligned to a cache line.
__declspec(align(128)) const f32 CMpegLayer3Base::sTwoToNegativeQuarterPower[256] =
{
    2.435496094e+03f, 2.048000000e+03f, 1.722155884e+03f, 1.448154663e+03f,
    1.217748047e+03f, 1.024000000e+03f, 8.610779419e+02f, 7.240773315e+02f,
    6.088740234e+02f, 5.120000000e+02f, 4.305389709e+02f, 3.620386658e+02f,
    3.044370117e+02f, 2.560000000e+02f, 2.152694855e+02f, 1.810193329e+02f,
    1.522185059e+02f, 1.280000000e+02f, 1.076347427e+02f, 9.050966644e+01f,
    7.610925293e+01f, 6.400000000e+01f, 5.381737137e+01f, 4.525483322e+01f,
    3.805462646e+01f, 3.200000000e+01f, 2.690868568e+01f, 2.262741661e+01f,
    1.902731323e+01f, 1.600000000e+01f, 1.345434284e+01f, 1.131370831e+01f,
    9.513656616e+00f, 8.000000000e+00f, 6.727171421e+00f, 5.656854153e+00f,
    4.756828308e+00f, 4.000000000e+00f, 3.363585711e+00f, 2.828427076e+00f,
    2.378414154e+00f, 2.000000000e+00f, 1.681792855e+00f, 1.414213538e+00f,
    1.189207077e+00f, 1.000000000e+00f, 8.408964276e-01f, 7.071067691e-01f,
    5.946035385e-01f, 5.000000000e-01f, 4.204482138e-01f, 3.535533845e-01f,
    2.973017693e-01f, 2.500000000e-01f, 2.102241069e-01f, 1.767766923e-01f,
    1.486508846e-01f, 1.250000000e-01f, 1.051120535e-01f, 8.838834614e-02f,
    7.432544231e-02f, 6.250000000e-02f, 5.255602673e-02f, 4.419417307e-02f,
    3.716272116e-02f, 3.125000000e-02f, 2.627801336e-02f, 2.209708653e-02f,
    1.858136058e-02f, 1.562500000e-02f, 1.313900668e-02f, 1.104854327e-02f,
    9.290680289e-03f, 7.812500000e-03f, 6.569503341e-03f, 5.524271633e-03f,
    4.645340145e-03f, 3.906250000e-03f, 3.284751670e-03f, 2.762135817e-03f,
    2.322670072e-03f, 1.953125000e-03f, 1.642375835e-03f, 1.381067908e-03f,
    1.161335036e-03f, 9.765625000e-04f, 8.211879176e-04f, 6.905339542e-04f,
    5.806675181e-04f, 4.882812500e-04f, 4.105939588e-04f, 3.452669771e-04f,
    2.903337590e-04f, 2.441406250e-04f, 2.052969794e-04f, 1.726334885e-04f,
    1.451668795e-04f, 1.220703125e-04f, 1.026484897e-04f, 8.631674427e-05f,
    7.258343976e-05f, 6.103515625e-05f, 5.132424485e-05f, 4.315837214e-05f,
    3.629171988e-05f, 3.051757812e-05f, 2.566212243e-05f, 2.157918607e-05f,
    1.814585994e-05f, 1.525878906e-05f, 1.283106121e-05f, 1.078959303e-05f,
    9.072929970e-06f, 7.629394531e-06f, 6.415530606e-06f, 5.394796517e-06f,
    4.536464985e-06f, 3.814697266e-06f, 3.207765303e-06f, 2.697398259e-06f,
    2.268232492e-06f, 1.907348633e-06f, 1.603882652e-06f, 1.348699129e-06f,
    1.134116246e-06f, 9.536743164e-07f, 8.019413258e-07f, 6.743495646e-07f,
    5.670581231e-07f, 4.768371582e-07f, 4.009706629e-07f, 3.371747823e-07f,
    2.835290616e-07f, 2.384185791e-07f, 2.004853314e-07f, 1.685873912e-07f,
    1.417645308e-07f, 1.192092896e-07f, 1.002426657e-07f, 8.429369558e-08f,
    7.088226539e-08f, 5.960464478e-08f, 5.012133286e-08f, 4.214684779e-08f,
    3.544113270e-08f, 2.980232239e-08f, 2.506066643e-08f, 2.107342389e-08f,
    1.772056635e-08f, 1.490116119e-08f, 1.253033322e-08f, 1.053671195e-08f,
    8.860283174e-09f, 7.450580597e-09f, 6.265166608e-09f, 5.268355974e-09f,
    4.430141587e-09f, 3.725290298e-09f, 3.132583304e-09f, 2.634177987e-09f,
    2.215070793e-09f, 1.862645149e-09f, 1.566291652e-09f, 1.317088993e-09f,
    1.107535397e-09f, 9.313225746e-10f, 7.831458260e-10f, 6.585444967e-10f,
    5.537676984e-10f, 4.656612873e-10f, 3.915729130e-10f, 3.292722484e-10f,
    2.768838492e-10f, 2.328306437e-10f, 1.957864565e-10f, 1.646361242e-10f,
    1.384419246e-10f, 1.164153218e-10f, 9.789322825e-11f, 8.231806209e-11f,
    6.922096230e-11f, 5.820766091e-11f, 4.894661412e-11f, 4.115903104e-11f,
    3.461048115e-11f, 2.910383046e-11f, 2.447330706e-11f, 2.057951552e-11f,
    1.730524057e-11f, 1.455191523e-11f, 1.223665353e-11f, 1.028975776e-11f,
    8.652620287e-12f, 7.275957614e-12f, 6.118326765e-12f, 5.144878881e-12f,
    4.326310143e-12f, 3.637978807e-12f, 3.059163383e-12f, 2.572439440e-12f,
    2.163155072e-12f, 1.818989404e-12f, 1.529581691e-12f, 1.286219720e-12f,
    1.081577536e-12f, 9.094947018e-13f, 7.647908457e-13f, 6.431098601e-13f,
    5.407887679e-13f, 4.547473509e-13f, 3.823954228e-13f, 3.215549300e-13f,
    2.703943840e-13f, 2.273736754e-13f, 1.911977114e-13f, 1.607774650e-13f,
    1.351971920e-13f, 1.136868377e-13f, 9.559885571e-14f, 8.038873251e-14f,
    6.759859599e-14f, 5.684341886e-14f, 4.779942785e-14f, 4.019436625e-14f,
    3.379929800e-14f, 2.842170943e-14f, 2.389971393e-14f, 2.009718313e-14f,
    1.689964900e-14f, 1.421085472e-14f, 1.194985696e-14f, 1.004859156e-14f,
    8.449824499e-15f, 7.105427358e-15f, 5.974928482e-15f, 5.024295782e-15f,
    4.224912249e-15f, 3.552713679e-15f, 2.987464241e-15f, 2.512147891e-15f,
    2.112456125e-15f, 1.776356839e-15f, 1.493732120e-15f, 1.256073945e-15f,
    1.056228062e-15f, 8.881784197e-16f, 7.468660602e-16f, 6.280369727e-16f,
    5.281140312e-16f, 4.440892099e-16f, 3.734330301e-16f, 3.140184864e-16f,
    2.640570156e-16f, 2.220446049e-16f, 1.867165151e-16f, 1.570092432e-16f,
};

// The scale-factor bit lengths (ARTIST 0x82159700) and the LSF scale-factor counts (ARTIST 0x82159720).
const char CMpegLayer3Base::slen[2][16] =
{
    { 0, 0, 0, 0, 3, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4 },
    { 0, 1, 2, 3, 0, 1, 2, 3, 1, 2, 3, 1, 2, 3, 2, 3 },
};

const u8 CMpegBase::sNumSfbBlock[6][3][4] =
{
    { { 6, 5, 5, 5 }, { 9, 9, 9, 9 }, { 6, 9, 9, 9 } },
    { { 6, 5, 7, 3 }, { 9, 9, 12, 6 }, { 6, 9, 12, 6 } },
    { { 11, 10, 0, 0 }, { 18, 18, 0, 0 }, { 15, 18, 0, 0 } },
    { { 7, 7, 7, 0 }, { 12, 12, 12, 0 }, { 6, 15, 12, 0 } },
    { { 6, 6, 6, 3 }, { 12, 9, 9, 6 }, { 6, 12, 9, 6 } },
    { { 8, 8, 5, 0 }, { 15, 12, 9, 0 }, { 6, 18, 9, 0 } },
};

namespace
{

// The pre-emphasis table Dequantize adds to the long-block scale factors when preFlag is set
// (ARTIST 0x82159768, 22 bytes).
const s8 pretab[22] =
{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 3, 2, 0,
};

// SToPowerOf4over3's piecewise-linear |x|^(4/3) coefficients (ARTIST 0x82159780): per leading-zero
// bucket a {offset, slope} pair, used as offset + slope * x.
const f32 sToPowerOf4over3Coefficients[9][2] =
{
    -71694.5f, // 0x82159780
    28.9105f, // 0x82159784
    -28452.0f, // 0x82159788
    22.9463f, // 0x8215978C
    -11291.2f, // 0x82159790
    18.2125f, // 0x82159794
    -4480.91f, // 0x82159798
    14.4553f, // 0x8215979C
    -1778.25f, // 0x821597A0
    11.4731f, // 0x821597A4
    -705.698f, // 0x821597A8
    9.10624f, // 0x821597AC
    -334.532f, // 0x821597B0
    7.65322f, // 0x821597B4
    -132.438f, // 0x821597B8
    6.06935f, // 0x821597BC
    -52.3025f, // 0x821597C0
    4.80926f, // 0x821597C4
};

} // namespace

// n^(4/3) of the first 32 values (0x821597C8).
const f32 CMpegLayer3Base::sToPowerOf4over3Coefficients0To31[32] =
{
    0.0f, 1.0f, 2.519842f, 4.326749f, 6.349604f, 8.54988f, // 0x821597C8
    10.902724f, 13.390518f, 16.0f, 18.720755f, 21.544348f, 24.463781f, // 0x821597E0
    27.473143f, 30.56735f, 33.741993f, 36.99318f, 40.317474f, 43.71179f, // 0x821597F8
    47.173344f, 50.69963f, 54.288353f, 57.93741f, 61.644863f, 65.40894f, // 0x82159810
    69.22798f, 73.10044f, 77.024895f, 81.0f, 85.02449f, 89.09719f, // 0x82159828
    93.21697f, 97.3828f, // 0x82159840
};

// The scale-factor-band table the PDB names CMpegLayer3Base::sfBandIndex[6] (sizeof 0x3C each: 23
// long-block boundaries and 14 short-block boundaries). ARTIST's copy is at 0x82159848; the rows
// are read from the image, in the order the image holds them (sfreq 0..2 are the LSF rates).
const SBI CMpegLayer3Base::sfBandIndex[6] =
{
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576 }, { 0, 4, 8, 12, 18, 24, 32, 42, 56, 74, 100, 132, 174, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 114, 136, 162, 194, 232, 278, 330, 394, 464, 540, 576 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 136, 180, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 134, 174, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 52, 62, 74, 90, 110, 134, 162, 196, 238, 288, 342, 418, 576 }, { 0, 4, 8, 12, 16, 22, 30, 40, 52, 66, 84, 106, 136, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 42, 50, 60, 72, 88, 106, 128, 156, 190, 230, 276, 330, 384, 576 }, { 0, 4, 8, 12, 16, 22, 28, 38, 50, 64, 80, 100, 126, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 54, 66, 82, 102, 126, 156, 194, 240, 296, 364, 448, 550, 576 }, { 0, 4, 8, 12, 16, 22, 30, 42, 58, 78, 104, 138, 180, 192 } },
};

namespace
{

// The tan(is_pos * pi / 12) ratios of MPEG-1 intensity stereo (ARTIST 0x821599B0; entry 6 is the
// "infinite" ratio, entry 7 on is the mirrored half).
const f32 TAN12[16] =
{
    0.0f, // 0x821599B0
    0.2679492f, // 0x821599B4
    0.57735026f, // 0x821599B8
    1.0f, // 0x821599BC
    1.7320508f, // 0x821599C0
    3.732051f, // 0x821599C4
    1e+11f, // 0x821599C8
    -3.732051f, // 0x821599CC
    -1.7320508f, // 0x821599D0
    -1.0f, // 0x821599D4
    -0.57735026f, // 0x821599D8
    -0.2679492f, // 0x821599DC
    0.0f, // 0x821599E0
    0.2679492f, // 0x821599E4
    0.57735026f, // 0x821599E8
    1.0f, // 0x821599EC
};

// The LSF intensity-stereo scales (ARTIST 0x821599F0): row 0 is 2^(-n/4), row 1 is 2^(-n/2).
const f32 kIsLsfScale[2][32] =
{
    {
    1.0f, // 0x821599F0
    0.8408964f, // 0x821599F4
    0.70710677f, // 0x821599F8
    0.59460354f, // 0x821599FC
    0.5f, // 0x82159A00
    0.4204482f, // 0x82159A04
    0.35355338f, // 0x82159A08
    0.29730177f, // 0x82159A0C
    0.25f, // 0x82159A10
    0.2102241f, // 0x82159A14
    0.17677669f, // 0x82159A18
    0.14865088f, // 0x82159A1C
    0.125f, // 0x82159A20
    0.10511205f, // 0x82159A24
    0.088388346f, // 0x82159A28
    0.07432544f, // 0x82159A2C
    0.0625f, // 0x82159A30
    0.052556027f, // 0x82159A34
    0.044194173f, // 0x82159A38
    0.03716272f, // 0x82159A3C
    0.03125f, // 0x82159A40
    0.026278013f, // 0x82159A44
    0.022097087f, // 0x82159A48
    0.01858136f, // 0x82159A4C
    0.015625f, // 0x82159A50
    0.013139007f, // 0x82159A54
    0.011048543f, // 0x82159A58
    0.00929068f, // 0x82159A5C
    0.0078125f, // 0x82159A60
    0.0065695033f, // 0x82159A64
    0.0055242716f, // 0x82159A68
    0.00464534f, // 0x82159A6C
    },
    {
    1.0f, // 0x82159A70
    0.70710677f, // 0x82159A74
    0.5f, // 0x82159A78
    0.35355338f, // 0x82159A7C
    0.25f, // 0x82159A80
    0.17677669f, // 0x82159A84
    0.125f, // 0x82159A88
    0.088388346f, // 0x82159A8C
    0.0625f, // 0x82159A90
    0.044194173f, // 0x82159A94
    0.03125f, // 0x82159A98
    0.022097087f, // 0x82159A9C
    0.015625f, // 0x82159AA0
    0.011048543f, // 0x82159AA4
    0.0078125f, // 0x82159AA8
    0.0055242716f, // 0x82159AAC
    0.00390625f, // 0x82159AB0
    0.0027621358f, // 0x82159AB4
    0.001953125f, // 0x82159AB8
    0.0013810679f, // 0x82159ABC
    0.0009765625f, // 0x82159AC0
    0.00069053395f, // 0x82159AC4
    0.00048828125f, // 0x82159AC8
    0.00034526698f, // 0x82159ACC
    0.00024414062f, // 0x82159AD0
    0.00017263349f, // 0x82159AD4
    0.00012207031f, // 0x82159AD8
    8.6316744e-05f, // 0x82159ADC
    6.1035156e-05f, // 0x82159AE0
    4.3158372e-05f, // 0x82159AE4
    3.0517578e-05f, // 0x82159AE8
    2.1579186e-05f, // 0x82159AEC
    },
};

} // namespace

// The alias-reduction coefficients (PDB: static const AntiAliasCoefficients sAntiAliasCoefficients; ARTIST
// 0x82158F20): cs[8] then ca[8].
const AntiAliasCoefficients CMpegLayer3Base::sAntiAliasCoefficients =
{
    {
    0.8574929f, // 0x82158F20
    0.881742f, // 0x82158F24
    0.94962865f, // 0x82158F28
    0.9833146f, // 0x82158F2C
    0.9955178f, // 0x82158F30
    0.9991606f, // 0x82158F34
    0.9998992f, // 0x82158F38
    0.99999315f, // 0x82158F3C
    },
    {
    -0.51449573f, // 0x82158F40
    -0.47173196f, // 0x82158F44
    -0.31337744f, // 0x82158F48
    -0.1819132f, // 0x82158F4C
    -0.09457419f, // 0x82158F50
    -0.040965583f, // 0x82158F54
    -0.014198569f, // 0x82158F58
    -0.0036999746f, // 0x82158F5C
    },
};

// ARTIST 0x82B8C278. The |x|^(4/3) of each 16-bit quantised value is a table lookup plus a line:
// the bit length of the value picks one of nine {offset, slope} pairs (the length is the population
// count of the value with every bit below its top bit set; Hacker's Delight's pop, in its signed form).
// The index is 14 minus that length, capped at 8.
void CMpegLayer3Base::SToPowerOf4over3(s32 SToPowerOf4over3Count, s16 *pSToPowerOf4over3Input,
                                       f32 *pSToPowerOf4over3Results)
{
    for (s32 i = 0; i < SToPowerOf4over3Count; ++i)
    {
        const s32 value = pSToPowerOf4over3Input[i];
        s32 x = value;
        x |= x >> 1;
        x |= x >> 2;
        x |= x >> 4;
        x |= x >> 8;
        x |= x >> 16;
        x = x - ((x >> 1) & 0x55555555);
        x = (x & 0x33333333) + ((x >> 2) & 0x33333333);
        x = (x + (x >> 4)) & 0x0F0F0F0F;
        x = x + (x >> 8);
        x = x + (x >> 16);
        s32 SToPowerOf4over3Index = 14 - (x & 0x3F);
        if (SToPowerOf4over3Index > 8)
            SToPowerOf4over3Index = 8;
        // ARTIST multiplies and adds without fusing (0x82B8C350): the two terms are elements of an array. The name is ours.
        f32 term[3];
        term[2] = static_cast<f32>(value);
        term[0] = sToPowerOf4over3Coefficients[SToPowerOf4over3Index][1] * term[2];
        term[1] = sToPowerOf4over3Coefficients[SToPowerOf4over3Index][0];
        *pSToPowerOf4over3Results++ = term[0] + term[1];
    }
}

// ARTIST 0x82B8C5A0 (an export hole: the unnamed function Stereo calls).
void CMpegLayer3Base::I_Stereo_K_Values(u32 is_pos, u32 io_type, u32 i, f32 (*k)[576])
{
    if (is_pos == 0)
    {
        k[1][i] = 1.0f;
        k[0][i] = 1.0f;
    }
    else if (is_pos & 1)
    {
        k[0][i] = kIsLsfScale[io_type][(is_pos + 1) >> 1];
        k[1][i] = 1.0f;
    }
    else
    {
        k[0][i] = 1.0f;
        k[1][i] = kIsLsfScale[io_type][is_pos >> 1];
    }
}

// ARTIST 0x82B8C368. Long blocks scale the 22 long bands, mixed blocks the first 6 (LSF rates, sfreq
// below 3) or 8, short blocks none; short and mixed blocks then scale each short band's three
// windows. A band whose gain is exactly 1.0 is left alone.
void CMpegLayer3Base::Dequantize(u32 ch, u32 gr, f32 *samples)
{
    const GranuleInfo *gr_info = &mGranuleInfo[ch][gr];
    const Layer3ScaleFactors *scalefac = &mScaleFactors[ch];
    const SBI *sbi = &sfBandIndex[sfreq];
    const f32 *gain = mpLoadedTwoToNegativeQuarterPower + 45;

    s32 longBands;
    if (gr_info->windowSwitchingFlag && gr_info->blockType == 2)
    {
        if (gr_info->mixedBlockFlag)
            longBands = sfreq < 3 ? 6 : 8;
        else
            longBands = 0;
    }
    else
    {
        longBands = 22;
    }

    for (s32 sfb = 0; sfb < longBands; ++sfb)
    {
        const s32 start = sbi->l[sfb];
        const s32 width = sbi->l[sfb + 1] - start;
        s32 scale = scalefac->longBlock[sfb];
        if (gr_info->preFlag)
            scale += pretab[sfb];
        const f32 g = gain[(scale << gr_info->scaleFacScale) * 2];
        if (g != 1.0f)
            ScaleSamples(samples + start, g, width);
    }

    if (longBands == 22)
        longBands = 13;
    else if (longBands != 0)
        longBands = 3;
    for (s32 sfb = longBands; sfb < 13; ++sfb)
    {
        s32 pos = sbi->s[sfb] * 3;
        const s32 width = sbi->s[sfb + 1] - sbi->s[sfb];
        // The three windows are written out one after another in ARTIST (as in its Snd twin, 0x82B77740..
        // 0x82B77838); a counted loop over the windows compiles rolled.
        {
            const f32 g = gain[((scalefac->shortBlock[0][sfb] << gr_info->scaleFacScale)
                                + gr_info->subBlockGain[0] * 4) * 2];
            if (g != 1.0f)
                ScaleSamples(samples + pos, g, width);
            pos += width;
        }
        {
            const f32 g = gain[((scalefac->shortBlock[1][sfb] << gr_info->scaleFacScale)
                                + gr_info->subBlockGain[1] * 4) * 2];
            if (g != 1.0f)
                ScaleSamples(samples + pos, g, width);
            pos += width;
        }
        {
            const f32 g = gain[((scalefac->shortBlock[2][sfb] << gr_info->scaleFacScale)
                                + gr_info->subBlockGain[2] * 4) * 2];
            if (g != 1.0f)
                ScaleSamples(samples + pos, g, width);
            pos += width;
        }
    }
}

// ARTIST 0x82B8D208. The alias-reduction butterflies across the sub-band boundaries (31 of them, or
// the single first one of a mixed block); pure short blocks have none. Each of the eight pairs
// around a boundary rotates by (cs, ca); the second output uses -ca as a literal (the ARTIST pool
// words 0x821564AC..0x821564C8 hold the eight values).
void CMpegLayer3Base::AntiAlias(u32 ch, u32 gr, f32 *samples)
{
    const GranuleInfo *gr_info = &mGranuleInfo[ch][gr];
    if (gr_info->windowSwitchingFlag && gr_info->blockType == 2 && !gr_info->mixedBlockFlag)
        return;

    f32 *end;
    if (gr_info->windowSwitchingFlag && gr_info->mixedBlockFlag && gr_info->blockType == 2)
        end = samples + 18;
    else
        end = samples + 558;

    for (f32 *p = samples; p < end; p += 18)
    {
        f32 temp;

        temp = p[17];
        p[17] = p[17] * sAntiAliasCoefficients.cs[0] - p[18] * sAntiAliasCoefficients.ca[0];
        p[18] = p[18] * sAntiAliasCoefficients.cs[0] - temp * 0.51449573f; // 0x821564AC

        temp = p[16];
        p[16] = p[16] * sAntiAliasCoefficients.cs[1] - p[19] * sAntiAliasCoefficients.ca[1];
        p[19] = p[19] * sAntiAliasCoefficients.cs[1] - temp * 0.47173196f; // 0x821564B0

        temp = p[15];
        p[15] = p[15] * sAntiAliasCoefficients.cs[2] - p[20] * sAntiAliasCoefficients.ca[2];
        p[20] = p[20] * sAntiAliasCoefficients.cs[2] - temp * 0.31337744f; // 0x821564B4

        temp = p[14];
        p[14] = p[14] * sAntiAliasCoefficients.cs[3] - p[21] * sAntiAliasCoefficients.ca[3];
        p[21] = p[21] * sAntiAliasCoefficients.cs[3] - temp * 0.1819132f; // 0x821564B8

        temp = p[13];
        p[13] = p[13] * sAntiAliasCoefficients.cs[4] - p[22] * sAntiAliasCoefficients.ca[4];
        p[22] = p[22] * sAntiAliasCoefficients.cs[4] - temp * 0.09457419f; // 0x821564BC

        temp = p[12];
        p[12] = p[12] * sAntiAliasCoefficients.cs[5] - p[23] * sAntiAliasCoefficients.ca[5];
        p[23] = p[23] * sAntiAliasCoefficients.cs[5] - temp * 0.040965583f; // 0x821564C0

        temp = p[11];
        p[11] = p[11] * sAntiAliasCoefficients.cs[6] - p[24] * sAntiAliasCoefficients.ca[6];
        p[24] = p[24] * sAntiAliasCoefficients.cs[6] - temp * 0.014198569f; // 0x821564C4

        temp = p[10];
        p[10] = p[10] * sAntiAliasCoefficients.cs[7] - p[25] * sAntiAliasCoefficients.ca[7];
        p[25] = p[25] * sAntiAliasCoefficients.cs[7] - temp * 0.0036999746f; // 0x821564C8
    }
}

// IMDCT window per block type (0 normal, 1 start, 2 short, 3 stop): the PDB names it `win` (static float [4][36]); the values
// are ARTIST 0x82159B30..0x82159D6F (4 x 36 floats), dumped from the image.
static const f32 win[4][36] =
{
    {
        0.016141215f, // 0x82159B30
        0.05360318f, // 0x82159B34
        0.100707136f, // 0x82159B38
        0.16280818f, // 0x82159B3C
        0.5f, // 0x82159B40
        0.38388735f, // 0x82159B44
        0.6206114f, // 0x82159B48
        1.1659756f, // 0x82159B4C
        3.8720753f, // 0x82159B50
        -4.225629f, // 0x82159B54
        -1.519529f, // 0x82159B58
        -0.97416484f, // 0x82159B5C
        -0.73744076f, // 0x82159B60
        -1.2071068f, // 0x82159B64
        -0.5163616f, // 0x82159B68
        -0.45426053f, // 0x82159B6C
        -0.40715656f, // 0x82159B70
        -0.3696946f, // 0x82159B74
        -0.3387627f, // 0x82159B78
        -0.31242222f, // 0x82159B7C
        -0.28939587f, // 0x82159B80
        -0.26880082f, // 0x82159B84
        -0.5f, // 0x82159B88
        -0.23251417f, // 0x82159B8C
        -0.21596715f, // 0x82159B90
        -0.20004979f, // 0x82159B94
        -0.18449493f, // 0x82159B98
        -0.16905846f, // 0x82159B9C
        -0.15350361f, // 0x82159BA0
        -0.13758625f, // 0x82159BA4
        -0.12103922f, // 0x82159BA8
        -0.20710678f, // 0x82159BAC
        -0.084752575f, // 0x82159BB0
        -0.06415752f, // 0x82159BB4
        -0.041131172f, // 0x82159BB8
        -0.014790705f, // 0x82159BBC
    },
    {
        0.016141215f, // 0x82159BC0
        0.05360318f, // 0x82159BC4
        0.100707136f, // 0x82159BC8
        0.16280818f, // 0x82159BCC
        0.5f, // 0x82159BD0
        0.38388735f, // 0x82159BD4
        0.6206114f, // 0x82159BD8
        1.1659756f, // 0x82159BDC
        3.8720753f, // 0x82159BE0
        -4.225629f, // 0x82159BE4
        -1.519529f, // 0x82159BE8
        -0.97416484f, // 0x82159BEC
        -0.73744076f, // 0x82159BF0
        -1.2071068f, // 0x82159BF4
        -0.5163616f, // 0x82159BF8
        -0.45426053f, // 0x82159BFC
        -0.40715656f, // 0x82159C00
        -0.3696946f, // 0x82159C04
        -0.33908543f, // 0x82159C08
        -0.3151181f, // 0x82159C0C
        -0.29642227f, // 0x82159C10
        -0.28184548f, // 0x82159C14
        -0.5411961f, // 0x82159C18
        -0.2621323f, // 0x82159C1C
        -0.25387916f, // 0x82159C20
        -0.2329629f, // 0x82159C24
        -0.19852729f, // 0x82159C28
        -0.15233535f, // 0x82159C2C
        -0.0964964f, // 0x82159C30
        -0.03342383f, // 0x82159C34
        0.0f, // 0x82159C38
        0.0f, // 0x82159C3C
        0.0f, // 0x82159C40
        0.0f, // 0x82159C44
        0.0f, // 0x82159C48
        0.0f, // 0x82159C4C
    },
    {
        0.0483008f, // 0x82159C50
        0.15715657f, // 0x82159C54
        0.28325045f, // 0x82159C58
        0.42953748f, // 0x82159C5C
        1.2071068f, // 0x82159C60
        0.8242648f, // 0x82159C64
        1.1451749f, // 0x82159C68
        1.769529f, // 0x82159C6C
        4.5470223f, // 0x82159C70
        -3.489053f, // 0x82159C74
        -0.7329629f, // 0x82159C78
        -0.15076515f, // 0x82159C7C
        0.0f, // 0x82159C80
        0.0f, // 0x82159C84
        0.0f, // 0x82159C88
        0.0f, // 0x82159C8C
        0.0f, // 0x82159C90
        0.0f, // 0x82159C94
        0.0f, // 0x82159C98
        0.0f, // 0x82159C9C
        0.0f, // 0x82159CA0
        0.0f, // 0x82159CA4
        0.0f, // 0x82159CA8
        0.0f, // 0x82159CAC
        0.0f, // 0x82159CB0
        0.0f, // 0x82159CB4
        0.0f, // 0x82159CB8
        0.0f, // 0x82159CBC
        0.0f, // 0x82159CC0
        0.0f, // 0x82159CC4
        0.0f, // 0x82159CC8
        0.0f, // 0x82159CCC
        0.0f, // 0x82159CD0
        0.0f, // 0x82159CD4
        0.0f, // 0x82159CD8
        0.0f, // 0x82159CDC
    },
    {
        -0.0f, // 0x82159CE0
        -0.0f, // 0x82159CE4
        -0.0f, // 0x82159CE8
        -0.0f, // 0x82159CEC
        -0.0f, // 0x82159CF0
        -0.0f, // 0x82159CF4
        0.15076514f, // 0x82159CF8
        0.7329629f, // 0x82159CFC
        3.489053f, // 0x82159D00
        -4.5470223f, // 0x82159D04
        -1.769529f, // 0x82159D08
        -1.1451749f, // 0x82159D0C
        -0.8313774f, // 0x82159D10
        -1.306563f, // 0x82159D14
        -0.54142016f, // 0x82159D18
        -0.46528974f, // 0x82159D1C
        -0.4106699f, // 0x82159D20
        -0.3700468f, // 0x82159D24
        -0.3387627f, // 0x82159D28
        -0.31242222f, // 0x82159D2C
        -0.28939587f, // 0x82159D30
        -0.26880082f, // 0x82159D34
        -0.5f, // 0x82159D38
        -0.23251417f, // 0x82159D3C
        -0.21596715f, // 0x82159D40
        -0.20004979f, // 0x82159D44
        -0.18449493f, // 0x82159D48
        -0.16905846f, // 0x82159D4C
        -0.15350361f, // 0x82159D50
        -0.13758625f, // 0x82159D54
        -0.12103922f, // 0x82159D58
        -0.20710678f, // 0x82159D5C
        -0.084752575f, // 0x82159D60
        -0.06415752f, // 0x82159D64
        -0.041131172f, // 0x82159D68
        -0.014790705f, // 0x82159D6C
    },
};

// Three 12-point IMDCTs of one short-block sub-band, one per window, each windowed and overlap-added at row 6, 12 or 18
// of output (PDB rw::audio::core::Imdct12X1; ARTIST 0x82B8D470). input holds the windows' lines interleaved. Not exact yet: ARTIST scales tmp4
// (0x82B8D620) before it subtracts tmp3 from save (0x82B8D624), which shifts the registers behind.
// 0.5411961f, 1.306563f and 0.70710677f are the DCT's cos8_0, cos8_1 and cos4_0 (0x82157030..0x82157038): the compiler reads the
// unit's first equal constant.
static void Imdct12X1(f32 (*input)[4], f32 (*output)[4])
{
    s32 i;
    for (i = 0; i < 36; i += 4)
    {
        output[i][0] = output[i + 1][0] = output[i + 2][0] = output[i + 3][0] = 0.0f;
    }

    f32 tmp0, tmp1, tmp2, tmp3, tmp4, tmp5, tmp6, tmp7, tmp8, tmp9, tmp10, tmp11;
    f32 save;
    f32 pp1;
    f32 pp2;
    f32 sum;
    s32 offset = 0;
    for (i = 0; i < 3; ++i)
    {
        // Input aliasing for the 12-point IDCT.
        input[15 + i][0] += input[12 + i][0];
        input[12 + i][0] += input[9 + i][0];
        input[9 + i][0] += input[6 + i][0];
        input[6 + i][0] += input[3 + i][0];
        input[3 + i][0] += input[0 + i][0];

        // Input aliasing on the odd indices (for the 6-point IDCT).
        input[15 + i][0] += input[9 + i][0];
        input[9 + i][0] += input[3 + i][0];

        // 3-point IDCT on the even indices.
        pp2 = input[12 + i][0] * 0.5f;       // 0x82001DA0
        pp1 = input[6 + i][0] * 0.8660254f;  // 0x821564CC
        sum = input[0 + i][0] + pp2;
        tmp1 = input[0 + i][0] - input[12 + i][0];
        tmp0 = sum + pp1;
        tmp2 = sum - pp1;

        // 3-point IDCT on the odd indices.
        pp2 = input[15 + i][0] * 0.5f;
        pp1 = input[9 + i][0] * 0.8660254f; // 0x821564CC
        tmp3 = input[3 + i][0] + pp2;
        tmp4 = input[3 + i][0] - input[15 + i][0];
        tmp5 = tmp3 + pp1;
        tmp3 -= pp1;

        // Twiddle factors on the odd indices.
        tmp3 *= 1.9318516f;  // 0x821564D0
        tmp4 *= 0.70710677f; // 0x82157038
        tmp5 *= 0.5176381f;  // 0x821564D4

        // Output butterflies on the two 3-point IDCTs.
        save = tmp0;
        tmp0 += tmp5;
        tmp5 = save - tmp5;
        save = tmp1;
        tmp1 += tmp4;
        tmp4 = save - tmp4;
        save = tmp2;
        tmp2 += tmp3;
        tmp3 = save - tmp3;

        // Twiddle factors for the 12-point IDCT.
        tmp0 *= 0.5043145f;  // 0x821564D8
        tmp1 *= 0.5411961f; // 0x82157030
        tmp2 *= 0.6302362f;  // 0x821564DC
        tmp3 *= 0.8213398f;  // 0x821564E0
        tmp4 *= 1.306563f; // 0x82157034
        tmp5 *= 3.830649f;   // 0x821564E4

        // The 12-point modified IDCT times the short window, in the order in which ARTIST's constants first appear.
        tmp8 = -tmp0 * 0.7933533f;  // 0x821564E8
        tmp9 = -tmp0 * 0.6087614f;  // 0x821564EC
        tmp7 = -tmp1 * 0.9238795f;  // 0x821564F0
        tmp10 = -tmp1 * 0.38268343f;  // 0x821564F4
        tmp6 = -tmp2 * 0.9914449f;  // 0x821564F8
        tmp11 = -tmp2 * 0.13052619f;  // 0x821564FC
        tmp1 = tmp4 * 0.38268343f; // 0x82156500
        tmp4 = -tmp4 * 0.9238795f; // 0x821564F0
        save = tmp5;
        tmp0 = tmp3;
        tmp3 = -tmp5 * 0.7933533f; // 0x821564E8
        tmp5 = -tmp0 * 0.9914449f; // 0x821564F8
        tmp2 = save * 0.6087614f; // 0x82156508
        tmp0 *= 0.13052619f; // 0x82156504

        if (offset == 0)
        {
            output[6][0] += tmp0;
            output[7][0] += tmp1;
            output[8][0] += tmp2;
            output[9][0] += tmp3;
            output[10][0] += tmp4;
            output[11][0] += tmp5;
            output[12][0] += tmp6;
            output[13][0] += tmp7;
            output[14][0] += tmp8;
            output[15][0] += tmp9;
            output[16][0] += tmp10;
            output[17][0] += tmp11;
        }
        else if (offset == 6)
        {
            output[12][0] += tmp0;
            output[13][0] += tmp1;
            output[14][0] += tmp2;
            output[15][0] += tmp3;
            output[16][0] += tmp4;
            output[17][0] += tmp5;
            output[18][0] += tmp6;
            output[19][0] += tmp7;
            output[20][0] += tmp8;
            output[21][0] += tmp9;
            output[22][0] += tmp10;
            output[23][0] += tmp11;
        }
        else
        {
            output[18][0] += tmp0;
            output[19][0] += tmp1;
            output[20][0] += tmp2;
            output[21][0] += tmp3;
            output[22][0] += tmp4;
            output[23][0] += tmp5;
            output[24][0] += tmp6;
            output[25][0] += tmp7;
            output[26][0] += tmp8;
            output[27][0] += tmp9;
            output[28][0] += tmp10;
            output[29][0] += tmp11;
        }
        offset += 6;
    }
}

// 36-point IMDCT of one sub-band (PDB rw::audio::core::Imdct36X1; ARTIST 0x82B8D840): input aliasing, two 9-point IDCTs on the even and the odd
// lines, the butterflies between them, then the window. The first sum of each IDCT half is made term by term (each has its own
// evaluation order in ARTIST, which one expression loses).
static void Imdct36X1(f32 (*input)[4], f32 (*output)[4], const f32* window)
{
    input[17][0] += input[16][0];
    input[16][0] += input[15][0];
    input[15][0] += input[14][0];
    input[14][0] += input[13][0];
    input[13][0] += input[12][0];
    input[12][0] += input[11][0];
    input[11][0] += input[10][0];
    input[10][0] += input[9][0];
    input[9][0] += input[8][0];
    input[8][0] += input[7][0];
    input[7][0] += input[6][0];
    input[6][0] += input[5][0];
    input[5][0] += input[4][0];
    input[4][0] += input[3][0];
    input[3][0] += input[2][0];
    input[2][0] += input[1][0];
    input[1][0] += input[0][0];

    input[17][0] += input[15][0];
    input[15][0] += input[13][0];
    input[13][0] += input[11][0];
    input[11][0] += input[9][0];
    input[9][0] += input[7][0];
    input[7][0] += input[5][0];
    input[5][0] += input[3][0];
    input[3][0] += input[1][0];

    // 9-point IDCT on the even indices.
    const f32 i0 = input[0][0] * 2.0f;
    const f32 i0p12 = i0 + input[12][0];
    f32 tmp0 = input[4][0] * 1.8793852f; // 0x8215653C
    tmp0 += input[8][0] * 1.5320889f; // 0x82156534
    tmp0 += input[16][0] * 0.34729636f; // 0x82156538
    tmp0 += i0p12;
    const f32 tmp1 = i0 + input[4][0] - input[8][0] - input[12][0] - input[12][0] - input[16][0];
    const f32 tmp2 = i0p12 - input[4][0] * 0.34729636f - input[8][0] * 1.8793852f + input[16][0] * 1.5320889f; // 0x82156538, 0x8215653C, 0x82156534
    const f32 tmp3 = i0p12 - input[4][0] * 1.5320889f + input[8][0] * 0.34729636f - input[16][0] * 1.8793852f; // 0x82156534, 0x82156538, 0x8215653C
    const f32 tmp4 = input[0][0] - input[4][0] + input[8][0] - input[12][0] + input[16][0];

    const f32 i6 = input[6][0] * 1.7320508f; // 0x82156528
    f32 tmp0_ = input[2][0] * 1.9696155f; // 0x82156530
    tmp0_ += i6;
    tmp0_ += input[10][0] * 1.2855753f; // 0x8215652C
    tmp0_ += input[14][0] * 0.6840403f; // 0x82156524
    const f32 tmp1_ = (input[2][0] - input[10][0] - input[14][0]) * 1.7320508f; // 0x82156528
    const f32 tmp2_ = input[2][0] * 1.2855753f - i6 - input[10][0] * 0.6840403f + input[14][0] * 1.9696155f; // 0x8215652C, 0x82156524, 0x82156530
    const f32 tmp3_ = input[2][0] * 0.6840403f - i6 + input[10][0] * 1.9696155f - input[14][0] * 1.2855753f; // 0x82156524, 0x82156530, 0x8215652C

    // 9-point IDCT on the odd indices.
    const f32 i0o = input[1][0] * 2.0f;
    const f32 i0p12o = i0o + input[13][0];
    f32 tmp0o = input[5][0] * 1.8793852f; // 0x8215653C
    tmp0o += input[9][0] * 1.5320889f; // 0x82156534
    tmp0o += input[17][0] * 0.34729636f; // 0x82156538
    tmp0o += i0p12o;
    const f32 tmp1o = i0o + input[5][0] - input[9][0] - input[13][0] - input[13][0] - input[17][0];
    const f32 tmp2o = i0p12o - input[5][0] * 0.34729636f - input[9][0] * 1.8793852f + input[17][0] * 1.5320889f; // 0x82156538, 0x8215653C, 0x82156534
    const f32 tmp3o = i0p12o - input[5][0] * 1.5320889f + input[9][0] * 0.34729636f - input[17][0] * 1.8793852f; // 0x82156534, 0x82156538, 0x8215653C
    const f32 tmp4o = (input[1][0] - input[5][0] + input[9][0] - input[13][0] + input[17][0]) * 0.70710677f; // 0x82157038

    const f32 i6o = input[7][0] * 1.7320508f; // 0x82156528
    f32 tmp0o_ = input[3][0] * 1.9696155f; // 0x82156530
    tmp0o_ += i6o;
    tmp0o_ += input[11][0] * 1.2855753f; // 0x8215652C
    tmp0o_ += input[15][0] * 0.6840403f; // 0x82156524
    const f32 tmp1o_ = (input[3][0] - input[11][0] - input[15][0]) * 1.7320508f; // 0x82156528
    const f32 tmp2o_ = input[3][0] * 1.2855753f - i6o - input[11][0] * 0.6840403f + input[15][0] * 1.9696155f; // 0x8215652C, 0x82156524, 0x82156530
    const f32 tmp3o_ = input[3][0] * 0.6840403f - i6o + input[11][0] * 1.9696155f - input[15][0] * 1.2855753f; // 0x82156524, 0x82156530, 0x8215652C

    // Butterflies and the twiddle factors of the 36-point IDCT.
    f32 tmp[18];
    f32 e;
    f32 o;
    e = tmp0 + tmp0_;
    o = (tmp0o + tmp0o_) * 0.5019099f; // 0x82156520
    tmp[0] = e + o;
    tmp[17] = e - o;
    e = tmp1 + tmp1_;
    o = (tmp1o + tmp1o_) * 0.5176381f; // 0x821564D4
    tmp[1] = e + o;
    tmp[16] = e - o;
    e = tmp2 + tmp2_;
    o = (tmp2o + tmp2o_) * 0.55168897f; // 0x8215651C
    tmp[2] = e + o;
    tmp[15] = e - o;
    e = tmp3 + tmp3_;
    o = (tmp3o + tmp3o_) * 0.61038727f; // 0x82156518
    tmp[3] = e + o;
    tmp[14] = e - o;
    tmp[4] = tmp4 + tmp4o;
    tmp[13] = tmp4 - tmp4o;
    e = tmp3 - tmp3_;
    o = (tmp3o - tmp3o_) * 0.8717234f; // 0x82156514
    tmp[5] = e + o;
    tmp[12] = e - o;
    e = tmp2 - tmp2_;
    o = (tmp2o - tmp2o_) * 1.1831008f; // 0x82156510
    tmp[6] = e + o;
    tmp[11] = e - o;
    e = tmp1 - tmp1_;
    o = (tmp1o - tmp1o_) * 1.9318516f; // 0x821564D0
    tmp[7] = e + o;
    tmp[10] = e - o;
    e = tmp0 - tmp0_;
    o = (tmp0o - tmp0o_) * 5.7368565f; // 0x8215650C
    tmp[8] = e + o;
    tmp[9] = e - o;

    output[0][0] = window[0] * tmp[9];
    output[1][0] = window[1] * tmp[10];
    output[2][0] = window[2] * tmp[11];
    output[3][0] = window[3] * tmp[12];
    output[4][0] = window[4] * tmp[13];
    output[5][0] = window[5] * tmp[14];
    output[6][0] = window[6] * tmp[15];
    output[7][0] = window[7] * tmp[16];
    output[8][0] = window[8] * tmp[17];
    output[9][0] = window[9] * tmp[17];
    output[10][0] = window[10] * tmp[16];
    output[11][0] = window[11] * tmp[15];
    output[12][0] = window[12] * tmp[14];
    output[13][0] = window[13] * tmp[13];
    output[14][0] = window[14] * tmp[12];
    output[15][0] = window[15] * tmp[11];
    output[16][0] = window[16] * tmp[10];
    output[17][0] = window[17] * tmp[9];
    output[18][0] = window[18] * tmp[8];
    output[19][0] = window[19] * tmp[7];
    output[20][0] = window[20] * tmp[6];
    output[21][0] = window[21] * tmp[5];
    output[22][0] = window[22] * tmp[4];
    output[23][0] = window[23] * tmp[3];
    output[24][0] = window[24] * tmp[2];
    output[25][0] = window[25] * tmp[1];
    output[26][0] = window[26] * tmp[0];
    output[27][0] = window[27] * tmp[0];
    output[28][0] = window[28] * tmp[1];
    output[29][0] = window[29] * tmp[2];
    output[30][0] = window[30] * tmp[3];
    output[31][0] = window[31] * tmp[4];
    output[32][0] = window[32] * tmp[5];
    output[33][0] = window[33] * tmp[6];
    output[34][0] = window[34] * tmp[7];
    output[35][0] = window[35] * tmp[8];
}

// Overlap-add four interleaved sub-bands (PDB rw::audio::core::OverlapAddX4Implementation; ARTIST 0x82B8DDC0, 492 B): the first 18 IMDCT
// outputs plus the saved overlap are the sub-band's output, then the overlap becomes the last 18 outputs.
// ARTIST unrolls both 18-line runs inside one counted loop over the four lanes.
void OverlapAddX4Implementation(f32 (*outputBand)[4], f32 (*imdctOutput)[4], f32 (*prevBand)[4])
{
    for (s32 lane = 0; lane < 4; ++lane)
    {
        outputBand[0][lane] = imdctOutput[0][lane] + prevBand[0][lane];
        outputBand[1][lane] = imdctOutput[1][lane] + prevBand[1][lane];
        outputBand[2][lane] = imdctOutput[2][lane] + prevBand[2][lane];
        outputBand[3][lane] = imdctOutput[3][lane] + prevBand[3][lane];
        outputBand[4][lane] = imdctOutput[4][lane] + prevBand[4][lane];
        outputBand[5][lane] = imdctOutput[5][lane] + prevBand[5][lane];
        outputBand[6][lane] = imdctOutput[6][lane] + prevBand[6][lane];
        outputBand[7][lane] = imdctOutput[7][lane] + prevBand[7][lane];
        outputBand[8][lane] = imdctOutput[8][lane] + prevBand[8][lane];
        outputBand[9][lane] = imdctOutput[9][lane] + prevBand[9][lane];
        outputBand[10][lane] = imdctOutput[10][lane] + prevBand[10][lane];
        outputBand[11][lane] = imdctOutput[11][lane] + prevBand[11][lane];
        outputBand[12][lane] = imdctOutput[12][lane] + prevBand[12][lane];
        outputBand[13][lane] = imdctOutput[13][lane] + prevBand[13][lane];
        outputBand[14][lane] = imdctOutput[14][lane] + prevBand[14][lane];
        outputBand[15][lane] = imdctOutput[15][lane] + prevBand[15][lane];
        outputBand[16][lane] = imdctOutput[16][lane] + prevBand[16][lane];
        outputBand[17][lane] = imdctOutput[17][lane] + prevBand[17][lane];
        prevBand[0][lane] = imdctOutput[18][lane];
        prevBand[1][lane] = imdctOutput[19][lane];
        prevBand[2][lane] = imdctOutput[20][lane];
        prevBand[3][lane] = imdctOutput[21][lane];
        prevBand[4][lane] = imdctOutput[22][lane];
        prevBand[5][lane] = imdctOutput[23][lane];
        prevBand[6][lane] = imdctOutput[24][lane];
        prevBand[7][lane] = imdctOutput[25][lane];
        prevBand[8][lane] = imdctOutput[26][lane];
        prevBand[9][lane] = imdctOutput[27][lane];
        prevBand[10][lane] = imdctOutput[28][lane];
        prevBand[11][lane] = imdctOutput[29][lane];
        prevBand[12][lane] = imdctOutput[30][lane];
        prevBand[13][lane] = imdctOutput[31][lane];
        prevBand[14][lane] = imdctOutput[32][lane];
        prevBand[15][lane] = imdctOutput[33][lane];
        prevBand[16][lane] = imdctOutput[34][lane];
        prevBand[17][lane] = imdctOutput[35][lane];
    }
}

// ARTIST 0x82B8DFB0 (368 B). IMDCT + windowing + overlap-add of one granule, four sub-bands at a time, the Snd twin's
// Hybrid (src/SDKs/EATech/include/snd/CMpegLayer3Base.cpp) on this class's layout: the previous-block history is the
// one AllocateHybrid made, read through mpLoadedPrevBlockX4 (ARTIST 0x82B8DFC0 loads 0x2C4(r3), then adds the channel's
// 0x900-byte block, 0x82B8DFC4..0x82B8DFCC), and the window table is `win` (0x82B8DFE8 / 0x82B8DFEC: 0x82159B30).
// Mixed blocks: sub-bands 0 and 1 use the normal long window, 2 and 3 the short transform. The remaining groups of four
// sub-bands use the short transform for block type 2 and the block type's long window otherwise.
void CMpegLayer3Base::Hybrid(s32 ch, s32 gr, f32 (*outputSamples)[18][4])
{
    f32 (*lpPrev)[18][4] = mpLoadedPrevBlockX4[ch];
    const GranuleInfo *gr_info = &mGranuleInfo[ch][gr];

    f32 imdctOutputX4[36][4];
    s32 band;
    if (gr_info->windowSwitchingFlag && gr_info->mixedBlockFlag)
    {
        Imdct36X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[0][0][0]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][0]), win[0]);
        Imdct36X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[0][0][1]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][1]), win[0]);
        Imdct12X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[0][0][2]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][2]));
        Imdct12X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[0][0][3]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][3]));
        OverlapAddX4Implementation(outputSamples[0], imdctOutputX4, lpPrev[0]);
        band = 1;
    }
    else
    {
        // The start band is set on both paths (ARTIST 0x82B8E044 / 0x82B8E04C: li 1 after the mixed-block calls, li 0 on the
        // other path), not initialised before the test.
        band = 0;
    }

    if (gr_info->blockType == 2)
    {
        for (; band < 8; ++band)
        {
            for (s32 lane = 0; lane < 4; ++lane)
                Imdct12X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[band][0][lane]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][lane]));
            OverlapAddX4Implementation(outputSamples[band], imdctOutputX4, lpPrev[band]);
        }
    }
    else
    {
        for (; band < 8; ++band)
        {
            // The window row is picked once per band, outside the lane loop (ARTIST 0x82B8E0D0..0x82B8E0E4: lbz blockType, mulli 0x90, add
            // the table base, all before the four calls); read in the loop it would reload blockType after every call.
            const f32 *lpWindow = win[gr_info->blockType];
            for (s32 lane = 0; lane < 4; ++lane)
                Imdct36X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[band][0][lane]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][lane]), lpWindow);
            OverlapAddX4Implementation(outputSamples[band], imdctOutputX4, lpPrev[band]);
        }
    }
}

// ARTIST 0x82B8CF98. Reorders the short-block lines of a granule from window-major to frequency-major
// order; long blocks are left alone. A mixed block copies its 36 long lines and reorders short bands 3 to
// 12 one line at a time; a pure short block reorders its first three bands (4 lines wide) in one go and
// the rest, from the reorderMap widths, two lines per pass.
void CMpegLayer3Base::Reorder(u32 ch, u32 gr, f32 *inputSamples, f32 *outputSamples)
{
    // Short-block reorder band widths, bands 3 to 12 for each sfreq row (ARTIST 0x8215A8EC).
    static const u8 reorderMap[6][10] =
    {
            { 6, 6, 8, 10, 14, 18, 26, 32, 42, 18 },
            { 6, 8, 10, 12, 14, 18, 24, 32, 44, 12 },
            { 6, 8, 10, 12, 14, 18, 24, 30, 40, 18 },
            { 4, 6, 8, 10, 12, 14, 18, 22, 30, 56 },
            { 4, 6, 6, 10, 12, 14, 16, 20, 26, 66 },
            { 4, 6, 8, 12, 16, 20, 26, 34, 42, 12 },
    };
    static const int REORDER_BLOCKS = 10;
    const GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    if (pGranuleInfo->windowSwitchingFlag && pGranuleInfo->blockType == 2)
    {
        if (pGranuleInfo->mixedBlockFlag)
        {
            for (s32 i = 0; i < 36; ++i)
                outputSamples[i] = inputSamples[i];

            s32 sfb = 3;
            u32 start = sfBandIndex[sfreq].s[3];
            u32 width = sfBandIndex[sfreq].s[4] - start;
            for (; sfb < 13; ++sfb, start = sfBandIndex[sfreq].s[sfb], width = sfBandIndex[sfreq].s[sfb + 1] - start)
            {
                const u32 bandStart = start * 3;
                for (u32 freq = 0, freq3 = 0; freq < width; ++freq, freq3 += 3)
                {
                    u32 in = bandStart + freq;
                    u32 out = bandStart + freq3;
                    outputSamples[out] = inputSamples[in];
                    in += width;
                    ++out;
                    outputSamples[out] = inputSamples[in];
                    in += width;
                    ++out;
                    outputSamples[out] = inputSamples[in];
                }
            }
        }
        else
        {
            const u8 *pWidths = reorderMap[sfreq];
            s32 block = 0;
            s32 in = 0;
            s32 out = 0;
            for (s32 sfb = 0; sfb < 3; ++sfb)
            {
                const f32 *pIn = &inputSamples[in];
                f32 *pOut = &outputSamples[out];
                pOut[0] = pIn[0];
                pOut[1] = pIn[4];
                pOut[2] = pIn[8];
                pOut[3] = pIn[1];
                pOut[4] = pIn[5];
                pOut[5] = pIn[9];
                pOut[6] = pIn[2];
                pOut[7] = pIn[6];
                pOut[8] = pIn[10];
                pOut[9] = pIn[3];
                pOut[10] = pIn[7];
                pOut[11] = pIn[11];
                in += 12;
                out += 12;
            }

            for (; block < REORDER_BLOCKS; ++block)
            {
                const s32 width = pWidths[block];
                const s32 twoWidths = width * 2;
                for (s32 freq = 0; freq < width; freq += 2)
                {
                    const f32 *pIn = &inputSamples[in];
                    outputSamples[out] = pIn[0];
                    outputSamples[out + 1] = pIn[width];
                    outputSamples[out + 2] = pIn[twoWidths];
                    outputSamples[out + 3] = pIn[1];
                    outputSamples[out + 4] = pIn[width + 1];
                    outputSamples[out + 5] = pIn[twoWidths + 1];
                    in += 2;
                    out += 6;
                }
                in += twoWidths;
            }
        }
    }
}

// The mid-side stage of a granule, three lines per pass (PDB name). ARTIST has no copy of its own: Stereo expands it at 0x82B8CEFC.
static __forceinline void MidSideStereo(f32 (*samples)[32][18])
{
    f32 *left = samples[0][0];
    const f32 *end = samples[1][0];
    while (left != end)
    {
        f32 mid0 = left[0] + left[576];
        f32 side0 = left[0] - left[576];
        f32 mid1 = left[1] + left[577];
        f32 side1 = left[1] - left[577];
        f32 mid2 = left[2] + left[578];
        f32 side2 = left[2] - left[578];
        mid0 *= 0.70710677f; // 0x82157038
        side0 *= 0.70710677f; // 0x82157038
        mid1 *= 0.70710677f; // 0x82157038
        side1 *= 0.70710677f; // 0x82157038
        mid2 *= 0.70710677f; // 0x82157038
        side2 *= 0.70710677f; // 0x82157038
        left[0] = mid0;
        left[576] = side0;
        left[1] = mid1;
        left[577] = side1;
        left[2] = mid2;
        left[578] = side2;
        left += 3;
    }
}

// ARTIST 0x82B8C628. Joint stereo of granule gr over the left channel samples[0..575] and the right
// channel samples[576..1151], in place: intensity stereo (the ISO is_pos / ratio scheme, with the LSF
// scale pairs from I_Stereo_K_Values) and then mid-side.
void CMpegLayer3Base::Stereo(s32 gr, f32 (*samples)[32][18])
{
    bool i_stereo = mucMode == 1 && (mucModeExtension & 1);
    bool ms_stereo = mucMode == 1 && (mucModeExtension & 2);

    if (i_stereo)
    {
        const GranuleInfo *gr_info = &mGranuleInfo[0][gr];
        const Layer3ScaleFactors *scalefac = &mScaleFactors[1];
        const u32 io_type = gr_info->scaleFacCompress & 1;
        s32 i;
        s32 sfb;
        s32 sb;
        s32 ss;

        for (i = 0; i < 576; ++i)
            mpIs_pos[i] = 7;

        if (gr_info->windowSwitchingFlag && gr_info->blockType == 2)
        {
            if (gr_info->mixedBlockFlag)
            {
                s32 max_sfb = 0;
                for (u32 j = 0; j < 3; ++j)
                {
                    s32 sfbcnt = 2;
                    for (sfb = 12; sfb >= 3; --sfb)
                    {
                        i = sfBandIndex[sfreq].s[sfb];
                        s32 lines = sfBandIndex[sfreq].s[sfb + 1] - i;
                        i = i * 3 + (j + 1) * lines - 1;
                        while (lines > 0)
                        {
                            if (samples[1][0][i] != 0.0f)
                            {
                                sfbcnt = sfb;
                                sfb = -10;
                                lines = -10;
                            }
                            --lines;
                            --i;
                        }
                    }
                    sfb = sfbcnt + 1;
                    if (sfb > max_sfb)
                        max_sfb = sfb;
                    while (sfb < 12)
                    {
                        i = sfBandIndex[sfreq].s[sfb];
                        sb = sfBandIndex[sfreq].s[sfb + 1] - i;
                        i = i * 3 + j * sb;
                        for (; sb > 0; --sb)
                        {
                            mpIs_pos[i] = scalefac->shortBlock[j][sfb];
                            if (mpIs_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    I_Stereo_K_Values(mpIs_pos[i], io_type, i, *mpK);
                                else
                                    mpIs_rat_io[i] = TAN12[mpIs_pos[i]];
                            }
                            ++i;
                        }
                        ++sfb;
                    }
                    sfb = sfBandIndex[sfreq].s[10];
                    sb = sfBandIndex[sfreq].s[11] - sfb;
                    sfb = sfb * 3 + j * sb;
                    i = sfBandIndex[sfreq].s[11];
                    sb = sfBandIndex[sfreq].s[12] - i;
                    i = i * 3 + j * sb;
                    for (; sb > 0; --sb)
                    {
                        mpIs_pos[i] = mpIs_pos[sfb];
                        if (mucIsLsf)
                        {
                            (*mpK)[0][i] = (*mpK)[0][sfb];
                            (*mpK)[1][i] = (*mpK)[1][sfb];
                        }
                        else
                        {
                            mpIs_rat_io[i] = mpIs_rat_io[sfb];
                        }
                        ++i;
                    }
                }
                if (max_sfb <= 3)
                {
                    i = 2;
                    ss = 17;
                    sb = -1;
                    while (i >= 0)
                    {
                        if (samples[1][i][ss] != 0.0f)
                        {
                            sb = i * 18 + ss;
                            i = -1;
                        }
                        else
                        {
                            --ss;
                            if (ss < 0)
                            {
                                --i;
                                ss = 17;
                            }
                        }
                    }
                    i = 0;
                    while (sfBandIndex[sfreq].l[i] <= sb)
                        ++i;
                    sfb = i;
                    i = sfBandIndex[sfreq].l[i];
                    for (; sfb < 8; ++sfb)
                    {
                        sb = sfBandIndex[sfreq].l[sfb + 1] - sfBandIndex[sfreq].l[sfb];
                        for (; sb > 0; --sb)
                        {
                            mpIs_pos[i] = scalefac->longBlock[sfb];
                            if (mpIs_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    I_Stereo_K_Values(mpIs_pos[i], io_type, i, *mpK);
                                else
                                    mpIs_rat_io[i] = TAN12[mpIs_pos[i]];
                            }
                            ++i;
                        }
                    }
                }
            }
            else
            {
                for (u32 j = 0; j < 3; ++j)
                {
                    s32 sfbcnt = -1;
                    for (sfb = 12; sfb >= 0; --sfb)
                    {
                        s32 temp = sfBandIndex[sfreq].s[sfb];
                        s32 lines = sfBandIndex[sfreq].s[sfb + 1] - temp;
                        i = temp * 3 + (j + 1) * lines - 1;
                        while (lines > 0)
                        {
                            if (samples[1][0][i] != 0.0f)
                            {
                                sfbcnt = sfb;
                                sfb = -10;
                                lines = -10;
                            }
                            --lines;
                            --i;
                        }
                    }
                    sfb = sfbcnt + 1;
                    while (sfb < 12)
                    {
                        i = sfBandIndex[sfreq].s[sfb];
                        sb = sfBandIndex[sfreq].s[sfb + 1] - i;
                        i = i * 3 + j * sb;
                        for (; sb > 0; --sb)
                        {
                            mpIs_pos[i] = scalefac->shortBlock[j][sfb];
                            if (mpIs_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    I_Stereo_K_Values(mpIs_pos[i], io_type, i, *mpK);
                                else
                                    mpIs_rat_io[i] = TAN12[mpIs_pos[i]];
                            }
                            ++i;
                        }
                        ++sfb;
                    }
                    sfb = sfBandIndex[sfreq].s[11] - sfBandIndex[sfreq].s[10];
                    sb = sfBandIndex[sfreq].s[12] - sfBandIndex[sfreq].s[11];
                    sfb = sfBandIndex[sfreq].s[10] * 3 + j * sfb;
                    i = sfBandIndex[sfreq].s[11] * 3 + j * sb;
                    for (; sb > 0; --sb)
                    {
                        mpIs_pos[i] = mpIs_pos[sfb];
                        if (mucIsLsf)
                        {
                            (*mpK)[0][i] = (*mpK)[0][sfb];
                            (*mpK)[1][i] = (*mpK)[1][sfb];
                        }
                        else
                        {
                            mpIs_rat_io[i] = mpIs_rat_io[sfb];
                        }
                        ++i;
                    }
                }
            }
        }
        else
        {
            i = 31;
            ss = 17;
            sb = 0;
            while (i >= 0)
            {
                if (samples[1][i][ss] != 0.0f)
                {
                    sb = i * 18 + ss;
                    i = -2;
                }
                else
                {
                    --ss;
                    if (ss < 0)
                    {
                        --i;
                        ss = 17;
                    }
                }
            }
            i = 0;
            while (sfBandIndex[sfreq].l[i] <= sb)
                ++i;
            sfb = i;
            i = sfBandIndex[sfreq].l[i];
            for (; sfb < 21; ++sfb)
            {
                sb = sfBandIndex[sfreq].l[sfb + 1] - sfBandIndex[sfreq].l[sfb];
                for (; sb > 0; --sb)
                {
                    mpIs_pos[i] = scalefac->longBlock[sfb];
                    if (mpIs_pos[i] != 7)
                    {
                        if (mucIsLsf)
                            I_Stereo_K_Values(mpIs_pos[i], io_type, i, *mpK);
                        else
                            mpIs_rat_io[i] = TAN12[mpIs_pos[i]];
                    }
                    ++i;
                }
            }
            sfb = sfBandIndex[sfreq].l[20];
            for (sb = 576 - sfBandIndex[sfreq].l[21]; sb > 0 && i < 576; --sb)
            {
                mpIs_pos[i] = mpIs_pos[sfb];
                if (mucIsLsf)
                {
                    (*mpK)[0][i] = (*mpK)[0][sfb];
                    (*mpK)[1][i] = (*mpK)[1][sfb];
                }
                else
                {
                    mpIs_rat_io[i] = mpIs_rat_io[sfb];
                }
                ++i;
            }
        }

        i = 0;
        for (sb = 0; sb < 32; ++sb)
        {
            for (ss = 0; ss < 18; ++ss, ++i)
            {
                if (mpIs_pos[i] == 7)
                {
                    if (ms_stereo)
                    {
                        f32 mid = samples[0][sb][ss] + samples[1][sb][ss];
                        f32 side = samples[0][sb][ss] - samples[1][sb][ss];
                        mid *= 0.70710677f; // 0x82157038
                        side *= 0.70710677f; // 0x82157038
                        samples[0][sb][ss] = mid;
                        samples[1][sb][ss] = side;
                    }
                }
                else
                {
                    if (mucIsLsf)
                    {
                        f32 left = samples[0][sb][ss];
                        f32 right = left;
                        right *= (*mpK)[1][i];
                        left *= (*mpK)[0][i];
                        samples[1][sb][ss] = right;
                        samples[0][sb][ss] = left;
                    }
                    else
                    {
                        samples[1][sb][ss] = samples[0][sb][ss] / (mpIs_rat_io[i] + 1.0f);
                        samples[0][sb][ss] = mpIs_rat_io[i] * samples[1][sb][ss];
                    }
                }
            }
        }
    }
    else if (ms_stereo)
    {
        MidSideStereo(samples);
    }
}

// ARTIST 0x82B8E120. Negates every odd time sample of every odd subband before the polyphase synthesis: eight blocks of
// four interleaved subbands (samples[block][time][subband]).
void FrequencyInversionX4(f32 (*samples)[18][4])
{
    for (f32 (*pBlock)[18][4] = samples; pBlock < samples + 8; ++pBlock)
    {
        (*pBlock)[1][1] *= -1.0f;
        (*pBlock)[1][3] *= -1.0f;
        (*pBlock)[3][1] *= -1.0f;
        (*pBlock)[3][3] *= -1.0f;
        (*pBlock)[5][1] *= -1.0f;
        (*pBlock)[5][3] *= -1.0f;
        (*pBlock)[7][1] *= -1.0f;
        (*pBlock)[7][3] *= -1.0f;
        (*pBlock)[9][1] *= -1.0f;
        (*pBlock)[9][3] *= -1.0f;
        (*pBlock)[11][1] *= -1.0f;
        (*pBlock)[11][3] *= -1.0f;
        (*pBlock)[13][1] *= -1.0f;
        (*pBlock)[13][3] *= -1.0f;
        (*pBlock)[15][1] *= -1.0f;
        (*pBlock)[15][3] *= -1.0f;
        (*pBlock)[17][1] *= -1.0f;
        (*pBlock)[17][3] *= -1.0f;
    }
}

// ARTIST 0x82B89A28 (folded with Snd::ReorderForVectoring). From 32 sub-bands of 18 lines to the interleaved layout.
void ReorderForVectoring(f32* source, f32 (*dest)[18][4])
{
    f32* const end = source + 18;
    f32 (*dst)[4] = dest[0];
    for (f32* src = source; src < end; ++src, ++dst)
    {
        {
            const f32 a = src[0];
            const f32 b = src[18];
            const f32 c = src[36];
            const f32 d = src[54];
            dst[18 * 0][0] = a;
            dst[18 * 0][1] = b;
            dst[18 * 0][2] = c;
            dst[18 * 0][3] = d;
        }
        {
            const f32 a = src[72];
            const f32 b = src[90];
            const f32 c = src[108];
            const f32 d = src[126];
            dst[18 * 1][0] = a;
            dst[18 * 1][1] = b;
            dst[18 * 1][2] = c;
            dst[18 * 1][3] = d;
        }
        {
            const f32 a = src[144];
            const f32 b = src[162];
            const f32 c = src[180];
            const f32 d = src[198];
            dst[18 * 2][0] = a;
            dst[18 * 2][1] = b;
            dst[18 * 2][2] = c;
            dst[18 * 2][3] = d;
        }
        {
            const f32 a = src[216];
            const f32 b = src[234];
            const f32 c = src[252];
            const f32 d = src[270];
            dst[18 * 3][0] = a;
            dst[18 * 3][1] = b;
            dst[18 * 3][2] = c;
            dst[18 * 3][3] = d;
        }
        {
            const f32 a = src[288];
            const f32 b = src[306];
            const f32 c = src[324];
            const f32 d = src[342];
            dst[18 * 4][0] = a;
            dst[18 * 4][1] = b;
            dst[18 * 4][2] = c;
            dst[18 * 4][3] = d;
        }
        {
            const f32 a = src[360];
            const f32 b = src[378];
            const f32 c = src[396];
            const f32 d = src[414];
            dst[18 * 5][0] = a;
            dst[18 * 5][1] = b;
            dst[18 * 5][2] = c;
            dst[18 * 5][3] = d;
        }
        {
            const f32 a = src[432];
            const f32 b = src[450];
            const f32 c = src[468];
            const f32 d = src[486];
            dst[18 * 6][0] = a;
            dst[18 * 6][1] = b;
            dst[18 * 6][2] = c;
            dst[18 * 6][3] = d;
        }
        {
            const f32 a = src[504];
            const f32 b = src[522];
            const f32 c = src[540];
            const f32 d = src[558];
            dst[18 * 7][0] = a;
            dst[18 * 7][1] = b;
            dst[18 * 7][2] = c;
            dst[18 * 7][3] = d;
        }
    }
}

// ARTIST 0x82B8A9B0 (folded with Snd::ReorderForFPolySynth). From the interleaved layout to 18 time slots of 32 samples.
void ReorderForFPolySynth(f32 (*source)[18][4], f32 (*dest)[32])
{
    f32 (*const end)[32] = dest + 18;
    f32 (*src)[4] = source[0];
    for (f32 (*dst)[32] = dest; dst < end; ++src, ++dst)
    {
        {
            const f32 a = src[18 * 0][0];
            const f32 b = src[18 * 0][1];
            const f32 c = src[18 * 0][2];
            const f32 d = src[18 * 0][3];
            (*dst)[0] = a;
            (*dst)[1] = b;
            (*dst)[2] = c;
            (*dst)[3] = d;
        }
        {
            const f32 a = src[18 * 1][0];
            const f32 b = src[18 * 1][1];
            const f32 c = src[18 * 1][2];
            const f32 d = src[18 * 1][3];
            (*dst)[4] = a;
            (*dst)[5] = b;
            (*dst)[6] = c;
            (*dst)[7] = d;
        }
        {
            const f32 a = src[18 * 2][0];
            const f32 b = src[18 * 2][1];
            const f32 c = src[18 * 2][2];
            const f32 d = src[18 * 2][3];
            (*dst)[8] = a;
            (*dst)[9] = b;
            (*dst)[10] = c;
            (*dst)[11] = d;
        }
        {
            const f32 a = src[18 * 3][0];
            const f32 b = src[18 * 3][1];
            const f32 c = src[18 * 3][2];
            const f32 d = src[18 * 3][3];
            (*dst)[12] = a;
            (*dst)[13] = b;
            (*dst)[14] = c;
            (*dst)[15] = d;
        }
        {
            const f32 a = src[18 * 4][0];
            const f32 b = src[18 * 4][1];
            const f32 c = src[18 * 4][2];
            const f32 d = src[18 * 4][3];
            (*dst)[16] = a;
            (*dst)[17] = b;
            (*dst)[18] = c;
            (*dst)[19] = d;
        }
        {
            const f32 a = src[18 * 5][0];
            const f32 b = src[18 * 5][1];
            const f32 c = src[18 * 5][2];
            const f32 d = src[18 * 5][3];
            (*dst)[20] = a;
            (*dst)[21] = b;
            (*dst)[22] = c;
            (*dst)[23] = d;
        }
        {
            const f32 a = src[18 * 6][0];
            const f32 b = src[18 * 6][1];
            const f32 c = src[18 * 6][2];
            const f32 d = src[18 * 6][3];
            (*dst)[24] = a;
            (*dst)[25] = b;
            (*dst)[26] = c;
            (*dst)[27] = d;
        }
        {
            const f32 a = src[18 * 7][0];
            const f32 b = src[18 * 7][1];
            const f32 c = src[18 * 7][2];
            const f32 d = src[18 * 7][3];
            (*dst)[28] = a;
            (*dst)[29] = b;
            (*dst)[30] = c;
            (*dst)[31] = d;
        }
    }
}

// ARTIST inlines the base cleanup into the derived destructor and its own deleting thunk.
CMpegBase::~CMpegBase()
{
    if (mpPolySynthHistory)
        System::GetInstance()->Free(mpPolySynthHistory, 0);
}

// ARTIST 0x82B93B08
CMpegLayer3Base::~CMpegLayer3Base()
{
    if (mpPrevBlockX4)
        System::GetInstance()->Free(mpPrevBlockX4, 0);
}

// ARTIST 0x82B94F50
EALayer3Core::EALayer3Core(s32 channels)
{
    AllocateSynth(channels);
    AllocateHybrid(channels);
}

} // namespace core
} // namespace audio
} // namespace rw
