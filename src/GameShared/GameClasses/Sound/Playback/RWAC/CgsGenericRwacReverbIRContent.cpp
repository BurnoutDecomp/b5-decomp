#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacContent.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacSubmixVoice.h"
#include "GameShared/GameClasses/Sound/Playback/CgsFactory.h"   // Factory::GetEnvironment (SlotFactory<T>)

#include <new>

// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x826D7EE0
//   (CgsSound::Playback::GenericRwacReverbIRContent::`scalar deleting destructor')
//
// The X360 dtor is the compiler synthesis over this class's layout:
//   v4 = *(this+44); if (v4) *(v4+16) = *(this+48);   // unlink alias-list node
//   v5 = *(this+48); if (v5) *(v5+12) = *(this+44);
//   *(this+44) = this+32; *(this+48) = this+32;        // re-self-link the ring
//   CgsSound::Playback::Content::~Content(this);        // base dtor
//   if (a2 & 1) operator delete(this);                  // scalar-deleting tail
//
// this+32 (0x20) is mLoader.mpResource (a ResourcePtr<AlignedBinaryFileResource>),
// whose BaseResourcePtr alias links live at +0x0C/+0x10 == object +44/+48. The
// unlink + re-self-link IS CgsResource::BaseResourcePtr::~BaseResourcePtr()
// (@0x821F1E18). Defining the class destructor out-of-line makes the compiler emit
// that exact sequence: destroy mLoader (-> ~ResourcePtr -> ~BaseResourcePtr unlink)
// then run the Content base dtor. The body is empty -- the members and base do all
// the work the asm performs.

namespace CgsSound
{
namespace Playback
{
    // DWARF cpp:41 (ARTIST 0x82C65658 -> .bss 0x830082FC, then the factory's 0x82C65688, which links it into ISlotFactory::spHead).
    const Name GenericRwacReverbIRSlot::SK_SLOT_CLASSNAME("~GenericRwacReverbIRSlot~");
    namespace
    {
        const SlotFactory<GenericRwacReverbIRSlot> sGenericRwacReverbIRSlotSlotFactory(GenericRwacReverbIRSlot::SK_SLOT_CLASSNAME);
    }

    const Name GenericRwacReverbIRContent::SK_REVERB_IR_DATA_CONTENT_TYPE(
        "~GenericRwacReverbIRContent::SK_REVERB_IR_DATA_CONTENT_TYPE~");

    GenericRwacReverbIRContent::GenericRwacReverbIRContent(Factory& arFactory,
                                                           const ContentSpec& akrSpec,
                                                           u32 au32Ident)
        : Content(arFactory, akrSpec, au32Ident),
          mLoader()
    {
    }

    bool GenericRwacReverbIRContent::DoLoad()
    {
        return mLoader.Load(*this, GetContentSpec());
    }

    bool GenericRwacReverbIRContent::DoUnload()
    {
        return mLoader.Unload(*this, GetContentSpec());
    }

    void GenericRwacReverbIRContent::DoUpdate(f32 /*af32Dt*/)
    {
        mLoader.Update(*this, GetContentSpec());
    }

    void* GenericRwacReverbIRContent::DoGetData()
    {
        return mLoader.GetData();
    }

    // DWARF cpp:75, ARTIST 0x826C1C00: once the content is attached, post the reverb plug-in's apply event with the loaded file.
    void GenericRwacReverbIRSlot::DoPostAttach(const Slot& lSlot, Voice& lVoice, Content& lContent)
    {
        GenericRwacSubmixVoice& lRwacVoice = static_cast<GenericRwacSubmixVoice&>(lVoice);
        GenericRwacReverbIRContent& lReverbIRContent = static_cast<GenericRwacReverbIRContent&>(lContent);

        rw::audio::core::ReverbIR1::ReverbParams lReverbParams;
        lReverbParams.pReverbIRFile = lReverbIRContent.GetData(E_CONTENT_STATE_LOADED);

        RwacCommandPluginEvent lReverbCommand(lRwacVoice.GetPlugin(lSlot.GetPluginOffset()),
                                              rw::audio::core::ReverbIR1::EVENT_APPLYREVERB,
                                              RwacCommandPluginEvent::E_HAS_PARAMETERS);
        RwacCommandApplyReverbIRFile lReverbParameters(lReverbParams);
        lRwacVoice.GetRwacFactory().GetCommandQueue() << lReverbCommand << lReverbParameters;
    }

    // DWARF cpp:101, ARTIST 0x826C1D08: the content is about to leave the slot, so the reverb plug-in is told to stop.
    void GenericRwacReverbIRSlot::DoPreDetach(const Slot& lSlot, Voice& lVoice, Content& /*lContent*/)
    {
        GenericRwacSubmixVoice& lRwacVoice = static_cast<GenericRwacSubmixVoice&>(lVoice);

        RwacCommandPluginEvent lReverbCommand(lRwacVoice.GetPlugin(lSlot.GetPluginOffset()),
                                              rw::audio::core::ReverbIR1::EVENT_STOPREVERB,
                                              RwacCommandPluginEvent::E_NO_PARAMETERS);
        lRwacVoice.GetRwacFactory().GetCommandQueue() << lReverbCommand;
    }
}
}
