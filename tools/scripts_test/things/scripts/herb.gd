extends ZeptarItemBehavior


func on_use(use: ZeptarUse) -> void:
	game.log("test: the herb is used, used up %s, %d left" % [use.used_up, game.count_of(item) - 1])
