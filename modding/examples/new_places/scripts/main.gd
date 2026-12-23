## The gate opens when none of the offerings lies there any more. What was taken and what stands open is kept in saves by
## the game, so nothing has to be written down here.
extends ZeptarModBehavior

const OFFERINGS := "new_places/offering_"


func on_item_picked_up(_item: int) -> void:
	if game.area() != 0:
		return
	await game.wait(0.1) # (it still lies there while it is being picked up)
	var left := game.ground_items().filter(func(one: ZeptarGroundItem) -> bool: return one.id.begins_with(OFFERINGS)).size()
	var gate := game.object("new_places/gate")
	if left == 0 and gate.locked:
		gate.open()
		game.notice("Somewhere near, a gate opens")
