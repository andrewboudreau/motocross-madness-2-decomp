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
defaults that joined in W4 U5 ([GAMEUI.md](#ui-control-default-methods)),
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

### MinInt, MaxInt, MIN_OF and MAX_OF

The drag and progress code computes each operand of a minimum or maximum
once: `MinInt` and `MaxInt` are inline functions. UIDDLScrollBar::ButtonDown
(`0x00479a00`) calls GetHeight (slot 62) again for the chosen operand:
`MIN_OF` and `MAX_OF` are macros that evaluate it twice.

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
[GAMEUI.md](#forms-tried), UIEditBox::Draw
`0x004738a0` (76/973) in [GAMEUI.md](#forms-tried-1),
UIEditBox::OnChar `0x00474150` (1018/1044) in
[GAMEUI.md](#forms-tried-2),
UIListBox::ButtonDown `0x00477e90` (320/342) in
[GAMEUI.md](#forms-tried-3),
TextureHasColor `0x0047b490` (119/220) in
[GAMEUI.md](#forms-tried-4), and, below, the
[resource parser](#uidialogreaddialogresource) `0x0046a920` (1615/16130) and
[UIDropDownList::LayoutParts](#uidropdownlistlayoutparts) `0x0047a400`
(887/962).
UIMultiState::Draw `0x00478570` is strict exact since 2026-11-28
([GAMEUI.md](#multistate-menu-drawing)). UIControl's deleting destructor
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
(`docs/compiler/FRAME_LAYOUT.md`: slots by uses per byte, ties permuted by a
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
  retail's. None of the rows of
  [compiler/CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule) gives
  retail's direction. A synthetic copy of the three sites (2026-12-19) does
  not merge them at all. The second site as a negated
  `else if (!FindItem(buffer))` with the new Sound in its then-arm gives
  1612, and explicit `else { if ... }` nesting gives 1614 (unchanged).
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

2026-12-20 (census 0.837, shift-normalised 0.734): the loop-close scan (a
`jcc` out of a loop then a `jmp` back, PlaceNear's do-while shape) finds
retail's loop bottoms in ours (19 backward branches each). Its two do-whiles
sit under a first `GetString` call with other arguments (`defaultItems[1]`,
the default flag). A `while` form would change that call, so PlaceNear's
lever does not apply. The frame and the sound sites stay as recorded.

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

2026-12-20 (census 0.898, shift-normalised 0.901): the single
`list.bottom - 2` and the ebx/edi swap have no merged tail and no loop, so
[CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule) names no form. It stays.

## Functional build review

The strict BeginControlDraw caller reaches the complete nonexact background
DC-selection candidate in `src/krusty2/BackgroundImage.cpp`.
[Background DC evidence](BACKGROUNDIMAGE.md#background-drawing-context-selection) records the unchanged 678-byte
body, three actual strict helpers, scratch state and 21,611-case bounded
COM/alias/fault proof. Real DirectDraw rendering remains outside that fixture.

The complete list-box mouse-button candidate is maintained in gameui.cpp.
Explicit Y-before-X point reads correct a native-confirmed fault-order discrepancy. The full extent stays 342 bytes;
matching positions change from 322 to 320. [List-box behavior evidence](#list-box-mouse-button-handling)
records the preserved aggregate, existing strict providers and 8,707-case
native proof with scripted selection/base/event boundaries.

The complete texture color scan is maintained in gameui.cpp. Its full retail
and unchanged candidate extents are both 220 bytes, with 120 matching
positions. [Texture color evidence](#menu-texture-color-scan) records the strict
caller/helper closure and 131,899-case native validation, including the
packed-zero and continued-row behavior.

The two complete pixel hit tests are maintained in gameui.cpp. Their corrected
retail extents are 354 bytes (UIButton) and 329 bytes (UIMultiState); unchanged
VC6 candidates emit 328/303 bytes. See [menu control hit-test evidence](#menu-control-pixel-hit-tests)
for full-body, helper, extraction and 2,780-case native validation boundaries.

[Edit-box character input](#functional-build-review-3) is
maintained in gameui.cpp.
The complete 1,044-byte candidate remains nonexact, with 1,018 matching
positions; it is individually admitted after 18 strict helper checks and
20,962 native scenarios. Its platform contracts and runtime limits are recorded
in the dedicated evidence page.

[Edit-box drawing](#functional-build-review-2) is maintained in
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

## Menu control pixel hit tests

### Identity and complete bodies

`UIButton::ContainsPoint(POINT,int)` and
`UIMultiState::ContainsPoint(POINT,int)` supply primary virtual slot 28 of
retail tables `0x00552ce0` and `0x00553210`, respectively. RTTI binds both
primary tables to offset zero. The canonical GameUi object demands both named
providers. The existing strict `UIControl::HitTest` at `0x004709f0` (122 bytes)
invokes slot 28 at `0x00470a50`; its whole source body remains strict.
The method names and original translation-unit ownership remain reconstructed.

The complete UIButton body is `0x004734c0..0x00473621` (**354 bytes**), including
three `ret 12` instructions at `0x004735ff`, `0x0047360e` and `0x0047361f`.
Fourteen NOPs follow. UIMultiState spans `0x00478e10..0x00478f58` (**329 bytes**),
with returns at `0x00478f36`, `0x00478f45` and `0x00478f56`, followed by seven
NOPs. All decoded branch destinations remain inside their respective complete
bodies. Neither body registers an EH frame or allocates memory. Earlier sample
headlines used the candidate sizes as denominators; those did not describe the
complete retail extents.

Both bodies cache the global target's pixel format, perform the Windows
rectangle test, scale local coordinates, obtain state texture -1, lock the
system surface, compare its pixel with the descriptor color key, then unlock.
Only a zero Lock result succeeds. The state argument is unused. UIButton copies
the rectangle before the API call; UIMultiState passes its member rectangle and
reloads its origin afterward. The latter distinction matters under mutation.
The descriptor's size is the only initialized field supplied to Lock.

The 8-bit branch reads one byte and compares the low key byte. **Every non-8
format reads a WORD**, even formats whose byte-count helper returns three or
four. Signed pitch arithmetic uses the original integer division. Unknown
formats can produce a divide-by-zero fault after a successful lock. Unlock's
result does not change the computed opacity; a fault or thrown callback does
not introduce cleanup absent in retail. The texture's surface is reloaded for
Unlock, so a callback can change the release receiver.

### Functional build review

`src/krusty2/gameui.cpp` contains the two complete readable
candidates, at their retail positions and tagged `//! nonmatching`. VC6 SP3 `/O2 /GR /GX /MT` emits **328 bytes with 256 matching
positions** for UIButton and **303 bytes with 231 matching positions** for
UIMultiState, against the full 354/329-byte retail bodies. Neither is strict.
Register allocation and return-block placement differ. Their gameui.cpp
ownership is strong inference (both lie inside the contiguous run between
gameui.cpp `__FILE__` loads; neither loads the name itself); this is bounded
functional evidence, not a claim of byte identity.

The standalone's only external requirements are the existing
`PixelFormatBytesPerPixel`, `LpGame`, USER32 `PtInRect`, and CRT `__ftol` /
`__fltused`. There are no constructors, EH funclets, or initialization sections
in this object. The retained test compiles and proves these complete canonical
helpers strict, then executes source-derived copies in the native fixture:

| Helper | Retail VA | Complete bytes |
| --- | --- | ---: |
| UIControl::GetStateTexture | `0x00471fa0` | 36 |
| UIMultiState::GetStateTexture | `0x00478810` | 66 |
| UIAnim::GetCurrentTexture | `0x00472f90` | 20 |
| PixelFormatBytesPerPixel | `0x00511970` | 78 |

The first two copies have private nonvirtual names to isolate their existing
bodies; each copy independently passes the same strict full-body comparison.
The fixture also verifies all 39 bytes of the linked authentic CRT `__ftol`
against retail before using that implementation. This proves conversion code
identity rather than replacing it with host-language casts.

### Native evidence and limits

`tests/test_control_hit_test_behavior.py` builds the actual standalone candidate
as a separate object and compares it with the hash-pinned retail image in
**2,780 native scenarios**. It checks both complete CFGs, all six direct calls,
eight indirect call sites, primary-vtable roles, the complete caller, source
layouts, provider/import closure, and unchanged candidate/aggregate output.

The fixture observes PtInRect through a private executable IAT hook while
calling the real Windows API. The mapped retail IAT uses the same observer.
The six retail direct call sites are validated before private replacement:
four execute the identical authentic CRT converter, and two execute an observer
that calls the real strict pixel-format helper. Virtual GetStateTexture uses
an observer around the actual strict texture/animation helper chain. COM Lock
and Unlock are scripted ABI boundaries; only initialized descriptor input is
observed. Retail mapping and all instrumentation are validation-only.

Each boundary and final result compare whole control, dialog, game, target,
texture, animation, frame, state-table, pixel-buffer and surface storage, global
pointer identity, callback order/arguments/results, initialized descriptors,
floating-point status and exception information. Cases include rectangle edges,
transparent/opaque pixels, distinct byte/WORD keys, seven formats, nine signed
pitches, source/control-storage aliasing, nonuniform pixels with independent
coordinate/stride oracles, scale/rounding combinations, zero/infinite/NaN scales,
Lock/Unlock status values, null dependencies, sound frames, selected/focused
state, callback mutations and throws at every reached boundary. Independent
assertions cover successful opacity, rectangle rejection, lock failure,
ignored unlock failure, invalid pixel reads and divide-by-zero while a lock
remains held.

These are finite scripted surfaces and source-helper integration tests. They
do not exercise a real DirectDraw surface, actual GUI lifetime, concurrent
mutation, complete menu navigation or physical display/input behavior. No
cleanup or bounds validation is added to production to make these cases pass.

Before the game linked, the isolated real link `work/game-build/build-rl5ao1p1`
compiled all 227 translation units and removed exactly these two missing names:
337 to 335, with no added unresolved symbols. Source, header and configuration
hashes bind the report to this composition.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_control_hit_test_behavior.py -v
```

### Forms tried

Retail keeps the 8-bit result in edi and the 16-bit one in memory, tests
Unlock's result and returns separately when Lock fails. UIMultiState tests
its own area in place, without UIButton's RECT copy, which gives retail's
0x84 frame and head; the rest of its differences are UIButton's. Scores are
UIButton's strict positions (of 354) unless they name UIMultiState (of 329).

- Ternary, separate-result and goto forms keep the result in memory; an
  early return on Lock failure, an empty `if (Unlock)` and an inline
  unlock-and-return helper compile the same, and an Unlock and return in
  each format branch (cross-jumped) puts the result in ebp (76/323). A
  `result = opaque` copy before Unlock (returned once or from both arms of
  the Unlock test, or as `Unlock ? opaque : opaque`) is propagated away.
- 256 or worse in a 20-form sweep: an explicit `else opaque = 0` in the 8-bit
  test (246), `opaque = byte != key`, `else if` and `format == 8 &&` chains,
  crossed with a `result` copy, an ignored Unlock result and an
  `Unlock(0) != 0` test. Also 256: a shared `goto failed` for Lock and
  Unlock, an `int result = opaque` copy, Unlock without the if,
  `Unlock() == 0` with two returns, `if (!Unlock) return`,
  `return Unlock ? opaque : opaque`, a `format == 8 &&` pair, an empty
  then-arm and a second `if (format != 8)` test instead of the else (the same
  code). The inverted `format != 8` test and a switch on format give 245, a
  ternary condition 249 and Unlock and return inside the 8-bit arm 219; none
  gives retail's two result homes. Neither does an inline pixel-test helper
  taking `opaque` by reference or by pointer (256, the same code: the
  Lock-failure return still folds to 0). A further 28 tail forms (result
  copies, every if-Unlock variant, an else-if body) all compile to the same
  256-position object.
- `result = 1` and a jump to the unlock in the 8-bit branch (`goto unlock`;
  the 16-bit branch keeps `opaque = 1` and falls into `result = opaque;`)
  give retail's prologue and `mov edi, 1; jmp` (266/354, 332 bytes; 240/303
  at 307 bytes for UIMultiState), but VC6 still sets edi for the 16-bit hit
  instead of writing the memory result, drops retail's dead `test eax, eax`
  after Unlock and folds the Lock-failure return into `xor eax, eax`: retail
  never treats `opaque` as a known constant. Not kept (a goto for a partial
  gain).

Measured on UIMultiState (231 before):

- What keeps the copy in edi is a conversion between `opaque` and the
  returned value, which VC6 does not copy-propagate.
  `unsigned char result = opaque;` before
  `if (Unlock(0)) return result; return result;` gives retail's whole body:
  `mov edi, 1; jmp` for the 8-bit hit, the memory store and
  `mov edi, [esp + 0x10]` for the 16-bit one and the dead `test eax, eax`
  (288/329, 7 instruction diffs), leaving an `and eax, 0xff` at the return
  and the Lock-failure return folded into `xor eax, eax`. `short opaque`
  with `int result = opaque; if (Unlock(0)) return opaque; return result;`
  gives the same body with `movsx eax, di` (284). No 4-byte pair blocks the
  propagation: unsigned, long, unsigned long, an enum, void*/char* with
  casts, `(short)opaque` and `bool result = opaque != 0` stay at 231-235.
  Not kept: the type is unproven and the match is partial. The
  `unsigned char result` form scores 288 unchanged with PtInRect as an early
  return, as an if/else, or with the Lock-failure return first.
- An inline pixel test taking `int& opaque` that returns 1 for the 8-bit hit
  and sets `opaque` for the 16-bit one gives `mov edi, 1; jmp` too (241);
  with `if (!Unlock(0)) return result;` falling into the outer
  `return opaque` it keeps the memory store, the test and the separate
  Lock-failure return (286/331), but branches on the test and returns the
  memory copy when Unlock fails, which retail does not (edi). By value the
  helper loses the 0x84 frame (54-59). Early returns for PtInRect or Lock
  (72-96) and a single `return opaque` exit (241-250) are worse.
- VC6 scalarises `opaque` whether it is an `int[1]`, a member of a one- or
  two-field local struct, written through an `int*` or bound to an `int&`
  (all 231, the same object as the plain int, with every tail form). Only an
  aggregate that also holds the surface description keeps it in memory:
  `struct { int opaque; DDSurfaceDesc2 desc; }` gives retail's unfolded
  `mov eax, [opaque]` for the Lock failure and a real `result` copy in edi,
  but puts the pair after `format` in the frame, stores 1 for the 8-bit hit
  too (no `mov edi, 1`), drops the dead test and orders the two failure
  returns the other way (200-220/329); with `format` in the aggregate as well
  134. `volatile` gives 190.

#### The exposed flag

Retail's `opaque` is a lone int whose address escapes. Two probes reproduce
all 354 bytes of UIButton::ContainsPoint; neither is applied, because both
need a statement with no evidence behind it:

- (a) `int opaque; RECT rect; if (0) PtInRect((RECT*)&opaque, point);` (any
  never-executed call that is handed `&opaque`; `(void)&opaque`, an unused
  `int* p = &opaque` and an empty inline function taking the flag's address
  or a reference do not expose it), or
- (b) `struct { int opaque; RECT rect; } s;` (the PtInRect argument exposes
  the whole aggregate),

each with this body, the opaque flag cleared after the rect copy:

```cpp
rect = *(RECT*)screenArea;
opaque = 0;
if (PtInRect(&rect, point)) {
    ...
    if (!texture->systemSurface->Lock(0, &desc, 1, 0)) {
        int offset = ...;
        int result;
        if (format == 8) {
            if (<8-bit pixel differs>) result = 1; else result = opaque;
        } else {
            if (<16-bit pixel differs>) opaque = 1;
            result = opaque;
        }
        if (texture->systemSurface->Unlock(0))
            return result;
        opaque = result;
    }
} else
    opaque = 0;
return opaque;
```

What each part buys (struct form, strict of 354): the exposed flag alone
with the old body 221; the separate `result` with the 8-bit hit assigned
directly (or a `goto unlock` past `result = opaque`) 280: the memory store
for the 16-bit hit only, `mov edi, 1; jmp` for the 8-bit one and the
unfolded `mov eax, [opaque]` when Lock fails; the clear after the rect copy
315 (before it the store is scheduled first);
`if (Unlock(0)) return result; opaque = result;` falling into the shared
`return opaque` 331 (the dead `test eax, eax`; `return result` twice, a
ternary, an empty if or a plain call all fold it away); `else opaque = 0;`
with one final `return opaque` 354 (`return 0` after the block or in an else
puts the Lock-failure return ahead of the zero return). Early returns on
PtInRect 62-97. The else store is redundant (the flag is already 0) and
nothing shows what took the flag's address, so the source keeps the plain
form.

UIMultiState::ContainsPoint with form (a) and
`int format = ...; int opaque = 0;` reaches 318/329, one difference: retail
stores the flag's 0 and then the spilled format (`[esp + 0x1c]`,
`[esp + 0x20]`); the flag first in the source schedules the 0 store ahead of
the renderTarget load (301), and a TrackGame* local or the probe between the
two declarations changes nothing. Its frame (the flag at 0, the format spill
at 4, the description at 8) rules out an aggregate there:
`struct { int opaque; DDSurfaceDesc2 desc; }` puts the spill below the pair
(315), and with `format` as a member VC6 reloads it through eax (173-174, or
250-284 with the local read before the Lock). A union, a one-member struct,
a constructor-initialised wrapper and `volatile` (148-151) do not expose it.

2026-12-20 (census 0.943): by
[CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule)'s first rows, retail's own
Lock-failure `return opaque` epilogue is an early copy of the final return
kept apart. Our build folds that return to the shared one because `opaque`
is scalarised. The exposed-flag probes above give all 354 bytes, but only
through a statement with no evidence. Nothing new; it stays.

2026-12-20 (census 0.939): as UIButton::ContainsPoint. The separate
Lock-failure epilogue is an early copy of the final return kept apart
(CROSS_JUMP.md's first rows), and the frame rules out the aggregate. The
318/329 exposed-flag probe stays unapplied.

## UIEditBox::Draw

`src/krusty2/gameui.cpp` contains the complete readable candidate for the
edit-box drawing operation at **0x004738a0**. It draws the optional background
image, positions text and the caret, requests redraws, and updates the IME
composition position when the display's freeze-frame flag is set. It sits at
its retail position, tagged `//! nonmatching`.

The method remains **nonexact: 968 candidate bytes versus 973 retail bytes,
76 matching positions after relocation resolution**. The texture block stores
`redrawFrames = redraw` once after the block (retail duplicates that store per
path, which VC6 cross-jumps from one statement): the linked masked score rises
from 0.830 to 0.873 (aligned 215 of 310 against 199 with the old per-arm
stores, 975 bytes and 206 positions). Behavior is unchanged: every path
restores the saved count. Retail also cross-jumps the alignment arms: its
centred arm ends with a `jmp` (+0x105) into the setg arm's
`mov [esi + 0x200], eax` (+0x137), where the candidate stores in the
centred arm (ours +0xf2) and jumps to the join.

### Identity and complete extent

The raw UIEditBox primary table is **0x00552de8**, with COL **0x0055c4c0**, object
offset zero, and type descriptor `.?AVUIEditBox@@`. Slot 40 points to 0x4738a0.
The independently strict 286-byte constructor at 0x473630 writes this primary
vptr at 0x473675. The test checks those raw records, the actual header's
four-byte member-function-pointer representation, and relevant object offsets.
Prepared native test storage does not run that constructor.

The decoded body ends with the return at **0x473c6c**; its other return is at
0x473c59. The three bytes before the next entry at 0x473c70 are NOP alignment.
The retained test decodes all 973 bytes, checks every branch destination, all
ten direct call sites and all six indirect call sites, and checks the GDI and
IME import identities. There is no SEH frame in this method. The extent is the
complete retail body, not the candidate's 968-byte denominator or a trimmed
matching prefix.

The six direct game helpers are existing canonical providers:

| Helper | Retail VA | Complete strict bytes |
| --- | --- | ---: |
| UIEditBox::SetEditText | 0x473da0 | 333 |
| BackgroundImage::DrawImage | 0x404480 | 639 |
| UIDialog::BeginControlDraw | 0x46ed70 | 316 |
| UIDialog::DrawAlignedText | 0x46f550 | 354 |
| UIDialog::EndControlDraw | 0x46eeb0 | 75 |
| BackgroundImage::ReleaseDc | 0x404c80 | 41 |

The native fixture also executes these complete strict source helpers:

| Helper | Retail VA | Complete strict bytes |
| --- | --- | ---: |
| UIControl::GetWidth | 0x470410 | 9 |
| UIControl::RequestRedraw | 0x470640 | 21 |
| UIDialog::DrawShadowText | 0x46f3c0 | 93 |
| BackgroundImage::MarkRegionPending | 0x404cb0 | 23 |
| BackgroundImage::SetRegionRect | 0x404240 | 158 |
| PCTextureMap::BlitTo | 0x4c7b00 | 54 |
| DebugMalloc | 0x4a2e20 | 57 |

Each of these thirteen helpers is extracted without body changes for private
linkage, compiled separately, checked against the complete canonical source
object and the retail bytes with resolved relocations. The constructor adds
one further check: **27 strict checks** in total. The extracted SetEditText's
diagnostic filename is independently identified and bound to the canonical
retail filename for comparison; it is not an observed rendering result.

### Source preservation

The fresh aggregate before and after extraction preserves **all 733 nondebug
sections and 3,912 relocations**, including public symbol offsets, storage
flags, code, data, initializers, destination sections and addends. The immediate
same-path comparison has **no exclusions or filename substitutions**.
Private evidence is retained in
`work/connections47/editdraw/live-extraction-proof.json`, with `live-before.obj`
and `live-after-pathfix.obj`. Separate `aggregate-no-include.obj` and
`candidate-no-include.obj` verify the calibration compilation context.

The retained aggregate fingerprint makes only three known source filenames
portable across checkout paths. Its baseline was generated from the saved
pre-extraction object, after proving that the complete unnormalized objects
agree. It does not relax any previous strict or partial function comparison.

The standalone's complete Draw bytes and relocations equal its definition in
the aggregate and its emission through the actual game compile command. Its
nondebug sections are `.drectve` (82 bytes), `.text` (976 bytes, including the
968-byte function and alignment), and `.bss` (one byte for VC6's empty string
literal). There is no CRT initializer or additional recovered function. Relative
project includes allow both aggregate and standalone compilation without the
game build's additional include directories.

### Functional build review

`tests/test_edit_box_draw.py` and
`tests/fixtures/edit_box_draw_compare.cpp` run **14,793 finite native scenarios**
against the pinned retail image and the actual standalone VC6 `/O2` candidate.
Only the fixture uses `/Od`. The source call is explicitly qualified to invoke
the candidate body, avoiding virtual-dispatch indirection through the test
table. Reference patches verify each original E8 opcode and destination before
redirecting it.

`tools/emu_cases/ui_edit_box_draw.py` (2026-11-29) also compares the compiled
gameui.cpp body with retail under unicorn in call-record/replay mode: 800 of
800 runs agree at the 53- and 24-bit control words, covering the DrawImage and
Blit arms, every alignment arm, the caret clamp and the IME path.

The reference Draw body and candidate share the thirteen independently strict
source helpers. This is not execution of an untouched complete retail helper
graph. GetWidth and RequestRedraw execute through observed virtual callbacks.
The complete actual DrawAlignedText body is present; its DrawTextRuns dependency
fails closed if reached. Draw always supplies null runs and alignment flags 9,
so that alternative is outside this operation's tested call contract.

The finite matrix consists of:

- 3,072 cases covering all 64 alignment bitmasks, focus, image/background paths,
  display freeze, stock/custom caret brush, and one/two scripted background passes.
- 260 reached callback mutations: twenty boundary indices by thirteen changes
  to focus, text and width, screen geometry, margins, font, redraw state, brush,
  display freeze, background presence, surface ownership, and shadow/color state.
- Twenty reached scripted exceptions, with exception code, event count and lack
  of normal completion asserted.
- 64 initial-null-text, DC/output, background result and IME context/open-state
  combinations; and 144 further combinations covering COM statuses zero, one,
  and failing HRESULT `0x80004005`, plus zero/success GDI and IME return values.
- 11,200 independent signed-layout oracles: 64 alignment masks, seven widths,
  five measured text widths and five font heights. These require the expected
  scroll, text positions and shadow count, caret rectangle, one balanced
  non-background DC acquisition/release, and normal completion.
- 24 prepared text aliases in edit/dialog storage across image, copy-valid and
  dirty-region states; eight access-fault cases; and one independent initial
  centered/caret-clamp oracle.

The access-fault cases include four guard-page boundaries at successive caret
DWORD stores. They require the same write fault address and independently
assert the completed prefix of the caret rectangle. Other cases cover invalid
dialog, GUI-user and surface pointers, and a text buffer crossing a guard page
after two bytes. The text fault must retain the acquired DC. No exception
handler is added to production; only the fixture catches and records faults.

Comparisons include all prepared control/dialog/user/game/display/render/
texture/background/region/surface/text storage, guarded storage, the complete
observed scratch globals, allocator accounting, native allocation contents,
ordered callback arguments and before/after state snapshots, completion,
return, exception code and access kind/address. All ordinary cases require
normal completion and return one, in addition to differential equality.
The scratch rectangle pointer is classified as null, global scratch, or the
caller's temporary rectangle; temporary stack addresses themselves are not
compared. The rectangle values consumed by callbacks are recorded.

The dialog buffer now covers the complete header size, **0x7f58 bytes**, with
compile-time checks for `drawClipRegion` at **+0x7f00** and `previousFont` at
**+0x7f04**. The earlier 0x580-byte fixture omitted these actual BeginControlDraw
writes from its reset and snapshots. This test-storage correction leaves the
production candidate unchanged. All 14,793 scenarios run with the enlarged
buffer; the 11,200 signed-layout cases also independently require font restoration,
clip-region deletion, and the expected final values in both late fields.

#### Finite boundaries and limitations

The lower **BackgroundImage::GetDc** operation is scripted; it is separately
reviewed in [BACKGROUNDIMAGE.md](BACKGROUNDIMAGE.md#background-drawing-context-selection). Here it always writes the DC
and `more` outputs and records prepared ownership state. The original Draw,
BeginControlDraw, EndControlDraw, DrawImage and ReleaseDc logic executes.
Actual surface COM methods and fourteen native GDI/IME imports are scripted.
There is no real device, font rasterizer, window or IME interaction, no actual
menu rendering, and no assertion of whole-game startup or UI lifetime behavior.

The platform contracts explicitly supply initialized outputs even on selected
failures. In particular, text measurement writes SIZE when returning FALSE,
and surface GetDC writes its output for nonzero/failing HRESULTs. Unwritten
outputs and invalid external handle implementations are not covered. The IME
callback observes only initialized composition style and current position;
the unused, uninitialized `rcArea` is never compared. Production does not gain
extra zero-initialization.

Null-text cases execute real DebugMalloc and the linked native VC6 CRT allocator,
with prepared accounting state and a 64-byte allocation. The fixture primes
the native heap and requires equal allocation addresses and all 64 bytes in
these finite sequential runs. This is not allocator replacement or general
heap-reuse/low-memory evidence; allocation failure is not tested. The fixture
does not validate every possible string, signed-overflow input, asynchronous
callback, repeated API scheduling, or exception-context resumption.

The individually reviewed candidate was first admitted by the source-game
configuration. Before the game linked, the isolated actual build
`work/game-build/build-rc6bus6k` compiled **253/253 translation units** and
reduced unresolved names from **246 to 245**, removing only `UIEditBox::Draw`
and adding none. All 251 prior production objects remained identical under the
separately reviewed composition changes. This was provider admission and link
progress; it does not establish startup, integrated menus or racing.

Reproduce from the repository root:

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH='.'
python -m unittest discover -s tests -p test_edit_box_draw.py -v
```

### Forms tried

2026-11-29 (far14): retail's 0x40 frame is exactly dc (0x10), width
(0x14), more (0x18), frames (0x1c), the saved redraw count (0x20), rect
(0x24..0x33) and the 28-byte COMPOSITIONFORM (0x34..0x4f). The candidate's
0x38 frame has the same locals without width and redraw, which VC6 keeps
in ebx and edi. In retail, edi holds a width copy that the alignment arms
overwrite in place (`sub edi, ebx`). It is reloaded from the slot at the
loop head (0x47396d), so `&redrawFrames` is in ebx, not ebp. A per-arm
`redrawFrames = redraw` (DrawImage arm, Blit arm, no-texture else) is the
shape retail's two stores suggest. It scores 206/975 strict but aligned
199/310, because VC6 duplicates the alignment block into the DrawImage
arm. The positional gain is coincidence, so the single store stays. A
block-local width copy for the alignment arms (propagated away),
`COMPOSITIONFORM` at function scope, and the caret limit's operand order
or a `CameraRect` cast all leave 76 / 206.

Retail reads the width slot (`[esp+0x14]`) for the caret limit, and its
Blit and no-texture arms share one `redrawFrames = redraw` store (the
DrawImage arm has the other). It stores the caret rectangle through the
member (`lea ebx, [esi + 0x214]`), as the candidate does. Also swept with
the single store (the `work/tpl` EditBoxDraw template): the
width/frames/redraw and dc/more/rect declaration orders, an inverted
`if (!dialogBackground)` arm order and per-field caret stores; none beat
aligned 215.

2026-12-19: the two-store form, a DrawImage arm with its own store and an
`else` holding the Blit test and the shared store, scores 208/975 strict,
aligned 215: VC6 tests drawnTexture a second time in the `else`, where
retail falls through. The `GetWidth()` accessor written in place and every
`tools/mutation_search.py` kind (95 variants, including `accessor`,
`tail` and `declplace`) leave 76/973. Not kept.

2026-12-20 (census 0.643, shift-normalised 0.536): its draw loop
`do { ... } while (more);` tests `more`, which BeginControlDraw sets in the
body, so a `while` form is not equivalent and PlaceNear's lever does not
apply. The per-arm `redrawFrames` stores and the centred-arm cross-jump stay
as recorded on 2026-12-19.

## Edit-box character input

`src/krusty2/gameui.cpp` reconstructs the complete
`UIEditBox::OnChar(int)` at `0x00474150`. It handles insertion, Backspace,
Enter, double-byte input state, text measurement, redraw, and dialog
notifications. The readable body is unchanged from the former aggregate
candidate. It remains nonexact: VC6 SP3 emits **1,044 bytes**, with **1,018
matching positions** against the complete **1,044-byte** retail extent.
Original translation-unit ownership is unproven.

### Identity and complete extent

The raw primary UIEditBox vtable is `0x00552de8`; its COL at `0x0055c4c0`
has object offset zero and type descriptor `.?AVUIEditBox@@`. Slot 20 points
to `0x00474150`. Both the retail table and the emitted aggregate table are
checked. The canonical GameUi object previously imported this missing method.

The two `ret 4` instructions are at `0x4742e3` and `0x4744d1`. The later
insertion block at `0x4744d4..0x47453c` jumps back to `0x4743ad`; it must not
be omitted. After three alignment bytes, the four DWORD switch destinations
occupy `0x474540..0x47454f`, followed by the 20-byte index map at
`0x474550..0x474563`. The dispatch indexes these tables for values 8 through
27. Padding precedes the next function at `0x474570`. There is no local SEH
registration in this handler. The retained test checks every decoded branch,
all 11 direct calls, all 12 indirect calls, tables, returns, and boundaries.

### Source and dependency evidence

The body is at its retail position in gameui.cpp, tagged `//! nonmatching`.

The retained whole-object pin of gameui.cpp (733 nondebug sections and 3,914
relocations) normalizes only the checkout-dependent paths of the two
`__FILE__` strings, gameui.cpp's and ContainerList.h's. All remaining section
bytes, attributes, and relocation destinations/addends are retained. The
standalone function equals the one in gameui.cpp's object, including its
internal-label relocation offsets.

The candidate emits two nondebug sections: compiler directives and a
1,056-byte text section containing the complete 1,044-byte function, its
embedded switch data, and trailing section alignment. It adds no writable
storage, CRT initializer, or exception handler. Its only external names are
five already supplied game methods, `memmove`, and four Win32 imports.
`tools.build_game.compile_source` emits the same complete nondebug object as
the native fixture's candidate build; there are no special compiler flags.

The native fixture extracts the following actual source bodies and compares
each complete body both to retail and to its canonical source object:

| Actual helper | Retail address | Bytes |
| --- | --- | ---: |
| UIControl::OnChar | `0x472320` | 166 |
| GameObject::OnChar | `0x469c00` | 60 |
| UIEditBox::FilterCharacter | `0x473fc0` | 160 |
| UIControl::GetName | `0x470df0` | 7 |
| UIControl::RequestRedraw | `0x470640` | 21 |
| SoundRefillNotifier constructor | `0x4bb720` | 26 |
| Sound::SetVolume | `0x4bcbe0` | 185 |
| Sound::PlayWithOptions | `0x4bc6b0` | 656 |
| Sound::IsPlaying | `0x4bca80` | 172 |

These are **18 strict comparisons**. The notifier constructor is needed before
PlayWithOptions in the validation helper source so VC6 reproduces the actual
inline construction and complete 656-byte body. The native matrix does not
enter its notifier-allocation branch. The unvisited diagnostic filename in
that body is recognized explicitly when comparing helper-source relocation
names with PCAudio.cpp; it is not exposed in the covered executions.

The fixture executes the eight UI/sound helpers on the reachable paths. The
retail path retains its original game-helper calls. Only three verified
`memmove` and three verified `strchr` calls are redirected to the linked VC6
CRT; their original opcodes and destinations are checked first. This does not
claim independent identity of all retail CRT instructions or their exceptional
partial-copy behavior. The real CRT operates on the tested overlapping buffers.

### Native validation

`tests/test_edit_box_on_char.py` compiles the actual standalone candidate and
`tests/fixtures/edit_box_on_char_compare.cpp` separately, then compares them
with a private mapping of the hash-pinned retail executable. No retail mapping,
helper replacement, or fixture code is part of the game build.

The test passes **20,962 scenarios**:

| Finite matrix | Cases |
| --- | ---: |
| Independent insertion, Backspace, handled Enter, and unfocused outcomes | 4 |
| Character values -128..255, four cursor positions, DBCS/filter/capacity modes | 12,288 |
| Lengths 0..8, every contained cursor, capacities 0..11, pending/drop states | 2,160 |
| Special/extreme int inputs, focus, handled/base gate, and child traversal | 1,056 |
| Click/full sounds, audio/group state, buffer status and COM failures | 576 |
| Nine baseline paths and exception/mutation at their 99 encountered boundaries | 1,494 |
| Null/invalid pointer combinations | 18 |
| Progressive text/control/dialog guard-page boundaries | 192 |
| Text aliasing the control name/tail and accepted-character buffer | 3,072 |
| DBCS capacity/pending/drop oracles | 96 |
| Volume clamp/failure, DC failure, guard fault and failed-measurement oracles | 6 |

Ordinary input, capacity, alias, focus/handled/child, and sound matrices require
completion without exceptions. Independent bytewise text/cursor/length oracles
cover the ordinary single-byte paths. Separate assertions cover DBCS pending
state, volume clamping and ignored sound failure, output measurement, and
progressive access faults. They supplement differential comparison rather than
relying only on both executions agreeing.

Every scripted boundary records its receiver, arguments, relevant byte payload,
return value, and the complete prepared world before and after the callback.
Both executions compare final complete storage, the readable guard page,
return/completion state, exception code, and access-violation kind/address.
The callback matrix mutates cursor, length/capacity, text and dialog pointers,
focus, pending state, sound selection, font/surface pointers, filtering and
notification code. Some requested mutation indices become unreachable after a
prior control-flow change; coverage is bounded to the recorded execution.

Actual-header assertions establish the fields used by the fixture and the
four-byte member-call ABI. Prepared raw storage represents controls, dialogs,
children, GUI state, sounds, render targets and surfaces. Constructors and
lifetime management are not exercised. The child and redraw virtual boundaries
are scripted; redraw then executes the actual strict RequestRedraw body.

### Functional build review

The complete candidate is suitable for individual reviewed-nonexact admission
under the finite evidence above. It is not a strict reconstruction or a claim
that menus now run end to end. The body is maintained once, in
`src/krusty2/gameui.cpp`; the native test links an extract of it. It adds the existing missing
`?OnChar@UIEditBox@@UAEHH@Z` definition without introducing another unresolved
game-method dependency.

The platform and sound limits are explicit:

- CharPrevA and IsDBCSLeadByte are scripted with a bounded lead-byte/pair
  contract. This is not a test of every Windows code page, malformed multibyte
  sequence, or installed locale. Prepared characters include double-byte pairs
  and cursor positions inside a pair; these can produce negative measurement
  lengths, which are recorded and handled by the stated measurement contract.
- GDI and surface operations are scripted. GetDC writes a synthetic DC only
  on success; failure skips measurement. Measure always writes both SIZE
  members, including when it returns FALSE, and provides a deterministic
  byte-based width. Retail and candidate ignore that return status. Windows
  failures that leave SIZE unwritten are excluded: no deterministic width is
  claimed for uninitialized output. No actual font rendering or device is used.
- Dialog callbacks inspect only the six initialized common event fields and
  handled flag, plus key and field_0x18 for the base kind-11 event. Enter and
  edit-change event padding/uninitialized fields are neither initialized in
  production nor compared as if defined.
- Sound helpers execute with a bounded static-buffer contract, flags 0x20,
  prepared group/status state, and a finite duplicate list. Buffer status,
  volume, and duplicate Play are scripted COM methods. The matrix covers
  inactive audio, disabled/paused groups, volume clamp/failure and duplicate
  playback failure, but not streaming/notifier creation or the separate
  Sound::Play body. Validation-only definitions for those unvisited external
  dependencies terminate the test if reached; they are never game providers.
- Exceptions cover scripted boundary faults and access violations, including
  partial writes. No register-context, x87 stack, arbitrary exception-resumption,
  thread/scheduler, or actual OS-resource behavior equivalence is claimed.

Reproduce on Windows with authentic VC6 SP3 and the private executable:

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_edit_box_on_char.py -v
```

### Forms tried

Two places differ, both in the scratch register after a value in eax:

- Backspace. Retail loads the cursor into eax after `test eax, eax` on the
  lead-byte result and the text pointer into edx; the candidate loads the
  cursor into edx before the test and the text into eax. Retail's sequence
  is `mov ecx, [length]; test eax, eax; mov eax, [cursor]; je`, then in
  each arm `mov edx, [text]; sub ecx, eax; inc ecx; add edx, eax; push ecx;
  push edx`: it loads both fields before the branch and keeps them in
  ecx/eax across it, where the source reads the length and the cursor into
  locals after the lead-byte test. The cursor read is therefore an in-arm
  read that VC6 hoists between the test and the branch, as the 1004 form
  does; that form then builds the count before it loads the text
  (`sub; inc; push ecx; mov ecx, [text]; add eax, ecx; push eax`).
- Enter. Retail loads eventCode into eax and sets ecx for GetName before the
  two stores; the candidate loads it into ecx and sets ecx after them. The
  register follows the Backspace block: with the length read in the arms
  (339), one arm or an empty block, Enter's eventCode is in eax as in
  retail; the 1018 and 1004 forms give ecx. The edit-change event at the
  end, written the same way, matches.

Forms tried (strict positions of 1,044):

- 2026-10-11: BOOL/char/unsigned locals and function-scope locals were
  tried; other declaration orders and the locals before the call are worse.
  Also worse: only one of the two locals (1004 with `length`, 351 with
  `cursor`), neither (339), the call as the if condition, and the two
  decrements in the other order (1002). At most 1008 (about 60 forms): a
  `char* text` local, `cursor + controlText`, a `count` local,
  `&controlText[cursor]` with `length + 1 - cursor`, length-first stores,
  an Enter-case reorder and all 6 declaration orders x 3 lead-test forms x
  3 decrement forms.
- One memmove per arm followed by a second `if (lead)` for the decrements,
  with only the `length` local, loads both fields before the branch as
  retail does (strict 1024) but gives the text pointer ebx (9 differing
  instructions against 8); with both locals it saves ebp (236), one shared
  memmove or a `step` local drops a call (75-98), and a `text` or `end`
  pointer local is worse (99-338).
- Inline helpers (the lever that fixed KrustyUI::Create) are inert here: a
  memmove wrapper taking (to, text, cursor, length), an inline
  `TextAt(text, cursor)`, a length-shrinking or two-value setter after the
  memmove, and a whole remove helper given the loaded locals all give 1018;
  the helper that loads both fields itself, or takes them as direct member
  arguments, gives 339.
- 2026-11-13, unchanged at 1018 (about 600 variants): the lead/length/cursor
  declaration order, `&controlText[cursor]`, `cursor + controlText`, lead as
  BOOL/bool/`!= 0`/`? 1 : 0`, `if (lead != 0)`, a (BYTE) cast, a dead or
  text-pointer local between length and cursor, declaration then
  assignment, the switch on an int key local, the Enter event's kind/code
  store order and the dialog/gui store order. Worse: cursor declared in
  each arm (1004), length in each arm (339, 1048 bytes), no length local
  (351), no locals (339), the call as the condition (1002 or worse), a
  `length -= cursor` statement (314), GetName before the code store (1005,
  7 instructions).
- 2026-11-14 (about 450 more variants; every one lands on 1018, 1004, 351
  or 339): length/cursor/text/source/count locals placed outside, in the
  arms or absent in every combination and order (with the lead local or the
  call as the condition), function-scope length/cursor declarations shared
  with the insert branch (834-848, 1036 bytes), inline member accessors, a
  memmove wrapper, inline RemoveBefore helpers (with and without the byte
  count, the decrements and a length parameter), comma and ternary
  conditions and a negated test.

2026-12-20 (census 0.970, shift-normalised 0.967):
`tools/register_web.py --all-r` finds point swaps only (eax at +0xcf/+0x10b,
ecx at +0x140, edx at +0xc5/+0x111). R confirmed. No new form.

## List-box mouse button handling

### Identity and complete body

`UIListBox::ButtonDown(int,int)` is primary virtual slot 55 in the retail
UIListBox table at `0x00553100`, object offset zero. The canonical GameUi object
requires this named provider. The second integer carries a POINT pointer. The
method handles visible-row selection and horizontal-drag initiation before
falling back to the existing base control mouse-button behavior. Member names
and original translation-unit ownership remain reconstructed.

The complete retail body spans `0x00477e90..0x00477fe5`: **342 bytes**, including
`ret 8` at `0x00477fa4`, `0x00477fcd` and `0x00477fe3`. Ten NOPs follow before
the next function. All direct branches remain inside the extent. There is no
EH frame, switch table, allocation or global access.

Five direct call sites target the existing GetRowHeight (twice), SelectRow,
and UIControl::ButtonDown (twice) providers. The two indirect calls are USER32
PtInRect at `0x00477f36` through IAT `0x005502d4`, and ReportClick at
`0x00477f8a` through primary slot 66. The retained test checks every call site,
the complete decoded body, and both emitted and retail slot destinations.

### Functional build review

The complete candidate is in `src/krusty2/gameui.cpp` at its retail
position, tagged `//! nonmatching`; the native test compiles an extract of it. It remains **nonexact: 342 bytes, 320 matching positions** under
VC6 SP3 `/O2 /GR /GX /MT`. The original candidate had the same size and
322 matching positions, but a demonstrated observable behavior difference.

Retail loads the point's Y coordinate at `0x00477f24`, then X at `0x00477f2e`.
The old candidate loaded X first. Native comparison with point address 1
reproduced an access violation reading **address 5 in retail versus address 1
in the old source**, after one identical real GetRowHeight observation.
The maintained form copies the point into a local POINT with no row-height
local ahead of it; VC6 forwards those copies into the by-value pushes and
loads Y, then X. (An earlier correction used ordered volatile reads: 306
matching positions.)
This narrow correction preserves ordinary coordinate values and matches the
observed fault order. The scores are recorded rather than hidden by
changing the target extent or replacing the old baseline.

The ignored evidence is `work/list-button35/before-fault.log`,
`behavior-correction.json` and `corrected-proof.json`. The before/after function
hashes, extents, scores and six relocations are retained. Original source
ownership and complete executable equivalence are not claimed.

The standalone has only four imports: the three existing source methods
GetRowHeight, SelectRow and UIControl::ButtonDown, plus USER32 PtInRect. It adds
no allocator, global, CRT, initialization or EH dependency. These complete
canonical bodies remain strict in the focused test:

| Existing provider | Retail VA | Complete bytes |
| --- | --- | ---: |
| UIListBox::GetRowHeight | `0x004769a0` | 49 |
| UIListBox::SelectRow | `0x00476a60` | 110 |
| UIControl::ButtonDown | `0x004721b0` | 158 |
| UIListBox::ReportClick | `0x00477d30` | 301 |

The fixture executes an isolated source-derived GetRowHeight under a private
name; that copy also passes the complete strict comparison. It calls the real
Windows PtInRect API behind an observer. **SelectRow, base ButtonDown and
ReportClick are scripted boundaries**, with their real provider identity and
strictness proved separately. Their full UI lifecycle is not exercised here.

### Preserved decisions and reloads

The method dereferences ownerDialog and GUI-user state before testing whether
the point is null. A matching hover control and nonnull point gate the special
paths. For button zero, selectable gates the copied screen rectangle and row
loop. The loop reloads firstVisibleRow and visibleRowCount at its end; it uses
the original row-table stride of 56 and disabled flag bit 0.

Each attempted row calls GetRowHeight for its bottom and PtInRect for the hit.
A miss or disabled row calls GetRowHeight again to advance the top. A selectable
hit calls SelectRow, ignores its return, calls ReportClick with an initially
zero local handled flag, and exits the loop regardless of the flag. A nonzero
handled value returns literal 1; zero falls through to the base method.
Button one with horizontal scrolling enabled stores point X as dragStartX,
then invokes the base method. Fallback paths forward the original button and
point bits and preserve the base return value.

No added bounds checks, exception cleanup, row clamps, callback restrictions
or fallback results change these decisions. Read-order protection is confined
to the two point coordinate loads that differed from decoded retail.

### Native evidence and limits

`tests/test_list_box_button_down_behavior.py` compiles the actual standalone
candidate as a separate object and compares it against hash-pinned retail in
**8,707 native scenarios**. It checks full-body extents, target imports, layouts,
primary slot identity, all call sites, provider strictness and equality of the
standalone/aggregate method output.

The fixture validates the opcode and original destination at each of the five
retail direct call sites before private replacement with observers. Both the
source executable's PtInRect IAT and the mapped retail IAT use an observer
that calls the real API. ReportClick uses a scripted virtual slot. None of
this instrumentation or retail mapping enters the production game.

At each boundary and completion, the fixture compares all allocated control,
dialog-prefix, GUI-user-prefix, row-table and point storage, ordered arguments,
results, handled-output effects, exception kind and fault address. Cases cover
rectangle edges, disabled-row combinations, nonuniform/zero/negative row
heights, bounded visible ranges and row counts, button/hover/selectable/drag
combinations, return-value forwarding, handled zero/positive/negative values,
null and invalid dependencies, point/control-storage aliasing and guarded
coordinate reads. Mutations and thrown callbacks at every reached boundary
exercise changes to point values, screen rectangle, row flags/heights/table,
visible range, owner/user pointers and enable flags.

Independent assertions check selection results, literal handled success,
ignored SelectRow returns, forwarded base results, drag stores, two height
calls per missed row, absent callbacks after faults, and the exact invalid-point
Y-read fault. The pre-correction case is retained as a mandatory passing
regression against address 5. No lock behavior is inferred: this body acquires
none.

These are finite scripted UI boundaries and bounded lists. The test does not
establish real selection propagation, scrollbar updates, event dispatch,
sound/focus behavior, double-click timing, unbounded callback-driven list
growth, concurrent mutation, or working menus. Those existing provider bodies
are strict, but their integrated runtime behavior remains outside this fixture.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_list_box_button_down_behavior.py -v
```

Before the game linked, the admitted real link `work/game-build/build-33hph3xk`
compiled 231 translation units and removed exactly `UIListBox::ButtonDown`:
**316 to 315 unresolved symbols**, with no newly missing names. This does not
establish startup, integrated menus or racing.

### Forms tried

320 of 342. Left: retail forms &rect last (`lea ecx` after both point
loads); VC6 here forms it first, which moves the scratch registers of the
pushes and of the two loads after the call. The row's bottom has no height
local: retail adds the top to the call's result in eax.

Ruled out (2026-11-13): `PtInRect(&rect, *point)` with no height local is
retail's instruction sequence with ebx and ebp swapped (point in ebp, row
offset in ebx: 155, 344 bytes); 0..7 dead initialised locals, 0..63
prepended typedefs, `(POINT*)position` at every use, a POINT reference, the
base call given `(int)point`, an inline by-value/pointer/reference PtInRect
wrapper, a `const RECT*` local and an `inside` result local keep that swap.
A `height` local (also as an embedded assignment) gives point ebx but reads
x first (322/319). The copies in y, x order (319), `POINT hitPoint = {..}`,
an (x, y) inline wrapper and the copies ahead of the bottom store (117 or
less) are not better.

2026-12-20 (census 0.912, shift-normalised 0.895):
`tools/register_web.py --all-r` finds a short web (`this` in ecx, retail's
eax for 3 operands) and two point swaps, the ebx/ebp row-offset swap
recorded above. R confirmed. No new form.

## Multistate menu drawing

`UIMultiState::Draw` supplies the missing primary virtual slot 40 used to draw
a menu control's selected image and text. The readable source is in
`src/krusty2/gameui.cpp` at its retail position and has been strict
exact since 2026-11-28. gameui.cpp ownership is
strong inference (the contiguous run between gameui.cpp `__FILE__` loads)
and the field names stay provisional.

### Full extent, identity and preservation

The complete retail body is **672 bytes**, `0x00478570..0x0047880f`. It contains
returns at `0x004787c9` and `0x0047880f`. Every decoded branch stays within this
interval. The next entry at `0x00478810` is the independently strict 66-byte
`UIMultiState::GetStateTexture`. The old comment's 682-byte figure describes the
candidate, not the retail body; those next ten retail bytes are not part of Draw.

The source emits **672 bytes, strict exact** against the full 672-byte
target (2026-11-28; it was 682 bytes with 139 matching positions). Three
source-shape changes, none of which changes behaviour, closed it:

- the text rectangle adds the frame width and the left margin as two `+=`
  statements (`rect.left += frameWidth; rect.left += textLeftMargin;`). One
  `+=` of the sum (or `rect.left = rect.left + frameWidth + margin`) makes
  VC6 form the sum first and hoist the margin load ahead of the rectangle
  copy (682 bytes, 139); the two statements give retail's 672 bytes (607);
- `dc` and `more` are function-scope locals, as UIListBox::Draw declares
  them. Declared in the text block, `more` shares the dead `redraw` slot and
  the frame shrinks from retail's 0x20 to 0x1c (at function scope 607 -> 625); `dc` alone
  may stay in the block;
- the four fields are adjusted in CameraRect order (left, top, right,
  bottom), which gives retail's top in ebp and bottom stored late. Of the
  six orders of the right/top/bottom statements only this one is exact
  (625-666 for the others).

No algorithm, flags, pragmas, assembly or function extent was altered.

The retained test checks raw COL `0x0055c620`, primary table `0x00553210`, the
literal UIMultiState type name, object offset zero, the UIControl base relation,
and slot 40's actual pointer. The complete 112-byte constructor writes this
primary table. The resource parser's allocation argument at `0x0046c2af` is
`0x1f8`; the returned pointer becomes ECX before its constructor call at
`0x0046c2d5`. The complete 92-byte SetStateEntry body supplies additional state
producer evidence. These are identity/layout checks, not execution of that
large resource parser or the constructors.

Actual UIControl RenderPre3D (`0x00471140`, 83 bytes) and RenderPost3D
(`0x004711a0`, 146 bytes) dispatch through slot 40 at `0x0047117b` and
`0x004711de`. Both full callers remain strict. This connects the candidate to
an existing menu drawing path; it does not establish an integrated menu run.

Private same-path before/after objects preserve **all 733 nondebug sections and
3,912 relocations**, including section flags, public symbol offsets, data,
initializers and every other strict or partial aggregate body, with no filename
exclusions. The retained portable pin normalizes only the enumerated complete
source filenames using the existing object-view utility. The standalone's two
nondebug sections are `.drectve` and `.text` (672 bytes; 688 before the
match, including alignment); it adds no data or CRT initializer. It has one exported method and
only six existing game-method imports plus the ordinary CRT `__ftol` and
`__fltused` symbols.

Both the standalone and aggregate compile without extra project include paths.
The test also compares the standalone's complete object with the actual game
build command, including all relocation destinations and addends.

### Actual helper execution

All six direct game helpers execute unchanged readable source:

| Helper | Retail VA | Complete bytes |
| --- | --- | ---: |
| BackgroundImage::DrawImage | `0x404480` | 639 |
| UIDialog::BeginControlDraw | `0x46ed70` | 316 |
| UIAnim::GetCurrentFrame | `0x472f80` | 8 |
| UIDialog::DrawAlignedText | `0x46f550` | 354 |
| UIDialog::DrawControlText | `0x46f6c0` | 454 |
| UIDialog::EndControlDraw | `0x46eeb0` | 75 |

Their real source closure also executes DrawShadowText (93), DrawTextRuns (293),
the four selected-state accessors (20 each), BackgroundImage ReleaseDc (41),
MarkRegionPending (23), SetRegionRect (158), and PCTextureMap BlitTo (54).
Each of these **16 helpers** is compared in its canonical source object and
its validation-only extraction against the complete retail body. Complete
named relocation signatures must also agree between the source contexts.
Together with five producer/caller/boundary comparisons, this is **37 strict
checks**. The selected-state virtual accessors use explicit qualified calls in
validation-only wrappers; no substituted state-resolution algorithm is used.

The reference's six direct game calls are redirected to those same source
helpers after checking their E8 opcodes and original destinations. This is a
shared strict-helper differential test, not an untouched retail helper graph.
The two retail conversion calls at `0x4785e9` and `0x4785fd` use the linked VC6
`_ftol`; the fixture first requires its complete **39-byte** body to equal retail
`0x534a88..0x534aae`. No approximate float conversion is substituted.

Only lower platform operations are scripted: render-target Blit, surface
GetDC/ReleaseDC/Blt, GDI calls, and BackgroundImage::GetDc. Begin/EndControlDraw,
image-region state, actual text layout and lower source ownership decisions
execute normally. All eight GDI imports must be hooked successfully. The
candidate's one indirect call is the actual render-target slot 3 boundary at
`0x4787b7`; all direct and indirect call sites are retained evidence.

### Native state and independent outcomes

`tests/test_multi_state_draw.py` requires **16,181 native comparisons**:

| Cases | Finite matrix |
| ---: | --- |
| 256 | Image, background, source-blit, selected-state/own text, text runs, two states, one/two draw passes |
| 8,960 | Signed dimensions and margins, both text paths, all 64 alignment values, five font heights, shadow on/off |
| 1,575 | Signed image dimensions and exact quarter-scale values, independent scaled-rectangle and color-key flag oracle |
| 80 | Actual image helper's redraw-frame transitions, negative/zero/positive frames, dirty/copy-valid and color-key combinations |
| 384 | Begin failure, null DC, GDI FALSE, render Blit failure, zero/nonzero/failing HRESULT across image/text paths |
| 1 | Baseline establishing all 35 reachable callback boundaries |
| 455 | Thirteen mutations at each of those 35 reached boundaries |
| 35 | Scripted exception at each reached boundary |
| 8 | Explicit valid text/field overlap configurations |
| 8 | Absent state-table paths that return without drawing |
| 18 | Negative, zero and positive finite text lengths |
| 4 | Independent text-run tab, color, shadow, byte and final scratch-state oracles |
| 288 | Twelve finite raw float patterns, signed dimensions, all three precision and four rounding controls |
| 4,096 | Deterministic varied finite raw float scales and signed dimensions |
| 11 | Invalid/guarded table, frame, dialog, surface and text accesses |
| 2 | Independent exceptions before DC acquisition and after acquisition but before font assignment |

The actual source candidate/helpers use `/O2`; only the fixture uses `/Od`.
The float cases mask all x87 exceptions, compare final `_statusfp` exception
flags and control settings, and include denormals and finite scales whose
products/conversions overflow. They do not establish unmasked exception
resumption, x87 register-stack context, NaNs/infinities or all float inputs.
The independent scale oracle uses exact quarter arithmetic on moderate signed
integers. Other float cases use full differential observations without a numeric
tolerance.

The fixture compares prepared receiver/state/image/frame/region storage,
ordered callback arguments and text bytes, per-boundary before/after snapshots,
all relevant source scratch globals, result/completion and exact AV kind/address.
The clip pointer is compared directly: this method passes its prepared receiver's
screen rectangle to BeginControlDraw, which may select the global scratch
rectangle. Callbacks also record consumed rectangle values. Both dialog buffers use actual
`sizeof(UIDialog)` (**0x7f58**), so font and clip writes at `+0x7f04/+0x7f00`
are reset and observed. Native layout assertions cover every hardcoded field,
including color-key `+0x30`, font handle, dialog font, state-table count, selected
state, image/frame arrays and text-run layout. This closes the smaller dialog
window inherited during the initial private prototype; the smaller window is
not the final retained proof.

Independent oracles require signed text/image coordinates, actual image flags
`0x1000000`/`0x1008000` at both render-target and COM boundaries, normal completion
for ordinary prepared cases, redraw restoration, expected text-run commands,
DC acquisition/release and held counts. Signed-layout cases also require the
saved font `0x9999`, clip region `0x2222`, font restoration and clip deletion.
The actual DrawControlText helper passes its text color as DrawTextRuns' shadow
argument; the fixture preserves this observed behavior rather than replacing
it with the control's separate shadow flag.

Mutation cases change the rectangle, selected state/table, source-blit flag,
text pointer/length, margins, image width, redraw count, dialog, backing surface,
colors and held DC fields. Each requested callback must be reached. Exceptions
compare partial state; independent early-throw oracles require no release and
the expected held DC before/after acquisition. There is no invented unwinding
cleanup. Invalid pointer expectations follow decoded helper order: for example,
a dialog pointer of 1 first produces a read fault at `0x111`, because the strict
helper loads its background field before the later saved-font store.

### Limits and reproduction

Objects are prepared storage, not constructed game objects. Full dialog bytes
and the explicitly prepared windows for other types are compared; this is not
proof of every larger class's complete lifetime. The scripts always write DC
and measured SIZE outputs, including when returning failure. They do not model
arbitrary unwritten Win32 outputs. Background GetDc deliberately follows a
finite acquisition/iteration script; it is not the real backend's lifetime or
allocation protocol. Draw loops are bounded to supplied finite scripts. Valid
text-run lists are terminated and fit prepared arrays. The few overlap cases
prove only those concrete address arrangements.

No real GDI drawing, COM driver, live window, constructed dialog, actual GPU
surface, asynchronous operation or full menu frame is exercised. Retail mapping
and direct-call redirects exist only in the private validation executable.

#### Functional build review

This complete candidate was individually reviewed and admitted as nonexact
source. Before the game linked, the isolated `work/game-build/build-v5nqn0ru`
compiled **256/256** translation units and reduced unresolved names **240 to
239**, removing only `?Draw@UIMultiState@@UAEHXZ` and adding none. Independent
recompilation reproduced the actual new object (two sections/eight relocations)
using its game command. All 254 prior objects were preserved under exactly the
two separately reviewed palette getter name mappings, with no filename
exclusions. This does not establish startup or menu execution.

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH='.;tests'
python -m unittest test_multi_state_draw -v
```

Private preparation and same-path preservation evidence are under
`work/connections49/multistate/`; `aggregate-preservation.json` records the
complete original aggregate comparison. The retained test and fixture reproduce
the full function/helper/ABI/layout and finite native evidence.

## UI control default methods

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

## Menu texture color scan

### Identity and complete extent

`TextureHasColor(TextureMap*,int)` is the missing cdecl provider at
`0x0047b490`. The strict file-loading UIFrame constructor calls it at
`0x00472ac9`; the strict stream-loading UIFrame method calls it at
`0x00472cb9`. Both pass the newly created PCTextureMap and `0x00ff00ff`, then
conditionally invoke ApplyColorKey. This is a menu image-loading dependency.
The semantic name and original translation-unit ownership remain reconstructed.

The complete retail body is **220 bytes**, `0x0047b490..0x0047b56b` inclusive.
Its two returns are at `0x0047b564` and `0x0047b56b`. All direct branches stay
within that extent; four NOPs precede the next function at `0x0047b570`.
There are exactly two calls, both virtual: texture slot 13 at `0x0047b4a8`
and slot 14 at `0x0047b558`. There is no EH registration, direct helper call,
global access, allocation or switch table.

### Functional build review

`src/krusty2/gameui.cpp` contains the complete readable
candidate, at its retail position and tagged `//! nonmatching`. Authentic VC6 SP3 `/O2 /GR /GX /MT` emits **220 bytes with 119 matching
positions** against the full retail body (120 before the 2026-12-07 row
loop; 75 of 84 instructions aligned, was 49). It remains nonexact: the key's
OR order and the Unlock result differ ([forms tried](#forms-tried-4)). Its gameui.cpp
ownership is strong inference (the contiguous run between gameui.cpp `__FILE__`
loads); bounded native behavior evidence does not establish byte identity.

The standalone has no external imports and no
initialization or EH sections.

The actual PCTextureMap primary RTTI table at `0x00555fec`, object offset zero,
selects the existing canonical lock and unlock providers. The retained test
checks those retail entries and their emitted source-vtable relocations, and
reproves the complete providers and both callers strict:

| Provider or caller | Retail VA | Complete bytes |
| --- | --- | ---: |
| PCTextureMap::LockSurface | `0x004c79e0` | 99 |
| PCTextureMap::UnlockSurface | `0x004c7a50` | 25 |
| UIFrame file constructor | `0x00472960` | 566 |
| UIFrame::LoadFromStream | `0x00472bc0` | 315 |

The native fixture executes source-derived copies of the two actual helpers,
with private nonvirtual names solely to isolate their bodies. Each copy must
independently pass the same full strict comparison before it is linked. The
candidate and mapped retail receive the same source helper addresses in their
texture vtables. Their lower-level DirectDraw COM calls are scripted; there
are no replacement production providers or retail execution in the game build.

### Preserved behavior

LockSurface is called with null rectangle, null pitch output and flags `0x11`,
before checking format or dimensions. A null returned pixel pointer returns
zero without Unlock. The real helper zeroes its entire 124-byte descriptor,
sets its size, and calls COM Lock. Any nonzero COM status produces a null
result. A successful COM lock that supplies null pixels also follows the
no-Unlock path; the fixture preserves that held-lock outcome.

After Lock, the function loads the current texture format. Format 565 packs
RGB to 5/6/5; format 555 packs to 5/5/5. Other formats skip pixel reads. A packed
key of zero also skips every pixel read, including when the image contains
black. Positive dimensions are scanned as tightly packed WORD rows: the
function intentionally supplies no pitch output. Each row stops at its first
matching pixel, but finding a match **does not stop later rows**. Nonpositive
height or width produces no pixel reads. The original signed dimension and
pointer arithmetic are retained without added bounds checks.

UnlockSurface is called after a nonnull Lock result even when no scan occurs.
It converts the COM result to logical success; a false helper result forces
TextureHasColor to return zero even after a match. The actual helper reloads
the system-surface pointer, so replacement during Lock can change the Unlock
receiver. There is no synthesized cleanup after a pixel fault or thrown COM
callback. The source does not change these behaviors to satisfy the fixture.

### Native evidence and limits

`tests/test_texture_has_color_behavior.py` compiles the actual standalone
candidate as a separate VC6 object and compares it against hash-pinned retail
in **131,899 native scenarios**. It also checks the complete CFG, both call
sites, primary slot identity, caller direct-call targets, relevant layouts,
provider strictness, import closure and the unchanged aggregate function.
The mapped retail function's code is not patched; its two virtual boundaries
execute the verified source lock/unlock helpers.

The fixture observes the COM calls, including receiver, arguments, complete
initialized input descriptor, returned descriptor and HRESULT. Whole texture,
pixel-buffer, surface/lock-count and accessible guard-page storage is compared
at each boundary and at completion, together with callback order, result,
exception kind and fault address. Lock and Unlock failures, positive and
negative statuses, null dependencies, null/invalid pixels, format and dimension
changes, pixel mutation, surface replacement and exceptions are exercised.

Independent oracles cover every possible 16-bit pixel value against an
independently expanded representative RGB key for each of 555 and 565, plus
signed/high-bit and channel-truncation keys. Bounded dimension grids cover
negative/zero sizes and first/middle/last/absent matches. A distinct descriptor
pitch proves that the scan uses tightly packed rows. Controlled aliasing with
texture storage is included. Guarded cases distinguish an early inner-loop
match from continued outer-loop traversal: a first-row match followed by an
inaccessible later row still faults with the lock held and no Unlock. Invalid
pixels are not dereferenced for unsupported formats, packed-zero keys or
nonpositive sizes. Independent assertions also check suppressed matches on
Unlock failure and lock state after each scripted thrown callback.

These tests use finite buffers, bounded dimensions and scripted COM surfaces.
They do not establish actual DirectDraw behavior, concurrent texture mutation,
complete resource loading or working menus. Exhausting 16-bit pixel values is
not an exhaustive test of every 24-bit RGB key or arbitrary pointer/dimension
combination. Private retail mapping is validation-only.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_texture_has_color_behavior.py -v
```

Before the game linked, the isolated real link `work/game-build/build-cx_80xxq`
compiled 229 translation units and removed exactly `TextureHasColor`: **321 to
320 unresolved symbols**, with no new missing names. Source, header and
configuration hashes bind this result to the reviewed composition.

### Forms tried

The row loop indexes each row from `y` (`row = bits + y * width`) and keeps
`found = 1; break;` in the inner loop (2026-12-07). That is retail's loop
instruction for instruction: the row count runs down in the key's argument
slot, edi is saved inside the row loop after the rows test, and the row step
is `lea eax, [edx + edx]; add edi, eax`. The walking-pointer forms (a `rows`
count-down with `bits += width`, a row pointer initialised in the `for`, a
`char*` step, `&row[width]`) save edi in the prologue and step with
`lea edi, [edi + edx*2]`. Strict positions went from 120 to 119
of 220, because the key's OR chain is two bytes shorter than retail's and
shifts the loop; aligned instructions went from 49 to 75 of 84. The emu case
`texture_has_color` (1600 runs at fpcw 0x27f and 0x7f) and the native
131,899 scenarios agree.

What is left:
- The key. Retail ORs red and green, then blue, and tests the result with a
  separate `test esi, esi`; VC6 ORs green and blue first and branches on the
  last `or`. Keeping the key in the red term's variable (`pixel |= green |
  blue`) keeps it in a register and spills the row count into the key's
  slot as retail does. No term order, parenthesisation or split statement
  changes the chain; a `red` variable ORed after the arms (36-50 of 84
  aligned), blue computed in each arm (59-64) and the complete key in each
  arm (227 bytes, 44-69) are worse.
- The Unlock result. Retail branches to a `return 0` block it shares with
  the Lock failure and has a separate `return found` block.
  `if (!Unlock) return 0; return found;` becomes `neg/sbb/and`;
  `if (Unlock) return found; return 0;` and a `goto` to a final `return 0`
  give branches in the other block order (116 strict, 76 aligned); an `else`
  arm or an `== 0` test changes nothing. Earlier: early returns for a failed
  Lock duplicate the epilogue, and a result variable does not give it.

Other row loops tried on 2026-12-07 (strict / aligned of 84):
`found = 1; break;` with the `rows` count-down 54/67 (the same with the
width in a local 54/66); breaking out of the row loop too 108/49; a row
pointer initialised in the `for` 54/70 (the former closest form, 14
differing instructions); a separate row pointer stepped after the inner loop
54/67.

Key forms tried on 2026-12-19 (strict of 220), none above 119: the three
terms ORed with `|=` in each arm, the complete key in each arm, red and
green in each arm with the key formed there, and the green term spelt
`<< 11` all let VC6 fold the shifts and masks into one tree (61 at 227
bytes for the complete key); red, green and blue extracted before the arms
11; `pixel = red | green | blue` after the arms 110 (216 bytes, blue ORed
first and the key spilled); the key reusing the `key` parameter 110; green
computed before the pixel load 95; `pixel |= green; pixel |= blue` as two
statements and a separate `blue` local 119 (the same code).

2026-12-20 (strict 119 of 220): retail tests Unlock's result with `jne` to a
`return found` block placed after the `return 0` it shares with the Lock
failure. Probed with [CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule)'s
bare-return rows. `if (Unlock) return found;` falling out of the `if (bits)`
block to the final `return 0` gives 116 at 218 bytes, with `return found`
first and `je` (also with `!= 0`). The same with its own `return 0` after it
gives 119 (220 bytes, the same blocks).
`if (Unlock == 0) found = 0; return found;` gives 15. No form gives retail's
block order without the if-conversion, and it stays.

## UI animation texture connections

The cursor and loading-dialog texture calls now use the existing `UIAnim`
implementations in `gameui.cpp`. This supplies two previously incompatible
external spellings without adding implementations or storage.

| Consumer | Retail call | Existing provider | Complete bytes |
|---|---:|---|---:|
| `GUICursor::RenderPost3D` | `0x0048517a` | `UIAnim::AdvancePastSounds`, `0x004730b0` | 46 |
| `LoadingDlg::HandleEvent` | `0x004511bf` | `UIAnim::GetCurrentTexture`, `0x00472f90` | 20 |

Each receiver is cast at the call boundary. The actual `TextureMap*` return
is converted to the existing 32-bit integer field or argument. Authentic
VC6 emits the same complete 27-byte cursor caller and 582-byte loading
handler. The provisional cursor and dialog-image declarations remain;
this change does not assert complete equivalence between those views and
all of `UIAnim`.

### Receiver and return evidence

The raw UIAnim COL at `0x0055c410` identifies its primary vtable
`0x00552ccc`, with UIAnim and BaseObject at offset zero. The complete
82-byte constructor at `0x00472e30` installs that table. The resource loader
allocates `0xf8` bytes at `0x0046ba99`, passes the returned primary pointer
to that constructor at `0x0046babc`, stores it in the dialog image table at
`0x0046bad5`, and transfers that same pointer into the named section record
at `0x0046bc50`. The loader is still a nonexact candidate; these claims use
its decoded retail instructions, not a claim that its full source matches.

The existing strict 109-byte `UIDialog::FindSectionObject` returns that
section object. The loading handler asks for `BlueBar`, passes the returned
pointer directly as ECX to the texture getter, then passes EAX unchanged to
the progress-bar texture setter. Named sections may also contain sounds or
controls; the image interpretation is specific to this resource use.

For cursors, the resource loader resolves `MouseAnim` into control field
`+0x180`, and the default animation into dialog field `+0x95c`. The complete
543-byte retail dialog tick selects one of those pointers and passes it to
`GUIUser::SetCursorAnimation`. The strict 89-byte GUIUser method and 17-byte
GUICursor setter preserve it in cursor field `+0x5c`. The render caller loads
that field directly into ECX. Accessed cursor-view fields `+8`, `+0xc`,
`+0x10`, and `+0x20` agree with the actual animation fields. This evidence
supports the narrow primary-pointer connection; resource names and semantic
member names do not establish an original class declaration.

### Complete-object preservation

A local `GameUi.h` include gives GUIManager the genuine declaration.
DlgProcs already has it. No shared header, constructor, virtual slot,
initializer or storage definition changes.

Same-path baseline and candidate compilation preserves all nondebug bytes,
section flags, relocation addends and resolved destinations under exactly
these two method-name substitutions:

| Object | Sections | Relocations |
|---|---:|---:|
| GUIManager | 201 | 833 |
| DlgProcs | 420 | 3,040 |
| GUIManagerNearMisses | 209 | 871 |
| DlgProcsNearMisses | 557 | 4,152 |
| Total | 1,387 | 8,896 |

GUIManager.cpp has since absorbed the aggregate's two near misses; the
current pins are GUIManager 208/871, DlgProcs 421/3,043 and
DlgProcsNearMisses 558/4,155 (1,187 sections, 8,069 relocations).
dlgprocs.cpp has since absorbed the sample's four bodies in retail order;
the pins are now GUIManager 208/871 and DlgProcs 557/4,155 (765 sections,
5,026 relocations).

Both published aggregates compile without prerequisite fixes. No function
extent or partial score changes. All seven existing DlgProcs partial pins
remain unchanged. The complete-object retained pins normalize only the
checkout prefix and lexical path separators of the four named source paths,
`ContainerList.h` (and, while it existed, the aggregate's included
`GuiScreenTexture.cpp`); no section is omitted.
The independent same-path proof requires no filename normalization.

`tests/test_ui_connections.py` performs **199 strict comparisons**:
193 existing affected cases, five complete provider/producer methods, and
the extracted getter. The extracted getter must also have identical bytes
and relocations to the actual full GameUi object, and no imports, storage or
CRT initializer. The test verifies raw RTTI, allocation and pointer
propagation, both retail call sites and all four corresponding COFF calls.
Private reproduction evidence is under `work/connections52/uianim/`.

### Native getter validation

The retained fixture executes the actual separately compiled getter and
its untouched 20-byte retail counterpart. There are no dependency redirects
for this function. It checks **3,067 cases**, including **41 access violations**
with independent read-address and access-kind assertions:

- 3,000 combinations of 50 frame indices, six sound-discriminator values,
  five raw texture-pointer values, and separate or shared backing-page placement;
- 66 accessible frame-prefix cases, from zero through 32 bytes, with sound
  and image discriminators where the relevant field is writable;
- one invalid animation receiver.

The independent return oracle requires null exactly for sound discriminator
one. Both complete prepared pages must remain unchanged, including after
the retail run before invoking source. Guard cases distinguish the sound
field read from the later texture-pointer read; sound frames avoid that
second access. The fixture pins the actual class sizes, accessed offsets
and four-byte member-pointer representation.

These are finite observations on prepared raw storage. No UIAnim/UIFrame
constructor, renderer, GUI lifetime or arbitrary invalid pointer behavior
is claimed. The two page placements do not constitute overlapping object
lifetimes. `AdvancePastSounds` and its 200-byte `Advance` helper are checked
as complete strict bodies, but their sound/clock execution is deliberately
not simulated. Full sound playback and timing lifecycle remain separate
validation work.

Run with authentic native VC6 and the private retail image:

```powershell
$env:PYTHONPATH = '.;tests'
python tests/test_ui_connections.py -v
```

`VC6_ROOT` and `MCM2_EXE` must point to the verified compiler and retail
inputs. This connection does not establish that startup, menus or racing
are operational.

## Edit-box release and redraw methods

`gameui.cpp` defines these two UIEditBox methods as ordinary C++, with the
class's other methods (`UIEditBoxEvents.cpp` until W4 U5). The unit is
provisional, the class's unit: both bodies are identical-code folds, so their
addresses place no owner and their places in the file are unknown (each keeps
an `//! order` tag; UpdateNeedsRedraw precedes Draw, as UIStaticText's does,
and ButtonUp follows ButtonDown). gameui.cpp holds every other out-of-line
UIEditBox method and emits the class's primary table.
The class's primary table `0x00552de8` independently identifies slot 56
`ButtonUp` at `0x00474b10` (144 bytes) and slot 38 `UpdateNeedsRedraw` at
`0x00479100` (107 bytes). Its complete-object locator and retail base descriptors
place UIControl, GameObject and BaseObject at nonvirtual offset zero. The
compiled GameUi translation unit selects these exact UIEditBox symbols.

The bodies are folded with UIScrollCtl::ButtonUp and
UIStaticText::UpdateNeedsRedraw respectively. Their existing readable source
provides the reconstruction, with only the qualified class names changed.
Full independent byte checks establish both UIEditBox methods under VC6 SP3;
shared addresses alone do not establish class identity. No alias, wrapper or
alternate receiver replaces either definition.

ButtonUp reports a command when the edit box is hovered, argument zero is
supplied and its current state is two. It initializes seven event fields and
dispatches to the owning dialog. A handled event returns one; otherwise the
real UIControl::ButtonUp runs. That base method rechecks current hover/state,
calls virtual SetState and PlayControlSound when appropriate, clears heldButton
and returns zero. The owner is reloaded after SetState, so callback changes can
affect the subsequent sound argument. No event cleanup or extra field
initialization is invented.

UpdateNeedsRedraw calls the actual anchor-chain helper before considering the
control's hidden/empty status. Hidden or empty controls, or those with a hidden
or transitioning final anchor, decrement redrawFrames. A negative result is
clamped to zero and sets needsRedraw. Other fields remain unchanged. Native
checks include VC6's emitted wrap behavior at INT_MIN; this does not claim
portable signed-overflow semantics or safe traversal of cyclic anchor chains.

The [retained test](../tests/test_ui_edit_events.py) proves both complete methods,
both retail/compiled primary slots, and five real helper bodies. Each method and
helper is checked in the complete production GameUi object and in a separately
compiled copy of its unchanged source: ButtonUp (84 bytes), FindLastAnchor (32),
GetName (7), SetState (18) and RequestRedraw (21). The two methods call only
GetName, UIControl::ButtonUp and FindLastAnchor. The native cases below run that
copy, since gameui.obj does not link on its own.

**4,992 native cases pass.** The 3,840 release cases exercise hovered/unhovered
states, signed argument extremes, handled/unhandled results, event mutations of
hover/state/owner, owner changes during SetState, and exceptions at dialog,
state and sound callbacks. Actual SetState invokes a forwarding virtual
RequestRedraw observer that executes the actual helper. Dialog dispatch and
sound are scripted boundaries; only initialized event fields are inspected.
The 1,152 redraw cases cover text presence/length, hidden state, zero through
three anchors, final-anchor flags, signed counter boundaries and complete
guarded storage. Independent expectations check return values, callback counts,
sound arguments and every changed byte, including state retained on exceptions.

Calls use prepared storage with actual headers and explicit layout assertions;
this does not establish a constructed control lifecycle, real dialog behavior,
audio or rendered menus. No retail code is executed by the production source.

Before the game linked, the isolated real build
`work/game-build/build-_6pth9ao/report.json` compiled 225 translation units and
removed exactly these two missing names, **346 → 344**, without new unresolved
symbols. Existing source objects were unchanged by adding the separate provider.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_ui_edit_events.py -v
```
