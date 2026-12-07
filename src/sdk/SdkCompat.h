// Stands in for the DirectX 7, DirectShow and Win32 SDK headers; not original source.
//
// SdkCompat.h -- the SDK names the game's units use that the other stand-ins
// do not hold, each with the SDK's spelling and value, grouped by the SDK
// header that defines it and in that header's order. The units cannot include
// the SDK headers themselves: VC98's are DirectX 5's (the names marked
// DirectX 6 or DirectX 7 are newer), and every declaration a header adds
// changes the unit's code (the declaration count is a compiler input,
// VC6_OPERAND_ORDER.md). So this header holds macros only, and a name the SDK
// declares as an enumerator is a macro here. D3DConstants.h, DIKeyCodes.h,
// DirectPlayMessages.h, EAXProperties.h and Guid.h keep the rest.
//
// The Win32 groups stand aside when their header has been included
// (<windows.h> includes them all), so include this header after <windows.h>.
#ifndef SDK_COMPAT_H
#define SDK_COMPAT_H

// windef.h
#ifndef _WINDEF_
#define MAX_PATH 260
#endif

// winnt.h
#ifndef _WINNT_
#define KEY_READ 0x20019
#define KEY_ALL_ACCESS 0xf003f
#define REG_SZ 1
#define REG_BINARY 3
#define REG_DWORD 4
#endif

// winbase.h
#ifndef _WINBASE_
#define INFINITE 0xFFFFFFFF
#define VER_PLATFORM_WIN32_NT 2
#endif

// winuser.h
#ifndef _WINUSER_
#define MB_OKCANCEL 0x00000001L
#define MB_ICONASTERISK 0x00000040L
#define MB_SYSTEMMODAL 0x00001000L
#define IDCANCEL 2
#endif
// winuser.h defines these two only for Windows 98 and NT 4 targets
// (_WIN32_WINDOWS above 0x0400 or _WIN32_WINNT from 0x0400), so they stand
// aside only where it has defined them.
#ifndef SPI_GETSHOWIMEUI
#define SPI_GETSHOWIMEUI 110
#define SPI_SETSHOWIMEUI 111
#endif

// winreg.h
#ifndef _WINREG_
#define HKEY_LOCAL_MACHINE ((void*)0x80000002)
#endif

// d3dtypes.h: D3DANTIALIASMODE.
#define D3DANTIALIAS_NONE            0
#define D3DANTIALIAS_SORTINDEPENDENT 2

// dinput.h. DIERR_INPUTLOST, DIERR_NOTACQUIRED and GET_DIDEVICE_SUBTYPE are
// in PCInputDevice.h.
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0700
#endif

#define DIEFF_OBJECTOFFSETS           0x00000002
#define DIEFF_POLAR                   0x00000020
#define DIEP_DIRECTION                0x00000040
#define DIEP_TYPESPECIFICPARAMS       0x00000100
#define DIEB_NOTRIGGER                0xFFFFFFFF
#define DIEGES_PLAYING                0x00000001

#define DIDEVTYPEMOUSE_FINGERSTICK    3
#define DIDEVTYPEMOUSE_TOUCHPAD       4
#define DIDEVTYPEMOUSE_TRACKBALL      5
#define DIDEVTYPEJOYSTICK_GAMEPAD     4
#define DIDEVTYPEJOYSTICK_RUDDER      5
#define DIDEVTYPEJOYSTICK_WHEEL       6
#define DIDEVTYPEJOYSTICK_HEADTRACKER 7
#define DIDC_FORCEFEEDBACK            0x00000100

#define DISFFC_RESET                  0x00000001
#define DISFFC_PAUSE                  0x00000004
#define DISFFC_CONTINUE               0x00000008

// Data offsets in DIMOUSESTATE and DIJOYSTATE, which the SDK spells with
// FIELD_OFFSET.
#define DIMOFS_BUTTON0                0x0c
#define DIMOFS_BUTTON1                0x0d
#define DIMOFS_BUTTON2                0x0e
#define DIMOFS_BUTTON3                0x0f
#define DIJOFS_X                      0x00
#define DIJOFS_Y                      0x04
#define DIJOFS_Z                      0x08
#define DIJOFS_RX                     0x0c
#define DIJOFS_RY                     0x10
#define DIJOFS_RZ                     0x14
#define DIJOFS_POV(n)                 (0x20 + (n) * 4)
#define DIJOFS_BUTTON(n)              (0x30 + (n))

#define DIENUM_STOP                   0
#define DIENUM_CONTINUE               1

#define DI_NOTATTACHED                1
#define DI_POLLEDDEVICE               2
#define DI_DOWNLOADSKIPPED            3
#define DI_EFFECTRESTARTED            4
#define DI_TRUNCATED                  8
#define DI_TRUNCATEDANDRESTARTED      12
#define DIERR_OLDDIRECTINPUTVERSION   ((long)0x8007047e)
#define DIERR_BETADIRECTINPUTVERSION  ((long)0x80070481)
#define DIERR_BADDRIVERVER            ((long)0x80070077)
#define DIERR_DEVICENOTREG            ((long)0x80040154)
#define DIERR_OBJECTNOTFOUND          ((long)0x80070002)
#define DIERR_INVALIDPARAM            ((long)0x80070057)
#define DIERR_NOINTERFACE             ((long)0x80004002)
#define DIERR_GENERIC                 ((long)0x80004005)
#define DIERR_OUTOFMEMORY             ((long)0x8007000e)
#define DIERR_UNSUPPORTED             ((long)0x80004001)
#define DIERR_NOTINITIALIZED          ((long)0x80070015)
#define DIERR_ALREADYINITIALIZED      ((long)0x800704df)
#define DIERR_NOAGGREGATION           ((long)0x80040110)
#define DIERR_OTHERAPPHASPRIO         ((long)0x80070005)
#define DIERR_ACQUIRED                ((long)0x800700aa)
#ifndef E_PENDING
#define E_PENDING                     ((long)0x8000000a)
#endif
#define DIERR_INSUFFICIENTPRIVS       ((long)0x80040200)
#define DIERR_DEVICEFULL              ((long)0x80040201)
#define DIERR_MOREDATA                ((long)0x80040202)
#define DIERR_NOTDOWNLOADED           ((long)0x80040203)
#define DIERR_HASEFFECTS              ((long)0x80040204)
#define DIERR_NOTEXCLUSIVEACQUIRED    ((long)0x80040205)
#define DIERR_INCOMPLETEEFFECT        ((long)0x80040206)
#define DIERR_NOTBUFFERED             ((long)0x80040207)
#define DIERR_EFFECTPLAYING           ((long)0x80040208)
#define DIERR_UNPLUGGED               ((long)0x80040209)
#define DIERR_REPORTFULL              ((long)0x8004020a)

// dsound.h
#define KSPROPERTY_SUPPORT_GET        0x00000001
#define KSPROPERTY_SUPPORT_SET        0x00000002

#define DSERR_ALLOCATED               0x8878000a

#define DSSCL_PRIORITY                0x00000002

#define DSBCAPS_PRIMARYBUFFER         0x00000001
#define DSBCAPS_STATIC                0x00000002
#define DSBCAPS_LOCHARDWARE           0x00000004
#define DSBCAPS_LOCSOFTWARE           0x00000008
#define DSBCAPS_CTRL3D                0x00000010
#define DSBCAPS_CTRLFREQUENCY         0x00000020
#define DSBCAPS_CTRLPAN               0x00000040
#define DSBCAPS_CTRLVOLUME            0x00000080
#define DSBCAPS_CTRLPOSITIONNOTIFY    0x00000100
#define DSBCAPS_GETCURRENTPOSITION2   0x00010000
#define DSBCAPS_MUTE3DATMAXDISTANCE   0x00020000
#define DSBCAPS_LOCDEFER              0x00040000  // DirectX 7

#define DSBPLAY_LOOPING               0x00000001
#define DSBPLAY_LOCHARDWARE           0x00000002  // DirectX 7
#define DSBPLAY_LOCSOFTWARE           0x00000004  // DirectX 7

#define DSBSTATUS_PLAYING             0x00000001
#define DSBSTATUS_BUFFERLOST          0x00000002

#define DS3DMODE_DISABLE              0x00000002

#define DS3D_DEFERRED                 0x00000001

// dplay.h. The system message types are in DirectPlayMessages.h.
#define DPSESSION_NEWPLAYERSDISABLED  0x00000001
#define DPSESSION_MIGRATEHOST         0x00000004
#define DPSESSION_KEEPALIVE           0x00000040
#define DPSESSION_CLIENTSERVER        0x00001000
#define DPSESSION_DIRECTPLAYPROTOCOL  0x00002000  // DirectX 6
#define DPSESSION_OPTIMIZELATENCY     0x00008000  // DirectX 6

#define DPESC_TIMEDOUT                0x00000001

#define DPENUMPLAYERS_REMOTE          0x00000010
#define DPPLAYER_SERVERPLAYER         0x00000100
#define DPGETCAPS_GUARANTEED          0x00000001
#define DPOPEN_JOIN                   0x00000001
#define DPOPEN_CREATE                 0x00000002
#define DPRECEIVE_ALL                 0x00000001
#define DPSEND_ASYNC                  0x00000200
#define DPSEND_NOSENDCOMPLETEMSG      0x00000400  // DirectX 6

#define DPPLAYERTYPE_PLAYER           0x00000001

#define DPERR_ALREADYINITIALIZED      0x88770005
#define DPERR_ACCESSDENIED            0x8877000a
#define DPERR_ACTIVEPLAYERS           0x88770014
#define DPERR_BUFFERTOOSMALL          0x8877001e
#define DPERR_CANTADDPLAYER           0x88770028
#define DPERR_CANTCREATEGROUP         0x88770032
#define DPERR_CANTCREATEPLAYER        0x8877003c
#define DPERR_CANTCREATESESSION       0x88770046
#define DPERR_CAPSNOTAVAILABLEYET     0x88770050
#define DPERR_EXCEPTION               0x8877005a
#define DPERR_GENERIC                 0x80004005
#define DPERR_INVALIDFLAGS            0x88770078
#define DPERR_INVALIDOBJECT           0x88770082
#define DPERR_INVALIDPARAM            0x80070057
#define DPERR_INVALIDPLAYER           0x88770096
#define DPERR_INVALIDGROUP            0x8877009b
#define DPERR_NOCAPS                  0x887700a0
#define DPERR_NOCONNECTION            0x887700aa
#define DPERR_NOMEMORY                0x8007000e
#define DPERR_OUTOFMEMORY             DPERR_NOMEMORY
#define DPERR_NOMESSAGES              0x887700be
#define DPERR_NONAMESERVERFOUND       0x887700c8
#define DPERR_NOPLAYERS               0x887700d2
#define DPERR_NOSESSIONS              0x887700dc
#define DPERR_PENDING                 0x8000000a
#define DPERR_SENDTOOBIG              0x887700e6
#define DPERR_TIMEOUT                 0x887700f0
#define DPERR_UNAVAILABLE             0x887700fa
#define DPERR_UNSUPPORTED             0x80004001
#define DPERR_BUSY                    0x8877010e
#define DPERR_USERCANCEL              0x88770118
#define DPERR_NOINTERFACE             0x80004002
#define DPERR_CANNOTCREATESERVER      0x88770122
#define DPERR_PLAYERLOST              0x8877012c
#define DPERR_SESSIONLOST             0x88770136
#define DPERR_UNINITIALIZED           0x88770140
#define DPERR_NONEWPLAYERS            0x8877014a
#define DPERR_INVALIDPASSWORD         0x88770154
#define DPERR_CONNECTING              0x8877015e
#define DPERR_CONNECTIONLOST          0x88770168  // DirectX 6
#define DPERR_UNKNOWNMESSAGE          0x88770172  // DirectX 6
#define DPERR_CANCELFAILED            0x8877017c  // DirectX 6
#define DPERR_INVALIDPRIORITY         0x88770186  // DirectX 6
#define DPERR_NOTHANDLED              0x88770190  // DirectX 6
#define DPERR_CANCELLED               0x8877019a  // DirectX 6
#define DPERR_ABORTED                 0x887701a4  // DirectX 6
#define DPERR_BUFFERTOOLARGE          0x887703e8
#define DPERR_CANTCREATEPROCESS       0x887703f2
#define DPERR_APPNOTSTARTED           0x887703fc
#define DPERR_INVALIDINTERFACE        0x88770406
#define DPERR_NOSERVICEPROVIDER       0x88770410
#define DPERR_UNKNOWNAPPLICATION      0x8877041a
#define DPERR_NOTLOBBIED              0x8877042e
#define DPERR_SERVICEPROVIDERLOADED   0x88770438
#define DPERR_ALREADYREGISTERED       0x88770442
#define DPERR_NOTREGISTERED           0x8877044c
#define DPERR_AUTHENTICATIONFAILED    0x887707d0
#define DPERR_CANTLOADSSPI            0x887707da
#define DPERR_ENCRYPTIONFAILED        0x887707e4
#define DPERR_SIGNFAILED              0x887707ee
#define DPERR_CANTLOADSECURITYPACKAGE 0x887707f8
#define DPERR_ENCRYPTIONNOTSUPPORTED  0x88770802
#define DPERR_CANTLOADCAPI            0x8877080c
#define DPERR_NOTLOGGEDIN             0x88770816
#define DPERR_LOGONDENIED             0x88770820

// dplobby.h
#define DPLMSG_STANDARD               0x00000002
#define DPLSYS_GETPROPERTY            0x00000007
#define DPLSYS_GETPROPERTYRESPONSE    0x00000008

// mmstream.h, amstream.h and ddstream.h, where these are enumerators.
#define STREAMTYPE_READ               0
#define STREAMSTATE_STOP              0
#define STREAMSTATE_RUN               1
#define COMPSTAT_WAIT                 0x00000002
#define SSUPDATE_ASYNC                0x00000001
#define AMMSF_ADDDEFAULTRENDERER      0x00000001
#define DDSFF_PROGRESSIVERENDER       0x00000001

// vfwmsgs.h
#define VFW_E_NO_AUDIO_HARDWARE       0x80040256

#endif
