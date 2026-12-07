// RaceSettings::raceMode (+0x00) and RaceSettings::eventType (+0x04). The
// fields stay int (RaceSettings.h is included almost everywhere); like
// DialogEventKind.h, only the units that spell the values include this file.
// The names are the reconstruction's (docs/NAMING.md).
#ifndef RACE_MODE_H
#define RACE_MODE_H

// RaceSettings::raceMode. Tier 1: SPEventDlg's and MPEventDlg's
// "RaceModeDropDown" rows (SPEventDlg::HandleEvent 0x0044d950,
// MPEventDlg::HandleEvent 0x004f6370) pair each value with a LANG.DLL string: 0x13f3 "Practice" 0,
// 0x13f4 "Single Event" 1, 0x13f5 "Tournament" 2 and 0x13f6 "Ghost Race" 4
// (single player only). No row carries 3.
enum RaceMode {
    kRaceModePractice = 0,
    kRaceModeSingleEvent = 1,
    kRaceModeTournament = 2,
    kRaceModeGhostRace = 4
};

// RaceSettings::eventType. Tier 1: the "EventTypeDropDown" rows of the same
// dialogs pair each value with a LANG.DLL string: 0x13ee "Stunt Event" 0,
// 0x13ed "Baja Race" 1, 0x13ef "Nationals Race" 2, 0x13f2 "Supercross Race"
// 3 and 0x13f0 "Enduro Race" 5. MainDlg's (0x0044b200) "ButStuntQuarry", "ButBaja",
// "ButNationals", "ButSupercross" and "ButEnduro" store the same values with
// the "Teraform\\Quarries", "Teraform\\Baja", "Teraform\\National",
// "Teraform\\SX" and "Teraform\\Enduro" directories. 4 is the Moto-Tag event
// (0x13f1 "Moto-Tag Event"): MPEventDlg shows "ChkTagBall" and
// "ChkStuntMode" for it, and KrustyBikeCamera::Tick (0x00497e20) takes the
// view of TrackGame's tag event object for it.
enum EventType {
    kEventStunt = 0,
    kEventBaja = 1,
    kEventNationals = 2,
    kEventSupercross = 3,
    kEventTag = 4,
    kEventEnduro = 5
};

#endif
