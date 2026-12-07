// QuadTreeObject.h
//
// The base of everything the quadtree holds: collision objects and scene
// nodes. Declared on its own so the soultree headers can name the base without
// the collision declarations.
#ifndef QUAD_TREE_OBJECT_H
#define QUAD_TREE_OBJECT_H

class QuadTree;               // Quadtree.h

class QuadTreeObject {
public:
    virtual short ComputeSortKey();        // NextObjectSorted calls it and ignores the result
    virtual unsigned int ComputeQuadTreeCode(QuadTree* tree) { return 15; }  // outside the tree; Vegetation gives its own code

    QuadTreeObject() { queryStamp = 0; objectTypeId = (char)0xff; }
    short queryStamp;  // the stamp of the last query that returned the object
    short sortKey;                           // NextObjectSorted returns a node's objects largest key first
    char objectTypeId;  // the class's TypeRegistry id: the collision query tells collision objects and vegetation apart by it
};

#endif
