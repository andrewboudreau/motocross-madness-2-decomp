// EventManager.h
//
// The event manager: it loads an event, decides when the race is over, ranks
// the racers and keeps their results through a series, plays the podium
// scene and takes the game back to the menus.
#ifndef EVENT_MANAGER_H
#define EVENT_MANAGER_H

#include "GameObject.h"
#include "MatrixUtil.h"
#include "RaceView.h"

class ArcadeObject;
class TextQueueOverlay;
struct TrackGameViewOwner;
class BikeRace;

class Camera;

// A racer and its race time, sorted with CompareRankings.
struct RacerTimeRank {
    KrustyBike* racer;
    float value;
};

// A racer and its score, sorted with CompareScoresDescending (higher score
// first).
struct RacerScoreRank {
    float value;
    KrustyBike* racer;
};
int CompareScoresDescending(const void* a, const void* b); // TrackOverlay.cpp

// A racer's place in the series standings, sorted with CompareStandings.
struct RacerStanding {
    int points;                                    // the racer's championship points
    float field_0x04;
    float field_0x08;
    KrustyBike* racer;                      // the rider's name breaks the last tie
};

// qsort order for the standings: more points first, then the lower
// field_0x04 and field_0x08, then the rider's name.
int CompareStandings(const void* a, const void* b);

// qsort order for the race rankings: the shorter time first, then more laps,
// more gates passed and the shorter distance to the next gate.
int CompareRankings(const void* a, const void* b);

// The load progress callback LoadEvent gives the race-mode object.
void LoadProgressCallback(int* step);

// qsort order for unsigned values.
int CompareUnsigned(const void* a, const void* b);

// The podium characters.
#include "D3DIMSoultreeCharacter.h"

// NetProcs.cpp: deletes the network interface and goes back to one player
// with no network racers. Tick calls it once endNetworkGamePending is set.
void EndNetworkGame();

// One racer's results; EventManager keeps one per racer.
struct RacerResult {
    RacerResult();                           // calls Reset
    void Reset();                  // an empty entry in position 1

    // Copies the racer's id, name and results. A racer out of the race gets
    // position 99 and nothing else.
    void CopyFromRacer(KrustyBike* racer);

    int playerId;                                  // the racer's network player id
    int position;                                  // finishing position (99 when out of the race)
    float fastestLap;                              // ZoneReport's "FastestLap"; TrackRecord.cpp reads it as a float
    int largestStuntPoints;                        // ZoneReport's "LargestSingleStuntPoints"
    float totalTrickTime;
    float totalRunningTime;                        // ZoneReport's "TotalrunningTime"
    float bestTagRun;
    float totalTagRun;
    int finished;                                  // the racer has finished; always 1 in stunt and tag events
    int outOfRace;
    int points;                                    // championship points (AddChampionshipPoints)
    float score;
    unsigned char aiIndex;                    // the racer's loaderKind; RemovePlayer counts a nonzero one as a network AI racer
    unsigned char field_0x31[0x34 - 0x31];
    float repairDamage;                       // PayOutRace charges it times 500 as repairs
    float injuryDamage;                       // charged times 250 as medical costs
    float stuntEarnings;                      // paid times 400 as stunt winnings
    char name[16];                                 // the rider's name, at most 15 characters
};

// One record per AI racer, kept through a tournament series and reused while
// racesRun is nonzero. BikeRace::CreateRacers reads and fills them.
struct EventAiRacerRecord {
    char riderTexture[0x40];                  // rider texture name
    char bikeTexture[0x40];                   // bike texture name
    char bikeModelPath[0x40];                 // bike model path
    int engineSize;                           // engine size
    int fourStroke;                           // four-stroke flag (KrustyUI "BikeFourStroke_%02d")
    float skill;                              // skill
};

// Runs an event: loads it, watches for the end of the race, ranks the racers
// and keeps their results through a series, waits for the network players,
// plays the podium scene and goes back to the menus. TrackGame owns it.
class EventManager : public GameObject {
public:
    explicit EventManager(int flags);
    virtual ~EventManager();
    virtual GameObject* SetRenderContext(RenderTarget* context);
    virtual int Tick(float frameTime);                     // per-frame update
    // While the podium blocks the UI, Escape, Return or Space on the keyboard
    // or any joystick button ends it.
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    // Network messages: the type, data, sender, receiver and flags of each
    // message the network interface dispatches through the game.
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);

    // The first race-mode object present, its race view and its text queue.
    TrackGameViewOwner* FindRaceMode();
    BikeRace* FindRaceView();
    TextQueueOverlay* FindTextQueue();
    // Enables all three; the loading dialog calls it as it closes.
    void EnableRaceObjects();
    int HasRaceMode();                   // whether any mode is present
    void ResetEntries();                  // resets the entries
    // Once every remote racer is ready, ends the network wait.
    void WaitForRemoteRacers(float frameTime);
    // Adds the championship points for `racer`'s position.
    void AddChampionshipPoints(KrustyBike* racer, int* points);
    // Starts the end-of-race block (or finishes at once), and
    // once it has run its course clears it and moves to the results.
    void EndRace();
    void CloseRace(int mode);
    // Creates the podium camera and up to three characters from
    // "%s\\Winner.mcf" with "Podium3/4/5_%02d" motions (and "CrowdLoop.wav");
    // nonzero when Tick should run that scene.
    int CreatePodiumScene();
    void LeaveRaceForMenu(int menu);
    void RankRacers();
    void CheckRaceOver(float frameTime);
    void SendRacerResults();
    int LoadEvent();
    void RemovePlayer(int player);
    // Removes every Vegetation in the rectangle from the
    // collision quadtree (up to 1000).
    void RemoveVegetationInRect(float x0, float z0, float x1, float z1);
    // Disables every CollisionObject in the rectangle of the collision
    // quadtree.
    void DisableCollisionObjectsInRect(float x0, float z0, float x1, float z1);

    // Passed to NetworkInterface's StartKeepAlive. Its keep-alive thread drops
    // a player not heard from for keepAliveTimeout seconds and sends a
    // keep-alive (message 0x4b) every keepAliveInterval seconds.
    float keepAliveTimeout;                        // the "KeepAliveTimeout" registry value, 20 by default
    float keepAliveInterval;                       // 1.0
    int waitingForRacers;                          // WaitForRemoteRacers runs each frame (set once the keep-alive starts)
    int keepAliveStarted;                          // NetworkInterface StartKeepAlive was called
    int endNetworkGamePending;                     // Tick calls EndNetworkGame once
    int anyRacerFinished;                          // a racer has finished (CheckRaceOver)
    int allRacersFinished;                         // every racer has finished or is out of the race
    unsigned char racesRun;                        // RankRacers counts tournament races; dialogs show it as "%d/%d"
    int resultCount;                               // entries filled by RankRacers
    RacerResult results[11];                 // one per racer, copied by RankRacers
    float endTimer;                                // seconds since a racer finished; the "End Timer" debug row (TrackOverlay.cpp)
    Vector3 podiumPosition;                        // where CreatePodiumScene places the podium; characters stand at offsets from it
    ArcadeObject* podiumObject;                     // the podium
    Camera* podiumCamera;                           // a PCCamera
    Vector3 podiumFocus;                           // podiumPosition + (0, 6, 0), or + (0, 6, -6) in the other layout; the podium camera looks at it
    Vector3 podiumCameraPosition;                           // where the podium camera is
    Vector3 podiumCameraTarget;                           // its look target
    unsigned char field_0x3fc[0x414 - 0x3fc];
    Vector3 podiumPanSpeed;                           // pan speed (per 7 seconds)
    int podiumCharacterCount;                      // resultCount, at most 3
    D3DIMSoultreeCharacter* podiumCharacters[3];
    Motion* podiumMotions[3];                      // "Podium3/4/5_%02d", one per character
    int field_0x43c;
    int resumeArmed;                               // armed by OnControlPress, consumed by OnControlRelease
    EventAiRacerRecord aiRacers[11];              // one per racer slot, as results
};

#endif
