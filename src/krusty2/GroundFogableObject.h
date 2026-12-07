// GroundFogableObject.h
//
// The base of the objects ground fog covers, the terrain and the ecosystem:
// it finds the GroundFog object once and fogs vertices by their depth below
// the fog plane.
#ifndef GROUND_FOGABLE_OBJECT_H
#define GROUND_FOGABLE_OBJECT_H

struct GroundFogVertex;
struct GroundFog;

class GroundFogableObject {
public:
    GroundFogableObject();
    // Fogs `count` vertices by their depth below the fog plane (GUIManager.cpp).
    void FogVertices(GroundFogVertex* vertices, int count);

    GroundFog* groundFog;   // the "GroundFog" object FogVertices finds, or 1 when there is none
};

#endif
