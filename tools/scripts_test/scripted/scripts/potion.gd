extends ZeptarItemBehavior


func on_use(use: ZeptarUse) -> void:
	game.log("test: potion used, by itself %s" % use.used_up)
	use.used_up = true
