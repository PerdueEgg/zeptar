## Areas of the mod's own by name: there, to another and back, with an item taken and a creature killed in between
extends ZeptarModBehavior

var _been_there := false


func on_area_entered(area: int) -> void:
	await game.wait(2.0)
	var coins := game.ground_items().filter(func(one: ZeptarGroundItem) -> bool: return one.id == "areas/coin")
	var guards := game.creatures().filter(func(one: ZeptarCreature) -> bool: return one.id == "areas/guard")
	var guard := "none" if guards.is_empty() else "%s %s" % [guards[0].name, guards[0].type_key == "areas/maid"]
	game.log("test: in %s, %s, number right %s, %d coins, guard %s, at %s" % [game.area_key(area), game.area_name(area),
			game.area_number(game.area_key(area)) == area, coins.size(), guard, player.position.snapped(Vector3.ONE)])
	match game.area_key(area):
		"areas/first" when not coins.is_empty():
			coins[0].remove()
			guards[0].kill()
			await game.wait(1.0)
			game.enter("areas/second")
		"areas/second":
			game.warp("areas/first", Vector3(316.72, -262.144, -256.9), 100.0)
		"" when area == 17 and not _been_there:
			_been_there = true
			game.enter("areas/first")
