#ifndef SDKS_EATECH_SND_SNDAEMS_H
#define SDKS_EATECH_SND_SNDAEMS_H

#include <cstddef> // offsetof

#include "types.hpp"

#include "SDKs/EATech/include/snd/sndo.h" // Snd9::IAemsSamplePlayerFactory
#include "SDKs/EATech/include/snd/sndservice.h" // CListDNode / CListDStack / Snd9::VariableTimerClient
#include "SDKs/Csis/CsisClass.h"

// ============================================================================
// SDKs/EATech/include/snd/sndaems.h  (Snd9 AEMS module-bank manager home)
//
// EATech "Snd9" AEMS (Audio Engine Module System) module-bank registry. Sibling
// of the sndo.h sample-player surface. This header is the canonical OWNING home
// for the Snd9::Aems free-function manager reconstructed from
// BURNOUT_X360_ARTIST.XEX (the PowerPC asm is authoritative for every offset,
// width and side-effect; no LegacySrc source and no DecFIGS DWARF exist for this
// TU):
//     Snd9::Aems::BeginRemoveModuleBank    @ 0x82B72250
//     Snd9::Aems::IsModuleBankRemoved      @ 0x82B71720
//     Snd9::Aems::SetSamplePlayerFactory   @ 0x82B6FCD0
//
// A loaded AEMS bank is registered as a Snd9::Aems::ModuleBank node threaded onto
// a process-global intrusive list (registry head off_832775F0). Each node carries
// its bank handle, a live-instance/module table, and an auxiliary allocation freed
// on teardown. `Snd9`/`Aems` are an EATech vendor boundary, so those identifiers
// are preserved verbatim per the naming convention.
//
// Native geometry: ARTIST 82B717C8/82B72250. Bank link+50, module handle+4,
// constructor node+C, program+28; fixed Module size3C and bank header58.
// ============================================================================

namespace rw { namespace audio { namespace core { struct Command; } } }

// The audio PDB's AemsDef::ModuleBank: the serialized AEMS bank header (the console reads it in place) with the runtime
// fields SNDAEMSI_resolvemodulebank and SNDAEMS_addmodulebank fill from +0x3C on. Every offset below is encoded by ARTIST
// 0x82B717C8 / 0x82B71B80 / 0x82B72250 (the PDB's own layout continues with `ptweakheader` at +0x58, which no ARTIST
// function reads; sizeof stays 0x58).
namespace AemsDef
{
struct ModuleBank
{
    u8    maId[4];                 // +0x00 id
    u8    muVersion;               // +0x04 ver
    u8    muVersionAimexMajor;     // +0x05 veraimexmajor
    u8    muVersionAimexMinor;     // +0x06 veraimexminor
    u8    muVersionAimexPatch;     // +0x07 veraimexpatch
    u8    muPlatform;              // +0x08 platform
    u8    muTargetType;            // +0x09 targetType
    u16   muModuleCount;           // +0x0A nummodules
    s32   miDebugCrc;              // +0x0C debugcrc
    s32   miUniqueId;              // +0x10 uniqueid
    s32   miTotalSize;             // +0x14 totalsize
    s32   miResidentSize;          // +0x18 residentsize
    s32   miModuleOffset;          // +0x1C moduleoffset
    s32   miSfxBankOffset;         // +0x20 sfxbankoffset
    s32   miSfxBankSizePadded;     // +0x24 sfxbanksizepadded
    s32   miMidiBankOffset;        // +0x28 midibankoffset
    s32   miMidiBankSizePadded;    // +0x2C midibanksizepadded
    s32   miFuncFixupOffset;       // +0x30 funcfixupoffset
    s32   miStaticDataFixupOffset; // +0x34 staticdatafixupoffset
    s32   miInterfaceOffset;       // +0x38 interfaceOffset
    s32   miModuleBankHandle;      // +0x3C modulebankhandle
    void* mpSnd10SampleBankHeader; // +0x40 pSnd10SampleBankHeader
    s32   miBankState;             // +0x44: the PDB's layout names this word midibhandle, but ARTIST stores Snd9::BankState
                                   // values here (0x82B7187C BANKSTATE_ADDED, 0x82B72340 BANKSTATE_REMOVING)
    char* mpStreamFilePath;        // +0x48 streamfilepath
    s32   miStreamFileOffset;      // +0x4C streamfileoffset
    CListDNode mLn; // +0x50 ln: the registry link, the registry head and each pnext point at the next bank's link
};

// The audio PDB's AemsDef::FUNCFIXUPHEADER (the bank's function fixup table, at funcfixupoffset).
struct FUNCFIXUPHEADER
{
    s32 miNumFixups;     // +0x00 numfixups
    u32 maFixups[1];     // +0x04 fixup
};

CGS_STATIC_ASSERT((offsetof(ModuleBank, mLn) == 0x50), "native AEMS bank link");
CGS_STATIC_ASSERT((offsetof(ModuleBank, miModuleBankHandle) == 0x3C), "native AEMS bank handle");
CGS_STATIC_ASSERT((sizeof(ModuleBank) == 0x58), "native AEMS bank header");
}

namespace Snd9
{

// The audio PDB's Snd9::Result (the module-bank entry points return these) and Snd9::BankState.
enum Result
{
    RESULT_ERR_INVDATAFORMAT = -11,
    RESULT_ERR_INVPARAM = -10,
    RESULT_ERR_DRIVER = -9,
    RESULT_ERR_UNSUPPORTEDOPT = -8,
    RESULT_ERR_ALREADYINUSE = -7,
    RESULT_ERR_GENERAL = -6,
    RESULT_ERR_INVOPT = -5,
    RESULT_ERR_NOTINIT = -4,
    RESULT_ERR_INVPLAYERTYPE = -3,
    RESULT_ERR_MEMERROR = -2,
    RESULT_ERR_FILEERROR = -1,
    RESULT_OK = 0
};

enum BankState
{
    BANKSTATE_ADDED = 0,
    BANKSTATE_REMOVING = 1
};

// ----------------------------------------------------------------------------
// Snd9::RemoveModuleBankHandler -- the deferred module-bank-remove command's
// replay callback (a free function in namespace Snd9). Its ADDRESS is queued into
// the rw audio System command ring by Aems::BeginRemoveModuleBank and replayed
// later on the audio thread. Its body lives in its own (not-yet-reconstructed) TU;
// declared here so the queue store can take its address. Signature modelled on the
// sibling ring handlers (e.g. rw::audio::core::PlugIn::SetAttributeHandler): it
// receives the command record and returns the consumed command size. FLAGGED
// vendor extern -- declared, not defined, here.
// ----------------------------------------------------------------------------
int RemoveModuleBankHandler(rw::audio::core::Command * apCommand);

// The audio MAP's ?InterpretModule@Snd9@@YAXPAX0@Z: ARTIST 0x82B71AD8, called per live module instance by
// AemsFactory::UpdateAEMSPatches with the instance's program and data pointers.
void InterpretModule(void* apCode, void* apData);

namespace Aems
{


// A registered AEMS module bank is an AemsDef::ModuleBank node threaded onto the process-global registry. The packed,
// variable-stride module-record table lives at a self-relative byte offset (miModuleOffset) and is walked as
// compiled AEMS data.
using AemsDef::ModuleBank;

// ARTIST native fixed portion. Signed byte offsets follow at +3C for
// muSamplePlayerCount + muAlternateCount records.

struct ModuleRecord
{
    s32                   miModuleId;        // +0x00
    Csis::ClassHandle     mClassHandle;
    Csis::ClassClientNode mConstructorNode;
    s16                   muCurrentInstances;
    s16                   muMaxInstances;
    u16                   muGlobalCount;
    u16                   muFunctionCount;
    u8                    muSamplePlayerCount;
    u8                    mbHasDestructor;
    u8                    mbHasClassData;
    u8                    muAlternateCount;
    void*                 mpProgram;
    void*                 mpInstanceTemplate;
    u32                   muInstanceSize;
    s32                   miDestroyDataOffset;
    CListDStack mInstanceList; // +0x38
};

CGS_STATIC_ASSERT((offsetof(ModuleRecord, mClassHandle) == 0x04), "native AEMS class handle");
CGS_STATIC_ASSERT((offsetof(ModuleRecord, mConstructorNode) == 0x0C), "native AEMS constructor node");
CGS_STATIC_ASSERT((offsetof(ModuleRecord, mpProgram) == 0x28), "native AEMS program pointer");
CGS_STATIC_ASSERT((sizeof(ModuleRecord) == 0x3C), "native AEMS module fixed record");

inline s32* ModuleRecordOffsets(ModuleRecord* apRecord)
{
    return reinterpret_cast<s32*>(reinterpret_cast<u8*>(apRecord) + sizeof(ModuleRecord));
}

inline ModuleRecord* NextModuleRecord(ModuleRecord* apRecord)
{
    return reinterpret_cast<ModuleRecord*>(
        reinterpret_cast<u8*>(apRecord) + sizeof(ModuleRecord) +
        sizeof(s32) * (apRecord->muSamplePlayerCount + apRecord->muAlternateCount));
}

// Recover the owning bank from its embedded registry link (container-of). The
// registry head and every mpNext point at &bank.mLn, not the bank base.
inline ModuleBank* ModuleBankFromLink(CListDNode* apLink)
{
    return reinterpret_cast<ModuleBank*>(
        reinterpret_cast<char*>(apLink) - offsetof(ModuleBank, mLn));
}

// @ 0x82B72250. Begin removing the bank whose handle is aiBankHandle: unsubscribe
// each module's Csis constructor client, flag+update-destroy every live instance,
// free the bank's auxiliary block, mark it removed, and queue a deferred
// RemoveModuleBankHandler command onto the audio System's command ring. Returns 0
// on success, or -10 when no registered bank matches the handle.
s32 BeginRemoveModuleBank(s32 aiBankHandle);

// @ 0x82B71720. Report whether the bank whose handle is aiBankHandle is no longer
// registered (removed). Returns true when the AEMS system is inactive or no
// registered bank matches; false while the bank is still present.
bool IsModuleBankRemoved(s32 aiBankHandle);

// @ 0x82B6FCD0. Install the process-global AEMS sample-player factory and return
// it (called from CgsSound::Playback::AemsFactory's constructor).
IAemsSamplePlayerFactory* SetSamplePlayerFactory(IAemsSamplePlayerFactory* apFactory);

} // namespace Aems
} // namespace Snd9

// The audio MAP's ?SNDAEMS_addmodulebank@@YAHPAXPADHP6APAX0HH@Z@Z (C++ linkage): ARTIST 0x82B71B80, called by
// AemsContent::DoOnPostLoad. The callback (the PDB's mallocCb) may retain the input allocation or return a separate
// resident allocation; a stream file name and offset are optional.
// The X360 audio PDB's global `SNDAEMS sndaems` (0x18 bytes, ARTIST 0x832775EC): the live module instances, the registered
// module banks and the AEMS node of the variable timer list.
struct SNDAEMS
{
    CListDStack timerclient;                       // +0x00
    CListDStack modulebank;                        // +0x04
    Snd9::VariableTimerClient variabletimerclient; // +0x08
};
CGS_STATIC_ASSERT((sizeof(SNDAEMS) == 0x18), "native AEMS globals");
extern SNDAEMS sndaems;

int SNDAEMS_addmodulebank(void* apBank, char* apStreamFileName, int aiStreamFileNameOffset,
                          void* (*apMallocCb)(void*, int, int));

#endif // SDKS_EATECH_SND_SNDAEMS_H
