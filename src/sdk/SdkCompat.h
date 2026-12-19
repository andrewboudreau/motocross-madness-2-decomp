// Stands in for the DirectX 7, DirectShow and Win32 SDK headers; not original source.
//
// SdkCompat.h -- the SDK names the game's units use that the other stand-ins
// do not hold, each with the SDK's spelling and value, grouped by the SDK
// header that defines it and in that header's order. The units cannot include
// the SDK headers themselves: VC98's are DirectX 5's (the names marked
// DirectX 6 or DirectX 7 are newer), and every declaration a header adds
// changes the unit's code (the declaration count is a compiler input,
// compiler/OPERAND_ORDER.md). So this header holds macros only, and a name the SDK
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
#define LOCALE_USER_DEFAULT 0x0400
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

// wingdi.h
#ifndef _WINGDI_
#define OUT_DEFAULT_PRECIS 0
#define CLIP_DEFAULT_PRECIS 0
#define PROOF_QUALITY 2
#define VARIABLE_PITCH 2
#define DEFAULT_CHARSET 1
#define FW_NORMAL 400
#define FW_MEDIUM 500
#define FW_BOLD 700
#define TRANSPARENT 1
#define PS_SOLID 0
#endif

// winuser.h
#ifndef _WINUSER_
#define SW_SHOWNORMAL 1
#define WM_CLOSE 0x0010
#define WM_SYSCOMMAND 0x0112
#define DT_CENTER 0x00000001
#define DT_VCENTER 0x00000004
#define DT_SINGLELINE 0x00000020
#define DT_NOCLIP 0x00000100
#define DT_END_ELLIPSIS 0x00008000
#define MB_OKCANCEL 0x00000001L
#define MB_YESNOCANCEL 0x00000003L
#define MB_RETRYCANCEL 0x00000005L
#define MB_ICONHAND 0x00000010L
#define MB_ICONQUESTION 0x00000020L
#define MB_ICONASTERISK 0x00000040L
#define MB_SYSTEMMODAL 0x00001000L
#define SC_MINIMIZE 0xF020
#define SC_RESTORE 0xF120
#define IDCANCEL 2
#define IDNO 7
#define SPI_GETSCREENSAVEACTIVE 16
#define SPI_SETSCREENSAVEACTIVE 17
#endif
// winuser.h defines these two only for Windows 98 and NT 4 targets
// (_WIN32_WINDOWS above 0x0400 or _WIN32_WINNT from 0x0400), so they stand
// aside only where it has defined them.
#ifndef SPI_GETSHOWIMEUI
#define SPI_GETSHOWIMEUI 110
#define SPI_SETSHOWIMEUI 111
#endif
#ifndef _WINUSER_
#define SPIF_SENDWININICHANGE 0x0002
#endif

// winnls.h
#ifndef _WINNLS_
#define LOCALE_SDECIMAL 0x0000000E
#endif

// winreg.h
#ifndef _WINREG_
#define HKEY_LOCAL_MACHINE ((void*)0x80000002)
#endif

// ddraw.h. DDERR_NOTFOUND, DDERR_OUTOFVIDEOMEMORY and DDERR_WASSTILLDRAWING
// are in D3DConstants.h.
#define DDERR_ALREADYINITIALIZED           0x88760005
#define DDERR_CANNOTATTACHSURFACE          0x8876000a
#define DDERR_CANNOTDETACHSURFACE          0x88760014
#define DDERR_CURRENTLYNOTAVAIL            0x88760028
#define DDERR_EXCEPTION                    0x88760037
#define DDERR_GENERIC                      0x80004005
#define DDERR_HEIGHTALIGN                  0x8876005a
#define DDERR_INCOMPATIBLEPRIMARY          0x8876005f
#define DDERR_INVALIDCAPS                  0x88760064
#define DDERR_INVALIDCLIPLIST              0x8876006e
#define DDERR_INVALIDMODE                  0x88760078
#define DDERR_INVALIDOBJECT                0x88760082
#define DDERR_INVALIDPARAMS                0x80070057
#define DDERR_INVALIDPIXELFORMAT           0x88760091
#define DDERR_INVALIDRECT                  0x88760096
#define DDERR_LOCKEDSURFACES               0x887600a0
#define DDERR_NO3D                         0x887600aa
#define DDERR_NOALPHAHW                    0x887600b4
#define DDERR_NOCLIPLIST                   0x887600cd
#define DDERR_NOCOLORCONVHW                0x887600d2
#define DDERR_NOCOOPERATIVELEVELSET        0x887600d4
#define DDERR_NOCOLORKEY                   0x887600d7
#define DDERR_NOCOLORKEYHW                 0x887600dc
#define DDERR_NODIRECTDRAWSUPPORT          0x887600de
#define DDERR_NOEXCLUSIVEMODE              0x887600e1
#define DDERR_NOFLIPHW                     0x887600e6
#define DDERR_NOGDI                        0x887600f0
#define DDERR_NOMIRRORHW                   0x887600fa
#define DDERR_NOOVERLAYHW                  0x88760104
#define DDERR_OVERLAPPINGRECTS             0x8876010e  // DirectX 6
#define DDERR_NORASTEROPHW                 0x88760118
#define DDERR_NOROTATIONHW                 0x88760122
#define DDERR_NOSTRETCHHW                  0x88760136
#define DDERR_NOT4BITCOLOR                 0x8876013c
#define DDERR_NOT4BITCOLORINDEX            0x8876013d
#define DDERR_NOT8BITCOLOR                 0x88760140
#define DDERR_NOTEXTUREHW                  0x8876014a
#define DDERR_NOVSYNCHW                    0x8876014f
#define DDERR_NOZBUFFERHW                  0x88760154
#define DDERR_NOZOVERLAYHW                 0x8876015e
#define DDERR_OUTOFCAPS                    0x88760168
#define DDERR_OUTOFMEMORY                  0x8007000e
#define DDERR_OVERLAYCANTCLIP              0x8876017e
#define DDERR_OVERLAYCOLORKEYONLYONEACTIVE 0x88760180
#define DDERR_PALETTEBUSY                  0x88760183
#define DDERR_COLORKEYNOTSET               0x88760190
#define DDERR_SURFACEALREADYATTACHED       0x8876019a
#define DDERR_SURFACEALREADYDEPENDENT      0x887601a4
#define DDERR_SURFACEBUSY                  0x887601ae
#define DDERR_CANTLOCKSURFACE              0x887601b3
#define DDERR_SURFACEISOBSCURED            0x887601b8
#define DDERR_SURFACELOST                  0x887601c2
#define DDERR_SURFACENOTATTACHED           0x887601cc
#define DDERR_TOOBIGHEIGHT                 0x887601d6
#define DDERR_TOOBIGSIZE                   0x887601e0
#define DDERR_TOOBIGWIDTH                  0x887601ea
#define DDERR_UNSUPPORTED                  0x80004001
#define DDERR_UNSUPPORTEDFORMAT            0x887601fe
#define DDERR_UNSUPPORTEDMASK              0x88760208
#define DDERR_INVALIDSTREAM                0x88760209  // DirectX 6
#define DDERR_VERTICALBLANKINPROGRESS      0x88760219
#define DDERR_XALIGN                       0x88760230
#define DDERR_INVALIDDIRECTDRAWGUID        0x88760231
#define DDERR_DIRECTDRAWALREADYCREATED     0x88760232
#define DDERR_NODIRECTDRAWHW               0x88760233
#define DDERR_PRIMARYSURFACEALREADYEXISTS  0x88760234
#define DDERR_NOEMULATION                  0x88760235
#define DDERR_REGIONTOOSMALL               0x88760236
#define DDERR_CLIPPERISUSINGHWND           0x88760237
#define DDERR_NOCLIPPERATTACHED            0x88760238
#define DDERR_NOHWND                       0x88760239
#define DDERR_HWNDSUBCLASSED               0x8876023a
#define DDERR_HWNDALREADYSET               0x8876023b
#define DDERR_NOPALETTEATTACHED            0x8876023c
#define DDERR_NOPALETTEHW                  0x8876023d
#define DDERR_BLTFASTCANTCLIP              0x8876023e
#define DDERR_NOBLTHW                      0x8876023f
#define DDERR_NODDROPSHW                   0x88760240
#define DDERR_OVERLAYNOTVISIBLE            0x88760241
#define DDERR_NOOVERLAYDEST                0x88760242
#define DDERR_INVALIDPOSITION              0x88760243
#define DDERR_NOTAOVERLAYSURFACE           0x88760244
#define DDERR_EXCLUSIVEMODEALREADYSET      0x88760245
#define DDERR_NOTFLIPPABLE                 0x88760246
#define DDERR_CANTDUPLICATE                0x88760247
#define DDERR_NOTLOCKED                    0x88760248
#define DDERR_CANTCREATEDC                 0x88760249
#define DDERR_NODC                         0x8876024a
#define DDERR_WRONGMODE                    0x8876024b
#define DDERR_IMPLICITLYCREATED            0x8876024c
#define DDERR_NOTPALETTIZED                0x8876024d
#define DDERR_UNSUPPORTEDMODE              0x8876024e
#define DDERR_NOMIPMAPHW                   0x8876024f
#define DDERR_INVALIDSURFACETYPE           0x88760250
#define DDERR_NOOPTIMIZEHW                 0x88760258
#define DDERR_NOTLOADED                    0x88760259
#define DDERR_NOFOCUSWINDOW                0x8876025a
#define DDERR_DCALREADYCREATED             0x8876026c
#define DDERR_NONONLOCALVIDMEM             0x88760276
#define DDERR_CANTPAGELOCK                 0x88760280
#define DDERR_CANTPAGEUNLOCK               0x88760294
#define DDERR_NOTPAGELOCKED                0x887602a8
#define DDERR_MOREDATA                     0x887602b2
#define DDERR_EXPIRED                      0x887602b3  // DirectX 6
#define DDERR_VIDEONOTACTIVE               0x887602b7
#define DDERR_DEVICEDOESNTOWNSURFACE       0x887602bb
#define DDERR_NOTINITIALIZED               0x800401f0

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
