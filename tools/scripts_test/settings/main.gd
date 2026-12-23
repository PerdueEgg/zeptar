extends ZeptarModBehavior

var _held := 0


func on_loaded() -> void:
	game.log("test: loud %d, size %d, speed %d" % [setting("loud"), setting("size"), setting("speed")])
	set_setting("speed", 100)
	game.log("test: speed now %d; open is %s, shut is %s" % [setting("speed"), key_bound("open"), key_bound("shut")])


func on_key_pressed(key: String) -> void:
	game.log("test: pressed %s, held %s" % [key, key_held(key)])


func on_frame(_seconds: float) -> void:
	if key_held("open"):
		_held += 1
	elif _held > 0:
		game.log("test: let go")
		_held = 0
