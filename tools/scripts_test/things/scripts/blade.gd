extends ZeptarItemBehavior


func on_hit(hit: ZeptarHit) -> void:
	game.log("test: %s hits %s" % [game.item_name(item), hit.creature.name])
