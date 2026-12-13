// gameobj.cpp
//
// GameObject, the node of the tree of everything the game updates and
// draws, and the iterator over that tree.
#include "GameObject.h"
#include "GameObjectIterator.h"
#include "DebugAlloc.h"
#include "MemTag.h"
#include "PCVideoCard.h"
#include "RenderTarget.h"

#include <stdio.h>
#include <string.h>
#include <typeinfo.h>

// Every active iterator increments this count, and exhaustion/Stop
// decrements it; mutation methods test it before work.
int g_ActiveGameObjectIterators;

// Child walks visit firstChild then each sibling's nextSibling;
// pendingRelease skips a child.

// A fresh object is unlinked, gets an empty name string, and
// then appends its own class name to it.
GameObject::GameObject(int flags)
{
    field_0x24 = 0xFF;
    prevSibling = NULL;
    nextSibling = NULL;
    firstChild = NULL;
    renderContext = NULL;
    parent = NULL;
    isEnabled = flags;
    receivesNetworkMessages = flags;
    isPaused = 0;
    pendingRelease = 0;
    ownFlags = 0;
    childFlags = 0;
    classNames = static_cast<char*>(DebugMalloc(1, __FILE__, 31));
    classNames[0] = 0;
    AppendClassName(this);
}

GameObject::~GameObject()
{
    if (classNames)
        DebugFree(classNames, __FILE__, 40);
}

// Calls Disable on every descendant not pending release whose name
// list or RTTI class name starts with or contains "<name>,".
void GameObject::DisableByClassName(const char* name)
{
    char className[128];
    char pattern[128];
    GameObject* child = firstChild;
    sprintf(pattern, "%s,", name);
    int length = strlen(pattern) - 1;
    for (; child; child = child->nextSibling) {
        if (child->pendingRelease)
            continue;
        if (strstr(child->classNames, pattern)) {
            child->Disable();
        } else {
            strcpy(className, typeid(*child).name());
            if (strlen(className) > 6 && !strncmp(className + 6, pattern, length) &&
                strstr(className, "class ") == className)
                child->Disable();
            if (!strncmp(className, pattern, length))
                child->Disable();
        }
        child->DisableByClassName(name);
    }
}

// The same walk calling Enable.
void GameObject::EnableByClassName(const char* name)
{
    char className[128];
    char pattern[128];
    GameObject* child = firstChild;
    sprintf(pattern, "%s,", name);
    int length = strlen(pattern) - 1;
    for (; child; child = child->nextSibling) {
        if (child->pendingRelease)
            continue;
        if (strstr(child->classNames, pattern)) {
            child->Enable();
        } else {
            strcpy(className, typeid(*child).name());
            if (strlen(className) > 6 && !strncmp(className + 6, pattern, length) &&
                strstr(className, "class ") == className)
                child->Enable();
            if (!strncmp(className, pattern, length))
                child->Enable();
        }
        child->EnableByClassName(name);
    }
}

void GameObject::OnDisable()
{
    for (GameObject* child = firstChild; child; child = child->nextSibling) {
        if (!child->pendingRelease)
            child->OnDisable();
    }
}

void GameObject::OnEnable()
{
    for (GameObject* child = firstChild; child; child = child->nextSibling) {
        if (child->isEnabled && !child->pendingRelease)
            child->OnEnable();
    }
}

// Clears both enable flags, then calls OnDisable.
void GameObject::Disable()
{
    isEnabled = 0;
    receivesNetworkMessages = 0;
    OnDisable();
}

// Sets both enable flags, then calls OnEnable.
void GameObject::Enable()
{
    isEnabled = 1;
    receivesNetworkMessages = 1;
    OnEnable();
}

void GameObject::AddFlags(unsigned int flags)
{
    GameObject* object = this;
    unsigned int combined = object->childFlags |= flags;
    while (object->parent) {
        unsigned int own = object->ownFlags;
        object = object->parent;
        combined = object->childFlags |= own | combined;
    }
}

unsigned int GameObject::RecomputeFlags()
{
    unsigned int flags = 0;
    for (GameObject* child = firstChild; child; child = child->nextSibling)
        flags |= child->RecomputeFlags();
    childFlags = flags;
    return ownFlags | flags;
}

// Appends `object` (and its later siblings) after this object's
// last sibling, under the same parent; returns `object`.
int GameObject::AppendSibling(GameObject* object, int value)
{
    if (g_ActiveGameObjectIterators)
        return 0;
    if (object) {
        GameObject* last = this;
        while (last->nextSibling)
            last = last->nextSibling;
        last->nextSibling = object;
        object->prevSibling = last;
        for (GameObject* sibling = object; sibling; sibling = sibling->nextSibling)
            sibling->parent = parent;
        object->ownFlags = value;
        object->AddFlags(object->childFlags);
    }
    return (int)object;
}

// Appends `child` (and its later siblings) to the children;
// returns `child`.
int GameObject::AppendChild(GameObject* child, int value)
{
    if (g_ActiveGameObjectIterators)
        return 0;
    if (child) {
        if (!firstChild) {
            firstChild = child;
            child->prevSibling = NULL;
        } else {
            GameObject* last = firstChild;
            while (last->nextSibling)
                last = last->nextSibling;
            last->nextSibling = child;
            child->prevSibling = last;
        }
        for (GameObject* sibling = child; sibling; sibling = sibling->nextSibling)
            sibling->parent = this;
        child->ownFlags = value;
        child->AddFlags(child->childFlags);
    }
    return (int)child;
}

int GameObject::Unlink()
{
    if (g_ActiveGameObjectIterators)
        return 0;
    if (prevSibling)
        prevSibling->nextSibling = nextSibling;
    if (nextSibling)
        nextSibling->prevSibling = prevSibling;
    if (parent && parent->firstChild == this)
        parent->firstChild = nextSibling;
    GameObject* root = this;
    while (root->parent)
        root = root->parent;
    root->RecomputeFlags();
    parent = NULL;
    nextSibling = NULL;
    prevSibling = NULL;
    return 1;
}

// Unlinks this object and inserts it before `next`.
int GameObject::InsertBefore(GameObject* next, int value)
{
    if (g_ActiveGameObjectIterators)
        return 0;
    Unlink();
    prevSibling = next->prevSibling;
    nextSibling = next;
    if (prevSibling)
        prevSibling->nextSibling = this;
    nextSibling->prevSibling = this;
    if (next->parent && next->parent->firstChild == next)
        next->parent->firstChild = this;
    ownFlags = value;
    AddFlags(childFlags);
    return 1;
}

// Visits every child, then sets bit 3 on itself.
void GameObject::MarkPendingRelease()
{
    for (GameObject* child = firstChild; child; child = child->nextSibling)
        child->MarkPendingRelease();
    pendingRelease = 1;
}

GameObject* GameObject::SetRenderContext(RenderTarget* context)
{
    renderContext = context;
    return this;
}

int GameObject::PrepareGeometry()
{
    if (childFlags & 0x1000) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->pendingRelease)
                child->PrepareGeometry();
        }
    }
    return 1;
}

int GameObject::RenderPre3D()
{
    if (childFlags & 0x04) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->pendingRelease)
                child->RenderPre3D();
        }
    }
    return 1;
}

// Stops at the first child that returns 0.
int GameObject::Render3D()
{
    if (childFlags & 0x08) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->pendingRelease) {
                if (!child->Render3D())
                    return 0;
            }
        }
    }
    return 1;
}

int GameObject::RenderPost3D()
{
    if (childFlags & 0x10) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->pendingRelease)
                child->RenderPost3D();
        }
    }
    return 1;
}

int GameObject::Tick(float frameTime)
{
    if (childFlags & 0x02) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->isPaused && !child->pendingRelease) {
                child->Tick(frameTime);
                RenderTarget* target = static_cast<RenderTarget*>(renderContext);
                if (target) {
                    PCVideoCard* display = target->targetDisplay;
                    if (display->lastFlipFailed)
                        display->RetryFlip(0);
                }
            }
        }
    }
    return 1;
}

int GameObject::PreTick(int value)
{
    if (childFlags & 0x01) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->isPaused && !child->pendingRelease)
                child->PreTick(value);
        }
    }
    return 1;
}

// Stores the argument's low bit in bit 2, then propagates.
int GameObject::SetPaused(int value)
{
    isPaused = value;
    if (childFlags & 0x20) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->pendingRelease)
                child->SetPaused(value);
        }
    }
    return 1;
}

int GameObject::OnActivate()
{
    if (childFlags & 0x80) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (!child->pendingRelease)
                child->OnActivate();
        }
    }
    return 1;
}

int GameObject::OnDeactivate()
{
    if (childFlags & 0x40) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (!child->pendingRelease)
                child->OnDeactivate();
        }
    }
    return 1;
}

// Returns 1 at the first child that returns nonzero.
int GameObject::OnInputEvent(int value)
{
    if (childFlags & 0x100) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->pendingRelease) {
                if (child->OnInputEvent(value))
                    return 1;
            }
        }
    }
    return 0;
}

int GameObject::OnControlRelease(ControlEvent* event, InputButtonState* entry)
{
    if (childFlags & 0x200) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->pendingRelease) {
                if (child->OnControlRelease(event, entry))
                    return 1;
            }
        }
    }
    return 0;
}

int GameObject::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (childFlags & 0x400) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->isEnabled && !child->pendingRelease) {
                if (child->OnControlPress(event, entry))
                    return 1;
            }
        }
    }
    return 0;
}

// Gated by flag 0x800 and child bit 1 (not bit 0).
int GameObject::OnNetworkMessage(int type, void* data, int from, int to, int flags)
{
    if (childFlags & 0x800) {
        for (GameObject* child = firstChild; child; child = child->nextSibling) {
            if (child->receivesNetworkMessages && !child->pendingRelease) {
                if (child->OnNetworkMessage(type, data, from, to, flags))
                    return 1;
            }
        }
    }
    return 0;
}

// Recurses to the last sibling first, detaches each object from
// its predecessor, then releases it.
int GameObject::ReleaseSiblings()
{
    if (g_ActiveGameObjectIterators)
        return 0;
    if (nextSibling)
        nextSibling->ReleaseSiblings();
    if (prevSibling)
        prevSibling->nextSibling = NULL;
    nextSibling = NULL;
    return Release();
}

// Refuses while the global is set; otherwise lets the first child
// run ReleaseSiblings, unlinks this object from its siblings and parent,
// then releases the reference.
int GameObject::Release()
{
    if (g_ActiveGameObjectIterators)
        return 0;
    if (firstChild)
        firstChild->ReleaseSiblings();
    if (prevSibling)
        prevSibling->nextSibling = nextSibling;
    if (nextSibling)
        nextSibling->prevSibling = prevSibling;
    if (parent && parent->firstChild == this)
        parent->firstChild = nextSibling;
    return BaseObject::Release();
}

// Hands the value to every child, then stores it in renderContext.
int GameObject::AttachRenderContext(RenderTarget* context)
{
    GameObject* child = firstChild;
    while (child) {
        GameObject* next = child->nextSibling;
        if (!child->pendingRelease)
            child->AttachRenderContext(context);
        child = next;
    }
    renderContext = context;
    return 1;
}

// Finds an object whose name list or RTTI class name matches
// "<name>," (any object when `name` is 0). Modes: 0 the children, 1 all
// descendants (depth first), 2 the other siblings, 3 the parent, 4 the
// ancestors.
GameObject* GameObject::FindByClassName(int mode, const char* name)
{
    char className[128];
    char pattern[128];
    int length = 0;
    if (name) {
        sprintf(pattern, "%s,", name);
        length = strlen(pattern) - 1;
    }
    GameObject* object;
    switch (mode) {
    case 0:
    case 1:
        object = firstChild;
        break;
    case 2:
        object = prevSibling;
        if (object) {
            while (object->prevSibling)
                object = object->prevSibling;
        } else {
            object = nextSibling;
        }
        break;
    case 3:
    case 4:
        object = parent;
        break;
    default:
        return NULL;
    }
    while (object) {
        if (!name)
            return object;
        if (strstr(object->classNames, pattern))
            return object;
        strcpy(className, typeid(*object).name());
        if (strlen(className) > 6 && !strncmp(className + 6, pattern, length) &&
            strstr(className, "class ") == className)
            return object;
        if (!strncmp(className, pattern, length))
            return object;
        switch (mode) {
        case 0:
            object = object->nextSibling;
            break;
        case 1: {
            GameObject* found = object->FindByClassName(1, name);
            if (found)
                return found;
            object = object->nextSibling;
            break;
        }
        case 2:
            object = object->nextSibling;
            if (object == this)
                object = object->nextSibling;
            break;
        case 3:
            return NULL;
        case 4:
            object = object->parent;
            break;
        }
    }
    return NULL;
}

GameObjectIterator::GameObjectIterator(GameObject* root, int mode, const char* filter)
{
    rootObject = root;
    walkMode = mode;
    if (filter) {
        sprintf(filterText, "%s,", filter);
        filterLength = strlen(filterText) - 1;
    } else {
        filterText[0] = 0;
        filterLength = 0;
    }
    switch (walkMode) {
    case 0:
    case 1:
        currentObject = rootObject->firstChild;
        break;
    case 2:
        if (rootObject->prevSibling) {
            currentObject = rootObject->prevSibling;
            while (currentObject->prevSibling)
                currentObject = currentObject->prevSibling;
        } else {
            currentObject = rootObject->nextSibling;
        }
        break;
    case 3:
    case 4:
        currentObject = rootObject->parent;
        break;
    }
    g_ActiveGameObjectIterators++;
    exhausted = 0;
}

void GameObjectIterator::Stop()
{
    if (!exhausted)
        g_ActiveGameObjectIterators--;
    currentObject = NULL;
}

GameObjectIterator::~GameObjectIterator()
{
    Stop();
}

// The next match, or 0 (releasing the global) once the walk
// runs out.
GameObject* GameObjectIterator::Next()
{
    char className[128];
    if (!currentObject)
        return NULL;
    GameObject* found;
    do {
        if (filterText[0]) {
            if (strstr(currentObject->classNames, filterText)) {
                found = currentObject;
            } else {
                strcpy(className, typeid(*currentObject).name());
                if (strlen(className) > 6 && !strncmp(className + 6, filterText, filterLength) &&
                    strstr(className, "class ") == className)
                    found = currentObject;
                if (!strncmp(className, filterText, filterLength))
                    found = currentObject;
                else
                    found = NULL;
            }
        } else {
            found = currentObject;
        }
        switch (walkMode) {
        case 0:
            currentObject = currentObject->nextSibling;
            break;
        case 1:
            if (currentObject->firstChild) {
                currentObject = currentObject->firstChild;
            } else if (currentObject->nextSibling) {
                currentObject = currentObject->nextSibling;
            } else if (currentObject == rootObject || currentObject->parent == rootObject) {
                currentObject = NULL;
            } else {
                for (currentObject = currentObject->parent; currentObject; currentObject = currentObject->parent) {
                    if (currentObject == rootObject) {
                        currentObject = NULL;
                        break;
                    }
                    if (currentObject->nextSibling) {
                        currentObject = currentObject->nextSibling;
                        break;
                    }
                }
            }
            break;
        case 2:
            currentObject = currentObject->nextSibling;
            if (currentObject == rootObject)
                currentObject = currentObject->nextSibling;
            break;
        case 3:
            currentObject = NULL;
            break;
        case 4:
            currentObject = currentObject->parent;
            break;
        }
    } while (!found && currentObject);
    if (!currentObject) {
        g_ActiveGameObjectIterators--;
        exhausted = 1;
    }
    return found;
}

// Unlike OnInputEvent, OnControlRelease and OnControlPress, not gated by
// childFlags.
int GameObject::OnChar(int character)
{
    for (GameObject* child = firstChild; child; child = child->nextSibling) {
        if (child->isEnabled && !child->pendingRelease) {
            if (child->OnChar(character))
                return 1;
        }
    }
    return 0;
}

// Like OnChar, not gated by childFlags.
int GameObject::OnKeyDown(int key)
{
    for (GameObject* child = firstChild; child; child = child->nextSibling) {
        if (child->isEnabled && !child->pendingRelease) {
            if (child->OnKeyDown(key))
                return 1;
        }
    }
    return 0;
}

void GameObject::ReleaseDetached()
{
    GameObject* child = firstChild;
    while (child) {
        if (child->pendingRelease) {
            int previous = g_MemTagStack->Push("UI");
            child->Unlink();
            GameObject* removed = child;
            child = child->nextSibling;
            removed->Release();
            g_MemTagStack->Pop(previous);
        } else {
            child->ReleaseDetached();
            child = child->nextSibling;
        }
    }
}

// Appends the RTTI name of `object`, without its "class " prefix,
// and a comma to classNames. The constructor passes `this`, so each
// constructor in a hierarchy contributes its own class name.
void GameObject::AppendClassName(GameObject* object)
{
    const char* name = typeid(*object).name();
    int length = strlen(name);
    if (strstr(name, "class ") == name) {
        length -= 6;
        name += 6;
    }
    classNames = static_cast<char*>(
        DebugRealloc(classNames, strlen(classNames) + length + 2, __FILE__, 1163));
    if (classNames) {
        strcat(classNames, name);
        strcat(classNames, ",");
    }
}

// Shared by many classes (identical-code folding).
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
int GameObject::Step(float)
{
    return 1;
}
