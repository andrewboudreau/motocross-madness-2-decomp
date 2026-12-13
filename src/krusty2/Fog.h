// Fog.h
//
// The fog of the quarry sky. The quarry event's loader creates one of each:
// the Fog draws a full-screen backdrop and sets the device fog for the
// scenery, FogOff restores the camera range and turns the fog off, and FogOn
// redraws through its Fog.
#ifndef FOG_H
#define FOG_H

#include "GameObject.h"

struct ControlEvent;
struct InputButtonState;

class Fog : public GameObject {
public:
    explicit Fog(int flags);
    virtual ~Fog();
    virtual int Tick(float frameTime);                 // nothing to do
    virtual int PrepareGeometry();            // camera range to the fog end
    virtual int Render3D();       // backdrop and device fog
    // Shift+F11 toggles "DriverInfo\<driver>\RenderFog"; the debug keys
    // grave+F and grave+G move the fog in and out.
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);

    // Sets the render target, the device fog mode, then the colour, visibility
    // and haziness. `farScale`, `nearScale` and `minimum` scale the visibility
    // into the fog range (the quarry passes 768, 256, 128).
    Fog* Create(RenderTarget* target, unsigned int color, float visibility, float haziness,
                float farScale, float nearScale, float minimum);
    // Sets the colour, visibility and haziness.
    void SetParameters(unsigned int color, float visibility, float haziness);
    void SetDetailLevel(int level);    // detail level

    // The quarry's debug page prints fogColor, fogVisibility, fogHaziness and
    // fogKind as "Fog R/G/B", "Visibility", "Haziness" and "(Table/Vertex/Range Fog)".
    unsigned int fogColor;                    // 0x00RRGGBB; D3DRENDERSTATE_FOGCOLOR and the backdrop's vertex colour
    float fogStart;
    float fogEnd;
    float fogVisibility;                      // SetParameters' visibility; "Visibility %f"
    float visibilityOffset;                   // the debug keys and the detail level move it
    float fogHaziness;                        // SetParameters' haziness; "Haziness %f"
    int fogKind;                              // fog kind: the D3DPRASTERCAPS_FOGVERTEX, FOGTABLE or FOGRANGE bit
    int renderFog;                            // "DriverInfo\<driver>\RenderFog" setting
    int drawnByFogOn;                         // set while FogOn draws it (skips the backdrop)
    float farScale;                           // scale the visibility into the fog range
    float nearScale;
    float minimumDistance;
};

class FogOff : public GameObject {
public:
    explicit FogOff(int flags);
    virtual GameObject* SetRenderContext(RenderTarget* context);
    virtual int Render3D();
};

class FogOn : public GameObject {
public:
    explicit FogOn(int flags);
    virtual int Render3D();
    GameObject* Create(RenderTarget* target, Fog* fog);

    Fog* fog;                                 // the Fog it redraws
};

#endif
