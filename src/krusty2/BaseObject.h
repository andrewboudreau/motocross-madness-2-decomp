// BaseObject.h
//
// The reference-counted base of the game's objects: it starts with one
// reference and deletes itself when the last one is released.
#ifndef BASE_OBJECT_H
#define BASE_OBJECT_H

class BaseObject {
public:
    BaseObject();
    virtual ~BaseObject();

    virtual int AddRef();
    virtual int Release();
    virtual int GetRefCount();

protected:
    int refCount;
};

#endif
