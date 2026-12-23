## What the player kills rises once more, a few seconds later and behind them. After that it stays dead, until the area is entered again.
extends ZeptarModBehavior

const SECONDS := 5.0
const METRES := 3.0

var _risen := {} # by place in the area's list, those that had their second life


func on_area_entered(_area: int) -> void:
	_risen.clear()


func on_creature_killed(creature: ZeptarCreature) -> void:
	var place := creature.place
	var area := game.area()
	if _risen.has(place):
		return
	_risen[place] = true
	await game.wait(SECONDS)
	if game.area() == area and game.spawn(place, player.position - player.forward() * METRES):
		game.notice("Something stirs behind you")
