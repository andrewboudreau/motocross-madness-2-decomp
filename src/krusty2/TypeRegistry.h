// TypeRegistry.h
//
// A registry of type names; an id is a name's index. CollisionObject's
// constructor asks it for "CollisionObject" and "Vegetation".
#ifndef TYPE_REGISTRY_H
#define TYPE_REGISTRY_H

class TypeRegistry {
public:
    TypeRegistry();
    ~TypeRegistry();
    // The id of `name`, appending it when it is new.
    char FindTypeId(const char* name);

    int count;
    char (*names)[0x80];
};

// The game's registry, and the pointer the other units use.
extern TypeRegistry g_TypeRegistryInstance;
extern TypeRegistry* g_TypeRegistry;

#endif
