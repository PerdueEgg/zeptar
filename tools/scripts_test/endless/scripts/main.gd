extends ZeptarModBehavior

var _frames := 0


func on_frame(_seconds: float) -> void:
	_frames += 1
	if _frames == 10:
		game.log("test: the endless loop begins")
		while true:
			pass
	if _frames == 11:
		game.log("test: and the game went on")
