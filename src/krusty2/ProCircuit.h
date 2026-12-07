// ProCircuit.cpp (D:\aardvark\VC\krusty2\ProCircuit.cpp): the pro circuit
// career at TrackGame+0x3444. No RTTI names the object; its size (0x12e5
// bytes, ProCircuitProcs.cpp allocates it at 0x004d50ed) and the odd
// offsets of every member after the first 0x465 bytes show a
// byte-packed layout. The first 0x1225 bytes are the saved career (0x004d4100
// reads them, 0x004d4150 writes them); the rest come from PCTables.pb,
// PCSched.pb and ui\PCNames.txt. Names are provisional.
#ifndef PRO_CIRCUIT_H
#define PRO_CIRCUIT_H

class ParameterBlock;

#pragma pack(push, 1)

// Six counters a racer record keeps twice (both cleared by 0x004d3b00).
// ProCircuitProcs.cpp shows them in the standings (LstRank, LstPoints,
// LstWinnings = purse + stunts, LstExpenses = repairs + medical + fees) and
// the status page (TxtRepairs, TxtMedical); the race payout (0x004d8c40)
// fills the race block and adds it into the totals.
struct ProCircuitStats {
    int points;                               // points (LstPoints, "Points")
    int purseWinnings;                        // share of the purse by finishing position
    int repairCost;                           // TxtRepairs
    int medicalCost;                          // TxtMedical
    int rank;                                 // standing by points (LstRank, "%d / %d" of racerCount)
    int stuntWinnings;                        // stunts * 400, capped by stuntCapPct of the purse
};

// One racer of the career (0x140 bytes; record 0 is the player).
struct ProCircuitRacer {
    ProCircuitStats raceStats;         // the last race
    ProCircuitStats totalStats;        // career totals; rank compared with 1 and 3 when a series ends
    int money;                                // money (starts at StartingCapital)
    int debts;                                // the "Debts" row (string 0x1453) of the advertising offer (0x004d9860); repaid with 10% at the series end
    char bikeModel[0x40];                     // bike model name
    char bikeName[0x40];                      // bike name
    char riderModel[0x40];                    // rider model name
    char racerName[0x20];                     // racer name
    char bikeDisplayName[0x20];               // bike display name
    int engineSize;                           // engine size
    int fourStroke;                           // the bike's fourStroke ("BikeFourStroke_%02d")
};

// One PCSched.pb track (12 bytes; strings are DebugMalloc'd).
struct ProCircuitTrack {
    char* trackKey;                           // the "Track_%d" value
    char* displayName;                        // its display name
    char* keyCopy;                            // a copy of trackKey
};

// One PCSched.pb section (16 bytes). ProCircuit.cpp fills Baja (1),
// Nationals (2), Supercross (3) and Enduro (5).
struct ProCircuitSchedule {
    ProCircuitTrack* tracks;           // tracks
    int trackCount;                           // "NumberOfTracks"
    int bonusTrack;                           // "BonusTrack"
    int laps;                                 // "Laps"
};

class ProCircuit {
public:
    ProCircuit();             // reads PCTables.pb, PCNames.txt and PCSched.pb
    ~ProCircuit();
    void FreeSchedule(ProCircuitSchedule* schedule); // frees a schedule
    // Starts a career for `name` with `count` racers.
    void StartCareer(const char* name, int level, int classRule, int count);
    int LoadSaved(const char* path); // loads the saved part
    int Save(const char* path); // saves it
    int AdvanceAfterRace();              // advances after a race
    // Reads the selected PCSched.pb section into `schedule`.
    int ReadSchedule(ParameterBlock* block, ProCircuitSchedule* schedule,
                              const char* directory);
    void PickComputerRacers();             // picks the computer racers

    char careerName[0x40];                    // career name
    int series;                               // series (1 Baja, 2 Nationals, 3 Supercross, 5 Enduro)
    int raceIndex;                            // race in the series
    int maxAvailability;                      // highest "Availability" the racers may use
    int bikeClassRule;                        // bike class rule (1..3)
    int difficulty;                           // StartCareer argument 2 (PCNewDlg "RadLODEasy"); copied to TrackGameMode+0x94
    char messageText[0x400];                  // message text
    int feesPaid;                             // entry fees paid (TxtFees; the race payout adds each fee)
    int riderRow;                             // chosen rider row (ProCircuitProcs.cpp)
    int bikeRow;                              // chosen bike row
    int racerCount;                           // racer count
    unsigned char careerFlags;                // flags
    ProCircuitRacer racers[11];        // record 0 is the player
    int startingCapital;                      // "StartingCapital"
    int entryFees[6];                         // entry fees by series ("BajaFee" is [1])
    float purseMultiplier;                    // "PurseMultiplier"
    float repairCapPct;                       // "RepairCapPct"
    float medicalCapPct;                      // "MedicalCapPct"
    float stuntCapPct;                        // "StuntCapPct"
    float placePct[11];                       // "%d_PlacePct"
    char** racerNames;                        // racer names (ui\PCNames.txt)
    int racerNameCount;                       // their count
    ProCircuitSchedule schedules[6];   // by series
};

#pragma pack(pop)

#endif
