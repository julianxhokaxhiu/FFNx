# Widescreen configuration

FFNx can extend FF7 field and movie presentation beyond the game's 4:3
frame. Configure it with external TOML files under the configured
`external_widescreen_path`, which defaults to `widescreen`.

```text
widescreen\
  config.toml
  movie_config.toml
  overrides\
    *.toml
```

Widescreen configuration is loaded when FFNx starts. Restart the game after
changing these files.

## Field configuration

Put per-field settings in `widescreen/config.toml`. The section name is the
FF7 field name used internally, for example `hill`:

```toml
[hill]
left = -160
right = 160
top = -152
bottom = 152
mode = 1
```

All keys are optional. FFNx starts with the native field camera range and
applies the values present in the matching field section.

| Key | Type | Purpose |
| --- | --- | --- |
| `left` | integer | Left edge of the configured field camera range. |
| `right` | integer | Right edge of the configured field camera range. |
| `top` | integer | Top edge of the configured field camera range. |
| `bottom` | integer | Bottom edge of the configured field camera range. |
| `h_offset` | integer | Horizontal position adjustment for field objects and clipping. |
| `v_offset` | integer | Vertical position adjustment for field objects and clipping. |
| `reset_vertical_pos` | boolean | Reset vertical positions before applying `v_offset`. |
| `scripted_clip` | boolean | Enable scripted horizontal and vertical clipping. Default: `true`, except in Beginner's Hall (`mds7_w2`), whose demonstrations scroll outside the field. |
| `scripted_vertical_clip` | boolean | Enable vertical clipping for uncropped fields. Defaults to the `enable_uncrop` setting. |
| `mode` | integer | Selects the widescreen mode. |

### Widescreen modes

| Value | Name | Purpose |
| --- | --- | --- |
| `0` | Disabled | Use the native 4:3 presentation. |
| `1` | Extend only | Keep the native aspect behavior while widening available field presentation. |
| `2` | Zoom | Zoom the field around the configured horizontal camera range. |
| `3` | Extend wide | Use an extended-wide presentation when the configured range is wide enough. |
| `4` | Fill | Stretch or fill the widescreen frame. |

If no `mode` is supplied, FFNx derives the initial field mode from the native
camera range.

Use [uncrop](#enabling-uncrop) when more of the vertical field frame should
be visible.

## Drop-in field overrides

Place small fragment files in `widescreen/overrides/`. This lets a mod replace
or add individual field sections without replacing the complete
`widescreen/config.toml`.

For example:

```text
widescreen\
  overrides\
    hill.toml
```

```toml
[hill]
left = -160
right = 160
top = -152
bottom = 152
mode = 1

[hill2]
left = -160
right = 160
top = -152
bottom = 152
mode = 1
```

Override files are parsed after `config.toml` and before each field is applied.
Only keys present in an override replace the previous value:

```toml
[hill]
left = -180
mode = 2
```

This changes `left` and `mode` but retains `right`, `top`, `bottom`, and any
other keys from `config.toml`.

FFNx loads `*.toml` files in the overrides directory in lexicographic filename
order. A later file wins when it supplies the same field key. Invalid fragments
are reported in `FFNx.log` and skipped.

Use descriptive filenames when conflicts matter, for example:

```text
10-base-widescreen.toml
90-hill-fix.toml
```

Subdirectories are not scanned.

## Movie configuration

Put per-movie settings in `widescreen/movie_config.toml`:

```toml
[disctrans]
mode = 1
movie_v_offset = [
  [0, 0],
  [300, 12],
]
```

The section name is the movie filename or identifier passed to FFNx.

| Key | Type | Purpose |
| --- | --- | --- |
| `mode` | integer | Selects the widescreen mode using the same values documented above. |
| `movie_v_offset` | array of `[frame, offset]` pairs | Vertically adjusts zoomed movie presentation between keyframes. |

Movie keyframe frames use the source movie timeline. FFNx interpolates
vertical offsets between consecutive keyframes.

The current implementation of movie configuration does not merge the
`overrides` directory. Movie overrides require `widescreen/movie_config.toml`.

## Custom configuration path

Set `external_widescreen_path` in `FFNx.toml` to use a directory other than
`widescreen`:

```toml
external_widescreen_path = "my-widescreen-config"
```

The primary files remain named `config.toml` and `movie_config.toml`, and field
fragments remain under the `overrides` subdirectory:

```text
my-widescreen-config\
  config.toml
  movie_config.toml
  overrides\
    hill.toml
```

## Enabling uncrop

Widescreen fields can also honor FFNx's uncrop setting:

```toml
enable_uncrop = true
```

Uncrop is independent of field ranges. Use `scripted_vertical_clip` and the
field `top` and `bottom` keys when a field needs scene-specific vertical
behavior.

Test field entries only after entering the field, because the active field
name and native camera range determine the section that is applied.
