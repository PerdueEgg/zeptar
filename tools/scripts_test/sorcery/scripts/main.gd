extends ZeptarModBehavior


func on_area_entered(area: int) -> void:
	if area == 17:
		await game.wait(1.0)
		_report()


func on_magic_cast(cast: ZeptarCast) -> void:
	game.log("test: cast %s, is in hand %s" % [game.magic_key(cast.magic), cast.magic == player.right_magic])
	var ahead := Vector3.FORWARD.rotated(Vector3.UP, deg_to_rad(player.heading))
	for creature in game.creatures():
		if creature.place == 5:
			creature.position = player.position + ahead * 2.0


func _report() -> void:
	game.log("test: right %s, left %s, frost is %s" % [game.magic_key(player.right_magic), game.magic_key(player.left_magic),
			game.magic_key(game.magic_number("sorcery/frost"))])
