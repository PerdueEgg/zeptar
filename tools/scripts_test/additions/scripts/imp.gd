extends ZeptarCreatureBehavior


func on_spawn() -> void:
	game.log("test: %s came, hp %d" % [creature.name, creature.hp])


func on_choose() -> void:
	game.log("test: the imp can do %s" % [creature.actions()])
