# Redrawn font glyphs

Glyphs of the game's fonts (ARCID_FONT, `a/0/2/3`) that the hack's build redraws: one PNG a glyph, named
`font<N>_<hex code>.png` (`font1_00e9.png` is the small font's é), the glyph cell's size in 4 colours (white
background, black letter, grey shadow, light grey third shade), and optionally a JSON of the same name with `x`,
`width` and `advance` (the advance one of the font's three common widths). `tools/paperwhite2/font_glyphs.py` has
`dump` (a font's glyphs as a PNG, with their widths), `preview` (a line of text with these glyphs) and `patch` (what
the build runs). docs/paperwhite2/plugins.md, "Redrawn font glyphs".
