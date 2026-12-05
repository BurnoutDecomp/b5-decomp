#ifndef SDKS_EATECH_SND_SNDO_H
#define SDKS_EATECH_SND_SNDO_H

#include "types.hpp"

// ============================================================================
// SDKs/EATech/include/snd/sndo.h  (DWARF home)
//
// EATech "Snd9" audio-middleware interfaces. MINIMAL reconstruction: the
// polymorphic IAemsSamplePlayer interface (sndo.h:1421) that the game's
// CgsSound::Playback::AemsRWSamplePlayer derives from is modelled, plus its
// InputSelector enum (sndo.h:1429) and the AemsPlayerInputAccessor input table
// helper (sndo.h, used by the AemsRWSampleFactory voice-creation path).
// IAemsSamplePlayer is the abstract base whose vtable shape the derived player's
// destructor and overrides depend on; its out-of-line destructor is defined in
// the sibling sndo.cpp (the X360 base scalar-deleting dtor @ 0x82681950).
//
// FLAG (MINIMAL vendor surface): the full sndo.h SDK declares many more types
// (IAemsSamplePlayerFactory, SNDREQUESTSTATUS, Util, ...). Only the slice the
// CgsSound AEMS player TUs need is homed here. The remainder is reconstructed
// when a TU that touches it is decompiled.
// ============================================================================

// The X360 audio PDB's AemsDef::PLAYERINPUTSTATE (12 bytes), one input record of a sample-player component, and its
// AemsDef::PLAYERINPUTSETTINGS head (the part the serialized module keeps). AemsPlayerInputAccessor reads these.
namespace AemsDef
{
    struct PLAYERINPUTSETTINGS
    {
        unsigned char type;      // +0x00
        char pad[3];             // +0x01
        int prevvalue;           // +0x04
    };

    struct PLAYERINPUTSTATE
    {
        PLAYERINPUTSETTINGS settings; // +0x00
        int value;                    // +0x08
    };

    CGS_STATIC_ASSERT((sizeof(PLAYERINPUTSTATE) == 12), "native AEMS player input");
}

namespace Snd9
{
    // sndo.h:1421. Abstract sample-player interface a platform/middleware backend
    // implements. All hooks are pure virtual; the derived player overrides them.
    struct IAemsSamplePlayer
    {
        // sndo.h:1429. Per-input selector ids passed to SetInput.
        enum InputSelector
        {
            PLAYER_INPUT_PITCHMULT = 0,
            PLAYER_INPUT_TIMEMULT  = 1,
            PLAYER_INPUT_VOL       = 2,
            PLAYER_INPUT_AZIMUTH   = 3,
            PLAYER_INPUT_ELEVATION = 4,
            PLAYER_INPUT_FXWET0    = 5,
            PLAYER_INPUT_LOWPASS   = 6,
            PLAYER_INPUT_HIGHPASS  = 7,
            PLAYER_INPUT_DRYLEVEL  = 8,
            PLAYER_INPUT_USER_FIRST = 9,
            PLAYER_INPUT_USER_LAST  = 136,
        };

        // sndo.h:1491/1505/1518/1533/1549/1562 -- pure-virtual control surface.
        virtual void Release()                                  = 0;
        virtual void Pause()                                    = 0;
        virtual void Unpause()                                  = 0;
        virtual void SetInput(InputSelector aeSelector, int aiValue) = 0;
        virtual void SetAzimuth(int aiAzimuth, int* apLegacyAzimuths) = 0;
        virtual void GetOutputs(int aiNumOutputs, int* apValues) = 0;

    protected:
        // sndo.h:1566. Protected default ctor (subclass-only construction).
        IAemsSamplePlayer() {}
        // sndo.h:1567. Polymorphic base destructor, an in-class empty body (DWARF decl :1567, one line after
        // the ctor): a derived destructor stores this vtable inline (AemsRWSamplePlayer's scalar deleting
        // destructor 0x826A2E80 stores 0x820AB14C and calls nothing); the out-of-line COMDAT is the base
        // scalar-deleting destructor @ 0x82681950.
        virtual ~IAemsSamplePlayer() {}
    };

    // The X360 audio PDB's Snd9::AemsPlayerInputAccessor (sizeof 8): a read-only view over a sample player's input records
    // (AemsDef::PLAYERINPUTSTATE, 12 bytes each). The PDB lists GetType, GetValue, IsConnected and GetValueByType as
    // out-of-line members of the AEMS object and the constructor as inline; ARTIST keeps only GetValueByType (0x82B6FE00),
    // which inlines the other two.
    class AemsPlayerInputAccessor
    {
    public:
        AemsPlayerInputAccessor(unsigned int numInputs, void* inputStates)
            : mNumInputs(numInputs), mInputStates(inputStates)
        {
        }

        int GetType(unsigned int index) const;
        int GetValue(unsigned int index) const;
        bool IsConnected(unsigned int type) const;
        int GetValueByType(unsigned int type) const;

    private:
        unsigned int mNumInputs;
        void* mInputStates;
    };

    // sndo.h. Abstract sample-player FACTORY interface. A platform/middleware backend
    // (e.g. the game's Snd9::AemsStandardSamplePlayerFactory / AemsRWSampleFactory)
    // derives from this and creates IAemsSamplePlayer instances. This is a separate
    // polymorphic interface from IAemsSamplePlayer above (its own vtable, off_820AB168).
    //
    // MINIMAL home: the ONLY recovered function for this interface is its vector-
    // deleting destructor thunk @ 0x82681998 (lis/addi off_820AB168 -> stw 0(this);
    // if (a2 & 1) operator delete(this); return this). That thunk resets the object to
    // THIS interface's OWN vtable as the last step of a derived player-factory's
    // teardown, so the destructor must be virtual and out-of-line (defined in sndo.cpp)
    // to give MSVC a home to emit the destructor + the 1-entry vtable.
    //
    // FLAG (DEFERRED virtual surface): the factory's create/release pure-virtual hooks
    // (DoCreateVoice / DoCreateContent / Create / ... -- exact signatures and vtable
    // slot order) are implemented by Snd9::AemsStandardSamplePlayerFactory and are NOT
    // recovered here. Only the destructor slot is attested by 0x82681998, so only it is
    // modelled (the project rule forbids fabricating the unverified virtual signatures).
    // The full factory surface is reconstructed when a TU that touches it is decompiled.
    struct IAemsSamplePlayerFactory
    {
        // Parameter names are the X360 audio PDB's (pRamSample, samplePriority, pSampleAzimuths, pStreamFilePath,
        // streamFileOffset; the accessor is unnamed there).
        virtual IAemsSamplePlayer* CreateInstance(
            void* pRamSample, int samplePriority, const int* pSampleAzimuths,
            const char* pStreamFilePath, int streamFileOffset,
            const AemsPlayerInputAccessor* inputAccessor) = 0;
        virtual void Release() = 0;

    protected:
        // Subclass-only construction (abstract interface base).
        IAemsSamplePlayerFactory() {}
        // Polymorphic base destructor (vtable slot 2 of off_820AB168). Empty and header-inline: ARTIST's
        // AemsRWSampleFactory::~AemsRWSampleFactory 0x82689E18 inlines it (a bare vtable store at +0), and its
        // deleting variant 0x82681998 is the COMDAT every vtable emitter shares.
        virtual ~IAemsSamplePlayerFactory() {}
    };
} // namespace Snd9

#endif // SDKS_EATECH_SND_SNDO_H
