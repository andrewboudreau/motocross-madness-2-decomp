// Motnctrl.h
//
// The motion cache: the characters' motions, read once from their .mot and
// .vue files and shared.
#ifndef MOTNCTRL_H
#define MOTNCTRL_H

#include "Math3D.h"
#include "D3DIMSoultreeCharacter.h"
#include "MotionPose.h"

// The archive stream, and the section and key reader.
#include "FileStream.h"
extern ResourceManager* g_ResourceManager;
#include "Parameterblocks.h"

#include "Motion.h"

// The motion cache; the game has one.
class MotionManager {
public:
    MotionManager();
    void Release(Motion* motion);
    Motion* Load(Character* character, const char* section);
    int LoadMot(Character* character, const char* path, Motion* motion);
    int LoadVue(Character* character, const char* path, Motion* motion);
    Motion* Find(const char* name, int unused);
    int count;                   // entries in motions
    int totalBytes;              // Load adds sizeof(Motion)
    int field_0x08;              // zeroed by the constructor
    int field_0x0c;              // zeroed by the constructor
    int keepLoaded;              // Release never frees a motion while set
    Motion** motions;            // count entries
};

void FreeMotion(Motion* motion);

#endif
