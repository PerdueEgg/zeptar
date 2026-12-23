## Whoever takes it in hand does not get rid of it before it has killed three. How many it has had is in the save.
extends ZeptarItemBehavior

const WANTS := 3


func on_put_on() -> void:
	if not save.has("lives"):
		save.lives = player.kills + WANTS


func on_taken_off() -> void:
	if player.kills >= save.lives:
		save.erase("lives")
	elif player.equip(item, ZeptarPlayer.Slot.RIGHT_HAND): # (it does not when it broke)
		game.notice("Grudge wants %d more" % (save.lives - player.kills))
