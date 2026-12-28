// CgsGameTalkUnity: ARTIST translation unit holding the EA GameTalk library, the X360 GameTalk protocol and the
// CgsGameTalk front door in one object, ARTIST 0x82836C20-0x82839550.
// Each member also compiles on its own; this file holds only their includes.
// Evidence for one TU: the functions of the three files interleave in ARTIST's layout (CgsGameTalk::GameTalk::Construct
// 0x82837648 and Update 0x828376C0 sit between GameTalkProtocol::SetListeningMode 0x82837230 and
// GameTalkManager::SendKeywordMessage 0x82837770; Prepare 0x828394B8 follows CreateInstance 0x82839420), the
// bottom-up emission order of one translation unit. Inside it Update inlines GameTalkManager::GetInstance and
// GameTalkManager::Update (no standalone copy of the second exists), while the twelve callers in other
// translation units call GetInstance 0x82836CF8 out of line.
#include <exception>   // its static `_bad_alloc_Message` opens the unit's .data (ARTIST 0x82F32F94 -> 0x82000B1C)
#include "CgsGameTalk.cpp"
#include "../../../../SDKs/EA/GameTalk/GameTalk.cpp"
#include "X360/CgsGameTalkProtocolX360.cpp"
