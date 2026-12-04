# Modding FF7 in PSX mode

Enable `ff7_psx_mode = true` in [FFNx.toml](../../misc/FFNx.toml) and restart
the game before dumping assets or testing your mod. Keep PC asset formats and
text encoding; enabling this mode does not make the game load PSX assets.

## UI layouts

Design and position UI in game pixels, not output-window pixels:

| Screen | Layout area |
| --- | --- |
| Fields, battle HUD, title screen | 320x240 |
| System menus, shops, name entry, save/load, battle results | 364x240 |

Both areas are displayed at 4:3. A larger output window does not provide more
layout space. Do not apply a blanket conversion from 640x480 coordinates;
check the drawing path for each screen your mod changes.

Field backgrounds and dialogue already use native coordinates. With
`ff7_field_center` enabled, FFNx adds the 8-pixel vertical inset for the
320x224 field area. Do not bake that inset into replacement assets.

## Textures and window frames

Use the normal [external texture workflow](../mods/external_textures.md),
but dump textures with PSX mode enabled. Menus, fonts and window frames can
use different textures from normal mode.

- Preserve the dumped texture's UV layout and palette variants.
- Higher-resolution replacements do not increase the UI's layout area.
- Replace window frames separately from font archives.
- If supporting both modes, retain and test the replacements used by each.

Japanese Fort Condor's low-resolution `eunit01` sheet uses the additional cursor
palettes from `eunit01a`. Preserve those palette variants when replacing its
cursors; direct TEX replacements retain their own palettes.
FFNx also restores the stock sheet's merged red-X color indices. Modified pixel
data is left unchanged.

Fort Condor's unit-placement message restores the native O/X prompts in PSX mode
for every language.

Throughout the shared button-prompt system, PSX mode always uses bundled native
PSX artwork, including keyboard input and both Config binding columns. External
keyboard and controller button atlases are not loaded in this mode. Input
bindings remain functional; only their displayed symbols change. Normal mode
retains device-specific artwork.

## Japanese text and fonts

The Japanese PC edition automatically uses the bundled Japanese PSX font in
PSX mode. Do not change `game_language` to select it.

When editing text:

- Preserve control codes and multibyte character sequences.
- Allow for both 8x8 and 12x12 menu fonts; check each label where it appears.
- Lay out dialogue for 12x12 glyphs, 16-pixel line spacing and 16x16 button
  prompts. Text is clipped three pixels inside the dialogue window; check
  wrapping, scrolling and page breaks in-game.
- If using `ff7_field_autosize_text_box`, size `1` adjusts width and size `2`
  adjusts both dimensions using the native font metrics.
- Check [button prompts](universal_buttons.md) at native size. PSX mode ignores
  external button atlases.

### Replacing the Japanese font

Install a complete Japanese International-compatible PSX font archive at
`data\lang-ja\kernel\window_psx.bin`, relative to the game installation.
Preserve all three indexed TIMs, their palettes, the character mapping and the
packed spacing table. The first TIM contains the 8x8 font and native button
art; the other two contain the 12x12 glyphs.

Do not overwrite `window.bin`. Normal-mode `jafont_*` replacements and
`FFNx.multibyte.toml` metrics do not change this font.

Restart after replacing the archive. Check `FFNx.log` if it does not load;
remove the override and restart to return to the bundled font.

## Compatibility checks

Before distributing your mod:

- Test every screen it changes with PSX mode enabled, including submenus and
  transitions.
- Check long labels, large numbers, selection cursors and text wrapping in
  each supported language.
- If your mod patches UI drawing code, verify the native-resolution path
  rather than relying on normal-mode coordinates or font metrics.
- If you also support normal mode, repeat these checks with PSX mode disabled.
