# Modding FF7 in PSX mode

Enable `ff7_psx_mode = true` in [FFNx.toml](../../misc/FFNx.toml) and restart.
Use **PC asset formats and text encoding**, except for the Japanese font
archive described below.

## What to replace

| What you want to customize | What to replace |
| --- | --- |
| Field, battle, world and other textures | The textures dumped in PSX mode, using the normal [external texture workflow](../mods/external_textures.md). |
| Window frames | The dumped `menu/btl_win_*` textures. Dump both field and menu screens; their sheets can differ. These are separate from the font. |
| Non-Japanese letters and symbols | The dumped `menu/usfont_l` texture and its palette variants. It is shared by field dialogue and menus. External images and direct `usfont_l.tex` replacements override the restored native glyph pixels. |
| Japanese letters and symbols | `data\lang-ja\kernel\window_psx.bin`; see below. Normal-mode `jafont_*` textures do not replace this font. |
| Japanese Fort Condor cursors | The dumped `eunit01` sheet, preserving the extra cursor palettes supplied by `eunit01a`. |
| Dialogue and menu wording | The usual PC text resources. Preserve control codes, character encoding and fixed-size string allocations. |

### Installing texture replacements

1. Enable `save_textures = true` and visit the screens you want to change.
2. Edit the dumped images, keeping their sprite positions, proportions and
   palette variants. Higher-resolution artwork is supported.
3. Install DDS or PNG replacements under `mod_path` (default:
   `mods\Textures`), keeping the dumped names and palette suffixes.

Use `trace_loaders = true` and `show_missing_textures = true` to find the
expected replacement paths in `FFNx.log`. Restart to test your changes.

### Replacing the Japanese font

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

## Layout rules

| Screen | Available game pixels |
| --- | --- |
| Fields, battle HUD, title | 320x240 |
| System menus, shops, name entry, save/load, battle results | 364x240 |

- Both areas display at 4:3. A larger output window or texture does not add
  layout space. Do not blindly halve 640x480 UI coordinates.
- Keep field assets in native coordinates. With `ff7_field_center` enabled,
  FFNx adds the field's 8-pixel vertical inset; do not bake it into textures.
- Field text uses 12x12 glyphs and 16-pixel lines. Japanese UI also uses 8x8
  glyphs. Field button prompts use 16x16 cells in every language.
  Preserve each screen's font size and spacing.
- Test long translations, quantities, cursors, wrapping and scrolling.
  French/German save-container selectors keep their two-column arrangement.

## What PSX mode ignores

- External [button atlases](universal_buttons.md), including keyboard atlases.
  Shared prompts use native PSX symbols for every input device; bindings still work.
- Narrow non-Japanese high-font replacements (`usfont_h`) on the native UI path.
  Customize the low font instead. Explicit multibyte font configurations retain
  their own handling.

If your mod also supports normal mode, test it separately: that mode can use
different fonts, window textures and UI coordinates.
