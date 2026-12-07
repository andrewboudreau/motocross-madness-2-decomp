// Gridbase.h
//
// The terrain's height-field blocks: 17 x 17 samples, each with a height, a
// normal and an error curve index, and the vertices in order of their error.
// The curve tables map curve indices to error values and back.
#ifndef GRIDBASE_H
#define GRIDBASE_H

class FileStream;

// One height-field sample.
struct GridBaseCell {
    unsigned char surface;  // copied to GetCellCorners' bytes; Terrain::QueryGround returns the nearest corner's surface byte
    unsigned char errorIndex;  // index into g_gridBaseCurve: CanDropVertex's vertex error; compared with the error limits' curve index
    unsigned short height;                   // relative to the block's baseHeight
    signed char normal[3];                   // scaled by 1/127
    unsigned char flipDiagonal : 1;          // EmitLeafEdgeFan's diagonal flag
    unsigned char field_0x7_b1 : 7;
};

// One terrain height-field block, which Terrain's loader makes for each block
// of the terrain. The three arrays are loaded raw or LZW-compressed.
class GridBaseBlock {
public:
    GridBaseBlock(FileStream* stream);

    GridBaseCell cells[17 * 17];
    short firstVertexByError[0x100];  // first verticesByError position per curve value (RetestChangedVertices walks the bands)
    short verticesByError[0x244 / 2];  // vertex indices sorted by curve error
    int baseHeight;  // height = ((cell.height - base) * reliefScale + base) * heightScale
};

// Builds the two curve tables, once.
void BuildCurveTables();

extern unsigned short g_gridBaseCurve[256];
extern unsigned char g_gridBaseCurveInverse[0x10000];

#endif
