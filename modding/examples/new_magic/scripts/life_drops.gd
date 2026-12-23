extends ZeptarMagicBehavior

const GIVES := 3


func on_hit(_hit: ZeptarHit) -> void:
	player.heal(GIVES)
