## An object moved, turned, resized and hidden, and moved over some time; held magic shown where the script says
extends ZeptarModBehavior


func on_area_entered(area: int) -> void:
	if area != 17:
		return
	await game.wait(2.5)
	var stone := game.object("moving/stone")
	var from := stone.position
	stone.rotation_degrees = Vector3(10, 90, -20)
	stone.scale = Vector3(0.5, 2, 1)
	game.log("test: turned %s, scaled %s, shown %s" % [stone.rotation_degrees.round(), stone.scale.snappedf(0.01), stone.shown])
	stone.shown = false
	var hidden := stone.shown
	stone.shown = true
	game.log("test: hidden %s, shown %s" % [not hidden, stone.shown])
	stone.move_to(from + Vector3(9, 9, 9), 60.0)
	await stone.move_to(from + Vector3(1, 2, 0), 1.0, Vector3(0, 180, 0))
	game.log("test: went %s, turned %.0f" % [(stone.position - from).snappedf(0.01), absf(stone.rotation_degrees.y)])
	stone.position = from + Vector3(0, 0, 20000)
	stone.scale = Vector3.ZERO
	game.log("test: went %s, scaled %s" % [(stone.position - from).snappedf(0.01), stone.scale.snappedf(0.01)])


func on_magic_shot(_shot: ZeptarShot) -> void:
	game.log("test: a shot is told of")
	var before := {}
	for one in game.creatures():
		before[one.handle] = one.hp
	var at := player.position + Vector3.UP * 1.5
	game.log("test: shown %s, one not in hand %s, one with no direction %s" % [game.show_magic(0, at, Vector3(0, 1, 0)), game.show_magic(3, at),
			game.show_magic(0, at, Vector3.ZERO)])
	for one in game.creatures(): # (through each of them)
		game.show_magic(0, one.position + Vector3(1, 1, 0), Vector3.LEFT)
	await game.wait(2.0)
	game.log("test: %d creatures, hurt %d, the player %d" % [before.size(),
			game.creatures().filter(func(one: ZeptarCreature) -> bool: return one.hp < before.get(one.handle, 0)).size(), player.max_hp - player.hp])
