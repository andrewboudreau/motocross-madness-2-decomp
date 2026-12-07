// EArray.h
//
// A fixed-size array whose elements are numbered from a base index.
#ifndef E_ARRAY_H
#define E_ARRAY_H

#include "DebugAlloc.h"

// An array of count elements of T, from index m_base (0 to begin with). The
// font code keeps its font textures in one.
template <class T>
class EArray {
public:
    EArray(unsigned int count)
    {
        m_data = new(__FILE__, 53) T[count];
        m_base = 0;
        m_count = count;
    }

    ~EArray()
    {
        delete m_data;
        m_data = NULL;
    }

    // Element `index`, counted from m_base.
    //! codegen: the offset named -> TEXTSERVICE.md#textservicecpp
    T& operator[](unsigned int index)
    {
        unsigned int offset = index - m_base;
        return m_data[offset];
    }

    unsigned int Count()
    {
        return m_count;
    }

    T* m_data;
    unsigned int m_base;
    unsigned int m_count;
};

#endif
