// GameObjectIterator.h
//
// gameobj.cpp's iterator over the objects GameObject::FindByClassName
// searches (the same modes): those whose name list or RTTI class name
// matches "<filter>,", or every one for a null filter. While it runs it
// counts in g_ActiveGameObjectIterators, which blocks releases and relinking.
#ifndef GAME_OBJECT_ITERATOR_H
#define GAME_OBJECT_ITERATOR_H

#include "GameObject.h"

class GameObjectIterator {
public:
    GameObjectIterator(GameObject* root, int mode, const char* filter);
    ~GameObjectIterator();
    GameObject* Next();
    void Stop();                                         // stops early

private:
    GameObject* rootObject;    // root
    GameObject* currentObject; // current object, 0 when done
    int walkMode;              // mode (see GameObject::FindByClassName)
    char filterText[0x80];     // "<filter>,"
    int filterLength;          // compared length (the filter without the comma)
    int exhausted;             // set when the walk ran out (the global was released)
};

#endif
