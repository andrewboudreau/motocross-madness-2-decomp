// Vegetation.h
//
// One placed tree or bush of the ecosystem: its quantised position, its kind
// and size parameters, and the geometry built for it while it is near enough
// to be drawn as a model. EcoSystem.cpp defines it.
#ifndef VEGETATION_H
#define VEGETATION_H

#include "QuadTreeObject.h"
#include "EcoCoordinates.h"

class TextureMapManager;
class RenderTarget;
class CollisionObject;
struct Vector3;

class Vegetation : public QuadTreeObject {
public:
    Vegetation();
    virtual short ComputeSortKey();          // view depth as a sort key
    virtual unsigned int ComputeQuadTreeCode(QuadTree* tree);        // cell code

    // Place the object (quantised or world coordinates); the first argument
    // (EcoSystem::textureManager) is not used.
    void PlaceQuantized(TextureMapManager* textures, unsigned char definition,
                               const EcoQuantizedPosition* coordinates, unsigned char heightParameter,
                               unsigned char radiusParameter);
    void Place(TextureMapManager* textures, unsigned char definition,
                               const Vector3* position, unsigned char heightParameter,
                               unsigned char radiusParameter);
    // Distance test against the current detail band.
    void TestDistance(int* billboard, int* fade);
    // Switches between the 3D geometry and the billboard.
    void SetBillboard(int billboard, int fade);
    void DrawGeometry(RenderTarget* target);          // draws the geometry
    int GetCollisionCount();                  // the definition's collision count
    // The definition's collision object `index`, placed here.
    CollisionObject* GetCollisionObject(int index);
    float GetRadius();                        // the radius

    EcoQuantizedPosition quantizedPosition;  // in EcoSystem::unitsPerCoordinate units
    unsigned char definitionIndex;            // definition index
    unsigned char fadeLevel;                  // fade (0..255)
    unsigned char heightParam;                // height parameter
    unsigned char radiusParam;                // radius parameter
    unsigned char isBillboard : 1;            // drawn as a billboard
    void* geometryBlock;                      // geometry block (vertices, indices, AgeEntry)
};

#endif
