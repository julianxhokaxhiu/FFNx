# Modding FF7 in PSX mode

Enable `ff7_psx_mode = true` in [FFNx.toml](../../misc/FFNx.toml) and restart.
Use **PC asset formats and text encoding**, except for the Japanese font
archive described below.

## What to replace

| What you want to customize | What to replace |
| --- | --- |
| Field, battle, world and other textures | The textures dumped in PSX mode, using the normal [external texture workflow](../mods/external_textures.md). |
| Window frames, Materia stars, numeric counters and small labels (LV/HP/MP) | The dumped `menu/btl_win_*` textures. Dump both field and menu screens; their sheets can differ. Numeric counters and small text use separate glyph cells on the same sheets. |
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

## What PSX mode ignores

- External [button atlases](universal_buttons.md), including keyboard atlases.
  Shared prompts use native PSX symbols for every input device; bindings still work.
  Config shows keyboard bindings as text and controller bindings as PSX glyphs.
- Narrow non-Japanese high-font replacements (`usfont_h`) on the native UI path.
  Customize the low font instead. Explicit multibyte font configurations retain
  their own handling.

If your mod also supports normal mode, test it separately: that mode can use
different fonts, window textures and UI coordinates.

Fort Condor presents the original 320x216 PSX scanout at 4:3. Keep replacement
assets in their native coordinates; the complete frame is scaled together,
including the battlefield, units, cursor and HUD. Other modes keep their own
display regions.
