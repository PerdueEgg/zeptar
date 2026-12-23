## Objects and items of the mod's own, more than the disc's lists hold: a gate is opened, an object and an item taken away,
## and they are so when the area is entered again and in saves
extends ZeptarModBehavior


func on_area_entered(area: int) -> void:
	if area != 17:
		return
	await game.wait(2.5)
	var gate := game.object("places/gate")
	var stone := game.object("places/stone")
	var names := game.ground_items().map(func(one: ZeptarGroundItem) -> String: return one.id)
	game.log("test: gate %s locked %s state %d, stone %s, coin %s, %d of ours lie there, none here %s" % [gate.id, gate.locked,
			gate.state, stone.here, names.has("places/coin"), names.count("") * -1 + names.size(), game.object("places/none").here])
	if not stone.here:
		return
	game.log("test: opened %s" % gate.open())
	stone.remove()
	for one in game.ground_items():
		if one.id == "places/coin":
			one.remove()
			game.log("test: coin there still %s, stone %s" % [one.here, stone.here])
