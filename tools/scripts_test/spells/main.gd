extends ZeptarModBehavior

var _before := -1


func on_area_entered(area: int) -> void:
	if area == 17:
		await game.wait(1.0)
		game.spawn(5) # (an OBLID, for the magic to hit)


func on_magic_cast(cast: ZeptarCast) -> void:
	game.log("test: the mod saw %d cast for %d" % [cast.magic, cast.cost])
	_before = player.mp
	var ahead := Vector3.FORWARD.rotated(Vector3.UP, deg_to_rad(player.heading))
	for creature in game.creatures():
		if creature.place == 5:
			creature.position = player.position + ahead * 2.0


func on_frame(_seconds: float) -> void:
	if _before >= 0:
		game.log("test: %d taken" % (_before - player.mp))
		_before = -1
