extends ZeptarMagicBehavior


func on_hit(hit: ZeptarHit) -> void:
	var lost := 1.0 - float(player.hp) / maxf(player.max_hp, 1.0)
	hit.damage += int(hit.damage * lost)
