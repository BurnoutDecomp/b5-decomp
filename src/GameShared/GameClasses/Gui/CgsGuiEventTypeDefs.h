#pragma once
#include <cstddef>
#include <cfloat>   // FLT_MAX

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT_AT (GuiEventTimeInfo::GetTime)
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"      // CgsGui::GuiEvent<N> (empty event base)
#include "GameShared/GameClasses/Language/CgsSku.h"       // CgsLanguage::ELanguage / ESku enums

// CgsGui::GuiEventTimeInfo - the per-frame time payload carried on GUI update events.
// GetTime() returns the "now" stamp after asserting it has been initialised (i.e. is not
// the -FLT_MAX "unset" marker).
//
// Layout from BURNOUT_X360_ARTIST.XEX @ 0x8240E328 (GetTime): mfTimeNow is read with
// `lfs ...,4(this)` so it sits at +0x04, and is compared against -FLT_MAX before being
// returned. Path/line from the baked assert string
// (GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h:250).
//
// GetTime is header-inline: the DWARF compile units define it at CgsGuiEventTypeDefs.h
// (GuiEventTimeInfo, h:217), no .cpp holds a definition, and ARTIST both inlines it (the
// odometer) and keeps out-of-line copies (0x8240E328, plus the one folded into
// GuiCache::GetTime at 0x8240F0B0).
#define CGS_ARTIST_GUIEVENTTYPEDEFS_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsGuiEventTypeDefs.h"

namespace CgsGui
{
    class GuiEventTimeInfo
    {
    public:
        // @ 0x8240E328 - assert mfTimeNow has been set (!= -FLT_MAX), then return it.
        f32 GetTime() const
        {
            CGS_ASSERT_AT(mfTimeNow != -FLT_MAX, "mfTimeNow!=-FLT_MAX", CGS_ARTIST_GUIEVENTTYPEDEFS_FILE, 250);
            return mfTimeNow;
        }

        // AddGuiEvent<GuiEventTimeInfo> @0x823D1468 -> AddEvent(&event, 26, 8). The type is a
        // plain payload (not GuiEvent<N>-derived), so the queued event id is carried here.
        s32 GetEventType() const { return 26; }

        // The frame delta companion GuiCache latches at its +0x00 (BrnGui::GuiCache::GetTimeStep,
        // and Intro::HandleStateTransitions @0x824DAA48's `lfs f13, 0(mpGuiCache)`).
        f32 GetTimeStep() const { return mfTimeDelta; }

        // The raw "now" stamp, without GetTime()'s -FLT_MAX assert (the cache latch copies
        // the pair verbatim; the assert belongs to the consumer that READS the stamp).
        f32 GetTimeNow() const { return mfTimeNow; }

        // The producer builds the 8-byte record on the stack word by word (X360
        // BridgeGameStateToGui @0x823EF300: `payload[0] = base*multiplier; payload[1] =
        // seconds + fraction`), then hands it to AddGuiEvent<T>. This is that fill.
        void Set(f32 lfTimeDelta, f32 lfTimeNow) { mfTimeDelta = lfTimeDelta; mfTimeNow = lfTimeNow; }

        // DWARF CgsGuiEventTypeDefs.h:209 / :221 / :225. GuiCache::Construct expands Construct at 0x8250605C:
        // 0.0f (0x82001CC0), then -FLT_MAX (0x82035570).
        void Construct() { mfTimeDelta = 0.0f; mfTimeNow = -FLT_MAX; }
        void SetTimeStep(f32 lfTimeStep) { mfTimeDelta = lfTimeStep; }
        void SetTime(f32 lfTimeNow) { mfTimeNow = lfTimeNow; }

    private:
        f32 mfTimeDelta;    // +0x00 - leading frame-delta companion to mfTimeNow
        f32 mfTimeNow;      // +0x04 - current time stamp (-FLT_MAX while unset)
    };

    CGS_STATIC_ASSERT((sizeof(GuiEventTimeInfo) == 8), "GuiEventTimeInfo: mfTimeNow at +0x04");

    // ===============================================================================
    // GUI-event PAYLOAD TYPE family (controller-input + SKU/language sub-cluster).
    //
    // ADDITIVE GROW. The leading GuiEventTimeInfo home above is untouched. The structs
    // below are the canonical CgsGui GUI-event payloads that the two named producers
    // synthesise and publish:
    //   * CgsLanguage::Sku::Update @0x828662B8 publishes GuiEventSetSku (event 27) and
    //     GuiEventSetLanguageNotification (event 29) through
    //     OutputBuffer::AddGuiOutEvent<T>; the payload word it stores is the enum value
    //     (Update: v12[0] = *(this+0xC) == meSku for SetSku; v12[0] = *this == meLanguage
    //     for SetLanguageNotification).
    //   * BrnGame::BrnGameModule::BridgeControllerToGui @0x823E6B18 synthesises the
    //     controller-input events (GuiEventActiveUserIndex, ...InputPressed/Down/Released,
    //     ...Axis, GuiControllerDisconnected) and the language event from the player pad.
    //
    // LAYOUT SOURCE: references/DecFIGS/dwarfdump/GameShared/GameClasses/Gui/
    // CgsGuiEventTypeDefs.h names every member and the GuiEvent<N> event-type id (the
    // template id is the on-queue record type tag). GuiEvent<N> is empty, so each record
    // is its payload alone (ARTIST AddGuiEvent<GuiEventControllerInputPressed> 0x823DA8A8
    // queues 8 bytes as event 6). SetSku and SetLanguageNotification below are the
    // original four-byte output payloads (ARTIST82866148/82866200).
    // These are plain payload PODs (no out-of-line bodies in this header's X360 image);
    // they are homed for layout so producers/consumers can reference them BY NAME.
    // ===============================================================================

    // A state machine changed state: the record is the state's event name. DWARF :55.
    struct GuiEventStateChange : public GuiEvent<1>
    {
        static const s32 KI_STRING_LEN = 16;   // DWARF :57
        char macMessage[KI_STRING_LEN];        // DWARF :59
    };

    // --- controller-input events (DWARF :77/:85/:92/:99/:106/:123) ------------------
    // Identifier event for the active controller user (-1 == none). DWARF :77.
    class GuiEventActiveUserIndex : public GuiEvent<4>
    {
    public:
        static const s32 KI_INVALID_ACTIVE_USER_INDEX = -1; // DWARF :80 (stored as 0xFFFFFFFF)
        s32 miActiveUserIndex;                              // DWARF :81
    };

    // A controller action transitioned to / is in the "down" state. DWARF :85.
    class GuiEventControllerInputDown : public GuiEvent<5>
    {
    public:
        s32 miPadId;     // DWARF :87
        s32 miButtonId;  // DWARF :88
    };

    // A controller action was just pressed (rising edge). DWARF :99.
    class GuiEventControllerInputPressed : public GuiEvent<6>
    {
    public:
        s32 miPadId;     // DWARF :101
        s32 miButtonId;  // DWARF :102
    };

    // A controller action was just released (falling edge). DWARF :92.
    class GuiEventControllerInputReleased : public GuiEvent<7>
    {
    public:
        s32 miPadId;     // DWARF :94
        s32 miButtonId;  // DWARF :95
    };

    // A controller analogue axis sample. DWARF :106.
    class GuiEventControllerAxis : public GuiEvent<8>
    {
    public:
        s32 miAxis;      // DWARF :117
        f32 mfXAxis;     // DWARF :118
        f32 mfYAxis;     // DWARF :119
    };

    // A controller was disconnected. DWARF :123.
    class GuiControllerDisconnected : public GuiEvent<9>
    {
    public:
        s32 miPlayer;    // DWARF :125
        s32 miPort;      // DWARF :126
    };

    // DWARF CgsGuiEventTypeDefs.h:136: the format selector of a localised value (the two time formats
    // ViewModule::ProcessIncomingLanguageEvent 0x8285ED00 dispatches on).
    enum LocaliseFormat
    {
        E_LOCALISEFORMAT_TIME_MINS_AND_SECS = 0,
        E_LOCALISEFORMAT_TIME_SECS = 1,
        E_LOCALISEFORMAT_COUNT = 2,
    };

    // DWARF CgsGuiEventTypeDefs.h:156 `GuiEventUpdateLocalisedCpt : public GuiEvent<10>`. ARTIST reads the
    // payload at +0 (macName), +4 (macVariable), +8 (meFormatType) and +0xC (mfTimeInSecs) in 0x8285ED00.
    struct GuiEventUpdateLocalisedCpt : public GuiEvent<10>
    {
        static const u32 KU_MAX_STRING_LENGTH = 128;    // DWARF h:158

        const char*    macName;            // DWARF h:159, ARTIST +0
        const char*    macVariable;        // DWARF h:160, ARTIST +4
        LocaliseFormat meFormatType;       // DWARF h:161, ARTIST +8
        f32            mfTimeInSecs;       // DWARF h:162, ARTIST +0xC
    };

    // --- SKU / language events (DWARF :268/:274/:280/:287/:294) ---------------------
    // SKU set request. CgsSku::Update copies meSku (this+0xC) into the payload word and
    // publishes this as event 27. DWARF :268.
    struct GuiEventSetSku
    {
        CgsLanguage::ESku meSku;          // DWARF :270; ARTIST payload +0
        s32 GetEventType() const { return 27; }
    };

    // Language set request from the controller/front-end. DWARF :274.
    class GuiEventSetLanguage : public GuiEvent<28>
    {
    public:
        CgsLanguage::ELanguage meLanguage; // DWARF :276
    };

    // Language-changed notification. CgsSku::Update copies meLanguage (this+0x00) into the
    // payload word and publishes this as event 29. DWARF :280.
    struct GuiEventSetLanguageNotification
    {
        CgsLanguage::ELanguage meLanguage; // DWARF :282; ARTIST payload +0
        s32 GetEventType() const { return 29; }
    };

    // A request for the GUI to report the current language back. DWARF :287.
    struct GuiEventGetLanguage : public CgsModule::Event
    {
        CgsLanguage::ELanguage mLanguage;  // DWARF :289 (filled in by the responder)
        s32 GetEventType() const { return 31; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventGetLanguage) == 4), "ARTIST8250C098 language reply is four bytes");

    // A bare request-for-language event (no payload beyond the header). DWARF :294/:652.
    struct GuiEventRequestLanguage : public GuiEvent<30>
    {
    };

    // The network session is launching (DWARF CgsGuiEventTypeDefs.h:335). ARTIST's
    // AddGuiEvent<GuiEventNetworkLaunching> 0x823CFCB0 queues 8 bytes under id 57.
    struct GuiEventNetworkLaunching : public GuiEvent<57>
    {
        s32 miGameModeType;   // +0x00 (h:337)
        s32 mHostPlayerID;    // +0x04 (h:339, NetworkPlayerID)
    };

    // ============================================================================
    // OUTPUT-FAMILY CgsGui network/UI GUI-event PAYLOAD homes (ADDITIVE GROW).
    // The CgsGui network GUI events referenced by the note above (Connected 43 / Disconnected 44 /
    // InGame 50 / Launched 58) plus InGameFailed 51 / ShowLoginQuestion 47 / SetCircleButtonConfig 32,
    // homed here by the output GUI event wave. These are OutputGuiEvent / AddOutputGuiEvent /
    // AddGuiOutEvent payloads (plain-add: only GetEventType()==id and sizeof matter). Same honest
    // placeholder recipe: (id,size) are the two X360 AddEvent literals; size>=12&4-aligned derives
    // from GuiEvent<id>, else a raw byte struct carrying its own GetEventType()==id.
    // ============================================================================
    struct GuiEventNetworkConnected { u8 maData[2]; s32 GetEventType() const { return 43; } };  // id 43 size 2

    // GuiEventNetworkDisconnected -- REAL shape, measured; no longer the byte-blob
    // placeholder. It is NOT an OutputGuiEvent wrapper record: the publisher
    // BrnNetworkModule::AddOutputGuiEvent<GuiEventNetworkDisconnected> @0x825660B0 hands
    // AddEvent the OBJECT itself (`li r6, 0x84; li r5, 0x2C` @0x82566150/54), so the
    // 132-byte object IS the queued record and nothing is prepended to it -- matching
    // DWARF CgsGuiEvent.h:6974, where GuiEvent<44> carries no data members. Modelling it
    // with the tree's 12-byte GuiEvent<N> header in front would push every field 12 bytes
    // out of phase for the consumer.
    //
    // FIELD ORDER is the X360's, taken off the consumer
    // CrashNavEnterOnlineBase::HandleDisconnectedEvent @0x824D8830: the error word is read
    // at payload+0 (`lwz r4, 0(r28)` @0x824D89F0) and the reason text starts at payload+4
    // (`lbz r11, 4(r28)` / `addi r30, r28, 4` @0x824D89BC/C0); the whole record is memcpy'd
    // at 0x84 == 132 bytes (@0x824D8AE0). Names and the reason-buffer bound are the DWARF's
    // (CgsGuiEventTypeDefs.h:374-376), which lists the two members in the opposite order --
    // the asm arbitrates layout.
    struct GuiEventNetworkDisconnected
    {
        static const s32 KI_MAX_REASON_LENGTH = 128;   // DWARF CgsGuiEventTypeDefs.h:374

        s32  meLastError;                        // +0x00 (0 == no coded failure)
        char macReason[KI_MAX_REASON_LENGTH];    // +0x04 (empty == server sent no wording)

        s32 GetEventType() const { return 44; }
    };

    // DWARF CgsGuiEventTypeDefs.h:344 `struct GuiEventNetworkInGame : public GuiEvent<50>` with h:346 `bool mbGameModified`
    // (the same id on the X360, size 1).
    struct GuiEventNetworkInGame : public GuiEvent<50>
    {
        bool mbGameModified;
    };
    struct GuiEventNetworkInGameFailed { u8 maData[4]; s32 GetEventType() const { return 51; } };  // id 51 size 4
    struct GuiEventNetworkLaunched { u8 maData[4]; s32 GetEventType() const { return 58; } };  // id 58 size 4
    struct GuiEventSetCircleButtonConfig { u8 maData[1]; s32 GetEventType() const { return 32; } };  // id 32 size 1

    // ARTIST output publishers82866148/82866200 copy a four-byte enum
    // directly from the object start. Sku's own member offsets do not prepend
    // any event header.
    CGS_STATIC_ASSERT((sizeof(GuiEventSetSku) == 4), "SetSku is a four-byte payload");
    CGS_STATIC_ASSERT((sizeof(GuiEventSetLanguageNotification) == 4), "language notification is a four-byte payload");
    CGS_STATIC_ASSERT((offsetof(GuiEventSetSku, meSku) == 0), "SKU enum at payload start");
    CGS_STATIC_ASSERT((offsetof(GuiEventSetLanguageNotification, meLanguage) == 0), "language enum at payload start");
    CGS_STATIC_ASSERT((offsetof(GuiEventSetLanguage, meLanguage)             == 0x00), "GuiEventSetLanguage::meLanguage @+0x00");
    CGS_STATIC_ASSERT((offsetof(GuiEventActiveUserIndex, miActiveUserIndex)  == 0x00), "GuiEventActiveUserIndex::miActiveUserIndex @+0x00");
    CGS_STATIC_ASSERT((offsetof(GuiEventControllerInputPressed, miPadId)     == 0x00), "controller pad id @+0x00");
    CGS_STATIC_ASSERT((offsetof(GuiEventControllerInputPressed, miButtonId)  == 0x04), "controller button id @+0x04");
    CGS_STATIC_ASSERT((sizeof(GuiEventControllerInputPressed)                == 8), "AddGuiEvent 0x823DA8A8 queues 8 bytes");
    CGS_STATIC_ASSERT((offsetof(GuiEventControllerAxis, miAxis)              == 0x00), "axis id @+0x00");
    CGS_STATIC_ASSERT((offsetof(GuiEventControllerAxis, mfXAxis)             == 0x04), "axis x @+0x04");
    CGS_STATIC_ASSERT((offsetof(GuiEventControllerAxis, mfYAxis)             == 0x08), "axis y @+0x08");
    CGS_STATIC_ASSERT((offsetof(GuiControllerDisconnected, miPlayer)         == 0x00), "disconnect player @+0x00");
    CGS_STATIC_ASSERT((offsetof(GuiControllerDisconnected, miPort)           == 0x04), "disconnect port @+0x04");

    // The disconnect record is header-free, so its own two fields sit at +0 and +4 and the
    // whole object is the 132-byte record. Every member is a scalar or a char array, so
    // these X360 numbers must survive the x64 host unchanged.
    CGS_STATIC_ASSERT((sizeof(GuiEventNetworkDisconnected)                              == 132),  "disconnect record is 132 bytes (AddEvent size 0x84 @0x82566150)");
    CGS_STATIC_ASSERT((offsetof(GuiEventNetworkDisconnected, meLastError)     == 0x00), "disconnect error word @+0x00 (lwz r4, 0(r28) @0x824D89F0)");
    CGS_STATIC_ASSERT((offsetof(GuiEventNetworkDisconnected, macReason)       == 0x04), "disconnect reason text @+0x04 (addi r30, r28, 4 @0x824D89C0)");

    // DWARF CgsGuiEventTypeDefs.h:380 -- which login question the sign-in flow is showing.
    // X360-attested by CrashNavEnterOnlineBase (the show-function dispatch indexes it and
    // OnEnter resets the current question to E_LOGIN_QUESTION_COUNT).
    enum ELoginQuestion
    {
        E_LOGIN_QUESTION_TOS              = 0,
        E_LOGIN_QUESTION_CREATE_ACCOUNT   = 1,
        E_LOGIN_QUESTION_SHARE            = 2,
        E_LOGIN_QUESTION_OPEN_US_ACCOUNT  = 3,
        E_LOGIN_QUESTION_NO_AGREEMENT     = 4,
        E_LOGIN_QUESTION_SHOW_SIGN_IN     = 5,
        E_LOGIN_QUESTION_CHAT_RESTRICTION = 6,
        E_LOGIN_QUESTION_COUNT            = 7,
    };

    // The sign-in flow's "show this question" request (network -> GUI). The network module
    // posts the object itself (4 bytes), so the question sits at +0.
    struct GuiEventShowLoginQuestion
    {
        ELoginQuestion meLoginQuestion;   // +0x00
        s32 GetEventType() const { return 47; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventShowLoginQuestion) == 4), "id 47 size 4");

    // The player's answer to a login question (GUI -> network). The network state manager
    // switches on the question at +0 and reads the accept flag at +4.
    struct GuiEventAnswerLoginQuestion
    {
        ELoginQuestion meLoginQuestion;   // +0x00
        bool           mbAccept;          // +0x04
        bool           mbAccept2;         // +0x05
        s32 GetEventType() const { return 48; }
    };

    // Whether the loading screen is showing (GUI view -> sound, network). The network state
    // manager latches the byte at +0.
    struct GuiEventLoadingScreenState
    {
        bool mbIsVisible;   // +0x00
        s32 GetEventType() const { return 33; }
    };

    // DWARF CgsGuiEventTypeDefs.h:427 -- `typedef GuiEvent<49> GuiEventCancelLogin;`,
    // recovered through GuiEventWrapper<CgsGui::GuiEvent<49>,40> (DWARF CgsGuiEvent.h:
    // 10085-10101, whose mOutEvent member is spelled with this typedef) and through
    // AddGuiEvent<GuiEventOut<GuiEventCancelLogin>> (DWARF CgsGuiEvent.h:11124). The event
    // is payload-free: DWARF CgsGuiEvent.h:9705 shows GuiEvent<49> declares no data
    // members, which is why the producers' record carries a payload-size word of 1.
    // It is the "abandon the sign-in attempt" request the sign-in screens post when the
    // player backs out of a login question (CrashNavEnterOnlineBase::
    // HandleLoginInputShareInfo @0x824D8548 builds { 1, 49, 12 } and posts 16 bytes on
    // channel 40).
    typedef GuiEvent<49> GuiEventCancelLogin;

    // DWARF CgsGuiEventTypeDefs.h:327 -- `typedef GuiEvent<52> GuiEventNetworkLeaveGame;`, recovered through
    // GuiEventWrapper<CgsGui::GuiEvent<52>,40> (DWARF CgsGuiEvent.h:8231..:8241, whose mOutEvent member is
    // spelled with this typedef), StateInterface::OutputGuiEvent<GuiEventNetworkLeaveGame> (DWARF
    // CgsGuiStateInterface.h:2039) and AddGuiEvent<GuiEventOut<GuiEventNetworkLeaveGame>> (CgsGuiEvent.h:9352).
    // Payload-free like GuiEventCancelLogin: ARTIST's producers (OnlineGameRoomPlayerInfo::HandleOverlayComplete
    // 0x824A5930..0x824A595C) queue { 1, 52, 12 } and the consumer, BrnNetwork::StateManager::ProcessGuiEvents
    // 0x82577F20 case 52, starts the leave-game matchmaking process.
    typedef GuiEvent<52> GuiEventNetworkLeaveGame;

}
