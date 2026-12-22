"""Tests of tools/paperwhite2/wanderer_ripple.py: the original art packs back byte for byte, a recoloured one changes
only the textures and palettes, too many colours are refused. Needs the extracted a/0/7/4 (skipped without it)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.datajson import DataError  # noqa: E402
from tools.paperwhite2 import wanderer_ripple  # noqa: E402

pytestmark = pytest.mark.skipif(not wanderer_ripple.EFFECTS.is_file(), reason="a/0/7/4 isn't extracted")


def test_original_round_trip():
    for model in wanderer_ripple.originals():
        assert wanderer_ripple.patch(model, wanderer_ripple.decode(model)) == model


def test_recoloured():
    model = wanderer_ripple.originals()[1]
    pixels = bytearray(wanderer_ripple.decode(model))
    for i in range(0, len(pixels), 4):
        if pixels[i + 3]:
            pixels[i:i + 3] = bytes((pixels[i + 2], pixels[i + 1] // 2, pixels[i]))
    patched = wanderer_ripple.patch(model, bytes(pixels))
    # (it draws the new colours, rounded to the DS's 5 bits an axis, where the art was)
    drawn = wanderer_ripple.decode(patched)
    assert all((drawn[i + 3] != 0) == (pixels[i + 3] != 0) and abs(drawn[i] - pixels[i]) < 9
               for i in range(0, len(pixels), 4))
    block = wanderer_ripple.texture_block(model)
    # (the model's part before its textures is the original's: only texels and colours change)
    assert patched[:block] == model[:block] and patched != model


def test_too_many_colors():
    pixels = bytearray(wanderer_ripple.WIDTH * wanderer_ripple.HEIGHT * 4)
    # (the right half, a 4-colour texture, given 4 opaque colours besides clear)
    for k in range(4):
        at = (wanderer_ripple.SIZE + k) * 4
        pixels[at:at + 4] = bytes((k * 60, 0, 0, 255))
    with pytest.raises(DataError, match="right half"):
        wanderer_ripple.patch(wanderer_ripple.originals()[0], bytes(pixels))
