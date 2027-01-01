#ifndef GAMESOURCE_ATTRIBSYS_SCHEMA_BRNATTRIBSCHEMA_H
#define GAMESOURCE_ATTRIBSYS_SCHEMA_BRNATTRIBSCHEMA_H

// The attribute schema baked into the executable (DWARF BrnAttribSchema.h:37 to :41): the .bin half at 0x82CD53B0 and the .vlt half at
// 0x82CD3D88, each behind its size. GameDataModule::PrepareAttribSysSchemaResource (0x82673258) registers both.
extern int  KAC_ATTRIB_SCHEMA_BIN_DATA_size;
extern char KAC_ATTRIB_SCHEMA_BIN_DATA[];

extern int  KAC_ATTRIB_SCHEMA_VLT_DATA_size;
extern char KAC_ATTRIB_SCHEMA_VLT_DATA[];

#endif
