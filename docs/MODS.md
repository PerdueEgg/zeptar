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

## Areas and shared lists

`maps/017.json` changes what is in area 17: its creatures, objects and items, where they stand and what they are.
`shared.json` changes the lists every area shares. Only what differs is written, so several mods can change one area; where
two change the same field, the later mod's is used.

```json
{"format": 1, "area": 17,
 "changed": {"creatures": {"48": {"position": [312320, 262144, 257600], "facing": 3072}}},
 "removed": {"items": [3]},
 "added": {"creatures": [{"copy_of": 48, "position": [311800, 262144, 255000]}]}}
```

- The lists are `blocks`, `creature_types`, `creatures`, `objects` and `items` in an area, and `object_types` and
  `item_types` in `shared.json`. Their fields are in `port/area_file/area_file.cpp`, named as in the decompiled source.
- `position` is in the game's units: 4096 a cell, y downward, a floor 1600 under the player's eyes. The block a thing
  belongs to is worked out from it. A creature must stand on a part of the map.
- `facing` is in 4096ths of a turn.
- A new one is a copy of one in the same area as the disc has it (which may itself be removed), with the fields given
  changed. There is room for creatures up to number
  55, 240 objects and items up to number 27.
- What cannot be done is left out, with the reason in the log and on the Mods page.

The game has rules of its own that still hold: a creature appears only when the player is over 4096 units from its place,
and an item numbered under 266 can be picked up once in a game.

## Saves

Saves and quick saves work whatever mods are on. The exact state beside a quick save holds data the game had already read,
so it loads only with the same mod files; otherwise F4 loads the quick save.
