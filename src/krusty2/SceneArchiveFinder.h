// SceneArchiveFinder.h
//
// The game's scene finder: it opens a track's scene archive, finds files in
// it, derives the scene's file names and reads the scene and waypoint race
// names. SceneManager.cpp defines it, the empty destructor among its
// methods.
#ifndef SCENE_ARCHIVE_FINDER_H
#define SCENE_ARCHIVE_FINDER_H

class FileStream;

class SceneArchiveFinder {
public:
    SceneArchiveFinder();
    ~SceneArchiveFinder();
    // Run a temporary Scene's CountObjects or CountTextures (the quarry
    // loader's estimates).
    int CountSceneObjects(int* count);
    int CountSceneTextures(unsigned long* counts, char* width, char* hasCube, int ecosystem);
    // Opens the scene archive `name` (default sceneFile).
    FileStream* OpenSceneArchive(const char* name);
    // Opens `name` from the archive in `stream` (racesnd.cpp
    // reads Audio.res samples through it); 0 when not found.
    int OpenArchiveFile(FileStream* stream, const char* name, const char* mode, int a);
    void SetSceneFileNames(const char* name); // derived file names
    void SetSceneDirectory(char* path);   // EventManager sets it when it loads a track
    void SelectScene(char* name, const char* kind, int value);
    // Writes the scene name for `sceneFile` into `name`.
    void ReadCurrentSceneName(char* name, char* scene, int value);
    // A track's display name (TrackRecord.cpp shows it). Clears *fileTime and
    // *fileSize when given; the archive's GetFileTimes fills them.
    void ReadSceneName(char* out, char* name, int index, const char* kind, int* fileTime, int* fileSize);

    FileStream* sceneArchive;       // open scene archive
    char sceneArchiveName[0x40];              // its name
    char sceneDirectory[0x104];               // scene directory (SetSceneDirectory)
    char waypointPath[0x104];                 // directory\waypoint file
    char sceneFile[0x40];                     // scene file name
    char estFile[0x40];                       // "%s.est"
    char trnFile[0x40];                       // "%s.trn"
    char cubeFile[0x40];  // the scene's "CubeFile" (Scene::ReadEnvironment); emptied by SetSceneFileNames
    char waypointFile[0x40];                  // "%s01.wpt"
    int sceneNamed;                           // 0 when SelectScene read "NO NAME"
    int waypointRaceCount;                    // SceneInfo "NumberOfWaypointRaces"
};

#endif
