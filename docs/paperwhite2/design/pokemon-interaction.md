# Pokémon interaction menu (design, not built)

Status: **phase 1 built** (2026-12-16; plugins.md, Pokémon interaction menu): the menu, the berry list, the command, the
memory, the reactions and the test Patrat, plain windows and provisional numbers. Phase 2 in part (2026-12-16): the
catch bonus, the shared routines, the last berry and learned flavours in the save, and the C-Gear berry page (6.5).
The Pokédex's Likes and Dislikes rows are built (2026-12-20, 6.1). Each action once a meeting, greyed after, and the
moods tuned for it (2026-12-21, sections 2.5 and 6.3). The rest of phase 3 below is to come.
Designed 2026-12-11, revised 2026-12-13 (flavour strengths, tiers, the bag chart, the C-Gear berry page). Nothing is built until the user signs this off. The user's mockups
(2026-12-10) set the look; the open questions are in section 11.

A script on an overworld Pokémon (an NPC the user placed, and rarely a docile wanderer) opens a row of three hexagons
by the player and the Pokémon: **Feed** (left), **Battle** (middle) and **Interact** (right, a star), with B as
**Run**. Interact opens the script's own list (Pet, Talk, Play, whatever that Pokémon offers; the user, 2026-12-17). The script decides what each choice does, species by species and NPC by NPC; the game gives it the menu,
the berry picker inside it, a memory of what happened with each Pokémon until the area changes, the reactions'
emotes and the data (each species' liked and disliked flavours, each berry's flavour).

## 1. Goals

- **Something to learn:** each species likes and dislikes the same flavours wherever it is met, so the player
  remembers "Pidgey likes dry" and picks the berry by it, as in the Pokopia games. Not by nature (the user,
  2026-12-10): a nature-based liking would feel random on an overworld Pokémon.
- **Reactions you see:** emote bubbles over the Pokémon (the follower's, and more if needed), its cry, a message only
  when there is something to say.
- **Cheap to write per NPC:** most of the hand-placed Pokémon will use shared script routines with a few settings;
  special ones are written out in full. No flags or variables are needed for an interaction.
- **Not every interaction needs a prize.** A cute or memorable reaction is a reward in itself (the user).

## 2. The menu

### 2.1 Layout

The user's hexagon mockup (2026-12-17), which replaced the four buttons around the pair (built in phase 1):

- **Three hexagons in a row over the player:** Feed on the left, Battle in the middle and a little higher, Interact on
  the right, a few pixels higher overall than the mockup. No text on them (the art says what they are).
- **Under the player when the messages go at the top** (rare; the user, 2026-12-18): the row keeps out of the way of
  the script's messages: a script's message names its own place (scrcmd_msg.c): `SystemMsg`'s top or bottom, or
  AUTO, which follows the last message; a balloon's AUTO is at the top when its actor stands north of the player
  (`ActorMsgWin_CalcWinPosAuto`). There's no screen or camera test in it. So the row follows the script's last message (none yet is the bottom, as
  `SystemMsg`'s AUTO takes it): at the top, the row goes under the pair, Battle in the middle pointing down. A script
  whose Pokémon talks in AUTO balloons asks for the balloon's rule (`INTERACT_MENU_LIKE_TALK`), and any script can
  force either place (`INTERACT_MENU_BELOW`, `INTERACT_MENU_ABOVE`).
- **Only what is offered is shown:** a choice the script's mask leaves out isn't drawn, nor Feed while the bag has no
  berries, nor Interact while its list is empty; the others keep their places. With one choice left it is made at
  once: Battle starts the battle, Feed and Interact open their lists (where B is Run).
- **Drawn with:** the hexagons as sprites (OAM), at about the scale of the mockup, with transparency. The lists' text
  on a background layer, like a message window. Phase 1-2's placeholders are framed windows with words.

### 2.2 Controls

- **Left, Up and Right pick** Feed, Battle and Interact (Left, Down and Right in the row under the pair), **A
  chooses.** Nothing is highlighted when the menu opens; the first press only highlights. Down (Up under the pair)
  does nothing. B is Run (section 4.5).
- **A on Battle starts the battle at once.** A on Feed or Interact opens its list beside the pair (Feed's on the left,
  Interact's on the right), where Up/Down choose, A takes the row and B goes back to the row of hexagons.
- **The menu stays open** after a choice. The script plays the reaction and opens the menu again, with the cursor where
  it was, until it closes the menu (Run, a battle, the Pokémon leaving, or the script deciding the scene is over).
- **The hexagon's states:** still; a white flash when it is picked and when A chooses it; two frames the picked one
  fades between; and maybe a greyed one (unused while unavailable ones are hidden).

### 2.3 The Interact list

The script builds it before opening the menu, like the berry list: each entry is one of the script's own messages and
a value the script gets back (`LIST_CLEAR`, `LIST_ADD`, up to 12). Pet, Talk and Play are the usual ones; a special
Pokémon can offer its own. The list stays until the menu closes, so a script may change it between choices.

### 2.4 The berry picker, Feed's list

The user's mockup: A on Feed opens a panel beside the pair, about 96×32, without leaving the menu.

- **The row:** the berry's icon, name and how many the bag holds (×999 at most), without its flavour (the user's
  second mockup, 2026-12-11: the bag's chart and the C-Gear's berry page show the flavours, section 6.4-6.5). The
  berries above and below by name, with arrows. A drop shadow behind the panel so the names above and below read
  over the map (blended if it works over the 3D, else solid).
- **Up/Down** go through the Berries pocket in its order, **A** feeds the shown berry, **B** goes back to the hexagons.
- **The default** is the berry fed last, kept in the save (one value), or the pocket's first when that one ran out.
- **No berries:** Feed isn't shown (section 2.1).

### 2.5 Each action once a meeting (built 2026-12-21)

Feeding the same Pokémon berry after berry raised its mood as fast as the bag allowed, with a gift chance each time
(the user, 2026-12-21: an exploit). Now **Feed and each Interact entry are used once a meeting**: once a berry is
picked (eaten or refused) Feed is greyed, and once an entry is chosen its row shows greyed (the list's hexagon in the
greyed look, its name in the dimmer letters); Interact greys when all its entries are. Battle ends the meeting
anyway.

- **A greyed choice stays in its place and refuses** with the shake and `SEQ_SE_BEEP` of a move that can't be made
  (Battle's key again), along its key's way (Feed and Interact left and right, a list row left and right). Skipping it
  was the other way; but each button has its own key (Left, Up or Down, Right) rather than a cursor that steps
  through them, so a skipped button would make its key silently do nothing, and a list that skips rows would hide
  what was done. Greyed-and-refusing keeps the menu's shape and tells the player "done already". The cursor never
  rests on a greyed button: after a choice it moves to the first of Feed and Interact that can still be chosen (never
  Battle, so a hurried A can't start one), or to none.
- **A menu with one choice that is used up** doesn't open it by itself: it waits, and B runs as usual.
- **Remembered** in the Pokémon's memory (section 5): Feed by its `FED` mark, set by the menu as the berry is picked
  (so a script's own `on feed` counts too); the entries by their values (a bit each, 1 to 15, beside the marks). So it
  lasts as the mood does: until the zone changes. A battle's return to the same zone keeps it; it isn't saved, so
  continuing a save starts afresh; coming back to the area is a new meeting.
- **Repeats, where the script wants them:** the option `repeat_feed` (`INTERACT_MENU_REPEAT_FEED` in MENU_OPEN's mask)
  for a Pokémon that can be fed again and again (a Munchlax), and `entry(line, repeat)` (`INTERACT_ENTRY_REPEAT` in
  LIST_ADD's value) for an entry that can (Route 19's Patrat's Talk, which only shows its mood). An interaction written
  before has neither and is once, the new usual. A script can offer Feed again by clearing `FED` (CLEAR_MARK).
- **Pet first is wasted:** below friendly it backs off, and Pet is then used. Feed first (section 4.4).

## 3. Script commands

As built, these are one command, `Interact ACTION, ARG1, ARG2, RESULT`, in overlay 12 with the hack's other commands,
its actions in `include/paperwhite2/interact_actions.h` (plugins.md, Pokémon interaction menu). The table is the first
proposal, kept for the reasoning; the header has the real actions and the choices (Feed, Battle, Interact, Run).

| Command | What it does |
| --- | --- |
| `InteractMenuOpen ACTOR, MASK` | Puts the menu up around the player and actor ACTOR (an NPC's ID on the map). MASK: which of Battle, Feed, Pet and Talk are offered (the others greyed, or hidden: to choose) |
| `InteractMenuChoose RESULT` | Waits for a choice: `INTERACT_BATTLE`, `INTERACT_TALK`, `INTERACT_FEED`, `INTERACT_PET`, or `INTERACT_RUN` for B. For Feed, the berry is chosen in the panel first and its item ID goes in 0x8004 (or the result is `INTERACT_NONE` when the player backed out of the panel and then pressed B) |
| `InteractMenuClose` | Takes the menu down |
| `InteractBerryReaction SPECIES, ITEM, RESULT` | The tier (section 6.3): `REACTION_FAVOURITE`, `REACTION_LOVES`, `REACTION_LIKES`, `REACTION_NEUTRAL`, `REACTION_DISLIKES` or `REACTION_HATES`; the score in 0x8005 |
| `InteractGetMood ACTOR, RESULT` / `InteractAddMood ACTOR, AMOUNT` | The actor's mood (section 5), and changing it (negative to lower it), clamped |
| `InteractGetMarks ACTOR, RESULT` / `InteractSetMark ACTOR, MARK` | The actor's marks (section 5): fed, fed a liked berry, petted, angered, talked, and a few free ones for the script |
| `InteractEmote ACTOR, EMOTE` | An emote bubble over the actor (section 8.2), as the follower's, waited on |
| `PlayerReach DIRECTION_OF_ACTOR` | The player's pet or feed pose toward the actor (section 8.3) |

The wild battle uses the existing scripted wild battle (the user's global script 10854 or the original's command)
with one new argument: the **catch bonus** (section 7.1).

**Shared routines** in a global script file of ours (`global_10850.s`'s range or a new one), so that most NPCs are a
few lines: feed (take the berry, the reaction by liking, the mood change, the emote), pet (success by mood, the
emote), talk (the cry and the species' line), battle (with the flee chance and the catch bonus), run. Each takes its
settings in variables 0x8000-0x8007 (species, level, temperament, gift item, flee chance and so on, to fix).

## 4. The actions

What follows is the proposed default of the shared routines. Any NPC's script can do something else.

### 4.1 Battle

- **Default:** a wild battle with the NPC's species and level; the NPC goes when it is caught or knocked out (its
  hide flag if it has one, or only until the area changes for the many that have none: section 5).
- **Flee chance:** some species or NPCs run instead (a sound, the NPC walks or flies off and is gone until the area
  changes).
- **The mood counts:** fed a liked berry and petted, the battle gets the **catch bonus** (section 7.1). Angered, it
  may attack **enraged** (built 2026-12-21 for the friendly wanderers): its Attack and Sp. Atk +1 as the battle starts,
  with the usual stat-rise messages (`paperwhite2/enraged_battle.h`). The user approved it as an exception to vanilla
  battle mechanics: "it's using existing mechanics to add more flavour and personality to Pokémon interactions, a
  pillar of this hack" (as Gen 7's totem Pokémon start raised). For now only a friendly wanderer's script uses it
  (Interact's `WANDERER_END`); an NPC's would need an action of its own.
- **Worth it?** Yes: it is the normal way to catch, made better by the other options.

### 4.2 Talk

- **Default:** the cry, an emote by its mood (note when content, ellipsis when shy, angry when angered), and on some
  NPCs a line (as the follower's: "It seems hungry", "It's looking at your bag").
- **Hints:** Talk is where a Pokémon shows what it wants. A hungry one looks at the bag; one that wants petting comes
  closer; it can hint at its flavour ("It's sniffing at something sweet"), which teaches the species' liking.
- **Worth it?** As the hint channel, yes. Without hints it is only flavour; to decide per NPC.

### 4.3 Feed

- **Default by the berry's score for the species** (section 6.3): the tier's emote, message and mood change. An
  eaten berry is used up; a refused one is kept (the user, 2026-12-10). A bad-tempered NPC may attack when it hates
  the berry (a battle without the catch bonus).
- **Gifts:** a fed Pokémon may give something: its wild held item from the species data (it was holding it),
  a berry it likes or one of the area's, or the NPC's own gift.
- **Worth it?** It feeds every other reward: the catch bonus, Pet's success, joining.

### 4.4 Pet

- **Default:** success by mood: a happy Pokémon takes it (heart, mood up), a wary one backs off (ellipsis), an angered
  one attacks or flees. Feeding first makes it likelier (the user, 2026-12-10).
- **Gifts:** "fed a liked berry, then petted" is the classic combination for a gift or for joining.
- **Worth it?** With the mood behind it, yes; it is also the cute one.

### 4.5 Run (B)

- **Default:** the scene ends. What the Pokémon does is the script's: most run off or attack (by species or
  temperament, the user), some stay. A Pokémon that stays can be talked to again.

## 5. Memory per Pokémon, without flags

The user's NPCs mostly have no flags or variables, and there aren't enough for every one. The game keeps a small table
in RAM instead:

- **Keyed by** the NPC's ID on the current map. **Cleared** when the area changes (as FOLLOW's pick, 2026-12-07), so
  coming back later is a fresh meeting; walking off-screen and back on the same map keeps it.
- **Each entry:** a **mood** (a signed number, -8 to +8 or so, starting at 0 or the script's starting value) and
  **marks** (bits: fed, fed a liked berry, petted, talked, angered, gone, and free ones for the script), and since
  2026-12-21 the Interact entries chosen (a bit each by value, section 2.5).
- **How long (as built):** in RAM in ARM9 main (`paperwhite2_interact_memory.c`), cleared when the zone changes (a map
  change, the field's seamless change into another zone, or a field loading in another zone); a battle's reload of the
  same zone keeps it. Not saved: continuing a save, or a reset, starts afresh.
- **Gone:** an NPC that fled or was caught or beaten stays hidden until the area changes, even without a flag.
- **Size:** 32 entries of 6 bytes, about 192 bytes, in ARM9 main; past 32 the oldest is reused.
- **Special NPCs** that must remember for good (a legendary, a once-a-day gift) use real flags, as now.

## 6. Flavours

### 6.1 Each species' likes

A table of ours (`res/paperwhite2/`, one entry per species and form, with an editor column; the Pokédex reads it,
design/pokedex.md):

- **Liked:** one or two flavours.
- **Disliked:** none or one.
- **Favourite berry:** none or one, for a special reaction.

The user is to pick each species' flavours.

**The Pokédex's info page, built 2026-12-20** (`paperwhite2_pokedex_info_panels.c`, `PokedexInfoPanels_PrintFlavors`):
the Data panel's one "Fav. Flavor" row is two, **Likes** and **Dislikes**, below Growth, with the data rows' pitch
from 16 to 15 pixels (eight rows end at y 154, inside the panel's 164; two rows didn't look cramped, so no toggle).
Each is worded as the C-Gear's berry page words them: one name, two as "Spicy, Sweet", a dash for none, and "???" until
the player has seen that species react to a berry it likes or dislikes (`PaperWhite2_Interact_AreFlavoursLearned`).
That is one bit per species in the save (`flavoursLearned`), not the two proposed here: any reaction that isn't
neutral reveals both rows. The table is by species, so every form of a species shows the same likes. The labels and
words are in `res/text/system/pokedex_data.txt` (`LikesLabel`, `DislikesLabel`, `Flavor`, `FlavorPair`,
`FlavorsUnknown`).

### 6.2 Each berry's flavours: the strengths

The mechanic uses the mainline **strengths** of all five flavours (the user, 2026-12-11), not one flavour per berry:
what the bag's chart shows is exactly what the Pokémon reacts to. A table of ours (64 berries × 5, 320 bytes, with an
editor column), from the values below. Battle is unchanged; the chart serves it too, since a confusion berry (Figy to
Iapapa) hurts a Pokémon whose nature dislikes any of its flavours.

Mainline strengths (Generation IV; PokeAPI's `berry_flavors.csv`), with the single flavour the user's old binary-hack
script gave each (global script 10855; not needed any more, kept for reference):

| # | Berry | Spicy | Dry | Sweet | Bitter | Sour | Strongest | Your old script |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | Cheri | 10 | · | · | · | · | Spicy | Spicy |
| 2 | Chesto | · | 10 | · | · | · | Dry | Dry |
| 3 | Pecha | · | · | 10 | · | · | Sweet | Sweet |
| 4 | Rawst | · | · | · | 10 | · | Bitter | Bitter |
| 5 | Aspear | · | · | · | · | 10 | Sour | Sour |
| 6 | Leppa | 10 | · | 10 | 10 | 10 | tie: Spicy, Sweet, Bitter, Sour | Spicy |
| 7 | Oran | 10 | 10 | · | 10 | 10 | tie: Spicy, Dry, Bitter, Sour | Sweet |
| 8 | Persim | 10 | 10 | 10 | · | 10 | tie: Spicy, Dry, Sweet, Sour | Spicy |
| 9 | Lum | 10 | 10 | 10 | 10 | · | tie: Spicy, Dry, Sweet, Bitter | Spicy |
| 10 | Sitrus | · | 10 | 10 | 10 | 10 | tie: Dry, Sweet, Bitter, Sour | Dry |
| 11 | Figy | 15 | · | · | · | · | Spicy | Spicy |
| 12 | Wiki | · | 15 | · | · | · | Dry | Dry |
| 13 | Mago | · | · | 15 | · | · | Sweet | Sweet |
| 14 | Aguav | · | · | · | 15 | · | Bitter | Bitter |
| 15 | Iapapa | · | · | · | · | 15 | Sour | Sour |
| 16 | Razz | 10 | 10 | · | · | · | tie: Spicy, Dry | Spicy |
| 17 | Bluk | · | 10 | 10 | · | · | tie: Dry, Sweet | Dry |
| 18 | Nanab | · | · | 10 | 10 | · | tie: Sweet, Bitter | Sweet |
| 19 | Wepear | · | · | · | 10 | 10 | tie: Bitter, Sour | Bitter |
| 20 | Pinap | 10 | · | · | · | 10 | tie: Spicy, Sour | Spicy |
| 21 | Pomeg | 10 | · | 10 | 10 | · | tie: Spicy, Sweet, Bitter | Spicy |
| 22 | Kelpsy | · | 10 | · | 10 | 10 | tie: Dry, Bitter, Sour | Dry |
| 23 | Qualot | 10 | · | 10 | · | 10 | tie: Spicy, Sweet, Sour | Spicy |
| 24 | Hondew | 10 | 10 | · | 10 | · | tie: Spicy, Dry, Bitter | Spicy |
| 25 | Grepa | · | 10 | 10 | · | 10 | tie: Dry, Sweet, Sour | Dry |
| 26 | Tamato | 20 | 10 | · | · | · | Spicy | Spicy |
| 27 | Cornn | · | 20 | 10 | · | · | Dry | Dry |
| 28 | Magost | · | · | 20 | 10 | · | Sweet | Sweet |
| 29 | Rabuta | · | · | · | 20 | 10 | Bitter | Bitter |
| 30 | Nomel | 10 | · | · | · | 20 | Sour | Sour |
| 31 | Spelon | 30 | 10 | · | · | · | Spicy | Spicy |
| 32 | Pamtre | · | 30 | 10 | · | · | Dry | Dry |
| 33 | Watmel | · | · | 30 | 10 | · | Sweet | Sweet |
| 34 | Durin | · | · | · | 30 | 10 | Bitter | Bitter |
| 35 | Belue | 10 | · | · | · | 30 | Sour | Sour |
| 36 | Occa | 15 | · | 10 | · | · | Spicy | Spicy |
| 37 | Passho | · | 15 | · | 10 | · | Dry | Dry |
| 38 | Wacan | · | · | 15 | · | 10 | Sweet | Sweet |
| 39 | Rindo | 10 | · | · | 15 | · | Bitter | Bitter |
| 40 | Yache | · | 10 | · | · | 15 | Sour | Sour |
| 41 | Chople | 15 | · | · | 10 | · | Spicy | Spicy |
| 42 | Kebia | · | 15 | · | · | 10 | Dry | Dry |
| 43 | Shuca | 10 | · | 15 | · | · | Sweet | Sweet |
| 44 | Coba | · | 10 | · | 15 | · | Bitter | Bitter |
| 45 | Payapa | · | · | 10 | · | 15 | Sour | Sour |
| 46 | Tanga | 20 | · | · | · | 10 | Spicy | Spicy |
| 47 | Charti | 10 | 20 | · | · | · | Dry | Dry |
| 48 | Kasib | · | 10 | 20 | · | · | Sweet | Sweet |
| 49 | Haban | · | · | 10 | 20 | · | Bitter | Bitter |
| 50 | Colbur | · | · | · | 10 | 20 | Sour | Sour |
| 51 | Babiri | 25 | 10 | · | · | · | Spicy | Spicy |
| 52 | Chilan | · | 25 | 10 | · | · | Dry | Dry |
| 53 | Liechi | 30 | 10 | 30 | · | · | tie: Spicy, Sweet | Spicy |
| 54 | Ganlon | · | 30 | 10 | 30 | · | tie: Dry, Bitter | Dry |
| 55 | Salac | · | · | 30 | 10 | 30 | tie: Sweet, Sour | Sweet |
| 56 | Petaya | 30 | · | · | 30 | 10 | tie: Spicy, Bitter | Spicy |
| 57 | Apicot | 10 | 30 | · | · | 30 | tie: Dry, Sour | Dry |
| 58 | Lansat | 30 | 10 | 30 | 10 | 30 | tie: Spicy, Sweet, Sour | Spicy |
| 59 | Starf | 30 | 10 | 30 | 10 | 30 | tie: Spicy, Sweet, Sour | Spicy |
| 60 | Enigma | 40 | 10 | · | · | · | Spicy | Spicy |
| 61 | Micle | · | 40 | 10 | · | · | Dry | Dry |
| 62 | Custap | · | · | 40 | 10 | · | Sweet | Sweet |
| 63 | Jaboca | · | · | · | 40 | 10 | Bitter | Bitter |
| 64 | Rowap | 10 | · | · | · | 40 | Sour | Sour |

Note: the old script makes Oran **Sweet**, though Oran has no sweetness in the mainline games.

### 6.3 Scores and tiers

Started as a proposal (2026-12-14); the moods retuned 2026-12-21 for each action once a meeting (section 2.5): one
rare berry a Pokémon loves, and a pet, should make it happiest, with the best rewards; a basic berry and a pet, somewhere
decent but not the top (the user).

**The score** of a berry for a species: its strengths in the species' liked flavours, added, minus its strength in the
disliked flavour. A species that likes Sweet and dislikes Sour scores a berry of 40 Sweet and 30 Sour at 10 (the
user's example, 2026-12-11). The favourite berry is its own tier whatever its score.

| Score | Tier | Eats it? | Emote | Mood | Message (draft) |
| --- | --- | --- | --- | --- | --- |
| favourite berry | Favourite | yes | sparkle, then heart, with its cry | +8 | "It's beside itself with joy!" |
| 25 or more | Loves | yes | heart | +7 | "It gobbled it up happily!" |
| 10 to 24 | Likes | yes | happy | +4 | "It munched on it contentedly." |
| -9 to 9 | Neutral | yes | ellipsis | 0 | "It ate it without much interest." |
| -10 to -24 | Dislikes | no | sad | -1 | "It sniffed it and turned away." |
| -25 or less | Hates | no | angry | -3 | "It looks offended!" (a bad-tempered one attacks) |

The basic berries (10 a flavour) reach Likes; the rarer ones (20-40) reach Loves, so rare berries are worth more.
A basic berry can't reach Loves: at most two liked flavours of 10 is 20.

**What one berry and a pet reach** (2026-12-21; the standard `feed()` then `pet()`, each once; the mood starts at 0;
interact.json's numbers, a pet +1 once the mood is 2 or more):

| Berry fed | Mood after Feed | Battle then | After Pet | Battle then | Gifts |
| --- | --- | --- | --- | --- | --- |
| its favourite | 8, the best | ×2.5 | asks to join | ×2.5 (declined) | a berry dropped as it eats; declined, another at the pet |
| one it loves (rare, 25+) | 7 | ×2 | 8, the best: asks to join | ×2.5 (declined) | declined, a berry dropped at the pet |
| one it likes (basic, 10-24) | 4 | ×1.5 | 5 | ×2 | a berry dropped at the pet |
| neutral | 0 | none | 0 (it backs off) | none | none |
| one it dislikes (refused) | -1 | none | -1 (it backs off) | none | none |
| one it hates (refused) | -3 | none | it runs off | | none |

Petting before feeding is wasted (it backs off below 2). A script's own entries add to it once each: Route 19's
Patrat's Play (+1 once friendly) takes a liked berry and a pet to 6, a heart in Talk, still short of the best. So the
best mood, joining and the ×2.5 bonus need a berry it loves or its favourite; a basic one gets the middle step.

**What the mood does** (-8 to +8, section 5):

| Mood | Pet | Battle | Gifts and joining |
| --- | --- | --- | --- |
| -3 or less | it attacks or flees | no bonus | none |
| -2 to 1 | it backs off | no bonus | none |
| 2 to 4 | it lets you | catch bonus ×1.5 | a small chance of its held item or a berry |
| 5 to 7 | it lets you (+1 mood) | ×2 | a good chance |
| 8 | it lets you (+1 mood) | ×2.5 | the NPC's special gift, or joining where the script allows |

(As built, Pet is +1 from 2 up, the standard pet asks to join at 8, and the gifts are the berry drops of the table
above, not chances. A Pokémon that joined goes into its ball as a recalled follower does, its white silhouette
shrinking into the ball (since 2026-12-22, Interact's `RECALL`), and is then gone, as if caught; before, it just
vanished. Since the same day it then joins as a caught one, section 7.2.)

**How the player reads it:**
- **Each tier has its own emote and message**, so the reaction itself says how good the berry was.
- **Talk shows the mood:** angry at -3 or less, ellipsis from -2 to 1, note from 2 to 5, heart from 6.
- **The Pokédex records** what was learned (section 6.1), and the C-Gear's berry page shows it while choosing
  (section 6.5).

### 6.4 The bag's flavour chart

**Built as a first look (2026-12-14):** plugins.md, The bag's flavour chart. The style is to polish; the user's art
of the panel will replace `40.nscr`.

For berries only, on the bag's top screen (the user's mockup, 2026-12-11; the user moves the item box left in the
background art):

- **A pentagon chart** right of the item box: Spicy at the top, then clockwise Dry, Sweet, Bitter, Sour (the mainline
  order). Grey pentagon with its spokes, the berry's shape filled in the theme's light blue.
- **Scaled to the berry's own highest strength,** with each flavour's number beside its label (the user: the shape
  shows the proportions, the numbers the scale). Labels and numbers in the small font, 2 px lower (memory).
- **Drawn** into a bitmap window by the game (pixels for the shape, the font for the labels), using the screen space
  of the TM info window, which berries never show; 3-4 colours in the window palette.
- **The descriptions' "Has a … flavor." lines** (Cheri to Aspear) could go, since the chart says more: the user's
  choice.

### 6.5 The C-Gear's berry page

**Built (2026-12-16):** plugins.md, "The C-Gear's berry page"; design/cgear.md, "The berry page". Built as a mode of
the page shown rather than a sibling overlay, so that the page comes back with its own state; its two lines are
"Likes: …" and "Dislikes: …" under the name and count, the description under the chart. **2026-12-17 (the user's
follow-ups):** the bag's item screen's sides, the name (in the field's font), count and likes on the left and the chart
on the right, the description across the bottom; an optional art piece of the user's to frame the text
(`berry_page.png`); the grid's dots fixed; a new berry about 0.1 s after Up or Down, the old one taken down at once.

While the Feed panel is open, the touch screen shows a **berry page**: the C-Gear's loading page art without its
loading animation (the user, 2026-12-11), with:

- the highlighted berry's chart (as section 6.4, larger), name, count and description;
- what the player has learned of this Pokémon's likes ("Likes: Dry · Dislikes: ???", from the Pokédex bits).

It is not reachable otherwise. It is another page of the C-Gear's (a sibling overlay in the pages' slot), shown and
taken away by the interaction menu; it follows the highlighted berry as Up and Down change it.

## 7. Rewards

### 7.1 The catch bonus

- A multiplier on the catch rate in that battle only, as the Safari Zone's bait: set by the script (from the mood and
  what was fed), passed to the battle, applied in the ball's calculation.
- **A battle change,** so an exception to "vanilla battle mechanics" (the user's rule; memory). The user wants it
  (2026-12-10), for normal NPCs and for special, legendary or mythical ones they choose.
- Its size follows the mood (section 6.3): ×1.5, ×2 or ×2.5. To tune in the playtest.

### 7.2 Joining

A Pokémon that likes the player enough (a high mood, its favourite berry, petted) offers to come along: "It seems to
want to come with you!", Yes/No, with the Poké Ball the script names. Rare and per NPC.

**As built (2026-12-22, the user's notes after a hardware test):** Yes plays the fanfare ("You and it became
friends!"), the Pokémon goes into its ball (the follower's recall) and is gone, and it joins **as a caught one**: the
field fades out to the return of a capture (the Entree Forest's, overlay 330), which registers it as caught in the
Pokédex, shows the Pokédex's entry page ("Pokédex registration completed") for a species caught the first time (its
cry alone otherwise), asks "Give a nickname to the caught ...?" (the name entry on Yes), and puts it in the party, or
in a box with the box's message where the party is full (the nickname is offered for both). It counts as a capture in
the records, as a caught one. An NPC's Pokémon is shiny by chance as a wild one is (the Shiny Charm's and the Pass
Power's rolls; always under the debug menu's Always shiny); a wanderer keeps its own PID, so the Pokémon that joins is
the one seen (its shininess, shiny variant, palette variation and nature). Interact's `JOIN` (plugins.md).

### 7.3 Items

Its wild held item, a berry (its liked flavour, or one of the area's, section 10), or the NPC's own gift. On specific
special Pokémon only, a once-a-day limit with a daily flag (the user: no general daily limits).

### 7.4 Nothing but the moment

A heart, a happy hop, a cry. Many interactions end here, by design.

## 8. Art and animation

### 8.1 The menu (the user's, from these specs)

Built 2026-12-18 from the user's first draft (plugins.md, Pokémon interaction menu, "The art"): one hexagon, 42×35, in
five looks that are its colours changed (still, white flash, two selected looks pulsed between, greyed), opaque, and an
icon over each (Feed's a berry, Battle's "VS", Interact's a heart and a Poké Ball). The lists are the hexagon widened
to 96 (its middle column repeated) with the berry's own icon, its name without " Berry" and its count ("x" and the
small font), or the script's entry. Battle's hexagon is the same under the pair. The second round (the same day): the
C-Gear's pulse timing; the icons dark in the flash and grey when greyed; the other buttons greyed while a list is open
(an unoffered one is hidden); the list's outer end on its button's, the buttons closer together; the user's arrows
over and under the list with the rows before and after beyond them, and a soft shadow behind it all. The third: the
shadow as the season switcher's (a soft 3D oval), berries' neighbours in line with the shown name, the greyed icon's
dots in the sheet's colour 12, the entry text 1 px higher, the list pulsing in its button's selected looks, and the
side keys as shortcuts (a selected Feed or Interact's key again opens it; in a list, the key toward the pair backs out).

### 8.2 Emotes

The follower has seven bubbles (32×32, two frames each, from HeartGold): angry, ellipsis, happy, heart, note, poison,
sad. The field's own marks (`!`, `?`, note, ellipsis) are there too. Likely new ones (the user, 2026-12-10, "add
more, if needed"): **hungry** (a berry or a fork), **sleepy** (Z), **scared** (a sweat drop), **sparkle** (for a
favourite berry). Each is two 32×32 frames.

### 8.3 The player's pet and feed pose

The game's four special poses (the debug menu's Player poses, 2026-12-10) have no four-direction reach: Item
received, Saving and Ball throw face down only; the Center counter faces up. A pet and a feed need **new frames, both
sexes**: at least a side reach (mirrored for the other side), ideally up and down too. One pose may do both (the hand
out), with the berry drawn by the effect, not the sprite.

**The follower:** every special form sets the player's extra state, which recalls the follower until the next step
(as the original's item and Center poses do). The pet and feed pose must not: either new frames of the normal form
played by an action command, or the follower's recall made to ignore this form. To decide when built.

### 8.4 The Pokémon

The NPC turns to face the player (as any NPC talked to); a hop for happy (the field's jump in place), a step back for
wary, a run or fly-off for fleeing.

## 9. Docile wanderers

**Built 2026-12-21 as friendly wanderers** (encounters.md, "Wanderers: a rare friendly one", has the reactions): 1
passive one in 100, a note over it, its menu Feed, Battle and Interact (Pet and Talk), one shared global script
(10257). Its likes are the species'; its temper isn't its nature yet. Rewards: a berry or item gift, the catch bonus,
joining at the most mood (into a Poké Ball with the follower's recall, 2026-12-22); an angered one may attack, enraged (its Attack and Sp. Atk raised at the battle's start,
the user's approved exception to vanilla battle mechanics, section 4.1). **Since 2026-12-22 A meets almost any
wanderer** (encounters.md, "Wanderers: A to meet one"): A in front of one that isn't friendly opens the same menu 60%
of the time for a passive one (20% for an aggressive one; else its battle, or it runs off), shinies always battle, and
its mood starts lower (0 for a common one, down to -2 for a rare or aggressive one), so a liked berry comes before Pet.
The design as first written:

The overworld wild Pokémon (plugins.md, Wanderers) are normally a battle on contact. Rarely one is **docile**:

- **Chosen when it spawns,** at a small chance (1 in 20 to start?), and **shown:** it doesn't chase the player, and a
  note bubble floats over it now and then (the user, 2026-12-10), like the shiny sparkle.
- **Its menu:** Feed, Battle and Interact with Pet only (a wanderer has no lines), B to Run.
- **Procedural:** its likes from the species table; its temper from its rolled nature (random only for wanderers).
- **Rewards:** the catch bonus, running freely, sometimes its held item, very rarely joining.
- One shared script for every docile wanderer, so it is tuned in one place.

## 10. Where the berries come from

- **Already in the user's design** (from the binary hack; to bring into the scripts here): NPCs who give or drop
  berries, trash cans that sometimes give one, the Pokémon Centers' raffle (global script 10851), and the user's
  random berry by category (10856: battle, food, rare, type resist, EV, forage).
- **From the interactions:** a fed or petted Pokémon may give a berry it likes or one of the area's.
- **The Join Avenue's flower shop** sells berries in the original; its stock could lean to the ones fed most.
- **The follower** could find seasonal berries now and then (its found items, following-pokemon.md).
- **Berry trees:** the next round (the user, 2026-12-10): the user's model placed as a building, a tile event, a
  save record per tree and its regrowth by the clock, berries by area and season.
- **Balance:** to check in the full playtest: enough that feeding is a habit, not so many that the choice of berry
  doesn't matter.

## 11. Open questions

1. Greyed options: greyed, or hidden?
2. Talk's hints: in the shared routine (from the species' liked flavour), or only where the user writes them?
3. The Pokédex's Likes and Dislikes: two rows, or one that toggles (section 6.1)?
4. The tiers' bounds, mood changes and messages, and the mood table (section 6.3).
5. The catch bonus's sizes (section 6.3).
6. ~~An angered Pokémon in battle~~: enraged, +1 Attack and Sp. Atk (the user, 2026-12-21, section 4.1).
7. The docile wanderers' chance: 1 in 100 of the passive ones (the user, 2026-12-21), to playtest.
8. The new emotes.
9. The pet and feed pose: one or two, and how many directions.
10. Each species' likes (section 6.1).
11. ~~The descriptions' flavour lines~~: the chart replaces them; vanilla descriptions again (the user, 2026-12-15).

## 12. Notes for the build

- **Memory:** the menu and panel code in overlay 12 or a field overlay; the arena has about 125 KB free in a debug
  build (design/memory.md), so this is small beside it.
- **The emotes** reuse the follower's bubble code (`FollowingEffects`), drawn unlit as since 2026-12-08.
- **Testing:** py-desmume with a copy of the user's save and a test NPC on a route (a fixture, not the user's own
  NPCs), then the user on hardware.

## 13. Build phases (2026-12-16)

1. **Phase 1, built:** the menu (plain framed windows, four layouts), the berry list in Feed, the `Interact` command,
   the area's memory (mood, marks, gone), the reactions from the strengths, bubbles over any actor, the debug test,
   and Route 19's Patrat as the test. Placeholders: the windows for the art, the test species' flavours, the numbers.
2. **Phase 2, built** 2026-12-16: the catch bonus in battle, joining and gift routines, the last berry and the
   learned-flavour bits in the save (plugins.md, Phase 2), the C-Gear berry page (plugins.md, "The C-Gear's berry
   page") and the editor columns. The Pokédex's Likes and Dislikes rows moved to phase 3 (the user, 2026-12-16); their
   save bits are in.
3. **Phase 3** (the user's decisions or art): the Pokédex's Likes and Dislikes rows (built 2026-12-20, 6.1), docile
   wanderers (built 2026-12-21 as friendly ones, section 9), the pet and feed pose (and the follower's recall during it), new bubbles, the real hexagons and panels,
   the final numbers.
4. **The hexagon rework, built** 2026-12-18: the three choices in a row over or under the pair (section 2.1), the
   Interact list (2.4), hidden choices and a lone one made at once, Route 19's Patrat with Pet, Talk and Play. Still
   framed windows with words, for the user's art.
