// D3DIMSoultreeModifier.cpp
//
// The modifier base: the list of objects a modifier is on, which grows and
// shrinks as they add and remove it and is emptied when the modifier goes.

#include "D3DIMSoultreeModifier.h"
#include "DebugAlloc.h"

D3DIMSoultreeModifier::D3DIMSoultreeModifier(int flags)
    : GraphicsTest(flags)
{
    objectCount = 0;
    modifiedObjects = 0;
    onFirstModifierList = 1;
}

D3DIMSoultreeModifier::~D3DIMSoultreeModifier()
{
    DetachFromAll();
}

GameObject* D3DIMSoultreeModifier::SetRenderContext(RenderTarget* context)
{
    return GameObject::SetRenderContext(context);
}

void D3DIMSoultreeModifier::AddObject(D3DIMSoultreeObject* object)
{
    D3DIMSoultreeObject** objects =
        (D3DIMSoultreeObject**)DebugMalloc(objectCount * 4 + 4, __FILE__, 26);
    for (int i = 0; i < objectCount; i++)
        objects[i] = modifiedObjects[i];
    objects[objectCount] = object;
    objectCount++;
    DebugFree(modifiedObjects, __FILE__, 33);
    modifiedObjects = objects;
}

void D3DIMSoultreeModifier::RemoveObject(D3DIMSoultreeObject* object)
{
    D3DIMSoultreeObject** objects;
    if (objectCount > 1)
        objects = (D3DIMSoultreeObject**)DebugMalloc(objectCount * 4 + 4, __FILE__, 41);
    else
        objects = 0;
    int n = 0;
    for (int i = 0; i < objectCount; i++) {
        if (modifiedObjects[i] != object)
            objects[n++] = modifiedObjects[i];
    }
    DebugFree(modifiedObjects, __FILE__, 53);
    modifiedObjects = objects;
    objectCount--;
}

void D3DIMSoultreeModifier::DetachFromAll()
{
    if (objectCount) {
        D3DIMSoultreeObject** objects =
            (D3DIMSoultreeObject**)DebugMalloc(objectCount * 4, __FILE__, 64);
        for (int i = 0; i < objectCount; i++)
            objects[i] = modifiedObjects[i];
        int count = objectCount;
        for (int j = 0; j < count; j++) {
            if (onFirstModifierList)
                objects[j]->RemoveModifier(this);
            else
                objects[j]->RemoveSecondModifier(this);
        }
        DebugFree(objects, __FILE__, 80);
    }
}
