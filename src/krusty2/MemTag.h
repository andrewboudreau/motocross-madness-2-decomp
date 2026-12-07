// MemTag.h
//
// The allocation-category tracker. Code brackets its allocations with Push
// and Pop, and the debug allocators charge each allocation to the current
// category.
#pragma once

class MemTagStack {
public:
    MemTagStack();                  // one category, "Unclaimed"
    ~MemTagStack();                 // frees the arrays, clears g_MemTagStack
    int Push(const char* tag);      // returns the previous category
    void Pop(int previous);
    void CopyCurrentName(char* name);       // copies the current category name
    void ReportTotals(const char* tag);  // TrackGame's OnControlPress passes "In Game"
    void AddDirectXBytes(int bytes);        // adds to the current "in DirectX" count
    void SubtractDirectXBytes(int bytes);        // subtracts from the current "in DirectX" count
    int FindOrAddTag(const char* tag);   // index of `tag`, added when new
    int GetBytes(const char* tag);   // bytes of `tag` (0 when unknown)

    int count;                      // categories
    char (*names)[0x80];            // category names
    int* ours;                      // bytes allocated through the tracker
    int* directx;                   // Game's RenderFrame prints these as "in DirectX"
    int current;                    // current category
    int field_0x14;                 // 0 (constructor)
    int field_0x18;                 // -1 (constructor)
};

extern MemTagStack* g_MemTagStack;
