// Stands in for Creative's EAX 1.0 SDK header (eax.h); not original source.
#pragma once

// EAX 1.0 listener reverb properties, named as in Creative's EAX 1.0 SDK
// header EAX.H, which is not shipped here; only the names and values are
// reproduced. The game reaches them through IKsPropertySet on the property
// set at 0x00556d20 ({4A4E6FC1-C341-11D1-B73A-444553540000}), which EAX.H
// calls DSPROPSETID_EAX_ReverbProperties.
//
// Evidence (tier 2): the names come from the EAX 1.0 header as recalled,
// not from a copy checked into the tree. Retail is consistent with them:
// PCSoundInterface::SetEAXEnvironment (0x004bed00) sets property 1 with a
// 4-byte value, SetEAXListenerParameters (0x004bed40) sets property 0 with
// 16 bytes (environment, volume, decay time, damping), and RaceSound's
// indoor setting (environment 9 with volume 0.361 and damping 0.332)
// matches EAX.H's EAX_PRESET_ARENA volume and damping.

// DSPROPERTY_EAX_REVERBPROPERTY: property ids of the listener set.
enum EaxReverbProperty {
    DSPROPERTY_EAX_ALL,         // all four values (EaxReverbProperties)
    DSPROPERTY_EAX_ENVIRONMENT, // standard environment number
    DSPROPERTY_EAX_VOLUME,      // loudness of the reverb
    DSPROPERTY_EAX_DECAYTIME,   // how long the reverb lasts
    DSPROPERTY_EAX_DAMPING      // how much faster the high frequencies decay
};

// The standard environments.
enum EaxEnvironment {
    EAX_ENVIRONMENT_GENERIC,
    EAX_ENVIRONMENT_PADDEDCELL,
    EAX_ENVIRONMENT_ROOM,
    EAX_ENVIRONMENT_BATHROOM,
    EAX_ENVIRONMENT_LIVINGROOM,
    EAX_ENVIRONMENT_STONEROOM,
    EAX_ENVIRONMENT_AUDITORIUM,
    EAX_ENVIRONMENT_CONCERTHALL,
    EAX_ENVIRONMENT_CAVE,
    EAX_ENVIRONMENT_ARENA,
    EAX_ENVIRONMENT_HANGAR,
    EAX_ENVIRONMENT_CARPETEDHALLWAY,
    EAX_ENVIRONMENT_HALLWAY,
    EAX_ENVIRONMENT_STONECORRIDOR,
    EAX_ENVIRONMENT_ALLEY,
    EAX_ENVIRONMENT_FOREST,
    EAX_ENVIRONMENT_CITY,
    EAX_ENVIRONMENT_MOUNTAINS,
    EAX_ENVIRONMENT_QUARRY,
    EAX_ENVIRONMENT_PLAIN,
    EAX_ENVIRONMENT_PARKINGLOT,
    EAX_ENVIRONMENT_SEWERPIPE,
    EAX_ENVIRONMENT_UNDERWATER,
    EAX_ENVIRONMENT_DRUGGED,
    EAX_ENVIRONMENT_DIZZY,
    EAX_ENVIRONMENT_PSYCHOTIC,
    EAX_ENVIRONMENT_COUNT
};
