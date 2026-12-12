# Modding FF7 in PSX mode

Enable `ff7_psx_mode = true` in [FFNx.toml](../../misc/FFNx.toml) and restart.
Use **PC asset formats and text encoding**, except for the Japanese font
archive described below.

CRT-style overscan cropping is enabled by default. Set
`ff7_psx_crop_overscan = false` to disable this additional crop.
The New Game / Continue title screen uses PSX menu proportions and the same
overscan crop. Keep the existing PC texture canvas and artwork
placement when replacing the sword background.
Movies fit the PSX logical display area regardless of video resolution.
This setting does not add a CRT shader or change texture canvas dimensions.

## What to replace

| What you want to customize | What to replace |
| --- | --- |
| Field, battle, world and other textures | The textures dumped in PSX mode, using the normal [external texture workflow](../mods/external_textures.md). |
| Window frames and other PC UI sprites | The dumped `menu/btl_win_*` textures. Dump both field and menu screens; their sheets can differ. Font glyphs, numeric counters, item/equipment icons, Materia stars and the cursor use the window archive instead. |
| Small labels (LV/HP/MP), native numeric counters, item/equipment icons, Materia stars and pointing-hand cursor | The first TIM in the edition's window archive; see below. |
| Non-Japanese letters and symbols | The second TIM in `data\kernel\WINDOW.BIN`, except when an explicit multibyte font configuration is active. |
| Japanese letters and symbols | `data\lang-ja\kernel\window_psx.bin`; see below. Normal-mode `jafont_*` textures do not replace this font. |
| Japanese Fort Condor cursors | The dumped `eunit01` sheet, preserving the extra cursor palettes supplied by `eunit01a`. |
| Full-width character portraits | Optional `menu/psx/` replacements; see below. Existing portrait replacements remain compatible. |
| Chocobo betting panels and shoulder labels | The dumped `chocobo/ax`, `chocobo/an`, `chocobo/ad` and `chocobo/bh` sheets (classes C/B/A/S), plus `chocobo/aw`, `chocobo/am`, `chocobo/ac` and `chocobo/bg` for the title and prize panels. |
| Chocobo race balloons and minimaps | The dumped `chocobo/rz`, `chocobo/sb` and `chocobo/sc` sheets. Balloons use 24x24 cells; minimaps keep opaque course lines and a half-transparent black backing. Preserve that alpha in replacements. |
| G-Bike score panels and digits | The dumped `high/juaa`, `high/kuaa` and `high/luaa` sheets. |
| Dialogue and menu wording | The usual PC text resources. Preserve control codes, character encoding and fixed-size string allocations. |

### Installing texture replacements

These image replacements apply to the texture-backed assets listed above,
not the fonts, counters, item/equipment icons or cursor rendered directly from the window archive.

Native world terrain uses point sampling without generated mipmaps in PSX mode.
External replacement textures retain the configured filtering.

Keep dumped texture canvas sizes even when a game mode displays fewer than
240 lines; the visible screen height does not change the asset dimensions.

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

PSX mode automatically looks for square portrait artwork under `menu/psx/`.
For example, install `menu/psx/cloud_l_00.<ext>` under `mod_path` to replace
`menu/cloud_l_00.<ext>`, using an extension configured in `mod_ext` (for
example, `dds` or `png`). Extensions are tried in the configured order.
No additional setting is required.

Keep the existing **64x64 canvas**, placing the complete **48x48 portrait at
(0, 0)** instead of cropping four pixels from each side. Higher-resolution
replacements must preserve these proportions: the portrait occupies the
top-left three quarters of each texture axis. The usual palette suffixes
are supported.

Missing replacements fall back to existing `menu/` assets or stock textures,
so old and new portraits can coexist. Override mod directories retain priority
over `mod_path`.

These replacements also apply to PHS, naming, shops and save previews.
Normal mode ignores `menu/psx/`, allowing a pack to retain its legacy portraits
alongside the new versions. Restart after installing replacements.

### Replacing the Western font and shared UI glyphs

Replace `data\kernel\WINDOW.BIN` through the usual game-file replacement
path, including mod redirection.
Keep the edition-compatible archive structure, both indexed TIMs, palettes,
character mappings and packed spacing data. The final two-byte zero terminator
is optional; repacked archives may end immediately after the spacing section.

The first TIM supplies native 8x8 glyphs, numeric counters, item/equipment icons and the cursor.
Item/equipment icons occupy twelve 16x16 cells in two columns at U=96/112,
starting at V=112 and ending at V=192, using palette 1.
The second supplies Western 12x12 text. External `usfont_*` images and direct
TEX replacements do not override this text;
`btl_win_*` replacements still customize the unrelated PC UI sprites.
Explicit multibyte font configurations retain their own text rendering.
Restart after changing the archive and check `FFNx.log` for loading errors.

### Replacing the Japanese font and shared UI glyphs

Install a **complete Japanese International-compatible PSX window archive** at:

```text
<game installation>\data\lang-ja\kernel\window_psx.bin
```

Keep all three indexed TIMs, palettes, character mappings and packed spacing
data. The first TIM contains the 8x8 font and button art; the other two contain
the 12x12 font.

Do not overwrite `window.bin` or change `game_language`. `jafont_*` replacements
and `FFNx.multibyte.toml` metrics do not affect this native Japanese font.
Restart after replacing it; check `FFNx.log` for errors. Remove the override
to return to the bundled font.

## What PSX mode ignores

- External [button atlases](universal_buttons.md), including keyboard atlases.
  To customize PSX button artwork, edit the first TIM in the window archive.
- Non-Japanese `usfont_*` replacements on the native UI path, and the font,
  numeric-counter, item/equipment-icon and cursor cells in `btl_win_*` replacements.
  Customize the window archive instead. Explicit multibyte font configurations
  retain their own text handling.

If your mod also supports normal mode, test it separately: that mode can use
different fonts, window textures and UI coordinates.
