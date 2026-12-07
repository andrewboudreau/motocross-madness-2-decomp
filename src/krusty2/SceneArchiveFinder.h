#ifndef SCENE_ARCHIVE_FINDER_H
#define SCENE_ARCHIVE_FINDER_H

class FileStream;

// Object at TrackGame+0x574, deleted by slot 15; named for its role. Its destructor
// is out-of-line and empty (the shared body 0x00464e90).
class SceneArchiveFinder {
public:
    SceneArchiveFinder();              // 0x004e99d0 (defined in SceneManager.cpp)
    ~SceneArchiveFinder();
    // 0x004e9a10 / 0x004e9ac0 (SceneManager.cpp): run a temporary Scene's
    // CountObjects / CountTextures (the quarry loader's estimates).
    int CountSceneObjects(int* count);
    int CountSceneTextures(unsigned long* counts, char* width, char* hasCube, int ecosystem);
    // Opens the scene archive `name` (default sceneFile).
    FileStream* OpenSceneArchive(const char* name);
    // Opens `name` from the archive in `stream` (racesnd.cpp
    // reads Audio.res samples through it); 0 when not found.
    int OpenArchiveFile(FileStream* stream, const char* name, const char* mode, int a);
    void SetSceneFileNames(const char* name); // derived file names
    void SetSceneDirectory(char* path);   // 0x004e9b80 (EventManager 0x0045cb70)
    void SelectScene(char* name, const char* kind, int value);
    // Writes the scene name for `sceneFile` into `name`.
    void ReadCurrentSceneName(char* name, char* scene, int value);
    // 0x004ea010 (TrackRecord.cpp 0x0051ffe0): a track's display name.
    // Clears *a and *b when given; the archive's 0x00461cb0 fills them.
    void ReadSceneName(char* out, char* name, int index, const char* kind, int* a, int* b);

    // Layout from the constructor's stores; array lengths are inferred
    // from the gaps between them (and the 0x103-byte copy into +0x44).
    FileStream* sceneArchive;       // open scene archive
    char sceneArchiveName[0x40];              // its name
    char sceneDirectory[0x104];               // scene directory (SetSceneDirectory)
    char waypointPath[0x104];                 // directory\waypoint file
    char sceneFile[0x40];                     // scene file name
    char estFile[0x40];                       // "%s.est"
    char trnFile[0x40];                       // "%s.trn"
    char cubeFile[0x40];  // the scene's "CubeFile" (SceneManager 0x004ebfc0); emptied by SetSceneFileNames
    char waypointFile[0x40];                  // "%s01.wpt"
    int sceneNamed;                           // 0 when SelectScene read "NO NAME"
    int waypointRaceCount;                    // SceneInfo "NumberOfWaypointRaces"
};

#endif
