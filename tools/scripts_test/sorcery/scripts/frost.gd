extends ZeptarMagicBehavior


func on_cast(cast: ZeptarCast) -> void:
	game.log("test: %s costs %d" % [game.magic_name(magic), cast.cost])


func on_hit(hit: ZeptarHit) -> void:
	game.log("test: %s hits %s for %d" % [game.magic_key(hit.magic), hit.creature.name, hit.damage])
