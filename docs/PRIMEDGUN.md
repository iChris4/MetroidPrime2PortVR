## The map on a click of the right stick (2026-12-26)

Asked for by the player: a click of the right stick opens the map, the prompts and messages say so,
and a setting gives the click back to the quick panel (visors, map, pause).

- The click opens the map when the stick is let go, on foot and as the Morph Ball, and closes it
  again, as Z does on the GameCube pad. Held for a second it still sets the height, on foot only.
- RIGHT STICK CLICK (MAP or QUICK PANEL): VR menu > CONTROL, VR Settings > Controls, both launchers,
  the F1 window, `vr_right_stick_click` in the settings file. The rule is
  `platform/include/vr/vr_stick_click.h` (`port_vr_stick_click_tests`).
- **While the near-head visor gesture is off, the click opens the panel, whatever the setting**: the
  panel is then the only way to the visors. The VR menu's row says so. The gesture was
  off by default since 2026-12-11; at the player's wish it is on now, so that a new player's click
  opens the map. A settings file keeps what it says.
- A custom controller layout has a Map control of its own and keeps the panel on its other one.
- The message about the map reads "Click the right stick (picture) to access the map. When you're
  finished, click it again to resume play.", and Exit on the map shows the clicked stick. Both
  follow the setting (`vr_control_names.h`, `vr_hint_text.h`).

Checked on the PC with a stand-in headset: map, Morph Ball, hold, panel, gesture off, left-handed,
and both pages of the message. Confirmed by the player in the headset (2026-12-26).

## The menu trees in 3D, VR Settings, a quicker menu stick, Quit Game (2026-12-26)

Asked for by the player: lines between the options that are three-dimensional, to make finding one's
way easier, the VR settings in the game's own Options, a menu that answers the stick at once, and a
Quit Game that closes the game.

**The pause menu's data network** always was a ball of nodes that the stick turns, with the nearest
one selected. In the headset it was flat on the menu's screen, so only its turning said which one
that was. Now it stands there in 3D, as the inventory's models do (`PortVr::VrPauseModel3D`), in its
true proportions: the selected node is some 50 cm nearer than the farthest.

- The lines are round rods, thicker the nearer they are (`include/MetroidPrime/PortTreeRod.hpp`).
  The one to the node that A opens is the brightest. The game's own thin lines were tried in 3D, at
  the player's wish, and shimmered in the headset.
- The game dims the far side with fog, which reads the flat picture's depth. In 3D each node and rod
  end takes it with its own color (`PortTreeLight`, `CPauseScreen.cpp`).
- The settings' boxes and sliders stand at their node. Scans and the inventory's models are as
  before.

**The title's Main Menu** is the same kind of ball, over movies on the big flat screen. The screen
stays where it is, but each eye now gets its own picture of it, and in those the ball, its lines and
its names stand in depth before the screen, the farthest node on it. Everything else in the two
pictures is the same, so it lies on the screen as before. The lines are the game's own thin ones,
which the player preferred here.

- `PortVr::VrTitleModel3D` marks what has depth: the network, and what stands at its nodes, the
  names and the settings' boxes (`CScriptFrontEndDataNetwork::PortStandsAtNode`).
- `PrimeVRPolicySetStereoScreen` asks for the two pictures, `BuildScreenEyes`
  (`openxr_integration.cpp`) looks from each eye through the screen's edges, and all four graphics
  backends hand them over as two quads, one per eye (`OpenXRScreenQuadLayers`).

**VR Settings** is a new node under Options while the headset runs: Movement, Controls, Aiming,
Visor and Display, 46 settings in all, everything a player changes by feel. Prime 1 has the same as
VR Options. They are nodes of the game's own tree, so they turn and open as its menus and sliders
do: A keeps a choice, B puts it back, a sentence at the bottom says what it does, and each group has
its Restore Defaults.

- `platform/include/vr/vr_options.h`: the list, whose steps, limits and text are the VR menu's
  (`port_vr_options_tests`).
- `CPortVrOption`: how a menu of the game's shows, sets and puts back one of them.
- `CPortVrScanTree`: the nodes, added when the pause menu has read its tree.
- Names behind the center fade, so the ones in front read clearly.

**The title's Options** has the same VR Settings, beside the save slots. The title's menus are
objects of its level, several for each node with its name, value and box, and the level has nearly
as many as the game can hold. So these nodes have none (`CPortTitleVrOptions`): the title's network
has them in its list, where it lays them out, turns and opens them as the others, and they are drawn
with the font, the box, the arrows and the slider of the level's own options. What the setting does
stands under the bar with the menu's title. Without a headset the title is as before.

**No Display page**: brightness, position and stretch set the GameCube's video output, which nothing
reads in the port. It is gone from the pause menu's Options and the title's, with or without a
headset.

**The stick**, as in Prime 1: tables and the title's menus needed nearly the full push, and a
slanted one never moved them. Now less than half a push is enough, and a held direction repeats
sooner (`platform/include/port_menu_stick.h`, `port_menu_stick_tests`).

**Quit Game** closes the game after Yes, saving the settings. It went back to the title.

Original Experience keeps the game's own stick and way back to the title.

Checked in the stand-in headset, both eyes: the first level, Inventory, Options and its settings, VR
Settings in the pause menu and in the title (keeping, putting back, sliders, Restore Defaults), the
title's Main Menu and Options, and Quit Game (the game ends cleanly). On a Quest 3 on the desk: the
title's two eyes. The logbook's scans were not opened: the test save has none. `ctest -L port`: all
pass. The Main Menu in 3D, VR Settings in the pause menu and in the title, and the choice of lines
in both: confirmed by the player in the headset (2026-12-26).

The shader list has the new menus' draws, the title's two eyes among them, and the rest of the
player's sessions since the last one, from the Quest and the PC captures: 19964 to 20092 rows.

## The Quest controllers' buttons in the prompts (2026-12-25)

Asked for by the player: button prompts that look like the Quest controllers' buttons. While the VR
controllers have the pad, every prompt the game shows as a GameCube button is now one of theirs:
a black round button with a thin white letter, the menu button, the triggers, the grips (squeeze
marks beside the letter) and the thumbsticks with their directions and clicks. In the menus, the
map, the pause screen, the log book, the message and scan boxes, the skip prompt and the title menu,
and inside the messages: "Press (X) to turn into the Morph Ball" shows the button. Prime 1 has the
same.

- `tools/quest_icons.py` draws them, with no font and none of Meta's artwork.
  `tools/make_prompt_glyphs.py` writes them as `textures/bindings/quest_*.dds`.
- `platform/include/vr/vr_prompt_icons.h`: which picture a control has. The PSVR2's names in a
  custom layout take the PlayStation set, the Steam Frame's D-pad the Steam Deck's. A control
  without a letter of its own (the Vive wands' buttons, the Index's left A and B) keeps its words.
- `vr_hint_text.h`, `MenuControl`: which control does what a menu's GameCube button does. It is the
  player's own layout, so with a custom one the prompts follow.
- A picture in a message is a texture id of the port's own (`DEAE0xxx`, on no disc): `CTextParser`
  makes a clear texture for it, and `PortPrompts` puts the icon on.

"Button glyphs" set to one set by hand still wins, and Original Experience shows the game's art.

The boxes' A sits on the game's teal disc on other controllers; here the disc is dark, as the button
is. Echoes draws its text about a seventh wider than its font, so a picture in a text is made
narrower to come out round.

The title menu's "Erase File" and "Exit Game" are Z, which no VR control pressed there. Erase File
is the right stick's click now, as that is the way to the map in play. Exit Game, a held Z, is B
held for the same 1.5 s, and the line reads "Hold to Exit" (`platform/include/vr/vr_exit_hold.h`; a
custom layout's own way back). A tap of B still goes back to the title.

A trigger or a grip in a message is named with its picture after the name: "Press and hold the left
trigger (L) to lock on. Release (L) to stop." The second time, and where the game gave no verb, the
picture stands alone: "Use the Beam (R) to open doors." The first version had the names in words
only, which the player missed at a door in Prime 1. The sticks stay in words.

In the pause screen's bar A, B and the grip hung lower than Y and the sticks: those are cropped, and
the port's place for a picture among words moves a cropped one less. Alone on its line it keeps the
game's own place in VR, and the bar is level (`CImageInstruction.cpp`).

Checked in the stand-in headset: the HUD's hints, message boxes, the map, the pause screen's network
and inventory, the skip prompt, the title menu, B there tapped and held, its file screen and Erase
File. `ctest -L port`: all pass. Tests: `port_vr_prompt_icons_tests`, `port_vr_hint_text_tests`,
`port_vr_exit_hold_tests`. Confirmed by the player in the headset (2026-12-25).

## Hints, item boxes and descriptions in the VR controls' words (2026-12-25)

The game's messages show the GameCube pad's buttons as pictures. While the VR controllers have the
pad they now name what does the same in the headset, with the player's own settings: either hand,
JUMP, the near-head gesture or the quick panel, the dodge flick, a custom layout, Vive or Index
controls. "Tap A or push the right stick up to jump.", "Hold B and point the cannon left to switch
to the Light Beam.", "Press the right grip (R) to fire." The hints on the HUD, the item boxes and
the inventory's descriptions: 83 strings, and the three of the first scan tutorial. Prime 1 has the
same.

- `platform/include/vr/vr_control_names.h`: what a control is called and which one does what, from
  the settings.
- `platform/include/vr/vr_hint_text.h`: puts the names in the place of the pictures, with the words
  around them made to fit ("press", "push", "hold ... and point"). A few messages have no matching
  control and get words of the port's own: jump, looking around, the dash, the map.
- `platform/include/vr/vr_hint_table.h`: the strings, by table and place. The port holds no text of
  the game's. `CStringTable::GetString` asks for them (`PortVr::VrHintText`), so every screen that
  shows one follows, and the log says each new wording ("[vr] hint").
- `platform/include/vr/vr_scan_tutorial.h`: the scan tutorial of `01_temple_hive01`, from Prime 1.
  It waits for the visors' D-pad press, which the quick scan and the quick panel never make, so a
  visor counts as its button from the moment it shows (`CScriptControllerAction`,
  `PortVisorPicked`). Not from the start of the change: letting go of a quick scan ends the scan
  and starts the change in one update, before the relay that ends the tutorial has run, and it
  began anew.

The names take more room than the pictures, and the longest item boxes ran over the frame. In VR a
page of four lines or more is set smaller until it fits (`CMessageScreen::PortFitPage`).

English only: a text in another language keeps its words and gets pictures of the headset's buttons
(the entry above). The flat game and Original Experience keep the game's.

The VR controls' labels had the Dark and Echo Visors the wrong way round: right is Dark, down is
Echo. The controls themselves were right.

Checked over every listed string of the USA disc in seven layouts, and in the stand-in headset: the
scan tutorial with the quick scan and without the gesture, hints on the HUD, seven item boxes in a
row, the visors' directions. `ctest -L port`: all pass. Tests: `port_vr_hint_text_tests`,
`port_vr_scan_tutorial_tests`. Confirmed by the player in the headset (2026-12-25).

## JUMP: the right stick, the A button or both (2026-12-24)

Asked for by the player: a choice of what jumps on foot, the right stick pushed up, the A button,
or either of them. There was only the VR menu's A BUTTON JUMP, which took the stick's jump away,
and neither launcher showed it.

It is now JUMP in the VR menu's CONTROL tab: RIGHT STICK UP, A BUTTON or BOTH, which is the default
since the player tried it. "Jump" is in the PC and Quest launchers above "Morph Ball jump", and in
the F1 window's VR tab. With the cannon in the left hand the button is X, and the stick is the one
that looks. A custom controller layout uses its own two jump controls, as before
(`platform/include/vr/vr_jump_control.h`).

The setting keeps the switch's name in the file, `vr_combat_jump_use_primary_button`, and its 0
and 1; "both" is new. Older files and an imported PrimedGun.ini keep their meaning, so a player who
has settings from before keeps the stick alone until JUMP is changed.

The A button also closes the message boxes. Held on past that it made her jump as play went on; it
now has to be let go first (`JumpControl::ButtonGate`).

The Screw Attack's further jumps and the Rezbit reboot's "does A jump" follow the setting too.

Checked on the PC in the stand-in headset (Sand Hall): in each of the three settings the stick and
the button were pressed in turn, and she jumped with the ones the setting names and no other. The
Screw Attack starts and goes on with them too, in BOTH with either. Tests: `port_vr_jump_control`,
and the launcher's, the menu's and the Rezbit reboot's. Confirmed by the player in the headset
(2026-12-25), before the default and the held button changed.

## Recenter, A on the scan text, quick scan (2026-12-24)

Three requests by the player, the same in both PrimedGun forks.

**RECENTER in the VR menu.** The Quest recenters with its own button; on a PC that depends on the
runtime. The menu's title row now has RECENTER on every tab, on PC and Quest. The button is not
where the player should look, so it counts down three seconds first ("LOOK AHEAD 3"), also with the
menu closed again. Then the game's forward is where the head faces, and its place and height the
head's, as after the Quest's own. The F1 window's VR tab has the same button, without the wait.

The application's reference space is made again with its origin under the head
(`platform/include/vr/vr_recenter.h`, `OpenXRIntegration::ServiceRecenter`), so the world, the
anchored screens and the floating menu follow at once. That happens between two frames with none in
flight: one is finished first with pipelined rendering. A calibrated height moves to where the head
is and is still kept across the menus. When the headset recenters by itself afterwards, the app's
own offset is dropped. `OpenXRRequestRecenter` existed before, but nothing called it and it moved
the place only.

**The A button on a scan's text.** The game shows its A there and reads the pad's, which on the VR
controllers is the cannon's trigger. While the text is up, the A button now turns it too (a custom
layout's Confirm); the trigger still does. A press made for the text does nothing else until it is
let go, so it cannot make Samus jump (`platform/include/vr/vr_scan_text.h`).

**A quick scan at the head.** With the near-head visor gesture on, scanning took the stick to the
left, a wait, and then the trigger. The off hand's trigger pressed at the head now does it all
(`platform/include/vr/vr_quick_scan.h`): the Scan Visor comes up, the first thing to scan is locked
as soon as the visor is there, and another when that lock ends. The hand may come down meanwhile.
Letting go returns to the Combat Visor at once, also in the middle of the change. Shooting ends it
as it ends the Scan Visor, and the trigger is a lock-on again. `CPlayer::UpdateVisorState` takes the
visor from the pad code; the lock-on toggle option stands aside meanwhile. Trigger presses away from
the head are what they were.

Checked on the PC in the stand-in headset (Sand Hall): the Scan Visor 0.22 seconds after the press
and the lock as soon as something is in view, the Combat Visor 0.25 after letting go. A turned the
three pages of a door's text, and held while the text closed it did not jump. Head turned, moved
and lowered, then RECENTER: the view is the one from before, and again after the headset's own.
The same with the lock-on toggle on and a custom layout that has Confirm on the jump button; the
gesture's stick still picks visors. A height calibrated before is right after RECENTER with the
head lower. On the title screen RECENTER moves the virtual screen and the floating menu in front
of the player. Tests: `port_vr_quick_scan`, `port_vr_scan_text`, `port_vr_recenter`, and the
menu's. No new draws. The player confirmed all three.

## Sandbats can be scanned, and swarms and Ing goop move evenly (2026-12-24)

Three reports by the player.

**Scanning a Sandbat.** A swarm is one object that lends its target point to one of its creatures,
the one nearest the middle of the first-person camera, and drops it as soon as it is more than 22.5
degrees off that camera's axis. On the TV the camera turns with the locked creature. In the headset
a scan lock holds the body still while the head turns, so a bat flew out of the cone at once and the
scan broke off. `CSwarmBasics` (Sandbats, War Wasps) and `CBacteriaSwarm` now ask the headset first
(`PortVr::VrSwarmTarget`, the rules in `platform/include/vr/vr_swarm_lock.h`):

- The creature is the one nearest the ray the player targets with: the head's, or the cannon's.
- A scan lock keeps its creature until the scan ends, wherever it flies, also straight overhead
  (`CPlayer::ValidateOrbitTargetId` ended a lock on a target too steeply above). If it dies, the
  scan goes on with another.
- A combat lock still ends when its creature dies or goes behind a wall, as in the game.

**Goop and swarms that jerk.** The game moves these things sixty times a second and the headset
draws 72, 90 or 120 pictures, so actors are drawn between their last two ticks. An Ing's goop
(`CCollisionTracker`) and a swarm are single actors with many moving parts: the parts kept to the
ticks, and the goop's strands, which lie still on the ground, were dragged along with the actor.
Each strand is now drawn part of a tick back along its own path (`PortPathStepBack`), and each
creature of a skinned swarm between its own last two places. The goop's particles are no longer
dragged either. The flat game gets the same with smoothed frames on.

**Text at the edge of the view.** "Press F1 or Back + Start for settings" shows in the picture's top
left corner for eight seconds after a launch. In the headset that corner lies at the edge of the
view, and the settings it names are the window's. It no longer shows there.

Checked on the PC in the stand-in headset. Sandbats in Sand Hall, with the head following one bat:
every lock broke after about 0.3 seconds before, and the scan took ten presses; now one press does
it. At 60 ticks and 90 pictures a second, how much the step from one picture to the next varies fell
from about 8 cm to 0.6 for an Ing's goop, from 3.5 to 0.3 for a small one and from 17 to 2 for the
bats. `tests/port_vr_swarm_lock.cpp` and `tests/port_presentation_rules.cpp` cover the rules. No new
draws. The player confirmed all three in the headset.

## The Scan Visor's lines stay level too (2026-12-24)

Asked for by the player after the Echo Visor's (below): the scan lines over what can be scanned also
turned and tilted with the head. `CCubeRenderer::DrawScanVisor` laid them across the picture; in the
headset they now go round the viewer, level with the horizon and as fine as on the TV (they were
more than twice as coarse):

- The coloured lines are drawn on the sphere of the Echo Visor's lines. Each eye takes the colour
  from its own picture, so they still end at the edge of what they cover.
- Inside the scan window the gaps are filled as well. The window hangs in front of the head and its
  gaps no longer are a rectangle of the same pattern, so the window is first marked in the picture's
  alpha, then the lines are drawn again, two rows further, where that mark is. Only the part of the
  sphere around the window (`VrHeadLockedRectCone`) is drawn this second time: all of it would be
  one more pass over the whole view, and the Scan Visor already keeps a Quest 3 busy.
- The faint bars that run down the view go round the viewer too, one every sixty degrees of height,
  so that one is always in view. They no longer shift with the view's pitch, which on the TV held
  them in place.

The flat game is unchanged. Prime 1's Scan Visor has no such lines.

Checked on the PC in the stand-in headset with time stopped, at the landing site: a picture with the
head turned, looking down or tilted 25 degrees, turned back onto the one straight ahead, matched by
0.12 to 0.28 before and matches by 0.975 to 0.997 now. Also straight up and down, behind, the
desktop's picture, and the window's edges in both eyes. The Echo Visor and the bubbles, which share
the code, still match as before. The shader list has the new draws, the Quest's rows among them:
19964 rows, and no shader missing from an empty cache. A short desk run on a Quest 3, before the
second pass was cut down, drew it all in both eyes at 72 FPS, with the GPU at 96% (12.4 ms a frame,
5.8 without the visor); not measured since. The player confirmed it in the headset.

## The Echo Visor's lines and the light bubbles' ripple stay put (2026-12-24)

Reported by the player: the Echo Visor's scan lines follow the head, where the pause screens' lines
stay level with the horizon, and so does the ripple in a light bubble of Dark Aether seen from
outside.

Both are patterns the game lays across the whole picture (`CCubeRenderer::DrawScreenFilter` and
`DrawDarkWorldFilter`): the visor's ramp texture, and the noise that bends the picture behind a
bubble. Each eye's picture got them at the same place, so they turned with the head, and the ripple
slid over the bubble. In the headset they are now drawn on a sphere around the viewer that is fixed
in the world (`PortDrawWorldBand`, on `AURORA_STEREO_ROUTE_SKY`, as the pause screens' lines):

- The lines are level all round, half a degree each as on the TV.
- The noise goes by direction. Its grain and how far it bends the picture are the TV's angles; both
  were more than twice that before. It bends along the horizon, also with the head tilted. Each eye
  still bends its own picture, through a screen-projecting texture matrix.

The arithmetic is in `platform/include/vr/vr_screen_pattern.h`. The flat game is unchanged. Prime 1
has neither the visor nor the bubbles.

Checked on the PC in the stand-in headset with time stopped: a picture with the head turned 15
degrees, looking 15 degrees up or tilted 25, turned back onto the one straight ahead. The lines were
unrelated before (correlation 0) and match now (0.997 to 0.999). Inside a bubble the match went from
0.94 to 0.99, about what resampling leaves. Also looking straight up and down, turning with the
stick, and from inside a bubble. The bubbles' draw is a new shader: its rows, the Quest's among
them, and the ones the test rooms brought are in the shader list, which now has 19946. The player
confirmed both.

## The radar turns with the head (2026-12-24)

Asked for by the player after the damage ring was made to follow the head: the radar on the
headset's HUD turned with Samus's body only. With the head turned, an enemy straight ahead was still
shown at the place it has from the body.

`CHudRadarInterface::Draw` takes its heading from the game camera, which keeps the body's facing in
the headset. It now asks for the head's (`PortVr::VrMapPlayerYaw`), as the minimap already does, so
up on the radar is where the player looks, also when looking up or down. Prime 1 has the same
change. The flat game is unchanged. Morph Ball has no radar.

Checked on the PC in the stand-in headset (Sanctuary Fortress, a Rezbit): the blips turn with the
head at 60, 90 and 180 degrees, also looking down, and with the body turned 60 degrees one way and
the head 60 the other the radar is the same as straight ahead. No new draws, so the shader list is
unchanged. The player confirmed it on PC.

## The damage ring at the HUD's depth, on the attacker's side (2026-12-24)

Reported by the player: the red arc round the view when Samus is hit shows at the wrong depth in VR.

The arc is part of a ring that `CSamusHud::Draw` draws flat (orthographic), on the HUD's head-locked
route. That route gives a flat draw the same place in both eyes' pictures, and those are not centred
alike: the arc was about 440 pixels away from where the eyes could join it. Same fault as the Rezbit
boot text had, same remedy: the ring is laid on the HUD's plane
(`AURORA_STEREO_ROUTE_HEAD_LOCKED_2D`), so it has the HUD's depth and follows HUD DISTANCE, HUD SIZE
and the HUD offsets. Two more things:

- The side was worked out from the game camera, which keeps the body's facing. With the head turned
  60 degrees left, a hit from where the body faces was shown straight ahead instead of to the right.
  It is now worked out from the head's view, and so is the HUD's jolt away from the hit.
- The ring's size followed the width of the flat picture, so the mirror window's shape changed it.
  In VR it has the TV's size against the HUD.

The flat game is unchanged. Prime 1 has no such ring. No new draws, so the shader list is unchanged.

For the check, the console's `hurt` takes `from <id>`, the object that hits, and a hit on the player
is dealt inside the update (`PortConsole::DealPlayerHits`). Before, the player lost the energy but
the game never reacted, because the update clears its damage record after the commands have run.

Checked on the PC in the stand-in headset: hits from all four sides, the head turned 60 and 90
degrees and looking down, the Echo and Dark Visors, HUD distances 0.03, 0.1 and 0.3. The ring's
shift between the eyes was 1 pixel against 441 for the energy bar; it is now within 3 pixels of the
bar's in the six pictures measured, at all three distances. The player confirmed it in the headset.

## The free arm goes away with the cannon in the Rezbit virus (2026-12-24)

Reported by the player: while a Rezbit's virus is in, the arm cannon is hidden, as the game means
it, but the free arm stays.

The game puts the cannon away and blocks it (`CPlayerGunBase::AddGunDrawBlock`, which a turret uses
too), and the free arm only knew menus, cutscenes and Morph Ball. `OffhandArm` now reads that block
(`PortIsDrawBlocked`) and goes and comes back with the cannon, in the cannon's own times: about an
eighth of a second out, 0.45 s in. It does so with the dissolve it already has toward the elbow,
moved along the arm to past the fingertips, so there are no new shaders. The Scan Visor only lowers
the cannon, and the arm stays there as before. With the quick panel open during the virus the arm
comes back, because its finger presses the panel.

Checked on the PC in the stand-in headset, tick by tick, with the cannon in either hand: both arms
are gone within eight ticks and back together after the reboot. The forearm's inner plates show for
a frame or two on the way. The player confirmed it in the headset.

## The Rezbit reboot is both triggers and A, without a jump (2026-12-24)

Reported by the player: the combination that clears a Rezbit's virus in VR (left trigger, right
trigger and jump, since 2026-11-04) makes Samus jump. The pad really carried the game's L + R + B
there, and B is the jump.

In VR it is now both triggers and the A button (X with the cannon in the left hand), on foot and in
Morph Ball, and the prompt says so: "Left trigger + Right trigger + A to reboot system." With a
custom layout the triggers are whatever locks and shoots. The code is
`platform/include/vr/vr_rezbit_reboot.h`:

- The combination no longer goes through the pad. `VrPadUpdate` reads the three controls and
  `CHintState` asks it (`PortVr::VrRezbitReboot`), so there is no B and no R to act on.
- A does nothing else while it is held with a trigger, from the first tenth of the trigger's travel,
  and until it is let go: no jump where A jumps (A BUTTON JUMP, a custom layout), no bomb.
  Where A jumps and is pressed before either trigger moves, that press is still a jump.
- Vive wands and Windows Mixed Reality controllers have no A. The jump control stays the third
  button there, held back the same way.
- The jump on the look stick works as usual while the virus is in.

A gamepad and the keyboard keep the game's own L + R + B, with its jump. Prime 1 has no Rezbits.
New test: `port_vr_rezbit_reboot_tests`.

Checked on the PC in the stand-in headset (Sanctuary Fortress, `rezbit start`), pressing its virtual
controls: the old combination rebooted and lifted Samus 3.73 m, a full jump; the new one reboots
with 0.00 m, by default, with A BUTTON JUMP on, on Vive wands and in Morph Ball (no bomb either).
One trigger with A, or both without it, does nothing, and ordinary jumps before and after still
reach 3.73 m. No new draws, so the shader list is unchanged. The player confirmed it in the headset.

## The Echo Visor's puzzle icons all round the player (2026-12-24)

Reported by the player: the icons of the Echo Visor puzzles (keys, locks, gates, targets) vanish
outside the original field of view and do not turn to the player properly in VR.

They are `CScriptHUDHint` objects, drawn by `CCompoundTargetReticle::DrawOrbitZoneGroup`. Three
things followed the body instead of the head:

- `CScriptHUDHint::Think` kept an icon only inside the game camera's view cone, with the TV's field
  of view. In VR it now keeps every icon of a visible area that the visor shows.
- All icons shared the view's rotation. Each now faces the head from its own place, upright, as the
  grapple points do; both use `PortVrFacingRotation`.
- Their size came from the body camera's forward depth, which is zero at the player's side and
  negative behind: an icon shrank to a dot there, and was upside down past it.
  `CalculateClampedScale` already measured from the head in the Scan Visor and with cannon targeting
  on. It now also does for these icons, with cannon targeting off.

The grapple points had the third fault as well, with cannon targeting off, and take the same fix.
Combat reticles keep their size rule, and the flat game is unchanged.

Checked on the PC in the stand-in headset, with the head on a gate with locks and keys (Sanctuary
Fortress, area 32) and on two grapple points (area 43) while the body turned away by up to 170
degrees: before, two locks were gone at 45 degrees and everything from 80; now each picture shows
the same icons. A desk run on the Quest shows them out to the edge of the lenses. The arithmetic is
covered by `port_vr_look_scan_tests`. No new draws, so the shader list is unchanged. The player
confirmed it in the headset.

## The Echo Visor's ripple at its size on the TV (2026-12-23)

Reported by the player: in the headset the Echo Visor's ripple looks a little displaced, as if
doubled, next to the desktop. Pictures of the same moments showed no fault between the eyes, neither
on the PC nor in the headset's own screen captures. Two other things were wrong, and one missing.

The game sizes the outlines and the scan lines, through which one sees the ripple, as a part of the
picture: 2 of 224 rows between an outline's samples, 4 of 448 rows per scan line. An eye's picture
takes in more than twice the height of the TV's, so on a Quest 3 both came out 2.2 times as coarse
and an outline filled the shape it should trace. `platform/include/vr/vr_screen_pattern.h` turns
such a part into the angle it covers on the TV, from the eyes' fields of view, one answer for both
eyes; `CCubeRenderer::DrawScreenFilter` uses it.

The ripple crosses a room in a few of the game's 60 ticks per second. The camera moves between ticks
on a faster display, but the ripple did not: at 90 Hz it stood still in one frame of three and
jumped in the next, which the eye sees twice. `CPlayer::PortEchoPulsePhasePresented` gives its place
for the moment being drawn, as the water's surface already has; the radar's ring uses it too. This
also applies to the flat game when it draws between ticks.

The sound waves round an enemy that the ripple passes, orange when it is hit, were never drawn, flat
or VR: `CEchoEmitter::DrawWaves` wrote its draw list's positions in the host's byte order. They are
big-endian now, drawn where the enemy itself is drawn between two ticks, and in VR as thin as on the
TV.

The player then found it better, but saw two projectiles for each one fired at the sky or at
something far away, parting as they flew. The outline filter does that, on a TV too: a point is
marked when the two points beside it on a diagonal are brighter than it, so a bright thing smaller
than their distance is marked on both sides of its place and never at it.

In VR the visor's effects (a shot and its rings, the rings of a hit, the muzzle's; the visor shows
no others) are now held back while the world is drawn, and the filter outlines the world without
them. They get a picture of their own, and outlines that lie on them instead of beside them: a point
is marked by how much brighter it is than the darkest of four points round it. So a wide ring is
traced along its two edges, and a small or far thing is one mark, where it is. The code is in
`platform/port_echo_effects.cpp`; it costs a second copy of the picture, only in frames with such an
effect.

The game's own outline draw also no longer takes over unused alpha settings from the draw before it.
Each combination was a pipeline of its own, 27 for one view, and a new one showed the picture
without its outlines until it was compiled.

Tests: `port_vr_screen_pattern_tests`. The flat game's picture with the visor on is the same to the
pixel as without the change to the effects. The two new draws and their eye versions are in the
shader list: 19892 to 19898 rows.

The player confirmed the ripple and the single projectile in the headset.

## The free arm is black inside too (2026-12-23)

In VR the arm that holds no cannon showed the scenery through itself: it dissolves toward the elbow,
and its inner side was never drawn. With the forearm behind the cannon black inside, the player
asked for the same on this arm.

`platform/include/vr/vr_arm_draw.h` now draws both arms in one order: black inside, a short soft
edge of it, then the armour, solid and dissolving. `CGunWeapon.cpp` and `OffhandArm::Render`
(`platform/vr/vr_offhand.cpp`) call it. Only the forearm goes on hiding what is behind it past the
black: on this arm that cut pieces out of the hand.

A bent wrist pushes the back of the hand into the forearm, where it showed inside the black.
`platform/include/port_offhand_plug.h` closes the inside of the forearm before the wrist when the
model is loaded: a face across the flattest closed ring of the model's own edges, 17 to 28 cm from
the elbow, that looks toward the hand, so that it is black from the elbow. It uses the model's own
corners and bones; in the Varia and Dark Suits the ring runs through surfaces with different bones,
so its corners move into one that has them. A replaced model is left alone, as before.

The inside is drawn with the plain model in every visor. Always on in VR, in every suit and for both
hands, with no setting; the flat game is unchanged. The same in both PrimedGun forks.

Tests: `port_offhand_repair_tests` (a made-up arm with and without a ring, and every arm model of a
disc given as a folder: each gets its plug, and nothing else changes). Looked at on the PC with a
temporary test pose, from the elbow with the wrist bent four ways, in the Varia, Dark and Light
Suits, mirrored, in the Dark and Echo Visors and across the cannon.

The shader list has the draws of the player's last session and this arm's new draws from the PC
captures: 19844 to 19892 rows. The player confirmed it in the headset, in both games.

## The arm cannon seen from behind, in the headset (2026-12-23)

Reported by the player, with a screenshot: from behind, one looks through the arm cannon's round
opening at its bright lining. On a television the suit's forearm plugs into it and the camera never
gets there. In VR that forearm dissolved within 8 cm behind the cannon, and it is an open, one-sided
tube, so it hid nothing. The player asked for more of the forearm, dissolving toward the elbow like
the other arm's, with a dark hollow inside.

`CGunWeapon`'s `PortDrawFadedCannonArm` now shows up to 20 cm of the forearm behind the elbow point
(less for a suit whose model is shorter), solid for 55% of it, then dissolving: the other arm's
rule. The arithmetic is in `platform/include/vr/vr_cannon_arm.h` and follows ARM / CANNON SIZE and
the world scale. The inside is the same model with its culling turned over
(`PortVr::ModelInsideScope`, which toggles, as left-handed play turns it already), drawn with the
engine's own black material. The black ends just past where the arm starts to dissolve: carried on
to the end it read as smoke round the arm. From there to just past the arm's end the inside writes
depth alone.

All of the inside comes before any of the outside. The edges of the armour's plates and grooves are
outsides as well, and in the first version, tried by the player, bits of them showed in the black.
What is drawn after the forearm's invisible inside is cut by it, so the free arm is drawn between
the cannon and the forearm: `CGunWeapon::PortSetBeforeForearm` lets `CPlayerGun::Render` do it at
that moment. Before the cannon it would lose its own dissolving half against it.

`platform/include/port_cannon_arm_close.h` closes the forearm when it is loaded, after the mirroring
of `port_cannon_repair.cpp`: the slit along the underside, 3 cm wide, the cuts between the plates,
and the front that plugs into the cannon, with layers turned away from each other, so that it is
black from the elbow and through the cannon alike. The layer seen from the elbow is a cup 1.2 cm
deep in the model, clear of the cannon's own edge, which flickered through a flat one. It narrows
with the arm: a straight one stood out of the skin by up to 3.5 mm, unseen here against the dark
ribs, but the Fusion Suit of Prime 1 showed it as black rectangles. A black collar goes on into the
cannon: a shot kicks the cannon back from the forearm, and its lining showed as a yellow line in the
gap. All of it is derived from the loaded model, with its own materials; a replaced model is left
alone, as before. The new faces cost at most 230 triangles.

The small grey triangle behind the cannon was the gun motion's model, a 1 cm placeholder that the
game draws where the forearm starts and its camera never sees. In VR it is not drawn.

The hologram of a beam change has a forearm of its own, longer than the cannon, and the two forearms
showed through each other: the messy part of the effect the player reported.
`platform/include/port_cannon_hologram.h` takes it out of the loaded model, by its bone, so the
hologram is the cannon and ends where the cannon does.

Between the two wipes, while the next beam loads, the game draws the hologram alone. With its
forearm gone, the arm behind the cannon vanished for those frames, as the player reported. In VR
`CPlayerGun::RenderGunWithHologram` now draws them like the wipes, with the suit's forearm, as Prime
1 already did.

In VR the forearm is also drawn while Samus grapples and while the cannon is raised or lowered, when
the game leaves it out: the cannon stays in the player's hand, and its back would be open again.

The same in both PrimedGun forks, in every suit and for both hands, with no setting; the flat game
is unchanged.

Tests: `port_cannon_repair_tests` (a made-up tube with a slit and with cuts, a made-up hologram, and
the models of a disc given as a folder: nothing stays open but the elbow end) and
`port_vr_cannon_arm_tests`. Looked at on the PC with a temporary test pose, from behind, below and
the side, in the Varia, Dark and Light Suits, mirrored, in the Dark and Echo Visors, during a beam
change, while firing and with the free arm behind, beside and over the cannon. The shader list has
the new draws from a desk run on a Quest 3 through every suit, the Dark and Echo Visors and both
hands (19762 to 19844 rows, with what play had recorded since). The player tried it in the headset
and found it working and looking good in both games. The narrower cup and the arm while a beam loads
came after that; every update of a beam change was looked at, in the Combat and Dark Visors. The
player confirmed all of it in the headset, in both games.

## A helmet all round the view in the headset (2026-12-23)

Asked by the player, with a mock-up: the helmet in the headset covers barely anything, and one that
really goes round the view could be a comfort option for motion sickness. The games model only the
strips of the helmet a television shows, cut off a little past the picture's edges. CALIBRATION's
VISOR HELMET (`vr_visor_helmet_enabled`, in F1 > VR and both launchers too) now shows a helmet that
goes all round, or none; it stays off by default. The flat game keeps the frame the game came with.
For a while the headset could choose that frame as well; the player found OFF and ON enough.

`platform/include/vr/vr_helmet_shell.h` (the same code in both games) builds the missing parts at
run time out of the loaded models, so nothing of the game's art is in the repo. Both helmets are
strips of an upright cylinder about the head. The rims, the glow and the lights cut off at the sides
go on round it, the brow closes into a dome over the head, the cheek pieces go on down and close
under the chin, all in the models' own materials, with the panels' painted outline drawn on from
where the texture leaves it. Open stay the visor's sides and the gap between the cheek pieces, as in
the mock-up. About 7,000 triangles in Prime 1, 5,000 in Echoes.

`platform/vr/vr_helmet.cpp` makes them into models on the originals' materials and textures, which
`CGuiModel` draws in place of its own, with its own lights, colours and opacity. A frame whose
models don't have the helmet's shape (a mod's) is left as it is and logged ("[vr-helmet] ...").

Aurora has a new stereo route for it, AURORA_STEREO_ROUTE_HELMET: like HEAD_LOCKED, the HUD's, and
with the HUD's offsets, but with a size and a distance of its own (`aurora_set_stereo_helmet`).
HEAD_LOCKED multiplies the depth by the distance, which would put the parts beside the head in front
of the near plane; this one divides the eyes' offset by it, which looks the same and leaves the
depth alone. The full view takes no HUD lag, shake or bob: a frame that stays still with the head is
the point.

HELMET DISTANCE and HELMET SIZE, under VISOR HELMET, in F1 > VR and in both launchers, place it
(`vr_visor_helmet_distance` 0.025, `vr_visor_helmet_size` 0.8, the player's choice, about 35 cm in
front of the eyes). They are the HUD's two factors: equal values put the helmet and the HUD
together. The first version stood at 42 cm, too close for the player beside a HUD at 1.3 m; the
second followed the HUD, and at no distance looked right with the arm cannon: the helmet is drawn
over the cannon, while the eyes saw it behind. Nearer than the cannon it is where it is drawn, and
the HUD can stay where it reads well, so the player asked for a size and a distance of its own. The
nearest is 0.01, some 14 cm in front of the eyes and 11 cm beside them, in steps of 0.005 under
0.05. The smallest size, 0.5, keeps the eyes inside the shell even there. RESET TARGETING puts both
back. The page has fourteen rows now, the most that stay clear of the page buttons.

HUD DISTANCE goes down to 0.03 now (`kHudDistanceMin`, about 40 cm; 0.10, 1.3 m, was the nearest),
by hundredths under 0.10: asked by the player as well. HEAD_LOCKED shrinks the HUD's depth with its
distance, which at 0.03 would bring its widgets to the HUD camera's near plane. So the depth stops
at a tenth and the eyes' offset grows for the rest (`head_locked_distance`), as for the helmet; from
0.10 up nothing changes. The 3D map's near plane follows, as the map grows out of the minimap.

The scan visor draws the hands and the wrist buttons last, over a cleared depth, so that its lens
doesn't magnify them. The full view waits for them there: it goes round the hands, as elsewhere.

The player then looked closer and found two flaws. At HELMET OPACITY 50 % lines ran over the helmet:
the new parts overlapped each other and the model a little to hide the gaps between them, and what
is drawn twice is darker when seen through. And the drawn-on outlines met the painted ones in a
step. Now the parts share their corners with each other and with the model, on the model's own
facets, so nothing overlaps and nothing is left open; the game's folded rims are the only place with
more than one layer (seen through, a thin dark line along the cheeks' rim in Prime 1, in the flat
frame too). Each outline starts on the joint, with the painted line's lean.

Checked: the `port_vr_helmet_shell` test (the extension on a made-up helmet: closed, one layer, no
open edge between two parts, the outline on the joint, nothing in the visor's opening); both games'
own models drawn on the PC from the eyes' places at every distance and size the settings allow, with
no gaps; captures of both eyes on a Quest 3 of this version, at 72 FPS (seen through only on the
PC); and of the earlier ones: the four visors, the pause menu, a message box, the helmet switched on
and off in play, 72 FPS with about 0.1 ms more GPU time than without the helmet, no pipeline built
late. With the arm cannon shown in the scan visor (`scanshoot`), it passes behind the full helmet.
The scan window and the map screen stay whole at HUD DISTANCE 0.03. The menu's rows and the stereo
arithmetic have tests. The player has confirmed the helmet in the headset, with its own distance and
size, the single layer and the new joints; not yet the row's two choices and these defaults.

## Dodging with a flick of the off hand's controller while locked on (2026-12-22)

Asked by the player: locked on, flick the left controller to dodge, with a VR menu option. CONTROL
page 1 gets LOCK-ON DODGE FLICK after MORPH BALL JUMP, on by default; F1 > VR and both launchers
have it too (`vr_dodge_flick`), and RESET CONTROLLER and the launchers' Reset Controller put it
back.

A flick in any direction makes the game's own sideways dash, the one a jump tapped while strafing
makes, to the side the stick is pushed. In the first version the flick's own direction picked the
side; the player tried it in the headset, found it not precise enough and asked for this one. The
game's limits stay: locked on to a target, on the ground, not against a wall, the stick to a side
past the dash's threshold (at rest or straight ahead nothing happens). Unlike the jump's dash, the
stick may be pushed further forward than to the side. A flick counts for 0.2 s, for the stick to get
there or for Samus to land. It reads the hand without the cannon, so the right one for a left-handed
player. It does nothing while the VR menu or the quick panel is open, with the hand at the head (the
visor gesture), or locked on to a grapple point.

`platform/include/vr/vr_dodge_flick.h` (the same code in both games) finds the flick in the
controller's own angular velocity: its nose turning at 5 rad/s, whichever way; rolling the wrist
does not count. In that first test, on a limit of 6, the flicks that counted turned at 6.0 to 10,
those that did not at 5.1 to 5.8, and the hand's way back at up to 4.8. The swing back must not
dodge again: nothing counts for 0.5 s, and then the hand has to settle first. The log has each flick
with its speed and the stick ("[vr] dodge flick: ..."), one that found no dash to make ("not used")
and a swing that came close ("no dodge").

`CPlayer::ComputeMovement` takes the request (`PortVr::VrTakeDodgeFlick`) beside the Dodge action's,
for player 1 outside multiplayer, and not while the room's control hints hold the jump or the
strafe. The Rezbit virus stops it too. New console command: `dodge flick`, the same request without
a headset. The replies of `dodge` and `target` had no line end, so a script waiting for `=> ok` on
its own line never saw it; fixed.

PC, flat, locked on to a frozen Jump Guardian: it dashed to the stick's side, left, right and
forward-left, also with the stick pushed just after the flick; with the stick at rest or straight
ahead, or without a lock, nothing. `port_vr_dodge_flick_tests` covers the detector. `ctest -L port`
80/80. The player confirmed this version in the headset.

## Resuming the Bomb Guardian fight no longer crashes (2026-12-22)

Reported by the player: resuming a game from the title crashed on the Quest, twice in a row. The
state was the Bomb Guardian's fight (Agon Temple), and every resume of it crashed once the worm had
been out.

`CSandworm::CreateCollisionActorManager` appends the ids of the worm's 15 joints to a 15-byte array
and never resets their count; retail calls it once. A resume rebuilds the room and puts the worm's
plain fields back, the count of 15 with them, but not its collision actors. On its first tick the
worm made them again and wrote the ids past the array, over the pointer to the new actors, and the
next line read through it. The count now starts at 0 there. Save states go through the same code.

PC, flat: the crash came 4 s after the resume, and is gone with the fix, also with the state that
crashed. Then all 15 fights of the menu, each saved and resumed twice about half a minute apart: no
other crash, and the bosses came back with the health they had. The Boost Guardian resumed in its
ball form can sink through the floor; it was back in the fight about 9 s later. No other class in
the source appends to an array with a saved count that is never reset. `ctest -L port` 79/79.
The player confirmed it in the headset.

## "Skip cutscene?" at the Prime 1 port's size and distance; camera and pose blends (2026-12-22)

Asked by the player: in the headset the box looked bigger and farther away than the Prime 1 port's.
`CInGameGuiManager::Draw` had its call in the branch the PC and Quest builds leave out, so only
`DrawLate` (main.cpp) drew it, over the finished frame and on the world's route. `Draw` now has it
beside the message box, and `port_skip_prompt.cpp` puts it on that box's screen in the immersive
view (2 m wide at 1.5 m, `vr_screen_*`), held where the head faced when it came up, 0.12 of the
picture over the bottom edge. This game's frame is also bigger than Prime 1's, so with the headset
running the box draws at 0.62, not 0.75: flat, its text, bracket and button then measure within 4%
of Prime 1's. The desktop's box is as it was. The console's `gameui` test box draws in the same
place again.

`CCameraManager::Update` blends the shown camera from the pose the last tick ended on, not from the
one it finds when it starts (`PortSnapshotFromLastTick`). Found in Prime 1, where a script keeps a
cutscene camera on an animated bone and Meta Ridley's arrival shook; the code is the same here, no
scene is known.

Animated poses blend in two more cases, also found on Prime 1's Ridley. A bone that moves over 4
units in a tick is an animation cut only if that is also over three times its step before
(`PortPoseBoneCut`): the tips of big wings passed the bare limit on every beat and the whole body
jumped. And a frame that covers two to four ticks (under 60 FPS) blends from the pose that old, at
the camera's moment, where it drew the newest pose (`PortPoseSpan`, `PortPoseBlend`).

PC, flat: in Quadraxis' intro A brought the box up and it left after 3 s. `ctest -L port` 79/79. The
player confirmed it in the headset.

## A skips cutscenes on the headset's controllers; Skippable cutscenes in the VR menu (2026-12-22)

Asked by the player: skipping a cutscene took Y (Start) twice, while the "Skip cutscene?" prompt
shows A. A counts in the port's own rule (Skippable cutscenes, `skip_cinematics`), which is off by
default; off, retail's rule applies, Start alone and only in a cutscene the player has seen.
`CMFGame`'s retail rule now takes A too while the headset controllers have port 0
(`VrPadOwnsPort0`): one A shows the prompt, a second within its 3 s skips. A has the port rule's
limits: not in a cutscene's first half second, nor when the scene itself waits on A (a dialog's
page). Y still does both. Without the headset controllers nothing changes. Prime 1 takes A already.

Then, also asked: CONFIG > SKIPPABLE CUTSCENES, the last page, under PORTAL TRANSITION. It is F1's
setting (`skip_cinematics`, saved with the others): on, a cutscene can also be skipped the first
time it plays. RESET CONFIG leaves it alone, and Original experience holds it off, as it does the
portal transition (`View::original_experience`, `portal_transition_forced` before).

PC, flat, a temporary build with the controllers' check forced on: in the Jump Guardian's intro one
A alone changed nothing, A twice skipped it; with the check off A twice did nothing and Start twice
skipped it. In Amorbis' intro, not seen on that save, Start twice did nothing with the setting off
and A twice skipped it with the setting on. `ctest -L port` 79/79. The player reported it working in
the headset.

## The headset menu's DEBUG tab gets a CHEATS page (2026-12-22)

Asked by the player: cheats such as unlimited Light and Dark Ammo were only on the desktop's F1
overlay. DEBUG's second page is now CHEATS, before TELEPORT: infinite Light Ammo, Dark Ammo,
Missiles and Power Bombs (a row each), no Dark Aether damage, unlock beam doors, stack beams and
leave out Dark Beam, moon jump, boost anywhere, steer while boosting, Phazon shot. Its last two
rows open lists that give or take the upgrades and the temple keys one by one. Invulnerable, full
health and grant everything stay on the first page.

- `vr_menu.h` (the same change in both games): `View::cheats`, `upgrades` and `keys` hold the rows,
  the game fills them, and `Actions::SetCheat` / `SetItem` carry the clicks. TELEPORT is page 3, and
  the upgrade and key lists come before the worlds and rooms.
- `vr_host_echoes.cpp`: the rows are `PortCheats`' switches (port_cheats.h) with four of their own
  for the ammo, which F1 has as a box per counter. Beam doors and stacked beams are saved settings,
  as on F1; the others last the session.
- A row that something else decides says so and takes no click: ORIGINAL EXPERIENCE holds off the
  cheats it holds off on F1, and Enhancements > Infinite Light and Dark Ammo (saved) keeps both
  beams' rows on.

Left on F1: the ammo and Energy Tank counts, the ammo costs and the Boost Ball multipliers.
PC and Quest builds; `ctest -L port` 79/79 (`TestCheats` is new); the player confirmed it in the
headset.

## The Seeker aims with the cannon when cannon targeting is off (2026-12-22)

Reported by the player: with VR aiming the Seeker's crosshair stayed in the middle of the view, so
it could not be aimed. Nobbie's tracked-cannon Seeker (`cbf08068c`) ran only with CANNON TARGETING
on (`CannonTargetingForVisor`), and the player plays with it off (`vr_cannon_targeting=0`): the
acquisition then used the retail screen-centre circle, from the head, and the crosshair the
head's centre point. That setting picks what lock-on and grapple aim with (the cannon, or the
head with look to lock-on); the Seeker is the cannon's weapon, its missiles fly from it.

Fix: `CPlayerGun::UpdateSeeker` aims along the tracked cannon whenever it is tracked, and the
Seeker's crosshair (`DrawNextLockOnGroup`) asks `VrCannonTargetPoint` for the cannon's ray with
`seeker` set, which skips the setting. Lock-on and grapple still follow it, and so does the
combat crosshair. PC build, `ctest -L port` 79/79; the player confirmed it in the headset.

## The player's Quadraxis, Emperor Ing and Dark Samus fights; list 19762 rows (2026-12-22)

With the two fixes below, the player resumed the Quadraxis snapshot, then started Quadraxis,
Emperor Ing and Dark Samus from DEBUG > TELEPORT > BOSS FIGHTS. Start: 4770 pipelines ready 12.4 s
after startup, 0 Dawn misses. In play: 82 new pipelines, 66 in the Quadraxis fight (Sanctuary
Fortress area 53), 6 in Emperor Ing's (Sky Temple area 11), 10 in Dark Samus' (Sky Temple Grounds
area 42); no late misses, no stall. While they compiled the eye passes skipped 12111 draws in the
Quadraxis fight (66 and 248 in the others). The log names the first 64 (MaxLoggedNewMisses). Each
differs from a list row in one to nine bytes: depth function and test (2740, 2744), blend factors
(2752, 2756), dstAlpha (2764-2767), depth, alpha and colour update (2784-2787), the colour channels
(2420-2428), or single bytes of the shader's stages.

List: the 19622-row list and the player's export (`build/usertest1222-export`, with both logs),
19762 rows (94 new, 46 EyeClipImmediate twins). The export held 94 rows the list lacked: these 82,
4 from the day's earlier runs (2 at the Spider Guardian, 2 in the stuck Quadraxis fight) and 8 from
runs whose logs are no longer on the headset. All are in it; `check` clean. `ctest -L port` 79/79.

## A resumed Quadraxis no longer crashes (2026-12-22)

Reported by the player: resuming the Quadraxis fight on the Quest crashed, twice. Both runs died in
the first Think after the room state was restored: `CDigitalGuardian::SetNormalAttackMode` ->
`x3A44_` -> `CCollisionActor::SetDamageVulnerability` freed a garbage pointer
(0xffffffff42800000). The boss keeps its knee collider ids in `u16 xFBC_[4]`, not TUniqueId, so the
schema calls them `pod` and the resume copied them as numbers; in the rebuilt room those numbers
named other objects, and `x3A44_` cast one to a collision actor. The FSM, restored mid-fight, made
that call before the first Think built the boss's colliders. The same holds for its knee armour
(`xFB0_`..`xFB6_`), root and toe colliders (`x1080_`, `x1078_`) and Emperor Ing stage 3's
`mX8c0_`, `x8c2_`..`x8c8_`, `mBeamId` and `mShockWaveId` (its Delete message deletes `mX8c0_`).
No other u16 field in either game holds an id; MP1's are all sounds.

Fix: `SavedField` (platform/port_savestate_fields.cpp) leaves those fields out, so the rebuilt boss
keeps its own ids, as `GetUid` does for a TUniqueId of an unsaved object. The class's field list
changes its block fingerprint, so a snapshot written before skips those two classes' own fields
(their base classes still apply). PC (flat), the Quest's crashing snapshot: it crashed the same way
before the fix; after it the fight resumed, Quadraxis attacking (`ProjectileAttack`), world drawn,
no crash after 45 s. The player confirmed it in the headset (the resumed fight).
`ctest -L port` 79/79.

## A boss fight's start trigger switches off as on entry (2026-12-22)

Reported by the player: Quadraxis from DEBUG > TELEPORT > BOSS FIGHTS turned the world white a few
seconds into the fight, only the HUD drawn on it; the Spider Guardian's intro had played twice. The
menu fires the room's start trigger (its Entered connections), but a trigger that deactivates on
entry also switches itself off (`CScriptTrigger::AddInhabitant`), and the fired one stayed on.
Walking into it again started the intro a second time. Quadraxis' trigger 003500e9 covers the arena
(60 x 41 x 38 each way around 74.5 24.6 -4.9) and the intro leaves Samus just outside it (y 78.2,
its edge at 65.5), so the first steps toward the boss after the intro fired it: White Flash
0035025b, Camera Blur 0035025c and Disable Controls 00350255 went on and the intro layer (4) loaded
again, but the counter those wait on (0035025d, max 2) was already full, so nothing turned them
off. The player's resume snapshot showed it: counter 2, the stage-2 layer in, the intro layer back
with its sequence timer at 0 and not running. The headset was not the cause: a flat PC run did the
same once Samus walked forward (the first PC check stood still after the intro).

Clue for next time: a world stuck white under the HUD, with an `EFB copy read-back` every frame in
the log, is a camera filter and a non-persistent blur left on.

Fix: after firing a trigger's Entered state, `Fire` (platform/port_boss_fight.cpp) delivers
Deactivate to the trigger when it deactivates on entry (`PortDeactivatesOnEntered`), as the trigger
does. PC (flat), from the menu: Quadraxis' trigger off, after the intro Samus walked from y 72 to
y 21, world drawn, no more read-backs, fight layers 2949 (intro layer off); Spider Guardian:
00140485 and 001402b5 off. The player confirmed it in the headset (Quadraxis).
`ctest -L port` 79/79.

## The player's boss fights from the debug menu; list 19622 rows (2026-12-21)

The player started fights from DEBUG > TELEPORT > BOSS FIGHTS: Alpha Splinter, Bomb Guardian, Dark
Samus, Amorbis, Alpha Blogg and Spider Guardian. Start: 4750 pipelines ready 10.6 s after startup, 0
Dawn misses. In play: 14 new pipelines: 4 in a cutscene near the end of the Dark Samus fight (Agon
Wastes area 46), 10 at the start of the Spider Guardian fight (Sanctuary Fortress); 27 skipped
draws, no late misses, no stall. The portal test before it left 2 more, after a portal ride. Each
differs from a list row in one to six bytes: alphaUpdate (2786), dstAlpha (2764-2767), depthUpdate
(2785), blend factors (2752, 2756), or other single bytes of the shader's stages.

List: the 19572-row list and the player's export (`build/usertest1221b-export`, with both logs),
19622 rows (31 new, 17 EyeClipImmediate twins, 2 see-through hard halves of the arms); all 16 are in
it; `check` clean. `ctest -L port` 79/79.

## The elevator ride follows the cinematic-screen setting in the headset (2026-12-21)

Reported by the player after the portal fix: an elevator's ride between worlds still played in 2D
on the virtual screen with Cinematic cutscene on the VR screen off (Metroid Prime too). The same
cause: the world change quits the game flow and `CMFGameLoader` draws `CWorldTransManager`'s ride
while the next world loads, so no world is drawn and `PublishGameMode` took those frames for the
front end.

`CWorldTransManager::PortVrWorldTeleport` says that a world teleporter's ride is under way: an
elevator's (`kTT_Enabled`, also under Elevator ride > Skip, which ends it with the load) or a
portal's between worlds (`kTT_Portal`). It holds until the new world's game flow ends the
transition on its first tick. While it does, `PublishGameMode` reports a frame that would be the
front end as a cinematic, so the cinematic-screen setting decides where the ride plays; the new
world's first frame (the world drawn after a frame that did not) keeps that mode, as do 8 frames at
most should the world take longer. Not in the front end's own game ('FRND'). Text transitions stay
on the virtual screen.

The `MP2_DEBUG_TRANS=1` mode line now also says whether the last frame drew the world and whether
a ride runs. On the PC desk game, Temple Grounds slot 9's teleporter to the Great Temple (`send
e0009001b SetToZero`) with the ride, and the Great Temple's back (`e0006002c`) with Skip: 2 (in
game), 4 (cinematic) through the ride or the skipped ride's load, then 2, and no 1 (front end).
`ctest -L port` 79/79. The player confirmed it in the headset.

## The portal ride between Aether and Dark Aether in the VR menu and the launchers (2026-12-21)

Asked by the player: the ride through a light/dark world portal (`CPortalTransition`, about 10 s,
perhaps there to hide the disc's loading) breaks the pace of exploring. The port already has the
setting (`portal_transition`, F1 > Enhancements > Pace > Portal transition: Original, Fast at
double speed, or Skip, which drops the ride so the fade-in follows the load; console `portal`),
but nothing in PrimedGun showed it. Now:

- VR menu: CONFIG, last page, PORTAL TRANSITION after OFF-HAND ARM and before RESET CONFIG
  (ORIGINAL, FAST, SKIP; a click moves to the next). It is the game's own setting, read and set
  through `vr_host` (`PortOverlay::PortalTransition` / `SetPortalTransition`, saved in
  settings.cfg) like QUICK RESUME, so RESET CONFIG leaves it alone. While Original experience is
  on, the game holds it at the original ride: the row says PORTAL TRANSITION - ORIGINAL EXPERIENCE
  and takes no click.
- Launchers (PC and Quest): Port Config, Portal transition after Quick resume (Original, Fast,
  Skip), key `portal_transition` (0, 1, 2 as settings.cfg stores it), which Reset All leaves alone
  as it does `quick_resume`. `port_launcher_tests` checks the choices against the overlay's modes.
- The default stays Original, as in the flat game.

Measured on the PC desk game (Temple Grounds slot 8's portal, the dock told SetToMax, the game's
`[portal] ride over` line): Original 10.02 s, Fast 5.52 s, Skip 2.03 s. The setting reached
settings.cfg as `portal_transition`. The PC launcher read a preset Skip in its Port Config tab.
`ctest -L port` 79/79 (the menu test checks the row, its cycle and the hold). The player
confirmed the option in the headset.

Their run showed two more things, both from the headset's presentation:

- With Cinematic cutscene on the VR screen off, the ride still played in 2D on the virtual
  screen.
- With Skip, the virtual screen came up for a few frames in the middle of the hop.

The cause: a dock crossing never draws the world (`CMFGame::Draw`, `kFS_PortalTransition`
draws only the ride and the white fade), so `PublishGameMode` reported those frames as the
front end, which goes on the virtual screen. Skip's hop is still about a second of fades and
load, longer than the policy's debounce (45 frames). `CMFGame::PortVrPortalFrame` now tells the
VR host what the coming draw shows; it is read after the frame's update, so it has no frame of
lag:

- The ride (loading, playing, fading in): a cinematic, so the cinematic-screen setting decides
  where it plays. Off plays it in both eyes from the ride's camera; its cinema bars are already
  dropped in the headset (`CCameraFilter`).
- The rest of the crossing (fade out, the load that draws nothing, the fade in), and a hop with
  no ride (Skip, a warp's): in game, kept immersive. That includes the first frame back, which
  draws the world after a frame that did not.

`MP2_DEBUG_TRANS=1` now also prints each change of the mode reported (`[trans] vr game mode`).
On the PC desk game, Skip one way and Original back: mode 2 (in game) through the whole Skip
hop, 4 (cinematic) from the ride's first frame to its last, then 2, and no 1 (front end).
Rides 2.03 s and 10.02 s as before. `ctest -L port` 79/79. The player confirmed it in the
headset.

## The Morph Ball jump on the VR controllers: flick, jump button, both (2026-12-21)

Asked by the player after their 12-21 run: Echoes in VR had no Morph Ball jump, and the jump should
be a flick of the right controller, as Metroid Prime Trilogy's Wii Remote flick. The cause: the
port's Spring Ball (C-stick up in Morph Ball, `PortOverlay::SpringBall`) was off in the player's
Quest settings (`spring_ball=0`). The VR menu's CONTROLS page 1 gets MORPH BALL JUMP after A BUTTON
JUMP: NONE, FLICK (the default), JUMP BUTTON or BOTH; the F1 VR tab has the same as a combo, saved
as `vr_ball_jump` (none, flick, button, both). Morph Ball Bombs are still needed, as for the flat
Spring Ball.

- FLICK: the weapon hand's controller (the right one unless the cannon is in the left hand) snapped
  up: its nose pitching up faster than 6 rad/s about its own right axis (the gyro flick's default
  rate), or the controller jerked up faster than 1.6 m/s, both from the runtime's own velocities of
  the grip (XrSpaceVelocity). One flick springs once: the hand has to settle under 2 rad/s and
  0.6 m/s before the next one counts, and a motion already under way when the ball forms does not
  count. Morph Ball only, and not while the VR menu has the controllers (the OpenXR snapshot's new
  `withheld`). A flick asks for one Spring Ball through the request the gyro flick and the Spring
  Ball action make (`PortTouch::RequestSpringBall`, 0.12 s), which `ComputeBallMovement` takes, so
  a flick just before the ball lands still springs. A first version held the C-stick up instead;
  the ball scales its input by its own divisor, so the request is the safer route. Each flick logs
  `[vr] morph ball flick: pitch <rad/s>, rise <m/s>`, to tune the two rates from a headset log.
- JUMP BUTTON: the right stick pushed up in Morph Ball (the Morph Ball layout's C-stick, as
  before), or a custom layout's Spring Ball control. Under FLICK alone the right stick's up is cut
  in Morph Ball, so the stick does not spring by itself.
- In VR the mode replaces the flat `spring_ball` setting (`PortVr::VrSpringBallEnabled`): NONE
  turns the Spring Ball off, the three others on. The ball camera's stick pitch
  (`CBallCamera::PortManualOrbit`) follows the same answer, so under NONE the stick's up and down
  pitch the ball camera again. Off VR, or with the VR pad not on the first port, the flat setting
  decides as before: PC flat desk check, `springball 1` and `cstick 0 127 10` in Morph Ball raised
  the ball from z -19.19 to -17.43, `springball 0` left it on the floor.

Code: `platform/include/vr/vr_ball_jump.h` (modes, settings value, the flick detector; the same code
as MP1's, test `port_vr_ball_jump_tests`), `platform/vr/vr_pad.cpp`, `vr_settings`, the menu row in
`platform/include/vr/vr_menu.h` (shown at row 6, item 16 after PrimedGun's rows;
`port_vr_menu_tests`), `vr_debug_tab.cpp`, `CMorphBall.cpp`, `CBallCamera.cpp`.
The launchers' Controller tabs (PC and Quest) offer it too, after Beam wheel lights the HUD beam
box, and their Reset Controller resets it (key `vr_ball_jump` in `launcher/core/launcher_keys.cpp`;
`port_launcher_tests` checks its default and names against the game's). The player confirmed it
in the headset on 12-21 with these rates.

## Boss fights from the debug menu, also on a save that beat them (2026-12-21)

Asked by the player: their save has beaten bosses, so a boss room no longer starts its fight, and
testing a fight in the headset needed an old save. The VR menu's DEBUG > TELEPORT gets a BOSS FIGHTS
list (its last row; each fight's row says START): one click warps to the boss's room and starts the
fight there, on any save, with the player's own items. The console has the same as
`bossfight [n|key]` (no argument lists the fights and the one under way). Fifteen fights: Alpha
Splinter, Bomb Guardian, Jump Guardian, the three Dark Samus fights, Amorbis, Alpha Blogg, Grapple
Guardian, Boost Guardian, Chykka, Power Bomb Guardian, Spider Guardian, Quadraxis, Emperor Ing.

A beaten boss stays beaten through its room's script layers and the mailbox's stored messages. For
the visit, the fight's room loads with the new-game layers (the card's world defaults) and its load
skips the mailbox (`CStateManager::AreaLoaded`), while every other room stays the save's. Then the
start lines of the shader tour's fights run (`tools/shader_tour_bosses.py` FIGHTS: triggers fired,
messages sent, layers streamed in, teleports, and for the Spider Guardian a reload of the room),
once the room is loaded, the player in it, no warp pending and the world running, after a settle of
1 s; the arrival gives up after 90 s, a step after 60 s.

The save comes back exactly as it was: when the room unloads (`PrepareAreaUnload`), when the player
leaves for another world, and in every write of the game state (memory card, backup buffer, save
state: a scope at the top of `CGameState::PutTo`), the room's layers and the area's memory relays
(the world's SAVW relays of that area) are the save's. Nothing the fight switches in its room is
kept. A first version kept the fight's own layer changes (so a first win would count); the Alpha
Splinter test then left the intro's "Boss Snatch Cinematic" layer on in the save after leaving
mid-fight, so the give-back is exact now. A new game state (a death's continue, a loaded state,
another file) ends the fight with nothing to give back. The game-free part,
`platform/include/port_boss_fight_core.h`, is the same file as Prime 1's (test
`port_boss_fight_tests`); the fights and hooks are in `platform/port_boss_fight.cpp`
(`CGameArea::VerifyTokenList`, `CStateManager`, `CGameState`); the menu in
`platform/include/vr/vr_menu.h` (`TeleportItem::Bosses`, `DebugPageKind::Bosses`, checked by
`port_vr_menu_tests`) and `PortVrHost::TeleportStartBossFight`.

Limits: a reward in the fight's room can be collected again (and shows again afterwards, since its
message goes back to the save's); what the fight changes outside its room stays (the player's items,
another room's layers switched by its scripts); a fight won on a save that had not beaten the boss
does not count. Chykka's larva wakes when the cocoon's pods are shot, as in the game. A save state
taken mid-fight holds the save's layers with the fight's objects.

PC, flat, scratch user and cache folders with a copy of the player's Quest card (slot 0, Great
Temple): a plain warp to the Alpha Splinter's room had no Splinter; `bossfight alphasplinter`
loaded the new-game layers (225 against the save's 209), skipped the room's 3 stored messages and
started the fight (six CSplinter, the snatch layer on); leaving for Agon Wastes gave back 209 and
put 1 message back, and a plain warp back showed the save's layers and no Splinter. All fifteen
reached "started" with every start object found; the screenshots show each intro or the boss's
health bar; Dark Samus 3 is there after her intro (90 s); Chykka's larva was not checked (its
cocoon was not shot). A state saved
mid-fight and loaded had the save's layers and ended the fight. `ctest -L port` 78/78. Unverified
in the headset.

## The launchers compile the shaders by themselves (2026-12-21)

Asked by the player: a new install waited on the first logo (wait_for_shaders) unless Compile Shaders
was tapped first. Now both launchers start Compile Shaders by themselves when they open with a
playable game selected and the record of the last compile does not match this install and these
settings (the record they kept already: on the Quest the APK's lastUpdateTime, MSAA, multiview,
foveation, per-pixel lighting and original experience; on PC `shaders/compiled` in
primedgun_launcher.ini). Play waits for it as for a tapped Compile Shaders; Stop (Quest) or Cancel
(PC) ends it until the launcher is opened again. One that ends well says nothing (the PC dialog
closes itself; the Quest line beside the button says the shaders are compiled); a failure gets its
message. When: on the Quest when the panel resumes, when a disc copy or a transfer ends, and when the
game process is seen gone; on PC once the window shows and no other dialog is open, and when a disc
is picked. Never over a running game, a copy or a transfer, nor for an image the game's check refuses.

A played start counts as a compile: `platform/include/port_shaders_ready.h` (the same file as Prime
1's) writes `shaders-ready.txt` in the user folder the first time the startup pipeline queue, seen
non-empty, drains (ticked from `PortShaderToast::Draw`). The launchers read it when the game ends and
at their own start, record the shaders as compiled, and delete it; Play and Compile Shaders delete an
old one first. Test `port_shaders_ready_tests`.

PC, flat, new scratch user and cache folders (MP2_USER_PATH, MP2_CACHE_PATH): a marker at the
launcher's start recorded and deleted, no compile; a selected disc and no record start the compile
1 s after the launcher, recorded after 19 s (2403 pipelines); the game alone writes the marker 18 s
after its start. Quest 3, the player's data, the new APK installed (and installed again to make the
record stale): a marker at the launcher's start recorded, no compile; then the compile started by
itself (4745 pipelines in 9.6 s), the launcher stayed, no message; reopened, no compile; a game start
on a scratch profile with its own empty cache wrote the marker 138 s after its start ("ready 4689").
The player's settings and logs were unchanged. `ctest -L port` 77/77. Unverified in the headset by
the player.

## The player's 12-21 run with the eye-pass skip; list 19572 rows (2026-12-21)

The player played Temple Grounds, Sanctuary Fortress and Torvus Bog. Start: 4734 pipelines ready 12.2 s
after startup, 0 Dawn misses, the same 4 Dawn rows pruned. In play: 11 new pipelines, 0 waits, 51
skipped draws, no frame over 250 ms. Each differs from a list row in one to six bytes, the same kinds
as Prime 1's: alphaUpdate on with dstAlpha 255, depthUpdate, a blend factor, TEV stage bytes, or a shader flag.

List: the 19545-row list and the player's export (`build/usertest1221-export`), 19572 rows (18 new, 9
EyeClipImmediate twins); all 11 are in it; `check` clean.

Quest 3, the new APK, data kept: Compile Shaders 4745 pipelines (4734 before) in 10.3 s, 0 failed. `ctest -L port`
76/76.

## VR eye passes skip a pipeline still building (2026-12-20)

A pipeline the startup compile did not have made the draw thread wait for its compile in a multiview
eye pass: the 60 to 140 ms hitches of the players' runs. Mono and per-eye passes already skipped such
a draw. The wait came from Prime 1's 10-19 crash hunt, whose root cause was a multiview pass with no
draw at all (Adreno 740 "CP opcode error"), which `stereo_multiview_pass_draws` (encoding.cpp) replays
per eye. Now an eye pipeline still building skips its draw (`command_processor.cpp`;
`AURORA_MULTIVIEW_WAIT=1` waits as before), and a multiview frame's pass replayed per eye draws none
of its GX draws with an eye pipeline (a multiview pipeline that became ready after the check must not
be bound in a one-view pass). Quest launches over adb take `MP2_PIPELINE_LAZY`, `MP2_CACHE_PATH` and
`AURORA_MULTIVIEW_WAIT` as string extras.

Quest 3 stress (as Prime 1's: scratch profile, lazy pipelines, empty scratch cache, multiview): 52 warps
through Temple Grounds, Agon Wastes, Torvus Bog and Sanctuary Fortress in 16 minutes: 0 "CP opcode
error", 0 device lost, 0 restarts, 0 waits, 4724 skipped draws. Prime 1's A/B with the old wait: 145
waits, 12.7 s, in 30 warps. `ctest -L port` 76/76.

The player's run on 2026-12-21 (Temple Grounds, Sanctuary Fortress, Torvus Bog): 0 waits, 51 skipped
draws, no frame over 250 ms (the 12-20 run had 9 waits and frames of 269 and 520 ms), no GPU error,
clean exit; nothing looked wrong in the headset.

## The player's 12-20 evening run; list 19545 rows (2026-12-20)

The player ran Compile Shaders (15 s) and played 13 minutes, moving with the debug teleport. Start: 4718
pipelines ready 10.6 s after startup, 0 Dawn misses (9 before `gpuCacheNoPrune`). The prune after the
startup compile deleted 4 Dawn rows: most likely the game's own immersive-view rows, since the prune
runs before the first immersive frame (game-frame 1) and the old Compile Shaders prune used to delete
them first; they are rebuilt at once, behind the load. In play: 16 new pipelines, 9 waits of the draw
thread, 1089 ms in all (none over 142 ms), two frames of 269 and 520 ms after a dimension warp. All 16
were drawn in context 1 (FRONTEND: no next area yet), the frames right after a debug teleport or a
world warp; 14 differ from list rows only in colour channel 0 (lit where the list has unlit, or the
reverse), 2 are MultiviewClip rows of mono-only list rows. None of the previous run's 16 came back.

List: the 19478-row list and the player's export (`build/usertest1220d-export`), 19545 rows; all 16
are in it; `check` clean. The export was taken from the launcher the player had left open (the intent
reaches `onNewIntent`), without `shader_pack.py`'s force-stop.

Quest 3, the new APK, data kept: Compile Shaders 4734 pipelines (4718 before) in 17.7 s, 0 failed,
0 Dawn misses. `ctest -L port` 76/76.

Unverified in the headset by the player.

## Compile Shaders keeps the Dawn cache; the player's 12-20 afternoon run (2026-12-20)

The player ran Compile Shaders from the launcher at 15:07 (13 s, warm) and played. Start: 4702
pipelines ready 9.9 s after startup, 9 Dawn misses in the startup compile. Compile Shaders had pruned
them: aurora's prune after the startup compile (`cache_prune`) deletes every Dawn row the compile did
not read, and a compile-only run reads none of the rows only the game's own frames use (its
presentation pipelines). Prime 1 showed the same 9 after its compile and none at the start after.
Now `AuroraConfig::gpuCacheNoPrune`, set for `--compile-shaders`, skips that prune; the aged prune
still caps the file. PC, scratch folders: 4616 pipelines in 30.3 s, then 2.3 s with 0 misses and no
prune.

In play: 16 new pipelines, 8 waits of the draw thread, 882 ms in all (none over 173 ms), one 251 ms
frame; 11 of them in context 1. Not looked at yet: it needs the player's export, and their launcher
was open.

A Compile Shaders run on the Quest could lose the device when the shell hid the launcher's task and
showed it again (the headset waking or taken off): Android destroys the compile window's surface and
waits for its swapchain to go, and the compile loop, which draws no frame, never released it, so the
next surface refresh reconfigured the dead one (VK_ERROR_SURFACE_LOST_KHR; seen in Prime 1's check).
The loop now calls `aurora_release_lost_surface()` each turn.

Quest 3, the new APK, data kept, with the headset put to sleep 4 s into a Compile Shaders run and woken
5 s later (scratchpad `compile_hide_check.py`): the shell stopped the compile window twice; on waking a
new surface came up and the compile ended normally, 4718 pipelines in 11.8 s (4702 at the player's
start, 16 more from their run), 0 Dawn misses, no prune. The compile threads go on while the window is
hidden; only the main loop and its count wait.

Prime 1's list now holds its sun-shadow rows (its PORT_NOTES.md). Echoes draws no sun shadow: no
recorded cache holds a shadow row.

`ctest -L port` 76/76. APK installed (data kept). Unverified in the headset by the player.

## Compile Shaders runs behind the Quest launcher (2026-12-20)

The player pressed Compile Shaders and saw the game's ImGui progress bar in a panel over the launcher,
which it hid until the compile ended. They asked for the progress in the launcher. Now, in both
games:

- `CompileShadersActivity` opens over the launcher in its task, see-through
  (`Theme.PrimedGun.Compile`), takes no touch and no focus, and draws nothing: its SDL surface is one
  pixel, kept because SDL starts the game only once a surface exists. The compile needs the graphics
  device, not a picture.
- The game no longer draws its bar (`DrawShaderCompileProgress` is gone from `port_overlay.cpp`). On
  Android `RunShaderCompileOnly` writes its count to `shader-compile-progress.txt` in the user folder
  ("<built> <total>", written to a `.part` file and renamed, removed at the end) beside the result
  file it already left.
- The launcher, paused but in sight, reads that file every 250 ms while it is started. The Setup
  tab's status line under Stop says "Compiling shaders: <built> / <total>" and a bar under it shows
  the share. Stop still ends the compile; Play and the settings still wait for it. The Shaders row's
  line says the same, lower down.

Checked on the Quest 3 by pressing the button with `adb shell input tap` (found with
`uiautomator dump`): Prime 1 with its shaders already built read 226 / 4721 at the first screenshot
and 2024 / 4721 three seconds later, the bar under it filling (4721 pipelines in 9.5 s). Echoes, its
first compile since its native code changed (8902 Dawn hits, 8427 misses), read 216 / 4702 and ended
after 92.7 s with the result dialog over the launcher. The count file was gone at the end of both;
no FATAL in either log. The PC launcher is unchanged (it reads the game's stdout).

A start from `--es primedgun_shader_cache compile` starts the compile from the launcher's onCreate,
before the launcher ever draws: the shell then shows the task's old snapshot (the last run's panel)
until the compile ends. Only the scripted path does that; the button is pressed on a launcher already
drawn.

Unverified in the headset by the player.

# PrimedGun Echoes: engineering notes

## The Quest launcher no longer downloads shader packs (2026-12-20)

Compile Shaders (2026-12-19, late) builds the whole list on any headset in about two and a half minutes. A
pack saved that once per install, on a Quest 3 only, and cost a capture on the headset for every
release, a public manifest, and the download, check and unpack code in the launcher. It matched only
the exact APK, the GPU driver and default settings (foveation off), and a Horizon OS driver update
made it useless without a word. The player asked whether the download was still needed; it is gone,
in both games:

- Removed: `ShaderPacks.kt`, `ShaderPackController.kt` and their test, the setup tab's switch,
  status line and progress bar, the questions before Play and Compile Shaders while a download ran,
  their strings, and XZ for Java.
- The setup tab's section is "Shaders" and holds Compile Shaders.
- The v1.0.0-beta.4 build has the download: `ShaderCacheTools.forgetPackDownload` deletes what it
  left (its state file, an unfinished download, its preferences) when the launcher starts.
- Kept: the game's import of `dawn_cache_import.db`, the launcher's scripted cache actions (export,
  clear, import, backup, restore, compile), and `tools/shader_pack.py` (capture, verify, pack, info)
  to measure what a pack saves. It no longer writes manifest entries; `--url` is gone.
- `iChris4/PrimedGun-ShaderCache`, the packs' repository, was deleted the same day. The beta.4
  launcher then finds no manifest and says there are no precompiled shaders for its version, as it
  did with the empty manifest; the game compiles its shaders itself.

## Colour channel halves no stage reads stop keying pipelines; the player's 12-20 run (2026-12-20)

The boss entry below ends with 42 of the player's boss rows that differ from a tour row only in
ALPHA0's material source, in shaders that read no rasterised alpha. A colour channel has two
halves, colour (COLOR0/1) and alpha (ALPHA0/1), each with its own material and ambient sources,
lighting function and lights. `pipeline_unused_inputs` reset a channel no stage samples, but a
sampled channel kept both halves in the key, so an unread half still split pipelines.

What changed:

- `ShaderInfo::readColorChannels` (`gx.hpp`) holds the halves the shader reads, indexed as
  `ShaderConfig::colorChannels` (COLOR0, COLOR1, ALPHA0, ALPHA1). `read_raster_halves`
  (`shader_info.cpp`) marks them from each stage's raster channel and swap table: GX_CC_RASC
  reads the components the swap's red, green and blue pick, GX_CC_RASA and GX_CA_RASA the one its
  alpha picks, and a component that is GX_CH_ALPHA is the alpha half. A texgen from COLOR0/1 and
  a PBR config read both halves.
- `pipeline_unused_inputs` resets each unread half of a sampled channel to its default. It runs
  when a pipeline is populated and when a cached row loads, so old caches and lists land on the
  new keys.
- Only read halves size and fill the uniform (`build_shader_info`, `fill_uniform`), count for
  per-pixel lighting, and get lighting code in the generator (`shader.cpp`). The vertex output
  and the `rast` values start at zero, so a half the shader skips is zero, and no stage reads it.
- `tools/primedgun_seed.py` resets the same halves when it builds a list
  (`unread_channel_halves`), and `check` reports a row that still sets one. It is conservative:
  a texgen with any colour source keeps both halves, so it never resets a half the C++ keeps.

Effect, checked on Windows:

- The list: halves reset on 11395 of its 19466 rows. `pipeline_key_audit --check-unused` on it:
  0 rows changed by the load, keys 38932 -> 35652 over both lighting settings.
- The player's 12-19 boss run: it now adds 360 rows to the 18808-row list (390 before), the
  boss steps draw 246 of them, so 114 misses (144 before). 30 of the 42 rows match a tour row
  now. The other 12 also differ in channel 0, which no stage samples: the load's older reset
  already makes them one pipeline, the seed tool only keeps them as separate rows. The 16 rows
  that read rasterised alpha are different shaders and stay.
- Compile-only of the whole list: D3D12 4610 pipelines in 48 s, Vulkan 23.7 s, Vulkan with
  `per_pixel_lighting=1` 25.6 s. None failed, and no Dawn error or validation line.
- A flat desk run through 05_temple_federationsite, 06_temple_sacredpath_dark, 01_temple_hive01
  and 11_temple_grandpuzzle: 11 screenshots render as before, no error lines.
- `ctest --test-dir build/vr -L port`: 76 passed.
- Not seen in the headset yet: the shader change is unverified there.

Found on the way, not changed: the list keeps its rows as captured, before the load's
transforms (fog, konst selections, dst alpha, alpha compare, unused inputs). 8880 rows keep a
stage channel no input reads and 6626 a texgen matrix. Through the C++ rewrite the 19466 rows are
6841 distinct keys, which is what the Quest's start shows (about 13000 candidate rows, 4726
pipelines ready). It costs file size only: rows that load to one key make one pipeline.

`pipeline_key_audit` builds on Windows now. Its fork-based field audit prints that it needs Linux
or macOS, and the per-pixel lighting entry became the bits of the byte after `hudSample`
(perPixelLight, clipPlane, shell, pbrCut, pbrThermal, clipPlaneFade).

**The player's runs on 12-20** (beta.4, 19466-row list):

- Session 1: 4726 pipelines ready 10.2 s after startup; no Dawn miss, at startup or in play.
- Session 2: 4726 ready in 11.2 s, no Dawn miss at startup; in play 6 new pipelines, 22 Dawn
  misses and 3 waits of the draw thread, 517 ms in all: 08_swamp_grappleguardian_dark 2 (299 ms), 06_temple_sacredpath_dark 1 (218 ms).
- The export merged with the new reset: the list is 19478 rows (80.9 MB, xz 555 KiB);
  `primedgun_seed.py check` is clean.

## Boss steps in the shader tour (2026-12-20)

The tour's kills leave bosses asleep (`NOT_WOKEN`), and 287 of the 316 misses in the player's run
with the 18808-row list came from the rooftop Dark Samus fight. The tour now has a `boss:<name>`
step for each of the 15 boss fights, each just before its world's `death:` step (`--only boss`,
`--plan`). A boss step loads the boss's area again, gives the kit (`heal`, `cardserial 0`,
`infammo all 1`, cutscenes at the tour's speed) and starts the fight the way its script does.
Then it follows the boss's recipe in `tools/shader_tour_bosses.py` (`FIGHTS`):

- it waits for each stage and lets it run, with the boss faced and shot at;
- it forces the attacks a stage would not pick by itself;
- it hits the boss down to the next stage through the boss's own damage handling (a player
  shot's `damage`, on the part that takes it);
- it follows the death's script and cutscene until nothing new is drawn.

The game is restarted after each boss step, so the next step loads clean. The recipes use
editor ids (`e<id>`), or `e<id>/<max hp>` for one of a boss's parts. The new console command
`parts <id>` lists those parts.

What each fight needed, beyond its health stages:

- **Boost Guardian**: past a share of its health it turns into the puddle that boosts at the
  player. Only bombs laid on the puddle between two boosts bring the body back: 90 damage, of
  which a shrinking share (0.5, 0.3, 0.2) makes it boost again first. The recipe uses
  `damage <puddle> 10 0 bomb`; console bombs count as bomb touches. Hits must go to the active
  form's parts: an inactive body part keeps the damage and passes it all on at its next hit
  (943 -> 228 in one run). The step fires no shots, which would turn it back into the puddle.
  A lethal hit in a moment its animation marks as safe leaves it at 1 hp, so the last hit is
  tried again.
- **Quadraxis**: the body's internal messages 1/3/5/7 (what the echo-visor locks send in play)
  take the knees' armour off, then a hit breaks each knee. The second stage has three rounds:
  - the antenna is opened (`send Open`; a hit before that does not stun the head);
  - the echo targets take damage only while out, just after the stun, and one breaks per round;
  - with the third target gone the body is deleted.

  In the third stage a bomb slot holds a morph ball, and takes a bomb, only on the retreat ride.
  The ride comes from the Stage3Logic FSM (asset 0x3d31822b): ShouldRetreat, then SetImmuneToDamage,
  SelectRetreatPlatform, SetStunnedPosition, StunnedReaction, SeekMotionPath,
  EnableDynamicCollision, and then FollowRetreatPath, the ride. The recipe runs those codes and
  forces SeekMotionPath (`fsm StunnedReaction` would land in Stage2Logic, which has the same
  name). It then holds the ball on a slot (`tp` onto it a few times) and bombs it, twice.
  Forcing `Idle` instead, as the first recipe did, broke the slots in one run of three. With
  the ride, three full runs of four broke both slots in 2 to 3 s each, as did every probe
  from a save state. In the fourth, no try broke a slot, on any of the four rides; that run
  logged no reason. `slot` now presses for the ball again until the player is in it, and says
  where the ball was when a slot holds.
- **Emperor Ing**:
  - Stage 1: its heart's collider belongs to the heart actor `e000b0015` (700 hp), and that
    actor's health becomes the boss's.
  - Stage 2: the floor tentacles' parts read `hp 30/0`. They take only a power bomb, and only
    while up in Attack for about half a second (`fsm Attack`, then 1 s). Killing all 11 starts
    stage 3.
  - Stage 3: the heart takes one beam colour at a time, its own 100 hp first, then the boss's
    1000. The `lower` weapon `any` goes through the beams and the missile, moving on when a hit
    does not take.
- **Spider Guardian**: a bomb stun (its stun health takes only resisted hits), then the relays
  (InternalMessage4) and the phase's coil trigger plus a 100 hit, six times. The room's first
  trigger swaps its layers, so the area is loaded again.
- **Amorbis**: three rounds played as the fight plays them (`react`). Forced states skip the
  round count: stampede armour hits, then the head armour, then the ball stood in front of the
  sucking head with bombs in its mouth.
- **Dark Samus 3** (Sky Temple Gateway): stage 2 is the phazon enrage, which only phazon hurts,
  so `kill` ends it. Her death plays the ending's real-time areas (42, 47, 50, 53, 56) into the
  credits, which silence the console. The step ends there.
- **Alpha Splinter**: the step's shots kill the possessed Alpha before the last `lower`, so its
  death plays inside the fight; the step's death part then sees no cutscene.

Left out: the Dark Samus of 0j_cliff_hall_loop (she leaves for the rooftop, with no death of her
own), the Caretaker drones (no boss type; the kills draw them), and Emperor Ing's escape (its
timer kills even in god mode).

PC desk runs, flat, one step per game, each in its own user and cache folders. "Drawn" is the
pipelines the step used.

| step | time | drawn | stages | death |
|---|---|---|---|---|
| darksamus3 | 177 s | 314 | both | ending areas into the credits |
| alphasplinter | 123 s | 122 | dark Splinters, Alpha, possessed | inside the fight |
| emperoring | 368 s | 186 | all three | cutscene, 30 s |
| bombguardian | 127 s | 125 | 120/80/40 hp | 24 s, no cutscene (it has none) |
| jumpguardian | 142 s | 167 | 550/275/100 hp | cutscene, 27 s |
| amorbis | 247 s | 211 | three rounds | cutscene, 25 s |
| darksamus1 | 154 s | 355 | 50 %, 10 % | cutscene, 31 s |
| alphablogg | 118 s | 122 | all | cutscene, 15 s |
| grappleguardian | 111 s | 132 | all | death played |
| boostguardian | 309 s | 200 | three puddle breaks | cutscene, 23 s, and the Boost Ball's, 21 s |
| chykka | 282 s | 245 | larva, adult (dark and light) | cutscene, 16 s |
| powerbombguardian | 123 s | 157 | four slots | cutscene, 19 s |
| spiderguardian | 179 s | 107 | six phases | cutscene, 19 s |
| quadraxis | 281 s | 277 | knees, three rounds, both slots | cutscene, 20 s |
| darksamus2 | 206 s | 350 | 80/60/40/20/10 % | cutscene, 27 s |

The 15 steps take about 50 minutes on the desk, plus a game start each.

Against the 19289-row list: every PC run's cache has 77 to 80 rows outside the list (74 to 77
mono, 3 of type 0), a desktop baseline with no boss in it. Counted from 80, the boss runs add 3
to 36 more, all mono:
- the three Agon fights: +36;
- the Torvus five: +21;
- Temple Grounds' three: +20;
- one Quadraxis run: +14;
- the rooftop: +9;
- the Boost Guardian and the latest Emperor Ing: +3 each.

The Quest's multiview rows are what the steps are for; they come from the headset run.

**On the Quest 3** (2026-12-20, `--all --only boss`, the output folder seeded with the 12-18 and
12-19 tours' `uses.jsonl`), all 15 steps passed on the first run, in 50 minutes. "New" is the
step's share of the record's greedy cover (`tools/shader_tour_yield.tsv`).

| step | time | drawn | new |
|---|---|---|---|
| darksamus3 | 176 s | 637 | 33 |
| alphasplinter | 127 s | 255 | 2 |
| emperoring | 371 s | 376 | 7 |
| bombguardian | 139 s | 257 | 2 |
| jumpguardian | 146 s | 335 | 0 |
| amorbis | 256 s | 418 | 12 |
| darksamus1 | 136 s | 724 | 241 |
| alphablogg | 117 s | 247 | 0 |
| grappleguardian | 109 s | 290 | 0 |
| boostguardian | 306 s | 405 | 4 |
| chykka | 289 s | 480 | 26 |
| powerbombguardian | 110 s | 308 | 10 |
| spiderguardian | 179 s | 231 | 0 |
| quadraxis | 285 s | 560 | 11 |
| darksamus2 | 229 s | 921 | 85 |

- The rooftop's rows mostly go to the first Dark Samus, who comes earlier in the tour and fights
  the same way. The four steps with 0 draw nothing a cheaper step does not, so a tour without
  `--all` skips them.
- Through adb, as on the desk, Amorbis ran its three rounds, and Quadraxis broke each bomb slot
  on the first try.
- The record: 195 of 1735 steps add pipelines, 79 of 379 minutes (before: 190 of 1720, 43 of
  332).
- The export merged: 19289 -> 19466 rows (+177, 58 of them EyeClipImmediate twins);
  `primedgun_seed.py check` is clean.

The player's 12-19 boss run added 390 rows to the 18808-row list; the steps drew 246 of them
(63 %): darksamus2 219 and darksamus1 186 (the two share most), darksamus3 5, alphasplinter 1.
Of the 144 they missed, 109 are mono, 34 MultiviewClip and 1 MultiviewFull. 16 are TEV programs
the steps never drew (15 of them one stage). The other 128 share their TEV program with a row the
steps drew or the list holds, and differ in other state:

- 58 differ only in ALPHA0's material source (byte 2452: vertex alpha in the player's run, the
  register in the tour's). 42 of them read no rasterised alpha in any stage (no GX_CC_RASA, no
  GX_CA_RASA), so that byte splits the keys of one shader. `pipeline_unused_inputs` resets a
  colour channel no stage reads, but channel 0 counts as read when only its colour is. Resetting
  the alpha half on its own lets those rows share the tour's pipelines: done in the entry
  above.
- 39 differ only in alpha writes (alphaUpdate, byte 2786). The rest differ in blend, dstAlpha or
  depth state.

**The console on Windows.** The console listener now uses Winsock on Windows (`MP2_CONSOLE` on a
desk build), which is how these recipes were worked out. A client that stops reading is cut off
by its send timeout, since Winsock has no `MSG_DONTWAIT`. `SO_REUSEADDR` is left off there: on
Windows it would let a second game take the port this one listens on.

**A hang seen once, in a Quadraxis probe.** The probe sent `send Open` and hit the beacon a second
time with splitters out. The game thread then looped in the ground movement of an actor's move:
- `CGroundMovement.cpp:304` (MoveGroundCollider);
- called from `CGameCollision.cpp:964`, `CStateManager.cpp:4082` (actor Move),
  `CStateManager.cpp:4741` and `CMFGame.cpp:632`;
- inner frames: `CGameCollision.cpp:318/483/529`, `CMetroidAreaCollider.cpp:291/125/147`,
  `CAreaOctTree.cpp:15` and `CollisionUtil.cpp:1129`.

Before it, the log has 18 lines of `[door] 0031 took a hit (damage 20.0)`, then `MP stall: frame
24059 took 344 ms`, then the watchdog's `no frame for 60.1 s (frame 24062); main thread in 'game
update'`. Most likely a splitter (a ground mover) ran away in its move. The tour's rounds break
the splitters, and no tour run hit it.

## Compile Shaders in the launchers; one Vulkan pipeline cache on desktops (2026-12-19, late)

The player's run with the 18808-row list fought Dark Samus on Sanctuary Fortress's rooftop: 316
retail pipelines compiled in play, 287 of them in that fight (`10_cliff_rooftop`); 61 waits, 5.2 s
in all, the worst frame 1.7 s. Their export puts them in the list, with 6 see-through rows and 159
twins: 19289 rows. The tour leaves bosses asleep (`NOT_WOKEN`); its boss steps are the next entry.

**Compile Shaders**, as in Prime 1 (its PORT_NOTES.md has the details). `metroid_prime2_port
--compile-shaders` (or `MP2_COMPILE_SHADERS=1`) runs the startup compile of the list and ends: no
disc, no window, no log file, lazy pipelines off. Its progress goes to stdout, and the last line to
`<user folder>/shader-compile-result.txt`; on Android `PortOverlay::DrawShaderCompileProgress` draws
it in the panel (the entry point has no ImGui include). With the headset on in the settings,
`PortVr::OpenXRPrepareAuroraForShaderCompile` asks for the device a headset start creates, since
Dawn's cache keys hold its features and toggles. The PC launcher's Setup tab and the Quest
launcher's Precompiled Shaders section have the button (`launcher/ui/shader_compile_dialog.cpp`;
`CompileShadersActivity` in the `:game` process; `--es primedgun_shader_cache compile` from adb).

Measured:

- Quest 3, caches cleared: the panel built 4599 pipelines in 140.4 s. The headset start after it, on
  the player's settings: 4599 ready in 9.7 s, 16956 Dawn hits, 4 misses, no hold.
- PC (RTX 5080), Auto with the headset on, so Direct3D 12 with the eye sharing features: 4569
  pipelines in 57.7 s, then 2.5 s with no miss; `dawn_cache.db` 83 MB.
- PC Vulkan, with the monolithic pipeline cache below and NVIDIA's own cache emptied
  (`__GL_SHADER_DISK_CACHE_PATH`): 23.0 s, then 4.3 s; `dawn_cache.db` 28 MB. Before: 57 s and
  2.5 GB.

**Desktop Vulkan: one VkPipelineCache.** aurora enables Dawn's `vulkan_monolithic_pipeline_cache`
on desktop Vulkan. Dawn stores that cache only when the embedder calls
`dawn::native::PerformIdleTasks`, which aurora never does, so the compiled pipelines are left to the
driver's own disk cache. Per pipeline, NVIDIA serialised about 650 KB each, gigabytes that took
longer to write and read back than to compile. Android keeps the per-pipeline caches: the Quest's
packs are those entries.

## The player's 2026-12-19 night run (list 18808 rows)

The player's run with the 18775-row list (Sanctuary Temple's dark side after a warp, then a Torvus
hall): 6 pipelines compiled in play, 2 waits for 122 ms in all, no stall. All six are variants of
list rows: a beam effect with a 3x4 texgen in place of a 2x4 one, a draw without a texture culled
the other way, and a draw with another blend factor or without depth writes. The player's export
puts them in the list: 18808 rows (78.1 MB, xz 564 KiB).

Prime 1's aurora keyed the konst selection of stages that read no KONST input (23 of the 55 retail
misses of its run that night); Echoes' aurora takes konst selections from uniforms, so Echoes has
none of those.

Quest 3, the new APK: 4511 pipelines ready in 11.1 s on a warm start, no Dawn miss (11.9 s on the
first start, none missing either).

## Grapples in the shader tour (2026-12-19, evening)

The player's run with the 18538-row list: 10 pipelines compiled in play, 5 waits for 484 ms in all,
the worst frame 315 ms in 09_cliff_temple. Six are the grapple arm, which no tour step used: its
hard-clipped half drawn see-through, as it is while the arm fades in or out at the start and end
of a grapple (the list had only the faded half, with the clip fade). A probe there drew all six
in the Light Suit and two in the Varia Suit, the same in every beam. The other four, in
0n_cliff_hall (a cutscene's variant and a door's debris), no probe drew again; the player's
export puts them in the list.

**Console.** `grapple <id> lock`, sent a few updates after `grapple <id>` while L is still held:
locks the point as the lock-on press does (CPlayer::PortForceOrbit). In VR the hands and the head
pick grapple points, so with the controllers on a desk the press locks nothing.

**Tour.** New `grapple:<world>:<area>` steps in the 13 areas whose grapple points are on a layer a
new game has on (`shader_tour_enemies.grapple_areas`; two more have them only on layers that are
off). Each point is swung on in each suit, then in the Light Suit with the dark and echo visors,
firing a charged and a tapped shot during the swing; the beam only rotates along.

**Seed tool.** Every faded half of an arm (clipPlaneFade) gets its hard-clipped half drawn
see-through: the same config without the fade and with depth writes, blended by the arm's own
flags.

**Run.** `--all --only grapple`: 13 steps in 13 minutes, none failed. They drew the player's six
grapple pipelines. The record's cover is computed over the measures in the run's folder only, and
the 12-19 runs after the full tour (the merge rerun and the release tour) had each computed theirs
alone; the record is rebuilt from the four runs' `uses.jsonl` together: 190 of 1720 steps add
pipelines, 43 of 332 minutes (it said 140 steps before). 11 of the 13 grapple steps stay in the
cover (13 minutes).

**List.** From the 18538-row list, the player's export and the run's two exports: 18775 rows
(mono 6577, MultiviewClip 6063, MultiviewFull 72, EyeClipImmediate 6063), 78.0 MB, every old row
kept, all 10 of the player's in. The see-through rule adds 71 rows; the run adds 132 that the
player's export does not have. `ctest -L port`: 76 of 76. The APK on the Quest 3: 4505 pipelines
ready in 11.9 s with 61 Dawn misses (rows this headset had never compiled), then 10.5 s with none.

## Map steps, the clip fade and the arms after the beta.4 merge (2026-12-19)

Nobbie's beta.4 (merged as d72e3e34a) batches the map's surfaces and outlines (a mapBatch
pipeline the list never had) and adds a clip fade (GXSetClipPlaneFade: GX_AURORA_SET_CLIP_PLANE
mode 2, ShaderConfig::clipPlaneFade, bit 6 of the perPixelLight byte) to the cannon
(CGunWeapon), the grapple arm and the tracked off hand. The bit was padding, so every older
config keeps its bytes and the list stays valid; only the new draws are new pipelines.

**Map steps.** The tour's `pause` step never opened the map: in Echoes the map screen has its own
button (Z, which the quick panel's map slot presses), and the pause screen has no map. New
`map:<world>` steps, one per world after its pause step: `maprooms reveal` (the whole world's
map, as a map station gives it), Z, X to the dark world and back, A to the universe, B back and B
out (a B in play is a jump), about 14 s. In the first world the map step drew 20 pipelines no
other step of the run drew.

**Seed tool.** `primedgun_seed.py` drops Remastered rows with upstream's test, which treats any
bit of the perPixelLight byte but perPixelLight and clipPlane as Remastered: it would have
dropped every row with the fade as Remastered. It now leaves clipPlaneFade out of the test too.

**Run.** The merged APK on the Quest 3, `--all --only pause,beams,map`: 20 steps in 6 minutes,
none failed. Record: 204 of 1706 steps add pipelines, 37 of 314 minutes.

**List after the map run.** Built from the 12-19 list and the run's two exports: 18183 rows (was
18021), every old row kept. 162 new: mono 52, MultiviewClip 55 and their 55 EyeClipImmediate twins; in each kind
24 with the clip fade, 21 with the clip plane, 1 mapBatch, and 6 (mono) or 9 others. 75.5 MB.
`ctest -L port`: 76 of 76. The APK with it on the Quest 3: 12317 rows merged, 4183 pipelines
ready in 9.1 and 9.7 s, no Dawn miss.

**The player's run.** A short play of that APK (4183 pipelines ready in 9.7 s): 12 pipelines
compiled in play, in three hitches of 289 ms, 295 ms and about 130 ms. All 12 are arms drawn with
the new clip (the clipped and the faded pipeline, mono and multiview), in GX states the run above
never drew them in: after a scan (alpha writes on, with a destination alpha), after a broken door
(a lighting channel off), and the off hand in another suit. Before the merge these arms drew
unclipped and the list had those states; the clip makes two new pipelines of each.

**Suit steps through the visors.** The arms draw with what the visor leaves of the GX state, so
the `suits` and `lefthand` steps now switch every visor in each suit (about 2 s a suit).

**Release tour.** The release plan on the merged APK: 201 steps in 54 minutes, 197 passed. The 4
that failed failed in earlier tours too: Hive Chamber's dark shots (the warp never lands), the
dark Moth Lord sanctuary's two cutscenes (their objects are missing after the steps before; they
passed on 12-17) and the dark Final Gate's cutscene, which passed on `--resume`. Record: 140 of
1707 steps add pipelines, 28 of 319 minutes.

**List after the release tour.** From the 18183-row list, the player's export and the tour's two
exports: 18538 rows, every old row kept, the player's 12 in. 355 new: mono 120, MultiviewClip 117
and their 117 EyeClipImmediate twins, MultiviewFull 1; per kind about 30 clipped, 28 faded and 60
others. 77.0 MB. `ctest -L port`: 76 of 76. The APK on the Quest 3: 12555 rows merged, 4361
pipelines ready in 10.1 and 9.7 s, no Dawn miss.

## Targeted kills in the shader tour (2026-12-19)

Prime 1's tour now kills only where the disc has enemies (its PORT_NOTES, 2026-12-19); this
does the same here. The time saved is small, as the record had kills at 4 minutes in all (an
area without enemies takes no time); the gain is in the enemies the tour never met.

**Enemy index.** `tools/shader_tour_enemies.py` reads every campaign area's script layers from
the disc. A creature is an object with a patterned-AI block (property 0xB3774750, which every
CPatterned loader reads); its kind is the object's type and the block's animation set (ANCS and
character), so a Dark Pirate counts apart from a Space Pirate. Bosses (Dark Samus, the
guardians, Chykka, Quadraxis, Emperor Ing and the like) are left out: their fights start them.
The default layer states come from the layer table after the MLVL's area list
(`echoes_disc.parse_mlvl` now gives the list's end). 64 kinds, 102 counted per world, in 133
areas; per world, 70 areas hold them all, 15 of them with a layer switched on for the 18
kind-world pairs a new game never shows.

**Tour.** Kills run in those 70 areas and in the areas whose recorded kill step killed
something: 84 steps, not 279 (`--everywhere` keeps every area). A kind is killed once per world,
as before, but kinds are now the disc's (the object's editor id, which `objs` prints, names it;
an object the disc does not list, a generated one, counts by its class). A kill step that
switches a layer on (the console's `layer` only switches layers on) makes the game start again
for the next step. An enemy listed inactive gets `send` Activate and 30 updates; one that stays
inactive is left, and the log names both cases; sleeping bosses are not woken. An area may kill
as many kinds as the cover expects there, at least 4. `--rooms-of`, `--plan` and the record's
`Steps.finish(planned)` work as in Prime 1 (`--all --only suits --rooms-of suits,lefthand,shots`:
40 areas). The release tour plans 194 steps, about 33 minutes of steps; `--all` 1703.

**Run.** `--all --only kills` on the Quest 3, seeded with the 12-18 measures: 84 steps in 12
minutes, none failed, 34 enemies woken and killed. 68 kinds killed (38 classes before), 100 of
the disc's 102 kind-world pairs: missed are a Dark Trooper of GFMC Compound and a Pirate
Commando of its dark twin, which the step never found alive. Record: 201 of 1706 steps add
pipelines, 34 of 313 minutes; kill steps keep 447 rows (629 before: the rows of kill steps no
longer planned leave the record, though not the list).

**List.** New `assets/primedgun_pipeline_cache.db` from the PC cache and the exports of the
four tours (12-16 rooms, 12-16b, 12-18, 12-19): 18021 rows (was 17952): mono 6328,
MultiviewClip 5811, MultiviewFull 71, EyeClipImmediate 5811; 71.4 MiB, every row of the 12-18
list kept. `ctest -L port`: 71 of 71. The APK with it on the Quest 3: 12210 rows merged, warm
starts 4089 pipelines ready in 9.0 and 10.2 s (4077 in 10.3 s on 12-18), no Dawn miss.

## Compressed shader packs; the player's run (2026-12-18, evening)

**The player's run.** A short play of the APK above (warm start: 4077 pipelines ready in 10.1 s,
no hold, 15179 Dawn hits and no miss) drew one pipeline the cache did not hold, and waited 113 ms
for it once in the whole session.

**Packs are published xz-compressed.** A pack's rows are zstd-compressed one by one
(`gpu_cache.cpp`), so the file as a whole compresses little with a small window; but the compiled
binaries share much from one row to the next, and xz -9 (64 MiB dictionary) finds it across the
whole file: the 2026-12-16 dev pack goes from 91.1 MiB to 39.2 (preset 6, 8 MiB dictionary: 58.9;
zstd -19: 59.1). Storing the rows raw and compressing the file only gains 5 MiB more and would
leave the headset's cache uncompressed, so the rows stay as Dawn writes them.
`tools/shader_pack.py capture` and `pack` write `<pack>.db.xz` beside the database and make it
the manifest entry's asset: `size` and `sha256` are the download's, and `compression: "xz"`,
`unpacked_size` and `unpacked_sha256` the database's (`verify` and `info` take either file). The
launcher (`ShaderPacks.kt`) downloads it beside the import file, unpacks it with XZ for Java
(`org.tukaani:xz` 1.10, 0BSD, memory limited to 100 MiB: xz -9 needs about 65 MiB) and checks the
database's size and SHA-256 before the rename; an entry whose compression it does not know is not
for it, and one without `compression` is still the database itself. Unit tests:
`ShaderPacksTest` (the entry, unknown compressions, a round trip, a damaged or oversized stream).
A real xz -9 pack of 38 MiB unpacked through `ShaderPacks.unpackXz` on the PC in 2.9 s. No pack is
published yet, so no released launcher reads the old form. Prime 1 has the same change.

## Console presses in VR, warm starts, more tour steps (2026-12-18)

From the 2026-12-17 headset test of the APKs with the new lists, the same work as Prime 1's (its
PORT_NOTES.md, 2026-12-18).

**Console presses never reached the game in VR.** `PortInput::Hold` (the console's `press` and
`stick`) is written to pad 0's virtual pad by the input script, and `PortVr::VrPadUpdate` writes
that same virtual pad again from the headset controllers. A Quest on a desk reports hand tracking
(`/interaction_profiles/khr/simple_controller`) as connected controllers, so every console press
was replaced: in the tours of 2026-12-16 the ball, bombs, boost, power bomb, shots, charges and
the pause screen never happened (`beam`, `visor`, warps, `give` and kills are commands and did).
`PortInput::HeldPad` now gives the hold to the VR pad, which adds it to its own (buttons together,
a stick the console moves wins, trigger travel the larger). Quest 3: `press x` forms the ball and
leaves it.

**A warm start says "Loading shaders" and does not hold.** The test's logs showed the hold at
every start: a warm Quest 3 builds its list of about 3,900 pipelines in about 10 s, from cached
binaries. `port_shader_hold.h` (Prime 1's file) also reads Dawn's cache lookups
(`aurora_get_dawn_cache_lookups`, `gpu_cache.cpp`, byte-identical to Prime 1's): a warm start (16
lookups or more, no more than one miss in 20) holds only past 20 s, and `port_shader_toast.cpp`
and the headset's toast read "Loading shaders" without the skip line. Quest 3: hold not needed
(3343 queued), 3955 pipelines ready in 10.7 s, 14774 Dawn hits and no miss; the headset showed
"LOADING SHADERS 271 / 3821" over the health and safety screen.

**More tour steps** (`tools/quest_shader_tour.py`): `suits:<world>:<area>` (the Dark Suit and the
Varia Suit in the area, a shot and the ball in each; the tour wears the Light Suit otherwise),
`lefthand:<world>:<area>` (the three suits with the cannon in the left hand, `settings
vr_use_right_hand 0`), `shots:<world>:<area>` (every beam, a shot and a charge, then a missile,
from the cannon and at the area's nearest door with `shoot <door>`: on a desk the untracked hand
leaves the cannon aiming beside the view, and the test's door hits were new pipelines) and, in the
first world, `pause:<suit>:<hand>` (six steps). A test of the first area (Temple Grounds' Landing
Site) on the Quest's cache: 22 new rows in ten steps; the first pause screen drew 15 pipelines
the boot did not and its left-handed one 10 more, the suits step 38, the left hand 12, the door
shots 14.

Results (Quest 3, 2026-12-18, `--all --only beams,pause,visit,suits,lefthand,shots`, the
2026-12-16 measures of the other steps kept in `uses.jsonl`; visits and beams measured again,
since their presses never happened before): 1131 steps in 3 h 44, one failed: the shots on the
dark side of Hive Chamber B, where the area's script takes Samus's items (the Ing's theft), so
`beam dark` found no Dark Beam; `cmds` now gives the kit again on "not owned", but a retry from a
new game never reached that area ("area slot 27 never came up"), so it stays out. 268 areas had a
door to shoot, 10 none. The record keeps 236 of 1902 measured steps: 34 of 309 minutes.
Pipelines no cheaper step draws: kills 629, cutscenes 523, area visits 512 (54 of 279), the suits
280 (19 areas), the left hand 244 (10), world boots 189, the shots 101 (15), beams 40, rides 22,
deaths 10, the pause screens 8. As in Prime 1, an area's lights seldom make new pipelines. The
Quest's own cache went from 12199 to 12348 rows. New `assets/primedgun_pipeline_cache.db` from
the PC cache and the exports of the three tours: 17952 rows (was 17667): mono 6307,
MultiviewClip 5787, MultiviewFull 71, EyeClipImmediate 5787; 74.6 MB, under GitHub's 100 MB
limit for a file (docs/RELEASING.md, Sizes). The APK with it on the Quest 3, warm: 4077 pipelines
ready in 10.3 s, no hold, no Dawn miss.

## Shader tour: cutscenes, portal rides, measured steps, fast reruns (2026-12-16)

The same work as Prime 1's (its PORT_NOTES.md, 2026-12-16): the shader tour (below, 2026-12-15)
left the cutscenes out, so a first play still compiled their shaders, and every rerun took the
whole tour.

**Cutscenes and rides.** `tools/shader_tour_cutscenes.py` reads every area's script from the disc
(`--disc` or `MP2_DISC`) and lists what starts each cinematic camera (a relay, trigger or timer
state, a direct camera, or a sequence timer's `play`), with the layers it needs, and each portal
dock's ride: 429 starts in 163 areas, 54 rides. A cutscene step loads the world again into that
area (`world <wid> <mrea>`: `warp` to the current area does nothing), streams in the layers it
needs (`layer`; developers' layers are refused), then fires the start with `cinespeed 4`
(`CMFGame` scales the tick's dt while a `CCinematicCamera` is current), `skipcine 0` and
`cardserial 0` (no card: a save station's cutscene skips the save screen, which would stop the
world). It ends like Prime 1's, or when the world stops and six presses do not start it again. A
ride step tells the dock to take the player across (`portal fast`) and waits for the other side.
New console commands: `fire`, `cinespeed`, `layers`, `cardserial`, `pipeuse`; `status --json`
gives `"cinematic"`.

Traps met on the way, now handled by the script: after the Landing Site's cutscenes the player had
lost the kit (the next visit failed on "visor 'dark' not owned"): a step after a cutscene gives it
again. Some cutscenes end on a prompt no button closes, and some (energy controllers', items')
leave the world where neither a warp nor a world reload lands: the next step waits 60 s, then
starts a new game in its area. An arrival cutscene that takes no skip plays at `cinespeed 8`
until it ends. Once Samus has died, the game over stops the world's updates and with them the
console: the death step measures while she dies.

**Measured steps.** The same tap and record as Prime 1's (`aurora_pipeline_use_tap`, console
`pipeuse`, `tools/shader_tour_steps.py`, `tools/shader_tour_yield.tsv`, layout 16.3.1): without
`--all` a tour runs only the steps the record keeps and those it does not list.

Results (Quest 3, 2026-12-16, `--all`): 1056 steps in 3 h 24, 40 failed (most of them the traps
above, fixed afterwards); `--resume` passed 39. Left out: `12_temple_finalgate_dark`'s cutscene
`002a0381`, where the console stopped answering twice. One crash, warping out of
`07_temple_mothlordsanctuary` after its cutscenes were played out of order: SIGSEGV in
`CGenericFSM2State<CPatterned>::Reset`, from `CStateManager::DispatchScriptMessages` while
`CGameArea::Invalidate` freed the area's objects; the retry passed. Not seen in play, not
investigated.

The record keeps 224 of 1060 measured steps: 31 of 157 minutes. Pipelines no cheaper step draws:
kills 704 (73 of 279), cutscenes 679 (75 of 428), area visits 611 (63 of 279), world boots 181,
beams 46, rides 39 (4 of 54), deaths 14; the pause screens draw nothing the others do not. The
Quest's own cache went from 11637 to 12145 rows. New `assets/primedgun_pipeline_cache.db` from the
PC cache and the exports of both tours: 17667 rows (was 16674): mono 6211, MultiviewClip 5697,
MultiviewFull 62, EyeClipImmediate 5697; 71.7 MiB (was 67.6).

## Quest: resident model geometry off on Android (2026-12-16)

A Quest 3 play of c320ca1a0 ran at 13 to 30 FPS of 72 with the GPU busy all the time, where public
beta.3 holds 72. Upstream 0.16.0 (merged 2026-11-24, `9318a0ce2`) brought `da6021fcd`, "models
keep their vertex arrays on the GPU" (`MP2_GX_RESIDENT_MB`, default 16 MiB): on the Quest it
makes the GPU frame about ten times longer. `platform/main.cpp` now defaults it to 0 on Android
(`// PortVr:`); PC keeps 16, and `MP2_GX_RESIDENT_MB` still overrides it. Confirmed in the
headset: 72 FPS again.

Measured at the desk in the player's room (Agon Wastes, Save Station C, a copy of their quick
resume on a scratch profile), VrApi's logcat line, median of 40 s:

| Build | Setting | FPS | GPU ms |
|---|---|---|---|
| beta.3 `f7240b61a` | player's settings | 72-73 / 72 | 7.5 |
| `1906766c2` (before the shader work) | player's settings / defaults | 13 / 72 | 73.3 / 74.6 |
| `c320ca1a0` | player's settings | 13 / 72 | 73.4 |
| `c320ca1a0` | `MP2_GX_RESIDENT_MB=0` | 72-73 / 72 | 8.1 |
| `c320ca1a0` | `MP2_GX_RESIDENT_MB=1` | 12 / 72 | 82.7 |
| `c320ca1a0` | 16 MiB, array scale pinned to 1 | 12 / 72 | 82.8 |
| Prime 1 `ed36506ed`, Landing Site | defaults | 72-73 / 72 | 9.6 |

What it is not: the frame buffers that resident geometry also takes whole on Android (30 / 96
MiB of vertices and arrays instead of 10 / 16; with the arrays' scale pinned to 1 they stayed small
and the frame was as slow), nor the amount kept (a 1 MiB region, nearly empty, cost as much), nor
texture vertex fetch (off on the Quest in every run). Resident uploads are batched with the frame's
staging copies, so no pass is split for them. What the Adreno does with it is not known; a GPU
profiler would tell. The Quest is GPU bound, so the CPU copies the feature saves buy nothing there.

To A/B `MP2_GX_*` on the Quest, the variable must be in `PrimedGunVrActivity`'s
`TEST_ENVIRONMENT` list (a test build), passed as `--es NAME value` to `am start`.

## Precompiled shaders: PrimedGun's seed, the compile hold, Quest packs (2026-12-15)

Same work as Prime 1's (its PORT_NOTES.md, 2026-12-15), so a first play has no shader stutter
and no long wait, above all on the Quest 3.

**PrimedGun's seed.** Echoes had Aurora's extra-seed code but no seed, tool or wiring, and the
Quest started from no seed at all: CMake built upstream's seed into the Android library but
defined `MP_EMBED_RESOURCES` only for `metroid_prime2_port`, while `port_embedded.cpp` (the
lookup) is compiled in `mp_port_audio`, so `PortEmbedded::Find` saw an empty table and the log
said "No bundled initial pipeline cache found at './initial_pipeline_cache.db'". Fixed: the
Android branch defines it for `mp_port_audio` too, as the desktop branch did (an upstream bug, in
0.16.0). `shader_pack.py` now stops when the PrimedGun seed is missing. `tools/primedgun_seed.py`
(ported from Prime 1: same offsets, perPixelLight stored as 0 since the loader sets it, the gun's
clip plane kept as retail, older-epoch sources refused) builds
`assets/primedgun_pipeline_cache.db`; CMake embeds it beside upstream's seed on the desktop and in
the Android library (`MP_EMBED_SEEDS`; the dead APK asset include is gone); `platform/main.cpp`
passes it as `pipelineCacheExtraSeed*` and asks for its eye rows once OpenXR is prepared
(`MP2_PIPELINE_SEED_EYES=1` on a flat start); ctest `port_primedgun_pipeline_seed`. The first seed
comes from the dev PC's VR cache only (`build/vr/user`, 8485 GX rows): 9519 rows, 38 MiB (0.9 MiB
compressed, and the APK compresses its libraries). MultiviewClip rows are twins of the PC's
EyeClipImmediate rows; MultiviewFull rows need a Quest cache (the shader tour).

**Compile hold.** `platform/include/port_shader_hold.h` (same file as Prime 1's) decides; Echoes
draws it in `port_shader_toast.cpp` (a "Press A or Start to play now" line under the count) and
the headset's toast through `PortVrHost::ShaderHoldActive()`. Hook in `CSplashScreen::OnMessage`
before the resume prompt; A or Start on controller 0 plays now. Setting `wait_for_shaders`
(Video, default on), `MP2_SHADER_HOLD=0|1` for one run.

**Packs.** `gpu_cache.cpp` is byte-identical to Prime 1's (import and hit/miss log), and so are
the launcher's `ShaderPacks.kt`, `ShaderPackController.kt`, `ShaderCacheTools.kt` (game `echoes`,
caches in `files/cache`), the Setup tab row, the JNI `gpuIdentity()` and `tools/shader_pack.py`.
`PrimedGunVrActivity` takes `--es primedgun_test_profile <name>` (user folder
`profiles/<name>`, so a scripted run has default settings and leaves the player's alone) and
passes `MP2_CONSOLE` and `MP2_SHADER_HOLD`.

PC checks (RTX 5080, D3D12, scratch `MP2_USER_PATH`/`MP2_CACHE_PATH`, flat): cold, 3705 seed rows
merged, 1386 pipelines ready in 20.5 s, the hold waited (one run was skipped by a press on the
attached pad); cold with `MP2_PIPELINE_SEED_EYES=1`, 6612 rows, 2510 pipelines in 45 s, hold
released on "compile done" after 35.7 s; a pack of that run's cache: 7803 entries imported, 9569
hits / 0 misses, 2510 pipelines in 1.3 s, no hold. Port tests 70/70. Not checked yet: memory on
the Quest after the compile, the hold in the headset, the launcher row (the Quest's cold time and
pack: see the tour results below).

**Shader tour** (`tools/quest_shader_tour.py`, run on the Quest 3 on 2026-12-16; the area
lists need the disc: `--disc` or `MP2_DISC`). On the Quest, scratch profile, console 4780 over
`adb forward`: a new game per campaign world (`MP2_WORLD=<world>,<mrea>`), `warp <slot>` to each
of the 279 area slots `tools/world_areas.py` lists (the `game_end` slots left out: they roll the
credits), waiting on `status --json` and `settled`; per area four facings, every visor (the dark
and echo visors redraw the area), the ball with bombs, boost and a power bomb, and the area's
enemies killed (`objs`, `face`, `kill <uid>`; only the player's area ticks), each class once per
world. The first area of each world also fires every beam through every visor with a charge and a
jump per beam, then `pipeline_seed.con`'s missile, combo, power bomb, seeker and screw attack
moves paced by the clock: lights and fog are uniforms, not pipeline keys, so the arm cannon and its
shots draw with the same pipelines everywhere. The pause screen once per world, and at its last
area Samus dies (`kill` without an id). It exports the app's caches before and after;
`primedgun_seed.py build` then takes the PC cache and the export. Resumable (`done.txt`).

Results (Quest 3, 2026-12-16, 1 h 20): 279 of 279 areas, no failure, 38 enemy classes killed
(Dark Samus, the Ing, Splinters, Sporb parts, turrets among them). The tour ran on the build with
the seed lookup bug, so its export holds only what the tour drew (7877 rows), which is what the
tour is for. The player's alpha.2 Quest cache was already epoch 3 and the tour's export holds it.
New `assets/primedgun_pipeline_cache.db` from the PC cache and the export: 16674 rows (the
PC-only seed had 9519): mono 5926, MultiviewClip 5347, MultiviewFull 54, EyeClipImmediate 5347;
67.6 MiB, so the Android library is 109 MB (was 76; the APK 33.8 MB).

On the Quest 3 with the seed lookup fixed: 78 upstream rows and 11327 PrimedGun rows merged (the
5347 EyeClipImmediate rows left out: PC VR draws with them, the Quest does not), 3622 pipelines.
Cold start (caches cleared, headset awake): the hold estimated 86 s and let go at 97.9 s on
"compile done", pipelines ready at 99.8 s. Pack (1.0.0-beta.3 dev build, versionCode 7, GPU
identity e3a6c1b189640743): 11691 Dawn entries, 79.3 MiB of blobs, a 91.1 MiB file. `verify` on
cleared caches: 11691 imported, 3622 pipelines ready in 7.6 s, 13562 hits / 0 misses. 7.6 s is
still over the hold's 5 s, so a pack start shows the count for about 6 s (Prime 1's 4.6 s does
not hold). Not published: a pack is only valid for the exact APK released. Not measured: memory
after the compile.

The first capture failed twice at the desk: the guardian's out-of-boundary dialog kept the
launcher's window from being placed (and most likely held the game at GPU init for the whole
900 s), and the shell cannot overwrite the game's own 0640 log, only remove it.
`shader_pack.py` now pauses the guardian for its run, removes before giving logs back, and does
its cleanup even when the restore fails.

## VR menu CROSSHAIR switch (2026-11-24)

The user asked for a way to turn the aiming crosshair off in the headset. Same change as Prime 1's:
VR setting `vr_crosshair` (default on), VR menu CONFIG > CROSSHAIR (page 3, after FLOATING HUD), F1
VR tab checkbox. `PortVr::VrHideCrosshair()` makes `CCompoundTargetReticle::DrawCrosshairs` (both
styles) and `PortTriDrawAiming` return for player 0 while the headset runs; the lock-on, scan and
grapple reticles stay, the desktop always draws it, and `crosshair_opacity` is left alone. Not in the
launchers. `port_vr_menu` covers the row, its toggle and the reset.

## Upstream 0.16.0 merged (2026-11-24)

The upstream repository is gone: github.com/Odrannnn/MetroidPrime2Port and the Odrannnn account
answer 404 since mid-November, so `git fetch upstream` fails. Its last commits survive in forks that
kept the history: Timdeuces/MetroidPrime2Port's `preserve` branch ends at `1cbd4180c`
(2026-11-13: 0.16.0 and one commit), and tib-kpl/MetroidPrime2Port and bshar1865/MetroidPrime2Port
contain it too. It descends from the last upstream commit fetched here (`3db89b73d`), and every
first-parent commit after it is Odran's (rivyr's and BubbleTea033's PR branches come in through his
merges), so the content is upstream's, unchanged. No fork holds a later upstream commit, and
Software Heritage's last visit (2026-11-06) is older. The local `refs/remotes/upstream/port` was set
to `1cbd4180c` by hand.

123 upstream commits since `9ec12fe36`: releases 0.13.0 to 0.16.0, the special menu (#132), the
resume Yes/No, skip prompt, F1 hint, shader count, note and update toasts drawn in the game's own
boxes (#113, #119), the button ring drawn as geometry (#102), Steam Input gyro and back buttons
with Steam Deck glyphs, the pad used last plays player 1 (#120), model vertex arrays kept on the GPU
(`MP2_GX_RESIDENT_MB`), per-frame array copies, opt-in Prime 1 air physics and boost ball (#122),
Precise stick deadzones, beam doors that stay unlocked, charge-only beam ammo, the Phazon shot cheat,
Trilogy save import, the PAL card signature, and cleanups (shared UTF-8 path helpers, 67 unused port
functions dropped, the plain setting accessors as table rows).

Conflicts (17 files):
- `CMakeLists.txt`: our OpenXR block; upstream retired `MP_BOOT_STUBS`.
- `aurora.cpp`, `command_processor.cpp/.hpp`, `input.cpp`: as in Prime 1's merge (upstream's
  `aurora_joystick_update_ns` next to our tagged `aurora_end_frame*`; the per-frame array copies
  after our de-index plan and bind-group cache).
- `CGuiModel.hpp/.cpp`: the wrist display's alpha and upstream's `PortPromptRing` both kept.
- `cheats.cpp`: the buttons call upstream's `PortCheats::FullHealth`/`GrantEverything`; the VR menu's
  `CheatFullHealth`/`CheatGrantEverything` now wrap them (`PortCheats::PlayerInGame` replaces our
  `GamePlayerState`).
- `port_prompts.h`: `IsPromptAsset` is gone upstream; our `PromptButtonForAsset` stays.
- `platform/main.cpp`: our OpenXR start before `aurora_initialize`, then upstream's
  `CCubeModel::PortSetResident`.
- `port_mouse.cpp`: `TouchEnabled()` had no caller and upstream dropped it, with our gate in it.
- `port_overlay.cpp`: `HudWide()` stays written out (off while the headset runs); its row in
  `port_overlay_accessors.inc` is replaced by a comment.
- `CPlayerDynamics.cpp`: our directional move and upstream's Prime 1 air stick frame both kept.
- `port_savestate_fields.cpp` takes upstream's cached fingerprints; `port_savestate.h` comment,
  `settings.cpp` and `src/MetroidPrime/main.cpp` includes kept from both sides.

Build fix: the console had two `rezbit` commands (ours from `b3a67b4bd`, upstream's `bca5bb107`).
Upstream's is kept, so desk checks now use `rezbit start` / `rezbit stop`.

Checks: build/vr, `ctest -L port` 69/69 (macho and entity schema skipped), the TARGET_PC strip-diff
against `upstream/port` adds no non-PC text, and a desktop run from the card's save (Temple
Grounds) quits cleanly. Not checked: the Quest APK. Upstream's game-drawn prompts and toasts are
drawn after the IOWin draw, under whatever stereo route is current: on the virtual screen (boot,
title) that is fine; in immersive play (the cutscene skip prompt, note toasts, the special menu)
they are unchecked.

User's headset check (2026-11-24): the boot's resume question and the startup shader count each
showed twice, the VR panel over upstream's new game box. The user chose upstream's box for the
resume question and the VR panel for the shader count:
- `PortVrHost::ResumeQuestionShown` (vr_host_echoes.cpp) now always answers false, so the panel
  never asks. In `ResumePromptTick` the headset reads the game box like the TV does (left/right
  moves the highlight, A or Start answers it), plus the stick's left/right (the VR controllers send
  no D-pad outside gameplay; one step per push past half travel) and B for no.
- `PortShaderToast::Draw` (and `Bottom`) skip the game's count while the headset runs.

## Visor effects follow the head (2026-11-09)

Ported from Prime 1 (MetroidPrimePortVR 344aabfc6, user-confirmed there). Water off the visor, rain
splashes, goo and hits on the visor are `CHUDBillboardEffect` generators drawn 0.01 units past the
first-person near plane (0.2). The billboard port placed the headset player's ahead of a CPU head
pose (`VrHeadViewTransform`: upright, no roll) and drew them as world geometry, so they lagged the
eyes' own pose, ignored head roll, were clipped by a few millimetres of head movement, sat some
14 cm from the eyes (about 25 degrees of disparity, which cannot be fused), and the refracting
(TIND) drops were culled by the body camera's near plane once the head turned away from the body.

Now player 0's effect stays in the game camera's space as on the TV (retail `PreRender`), its
generator is marked (`CParticleGen::PortSetVisor`), and `CHUDBillboardEffect::Render` (the
render-last queues) or the renderer's sorted list draws it between `PortVr::VrBeginVisorDraw` and
`VrEndVisorDraw` on the new aurora route `AURORA_STEREO_ROUTE_VISOR` (12): head-locked like the HUD
but without its scales, the eye offset scaled by `aurora_set_stereo_visor` (0.21 / (20 units x
`vr_metroid_hud_distance`), so the effects read at the HUD's distance while their depth stays the
game's). Inside a visor draw `VrParticlesFaceHead()` is false, so `VrParticleBillboard` and the
swoosh ribbons keep the TV's camera-facing quads. Spawns spread over the eyes' field of view
(`VrEyeTangents`) instead of the game camera's 4:3 frame. The visor goo's view check uses the head
for player 0. Regression: `port_vr_stereo` visor case. The user confirmed in the headset that the
rain and the water on the visor look good.

## Apple Vision Pro (2026-11-08)

The Metroid Prime port's visionOS layer (its docs/VISIONOS.md and PORT_NOTES entry of the same day),
which comes from Wiicompiled VR, carried over: docs/VISIONOS.md here. The files are shared with
PrimedGun v2 byte for byte (platform/vr/visionos, openxr_metal.mm, platform/visionos,
extern/aurora/lib/webgpu/metal_interop.cpp, visionos/App) except visionos/App/GameInfo.swift,
the app's names and the icon. Echoes' differences are CMake definitions, not edits:
visionos_host.mm gets `MP2_` switches, `settings.cfg` and `metroid_prime2_port`
(MP_VISIONOS_ENV_PREFIX, MP_VISIONOS_SETTINGS_FILE, MP_VISIONOS_PROGRAM_NAME), and
launcher_bridge.cpp the game's name.

- The CMake structure differs from Prime's: openxr_metal.mm is in mp_port_vr; the framework
  (MetroidPrime2Game) is assembled from the scoped module objects as the other branches are, and
  links without aurora::main; MP_SDK_HEADERS_ONLY=OFF comes from visionos/Build-VisionOS.sh.
- The REL module scoping runs with `--format macho` there as on iOS; llvm-objcopy comes from
  Homebrew's llvm.
- Dawn is the same revision as Prime's, so its visionOS packages are interchangeable.
- Checked in the visionOS simulator: the USA NKit disc mounts (G2ME01 1.00), the session reaches
  FOCUSED, the health warning shows on the virtual screen, and a quit saves settings.cfg and returns
  to the launcher.
- The first headset run crashed at Play in Dawn's MetalPixelFormat: BC texture compression is
  enabled on the iOS family but mapped to Metal only on macOS (tools/Build-VisionOSDawn.sh now
  patches it), and port_logfile.cpp's forked copier left the log empty there (fork() is forbidden on
  the iOS family; a thread copies instead). After both: the session reaches FOCUSED on the headset
  and a quit is clean. Unchecked: gameplay in stereo, the Sense controllers, comfort.

## The Rezbit virus in the headset (2026-11-04)

User report: a Rezbit's virus (`CPlayer::StartRezbitState`, held until the L + R + B reboot that
`CHintState`'s `kBHT_TriggersAndB` waits for) froze the headset's image, and the reboot prompt did
not match the controllers, so the reboot could not be done. Three faults, plus a fourth seen on the
way:

- Freeze: `CRezbitEffectIOWin` holds the frame 7 to 30 ticks out of every few while the virus is
  in (`CGraphics::PortSetHoldFrame`: no frame opens), so the eyes kept a stale image almost the
  whole time. With OpenXR running its frame count is zeroed: no holds. The static, the corrupted
  text and the sound stay.
- Reboot: the gameplay layout never sends R (the weapon trigger is the game's A). While the virus
  is in, on foot or in Morph Ball (not in a menu, where B backs out), `VrPadUpdate` adds L from
  lock, R from shoot while lock is held (a lone R is the game's free aim) and B from jump. Default
  layout: off trigger + weapon trigger + jump (look stick up, or A/X with the primary-button jump);
  custom layout: its lock, shoot and jump.
- Prompt: STRG_Main's `RezbitSuitSoftwareVirus` is `&image=967A3516; + &image=D89B9F7C;
  + &image=SI,0.70,0.68,53B7AC95; to reboot system.` (the L, R and B prompt art). While the
  controllers own port 0, `PortVr::VrRezbitRebootText` puts each control's name in place of a tag
  whose texture is L, R or B (`PortPrompts::PromptButtonForAsset`, new): "Left trigger + Right
  trigger + Right stick up to reboot system." by default. Button names follow the custom layout's
  label family, or the runtime's interaction profile in the default layout.
- The corrupted text and the reboot's boot log (`CSamusHud::Draw`) are an orthographic draw, which
  the head-locked route spread over each eye's whole image: now `HEAD_LOCKED_2D`, on the HUD's
  plane under the memo.

Console `rezbit [0|1]` starts the virus as the Rezbit's attack does (no particles or sounds) or
clears it; with no argument it prints the state.

Desk (SteamVR, 120 Hz, scale 1.00, `nodarkair 1` + `god 1`, since the Dark Agon spawn kills Samus by
about 19 s): infected 13-25 s, immersive throughout, no repeated layers except at screenshots
(`[xr-diag]`, `MP2_VR_LOG=1`); the console's L + R + B gave
infected, recovering, none; eye captures show the text on the HUD plane. Flat (`MP2_VR=0`)
unchanged: the holds and the pad's own prompt icons. Render cost while infected rises from 7.3 to
8.7-10.6 ms (83-97 layers/s at 120 Hz), growing with the corrupted text; not addressed. Desk
controllers report not connected, so the VR chord and the prompt's names need the headset.

Merged origin/OpenXR (Nobbie, 70 commits to `74b19b1b4`: upstream 0.8.0, Quest updates, launcher
theme) as `e87a5eeb2`. Conflicts: this log (both entries kept) and `ApplyChangedSetting` (the
`graphics_backend` case kept ahead of the new fall-through to `ApplySetting` for every key). Port
tests 60/60 (two skipped).

## PC VR on Vulkan, and the launcher's Graphics API (2026-11-04)

As the Metroid Prime VR fork (`b17d58909`, its PORT_NOTES "VR: PC VR on Vulkan"): Graphics API =
Vulkan with VR on runs the headset through the Quest's direct presentation on Windows
(`vr/openxr_windows.h` holds D3D12 or `OpenXRVulkanDirectBackend`); Auto and D3D12 keep D3D12. The
VR and Aurora files are the fork's, byte for byte apart from the licence line and the `MP2_`
names. Aurora's direct bridge finds the patched Dawn's entry points in `webgpu_dawn.dll` at run
time, so the stock Dawn still starts (Vulkan VR then logs that it needs the patched one and the
game runs flat on Vulkan). Vulkan-Headers v1.4.335 are fetched by the root CMakeLists.

`tools/Build-WindowsDawn.ps1` builds the patched Dawn from aurora's desktop pin, `118436b3` (the
Quest's patched Dawn stays at `1155e0ed`); `quest/dawn/apply.py` applies to it unchanged. Configure
with `-DAURORA_DAWN_PACKAGE_URL=<path>` and `-DAURORA_DAWN_PACKAGE_SHA256` (the script prints both).

The launcher's Port Config tab has Graphics API (`graphics_backend`); `ApplyChangedSetting` keeps a
change made while the game runs for the next start instead of writing the running API back.

Desk (PSVR2 through SteamVR on the desk, 120 Hz, scale 1.00 = 3400x3468 eyes, pipelined,
`MP2_USER_PATH` copy with the user's card, `MP2_SKIP_FRONTEND=1 MP2_SKIP_CINEMATICS=1
MP2_SKIP_INTRO=1 MP2_WORLD="42b935e4,01_sand_entrance_dark"`): gameplay at 5 s, immersive in both
eyes on Vulkan (eye captures at 30 s); over 41 s of immersive play Vulkan 119.6 layers/s, 13
skipped slots, render 7.25 ms, and D3D12 with the patched DLL 119.7, 15, 6.94 ms; no failed
submission; clean quit. Without `MP2_SKIP_FRONTEND` a world boot waits at the title screen, whose
attract video looks like gameplay in a capture. Port tests 59/59 (two skipped). Not yet checked in
the headset by the user.

## Local Quest full port-options panel (2026-11-02)

Port Config > Open Full Port Options (F1) starts PortOptionsActivity in its own
`:options` process with a normal touch-enabled AuroraSurface. The game remains
in `:game`. Native `--options` bypasses disc validation, mounting, game startup
and OpenXR, rendering the full F1 settings UI directly. Its GPU cache is separate;
the settings file is shared. Settings polling now accepts every registered key
from the full panel, preserving startup-only restart semantics. Opening flat
options does not write the temporary VR-off environment flag into the saved VR
preference. The launcher reloads changed settings when the panel closes.

Windows/Quest built; 57 port checks passed, 2 skipped. Manual GPU smoke command:
`python tests/port_options_smoke.py build/windows-vr/metroid_prime2_port.exe build/options-smoke`
All nine pages open without a disc; an additional run checks external non-VR
settings reload and VR-preference preservation. APK activity/JNI/signing checks
passed. Physical Quest panel input still needs testing. Game-state actions remain
in the live game's VR menu, not in the separate settings process.


## Local morph/unmorph heading correction (2026-11-01)

Match Prime 1's separation of the first-person tracking base and the captured
Morph Ball entry heading. Echoes previously applied the entry heading directly
to the first-person camera before the handoff, so stereo could add tracked yaw
to a camera that already contained it. Ball transition setup and every later
ball-camera seed now use the captured heading without changing the first-person
camera. The spline look endpoint uses that same heading. At unmorph completion,
reset the first-person follow transform too, preventing its zero-dt update from
retaining an old heading. Limited to immersive player 0.

Windows rebuilt; 22 focused checks passed. An OpenXR gameplay smoke run completed
with four scripted morph button presses and normal shutdown. Headset confirmation
while looking sideways/behind is still required. Changes remain local/unpushed.


## Local upstream 0.7.0 integration (2026-11-01)

Local test branch: `codex/echoes-upstream-local`. Integrates upstream `port`
`96e40291185b` (0.7.0), 225 commits beyond the previously merged baseline.

Merge resolutions preserve stereo replay, per-eye EFB/depth copies, multiview
clears, Quest Compatibility depth pipelines, and the head-locked scan route.
Upstream empty-pass and partial-clear elimination remain restricted to non-stereo
passes. Scan throttling updates pick metadata only when a readback is issued;
index/mask eye copies use nearest filtering. The full-screen Dark Visor option
also respects the existing immersive path.

The FIFO regressions exposed an existing mismatch between the number of indices
reserved and written for incomplete triangle lists. Index generation now writes
only complete primitives; the existing incomplete-triangle regression passes.

Windows validation: full launcher/game build; 57 port checks passed with two
platform/toolchain skips; 142 renderer tests passed, including Vulkan MSAA scan
readback; 287 FIFO tests passed in a single process. An isolated new-game OpenXR
smoke run with the USA Echoes disc reached gameplay, submitted immersive projection
layers, and exited at its frame limit. This does not replace headset checks of
Scan/Dark/Echo visors, Morph Ball effects, HUD/map, roomscale and save/load.
No Quest APK was rebuilt for this integration.


PrimedGun Echoes is the VR layer of PrimedGun v2 (iChris4/MetroidPrimePortVR, the Metroid Prime
VR fork) carried onto this port of Metroid Prime 2: Echoes. This file is the fork's own log,
newest first, kept apart from `PORT_NOTES.md` (upstream's) so upstream merges never conflict on it.

- Branches: `master` tracks `upstream/port` (github.com/Odrannnn/MetroidPrime2Port); VR work is
  on `OpenXR`.
- The Metroid Prime VR fork (`../MetroidPrimePortVR`, branch `OpenXR`) is the reference for every
  VR file; keep the shared files byte-identical where possible and list the deltas here.

## VR menu: the Teleport block on DEBUG (2026-10-31)

From the user: the F1 overlay's Teleport block (Cheats page) in the headset's VR menu, in both games.
- DEBUG has pages now (PREVIOUS / NEXT): its switches and readouts, then TELEPORT: PREVIOUS AREA,
  NEXT AREA, PREVIOUS WORLD, NEXT WORLD, LIGHT / DARK WORLD (NO TWIN ROOM when the game found none,
  until the next press), RELOAD ROOM, and WORLDS, LIGHT ROOMS and DARK ROOMS, which open lists on the
  pages after it, twelve to a page, at the page that holds where the player is (HERE on that row; a
  click there does nothing). The overlay's combos and their filter become these lists: the headset
  has no keyboard. The page's headline names it, TELEPORT the current world.
- The requests are the overlay's: `PortWarp` (`CycleArea`, `CycleWorld`, `Dimension`, `Area`,
  `World`) and `PortSaveState::RequestRoomReload`, through new `PortVrHost` calls
  (`vr_host_echoes.cpp`). The lists are the overlay's room table (`PortDebug::sRooms`, which
  `PortOverlay::SetGameState` refreshes every update: real rooms, cutscene stages left out, a room
  whose map has not loaded listed with Light Aether's) and the card's world table.
- Delta from the overlay: WORLDS keeps the card's named worlds. The six multiplayer arenas and the
  front ends, which the overlay names from a table of its own in `debug_ui/cheats.cpp`, are left out;
  PREVIOUS / NEXT WORLD still step through the whole table, as the overlay's buttons do.
- Shared with the Metroid Prime fork: `vr_menu.h` and `tests/port_vr_menu.cpp` carry the same change
  (`View`'s lists and `dimensions`, the six teleport calls of `Actions`, `Row::label` a string).

## Headset culling of portal rooms (2026-10-31)

From the user, after the Dolphin build's Echoes wide-culling patch
(`Dolphin-OpenXR-2/Data/Sys/VRPatches/G2ME01/wide-culling.lua`): Echoes culls some objects and
enemies another way than Metroid Prime. The patch replaces the frustum at four calls of
`CFrustumPlanes`'s constructor: `CStateManager::PreRender`, `SetupViewForDraw` and
`ResetViewAfterDraw` (this port already widened those three through `PortVr::VrCullingFrustum`) and
`CPortalArea::PreRender` (0x801E4C84), which it did not.
- Echoes-only: an area may carry portal data (PTLA: volumes joined by portals). Every actor's
  `mUsePortalVisibility` starts true, so in such a room `CStateManager::IsActorVisible` (which
  `CActor::PreRender` uses to skip the draw) asks only the portal area's visible list. That list
  was built from the game camera's frustum, and each portal it passes through (`ClipPortal`) cuts
  the frustum to the portal's opening projected through the game camera and clamped to its screen,
  so the headset's wider view could never pass.
- Now, while the headset culls, `CPortalArea::PreRender` uses `VrCullingFrustum` (the wide cone
  around the head's facing, "Culling angle", 115 degrees by default), starts from the volume the
  head is in (`VrHeadGaze`), and `ClipPortal` passes that frustum through a portal whose opening is
  in view unchanged: volumes behind a visible portal are culled by the headset's frustum, not by the
  opening. Portals the head cannot see still close. With culling off (no planes) or the head
  untracked, every volume's actors are kept. Outside the headset the game's own code runs.
- Where: 10 PTLA in the game (Temple Grounds 6, Agon Wastes 1, Sanctuary Fortress 2, multiplayer 1).
  Temple Grounds' rooms with portals: the hive chambers (`01_temple_hive01`, `01_temple_hive02`),
  Industrial Site (`02_temple_exploration`, light and dark) and Path of Eyes
  (`10_temple_pathofeyes`, light and dark).
- Measured on the Quest 3 (desk, temporary log building both lists every 120 frames), Path of Eyes,
  the body turned in 30-degree steps: the headset's list held 7 to 73 of the room's 226 actors, the
  game camera's 3 to 49; at 180 degrees 73 against 15, nine of the extra ones drawn models (scenery
  `CScriptActor`s, a `CScriptDoor`, `CScriptPlatform`s; elsewhere the `CFishCloud`). The eye captures
  of the desk could not show them (the untracked arm cannon covers the middle of the view).

## Upstream 0.6.6 merged (2026-10-31)

`a39e676e`: Echoes Unbound v0.6.6 into OpenXR (`master` = v0.6.6, the base the strip-diff checks
against; upstream's `port` was 90 commits further on toward 0.6.7, untagged). Conflicts:
- `scan_peek`: upstream's resolve pass (MSAA sample zero, Compatibility devices) kept; the eye peek
  reads its layer of the eye array through it, and an eye without depth takes the no-depth resolve.
- `CGraphics::EndScene`: upstream skips the stray-pixel flush itself (their issue #7); ours dropped.
- Swap Scan/Echo visor buttons: removed upstream, with our VR exception.
- Grant everything (shared with the VR menu) uses upstream's `PortPowerUpMaxValue`.
Checked: port tests 55/55, strip-diff clean, desktop gunship scan, Quest look-to-scan sweep (eye 0
picks), Quest U-Mos dialogue. Not handled: upstream 0.6.4's two-press cinematic skip shows its
prompt through ImGui, which the headset does not show.

## PC launcher: Check for updates (2026-10-31)

PrimedGun v2's verified GitHub updates (Nobbie's, beta.6) on the Echoes PC launcher: Setup > Check
for updates... (`launcher/ui/update_dialog.cpp`, `update_release.cpp`, `launcher/update-windows.ps1`;
`launcher/README.md` has how it works). Changed from Prime 1: this repository
(`Updates::kRepo`), the `PrimedGunEchoes-v<version>-Windows-x64.zip` package, `PrimedGunEchoes.exe`
and `metroid_prime2_port.exe` in the script, "Close the game" only (Echoes has no options-only
process), the launcher's code style. The Quest half (`QuestUpdateController.kt`, `ReleaseUpdates.kt`)
is not ported.
Checked: `port_launcher_updates_tests` (also against the live releases list: it picks alpha.1's
Windows package and its GitHub digest), `port_windows_update_tests` (six fixture cases: success,
bad checksum, path traversal, `user.` alias, wrong package, rollback on a locked file), the
settings-sync UI test (the button, the embedded script). The script installed the published alpha.1
zip (curl, digest checked) over a copy of the staged alpha.2 folder: launcher and game replaced, the
old ones in `backup\`, `user\` untouched. Through UI Automation, the real launcher's dialog asked
GitHub and reported up to date. Not checked: a download and install from the dialog itself, which
needs a newer release than the installed one.

## Upstream Echoes Unbound 0.6.6 merged (2026-10-31)

`a39e676e` merges upstream's 0.6.6 release (not `port`'s tip, 90 commits toward an untagged 0.6.7);
`master` is set to `v0.6.6`, the base strip-diff compares against. Conflicts: aurora's scan peek
(upstream's resolve pass for MSAA and Compatibility devices kept; the eye peek reads its layer of
the eye array through it, `scan_peek::encode(..., multisampledColor, layer)`, and an eye without
depth takes a no-depth resolve), the stray pixel (upstream skips the flush itself, #7; theirs
replaces ours), the Swap Scan/Echo visor option (removed upstream, with our VR guard), Grant
everything (upstream's `PortPowerUpMaxValue`). Upstream's Dawn for the PC is now v20261029.114630
(same DXC versions). Upstream 0.6.4's two-press cinematic skip prompt is ImGui, so the headset does
not show it. Checked: port tests, strip-diff, the desktop gunship scan, on the Quest a full turn of
look to scan (eye 0 peeks find the scannables) and the U-Mos dialogue on the virtual screen.
Packaged as v1.0.0-alpha.2.

## Immersive cutscenes: no letterbox, dialogue on the virtual screen (2026-10-31)

First feedback on the alpha, with cutscenes immersive ("Show cutscenes on cinema screen" off): the
black bars stayed, and the dialogue was stretched over each eye's whole view, head-locked.
- Bars: Echoes letterboxes twice, by drawing the bars (`CCameraFilterPass::DrawFilterShape`
  `kFS_CinemaBars`) and by shrinking the 3D viewport to 360 of 448 lines
  (`CCameraFilterPass::GetHeightScale`, read by `CStateManager::DrawWorld`'s viewport). Only the
  desktop's F1 switch gated them. `PortVr::VrRemoveCinematicBars` (the "Remove cinematic bars" setting,
  on by default) now skips the bars and keeps the viewport whole in the headset, as the Metroid Prime
  fork does in `DrawFilterShape`; the setting's notes in both launchers say so.
- Dialogue: `CScriptSubtitle` (U-Mos and other speakers; the A prompt is an image in the string) and
  Echoes' `kFS_DialogBox` camera filter draw orthographically in the world pass, which the eyes get
  identical over their whole image. Both now draw on `AURORA_STEREO_ROUTE_SCREEN_2D`, the virtual
  screen hung ahead of the game (cinematic) camera, as the Metroid Prime fork routes its region title
  card.
Quest eye captures of the U-Mos scene (Main Energy Controller, `MP2_WORLD=863fcd72,
08_temple_sungenerator`, console `tp 0.6 -86.1 15.2` enters its trigger `u04ca`): full-height world,
no bars, the two dialogue lines and the A on the virtual screen below U-Mos. The scene only triggers
on a card that has not seen it: the desk run used an empty card folder (the user's set aside and put
back). Not checked: the dialog-box filter itself (no box shows in this scene), the cinema-screen mode.

## First release, v1.0.0-alpha.1 (2026-10-30)

Packaged from `58c53c52` (Release/PrimedGunEchoes-v1.0.0-alpha.1, Prime 1's beta.6 layout). Before it:
upstream's in-game update check is off and F1 > System > Updates links this fork's releases (it asked
Odrannnn/MetroidPrime2Port about upstream's version, so players would have been sent to the flat
port), and the README describes PrimedGun Echoes.

## Screw Attack: the jump input keeps chaining screw jumps (2026-10-29)

From the headset: after the Screw Attack started, the jump on the right stick (pushed up) made no
further screw jumps. Echoes' Screw Attack is a morph ball state (`CMorphBall::kBS_ScrewAttack`,
`InScrewAttackMode`), so the VR pad drops the first-person layout for the classic (morph ball) one
as soon as Samus spins, where the right stick is the C-stick and B only the right controller's B;
each further screw jump is the jump button again (`ComputeScrewAttackMovement` reads
`CPlayer::JumpPressed`). `vr_pad.cpp` `ApplyScrewAttackJump`: while the Screw Attack runs, the
first-person jump input (the look stick up, the weapon hand's primary with
`vr_combat_jump_use_primary_button`, or the custom layout's jump bindings) also presses B, and the
look stick's push up is no longer the C-stick's. Not checkable on the desk (no controllers); the
rest of the spin (camera, steering comfort) is Phase 7's.

## The VR layer is MIT (2026-10-29)

The user's decision: the VR files are relicensed from GPL-3.0-or-later to MIT, so the VR layer sits
under the same terms as the port's own code instead of a licence the combined build (with the
unlicensed game code) could not meet. 156 files' `SPDX-License-Identifier` lines (the VR host layer,
the aurora stereo/foveation/interop files, the Dawn patches, both launchers, their tests); the
launchers' provenance notes keep "Copyright 2026 PrimedGun Project" without the old GPL tag; the
About texts of both launchers say MIT; `NOTICE` has a section for the VR layer. Parts of the
launchers derive from PrimedGun's launcher (Nobbie's additions to its `DolphinQt/MainWindow.cpp`,
the PrimedGun Quest launcher), relicensed by its authors. Untouched: upstream's GPL pieces
(`extern/adrenotools/src/hook/kgsl.h`, the decomp's `src/LZO`). The Metroid Prime fork still has the
GPL headers.

## VISOR HELMET in the headset (2026-10-29)

The VR menu's VISOR HELMET and the launchers' "Enable visor helmet" (`vr_visor_helmet_enabled`, off
by default) came over from PrimedGun with nothing reading them, here and in the Metroid Prime fork:
the helmet frame was always drawn, head-locked. As PrimedGun had it, the headset now leaves the
helmet out unless the setting is on (`PortVr::VrHideHelmet`, checked where `CInGameGuiManager::Draw`
draws it, player 0 while the headset shows the game), and then it is drawn at the pause menu's
Helmet Opacity. The launchers' note says so. Quest eye captures in the hive hall: no helmet with the
setting off, the frame with it on (`settings vr_visor_helmet_enabled 1` from `MP2_CONSOLE_AT`; on the
Quest the extra needs quoting for the device shell, `adb shell "am start ... --es MP2_CONSOLE_AT
't20:a b;t46:c d'"`).

## The stray pixel in the middle of the screen (2026-10-29)

Echoes' known "stray pixel" (a small teal right triangle just above the middle of the picture at any
resolution above the TV's; in the headset one in each eye) is `CGraphics::EndScene`'s 96 dummy
triangles, (0,1)-(0,0)-(1,0) in a centred orthographic projection with colour 0, drawn before the
display copy to flush the hardware's pipeline. They take whatever TEV state the frame's last draw
left, the minimap's Samus marker (recolouring the marker recolours them), and at 640x448 they cover
no pixel centre; at 4x they cover six. `TARGET_PC` skips them; the projection, matrix and Z mode
around them are kept. Desktop at 4x render scale: the six pixels go and nothing else changes; Quest
eye captures in the hive hall: the four pixels at each eye's image centre are gone.

How it was found, for the next one: skip switches by game draw group (`CInGameGuiManager::Draw`,
then `CAutoMapper::Draw`) narrowed it to the marker's draw, and a `GXSetDrawTag` around that draw
let `draw_prim` in aurora count and skip the draws that follow it in the FIFO (the marker's own
primitives were not it: the triangles ignore its model matrix but take its colour).

## Quest: the quick resume question in the headset (2026-10-29)

From the third headset test: the Quest stayed black after the shader compile. Echoes' quick resume
(`quick_resume`, on by default here, opt-in in the Metroid Prime fork) holds the first splash while it
asks "Resume where you left off?" (`PortSaveState::ResumePromptTick`), and the question is an ImGui
window (`debug_ui/window.cpp DrawResumePrompt`) that reaches the desktop window only. The headset
showed the held, empty splash; the log said `resume: asking`.

- The question now has the panel layer the compile toast uses (`VrMenu::BuildResumeToastPixels`,
  `vr_menu.cpp UpdateToast`), ahead of the compile's progress, while the VR menu is closed; the host
  hands it over through `PortVrHost::ResumeQuestionShown`. The panel cannot be pointed at, so while the
  headset runs the pad answers it with fixed buttons: A yes, B no (the VR pad's menu A and B, or the
  custom layout's Confirm and Back). Left/Right and Start, which move and take the desktop's
  highlight, do nothing then. The font gained ':' for the time.
- Why every launch asked "The game closed unexpectedly": the `savestates/running` marker is removed
  by an `atexit` hook or SDL's `TERMINATING` event. On the Quest the process never exits (the
  activity kills it after the game thread ends), and `TERMINATING` comes from the Android lifecycle
  only while the game loop still pumps events, so a quit from inside the game (the VR menu's QUIT)
  left the marker. `PortSaveState::ResumeGameEnded`, at the end of `main`, removes it when this run
  wrote it.
- Desk test without controllers: `MP2_RESUME_ANSWER=y|n` (now passed through by the Quest activity)
  answers after 180 ticks.

## Dark visor targets and the scan crosshair in the headset (2026-10-29)

From the second headset test.

- Dark visor (`CStateManager::DrawDarkVisor`): the red of the visor's targets comes from an A8 copy
  of a box, the disc tweak's `GetDarkVisorFrame`: 114,86 408x286, the box around the lens on a
  640-wide view. On the port's 796x448 view that box sits left of centre. The replay takes it
  at the same part of each eye's image, but the head-locked lens is not at the same place in
  both eyes. In the Quest's left eye the lens reaches 82% of the image while the box ends at 66%,
  so targets right of it stayed white. PSVR2 has the same geometry. In the headset the whole view
  is now the box, as in split screen, and the red reaches every eye's edges.
- The dark visor's mask (`CInGameGuiManager::DrawDarkVisorMask`: the HUD's frame and the lens
  mask, drawn through the HUD camera) is head-locked like the HUD; it was on the world route, so it
  stayed in front of the body.
- Scan crosshair (`CCompoundTargetReticle::Draw`, `DrawScanTargetGroup`: the "( )" and its lock
  brackets): it sat ahead of the body camera in the world. In the headset it is drawn head-locked,
  turned as the camera is, and moved out to the head-locked plane's distance and grown by as much
  (`PortVr::VrHeadLockedPlaneDistance`). Head-locked at its own distance it was ten times nearer
  than the window, beside it in each eye.
- Quest desk tool: `AURORA_SCREENSHOT_DIR` (aurora.cpp) names the screenshot folder. The Quest
  activity sets it to `<user>/screenshots`, since SDL reads a relative path as an asset there, so
  `MP2_SHOT_AT` and `AURORA_SCREENSHOT_EYES` work on the device (`adb pull` the folder). Give
  `MP2_WORLD` as an area name alone on the Quest (`--es MP2_WORLD 0e_temple_hive_hall`): a comma
  in an extra dropped all of them.
- Checked:
  - Quest 3: eye images in `0e_temple_hive_hall` show the Splinters red at the left eye's right
    edge, and the crosshair centred in the window in both eyes.
  - PC (PSVR2 on the desk): the same, before the PC headset was taken for other work.
  - Desktop `MP2_VR=0` runs in the dark and scan visors match the untouched port's pixel for pixel.

## Scan visor in the headset: window highlight and look to scan (2026-10-29)

From the first headset test: the scan visor's highlight did not line up, and look to scan did
nothing useful.

- Highlight (`CCubeRenderer::DrawScanVisor`): the colours come from an A8 copy of the view that the
  replay takes again from each eye, so they lay right on the objects. But the window's two passes
  (the brighter rectangle inside the window, and the rectangles that dim the rest) sat at the middle
  of each eye's image, while the window's frame lies on the head-locked plane
  (`CPlayerVisor::DrawScanEffect`). On PSVR2 the middle of an eye's image is well off its forward
  axis, so the bright rectangle sat beside the frame, at a different place in each eye. In the
  headset these rectangles are now laid on the head-locked plane. Each eye samples its own copy where
  a rectangle lies in that eye: the copy coordinates come from the position through
  `CGraphics::PortLoadScreenProjectionTexMtx` and `AuroraSetStereoScreenTexMtx`. The ramp (scan
  lines) uses the same coordinates through a post-transform matrix, so the lines inside the window
  keep retail's offset. The dimming rectangles reach eight views out, past an eye's field. The
  whole-view pass and the sweep bars stay full eye.
- Aurora (`recording.cpp`): the per-eye screen texture matrix is derived on
  `AURORA_STEREO_ROUTE_HEAD_LOCKED_2D` too, from the plane's projection for that eye.
- Look to scan: Metroid Prime's head-cone picker (`vr_look_scan.cpp` `UpdateScan`) measures objects
  by position and bounds. Most of Echoes' scans are points of interest standing for world geometry
  (the gunship's is one, `u0510` in the Landing Site), with no place of their own: the game moves
  each one where its scan peek sees that geometry (`CPlayer::FindScanTargetId`). The picker replaced
  that call, so those points could not be picked and were never placed. Now
  `UpdateOrbitableObjects` calls `FindScanTargetId` again, as retail does, and in the headset the
  peek reads what lies behind the head-locked scan window:
  - `CStateManager::CapturePlayerTextures` requests the peek under
    `AURORA_STEREO_ROUTE_HEAD_LOCKED_2D` (player 0, scan visor, `PortVr::VrLookToScanFromEye`:
    immersive, `vr_patch_gun_ray_target` on, scan visor not aimed by the cannon).
  - Aurora's `queue_scan_peek` maps the region through the plane into eye 0's texels
    (`head_locked_plane_uv_rect`, as a copy made under the route). `encoding.cpp` reads that eye's
    image after its pass (`StereoEyePass::peekColor/peekDepth/peekLayer`, filled at seal).
  - A multisampled eye has its resolved colour read with no depth; the multiview eye depth gained
    `CopySrc`.
  - `FindScanTargetId` places the point along `PortVr::VrHeadLockedPlaneRay` (the head through the
    pick's centroid on the plane, using the plane's tangents noted by `CInGameGuiManager::Draw`), at
    the eye's depth: the eye projection keeps the game's depth rows. Without depth (MSAA) the ray
    stops at the world or an actor (`RayWorldIntersection`).
- Checked on the desk (SteamVR, PSVR2 lying on the desk):
  - Both eyes show the window's rectangle under its frame.
  - Turning the body (`face`) moves eye 0's pick across the room's scannables.
  - Holding L scans the gunship's point of interest to the end (logbook entry), with its point
    placed on the ship: 25 units out with depth, 21 with 4x MSAA and the raycast.
  - Desktop (`MP2_VR=0`) scan-visor runs match the untouched port's pixel for pixel, apart from the
    minimap's player marker, which jitters between two runs of the untouched port too.
  - Port tests 53/53, `gfx_recording_tests` 135/135.
  - `gx_fifo_tests` passes test by test, but the whole suite dies at random points, on the
    committed code as well (not this change).
- Quest 3 on the desk:
  - Multiview reads eye 0 as layer 0 of the shared eye texture.
  - The pick follows the body's turns, and both eyes show the window's highlight under its frame.
  - That run also showed a merge bug the scan visor brings out. Echoes' dual-source dst alpha
    (`apply_dst_alpha_mode`, a constant destination alpha on a source-alpha blend) matched
    `fs_main` by its whole signature, which multiview had already rewritten (the view index
    parameter). Every such pipeline fell back to plain blending ("no fs_main to rewrite"), so a
    blended scannable wrote no scan id. Only the return type is rewritten now, wherever the
    parameter list ends.
- Not checked: anything worn.

## Quest: the APK (2026-10-29)

`quest/` is PrimedGun v2's Quest project, adapted: package `org.primedgun.echoes`, version
`1.0.0-alpha.1` (code 1), libraries `metroid_prime2_port` and `primedgun_launcher`. Build with
`quest\Build-Quest.ps1` (JDK 17, NDK 29.0.14206865, a system CMake 3.25+, Rust's
`aarch64-linux-android`; `MP_HOST_PYTHON3` or `python` on PATH for the module-scoping step), run
with `quest\Run-Quest.ps1 -Disc <iso>`.

- Game activity (`PrimedGunVrActivity`): Echoes' Android paths come from `port_paths.txt` in the
  private folder (`platform/main.cpp` `ResolveAndroidPaths`), not `MP2_USER_PATH`, so the activity
  writes `user=` (the external files folder, as PrimedGun v2's) there, keeping any `env.` lines; the
  disc goes as `MP2_DISC` once `QuestStorage.checkDisc` passes; `MP2_NO_DISC_DIALOG`, `MP2_VR=1`,
  `MP2_LOG_FILE=1`; adb test extras are the `MP2_*` harness names. No options-only activity: Echoes
  has no `--options` start, so the panel's Open Full Port Options says so.
- `platform/main.cpp`: `EnsureDiscImage` honours `MP2_NO_DISC_DIALOG` on Android (no picker in the
  headset; the run ends and the launcher shows why); the Quest build precompiles pipelines (the
  Metroid Prime VR port's fix for the Adreno 740 multiview fault with lazy pipelines).
- Root `CMakeLists.txt`: OpenXR on Android, `openxr_android/vulkan/vulkan_direct.cpp` in
  `mp_port_vr`, `MP_BUILD_QUEST_LAUNCHER` (`launcher/jni`), no custom GPU drivers with OpenXR
  (`MP_NO_CUSTOM_GPU_DRIVERS`, `port_gpu_driver.cpp` stubs), and the NDK's tools found with their
  Windows `.exe` names (upstream's Android build assumed a Linux host).
- Launcher panel: no Cannon Textures tab, `quick_resume` and `aniso`, Echoes' texts and discs, and a
  settings-only import (PrimedGun v2's `port_settings.ini` through the new JNI
  `readPrimedGunV2Settings`, PrimedGun.ini, or a Dolphin user data zip; cards are refused: Echoes has
  no pending card import).
- Dawn: PrimedGun's patched package (`quest\Build-QuestDawn.ps1`) is built from Dawn `1155e0ed`, an
  older revision than aurora's desktop pin (`bfa89008`, still listed among its previous versions);
  the Metroid Prime fork's package was reused (same patch inputs). It works with the merged aurora.
- `tools/scope_module.py`: `nm` runs in batches bounded by command length too (24000 characters), as
  200 of the Quest build's deep object paths overran Windows' 32767-character command line.

Checked on a Quest 3 lying on the desk (`adb`; `debug.oculus.guardian_pause 1`, else the Guardian
dialog takes focus and stops the session within seconds): the game boots the disc, starts OpenXR on
Vulkan with direct presentation, pipelined, multiview, passthrough on; the intro cinematic plays on
the virtual screen with the world drawn; after it, gameplay is immersive in both eyes (world, sky,
HUD, helmet, cannon), memory near 580 MiB, no GPU fault in 260 s. Screen captures:
`adb shell screencap -p /sdcard/...` then `adb pull` (both eyes, 4128x2208); PowerShell's `>`
mangles `exec-out` output. The launcher panel opens with the Echoes texts, the copied disc and Play.

Harness note: `MP2_SKIP_INTRO`/`MP2_SKIP_CINEMATICS` boots on the Quest end on a white world with
only the HUD's markers (no energy bar, no gun): the intro's scripted white camera-filter flash is
left on, the case `docs/STATUS-history.md` describes for `MP2_TELEPORT` boots. Desk runs that need
gameplay use `MP2_SKIP_FRONTEND` + `MP2_NEW_GAME` and wait out the intro (about 3 minutes); players
are not affected (no skip from the launcher).

Not checked: controllers, the VR pad and the launcher's Play/Stop/import on the device, frame rate
in play, and anything worn.

## Launcher: PrimedGunEchoes.exe (2026-10-29)

PrimedGun v2's Qt launcher, adapted (`launcher/README.md` has the behaviour). Built with
`-DMP_BUILD_LAUNCHER=ON` and Qt 6.5 on `CMAKE_PREFIX_PATH` (the PrimedGun Dolphin tree's
`Externals/Qt/Qt6.5.1/x64` here). Version `MP_PRIMEDGUN_VERSION` (root `CMakeLists.txt`,
`1.0.0-alpha.1`): the window title, the About tab, and the game's `--version`
(`PrimedGun Echoes 1.0.0-alpha.1 (Metroid Prime 2 native port 0.6.0, <revision>)`).

What changed from the Metroid Prime launcher:

- `core/port_settings_file`: `settings.cfg`'s rules (a comment only at a line's start, `\n` line
  ends); `core/launcher_keys`: Echoes' `quick_resume` (on by default), `aniso`, `render_scale` 0 =
  the window's size, fullscreen off on the desktop, and Echoes' boolean reading for its own keys;
  `core/disc_probe`: the four Echoes and Trilogy ids at revision 0, WIA and GCZ (GCZ on trust);
  `core/primedgun_import`: `ReadPrimedGunV2Settings` (a PrimedGun v2 install's `vr_*` keys).
- `ui/tab_context`: the game's user-folder rule mirrored (Echoes keeps it private to
  `platform/main.cpp`), `metroid_prime2_port.exe`, `settings.cfg`, `metroid_prime2_port.log`,
  `MP2_USER_TEXTURES`. `ui/launcher_window`: Echoes texts and formats; Import PrimedGun Settings in
  place of the card transfer (the game shares or mirrors an emulator card itself, so no
  `port_gci`); no Cannon Textures tab; Open Full Port Options writes `open_options.request` and,
  with no game running, starts the game with the window open (no options-only start here).
- Game side: `PortOverlaySettings::PollSettingsFile` (debug_ui/settings.cpp, from the overlay's
  `Draw` and the VR menu) applies the launcher's keys changed in the file while the game runs (file
  time and size, then the values against the last text read or written); the overlay's per-frame
  appliers take MSAA, anisotropy, render scale and vsync from there, `fullscreen` goes through
  `SetFullscreen`, `cannon_textures_applied` reloads the user pack. `port_overlay.cpp`
  `PollOptionsRequest` opens the F1 window on `open_options.request` and logs it.
- The VR controls' visor labels name Echoes' visors (D-pad right Dark, down Echo), in the bindings
  table, the VR debug tab and the comments.

Tests: `port_launcher_tests` (core, Echoes' cases: comment rule, quick resume, bool reading, discs,
the PrimedGun v2 import), `port_launcher_settings_sync_tests` and `port_controller_layout_ui_tests`
(the window; they open briefly on the desktop): 53 of 53 `port` tests pass with the launcher, 50 of
50 without OpenXR. Checked by hand: the window opens as "PrimedGun Echoes v1.0.0-alpha.1"; a game
run with `settings.cfg` edited at 9 s logs `msaa=4` and `vr_world_scale=2.25` applied, and an
`open_options.request` opens F1 ("the launcher asked for the options; F1 window open"). The Quest
panel (`launcher/jni`) is copied but not built: the Quest phase.

## Parity, part 8: particle billboards face the head (2026-10-29)

`CElementGen`'s camera-plane quads turn to face the head about their own centres in the headset
(`VrParticleBillboard`, the Metroid Prime VR port's helper, already in the host layer): every
billboard vertex of the eight `RenderBasicParticles*` helpers (centre `viewPos`), `RenderParticles`
(32, centre `viewPoint`), `RenderParticlesFlameThrower` (4) and `RenderParticlesIndirectTexture`
(4) goes through `VrParticleBillboard::Emit` under TARGET_PC, the retail `GXPosition3f32` under
`#else` (converted by a script, the same 76 vertices the Metroid Prime port converts). The ORNT
quads (oriented along their motion), the flamethrower's oriented quads, `RenderLines` and the model
particles are left as they are, as there. Off the headset the helper passes the vertex through.

Checked on the desk: floating debris and a beam shot render in both eyes with nothing stray; a
VR-off A/B was identical twice.

The other billboard sources follow the head too (`VrHeadViewTransform`, which passes the camera
through off the headset):

- `CEnvFxManager`: `Update` places the grid and reads the visor splashes from the head; `Render`
  spans the quads and the dark world's motes along the head's axes; snow, Echoes' drifting
  particles and underwater flakes are drawn point-facing about their centres (`PortVrFlake`, the
  Metroid Prime port's `RenderVrFlake`). Rain lines and the particle trails stay as they are.
- `CParticleSwoosh`: the two-sided ribbons turn to the head.
- `CHUDBillboardEffect::PreRender`: the visor's effects stay ahead of the head (player 0).
- `CVisorFlare`: the fade by angle and the flare's line and sprites use the head, behind an
  immersive gate, since Echoes reads the simulation camera there and the presented one differs
  even off the headset. The occlusion test keeps the body camera's mono picture.

Checked on the desk: the dark world's motes and a lens flare render in both eyes with nothing
stray. VR-off A/B identical (after the usual first-run bird difference).

## Cannon texture slots: Echoes' arm cannon textures (2026-10-29)

The slots now name Echoes' cannon. Echoes draws a cannon model of its own per beam (`CGunWeapon`'s
solid model; the suit arm is a second model, `mSuitArmModelData`), so `launcher/core/cannon_textures.h`
lists 23 textures by Aurora's names (as `MP2_DUMP_TEXTURES` names them, no `_m` mipmap marker; the
Metroid Prime names with `_m` never matched here):

| Beams | Textures |
|---|---|
| all four | collar band `642e777b467c55b0` (64x64, where the arm goes in), collar stripes `8d6f00b5d395f22f` (64x8), collar trim `38ee0f92b65d44f7` (64x64), parts `af8ceb8f74fa2048` and `bec6d78ea7dd739e` (128x128; the second is Metroid Prime's "Cannon texture B" too), detail `f31df448bb96f9e2` (8x8), ramps `3a038381a6d99bc9` and `8ccaa740b6342439` (8x8 I4, `_0`), shine `8491a3cd135c2670` (64x64, `kShineIndex`) |
| Power | body `5607ec62ec28d99d` (256x256), `c29c6ac44a1eea38` (16x16), strip `9fa941b46459adc5` (8x64) |
| Dark | body `f25b513bf95b45f7`, strips `0eb08aa0692d1837` and `b4b7ccaa1146b62f` (32x256), `f0d21841aa6e3a84` (32x32), `960d6073b77400bd` (64x64) |
| Light | body `b4b337024b1924ab`, strips `0ba7b3fc6769569a` and `aab755b28bb2ff26` |
| Annihilator | body `8afc770aee15820f`, strips `6070467fdcffbae4` and `b4fbbc827929c285` |

Left out: the suit arm's four textures (`b51c785886bf4dfc`, `0cdb538d17965fe5`, `35f2fece808e0051`,
`38b803a22eabb2ef`), two bound beside the gun draw (`096a3717bf66cc4a`, `cb8b58609aa75014`), and the
cannon's reflection map `2eb482271cd2bc4c`, which world objects use too (a Splinter cocoon in Temple
Grounds took the test colour). Of the 23, no other was bound outside the gun in the landing site,
the hive hall and the dark world entrance.

How they were found: a draw tag around each of `CPlayerGun::Render`'s model draws, `RenderGun`'s
`DrawArm` and `CGunWeapon::Draw`'s solid and suit arm models, and in aurora's `resolve_static_texture`
the replacement name of every texture bound under each tag, per beam (`give darkBeam` etc., `beam
dark`). Then solid-colour user packs: per beam, then a two-pass colour code for the shared ones, then
one colour each. The labels follow what the colours showed; the five shared ones not seen from the
first-person view keep their sizes as names.

Both launchers show the Cannon Textures tab again (Qt `BuildCannonTab`, the Quest's
`CANNON_TEXTURES`), listing the 23 rows from the one list (the Quest's labels through the new JNI
`cannonTextureLabels`). No slot textures ship yet (the Metroid Prime presets do not fit), so slots
1-4 are empty and Custom is the one to fill; Remove Shine needs a `presets/remove_shine` file for the
new shine, which does not exist yet. Checked: PC launcher (Custom filled with test colours, Apply
through UI Automation: 23 files in `user_textures/000_primedgun_cannon`, the game then draws them on
every beam, and a slot file wins over another pack folder's file for the same texture); Quest: the
same 23 files in the user pack loaded and drawn (`[textures] loaded 23 user texture replacements`),
the Cannon tab opens (`--es tab CANNON_TEXTURES`). Not clicked: Apply on the Quest panel, the VR menu's
slot rows.

The relicense changed the Dawn patch files' SPDX lines, and `Build-QuestDawn.ps1` keys its cached
package on those files' text, so it started a Dawn rebuild for identical code, which fails in this
tree: its partial re-extraction deletes the freshly extracted `src/` when the work folder holds the
source folder (now missing from `build/qd/dawn-1155e0ed...`). The local `build/qd/dawn-package.json`
was re-keyed instead (the old hash reproduced from the files before the relicense; only the seven
SPDX lines differ; the previous manifest kept as `dawn-package.json.before-mit`).

## Parity, part 7: custom layout gate, wrist visor pick (2026-10-29)

- `CTweakPlayerControls::GetMapping`: the port's Scan/Echo visor swap (F1 Controls > Options) is
  off while the VR custom layout drives the pad (`VrCustomLayoutActive`): its visor bindings name the
  visors by the game's own map, as the Metroid Prime VR port's gate does. Echoes' second control
  scheme (`gpTweakPlayerControlsB`) belongs to multiplayer, and its command overrides are never set,
  so nothing else needs the gate. Echoes' touch wheels switch visors and beams outside the control
  mapper (Android only), so the Metroid Prime port's touch-wheel gates have no counterpart here.
- `CPlayer::UpdateVisorState`: the wrist visor display's pick (`VrTakeWristVisorRequest`) selects
  that visor for player 0 like a visor button, unless the scan virus holds the scan visor. It was
  queued by the VR pad but never taken until now.

A/B note: again the first VR-off run after the build differed in the birds only; the repeat was
identical. The first launch of a freshly built executable is slower, which looks like the cause.

## Parity, part 6: camera hints interpolate in morph ball (2026-10-29)

Echoes already interpolates most hint changes the Metroid Prime port cut (`CCameraHintManager`
`SetHint` and `ClearHint` call `SetupInterpolation`), and `CInterpolationCamera::SetInterpolation`
already turns a zero-length handoff into a short eased one in the headset. What still cut was
`SetHint`'s other branch (hint flag 0x20, or 0x08000000 when forced): a camera switch with a
screen flash, or `SetPlayerCamera` ending a running interpolation. In the headset, in or entering
morph ball, outside cinematics and without flag 0x2000, that branch now interpolates from the
current camera to the hint's over the hint's own time (`CameraTransition::Duration`), leaves out
`SetPlayerCamera` (it would end the interpolation at once) and the flash. The clamp-velocity path
of `ClearHint` (flag 0x1000) is a smooth chase already and stays.

Not checked in play: no hint with those flags is reachable from the desk runs. A/B note: the first
VR-off run after a build differed in the birds only, and both repeats were identical.

## Parity, part 5: the wrist visor display (2026-10-29)

`vr_wrist_visor_enabled` (off by default) shows the four visors on the off-hand wrist, drawn with the
HUD visor menu's own icon and lozenge models.

- `CHudVisorBeamMenu::Update` (visor menu) hands its items' model widgets, by visor, to
  `VrWristCaptureModels`; `CGuiModel`'s destructor forgets them (`VrWristForgetModel`).
- `CGuiModel::PortDrawWrist`: the model's material and colour path (Draw's switch, without the depth
  test or write, outside the HUD's batch) at a given transform, at its last HUD draw alpha
  (`mPortHudDrawAlpha`, noted in `Draw`) times the wrist's.
- `vr_wrist_visor.cpp` differs from the Metroid Prime VR port's here: Echoes' GUI models draw from
  their frame's model database, with no model token to keep, so only the widgets are kept and each
  draws itself, its bounds from `PortGetBounds`. The pose maths are the same; the slots map to
  Echoes' visors by index (Combat 0, Echo 1, Scan 2, Dark 3).

Checked on the desk only with a temporary pose ahead of the camera (the controllers report as not
connected on the desk, so the VR pad and the wrist stay off): the icons and lozenges draw in both
eyes with their HUD materials. Visors not yet owned keep the menu's own zero alpha, so they do not
show at all.

A/B note: a VR-off run occasionally differs from the baseline in the birds only, run to run, with
an unchanged binary; repeat the run before blaming a change.

## Parity, part 4: pause screen models in 3D (2026-10-29)

Echoes has no dolls: its pause screen (Data Network) is one 3D scene, the scan tree and its nodes
plus the selected scan's or item's models, under the logbook camera. `CPauseScreen::DrawModels`
wraps `DrawModelView` in `PortVr::VrPauseModel3D` (the Metroid Prime VR port's dolls scope): on the
held screen the models stand in 3D a little in front of it, at the size of their flat picture. The
models stand at the world origin's depth (`GetDefaultModelPosition` has no depth offset), which is
where the scope puts the screen. The scan tree stays flat on the screen. The scan-in sweep is an
orthographic draw: under the 3D route it covers each whole eye, masked by that eye's model alpha.

Checked on the desk: the Missile Launcher entry shows its model in both eyes, 9 px (of 3400) more
crossed than the screen's frame and text, which all shift alike. Harness: a console `press` of the
same button twice while paused needs a `stick 0 0 1` between them (a new hold replaces the old one,
and holds only count down on game updates, which do not run while paused).

## Parity, part 3: the held 3D map, vsync off in the headset (2026-10-29)

- `CAutoMapper::PortVrSetHologram` (statics, set and cleared by `CInGameGuiManager::Draw`): `Draw`
  scales the map camera's space alike in every axis (the view's half-height to the hologram's) and
  sets it ahead of the held anchor, instead of squashing it onto the HUD plane. Only the depth is
  compressed, and only when the near side of the visible areas' volume (`CMapWorld::PortWorldVolume`,
  measured by `RecalculateWorldSphere`) would come closer than the clearance; the compression eases
  out and back in across the world map (hex view) transition. While the map opens or closes it grows
  from the HUD minimap's place and size (`mapGrow` from the mapper's interpolation).
- The frame and compass are drawn first on the held screen (`PortVrDrawFrame`, the end of `Draw`
  alone); `Draw` skips them in the hologram. The player marker draws without the depth test (no
  minimap mask to test against).
- `GetMiniMapCameraOrientation` and the minimap's `camXf`: the HUD minimap turns with the head's yaw
  (level right axis), not the body, for player 0 while immersive.
- `CInGameGuiManager::Draw`, map in view: the Metroid Prime VR port's sequence (frame on
  `ANCHORED_SCREEN` / `FLOATING_HUD`, then `ANCHORED_3D` with `AuroraSetStereoPlacement3DFollowHead`
  from the minimap's head-locked place, a 55° mono perspective for the desktop mirror, identity view,
  depth test off), projection and view restored after.
- `PortOverlay::ApplyVsync`: no vsync while the OpenXR session runs (the headset paces the loop).

Checked on the desk (eye captures): the map grows out of the minimap corner, sits in the held frame
with its own disparity, its size against the frame matches the desktop map screen, the world map
(hex view) and the exit back to gameplay work, and it shrinks back into the minimap on close.
Harness note: a console `press` holds for game updates, and none run on the map screen, so a second
press of the same button there is no new edge: close with B (`press b 6`) after opening with Z.

## Parity, part 2: beam wheel highlight, left-handed weapons (2026-10-29)

- Beam wheel: Echoes keeps the Metroid Prime command slots for its beams (`kC_PowerBeam` Power,
  `kC_IceBeam` Dark, `kC_WaveBeam` Light, `kC_PlasmaBeam` Annihilator), and the wheel's
  up/right/down/left C-stick pulses pick them. `CHudVisorBeamMenu::PortVrSetHighlight` (a member
  with a default initializer, no constructor change) turns the hovered box and icon white. Corrected
  after the third headset test: the commands do not sit on Metroid Prime's directions (Echoes' control
  tweak, read from the USA disc: up Power, right Dark, down Annihilator, left Light, as the HUD's
  `UpdateMenuWidgetTransform` lays the icons out; upstream's comments in `port_input_devices.cpp`
  and `port_touch.cpp` say Dark left), so Metroid Prime's `GameBeamId` lit the wrong box
  for all but up. `VrBeamWheelHoverDirection` now hands `CSamusHud` the hovered C-stick direction and
  `PortVrBeamWheelHoverBeam` finds the beam whose command the player's control map puts there, as
  `CPlayerGun::HandleBeamChange` does.
- Left-handed (`vr_use_right_hand` off): `CPlayerGun::Render` draws the gun motion model and the
  beam/suit-arm models through `VrWeaponModelTransform` under `ModelMirrorScope`; the effects, the
  pose and the shots keep the tracked transform. `CGrappleArm::Render` and the grapple beam's start
  likewise. Not checkable on the desk (both controllers lie side by side).

## Parity, part 1: message boxes and menus in the headset view (2026-10-29)

The Metroid Prime VR port's immersive paused screens, on Echoes (defaults: `vr_message_box_immersive`
on, `vr_game_menu_screen_enabled` off):

- `CPauseScreenBlur`: `PortVrSetLiveWorld` keeps the world drawn under the blur and retakes the
  blur's copy every frame (per eye), drops the quarters' vignette and draws the scan lines in the
  world (`AURORA_STEREO_ROUTE_SKY`); leaving the live view mid-box takes one copy and stops the world
  as the TV does. The two flags sit in the retail bitfield.
- `CInGameGuiManager::Update` notes the message box / save prompt (`VrNoteMessageBox`) and the
  pause menu, logbook and map (`VrNoteGameMenu`), reloads dumped area textures when one comes into
  view, and runs `PortVrRefreshPausedScreens` (live world, held screen anchor: a box, the ball HUD,
  the map). `EnsureStates` skips the area texture dump while the world stays live.
- `CInGameGuiManager::Draw`: the visor and HUD stay drawn under a live blur and fade out as it comes
  up; the message box, the pause menu (with `VrResetEyeDepth`, `VrSetPauseScreenRoute`) and the quit
  prompt go on the held screen (`ANCHORED_SCREEN`, `FLOATING_HUD` with `vr_floating_hud`); the map
  screen's map is laid flat on the held screen (replaced by the held 3D map in part 3).
- `CMFGame::DrawGui`: the save prompt on the held screen.
- `PortVrHost::PublishGameMode`: the Metroid Prime port's classification (Message / Paused /
  Cinematic, FrontEnd while a menu waits for its area textures, held a few frames as a box closes);
  `ForgetStateManager` clears the notes and the anchor.

Checked on the desk: the pause menu and a paused HUD memo show on the held screen in both eyes over
each eye's live blur. The pause screen's 3D view is drawn flat on the screen (no 3D dolls yet).

Harness: `MP2_SHOT_AT` and `MP2_CONSOLE_AT` take `t<seconds>` entries and `MP2_EXIT_AT=<seconds>`
ends a run, for paused states (no game update runs there). Timed entries read the harness clock
only when present: the skip-intro flow times its steps on that clock, and reading it earlier changed
a plain run's world (the birds) though nothing else differed.

## Game hooks, part 2: cannon, controls, look targeting, visors (2026-10-29)

Same rules as part 1 (TARGET_PC, strip-diff CLEAN, `MP2_VR=0` pixel-identical, player 0 only).

- Cannon: `CPlayer::UpdateGunTransform` places the gun at `VrCannonTransform` in every holster
  state (`mGun->SetTransform`, Echoes' holster lift lives in `CPlayerGunBase::UpdateTransform` and
  is skipped), then the aim prediction and the assist. `CPlayerGun::Render` adds
  `VrCannonModelOffsetWorld`; its gun view (`PortGunView`) and relative pose use the room-scale
  view; no idle fidget (`VrNoArmCannonFidget`). Left-hand mirroring is not done yet.
- Recoil and rumble: `CRumbleManager` (TARGET_PC) has two more generators, ports 1 and 2, for the
  cannon's and the grapple's effects while the VR controllers own port 0 (handle bits 4-5 name
  the generator); `PortVrRecoil` replaces the recoil camera shakers of `CGunWeapon::Fire`,
  `CAnnihilatorBeam`, `CAuxWeapon::FireProjectile` and `FireLightCombo` with a gun-hand pulse.
- Controls: `VrPlayerSteers` and `VrApplySnapTurn` live in `vr_view.cpp` (Echoes delta; the
  Metroid Prime port has them as CPlayer members). `CPlayer::Think` runs the snap turn;
  `ComputeMovement` takes directional movement (`VrDirectionalMove`, default on: the pad then
  leaves the sideways stick to it) and the smooth turn's rate.
- Look targeting: `CPlayer::UpdateOrbitInput` runs `VrLookTargetUpdate` before Echoes'
  `UpdateOrbitableObjects`, which takes `VrLookToLockTarget` in `FindOrbitTargetId` (the scan
  visor's pick was `VrLookToScanTarget` here at first; it is now the scan peek read behind the
  head-locked window, see "Scan visor in the headset" above); a head-picked scan
  lock holds the body (`ValidateCurrentOrbitTargetId`, `UpdateOrbitOrientation`); the body points
  at a lock at once in the headset; `SetOrbitState` releases a lost target (`ReleaseLostTarget`).
- Reticles: they face the head (`VrHeadViewRotation`); the crosshair shows all the time in the
  headset and sits on the cannon ray's hit (`VrCannonTargetPoint`), with Echoes' Remastered
  cursor or the GameCube model; `CalculateClampedScale` measures from the head.
- Scan window (`CPlayerVisor::DrawScanEffect`): copy and pane `HEAD_LOCKED_2D`, dim `FULLSCREEN`,
  back to `HEAD_LOCKED`; `vr_scan_zoom` off copies the pane's own size.
- The wide HUD is off while the headset runs (`PortOverlay::HudWide`): its slices tore the helmet.
- Space warp: in the headset `CStateManager::DrawSpaceWarp` hands the warp to
  `CCubeRenderer::PortDrawSpaceWarpWorld` (a quad around the point facing the head, sampling a
  whole-view copy through `CGraphics::PortLoadScreenProjectionTexMtx` and
  `AuroraSetStereoScreenTexMtx`, half strength), or skips it with `vr_space_warp` off.
- Indirect-texture particles (`CElementGen::RenderParticlesIndirectTexture`): Echoes' PC path
  already copies the view once; in the headset the copy's coordinates come from the position
  through the same per-eye screen matrix, and a particle the body camera clips is still drawn when
  it is in front of the camera.
- Morph ball on the desk (console `press x`, `vr_controller_mode=gamepad` so the console's pad
  gets through): the ball view is level, its HUD on the held screen, the stand-up glide and the
  return to first person work. One run showed no cannon after the unmorph; two repeats with a
  diagnostic showed it drawn (holster state Drawn, alpha 1), so it was not reproduced.

Checked on the desk (SteamVR, PSVR2 lying on the desk, so the eyes look elsewhere than the body
camera): Dark Visor, Echo Visor, the scan visor's palette highlight and window, and the dark world
filter (Dark Agon, `MP2_WORLD="42b935e4,01_sand_entrance_dark"`) render in each eye from that eye's
view. Not checked: anything worn (scale, cannon offsets for Echoes' model, the helmet's look: its
top and bottom bands end short of the eye's field, comfort).

Tools for desk checks:

- `AURORA_SCREENSHOT_EYES=1` (aurora.cpp): a screenshot of a replayed immersive frame also saves
  both eye images (`screenshots/metroid-prime-<stamp>-eye<0|1>.bmp`, full size).
- `MP2_CONSOLE_AT=<update>:<command>[;...]` (port_harness.cpp): console commands at given game
  updates (`give darkVisor`, `visor dark`, `warp ...`), since the console socket is off on Windows.

## Game hooks, part 1: cameras, culling, HUD routes, sky, fog (2026-10-29)

Every hook sits in `#ifdef TARGET_PC` with the retail text under `#else`; `strip_diff.py master`
is CLEAN and `MP2_VR=0` runs are pixel-identical to the untouched port (three screenshots of the
new-game run, `MP2_SHOT_AT=300,700,1100`). Player 0 only throughout.

Cameras and culling:

- `CFirstPersonCamera::UpdateTransform`: a head-picked scan lock holds the body's facing
  (`VrLookHoldsFacing`), the headset owns the pitch (`VrFlattenLookPitch`), the action view turns
  the view during a lock or a grapple and hands the body the view's yaw on release
  (`vr_action_view.h`, member `mPortVrActionView`), no camera bob (`VrNoCameraBob`). Echoes' own
  mouse-aim and empty-lock pitch blocks stand down because direct aim does (below).
- `CCameraManager`: `GetCurrentCameraTransform` levels the morph ball camera, takes the head's
  entry yaw out once, keeps the unmorph base and adds the room-scale offset (`PortVrLevelBallCamera`);
  the audio listener follows the head; `PortCutNextUpdate` (for the snap turn).
- `CStateManager`: `VrCullingFrustum` in `PreRender`, `SetupViewForDraw`, `ResetViewAfterDraw`; the
  arm cannon's retail-FOV draw is off in the headset.
- Morph ball: `CPlayer::BeginMorphTransition` captures the head's heading (`VrBeginBallCamera`),
  turns the body and the first-person camera to it (Echoes' to-ball spline and `SetState` read the
  first-person camera); `BeginUnmorphTransition` starts the unmorph camera, `PrepareToLeaveMorphBallState`
  faces the stand-up model the head's way, `LeaveMorphBallState` gives the body the unmorph base;
  `CBallCamera::UpdateTransitionFromBallCamera` rises straight to the eye in that base;
  `CalculatePlayerControlDirection` rolls the ball along the ball camera's flat forward.
- `CInterpolationCamera`: in the headset a morph ball handoff blends straight to the target camera's
  transform with a bounded, eased duration (`vr_camera_transition.h`). `CCameraHintManager::ClearHint`
  starts from the simulation camera. Echoes' cut-to-smooth conversion of instant hints (MP1's
  `UseCameraHint` change) is left for the comfort pass: Echoes' hint code differs too much to copy.
- `CPlayer::Think`: `VrRoomScaleUpdate`.

Draw routes:

- `CGuiCamera::Draw` keeps the drawn tangents (`GetDrawTanHalfWidth/Height`).
- `CInGameGuiManager::Draw`: helmet `HEAD_LOCKED`; reticle `WORLD`; faceplate, visor, reflection,
  HUD and memo `HEAD_LOCKED` with the head-locked plane from the loaded HUD frame's camera at depth
  20; minimap `HEAD_LOCKED`, or on the morph ball HUD's screen; the wrist visor after (draws nothing
  yet). `Update`: `VrNoteInGameMenu` (paused states and the quit screen), cinematic bars off
  (`VrRemoveCinematicBars`), the morph ball HUD's screen anchor held while it is up.
- `CSamusHud::Draw`: the reticle `WORLD`, the ball HUD frame `ANCHORED_SCREEN` (`FLOATING_HUD`
  with `vr_floating_hud`).
- `CWorld::DrawSky` routed `SKY` (Echoes draws the sky dome at the camera's position, like MP1);
  `CWorldShadow::BuildLightShadowTexture` routed `SKIP` up to its copy.
- `CCubeRenderer`: plane objects are not discarded behind the body camera; the fog volume cap uses
  the head's facing and position; the fog composite covers the whole view.

Platform: the desktop's direct aim (mouse, twin stick, touch: `PortMouse::Enabled`, `StickEnabled`,
`TouchEnabled`, `Aiming`), the Scan/Echo visor button swap and the prompt glyph pick stand down while
the VR controllers own port 0 (`VrPadOwnsPort0`), as in the Metroid Prime fork.

Not done yet: particle billboards (`VrParticleBillboard` in `CElementGen`, `CParticleSwoosh`,
`CEnvFxManager`, `CHUDBillboardEffect`, `CVisorFlare`), the cannon, the controls' game-side gates,
the EFB effects per eye (dark world, Dark/Echo/Scan visors), immersive message boxes and menus
(until then they show on the virtual screen once the world stops being drawn).

## The VR host layer on Echoes (2026-10-29)

`platform/vr` and `platform/include/vr` come from the Metroid Prime VR fork, with its 18 GPU-free
tests (`tests/port_vr_*.cpp`, `cmake/PortTests.cmake`). They build as the object library
`mp_port_vr` (CMakeLists.txt), which is linked into `metroid_prime2_port` and passed to the REL
scoping step like the other platform objects. `MP_ENABLE_OPENXR` (ON on Windows) adds the OpenXR
loader (OpenXR-SDK 1.1.61, static, fetched) and the OpenXR-only files; off, the always-built set
compiles to stubs and the game's `PortVr` calls still link.

What differs from the Metroid Prime fork's files (line counts against it):

| File | Why |
|---|---|
| `vr/vr_host.h`, `vr/vr_host_echoes.cpp` (new) | What the VR layer needs from the port (settings file, the F1 switches, cheats, save states, user texture pack, the live game, the game mode), so `platform/vr` no longer calls one port's `PortDebug`. Worth taking back to the Metroid Prime fork. |
| `vr_menu.cpp` (85), `vr_settings.cpp` (12), `vr_settings.h` (8) | Through `PortVrHost`; `MP2_VR`, `MP2_VR_MIRROR`, `MP2_VR_LOG`, `MP2_FOVEATION`. |
| `openxr_integration.cpp` (2) | `MP2_FDM_DEVICE`. |
| `vr_pad.cpp` (28) | Player 0 of Echoes' per-player accessors; Echoes' visors take the Metroid Prime bits by number (echo where X-ray was, dark where thermal was). |
| `vr_view.cpp` (39), `vr_view.h` (2) | Player 0; the controls-frozen test is Echoes' control hints (`kDF_All`, `kDF_Movement`) plus the ice freeze and an attached actor; the ground mover is always `MoveGroundCollider_New`; the surface-culling volume only where `port_surface_culling_math.h` exists. |
| `vr_look_scan.cpp` (60) | Echoes' orbit code: `GetUpdateFrameIdx`, `ValidateOrbitTargetId` returns 0 for OK, grapple points need the player's area and `GetTweakPlayer()->GetGrappleDistance()`, `GetConstrainToAxis` for a swing-locked point, no default `TUniqueId`. |
| `vr_wrist_visor.cpp` (97) | Draws nothing yet: the wrist icons are the HUD visor menu's models, reached in the Metroid Prime port through `CGuiModel` additions. The selection logic (vr_pad) is there; the setting is off by default. |

Platform hooks:

- `platform/main.cpp`: after the settings load, `PortVrHost::SetUserFolder`,
  `ApplyVrEnvironmentOverrides`, `PushVrSettingsToAurora`; after `PortVideo::BeginGpuStart`,
  `OpenXRPrepareAurora(config)` (a renderer chosen in F1 other than Auto, D3D12 or Vulkan leaves
  the headset off for the run); `aurora_initialize`'s `AuroraInfo` kept; after the first `aurora_update`,
  `OpenXRStartAfterAurora`; `OpenXRShutdownBeforeAurora` before every `aurora_shutdown`.
- `platform/port_events.cpp`: `PortPaceFrame` waits for the headset's frame request instead of the
  60 FPS cap while the session runs; `PortPumpEvents` applies the controller state first and runs
  `VrPadUpdate` last, after the binding engine's `PADSetPortOverride` (Aurora merges the virtual pad
  after the override, `PADSetVirtualExclusive`).
- `platform/input/port_input_devices.cpp`: the headset's input focus counts as focus.
- F1: a VR page (`platform/debug_ui/search.cpp`, `PortVr::DrawVrDebugTab`).
- `settings.cfg`: `vr_<name>` keys, read through `PortVr::ApplyVrSetting` and written after the
  table (`platform/debug_ui/settings.cpp`). Not in the settings self-test yet.
- `platform/debug_ui/cheats.cpp`: Full health and Grant everything are functions
  (`PortDebug::CheatFullHealth`, `CheatGrantEverything`) the VR menu calls too.

Game hooks (inside `#ifdef TARGET_PC`; `tools/primedgun/strip_diff.py master` is CLEAN):

- `src/MetroidPrime/main.cpp`: the fixed 60 Hz tick clock runs whenever the headset paces the loop
  (Echoes uses it only with the cap off; capped, the retail loop would tick once per headset frame);
  interpolation always on under the headset; `PortVrHost::PublishGameMode` before `BeginScene`;
  `OpenXRServiceProducerFrameBoundary` once the scene is open; the last frame's world draw kept.
- `src/Kyoto/Graphics/DolphinCGraphics.cpp`: frames tagged with the policy's content tag
  (`aurora_begin/end_frame_tagged`), no video-rate pacing under the headset, `VrMenuUpdate` before
  the F1 overlay.
- `src/MetroidPrime/CStateManager.cpp`: `PortVrHost::SetStateManager(this)` each update,
  `ForgetStateManager` in the destructor. The front end's own state manager (game mode `FRND`)
  reads as no game.

Game mode (`PortVrHost::PublishGameMode`): in game when the last presented frame drew the world,
cinematic while a cinematic camera runs, paused in the map or a pause; anything else (front end,
transitions) on the virtual screen. Message boxes, the save prompt and the immersive pause menus
come with the game hooks.

Checked on this PC: `build/vr` 50/50 port tests (Echoes' 32 and the 18 VR tests). With
`MP2_VR=0`, and with VR on but no runtime reachable (`XR_RUNTIME_JSON` pointing nowhere: the
loader fails and the game falls back to the desktop), the new-game run's screenshots are
pixel-identical to the untouched port's. A desk session on the user's PSVR2 through SteamVR 2.18.4
(the active runtime): 120 Hz, eyes 3400x3468, the boot on the virtual screen and gameplay replayed
per eye at a steady 120 Hz with ~6.7 ms GPU render a frame (short skip bursts during area
streaming), the game ticking at 60 Hz underneath, clean session shutdown. Nobody wore the headset:
the picture, the pad and the controllers are unverified, and without the game hooks the HUD and
helmet are still drawn as world geometry.

## Aurora: the VR renderer merged over Echoes' aurora (2026-10-29)

Echoes vendors MP1's aurora: re-vendored from MP1 upstream `174975c2c` on 2026-10-23, then changed
(`docs/GOTCHAS.md`, "Full list of vendored-Aurora additions"). The MP1 VR fork's aurora is MP1
upstream `011c131db` (0.35.0 era) plus PrimedGun's stereo renderer. The merge is a per-file
three-way merge with base `174975c2c`, Echoes `HEAD` and the VR fork's `OpenXR`:

    python -I tools/primedgun/aurora_merge.py <scratch>        # merged tree + report.txt
    python -I tools/primedgun/cfl.py show <file> [hunk]         # diff3 hunks (echoes | base | vr)
    python -I tools/primedgun/cfl.py take <file> <n> echoes|vr|both-ev|both-ve
    python -I tools/primedgun/dupcheck.py <scratch> <scratch>/report.txt

Result on 2026-10-29: 294 files the same on both sides, 48 VR-only changes, 15 Echoes-only, 47
VR-only new files, 9 Echoes-only new files, 18 clean merges, 22 conflicted files (~68 hunks).
`dupcheck.py` matters: both sides carried the same MP1 commits (Echoes by cherry-pick), and a
"clean" text merge can apply such code twice (it did in `volfog.cpp`, also inside a WGSL string,
and in `command_processor.cpp`).

Resolutions:

- `lib/gx/command_processor.cpp`: rebuilt from the VR fork's file with
  `tools/primedgun/cp_rebuild.py` (anchored edits that fail loudly), adding Echoes' own work: the
  draw diagnostics ring, the no-render-pass early return in `push_gx_draw`, `MP2_GX_STORAGE_LOG`,
  the dstAlpha alpha-only second draw (its eye pipeline added for the stereo passes),
  `AURORA_RENDER_EVERY` in `draw_prim` and `DRAW_INDEXED`, and the subcommands 0x3B-0x3E (scan
  peek, EFB read-back, depth snapshot), also added to `aurora_subcommand_ids_unique()`. Echoes'
  cherry-picks the fork already has (array check, display-list chunk sources) were not re-applied.
  Echoes' trimming of partial triangle lists was not taken: the fork's path (MP1 upstream's draw
  code with the strip-merge work) draws the same whole triangles but batches differently, so the
  two Echoes tests in `tests/gx_dl_test.cpp` now assert the triangles drawn, not the batching.
- `lib/gfx/volfog.cpp`, `pipeline_cache.cpp`: the VR fork's file (Echoes' were older forms of the
  same MP1 code), with Echoes' `MP2_PIPELINE_THREADS` rename.
- `lib/gfx/probe.cpp`, `vfx.cpp`, `xray.cpp`, `tex_copy_conv.cpp`, `tests/tex_copy_conv_msaa_test.cpp`:
  MP1 upstream's newer Compatibility-device paths (the VR side).
- `lib/aurora.cpp`: Echoes' `render_this_frame` (`AURORA_RENDER_EVERY`) kept; a stereo frame is
  always rendered (`frameStereo.active || render_this_frame()`), since the headset's frame loop
  waits for every frame it hands out. The end-frame lambda captures both `renderFrame` and the
  stereo state.
- `lib/gfx/recording.cpp`: Echoes' uniform de-dup is off on an immersive frame (a multiview draw's
  eye clip block must follow its own mono uniform, so a shared range would only be pushed again);
  the push window is 2 x `MaxUniformSize` (VR). The final pass keeps its mono image when the CPU
  reads it back (`scanPeek`, `efbCpuCopy`, `forceDepthSnapshot`): `skipMono` would leave the scan
  peek, `PortEfbCopy` and the flare occlusion reading nothing.
- `lib/webgpu/gpu.cpp`: Echoes' feature loop with the VR interop and multiview features added;
  `options` is not const (the D3D12 adapter LUID is chained into it).
- `tests/gx_test_stubs.cpp`: the VR fork's staging hooks (`testing::mergeDraws`, `stagedVerts`,
  `stagedIndices`); Echoes' merged-index test uses them.
- Namespaces: Echoes' counters are `aurora::perf` (`perf.h`), the fork's stereo statistics are
  `aurora::gfx::perf`; Echoes' calls inside `aurora::gfx` (`recording.cpp`) are spelled
  `aurora::perf::` so they do not bind to the fork's.
- Environment: the VR names Echoes would prefix with `MP2_` are renamed (`MP2_FRAME_STATS`,
  `MP2_FOVEATION_LAYERS`, `MP2_NATIVE_VERTICES`, `MP2_MULTIVIEW_ADRENO6`); `MP_GX_CHECK_ARRAYS`
  stays as Echoes has it. Redo the renames on every re-merge (`grep -rn 'getenv("MP_' extern/aurora`).

Verification on this PC (Windows 11, RTX 3090, D3D12, VR not wired yet): the build is clean;
`ctest -L port` 32/32; aurora `gx_fifo_tests` 287/287, `gfx_recording_tests` 135/135,
`foveation_tests` 8/8, `gx_texture_cache_tests` 23/23, `render_worker_tests` 6/6. A new-game run
(`MP2_NEW_GAME=1 MP2_SKIP_FRONTEND=1 MP2_SKIP_CINEMATICS=1 MP2_SKIP_INTRO=1 MP2_FRAMES=1200`)
reaches gameplay at 4.8 s like the untouched port, and its screenshots at game updates 300, 700
and 1100 are pixel-identical to the untouched port's (`MP2_SHOT_AT`, `tools/primedgun/shot_ab.py`).
The first start drops the GX pipeline-cache rows of the old ShaderConfig layout once (epoch 3).

## Harness: `MP2_SHOT_AT` (2026-10-29)

`MP2_SHOT_AT=<update>[,<update>...]` takes the F12 capture at those game updates
(`platform/port_harness.cpp`). The console and its `screenshot` command are Linux-only, so this is
how an unattended Windows run is checked by picture. Aurora writes
`screenshots/metroid-prime-<stamp>.bmp` under the working directory and logs the path.

## Baseline (2026-10-29)

Upstream `a33e1c0d`, Windows 11, VS 2022 clang-cl 19.1.5, Ninja, CI flags
(`.github/workflows/windows.yml`) plus static OpenSSL 3.5.9: configure and full build in ~5 min,
`ctest -L port` 32/32. D3D12 on the RTX 3090. New game to gameplay at 4.8 s.

## Dark Beam impact lighting (2026-11-02)

The bouncing homing blobs after a charged Dark Beam impact use a custom light with
angular constant +5 and distance constant -5. GX clamps the angular numerator
before dividing by the signed distance polynomial. Clamping the quotient instead
lost the negative light and left pale gray centers. The classic GX spot shader now
preserves that subtraction; final accumulated lighting remains clamped normally.
A GPU self-test checks all four sign combinations. Before/after impact captures
confirm dark centers with purple outlines. D3D12 and Vulkan GPU checks pass 17/17,
including Vulkan with per-pixel lighting enabled; renderer recording tests pass 142/142.
Windows and signed Quest test builds succeed. In-headset Quest validation remains pending.
