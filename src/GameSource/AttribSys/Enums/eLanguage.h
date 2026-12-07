#ifndef ATTRIBSYS_ENUMS_E_LANGUAGE_H
#define ATTRIBSYS_ENUMS_E_LANGUAGE_H

namespace AttribSys
{
namespace Enums
{
namespace eLanguage
{

// DecFIGS eLanguage.h:12..:20 (DWARF enum eLanguage); SpeechEffect::meLanguage (BrnSpeechEffect.h:244) holds one.
enum eLanguage
{
    English = 0,
    French = 1,
    German = 2,
    Italian = 3,
    Spanish = 4,
    Japanese = 5,
    Count = 6,
};

const int KI_NUM_ENUMS = 7;
const int KI_MAX_VALUE = 6;

} // namespace eLanguage
} // namespace Enums
} // namespace AttribSys

#endif // ATTRIBSYS_ENUMS_E_LANGUAGE_H
