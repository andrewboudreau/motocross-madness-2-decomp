// RaceMode.h
//
// The values of RaceSettings' raceMode and eventType, for the files that
// spell them; the fields themselves stay int.
#ifndef RACE_MODE_H
#define RACE_MODE_H

// RaceSettings::raceMode: the rows of SPEventDlg's and MPEventDlg's
// "RaceModeDropDown", with their LANG.DLL strings: 0x13f3 "Practice" 0,
// 0x13f4 "Single Event" 1, 0x13f5 "Tournament" 2 and 0x13f6 "Ghost Race" 4
// (single player only). No row carries 3.
enum RaceMode {
    kRaceModePractice = 0,
    kRaceModeSingleEvent = 1,
    kRaceModeTournament = 2,
    kRaceModeGhostRace = 4
};

// RaceSettings::eventType: the rows of the same dialogs' "EventTypeDropDown",
// with their LANG.DLL strings: 0x13ee "Stunt Event" 0, 0x13ed "Baja Race" 1,
// 0x13ef "Nationals Race" 2, 0x13f2 "Supercross Race" 3 and 0x13f0 "Enduro
// Race" 5. MainDlg's "ButStuntQuarry", "ButBaja", "ButNationals",
// "ButSupercross" and "ButEnduro" store the same values with the
// "Teraform\\Quarries", "Teraform\\Baja", "Teraform\\National",
// "Teraform\\SX" and "Teraform\\Enduro" directories. 4 is the Moto-Tag event
// (0x13f1 "Moto-Tag Event"): MPEventDlg shows "ChkTagBall" and
// "ChkStuntMode" for it, and KrustyBikeCamera::Tick takes the view of
// TrackGame's tag event object for it.
enum EventType {
    kEventStunt = 0,
    kEventBaja = 1,
    kEventNationals = 2,
    kEventSupercross = 3,
    kEventTag = 4,
    kEventEnduro = 5
};

#endif
