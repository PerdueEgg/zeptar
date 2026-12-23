## tools/scripts_test/run.py, part "called": a creature brought to a place, killed there and brought again; magic let go for nothing
extends ZeptarModBehavior

const OBLID := 5
const RING := 196
const BLAZE := 1

var _came := 0


func on_area_entered(area: int) -> void:
	if area != 17:
		return
	await game.wait(1.0)
	await _launch()
	var there := player.position + player.forward() * 3.0
	game.log("test: nowhere %s" % game.spawn(OBLID, Vector3(-500.0, 0.0, 0.0)))
	game.log("test: called %s, again %s" % [game.spawn(OBLID, there), game.spawn(OBLID, there)])
	await game.wait(1.5)
	for one: ZeptarCreature in game.creatures():
		if one.place == OBLID:
			game.log("test: it is %.1f m from there" % one.position.distance_to(there))
			one.kill()
	await game.wait(5.0)
	game.log("test: called back %s" % game.spawn(OBLID, there))
	await game.wait(0.5)
	game.log("test: came %d times" % _came)


func on_creature_spawned(creature: ZeptarCreature) -> void:
	if creature.place == OBLID:
		_came += 1


func on_magic_cast(_cast: ZeptarCast) -> void:
	game.log("test: a cast is told")


func on_magic_shot(shot: ZeptarShot) -> void:
	game.log("test: a shot of %d" % shot.magic)


func _launch() -> void:
	player.take_off(ZeptarPlayer.Slot.RIGHT_RING)
	var without := player.launch()
	game.give(RING)
	player.equip(RING, ZeptarPlayer.Slot.RIGHT_RING)
	player.hold_magic(BLAZE)
	await game.wait(0.5) # (it is loaded)
	player.mp = 0
	game.log("test: launched without %s, with %s, at once again %s, mp %d" % [without, player.launch(), player.launch(), player.mp])
