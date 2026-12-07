// Quadtree.h
//
// The collision broad phase: a quadtree over the world's x/z rectangle. Each
// object is filed under up to four neighbouring cells about its own size; a
// query returns the objects of the cells that overlap a rectangle, each once.
#ifndef QUADTREE_H
#define QUADTREE_H

#include "CollisionObject.h"   // QuadTreeObject

// The debug allocation calls, which record the file and line.
#include "core/DebugAlloc.h"

#include "BlockAllocator.h"

#include "QuadTreeDeclarations.h"

#endif
