// TypeRegistry.cpp
//
// The type-name registry: a new name is appended, and its index is its id.

#include <string.h>

#include "TypeRegistry.h"

#include "DebugAlloc.h"
#include "MatrixUtil.h"

// The zero vector and the three unit axes, which every unit that includes
// the math header has. Nothing in this file reads them.
//! codegen: unused; these four give retail's initializers -> INITIALIZERS.md#remaining-ambiguity
static const Vector3 s_UnknownVector68a460 = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 s_UnknownVector68a470 = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 s_UnknownVector68a480 = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 s_UnknownVector68a450 = Vector3(0.0f, 0.0f, 1.0f);

// The game's registry, built before main and destroyed at exit.
TypeRegistry g_TypeRegistryInstance;
TypeRegistry* g_TypeRegistry = &g_TypeRegistryInstance;

TypeRegistry::TypeRegistry()
{
    count = 0;
    names = NULL;
}

TypeRegistry::~TypeRegistry()
{
    if (names)
        DebugFree(names, __FILE__, 19);
}

char TypeRegistry::FindTypeId(const char* name)
{
    int i;

    for (i = 0; i < count; i++) {
        if (!strncmp(name, names[i], sizeof(names[i])))
            return (char)i;
    }
    count++;
    names = (char(*)[0x80])DebugRealloc(names, count * sizeof(names[0]), __FILE__, 42);
    memset(names[i], 0, sizeof(names[i]));
    strncpy(names[i], name, sizeof(names[i]));
    return (char)(count - 1);
}
