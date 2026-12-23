## Shows the test what the mod's story.json has done, and puts whom it talks to before the player
extends ZeptarModBehavior

var _said := ""


func on_creature_spawned(creature: ZeptarCreature) -> void:
	if creature.place == 48:
		await game.wait(1.0)
		creature.position = player.position + Vector3(0, 0, -1.5).rotated(Vector3.UP, deg_to_rad(player.heading))
		game.log("test: she stands %s, the player %s" % [creature.position, player.position])


func on_frame(_seconds: float) -> void:
	var now := JSON.stringify(save.get("story", {}), "", true)
	if now != _said:
		_said = now
		game.log("test: %s, %d cunes, %d herbs" % [now, game.count_of(266), game.count_of(284)])
