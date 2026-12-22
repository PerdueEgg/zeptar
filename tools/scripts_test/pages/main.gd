extends ZeptarModBehavior


func on_loaded() -> void:
	show_text("count", "3 left")
	_talk()
	game.log("test: asked, and the script goes on")


func _talk() -> void:
	var taken: int = await game.choose("The Smith", "The fire is low, and the smith does not look up.\n\n\"What will it be?\" <he> asks & waits.",
			["A sword", "A shield", "Nothing"])
	game.log("test: took %d" % taken)
	taken = await game.choose("A Sign", "\n".join(range(40).map(func(line: int) -> String: return "Line %d" % line)))
	game.log("test: read %d" % taken)
