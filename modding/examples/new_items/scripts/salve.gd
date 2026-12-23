extends ZeptarItemBehavior

const HEALS := 120


# What the disc's potion does happens too: this is on top of it
func on_use(_use: ZeptarUse) -> void:
	player.heal(HEALS)
	game.notice("The salve warms your hands")
