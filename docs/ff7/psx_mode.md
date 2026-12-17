# Modding FF7 in PSX mode

Enable `ff7_psx_mode = true` in [FFNx.toml](../../misc/FFNx.toml) and restart.
Use **PC asset formats and text encoding**, except for the Japanese font
archive described below.

Set `ff7_psx_crop_overscan = false` to disable the default CRT-style crop.
When enabled, 240-line modes, including minigames, crop eight lines from each
vertical edge and scale the remaining 224 lines to the output height. World map
is uncropped. Fort Condor's 208-line picture is vertically centered, with eight
black lines above and below in the 224-line visible area. With overscan disabled,
it has 16 black lines above and below within the full 240-line frame.

## What to replace

Choose the replacement method based on what you want to change.

**Texture images and portraits**

- **Field, battle and world artwork:** dump the textures in PSX mode and use
  the normal [external texture workflow](../mods/external_textures.md).
- **Window frames and other PC UI sprites:** replace the dumped `menu/btl_win_*`
  textures. Dump both field and menu screens, since they can use different sheets.
- **Character portraits:** use `menu/psx/` for full 48x48 portraits.
  Existing `menu/` replacements still work as a fallback; see the portrait section below.
- **Minigame artwork:** replace the following dumped textures.

| Artwork | Texture names |
| --- | --- |
| Chocobo betting/results panels and shoulder labels, classes C/B/A/S | `chocobo/ax`, `chocobo/an`, `chocobo/ad`, `chocobo/bh` |
| Chocobo title and prize panels | `chocobo/aw`, `chocobo/am`, `chocobo/ac`, `chocobo/bg` |
| Chocobo ranking badges and finish numbers | `chocobo/ru`, `chocobo/rv`, `chocobo/bp` |
| Chocobo race balloons and minimaps | `chocobo/rz`, `chocobo/sb`, `chocobo/sc` |
| G-Bike score panels and digits | `high/juaa`, `high/kuaa`, `high/luaa` |
| Japanese Fort Condor cursors | `eunit01`; preserve the extra cursor palettes supplied by `eunit01a` |

Keep Chocobo balloons in 24x24 cells. Preserve minimap transparency:
course lines are opaque, with a half-transparent black backing.
Keep Chocobo finish numbers in 16x16 cells at (48 + 16*n, 0), for n=0..5.
Stock number artwork and colors are restored automatically; custom replacements
and palette recolors are preserved.

**Fonts, small UI symbols and the pointing-hand cursor**

These use texture images stored inside a window archive, not `btl_win_*` replacements.

- **Non-Japanese editions:** replace `data\kernel\WINDOW.BIN`.
  Its first TIM image contains small labels, counters, item/equipment icons,
  Materia stars and the cursor; its second contains letters and symbols.
- **Japanese editions:** replace `data\lang-ja\kernel\window_psx.bin`
  with the complete archive described below.

See the archive sections below for formats and font-replacement limitations.
Explicit multibyte font configurations retain their own text handling.

**Dialogue and menu wording**

Edit the usual PC text resources, not the font images. Preserve control codes,
character encoding and fixed-size string allocations.

### Installing texture replacements

Keep the dumped texture canvas sizes. For window-backed fonts and UI glyphs,
replace the archives described below instead of TEX files.

1. Enable `save_textures = true` and visit the screens you want to change.
2. Edit the dumped images, keeping their sprite positions, proportions and
   palette variants. Higher-resolution artwork is supported.
3. Install replacements under `mod_path` (default: `mods\Textures`), keeping
   the dumped names and palette suffixes. Use an extension configured in
   `mod_ext` (for example, `dds` or `png`); extensions are tried in that order.

Use `trace_loaders = true` and `show_missing_textures = true` to find the
expected replacement paths in `FFNx.log`. Restart to test your changes.

### Pointing-hand cursor

Edit the 24x16 cursor at (224, 8) in the first window TIM, using palette 1.
Mark shadow colors with the TIM palette's semi-transparency flag; these colors
use subtractive blending. Leave foreground colors unflagged. Replace the window
archive, not `menu/btl_win_h_01.<ext>`.

### Full 48x48 portraits

Install portraits under `menu/psx/`, for example
`menu/psx/cloud_l_00.<ext>` instead of `menu/cloud_l_00.<ext>`.
Keep the **64x64 canvas** with the complete **48x48 portrait at (0, 0)**.
Higher-resolution replacements must preserve these proportions and palette suffixes.

Missing portraits fall back to the existing `menu/` replacements or stock textures.
Normal mode ignores `menu/psx/`, so both versions can ship in the same pack.

### Replacing the Western font and shared UI glyphs

Replace `data\kernel\WINDOW.BIN` through the usual game-file replacement path.
Keep the edition-compatible archive structure, both indexed TIMs, palettes,
character mappings and packed spacing data.

The first TIM supplies native 8x8 glyphs, numeric counters, item/equipment icons and the cursor.
Item/equipment icons occupy twelve 16x16 cells in two columns at U=96/112,
starting at V=112 and ending at V=192, using palette 1.
The second supplies Western 12x12 text; `usfont_*` images and TEX replacements
do not override it. Explicit multibyte configurations retain their own text handling.
Restart after changing the archive and check `FFNx.log` for loading errors.

### Replacing the Japanese font and shared UI glyphs

Install a **complete Japanese International-compatible PSX window archive** at:

```text
<game installation>\data\lang-ja\kernel\window_psx.bin
```

Keep all three indexed TIMs, palettes, character mappings and packed spacing
data. The first TIM contains the 8x8 font and button art; the other two contain
the 12x12 font.

Do not overwrite `window.bin` or change `game_language`.
`jafont_*` replacements and `FFNx.multibyte.toml` metrics do not affect this font.
Restart and check `FFNx.log` for errors. Remove the override to use the bundled font.

## Compatibility

External [button atlases](universal_buttons.md), including keyboard atlases,
are ignored. Edit the first TIM in the window archive to customize button artwork.

If your mod also supports normal mode, test it separately: that mode can use
different fonts, window textures and UI coordinates.
