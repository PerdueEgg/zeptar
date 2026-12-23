extends ZeptarItemBehavior


func on_put_on() -> void:
	game.log("test: %s is put on, worn %s" % [game.item_key(item), is_worn])


func on_taken_off() -> void:
	game.log("test: %s is taken off, worn %s" % [game.item_key(item), is_worn])
