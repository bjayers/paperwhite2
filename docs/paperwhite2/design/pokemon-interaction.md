# Pokémon interaction menu (design, not built)

Status: **being designed** (2026-12-11). Nothing is built until the user signs this off. The user's mockups
(2026-12-10) set the look; the open questions are in section 11.

A script on an overworld Pokémon (an NPC the user placed, and rarely a docile wanderer) opens a plus-shaped menu
around the player and the Pokémon: **Battle** (up), **Feed** (left), **Pet** (right), **Talk** (down), with B as
**Run**. The script decides what each choice does, species by species and NPC by NPC; the game gives it the menu,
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

From the user's mockups: four 32×32 buttons around the player and the Pokémon, not over them, on the top screen.

- **The pair decides the layout.** The Pokémon is always one tile from the player. Side by side (the mockups),
  Battle sits above the pair's middle, Talk below it, Feed left of the pair and Pet right of it. One above the other,
  Battle sits above the upper one, Talk below the lower one, and Feed and Pet beside the pair's middle. The camera
  keeps the player at the screen's centre on nearly every map, so these are four fixed layouts (one per direction the
  player faces), worked out from the two actors' screen positions only where the camera doesn't follow.
- **The message box:** a plain message box fits under the Talk button at 32×32 (the user's mockup, 2026-12-10). A
  talk window's tail may cross it: to check when built. The menu stays up during messages and emotes, dimmed.
- **Drawn with:** the buttons as sprites (OAM), so they can be highlighted and dimmed without redrawing. The berry
  panel's text on a background layer, like a message window.

### 2.2 Controls

- **The D-pad picks a button and A chooses it.** Nothing is highlighted when the menu opens; the first press only
  highlights. B is Run (section 4.5). No ABXY mapping: B can't both cancel and be the bottom button.
- **The menu stays open** after a choice. The script plays the reaction and opens the menu again, with the cursor where
  it was, until it closes the menu (Run, a battle, the Pokémon leaving, or the script deciding the scene is over).
- **A greyed button** (the script's mask, section 3) can't be chosen: a short buzz, or the script's message why.

### 2.3 The berry picker, inside the Feed button

The user's mockup: A on Feed opens a panel out of the Feed button, about 96×32, without leaving the menu.

- **The row:** the berry's icon, name, its flavour (section 6.2) and how many the bag holds (×999 at most). The
  berries above and below by name, with arrows. A drop shadow behind the panel so the names above and below read
  over the map (blended if it works over the 3D, else solid).
- **Up/Down** go through the Berries pocket in its order, **A** feeds the shown berry, **B** goes back to the plus.
- **The default** is the berry fed last, kept in the save (one value), or the pocket's first when that one ran out.
- **No berries:** the Feed button is greyed with "You have no Berries." (or the script's own message).

## 3. Script commands

All in overlay 12 with the hack's other commands (plugins.md, script commands), each with its macro in
`asm/field_script.inc` and an entry in the editor's command list.

| Command | What it does |
| --- | --- |
| `InteractMenuOpen ACTOR, MASK` | Puts the menu up around the player and actor ACTOR (an NPC's ID on the map). MASK: which of Battle, Feed, Pet and Talk are offered (the others greyed, or hidden: to choose) |
| `InteractMenuChoose RESULT` | Waits for a choice: `INTERACT_BATTLE`, `INTERACT_TALK`, `INTERACT_FEED`, `INTERACT_PET`, or `INTERACT_RUN` for B. For Feed, the berry is chosen in the panel first and its item ID goes in 0x8004 (or the result is `INTERACT_NONE` when the player backed out of the panel and then pressed B) |
| `InteractMenuClose` | Takes the menu down |
| `InteractBerryReaction SPECIES, ITEM, RESULT` | `REACTION_FAVOURITE`, `REACTION_LIKED`, `REACTION_NEUTRAL` or `REACTION_DISLIKED`, from section 6 |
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
  might get the first move or a stat raise? (Vanilla mechanics; to decide: a stat raise is a battle effect.)
- **Worth it?** Yes: it is the normal way to catch, made better by the other options.

### 4.2 Talk

- **Default:** the cry, an emote by its mood (note when content, ellipsis when shy, angry when angered), and on some
  NPCs a line (as the follower's: "It seems hungry", "It's looking at your bag").
- **Hints:** Talk is where a Pokémon shows what it wants. A hungry one looks at the bag; one that wants petting comes
  closer; it can hint at its flavour ("It's sniffing at something sweet"), which teaches the species' liking.
- **Worth it?** As the hint channel, yes. Without hints it is only flavour; to decide per NPC.

### 4.3 Feed

- **Default by reaction:**
  - **Favourite** (the species' one berry, if it has one): heart, mood up a lot, a gift more likely.
  - **Liked** flavour: happy or heart, mood up; the berry is eaten.
  - **Neutral:** eaten, a small mood rise or none (ellipsis).
  - **Disliked:** refused, angry, mood down; the berry is kept (the user, 2026-12-10). A bad-tempered NPC may attack
    (a battle without the catch bonus).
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
  **marks** (bits: fed, fed a liked berry, petted, talked, angered, gone, and free ones for the script).
- **Gone:** an NPC that fled or was caught or beaten stays hidden until the area changes, even without a flag.
- **Size:** 32 entries of 4 bytes, about 128 bytes, in the field's heap or ARM9 main (decided when built).
- **Special NPCs** that must remember for good (a legendary, a once-a-day gift) use real flags, as now.

## 6. Flavours

### 6.1 Each species' likes

A table of ours (`res/paperwhite2/`, one entry per species and form, with an editor column; the Pokédex's flavour row
reads it, design/pokedex.md):

- **Liked:** one or two flavours.
- **Disliked:** none or one.
- **Favourite berry:** none or one, for a special reaction.
- **The Pokédex row** shows "???" until the player has fed the species a liked berry (or always: to decide). It
  needs a bit per species in the save (about 90 bytes; where: to decide when built).

The user is to pick each species' flavours.

### 6.2 Each berry's flavour

Mainline berries have five strengths each, and many have several equal ones, so this feature needs **one flavour per
berry** (or "Neutral"), in a table of ours. Battle stays the same: the confusion berries (Figy to Iapapa) keep the
natures' likes. The user's old binary hack already chose one per berry (its global script 10855, below). The berries
whose strongest flavour ties: Leppa, Oran, Persim, Lum, Sitrus, Razz to Grepa, Liechi to Starf.

Mainline strengths (Generation IV; PokeAPI's `berry_flavors.csv`), the strongest, and the user's old choice:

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

## 7. Rewards

### 7.1 The catch bonus

- A multiplier on the catch rate in that battle only, as the Safari Zone's bait: set by the script (from the mood and
  what was fed), passed to the battle, applied in the ball's calculation.
- **A battle change,** so an exception to "vanilla battle mechanics" (the user's rule; memory). The user wants it
  (2026-12-10), for normal NPCs and for special, legendary or mythical ones they choose.
- Proposed sizes: ×1.5 when fed a liked berry, ×2 with liked and petted, ×2.5 with the favourite berry. To tune in
  the playtest.

### 7.2 Joining

A Pokémon that likes the player enough (a high mood, its favourite berry, petted) offers to come along: "It seems to
want to come with you!", Yes/No, then the original's give-Pokémon command (to the party, or the PC when it is full),
with the Poké Ball the script names. Rare and per NPC.

### 7.3 Items

Its wild held item, a berry (its liked flavour, or one of the area's, section 10), or the NPC's own gift. On specific
special Pokémon only, a once-a-day limit with a daily flag (the user: no general daily limits).

### 7.4 Nothing but the moment

A heart, a happy hop, a cry. Many interactions end here, by design.

## 8. Art and animation

### 8.1 The menu (the user's, from these specs)

| Piece | Size | Notes |
| --- | --- | --- |
| Battle, Feed, Pet, Talk icons | 32×32 each | 16 colours each or one shared palette; normal, highlighted and greyed (by palette or by frame) |
| Berry panel | about 96×32 | the highlight frame of the mockup, with room for the 24×24 berry icon, two lines of text and the count |
| Up and down arrows | 8×8 | above and below the panel |
| Drop shadow | the panel's size | blended or solid |

The berry icons are the bag's.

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

The overworld wild Pokémon (plugins.md, Wanderers) are normally a battle on contact. Rarely one is **docile**:

- **Chosen when it spawns,** at a small chance (1 in 20 to start?), and **shown:** it doesn't chase the player, and a
  note bubble floats over it now and then (the user, 2026-12-10), like the shiny sparkle.
- **Its menu:** Battle, Feed and Pet (Talk greyed or hidden: a wanderer has no lines), B to Run.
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
3. The Pokédex flavour row: "???" until learned, or always shown?
4. Mood's range and what each action moves it by.
5. The catch bonus's sizes.
6. An angered Pokémon in battle: vanilla, or a small edge for it?
7. The docile wanderers' chance.
8. The new emotes.
9. The pet and feed pose: one or two, and how many directions.
10. Each berry's single flavour (section 6.2) and each species' likes (section 6.1).

## 12. Notes for the build

- **Memory:** the menu and panel code in overlay 12 or a field overlay; the arena has about 125 KB free in a debug
  build (design/memory.md), so this is small beside it.
- **The emotes** reuse the follower's bubble code (`FollowingEffects`), drawn unlit as since 2026-12-08.
- **Testing:** py-desmume with a copy of the user's save and a test NPC on a route (a fixture, not the user's own
  NPCs), then the user on hardware.
