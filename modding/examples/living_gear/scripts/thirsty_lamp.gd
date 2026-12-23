## A light as long as it is worn and there is magic to burn: one point every two seconds
extends ZeptarItemBehavior

const DRINKS_EVERY := 2.0
const BURNS_FOR := 60.0

var _since := 0.0


func on_put_on() -> void:
	_since = DRINKS_EVERY


func on_taken_off() -> void:
	player.cure(ZeptarPlayer.Ailment.TORCH)


func on_frame(seconds: float) -> void:
	_since += seconds
	if not is_worn or _since < DRINKS_EVERY:
		return
	_since = 0.0
	if player.mp == 0:
		player.cure(ZeptarPlayer.Ailment.TORCH)
		return
	player.mp -= 1
	player.afflict(ZeptarPlayer.Ailment.TORCH, BURNS_FOR)
