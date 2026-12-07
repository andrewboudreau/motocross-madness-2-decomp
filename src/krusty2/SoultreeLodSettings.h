// SoultreeLodSettings.h
//
// The detail-level settings a model takes when its level of detail changes:
// one row per level. The scene and the race point g_ActiveLodSettings at the
// Blade table when the game draws with the Blade software renderer, at the
// hardware table otherwise.
#ifndef SOULTREE_LOD_SETTINGS_H
#define SOULTREE_LOD_SETTINGS_H

struct SoultreeLodSetting {
    float lodThreshold;                        // SetLodThreshold
    int texturePerspective;                    // copied to the model's texturePerspective
    int gouraudShading;                        // copied to the model's gouraudShading
    int useLighting;                           // SetUseLighting
};

extern SoultreeLodSetting* g_ActiveLodSettings;
extern SoultreeLodSetting g_BladeLodSettings[10];        // the Blade renderer's
extern SoultreeLodSetting g_NonBladeLodSettings[10];     // a hardware renderer's

#endif
