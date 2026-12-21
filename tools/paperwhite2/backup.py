#!/usr/bin/env python3
"""The user's private backup, never uploaded: the repo (with .git, orig/, local tools and settings), the worktree
leftovers, the saves and Claude's memory notes, zipped into a folder (by default the Paper White folder that the hack
build copies its ROM into). Not build/, extract/, node_modules, .venv, dist (all rebuildable).

    backup.py [FOLDER]
"""
import os, sys, time, zipfile
from pathlib import Path

DEST_DIR = Path(sys.argv[1] if len(sys.argv) > 1 else "/mnt/c/Modding/Pokemon ROM Hack Workspace/Pokemon Paper White")
name = f"paperwhite2_backup_{time.strftime('%Y-%m-%d')}.zip"
tmp = DEST_DIR / (name + ".part")
REPO = Path("/home/riku/paperwhite2")
SKIP_DIRS = {REPO / "build", REPO / "extract", REPO / ".venv", REPO / "editor" / "node_modules", REPO / "editor" / "dist",
             REPO / ".claude" / "worktrees"}
STORED = {".nds", ".zip", ".pack", ".png", ".gz", ".jar", ".7z", ".wav"}
sources = [(REPO, "paperwhite2"),
           (Path("/home/riku/pw2-worktree-leftovers"), "pw2-worktree-leftovers"),
           (Path("/home/riku/.claude/projects/-home-riku-paperwhite2/memory"), "claude-memory")]
saves = sorted(DEST_DIR.glob("*.sav"))

count = 0
size = 0
with zipfile.ZipFile(tmp, "w", allowZip64=True, strict_timestamps=False) as z:
    for root, prefix in sources:
        for dirpath, dirnames, filenames in os.walk(root, followlinks=False):
            d = Path(dirpath)
            dirnames[:] = [n for n in dirnames if (d / n) not in SKIP_DIRS and n != "__pycache__" and not (d / n).is_symlink()]
            for f in filenames:
                p = d / f
                if p.is_symlink() or not p.is_file():
                    continue
                arc = f"{prefix}/{p.relative_to(root)}"
                method = zipfile.ZIP_STORED if p.suffix.lower() in STORED else zipfile.ZIP_DEFLATED
                z.write(p, arc, compress_type=method, compresslevel=6 if method == zipfile.ZIP_DEFLATED else None)
                count += 1
                size += p.stat().st_size
    for s in saves:
        z.write(s, f"saves/{s.name}", compress_type=zipfile.ZIP_DEFLATED)
        count += 1
        size += s.stat().st_size
    z.writestr("README.txt", f"Paper White 2 backup, {time.strftime('%Y-%m-%d %H:%M')}.\n"
               "paperwhite2/: the repository with its git history, orig/ (base ROMs, BIOS), local tools and settings.\n"
               "  Rebuild: link nothing, run `python3 configure.py w2_us --hack && ninja` (extract/ is remade from orig/).\n"
               "pw2-worktree-leftovers/: files from old helper worktrees not in main (see the 2026-12-20 notes).\n"
               "saves/: the save files from the Paper White folder.\n"
               "claude-memory/: Claude's memory notes for this project.\n"
               "Left out (rebuildable): build/, extract/, .venv/, editor/node_modules/, editor/dist/.\n")
os.replace(tmp, DEST_DIR / name)
print(f"{DEST_DIR / name}: {count} files, {size / 2**30:.2f} GiB before compression, "
      f"{(DEST_DIR / name).stat().st_size / 2**30:.2f} GiB zipped")
