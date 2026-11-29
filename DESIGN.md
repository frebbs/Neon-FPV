# Neon FPV: design

What the game is. Each decision is written as a fact with its date. "Neon FPV" is a working name. Sections still open
say so; HANDOVER.md (private, not in this repo) keeps the questions not yet settled.

## The idea in one paragraph
Decided 2026-11-29: a first-person shooter in the line of the 1990s games of the genre (rooms, corridors, stairs,
buildings, lava, monsters, a shotgun), played with modern mouse-and-keyboard controls and Quake-style movement. It is
set in a far future: space stations, alien buildings and the surfaces of other planets, with space and planets seen
through windows and over the horizon. Everything is drawn from code as solid, lit vector geometry.

## Inspiration, and what is our own
Decided 2026-11-29: the genre of the 1990s first-person shooters (free-angled walls, stairs and floors at different
heights, lava, a shotgun, slow monsters) and Quake's style of player movement. Nothing is copied: the levels,
monsters, weapons, names, art and sound are the game's own, in a science-fiction setting.

## Pillars
1. Movement that feels good: fast, precise, skill in the air (Quake's acceleration model).
2. Readable, solid 3D built from code: clean lit faces, fine detail, no pixel art.
3. A test of the engine: what this game needs and the engine lacks is built so it can move into Neon Kit.

## What "FPV" means here
Decided 2026-11-29: an on-foot first-person shooter. The camera looks with the mouse in yaw and pitch; the horizon
stays level (no roll).

## The player: movement and physics
Decided 2026-11-29: full Quake movement: ground acceleration and friction, air acceleration (strafe-jumping and
bunny-hopping work), gravity, jumping, stepping up stairs, sliding along walls and slopes. Health and armour as in
Quake: armour takes a share of the damage, pickups restore both. Lava hurts while standing in it.
Built in stages: a free-flying camera first (stage 1), the movement and collision in stage 3.

Decided 2026-11-29: Quake's numbers, at 32 of its units to the metre (`data/tuning.cfg`): a body 0.8 m wide and 1.8 m
tall (1.2 m crouched), the eye at 1.6 m, a run of 10 m/s, gravity 25 m/s², a jump of 8.4 m/s, steps up to 0.55 m,
walkable slopes up to 45 degrees, and QuakeWorld's air acceleration with its small cap (0.94 m/s), which is what makes
strafe-jumping work. No friction on the tick a jump goes off, so bunny-hopping keeps its speed.
Decided 2026-11-29: holding JUMP hops again on landing (`jump_hold_repeats` 1; 0 gives Quake's need for a new press).
Decided 2026-11-29: falling 60 m below the start puts the player back at the start.
Decided 2026-11-29: the free flight of stage 1 stays as a Debug-only NOCLIP cheat (F2), which marks the run as
cheated.

## Controls
Decided 2026-11-29: mouse and keyboard first: the mouse looks, W A S D move, Space jumps, left Ctrl crouches, the left
mouse button fires, E uses; the arrow keys and a gamepad's right stick look too. Every control can be rebound.

## The world
Decided 2026-11-29: the game is played on an alien planet's surface: a futuristic outpost (a hall, a tower, a
walkway, a landing pad, a mesa with masts, a lava fissure) under a dusk sky with a ringed gas giant, mountains on the
horizon (`game/level_outpost.c`). The space-station hangar stays as the title screen's backdrop and a test level.
Decided 2026-11-29: levels of free-angled solid geometry as in Quake: convex BRUSHES (boxes, wedges, ramps, prisms),
each a set of planes, with a material (metal floor, wall panels, trim, light strips, lava, alien rock, sky). The same
brushes give the faces that are drawn and the solids the player collides with. Levels are built in code (C
functions that place brushes: `box`, `stairs`, `ramp`, `prism`), not read from files.

## Enemies
Decided 2026-11-29: the first enemy is a shambling zombie: slow, it walks to the player round the walls and attacks
up close. More enemies are open.
Decided 2026-11-29: the zombie is a humanoid that looks dead (rotting skin, torn clothes, a lolling head, arms
reaching). Stage 4 is a test of ONE monster's mind: one zombie at a time; when its body is cleared away another rises
at a spawn point away from the player. No waves yet.
Decided 2026-11-29: the zombie finds its way with a walking map built from the level's brushes (the engine's systems/nav3d.h, answered from the level by game/nav_world.c): round
walls, up stairs and ramps, over bridges, never into lava; it walks straight at the player when the map says that line
is safe; it always knows where the player is, but a blow needs the player in reach and in sight.

Decided 2026-11-29: deaths and gore. Every hit rocks a monster away from the shot and flashes it white-hot, then red,
and throws drops of its own blood (red for the zombie and the brute, glowing acid for the stalker and the spitter, oil
for the drone) with a splat on the wall behind. The killing blow decides the fall: on its back, or on its face when
struck from behind, twisting with a push from the side; the knees buckle first, the body lands, bounces once and
settles in a splat; the brute topples slowly, then all at once, and its landing shakes the view; a stalker killed
mid-leap curls up and tumbles; a drone spins down trailing sparks and smoke and breaks apart on the floor. A killing
blow at or above the kind's `gib_damage` (the zombie: a point-blank shotgun blast, all eight pellets) bursts the body
into its head, limbs, torso and chunks, which fly, tumble, bounce and lie a few seconds. All of it is look only: it
never changes how the game plays.

## Weapons and pickups
Decided 2026-11-29: the first weapon is a shotgun (a spread of pellets that hit at once). Pickups for health and
armour. More weapons are open.
Decided 2026-11-29: no ammunition yet. The pellets that hit one monster add up before it takes them (as in Quake).
Armour as in Quake: green takes 30% of each blow, yellow 60%, red 80% (none placed yet); a new armour is taken only if
it protects more than what is worn. Pickups come back 20 s after they are taken.
Decided 2026-11-29: three weapons, each with its own ammunition (game/weapons.h): the SHOTGUN (shells), the ROCKET
LAUNCHER (rockets: a slow rocket trailing smoke, a blast where it strikes, through game/explosion.h; the player's own
blast hurts them too, less, as in Quake) and the PLASMA RIFLE (cells: rapid fire, fast blue-violet bolts, small
damage). A game, and every life, starts with the shotgun and 25 shells; the other two are found in the levels (the
rocket launcher on the outpost's tower deck, the plasma rifle on the station's west catwalk), with ammo pickups for
all three. Keys 1 2 3 or the mouse wheel change weapons: the one in hand goes down, the next comes up, and nothing
fires meanwhile. Firing with no ammo clicks and changes to the best weapon that has some (plasma, then the shotgun,
the rocket launcher last). A new weapon better than the one in hand is switched to when picked up. The demo's bot
never runs out.
Decided 2026-11-29 (tuning from play): rockets must not make light work of the brute. A rocket's blast does 85 at its
heart (20 more to a monster struck directly), so a brute takes three where a zombie takes one; the launcher comes with
6 rockets and a crate holds 4. Every level places ammunition, the forest too (it had none: a player arriving short had
nothing to fight with).

## Doors and keycards
Decided 2026-11-29: levels have DOORS: slabs that slide out of a doorway (up, sideways or down, into the wall or the
floor beside it) when someone who may pass comes within `door_trigger_range` of them, stay open while anyone is near
and `door_hold_time` after, and never close on a body. A PLAIN door opens for the player and the monsters. A LOCKED
door is red, blue or yellow and opens only for the player holding that colour's KEYCARD; walking up to it without the
key says "YOU NEED THE BLUE KEY" (once a visit, with a sound); monsters never pass it (their walking map has no way
through). Closed doors are walls to movement, shots, sight and blasts.
Decided 2026-11-29: keycards are picked up by walking into them and kept until the level ends (a death within the
level keeps them, as terminals stay on); every level starts with none. The keys held show on the HUD.
Decided 2026-11-29: for now no locked door stands on the only way to a level's exit: each guards a store room or a
short cut (the outpost's hut: red; the station's middle cargo door: blue; the forest's vault: yellow), so a level is
never impossible. Gating the way itself is open.
Decided 2026-11-29: a door reads in a dark room: its slab is lighter than its material and has a faint light of its
own, with dark panel seams and a thin trim round its edge glowing softly in its key's colour (teal for a plain door),
below the brightness of its light strips, so the doorway's shape shows where no lamp reaches it.
Decided 2026-11-29: the doors' rules and shapes, the keycard's shape, the pickups' pool, the medkit and the box of
shells are the engine's world kit (`systems/doors3d.h`, `systems/pickups3d.h`, `render3d/props3d.h`) in this game's
colours and tuning; the keycards, the keys held, the messages and the sounds stay the game's.

## Structure: waves, levels, modes
Open. For stage 4 (decided 2026-11-29, a test): a death costs one of the engine's lives and the player comes back at
the start with full health; the game ends when the lives run out.

## The story and the objectives
Decided 2026-11-29: the story. The player is the last technician of RELAY SEVEN, a signal outpost on Ossery, a dusk
world under a ringed gas giant. Spores came up out of the deep forest; the colonists who breathed them turned. The
outpost has been dark for nine days and nobody beyond the sky knows. Each level is a step:
1. **The outpost:** restore the three power relays (round the landing field, in the hall, on the tower) so the beacon on
   the tower's mast lights and calls the station in orbit.
2. **The orbital station:** it answers with silence; its reactor runs hot and the cargo bay is sealed. Open the two
   coolant valves to vent the core; the station's logs say the spores came from below.
3. **The forest:** go down to where it began. Under the ruins of an older people three SPORE VENTS breathe spores
   into the dusk (one by the path in the south, one in the clearing by the stepped platform, one on the north path).
   Seal all three and the beacon on the altar wakes and the exit's dais opens.
The ending: the signal carries beyond the sky; someone is coming. The words are data (`game/story.c`), written in the
HUD's font (capitals, no commas).
Decided 2026-11-29: each level has an OBJECTIVE, data-driven (`game/objective.h`): it places TERMINALS (a console with
a screen, red while off, green once on), switched on with USE (E) when near (2.4 m from the screen), in front and
looking at it. The exit is LOCKED until every terminal of the level is on: a red cage of light stands over its pad, and
stepping on it only says so. Then the exit opens and the level's BEACON (if it has one) lights. A level with no
terminals has its exit open from the start. The HUD shows the count ("POWER RELAYS 1 / 3"), a USE prompt at a
terminal, short messages ("RELAY ONLINE", "PAD LOCKED"), and the level's briefing under its name at its start.
Decided 2026-11-29: a terminal switched on stays on after a death within the level (the player comes back at the start
with the work kept); a new level starts its own objective from nothing.

## Scoring and progression
Open.

## The look
Decided 2026-11-29: solid, lit faces in the manner of the low-polygon 3D games, without outlines: faces shaded by a
sun, the level's point lights and distance fog; fine seams and panel lines drawn per pixel on the surfaces;
glowing materials (lava, light strips) that bloom through the engine's post-processing. A colour palette of a
science-fiction setting rather than pure neon. The picture is drawn at the window's full resolution (up to 4K).
Decided 2026-11-29: the sun casts real shadows: a shadow map in two cascades round the player (sharp to 45 m, softer
to 140 m, tuned in `data/tuning.cfg`), soft-edged, taking away the sun's light only (the lamps and the ambient light
stay, glowing surfaces do not darken). The sky, the lamps, flames and shots cast none; nor does the gun in the
player's hands. A planet's sky has slowly drifting clouds whose shadows pass over the ground, a sun with a glowing
halo, fog that is thicker low down and glows with the sun's colour looking towards it. The space skies stay as they
were; indoors the sun stays weak.
Decided 2026-11-29: SURFACE DETAIL. Faint wear over the flat colours, never a new colour: a few greyscale pictures
(scratched and grimy metal, small plating, concrete, grainy rock and sand, alien bark), generated with the local
ComfyUI and made seamless, shade a surface a few percent lighter or darker and tilt its light a little (a faint
relief). They are projected from the world position along the three axes, so brushes need no texture coordinates.
Each material names its picture and strength (`game/level.c`, beside its colour); glowing materials and the hazard
stripes stay clean, so the neon look is untouched. The aim is the clean lit look with a little age in it: not gritty,
not the brown of the 1990s games. Strength, relief and the size of each repeat are tuned (`texture_detail_strength`,
`texture_detail_bump`, `texture_tile`). A missing picture leaves its surfaces flat.

Decided 2026-11-29: blasts, fire and hit feedback (game/explosion.c, game/barrel.c, game/effects_draw.c; the barrels'
fuses and the blasts' falloff are the engine's `systems/hazards3d.h`, its barrel shape `render3d/props3d.h`). A blast's
damage falls off in a straight line to nothing at its radius, measured to the nearest point of a box; a wall between
the heart and a thing shelters it. The player takes half of their own blast and is thrown by any (a rocket jump).
Explosive barrels (red, a hazard band) stand by the monsters; shot until their health runs out they go off a moment
later, and a blast lights the barrels in its reach, so a row goes off one by one. Braziers and vents along the lava
burn with flames, smoke and a flickering light. The 3D pass has no blending, only screen-door see-through (a dithered
share of the pixels left out): bright fireballs (they bloom), smoke and dust thin away through it; tumbling debris
bounces; a shock ring races over the floor; a white glint shows where a pellet strikes.
Decided 2026-11-29: smoke, dust and fireballs are soft VEILS: each thins to nothing towards its rim (no hard-edged
disc) and as it comes within `veil_near_fade` (1.5 m) of the eye, gone at the near plane, so walking through smoke
never puts a solid dithered sheet over the view. Veils cast no shadow.

## Sound and music
Open.

## How it maps to the engine's fixed shape
The engine's WAVE is the campaign's level (see below). Its three "craft" are the LOADOUTS (decided 2026-11-29, below).

## The technical approach
Decided 2026-11-29: the engine's renderer draws 2D triangles in order and has no depth buffer, which cannot draw
rooms seen from inside correctly. The game adds a DEPTH-BUFFERED 3D PASS of its own, prototyped in the game as an
engine candidate (`game/depth3d/`, ENGINE_CANDIDATES.md): it records its own GPU render pass on the frame's command
buffer (a depth texture, 4x multisampling, a lighting shader) into an HDR texture, which is then drawn as one picture
through the engine's batch, so the engine's bloom and tone mapping still apply and the HUD is drawn on top as usual.
Decided 2026-11-29: the pass moved into the engine (Neon Kit's `render3d/depth3d.h`, with the posed shapes,
`render3d/shape3d.h`); the game gives it its look (`scene3d_look`, `game/scene3d.c`).
The brush geometry is the engine's (`physics/brush3d.h`, moved there from the game in Neon Kit 0.28).
Decided 2026-11-29: collision is Quake's: an axis-aligned box swept through the brushes, each brush's planes pushed out
by the box's size and the box's own planes tested as bevels (the engine's `physics/brush3d.h`; the movement is its `physics/pmove3d.h`). Solids the player meets but never
sees, such as the pane of a window, are brushes of an invisible material (`MAT_CLIP`).

## Decided 2026-11-29: structure, monsters, sound
- **Structure: a campaign** of hand-built levels played in order. Each level places its monsters (`THING_MONSTER`,
  each of a kind) and has an exit (`THING_EXIT`); reaching it builds the next level; after the last the campaign is
  won. The level's number is the kit's `wave`. Lives stay (the difficulty's count): dying respawns at the level's start.
- **Scoring:** points per kill by kind (x the difficulty's multiplier), a bonus for each level finished; the score
  table is the kit's.
- **Monsters:** four kinds beside the zombie, each a test of a different behaviour:
  the STALKER (quick and thin, runs in and leaps), the SPITTER (keeps its distance, throws acid globs in an arc),
  the BRUTE (slow and very tough, charges in a straight line), the DRONE (flies at eye height, strafes, shoots bolts).
  Monster shots are projectiles the player can see and dodge, never instant.
- **Sound:** the engine's synth, with the game's own sounds (`game/sfx.def`) for each monster and weapon.
- **The name:** unchanged for now.

## Decided 2026-11-29: loadouts
- **The launch screen's three craft are LOADOUTS**, the kit a run starts with (`game/ship.h`, `game/loadout.c`).
  A death gives the loadout back (what was picked up is lost, as in Quake). Every number is tuning (`loadout_*`,
  one column per loadout); the names and the lines about them are in code.
  - **TROOPER**, always open: the shotgun (25 shells), full health, no armour, the plain speed. The game as it was
    before the loadouts.
  - **DEMOLITION**: the rocket launcher in hand (6 rockets) and the shotgun (10 shells), yellow armour (100),
    85% of the speed. Opened by finishing level 1.
  - **SCOUT**: the plasma rifle in hand (80 cells) and the shotgun (15 shells), 75% of the health and of the most a
    health pickup heals to, no armour, 115% of the speed. Opened by finishing level 2.
- **Earned, not given:** a loadout opens when the exit of its level is reached in a run that counts (not cheated, not
  the demo); the engine keeps it in the save file. `loadout_unlock_level` 0 opens one with the first game started.
- **The launch screen** shows the loadout's weapon from the side as a neon outline (a picture in `game/art.def`
  would replace it), its line, and its health, armour, speed and ammo; the high-score table names the loadout.

## Decided 2026-11-29: alien flora and the forest
- **Props:** trees, plants and rocks are PROPS in the level (`game/flora.h`), each shaped wholly by a seed, drawn as
  solid lit low-polygon shapes in the depth pass (`game/flora_draw.c`, with the engine's props, `render3d/props3d.h`,
  decided 2026-11-29) and swaying with a wind in the World's time (drawing only). Three trees: a leaning trunk under
  drooping fronds and a glowing bud (the engine's palm), a fungus with a wide cap, glowing gills and hanging pods (its
  mushroom), a crystal coral branching into glowing tips (its bare tree). Three plants: glowing bulbs, ferns (leafy
  clumps with glowing tips), grass. A tree has an
  invisible trunk brush (it blocks the player, monsters and shots); a rock is a solid rock brush, with stones round it.
- **Scatter:** levels fill open ground with `flora_scatter`, which keeps props off the demo route, the things and
  chosen circles; the route is the path, so it always stays walkable.
- **THE FOREST** is the campaign's third level: an alien jungle under a violet dusk, thick fog and a great ringed
  moon; a winding path, a clearing of ruins (an arch, a stepped platform, broken pillars), a glowing toxic pool (it
  hurts as lava does), the exit on a ruined dais; 17 monsters of every kind (one drone fewer by the first vent since 2026-11-29: four
  monsters met the player there at once), shells, rockets and cells along the path. The outpost has a sparse scatter of the
  same flora.

## Build order (milestones)
1. **The depth renderer** (decided 2026-11-29): the game's GPU pass and lighting shader; brushes and their faces; a
   test level built in code (a hangar on a space station, with stairs, a ramp, a lava pit and a window on space);
   a free-flying camera with mouse-look.
2. **Level building:** more brush shapes and materials, the level helpers, a first real level.
3. **Quake movement:** collision with brushes (sweeps, sliding, steps), gravity, jumping, air control. Built
   (2026-11-29): box traces, `game/pmove.c`, crouching, the bot's tour on foot, the tests in `tests/test_move.c`.
4. **The shotgun and the zombie:** the pellets, the gun in view, the zombie's walking and attack, health, armour,
   lava damage. Built (2026-11-29), with the outdoor outpost as the level played.
4b. **More monsters and the campaign** (2026-11-29): the stalker, the spitter, the brute and the drone; monster
   projectiles; the campaign of two levels (the outpost, the orbital station) with placed monsters and exits; synth
   sounds for each.
4c. **Content** (2026-11-29): the weapons and ammunition (rocket launcher, plasma rifle), objectives and the story,
   blasts, fire, explosive barrels, deaths and gore, sun shadows and a planet's sky, alien flora, a third level (the
   forest).
5. **The game round it:** the bot, the HUD, how to play, achievements, the README's media. The bot plays a level
   through (2026-11-29): the terminals in the order the level places them, then the exit, by its own way over the
   walking map. It picks up a level's keycards on the way and may then pass their locked doors, and goes round
   barrels (2026-11-29).

## Open questions
The structure (levels, modes), scoring, sound and music, the name; listed in HANDOVER.md.
