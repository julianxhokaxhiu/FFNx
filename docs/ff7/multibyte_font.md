# Multibyte Font Mode (FF7)

`ff7_multibyte_font` lets a translation use the Japanese edition's multi-sheet font system on the
**English/International executable**, without pulling in the Japanese-edition-only menu scaling
and layout changes. It was built and tested against a full Arabic localization of FF7, but the
mechanism is script-agnostic: any translation that needs more glyphs than the base 256-entry
charset (Arabic presentation forms, Chinese, Korean, extended Cyrillic, ...) can use it.

## Enabling

In `FFNx.toml`:

```toml
ff7_multibyte_font = true
```

Do **not** combine it with `ff7_japanese_edition` — that flag is for the actual Japanese
executable and additionally applies JP-only menu layout/scaling that breaks non-JP menus.
`ff7_multibyte_font` installs only the shared pieces: the multi-sheet font loader, the per-character
multibyte draw path, and the text-drawing hooks (field, menu, battle, battle top-bar).

[PSX mode](psx_mode.md) uses a separate native-resolution font path on the detected
Japanese PC edition. The sheets and runtime metrics described below do not replace that
font. Keep PSX mode disabled for a general-purpose multibyte translation unless the pack
explicitly supports native rendering.

## How text is encoded

Text bytes are interpreted like the Japanese edition interprets them:

- A plain byte `0x00-0xFF` draws the glyph at that index of font sheet 1 (`jafont_1`).
- Escape byte `0xFA`, `0xFB`, `0xFC`, `0xFD` or `0xFE` switches the NEXT byte to font sheet
  2, 3, 4, 5 or 6 respectively. Two-byte sequence per extended glyph, e.g. `FA 12` = glyph
  `0x12` of `jafont_2`.

That gives up to 6 × 256 glyph cells. Your text-encoding pipeline decides which characters live
at which codes — FFNx does not impose any particular character set. Practical caveats:

- Control codes of the game's text format (`0xE0`+ range in kernel/field text: names, colors,
  new-line, new-page, variables...) keep their engine meaning. Don't place glyphs on bytes your
  target text sections use as control codes.
- `0xD9` is redirected to a heart icon from battle window D by the Japanese text support
  (a vanilla JP quirk). That redirect only applies to the Japanese edition; in multibyte mode
  `0xD9` is an ordinary glyph cell your translation may use.
- Bytes drawn through the multibyte path are recolored via the palette/color data. Mods that
  repaint icon cells expecting NOT to be recolored (button prompts, item icons) can conflict
  with glyphs you place in those cells; prefer free cells.

## Font textures

The loader reads the 6 sheets by the same names the JP edition uses:

```
<direct/mod path>/menu/jafont_1.tim (or .tex, and hi-res .dds/.png overrides work as usual)
...
<direct/mod path>/menu/jafont_6.tim
```

Each sheet is a 16×16 grid of glyph cells (256 cells per sheet). Author them exactly like any
other FFNx-replaceable menu texture — external hi-res textures are supported through the normal
texture replacement path (see [External textures](../mods/external_textures.md)).

## Runtime configuration: `FFNx.multibyte.toml`

Glyph widths and field line spacing can be overridden using the `data/FFNx.multibyte.toml` file.
The file is entirely optional and the shipped copy is a comment-only template; built-in defaults
apply until an entry is enabled.

Each `[widths.page_N]` table corresponds to `jafont_1` through `jafont_6`. Keys are hexadecimal
glyph codes without the `0x` prefix. Values use the same packed byte as member 3 of `window.bin`:
`(left_padding << 5) | width`, where the low 5 bits hold width and the high 3 bits hold padding.
Only values that differ from the built-in Japanese defaults need to be listed.

```toml
line_spacing = 32.0

[widths.page_0]
"41" = 15

[widths.page_1]
"00" = 31
```

`line_spacing` controls field dialogue line advance in pixels and accepts values from 20 through
40, including fractions.

The file is hot-reloaded when its modification time changes, checked at most once per second.
Invalid edits leave the last valid configuration active. If the file or a page entry is omitted,
the built-in defaults remain active. The same overrides are available to the Japanese edition.

## Optional Hangul menu font

A Korean translation can render individual precomposed Hangul syllables directly
from an outline font at the existing render scale. This applies to FF7 title
and menu text on the Japanese or multibyte font path. It is disabled by default
and does not apply to PSX mode, field dialogue, battle text or FF8.

Place a scalable Unicode font in the game's `data` directory and add a mapping
to `data/FFNx.multibyte.toml`. For example, a pack that encodes 저장 at slots
`84` and `6F` and 선 at `FA 07` could use the following settings.

```toml
[menu_font]
file = "PretendardVariable.ttf"
weight = 600

[menu_font.glyphs]
"84" = 0xC800
"6F" = 0xC7A5
"FA07" = 0xC120
```

- Supply the font separately. Use a file name only, up to 32 MiB. The optional
  weight defaults to 600 and selects the `wght` axis when available.
- Keys are two or four hexadecimal digits in encoded byte order. Values are
  Unicode integers from U+AC00 through U+D7A3. Map only text slots in your pack.
  Leave spaces, controls, button prompts and icons unmapped. Multiple slots can
  share one syllable.
- Keep the original sheets and widths. Advances, word spaces and window sizing
  still come from the game and the pack. The renderer snaps each glyph origin
  to the render grid without rounding the accumulated pen position.
- Font tiles are cached separately for 16- and 20-unit cells. Unmapped slots,
  missing outlines and cells too narrow for the full glyph and its shadow use
  the existing sheet. In particular, check narrow slots on the Japanese
  executable before assigning Hangul to them.
- To compare in game, open a menu with mixed mapped and unmapped characters.
  Remove the menu font section and its glyph table, save and reopen the menu.
  Check that icons, text colors, line breaks and cursor positions stay in place.
  The existing configuration reload also refreshes the font. Touch the TOML
  file after replacing the font file alone.

### Optional per-glyph profiles

A translation pack can tune a few glyphs without rebuilding FFNx or changing
text layout. Add `profiles = "ko-vector.kfp"` under `[menu_font]`, **before**
`[menu_font.glyphs]`, and put the file next to the outline font. Omit the key
to use the default rasterizer. Reopen the game or touch the TOML file after
replacing the profile table so both tile caches are rebuilt.

A rule applies only to the specified font bytes, configured weight, Unicode
syllable and rasterized cell size in pixels. For example, at 3x scale, the
16- and 20-unit cells use 48 and 60 pixels respectively. A missing rule uses
the default settings. A missing, damaged or mismatched table logs a warning
and leaves the default renderer active. No table, font or glyph list is
compiled into FFNx.

The binary KFP1 format uses unsigned little-endian integers. The 16-byte
header holds the ASCII magic `KFP1`, a 32-bit font tag, the 16-bit weight,
the 16-bit record count and a 32-bit tag of the record bytes. Each record is
a 16-bit Hangul code point (U+AC00 through U+D7A3), 8-bit cell size (16–192)
and 8-bit profile ID (1–11). Sort by cell size, then code point, with no
duplicate keys or trailing bytes. Both tags use 32-bit FNV-1a to detect
accidental mismatches. A zero-record table clears all rules.

- Profile 1 disables hinting for that glyph.
- Profiles 2–6 and 11 adjust partial edge coverage with peak changes of
  +16, −16, +32, −32, +48 and −48 respectively. They preserve the shadow mask.
- Profiles 7–10 use +16, +32, +48 and +64, with an additional check to keep
  each row's outer edges in place at brightness thresholds 96 and 150.

For a local test, the following Python example disables hinting on one mapped
syllable at one size. Adjust it for the font, weight and mapping in the pack.
Run it in a staging directory containing the font. Check both menu sizes,
shadow clearance and adjacent characters in game before shipping any rules.

```python
from pathlib import Path
from struct import pack

def tag(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value

font = Path("PretendardVariable.ttf").read_bytes()
rules = [(48, ord("장"), 1)]  # (cell pixels, Unicode, profile)
data = b"".join(pack("<HBB", code, side, profile) for side, code, profile in sorted(rules))
header = pack("<4sIHHI", b"KFP1", tag(font), 600, len(rules), tag(data))
Path("ko-vector.kfp").write_bytes(header + data)
```

## What ff7_multibyte_font does NOT do

- **Name-entry screen**: the 3-mode (hiragana/katakana/eisuu) name-entry screen stays gated
  behind `ff7_japanese_edition`. A translation whose alphabet doesn't fit the stock name screen
  needs its own solution (the Arabic project keeps default names / renames via save editing).
- **Window auto-resize**: the shared field-window autosizer uses `FFNx.multibyte.toml` while this
  mode is active. Standard single-byte editions instead read the active game's `window.bin` metrics.
  Set `ff7_field_autosize_text_box = 2` to fit both width and height to the text.
  Mode `1` (also `true`) resizes width only and preserves the authored height in all editions.
  Mode `0` (also `false`)
  disables autosizing. Autosized dimensions are limited to the screen, and explicit page
  breaks remain intact.
- **Text conversion**: FFNx only draws bytes. Reshaping/bidi (Arabic), charmap design, and
  re-encoding game files remain the translation pipeline's job.

## Quick checklist for a new translation

1. Design your charmap: assign characters to sheet/code slots, avoiding engine control codes
   (see the note above for the JP-edition `0xD9` heart quirk — usable as a glyph cell in
   multibyte mode).
2. Paint `jafont_1..6` textures (16×16 grid per sheet).
3. Re-encode game text (kernel, field, battle, world, exe strings) to your charmap.
4. Add your glyph metrics to `FFNx.multibyte.toml`.
5. Set `ff7_multibyte_font = true` and iterate on widths/linestep live in-game.
