#pragma once

enum
{
    CML_SEC_MTA = 4,
    CML_SEC_GTA_WORLD = 9,
    CML_SEC_GTA_PHYSICS,
    CML_SEC_GTA_STREAM,
    CML_SEC_GTA_AUDIO,
    CML_SEC_GTA_VISIBLE,
    CML_SEC_GTA_PREP,
    CML_SEC_GTA_SCENE,
    CML_SEC_GTA_EFFECTS,
    CML_SEC_GTA_2D
};

void __cdecl CmlProfSecBegin(int iSection);
void __cdecl CmlProfSecEnd();
