#pragma once
#include "editor.h"
enum { SCENES=42, ART_VERSION=0x3254584e };
typedef struct { uint32_t w,h,rgba[48*48]; } Part;
typedef struct { uint32_t sky[192][256],ground[16][16]; } Scenery;
typedef struct { uint32_t version;Part parts[TOOLS];Scenery scenes[SCENES]; } Art;
#define ART_FILE "Editor.nxa"
