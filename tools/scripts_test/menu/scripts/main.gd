## tools/scripts_test/run.py, part "menu": the buttons a menu of the mod's own is told, and that no time of the game goes by in it. (The frame it was opened in
## is told after the key: one.)
extends ZeptarModBehavior

var _frames := 0


func on_frame(_seconds: float) -> void:
	_frames += 1


func on_key_pressed(_key: String) -> void:
	_menu()
	game.log("test: a second menu gets '%s'" % await game.next_button()) # (at once: the first one waits)


func _menu() -> void:
	var before := _frames
	var pressed := PackedStringArray()
	while pressed.is_empty() or pressed[-1] not in ["accept", "back", ""]:
		pressed.append(await game.next_button())
	game.log("test: pressed %s, frames %d" % [" ".join(pressed), _frames - before])
	await game.wait(0.5)
	game.log("test: goes on %s" % (_frames - before > 5))
