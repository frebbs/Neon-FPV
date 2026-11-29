# Changelog

What each version of Neon FPV (a working name) changes, for a player and for a developer. The versions are the game's
own (`project(... VERSION ...)` in `CMakeLists.txt`); the engine it needs is `NEON_GAME_NEEDS_KIT` in `game.cmake`.
Releases so far are alphas.

## Unreleased: the engine takes over the 3D pass, the shapes and the walking map

### The world kit: flora, doors, pickups and barrels from the engine
**For a player:** the same play: the bot's kills, exit times, deaths and health lost on the three levels are the same
to the tick (`tools/tick_profile.c`, 60 and 180 seconds a level, four seeds, mortal and not). The doors, keycards and
medkits look as before; the barrels are the engine's shape in the same red and gold (12 sides, not 14; a hit flashes
white then red, not gold); the box of shells is the engine's ammo box (its rounds standing up, its lid thrown back).
The jungle keeps its mood with the engine's shapes: the frond trees are its palm with this game's glowing bud, the
fungi its mushroom with this game's glowing pods (a smooth stalk, without the bark's detail picture), the coral its
bare tree with this game's crystals on every twig; the bulbs are clusters of small glowing caps, the ferns leafy
clumps with glowing tips, the stones round a rock small rocks of the engine's.

**For a developer:** the engine's world kit (Neon Kit's `feature/world3d`, docs/guide/3d-world-kit.md):
- `game/flora_draw.c` draws with `render3d/props3d.h` (trees, bush, grass, mushroom, rock) through this game's
  params; it adds its own gems (bud, pods, crystals) bent by the same wind. `flora_hash01` is `props3_hash01`.
- The doors are `systems/doors3d.h`: the Level holds a `Doors3` (`LevelDoor`, `LEVEL_MAX_DOORS` and
  `level_door_offset` are gone); `game/door.c` hands it the player (its keys as a `Keys3`, `doors_keys`) and the
  living monsters each tick and turns its events into the messages and sounds; `level_trace` uses `doors3_trace`,
  the walking map `doors3_barrier`. `doors_may_pass(w, k)` takes the door's index; `door_set_open` stands a door at
  any opening (tests, a level's start). The closing sound still starts as a door leaves the open place.
- The pickups are `systems/pickups3d.h`: the World holds a `Pickups3` (kinds are `PickupType`);
  `game/pickup.c` answers its want callback (`pickup_touch`, `pickup_place`, `pickups_clear`, `pickup_config`).
  The medkit is `props3_health`, the shells `props3_ammo`; armour, weapons, rockets and cells keep their own shapes.
  `pickup_respawn` 0 now means a pickup never comes back (it was: at once).
- The barrels are `systems/hazards3d.h`: `Hazards.barrels` is a `Hazards3` (`Barrel`, `BARREL_MAX`,
  `barrel_trace`, `barrel_hurt`, `barrel_ignite`, `barrel_centre` are gone); a blast's work (damage, effects,
  shake, sound) is `game/explosion.c`'s through `explosion_world`'s callbacks, and a rocket's blast goes through
  `hazards3_blast`. The engine sets off every barrel whose fuse ends in a tick together and a barrel lit by a blast
  waits for the next tick (a chain's later barrels may go off a tick later than before: no level's play changed). The
  push out of the barrels stays the game's. The barrel is `props3_barrel`.
- Not moved (decided, to keep the tuned play): the monsters (`systems/walker3d.h` would change the shared dice and the
  tuned difficulty) and the zombie's drawing (the engine's rig gives no joints: its TD-025).
- Tests changed only where the engine's API differs: pools for `Pickup` arrays (`test_combat`, `test_loadout`,
  `test_weapons`, `test_fpv`, `test_campaign`), `Door3` and `door_set_open` for `LevelDoor` (`test_door`,
  `test_level`), `hazards3_add`, `hazards3_hurt` and the `lit` flag for the barrels (`test_fx`); every check
  is kept.

### The walking map moved to the engine
**For a player:** nothing changes: the monsters find the same ways.

**For a developer:** `game/nav.c` and `game/nav.h` moved to the engine as `systems/nav3d.h` (`Nav3d`, `nav3d_*`,
`NAV3D_*`), made generic: the map asks the world through callbacks and takes its numbers in a `Nav3dConfig`.
`game/nav_world.c` is this game's side: the played area, the player's box and the walking numbers from the tuning,
traces and floors through the brushes near each block, lava as the forbidden spots, locked doors as barriers
(`nav_build`, `nav_build_begin`, `nav_build_step` keep their names). `game/bot_way.c` uses the engine's
`nav3d_link_target` and `nav3d_step_cost`. The same map node for node, the same play (`tools/tick_profile.c`: the
same node counts, kills and exit times; the build's time the same). Needs the engine's `systems/nav3d.h` (0.28).

### The 3D pass moves into the engine
**For a player:** nothing changes: the same picture, the same play.

**For a developer:** the depth-buffered, lit 3D pass (`game/depth3d/`, its shaders `game/shaders/`) and the posed
shapes (`game/shape3d.c`) are now Neon Kit's (`render3d/depth3d.h`, `render3d/shape3d.h`, the shaders `kit_depth3d.*`
and `kit_shadow3d.*`; the engine's next version, 0.28, whose number `NEON_GAME_NEEDS_KIT` takes when the engine's branch
merges). The game keeps its look: `scene3d_look` (`game/scene3d.c`) gives the pass this game's patterns, sky and
clouds and the tuned veils (`Depth3Look`), every frame. `NEON_GAME_SHADERS` is empty; the moved files left
`NEON_FPV_FAST_DEBUG` (the engine's `NEON_KIT_FAST_DEBUG` optimises them in a Debug build). `color_mix` is the
engine's (`render/color.h`). Tests: the pass's maths, marks and shapes moved to the engine's `depth3d` test;
`render` keeps the scene's tuned values, the game's look, the materials' details and the tuned veils. TD-002 is paid.

### Brushes, movers and movement in the engine
**For a player:** nothing changes: the same movement, to the bit (every tick of the bot's play on the three levels, the
player's and every monster's, compared before and after).

**For a developer:** the brush solids and their traces (`game/brush3d/`), the level's grid (`game/level_grid.c`), the
doors' moved solids and Quake's movement (`game/pmove.c`'s method) moved into Neon Kit 0.28: `physics/brush3d.h`,
`physics/brushgrid3d.h`, `physics/mover3d.h`, `physics/pmove3d.h`. The game keeps its `Player` and the same `pmove_*`
calls; `game/pmove.c` fills the engine's `PmoveTuning` from `tune.*` at every call, answers its trace callback with
`level_trace`, and adds the Material underfoot and the lava. `LevelGrid` is the engine's `BrushGrid3`. `NEON_GAME_NEEDS_KIT` 0.28.

## Unreleased: the art's licence
**For a developer:** the generated pictures (`assets/textures/`) are CC BY-NC 4.0 (`assets/LICENSE`, shipped in the
release beside `assets/SOURCES.md`), as Neon Skimmer's art is; the code stays MIT. Decided 2026-11-29.

## Unreleased: soft smoke, doors in the dark
**For a player:** smoke, dust and fireballs no longer show hard-edged discs: each thins softly to nothing at its rim,
and a puff that comes near the eye fades away, so walking through a brazier's smoke or a blast's cloud no longer
fills the view with a dithered sheet. Doors read in dark rooms: the slab is lighter and faintly lit, split by dark
panel seams, with a thin trim round its edge glowing in its key's colour (teal for a plain door).

**For a developer:**
- `game/shape3d.c`: `shape_veil`, a soft see-through disc facing the eye, built vertex by vertex: a fan as thick as
  asked inside, a band thinning to nothing at the rim (`veil_soft_edge` of the radius), every corner thinned by
  its distance to the eye (a smoothstep from the near plane to `veil_near_fade`). Smoke and fireballs
  (`game/effects_draw.c`) and dust (`game/actor_draw.c`) are drawn with it.
- `game/depth3d/depth3d.h`: `DEPTH3_VEIL`: a vertex's see-through stored as 2 + 0..1 marks a VEIL;
  `depth3d.frag` takes the 2 off, and the shadow pass (see-through over a half: no shadow) leaves every corner of a
  veil out, so a triangle whose corners differ never casts a torn sliver.
- `game/door_draw.c`: the slab's colour is lifted towards a light steel (`door_body_lift`) and glows faintly
  (`door_body_glow`); `draw_panels` adds each face's trim (`door_trim_glow`, scaled with the strips' pulse on a
  locked door) and two panel seams.
- Tuning (a section of its own, "The look"): `veil_near_fade`, `veil_soft_edge`, `door_body_lift`,
  `door_body_glow`, `door_trim_glow`.
- Tests: `render` (a veil's middle, rim, marking, near fade, hard edge, nothing when fully see-through), `door`
  (a dark door's slab lifted and lit, its trim, the material back with the tunings at 0).

## Unreleased: the demo bot and the station's difficulty
**For a player:** the attract mode's player picks up a level's keycard on its way and then walks through that key's
locked doors; it goes round explosive barrels instead of walking into them (on the orbital station a pair of barrels
by the east coolant valve held it there for good, so it never finished the level). The orbital station is fairer:
its reactor room's second drone now waits in the cargo bay. With it in the reactor room, the whole room (and the
cargo bay behind it) fell on the player at the airlock door at once, again after each death.

Measured with `tools/tick_profile.c` (Release, the bot playing mortal for at most 180 s a level, seeds 1 to 6),
deaths per level over the six games, and how many of the six it finished:

| Level | Before | The bot's changes | And the drone moved |
|---|---|---|---|
| The outpost | 5 (6 of 6) | 1 (6 of 6) | 1 (6 of 6) |
| The orbital station | 34 (4 of 6) | 42 (5 of 6) | 8 (6 of 6) |
| The forest | 17 (6 of 6) | 23 (6 of 6) | 23 (6 of 6) |

The station now sits between the outpost and the forest (about 1.3 deaths a game, against 0.2 and 3.8), its
health lost a game 781 -> 192. Six of its eight deaths fall at the airlock door, the level's first fight; two at the cargo bay's middle door. The forest
costs the bot more than before because it now fetches the yellow key from the far north before its vents.

**For a developer:**
- `game/bot_way.h`: `BotWayExtras`, what the bot knows besides the walking map: BRIDGES (two-way links from a
  node to a node, with a length) over the locked doors it holds the key for, and the barrels standing, each with a
  square round it where a step costs a 12 m detour. Both are part of a kept field's key; six fields are kept (was
  two), about 3.5 MB of static memory. `bot_way_walk` and `bot_way_next` take the extras; `bot_way_clear` tells
  whether a straight line passes clear of the barrels.
- `game/demo_bot.c`: `way_extras` makes the extras each tick from the World (a bridge from the node off one face of
  a door's slab to the node off the other); `goal_node` puts a reachable keycard not yet held before the terminals
  and the exit; in a locked doorway (its nodes cut off from the map) the bot walks to the bridge's end nearer its
  goal; the straight-line look-ahead also keeps clear of the barrels.
- `game/level_station.c`: the drone at (12, 0, 2) is now at (11, 0, 21).
- `tools/tick_profile.c`: `--seeds N` plays the campaign with the seeds 1..N; `--trace` prints where the bot is
  every 5 s (health, terminals, keys) and where each death happened.
- Tests: `door` adds the bot's way over a bridge and round a barrel, the bot taking each level's key by its own
  play (outpost 9.2 s, station 5.1 s, forest 9.1 s with the monsters cleared), and the bot taking the station's
  locked door to the exit with the blue key. TD-019 paid.

## Unreleased: Neon Kit 0.27
**For a player:** the view turns with the mouse between game ticks: no tick of lag.

**For a developer:** `NEON_GAME_NEEDS_KIT` is 0.27, the engine version with `GAME_FRAME_INPUT` (until now on an
engine branch; the game used it when present).

## Unreleased: loadouts
**For a player:** the launch screen's three "craft" are now three LOADOUTS, the kit a run starts with and starts
again with after every death. TROOPER (always open) is the plain start: the shotgun, full health, no armour.
DEMOLITION has the rocket launcher in hand with six rockets, yellow armour and fewer shells, and walks slower.
SCOUT has the plasma rifle with 80 cells and runs faster, but has three quarters of the health (health pickups heal
it only that far). Finishing the outpost opens DEMOLITION; finishing the orbital station opens SCOUT. The launch
screen shows the loadout's weapon as a neon outline with its health, armour, speed and ammo; the high-score table's
LOADOUT column names the loadout each run was played with.

**For a developer:**
- `game/ship.h`, `game/ship.c`: the loadout table (`SHIP_TROOPER`, `SHIP_DEMOLITION`, `SHIP_SCOUT`; the kit's
  `SHIP_BALANCED`, `SHIP_FAST`, `SHIP_HEAVY` are aliases, so the save file's keys and the score files' numbers
  stay valid), the weapon icons, the unlock texts made from the tuned level, `fpv_loadout_stats` for the engine's
  `GAME_SHIP_STATS` hook. `GAME_WORD_CRAFT` is "LOADOUT".
- `game/loadout.c`: `loadout_apply`, called after the resets at a game's start (`combat_start`) and at a respawn:
  the health and `Vitals.health_max` (the cap a health pickup heals to, new), the armour, the shells, the loadout's
  weapon in hand with its ammo, `Player.speed_scale` (new; `pmove_spawn` keeps it, the walking and crouching
  speeds are multiplied by it).
- Tuning: the template's `ship_speed`, `ship_shot_speed`, `ship_extra_shots`, `ship_hit_radius`,
  `ship_draw_scale` and `ship_unlock_wave` are gone; new, one column per loadout: `loadout_weapon`,
  `loadout_weapon_ammo`, `loadout_shells`, `loadout_health`, `loadout_armour`, `loadout_armour_type`,
  `loadout_speed`, `loadout_unlock_level`.
- Debug: `NEON_FPV_LOADOUT=1..3` plays the run with that loadout (`game/dev_scene.c`).
- Tests: `loadout` (the table, each loadout's start, the health cap, the speed in a flat room, the kit given back
  after a death, the unlocks).

## Unreleased: fixes and tuning

**For a player:** no freeze at a level's start: the monsters' walking map is drawn up over the level's first second,
behind its banner, while the monsters stand a moment longer. The attract mode's player now plays a level through: it
switches on the terminals, walks to the exit and on into the next level. Tuning from play:
- Smoke is lighter (`smoke_opacity` 0.6 -> 0.45) and fires puff less often (`fire_smoke_interval` 0.15 -> 0.2 s):
  a blast's cloud no longer hides a fight.
- Less gore: a hit throws at most 3 drops of blood (was 5), one per 12 damage (was 8); a burst body throws 4 drops
  and 2 chunks (was 6 and 3); splats are smaller (`decal_size` 0.45 -> 0.38) and fade after 30 s (was 45).
- Rockets no longer make light work of the brute: a blast does 85 at its heart (was 100; a direct strike adds 20), so
  a brute (240 health) takes three rockets, not two; a zombie still falls to one. The launcher comes with 6 rockets
  (was 8), a crate holds 4 (was 5): struck directly, the outpost's rockets add up to about 1.4 times its monsters' health instead of twice.
- The forest is fairer. It placed no ammunition at all (a player arriving with few shells had nothing to fight its 18
  monsters with): it now has two boxes of shells, a crate of rockets and a pack of cells along the path. The drone
  west of the first spore vent is gone (four monsters met the player there at once). Measured with the bot playing
  mortal (`tick_profile --mortal`, Release): it finishes the forest in 73 s with 3 deaths and 352 health lost, where
  it took 100 s, 5 deaths and 558 before.

**For a developer:**
- TD-007 paid: `nav_build_begin` and `nav_build_step` build the walking map a few blocks of 16 x 16 columns at a
  time (`NAV_BLOCKS_PER_TICK` in `game/combat.c`: the outpost's 420 blocks in 70 ticks), node for node the map
  `nav_build` makes; the monsters do not think until it is whole. `nav_budget` holds the monsters' flow searches to
  `NAV_SEARCH_PER_TICK` nodes a tick (a search that runs out goes on the next tick; `nav_known` tells "not reached
  yet" from "no way"). Outpost, Release: the level start 22.5 ms -> 1.4 ms, the worst tick 2.96 -> 0.85 ms; Debug:
  89 ms -> 3.8 ms and 11.3 -> 4.4 ms. The level's face cache (`level_draw.c`) was timed too: 1.3 ms once, in Debug.
- TD-010 paid: `game/bot_way.c`, the bot's own flow fields over the walking map (read only: the bot never changes
  the World; a field is a pure function of the map and the goal, kept in two slots). `demo_bot.c` heads for each
  terminal still off, in the level's order, then the exit; with no ammo, for the nearest ammo; with the exit open it
  fights only within 6 m. The route is its fallback (no map, off the map).
- `tools/tick_profile.c`: stops a level when the bot leaves by its exit, prints when the walking map is whole and the
  one-go build time for comparison; `--mortal` (the bot can die: deaths and health lost per level) and
  `--tuning FILE` (compare a tuning file with the baked numbers).
- Tests: `campaign` (the bot finishes the outpost by its own play and every level with the objective done),
  `monster` (the spread build equals the one-go build; a budgeted search ends with the same walk), `weapons` (a
  brute takes at least three rockets; the forest places ammo).

## Unreleased: doors and keycards
**For a player:** doorways have DOORS. They slide open (up into the lintel, sideways into the wall, or, in the
forest's ancient arch, down into the moss) as you come near, stay open while anyone is about and slide shut behind
you; monsters open plain doors too. Some doors are LOCKED, their light strips red, blue or yellow: they open only once
you carry the KEYCARD of that colour, a glowing card turning over the floor somewhere in the level; without it a door
tells you "YOU NEED THE BLUE KEY", and monsters never pass it. The keys you hold show as coloured cards above your
health; a new level starts with none (a death within a level keeps them). The outpost's hall has two doors and a red
key, which opens the store room in the hut on the mesa (health, rockets, shells); the station's airlock and cargo bay
have doors, the middle one locked blue (the key waits up on the east catwalk); the forest has a stone gate in its
south arch and a vault in the west, locked yellow (the key lies on the north path). No locked door stands on the only
way to an exit.

**For a developer:**
- `game/door.h`, `door.c`: the rules. A door is a `LevelDoor` in the `Level` (a box slab, its slide, its key,
  how open it is); the rest (keys held, keycards taken, hold timers, messages) is the World's `Doors`.
  `level_door`, `level_keycard` build them; `doors_start` (from `campaign_build_level`) and `doors_tick` (from
  `combat_tick`) run them. New things `THING_KEY_RED`, `_BLUE`, `_YELLOW`.
- The traces see doors where they are now: `level_trace`, `level_point_solid` and `level_box_fits` test each door's
  slab moved by its slide (the move shifted back instead, the same fraction); a door hit is `LEVEL_DOOR_HIT + k` in
  `Trace3.hit`, and `level_hit_material` gives a brush's or a door's material (`pmove.c` uses it). Splats skip doors.
- `game/nav.c`: a fourth pass cuts every link through a locked door's slab, so the monsters' map never passes it;
  plain doors stay in the map (they open as a monster comes).
- `game/door_draw.c`: doors and keycards in the 3D pass (they cast shadows), their lights, the keys on the HUD and
  the messages. Events `EVT_DOOR_OPEN`, `EVT_DOOR_CLOSE` (quieter far off), `EVT_DOOR_LOCKED`, `EVT_KEY_PICKUP`
  with their own synth sounds (`door_open`, `door_close`, `door_locked`, `keycard`).
- Tuning: `door_trigger_range`, `door_lock_range`, `door_speed`, `door_hold_time`, `door_message_time`,
  `keycard_spin_rate`, `keycard_light_radius`, `keycard_light_strength`, `door_light_radius`,
  `door_light_strength`. Debug: `NEON_FPV_KEYS=1` holds every key.
- Tests: `tests/test_door.c` (traces through a shut, half-open and open door; plain and locked doors, keycards, a door
  never closing on a body, the walking map, every level's doors and keys, the bot through a doorway);
  `test_campaign.c` walks every route with the doors working (the outpost's route steps a little north of the
  walkway's middle); `test_level.c`'s tour stands the doors open.

## Unreleased: surface detail textures
**For a player:** surfaces show faint wear over their clean colours: fine scratches and grime on the decks, walls and
hull plating, small plates and rivets on the trim and the crates, grain in the outpost's sand and rocks, pores and
stains in the forest's ruins, and fibrous bark on the alien trees. The glowing materials (lamps, lava, glass, the
toxic pool) and the hazard stripes stay as they were. The detail is a light shading and a faint relief in the light,
not a new colour: the look stays clean and lit.

**For a developer:**
- `game/depth3d/depth3d_detail.c`: surface DETAIL pictures in a 2D array texture (1024 square, mipmaps made on the
  CPU, one layer each), loaded once by `depth3_load_details`. Each picture is read as grey, evened out to a fixed
  average and spread, and its slope stored beside it (red: the grey; green, blue: the slopes). A missing or unreadable
  file leaves its layer flat and is never an error; with none, a 1 x 1 flat texture is bound.
- `depth3d.frag`: `surface_detail` projects a picture from the world position along the three axes (triplanar,
  weighted by the normal to the 4th power, explicit gradients taken before any branch), shades the albedo round 1.0
  (about 6 % at one standard deviation, at strength 1) and tilts the normal by the slope. No UVs to author.
- NO VERTEX GROWTH: a vertex's `pattern` float now carries a material code, pattern + 16 x detail + 256 x strength
  step (`depth3_material_code`, 63 steps to 2.0); with no detail it is the pattern alone, as before.
  `depth3_set_detail(d, detail, strength)` gives the polygons after it a detail, as `depth3_set_see_through` does;
  `depth3_begin` resets it. `shadow3d.vert` reads the pattern from the code.
- `game/level.h`: `SurfaceDetail` (grime, plating, concrete, rock, organic) and `material_detail(m)`, a table
  beside the materials (`game/level.c`); `level_draw.c` sets each brush's detail into the level's cached faces.
  `flora_draw.c`: bark, caps and stones (their rock-patterned faces) wear organic or rock detail.
- Tunings: `texture_detail_strength` (1), `texture_detail_bump` (0.4), `texture_tile` (metres per repeat:
  grime 4, plating 2, concrete 3, rock 3, organic 2). `scene3d_fill` hands them to the pass.
- Assets: `assets/textures/*.png` (copied beside the program, `NEON_GAME_ASSET_FOLDERS`), generated with the local
  ComfyUI (Z-Image-Turbo) and made seamless by `tools/make_textures.py`; prompts, seeds and the model's licence in
  `assets/SOURCES.md` and `assets/licenses/` (both in the release).
- Cost, Release build, the engine's benchmark: in a 1200 x 675 window the demo's frame is unchanged (0.93 ms on
  average before and after); full screen at 3840 x 2160 the demo goes from 4.1 to 4.5 ms on average (p50 3.0 to
  3.3 ms) and the title from 2.7 to 3.2 ms. Loading the five pictures takes about 60 ms at the first 3D frame (TD-020).
- Tests (`tests/test_render.c`): the material code packs and unpacks, clamps and stays exact in a float; the detail
  state; every material's detail is a known picture, glowing, invisible and striped materials have none, and the
  level's faces wear them.

## 0.2.0 (2026-11-29, alpha): the campaign
The second Linux release (`neon-fpv-0.2.0-linux-x86_64.tar.gz`): the campaign of three levels with its story and
objectives, five kinds of monster, three weapons, Quake's movement, explosions, fire and shadows. Built on Neon Kit
0.26 (the view a tick behind the mouse; engine 0.27's `GAME_FRAME_INPUT` removes that lag). Its parts, newest first:

### Weapons, objectives, blasts, shadows, the forest
**For a player:** the campaign has a story and a goal: you are the last technician of Relay Seven, and each level
opens with a briefing and has an OBJECTIVE. Switch on its terminals with E (three power relays on the outpost, two
coolant valves on the station) and its exit unlocks; until then a red force field holds it shut. A third level, THE
FOREST, an alien jungle of fronds, giant glowing fungi and crystal coral round ancient ruins and a toxic pool, ends the
campaign. Two new weapons with their own ammunition: a ROCKET LAUNCHER (blasts that throw, burn and rocket-jump) and a
PLASMA RIFLE (rapid glowing bolts), switched with 1 2 3 or the wheel; shells, rockets and cells lie about the levels.
Explosive red barrels go off in chains; braziers and the lava burn with flames and smoke. Monsters flinch and flash
when hit, fall by how they were struck (the brute topples, the drone spins down and breaks up), and a big enough blow
bursts them apart, leaving splats. The sun casts real shadows; planet skies have drifting clouds, a glowing sun and
fog that is thicker low down and glows towards the sun. Alien trees and rocks stand round the outpost and sway in the
wind. Smoke is a grey-brown veil that grows and thins away; fireballs and dust fade out at their end.

**For a developer:**
- `game/weapons.c`, `viewmodel_arms.c`, `arms_draw.c`, `hud_weapons.c`: the `Arsenal` (weapons owned, ammo,
  switching, the player's rockets and bolts in their own pool); `pickup_type_of_thing` maps things to pickups, so
  new thing types never become pickups by accident.
- `game/objective.c`, `objective_draw.c`, `hud_objective.c`, `story.c`: terminals (`THING_TERMINAL`), the
  beacon, the locked exit, briefings and messages; `EVT_OBJECTIVE_STEP`, `EVT_OBJECTIVE_DONE`, `EVT_EXIT_LOCKED`.
- `game/explosion.c` (`explosion_blast`: damage falling off with distance and sheltered by walls, a push, chained
  barrels), `barrel.c` (barrels, braziers, lava fires, short-lived lights), `effects_draw.c` and new effect kinds
  (fireball, smoke, flame, debris, shock ring).
- `game/gore.c`, `gibs.c`, `decals.c`, `gore_draw.c`: the killing blow recorded by `monster_hurt`, falls by
  kind and blow, gibs, splats.
- `game/depth3d/depth3d_shadow.c`, `shaders/shadow3d.*`: a sun shadow map in two cascades (texel-snapped, filtered);
  `depth3_end_casters` marks what is drawn after it (the gun in hand) as casting none. Clouds, height fog and sun
  scatter in `depth3d.frag`.
- `game/flora.c`, `flora_draw.c`, `level_forest.c`: props (`LevelProp`: trees, plants, rocks) drawn from their
  seed with detail by distance; `flora_scatter`; the forest as the campaign's level 3.
- Debug scene variables in one place, `game/dev_scene.c`: `NEON_FPV_LEVEL` (from 1), `NEON_FPV_WEAPON`,
  `NEON_OBJECTIVE=done`, `NEON_SPOT`, `NEON_FPV_KILLCAM`, `NEON_FPV_FX`.
- `game/depth3d`: SCREEN-DOOR see-through. `Depth3Vertex.see_through` (0 solid .. 1 gone; 48 bytes a vertex now),
  set for the polygons that follow by `depth3_set_see_through`; `depth3d.frag` leaves out that share of the pixels in
  a 4 x 4 Bayer dither. Faces more than half see-through cast no shadow. Tuning: `smoke_opacity`, `dust_opacity`.
- Tests: `objective`, `render`, `fx`, `flora`, `gore`, `weapons` (31 in all).

### performance
**For a player:** smooth play. The outpost's fights stuttered: every monster that could not reach the player searched
the whole walking map again every tick. The view now turns with the mouse between game ticks: no tick of lag, no uneven
turning.

**For a developer:**
- `game/nav.c`: six flow fields kept at once, each searched only as far as the furthest monster that asks
  (`nav_select`, `nav_reach`) and resumed later; `zombie_goal_slack`: a far monster keeps its goal while the player
  is near it. `game/level_grid.c`: traces test only the brushes near their move. `level_draw.c`: the level's faces made
  once per level and copied each frame (`depth3_vertices`).
- Mouse-look between ticks through the engine's new `GAME_FRAME_INPUT` hook (engine branch `feature/frame-input`;
  without it the game builds and plays as before, a tick behind the mouse).
- `NEON_FPV_FAST_DEBUG` (on): a Debug build compiles the method files at `-O2`, sanitizers kept.
- `tools/tick_profile.c` (`neon_neon_fpv_tick_profile [seconds]`): the rules' tick times on every level, headless.
- Measured (outpost, the bot playing): Release, rules tick 0.81 -> 0.033 ms on average, worst 10 -> 2.9 ms; Debug,
  10.5 -> 0.17 ms on average, worst 71 -> 11 ms; Debug frames 125 -> 1541 fps (draw 7.4 -> 0.6 ms).

### a campaign and four new monsters
**For a player:** the game is a campaign now: THE OUTPOST, then the ORBITAL STATION (corridors, a reactor room with a
lava pit and catwalks, a cargo bay, a window on space). Each level has its monsters placed and an exit pad, a
glowing teleporter: stepping on it scores a bonus and starts the next level; after the last the campaign is won. Four
monsters join the zombie: the STALKER (pale and quick, leaps at the player), the SPITTER (squat, keeps its distance
and spits acid in an arc), the BRUTE (huge and armoured, charges and throws the player back) and the DRONE (flies,
strafes and fires bolts). Their shots can be seen coming and dodged. The HUD shows the level and the monsters left;
each monster and shot has its own synth sound, and the shotgun its own boom.

**For a developer:**
- `game/campaign.c`: the levels' table, building a level, placing its monsters (`THING_MONSTER` with a kind), the
  exit (`THING_EXIT`, `exit_radius`, `level_bonus`), the next level (`combat_level_start`), the win. A level with
  no placed monsters (the hangar of the tests) keeps the one-zombie loop.
- `game/monster.c`, `monster_kinds.c`, `monster_drone.c`: `MonsterKind`, `monster_stats` (the zombie's own numbers or
  the `kind_*` rows), the leap, the shot, the charge (with a push on the player, a stun against a wall) and the
  drone's own flight through the brushes. `game/projectile.c`: acid (falls) and bolts, traced through the brushes and
  against the player's box.
- `game/level_station.c`, `level_monster`, `level_exit`; monsters placed in the outpost.
- Drawing: `game/monster_draw.c` (a `MonsterView` per monster, the shots, the exits), `alien_draw.c` (the stalker,
  the spitter), `brute_draw.c`, `drone_draw.c`. Sounds: `game/sfx.def` (12 synth sounds), `game/sound_pick.c`
  (`GAME_SOUND_FOR_EVENT`: the shotgun's boom, a bolt's zap).
- Tests: `test_kinds.c`, `test_campaign.c`, `test_draw.c` (25 in all).

### stage 4, the shotgun and the zombie, on a planet
**For a player:** the game is played on the surface of an alien planet now: an outpost of a hall, a tower, a
walkway, a landing pad with a shuttle, a mesa with antenna masts and a lava fissure with a bridge, under a dusk sky with
a ringed gas giant, mountains on the horizon. The left mouse button fires a shotgun (a spread of pellets, no
ammunition yet). One zombie at a time hunts the player: it finds its way round walls, up stairs and ramps and over
bridges, never into lava, and strikes up close. Health and armour follow Quake's rules (armour takes a share of each
blow); health packs and green and yellow armour lie about and come back after a while. Lava hurts. A player who dies
loses a life and comes back at the start; the game ends when the lives run out. The HUD shows health and armour, a red
flash when hurt and YOU DIED. The space-station hangar stays behind the title screen.

**For a developer:**
- `game/combat.c`: the fight in the World's tick: the shot (pellet damage added up per monster, as Quake's shotgun
  does), the monsters' blows, lava, pickups, dying and respawning (`death_time`, `respawn_protection`), one zombie
  at a time (`zombie_return_time`, `zombie_spawn_distance`).
- `game/vitals.c` (Quake's armour shares and the better-armour rule, lava every `lava_interval`), `game/shotgun.c`
  (pellets spread evenly over a cone, traced through the brushes and against monster boxes, the nearest wins),
  `game/pickup.c`.
- `game/nav.c` (an engine candidate): a walking map built once per level from its brushes: a 0.5 m grid with several
  standing heights per square, links where a step up or a drop is walkable (swept with the body's box), no spot
  touching lava, edges dearer so paths keep off rims; one flow field to the player shared by every monster.
- `game/monster.c`: the zombie walks with `pmove` (the player's body and movement) and a mind: straight at the
  player when the map says the line is safe, else down the flow cutting corners, veering when stuck; attack with a
  wind-up (the blow lands only in reach and in sight), pain, dying, the body cleared away.
- Drawing: `game/shape3d.c` (oriented boxes, tapers, prisms, streaks in the 3D pass), `game/zombie_draw.c` (a
  dead-looking humanoid posed by state), `game/viewmodel.c` (the shotgun in view with bob, kick, muzzle flash and its
  light), `game/actor_draw.c` (pickups, effects, tracers), `game/effects.c` (sparks, puffs, blood, embers). The HUD
  in `game/world_draw.c`.
- `game/level_outpost.c`: the new level (343 brushes, 34 lights, about 5,700 triangles); new materials sand, hull and
  glass; `LevelLook` (each level's fog, light, sun and sky) and an atmosphere sky in `depth3d.frag`
  (`Depth3Scene.sky`, `sky_zenith`); levels list their THINGS (monster spawn points, pickups) and the bot's ROUTE.
- `scene3d_draw` takes a callback for more in the same pass. Events: `hurt`, `pickup`, `monster_pain`,
  `monster_swing` (the engine's synth sounds stand in). The demo bot shoots what it sees within 16 m.
- New tests: `tests/test_combat.c`, `tests/test_monster.c`, `tests/test_level.c`; drawing tests in
  `tests/test_fpv.c`.

### stage 3, Quake movement
**For a player:** the view walks now. W A S D run with Quake's ground acceleration and friction, Space jumps and Ctrl
crouches (a shorter body, standing up only where there is room). The player steps up stairs, slides along walls and
slopes, and keeps control in the air: hopping while strafing and turning with the mouse gains speed (strafe-jumping).
Holding JUMP hops again on landing. The hangar's great window has an invisible pane, so no one walks out into space;
falling 60 m below the start puts the player back at the start. The HUD reads STAGE 3: MOVEMENT, shows the horizontal
speed and LAVA while touching it (no damage yet: stage 4). HOW TO PLAY explains jumping, hopping and strafe-jumping.

**For a developer:**
- `game/brush3d/` (an engine candidate): box traces through brushes (`brush3_trace_begin`, `_clip`, `_finish`,
  `_may_touch`; `Trace3` with fraction, end, normal, hit, start_solid, all_solid). Quake's clip-brush method: each
  plane pushed out by dot(|normal|, half size), the box's own six planes always tested as bevels, stopping
  `BRUSH3_TRACE_EPSILON` (1/256 m) short. No edge bevels yet (TECH_DEBT.md).
- `game/level.c`: `level_trace` (every brush, a bounding-box test first), `level_box_fits`,
  `level_box_touches_lava`; a material `MAT_CLIP` (invisible and solid; `MaterialDef.invisible`) for the window's
  pane. `Level.spawn` is now the feet.
- `game/pmove.c` (new, with the `Player`): Quake's movement: friction with a stop speed, ground and QuakeWorld-style
  air acceleration (a 0.94 m/s cap), gravity, jumps (no friction on the tick a jump goes off), Quake III's slide move
  (4 bumps, 5 planes), step-up keeping the move that went further, pressing back down after a step down, a ground
  check up to `max_slope_degrees`, crouching, the eye height easing after steps and crouches, touching lava.
- New tuning: "The player's body" (`player_half_width`, `player_height`, `crouch_height`, `eye_height`,
  `crouch_eye_height`, `eye_ease_speed`) and "Moving (Quake's movement)" (`move_speed` to `fall_reset_depth`):
  Quake's numbers at 32 of its units to the metre.
- The free flight is a Debug-only NOCLIP cheat on F2 (`GAME_DEV_KEYS`, `GAME_DEV_HELP`, `world_cheat_set_noclip`);
  it marks the run as cheated.
- The demo bot walks a tour on foot: the bridge over the lava pit, the stairs to the gallery, the ramp to the deck and
  off the deck's edge, turning with the mouse and hopping on some legs.
- New tests, `tests/test_move.c` (`neon_fpv.move`): the traces, and the movement (friction, walls and sliding, jump
  height, the hangar's stairs and ramp, crouching, strafe-jumping gaining over 30% past running speed while plain
  hopping does not, lava, falling out, NOCLIP, the bot's tour). 19 tests in all.

## 0.1.0 (2026-11-29, alpha): the first Linux release
**For a player:** the stage 1 hangar as a ready-made Linux build (`neon-fpv-0.1.0-linux-x86_64.tar.gz`): fly through it
with the mouse and W A S D. No shooting, enemies or walking yet.

The title screens show the hangar itself, drawn live behind the menus by a camera gliding down the hall towards the
window, with steel-blue dust and lava embers in the air. (The logo and menus keep the engine's magenta and cyan for now:
ENGINE_CANDIDATES.md.)

**For a developer:** `game/scene3d.c` owns the one 3D pass and the scene's light (the game and the title backdrop
share it); `game/backdrop.c` draws the title's hangar (new tuning: `title_cam_period`, `title_cam_sway`,
`title_scene_dim`). The README has its first clips and stills (`docs/media/shots.cfg`: the bot's tour of the
hangar, the title and controls screens); `build-*/` folders are ignored by git. Published by the release workflow for
the tag `v0.1.0-alpha`.

## Earlier versions (not released)

### 0.0.2 (2026-11-29): stage 1, the depth renderer
**For a player:** the template is gone. A first-person view flies through a test level, a hangar on a space station
(stairs to a gallery, a ramp, a lava pit with a bridge, columns, crates, a great window on space and a planet), drawn
as solid lit faces: the mouse looks round, W A S D move, Space and Ctrl fly up and down.

**For a developer:**
- `game/depth3d/` (an engine candidate): a depth-buffered 3D pass recorded on the frame's command buffer and drawn
  into the engine's HDR scene; reversed infinite depth, 4x MSAA, per-pixel lighting, fog and surface patterns
  (`game/shaders/depth3d.vert`, `.frag`, compiled by `game.cmake`).
- `game/brush3d/` (an engine candidate): convex brushes of planes, their faces by clipping.
- `game/level*.c`: materials, level-building helpers (box, ramp, stairs, prism, light) and the hangar.
- Needs Neon Kit 0.26: the game's shaders are listed in `NEON_GAME_SHADERS`, and the 3D pass's GPU objects are
  released at shutdown through `GAME_GPU_SHUTDOWN` (`fpv_gpu_shutdown`), so an ASan run exits clean.
- The game's own controls (`game/actions.def`) with mouse-look (`GAME_MOUSE_LOOK`); new tuning numbers for the
  camera, flight, fog and crosshair; the template's pods, shots and waves removed; new tests.

### 0.0.1 (2026-11-29): the groundwork
**For a player:** nothing to play yet beyond the engine's template: a ship at the bottom of the screen and waves of
pods, with the engine's menus, settings, high scores and achievements.

**For a developer:**
- A repository in the layout of the games on Neon Kit: `CMakeLists.txt` (finds the engine at `../neon-kit` or
  `-DNEON_KIT_DIR=`), `game.cmake` (id `neon_fpv`, needs Neon Kit 0.25.1), `game/`, `data/`, `tests/`,
  `docs/media/shots.cfg` with a made-up profile, the release workflow, the licence and the documents.
- The code is a copy of the engine's `sample/` folder, renamed (save folder `neonfpv/neon-fpv`, test `neon_fpv.fpv`).
  It is replaced once the design is agreed.
