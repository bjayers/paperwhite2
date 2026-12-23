#include "types.h"
#include "battle/btl_result.h"
#include "constants/arc.h"
#include "constants/directions.h"
#include "constants/flags.h"
#include "constants/pokemon.h"
#include "constants/sound.h"
#include "field/enc_pokeset.h"
#include "field/event_wild_battle.h"
#include "field/field.h"
#include "field/field_acmd.h"
#include "field/field_actor.h"
#include "field/field_actor_drawdata.h"
#include "field/field_effect.h"
#include "field/field_g3d_mapper.h"
#include "field/field_internal.h"
#include "field/field_map.h"
#include "field/field_map_chunk.h"
#include "field/field_player.h"
#include "field/field_script.h"
#include "field/field_script_event.h"
#include "field/player_state.h"
#include "gfl/arc.h"
#include "gfl/billboard_actor.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/random.h"
#include "gfl/sound.h"
#include "nitro/fx.h"
#include "nitro/mi.h"
#include "paperwhite2/actor_palettes.h"
#include "paperwhite2/billboard_cuts.h"
#include "paperwhite2/encounters.h"
#include "paperwhite2/following.h"
#include "paperwhite2/following_effects.h"
#include "paperwhite2/following_field.h"
#include "paperwhite2/interact.h"
#include "paperwhite2/interact_actions.h"
#include "paperwhite2/wanderers.h"
#include "pml/poke_party.h"
#include "save/encounter.h"
#include "save/event_work.h"
#include "save/save_control.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"
#include "system/season.h"

// Paper White 2: the wanderers (paperwhite2/wanderers.h; docs/paperwhite2/plugins.md, Wanderers;
// docs/paperwhite2/encounters.md, "Wanderers: kept, and the route's population";
// docs/paperwhite2/design/overworld-editor.md, Overworld encounters). A zone's population lives in main's store, spread
// over the area round the player: a sweep of the area's tiles, a row a frame, counts its grass and picks a tile in each
// band of rows, and at its end the wanderers the area wants (by its grass, a few a screen) are placed there, the
// Pokémon a step in that grass would bring (EventWildBattleCall_PickWanderer). Those far from the screen are data only
// and stand still; those near it are drawn with their follower sprite, shiny or of their gender as rolled, made as they
// come near and forgotten as they leave (their data kept), and held back as data while the view is full (WANDERERS_MAX
// of them drawn near it, or WANDERER_CROWD sprites in it). One placed in view rises out of its grass (or appears in a
// dust cloud where its tile has none); it wanders tile to tile in grass of the same kind with pauses, and sinks back
// after its time, or goes unseen when its time is up off the screen. In deep sand it stands sunk in and leaves tracks,
// and in sand or snow footprints. A drawn wanderer is solid: an actor's step onto its tile, or the one it walks to, is
// blocked (PaperWhite2_WanderersCheckGridCollision), and the player's touches it, as one stepping into the player does.
// A touch, once the player is free, faces the two to each other, plays its cry and starts the single battle with it.
// The field's going (a menu, the Bag, a battle) forgets their billboards; the next field draws them again where they
// were. Only a zone change starts a new population (through a seam, in the same field, those on the screen leave in
// their ways, Wanderers_Depart; the others go unseen); after its battle one that was beaten or caught (or fled) is
// gone, and one the player ran from goes as soon as the field is back, in view. Each comes and goes in its species'
// ways (encounters.h's ENCOUNTERS_LEAVES_* and ENCOUNTERS_ARRIVES_*, one picked at random each time): it rises out of
// its grass, swoops in from above to land, or appears in a sparkle; and it runs off along a path off the screen (or
// into a tree near it, which tools/paperwhite2/tree_tiles.py finds in the map's chunks), a little faster than the
// bicycle (walls, water, NPCs and ledges keep it, as an actor's step; a heavy one lumbers a tile or two), flies up and
// away from the player with its shadow under it, vanishes in a sparkle, or sinks, all quickly. None spawns or steps
// within WANDERER_NPC_CLEAR tiles of an NPC. Rarely a passive one is friendly: it doesn't keep away, a music note pops
// over it now and then, and a touch (or A in front of it) opens the interaction menu, global script
// SCRID_WANDERER_FRIENDLY with its Pokémon, instead of the battle; the script says how the meeting ends. A in front of
// any other but a shiny one meets it the same way, or it attacks, or it runs off (a roll); and a
// shy one, a passive one of its area's common tier, may run off as the player comes near

// The field's frames a second
#define WANDERER_FRAMES_A_SECOND 30
// How long one takes to rise and to sink, and how deep it starts, in units
#define WANDERER_RISE_FRAMES 12
#define WANDERER_RISE_DEPTH FX32_CONST(20)
// A tile's walk, and a pause between steps (from MIN, up to MIN + SPAN)
#define WANDERER_WALK_FRAMES 12
#define WANDERER_PAUSE_MIN 20
#define WANDERER_PAUSE_SPAN 60
// An aggressive one's: how near the player it notices it, in tiles (and goes toward it), its tile's walk and its pauses
// (from MIN, up to MIN + SPAN); and how near the player a passive one keeps away from it
#define WANDERER_NOTICE 5
#define WANDERER_FAST_WALK_FRAMES 8
#define WANDERER_FAST_PAUSE_MIN 6
#define WANDERER_FAST_PAUSE_SPAN 14
#define WANDERER_FLEE 4
// Its time out, from 20 to 40 seconds
#define WANDERER_LIFE_MIN (20 * WANDERER_FRAMES_A_SECOND)
#define WANDERER_LIFE_SPAN (20 * WANDERER_FRAMES_A_SECOND)
// How long after one rises in view the next may (from MIN, up to MIN + SPAN), and the first after the field opens
#define WANDERER_SPAWN_MIN (2 * WANDERER_FRAMES_A_SECOND)
#define WANDERER_SPAWN_SPAN (2 * WANDERER_FRAMES_A_SECOND)
#define WANDERER_SPAWN_FIRST (2 * WANDERER_FRAMES_A_SECOND)
// Where one is in view (Wanderers_ViewAt): by where the field camera shows its tile's ground on the screen, its feet
// there; on the screen where its sprite would show (WANDERER_SPRITE_SIDE each side of its feet and
// WANDERER_SPRITE_HEIGHT above them), drawn as it comes within WANDERER_SHOW_MARGIN pixels of that and forgotten as it
// goes past WANDERER_HIDE_MARGIN, so that one is drawn before it scrolls into view and isn't made and forgotten again
// at an edge. The camera is tilted, so ground below the player's shows farther up the screen (from the street over
// Virbank City's canals, water 14 tiles north is on it): a box of tiles round the player can't say where. Only those
// within WANDERER_VIEW_TILES of the player are looked at, and without the camera the screen is the tiles round the
// player, WANDERER_SCREEN_X by WANDERER_SCREEN_Z each way, drawn within WANDERER_SHOW_X by WANDERER_SHOW_Z and
// forgotten past WANDERER_HIDE_X by WANDERER_HIDE_Z
#define WANDERER_SCREEN_WIDTH 256
#define WANDERER_SCREEN_HEIGHT 192
#define WANDERER_SPRITE_SIDE 16
#define WANDERER_SPRITE_HEIGHT 32
#define WANDERER_SHOW_MARGIN 32
#define WANDERER_HIDE_MARGIN 64
#define WANDERER_VIEW_TILES 20
#define WANDERER_SCREEN_X 8
#define WANDERER_SCREEN_Z 6
#define WANDERER_SHOW_X (WANDERER_SCREEN_X + 2)
#define WANDERER_SHOW_Z (WANDERER_SCREEN_Z + 2)
#define WANDERER_HIDE_X (WANDERER_SHOW_X + 2)
#define WANDERER_HIDE_Z (WANDERER_SHOW_Z + 2)
// The area of the population: the tiles round the player, out to this many each way (where the map is loaded and of
// the player's zone), swept a row a frame, or WANDERER_SWEEP_ROWS_FILL a frame while the population is being placed
#define WANDERER_AREA 24
#define WANDERER_AREA_ROWS (2 * WANDERER_AREA + 1)
#define WANDERER_SWEEP_ROWS 1
#define WANDERER_SWEEP_ROWS_FILL 4
// How many sweeps after a population's start go at WANDERER_SWEEP_ROWS_FILL rows a frame
#define WANDERER_FILL_SWEEPS 3
// The sweep's bands of rows, a tile picked in each: up to this many placed at a sweep's end
#define WANDERER_SWEEP_BANDS 7
#define WANDERER_BAND_ROWS ((WANDERER_AREA_ROWS + WANDERER_SWEEP_BANDS - 1) / WANDERER_SWEEP_BANDS)
// How many wanderers an area wants: one for each this many grass tiles in it (at least one where it has any)
#define WANDERER_TILES_EACH 16
// Where one spawns: a grass tile not within WANDERER_SPAWN_NEAR of the player, those ahead of the player (the way it
// faces) WANDERER_SPAWN_AHEAD times as likely
#define WANDERER_SPAWN_NEAR 3
#define WANDERER_SPAWN_AHEAD 3
// And spread out: never within WANDERER_SPREAD_MIN - 1 tiles of another wanderer (by tiles, the larger axis), more
// likely the farther from the nearest one (from WANDERER_SPREAD_FAR twice, from WANDERER_SPREAD_FARTHER four times),
// and never where a screen's tiles round it already hold WANDERERS_MAX
#define WANDERER_SPREAD_MIN 5
#define WANDERER_SPREAD_FAR 8
#define WANDERER_SPREAD_FARTHER 11
// The most sprites in view with a wanderer among them (the field's billboards there: the player, the follower, the NPCs
// and the ambients, and the wanderers drawn): while the others in view are this many, or WANDERERS_MAX wanderers are
// drawn near it, none rises in view and none is drawn as it comes near (it waits as data until there's room)
#define WANDERER_CROWD 8
// A tile's width in a position's units
#define WANDERER_TILE_UNITS FX32_CONST(16)
// The most a step's ground may rise or drop, in units
#define WANDERER_STEP_HEIGHT FX32_CONST(8)
// How long a touch waits before the battle (as long as its "!" takes: FldeffEmotionBubble_StepAnimation's hop and 30
// frames), and how long a waiting touch is kept while the player isn't free
#define WANDERER_TOUCH_FRAMES 36
#define WANDERER_TOUCH_KEEP 60
// How long a sprite may take to load before it's given up
#define WANDERER_LOAD_FRAMES (5 * WANDERER_FRAMES_A_SECOND)
// How near an NPC one may be (any actor but the player and the follower): none spawns, or steps, within this many
// tiles of one (by the larger axis), so that they don't crowd the shopkeepers and the trainers
#define WANDERER_NPC_CLEAR 2
// A run away (ENCOUNTERS_LEAVES_RUN): its speed in WANDERER_RUN_UNIT parts of a tile a frame, by how the player moves
// (its pace, WANDERER_PACE_*, Wanderers_PlayerPace: a walk takes 8 frames a tile, a run or a surf 4, the bicycle 2) and
// its species' flee speed (ENCOUNTERS_FLEE_*): one of normal speed runs a fifth faster than the player (a tile in 6.67,
// 3.33 or 1.67 frames), a fast one half as fast again (5.45, 2.73, 1.33), so that it keeps just ahead of the player
// rather than darting off the screen. Its pace is the player's as it starts (a walk's where the player stands) and
// follows the player's steps after, so that it keeps ahead of one who starts to run or rides. A slow one lumbers (6
// frames a tile) a tile or two (WANDERER_SLOW_TILES at most) whatever the player does, then sinks. Its path's goal is
// past the screen's tiles round the player and WANDERER_RUN_PAST more, and it's gone once it's off the screen
// (Wanderers_ViewAt)
#define WANDERER_RUN_UNIT 60
#define WANDERER_RUN_SPEED_SLOW 10
#define WANDERER_SLOW_TILES 2
#define WANDERER_RUN_PAST 1
enum {
    WANDERER_PACE_WALK,
    WANDERER_PACE_RUN,
    WANDERER_PACE_BIKE,
    WANDERER_PACE_COUNT,
};
// A run's path (Wanderers_Search), found once as it starts: toward a goal off the screen straight away from the player,
// over at most WANDERER_SEARCH_NODES tiles (those it can't enter among them), as many expanded a frame as
// WANDERER_SEARCH_QUERIES terrain queries allow (about a row of the sweep's, which waits meanwhile) and
// WANDERER_SEARCH_MAX in all, and at most WANDERER_FLEE_STEPS long; a step nearer the player costs
// WANDERER_SEARCH_NEARER steps more, so that it's taken only where walls leave no other way. One with no path, still
// running WANDERER_FLEE_FRAMES after its longest path would take at the pace it started at, or that the player comes
// after and catches up with (within WANDERER_FLEE_CAUGHT tiles, once it has run WANDERER_FLEE_GRACE) leaves where it
// is; tiles left of WANDERER_RUN_SEARCHING mean its path isn't found yet
#define WANDERER_SEARCH_NODES 160
#define WANDERER_SEARCH_QUERIES 40
#define WANDERER_SEARCH_MAX 112
#define WANDERER_SEARCH_NEARER 6
#define WANDERER_FLEE_STEPS 20
#define WANDERER_FLEE_FRAMES (3 * WANDERER_FRAMES_A_SECOND)
#define WANDERER_FLEE_CAUGHT 2
#define WANDERER_FLEE_GRACE 3
#define WANDERER_RUN_SEARCHING 0xff
// A run may end in a tree instead (Wanderers_PickTree): a tree tile (tools/paperwhite2/tree_tiles.py's member, the last
// of the map models' archive) at most WANDERER_TREE_STEPS from it to the tile beside it, no nearer the player than it
// started and at least WANDERER_TREE_CLEAR tiles from the player. It's taken by chance, the nearest such tree's
// WANDERER_TREE_CHANCE percent a step to it less WANDERER_TREE_CHANCE_FALL for each step more, so that one with a tree
// at hand mostly takes it and one farther off mostly runs on; its search then heads for that tree (giving it up for
// the screen's edge after WANDERER_TREE_GIVE_UP tiles expanded), and it dashes from the tile beside it onto the tree's
// tile and up to WANDERER_TREE_DEPTH tiles in (the blocked tiles of the wood behind, at the tree's height, that the
// tree member doesn't mark: it marks a wood's edge), as the user's NPCs that run into the trees do, and is gone, with
// the rustle. The bitmaps of the 2 by 2 chunks round the player are kept (WANDERER_TREE_CHUNKS of WANDERER_CHUNK_TILES
// rows), one loaded a frame as the player moves, each with its chunk's reachable water (the same member's, read the
// frame after): the water one appears on (Wanderers_IsReachableWater). The member is read through one handle kept for
// the field, and none of it while the field's own chunks load (the player crossed into a chunk), nor in the frame the
// player's chunks change, which the field's load of them may start in
#define WANDERER_TREE_STEPS 5
#define WANDERER_TREE_CLEAR 3
#define WANDERER_TREE_CHANCE 85
#define WANDERER_TREE_CHANCE_FALL 15
#define WANDERER_TREE_GIVE_UP 40
#define WANDERER_TREE_DEPTH 2
#define WANDERER_TREE_CHUNKS 4
#define WANDERER_CHUNK_TILES 32
#define WANDERER_TREE_MAGIC 0x33545750
#define WANDERER_TREE_NONE 0xffff
// A model's entries in the member: its trees' bitmap, its reachable water's and its spawn tiles'
#define WANDERER_TREE_ENTRIES 3
// The sweep's spawn tiles (the member's third bitmaps): the tiles of any collision layer with encounters that aren't
// water, and the reachable water. Every tile the sweep counts is one, so it passes the others over without reading
// their terrain. The bitmaps of the 3 by 3 chunks round the player are kept (the sweep's area reaches into them), one
// loaded a frame when the trees are; a model with none (no collision in the working tree) has every tile looked at, as
// has a tile of a chunk not kept, and any while the field's chunks are in layers over each other
#define WANDERER_SPAWN_CHUNKS 9
#define WANDERER_SPAWN_ALL 0xffffffff
enum {
    WANDERER_TREES_UNREAD,
    WANDERER_TREES_READ,
    WANDERER_TREES_ABSENT,
};
// The ways of going play faster than the ways of coming, so that one going doesn't linger: a sink's frames (a rise's
// are WANDERER_RISE_FRAMES), a vanish's, and how much faster a dust cloud plays as one goes
#define WANDERER_SINK_FRAMES 6
#define WANDERER_VANISH_FRAMES 10
#define WANDERER_CLOUD_SPEED FX32_CONST(2)
// A flight away (ENCOUNTERS_LEAVES_FLY) and a landing (ENCOUNTERS_ARRIVES_LAND): their frames, and how far from its
// tile (in tiles) and how high it is (in units) at the flight's end and the landing's start; a flight heads away from
// the player on the screen (Wanderers_FlyHeading), turned by up to WANDERER_FLY_SPREAD degrees either way, or off to
// the side and WANDERER_FLY_SIDE to WANDERER_FLY_SIDE + WANDERER_FLY_SPREAD degrees north of it, and a landing comes
// from up to WANDERER_LAND_SPREAD degrees either side of north; both into the distance, never toward the camera, so
// that they read as flying up and down
#define WANDERER_FLY_FRAMES 22
#define WANDERER_LAND_FRAMES 30
#define WANDERER_FLY_TILES 8
#define WANDERER_FLY_HEIGHT FX32_CONST(16 * 6)
#define WANDERER_FLY_SPREAD 30
#define WANDERER_FLY_SIDE 15
#define WANDERER_LAND_SPREAD 60
// A flight's or a landing's path kept clear of the terrain (Wanderers_PickFlight; the user saw fliers pass through
// Virbank's walkways, a layer of ground over its canals): its path sampled about every WANDERER_FLY_SAMPLE_UNITS along
// its reach (under a tile apart, so that no walkway is stepped over), where every layer of ground (a bridge's too) that
// is more than WANDERER_FLY_STEP_UP over its own tile's must be at least WANDERER_FLY_CLEARANCE under its feet, unless
// it's WANDERER_FLY_BODY or more over them (over its head, as a bridge high above); a tree's tile (Wanderers_IsTree)
// stands WANDERER_FLY_TREE_TOP over its ground. Where its heading isn't clear, the ones WANDERER_FLY_TURN degrees round
// it either way are tried (up to WANDERER_FLY_TURNS each way, none toward the camera), then the same at
// WANDERER_FLY_SHORT_TILES (a steeper path), then straight up or down; one with none clear comes or goes in a sparkle
// instead
#define WANDERER_FLY_SAMPLE_UNITS FX32_CONST(12)
#define WANDERER_FLY_STEP_UP FX32_CONST(4)
#define WANDERER_FLY_CLEARANCE FX32_CONST(8)
#define WANDERER_FLY_BODY FX32_CONST(40)
#define WANDERER_FLY_TREE_TOP FX32_CONST(32)
#define WANDERER_FLY_TURN 30
#define WANDERER_FLY_TURNS 3
#define WANDERER_FLY_SHORT_TILES 4
// The shadow under one flying or landing, as an actor's (FldeffShadow_Init and _Draw): its lift over the ground, its
// alpha and its polygon ID
#define WANDERER_SHADOW_LIFT FX32_ONE
#define WANDERER_SHADOW_ALPHA 19
#define WANDERER_SHADOW_POLYGON_ID 2
// One on water (a surf tile, its encounter type ENCTYPE_SURF): the share of its sprite's drawn rows the water cuts off
// its bottom by default (each facing's face's; its species' water_cut sets pixels instead), with the empty rows under
// them (its billboard drawn cut, paperwhite2/billboard_cuts.h), so that it sits part in the water, and the share of the
// frame cut where its rows can't be read; the look round it while it's in the
// water (sWaterLook), centred on where it's cut: the rippling water's phenomenon (its shared model, scaled) played over
// and over and moved with it every frame, WANDERER_WATER_RING_DROP lower (the model stands a little above its place, so
// that at the waterline its back half would cover the sprite), the shallow water's ripple (scaled) every
// WANDERER_PUDDLE_EVERY frames, the actors' shadow on the water, or none; and the share of water tiles that count for
// the area's density (one in WANDERER_WATER_TILES_EACH, against each grass tile)
#define WANDERER_WATER_CUT FX32_CONST(0.4)
#define WANDERER_WATER_CUT_FRAME FX32_CONST(0.3)
#define WANDERER_WATER_RIPPLE_SCALE FX32_CONST(1.25)
#define WANDERER_WATER_RING_DROP FX32_CONST(3)
#define WANDERER_WATER_PUDDLE_SCALE FX32_CONST(2)
#define WANDERER_PUDDLE_EVERY 20
#define WANDERER_WATER_TILES_EACH 4
// The ring's own art (tools/paperwhite2/wanderer_ripple.py): a copy of the rippling water's model, indoors and
// outdoors, the encounter archive's members before its last (the encounter data's), loaded once a field the first
// time a ring is made (the field's own model where it can't be)
#define WANDERER_RING_MEMBERS_FROM_END 3
enum {
    WANDERER_RING_UNREAD,
    WANDERER_RING_READ,
    WANDERER_RING_ABSENT,
};
// One on water that floats over its grass (its species' grass setting, as a flier's) isn't in the water: it hovers
// this high over it, uncut, the actors' shadow on the water under it whatever sWaterLook is, and comes and goes in its
// ways as on land
#define WANDERER_WATER_HOVER FX32_CONST(4)
enum {
    WANDERER_WATER_RIPPLES,
    WANDERER_WATER_PUDDLE,
    WANDERER_WATER_SHADOW,
    WANDERER_WATER_NONE,
};
// A teleport (ENCOUNTERS_LEAVES_TELEPORT, ENCOUNTERS_ARRIVES_APPEAR): its frames, in a sparkle, blinking this many
// frames shown and as many hidden
#define WANDERER_TELEPORT_FRAMES 18
#define WANDERER_TELEPORT_BLINK 2
// A friendly one: the chance in 100 that a passive one is (the user's design, 2026-12-21), the mood its first meeting
// starts at (the interaction's friendly, so that Pet is welcome; res/paperwhite2/interact/interact.json's scale), its
// longer time out, and its music note every few seconds while it stands, held still while the note shows
#define WANDERER_FRIENDLY_PERCENT 1
#define WANDERER_FRIENDLY_MOOD (INTERACT_MOOD_FRIENDLY - INTERACT_VALUE_ZERO)
#define WANDERER_FRIENDLY_LIFE_MORE (20 * WANDERER_FRAMES_A_SECOND)
#define WANDERER_NOTE_EVERY (4 * WANDERER_FRAMES_A_SECOND)
#define WANDERER_NOTE_HOLD 40
// The note's place over its head: WANDERER_NOTE_GAP pixels over the top of its sprite as drawn (its facing's face's
// first drawn row, less what the water cuts off or the sand sinks), where the bubble's bottom stands
// WANDERER_NOTE_BOTTOM pixels over the sprite's bottom at an actor's height (measured in py-desmume, 2026-12-22)
#define WANDERER_NOTE_GAP 3
#define WANDERER_NOTE_BOTTOM 33
// A at one that isn't friendly (the user's design, 2026-12-22): any one but a shiny one, passive or aggressive, is met
// (the interaction menu, as a friendly one is), attacks (its battle, a "!" over it) or runs off at once in its way of
// going, by these shares, an aggressive one's (ENCOUNTERS_WANDERS_AGGRESSIVE) by its own, which mostly attacks; a shiny
// one always attacks. Its first meeting starts its mood below a friendly one's (2), so
// Pet is wary and B lets it run off until a berry it likes wins it over: neutral (0) for a common one, a step lower
// for an uncommon one and another for a rarer one, a step lower again for an aggressive one, but never below
// WANDERER_MET_MOOD_LEAST (-2; at -3 it's upset, and attacks or runs off at Pet). A rustling spot's or an outbreak's
// (no tier) counts as common
#define WANDERER_MEET_SHARE 60
#define WANDERER_MEET_ATTACK_SHARE 30
#define WANDERER_MEET_RUN_SHARE 10
#define WANDERER_MEET_AGGRESSIVE_SHARE 20
#define WANDERER_MEET_AGGRESSIVE_ATTACK_SHARE 70
#define WANDERER_MEET_AGGRESSIVE_RUN_SHARE 10
#define WANDERER_MET_MOOD 0
#define WANDERER_MET_MOOD_STEP 1
#define WANDERER_MET_MOOD_LEAST (-2)
// A shy one (a passive one of its area's common tier, neither shiny, friendly nor met): the chance in 100 that it runs
// off in its way of going as the player comes within WANDERER_SHY_TILES of it (by the larger axis), rolled once each
// time the player comes that near
#define WANDERER_SHY_PERCENT 5
#define WANDERER_SHY_TILES 2
// The meeting's script's work: the wanderer's species, level, actor ID, form, shininess (1 for a shiny one), ability
// (2 either of its two, 3 its hidden one) and sex (0 male, 1 female, 2 none), as the gift routine (global 10256)
// takes them
#define WANDERER_WORK_SPECIES 0x8020
#define WANDERER_WORK_LEVEL 0x8021
#define WANDERER_WORK_ACTOR 0x8022
#define WANDERER_WORK_FORM 0x8023
#define WANDERER_WORK_SHINY 0x8024
#define WANDERER_WORK_ABILITY 0x8025
#define WANDERER_WORK_GENDER 0x8026
// And whether it's a friendly one (1) or one met with A (0), for its greeting
#define WANDERER_WORK_FRIENDLY 0x8028
// And its PID's low and high halves, which it joins with (the interaction command's JOIN)
#define WANDERER_WORK_PID_LOW 0x8029
#define WANDERER_WORK_PID_HIGH 0x802a
#define WANDERER_ABILITY_EITHER 2
#define WANDERER_ABILITY_HIDDEN 3
// A person's billboard animations, past which a sprite has one a direction (as paperwhite2_ambients.c)
#define WANDERER_ANIM_PERSON 12
// A cry's pan: the middle
#define WANDERER_CRY_PAN 64
// The rustle's sound as one rises out of its grass or sinks into it
#define WANDERER_RUSTLE_SE SEQ_SE_FLD_70
// A tile's flag of the grass an actor stands in (ActorTerrainEffect_GrassStill's)
#define WANDERER_TILE_FLAG_GRASS 0x20
// A tile's flag of the ground that takes footprints (ActorTerrainEffect_Footmark's)
#define WANDERER_TILE_FLAG_FOOTMARK 0x08
// How far one sinks into deep sand, as an actor does (ActorTerrainEffect_DeepSand)
#define WANDERER_DEEP_SAND_SINK FX32_CONST(7)
// One that appears where there's no grass does in a dust cloud (the rustling spots', ENCOUNT_EFFECT_DUST_CLOUD, played
// once and silent: the rustling spots' sound is the sign of a real one), shown as the cloud is cut off after a second.
// One that goes from ground that takes marks (sand, snow) sinks into it in the landing puff; from other ground (a
// cave's floor) in a whole dust cloud, gone a third of the way in, while the dust covers it
#define WANDERER_CLOUD_FRAMES WANDERER_FRAMES_A_SECOND
#define WANDERER_CLOUD_COVERED 3
// Where the field has no dust cloud, the landing puff, and how many frames into it
#define WANDERER_PUFF_HIDE 4
// A model's footprint type whose marks are tracks (FieldActorConfig's footprintType)
#define WANDERER_FOOTPRINT_TRACKS 2
// A shiny one's sparkle (the Join Avenue's, FLDEFF_FES_SPARKLE): as it rises, and again every few seconds while it's
// out, a little over its feet
#define WANDERER_SPARKLE_FRAMES 15
#define WANDERER_SPARKLE_EVERY (5 * WANDERER_FRAMES_A_SECOND)
#define WANDERER_SPARKLE_LIFT FX32_CONST(3)

// A band's picked tile
typedef struct {
    u32 total;
    s16 x;
    s16 z;
    fx32 y;
    u8 encType;
    u8 inView;
} WandererPick;

// A tile of a run's path search: where it is from the runner's tile, the tile it was reached from (WANDERER_NODE_NONE
// for the first), its steps from the first and their cost (WANDERER_SEARCH_NEARER more for each nearer the player),
// whether it's open, expanded or one it can't enter (WANDERER_NODE_*, kept so that it isn't queried again), and its
// ground in sixteenths of a unit
typedef struct {
    s8 dx;
    s8 dz;
    u8 parent;
    u8 steps;
    u8 cost;
    u8 closed;
    s16 y;
} WandererNode;

#define WANDERER_NODE_NONE 0xff
#define WANDERER_NODE_OPEN 0
#define WANDERER_NODE_CLOSED 1
#define WANDERER_NODE_BLOCKED 2
// A node's ground kept in sixteenths of a unit (an fx32 shifted down)
#define WANDERER_NODE_Y_SHIFT 8

// Where one is from the view (Wanderers_ViewAt): on the screen, near enough to be drawn, near enough for a drawn one to
// be kept, or out
enum {
    WANDERER_VIEW_SCREEN,
    WANDERER_VIEW_SHOW,
    WANDERER_VIEW_KEEP,
    WANDERER_VIEW_OUT,
};

// A point's clip coordinates (Wanderers_ViewAt): x and y, its w (where the screen's edges are), and a pixel's width and
// height there
typedef struct {
    fx32 x;
    fx32 y;
    fx32 w;
    fx32 pixelX;
    fx32 pixelY;
} WandererClip;

// How a touch goes (WandererTouch's kind): its battle, its meeting (the interaction menu's script), or it runs off
// (A's roll, Wanderers_CheckTalk)
enum {
    WANDERER_TOUCH_BATTLE,
    WANDERER_TOUCH_MEET,
    WANDERER_TOUCH_RUN,
};

// A run's path search's state (Wanderers_Search)
enum {
    WANDERER_SEARCH_ON,
    WANDERER_SEARCH_FOUND,
    WANDERER_SEARCH_FAILED,
};

// What goes with the field: its billboard system and the field, the touch, the shiny ones' sparkles and the sweep
typedef struct {
    // The billboard system the billboards were made in: another one means the field was made again
    BillboardActorSys *sys;
    Field *field;
    // Frames until one may rise in view
    u16 spawnTimer;
    // Whether the field camera was read this frame (Wanderers_ReadView), and the player's position then
    u8 hasCamera;
    VecFx32 viewFrom;
    // The sprites in view and the wanderers drawn near it this frame (Wanderers_CountView), each one more for each
    // wanderer drawn since they were counted
    u8 crowd;
    u8 near;
    // The wanderer the player touched, or that touched the player (touchedPlayer), how long its touch has waited, and
    // how it goes (WANDERER_TOUCH_*)
    s8 touch;
    u8 touchWait;
    u8 touchedPlayer;
    u8 touchKind;
    // The friendly one being met, and how its meeting ends (INTERACT_WANDERER_*)
    s8 meeting;
    u8 outcome;
    // The shiny ones' sparkles, one an actor slot, made when the first is needed
    FieldEffectTask *sparkles;
    // The shadows' billboard system and material (the effects'), NULL where the field has no shadows; and the
    // follower's actor this frame, NULL for none, which the NPCs' distance leaves out
    BillboardActorSys *shadowSys;
    u32 shadowMaterial;
    FieldActor *follower;
    // The sweep: whether one is on, its middle (the player's tile as it started), its next row, the grass tiles it has
    // counted and the tile picked in each band; how many wanderers the last sweep's area wants, and how many sweeps
    // have ended since the population's start (WANDERER_FILL_SWEEPS at most)
    u8 sweeping;
    u8 sweeps;
    s16 sweepX;
    s16 sweepZ;
    s16 sweepRow;
    u16 sweepGrass;
    u16 target;
    WandererPick picks[WANDERER_SWEEP_BANDS];
    // The sweep's end's spawns, one a frame (Wanderers_SpawnNext): whether they're on, the band they start from, how
    // many of the bands they have taken, and how many of the population are in the area (the target counts against)
    u8 spawning;
    u8 spawnFirst;
    u8 spawnBand;
    u8 spawnCount;
    // A run's path search, for one at a time: its record (WANDERER_NONE for none), the player's tile as it started, its
    // goal, its tiles and how many it has expanded; and each actor slot's path, its ways with the first step last, and
    // its length (0 for a slow one's run, which takes no path)
    s8 search;
    u8 nodeCount;
    u8 expanded;
    s16 searchX;
    s16 searchZ;
    s16 goalX;
    s16 goalZ;
    // The tree it heads for, where it took one (Wanderers_PickTree), and its goal off the screen, for where it gives up
    u8 toTree;
    s16 treeX;
    s16 treeZ;
    s16 edgeX;
    s16 edgeZ;
    WandererNode nodes[WANDERER_SEARCH_NODES];
    u8 paths[WANDERER_ACTORS][WANDERER_FLEE_STEPS];
    u8 pathLen[WANDERER_ACTORS];
    // Each actor slot's run: the player's tile as it started, so that it's caught up with only by a player who came
    // after it; how many of its path's last steps go into a tree (0 for none); and the player's pace it keeps ahead of
    // (WANDERER_PACE_*)
    s16 fleeFromX[WANDERER_ACTORS];
    s16 fleeFromZ[WANDERER_ACTORS];
    u8 pathTree[WANDERER_ACTORS];
    u8 fleePace[WANDERER_ACTORS];
    // The tree tiles (Wanderers_LoadTrees): whether the member was read (WANDERER_TREES_*), the map models' archive's
    // handle (made with the field's first read of it, freed by PaperWhite2_WanderersReset), the member's file and its
    // models' count, where its bitmaps start, and the chunks' bitmaps kept, each by its model plus 1 (0 for none); the
    // slot whose water is read next (WANDERER_TREE_CHUNKS for none), its model plus 1 and its water's entry; and
    // whether the last frame wanted a chunk not kept (the next one may read it), and whether this frame read the member
    // (its spawn then waits a frame)
    u8 treeState;
    ArcTool *treeArc;
    u16 treeFile;
    u16 treeModels;
    u32 treeBitmaps;
    u16 treeChunk[WANDERER_TREE_CHUNKS];
    u8 waterSlot;
    u8 treeWanted;
    u8 treeRead;
    u16 waterKey;
    u16 waterEntry;
    // The spawn tiles' bitmaps kept (Wanderers_LoadSpawnTiles), each by its model plus 1 (0 for none), and whether the
    // last frame wanted a chunk not kept
    u8 spawnWanted;
    u16 spawnChunk[WANDERER_SPAWN_CHUNKS];
    u32 spawnRows[WANDERER_SPAWN_CHUNKS][WANDERER_CHUNK_TILES];
    // Whether the population started with the field and the field hasn't been free since (the warp's fade): its fill
    // sweeps go on, placing none in view; and whether such a sweep is on
    u8 entering;
    u8 offScreenOnly;
    u32 treeRows[WANDERER_TREE_CHUNKS][WANDERER_CHUNK_TILES];
    u32 waterRows[WANDERER_TREE_CHUNKS][WANDERER_CHUNK_TILES];
    // Each actor slot's wanderer whose faces are read at its first frame loading (Wanderers_Show)
    u8 facesWanted[WANDERER_ACTORS];
    // The rings' own model (WANDERER_RING_*), held by a field effect task that goes with the field's effects
    u8 ringState;
    FieldEffectTask *ringModel;
} WandererState;

typedef struct {
    Field *field;
    WildPkmParam param;
    u32 encType;
    u16 wait;
    s8 index;
    // Whether the wanderer walked into the player (who is surprised), rather than the player into it
    u8 touchedPlayer;
    // How it goes (WANDERER_TOUCH_*)
    u8 kind;
} WandererTouch;

static WandererState sWanderers;
// The look under one in the water (WANDERER_WATER_*): the rippling water's by default; a debug toggle, kept in the
// overlay's data so that it can be changed in memory to compare the looks (the overlay loads it again after a battle)
static u8 sWaterLook = WANDERER_WATER_RIPPLES;

static const s8 DIR_DX[4] = { 0, 0, -1, 1 };
static const s8 DIR_DZ[4] = { -1, 1, 0, 0 };

// Whether a tile's class keeps an actor from leaving it each way (and so from entering it the other way), as an actor's
// step checks (field_actor_tool.c's CheckBlockedCollPathToPosition): ledges and the like
static BOOL (*const TILE_EXIT_CHECKS[4])(u16 tileClass) = {
    TileExitBlockCheck_Up,
    TileExitBlockCheck_Down,
    TileExitBlockCheck_Left,
    TileExitBlockCheck_Right,
};

static BillboardActorSys *Wanderers_GetSys(MMSys *actorSystem) {
    return FieldBillboardActor_GetBillboardActorSys(FldActSys_GetFieldBillboardActor(actorSystem));
}

static Wanderer *Wanderers_List(void) {
    return PaperWhite2_WandererStore()->list;
}

static s32 Wanderers_Abs(s32 n) {
    return n < 0 ? -n : n;
}

// The distance between two tiles, in tiles by the larger axis
static s32 Wanderers_Distance(s32 dx, s32 dz) {
    return Wanderers_Abs(dx) > Wanderers_Abs(dz) ? Wanderers_Abs(dx) : Wanderers_Abs(dz);
}

// The field camera this frame, for Wanderers_ViewAt: flushed to G3D's global state, as the field's render does before
// it draws (so its camera and projection matrices are the field's, whatever drew last), and the player's position
static void Wanderers_ReadView(Field *field) {
    sWanderers.hasCamera = field->g3dCamera != NULL;
    if (sWanderers.hasCamera) {
        GFL_G3DCameraFlush(field->g3dCamera);
    }
    FieldPlayer_GetWPos(field->player, &sWanderers.viewFrom);
}

// A coordinate of a point after the camera's matrix, through a column of the projection matrix
static fx32 Wanderers_Clip(const VecFx32 *view, const MtxFx44 *proj, u32 column) {
    return (fx32)(((fx64)view->x * proj->m[0][column] + (fx64)view->y * proj->m[1][column] +
                   (fx64)view->z * proj->m[2][column]) >>
                  FX32_SHIFT) +
           proj->m[3][column];
}

// Whether a point is on the screen, or within a margin of pixels past it, as its feet: where its sprite would show
// (WANDERER_SPRITE_SIDE each side and WANDERER_SPRITE_HEIGHT above it) plus the margin. The screen's edges are at its
// clip coordinates' w, and its middle at 0
static BOOL Wanderers_IsInMargin(const WandererClip *clip, s32 margin) {
    fx32 sideEdge = clip->w + clip->pixelX * (WANDERER_SPRITE_SIDE + margin);

    return clip->x <= sideEdge && -clip->x <= sideEdge && clip->y <= clip->w + clip->pixelY * margin &&
           -clip->y <= clip->w + clip->pixelY * (WANDERER_SPRITE_HEIGHT + margin);
}

// Where a point is from the view (WANDERER_VIEW_*), as the feet of a sprite: by where the field camera shows it (as
// NNS_G3dWorldPosToScrPos finds it, in the field's full-screen viewport, without its division), or by the tiles round
// the player without the camera; out past WANDERER_VIEW_TILES of the player either way
static u32 Wanderers_ViewAt(const VecFx32 *pos) {
    const MtxFx44 *proj = &NNS_G3dGlb.projMtx;
    fx32 dx = Wanderers_Abs(pos->x - sWanderers.viewFrom.x);
    fx32 dz = Wanderers_Abs(pos->z - sWanderers.viewFrom.z);
    VecFx32 view;
    WandererClip clip;

    if (dx > WANDERER_VIEW_TILES * WANDERER_TILE_UNITS || dz > WANDERER_VIEW_TILES * WANDERER_TILE_UNITS) {
        return WANDERER_VIEW_OUT;
    }
    if (!sWanderers.hasCamera) {
        if (dx <= WANDERER_SCREEN_X * WANDERER_TILE_UNITS && dz <= WANDERER_SCREEN_Z * WANDERER_TILE_UNITS) {
            return WANDERER_VIEW_SCREEN;
        }
        if (dx <= WANDERER_SHOW_X * WANDERER_TILE_UNITS && dz <= WANDERER_SHOW_Z * WANDERER_TILE_UNITS) {
            return WANDERER_VIEW_SHOW;
        }
        if (dx <= WANDERER_HIDE_X * WANDERER_TILE_UNITS && dz <= WANDERER_HIDE_Z * WANDERER_TILE_UNITS) {
            return WANDERER_VIEW_KEEP;
        }
        return WANDERER_VIEW_OUT;
    }
    MTX_MultVec43(pos, &NNS_G3dGlb.cameraMtx, &view);
    clip.w = Wanderers_Clip(&view, proj, 3);
    // (behind the camera)
    if (clip.w <= 0) {
        return WANDERER_VIEW_OUT;
    }
    clip.x = Wanderers_Clip(&view, proj, 0);
    clip.y = Wanderers_Clip(&view, proj, 1);
    clip.pixelX = clip.w / (WANDERER_SCREEN_WIDTH / 2);
    clip.pixelY = clip.w / (WANDERER_SCREEN_HEIGHT / 2);
    if (Wanderers_IsInMargin(&clip, 0)) {
        return WANDERER_VIEW_SCREEN;
    }
    if (Wanderers_IsInMargin(&clip, WANDERER_SHOW_MARGIN)) {
        return WANDERER_VIEW_SHOW;
    }
    if (Wanderers_IsInMargin(&clip, WANDERER_HIDE_MARGIN)) {
        return WANDERER_VIEW_KEEP;
    }
    return WANDERER_VIEW_OUT;
}

// Where a tile's ground is from the view (WANDERER_VIEW_*), as one's feet standing there
static u32 Wanderers_View(s32 x, s32 z, fx32 y) {
    VecFx32 pos;

    ConvGXZToVector((s16)x, (s16)z, &pos);
    pos.y = y;
    return Wanderers_ViewAt(&pos);
}

// The direction from one tile to another next to it (or toward it, by the longer axis)
static u8 Wanderers_DirTo(s32 dx, s32 dz) {
    if (Wanderers_Abs(dx) > Wanderers_Abs(dz)) {
        return dx > 0 ? DIR_RIGHT : DIR_LEFT;
    }
    return dz > 0 ? DIR_DOWN : DIR_UP;
}

// A tile's ground nearest a height, and its tile type there (the layer GetTileTypeAtPos finds at that ground); FALSE
// where the map has none (or isn't loaded)
static BOOL Wanderers_Layer(Field *field, s16 x, s16 z, fx32 near, fx32 *ground, u32 *tile) {
    FieldG3DMapperTerrain terrain;
    VecFx32 pos;
    u32 i;

    ConvGXZToVector(x, z, &pos);
    pos.y = near;
    if (!FieldG3DMapper_GetTerrainAll(field->g3DMapper, &pos, &terrain)) {
        return FALSE;
    }
    *tile = TILE_TYPE_NONE;
    for (i = 0; i < terrain.layerCount; i++) {
        fx32 height = terrain.layers[i].height;

        if (i == 0 || Wanderers_Abs(height - near) < Wanderers_Abs(*ground - near)) {
            *ground = height;
            *tile = terrain.layers[i].tileType;
        }
    }
    return TRUE;
}

// A tile's ground nearest a height, and its encounter type there; FALSE where the map has none (or isn't loaded)
static BOOL Wanderers_TileAt(Field *field, s16 x, s16 z, fx32 near, fx32 *ground, u32 *encType) {
    u32 tile;

    if (!Wanderers_Layer(field, x, z, near, ground, &tile)) {
        return FALSE;
    }
    *encType = tile == TILE_TYPE_NONE ? ENCTYPE_NONE : EncSys_GetTileEncType(tile);
    return TRUE;
}

// Whether a tile is of the player's zone (or of none, where the map's matrix doesn't say)
static BOOL Wanderers_IsInZone(Field *field, s16 x, s16 z, u16 zone) {
    MapMatrix *matrix = GetMapMatrixSystem(field->gameData);
    VecFx32 pos;
    u16 tileZone;

    if (matrix == NULL) {
        return TRUE;
    }
    ConvGXZToVector(x, z, &pos);
    if (!RangeCheckChunkCoordinateWorld(matrix, pos.x, pos.z)) {
        return FALSE;
    }
    tileZone = GetZoneIDAtMatrixXZWorld(matrix, pos.x, pos.z);
    return tileZone == MATRIX_ZONE_NONE || tileZone == zone;
}

// The tree member read once a field: the last file of the map models' archive, its models' count and where its
// bitmaps start, after the entries of each model, its trees', its reachable water's and its spawn tiles'
// (tools/paperwhite2/tree_tiles.py)
static void Wanderers_ReadTrees(Field *field) {
    u32 header[2];

    // (the handle from the field heap's tail, as it lasts as long as the field)
    sWanderers.treeArc = GFL_ArcSysCreateFileHandle(ARCID_MAP_TERRAIN, HEAPID_TAIL(field->heapId));
    sWanderers.treeFile = (u16)(GFL_ArcToolGetDataMax(sWanderers.treeArc) - 1);
    GFL_ArcToolReadRange(sWanderers.treeArc, sWanderers.treeFile, 0, sizeof(header), header);
    sWanderers.treeState = header[0] == WANDERER_TREE_MAGIC ? WANDERER_TREES_READ : WANDERER_TREES_ABSENT;
    // (the models' count, then the bitmaps' count)
    sWanderers.treeModels = (u16)header[1];
    sWanderers.treeBitmaps = sizeof(header) + sWanderers.treeModels * WANDERER_TREE_ENTRIES * sizeof(u16);
    sWanderers.waterSlot = WANDERER_TREE_CHUNKS;
}

// Whether any of the field's chunks is loading (its loader past FIELD_CHUNK_LOAD_NONE), which reads the card
static BOOL Wanderers_AreChunksLoading(Field *field) {
    FieldG3DMapper *mapper = field->g3DMapper;
    u32 i;

    if (mapper == NULL || mapper->chunkDatIds == NULL) {
        return FALSE;
    }
    for (i = 0; i < mapper->chunkCapacity; i++) {
        FieldChunkLoader *loader;

        FieldChunk_GetLoaderHandle(mapper->chunkHandles[i].chunk, &loader);
        if (loader->state != FIELD_CHUNK_LOAD_NONE) {
            return TRUE;
        }
    }
    return FALSE;
}

// The model of the chunk a tile is in, plus 1; 0 where the matrix has none there (or the member doesn't list it)
static u16 Wanderers_ChunkKey(Field *field, s32 x, s32 z) {
    MapMatrix *matrix = GetMapMatrixSystem(field->gameData);
    u32 model;

    if (matrix == NULL || x < 0 || z < 0 || x / WANDERER_CHUNK_TILES >= matrix->width ||
        z / WANDERER_CHUNK_TILES >= matrix->height) {
        return 0;
    }
    model = matrix->chunkIds[z / WANDERER_CHUNK_TILES * matrix->width + x / WANDERER_CHUNK_TILES];
    return model < sWanderers.treeModels ? (u16)(model + 1) : 0;
}

// The kept bitmap of a chunk's model (Wanderers_ChunkKey), or -1
static s32 Wanderers_TreeSlot(u16 key) {
    u32 i;

    for (i = 0; i < WANDERER_TREE_CHUNKS; i++) {
        if (key != 0 && sWanderers.treeChunk[i] == key) {
            return (s32)i;
        }
    }
    return -1;
}

// A chunk's bitmap from the member into a slot's rows, or none (its entry WANDERER_TREE_NONE)
static void Wanderers_ReadBitmap(u32 *rows, u16 entry) {
    if (entry == WANDERER_TREE_NONE) {
        MI_CpuClear32(rows, WANDERER_CHUNK_TILES * sizeof(u32));
    } else {
        GFL_ArcToolReadRange(sWanderers.treeArc, sWanderers.treeFile,
                             sWanderers.treeBitmaps + entry * WANDERER_CHUNK_TILES * sizeof(u32),
                             WANDERER_CHUNK_TILES * sizeof(u32), rows);
    }
}

// The kept spawn tiles' bitmap of a chunk's model (Wanderers_ChunkKey), or -1
static s32 Wanderers_SpawnSlot(u16 key) {
    u32 i;

    for (i = 0; i < WANDERER_SPAWN_CHUNKS; i++) {
        if (key != 0 && sWanderers.spawnChunk[i] == key) {
            return (s32)i;
        }
    }
    return -1;
}

// The spawn tiles' bitmaps of the 3 by 3 chunks round the player (those of its tile and of the tiles WANDERER_AREA from
// it each way and diagonally, which the sweep's area reaches) kept: of those not kept yet, one loaded, into a slot that
// holds none of them (there's one, as at most 8 others are wanted), not in the first frame it's wanted. TRUE where it
// read one
static BOOL Wanderers_LoadSpawnTiles(Field *field, s32 px, s32 pz) {
    u16 wanted[WANDERER_SPAWN_CHUNKS];
    u16 entries[WANDERER_TREE_ENTRIES];
    u32 i;
    u32 slot;

    for (i = 0; i < WANDERER_SPAWN_CHUNKS; i++) {
        wanted[i] =
            Wanderers_ChunkKey(field, px + ((s32)(i % 3) - 1) * WANDERER_AREA, pz + ((s32)(i / 3) - 1) * WANDERER_AREA);
    }
    for (i = 0; i < WANDERER_SPAWN_CHUNKS; i++) {
        if (wanted[i] != 0 && Wanderers_SpawnSlot(wanted[i]) < 0) {
            break;
        }
    }
    if (i == WANDERER_SPAWN_CHUNKS) {
        sWanderers.spawnWanted = FALSE;
        return FALSE;
    }
    if (!sWanderers.spawnWanted) {
        sWanderers.spawnWanted = TRUE;
        return FALSE;
    }
    for (slot = 0; slot < WANDERER_SPAWN_CHUNKS; slot++) {
        u16 kept = sWanderers.spawnChunk[slot];
        u32 other;

        for (other = 0; kept != 0 && other < WANDERER_SPAWN_CHUNKS && wanted[other] != kept; other++) {
        }
        if (kept == 0 || other == WANDERER_SPAWN_CHUNKS) {
            break;
        }
    }
    if (slot == WANDERER_SPAWN_CHUNKS) {
        return FALSE;
    }
    GFL_ArcToolReadRange(sWanderers.treeArc, sWanderers.treeFile, 2 * sizeof(u32) + (wanted[i] - 1) * sizeof(entries),
                         sizeof(entries), entries);
    // (a model with no bitmap has all its tiles looked at)
    if (entries[2] == WANDERER_TREE_NONE) {
        MI_CpuFill32(sWanderers.spawnRows[slot], WANDERER_SPAWN_ALL, WANDERER_CHUNK_TILES * sizeof(u32));
    } else {
        Wanderers_ReadBitmap(sWanderers.spawnRows[slot], entries[2]);
    }
    sWanderers.spawnChunk[slot] = wanted[i];
    return TRUE;
}

// Whether the field's terrain at a tile is its matrix's chunk's, as the spawn tiles' bitmaps have it: not with layers
// of chunks over each other. (The resort's chunks, patched as they load, have no bitmap in the member; the extra
// heights that gyms and the Plasma Frigate add, HeightEx, are of tile type 0x800000, with no encounters, so they add no
// grass)
static BOOL Wanderers_IsTerrainOfChunks(Field *field) {
    FieldG3DMapper *mapper = field->g3DMapper;

    return mapper != NULL && mapper->locatorGenType != FIELD_G3D_MAPPER_LOCATORS_LAYERS;
}

// Whether the sweep need look at a tile: FALSE only where its chunk's kept spawn tiles leave it out
static BOOL Wanderers_IsSpawnTile(Field *field, s32 x, s32 z) {
    s32 slot = Wanderers_SpawnSlot(Wanderers_ChunkKey(field, x, z));

    return slot < 0 || ((sWanderers.spawnRows[slot][z % WANDERER_CHUNK_TILES] >> (x % WANDERER_CHUNK_TILES)) & 1);
}

// The tree and reachable water bitmaps of the 2 by 2 chunks round the player kept (the player's and those beside it on
// the sides of its chunk it's nearer, which cover at least half a chunk round it each way): of those not kept yet, one
// is loaded, into a slot that holds none of them, its trees one frame and its water the next (the slot kept for none
// till then). Not while the field's chunks load, nor in the first frame a chunk is wanted. A season's chunk swapped in
// is its own model, as the matrix has it
static void Wanderers_LoadTrees(Field *field) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    s32 px = GetGPosX(player);
    s32 pz = GetGPosZ(player);
    s32 sideX = px % WANDERER_CHUNK_TILES < WANDERER_CHUNK_TILES / 2 ? -WANDERER_CHUNK_TILES : WANDERER_CHUNK_TILES;
    s32 sideZ = pz % WANDERER_CHUNK_TILES < WANDERER_CHUNK_TILES / 2 ? -WANDERER_CHUNK_TILES : WANDERER_CHUNK_TILES;
    u16 wanted[WANDERER_TREE_CHUNKS];
    u16 entries[WANDERER_TREE_ENTRIES];
    u32 i;
    u32 slot;

    sWanderers.treeRead = FALSE;
    // (the member's header the field's second frame: the first makes the ambients and reads the field's first chunks)
    if (sWanderers.treeState == WANDERER_TREES_UNREAD) {
        if (sWanderers.treeWanted) {
            Wanderers_ReadTrees(field);
            sWanderers.treeRead = TRUE;
        }
        sWanderers.treeWanted = TRUE;
        return;
    }
    if (sWanderers.treeState != WANDERER_TREES_READ || Wanderers_AreChunksLoading(field)) {
        return;
    }
    sWanderers.treeRead = TRUE;
    if (sWanderers.waterSlot != WANDERER_TREE_CHUNKS) {
        Wanderers_ReadBitmap(sWanderers.waterRows[sWanderers.waterSlot], sWanderers.waterEntry);
        sWanderers.treeChunk[sWanderers.waterSlot] = sWanderers.waterKey;
        sWanderers.waterSlot = WANDERER_TREE_CHUNKS;
        return;
    }
    for (i = 0; i < WANDERER_TREE_CHUNKS; i++) {
        wanted[i] = Wanderers_ChunkKey(field, px + ((i & 1) ? sideX : 0), pz + ((i & 2) ? sideZ : 0));
    }
    for (i = 0; i < WANDERER_TREE_CHUNKS; i++) {
        if (wanted[i] != 0 && Wanderers_TreeSlot(wanted[i]) < 0) {
            break;
        }
    }
    if (i == WANDERER_TREE_CHUNKS) {
        sWanderers.treeWanted = FALSE;
        sWanderers.treeRead = Wanderers_LoadSpawnTiles(field, px, pz);
        return;
    }
    // (in the frame it's first wanted, the field may start loading the chunks the player moved to, later in it)
    if (!sWanderers.treeWanted) {
        sWanderers.treeWanted = TRUE;
        sWanderers.treeRead = FALSE;
        return;
    }
    // (an empty slot, or one whose chunk none of the four wants: there's one, as this one isn't kept, so the others
    // hold at most three slots. An empty slot's 0 is no match for a wanted 0, a tile with no chunk: taken as one, it
    // left no slot at the edge of a matrix, and the read went past the slots, over the rings' model and the weather
    // fog's state, which made the next ring on water read through a tree row as a pointer)
    for (slot = 0; slot < WANDERER_TREE_CHUNKS; slot++) {
        u16 kept = sWanderers.treeChunk[slot];

        if (kept == 0 || (kept != wanted[0] && kept != wanted[1] && kept != wanted[2] && kept != wanted[3])) {
            break;
        }
    }
    if (slot == WANDERER_TREE_CHUNKS) {
        sWanderers.treeRead = FALSE;
        return;
    }
    // (its trees' entry, then its water's; the slot holds none till its water is read)
    GFL_ArcToolReadRange(sWanderers.treeArc, sWanderers.treeFile, 2 * sizeof(u32) + (wanted[i] - 1) * sizeof(entries),
                         sizeof(entries), entries);
    sWanderers.treeChunk[slot] = 0;
    Wanderers_ReadBitmap(sWanderers.treeRows[slot], entries[0]);
    sWanderers.waterSlot = (u8)slot;
    sWanderers.waterKey = wanted[i];
    sWanderers.waterEntry = entries[1];
}

// Whether a water tile is one a wanderer may appear on: water the player can reach, by its chunk's kept bitmap (a pond
// with a shore, a canal beside a walkway; not the open sea past a coast it can't leave from). FALSE where its chunk
// isn't kept (or the member not read yet); TRUE where the ROM has no member, as before it
static BOOL Wanderers_IsReachableWater(Field *field, s32 x, s32 z) {
    s32 slot;

    if (sWanderers.treeState == WANDERER_TREES_ABSENT) {
        return TRUE;
    }
    slot = Wanderers_TreeSlot(Wanderers_ChunkKey(field, x, z));
    return slot >= 0 && ((sWanderers.waterRows[slot][z % WANDERER_CHUNK_TILES] >> (x % WANDERER_CHUNK_TILES)) & 1);
}

// Whether a tile is a tree tile, by its chunk's kept bitmap (FALSE where it isn't kept)
static BOOL Wanderers_IsTree(Field *field, s32 x, s32 z) {
    s32 slot = Wanderers_TreeSlot(Wanderers_ChunkKey(field, x, z));

    return slot >= 0 && ((sWanderers.treeRows[slot][z % WANDERER_CHUNK_TILES] >> (x % WANDERER_CHUNK_TILES)) & 1);
}

// Whether a wanderer stands on a tile, or walks to it
static BOOL Wanderers_Covers(const Wanderer *wanderer, s16 x, s16 z) {
    // (one flying away is over the others' heads)
    if (wanderer->state == WANDERER_FREE || wanderer->state == WANDERER_FLYING) {
        return FALSE;
    }
    if (wanderer->x == x && wanderer->z == z) {
        return TRUE;
    }
    return (wanderer->state == WANDERER_WALKING || wanderer->state == WANDERER_RUNNING) && wanderer->toX == x &&
           wanderer->toZ == z;
}

// Whether a wanderer is going (sinking, running off, flying away or vanishing), which nothing stops
static BOOL Wanderers_IsGoing(const Wanderer *wanderer) {
    return wanderer->state == WANDERER_SINKING || wanderer->state == WANDERER_RUNNING ||
           wanderer->state == WANDERER_FLYING || wanderer->state == WANDERER_VANISHING;
}

// Whether an actor (the player aside) or another wanderer is on a tile or on its way to it
static BOOL Wanderers_IsTaken(Field *field, const Wanderer *self, s16 x, s16 z) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    Wanderer *list = Wanderers_List();
    FieldActor *actor;
    u32 index = 0;
    u32 i;

    while (NextActor(field->actorSystem, &actor, &index) == TRUE) {
        if (actor == player) {
            continue;
        }
        if ((GetGPosX(actor) == x && GetGPosZ(actor) == z) ||
            (FldAct_GetInitGPosX(actor) == x && FldAct_GetInitGPosZ(actor) == z)) {
            return TRUE;
        }
    }
    for (i = 0; i < WANDERER_RECORDS; i++) {
        if (&list[i] != self && Wanderers_Covers(&list[i], x, z)) {
            return TRUE;
        }
    }
    return FALSE;
}

// How far a tile is from the nearest NPC (any actor but the player and the follower, on its tile or the one it walks
// from), in tiles by the larger axis, far past any when there's none
static s32 Wanderers_NearestNPC(Field *field, s16 x, s16 z) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    FieldActor *actor;
    s32 nearest = 0x7fff;
    u32 index = 0;

    while (NextActor(field->actorSystem, &actor, &index) == TRUE) {
        s32 d;

        if (actor == player || actor == sWanderers.follower) {
            continue;
        }
        d = Wanderers_Distance(GetGPosX(actor) - x, GetGPosZ(actor) - z);
        if (d < nearest) {
            nearest = d;
        }
        d = Wanderers_Distance(FldAct_GetInitGPosX(actor) - x, FldAct_GetInitGPosZ(actor) - z);
        if (d < nearest) {
            nearest = d;
        }
    }
    return nearest;
}

// Whether the player is on a tile or on its way to it
static BOOL Wanderers_IsPlayer(Field *field, s16 x, s16 z) {
    FieldActor *player = FieldPlayer_GetActor(field->player);

    return (GetGPosX(player) == x && GetGPosZ(player) == z) ||
           (FldAct_GetInitGPosX(player) == x && FldAct_GetInitGPosZ(player) == z);
}

// Whether a tile is beside the player's, or the one it walks to
static BOOL Wanderers_IsNearPlayer(Field *field, s16 x, s16 z) {
    FieldActor *player = FieldPlayer_GetActor(field->player);

    return (Wanderers_Abs(x - GetGPosX(player)) <= 1 && Wanderers_Abs(z - GetGPosZ(player)) <= 1) ||
           (Wanderers_Abs(x - FldAct_GetInitGPosX(player)) <= 1 && Wanderers_Abs(z - FldAct_GetInitGPosZ(player)) <= 1);
}

// A tile's type on its ground
static u32 Wanderers_TileType(Field *field, s16 x, s16 z, fx32 ground) {
    VecFx32 pos;

    ConvGXZToVector(x, z, &pos);
    pos.y = ground;
    return GetTileTypeAtPos(field->g3DMapper, &pos);
}

// Whether one is on water (a surf tile): sitting in it, which it rises out of and dives into, or hovering over it
// (Wanderers_IsHovering)
static BOOL Wanderers_IsInWater(const Wanderer *wanderer) {
    return wanderer->encType == ENCTYPE_SURF;
}

// Whether one on water hovers over it (it floats over its grass), rather than sitting in it
static BOOL Wanderers_IsHovering(const Wanderer *wanderer) {
    return Wanderers_IsInWater(wanderer) && wanderer->noGrass;
}

// The look under one on water: sWaterLook for one in it, the shadow for one hovering over it
static u32 Wanderers_WaterLook(const Wanderer *wanderer) {
    return Wanderers_IsHovering(wanderer) ? WANDERER_WATER_SHADOW : sWaterLook;
}

// Whether a tile is deep sand, which one that walks sinks into
static BOOL Wanderers_IsDeepSand(const Wanderer *wanderer, u32 tile) {
    return !wanderer->noGrass && tile != TILE_TYPE_NONE && MapTile_IsDeepSand(GetTileClass(tile));
}

// The grass an actor stands in at a tile, where the tile has it and the wanderer stands in grass (its kind by the tile
// and the season, as an actor's is), shaking first when animate; NULL where it has none
static FieldEffectTask *Wanderers_Grass(Field *field, const Wanderer *wanderer, s16 x, s16 z, fx32 ground,
                                        BOOL animate) {
    u32 tile;

    // (none under one that flies or hovers)
    if (wanderer->noGrass) {
        return NULL;
    }
    tile = Wanderers_TileType(field, x, z, ground);
    if (tile == TILE_TYPE_NONE || !(GetTileFlags(tile) & WANDERER_TILE_FLAG_GRASS)) {
        return NULL;
    }
    return GrassTask_StartAt(field->fieldEffects, x, z, ground, animate,
                             ActorTerrainEffect_GetGrassKind(GetTileClass(tile), GameData_GetSeason(field->gameData)));
}

// The mark a step leaves on the tile it starts from, by the ground and the season, as an actor's
// (ActorTerrainEffect_Footmark): footprints, or tracks for a model whose footprint type is tracks, in sand, and in
// snow, mud in winter or spring and puddles in winter; tracks in deep sand. FOOTMARK_KIND_MAX for none
static u32 Wanderers_FootmarkKind(const Wanderer *wanderer, u32 tile, u32 season) {
    BOOL tracks = wanderer->footprint == WANDERER_FOOTPRINT_TRACKS;
    u32 tileClass;

    if (wanderer->noGrass || tile == TILE_TYPE_NONE || !(GetTileFlags(tile) & WANDERER_TILE_FLAG_FOOTMARK)) {
        return FOOTMARK_KIND_MAX;
    }
    tileClass = GetTileClass(tile);
    if (MapTile_IsPuddle(tileClass)) {
        if (season != SEASON_WINTER) {
            return FOOTMARK_KIND_MAX;
        }
    } else if (MapTile_IsMud(tileClass)) {
        if (season != SEASON_SPRING && season != SEASON_WINTER) {
            return FOOTMARK_KIND_MAX;
        }
    } else if (MapTile_IsDeepSand(tileClass)) {
        return FOOTMARK_KIND_DEEP_SAND_TRACKS;
    } else if (!MapTile_IsSnow(tileClass) && !MapTile_IsSnowNoCycling(tileClass)) {
        return tracks ? FOOTMARK_KIND_SAND_TRACKS : FOOTMARK_KIND_SAND;
    }
    return tracks ? FOOTMARK_KIND_SNOW_TRACKS : FOOTMARK_KIND_SNOW;
}

// Its species' flying sprite, 0 for none (it flies with its walking one)
static u16 Wanderers_FlyCode(const Wanderer *wanderer) {
    u16 sprite;
    u16 flySprite;

    return PaperWhite2_Encounters_GetSpeciesSprites(wanderer->param.species, &sprite, &flySprite) ? flySprite : 0;
}

// The billboard it shows now: its flying sprite's while it flies (where it has one), else its own
static u16 Wanderers_Drawn(const Wanderer *wanderer) {
    return wanderer->inFlight && wanderer->hasFly ? wanderer->flyBillboard[1] : wanderer->billboard[1];
}

// Its billboard shown or hidden
static void Wanderers_SetHidden(BillboardActorSys *sys, Wanderer *wanderer, BOOL hidden) {
    if (wanderer->hidden != hidden) {
        wanderer->hidden = (u8)hidden;
        BillboardActorSys_SetActorVisible(sys, Wanderers_Drawn(wanderer), !hidden);
    }
}

// Its sprite switched as it lands or takes off, where its species has a flying sprite: the other one hidden, the one it
// shows now shown at its next draw, with its animation set again. Both have their palettes from its showing
// (Wanderers_Show, Wanderers_Draw), so that the switch reads, allocates and sends nothing: it was a palette made again,
// with its reads from the card in the field's update, at each landing and take-off
static void Wanderers_SetFlight(Field *field, Wanderer *wanderer, BOOL inFlight) {
    if (!wanderer->hasFly || wanderer->inFlight == inFlight) {
        return;
    }
    BillboardActorSys_SetActorVisible(Wanderers_GetSys(field->actorSystem), Wanderers_Drawn(wanderer), FALSE);
    wanderer->inFlight = (u8)inFlight;
    wanderer->hidden = TRUE;
    wanderer->anim = 0xffff;
}

// Its feet
static void Wanderers_Feet(const Wanderer *wanderer, VecFx32 *feet) {
    ConvGXZToVector(wanderer->x, wanderer->z, feet);
    feet->y = wanderer->y;
}

// Its dust cloud at its feet, without the real one's sound, at a speed (FX32_ONE, or faster as it goes), cut off after
// maxFrames of the cloud's (0 for none), or the landing puff where the field has none; the frames it plays for
static u16 Wanderers_Cloud(Field *field, const Wanderer *wanderer, u32 maxFrames, fx32 speed) {
    VecFx32 feet;
    u32 frames;

    Wanderers_Feet(wanderer, &feet);
    frames = EncountTask_PlayOnceAt(field->fieldEffects, ENCOUNT_EFFECT_DUST_CLOUD, &feet, maxFrames, speed, FX32_ONE);
    if (frames == 0) {
        FldeffDust_StartAt(field->fieldEffects, &feet);
        return WANDERER_PUFF_HIDE;
    }
    return (u16)frames;
}

// Its ring on the water deleted, where it has one
static void Wanderers_DeleteRing(Wanderer *wanderer) {
    if (wanderer->ring != NULL) {
        FieldEffects_DeleteObject(wanderer->ring);
        wanderer->ring = NULL;
    }
}

static void Wanderers_DeleteGrass(FieldEffectTask **grass) {
    if (*grass != NULL) {
        FieldEffects_DeleteObject(*grass);
        *grass = NULL;
    }
}

// Its sparkle shown for some frames (where the field has the sparkles' effect): a shiny one's, or a teleport's
static void Wanderers_Flash(Field *field, Wanderer *wanderer, u16 frames) {
    if (sWanderers.sparkles == NULL && FieldEffects_IsLoaded(field->fieldEffects, FLDEFF_FES_SPARKLE)) {
        sWanderers.sparkles = FldeffFesSparkle_Start(field->fieldEffects);
    }
    wanderer->sparkleTimer = frames;
    wanderer->sparkleNext = WANDERER_SPARKLE_EVERY;
}

// A shiny one's sparkle shown for its frames
static void Wanderers_Sparkle(Field *field, Wanderer *wanderer) {
    if (wanderer->shiny) {
        Wanderers_Flash(field, wanderer, WANDERER_SPARKLE_FRAMES);
    }
}

// Its shadow made, as an actor's is (FldeffShadow_Init), for a flight or a landing; none where the field has no
// shadows or their system no handle left
static void Wanderers_AddShadow(Wanderer *wanderer) {
    BillboardActorRequest request;
    u8 polygonId = WANDERER_SHADOW_POLYGON_ID;

    if (sWanderers.shadowSys == NULL || wanderer->shadow != BILLBOARD_ACTOR_NONE) {
        return;
    }
    request.texMat = 0;
    request.scaleX = FX32_ONE;
    request.scaleY = FX32_ONE;
    request.alpha = WANDERER_SHADOW_ALPHA;
    // (shown once it's placed)
    request.visible = FALSE;
    request.lights = 1;
    Wanderers_Feet(wanderer, &request.pos);
    request.callback = NULL;
    request.callbackData = NULL;
    wanderer->shadow =
        BillboardActorSys_ExecActorRequests(sWanderers.shadowSys, sWanderers.shadowMaterial, &request, 1, 3);
    if (wanderer->shadow != BILLBOARD_ACTOR_NONE) {
        BillboardActorScene_SetActorPolygonId(BillboardActorSys_GetScene(sWanderers.shadowSys), wanderer->shadow,
                                              &polygonId);
    }
}

static void Wanderers_DeleteShadow(Wanderer *wanderer) {
    if (wanderer->shadow != BILLBOARD_ACTOR_NONE) {
        BillboardActorSys_DeleteActors(sWanderers.shadowSys, wanderer->shadow, 1);
        wanderer->shadow = BILLBOARD_ACTOR_NONE;
    }
}

// Its shadow placed on the highest ground below a place (hidden where there's none)
static void Wanderers_PlaceShadow(Field *field, const Wanderer *wanderer, const VecFx32 *pos) {
    BillboardActorScene *scene;
    FieldG3DMapperTerrain terrain;
    VecFx32 at = *pos;
    BOOL shown = FALSE;
    u32 i;

    if (wanderer->shadow == BILLBOARD_ACTOR_NONE) {
        return;
    }
    scene = BillboardActorSys_GetScene(sWanderers.shadowSys);
    if (FieldG3DMapper_GetTerrainAll(field->g3DMapper, pos, &terrain)) {
        for (i = 0; i < terrain.layerCount; i++) {
            fx32 height = terrain.layers[i].height;

            if (height <= pos->y + WANDERER_SHADOW_LIFT && (!shown || height + WANDERER_SHADOW_LIFT > at.y)) {
                at.y = height + WANDERER_SHADOW_LIFT;
                shown = TRUE;
            }
        }
    }
    // (SetActorHidden takes whether it shows, as FldeffShadow_Draw passes it)
    BillboardActorScene_SetActorHidden(scene, wanderer->shadow, &shown);
    BillboardActorScene_SetActorPos(scene, wanderer->shadow, &at);
}

// How high a flight (or a landing) is over its tile's ground when it's a share of its way out (or in): a flight lifts
// off, then pulls away as it climbs; a landing swoops down steeply, then glides in flat (as Wanderers_Draw moves it)
static fx32 Wanderers_FlyLift(fx32 share, BOOL landing) {
    return landing ? FX_Mul(WANDERER_FLY_HEIGHT, FX_Mul(share, share)) : FX_Mul(WANDERER_FLY_HEIGHT, FX_Sqrt(share));
}

// Whether a layer of ground at a height is in the way of feet at another (its own tile's ground at base): one no higher
// than a step up from its tile's is its own ground, and one far enough over its feet is over its head
static BOOL Wanderers_IsInFlightWay(fx32 height, fx32 feet, fx32 base) {
    return height > base + WANDERER_FLY_STEP_UP && feet < height + WANDERER_FLY_CLEARANCE &&
           height < feet + WANDERER_FLY_BODY;
}

// Whether a flight's or a landing's path, tiles out along a heading (0 for straight up or down), passes clear of every
// layer of ground under and over it (a bridge or walkway, a cliff's top) and of the trees, sampled along its reach
static BOOL Wanderers_IsFlightClear(Field *field, const Wanderer *wanderer, u16 heading, u32 tiles, BOOL landing) {
    FieldG3DMapperTerrain terrain;
    VecFx32 feet;
    VecFx32 at;
    fx32 reach = WANDERER_TILE_UNITS * (fx32)tiles;
    u32 samples = (u32)(reach / WANDERER_FLY_SAMPLE_UNITS);
    u32 i;
    u32 k;

    Wanderers_Feet(wanderer, &feet);
    if (Wanderers_IsHovering(wanderer)) {
        feet.y += WANDERER_WATER_HOVER;
    }
    // (straight up or down: in the way of nothing over its tile, from its feet to its height and its body over that)
    if (samples == 0) {
        if (!FieldG3DMapper_GetTerrainAll(field->g3DMapper, &feet, &terrain)) {
            return TRUE;
        }
        for (k = 0; k < terrain.layerCount; k++) {
            fx32 height = terrain.layers[k].height;

            if (height > wanderer->y + WANDERER_FLY_STEP_UP &&
                height < feet.y + WANDERER_FLY_HEIGHT + WANDERER_FLY_BODY) {
                return FALSE;
            }
        }
        return TRUE;
    }
    for (i = 1; i <= samples; i++) {
        fx32 share = FX32_ONE * (fx32)i / (fx32)samples;
        fx32 out = FX_Mul(reach, share);
        fx32 ground = 0;
        BOOL hasGround = FALSE;

        at.x = feet.x + FX_Mul(out, FX_SinIdx(heading));
        at.z = feet.z - FX_Mul(out, FX_CosIdx(heading));
        at.y = feet.y + Wanderers_FlyLift(share, landing);
        if (!FieldG3DMapper_GetTerrainAll(field->g3DMapper, &at, &terrain)) {
            continue;
        }
        for (k = 0; k < terrain.layerCount; k++) {
            fx32 height = terrain.layers[k].height;

            if (Wanderers_IsInFlightWay(height, at.y, wanderer->y)) {
                return FALSE;
            }
            // (the ground under it there, for a tree's)
            if (height <= at.y && (!hasGround || height > ground)) {
                ground = height;
                hasGround = TRUE;
            }
        }
        if (hasGround && at.y < ground + WANDERER_FLY_TREE_TOP + WANDERER_FLY_CLEARANCE &&
            Wanderers_IsTree(field, at.x / WANDERER_TILE_UNITS, at.z / WANDERER_TILE_UNITS)) {
            return FALSE;
        }
    }
    return TRUE;
}

// A flight's or a landing's path picked clear of the terrain from a heading (WANDERER_FLY_SAMPLE_UNITS): the heading,
// else the nearest turned from it, at its full reach, then at its short one, then straight up or down; its heading and
// reach set, or FALSE where none is clear
static BOOL Wanderers_PickFlight(Field *field, Wanderer *wanderer, u16 heading, BOOL landing) {
    static const u8 reaches[] = { WANDERER_FLY_TILES, WANDERER_FLY_SHORT_TILES };
    u32 r;
    s32 turn;

    for (r = 0; r < NELEMS(reaches); r++) {
        // (0, then 1 and -1 turns, 2 and -2...)
        for (turn = 0; turn <= 2 * WANDERER_FLY_TURNS; turn++) {
            s32 by = (turn & 1) ? (turn + 1) / 2 : -(turn / 2);
            u16 tried = (u16)(heading + by * DEG_TO_IDX(WANDERER_FLY_TURN));

            if (FX_CosIdx(tried) < 0) {
                continue;
            }
            if (Wanderers_IsFlightClear(field, wanderer, tried, reaches[r], landing)) {
                wanderer->heading = tried;
                wanderer->flyTiles = reaches[r];
                return TRUE;
            }
        }
    }
    if (Wanderers_IsFlightClear(field, wanderer, heading, 0, landing)) {
        wanderer->heading = heading;
        wanderer->flyTiles = 0;
        return TRUE;
    }
    return FALSE;
}

// A wanderer's handles of the field let go of, as the field goes (which takes its billboards and effects with it): a
// step ended where it was going, a rise done, a sink gone; its data kept
static void Wanderers_Forget(Wanderer *wanderer) {
    wanderer->actor = WANDERER_NONE;
    wanderer->loading = FALSE;
    wanderer->grass = NULL;
    wanderer->ring = NULL;
    wanderer->sparkleTimer = 0;
    wanderer->billboard[1] = BILLBOARD_ACTOR_NONE;
    wanderer->flyBillboard[1] = BILLBOARD_ACTOR_NONE;
    wanderer->hasFly = FALSE;
    wanderer->inFlight = FALSE;
    wanderer->shadow = BILLBOARD_ACTOR_NONE;
    if (wanderer->state == WANDERER_WALKING) {
        wanderer->x = wanderer->toX;
        wanderer->z = wanderer->toZ;
        wanderer->y = wanderer->toY;
        wanderer->state = WANDERER_IDLE;
        wanderer->timer = WANDERER_PAUSE_MIN;
    } else if (wanderer->state == WANDERER_RISING || wanderer->state == WANDERER_LANDING ||
               wanderer->state == WANDERER_APPEARING) {
        wanderer->state = WANDERER_IDLE;
        wanderer->timer = WANDERER_PAUSE_MIN;
    } else if (Wanderers_IsGoing(wanderer)) {
        wanderer->state = WANDERER_FREE;
    }
}

// A drawn wanderer's billboard deleted (or its load cancelled), its effects and its sprite released; its data kept, as
// one far from the screen is
static void Wanderers_Hide(MMSys *actorSystem, Wanderer *wanderer) {
    if (wanderer->actor == WANDERER_NONE) {
        return;
    }
    if (sWanderers.search == wanderer - Wanderers_List()) {
        sWanderers.search = WANDERER_NONE;
    }
    Wanderers_DeleteGrass(&wanderer->grass);
    Wanderers_DeleteRing(wanderer);
    Wanderers_DeleteShadow(wanderer);
    if (sWanderers.sparkles != NULL) {
        FldeffFesSparkle_Hide(sWanderers.sparkles, (u8)wanderer->actor);
    }
    if (wanderer->billboard[1] == BILLBOARD_ACTOR_NONE) {
        FldBillboardActor_CancelPendingPos(actorSystem, wanderer->billboard);
    }
    PaperWhite2_ActorPalettes_Release((u32)wanderer->actor);
    PaperWhite2_ActorPalettes_Release(ACTOR_PALETTE_FLY + (u32)wanderer->actor);
    FldBillboardActor_DeleteActorPos(actorSystem, wanderer->billboard);
    FldBillboardActor_ReleaseObjCode(actorSystem, wanderer->objCode);
    if (wanderer->hasFly) {
        if (wanderer->flyBillboard[1] == BILLBOARD_ACTOR_NONE) {
            FldBillboardActor_CancelPendingPos(actorSystem, wanderer->flyBillboard);
        }
        FldBillboardActor_DeleteActorPos(actorSystem, wanderer->flyBillboard);
        FldBillboardActor_ReleaseObjCode(actorSystem, Wanderers_FlyCode(wanderer));
    }
    Wanderers_Forget(wanderer);
}

// A wanderer gone: hidden, and its record free
static void Wanderers_Remove(MMSys *actorSystem, Wanderer *wanderer) {
    if (wanderer->state == WANDERER_FREE) {
        return;
    }
    Wanderers_Hide(actorSystem, wanderer);
    wanderer->state = WANDERER_FREE;
    if (sWanderers.touch == wanderer - Wanderers_List()) {
        sWanderers.touch = WANDERER_NONE;
    }
}

// Every wanderer gone, and the population with them
static void Wanderers_Clear(MMSys *actorSystem, u16 zone) {
    WandererStore *store = PaperWhite2_WandererStore();
    u32 i;

    for (i = 0; i < WANDERER_RECORDS; i++) {
        Wanderers_Remove(actorSystem, &store->list[i]);
    }
    MI_CpuFill8(store, 0, sizeof(WandererStore));
    store->zone = zone;
    store->valid = TRUE;
    store->battle = WANDERER_NONE;
    sWanderers.touch = WANDERER_NONE;
    sWanderers.meeting = WANDERER_NONE;
    sWanderers.search = WANDERER_NONE;
    sWanderers.spawnTimer = WANDERER_SPAWN_FIRST;
    sWanderers.sweeping = FALSE;
    sWanderers.sweeps = 0;
    sWanderers.spawning = FALSE;
}

// How far a tile is from the nearest other wanderer (on its tile, or the one it walks to), in tiles by the larger
// axis, far past any when there's none; and how many others are within a screen's tiles of it. Those leaving at a seam
// count for neither
static s32 Wanderers_NearestOther(const Wanderer *self, s16 x, s16 z, u32 *onScreen) {
    Wanderer *list = Wanderers_List();
    s32 nearest = 0x7fff;
    u32 i;

    *onScreen = 0;
    for (i = 0; i < WANDERER_RECORDS; i++) {
        const Wanderer *other = &list[i];
        s32 d;

        if (other == self || other->state == WANDERER_FREE || other->leaving) {
            continue;
        }
        if (Wanderers_Abs(other->x - x) <= WANDERER_SCREEN_X && Wanderers_Abs(other->z - z) <= WANDERER_SCREEN_Z) {
            (*onScreen)++;
        }
        d = Wanderers_Distance(other->x - x, other->z - z);
        if (d < nearest) {
            nearest = d;
        }
        if (other->state == WANDERER_WALKING) {
            d = Wanderers_Distance(other->toX - x, other->toZ - z);
            if (d < nearest) {
                nearest = d;
            }
        }
    }
    return nearest;
}

// The view counted: how many sprites are on the screen (Wanderers_ViewAt: the field's billboards shown there, the
// player's, the follower's, the NPCs' and the ambients', and the wanderers drawn there or loading), and how many
// wanderers are drawn or loading near it, where they're drawn. Those leaving at a seam count for neither, as they're
// gone in a moment
static void Wanderers_CountView(BillboardActorSys *sys) {
    BillboardActorScene *scene = BillboardActorSys_GetScene(sys);
    Wanderer *list = Wanderers_List();
    // The wanderers' own billboards in the scene (their flying sprites' too), which are counted by their tiles, below,
    // with those still loading
    u32 own[2 * WANDERER_ACTORS];
    u32 ownCount = 0;
    u32 count = 0;
    u32 i;
    u32 j;

    for (i = 0; i < WANDERER_RECORDS; i++) {
        if (list[i].state == WANDERER_FREE || list[i].actor == WANDERER_NONE) {
            continue;
        }
        if (list[i].billboard[1] != BILLBOARD_ACTOR_NONE) {
            own[ownCount++] = BillboardActorSys_GetSceneActor(sys, list[i].billboard[1]);
        }
        if (list[i].hasFly && list[i].flyBillboard[1] != BILLBOARD_ACTOR_NONE) {
            own[ownCount++] = BillboardActorSys_GetSceneActor(sys, list[i].flyBillboard[1]);
        }
    }
    for (i = 0; i < scene->setup.actorCount; i++) {
        const BillboardActor *billboard = &scene->actors[i];

        if (billboard->material == BILLBOARD_ACTOR_MATERIAL_NONE || !billboard->visible ||
            Wanderers_ViewAt(&billboard->pos) != WANDERER_VIEW_SCREEN) {
            continue;
        }
        j = 0;
        while (j < ownCount && own[j] != i) {
            j++;
        }
        if (j == ownCount) {
            count++;
        }
    }
    sWanderers.near = 0;
    for (i = 0; i < WANDERER_RECORDS; i++) {
        u32 view;

        if (list[i].state == WANDERER_FREE || list[i].actor == WANDERER_NONE || list[i].leaving) {
            continue;
        }
        view = Wanderers_View(list[i].x, list[i].z, list[i].y);
        if (view == WANDERER_VIEW_SCREEN) {
            count++;
        }
        if (view <= WANDERER_VIEW_SHOW) {
            sWanderers.near++;
        }
    }
    sWanderers.crowd = (u8)(count < 0xff ? count : 0xff);
}

// Whether no more wanderers may be drawn near the view: WANDERERS_MAX are, or its sprites are WANDERER_CROWD
static BOOL Wanderers_IsViewFull(void) {
    return sWanderers.near >= WANDERERS_MAX || sWanderers.crowd >= WANDERER_CROWD;
}

// Whether one leaving at a seam is on a tile or on its way to it
static BOOL Wanderers_IsLeavingAt(s16 x, s16 z) {
    Wanderer *list = Wanderers_List();
    u32 i;

    for (i = 0; i < WANDERER_RECORDS; i++) {
        if (list[i].leaving && Wanderers_Covers(&list[i], x, z)) {
            return TRUE;
        }
    }
    return FALSE;
}

// How likely a grass tile is to be picked for one more, 0 where none may go: not near the player, spread from the
// others, clear of the NPCs, not in view while one may not rise there yet or the view is full; and whether it's in view
// (where one rises: its ground, y, near enough the screen to be drawn)
static u32 Wanderers_SpawnWeight(Field *field, s16 x, s16 z, fx32 y, BOOL *inView) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    u8 facing = (u8)GetActorFaceDir(player);
    s32 dx = x - GetGPosX(player);
    s32 dz = z - GetGPosZ(player);
    u32 onScreen;
    s32 spread;
    u32 weight;

    if (Wanderers_Distance(dx, dz) < WANDERER_SPAWN_NEAR) {
        return 0;
    }
    *inView = Wanderers_View(x, z, y) <= WANDERER_VIEW_SHOW;
    if (*inView && (sWanderers.spawnTimer != 0 || sWanderers.offScreenOnly || Wanderers_IsViewFull())) {
        return 0;
    }
    spread = Wanderers_NearestOther(NULL, x, z, &onScreen);
    if (spread < WANDERER_SPREAD_MIN || onScreen >= WANDERERS_MAX) {
        return 0;
    }
    // (nor on a tile of one leaving at a seam, which the spread leaves out)
    if (Wanderers_IsLeavingAt(x, z)) {
        return 0;
    }
    // (clear of the NPCs, so free of them, as the spread keeps it off the other wanderers' tiles)
    if (Wanderers_NearestNPC(field, x, z) <= WANDERER_NPC_CLEAR) {
        return 0;
    }
    weight = DIR_DX[facing] * dx + DIR_DZ[facing] * dz > 0 ? WANDERER_SPAWN_AHEAD : 1;
    weight *= spread >= WANDERER_SPREAD_FARTHER ? 4 : spread >= WANDERER_SPREAD_FAR ? 2 : 1;
    return weight;
}

// Its walking sprite's faces' drawn rows (Wanderer's faceTop), a face for each facing: its animation's first, by its
// sprite's animation set (one a direction, or a person's, whose walk is past its first 8)
static void Wanderers_ReadFaces(Field *field, Wanderer *wanderer, const FieldActorConfig *config) {
    const FieldBillboardAnimSet *set = &FIELD_BILLBOARD_ANIM_SETS[config->spriteControllerType];
    u16 faces[4];
    u32 height;
    u32 d;

    for (d = 0; d < 4; d++) {
        u32 anim = wanderer->byDirection ? d : d + 2 * 4;

        faces[d] = anim < set->count && set->animations[anim][0].face < BILLBOARD_ACTOR_ANIM_CMD_GOTO
                       ? set->animations[anim][0].face
                       : 0;
    }
    wanderer->faceHeight = 0;
    if (PaperWhite2_ActorSprite_GetFaceRows(field->actorSystem, config, faces, 4, wanderer->faceTop,
                                            wanderer->faceBottom, &height)) {
        wanderer->faceHeight = (u8)height;
    }
}

// The rows of its walking sprite's frame over its head as it's drawn now: its facing's face's first drawn row, and the
// water's cut in whole rows (as the billboard's) while it sits in the water; 0 where its faces couldn't be read
static u32 Wanderers_HeadRows(const Wanderer *wanderer) {
    u32 rows = wanderer->faceTop[wanderer->facing];

    if (wanderer->faceHeight == 0) {
        return 0;
    }
    if (Wanderers_IsInWater(wanderer) && wanderer->state != WANDERER_LANDING && wanderer->state != WANDERER_FLYING) {
        rows += wanderer->waterCut[wanderer->facing];
    }
    return rows < wanderer->faceHeight ? rows : wanderer->faceHeight - 1;
}

// The rows of its walking sprite's frame the water cuts off one on water, by facing: the empty rows under its face's
// drawn ones, and its species' water cut for that facing in pixels, or by default WANDERER_WATER_CUT of its drawn rows
// (none for one hovering over the water)
static void Wanderers_SetWaterCut(Wanderer *wanderer) {
    u8 pixels[4];
    u32 d;

    PaperWhite2_Encounters_GetSpeciesWaterCut(wanderer->param.species, pixels);
    for (d = 0; d < 4; d++) {
        u32 top = wanderer->faceTop[d];
        u32 bottom = wanderer->faceBottom[d];
        u32 rows = wanderer->faceHeight - 1 - bottom;

        if (!Wanderers_IsInWater(wanderer) || Wanderers_IsHovering(wanderer) || wanderer->faceHeight == 0) {
            wanderer->waterCut[d] = 0;
            continue;
        }
        rows += pixels[d] != ENCOUNTERS_WATER_CUT_DEFAULT
                    ? pixels[d]
                    : ((bottom - top + 1) * WANDERER_WATER_CUT + FX32_HALF) >> FX32_SHIFT;
        wanderer->waterCut[d] = (u8)(rows < wanderer->faceHeight ? rows : wanderer->faceHeight);
    }
}

// The share of its walking sprite's frame the water cuts off it as it faces now (FX32_ONE the whole), or
// WANDERER_WATER_CUT_FRAME where its faces couldn't be read; 0 where it isn't in the water
static fx32 Wanderers_WaterCutShare(const Wanderer *wanderer) {
    if (!Wanderers_IsInWater(wanderer) || Wanderers_IsHovering(wanderer)) {
        return 0;
    }
    if (wanderer->faceHeight == 0) {
        return WANDERER_WATER_CUT_FRAME;
    }
    return wanderer->waterCut[wanderer->facing] * FX32_ONE / wanderer->faceHeight;
}

// A drawn wanderer's billboard asked for in its actor slot (its sprite loads over the next frames), its own palette,
// varied by its PID, asked for first so that the load keeps the sprite's colours; FALSE where its sprite can't load.
// Where its species has a flying sprite that can load, that one's billboard too, shown while it swoops in to land (as
// it starts, where it's landing) and as it flies away, with its own palette in its own slot (ACTOR_PALETTE_FLY)
static BOOL Wanderers_Show(Field *field, Wanderer *wanderer, s8 slot, const FieldActorConfig *known) {
    FieldActorConfig config;
    FieldActorConfig flyConfig;
    u16 flyCode = Wanderers_FlyCode(wanderer);
    VecFx32 at;

    if (!FldBillboardActor_CanLoadObjCode(field->actorSystem, wanderer->objCode)) {
        return FALSE;
    }
    // (its config as its spawn read it, where it's given: read again, it's the same)
    if (known != NULL) {
        config = *known;
    } else {
        GetNPCMdlInfoForOBJCODE(field->actorSystem, wanderer->objCode, &config);
    }
    if (config.uid != wanderer->objCode) {
        return FALSE;
    }
    wanderer->actor = slot;
    wanderer->loading = TRUE;
    wanderer->loadTimer = WANDERER_LOAD_FRAMES;
    wanderer->anim = 0xffff;
    wanderer->hidden = FALSE;
    wanderer->grass = NULL;
    wanderer->billboard[1] = BILLBOARD_ACTOR_NONE;
    wanderer->flyBillboard[1] = BILLBOARD_ACTOR_NONE;
    wanderer->hasFly = FALSE;
    if (flyCode != 0 && FldBillboardActor_CanLoadObjCode(field->actorSystem, flyCode)) {
        GetNPCMdlInfoForOBJCODE(field->actorSystem, flyCode, &flyConfig);
        if (flyConfig.uid == flyCode) {
            wanderer->hasFly = TRUE;
            wanderer->flyByDirection =
                FIELD_BILLBOARD_ANIM_SETS[flyConfig.spriteControllerType].count < WANDERER_ANIM_PERSON;
        }
    }
    wanderer->inFlight = wanderer->hasFly && wanderer->state == WANDERER_LANDING;
    ConvGXZToVector(wanderer->x, wanderer->z, &at);
    at.y = wanderer->state == WANDERER_RISING    ? wanderer->y - WANDERER_RISE_DEPTH
           : wanderer->state == WANDERER_LANDING ? wanderer->y + WANDERER_FLY_HEIGHT
                                                 : wanderer->y;
    PaperWhite2_ActorPalettes_Set((u32)slot, wanderer->objCode, wanderer->param.species, wanderer->param.pid,
                                  wanderer->shiny);
    if (wanderer->hasFly) {
        PaperWhite2_ActorPalettes_Set(ACTOR_PALETTE_FLY + (u32)slot, flyCode, wanderer->param.species,
                                      wanderer->param.pid, wanderer->shiny);
    }
    // (its faces, for its water cut and its bubbles, read next frame, the first of its load: it isn't drawn till then)
    wanderer->faceHeight = 0;
    sWanderers.facesWanted[slot] = TRUE;
    FldBillboardActor_AddActorPosOrReserve(field->actorSystem, &config, wanderer->billboard, &at, NULL, NULL,
                                           func_ov012_02166fc0(field->actorSystem));
    if (wanderer->hasFly) {
        FldBillboardActor_AddActorPosOrReserve(field->actorSystem, &flyConfig, wanderer->flyBillboard, &at, NULL, NULL,
                                               func_ov012_02166fc0(field->actorSystem));
    }
    return TRUE;
}

// One of the ways set in a mask of count bits, at random; fallback where none is
static u32 Wanderers_PickStyle(u32 mask, u32 count, u32 fallback) {
    u32 set = 0;
    u32 pick;
    u32 i;

    for (i = 0; i < count; i++) {
        if (mask & (1 << i)) {
            set++;
        }
    }
    if (set == 0) {
        return fallback;
    }
    pick = GFL_RandomLC(set);
    for (i = 0; i < count; i++) {
        if ((mask & (1 << i)) && pick-- == 0) {
            break;
        }
    }
    return i;
}

// A free actor slot, or WANDERER_NONE
static s8 Wanderers_FreeSlot(void) {
    Wanderer *list = Wanderers_List();
    u32 used = 0;
    s8 slot;
    u32 i;

    for (i = 0; i < WANDERER_RECORDS; i++) {
        if (list[i].state != WANDERER_FREE && list[i].actor != WANDERER_NONE) {
            used |= 1 << list[i].actor;
        }
    }
    for (slot = 0; slot < WANDERER_ACTORS; slot++) {
        if (!(used & (1 << slot))) {
            return slot;
        }
    }
    return WANDERER_NONE;
}

// One more at a tile: the Pokémon a step there would bring, coming in one of its species' ways where it's in view (if
// its sprite can load now: rising out of its grass, swooping in to land from the distance, or appearing in a sparkle),
// else standing there, data only until the player comes near. FALSE where none came
static BOOL Wanderers_Spawn(Field *field, Wanderer *wanderer, s16 x, s16 z, fx32 y, u32 type, BOOL inView) {
    FieldActorConfig config;
    u16 sprite;
    u16 flySprite;
    u8 gender;
    BOOL shiny;
    s8 slot = WANDERER_NONE;
    u32 tile;
    u32 overworld;
    u32 styles;
    u32 arrival;

    if (inView) {
        slot = Wanderers_FreeSlot();
        if (slot == WANDERER_NONE) {
            return FALSE;
        }
    }
    MI_CpuFill8(wanderer, 0, sizeof(Wanderer));
    wanderer->actor = WANDERER_NONE;
    wanderer->shadow = BILLBOARD_ACTOR_NONE;
    wanderer->flyBillboard[1] = BILLBOARD_ACTOR_NONE;
    if (!EventWildBattleCall_PickWanderer(Field_GetEncountSystem(field), type, &wanderer->param, &gender, &shiny)) {
        return FALSE;
    }
    wanderer->tier = PaperWhite2_Encounters_GetPickedTier();
    wanderer->objCode = PaperWhite2_FollowingCodeFor(field->actorSystem, wanderer->param.species, wanderer->param.form,
                                                     gender, (u8)shiny);
    // Its species' own walking sprite, where it has one (a walking sheet takes its battle group's colours, shiny ones
    // too; but a shiny one keeps its follower sprite where the walking sheet opts out of them)
    if (PaperWhite2_Encounters_GetSpeciesSprites(wanderer->param.species, &sprite, &flySprite) && sprite != 0 &&
        (!shiny || PaperWhite2_ActorPalettes_HasBattleColors(field->actorSystem, sprite))) {
        wanderer->objCode = sprite;
    }
    if (wanderer->objCode == 0) {
        return FALSE;
    }
    GetNPCMdlInfoForOBJCODE(field->actorSystem, wanderer->objCode, &config);
    if (config.uid != wanderer->objCode) {
        return FALSE;
    }
    overworld = PaperWhite2_Encounters_GetSpeciesOverworld(wanderer->param.species);
    wanderer->x = x;
    wanderer->z = z;
    wanderer->y = y;
    wanderer->encType = (u8)type;
    wanderer->shiny = (u8)shiny;
    wanderer->wanders = (overworld >> ENCOUNTERS_WANDERS_SHIFT) & ENCOUNTERS_WANDERS_MASK;
    wanderer->noGrass = (overworld & ENCOUNTERS_NO_GRASS) != 0;
    styles = PaperWhite2_Encounters_GetSpeciesStyles(wanderer->param.species);
    wanderer->leaves = (u8)(styles & ENCOUNTERS_LEAVES_MASK);
    wanderer->arrives = (u8)((styles >> ENCOUNTERS_ARRIVES_SHIFT) & ENCOUNTERS_ARRIVES_MASK);
    tile = Wanderers_TileType(field, x, z, y);
    // (one on water rises out of it, with no dust)
    wanderer->puff =
        type != ENCTYPE_SURF && (tile == TILE_TYPE_NONE || !(GetTileFlags(tile) & WANDERER_TILE_FLAG_GRASS));
    wanderer->sunk = (u8)Wanderers_IsDeepSand(wanderer, tile);
    wanderer->footprint = config.footprintType;
    wanderer->facing = (u8)GFL_RandomLC(4);
    wanderer->life = WANDERER_LIFE_MIN + GFL_RandomLC(WANDERER_LIFE_SPAN);
    wanderer->gender = gender;
    // (only a passive one may be friendly)
    if (wanderer->wanders == ENCOUNTERS_WANDERS_PASSIVE && GFL_RandomLC(100) < WANDERER_FRIENDLY_PERCENT) {
        wanderer->friendly = TRUE;
        wanderer->life += WANDERER_FRIENDLY_LIFE_MORE;
    }
    wanderer->byDirection = FIELD_BILLBOARD_ANIM_SETS[config.spriteControllerType].count < WANDERER_ANIM_PERSON;
    if (!inView) {
        wanderer->state = WANDERER_IDLE;
        wanderer->timer = WANDERER_PAUSE_MIN + GFL_RandomLC(WANDERER_PAUSE_SPAN);
        return TRUE;
    }
    arrival = Wanderers_PickStyle(wanderer->arrives, ENCOUNTERS_ARRIVES_COUNT,
                                  wanderer->noGrass ? ENCOUNTERS_ARRIVES_LAND : ENCOUNTERS_ARRIVES_RISE);
    // (where no way in is clear of the terrain round it, it appears in a sparkle instead)
    if (arrival == ENCOUNTERS_ARRIVES_LAND &&
        !Wanderers_PickFlight(
            field, wanderer,
            (u16)(DEG_TO_IDX(GFL_RandomLC(2 * WANDERER_LAND_SPREAD + 1)) - DEG_TO_IDX(WANDERER_LAND_SPREAD)), TRUE)) {
        arrival = ENCOUNTERS_ARRIVES_APPEAR;
    }
    switch (arrival) {
    case ENCOUNTERS_ARRIVES_LAND:
        wanderer->state = WANDERER_LANDING;
        wanderer->timer = WANDERER_LAND_FRAMES;
        // (facing the way it flies in, from its heading back to its tile)
        wanderer->facing = Wanderers_DirTo(-FX_SinIdx(wanderer->heading), FX_CosIdx(wanderer->heading));
        break;
    case ENCOUNTERS_ARRIVES_APPEAR:
        wanderer->state = WANDERER_APPEARING;
        wanderer->timer = WANDERER_TELEPORT_FRAMES;
        break;
    default:
        wanderer->state = WANDERER_RISING;
        wanderer->timer = WANDERER_RISE_FRAMES;
        break;
    }
    if (!Wanderers_Show(field, wanderer, slot, &config)) {
        wanderer->state = WANDERER_FREE;
        return FALSE;
    }
    return TRUE;
}

// A free record while the population is short of WANDERER_POPULATION (those leaving at a seam aside, whose records
// are spare), or else the one of the population farthest from the player outside the area (which is let go of); NULL
// where every one is in the area
static Wanderer *Wanderers_FreeRecord(Field *field) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    Wanderer *list = Wanderers_List();
    Wanderer *unused = NULL;
    Wanderer *farthest = NULL;
    s32 farthestDistance = WANDERER_AREA;
    u32 count = 0;
    u32 i;

    for (i = 0; i < WANDERER_RECORDS; i++) {
        s32 d;

        if (list[i].state == WANDERER_FREE) {
            if (unused == NULL) {
                unused = &list[i];
            }
            continue;
        }
        if (list[i].leaving) {
            continue;
        }
        count++;
        d = Wanderers_Distance(list[i].x - GetGPosX(player), list[i].z - GetGPosZ(player));
        if (d > farthestDistance && list[i].actor == WANDERER_NONE) {
            farthestDistance = d;
            farthest = &list[i];
        }
    }
    if (unused != NULL && count < WANDERER_POPULATION) {
        return unused;
    }
    if (farthest != NULL) {
        Wanderers_Remove(field->actorSystem, farthest);
    }
    return farthest;
}

// The sweep's end: how many the area wants, and as many more as it lacks (one a band) at the tiles picked, from the
// next frame on, one a frame (Wanderers_SpawnNext; a spawn reads the encounter's Pokémon and its sprite's config, about
// half a frame's time, and three in one frame missed frames)
static void Wanderers_SweepEnd(Field *field) {
    Wanderer *list = Wanderers_List();
    FieldActor *player = FieldPlayer_GetActor(field->player);
    u32 count = 0;
    u32 i;

    // (the bands from a random one, so that none is always first)
    sWanderers.spawnFirst = (u8)GFL_RandomLC(WANDERER_SWEEP_BANDS);
    sWanderers.target =
        sWanderers.sweepGrass == 0 ? 0 : (sWanderers.sweepGrass + WANDERER_TILES_EACH - 1) / WANDERER_TILES_EACH;
    if (sWanderers.target > WANDERER_POPULATION) {
        sWanderers.target = WANDERER_POPULATION;
    }
    for (i = 0; i < WANDERER_RECORDS; i++) {
        if (list[i].state != WANDERER_FREE && !list[i].leaving &&
            Wanderers_Distance(list[i].x - GetGPosX(player), list[i].z - GetGPosZ(player)) <= WANDERER_AREA) {
            count++;
        }
    }
    sWanderers.spawnCount = (u8)count;
    sWanderers.spawnBand = 0;
    sWanderers.spawning = count < sWanderers.target;
}

// The sweep's end's next spawn at the tiles picked, each checked again (the player and the others may have moved since,
// over the frames too): the bands from the first taken in turn, those with nothing to spawn passed over in the same
// frame. TRUE where it tried one (the frame's spawn), FALSE where they're done without one
static BOOL Wanderers_SpawnNext(Field *field) {
    while (sWanderers.spawnBand < WANDERER_SWEEP_BANDS && sWanderers.spawnCount < sWanderers.target) {
        WandererPick *pick = &sWanderers.picks[(sWanderers.spawnFirst + sWanderers.spawnBand) % WANDERER_SWEEP_BANDS];
        Wanderer *wanderer;
        BOOL inView;

        sWanderers.spawnBand++;
        if (pick->total == 0 || Wanderers_SpawnWeight(field, pick->x, pick->z, pick->y, &inView) == 0) {
            continue;
        }
        wanderer = Wanderers_FreeRecord(field);
        if (wanderer == NULL) {
            break;
        }
        if (Wanderers_Spawn(field, wanderer, pick->x, pick->z, pick->y, pick->encType, inView)) {
            sWanderers.spawnCount++;
            if (inView) {
                sWanderers.spawnTimer = WANDERER_SPAWN_MIN + GFL_RandomLC(WANDERER_SPAWN_SPAN);
            }
        }
        return TRUE;
    }
    sWanderers.spawning = FALSE;
    return FALSE;
}

// A row of the sweep: each tile of the zone's grass counted, and one picked by weight for its band
static void Wanderers_SweepRow(Field *field, fx32 near) {
    s16 z = sWanderers.sweepZ - WANDERER_AREA + sWanderers.sweepRow;
    WandererPick *pick = &sWanderers.picks[sWanderers.sweepRow / WANDERER_BAND_ROWS];
    u16 zone = PaperWhite2_WandererStore()->zone;
    BOOL bySpawnTiles = sWanderers.treeState == WANDERER_TREES_READ && Wanderers_IsTerrainOfChunks(field);
    s16 dx;

    for (dx = -WANDERER_AREA; dx <= WANDERER_AREA; dx++) {
        s16 x = sWanderers.sweepX + dx;
        fx32 ground;
        u32 encType;
        BOOL inView;
        u32 weight;

        // (a tile with no grass or reachable water on any layer counts for nothing, its terrain unread)
        if (bySpawnTiles && !Wanderers_IsSpawnTile(field, x, z)) {
            continue;
        }
        if (!Wanderers_TileAt(field, x, z, near, &ground, &encType) ||
            (encType != ENCTYPE_GRASS && encType != ENCTYPE_GRASS_RARE && encType != ENCTYPE_SURF) ||
            !Wanderers_IsInZone(field, x, z, zone)) {
            continue;
        }
        // (water only where the player can reach it: neither appearing nor counting on the open sea)
        if (encType == ENCTYPE_SURF && !Wanderers_IsReachableWater(field, x, z)) {
            continue;
        }
        // (water, a surf tile, counts for less: lakes are wide)
        if (encType != ENCTYPE_SURF || (x + z) % WANDERER_WATER_TILES_EACH == 0) {
            sWanderers.sweepGrass++;
        }
        weight = Wanderers_SpawnWeight(field, x, z, ground, &inView);
        if (weight == 0) {
            continue;
        }
        pick->total += weight;
        if (GFL_RandomLC(pick->total) < weight) {
            pick->x = x;
            pick->z = z;
            pick->y = ground;
            pick->encType = (u8)encType;
            pick->inView = (u8)inView;
        }
    }
}

// The sweep a frame on: its rows for the frame, and at its end the spawns (one a frame from the next, and no rows while
// they're on, as the next sweep picks its tiles again) and then the next sweep from the player's tile
static void Wanderers_Sweep(Field *field) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    u32 rows = sWanderers.sweeps < WANDERER_FILL_SWEEPS ? WANDERER_SWEEP_ROWS_FILL : WANDERER_SWEEP_ROWS;
    VecFx32 at;

    // (not in a frame that read the tree member: the spawn waits for the next)
    if (sWanderers.spawning && (sWanderers.treeRead || Wanderers_SpawnNext(field))) {
        return;
    }
    FieldPlayer_GetWPos(field->player, &at);
    while (rows-- != 0) {
        if (!sWanderers.sweeping || sWanderers.sweepRow >= WANDERER_AREA_ROWS) {
            if (sWanderers.sweeping) {
                Wanderers_SweepEnd(field);
                if (sWanderers.sweeps < WANDERER_FILL_SWEEPS) {
                    sWanderers.sweeps++;
                }
                if (sWanderers.spawning) {
                    sWanderers.sweeping = FALSE;
                    return;
                }
            }
            sWanderers.sweeping = TRUE;
            MI_CpuFill8(sWanderers.picks, 0, sizeof(sWanderers.picks));
            sWanderers.sweepX = GetGPosX(player);
            sWanderers.sweepZ = GetGPosZ(player);
            sWanderers.sweepRow = 0;
            sWanderers.sweepGrass = 0;
        }
        Wanderers_SweepRow(field, at.y);
        sWanderers.sweepRow++;
    }
}

// A tile's walk and a pause between steps, faster for one going for the player
static u16 Wanderers_WalkFrames(const Wanderer *wanderer) {
    return wanderer->fast ? WANDERER_FAST_WALK_FRAMES : WANDERER_WALK_FRAMES;
}

// A run's speed by the player's pace (WANDERER_PACE_*), for a species of normal and of fast flee speed, in
// WANDERER_RUN_UNIT parts of a tile a frame: a fifth faster than the player, and half as fast again
static const u8 sRunSpeeds[WANDERER_PACE_COUNT][2] = {
    { 9, 11 },
    { 18, 22 },
    { 36, 45 },
};

// Its species' flee speed (ENCOUNTERS_FLEE_*)
static u32 Wanderers_FleeSpeed(const Wanderer *wanderer) {
    return (PaperWhite2_Encounters_GetSpeciesOverworld(wanderer->param.species) >> ENCOUNTERS_FLEE_SHIFT) &
           ENCOUNTERS_FLEE_MASK;
}

// A run's speed, in WANDERER_RUN_UNIT parts of a tile a frame, by the player's pace it keeps ahead of and its species'
// flee speed
static u32 Wanderers_RunSpeed(const Wanderer *wanderer) {
    u32 flee = Wanderers_FleeSpeed(wanderer);

    if (flee == ENCOUNTERS_FLEE_SLOW) {
        return WANDERER_RUN_SPEED_SLOW;
    }
    return sRunSpeeds[sWanderers.fleePace[wanderer->actor]][flee == ENCOUNTERS_FLEE_FAST];
}

// Whether an action command is a step of base's, in one of the four directions
static BOOL Wanderers_IsStep(u16 acmd, u16 base) {
    return acmd >= base && acmd < base + 4;
}

// How the player moves now (WANDERER_PACE_*): riding the bicycle, else by the step it takes (a run's or a surf's 4
// frames a tile, or a slide's 2), else pace, where it takes none now (it stands or turns)
static u8 Wanderers_PlayerPace(Field *field, u8 pace) {
    u16 acmd = FldAct_GetAcmd(FieldPlayer_GetActor(field->player));

    if (FieldPlayer_GetExState(field->player) == FLD_PLAYER_EXSTATE_CYCLING || Wanderers_IsStep(acmd, ACMD_WALK_2F) ||
        Wanderers_IsStep(acmd, ACMD_WALK_3F)) {
        return WANDERER_PACE_BIKE;
    }
    if (Wanderers_IsStep(acmd, ACMD_WALK_4F) || Wanderers_IsStep(acmd, ACMD_DASH) ||
        Wanderers_IsStep(acmd, ACMD_WALK_UPHILL_4F) || Wanderers_IsStep(acmd, ACMD_DASH_UPHILL)) {
        return WANDERER_PACE_RUN;
    }
    if (Wanderers_IsStep(acmd, ACMD_WALK_8F) || Wanderers_IsStep(acmd, ACMD_WALK_7F) ||
        Wanderers_IsStep(acmd, ACMD_WALK_UPHILL_8F) || Wanderers_IsStep(acmd, ACMD_WALK_16F)) {
        return WANDERER_PACE_WALK;
    }
    return pace;
}

static u16 Wanderers_Pause(const Wanderer *wanderer) {
    return wanderer->fast ? WANDERER_FAST_PAUSE_MIN + GFL_RandomLC(WANDERER_FAST_PAUSE_SPAN)
                          : WANDERER_PAUSE_MIN + GFL_RandomLC(WANDERER_PAUSE_SPAN);
}

// Whether a Repel keeps a wanderer away: one is on, and it's weaker than the first Pokémon that can battle, as a
// Repel keeps a step's away (enc_pokeset.c)
static BOOL Wanderers_IsRepelled(Field *field, const Wanderer *wanderer) {
    PokeParty *party = GameData_GetParty(field->gameData);

    if (EncountSave_IsRepelDepleted(SaveControl_GetEncountSave(GameData_GetSaveControl(field->gameData)))) {
        return FALSE;
    }
    return wanderer->param.level <
           PokeParty_GetParam(PokeParty_GetPkm(party, PokeParty_GetFirstBattleReady(party)), PKM_PARAM_LEVEL, NULL);
}

// A step started onto the next tile a way (walking, or running off): the mark it leaves on the tile it starts from, and
// how it stands on the one it goes to, as an actor's are from its step's start. A walk's frames count down; a run's
// part of a tile goes on from the last (Wanderers_TickRun)
static void Wanderers_StartStep(Field *field, Wanderer *wanderer, u8 dir, s16 x, s16 z, fx32 ground, u8 state) {
    Footmark_StartAt(field->fieldEffects, wanderer->x, wanderer->z, wanderer->y,
                     Wanderers_FootmarkKind(wanderer, Wanderers_TileType(field, wanderer->x, wanderer->z, wanderer->y),
                                            GameData_GetSeason(field->gameData)),
                     dir, wanderer->facing);
    wanderer->sunk = (u8)Wanderers_IsDeepSand(wanderer, Wanderers_TileType(field, x, z, ground));
    wanderer->facing = dir;
    wanderer->toX = x;
    wanderer->toZ = z;
    wanderer->toY = ground;
    wanderer->state = state;
    if (state != WANDERER_RUNNING) {
        wanderer->timer = Wanderers_WalkFrames(wanderer);
    }
    // Its grass as an actor's is, on one tile only: going down or sideways it leaves the tile it starts from at once
    // for the one it walks to; going up it keeps it until it arrives (Wanderers_Arrive)
    if (dir != DIR_UP) {
        Wanderers_DeleteGrass(&wanderer->grass);
        wanderer->grass = Wanderers_Grass(field, wanderer, x, z, ground, TRUE);
    }
}

// A step's end, on the tile it walked to (going up, its grass moves there now)
static void Wanderers_Arrive(Field *field, Wanderer *wanderer) {
    wanderer->x = wanderer->toX;
    wanderer->z = wanderer->toZ;
    wanderer->y = wanderer->toY;
    if (wanderer->facing == DIR_UP) {
        Wanderers_DeleteGrass(&wanderer->grass);
        wanderer->grass = Wanderers_Grass(field, wanderer, wanderer->x, wanderer->z, wanderer->y, TRUE);
    }
}

// A touch, waiting for the player to be free (PaperWhite2_WanderersGridEvent): the wanderer of record index is held
// still, and its touch goes as kind says (WANDERER_TOUCH_*)
static void Wanderers_Touch(Wanderer *wanderer, s32 index, BOOL touchedPlayer, u8 kind) {
    wanderer->state = WANDERER_TOUCHED;
    sWanderers.touch = (s8)index;
    sWanderers.touchWait = 0;
    sWanderers.touchedPlayer = (u8)touchedPlayer;
    sWanderers.touchKind = kind;
}

// A step tried, in an order by how it wanders: at random; toward the player when it's an aggressive one near enough
// (faster); away from it when it's a passive one near or one a Repel keeps away; a friendly one, or one met that
// stayed, at random, never into the player (it waits to be met). Onto a free tile of its grass clear of the NPCs (or,
// near one, away from it), or into the player, which touches it (not one that keeps away)
static void Wanderers_Step(Field *field, Wanderer *wanderer, s32 index) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    s32 px = GetGPosX(player);
    s32 pz = GetGPosZ(player);
    s32 distance = Wanderers_Abs(wanderer->x - px) + Wanderers_Abs(wanderer->z - pz);
    u8 behind = (u8)(GetActorFaceDir(player) ^ 1);
    BOOL repelled = Wanderers_IsRepelled(field, wanderer);
    s32 npcHere = Wanderers_NearestNPC(field, wanderer->x, wanderer->z);
    // (a friendly one, or one met that stayed, is at ease with the player)
    BOOL atEase = wanderer->friendly || wanderer->met;
    u32 wanders = atEase ? ENCOUNTERS_WANDERS_RANDOM : repelled ? ENCOUNTERS_WANDERS_PASSIVE : wanderer->wanders;
    u32 first = GFL_RandomLC(4);
    u8 order[4];
    s32 after[4];
    s32 npc;
    u32 i;
    u32 j;

    if ((wanders == ENCOUNTERS_WANDERS_AGGRESSIVE && distance > WANDERER_NOTICE) ||
        (wanders == ENCOUNTERS_WANDERS_PASSIVE && distance > WANDERER_FLEE)) {
        wanders = ENCOUNTERS_WANDERS_RANDOM;
    }
    wanderer->fast = wanders == ENCOUNTERS_WANDERS_AGGRESSIVE;
    // The directions from a random one, sorted for a chase or a flight by the distance each leaves (nearest first, or
    // farthest)
    for (i = 0; i < 4; i++) {
        order[i] = (u8)((first + i) & 3);
        after[i] =
            Wanderers_Abs(wanderer->x + DIR_DX[order[i]] - px) + Wanderers_Abs(wanderer->z + DIR_DZ[order[i]] - pz);
    }
    if (wanders != ENCOUNTERS_WANDERS_RANDOM) {
        for (i = 1; i < 4; i++) {
            for (j = i; j > 0 &&
                        (wanders == ENCOUNTERS_WANDERS_AGGRESSIVE ? after[j] < after[j - 1] : after[j] > after[j - 1]);
                 j--) {
                u8 dir = order[j];
                s32 d = after[j];

                order[j] = order[j - 1];
                after[j] = after[j - 1];
                order[j - 1] = dir;
                after[j - 1] = d;
            }
        }
    }
    for (i = 0; i < 4; i++) {
        u8 dir = order[i];
        s16 x = wanderer->x + DIR_DX[dir];
        s16 z = wanderer->z + DIR_DZ[dir];
        fx32 ground;
        u32 encType;

        // A chase doesn't step away, and a flight doesn't step closer
        if ((wanders == ENCOUNTERS_WANDERS_AGGRESSIVE && after[i] > distance) ||
            (wanders == ENCOUNTERS_WANDERS_PASSIVE && after[i] < distance)) {
            break;
        }
        if (Wanderers_IsPlayer(field, x, z)) {
            if (wanders == ENCOUNTERS_WANDERS_PASSIVE || atEase) {
                continue;
            }
            wanderer->facing = dir;
            Wanderers_Touch(wanderer, index, TRUE, WANDERER_TOUCH_BATTLE);
            return;
        }
        // Never onto the tile behind the player, where the follower walks; and, but for a chase, never beside it
        if ((x == px + DIR_DX[behind] && z == pz + DIR_DZ[behind]) ||
            (wanders != ENCOUNTERS_WANDERS_AGGRESSIVE && Wanderers_IsNearPlayer(field, x, z))) {
            continue;
        }
        if (!Wanderers_TileAt(field, x, z, wanderer->y, &ground, &encType) || encType != wanderer->encType ||
            Wanderers_Abs(ground - wanderer->y) > WANDERER_STEP_HEIGHT || Wanderers_IsTaken(field, wanderer, x, z)) {
            continue;
        }
        // Never within WANDERER_NPC_CLEAR of an NPC, but away from one it's already near
        npc = Wanderers_NearestNPC(field, x, z);
        if (npc <= WANDERER_NPC_CLEAR && npc <= npcHere) {
            continue;
        }
        Wanderers_StartStep(field, wanderer, dir, x, z, ground, WANDERER_WALKING);
        return;
    }
    wanderer->timer = Wanderers_Pause(wanderer);
}

// Whether one running off may step from a tile (its own, or one of its path's, of the tile type here) onto the next a
// way, as an actor's step may: ground there, not too high or low, no wall or water, nothing that keeps an actor from
// leaving the tile that way or from entering the next (ledges and the like), and free of the player, the actors and
// the other wanderers; its ground there. A run's search makes many of these, so the next tile's is one terrain query
static BOOL Wanderers_CanRunTo(Field *field, const Wanderer *wanderer, s16 fromX, s16 fromZ, fx32 fromY, u32 here,
                               u8 dir, fx32 *ground) {
    s16 x = fromX + DIR_DX[dir];
    s16 z = fromZ + DIR_DZ[dir];
    u32 tile;

    if (!Wanderers_Layer(field, x, z, fromY, ground, &tile) || Wanderers_Abs(*ground - fromY) > WANDERER_STEP_HEIGHT) {
        return FALSE;
    }
    if (tile == TILE_TYPE_NONE || MapTile_BlocksCollision(tile) || (GetTileFlags(tile) & TILE_FLAG_WATER)) {
        return FALSE;
    }
    // (DIR_UP and DIR_DOWN, DIR_LEFT and DIR_RIGHT are each other's: entering a tile one way is leaving it the other)
    if ((here != TILE_TYPE_NONE && TILE_EXIT_CHECKS[dir](GetTileClass(here))) ||
        TILE_EXIT_CHECKS[dir ^ 1](GetTileClass(tile))) {
        return FALSE;
    }
    return !Wanderers_IsPlayer(field, x, z) && !Wanderers_IsTaken(field, wanderer, x, z);
}

// A slow one's next tile started: of the tiles it may run to, the one farthest from the player (from a random way, for
// ties), never nearer it. FALSE where there's none
static BOOL Wanderers_RunStep(Field *field, Wanderer *wanderer) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    s32 px = GetGPosX(player);
    s32 pz = GetGPosZ(player);
    s32 best = Wanderers_Abs(wanderer->x - px) + Wanderers_Abs(wanderer->z - pz);
    u32 here = Wanderers_TileType(field, wanderer->x, wanderer->z, wanderer->y);
    u32 start = GFL_RandomLC(4);
    s32 bestDir = -1;
    fx32 bestGround = 0;
    u32 i;

    for (i = 0; i < 4; i++) {
        u8 dir = (u8)((start + i) & 3);
        s16 x = wanderer->x + DIR_DX[dir];
        s16 z = wanderer->z + DIR_DZ[dir];
        s32 after = Wanderers_Abs(x - px) + Wanderers_Abs(z - pz);
        fx32 ground;

        if (after < best || (after == best && bestDir >= 0) ||
            !Wanderers_CanRunTo(field, wanderer, wanderer->x, wanderer->z, wanderer->y, here, dir, &ground)) {
            continue;
        }
        best = after;
        bestDir = dir;
        bestGround = ground;
    }
    if (bestDir < 0) {
        return FALSE;
    }
    Wanderers_StartStep(field, wanderer, (u8)bestDir, wanderer->x + DIR_DX[bestDir], wanderer->z + DIR_DZ[bestDir],
                        bestGround, WANDERER_RUNNING);
    return TRUE;
}

// Whether a tree tile may be run into by one fleeing from a tile, by where the player stood as the run started and
// where it is now: no nearer the first than the runner, at least WANDERER_TREE_CLEAR tiles from the second
static BOOL Wanderers_IsTreeAway(Field *field, const Wanderer *wanderer, s32 x, s32 z) {
    FieldActor *player = FieldPlayer_GetActor(field->player);

    return Wanderers_Abs(x - sWanderers.searchX) + Wanderers_Abs(z - sWanderers.searchZ) >=
               Wanderers_Abs(wanderer->x - sWanderers.searchX) + Wanderers_Abs(wanderer->z - sWanderers.searchZ) &&
           Wanderers_Distance(x - GetGPosX(player), z - GetGPosZ(player)) >= WANDERER_TREE_CLEAR;
}

// The tree a run heads for, by chance (sWanderers.treeX and treeZ): of the tree tiles at most WANDERER_TREE_STEPS steps
// from the runner to the tile beside them that it may run into (Wanderers_IsTreeAway), the nearest (from a random
// start, for ties), taken at its distance's chance (WANDERER_TREE_CHANCE); FALSE where there's none or it isn't taken.
// The search's start (sWanderers.searchX and searchZ) must be set
static BOOL Wanderers_PickTree(Field *field, const Wanderer *wanderer) {
    s32 reach = WANDERER_TREE_STEPS + 1;
    s32 best = reach + 1;
    s32 flip = GFL_RandomLC(2) ? 1 : -1;
    s32 dx;
    s32 dz;

    for (dz = -reach; dz <= reach; dz++) {
        for (dx = -reach; dx <= reach; dx++) {
            s32 steps = Wanderers_Abs(dx) + Wanderers_Abs(dz);
            s32 x = wanderer->x + flip * dx;
            s32 z = wanderer->z + flip * dz;

            if (steps == 0 || steps >= best || !Wanderers_IsTree(field, x, z) ||
                !Wanderers_IsTreeAway(field, wanderer, x, z)) {
                continue;
            }
            best = steps;
            sWanderers.treeX = (s16)x;
            sWanderers.treeZ = (s16)z;
        }
    }
    // (the steps to the tile beside it)
    return best <= reach && (s32)GFL_RandomLC(100) < WANDERER_TREE_CHANCE - WANDERER_TREE_CHANCE_FALL * (best - 2);
}

// A run's path search started, for one at a time: its goal a little past the screen's tiles round the player, straight
// away from the player through the wanderer (the player's facing breaking a tie), or a tree near it, by chance
// (Wanderers_PickTree)
static void Wanderers_StartSearch(Field *field, Wanderer *wanderer) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    u8 facing = (u8)GetActorFaceDir(player);
    s32 px = GetGPosX(player);
    s32 pz = GetGPosZ(player);
    // (twice the way from the player, plus its facing: never none, as one of the facing's is odd)
    s32 vx = 2 * (wanderer->x - px) + DIR_DX[facing];
    s32 vz = 2 * (wanderer->z - pz) + DIR_DZ[facing];
    s32 reachX = WANDERER_SCREEN_X + WANDERER_RUN_PAST + 1;
    s32 reachZ = WANDERER_SCREEN_Z + WANDERER_RUN_PAST + 1;
    s32 across = Wanderers_Abs(vx) * reachZ > Wanderers_Abs(vz) * reachX ? Wanderers_Abs(vx) * reachZ
                                                                         : Wanderers_Abs(vz) * reachX;
    WandererNode *first = &sWanderers.nodes[0];

    sWanderers.search = (s8)(wanderer - Wanderers_List());
    sWanderers.searchX = (s16)px;
    sWanderers.searchZ = (s16)pz;
    // (scaled to where it leaves the screen's tiles and one more, by whichever way it leaves first)
    sWanderers.goalX = (s16)(px + vx * reachX * reachZ / across);
    sWanderers.goalZ = (s16)(pz + vz * reachX * reachZ / across);
    sWanderers.edgeX = sWanderers.goalX;
    sWanderers.edgeZ = sWanderers.goalZ;
    sWanderers.toTree = Wanderers_PickTree(field, wanderer);
    if (sWanderers.toTree) {
        sWanderers.goalX = sWanderers.treeX;
        sWanderers.goalZ = sWanderers.treeZ;
    }
    sWanderers.nodeCount = 1;
    sWanderers.expanded = 0;
    first->dx = 0;
    first->dz = 0;
    first->parent = WANDERER_NODE_NONE;
    first->steps = 0;
    first->cost = 0;
    first->closed = WANDERER_NODE_OPEN;
    first->y = (s16)(wanderer->y >> WANDERER_NODE_Y_SHIFT);
}

// Whether the search has a tile at a place from the runner's tile
static BOOL Wanderers_HasNode(s32 dx, s32 dz) {
    u32 i;

    for (i = 0; i < sWanderers.nodeCount; i++) {
        if (sWanderers.nodes[i].dx == dx && sWanderers.nodes[i].dz == dz) {
            return TRUE;
        }
    }
    return FALSE;
}

// The path found kept in the wanderer's actor slot (sWanderers.paths, the first step last): back from a tile of the
// search to the runner's, then depth steps into a tree the way given (0 for none)
static void Wanderers_KeepPath(const Wanderer *wanderer, u32 found, u8 treeDir, u32 depth) {
    u8 *path = sWanderers.paths[wanderer->actor];
    u32 length = 0;
    u32 i;

    for (i = 0; i < depth; i++) {
        path[length++] = treeDir;
    }
    for (i = found; sWanderers.nodes[i].parent != WANDERER_NODE_NONE; i = sWanderers.nodes[i].parent) {
        const WandererNode *parent = &sWanderers.nodes[sWanderers.nodes[i].parent];

        path[length++] = Wanderers_DirTo(sWanderers.nodes[i].dx - parent->dx, sWanderers.nodes[i].dz - parent->dz);
    }
    sWanderers.pathLen[wanderer->actor] = (u8)length;
    sWanderers.pathTree[wanderer->actor] = (u8)depth;
}

// How many tiles a runner on a tile of its search may dash from it into the tree tile next to it one way, 0 for none:
// the tree away from the player (Wanderers_IsTreeAway), its ground a step from the tile's, and nothing (a ledge's side)
// keeping the runner from leaving that way; then further in, up to WANDERER_TREE_DEPTH tiles, over blocked tiles (the
// wood behind the tree member's edge) at the tree's height
static u32 Wanderers_CanDashInto(Field *field, const Wanderer *wanderer, s16 fromX, s16 fromZ, fx32 fromY, u32 here,
                                 u8 dir) {
    s32 x = fromX + DIR_DX[dir];
    s32 z = fromZ + DIR_DZ[dir];
    fx32 ground;
    fx32 inner;
    u32 tile;
    u32 depth;

    if (!Wanderers_IsTreeAway(field, wanderer, x, z) ||
        (here != TILE_TYPE_NONE && TILE_EXIT_CHECKS[dir](GetTileClass(here))) ||
        !Wanderers_Layer(field, (s16)x, (s16)z, fromY, &ground, &tile) ||
        Wanderers_Abs(ground - fromY) > WANDERER_STEP_HEIGHT) {
        return 0;
    }
    for (depth = 1; depth < WANDERER_TREE_DEPTH; depth++) {
        x += DIR_DX[dir];
        z += DIR_DZ[dir];
        if (!Wanderers_Layer(field, (s16)x, (s16)z, ground, &inner, &tile) ||
            Wanderers_Abs(inner - ground) > WANDERER_STEP_HEIGHT || tile == TILE_TYPE_NONE ||
            !MapTile_BlocksCollision(tile) || (GetTileFlags(tile) & TILE_FLAG_WATER)) {
            break;
        }
        ground = inner;
    }
    return depth;
}

// A run's path searched for, as many tiles a frame as WANDERER_SEARCH_QUERIES terrain queries allow: a best-first
// search over the tiles it may run to, toward its goal (each tile's cost plus twice its distance from the goal), never
// beside the player. It's found at the first tile past the screen's tiles round where the player was as it started,
// or, where it heads for a tree (Wanderers_PickTree), at a tile beside that tree from which it may dash into it
// (Wanderers_CanDashInto), and kept in the wanderer's actor slot (Wanderers_KeepPath); it gives the tree up for the
// screen's edge after WANDERER_TREE_GIVE_UP tiles, and fails where it runs out of tiles, or has expanded
// WANDERER_SEARCH_MAX
static u32 Wanderers_Search(Field *field, Wanderer *wanderer) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    s32 px = GetGPosX(player);
    s32 pz = GetGPosZ(player);
    u32 queries = 0;

    while (queries < WANDERER_SEARCH_QUERIES) {
        WandererNode *node;
        fx32 y;
        u32 best = WANDERER_NODE_NONE;
        s32 bestScore = 0;
        s32 x;
        s32 z;
        s32 from;
        u32 here;
        u32 i;
        u8 dir;

        for (i = 0; i < sWanderers.nodeCount; i++) {
            const WandererNode *open = &sWanderers.nodes[i];
            s32 score;

            if (open->closed != WANDERER_NODE_OPEN) {
                continue;
            }
            score = open->cost + 2 * (Wanderers_Abs(wanderer->x + open->dx - sWanderers.goalX) +
                                      Wanderers_Abs(wanderer->z + open->dz - sWanderers.goalZ));
            if (best == WANDERER_NODE_NONE || score < bestScore) {
                best = i;
                bestScore = score;
            }
        }
        if (best == WANDERER_NODE_NONE) {
            return WANDERER_SEARCH_FAILED;
        }
        node = &sWanderers.nodes[best];
        x = wanderer->x + node->dx;
        z = wanderer->z + node->dz;
        if (Wanderers_Abs(x - sWanderers.searchX) > WANDERER_SCREEN_X + WANDERER_RUN_PAST ||
            Wanderers_Abs(z - sWanderers.searchZ) > WANDERER_SCREEN_Z + WANDERER_RUN_PAST) {
            Wanderers_KeepPath(wanderer, best, WANDERER_NODE_NONE, 0);
            return WANDERER_SEARCH_FOUND;
        }
        node->closed = WANDERER_NODE_CLOSED;
        if (++sWanderers.expanded >= WANDERER_SEARCH_MAX) {
            return WANDERER_SEARCH_FAILED;
        }
        if (sWanderers.toTree && sWanderers.expanded >= WANDERER_TREE_GIVE_UP) {
            sWanderers.toTree = FALSE;
            sWanderers.goalX = sWanderers.edgeX;
            sWanderers.goalZ = sWanderers.edgeZ;
        }
        if (node->steps >= WANDERER_FLEE_STEPS) {
            continue;
        }
        from = Wanderers_Abs(x - sWanderers.searchX) + Wanderers_Abs(z - sWanderers.searchZ);
        y = (fx32)node->y << WANDERER_NODE_Y_SHIFT;
        here = Wanderers_TileType(field, (s16)x, (s16)z, y);
        queries++;
        for (dir = 0; dir < 4 && sWanderers.nodeCount < WANDERER_SEARCH_NODES; dir++) {
            s32 nx = x + DIR_DX[dir];
            s32 nz = z + DIR_DZ[dir];
            WandererNode *next;
            fx32 ground;

            // (the tree it heads for, beside this tile, ends the run there, where there's room in its path)
            if (sWanderers.toTree && nx == sWanderers.treeX && nz == sWanderers.treeZ &&
                node->steps + WANDERER_TREE_DEPTH <= WANDERER_FLEE_STEPS) {
                u32 depth = Wanderers_CanDashInto(field, wanderer, (s16)x, (s16)z, y, here, dir);

                queries += WANDERER_TREE_DEPTH;
                if (depth != 0) {
                    Wanderers_KeepPath(wanderer, best, dir, depth);
                    return WANDERER_SEARCH_FOUND;
                }
            }
            if (Wanderers_HasNode(nx - wanderer->x, nz - wanderer->z) || Wanderers_Distance(nx - px, nz - pz) <= 1) {
                continue;
            }
            next = &sWanderers.nodes[sWanderers.nodeCount++];
            next->dx = (s8)(nx - wanderer->x);
            next->dz = (s8)(nz - wanderer->z);
            queries++;
            // (one it can't enter is kept, so that it isn't queried again from another side)
            if (!Wanderers_CanRunTo(field, wanderer, (s16)x, (s16)z, y, here, dir, &ground)) {
                next->closed = WANDERER_NODE_BLOCKED;
                continue;
            }
            next->parent = (u8)best;
            next->steps = (u8)(node->steps + 1);
            next->cost = (u8)(node->cost + 1);
            if (Wanderers_Abs(nx - sWanderers.searchX) + Wanderers_Abs(nz - sWanderers.searchZ) < from) {
                next->cost += WANDERER_SEARCH_NEARER;
            }
            next->closed = WANDERER_NODE_OPEN;
            next->y = (s16)(ground >> WANDERER_NODE_Y_SHIFT);
        }
    }
    return WANDERER_SEARCH_ON;
}

// A run's next step along its path, where it's free now; FALSE where it isn't. Its last steps into a tree go onto the
// tree's tile and the wood's behind it, which block
static BOOL Wanderers_PathStep(Field *field, Wanderer *wanderer) {
    u8 dir = sWanderers.paths[wanderer->actor][wanderer->runLeft - 1];
    fx32 ground;

    if (wanderer->runLeft <= sWanderers.pathTree[wanderer->actor]) {
        u32 tile;

        if (!Wanderers_Layer(field, wanderer->x + DIR_DX[dir], wanderer->z + DIR_DZ[dir], wanderer->y, &ground,
                             &tile)) {
            return FALSE;
        }
    } else if (!Wanderers_CanRunTo(field, wanderer, wanderer->x, wanderer->z, wanderer->y,
                                   Wanderers_TileType(field, wanderer->x, wanderer->z, wanderer->y), dir, &ground)) {
        return FALSE;
    }
    wanderer->runLeft--;
    Wanderers_StartStep(field, wanderer, dir, wanderer->x + DIR_DX[dir], wanderer->z + DIR_DZ[dir], ground,
                        WANDERER_RUNNING);
    return TRUE;
}

// Its sprite loaded: one rising starts to (shaking its grass, or in its dust cloud), one landing has its shadow, one
// appearing its sparkle, one already out stands in its grass
static void Wanderers_Loaded(Field *field, Wanderer *wanderer) {
    wanderer->loading = FALSE;
    // (of its two sprites, the one it doesn't show now hidden)
    if (wanderer->hasFly) {
        BillboardActorSys_SetActorVisible(Wanderers_GetSys(field->actorSystem),
                                          wanderer->inFlight ? wanderer->billboard[1] : wanderer->flyBillboard[1],
                                          FALSE);
    }
    if (wanderer->state == WANDERER_RISING) {
        if (wanderer->puff) {
            wanderer->timer = Wanderers_Cloud(field, wanderer, WANDERER_CLOUD_FRAMES, FX32_ONE);
        } else if (!Wanderers_IsInWater(wanderer)) {
            wanderer->grass = Wanderers_Grass(field, wanderer, wanderer->x, wanderer->z, wanderer->y, TRUE);
            GFL_SndSEPlay(WANDERER_RUSTLE_SE);
        }
        Wanderers_Sparkle(field, wanderer);
    } else if (wanderer->state == WANDERER_LANDING) {
        Wanderers_AddShadow(wanderer);
    } else if (wanderer->state == WANDERER_APPEARING) {
        Wanderers_Flash(field, wanderer, WANDERER_TELEPORT_FRAMES);
    } else {
        wanderer->grass = Wanderers_Grass(field, wanderer, wanderer->x, wanderer->z, wanderer->y, FALSE);
        wanderer->sparkleNext = 1 + GFL_RandomLC(WANDERER_SPARKLE_EVERY);
    }
    wanderer->noteNext = 1 + GFL_RandomLC(WANDERER_NOTE_EVERY);
    wanderer->rippleNext = 0;
    if (Wanderers_IsInWater(wanderer) && Wanderers_WaterLook(wanderer) == WANDERER_WATER_SHADOW) {
        Wanderers_AddShadow(wanderer);
    }
}

// A bubble over its head (the field's own), WANDERER_NOTE_GAP pixels over its sprite as it's drawn (where its faces
// couldn't be read, as high as over an actor)
static void Wanderers_Bubble(Field *field, const Wanderer *wanderer, u32 kind, BOOL playSE) {
    VecFx32 feet;
    fx32 lift = 0;

    if (wanderer->faceHeight != 0) {
        lift = ((s32)(wanderer->faceHeight - Wanderers_HeadRows(wanderer)) + WANDERER_NOTE_GAP - WANDERER_NOTE_BOTTOM) *
               FX32_ONE;
        if (wanderer->sunk) {
            lift -= WANDERER_DEEP_SAND_SINK;
        } else if (Wanderers_IsHovering(wanderer)) {
            lift += WANDERER_WATER_HOVER;
        }
    }
    Wanderers_Feet(wanderer, &feet);
    FldeffEmotionBubble_SetPos(field->fieldEffects, &feet, kind, playSE, lift);
}

// A friendly one's music note over its head, silent, and it holds still while it shows
static void Wanderers_Note(Field *field, Wanderer *wanderer) {
    Wanderers_Bubble(field, wanderer, EMOTION_BUBBLE_NOTE, FALSE);
    wanderer->noteNext = WANDERER_NOTE_EVERY;
    if (wanderer->timer < WANDERER_NOTE_HOLD) {
        wanderer->timer = WANDERER_NOTE_HOLD;
    }
}

// One standing goes: into its grass, or from sand or snow in a puff, or from other ground in a dust cloud (by the tile
// it's on now, which may not be the one it came out of)
static void Wanderers_StartSink(Field *field, Wanderer *wanderer) {
    u32 tile = Wanderers_TileType(field, wanderer->x, wanderer->z, wanderer->y);

    wanderer->state = WANDERER_SINKING;
    wanderer->timer = WANDERER_SINK_FRAMES;
    // (one on water dives, a ripple where it goes)
    if (Wanderers_IsInWater(wanderer)) {
        wanderer->puff = FALSE;
        wanderer->rippleNext = 0;
        return;
    }
    wanderer->puff =
        tile == TILE_TYPE_NONE || !(GetTileFlags(tile) & (WANDERER_TILE_FLAG_GRASS | WANDERER_TILE_FLAG_FOOTMARK));
    if (wanderer->puff) {
        wanderer->timer = Wanderers_Cloud(field, wanderer, 0, WANDERER_CLOUD_SPEED) / WANDERER_CLOUD_COVERED;
        if (wanderer->timer < WANDERER_PUFF_HIDE) {
            wanderer->timer = WANDERER_PUFF_HIDE;
        }
    } else if (!(GetTileFlags(tile) & WANDERER_TILE_FLAG_GRASS)) {
        VecFx32 feet;

        Wanderers_Feet(wanderer, &feet);
        FldeffDust_StartAt(field->fieldEffects, &feet);
    } else {
        // (its grass shakes again as it goes)
        Wanderers_DeleteGrass(&wanderer->grass);
        wanderer->grass = Wanderers_Grass(field, wanderer, wanderer->x, wanderer->z, wanderer->y, TRUE);
        GFL_SndSEPlay(WANDERER_RUSTLE_SE);
    }
}

// A flight away's heading, clockwise from north: away from the player on the screen, never toward the camera (which a
// flight's climb would turn into one at the player). One north of the player, or level with it, flies away from it,
// turned up to WANDERER_FLY_SPREAD degrees either way and kept to the north's half (a way south turned east or west);
// one south of it, between it and the camera, flies off to its side of the player (either, where it's straight below)
// and a little north, so that its climb carries it up and away across the screen
static u16 Wanderers_FlyHeading(Field *field, const Wanderer *wanderer) {
    VecFx32 feet;
    VecFx32 at;
    u16 heading;
    u16 side;

    Wanderers_Feet(wanderer, &feet);
    FieldPlayer_GetWPos(field->player, &at);
    if (feet.z <= at.z) {
        // (clockwise from north, the world's -z: away from the player is the way from it to the wanderer)
        heading = (u16)(FX_Atan2Idx(feet.x - at.x, at.z - feet.z) +
                        DEG_TO_IDX(GFL_RandomLC(2 * WANDERER_FLY_SPREAD + 1)) - DEG_TO_IDX(WANDERER_FLY_SPREAD));
        if (FX_CosIdx(heading) < 0) {
            heading = FX_SinIdx(heading) < 0 ? DEG_TO_IDX(270) : DEG_TO_IDX(90);
        }
        return heading;
    }
    side = (u16)(DEG_TO_IDX(90) - DEG_TO_IDX(WANDERER_FLY_SIDE + GFL_RandomLC(WANDERER_FLY_SPREAD + 1)));
    if (feet.x < at.x || (feet.x == at.x && GFL_RandomLC(2) == 0)) {
        return (u16)(DEG_TO_IDX(360) - side);
    }
    return side;
}

// One drawn goes in one of its species' ways: it runs off along a path to the screen's edge (Wanderers_TickRun; a
// slow one lumbers a tile or two), flies up and away from the player with its shadow under it (its grass shaking as it
// takes off), vanishes in a sparkle, or sinks; one not drawn is gone at once, unseen
static void Wanderers_StartLeave(Field *field, Wanderer *wanderer) {
    u32 style;

    wanderer->leaveNow = FALSE;
    if (wanderer->actor == WANDERER_NONE || wanderer->billboard[1] == BILLBOARD_ACTOR_NONE) {
        Wanderers_Remove(field->actorSystem, wanderer);
        return;
    }
    style = Wanderers_PickStyle(wanderer->leaves, ENCOUNTERS_LEAVES_COUNT,
                                wanderer->noGrass ? ENCOUNTERS_LEAVES_FLY : ENCOUNTERS_LEAVES_RUN);
    // (where no way up and away is clear of the terrain round it, it vanishes in a sparkle instead)
    if (style == ENCOUNTERS_LEAVES_FLY &&
        !Wanderers_PickFlight(field, wanderer, Wanderers_FlyHeading(field, wanderer), FALSE)) {
        style = ENCOUNTERS_LEAVES_TELEPORT;
    }
    switch (style) {
    case ENCOUNTERS_LEAVES_RUN: {
        FieldActor *player = FieldPlayer_GetActor(field->player);

        wanderer->state = WANDERER_RUNNING;
        wanderer->timer = 0;
        wanderer->toX = wanderer->x;
        wanderer->toZ = wanderer->z;
        wanderer->toY = wanderer->y;
        // A slow one lumbers a tile or two, then sinks; any other looks for its path, facing away from the player, at
        // the player's pace
        if (Wanderers_FleeSpeed(wanderer) == ENCOUNTERS_FLEE_SLOW) {
            sWanderers.pathLen[wanderer->actor] = 0;
            wanderer->runLeft = (u8)(1 + GFL_RandomLC(WANDERER_SLOW_TILES));
            if (Wanderers_RunStep(field, wanderer)) {
                return;
            }
            break;
        }
        wanderer->runLeft = WANDERER_RUN_SEARCHING;
        sWanderers.fleePace[wanderer->actor] = Wanderers_PlayerPace(field, WANDERER_PACE_WALK);
        wanderer->life =
            (u16)(WANDERER_FLEE_FRAMES + WANDERER_FLEE_STEPS * WANDERER_RUN_UNIT / Wanderers_RunSpeed(wanderer));
        sWanderers.fleeFromX[wanderer->actor] = (s16)GetGPosX(player);
        sWanderers.fleeFromZ[wanderer->actor] = (s16)GetGPosZ(player);
        wanderer->facing = Wanderers_DirTo(wanderer->x - GetGPosX(player), wanderer->z - GetGPosZ(player));
        return;
    }
    case ENCOUNTERS_LEAVES_FLY:
        wanderer->facing = Wanderers_DirTo(FX_SinIdx(wanderer->heading), -FX_CosIdx(wanderer->heading));
        wanderer->state = WANDERER_FLYING;
        wanderer->timer = WANDERER_FLY_FRAMES;
        Wanderers_SetFlight(field, wanderer, TRUE);
        wanderer->sunk = FALSE;
        Wanderers_DeleteGrass(&wanderer->grass);
        wanderer->grass = Wanderers_Grass(field, wanderer, wanderer->x, wanderer->z, wanderer->y, TRUE);
        if (wanderer->grass != NULL) {
            GFL_SndSEPlay(WANDERER_RUSTLE_SE);
        }
        Wanderers_AddShadow(wanderer);
        return;
    case ENCOUNTERS_LEAVES_TELEPORT:
        wanderer->state = WANDERER_VANISHING;
        wanderer->timer = WANDERER_VANISH_FRAMES;
        Wanderers_Flash(field, wanderer, WANDERER_VANISH_FRAMES);
        return;
    }
    Wanderers_StartSink(field, wanderer);
}

// Whether the player has caught up with one running along its path: it has run WANDERER_FLEE_GRACE tiles, the player
// has moved since its run started and is within WANDERER_FLEE_CAUGHT tiles of it, where it is on the screen (its
// tile is already the one it steps to: a walking player following one that keeps only a fifth ahead was caught at once)
static BOOL Wanderers_IsCaught(Field *field, const Wanderer *wanderer, u32 length) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    VecFx32 feet;

    ConvGXZToVector(wanderer->x, wanderer->z, &feet);
    return length - wanderer->runLeft >= WANDERER_FLEE_GRACE &&
           (GetGPosX(player) != sWanderers.fleeFromX[wanderer->actor] ||
            GetGPosZ(player) != sWanderers.fleeFromZ[wanderer->actor]) &&
           Wanderers_Distance(feet.x - sWanderers.viewFrom.x, feet.z - sWanderers.viewFrom.z) <=
               WANDERER_FLEE_CAUGHT * WANDERER_TILE_UNITS;
}

// A run's frame. First its path is searched for (one runner at a time; its time out counting): with none it leaves
// where it is (sinking), and one already past the screen is gone. Then it runs along it, a part of a tile a frame; at
// each tile it's gone once it's past the screen or into its tree, and leaves where it is at its path's end still in
// view, at its time out, where the player has caught up with it, or where its next tile was taken meanwhile. A slow one
// lumbers its tile or two away from the player (Wanderers_RunStep), then sinks
static void Wanderers_TickRun(Field *field, Wanderer *wanderer) {
    s8 index = (s8)(wanderer - Wanderers_List());
    u32 length = sWanderers.pathLen[wanderer->actor];

    if (wanderer->runLeft == WANDERER_RUN_SEARCHING) {
        u32 result;

        if (wanderer->life == 0) {
            if (sWanderers.search == index) {
                sWanderers.search = WANDERER_NONE;
            }
            Wanderers_StartSink(field, wanderer);
            return;
        }
        if (sWanderers.search == WANDERER_NONE) {
            Wanderers_StartSearch(field, wanderer);
        }
        if (sWanderers.search != index) {
            return;
        }
        result = Wanderers_Search(field, wanderer);
        if (result == WANDERER_SEARCH_ON) {
            return;
        }
        sWanderers.search = WANDERER_NONE;
        if (result == WANDERER_SEARCH_FAILED) {
            Wanderers_StartSink(field, wanderer);
            return;
        }
        wanderer->runLeft = sWanderers.pathLen[wanderer->actor];
        if (wanderer->runLeft == 0) {
            Wanderers_Remove(field->actorSystem, wanderer);
        } else if (!Wanderers_PathStep(field, wanderer)) {
            Wanderers_StartSink(field, wanderer);
        }
        return;
    }
    // (at the player's pace now, so that it keeps ahead of one who starts to run or rides)
    if (length != 0) {
        sWanderers.fleePace[wanderer->actor] = Wanderers_PlayerPace(field, sWanderers.fleePace[wanderer->actor]);
    }
    wanderer->timer += Wanderers_RunSpeed(wanderer);
    if (wanderer->timer < WANDERER_RUN_UNIT) {
        return;
    }
    wanderer->timer -= WANDERER_RUN_UNIT;
    Wanderers_Arrive(field, wanderer);
    if (Wanderers_View(wanderer->x, wanderer->z, wanderer->y) != WANDERER_VIEW_SCREEN) {
        Wanderers_Remove(field->actorSystem, wanderer);
    } else if (length == 0) {
        if (--wanderer->runLeft == 0 || !Wanderers_RunStep(field, wanderer)) {
            Wanderers_StartSink(field, wanderer);
        }
    } else if (wanderer->runLeft == 0 && sWanderers.pathTree[wanderer->actor]) {
        // Into its tree: gone, with the rustle of its leaves
        GFL_SndSEPlay(WANDERER_RUSTLE_SE);
        Wanderers_Remove(field->actorSystem, wanderer);
    } else if (wanderer->runLeft == 0 || wanderer->life == 0 || Wanderers_IsCaught(field, wanderer, length) ||
               !Wanderers_PathStep(field, wanderer)) {
        Wanderers_StartSink(field, wanderer);
    }
}

// A landing's end, on its tile: its shadow gone, its grass shaking (or a puff where it has none, but for one that
// floats over the ground), a shiny one's sparkle
static void Wanderers_Land(Field *field, Wanderer *wanderer) {
    Wanderers_SetFlight(field, wanderer, FALSE);
    Wanderers_DeleteShadow(wanderer);
    wanderer->state = WANDERER_IDLE;
    wanderer->timer = WANDERER_PAUSE_MIN + GFL_RandomLC(WANDERER_PAUSE_SPAN);
    wanderer->grass = Wanderers_Grass(field, wanderer, wanderer->x, wanderer->z, wanderer->y, TRUE);
    if (wanderer->grass != NULL) {
        GFL_SndSEPlay(WANDERER_RUSTLE_SE);
    } else if (Wanderers_IsInWater(wanderer)) {
        // (on water, a ripple as it lands, and its shadow kept where that's the look)
        wanderer->rippleNext = 0;
        if (Wanderers_WaterLook(wanderer) == WANDERER_WATER_SHADOW) {
            Wanderers_AddShadow(wanderer);
        }
    } else if (!wanderer->noGrass) {
        VecFx32 feet;

        Wanderers_Feet(wanderer, &feet);
        FldeffDust_StartAt(field->fieldEffects, &feet);
    }
    Wanderers_Sparkle(field, wanderer);
}

// Whether a wanderer is drawn: those coming near the screen are (where an actor slot is free and its sprite can load),
// those far past it aren't (their data kept), by where the camera shows its tile's ground (Wanderers_ViewAt). One
// coming near while the view is full waits as data until there's room; one whose tile the player or an actor came onto
// meanwhile goes, unseen, as does one that comes onto the screen with no slot or sprite to be drawn
static void Wanderers_Place(Field *field, Wanderer *wanderer) {
    u32 view;

    if (wanderer->state == WANDERER_FREE || wanderer->state == WANDERER_TOUCHED) {
        return;
    }
    view = Wanderers_View(wanderer->x, wanderer->z, wanderer->y);
    if (wanderer->actor == WANDERER_NONE) {
        if (view <= WANDERER_VIEW_SHOW) {
            s8 slot;

            if (Wanderers_IsPlayer(field, wanderer->x, wanderer->z) ||
                Wanderers_IsTaken(field, wanderer, wanderer->x, wanderer->z)) {
                Wanderers_Remove(field->actorSystem, wanderer);
                return;
            }
            if (Wanderers_IsViewFull()) {
                return;
            }
            slot = Wanderers_FreeSlot();
            if (slot != WANDERER_NONE && Wanderers_Show(field, wanderer, slot, NULL)) {
                sWanderers.crowd++;
                sWanderers.near++;
            } else if (view == WANDERER_VIEW_SCREEN) {
                Wanderers_Remove(field->actorSystem, wanderer);
            }
        }
    } else if (view == WANDERER_VIEW_OUT) {
        Wanderers_Hide(field->actorSystem, wanderer);
    }
}

// One on water a frame on: the look round it (sWaterLook) while it's in the water (not while it lands or flies away):
// the rippling water's phenomenon, scaled to its size, made once and moved with it as it's drawn
// (Wanderers_Draw), or the shallow water's ripple played again as each ends (where the field has them; the actors'
// shadow is placed as it's drawn)
static void Wanderers_Water(Field *field, Wanderer *wanderer) {
    VecFx32 feet;

    if (!Wanderers_IsInWater(wanderer) || wanderer->state == WANDERER_LANDING || wanderer->state == WANDERER_FLYING) {
        Wanderers_DeleteRing(wanderer);
        return;
    }
    // (its shadow and ring made or taken away as the look changes)
    if (Wanderers_WaterLook(wanderer) == WANDERER_WATER_SHADOW) {
        Wanderers_AddShadow(wanderer);
    } else {
        Wanderers_DeleteShadow(wanderer);
    }
    Wanderers_Feet(wanderer, &feet);
    if (Wanderers_WaterLook(wanderer) != WANDERER_WATER_RIPPLES) {
        Wanderers_DeleteRing(wanderer);
    } else if (wanderer->ring == NULL) {
        if (sWanderers.ringState == WANDERER_RING_UNREAD) {
            sWanderers.ringModel =
                EncountTask_LoadModelCopy(field->fieldEffects, ENCOUNT_EFFECT_WATER_0, ARCID_ENCOUNTDATA,
                                          GFL_ArcSysGetDataMax(ARCID_ENCOUNTDATA) - WANDERER_RING_MEMBERS_FROM_END);
            sWanderers.ringState = sWanderers.ringModel != NULL ? WANDERER_RING_READ : WANDERER_RING_ABSENT;
        }
        wanderer->ring = EncountTask_PlayLoopAt(field->fieldEffects, ENCOUNT_EFFECT_WATER_0, sWanderers.ringModel,
                                                &feet, FX32_ONE, WANDERER_WATER_RIPPLE_SCALE);
    }
    if (Wanderers_WaterLook(wanderer) != WANDERER_WATER_PUDDLE || wanderer->rippleNext-- != 0) {
        return;
    }
    wanderer->rippleNext = WANDERER_PUDDLE_EVERY;
    FldeffRipple_StartAt(field->fieldEffects, &feet, WANDERER_WATER_PUDDLE_SCALE);
}

// A wanderer a frame on: its time, and, while it's drawn, its coming, steps and going; one not drawn stands still, and
// goes unseen when its time is up (or when it would go at once, as one the player ran from)
// A shy one (passive, of its area's common tier, neither shiny, friendly, met nor going) may run off in its way of
// going as the player comes within WANDERER_SHY_TILES of it: rolled once each time the player comes that near, and it
// goes once it stands (a step it's in ends first)
static void Wanderers_CheckShy(Field *field, Wanderer *wanderer) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    BOOL near;

    if (wanderer->tier != ENCOUNTERS_TIER_COMMON || wanderer->wanders != ENCOUNTERS_WANDERS_PASSIVE ||
        wanderer->shiny || wanderer->friendly || wanderer->met || wanderer->leaving || wanderer->leaveNow ||
        (wanderer->state != WANDERER_IDLE && wanderer->state != WANDERER_WALKING)) {
        return;
    }
    near = Wanderers_Distance(wanderer->x - GetGPosX(player), wanderer->z - GetGPosZ(player)) <= WANDERER_SHY_TILES;
    if (near && !wanderer->playerNear && GFL_RandomLC(100) < WANDERER_SHY_PERCENT) {
        wanderer->leaveNow = TRUE;
    }
    wanderer->playerNear = (u8)near;
}

static void Wanderers_Tick(Field *field, Wanderer *wanderer, s32 index) {
    if (wanderer->state == WANDERER_FREE || wanderer->state == WANDERER_TOUCHED) {
        return;
    }
    if (wanderer->loading) {
        // (its faces, the first frame of its load: Wanderers_Show's frame read the rest)
        if (wanderer->actor != WANDERER_NONE && sWanderers.facesWanted[wanderer->actor]) {
            FieldActorConfig config;

            sWanderers.facesWanted[wanderer->actor] = FALSE;
            GetNPCMdlInfoForOBJCODE(field->actorSystem, wanderer->objCode, &config);
            Wanderers_ReadFaces(field, wanderer, &config);
            Wanderers_SetWaterCut(wanderer);
        }
        if (wanderer->billboard[1] != BILLBOARD_ACTOR_NONE &&
            (!wanderer->hasFly || wanderer->flyBillboard[1] != BILLBOARD_ACTOR_NONE)) {
            Wanderers_Loaded(field, wanderer);
        } else if (--wanderer->loadTimer == 0) {
            // (one rising wasn't seen yet; one standing waits as data until it's drawn again)
            if (wanderer->state == WANDERER_RISING) {
                Wanderers_Remove(field->actorSystem, wanderer);
            } else {
                Wanderers_Hide(field->actorSystem, wanderer);
            }
        }
        return;
    }
    if (wanderer->life != 0) {
        wanderer->life--;
    }
    if (wanderer->actor == WANDERER_NONE) {
        if (wanderer->life == 0 || wanderer->leaveNow) {
            Wanderers_Remove(field->actorSystem, wanderer);
        }
        return;
    }
    if (wanderer->sparkleTimer != 0 && --wanderer->sparkleTimer == 0 && sWanderers.sparkles != NULL) {
        FldeffFesSparkle_Hide(sWanderers.sparkles, (u8)wanderer->actor);
    }
    if (wanderer->shiny && !Wanderers_IsGoing(wanderer) && --wanderer->sparkleNext == 0) {
        Wanderers_Sparkle(field, wanderer);
    }
    Wanderers_Water(field, wanderer);
    // (one the player ran from, or one of the zone before the seam the player crossed, goes once it's drawn and
    // standing: one coming in or mid-step ends that first)
    if (wanderer->leaveNow && wanderer->state == WANDERER_IDLE) {
        Wanderers_StartLeave(field, wanderer);
        return;
    }
    Wanderers_CheckShy(field, wanderer);
    switch (wanderer->state) {
    case WANDERER_RISING:
        if (--wanderer->timer == 0) {
            wanderer->state = WANDERER_IDLE;
            wanderer->timer = WANDERER_PAUSE_MIN + GFL_RandomLC(WANDERER_PAUSE_SPAN);
        }
        break;
    case WANDERER_LANDING:
        if (--wanderer->timer == 0) {
            Wanderers_Land(field, wanderer);
        }
        break;
    case WANDERER_APPEARING:
        if (--wanderer->timer == 0) {
            wanderer->state = WANDERER_IDLE;
            wanderer->timer = WANDERER_PAUSE_MIN + GFL_RandomLC(WANDERER_PAUSE_SPAN);
            wanderer->grass = Wanderers_Grass(field, wanderer, wanderer->x, wanderer->z, wanderer->y, TRUE);
        }
        break;
    case WANDERER_IDLE:
        if (wanderer->life == 0) {
            Wanderers_StartLeave(field, wanderer);
        } else if (wanderer->friendly && --wanderer->noteNext == 0) {
            Wanderers_Note(field, wanderer);
        } else if (--wanderer->timer == 0) {
            Wanderers_Step(field, wanderer, index);
        }
        break;
    case WANDERER_WALKING:
        if (--wanderer->timer == 0) {
            Wanderers_Arrive(field, wanderer);
            wanderer->state = WANDERER_IDLE;
            wanderer->timer = Wanderers_Pause(wanderer);
        }
        break;
    case WANDERER_RUNNING:
        Wanderers_TickRun(field, wanderer);
        break;
    case WANDERER_FLYING:
    case WANDERER_VANISHING:
    case WANDERER_SINKING:
        if (--wanderer->timer == 0) {
            Wanderers_Remove(field->actorSystem, wanderer);
        }
        break;
    }
}

// The share of its frame cut off the bottom of the billboard it shows (0 for none), and none off its other one
static void Wanderers_SetCut(BillboardActorSys *sys, const Wanderer *wanderer, u16 drawn, fx32 cut) {
    BillboardActorScene *scene = BillboardActorSys_GetScene(sys);

    PaperWhite2_BillboardActorCuts_Set(scene, BillboardActorSys_GetSceneActor(sys, drawn), cut);
    if (wanderer->hasFly) {
        u16 other = drawn == wanderer->billboard[1] ? wanderer->flyBillboard[1] : wanderer->billboard[1];

        PaperWhite2_BillboardActorCuts_Set(scene, BillboardActorSys_GetSceneActor(sys, other), 0);
    }
}

// Its billboard placed and animated: risen as far as its rise or sink has come (or, in a dust cloud, shown and gone
// once the dust covers it; on water, cut at the waterline), part way along its step or run, along its flight or
// landing (with its shadow under it), blinking as it appears or vanishes, sunk into deep sand
static void Wanderers_Draw(Field *field, BillboardActorSys *sys, Wanderer *wanderer) {
    VecFx32 pos;
    u16 drawn;
    u16 anim;
    BOOL inWater;
    fx32 cut = 0;

    if (wanderer->state == WANDERER_FREE || wanderer->actor == WANDERER_NONE || wanderer->loading ||
        wanderer->billboard[1] == BILLBOARD_ACTOR_NONE) {
        return;
    }
    drawn = Wanderers_Drawn(wanderer);
    inWater =
        Wanderers_IsInWater(wanderer) && wanderer->state != WANDERER_LANDING && wanderer->state != WANDERER_FLYING;
    ConvGXZToVector(wanderer->x, wanderer->z, &pos);
    pos.y = wanderer->y;
    // (one hovering over the water does so in every state, so that its landing and take-off start and end there)
    if (Wanderers_IsHovering(wanderer)) {
        pos.y += WANDERER_WATER_HOVER;
    }
    if (wanderer->state == WANDERER_WALKING || wanderer->state == WANDERER_RUNNING) {
        VecFx32 to;
        fx32 t = wanderer->state == WANDERER_RUNNING
                     ? FX32_ONE * wanderer->timer / WANDERER_RUN_UNIT
                     : FX32_ONE * (Wanderers_WalkFrames(wanderer) - wanderer->timer) / Wanderers_WalkFrames(wanderer);

        ConvGXZToVector(wanderer->toX, wanderer->toZ, &to);
        pos.x += FX_Mul(to.x - pos.x, t);
        pos.z += FX_Mul(to.z - pos.z, t);
        pos.y += FX_Mul(wanderer->toY - wanderer->y, t);
    } else if (wanderer->state == WANDERER_FLYING || wanderer->state == WANDERER_LANDING) {
        fx32 reach;
        fx32 height;

        // A flight lifts off, then pulls away as it climbs; a landing swoops down steeply, then glides in flat: out to
        // the reach Wanderers_PickFlight found clear (Wanderers_FlyLift is the same path by its share of the reach)
        if (wanderer->state == WANDERER_FLYING) {
            fx32 t = FX32_ONE * (WANDERER_FLY_FRAMES - wanderer->timer) / WANDERER_FLY_FRAMES;

            reach = FX_Mul(WANDERER_TILE_UNITS * wanderer->flyTiles, FX_Mul(t, t));
            height = FX_Mul(WANDERER_FLY_HEIGHT, t);
        } else {
            fx32 t = FX32_ONE * wanderer->timer / WANDERER_LAND_FRAMES;

            reach = FX_Mul(WANDERER_TILE_UNITS * wanderer->flyTiles, t);
            height = FX_Mul(WANDERER_FLY_HEIGHT, FX_Mul(t, t));
        }
        pos.x += FX_Mul(reach, FX_SinIdx(wanderer->heading));
        pos.z -= FX_Mul(reach, FX_CosIdx(wanderer->heading));
        pos.y += height;
        Wanderers_PlaceShadow(field, wanderer, &pos);
    } else if (wanderer->puff && (wanderer->state == WANDERER_RISING || wanderer->state == WANDERER_SINKING)) {
        // (hidden until its rise's time is up, and shown until its sink's is, when it goes)
        Wanderers_SetHidden(sys, wanderer, wanderer->state == WANDERER_RISING);
    } else if (inWater) {
        // (on water, cut further as it rises or dives, below)
    } else if (wanderer->state == WANDERER_RISING) {
        pos.y -= WANDERER_RISE_DEPTH * wanderer->timer / WANDERER_RISE_FRAMES;
    } else if (wanderer->state == WANDERER_SINKING) {
        pos.y -= WANDERER_RISE_DEPTH * (WANDERER_SINK_FRAMES - wanderer->timer) / WANDERER_SINK_FRAMES;
    }
    if (wanderer->state == WANDERER_APPEARING || wanderer->state == WANDERER_VANISHING) {
        Wanderers_SetHidden(sys, wanderer, (wanderer->timer / WANDERER_TELEPORT_BLINK) & 1);
    } else if (wanderer->state != WANDERER_RISING && wanderer->state != WANDERER_SINKING) {
        Wanderers_SetHidden(sys, wanderer, FALSE);
    }
    if (wanderer->sparkleTimer != 0 && sWanderers.sparkles != NULL) {
        VecFx32 at = pos;

        at.y += WANDERER_SPARKLE_LIFT;
        FldeffFesSparkle_Show(sWanderers.sparkles, (u8)wanderer->actor, 0, &at);
    }
    // (sunk below its sparkle, which stays over the sand)
    if (wanderer->sunk && wanderer->state != WANDERER_LANDING) {
        pos.y -= WANDERER_DEEP_SAND_SINK;
    }
    // On water it sits in it, cut at the waterline (not while it lands or flies away): the cut takes all of it as it
    // starts to rise and as it ends its dive; its ring or shadow round it, where it's cut
    if (inWater) {
        cut = Wanderers_WaterCutShare(wanderer);
        if (wanderer->state == WANDERER_RISING) {
            cut += (FX32_ONE - cut) * wanderer->timer / WANDERER_RISE_FRAMES;
        } else if (wanderer->state == WANDERER_SINKING) {
            cut += (FX32_ONE - cut) * (WANDERER_SINK_FRAMES - wanderer->timer) / WANDERER_SINK_FRAMES;
        }
        if (Wanderers_WaterLook(wanderer) == WANDERER_WATER_SHADOW) {
            Wanderers_PlaceShadow(field, wanderer, &pos);
        }
        if (wanderer->ring != NULL) {
            VecFx32 at = pos;

            at.y -= WANDERER_WATER_RING_DROP;
            FieldEffects_SetObjectPos(wanderer->ring, &at);
        }
    }
    Wanderers_SetCut(sys, wanderer, drawn, cut);
    pos.y += Field_GetActorYOffset(field);
    // (both its sprites' palettes, the hidden one's too, so that it's ready when it lands or takes off)
    PaperWhite2_ActorPalettes_Bind((u32)wanderer->actor, field->actorSystem, wanderer->billboard[1]);
    if (wanderer->hasFly) {
        PaperWhite2_ActorPalettes_Bind(ACTOR_PALETTE_FLY + (u32)wanderer->actor, field->actorSystem,
                                       wanderer->flyBillboard[1]);
    }
    BillboardActorScene_SetActorPos(BillboardActorSys_GetScene(sys), drawn, &pos);
    // A walking Pokémon's animation: one a direction, always playing (as an ambient's), by the sprite it shows
    anim = (drawn == wanderer->billboard[1] ? wanderer->byDirection : wanderer->flyByDirection)
               ? wanderer->facing
               : wanderer->facing + 2 * 4;
    if (anim != wanderer->anim) {
        wanderer->anim = anim;
        BillboardActorSys_SetActorAnim(sys, drawn, anim);
        BillboardActorSys_SetActorAnimating(sys, drawn, TRUE);
    }
}

void PaperWhite2_WanderersDrawRings(void) {
    Wanderer *list = Wanderers_List();
    u32 i;

    // (none till their model's textures are sent, PaperWhite2_WanderersVBlank)
    if (sWanderers.ringState == WANDERER_RING_READ && !EncountTask_AreCopyTexturesSent(sWanderers.ringModel)) {
        return;
    }
    for (i = 0; i < WANDERER_RECORDS; i++) {
        if (list[i].ring != NULL && list[i].actor != WANDERER_NONE && !list[i].hidden) {
            EncountTask_DrawLoop(list[i].ring);
        }
    }
}

void PaperWhite2_WanderersVBlank(void) {
    if (sWanderers.ringState == WANDERER_RING_READ) {
        EncountTask_SendCopyTextures(sWanderers.ringModel);
    }
}

void PaperWhite2_WanderersReset(void) {
    WandererStore *store = PaperWhite2_WandererStore();
    u32 i;

    if (sWanderers.treeArc != NULL) {
        GFL_ArcToolFree(sWanderers.treeArc);
    }

    for (i = 0; i < WANDERER_RECORDS; i++) {
        Wanderer *wanderer = &store->list[i];

        // (the one whose battle is on stays touched until the field is back and its battle's result known)
        if (wanderer->state == WANDERER_TOUCHED && i != store->battle) {
            wanderer->state = WANDERER_IDLE;
            wanderer->timer = WANDERER_PAUSE_MIN;
        }
        Wanderers_Forget(wanderer);
        // (one leaving at a seam is gone with the field, as one going is, not seen to leave again after a battle)
        if (wanderer->leaving) {
            wanderer->state = WANDERER_FREE;
        }
    }
    MI_CpuFill8(&sWanderers, 0, sizeof(sWanderers));
    sWanderers.touch = WANDERER_NONE;
    sWanderers.meeting = WANDERER_NONE;
    sWanderers.search = WANDERER_NONE;
}

// The player crossed a seam into another zone, the field kept (Field_SwapZoneByMatrix, which deletes the zone's NPCs
// at once): the population is the new zone's from now, empty. Those drawn on the screen leave in their own ways
// (Wanderers_StartLeave), marked leaving, so that the new zone's population, its spacing and its view's count leave
// them out; one coming in or mid-step ends that first, and a touch waiting for the player is let go. The others go,
// unseen, as at any zone change. Those already leaving go on
static void Wanderers_Depart(Field *field, u16 zone) {
    WandererStore *store = PaperWhite2_WandererStore();
    u32 i;

    for (i = 0; i < WANDERER_RECORDS; i++) {
        Wanderer *wanderer = &store->list[i];

        if (wanderer->state == WANDERER_FREE || wanderer->leaving) {
            continue;
        }
        if (wanderer->actor == WANDERER_NONE || wanderer->loading ||
            Wanderers_View(wanderer->x, wanderer->z, wanderer->y) != WANDERER_VIEW_SCREEN) {
            Wanderers_Remove(field->actorSystem, wanderer);
            continue;
        }
        wanderer->leaving = TRUE;
        if (wanderer->state == WANDERER_TOUCHED) {
            wanderer->state = WANDERER_IDLE;
            wanderer->timer = WANDERER_PAUSE_MIN;
        }
        if (wanderer->state == WANDERER_IDLE) {
            Wanderers_StartLeave(field, wanderer);
        } else if (!Wanderers_IsGoing(wanderer)) {
            wanderer->leaveNow = TRUE;
        }
    }
    store->zone = zone;
    store->valid = TRUE;
    store->battle = WANDERER_NONE;
    sWanderers.touch = WANDERER_NONE;
    sWanderers.meeting = WANDERER_NONE;
    sWanderers.spawnTimer = WANDERER_SPAWN_FIRST;
    sWanderers.sweeping = FALSE;
    sWanderers.sweeps = 0;
    sWanderers.spawning = FALSE;
}

// The field back after the battle with a wanderer: one the player ran from goes, in view, as soon as it's drawn again
// (so that the player doesn't walk into it again and again); one beaten, caught or fled (or a draw) is gone. A loss
// whites out, which changes the zone
static void Wanderers_EndBattle(Field *field) {
    WandererStore *store = PaperWhite2_WandererStore();
    Wanderer *wanderer;
    u32 result;

    if (store->battle == WANDERER_NONE) {
        return;
    }
    wanderer = &store->list[store->battle];
    store->battle = WANDERER_NONE;
    if (wanderer->state != WANDERER_TOUCHED) {
        return;
    }
    result = GameData_GetLastBtlResult(field->gameData);
    if (result == BTL_RESULT_FLEE) {
        wanderer->state = WANDERER_IDLE;
        wanderer->timer = WANDERER_PAUSE_MIN;
        wanderer->leaveNow = TRUE;
    } else {
        wanderer->state = WANDERER_FREE;
    }
}

void PaperWhite2_WanderersUpdate(Field *field) {
    MMSys *actorSystem = field->actorSystem;
    WandererStore *store = PaperWhite2_WandererStore();
    PlayerState *playerState;
    BillboardActorSys *sys;
    BOOL paused;
    BOOL sameField;
    u16 zone;
    u32 i;

    if (actorSystem == NULL || field->player == NULL) {
        return;
    }
    // (the follower's and the wanderers' freed palettes, held while the screen may still show them)
    PaperWhite2_ActorPalettes_Tick();
    sys = Wanderers_GetSys(actorSystem);
    playerState = GameData_GetPlayerState(field->gameData);
    zone = PlayerState_GetZoneID(playerState);
    // (a field made or gone resets sWanderers, PaperWhite2_WanderersReset: the same system means the same field)
    sameField = sWanderers.sys == sys;
    if (!sameField) {
        // The field was made again (after a battle or a menu): its billboards went with the old one, and those near the
        // screen are drawn again where they were. (Its reset freed the old field's handle; one still here is this
        // field's)
        if (sWanderers.treeArc != NULL) {
            GFL_ArcToolFree(sWanderers.treeArc);
        }
        MI_CpuFill8(&sWanderers, 0, sizeof(sWanderers));
        sWanderers.sys = sys;
        if (!FldeffShadow_GetMaterial(field->fieldEffects, &sWanderers.shadowSys, &sWanderers.shadowMaterial)) {
            sWanderers.shadowSys = NULL;
        }
        sWanderers.spawnTimer = WANDERER_SPAWN_FIRST;
        sWanderers.touch = WANDERER_NONE;
        sWanderers.meeting = WANDERER_NONE;
        sWanderers.search = WANDERER_NONE;
        // (a population already placed is swept at the usual pace)
        sWanderers.sweeps = store->valid && store->zone == zone ? WANDERER_FILL_SWEEPS : 0;
        sWanderers.entering = TRUE;
        Wanderers_EndBattle(field);
    }
    sWanderers.field = field;
    {
        FollowingPokemon follower;

        if (!PaperWhite2_FollowingGetSelection(&follower, &sWanderers.follower)) {
            sWanderers.follower = NULL;
        }
    }
    // A new population after another zone's: through a seam in the same field, those on the screen leave in their
    // ways; through a warp, a gate or a fade (a new field), all are gone. None on rails, with a partner or with the
    // debug menu's No wanderers
    if (store->valid && store->zone != zone && sameField) {
        Wanderers_ReadView(field);
        Wanderers_Depart(field, zone);
    } else if (!store->valid || store->zone != zone) {
        Wanderers_Clear(actorSystem, zone);
    }
    if (PlayerState_IsRail(playerState) || GameData_CheckPairFlag(field->gameData)
#ifdef PAPERWHITE2_DEBUG_MENU
        || EventWork_FlagGet(GameData_GetEventWork(field->gameData), EVENT_FLAG_DEBUG_NO_WANDERERS)
#endif
    ) {
        Wanderers_Clear(actorSystem, zone);
        return;
    }
    Wanderers_LoadTrees(field);
    Wanderers_ReadView(field);
    // Still while an event or a menu runs
    paused = GSYS_GetNowEvent(field->gameSystem) != NULL || Field_IsEventRunning(field) || field->fadeFlag;
    Wanderers_CountView(sys);
    for (i = 0; i < WANDERER_RECORDS; i++) {
        Wanderer *wanderer = &store->list[i];

        Wanderers_Place(field, wanderer);
        // (one going goes on, as a friendly one running off during its meeting's script does)
        if (!paused || Wanderers_IsGoing(wanderer)) {
            Wanderers_Tick(field, wanderer, (s32)i);
        }
        Wanderers_Draw(field, sys, wanderer);
    }
    // A touch the player wasn't free for in time lets it go on
    if (!paused && sWanderers.touch != WANDERER_NONE && ++sWanderers.touchWait > WANDERER_TOUCH_KEEP) {
        store->list[sWanderers.touch].state = WANDERER_IDLE;
        store->list[sWanderers.touch].timer = WANDERER_PAUSE_MIN;
        sWanderers.touch = WANDERER_NONE;
    }
    if (!paused) {
        sWanderers.entering = FALSE;
        if (sWanderers.spawnTimer != 0) {
            sWanderers.spawnTimer--;
        }
        // (not while a run's path is searched for, which takes its time)
        if (sWanderers.search == WANDERER_NONE) {
            Wanderers_Sweep(field);
        }
    } else if (sWanderers.entering && sWanderers.sweeps < WANDERER_FILL_SWEEPS && sWanderers.search == WANDERER_NONE) {
        // (a new population's fill sweeps go on while the field's entry pauses it, as the warp fades in: those placed
        // then are off the screen, data only until the player comes near, so that the fill isn't left for the frames
        // after it)
        sWanderers.offScreenOnly = TRUE;
        Wanderers_Sweep(field);
        sWanderers.offScreenOnly = FALSE;
    }
}

BOOL PaperWhite2_WanderersCheckGridCollision(const FieldActor *actor, s16 x, s16 z, BOOL blocked) {
    Field *field = sWanderers.field;
    Wanderer *list = Wanderers_List();
    u32 i;

    if (blocked || field == NULL || field->player == NULL) {
        return blocked;
    }
    for (i = 0; i < WANDERER_RECORDS; i++) {
        Wanderer *wanderer = &list[i];

        // (one not drawn, held back from a full view or far off, is no wall: it goes if its tile is taken)
        if (wanderer->actor == WANDERER_NONE || !Wanderers_Covers(wanderer, x, z)) {
            continue;
        }
        // (one going is no wall for the player, whom one running off or sinking never holds up)
        if (actor == FieldPlayer_GetActor(field->player) && Wanderers_IsGoing(wanderer)) {
            continue;
        }
        // The player's step into one touches it, unless it's going (or about to), landing or its sprite is loading
        if (actor == FieldPlayer_GetActor(field->player) && !Wanderers_IsGoing(wanderer) && !wanderer->leaveNow &&
            wanderer->state != WANDERER_LANDING && !wanderer->loading && sWanderers.touch == WANDERER_NONE) {
            Wanderers_Touch(wanderer, (s32)i, FALSE, wanderer->friendly ? WANDERER_TOUCH_MEET : WANDERER_TOUCH_BATTLE);
        }
        return TRUE;
    }
    return FALSE;
}

// The mood one met with A starts its first meeting at (WANDERER_MET_MOOD and the rest): lower for a rarer tier and for
// an aggressive one
static s32 Wanderers_MetMood(const Wanderer *wanderer) {
    s32 mood = WANDERER_MET_MOOD;

    if (wanderer->tier == ENCOUNTERS_TIER_UNCOMMON) {
        mood -= WANDERER_MET_MOOD_STEP;
    } else if (wanderer->tier != ENCOUNTERS_TIER_COMMON && wanderer->tier != ENCOUNTERS_TIER_NONE) {
        mood -= 2 * WANDERER_MET_MOOD_STEP;
    }
    if (wanderer->wanders == ENCOUNTERS_WANDERS_AGGRESSIVE) {
        mood -= WANDERER_MET_MOOD_STEP;
    }
    return mood < WANDERER_MET_MOOD_LEAST ? WANDERER_MET_MOOD_LEAST : mood;
}

// A meeting (a friendly one's, or one's met with A): its memory started at its first, at a friendly one's mood or a
// lower one (Wanderers_MetMood), and the menu's script run with its Pokémon
static GameEvent *Wanderers_MeetingScript(GameEvent *event, WandererTouch *touch, Wanderer *wanderer) {
    u32 actorId = WANDERER_ACTOR_FIRST + touch->index;
    GameEvent *script;
    ScriptWork *work;

    if (!wanderer->met) {
        PaperWhite2_Interact_Reset(actorId, wanderer->friendly ? WANDERER_FRIENDLY_MOOD : Wanderers_MetMood(wanderer));
        wanderer->met = TRUE;
    }
    sWanderers.meeting = touch->index;
    sWanderers.outcome = INTERACT_WANDERER_STAYS;
    script = EventScriptCall_Create(GameEvent_GetGameSystem(event), SCRID_WANDERER_FRIENDLY, NULL, HEAPID_FIELDMAP);
    work = EventScriptCall_GetWork(script);
    ScriptWork_SetWkValue(work, WANDERER_WORK_SPECIES, touch->param.species);
    ScriptWork_SetWkValue(work, WANDERER_WORK_LEVEL, touch->param.level);
    ScriptWork_SetWkValue(work, WANDERER_WORK_ACTOR, actorId);
    ScriptWork_SetWkValue(work, WANDERER_WORK_FORM, touch->param.form);
    ScriptWork_SetWkValue(work, WANDERER_WORK_SHINY, wanderer->shiny);
    ScriptWork_SetWkValue(work, WANDERER_WORK_ABILITY,
                          touch->param.hiddenAbility ? WANDERER_ABILITY_HIDDEN : WANDERER_ABILITY_EITHER);
    ScriptWork_SetWkValue(work, WANDERER_WORK_GENDER, wanderer->gender);
    ScriptWork_SetWkValue(work, WANDERER_WORK_FRIENDLY, wanderer->friendly);
    ScriptWork_SetWkValue(work, WANDERER_WORK_PID_LOW, touch->param.pid & 0xffff);
    ScriptWork_SetWkValue(work, WANDERER_WORK_PID_HIGH, touch->param.pid >> 16);
    return script;
}

// A meeting over, as its script said: it stays (and goes on wandering), or its battle starts (with the catch bonus the
// script set, or enraged, when it's friendly no more); one that ran off or joined is already going.
// FALSE where there's no battle
static BOOL Wanderers_EndMeetingEvent(GameEvent *event, WandererTouch *touch, Wanderer *wanderer) {
    u32 outcome = sWanderers.outcome;

    sWanderers.meeting = WANDERER_NONE;
    sWanderers.touch = WANDERER_NONE;
    if (wanderer->state != WANDERER_TOUCHED) {
        return FALSE;
    }
    if (outcome != INTERACT_WANDERER_BATTLE && outcome != INTERACT_WANDERER_ATTACKS) {
        wanderer->state = WANDERER_IDLE;
        wanderer->timer = WANDERER_PAUSE_MIN;
        return FALSE;
    }
    if (outcome == INTERACT_WANDERER_ATTACKS) {
        wanderer->friendly = FALSE;
        PaperWhite2_Interact_SetEnraged(TRUE);
    }
    PaperWhite2_WandererStore()->battle = touch->index;
    GameEvent_ChainNext(event, EventWildBattleCall_CreateWanderer(Field_GetEncountSystem(touch->field),
                                                                  &wanderer->param, touch->encType));
    return TRUE;
}

// The touch: the two face each other, its cry, a moment, then the battle; or, with one met, a note over a friendly one
// (a "?" over another), its cry, and its meeting's script (whose end may start the battle); or, with one that runs off
// at A, it goes at once in its way of going
static GameEventReturnCode Wanderers_TouchEvent(GameEvent *event, u32 *state, void *data) {
    WandererTouch *touch = data;
    Field *field = touch->field;
    WandererStore *store = PaperWhite2_WandererStore();
    Wanderer *wanderer = &store->list[touch->index];
    FieldActor *player = FieldPlayer_GetActor(field->player);

    switch (*state) {
    case 0: {
        u8 dir = Wanderers_DirTo(wanderer->x - GetGPosX(player), wanderer->z - GetGPosZ(player));

        SetActorFaceDir(player, dir);
        if (touch->kind == WANDERER_TOUCH_RUN) {
            // (once the event is over, from where it stands)
            wanderer->state = WANDERER_IDLE;
            wanderer->leaveNow = TRUE;
            sWanderers.touch = WANDERER_NONE;
            return GAMEEVENT_DONE;
        }
        // (DIR_UP and DIR_DOWN, DIR_LEFT and DIR_RIGHT are each other's)
        wanderer->facing = (u8)(dir ^ 1);
        // A "!" over the one walked into, the surprised one, with the bubble's sound; a met one's note or "?"
        if (touch->kind == WANDERER_TOUCH_MEET) {
            Wanderers_Bubble(field, wanderer, wanderer->friendly ? EMOTION_BUBBLE_NOTE : EMOTION_BUBBLE_QUESTION, TRUE);
        } else if (touch->touchedPlayer) {
            FldeffEmotionBubble_SetActor(field->fieldEffects, player, EMOTION_BUBBLE_EXCLAMATION, TRUE);
        } else {
            Wanderers_Bubble(field, wanderer, EMOTION_BUBBLE_EXCLAMATION, TRUE);
        }
        if (!GFL_SndIsLoadThreadRunning()) {
            PokeVoice_Play(touch->param.species, touch->param.form, WANDERER_CRY_PAN, 0, 0, 0, 0, NULL);
        }
        touch->wait = WANDERER_TOUCH_FRAMES;
        (*state)++;
        break;
    }
    case 1:
        if (touch->wait-- != 0) {
            break;
        }
        if (touch->kind == WANDERER_TOUCH_MEET) {
            GameEvent_ChainNext(event, Wanderers_MeetingScript(event, touch, wanderer));
            (*state) = 3;
            break;
        }
        // (it stays on the field through the battle's transition, and in the store through the battle: the field
        // back, its battle's result says whether it stays, Wanderers_EndBattle)
        store->battle = touch->index;
        GameEvent_ChainNext(
            event, EventWildBattleCall_CreateWanderer(Field_GetEncountSystem(field), &touch->param, touch->encType));
        (*state)++;
        break;
    case 3:
        // (the battle, where it ends in one, then done)
        if (!Wanderers_EndMeetingEvent(event, touch, wanderer)) {
            return GAMEEVENT_DONE;
        }
        *state = 2;
        break;
    default:
        return GAMEEVENT_DONE;
    }
    return GAMEEVENT_CONTINUE;
}

// How A at a wanderer goes: a friendly one, or one met before, is met (again); a shiny one attacks; any other is met,
// attacks or runs off, by the shares (WANDERER_MEET_*_SHARE, an aggressive one's own)
static u8 Wanderers_TalkKind(const Wanderer *wanderer) {
    u32 meet = WANDERER_MEET_SHARE;
    u32 attack = WANDERER_MEET_ATTACK_SHARE;
    u32 run = WANDERER_MEET_RUN_SHARE;
    u32 roll;

    if (wanderer->friendly || wanderer->met) {
        return WANDERER_TOUCH_MEET;
    }
    if (wanderer->shiny) {
        return WANDERER_TOUCH_BATTLE;
    }
    if (wanderer->wanders == ENCOUNTERS_WANDERS_AGGRESSIVE) {
        meet = WANDERER_MEET_AGGRESSIVE_SHARE;
        attack = WANDERER_MEET_AGGRESSIVE_ATTACK_SHARE;
        run = WANDERER_MEET_AGGRESSIVE_RUN_SHARE;
    }
    roll = GFL_RandomLC(meet + attack + run);
    if (roll < meet) {
        return WANDERER_TOUCH_MEET;
    }
    if (roll < meet + attack) {
        return WANDERER_TOUCH_BATTLE;
    }
    return WANDERER_TOUCH_RUN;
}

// A at a wanderer in front of the player, standing, touches it, as Wanderers_TalkKind says (the field's NPCs and
// signs come first, and the follower's A after: fieldmap_event.c)
static void Wanderers_CheckTalk(Field *field) {
    FieldActor *player = FieldPlayer_GetActor(field->player);
    Wanderer *list = Wanderers_List();
    u8 dir;
    s16 x;
    s16 z;
    u32 i;

    if (!(GCTX_HIDGetPressedKeys() & PAD_BUTTON_A) || FieldPlayer_GetExState(field->player) != 0) {
        return;
    }
    dir = (u8)GetActorFaceDir(player);
    if (dir >= 4) {
        return;
    }
    x = (s16)(GetGPosX(player) + DIR_DX[dir]);
    z = (s16)(GetGPosZ(player) + DIR_DZ[dir]);
    for (i = 0; i < WANDERER_RECORDS; i++) {
        Wanderer *wanderer = &list[i];

        if (wanderer->actor != WANDERER_NONE && !wanderer->loading && !wanderer->leaveNow && !wanderer->leaving &&
            (wanderer->state == WANDERER_IDLE || wanderer->state == WANDERER_WALKING) &&
            Wanderers_Covers(wanderer, x, z)) {
            Wanderers_Touch(wanderer, (s32)i, FALSE, Wanderers_TalkKind(wanderer));
            return;
        }
    }
}

GameEvent *PaperWhite2_WanderersGridEvent(GameSystem *gsys, Field *field, GameEvent *event) {
    GameEvent *touchEvent;
    WandererTouch *touch;
    Wanderer *wanderer;
    u32 observe;

    if (event != NULL || sWanderers.field != field || field->fadeFlag || Field_IsEventRunning(field) ||
        field->player == NULL) {
        return event;
    }
    observe = FieldPlayer_GetMoveObserveStatus(field->player);
    if (observe != PLAYER_OBSERVE_NONE && observe != PLAYER_OBSERVE_END) {
        return event;
    }
    if (sWanderers.touch == WANDERER_NONE) {
        Wanderers_CheckTalk(field);
        if (sWanderers.touch == WANDERER_NONE) {
            return event;
        }
    }
    wanderer = &Wanderers_List()[sWanderers.touch];
    touchEvent = GameEvent_Create(gsys, NULL, Wanderers_TouchEvent, sizeof(WandererTouch));
    touch = GameEvent_GetData(touchEvent);
    touch->field = field;
    touch->param = wanderer->param;
    touch->encType = wanderer->encType;
    touch->index = sWanderers.touch;
    touch->touchedPlayer = sWanderers.touchedPlayer;
    touch->kind = sWanderers.touchKind;
    return touchEvent;
}

BOOL PaperWhite2_WanderersEmote(u32 actorId, u32 emote) {
    Field *field = sWanderers.field;
    Wanderer *wanderer;

    if (field == NULL || actorId < WANDERER_ACTOR_FIRST || actorId >= WANDERER_ACTOR_FIRST + WANDERER_RECORDS) {
        return FALSE;
    }
    wanderer = &Wanderers_List()[actorId - WANDERER_ACTOR_FIRST];
    if (wanderer->state == WANDERER_FREE || wanderer->actor == WANDERER_NONE ||
        wanderer->billboard[1] == BILLBOARD_ACTOR_NONE) {
        return FALSE;
    }
    return FollowingEffects_EmoteBeginQuad(field->actorSystem, wanderer->billboard[1], Wanderers_HeadRows(wanderer),
                                           emote);
}

BOOL PaperWhite2_WanderersRecall(u32 actorId, u32 ball) {
    Field *field = sWanderers.field;
    Wanderer *wanderer;
    VecFx32 feet;
    u16 objCode;

    if (field == NULL || actorId < WANDERER_ACTOR_FIRST || actorId >= WANDERER_ACTOR_FIRST + WANDERER_RECORDS) {
        return FALSE;
    }
    wanderer = &Wanderers_List()[actorId - WANDERER_ACTOR_FIRST];
    if (wanderer->state == WANDERER_FREE || wanderer->actor == WANDERER_NONE || wanderer->loading ||
        Wanderers_Drawn(wanderer) == BILLBOARD_ACTOR_NONE) {
        return FALSE;
    }
    // (the sprite it shows now, as Wanderers_Drawn's billboard)
    objCode = wanderer->inFlight && wanderer->hasFly ? Wanderers_FlyCode(wanderer) : wanderer->objCode;
    Wanderers_Feet(wanderer, &feet);
    if (!FollowingEffects_RecallQuad(field->actorSystem, Wanderers_Drawn(wanderer), objCode, &feet, ball)) {
        return FALSE;
    }
    // (the silhouette is the effect's own copy of its quad)
    Wanderers_Remove(field->actorSystem, wanderer);
    return TRUE;
}

void PaperWhite2_WanderersEndMeeting(u32 outcome) {
    Field *field = sWanderers.field;
    Wanderer *wanderer;

    if (field == NULL || sWanderers.meeting == WANDERER_NONE) {
        return;
    }
    wanderer = &Wanderers_List()[sWanderers.meeting];
    sWanderers.outcome = (u8)outcome;
    if (wanderer->state != WANDERER_TOUCHED) {
        return;
    }
    if (outcome == INTERACT_WANDERER_RUNS_OFF) {
        // (in one of its ways; unseen, it's gone at once)
        Wanderers_StartLeave(field, wanderer);
    } else if (outcome == INTERACT_WANDERER_JOINED) {
        Wanderers_Remove(field->actorSystem, wanderer);
    }
}

BOOL PaperWhite2_WanderersUseObjCode(u16 objCode) {
    Wanderer *list = Wanderers_List();
    u32 i;

    for (i = 0; i < WANDERER_RECORDS; i++) {
        if (list[i].state != WANDERER_FREE && list[i].actor != WANDERER_NONE &&
            (list[i].objCode == objCode || (list[i].hasFly && Wanderers_FlyCode(&list[i]) == objCode))) {
            return TRUE;
        }
    }
    return FALSE;
}

#ifdef PAPERWHITE2_DEBUG_MENU
BOOL PaperWhite2_WanderersGetInfo(u32 index, WandererInfo *out) {
    Wanderer *list = Wanderers_List();
    u32 i;

    MI_CpuFill8(out, 0, sizeof(WandererInfo));
    for (i = 0; i < WANDERER_RECORDS; i++) {
        const Wanderer *wanderer = &list[i];

        if (wanderer->state == WANDERER_FREE || wanderer->actor == WANDERER_NONE) {
            continue;
        }
        if (index-- != 0) {
            continue;
        }
        out->species = wanderer->param.species;
        out->level = wanderer->param.level;
        out->shiny = wanderer->shiny;
        out->state = wanderer->loading ? WANDERER_LOADING : wanderer->state;
        out->x = wanderer->x;
        out->z = wanderer->z;
        return TRUE;
    }
    return FALSE;
}
#endif
