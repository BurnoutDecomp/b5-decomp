#ifndef ATTRIBSYS_ENUMS_E_COLLISION_MIXER_SLIDERS_H
#define ATTRIBSYS_ENUMS_E_COLLISION_MIXER_SLIDERS_H

namespace AttribSys
{
namespace Enums
{
namespace eCollisionMixerSliders
{

// DecFIGS eCollisionMixerSliders.h:12: the Nicotine mixer slider each crash bin drives its voice
// with (a crashbin / propscrashbin MixerSlider field, layout +0x16C). Zero-based, sixteen values.
enum eCollisionMixerSliders
{
    CollisionAzimuth     = 0,
    CollisionPitch       = 1,
    CollisionCutoff      = 2,
    VolCar2CarFatal      = 3,
    VolCar2WorldFatal    = 4,
    VolCar2Car           = 5,
    VolCar2World         = 6,
    VolAggressiveDriving = 7,
    VolCheckingTraffic   = 8,
    VolBodyPartSmall     = 9,
    VolBodyPartLarge     = 10,
    VolPropsSmall        = 11,
    VolPropsLarge        = 12,
    VolDistantContent    = 13,
    VolImpactSweetner    = 14,
    VolScrapes           = 15,
};

const int KI_NUM_ENUMS = 16;
const int KI_MAX_VALUE = 15;

} // namespace eCollisionMixerSliders
} // namespace Enums
} // namespace AttribSys

#endif // ATTRIBSYS_ENUMS_E_COLLISION_MIXER_SLIDERS_H
