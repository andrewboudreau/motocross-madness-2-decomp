// EcoCoordinates.h
//
// The quantized position the eco system keeps for each vegetation object, in
// EcoSystem::unitsPerCoordinate units.
#ifndef ECO_COORDINATES_H
#define ECO_COORDINATES_H

struct EcoQuantizedPosition {
    unsigned short x;
    unsigned short y;
    unsigned short z;
};

#endif
