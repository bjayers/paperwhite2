# Review 4: ov167, ov168, ov298, ov303, ov312 (read-only, 2026-12-20)

What each overlay holds (hack code only):

- **ov167** (battle server): `paperwhite2_battle.c` — handlers of the added moves/abilities (Grav Apple, Bulletproof,
  Body Press, Fickle Beam, Dragon Cheer, Flower Shield, Fairy Lock, Crafty Shield, Syrup, Sweet Syrup, Ripen);
  `paperwhite2_entralink_battle.c` — the Entralink run's buffs in battle, bosses' protections, enemy scaling, damage clamp
  (entralink-buffs.md phases 3-6).
- **ov168** (battle view): damage numbers (3D quads), multi-bar health bars + HP line, move effectiveness preview
  (PMC port), type icon wedges (PMC port), added moves' animations.
- **ov298** (Pokédex detail): Info page (Stats/Data/Moves/Evo/Area/Matchups, Flavour tab, move panel, sprite MCSS).
- **ov303** (Habitat List): Habitat Dex filters/list, its icons, the DexNav app (bag / Y) and `Dexnav_Build` (also used by
  the C-Gear DexNav page in ov082).
- **ov312** (Geonet slot): Season app + 3D season preview.
- No summary-screen code is in these overlays (summary-stats-chart.md is out of this scope).

Checked and found clean (so nobody re-checks them): every DMA source in scope is heap/static (palettes and chars are
heap-built, single-colour `GFL_BGSysUploadStdPalette(&chosen)` is 2 bytes, which `GXi_DmaCopy16` copies by CPU under 29
bytes); archive reads into stack locals are fine (vanilla does the same: `field_g3d_map.c:175`, `day_care.c:1099`);
VBlank TCBs run in the main loop after `OS_WaitIrq` (`main.c:86-87`, `GameUpdateVBlank`), not in the IRQ, so the
`pending` buffers (flavour label, area box, panels palette) can't race the main loop; every Create/Free pair read
(flavour, area, move panel, panels, damage numbers, season preview, habitat dex) frees what it allocates and removes
its TCB first; species beyond 649 are handled (egg moves archive padded 650-686 per new-species.md; evo family reads
for added species; flavour has no entries past Genesect by design — no other game has them); health-bar colours
(9) cover `ENTRALINK_BUFF_BAR_MAX` 10 (index bar-2 ≤ 8); HP digits ≤ 5 vs 0xffff cap; damage-number polygon IDs
(≤ 61) and W steps (≥ 48) stay in range; SetStatStage field order matches `BATTLEMON_ATTACK_STAGE + i`.

## Bugs

1. **Baton's kept stages are lost when Attack was at -6 (rank 2).**
   `src/paperwhite2/ov167/paperwhite2_entralink_battle.c:1095-1101` stores `BATTLEMON_STAT_STAGE_NEUTRAL + stage`
   (NEUTRAL is 6, `include/constants/battle.h:42`, so values are 0..12), and `RestoreBatonStages` at `:1116` treats
   `batonStages[pos][0] == 0` as "nothing kept". With Baton rank 2 (which keeps drops), a Pokémon switched out at
   Attack -6 stores 0 in slot 0, so the entering Pokémon gets none of the kept stages — its +6 Speed, say, is dropped
   too. Also the struct comment at `:116-117` says the kept values are "1 to 13"; they're 0 to 12. Fix: store +1 (as
   the comment says) or keep a separate "kept" flag. Confidence: high (logic), low impact (needs -6 Attack + rank 2).

2. **Type Affinity (the type card) can never be Fairy.** `tools/paperwhite2/entralink_buffs.py:88`
   `CARD_TYPES = 17` ("decision 9: any of the 17", made before Fairy) → `ENTRALINK_BUFF_CARD_TYPES 17`; ov167 loops
   `type < ENTRALINK_BUFF_CARD_TYPES` (`paperwhite2_entralink_battle.c:1774`) and `COND_CARD_TYPE` compares the move's
   type with the card's (`:299-300`), and the offers roll only types 0-16 (`ov012/paperwhite2_entralink_buff_offers.c:242`).
   TYPE_FAIRY is 18, so a Fairy-move team never gets or benefits from a type card. The run state's
   `typeCounts[...][ENTRALINK_BUFF_CARD_TYPES]` (`include/paperwhite2/entralink_run_state.h:118`) is saved, so adding
   Fairy changes that layout. Not mentioned in entralink-buffs.md or fairy-type.md. Confidence: high that Fairy is
   excluded; whether it's intended is the user's call (treat as an unfinished Fairy integration).

No other confirmed bugs in scope. Hardening notes, not confirmed failures:
- `EntralinkBattle_HasModifier` (`:1749-1753`) and `EntralinkBattle_GetAIFlags` (`:1795`) index tier tables with
  `EntralinkRun_GetState()->tier` unchecked (save-derived).
- `paperwhite2_pokedex_info.c:415-425`: `national` is left unset if `PokeDex_GetMode` returns anything but 0-2.
- `paperwhite2_pokedex_info_area.c:1201-1203`: `while (!(seasons & (1 << season))) season++` never ends for a place
  whose season mask is 0; safe only while `encounters.py` never emits one.
- `paperwhite2_pokedex_info_panels.c:1141` declares `u32 message;` that `DrawData` never uses.

## Unfinished

- Type card vs Fairy (Bug 2).
- `docs/paperwhite2/plugins.md:3264` heading is still "Pokédex (in progress)", but ROADMAP marks the pages done.
- `SeasonPreview_Unload` (`ov312/paperwhite2_season_preview.c:340`) is public but used only inside its own file.
- Area glow colours are still placeholders: `paperwhite2_pokedex_info_area.c:321-329` ("placeholders,
  area_glow_template.png's, until the user draws area_glow.png").
- The ov303 DexNav app (`paperwhite2_dexnav.c`) is still reached from the bag's Use and Y (`event_field_proclink.c:763`,
  `event_shortcut_menu.c:477`), while ROADMAP:22/61 say the DexNav "lives on the C-Gear's DexNav page" and the item
  screen's new UI was dropped. It isn't dead, but its screens are the first-pass layout; ROADMAP should say whether the
  item/Y app stays as it is.

## Doc mismatches

1. `docs/paperwhite2/plugins.md` Season app table (the Touch BG 6 row, line 1061) lists the menu's buttons
   as "Set Season, Dynamic Options, Set Hemisphere, and QUIT"; the code has a fourth, **Alter Unova**
   (`paperwhite2_season_app.c` `sSeasonAppMenuButtons`). The list above the table does describe Alter Unova.
2. `paperwhite2_move_preview.c:12-14` header says "Abilities after Teravolt ... leave the move white", but
   `MOVE_PREVIEW_LAST_ABILITY` (`:77-83`) is Ripen/Bulletproof and Bulletproof is handled (`:416-419`).
   plugins.md:4360 has the right version.
3. `entralink-buffs.md:244` (Baton: "at half / in full / and the negative ones are dropped") reads as ranks 1-2
   carrying only boosts; the code, `:744` and `:806` say rank 2 carries drops too and rank 1 drops them. The card's
   rank-2 text in `buffs.json` ("Your boosts carry over a switch") doesn't say that drops carry over either.
4. `pokedex.md:17`, `:74`, `:126` still list "favourite flavour" as a Data row; the built rows are Likes and Dislikes,
   shown once *learned* (not once caught) (`paperwhite2_pokedex_info_panels.c:1164-1167`). `pokedex.md:27-32` and `:102`
   are up to date.
5. `paperwhite2_entralink_battle.c:116-117` comment "1 to 13" (see Bug 1).

## Undocumented for reference

- **plugins.md's "Entralink roguelike (prototype)" section** (line 4455) stops at step 5 (2026-11-17). It doesn't
  point to the battle side: `ov167/paperwhite2_entralink_battle.c` (buff kinds, bucket maths, boss protections,
  scaling, the damage clamp and records), `ov168/paperwhite2_damage_numbers.c`, `ov168/paperwhite2_health_bars.c`,
  their hooks (`btl_server_flow*.c`, `btl_calc.c` inverse chart, `btl_client.c` SC_DAMAGE_NUMBER, `btlv_gauge.c`,
  `btlv_effect.c`). They're documented in `design/entralink-buffs.md` (phases 3-6, lines ~613-1100), so a one-line
  pointer is enough.
- The **inverse type chart** hook (`btl_calc.c:149-160`, `EntralinkBattle_IsInverse`) also changes what the move
  preview shows in inverse runs (it calls the same `BtlCalc_GetTypePairEffectiveness`). Worth a sentence in plugins.md's
  Move Effectiveness Preview section.
- Documented and fine: the Pokédex members 161-167 (plugins.md), the damage-digits member 573 and its tool
  (entralink-buffs.md:1032-1101), Habitat Dex / DexNav (plugins.md:1809/1871, design/dexnav.md), the Season app
  (plugins.md:1004), Type Icons and Move Preview (plugins.md:158/184), the added moves' handlers and animations
  (plugins.md:4334-4390), the Flavour member (pokedex-flavour.md).
- Code-only limits worth a line in entralink-buffs.md: `BATTLE_BUFFS_MAX` 80 (`paperwhite2_entralink_battle.c:37`;
  past it, `AddBuff` drops buffs silently, `:211`), and that the Vampiric 25% cap (`HEAL_ON_DAMAGE_MAX_PERCENT`, `:74`)
  is a C constant, not a buffs.json setting (the cap itself is documented at entralink-buffs.md:1753).
