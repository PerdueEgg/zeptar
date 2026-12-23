extends ZeptarCreatureBehavior


func on_spawn() -> void:
	game.log("test: %s comes as %s with %d" % [creature.id, creature.name, creature.max_hp])
