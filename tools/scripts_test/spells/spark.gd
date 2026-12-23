extends ZeptarMagicBehavior


func on_cast(cast: ZeptarCast) -> void:
	game.log("test: %s costs %d" % [game.magic_name(magic), cast.cost])
	cast.cost = 2


func on_hit(hit: ZeptarHit) -> void:
	game.log("test: %d hits %s, by magic %s" % [hit.magic, hit.creature.name, hit.by_magic])
