## Creatures of kinds of the mod's own, by name: one is killed, and is so when its area is entered again and in saves
extends ZeptarModBehavior


func on_area_entered(area: int) -> void:
	if area != 17:
		return
	await game.wait(2.5)
	var there := game.creatures().filter(func(one: ZeptarCreature) -> bool: return one.id != "")
	game.log("test: here are %s" % [there.map(func(one: ZeptarCreature) -> String: return "%s (%s, %d)" % [one.id, one.type_key, one.place])])
	game.log("test: met the maid %s, the tall one %s, of the disc's %s" % [game.has_met("creatures/maid"), game.has_met("creatures/tall_maid"),
			range(151).filter(game.has_met)])
	for one: ZeptarCreature in there:
		if one.id == "creatures/guard":
			one.kill()
	game.log("test: friend comes again %s" % game.spawn("creatures/friend"))
