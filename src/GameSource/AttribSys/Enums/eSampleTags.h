#ifndef ATTRIBSYS_ENUMS_E_SAMPLE_TAGS_H
#define ATTRIBSYS_ENUMS_E_SAMPLE_TAGS_H

namespace AttribSys
{
namespace Enums
{
namespace eSampleTags
{

// DecFIGS eSampleTags.h:11..:22 (DWARF enum eSampleTags); SoundLogicModule::GetSampleTags asserts the index against SampleTagCount.
enum eSampleTags
{
    SampleTagAggDriving = 0,
    SampleTagCollision = 1,
    SampleTagFx = 2,
    SampleTagPassby = 3,
    SampleTagPresentation = 4,
    SampleTagCount = 5,
};

const int KI_NUM_ENUMS = 6;
const int KI_MAX_VALUE = 5;

} // namespace eSampleTags
} // namespace Enums
} // namespace AttribSys

// DecFIGS eSampleTags.h:25.
typedef AttribSys::Enums::eSampleTags::eSampleTags EeSampleTags;

#endif // ATTRIBSYS_ENUMS_E_SAMPLE_TAGS_H
