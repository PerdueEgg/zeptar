## tools/scripts_test/run.py, "titled": the game ends a second after it begins, and the title comes back
extends ZeptarModBehavior


func on_loaded() -> void:
	await game.wait(1.0)
	game.log("test: the end")
	game.play_ending()
