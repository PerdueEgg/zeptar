# Mods

A mod is a folder in `mods` in the data folder (beside `settings.ini`; `--mods DIR` names another folder, `--mods none`
turns mods off). It changes the game as it starts; the disc image itself is never written to.

```
mods/
  maid/
    mod.json
    files/CHR1/M17.T/0005.delta
    files/CHR1/M17.T/0006.bin
```

Folders whose name starts with `.` or `_` are passed over.

## mod.json

| Key | Meaning |
| --- | --- |
| `game` | `"zeptar"`, always. A mod that says another game, or none, is left out |
| `name`, `version`, `author`, `description` | shown to the player |
| `needs` | folder names of mods that must be on too; they are applied first |
| `after` | folder names of mods applied first when they are on |

Mods are applied in the order of their folder names, except where `needs` and `after` say otherwise. When two mods
change the same file, the one applied later is used, and the log says so.

A mod is on until the player turns it off. One with code in it is off until the player turns it on. The choices are kept in
`mods.json` in the data folder and take effect at the next start.

## Files

Most of the game's data is in archives on the disc (`\ST\CHR1\M17.T`), each a list of numbered members.
`files/CHR1/M17.T/0005.bin` replaces member 5. The number after the last member adds one. The checksum the game expects at
the end of a member is worked out when the mod is applied.

A `.bin` is the whole member. **A member made by editing the game's own still has the game's data in it, so share it as a
`.delta`**, which holds only the differences and takes the rest from the player's disc:

```
zeptar --disc DISC --mod-changes CHR1/M17.T:5:model.bin:0005.delta
```

A `.delta` works only on the disc it was made from. It always applies to the disc's own member, not to another mod's.

## Saves

Saves and quick saves work whatever mods are on. The exact state beside a quick save holds data the game had already read,
so it loads only with the same mod files; otherwise F4 loads the quick save.
