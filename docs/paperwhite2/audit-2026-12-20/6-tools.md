# Review 6: tools/paperwhite2 and hack parts of configure.py (read-only, sampled: ~25 of 110 files read in depth)

## Bugs
1. configure.py:445-452 + 469-494 (script_imports) + tools/paperwhite2/encounters.py:905: habitat_dex() imports
   `tools.data.habitat_data.AREAS` inside a function. script_imports skips function-level imports, and
   HACK_GENERATED_DATA["res/pokedex/habitats"] (configure.py:427) lists neither tools/data/habitat_data.py nor anything
   that covers it. Failure: reorder/add an area in habitat_data.AREAS; the .stamp doesn't rebuild, so
   build/paperwhite2/generated/habitats/<habitat dex file> keeps the old area order while the Habitat List pack (which
   does depend on habitat_data.py) is new, so offsets and areas disagree. Confidence medium (I did not run a build).
2. tools/paperwhite2/battle_sprite.py:465 and :1230 (followers_of, follower_rows): `except (OSError, ValueError): continue`
   silently drops any follower data.json that fails to parse. Failure: a typo in one follower's JSON makes its battle
   sprite/palette vanish from the output with no message (other packers raise DataError). Confidence high on the
   behaviour; impact low-medium.
3. tools/paperwhite2/encounters.py:818,874-883 (HABITAT_SPECIES_MAX = 30): a habitat with more than 30 species is cut
   to 30 and only a stderr line is printed; ninja hides stderr on success. Failure: species past the 30th rank vanish
   from that area's Habitat List. Confidence high; may be a deliberate UI limit (comment says the Habitat Dex keeps the rest).
4. tools/paperwhite2/entralink_random.py:78-80: `bst` bands beyond the 3rd are ignored, and an empty `bst: []` silently
   becomes DEFAULT_BST (`given.get("bst") or DEFAULT_BST`). Failure: user lists 4 bands, 4th has no effect, no error.
   Low impact, confidence high.
5. No species-cap bugs found in the sampled tools: species_list.SPECIES_MAX=1023 and encounters.SPECIES_MAX=1024 (a
   count) are consistent; the 649 constants (dex_flavour.py:153-157, pokedex_save.py:41,64) are deliberate (other
   games' entries, original language bits). Note pokedex_save.py's area keeps the language bits only for species
   1-649 (LANGUAGE_BYTES 0x238 = 7 x 649 bits), so added species have no per-language "seen" bits: a design limit, not a bug.
6. pytest tests (tools/paperwhite2/test_*.py, 10 files import pytest) are not run by any CI workflow (only
   tools.build.test_deadstrip is, .github/workflows/compile.yml:36) and pytest is not installed in .venv or system
   python3 here. Could not run them. A regression in packers goes unnoticed until a user builds.

## Dead/unwired (no reference in configure.py, editor/, tools/, docs/ other than STATUS.md history)
One-off trial/import tools from the 2026-10 move onto the decomp (zero references anywhere):
- import_res.py, import_trainers.py, json_diff.py, semantic_diff.py, map_sections.py, map_terrain_import.py,
  member_diff.py (all read extract/base_dump and extract/pw2_dump or the old hack ROM's files, which no longer exist
  for a fresh clone).
- Only STATUS.md mentions: narc_diff.py, events_lenient.py, dexnav_templates.py (dexnav_templates is a live art
  generator for the user, just undocumented outside STATUS; keep it, but add it to docs/paperwhite2/design/dexnav.md).
- import_following_assets.py: referenced by following-pokemon.md/features.md, one-time import from a ROM.
- overworld_palettes_convert.py: self-described one-time conversion kept for record (docstring honest).
- check_header_crc.py is wired (configure.py:1029/1200), fine.
- Tests with no non-doc reference are normal.
Suggest moving the first group to tools/paperwhite2/oneoff/ or deleting; they depend on removed extract/*_dump paths.

## Fresh-clone requirements
- Hack build needs orig/baserom_w2_us.nds (configure.py:700,1102; exits "no base ROMs found").
- orig/bios7.bin: only checked at configure time (configure.py:1009, 1545): a warning prints, and if the file is added
  later the build isn't reconfigured (must rerun configure.py). A hack with changed ARM9 fails at ROM build without it.
- orig/dex_*.nds|gba|gbc|gb (configure.py:421): optional; absent ROMs just give fewer Flavour entries, silently, so a
  fresh clone's ROM has an emptier Pokedex Flavour. Added later needs configure rerun (documented in configure.py:416).
- paperwhite2.options.json is created on first hack configure (configure.py:1096); paperwhite2.local optional.
- extract/w2_us (made by the build from the base ROM) is required by pokemon_form.py:168, camera_audit.py:97,
  pokedex_area_templates.py:651, pokedex_templates.py, map_cost.py:53: those are editor/template tools, not the build.
- pytest absent (see Bugs 6).

## Data file map (tool -> files it reads; "edit this" -> effect)
Packed into archives by the hack build (configure.py HACK_ARCHIVE_MEMBERS, HACK_MEMBER_EXTRA_SOURCES):
- a/0/9/6 conditions.py: res/paperwhite2/conditions/ (+ level_scaling.json, zones, include/paperwhite2/conditions.h,
  weather_groups.h). Docs: design/conditions.md, plugins.md.
- a/1/2/6 overworld.py: res/paperwhite2/overworld/ + res/field/events. Docs: design/overworld-editor.md.
- a/1/5/6 tools/data/camera_data.py: res/field/cameras.
- a/1/2/7 encounters.py: res/paperwhite2/encounters/ (settings, areas, species overworld blocks) + conditions + res/pokemon/*/data.json.
  Docs: encounters.md (good). Also generates res/pokedex/habitats -> build (Habitat List, Habitat Dex).
- a/0/4/7 entralink_random.py: res/paperwhite2/entralink/ (run.json, buffs.json, rooms), moves, followers, species.
  Docs: design/memory.md, entralink-* design docs (no single user-facing "edit this" page).
- a/2/8/7 cgear_pictures.py/cgear_pages.py/cgear_routes.py/roamers.py: res/paperwhite2/cgear/, cgear_pictures/,
  res/graphics/c_gear, res/town_map, roamers/ (via roamers.visited_places: town_map only). Docs: design/cgear.md, art.md.
- a/1/5/7 pokedex_evo.py (+ dex_flavour, pokedex_area, pokedex_sprites, habitat_grid, encounters.area_index):
  res/paperwhite2/pokedex_art/ (area_icons.png, area_top_box.png, version_flavour.png), res/pokemon, encounters,
  level_scaling.json. Docs: design/pokedex-area.md, pokedex-flavour.md.
- a/0/1/1 damage_digits.py: res/paperwhite2/battle/damage_digits.png + entralink/buffs.json settings.damage_numbers. Docs: plugins.md, battle-sprites.md.
- a/0/0/7 poke_icons.py: res/pokemon/**/icon*, *.pal, icon_tone.json. Docs: design/shiny-icons.md.
- a/0/2/5 interact_menu_art.py: res/paperwhite2/interact/menu.png. Docs: design/pokemon-interaction.md.
- a/0/2/3 font_glyphs.py: res/paperwhite2/fonts/font<N>_<hexcode>.png (+ .json metrics); has its own README.md there.
Editor/other tools: palette_variation.json (palette_variation.py, design/palette-variation.md), type_colors.json
(type_colors.py, design/fairy-type.md), berry_flavours.json (berry_flavours.py), follower_camera_fixes.json
(following_camera_fixes.py), icon_remap_choices.json (icon_remap.py), season_preview.json/version_preview.json
(season_preview.py), field_tints/, map_grass/map_objects/map_styles/map_projects (map_* tools, design/map-editor.md),
roamers/ (roamers.py), pokemon_center/ (pokemon_center.py), trainer_scaling/ (trainer_scaling.py), scripts/.

## Doc mismatches
- Not mentioned anywhere under docs/: berry_flavours.schema.json, follower_camera_fixes.schema.json,
  palette_variation.schema.json, type_colors.schema.json (schemas, minor); res/paperwhite2/season_preview.json and
  type_colors.json only in plugins.md/fairy-type.md; map_* dirs only in design/map-editor.md and STATUS.
- docs/paperwhite2 has no single "edit this file to change that" index: closest are encounters.md and plugins.md.
  Needs a new section built from the map above.
- dex_flavour.py:35 docstring says "the 650 species' entries" but the table (line 153-157) uses 649: wording only.
- configure.py:416-420 comment block for DEX_FLAVOUR is placed after the FONT_ARCHIVE comments (comments for
  HACK_MEMBER_BUILT precede FONT_ARCHIVE); misleading ordering, no behaviour effect.
- tools whose docstrings say one-time (overworld_palettes_convert.py) are accurate.
Not checked (time): the other ~85 files beyond the grep-level scan; map_*, cgear_import, flag_usage, icon_remap,
battle_sprite internals, palette_remap, entralink_sim/buffs, pokemon_form were not read in detail.
