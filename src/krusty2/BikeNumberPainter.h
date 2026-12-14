// BikeNumberPainter.h
//
// The plate number painter, which the bike-select menus use to paint a rider's
// number on the bike model.
#ifndef BIKE_NUMBER_PAINTER_H
#define BIKE_NUMBER_PAINTER_H

#include "CameraRect.h"
#include "PCTextureMap.h"

class TextureMapManager;
class D3DIMSoultreeObject;

// Paints a rider's number onto a bike model's "PROCEDURAL" plate textures
// from a sheet of digits.
class BikeNumberPainter {
public:
    BikeNumberPainter(TextureMapManager* textures);
    ~BikeNumberPainter();
    // Copies the digit's 32x32 cell (a 4x3 grid, width from
    // digitWidths) onto `target` at x + 4, y 4.
    void PaintDigit(int digit, int x, PCTextureMap* target);
    // Paints `number` on the model's "PROCEDURAL" textures and
    // fits the plate surfaces' texture coordinates to its digit count.
    void PaintNumber(D3DIMSoultreeObject* model, int number);

    PCTextureMap* sheet;  // BikeNumbers128.tga
    int digitWidths[10];
};

#endif
