# Paper White 2's data files: what each controls, who packs it, who edits it

Where to edit the hack's data. Everything here is in the repository (`res/`, `include/paperwhite2/`) and is turned into
the ROM by `python3 configure.py w2_us --hack && ninja`. "Edited by" names the editor page (`editor/src/modules/<dir>`,
each module's title in quotes); "by hand" means no editor page writes it, so edit the JSON (its `*.schema.json` beside
it says what is allowed) or, for art, the PNG. "Packed by" is the tool in `tools/` that the build runs; the archive is
the game's NARC (`a/x/y/z`) it goes into, or the header it writes (`build/generated/include/paperwhite2/...`) for the
hack's C code to read.

Written 2026-12-21 from `configure.py` (`HACK_ARCHIVE_MEMBERS`, `HACK_MEMBER_EXTRA_SOURCES`, the hack's ninja rules) and
a search of `editor/` for each path. `git diff w2-original -- res/` shows every change from the clean data.

## `res/paperwhite2/`: files

| File | Controls | Packed by | Edited by |
| --- | --- | --- | --- |
| `berry_flavours.json` (+ `.schema.json`) | Each berry's five flavour strengths, for the bag's flavour chart and the interaction menu's berry scoring | `berry_flavours.py` into `berry_flavours_config.h` | "Item" (a berry's Flavours section) |
| `follower_camera_fixes.json` (+ `.schema.json`) | The follower shadow's camera fixes per camera setup (`z_buffer`, `near`, `scale_offset`, `w_pull`) | `following_camera_fixes.py` into a header | "Overworld Editor" (zone header's Follower camera fix) / by hand (`camera_audit.py` finds the setups) |
| `palette_variation.json` (+ `.schema.json`) | The per-individual palette variation's settings | `palette_variation.py` into `palette_variation_config.h` | "Pokémon Editor" (palette variation) |
| `type_colors.json` (+ `.schema.json`) | Each type's HUD fill and edge colours, Fairy's included | `type_colors.py` into `type_colors_config.h` | "Graphics & Palettes" (types) |
| `level_scaling.json` | The wild and trainer level scaling by badge | `encounters.py` (the Pokédex area data, a/1/5/7) and the trainer-scaling pack | "Encounter Editor", "Trainer Editor" |
| `icon_tone.json` | Each Pokémon icon's tone, for the icon palettes | `poke_icons.py` into a/0/0/7 | "Sprite Editor" |
| `season_preview.json`, `version_preview.json` | The Season app's and Alter Unova's preview spots and cameras | `season_preview.py` into `season_preview_config.h` | by hand |
| `icon_remap_choices.json` | The icon palette remap tool's recorded choices | `icon_remap.py` (a tool, not the build) | "Sprite Editor" (through `icon_remap.py`) |
| `sprite_review.json` | Which sprites the user has reviewed | nothing (editor state) | "Sprite Editor" |

## `res/paperwhite2/`: directories

| Directory | Controls | Packed by | Edited by |
| --- | --- | --- | --- |
| `art/` (`targets.json`) | Which graphics the palette page can edit (copyright notice, boot screen, title screen, the Pokédex's pages, the Entree's screens and page arrows) | nothing (editor's list of targets, with `guides` outlining where the game draws over each) | "Graphics & Palettes" |
| `banner/` | The ROM's banner: title, icon bitmap and palette, animation | the ROM rule in `configure.py` (`banner.yaml`) | by hand (PNG and YAML) |
| `battle/` | `damage_digits.png`, the damage numbers' digits | `damage_digits.py` into a/0/1/1 (colours from `entralink/buffs.json`) | "Graphics & Palettes" (Sprite sheets: import, tier colours and layout; pixels by hand) |
| `cgear/` | The C-Gear's pages: map, home, loading and berry page art, the map's anchors and routes, game colours | `cgear_pictures.py`, `cgear_pages.py`, `cgear_routes.py`, `cgear_sprites.py` into a/2/8/7 | "C-Gear Pictures" (the pictures), "Graphics & Palettes"; the rest by hand (`cgear/README.md`) |
| `cgear_pictures/` | The C-Gear's pictures the player can pick | `cgear_pictures.py` into a/2/8/7 | "C-Gear Pictures" |
| `conditions/` | The condition table: zone and terrain groups, script conditions, debug samples (weather, time, season rules) | `conditions.py` into a/0/9/6 | "Conditions" (`design/conditions.md`) |
| `dexnav/` | The DexNav's art templates (`templates/`) and README | `dexnav_templates.py` generates the art; nothing is packed from here | by hand (art) |
| `encounters/` | Wild encounters: `settings.json`, `groups.json`, `areas/` (rates by season, time and weather), `species/` (overworld blocks: where a wanderer is met, how it wanders, its grass, how it goes and comes, how fast it runs off, its own walking and flying sprites, and its water cut by facing) | `encounters.py` into a/1/2/7 and the Pokédex's habitat data (a/1/5/7, `res/pokedex/habitats`) | "Encounter Editor" (also read by "Overworld Editor" and "Weather Editor") |
| `entralink/` | The Entralink roguelike: `run.json`, `buffs.json`, `items.json`, `legendaries.json`, `records.json`, `progress_ids.json`, `flower_tiles.json`, `rooms/`, `templates/`, marker and buff-icon art | `entralink_run.py`, `entralink_records.py` (records.json, and the Nightmare codex from the rooms' enemies), `entralink_random.py`, `entralink_buffs.py`, `entralink_flowers.py`, `entralink_marker_art.py` into a/0/4/7 and headers | "Entree" |
| `field_tints/` | The field's light tints (`tints.json`) | `field_tints.py` into a header | "Weather Editor" (Custom tints; "Entree" reads it) |
| `following/` | The follower runtime: `dialogue/`, `interactions.json`, `pools.json`, `emotes`, `effects`, ball art | `following_dialogue.py`, `following_assets.py` and the follower packers into a/0/4/7, a/0/4/8 and `following/` data | "Follower Editor"; the dialogue also in "Text Editor" |
| `fonts/` | Glyph art that replaces the game's font characters (`font<N>_<hexcode>.png` + `.json`) | `font_glyphs.py` into a/0/2/3 | by hand (`fonts/README.md`) |
| `interact/` | The interaction menu: `interact.json`, `species_flavours.json`, `menu.png` | `interact_data.py` into a header; `interact_menu_art.py` into a/0/2/5 | "Pokémon Editor", "Script Editor" |
| `map_grass/`, `map_objects/`, `map_projects/`, `map_styles/` | The map maker's grass, objects, drafted maps and styles (`design/map-editor.md`) | `map_maker.py`, `map_grass.py`, `map_objects.py`, `map_reader.py` (editing and export, not the normal build) | "Map Editor" |
| `overworld/` | Per-zone overworld data: `groups.json`, one file per zone (`route_20.json`, `virbank_city.json`, ...) | `overworld.py` (with `res/field/events`) into a/1/2/6; `overworld_palettes.py` for palettes | "Overworld Editor" (also "Join Avenue", "Rig Editor", "Entree") |
| `pokedex_art/` | The Pokédex screens' art: area icons, boxes, evolution balls, info pages | `pokedex_area.py`, `pokedex_evo.py`, `dex_flavour.py` into a/1/5/7 | by hand (art; `pokedex_templates.py` makes the templates) |
| `pokemon_center/` | The Pokémon Center's services (`services.json`) | `pokemon_center.py` into a header | "Pokémon Center" |
| `roamers/` | The roaming legendaries: `roamers.json`, `routes.json` | `roamers.py` into a header (a/2/8/7 for the C-Gear's visited places); each roamer's `hints` into the text bank `roamer_hints` (`res/text/system/roamer_hints.txt`, `\from{roamers.hints}`) | "Roamers" (also each roamer's C-Gear Map icon: cell and colour, and its gate board hints) |
| `scripts/` | The Script Editor's script language: `commands.json`, `globals.json`, `movements.json`, `notes.json`, `templates.json` | nothing (read by the Script Editor and the script translator) | "Script Editor", "Flag and Var Reference" |
| `wanderer_ripple/` | `ripple.png`, the wanderers' own ring on the water (a copy of the rippling water phenomenon's two textures, the original's by default) | `wanderer_ripple.py`, through `encounters.py` into a/1/2/7 | "Graphics & Palettes" (Sprite sheets) |
| `trainer_scaling/` | Trainer party scaling (`trainer_scaling.json`) | `trainer_scaling.py` | "Trainer Editor" |

## Other `res/` data the hack added or changed

| Path | Controls | Packed by | Edited by |
| --- | --- | --- | --- |
| `res/pokedex/habitats/` | Template of the Habitat List; its species lists are generated from `res/paperwhite2/encounters/` at build time (`encounters.py habitats`, `HABITAT_SPECIES_MAX` 30 per area, the rest in the Habitat Dex file) | `tools/data/habitat_data.py` (a/2/9/6) | by hand (the species come from the Encounter Editor's data) |
| `res/field/actors/followers/` | One row per follower (species, form, animation profile, sprite) and its sheet | `field_actor_data.py` | "Follower Editor", "Rig Editor", "Sprite Editor" (sheets' pixels; New walking sheet points the rows) |
| `res/field/actors/pokemon/` | Walking sprites of the added species and forms | `field_actor_data.py` | "Follower Editor" (walking sprites), "Sprite Editor" (pixels; New walking sheet) |
| `res/pokemon/<group>/shiny_2.pal` to `shiny_4.pal`, `shiny_variants.json` | A group's alternate shiny palettes and their weights (`design/shiny-palettes.md`, "As built"; none committed yet) | `tools/paperwhite2/shiny_variants.py` (the table header), `poke_icons.py` (a/0/0/7), `field_actor_data.py` (a/0/4/7) | "Pokémon Editor" (Shiny variants) |
| `res/pokemon/*/form_N/`, new species folders | Added forms and species: `data.json`, art, palettes, icons | `species_data.py`, `pokemon_graphics.py`, `poke_icons.py` | "Pokémon Editor", "Sprite Editor", "Rig Editor" |
| `res/field/maps/models/` | The map chunks; the hack's build also derives each chunk's tree tiles from its tree textures and collision, for fleeing wanderers to dash into (`encounters.md`, "Wanderers: into the trees"), and its water the player can reach, from the collision and the matrices (`res/field/matrices`, `res/field/map_replacements`), for water wanderers to appear on ("Wanderers on water"), and its spawn tiles (any collision layer's grass, and the reachable water), the only tiles whose terrain the wanderers' sweep reads ("Wanderers: the frame's cost") | `tools/data/map_model_data.py` into a/0/0/8; the tree tiles, reachable water and spawn tiles by `tools/paperwhite2/tree_tiles.py`, a member after the models (`PWT3`) | "Map Editor" (both follow its edits; `tree_tiles.py check ZONE` draws them) |
| `res/field/cameras/` | Per-area camera setups (`areas/`, `defaults.json`) | `tools/data/camera_data.py` into a/1/5/6 | "Overworld Editor" / by hand |
| `res/field/rails/` | Rails (fixed camera paths) of the added or changed maps | the rails packer | "Map Editor" / by hand |
| `res/demo/cdemo_openingsw/` | The opening demo's graphics for both versions | the demo packer | by hand (art) |
| `res/field/events`, `res/field/zones`, `res/field/scripts` | Zones' events, headers and scripts | `event_data.py`, `zone_data.py`, the script packer | "Overworld Editor", "Script Editor" |
| `res/text/` | All the game's text | `tools/text/` | "Text Editor" |
| `res/field/shops/` | Shops, tutors, Pokémon Center and Poké Mart stock | `shop_data.py` | "Shop Editor" |
| `res/trainers/`, `res/moves/`, `res/abilities/`, `res/items/` | Trainers, moves, abilities, items (new moves and abilities through `tools/paperwhite2/{moves,abilities}.py`, which the editors run; a new item by hand in an unused slot, reference/ids.md) | the matching `tools/data/` packers | "Trainer Editor", "Move Editor", "Ability Editor", "Item" |

## Notes

- Files that have a `.schema.json` beside them are checked against it by their packer: `berry_flavours`,
  `follower_camera_fixes`, `palette_variation` and `type_colors` have theirs in `res/paperwhite2/`; the directories
  hold one per file type.
- `build/`, `extract/` and `orig/` are never committed. The build makes the Pokédex Flavour from the user's own other
  games' ROMs in `orig/dex_*` when they are there; without them the Flavour has fewer entries.
- "Edited by" was found by searching `editor/src` and `editor/server` for each path; entries marked "/" are the
  likelier of two and should be confirmed when the page is documented. `roamers/` and `conditions/` have their pages
  since 2026-12-21 (Roamers, Conditions).
