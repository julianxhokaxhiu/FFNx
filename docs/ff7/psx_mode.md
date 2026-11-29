# Modding FF7 in PSX mode

PSX mode renders the PC game at **320×240, 4:3** and enlarges the finished image
with nearest-neighbor scaling. A larger window doesn't give your UI more room.
This is not PlayStation emulation: PC assets, file formats, and menu layouts
still apply.

To test your mod, set `ff7_psx_mode = true` in [FFNx.toml](../../misc/FFNx.toml)
and restart the game.

## Textures and layouts

- **Models, backgrounds, audio, and movies** use the usual mod formats.
  [External texture replacements](../mods/external_textures.md) still work, but
  larger textures don't increase the game's render resolution.
- **Menus, fonts, and window frames** can use different textures from normal
  mode. Dump textures with PSX mode enabled to find the assets you need to
  replace. Keep normal-mode replacements if your mod supports both modes.
- **Custom UI** should fit the 320×240 game area, not the output window or the
  usual 640×480 layout. If your mod patches menu or text drawing code, check the
  native-resolution path separately.
- **Field layouts** already use native coordinates; don't halve them.
  By default, `ff7_field_center` centers the 320×224 field area with an 8-pixel
  margin above and below. Don't bake that offset into your assets.

## Japanese text and fonts

FFNx automatically uses its bundled Japanese PSX font on the detected Japanese
PC edition (`ff7_ja.exe`) when PSX mode is on. No `game_language` override is
needed. This changes rendering, not the game's text encoding.

- **Dialogue:** Keep control codes and multibyte characters intact. Allow for
  12×12 glyphs, 16-pixel line spacing, and 16×16 button prompts. Test wrapping
  and page breaks in the game. If your mod relies on `ff7_field_autosize_text_box`,
  it uses the native font metrics (`1` resizes width; `2` resizes both dimensions).
- **Menu text:** Check long labels at native resolution. The PC layout stays in
  place, and the UI uses both 8×8 and 12×12 glyphs.
- **Button prompts:** Use the existing [button atlas format](universal_buttons.md).
  Check keyboard and controller artwork at 16×16 game pixels in native Japanese
  text.

### Replacing the Japanese font

Install a complete **Japanese International-compatible** PSX font archive at
`data\lang-ja\kernel\window_psx.bin`, relative to the game installation. Preserve
the three indexed TIMs, their palettes, the character mapping, and the packed
spacing table. The first TIM also contains the 8×8 font and fallback button art;
the other two supply the 12×12 glyphs.

Don't overwrite `window.bin`. Normal-mode `jafont_*` textures and
`FFNx.multibyte.toml` metrics don't affect this font. Replace window frames
separately through the usual texture workflow. If an override fails to load,
check `FFNx.log`; remove it and restart to restore the bundled font.

Before calling your mod PSX-mode compatible, test the screens it changes with
the mode on. If you also ship normal-mode support, test those screens again
with it off.
