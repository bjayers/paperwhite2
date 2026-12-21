# Paper White 2 (read this first)

This repository is **bjayers/paperwhite2**, the user's fork of
[fuddlesworth/pokebw2](https://github.com/fuddlesworth/pokebw2), used as the base of a **White 2 ROM hack named
Paper White 2**. Everything below this section is upstream's guide for decomp contributors. Where they conflict,
this section wins.

## Two Claude sessions share this repo

- A **cloud session** (the long-running one, with most of the project's history) writes code, data tools and the
  new editor, but has no base ROM and can't build ROMs.
- A **Remote Control session** runs on the user's Windows PC in WSL, in `~/paperwhite2`, and does everything that
  needs the base ROM: builds, extraction, ROM tests.
- They share work only through git. **Pull before starting, push when done**, and record results, findings and
  next steps in `docs/paperwhite2/STATUS.md` so the other session can pick up. Create that file if it's missing.
- Commit and push only when the user asks. Stage files by name.
- **`editor/` belongs to the cloud session; everything else to the ROM session.** The editor (from 2026-10-29) lives in
  `editor/` with its own `.gitignore` for dependencies and packaged builds, and reads and writes `res/` in place
  rather than keeping copies of game data. The ROM session doesn't edit `editor/`, and the cloud session doesn't edit
  files outside it. Both push to `main`: run `git fetch origin && git merge origin/main` before every push.
- **Remove each helper's worktree once its work is merged and pushed.** Every worktree under `.claude/worktrees/` is a
  full checkout with its own build (about 2 GB); 158 left behind filled 297 GB of the WSL disk by 2026-11-25. After
  merging: unlink the shared-folder symlinks inside it (`orig`, `extract`, `.venv`, `editor/node_modules`, the tools),
  never following them, then `git worktree remove --force --force <path>` (twice: a helper's own worktree is locked
  while it runs, so the main session removes it after the helper ends) and `git branch -d <its branch>`. Keep a worktree
  only while it holds unmerged commits or changes that aren't in main, and tell the user about it.
- **Keep `docs/paperwhite2/ROADMAP.md` current.** When a feature starts, is built, or the user changes a plan, update
  its row in "Status at a glance" and its section in the same commit as the work (with STATUS.md's dated entry), so
  the roadmap never needs a catch-up audit again (the 2026-11-25 one found Fairy, shiny palettes and the Entralink
  still listed as not done).
- **Never install third-party skills, plugins or MCP servers** (skills.sh, `npx skills`, community marketplaces or
  any repository not the user's or Anthropic's): in December 2026 skills.sh's top thousands of entries were malware
  that ran when an agent read their SKILL.md. Project skills are written here, in `.claude/skills/` and
  `.agents/skills/`, and reviewed in git. Ask the user before adding any outside one, naming its source.
- **Keep the user's reference docs current, in the same commit as the change** (the user asked for this on 2026-12-20,
  for every feature or tweak from then on). Whatever the user needs while building the game goes in
  `docs/paperwhite2/scripting.md` and the reference docs it links: new or changed script commands, Interact actions,
  globals, card blocks and templates; item, species, move and ability IDs the hack adds; flags, variables and their
  free ranges; data files under `res/paperwhite2/` and what each controls; editor pages and how to use them. A change
  isn't done until a user could find it there without reading code.

## What changes from upstream's rules

- **Modified builds are the point.** The hack is White 2 only (`w2_us`); Black 2 isn't built or kept matching.
  Once the hack's changes land, the ROM no longer matches the original SHA1. A plain build still byte-matches only
  until then. Upstream's matching rules, `docs/nonmatching-functions.md` rows, `compile_all.py` before every push,
  and "both SHA1s must match" don't apply to hack changes.
- Build the hack with `python3 configure.py w2_us --hack && ninja`: it writes `build/paperwhite2.nds` and skips the
  SHA1, module and archive checks. A plain `python3 configure.py w2_us` goes back to the matching build.
- On the user's PC, `paperwhite2.local` (ignored) names a Windows folder that each `--hack` build copies
  `paperwhite2.nds` into, for RetroArch; tell the user to test that copy.
- The clean data is the git tag `w2-original`: `git diff w2-original -- res/` shows every hack change.
- The hack's own code goes in `src/paperwhite2/{main,ovNNN}/` and `include/paperwhite2/`, its data in
  `res/paperwhite2/`, and hooks are `#ifdef PAPERWHITE2` edits of the original C: see `docs/paperwhite2/plugins.md`.
  A hack build whose code differs from the original needs the user's ARM7 BIOS at `orig/bios7.bin` (never commit it).
  Run `tools/build/verify_dsi_rom.py build/paperwhite2.nds` after every code or layout change: DSi mode matters.
- **Don't** claim or comment on upstream's `[Decomp]`/`[Names]` issues, push to upstream, or open pull requests
  there. This fork's `origin` is bjayers/paperwhite2. To take upstream fixes, add a remote
  (`git remote add upstream https://github.com/fuddlesworth/pokebw2`) and merge `upstream/main` when the user asks.
- **Still applies:** the build steps in the README and `docs/building.md`; natural C and the code standards for any
  C we write (`docs/code-standards.md`); `// BUG:` with `#ifdef BUGFIX` for fixes of original bugs; names in English;
  never committing ROMs or anything extracted from them (`orig/`, `extract/`, `build/` are ignored, and
  `.claude/hooks/guard.py` blocks editing them).
- Hack features should be easy to find: put new code and data in their own files where practical, and mark changes
  to original functions with a short `// Paper White 2:` comment saying what changed and why.

## Files the user keeps locally (never commit)

- `orig/baserom_w2_us.nds`: the user's own dump of their cartridge, US White 2 (check it against `w2_us.sha1`).
- `orig/paperwhite2_v0.21.nds`: the current Paper White 2 ROM (newer versions will get new names), built with a fork of Frost's Gen 5
  Editor (bjayers/FrostsGen5Editor) on top of the clean ROM, with PMC code-injection DLLs in `patches/`.

## The hack so far (in the ROM, not yet in this repo)

Edited with Frost's editor: wild encounter tables, NPC scripts, new NPCs, story and misc text, gym leader parties.
It also has a season-changing code injection (day / week / month / real time / fixed season) and the
**Following Pokémon** runtime: PMC DLLs `patches/PokewebFollowing{Field,Events,Core,Options,Battle}W2.dll` (base
package; riding and custom Surf are dropped) with data in `following/` (`runtime-registry.bin`, `native.bin`,
`positioning.narc`, `contextual-dialogues.narc`, `contextual-items.narc`, `interactions.bin`, `emotes.narc`,
`effects.narc`, `install.json`) and changes to `a/0/4/7`, `a/0/4/8` and Options text in `a/0/0/2`. Its source is in
bjayers/pokeweb-serverless, `runtime/following-pokemon/`. PMC DLLs hook fixed addresses, so they won't work once
code moves; the plan is to port the follower runtime into this source.

## Current step: the trial (done 2026-10-28, see docs/paperwhite2/STATUS.md)

The user chose to move the hack onto the decomp and edit `res/` directly. Steps 1-3 are done and the hack's data that
the decomp's packers cover is imported; STATUS.md lists what isn't yet. The original plan, for reference:

1. Check the base ROM's SHA1. If it differs, stop and tell the user.
2. Build a matching White 2: `python3 configure.py w2_us && ninja`. Install missing prerequisites (Python 3.11+,
   ninja, clang, llvm-objcopy); ask before using `sudo`.
3. Make one small, visible change and build it as a modified ROM. Give the user the output path in Windows form
   (`\\wsl$\<distro>\home\<user>\paperwhite2\build\...`) to test in an emulator and on hardware (flashcart in
   DS mode, or TWiLight Menu++/Unlaunch in DSi mode). Note what a hack build needs from `configure.py`.
4. Importing the hack: run the per-archive extraction scripts (`tools/data/`, `tools/text/`, see `docs/data.md`)
   on the hack ROM's archives, compare with the clean sources in `res/`, and report which changes come through
   cleanly, which need work (for example scripts using commands added by code injection), and what can't be
   extracted. Don't commit to `res/` until the user decides.

## After the trial (context only)

All of the plans first listed here are built: the editor (`editor/`), the Following Pokémon runtime with its dialogue
and gifts, day/night and seasonal encounters, wanderers (overworld wild Pokémon), the party-wide Exp. Share and the
Shiny Candy. **`docs/paperwhite2/ROADMAP.md` is the plan now**: what is built, what is left and what comes next.

---

# pokebw2

A matching decompilation of Pokémon Black 2 and White 2 (NDS/DSi, MWCC `dsi/1.1p1`), aiming at 100% C like
pokeemerald and then a native PC port. **The README and `docs/` are the source of truth**: setup in the README,
the workflow and tools in `docs/decompiling.md`, MWCC's behavior in `docs/matching.md`, files, headers and names in
`docs/code-organization.md`, and the configs in `docs/configs.md`. This file holds the rules that sessions get wrong
and points to the skills that carry the procedures. `CONTRIBUTING.md` has the same rules for human contributors: when
a rule here changes, change it there too.

## Rules

- **Both ROMs stay byte for byte.** Every change ends with `ninja`, which compiles every source file, complete or
  not, and checks each module and both SHA1s, and with no compiler warnings: `compile_all.py` fails on any, as CI
  does, and an incremental build hides those in files it didn't rebuild. Black 2 is primary. White 2 shares the source (`BLACK2`/`WHITE2` defines) and gets its configs through the version map, so
  change configs only with the scripts, which update both versions and record what they did:
  `add_source_file.py`, `mark_complete.py`, `rename_symbol.py`, `config_fixes.py`.
- **One source file per original file**, named in English after the ROM's embedded string (`pokedex_registration.c` is
  `pokedex_registration.c`, with the ROM's name in the header), or descriptively, with the guess said in the header and
  the commit; never an overlay number. Functions go in address order, and in reverse for SPL,
  whose `1.2/base` compiler emits them reversed. `src/` is code built with the game's compiler: `src/ovNNN/` for overlays,
  `src/gfl` and `src/system` for main, by link order. Libraries built apart, with their own compiler, go in
  `lib/<name>/{include,src}` with a `library.toml`: `lib/spl`, `lib/dsprot`, `lib/nitro` (RC4 so far) and
  `lib/nnsys` (FND and GFD so far).
  `docs/code-organization.md` has the rest.
- **Names:** in English, never a Japanese word or one of Game Freak's private abbreviations (`zukan` is `Pokedex`,
  `fldmmdl` `FieldActor`, `blact` `BillboardActor`); well-known acronyms such as BGM, SE, HP, TM and NPC stay. The user
  chose this on 2026-10-28. swan's first, translated the same way, marked as swan's in the header. Our own go through `rename_symbol.py`, which records them
  in `config/names.txt`. Types swan doesn't name are named after their owner. Rename a static's symbol to its C name.
  Library code in `lib/` (NitroSDK, NitroSystem, TwlSDK, DWC) uses the SDK's own names where the code shows them, even
  over swan's; the header notes swan's name where it differs. The user chose this.
- **Write C from the asm.** pret (pokeplatinum, pokeheartgold), ntrtwl's SDK reconstructions and other decomps are
  references for names and structure. A function may follow another decomp's structure where that is what matches,
  rewritten in this project's names, types and format and checked against the asm; never paste their code. The user
  chose this on 2026-10-18, after ntrtwl's NitroSDK shapes matched libfx.
- **Natural C only.** No inline asm, permuter noise, unexplained `volatile`, casts that reach a field by byte offset or
  meaningless temporaries. A pointer sum of the element's own type (`*(p + i + 1)`, `(p + n - 1)->next`) is plain C,
  which MWCC compiles differently from indexing: write it when it gives the original's address computation. A function
  that doesn't match keeps the closest natural C and gets a row in `docs/nonmatching-functions.md` (both addresses, the
  difference, and what was tried), even when that sends a complete file back to partial. `docs/code-standards.md` has
  every rule with its wrong and right forms; `tools/decomp/check_style.py` checks what a script can see, and CI's
  Standards workflow runs it, clang-format 23.1.1 and the skills' sync on every pull request. The exceptions, in `lib/` only:
  a function that the SDK, or a library it bundles, wrote in assembly (an `asm` function in its C file, such as
  NitroSDK's `MTX_Identity43`, the CP15 cache functions or DWC's big-number helpers) is an MWCC `asm` function, said
  to be one in a comment, and assembly the library inlined at several sites (DS Protect's cache flush) is a
  `static inline` with an `asm {}` block, said to be one in a comment. The user chose both. One game function is an
  `asm` function too: `src/gfl/arc_tool.c`'s `ArchiveMoveImageTop`, whose original build kept a dead store of
  `fimgOffset + 8` back to its stack slot that no installed compiler produces from the C; the maintainer took this
  exception for the last non-matching function on 2026-10-27, and the file says so. A library that is
  hand-written assembly as a whole, whose routines have several entries or names (MSL's runtime, `fp_fastI.s`), is an
  assembly file assembled by the mwasmarm of its compiler's version (library.toml's `asm_flags`); the user chose this
  on 2026-10-22.
- **Bugs:** `// BUG:` plus an `#ifdef BUGFIX` fix, with the original in `#else`.
- **Keep going.** Continue in file order and commit each file as it is done. Don't end a turn with a menu when the next
  step is obvious. Ask only real decisions, such as placement with no evidence or a change of scope. Answer any message
  the user sends mid-turn.
- **Claim an overlay before working on it.** For any overlay decompilation or matching work, find its open
  `[Decomp] Overlay NNN` GitHub issue, and for naming work its `[Names] Overlay NNN` issue (the `name-symbols` skill),
  and read its comments before editing or delegating edits. If someone has an
  active claim in a comment, choose another overlay; if the user specified that overlay, tell them it is claimed.
  Otherwise comment `Claiming overlay NNN for decompilation` with the file or range you will start with, recheck
  the comments for a concurrent earlier claim, then proceed. A claim stays active until its author explicitly
  releases it in a comment or the issue closes. Release your claim when leaving the overlay unfinished. See the
  `decomp-file` skill for the commands. This applies to direct `match-function` work too.
- **Record overlay progress.** After publishing each overlay decompilation or matching commit, comment on its issue
  with the file or range, matching progress, published commit and remaining work. Once all original ranges are
  recovered and every file is complete in both versions, verify both ROMs, post a final comment and close the issue.
- **Learn.** A trick that worked and isn't in `docs/matching.md` goes there, with an example. See the `record-lesson` skill.

## Environment

- Python is `.venv/bin/python`. The Bash tool's shell is not fish. Keep commands plain: shell variables, `$(...)`,
  loops and heredocs trip permission guards, especially in worktrees. Put logic in a script in the scratchpad.
- Other sessions work in this checkout and in `.claude/worktrees/*` at the same time. Stage files by name, never touch
  their uncommitted files, and don't use a bare `git stash`, since the stash is shared. `.claude/hooks/guard.py`
  enforces these.
- **Publish every commit.** Right after each commit: `git fetch origin && git merge origin/main` (in a worktree too,
  into its branch), resolve any conflicts, run `python3 configure.py && ninja` and check that both SHA1s match, then
  `git push origin HEAD:main`. `ninja` also compiles every incomplete file for both versions, so a file that no longer
  compiles fails the build even though it isn't linked. If the push is rejected because someone pushed first, fetch,
  merge, build and push again. Never force-push, and never push a merge that doesn't build
  both ROMs. The `finish-file` skill has the steps.
- **Context is the scarce resource.** Never print a whole `.s` file, a whole doc, a ninja log or a permuter log. Use
  `show_func.py NAME`, `compiler_probe.py --functions F --mismatches --align`, `grep -n` and `| tail`.
- Long jobs run with `run_in_background` or Monitor, never `sleep`. Run the permuter only under a memory cap: an
  uncapped `-j8` run got the terminal OOM-killed (see `.claude/skills/match-function/permuter.md`).
- A new worktree needs `orig/`, `.venv`, `tools/dsd`, `tools/objdiff-cli`, `tools/wibo`, `tools/sjiswrap.exe` and `tools/mwccarm` linked
  in from the main checkout, which the ignore rules cover.

## Commands

| Task | Command |
| --- | --- |
| Disassemble a module (again after renames) | `tools/dsd dis -c config/b2_us/arm9/config.yaml -a build/asm --overlay 33` (or `--main`) |
| One function's asm | `.venv/bin/python tools/decomp/show_func.py NAME [NAME...]` |
| Probe a file against the ROM | `.venv/bin/python tools/decomp/compiler_probe.py src/X.c --compilers 1.1p1 --mismatches` |
| Diff one function | `... compiler_probe.py src/X.c --compilers 1.1p1 --functions F --show-diff 1.1p1 --align` |
| White 2 | add `--version w2_us` to the probe |
| Try respellings | `.venv/bin/python tools/decomp/try_variants.py src/X.c F --score variants.c` |
| Registers and stack slots of locals | `.venv/bin/python tools/decomp/locals.py src/X.c F` |
| File boundaries and names | `.venv/bin/python tools/decomp/source_files.py ov033 [--profile START END]` |
| Add a file to both versions | `.venv/bin/python tools/decomp/add_source_file.py src/X.c overlays/ov033 .text:A-B ... --incomplete` |
| Mark complete | `.venv/bin/python tools/decomp/mark_complete.py src/X.c` |
| Name a symbol | `.venv/bin/python tools/decomp/rename_symbol.py func_ov033_0217acd4 Name` |
| What is left to name | `.venv/bin/python tools/decomp/naming_report.py [--module ov033]` |
| Script commands after renaming handlers | `.venv/bin/python tools/script/sync_handler_names.py` |
| Rename a constant of `generated/` and its uses | `.venv/bin/python tools/data/rename_constant.py OLD NEW` |
| Progress of the local build | `ninja progress` |
| Build and verify | `python3 configure.py && ninja 2>&1 \| tail -20` (configure only when source files were added) |
| Check for warnings, every file and version | `.venv/bin/python tools/decomp/compile_all.py -j 6 \| tail -3` |

## Skills and agents

Skills in `.claude/skills/`, with Codex copies in `.agents/skills/` that change with them in the same commit:
- `decomp-file`: the whole loop for one original file, from boundaries to commit.
- `name-symbols`: naming a decompiled module from its `[Names]` issue: address-named functions and data, `unk` fields,
  placeholder parameters, and bare numbers that should be constants, with `naming_report.py`.
- `match-function`: the triage-and-levers loop for a function that doesn't match, with its stop rules, the symptom
  index (`levers.md`) and the capped permuter (`permuter.md`).
- `fix-build`: a link, module-check, SHA1 or White 2-only failure.
- `finish-file`: verify both versions, mark complete, document mismatches, commit, then merge, rebuild and push.
- `record-lesson`: where a new lesson goes and how to write it. A "never again" lesson about code becomes a rule
  of `docs/code-standards.md` with a check in `tools/decomp/check_style.py` and a fixture, and a bad shape in the
  matching reviewer's list.
- `code-standards`: the C rules, short, pointing to `docs/code-standards.md` and the checker.
- `code-audit`: audit a scope (a pull request, a contributor's work, a directory) with the reviewers, then fix every
  finding in a loop until a confirmation round is clean. Its state is `.claude/audit-state.json`, and a Stop hook
  keeps the session on it until it is complete.

Agents in `.claude/agents/`, used to keep large asm and diffs out of the main context. They run on cheaper models
(`model:` in each file): `boundary-scout` on Haiku, the rest on Sonnet; pass `model: "opus"` for a function worth it.
- `file-writer`: writes one original file's C from the asm and probes it; the caller registers, builds and commits.
- `function-matcher`: grinds one function. It owns that file while it runs.
- `boundary-scout`: proposes the files of a module range, read-only.
- `struct-recovery`: derives a struct's layout from every access to it, read-only.
- `decomp-reviewer`: an adversarial check of a file's diff before commit, read-only.

Reviewers in `.claude/agents/review/`, one per area, for `code-audit`'s partitions and deep reviews, read-only, each
with evidence discipline (what it read against what it infers) and a list of known bad shapes that grows with each
real one: `pbw-game-reviewer` (src/, include/), `pbw-library-reviewer` (lib/), `pbw-config-reviewer` (config/ and the
decomp docs), `pbw-data-reviewer` (res/, tools/data/), `pbw-tools-reviewer` (tools/, CI, the agents' config).
Experts in `.claude/agents/experts/`, to consult, design or implement: `pbw-mwcc-expert` (matching under MWCC, on
Opus), `pbw-arm-expert` (reading the assembly), `pbw-sdk-expert` (the Nintendo SDKs' APIs and names).

Hooks in `.claude/hooks/`, with Codex copies in `.codex/hooks/`: `guard.py` blocks the process mistakes before a tool
runs; `post_edit.py` checks an edited C file against the standards and clang-format and tells the agent;
`audit_stop.py` holds a `code-audit` session to its loop.
