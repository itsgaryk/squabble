# Controls

Squabble reads input the way the Xbox 360 game did: through the XBJam input
manager (`src/input/InputManager.*`, reconstructed from 0x82216258), which sees
up to four controllers. On top of the console's pads, Squabble adds keyboard
and mouse on desktop and touch on phones, tablets and the web.

## Controllers

Any controller SDL3 knows as a gamepad works (Xbox, PlayStation, Switch Pro,
most generic pads). Up to four are used, one per local player.

* A controller takes the slot SDL suggests for it (on Windows, its XInput
  number) if that slot is free, otherwise the lowest free slot. It keeps the
  slot until it is unplugged. The slot is shown on the controller's player LEDs
  where it has them.
* Buttons are matched by position, so the bottom face button is always A, the
  right one B, the left one X and the top one Y, whatever is printed on them.
* Dead zone: 8689/32767 (about 27%) on both sticks and both triggers, as in the
  original. Stick and trigger "button" flags need 90% travel.
* The game makes the controller that pressed Start the active pad: it receives
  rumble, owns the keyboard, and in a game the other pads are locked out.
* Rumble follows the original tactile feedback patterns (`CTactileFeedback`)
  and can be turned off with the vibration option of the player profile.

## Keyboard and mouse (desktop)

Keyboard and mouse act as one more controller, virtual pad 0. If a real
controller also sits in slot 0, both work at the same time.

| Pad input | Keys |
| --- | --- |
| D-pad | Arrow keys |
| A (confirm) | Enter, keypad Enter, Space |
| B (back) | Escape (see below), right mouse button |
| X | Tab |
| Y | Left or right Ctrl |
| Start | Escape (see below), Pause |
| Back | Escape |
| Left / right shoulder | `-` / `=` (keypad `-` / `+`) |
| Left / right trigger | `[` / `]` |
| Left / right stick click | F3 / F4 |

Escape is one key for Back and Start. In the menus it goes back. In a match it goes back from a chosen squad, a
transfer or a box that asks, and otherwise opens the pause menu, also while a word is being made. One press never does
both.

Letter keys are never bound to pad buttons, because they are used to type
words. As on the console with a chatpad or USB keyboard, the keyboard also
sends key strokes to the game: the letters A to Z (layout aware), Enter,
Backspace, Delete, Page Down, End and the arrow keys. Key strokes count only
while there is an active pad.

While a word is being made, Enter submits it and Space (or A) takes the letter under the cursor.

During a match these keys do the same as the buttons on the screen:

| Button | Key |
| --- | --- |
| End Turn | E |
| Deselect, Cancel | Escape |
| Pause | Escape, when there is nothing to deselect or cancel |
| Confirm (moving troops) | Enter |
| Submit | Enter |
| Backspace | Backspace |
| Shuffle, and Call Backup while it can be called | Tab |
| Clear | Delete |
| The other page of the match review | Tab |

On the name screen (Settings, Name) the keyboard types: only the arrows and Escape act as pad
buttons, Backspace deletes and Enter finishes. A pad or the mouse picks the keys on the screen; X
deletes, Y is a space, Start finishes and B leaves the name as it was.

F11 switches between the window and full screen, also in a browser. It is not a pad button.

The left mouse button and mouse movement are sent to the UI as pointer events
(see below).

## Touch (phones, tablets, web) and mouse pointer

Touch and the left mouse button feed `XBJam::CPointerInput`
(`src/input/PointerInput.h`), a queue of pointer events for the UI:

| Event | When |
| --- | --- |
| Down, Move, Up | raw finger or mouse button changes |
| Tap | released within 0.35 s, moved less than 2% of the window |
| DragBegin, Drag, DragEnd | moved 2% of the window or more while held |
| Cancel | touch cancelled or the window lost focus |

Positions are normalised to the window (0 to 1 from the top left), and each
finger keeps its own id.

A finger that goes down presses what it touches, as the left mouse button does: menus, prompts, territories and
letters. A tap on a menu item both chooses and presses it. On touch screens the web page puts a full screen button in
the upper right corner of the picture. Back and pause are the game's own buttons (below).

### Buttons of the match

The match shows the original's prompts (A, B, X, Y) while a controller is used. After a key, a mouse or a finger
(`src/input/InputKind.h`) it shows buttons instead (`src/ui/CornerButtons.h`), the main one on the lower right and the
others on the left. The Controls pages name their keys.

End Turn and Concede open a box that asks first (`src/ui/ConfirmBox.h`): A, Enter or its button says yes, and B, Escape
or Cancel goes back. The clock goes on meanwhile.

### Buttons of the menus

The menus do the same (`EFooter` in `src/ui/Button.h`): Back (Escape) is a button on the lower left, and there is a
main one (Enter) only under the lists that turn and on the screen that starts a match, where Shuffle (Tab) stands
beside it. The help pages turn with Previous and Next (Left, Right).

## Changing the bindings

The defaults are the table `DefaultKeyBindings()` in
`src/input/SdlInputDevices.cpp`. `XBJam::InstallInputManager(SInputOptions)`
chooses the keyboard's virtual pad (`keyboardPad`, `-1` to turn the keyboard
off) and whether pointer events are produced.
