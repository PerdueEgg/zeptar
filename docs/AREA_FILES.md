# Area files

What `port/area_file` reads and writes. All are members of `\ST\COM\FDAT.T`.

| Member | Holds |
| --- | --- |
| area * 10 + 1 | 512 map blocks of 12 bytes, then what can be seen from each |
| area * 10 + 3 | six parts, each a u32 length and its bytes: creature types, creatures, object types of its own, objects, items, placements |
| area * 10 + 4 | the model the blocks' parts are drawn from |
| area * 10 + 5 | the model the player walks on ([AUTOMAP.md](AUTOMAP.md)) |
| area * 10 + 6 | its textures |
| 480 | the shared lists: part 0 the object types, part 7 the item types |

The lists' places and fields are one table, `kLists` in `area_file.cpp`. The mods' changes and the editor's export both
go by it: a field added there can be changed by mods and is shown in the editor.

**Which block a thing belongs to.** Objects and items name the block they are seen with, creatures the block their place is
counted from. A thing keeps its block while it is within it (2048 units from its middle, borders included); otherwise it
gets the block there whose floor is nearest below. Checked with `st_area_disc`: 12108 things in 36 areas are found where
they stand, and moving each to its own place changes nothing.
