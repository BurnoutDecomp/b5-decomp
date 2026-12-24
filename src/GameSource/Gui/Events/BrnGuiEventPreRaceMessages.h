#pragma once
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstddef>
#include "GameShared/GameClasses/Core/CgsStringUtils.h"       // CgsCore::StrnCpy
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT
#include <cstring>

#define CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H "..\\..\\..\\GameSource\\Gui/BrnGuiEventTypeDefs.h"

namespace BrnGui
{
// ARTIST AddMessage823A6D40/AddStringToMessage823A7090 and AddGuiEvent
// specialization pin a header-free1744-byte payload. DecFIGS supplies names;
// ARTIST reordered MessageInfo and shortened each parameter from20 to16bytes.
class GuiEventPreRaceMessages
{
public:
    enum ERelationshipTypes
    {
        E_RELATIONSHIP_GOOD=0, E_RELATIONSHIP_BAD=1,
        E_RELATIONSHIP_NEUTRAL=2, E_RELATIONSHIP_COUNT=3
    };
    static const s32 KI_MAX_NUM_MESSAGES=3;
    struct MessageInfo
    {
        static const s32 KI_NUM_MESSAGE_STRINGS=3;
        static const s32 KI_MAX_LENGTH_STRING_ID=128;
        static const s32 KI_NUM_PARAMETERS=1;
        static const s32 KI_MAX_LENGTH_PARAMETERS=16;
        s32 miNumMsgIDs;                        // ARTIST+000
        s32 maiNumParams[3];                    // +004
        ERelationshipTypes meRelationshipType; // +010
        char maacMessageIDs[3][128];            // +014
        char maacMessageParameters[3][16];      // +194
        char macGamerName[128];                 // +1C4
    };
    MessageInfo mMessages[3];
    s32 miNumMessages;                          // +6CC
    s32 GetEventType() const {return 159;}
    void Construct() {miNumMessages=0;}
    void AddMessage(ERelationshipTypes,const char*);
    void AddStringToMessage(s32,s32,const char*,s32,const char*);
};
typedef GuiEventPreRaceMessages::MessageInfo PreEventInfo;
CGS_STATIC_ASSERT((sizeof(PreEventInfo)==580),"ARTIST pre-event row stride244");
CGS_STATIC_ASSERT((offsetof(PreEventInfo,meRelationshipType)==16),"ARTIST relationship+10");
CGS_STATIC_ASSERT((offsetof(PreEventInfo,maacMessageIDs)==20),"ARTIST message IDs+14");
CGS_STATIC_ASSERT((offsetof(PreEventInfo,maacMessageParameters)==404),"ARTIST parameters+194");
CGS_STATIC_ASSERT((offsetof(PreEventInfo,macGamerName)==452),"ARTIST gamer name+1C4");
CGS_STATIC_ASSERT((sizeof(GuiEventPreRaceMessages)==1744),"GUI159 queues1744payload bytes");
CGS_STATIC_ASSERT((offsetof(GuiEventPreRaceMessages,miNumMessages)==1740),"ARTIST count+6CC");

// DWARF puts both bodies in BrnGuiEventTypeDefs.h (h:6803 / h:6850); ARTIST's asserts name that file (0x82035748).
inline void GuiEventPreRaceMessages::AddMessage(ERelationshipTypes leRelationship, const char* lpcGamerName)
{
    CGS_ASSERT_STREAM_AT(lpcGamerName != 0, "Invalid string passed to GuiEventPreRaceMessages::AddMessage", CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7147);
    CGS_ASSERT_STREAM_AT(leRelationship < E_RELATIONSHIP_COUNT, "Invalid message type passed to GuiPreraceMessage::AddMessage", CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7148);
    CGS_ASSERT_STREAM_AT(miNumMessages < KI_MAX_NUM_MESSAGES, "Too many messages added to event in GuiPreraceMessage::AddMessage", CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7149);
    CGS_ASSERT_STREAM_AT(static_cast<s32>(strlen(lpcGamerName)) < MessageInfo::KI_MAX_LENGTH_STRING_ID, "Overlong gamer name passed to GuiEventPreRaceMessages::AddMessage",
                         CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7150);

    mMessages[miNumMessages].miNumMsgIDs = 0;
    memset(mMessages[miNumMessages].maacMessageIDs, 0, sizeof(mMessages[miNumMessages].maacMessageIDs));

    for (u8 luIter = 0; luIter < MessageInfo::KI_NUM_MESSAGE_STRINGS; ++luIter)
    {
        mMessages[miNumMessages].maiNumParams[luIter] = 0;
    }

    memset(mMessages[miNumMessages].maacMessageParameters, 0, sizeof(mMessages[miNumMessages].maacMessageParameters));
    mMessages[miNumMessages].meRelationshipType = leRelationship;
    CgsCore::StrnCpy(mMessages[miNumMessages].macGamerName, lpcGamerName, sizeof(mMessages[miNumMessages].macGamerName));
    ++miNumMessages;
}

inline void GuiEventPreRaceMessages::AddStringToMessage(s32 liMessageIndex, s32 liStringIndex, const char* lpcMessageID,
                                                        s32 liParamCount, const char* lpcParameter)
{
    CGS_ASSERT_STREAM_AT(lpcMessageID != 0, "Invalid string passed to GuiEventPreRaceMessages::AddStringToMessage", CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7194);
    CGS_ASSERT_STREAM_AT(liMessageIndex <= miNumMessages && liMessageIndex >= 0, "Invalid message index passed to GuiPreraceMessage::AddMessage",
                         CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7196);
    CGS_ASSERT_STREAM_AT(liStringIndex < MessageInfo::KI_NUM_MESSAGE_STRINGS && liStringIndex >= 0, "Invalid string index in GuiPreraceMessage::AddMessage",
                         CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7197);
    CGS_ASSERT_STREAM_AT(static_cast<s32>(strlen(lpcMessageID)) < MessageInfo::KI_MAX_LENGTH_STRING_ID, "Message stringID too long in GuiPreraceMessage::AddMessage",
                         CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7199);
    CgsCore::StrnCpy(mMessages[liMessageIndex].maacMessageIDs[liStringIndex], lpcMessageID,
                     sizeof(mMessages[liMessageIndex].maacMessageIDs[liStringIndex]));
    ++mMessages[liMessageIndex].miNumMsgIDs;
    CGS_ASSERT_STREAM_AT(mMessages[liMessageIndex].miNumMsgIDs <= MessageInfo::KI_NUM_MESSAGE_STRINGS, "Too many msg stringIDs in GuiPreraceMessage::AddMessage",
                         CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7202);
    CGS_ASSERT_STREAM_AT(liParamCount >= 0 && liParamCount <= MessageInfo::KI_NUM_PARAMETERS, "Invalid number of parameters passed to GuiPreraceMessage::AddMessage",
                         CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7204);

    if (liParamCount == 1)
    {
        CGS_ASSERT_STREAM_AT(lpcParameter != 0, "Invalid string passed to GuiEventPreRaceMessages::AddStringToMessage", CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7207);
        CGS_ASSERT_STREAM_AT(static_cast<s32>(strlen(lpcParameter)) < MessageInfo::KI_MAX_LENGTH_PARAMETERS, "Parameter string too long in GuiPreraceMessage::AddMessage",
                             CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7208);
        CgsCore::StrnCpy(mMessages[liMessageIndex].maacMessageParameters[liStringIndex], lpcParameter,
                         sizeof(mMessages[liMessageIndex].maacMessageParameters[liStringIndex]));
        ++mMessages[liMessageIndex].maiNumParams[liStringIndex];
        CGS_ASSERT_STREAM_AT(mMessages[liMessageIndex].maiNumParams[liStringIndex] <= MessageInfo::KI_NUM_PARAMETERS, "Too many parameters for message in GuiPreraceMessage::AddMessage",
                             CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H, 7211);
    }
}
}

#undef CGS_ARTIST_FILE_BRNGUIEVENTPRERACEMESSAGES_H
