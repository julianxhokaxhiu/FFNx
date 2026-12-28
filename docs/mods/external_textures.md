# External textures

You can override game's textures with images in DDS (recommended) or PNG format.
To know where to put your custom textures, set the options `trace_loaders` and `show_missing_textures` to `true` and look at the content of FFNx.log
when the game is running.

It is also possible to dump textures on runtime in PNG format by setting the option `save_textures` to true.

By default, FFNx looks for textures relatively to the `./mods/Textures` directory, this path can be changed via the option `mod_path`.

## Textures added by a mod's DLL

A texture that a mod's DLL gives the game from its own memory has no file name, so it can't be replaced. The DLL can give it one with this FFNx export:

```c
bool __stdcall nxRegisterTexture(const void *data, uint32_t size, const char *name);
```

- `data`, `size`: the texture data as the game reads it. It must stay in memory while the game uses it.
- `name`: the texture name, a path without extension, for example `mymod/new_cards`. FFNx then loads `{mod_path}/mymod/new_cards_00.dds` (or `.png`) like any game texture.
- Returns `false` when there is no data or the name is empty or too long. Registering the same data again replaces its name.

Textures the game already names (from a file) keep their name. The DLL finds the function with `GetProcAddress` on the FFNx module (`FFNx.dll`, or `AF3DN.P` when FFNx is installed as the game's graphics driver). An older FFNx without it has no external texture for that data.

In FF8, a texture uploaded to the VRAM must be registered as a whole TIM (header, palette, image), see [FF8 external textures](../ff8/mods/external_textures.md#textures-added-by-a-mods-dll).

## Texture aliases

A texture can be replaced by another texture without copying its image: next to where its image would go, put a text file with the same name and the `.alias` extension, holding the name of the texture to use.

```
mods/Textures/field/model/second_chr/p011-0_00.alias
```

```
mymod/caraway_red_00
```

- The target is a path relative to the same texture folder, without extension. Its image is searched with the extensions of `mod_ext`.
- In FF8 Remastered, the target can also be a texture of `main.zzz` (`textures/...`), even when no file of that name exists in the texture folder. For example, `mods/Textures/textures/field.fs/field_hd_new/p011_0.alias` holding `textures/field.fs/field_hd_new/p011_0_jp` shows the Japanese texture of General Caraway.
- An alias is used only where an image of the same name would be used, and only when there is no image: same folders, same language subfolder, same palette suffix and same lookup order. An alias of a `main.zzz` texture therefore applies only to FF8 Remastered.
- An alias that points to another alias is ignored.

## FF8

[List of external textures](../ff8/mods/external_textures.md)

### Lookup order

For each texture, FFNx stops at the first image found:

1. **External overrides of `main.zzz` textures** (FF8 Remastered only), e.g. `mods/Textures/textures/battle.fs/hd_new/c0m007_0.dds`
2. **Classic external textures** (all editions), e.g. `mods/Textures/battle/C0M007.DAT-0_00.dds`
3. **The original `main.zzz` texture** (FF8 Remastered only)
4. **The texture loaded by the game engine**

Steps 1 and 3 apply only to textures that exist in `main.zzz`. Not every texture has a Remastered version; for example, many battle models have no entry in `main.zzz`. Such textures use only steps 2 and 4.

For textures that use multiple images or palettes, such as battle models, the source is chosen once for the whole texture:

- If any `main.zzz` override exists, the Remastered images and layout are used. Images that are not overridden come from `main.zzz`.
- Otherwise, if any classic external texture exists, only classic textures are used, with the classic layout. This lets a mod ship a modified model together with its classic textures without mixing in Remastered images.
- Otherwise, the original `main.zzz` images are used.

Within each step, formats are tried in the order configured by `mod_ext`. In step 1, `override_mod_path` is checked before `mod_path`. In step 2, the language subfolder (for example `eng/`) is tried before the root folder.

### FF8 Remastered textures

To replace a texture that FF8 Remastered loads from `main.zzz`, keep its full archive path, including the leading `textures` directory, under `mod_path`. Change the extension when using DDS.
This applies to any texture in the archive:

| `main.zzz` texture | External override |
| --- | --- |
| `textures/battle.fs/hd_new/<model>_<n>.png` | `mods/Textures/textures/battle.fs/hd_new/<model>_<n>.dds` |
| `textures/field.fs/field_hd_new/<model>_<n>.png` | `mods/Textures/textures/field.fs/field_hd_new/<model>_<n>.dds` |
| `textures/field.fs/field_hd/<model>_<n>.png` | `mods/Textures/textures/field.fs/field_hd/<model>_<n>.dds` |
| `textures/hires/<name>.tex/<n>.png` | `mods/Textures/textures/hires/<name>.tex/<n>.dds` |
| `textures/hires/<name>.tex/<lang>/<n>.png` | `mods/Textures/textures/hires/<name>.tex/<lang>/<n>.dds` |
| `textures/icon.tex/<lang>/<n>.png` | `mods/Textures/textures/icon.tex/<lang>/<n>.dds` |
| `textures/cards/<name>.png` | `mods/Textures/textures/cards/<name>.dds` |
| `textures/<folder>/<name>.png` | `mods/Textures/textures/<folder>/<name>.dds` |

Keep the Remastered texture's atlas layout and proportions, including any padding or multiple images on the same sheet.
If an override exists but cannot be decoded, the original archive PNG is used.
Remastered HD textures must be enabled for the relevant category.

Enable `trace_loaders` and `show_missing_textures` to log each candidate path:

- Missing step 1 and 2 candidates are logged as `Texture does not exist, skipping: ...`.
- When step 3 is reached, the `main.zzz` override candidates are checked again and logged as `Could not load external texture: ...`.
- `Zzz::lookup ... not found in main.zzz` means the archive has no Remastered version of that texture.
