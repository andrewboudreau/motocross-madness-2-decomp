# gameui.cpp (the UI controls)

`src/krusty2/gameui.cpp`, with the classes in `GameUi.h` and
`UIDialog.h`. RTTI names the classes: UIDialog and UIControl
(`UIControl`) and the derived button, static, edit, scroll,
slider, list box, multi-state, animation, timer, frame and drop-down
controls. Member names follow the evidence listed under "Names"; the rest
stay provisional.

Extent: `0x00469db0..0x0047b66f`. Evidence:
- **Start:** the UIDialog constructor (vtable `0x00552a9c`). gameobj.cpp's
  last xref is at `0x00469d37`.
- **End:** the vcall thunks up to `0x0047b66f`. The last gameui `__FILE__`
  (`0x0056b738`) xref is inside `0x0047b570`. GhostMod1 and GraphicsTest
  follow, then Grid1.cpp.
- **Vtables:** UIDialog `0x00552a9c` through UIProgressBar `0x00553c68`.
- **`$E`:** its four kVec3 initializers sit at `0x0046e870..0x0046ea5b`.

## Source order

gameui.cpp defines its functions in ascending retail VA, one
banner per class run (UIDialog, UIControl, UIFrame, UIAnim, UIButton,
UIEditBox, UIScrollCtl, UIScrollBar, UIListBox, UIMultiState, UIStatic,
UIStaticText, UIListBox::SetState, UIRadioButton, the drop-down list's parts,
UIDropDownList, UIVideoStatic, UIProgressBar, UICtlContainer's input slots and
the two free helpers). Moving the definitions changed no function: every
section's bytes and relocations and the `.bss` layout are unchanged, and every
GameUi calibration case stays strict exact (`/Ob1` inlines only `inline` bodies).
The object's `.text` order now differs from retail in compiler-generated or
folded sections only (7 of 345 bound sections lie outside the longest
increasing run, from 173 before; in the linked game 9 of 347):
- `??_GUICtlContainer` (`0x0046e840`) follows `Create`, the first user of the
  inline constructor; retail has it after ReadDialogResource.
- `??_GUIControl` (`0x00470430`) and `??_GUIMultiState` (`0x004782e0`)
  follow their constructors; retail places the text getters
  (`0x004703c0..0x00470420`, `0x00478260..0x004782c0`) between constructor and
  deleting destructor. That pattern fits getters defined in the class body
  (emitted with the vtable), which is untested.
- The UIDDLStatic/UIVideoStatic destructor pair is one folded body at
  `0x0047ae60`.
- The kVec3 definitions follow `~UICtlContainer` (`0x0046e860`) as one block.
  VC6 emits each object's initializer pair (`_$E`) where the object is
  defined. Retail's pairs follow that destructor too, but SendInitEvent
  (`0x0046e8c0`) comes after the first pair and FindSectionObject
  (`0x0046e9a0`) before the last. Splitting the four definitions around
  those two methods reproduces that order exactly; the file keeps them
  together (an `//! order` tag).
Two bodies folded into `0x004755c0` (`UIListBox::GetFirstVisibleRow`,
`UIMultiState::GetSelectedState`) and `UIStatic::ButtonDown` (folded with
`UIStaticText::ButtonDown` into `0x00479190`, which UIStatic, UIDDLStatic,
UIProgressBar and UIVideoStatic dispatch to) keep their neighbours. Retail
does not show where they were. The figures above predate the seven control
defaults that joined in W4 U5 ([UI_CONTROL_DEFAULTS.md](UI_CONTROL_DEFAULTS.md)),
folds that sit with their classes' methods and keep `//! order` tags.

## Exact functions

326 functions compile strict-exact from gameui.cpp. 319 are
registered as calibration cases, including 13 drawing, input and layout
functions that formed the file's last section before the reorder, the twelve
promoted from the near-miss sample (UIControl slots 22, 23 and 41, UIScrollBar
`0x004753c0`, UIListBox slots 21 and 56 and `ScrollBy`, UIMultiState slot 48,
UIDDLListBox slot 66, UIFrame `0x00472bc0` and `0x00472960` and
UIListBox `AddImageFileRow` `0x00477110`), the UIDialog constructor,
destructor and deleting destructor (`0x00469db0`, `0x0046a070`, `0x00469ff0`)
and `NotifyParent` (`0x0046ff70`). Seven sit
at the addresses of the deliberately non-strict compiler-shape probes in
`samples/calibration/CompilerShapeProbe.cpp`; those probes are kept
unchanged as regression probes (they carry no bindings, so they never
count as strict), and the seven canonical bodies are registered beside
them as strict cases. The 17 added with the class-size
restructure are the
UIDDLStatic, UIDDLButton and UIDropDownList constructors (`0x00479b50`,
`0x00479bf0`, `0x00479ea0`), UIDDLButton's deleting destructor and
destructor (`0x00479c60`, `0x00479c80`), the deleting destructor and
destructor at `0x0047ae60`/`0x0047ae80` (slot 0 of both UIDDLStatic and
UIVideoStatic; the bodies are shared), UIVideoStatic's constructor,
`0x0047ae90` and slots 10 and 40, and UIProgressBar's constructor,
destructor pair, slots 40 and 48 and `0x0047b3d0`. The
UIDDLListBox constructor case (`0x00479d10`) is re-keyed to its retail argument order
`??0UIDDLListBox@@QAE@HHPAUCameraRect@@PAVUIDialog@@PAVUIDropDownList@@@Z`.
The UIControl constructor, destructor and deleting destructor (`0x00470170`,
`0x00470450`, `0x00470430`) and the UIListBox constructor (`0x00475c70`) are
registered too, as are UIScrollCtl slots 55 and 60 (`0x00474880`,
`0x004749f0`), UIDDLScrollBar slot 57 (`0x00479710`) and the list-row qsort
comparison `0x00477800`.

## Source forms

The source shapes gameui.cpp and GameUi.h keep for the bytes, and the retail
quirks they keep, in source order. Each promoted function is byte-exact only
in its form here; the tagged definitions link their entries.

### MinInt, MaxInt, UNKNOWN_MIN and UNKNOWN_MAX

The drag and progress code computes each operand of a minimum or maximum
once: `MinInt` and `MaxInt` are inline functions. UIDDLScrollBar::ButtonDown
(`0x00479a00`) calls GetHeight (slot 62) again for the chosen operand:
`UNKNOWN_MIN` and `UNKNOWN_MAX` are macros that evaluate it twice.

### g_LastMultiStateText

The resource parser stores each multi-state text it passes to the control in
this global. The store at `0x0046c43f` is the global's only retail reference;
nothing reads it.

### UIDialog constructor

`0x00469db0`: the resource name is copied by
`if (resource) strcpy(resourceName, resource); else strcpy(resourceName,
"");` (VC6 cross-jumps the two copies and computes the destination before
the test; a `resource ? resource : ""` argument schedules it after). The
member stores follow the retail store order; `timerList.Init(2, 1)` is the
`ContainerList.h` line 59 `new` under EH state 1.

### UIDialog destructor

`0x0046a070`: the timers are released with
`while ((timer = timerList.Get(i++)) != 0)` (the post-increment copies the
index into ebx before the bounds test; a `for` with `i++` in its step
increments after the call).

### UIDialog::NotifyParent

`0x0046ff70`: every read of the parent goes through the
`parentDialog` member; a local copy hoists the parent's vtable load above
the event stores.

### UIControl constructor

`0x00470170`: the owner is tested twice,
`if (owner) post3D = owner->controlsPost3D; else post3D = 1;` and then
`if (owner) renderContext = owner->GetRenderContext();`; VC6 threads the second test and places the
ownerless store after the epilogue, as retail does.

### UIControl destructor

`0x00470450`: two independent
`ownerDialog->guiUser && ... == this` tests (focus control, then
hover control), each setting a local tool tip that one final test shows.
Nesting them inside one guiUser test keeps the focus control in a register.

### UIControl::SetEnabled and UIButton::SetEnabled

UIControl::SetEnabled (`0x004705d0`) tests `enable` in two separate
statements: VC6 threads the second into the first, and only this form gives
retail's registers (one if/else block keeps the colour load in another
register). UIButton::SetEnabled has the same two tests; enabling returns the
button to state 0.

### UIControl::GrowStep

Slot 41 (`0x004715d0`): the zoom's right edge is
`(int)(width + slideX)` with `float width = zoomWidth` loaded into a
local first (both member orders give `fld +0x80`), and the switch has
cases 1, 4, 5, 9 and 10 (the retail index table maps type 2 to default).

### UIControl::OnControlPress and OnControlRelease

Slot 23 (`0x00471fd0`, a key or button press) and slot 22
(`0x00472130`): the result of slot 55/56 goes into a local `handled` that
one final `if (!handled) return GameObject::...; return 1;` tests. Every
`return 1` inside the branches, with or without a goto, duplicates the
epilogue; retail jumps back to one.

### UIFrame file constructor

`0x00472960`: `image` is declared `= 0` at the
top and freed by one `if (image) FreeFile(image);` after the whole
`.wav` if/else, so VC6 neither threads that test from the loaded path nor
from the missing-image block; the missing-image and `.wav` blocks then sit
after the epilogue and jump back to the test or the epilogue, as in
retail. The extension test is `_stricmp(".wav", file + strlen(file) - 4)`
(retail pushes the name end first). With the free inside the image
branch VC6 threads the test and puts the epilogue last.

The missing-image block formats a warning ("Warning! Error loading frame")
into a local buffer that nothing shows; the `//! retail-quirk` tag marks it.

### UIFrame::LoadFromStream

`0x00472bc0`: the palette's two members are passed as inline
conditionals (`pal ? pal->colorMapper : 0`, `pal ? pal->ddPalette : 0`, as GUIManager.cpp does); named
locals swap ecx/ebx.

### UIAnim constructor

The zeroed counters come first and the textures after them; the frame list
is cleared by a loop (memset puts the `lea edi` elsewhere). An exhaustive
sweep (`tools/sweep_variants.py`) found this store order.

### UIScrollCtl::ButtonDown and HandleTimer

Slots 55 (`0x00474880`) and 60 (`0x004749f0`): each branch (or
case) carries its own copy of the event tail (`DeleteControlIterator`, the
event, slot 29 and, in slot 55, the repeat timer). VC6 cross-jumps one copy
into the other, which gives retail's layout (slot 60's case 9 after case
10's epilogue) and register plan; one shared tail after the branches does
not.

### UIScrollBar::SetThumbPosition

`0x004753c0`: `float limit = travel` before the division, so
the unsigned travel is converted once and held on the FPU stack.

### UIListBox constructor

`0x00475c70`: the font height is read as members
in both the test and the divisor; a local for it reuses the test's load as
the divisor.

### UIListBox::AddImageFileRow

`0x00477110`: the TGA header test reads
`if (header) { ...; FreeFile(header); } else { return 0; }`; with
`if (!header) return 0;` VC6 keeps the epilogue last (356/646), with the
else arm it places the epilogue after the stream-failure block and the
final `return 1` jumps back, as retail does. `row.flags = b` follows the
frame's width and height stores; before them `b` and the size go to
ecx/edx/eax instead of retail's eax/ecx/edx (637/643).

### UIListBox::ScrollBy

`0x00477730`: the clamp is `MaxInt(first, 0)`;
the ternary and `max` forms and the result through another register.

### CompareSortedRows

The list rows' qsort comparison `0x00477800`: the first comparator call goes through a
`UIListBox* control` local; calling through the expression puts that
temporary in edx and the next global load in eax (78/243).

### UIListBox::ButtonUp

Slot 56 (`0x00477ff0`): `guiUser->hoverControl == this` in that
operand order and `scrollOffsetX += dragOffsetX; dragOffsetX = 0;`.

### UIListBox::OnKeyDown

Slot 21 (`0x00478040`): VK_END compares and selects
`rowCount - 1` twice (VC6 keeps it in a `lea`); a local gives `dec`.

### UIMultiState::GetStateTexture

Slot 48 (`0x00478810`): `if (currentState == 4 &&
stateTable[..].focusImage) image = focusImage; else image = image;` then
one `if (image)`.

### UIDDLScrollBar::ButtonHeld

Slot 57 (`0x00479710`): the final scroll reads
`int count = list->rowCount; int page = list->lastPageRowCount;` and passes
`count - page`; a single `rows` difference local or the inline expression
puts the page count into ebp or ebx.

### UIDDLListBox::ReportClick

Slot 66 (`0x00479df0`): the event code is this control's own
`eventCode` (+0x74), not the drop-down list's.

### UIDropDownList::GetButtonPart

UIDropDownList's inline accessor for its button (+0x1ec):
SelectGamePicProcs.cpp's 0x004f3260, 0x004f69d0 and 0x004f8700 read the
button through it; reading the field directly lets VC6 merge their two
branches, which retail does not. It is defined after the class: an
in-class body changes the reload order in the header-sensitive near miss
0x004d59a0 (`src/krusty2/ProCircuitProcs.cpp`, unregistered).

## UIDialog layout

The layout (`UIDialog.h`, 0x7f58 bytes; `samples/gameui/UIDialogLayoutProbe.cpp`
checks every offset and the derived dialogs' sizes at compile time). The
constructor `0x00469db0` initialises every member listed, the destructor
`0x0046a070` releases them, and the gameui.cpp, GUIManager.cpp and dialog
procedure bodies read them:
- +0x2c `parentDialog`, +0x30 `guiManager`, +0x34 `guiUser`, +0x38
  `resourceName[0x80]` (strcpy'd from the constructor's argument), +0xb8
  `resourceArchive` (slot 27, released through the resource manager),
  +0xbc `isShown` (1), +0xc4 `openingMenu` (the `a` of GUIManager::ShowDialog;
  the dialogs compare it with menu ids), +0xc8 `animatesControls` (1),
  +0xcc/+0xd0/+0xd4 the procedure callbacks, +0xd8 `dialogFont`
  (DeleteObject'd), +0xdc `dialogFontHeight`, +0xe0 `dialogFontFace[0x28]`.
- +0x110 `dialogBackground`, +0x114 `soundGroup`, +0x118 `textColors[10]`
  (0xffffff), +0x140 `dialogPalette` (released when owned, +0x7f0c, and not
  the parent's), +0x144/+0x148/+0x14c GUIManager's show flags and input
  state, +0x154 (1: notify the parent with kind 9 on destruction), +0x158
  `scaleToScreen` (1), +0x15c `isPopup`, +0x160 `screenArea`, +0x170
  `popupAlignment` (0x12), +0x174/+0x178 the resource screen size
  (640x480), +0x17c `dialogResult`, +0x180 (7).
- +0x18c `imageTable[500]` (released) and +0x95c `cursorAnimation`, +0x960
  `soundTable[20]`, +0x9b0/+0x9b4 their counts, +0x9b8 `parentBackground`
  (restored into the background when +0x7f10 is set), +0x9bc `sortingList`,
  +0x9c0 `lastFrameTime`, +0x9c4/+0x9c8 the scales (1.0f), +0x9cc
  `sectionTable[500]` (0x3c-byte `DialogSection`, memset to 0),
  +0x7efc `sectionCount`.
- +0x7f00 `drawClipRegion`/+0x7f04 `previousFont` (the control-draw clip region and replaced font), +0x7f18 `controlsPost3D`
  (1), +0x7f1c `joystickCentred` (1), +0x7f20 `dialogTextures`, +0x7f24
  `ContainerList<UITimer*> timerList` (Init(2, 1)), +0x7f3c
  `controlContainer`, +0x7f40 `sendFrameEvent`, +0x7f44 `screenGrab`,
  +0x7f48 `grabRegion` (-1), +0x7f50 `isClosing`, +0x7f54 `closeFrame`.
- Slots 27-31 are UIDialog's own virtuals (vtable `0x00552a9c`): the
  dialog setup `0x0046a300`, `0x0046e8c0`, the procedure `0x00470020`,
  `0x00470040` and `0x00470050`. The derived dialogs override 29 (and 31
  where they store settings), so their procedures mangle as `UAE`.
- The former `UnknownGameUiDialog` (gameui.cpp) and `UnknownGuiDialog`
  (GUIManager.h) views are gone; the derived dialog classes in DialogProc.h,
  DlgProcs.h, OptionProcs.h, SelectGamePicProcs.h, ProCircuitProcs.h,
  InGameProcs.h, NetProcs.h, TrackRecordDlg.h and UIDialog.h declare only
  their own members from +0x7f58 (they named +0x2c, +0x30, +0x34, +0xc4,
  +0x110 and +0x118 for their own use before; `openingMenu` and
  `textColors[0]` are the UIDialog names).

## Class layout

Sizes come from the `new` sites in `0x0046a920`, `0x00479ea0` and
dlgprocs.cpp, and from the constructors:
- UIControl (`UIControl`) is 0x1ec bytes. Its derived classes
  hold their own members: UIButton 0x1f0 (+0x1ec the list a column button
  sorts), UIScrollCtl 0x1f0, UIDDLButton 0x1f4, UIStatic 0x1ec,
  UIDDLStatic 0x1f0, UIVideoStatic 0x200, UIProgressBar 0x204,
  UIStaticText 0x1ec, UIDropDownList 0x21c, UIEditBox 0x230, UIScrollBar
  0x220, UIDDLScrollBar 0x224, UIListBox 0x250, UIDDLListBox 0x254,
  UIMultiState 0x1f8, UIRadioButton 0x1f8.
- UIVideoStatic and UIProgressBar derive from UIStatic (RTTI base class
  descriptors); they moved from DlgProcs.h to GameUi.h, with MediaControl
  (RTTI vtable `0x005551c0`). MainDlg's movie control (+0x7f58) is a
  UIVideoStatic*.
- UIListBox's constructor is `(id, rows, area, owner)` and UIDDLListBox's
  `(id, rows, area, owner, list)`: 0x00475c70 passes its first, third and
  fourth arguments to UIControl, and 0x00479ea0 pushes 100 as the second.
- Every method is declared on the control whose members it reads: list box
  rows (0x00476860..0x00477e60, UIListBox +0x1ec..+0x24c), edit box text
  (0x00473820..0x00473fc0, UIEditBox +0x1ec..+0x224; 0x00473ef0 reads only
  UIControl's text but sits among them and is called on edit boxes), scroll
  bar position (0x004751c0..0x004755c0, UIScrollBar +0x1ec..+0x21c),
  multi-state states (0x00478860..0x00478cf0, UIMultiState +0x1ec..+0x1f4),
  the radio group (0x00479310, 0x004793f0: iterate "UIRadioButton"), a
  column button's list (0x00473390, UIButton +0x1ec, a UIListBox* that slot
  56 sorts) and the progress step (0x0047b370, UIProgressBar). Their bodies
  use `this` directly. Dialog files find controls with
  `UIDialog::FindControl` (0x0046ebf0), whose second argument is the control type (1 button,
  2 multi-state, 3 list box, 4 radio button, 6 drop-down list, 7/8 scroll
  bar, 0xb edit box), and cast the result to that control.
- Slots 65 and 66 belong to UIListBox: UIControl's vtable has 65 entries,
  UIListBox's and UIDDLListBox's 67. UIListBox's slot 66 is 0x00477d30
  (the click report, `int* handled`); UIDDLListBox overrides both.
- 0x004755c0 returns +0x1f0. It is called on scroll bars, on list boxes
  (0x00475200, UIScrollBar slot 55, UIDDLScrollBar slot 55: the first row
  shown) and on multi-states and radio buttons (0x004793f0, the dialog
  procedures: the current state). UIScrollBar, UIListBox and UIMultiState
  each declare it, as GetSnapSteps, GetFirstVisibleRow and
  GetSelectedState; the identical bodies share the one address (the
  UIScrollBar copy is the registered case).
- A local copy `UIListBox* p = static_cast<...>(this)` changes VC6's
  register and address-operand choices in 0x004775f0 and 0x00477900;
  `this` does not.
- UIDialog.h names the parser's members: +0x158 (scales), +0x15c (popup),
  +0x170 (popup alignment), +0x174/+0x178 (resource screen size), +0x18c
  (500 images), +0x960 (20 sounds), +0x9b0/+0x9b4 (their counts), +0x9b8,
  +0x7f0c and +0x7f10.
- UITimer's constructor is defined in the class: UIDialog::AddTimer
  (`0x0046fce0`) inlines it.

## Names

Strong inference from bodies and literals, not original symbols:
- The control loader in `0x0046a920` reads each control's .dtm keys and
  stores them in UIControl members or passes them to setters; those keys
  name the members and setters: "GroupId" (+0x78 `groupId`, used by
  `EnableGroup`/`ShowGroup`), "AttachId" (+0x7c `attachId`, slot 52),
  "TextColor" (`SetFontColor`), "DropColor", "TextDrop", "TextAlign",
  "ShapeBounds", "Anchor"/"RelAnchor" (`SetAnchor`), "Show" (`Show(show,
  1)`), "SoundNorm".."SoundClick" (`SetSound`), "KeyBind", "Pre3D",
  "Permanent", "Moveable", "FontName"/"FontHeight", "ToolTipText", "FX"
  (`StartTransition` 100-106) and the list keys "AutoSort", "SelectColor",
  "Selectable", "AllowWScroll", "SelectBoxColor", "ItemBoxColor".
- Other methods are named for what their bodies do: `FindControl` (name
  and type match over the "UIControl" iterator), `SetText` /
  `SetTextFromResource` (LoadStringA), `EndDialog` (stores the result at
  +0x17c and starts closing), `AddTimer`/`RemoveTimers`, `NotifyParent`,
  the list-box row methods and the UIAnim frame methods.
- `UIDialog::FindSectionObject` (0x0046e9a0) returns the object built for
  a .dtm section (control, image or sound), falling back to the GUI's.
- `DialogEventKind.h` names the dialog event kinds after their senders
  (1 command, 2 list click, 4 create, 5 init, 6 close, 7 timer, 10 edit
  done, 13 list double click, 18 frame, 19 edit change). It is a separate
  header because declaring the enum in DialogProc.h changes VC6's register
  choice in CreateRacers (0x00419970).

## Other header facts

- InputDevice.h befriends UIDialog, UIScrollBar and UIListBox (they read
  deviceKind).
- UIDialog.h has slot 27's real 14-argument signature (GUIManager's
  `ShowDialog` passes its int `b` and `d` as the area and the name).
- GameObject.h befriends UICtlContainer, UIControl and UIDialog.

## Near misses

Eight functions, all in `gameui.cpp` at their retail positions and tagged
`//! nonmatching`; each tag links the entry with the differences and the
forms tried: UIButton::ContainsPoint `0x004734c0` (256/354) and
UIMultiState::ContainsPoint `0x00478e10` (231/329) in
[CONTROL_HIT_TEST.md](CONTROL_HIT_TEST.md#forms-tried), UIEditBox::Draw
`0x004738a0` (76/973) in [EDIT_BOX_DRAW.md](EDIT_BOX_DRAW.md#forms-tried),
UIEditBox::OnChar `0x00474150` (1018/1044) in
[EDIT_BOX_ON_CHAR.md](EDIT_BOX_ON_CHAR.md#forms-tried),
UIListBox::ButtonDown `0x00477e90` (320/342) in
[LIST_BOX_BUTTON_DOWN.md](LIST_BOX_BUTTON_DOWN.md#forms-tried),
TextureHasColor `0x0047b490` (119/220) in
[TEXTURE_HAS_COLOR.md](TEXTURE_HAS_COLOR.md#forms-tried), and, below, the
[resource parser](#uidialogreaddialogresource) `0x0046a920` (1615/16130) and
[UIDropDownList::LayoutParts](#uidropdownlistlayoutparts) `0x0047a400`
(887/962).
UIMultiState::Draw `0x00478570` is strict exact since 2026-11-28
([MULTI_STATE_DRAW.md](MULTI_STATE_DRAW.md)). UIControl's deleting destructor
(`0x00470430`) is byte-exact and calibrated from gameui.cpp with the
UIControl constructor.

### UIDialog::ReadDialogResource

Near miss, 1615 of 16130 bytes strict with the Set_Default FontName fix; the
callees (417 calls in each) and the constants follow retail, and so does the
control flow but for the shapes listed below. The resource parser
`0x0046a920` (16 KB) lists the resource's sections between "Set_Anim",
"Set_Sound" and "Set_Control" markers into the dialog's named entries, then
reads them in four passes ("Set_Info", images, sounds, then "Set_Default" and
the controls). 92% of its instructions agree once stack offsets and
relocations are ignored (74% raw); the differences are register allocation,
the frame (0x9c74 bytes in retail against 0x9bf4 here) and the four shapes
listed after this paragraph. Retail keeps the
current control in ebx across the section loop and the pass counter in
memory; VC6 here gives ebx to the pass counter (and to the state and item
counters), so the control is spilled. The frame rule
(`docs/VC6_FRAME_LAYOUT.md`: slots by uses per byte, ties permuted by a
quicksort over the last-use order) and `tools/frame_layout.py` (`python3
tools/frame_layout.py OBJ ReadDialogResource --va 0x46a920`) map every
buffer and array of the candidate to its retail slot. The large arrays
(`buffer`, `tip`, the three 50-entry default tables), `parameters` and the
most used key buffers (`fx` .. `defaultSoundNorm`) have the same offsets;
`toolTip` has four references here and two in retail, `defaultFontName` two
here and three in retail, the two-use key buffers come out of the control
loop in another last-use order, three retail scalar slots are spill homes
the candidate keeps in registers, and retail has one 0x80-byte local at
`esp+0x2174` of the frame base (between `toolTip` and `fxSoundOut`) that no
instruction references and that no source form reproduces (locals used only
in dead code get no slot).

The four shapes:

- VC6 cross-jumps the three image/sound load sites the other way. The
  candidate keeps the call and store at the first site (+0x13cc) and the
  count tail after the third (+0x1490). Retail's first site jumps forward
  into the second, which holds the call, store and tail (+0x1419..+0x144c),
  and the third jumps back (+0x14cd). In address order this puts two calls
  the other way round: retail calls FindItem (+0x13f7) before LoadEntrySound
  (+0x1419), the candidate LoadEntrySound (+0x13cc) before FindItem
  (+0x13f6). It is why the strict census does not count the calls as
  retail's.
- The 10-entry loop counts up in the candidate (`cmp esi, 0xa`, +0xbd4);
  retail counts a hidden copy down (+0xb99..+0xbe9).
- Two x87 forms. Where retail adds `fiadd [ebp + 0xdc]` (+0xf14), the
  candidate loads with `fild` and adds with `fadd st(1)` (then `fstp st(0)`,
  ours +0xf4d). Where retail ends a sum with `fxch st(1); faddp` (+0x362b),
  the candidate uses `fadd st(1); fstp st(0)`.
- The candidate caches 1 in ebx (ours +0x1e47, +0x2a0a), where retail
  pushes and stores immediates.

The dialog font's two flags are written bold first, in declaration order.
VC6 emits the two adjacent stores in reverse, which gives retail's order:
italic (+0x10c) at +0xf7c, then bold (+0x108) at +0xf82. Written italic
first, the candidate stores +0x108 first. The strict count is the same
either way: by then the candidate runs 0x13 bytes ahead of retail (its
stores are at +0xf69 and +0xf6f), so no store is compared at retail's
offset (2026-12-08).

Locals used only in dead code get no slot with 0x80-byte buffers either: a
buffer used only under a local flag that is always 0, a `const int` flag, a
loop that never runs, an inline expansion whose condition is a constant 0
argument, a dead pointer to it or `sizeof`. A condition VC6 cannot fold
(`n > 3 && n < 2`) keeps both the slot and the code.

The jump table makes `ckm` report an unresolved `$L` label; compare with
`sdiff`.

### UIDropDownList::LayoutParts

Near miss, 887 of 962 bytes strict. The open area is written before the
scroll rect's bottom, both from `list.bottom - 2`. That gives retail's left,
top, right store order, the late scroll-bottom stores and the scratch
registers of every later sprintf/SetName block (28 differing instructions,
all before the first GetName). Left: retail forms the value once (`mov eax,
ebx ; sub eax, 2`) and adds it into top; VC6 here forms it twice with lea,
and swaps ebx/edi (zero and the list top).

With `scroll.bottom -= 2` ahead of the area and `top + scroll.bottom` (any
spelling, operand order, `top +=`, an inline setter, `top + (scroll.bottom
-= 2)`, 400 random statement orders) ebx/edi and the `sub eax, 2` match but
VC6 stores scroll.bottom before the add, sums into eax and rotates every
later scratch register (329, 43 instructions). `top + (scroll.bottom - 2)`
then `scroll.bottom -= 2` folds the sum into one lea (725); a `bottom` local
read from scroll.bottom grows the frame to 0x78 (9 instructions); the area
bottom from the list with `scroll.bottom -= 2` kept first gives 702. 0..8
dead initialised locals and a 0..47 typedef prefix change neither family.

## Functional build review

The strict BeginControlDraw caller reaches the complete nonexact background
DC-selection candidate in `src/krusty2/BackgroundImage.cpp`.
[Background DC evidence](BACKGROUND_DC.md) records the unchanged 678-byte
body, three actual strict helpers, scratch state and 21,611-case bounded
COM/alias/fault proof. Real DirectDraw rendering remains outside that fixture.

The complete list-box mouse-button candidate is maintained in gameui.cpp.
Explicit Y-before-X point reads correct a native-confirmed fault-order discrepancy. The full extent stays 342 bytes;
matching positions change from 322 to 320. [List-box behavior evidence](LIST_BOX_BUTTON_DOWN.md)
records the preserved aggregate, existing strict providers and 8,707-case
native proof with scripted selection/base/event boundaries.

The complete texture color scan is maintained in gameui.cpp. Its full retail
and unchanged candidate extents are both 220 bytes, with 120 matching
positions. [Texture color evidence](TEXTURE_HAS_COLOR.md) records the strict
caller/helper closure and 131,899-case native validation, including the
packed-zero and continued-row behavior.

The two complete pixel hit tests are maintained in gameui.cpp. Their corrected
retail extents are 354 bytes (UIButton) and 329 bytes (UIMultiState); unchanged
VC6 candidates emit 328/303 bytes. See [menu control hit-test evidence](CONTROL_HIT_TEST.md)
for full-body, helper, extraction and 2,780-case native validation boundaries.

[Edit-box character input](EDIT_BOX_ON_CHAR.md#functional-build-review) is
maintained in gameui.cpp.
The complete 1,044-byte candidate remains nonexact, with 1,018 matching
positions; it is individually admitted after 18 strict helper checks and
20,962 native scenarios. Its platform contracts and runtime limits are recorded
in the dedicated evidence page.

[Edit-box drawing](EDIT_BOX_DRAW.md#functional-build-review) is maintained in
gameui.cpp as a nonexact body. The complete retail extent is 973 bytes;
the candidate emits 968 bytes with 76 matching positions (aligned 215 of 310). Its
27 strict helper/constructor checks, complete aggregate preservation and
14,793 native scenarios exercise the actual six direct game helpers while
keeping explicit scripted DC, surface, GDI and IME boundaries.

### UIDialog::Tick

The complete dialog tick (UIDialog vtable slot 10, shared by 53 dialog
vtables). It is strict exact: all 543 bytes match with relocations resolved.
It sits between EndControlDraw `0x0046eeb0` and UpdatePointerHover
`0x0046f120`, where gameui.cpp defines it. Until 2026-12-07 (U3) the body was
a file of its own that gameui.cpp included there; writing it in left the
object unchanged. Its calibration case compiles gameui.cpp, and the native
test takes the tick and AdvanceTimer from gameui.cpp with its headers
(`tests/gameui_unit.py`).
The reachable retail CFG spans `0x0046ef00..0x0046f11e` (543 bytes), including
cold joystick branches beyond its sole return. The next byte is alignment.
Two source shapes give retail's code:

- Timer step. An inline `AdvanceTimer` helper clears the elapsed time and
  reports expiry. Its result test keeps VC6 from hoisting the `+0x14` target
  load above the `+0x0c` clear.
- Joystick arms. The arms only choose the next control, and one shared
  `if (next) RequestHover(next, 0, 0)` follows them. VC6 threads that test out
  of the arms that leave `next` null, which places every arm after the first
  beyond the epilogue, as in retail.

Earlier forms reached only 352/555. These did not change that score:

- the focus test inside each condition;
- a `POINT` copy with a `for` loop;
- an early return;
- a fetch at the end of the loop.

These were worse: merged y arms (342) and an inverted x test (347).

The body retains the first-frame `0.001f` rule, frame-event flag reset after
the callback, unsigned timer comparison, timer-list mutation visibility,
handled-timer early return, cached focus versus refreshed GUI user, joystick
centring and the final hover/base tick calls. Semantic names remain inferred;
the decoded instructions and offsets are the evidence.

`tests/test_dialog_tick_behavior.py` compiles the actual standalone source
under VC6 and compares it with hash-pinned retail in 73,728 native scenarios.
It proves complete CFG coverage, checks all nine direct call sites and three
virtual dispatches, and compares the full dialog and dependency storage at
every callback and final return. Scenarios cover paused/closing state, timer
wrap and signed edges, null/holey/mutated lists, frame and timer callbacks,
multiple input devices, both focus directions and callback changes to the
GUI user, focus and frame time. Independent assertions also check constant
success, early returns, the initial-frame rule and branch coverage.

The fixture scripts dependencies and observes only initialized event fields.
This does not establish real input-device integration or working menus. Retail
mapping and call patching exist only inside the private test executable.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_dialog_tick_behavior.py -v
```
