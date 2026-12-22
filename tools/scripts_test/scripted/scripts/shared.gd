extends RefCounted


static func say(game: ZeptarGame, text: String) -> void:
	game.log("test: " + text)
