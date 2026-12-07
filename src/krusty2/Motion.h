// Motion.h
//
// One motion of the motion manager's cache (Motnctrl.cpp): an animation read
// from a .VUE or .MOT file, as frames of node poses.
#ifndef MOTION_H
#define MOTION_H

struct MotionPoseList;  // D3DIMSoultreeCharacter.h

// One motion: its name and file, its frames and how it plays.
//! codegen: a header of its own, free of Math3D.h's vector constants -> MOTNCTRL.md#motion-and-pose-records
struct Motion {
    char name[0x51];             // "Name" key of the MOTION section (at most 80 characters)
    char fileName[0x51];         // "VUE" key: the .VUE or .MOT file, relative to the content directory
    MotionPoseList* frames;      // frameCount frame records
    int frameCount;              // "FrameCount", clamped to the frames actually read
    int posesPerFrame;           // pose records per frame
    int looping;                 // "Looping"
    int fps;                     // "FPS" (default 15)
    float frameTime;             // 1 / fps
    float transitionTime;        // "TransitionTime" (default frameCount / fps / 4, at most 0.5)
    int sorted;                  // set once SortMotion has sorted every frame's poses
    int captured;                // set by CaptureMotion
    int refCount;                // Character::LoadMotions adds, MotionManager::Release drops
};

#endif
