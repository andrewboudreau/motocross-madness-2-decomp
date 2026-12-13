// CubeDraw.h
//
// The sky box: a cube's six faces, each a 4 x 4 grid of textured cells, drawn
// around the camera through the owner's render target. Each frame it marks the
// cells on screen and records their textures' use, then draws them.
#ifndef CUBE_DRAW_H
#define CUBE_DRAW_H

#include "GameObject.h"
#include "MatrixUtil.h"

class Camera;
class ColorMapper;
class Cube;
class ManagedTextureGroup;
class RenderTarget;
class FileStream;
struct TextureContext;

// Lit vertex (FVF 0x1e2: position, reserved, diffuse, specular,
// one texture coordinate pair), the D3DLVERTEX layout.
struct CubeLitVertex {
    Vector3 position;
    int reserved;
    unsigned int diffuse;
    unsigned int specular;
    float tu;
    float tv;
};

// A cell's texture coordinate state: the scale and u/v offsets
// RemapTexCoordsIfMoved maps the cell's vertices from.
struct CubeCellMapping {
    float scale;
    float offsetU;
    float offsetV;
};

#include "VisibilityClipperGlobal.h"

class DrawableCube : public GameObject {
public:
    explicit DrawableCube(int flags);
    virtual ~DrawableCube();
    virtual int PrepareGeometry();            // visibility, then texture use
    virtual int RenderPre3D();                // nothing to do
    virtual int Render3D();       // draws the visible cells

    // Reads the palettes and cubes listed in `stream`.
    DrawableCube* Load(RenderTarget* value, FileStream* stream,
                                        TextureContext* context);
    int BuildFaceGeometry();              // builds the face geometry
    // Loads the cube's textures and sets the cells' texture coordinates.
    int LoadTexturesAndCoords(Cube* cube, TextureContext* context);
    int RecordTextureUse();                   // records texture use
    void MarkVisibleCells();             // marks the visible cells

    RenderTarget* Target() const { return (RenderTarget*)renderContext; }

    Cube* cubeObject;                         // the loaded cube
    ColorMapper* loadPalette;                 // palette while loading
    ManagedTextureGroup* textureGroup;        // the context's group
    int field_0x38;
    int field_0x3c;
    int field_0x40;
};

#endif
