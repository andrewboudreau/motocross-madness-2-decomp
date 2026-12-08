// Grid1.h
//
// Terrain nodes that share their textures. By its size on screen a node
// draws with a part of its parent's texture, a part of the parent's block
// texture, its own texture or one texture per 4 x 4 block, and builds its
// own textures from the run-length tile indices in its data.
#ifndef GRID1_H
#define GRID1_H

#include "Griddraw.h"
#include "ManagedTexture.h"

class BaseObject;

// One block's texture record, as Grid1.cpp sees GridNodeExtra's block
// records (Griddraw.h's GridBlockRecord): the packed texture reference, the
// texture and its AgeManager entry.
struct Grid1BlockTexture {
    unsigned int own : 1;                      // the block has its own texture, else Terrain's table entry
    int index : 15;                            // table index (-1: none)
    ManagedTexture* texture;
    AgeEntry ageEntry;
    float mappingScale;                        // Griddraw.h's GridBlockRecord names (RemapTexCoordsIfMoved)
    float mappingOffsetU;
    float mappingOffsetV;
    float detail;                              // the block's size on screen (RequestTextureSize)
};

// The node's texture data, as Grid1.cpp sees GridNodeExtra: the node-wide
// texture and its packed reference, the texture the node built for itself
// and its AgeManager entry, the block records and the texture flags (bit 16:
// the node's own texture is built, bit n: block n's).
struct Grid1NodeExtra {
    int byteCount;                             // Griddraw.h's GridNodeExtra names
    void* data;                                // the run-length texture indices BuildNodeTexture reads
    ManagedTexture* texture;
    unsigned int own : 1;                      // packed like Grid1BlockTexture
    int index : 15;
    BaseObject* builtTexture;                 // the node's own texture from Terrain's pool, built by BuildNodeTexture; EvictNodeTexture hands it back
    AgeEntry ageEntry;
    float mappingScale;                        // SelectTexture resets these to 1, 0, 0 on a texture change
    float mappingOffsetU;
    float mappingOffsetV;
    float detail;
    Grid1BlockTexture* blocks;                 // sixteen records or null
    int textureFlags;
};

// Terrain as Grid1.cpp sees it: the renderer, the camera's focal length, the
// texture table (Terrain's ownedObjects), the node texture format and the
// texture AgeManager.
struct Grid1Terrain {
    void RetireOwnedObject(BaseObject* object);  // hands a texture back to Terrain's pool
    ManagedTexture* AcquireOwnedObject();        // takes a texture from Terrain's pool

    unsigned char field_0x000[0x18];
    GridRenderDevice* renderer;
    unsigned char field_0x01c[0x70 - 0x1c];
    int cameraFocalLength;                    // Terrain cameraFocalLength; the block detail is a projected size
    unsigned char field_0x074[0x544 - 0x74];
    ManagedTexture* textures[(0xbec - 0x544) / 4];  // Terrain's ownedObjects
    unsigned char field_0xbec[0xc24 - 0xbec];
    int nodeTextureFormat;                     // pixel format of the node textures
    unsigned char field_0xc28[0xc84 - 0xc28];
    AgeManager* textureAgeManager;             // texture AgeManager
};

// Terrain's renderer as Grid1.cpp sees it; its camera is a PCCamera
// (Terrain.h). SelectTexture caps the stage at 2 for a root node while the
// camera's lastMoveDistance exceeds 0.5.
struct Grid1RenderHost {
    int field_0x00;
    int targetDisplay;
    Camera* camera;
};

class DrawableGridNodeSharedTextures : public DrawableGridNode {
public:
    DrawableGridNodeSharedTextures(FileStream* stream, int loadChildren, GridNode* parent,
                                   GridTerrain* terrain, int level, int shift, int x, int z,
                                   int index, float* boundsMin, float* boundsMax);

    virtual GridNode* CreateChildNode(FileStream* stream, int loadChildren, DrawableGridNode* parent,
                                      int level, int shift, int x, int z, int index,
                                      void* boundsMin, void* boundsMax);
    virtual void SelectTexture(float distance);
    virtual void RequestTextureSize(int block);
    virtual void ReadExtraData(FileStream* stream);
    virtual void BindNodeTexture();
    virtual void BindBlockTexture(int block);
    virtual int GetBlockTextureSize(int block);

    // Build the node-wide texture, or one block's, from the node's
    // run-length texture indices.
    int BuildNodeTexture(ManagedTexture* texture);
    int BuildBlockTexture(int block, ManagedTexture* texture);

    Grid1NodeExtra* Extra() { return (Grid1NodeExtra*)extra; }
    Grid1Terrain* Terrain() { return (Grid1Terrain*)terrain; }
};

// AgeManager eviction callbacks registered for the node-wide texture and for
// one block's texture.
int EvictNodeTexture(void* owner, int context);
int EvictBlockTexture(void* owner, int block);

// The texture use table: each texture the nodes drew with this frame and the
// largest size asked of it. RequestTextureSize fills it; Terrain keeps the
// peaks and empties it every frame.
extern int g_gridTextureCount;
extern ManagedTexture* g_gridTextures[];
extern int g_gridTextureSizes[];

#endif
