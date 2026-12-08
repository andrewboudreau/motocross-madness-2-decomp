# UI control default methods

Seven definitions have complete strict VC6 SP3 bodies in
`src/krusty2/gameui.cpp`, each with its class's other methods. Primary
RTTI-bound vtables identify each role independently; folded addresses alone
do not establish identity.

The unit is provisional (the classes' unit). All seven are identical-code
folds, so their addresses place no owner and their places in the file are
unknown (each keeps an `//! order` tag): `0x00464e80` lies in FollowCam.cpp's
span and `0x00467ae0` in Game.cpp's, each shared with other units' methods;
`0x00478fe0` (shared with UIStatic::IsInteractive and Vehicle::DetectCrash)
and `0x00479220` (shared with UIListBox::SetState) lie in gameui.cpp's own
span, where either copy may be the one LINK kept. gameui.cpp holds every
other out-of-line method of UIControl, UIStaticText and UIDropDownList and
emits their three primary tables. Until W4 U5 the seven were defined in a
file of their own, `UIControlDefaults.cpp`.

| Class and method | Primary slot | Retail address | Complete bytes |
|---|---:|---|---:|
| UIControl::KillFocus | 33 | 0x00464e80 | 3 |
| UIControl::SyncBoundValue | 59 | 0x00464e80 | 3 |
| UIControl::HandleTimer | 60 | 0x00464e80 | 3 |
| UIControl::IsInteractive | 30 | 0x00467ae0 | 6 |
| UIDropDownList::IsInteractive | 30 | 0x00467ae0 | 6 |
| UIStaticText::IsInteractive | 30 | 0x00478fe0 | 3 |
| UIStaticText::SetState | 29 | 0x00479220 | 20 |

The three UIControl callbacks are `RET 4` and have no state effect. The base
interaction predicate returns one; UIStaticText overrides it to zero and
UIDropDownList overrides it back to one. UIStaticText's state setter first
writes one to `needsRedraw` at +0x1c0, then stores its argument to `currentState`
at +0x60. UIDropDownList inherits that setter. No callbacks, allocation or
resource ownership occur in these bodies.

The primary tables are UIControl `0x00552ba4`, UIStaticText `0x00553420` and
UIDropDownList `0x00553a58`. Retail complete-object locators and full base
relations place each of these objects, UIControl, GameObject and BaseObject
at offset zero, with nonvirtual inheritance. The retained test reads the
locators/type names and compares twelve affected or inherited slots against
the corresponding relocations in the actual compiled GameUi translation unit.

The [retained regression](../tests/test_ui_control_defaults.py) checks all
seven complete bodies strictly in the actual gameui object: each is the whole
retail body with no relocation, so its effects are the decoded ones above and
nothing else. Actual headers establish the fields and sizes
(UIControl/UIStaticText 0x1ec, UIDropDownList 0x21c). This is not a
constructed-control lifecycle or rendered-menu test. (While the seven had a
file of their own, a native fixture linked that object and made 12,544
qualified calls on guarded storage; gameui.obj does not link on its own, and
the bytes settle the same question.)

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_ui_control_defaults.py -v
```
