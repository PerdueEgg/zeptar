extends ZeptarItemBehavior


func on_hit(hit: ZeptarHit) -> void:
	player.heal(maxi(hit.damage / 10, 1))
