# Voice Acting

FFNx can play external voice files for field dialogue, world dialogue, menu dialogue, battle dialogue, and battle actions.
Voice files are searched in the directory configured by `external_voice_path` in `FFNx.toml`; the default is `voice`.
The supported extension is configured by `external_voice_ext`; the default is `ogg`.
Place audio files in subdirectories as described below, without adding the extension to the filename.

Enable `trace_voice = true` or `trace_battle_text = true` in `FFNx.toml` to record requested voice names in the log.
`trace_battle_text` is especially useful for discovering character IDs, command IDs, action IDs, and enemy IDs while the game is running.

## Field and World Dialogue

Field dialogue uses the field name from the game as the first path component:

```text
<external_voice_path>/<field name>/w<window>_<dialog>_<page>.ogg
<external_voice_path>/<field name>/<dialog>_<page>.ogg
```

For the final page, FFNx also tries the non-paged forms:

```text
<external_voice_path>/<field name>/w<window>_<dialog>.ogg
<external_voice_path>/<field name>/<dialog>.ogg
```

The page suffix is lowercase: `a`, `b`, `c`, and onward. The first page can therefore be:

```text
voice/md1stin-6/w0_0004a.ogg
voice/md1stin-6/0004a.ogg
```

World-map dialogue uses `_world`:

```text
voice/_world/w<window>_<dialog><page>.ogg
voice/_world/<dialog><page>.ogg
```

Field and world options can use the same dialogue lookup system. For more specific option pages, FFNx tries these forms after the normal dialogue lookup:

```text
voice/<field name>/<dialog>_<option count>.ogg
voice/_world/<dialog>_<option count>.ogg
```

FF8 battle dialogue also uses tokenized displayed text:

```text
voice/_battle/<actor>/<tokenized text>.ogg
```

## Battle Actions

### FF7

Party-member command and action lines use numeric actor and command IDs:

```text
voice/_battle/char_<character hex>/cmd_<command hex>_<action hex>.ogg
voice/_battle/char_<character hex>/cmd_<command hex>.ogg
```

For example:

```text
voice/_battle/char_00/cmd_02_0001.ogg
```

Enemy battle lines use the formation or enemy ID:

```text
voice/_battle/enemy_<enemy hex>/cmd_<command hex>_<action hex>.ogg
voice/_battle/enemy_<enemy hex>/cmd_<command hex>.ogg
```

Enemy dialogue is:

```text
voice/_battle/enemy_<enemy hex>/<tokenized text>.ogg
```

FF7 command dialogue can also use action-state suffixes for commands such as Steal, Mug, and Manipulate.
The exact suffix is derived from the action text and follows the existing `_battle/<actor>/cmd_<command hex>_<state>` pattern.

### FF8

FF8 first tries stable numeric character paths:

```text
voice/_battle/char_<character hex>/cmd_<command hex>_<action hex>.ogg
voice/_battle/char_<character hex>/cmd_<command hex>.ogg
```

The character ID is the internal FF8 character ID, not the character name.
It avoids breaking a voice pack when a character is renamed. Use `trace_battle_text = true` to find the IDs used by a battle.

FF8 then falls back to named paths:

```text
voice/_battle/<actor name>/cmd_<command name>_<action hex>.ogg
voice/_battle/<actor name>/cmd_<command name>.ogg
voice/_battle/<actor name>/cmd_<command hex>_<action hex>.ogg
voice/_battle/<actor name>/cmd_<command hex>.ogg
```

Command names and actor names are FFNx tokenized text names, so spaces and special characters are converted consistently with the tokenization used by the game.

FF8 action or command text pages use:

```text
voice/_battle/<actor>/cmd_<command hex>_<page>.ogg
voice/_battle/<actor>/cmd_<command hex>.ogg
```

Named-command pages follow the same pattern:

```text
voice/_battle/<actor>/cmd_<command name>_<page>.ogg
```

Enemy actors use:

```text
voice/_battle/enemy_<enemy hex>/cmd_<command hex>_<action hex>.ogg
voice/_battle/enemy_<enemy hex>/cmd_<command hex>.ogg
```

If needed, FF8 also supports an enemy's named command fallback.

### Battle Moments

FF8 character moment lines use numeric character IDs:

```text
voice/_battle/char_<character hex>/intro.ogg
voice/_battle/char_<character hex>/victory.ogg
voice/_battle/char_<character hex>/kill.ogg
```

Only create the moments you want to voice; missing files are ignored.
KO support is not yet documented as a hook until a reliable engine transition is available for every supported FF8 edition.

## Variations

Numbered variations are discovered automatically for voice names:

```text
voice/_battle/char_00/cmd_02_0001.ogg
voice/_battle/char_00/cmd_02_0001_1.ogg
voice/_battle/char_00/cmd_02_0001_2.ogg
```

FFNx chooses among the exact base name and variations `_1` through `_99`.
When multiple variations exist, FFNx will not immediately repeat the last selected variation.
The base name and numbered variations share the same no-repeat state.

Configured variations offer more control. Add an entry in `voice/config.toml` using the same slash-stripped key format used by other voice TOML entries:

```toml
[_battle-char_00-cmd_02_0001]
shuffle = [
  "_battle/char_00/cmd_02_0001",
  "_battle/char_00/cmd_02_0001_alt",
]
```

Configured shuffle entries are also prevented from repeating immediately.
Do not use `shuffle` together with `sequential` for the same entry.
Use `sequential` when variations must always play in a fixed order.

## Configuration

The external voice layer supports these settings in `FFNx.toml`:

| Setting | Purpose |
| --- | --- |
| `external_voice_path` | Directory containing the voice files; default `voice` |
| `external_voice_ext` | Voice extension or ordered extension list; default `ogg` |
| `external_voice_volume` | Voice volume; `-1` uses the edition/default behavior |
| `enable_voice_music_fade` | Fade music while external voice plays |
| `external_voice_music_fade_volume` | Music volume during voice playback |
| `enable_voice_auto_text` | Close a dialogue box when voice playback finishes |

The optional `voice/config.toml` file uses the same TOML keys and game-moment subnodes as the audio engine.
Set `volume`, `shuffle`, or `sequential` for a track when a global fallback or fixed order is useful.
See `FFNx.voice.toml` in the FFNx release for a complete template.
