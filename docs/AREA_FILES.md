# Area files

What `port/area_file` reads and writes. All are members of `\ST\COM\FDAT.T`.

| Member | Holds |
| --- | --- |
| area * 10 + 1 | 512 map blocks of 12 bytes, then what can be seen from each |
| area * 10 + 3 | six parts, each a u32 length and its bytes: creature types, creatures, object types of its own, objects, items, placements |
| area * 10 + 4 | the model the blocks' parts are drawn from |
| area * 10 + 5 | the model the player walks on ([AUTOMAP.md](AUTOMAP.md)) |
| area * 10 + 6 | its textures (area * 10: its title's), one image after another |
| 480 | the shared lists: part 0 the object types, part 7 the item types |

The lists' places and fields are one table, `kLists` in `area_file.cpp`. The mods' changes and the editor's export both
go by it: a field added there can be changed by mods and is shown in the editor.

**Which block a thing belongs to.** Objects and items name the block they are seen with, creatures the block their place is
counted from. A thing keeps its block while it is within it (2048 units from its middle, borders included); otherwise it
gets the block there whose floor is nearest below. Checked with `st_area_disc`: 12108 things in 36 areas are found where
they stand, and moving each to its own place changes nothing.

**Images.** Each is its rectangle in video memory twice (x, y, width, height as u16), then its rows; FFFF in place of a
rectangle ends them. The game reads the file in runs of 0x8000 bytes: a row that would lie across two runs is cut off and is
there again, whole, at the beginning of the next, and no rectangle lies across two.

**Lists longer than the disc's.** The port reads them as well, and writes them where a mod adds to one (the game: `port/include/
port/area_room.h`, `game/st_area_room.c`). Creatures go on after the disc's 64, up to 256: a part longer than the disc's 4800
bytes has as many as its length says. Kinds of creature go on after the disc's 11264 bytes: a u32 with how many, a record of 192
bytes for each (up to 48), then what they can do, whose places in the records count from the beginning of the disc's 0x2000 bytes
of it, up to 0x10000 in all. Objects go on after the disc's 240, up to 1024: a part longer than the disc's 8400 bytes has as many as its
length says. Items go on after the disc's 32, from number 64 up to 239: 32 to 63 are what is dropped in play, and stay empty (FFFF) here.

## The editor's export

`--area-export AREA:DIR` writes two files from the disc (mods play no part), `--area-export list:DIR` writes `areas.json`,
every area there is. They hold the game's own data: they stay with the person whose disc it is.

- `area.json`: every list with its fields and records.
- `area.glb`: the models, each a node at the origin. 1000 units are a metre; y is up, so the game's (x, y, z) is
  (x, -y, -z) / 1000.

| Node | Is | Number |
| --- | --- | --- |
| `part_N` | a drawn part of the area | a block's `part` |
| `walked_N` | a part the player walks on; its materials are `walked_floor`, `_wall`, `_ceiling`, `_water`, `_hazard` | the same |
| `creature_N` | a creature type | a creature's `type` |
| `object_N` | an object type; none when it has no model | an object's `type` |
| `item_N` | an item's model | an item type's `model` |

A number the disc has no area for (up to 41, or 100 for one with a name) gives an empty area for a mod to fill, with every item and the objects whose
textures are not an area's own.

Creatures, objects and items stand as their first animation begins. A drawn material's name says how it is drawn: `solid`,
`cutout` (with holes), `mixed` (half of what is behind shows), `added` (added to what is behind).
