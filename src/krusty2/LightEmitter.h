// LightEmitter.h
//
// The scene's lights. A LightEmitter is one light: its type, colour, range,
// position and direction, kept in Direct3D's light layout. A LightManager
// keeps a scene's lights and lights vertices with them.
#ifndef LIGHT_EMITTER_H
#define LIGHT_EMITTER_H

#include "GameObject.h"
#include "MatrixUtil.h"
#include "D3DIMSoulTree.h"  // D3DIMSoultreeObject (the "sphere.slt" model)

// What a light passes its colour and position on to (LightEmitter's
// linkedTarget). Only these two helpers are known, and only the constructor
// sets the link, to 0.
class UnknownLightEmitterTarget {
public:
    void SetRgbColor(unsigned int color);
    void SetPosition(const Vector3* position);

    unsigned char field_0x00[0xb8];
    Vector3 targetPosition;                                    // the emitter's position (SetPosition)
    unsigned char field_0xc4[0xd0 - 0xc4];
    unsigned int rgbColor;                                     // colour without alpha
};

class LightManager;
class TextureMapManager;

class LightEmitter : public GameObject {
public:
    explicit LightEmitter(int flags);
    virtual ~LightEmitter();
    virtual int PrepareGeometry();

    // The base's render-context setup, then the type, colour, range, optional
    // position and direction and the sphere model; the eighth to tenth
    // arguments are unused.
    LightEmitter* Create(RenderTarget* context, int type, unsigned int color,
                                        const Vector3* position, const Vector3* direction,
                                        float range, int sphere, int a8, TextureMapManager* flareTextures, const char* flareName,
                                        int index);
    unsigned int PackedColor();                  // packed ARGB colour
    void SetColor(unsigned int color);        // sets the colours
    void SetRange(float range);
    void SetPosition(const Vector3* position);
    void SetDirection(const Vector3* direction);

    int lightType;                          // type (FindLightOfType searches by it)
    // The Direct3D light (D3DLIGHT7): its type, picked from the emitter type,
    // the colours, position and direction, range, falloff, attenuation and
    // spot cone.
    int d3dLightType;                       // dltType, default 3
    float colorRGBA[4];                     // colour (r, g, b, a)
    float specularRGBA[4];                  // dcvSpecular
    float ambientRGBA[4];                   // dcvAmbient; SetColor copies the diffuse colour here too
    Vector3 lightPosition;                  // position
    Vector3 lightDirection;                 // direction
    float lightRange;                       // range, sqrt(FLT_MAX) when unbounded
    float falloff;                          // dvFalloff
    float attenuation0;                     // dvAttenuation0
    float attenuation1;
    float attenuation2;
    float spotInnerAngle;                   // dvTheta, pi / 4
    float spotOuterAngle;                   // dvPhi, pi / 2
    D3DIMSoultreeObject* debugSphere;       // "sphere.slt" model
    UnknownLightEmitterTarget* linkedTarget; // ctor 0; SetColor and SetPosition forward the colour and position to it
    int lightIndex;                         // Create's last argument, -1 by default
    LightManager* manager;                  // owner (set by AddLight)
    unsigned int lastColor;                 // SetColor returns early when the colour equals it; only the constructor writes it (0)
};

class LightManager : public GameObject {
public:
    explicit LightManager(int flags);
    virtual ~LightManager();
    virtual GameObject* SetRenderContext(RenderTarget* context);

    void AddLight(LightEmitter* light);      // adds a light
    void MarkChanged();                         // counts a change
    LightEmitter* FindLightOfType(int type);        // first light of `type`
    // Lights `count` vertices: grows the per-vertex red, green and blue
    // arrays, picks a worker by the light count and types, then scales the
    // optional colour array by the results (the terrain passes no colours).
    void LightVertices(void* matrix, int count, void* vertices, void* buffer,
                       int stride, void* colors);
private:
    // The workers, one per lighting case; LightVertices passes them its first
    // five arguments.
    void LightAny(const Matrix4* matrix, int count, void* normals, void* buffer,
                  int stride);
    void LightOne(const Matrix4* matrix, int count, void* normals, void* buffer,
                  int stride);
    void LightAmbientPlusOne(const Matrix4* matrix, int count, void* normals, void* buffer,
                             int stride);
public:

    int lightCount;                         // light count
    LightEmitter* lights[50];
    int* vertexRed;                         // per-vertex red (one allocation of 3 * capacity)
    int* vertexGreen;                       // green
    int* vertexBlue;                        // blue
    int field_0x104;
    int field_0x108;
    int field_0x10c;
    int vertexCapacity;                     // capacity in vertices
    int storeVertexColors;                  // LightVertices: colour array passed; keep per-vertex RGB
    int changeCount;                        // change counter
};

// Out-of-line negation, which the terrain calls too.
Vector3 operator-(const Vector3& v);

#endif
