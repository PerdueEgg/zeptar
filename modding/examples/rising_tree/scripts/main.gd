## The tree is up while the player is near it. Where it is belongs to the script: when the area is entered again it stands where the map has it.
extends ZeptarModBehavior

const NEAR := 4.0 # metres
const RISE := Vector3(0, 3, 0)
const SECONDS := 2.0

var _down: Vector3
var _is_up := false
var _is_there := false


func on_area_entered(_area: int) -> void:
	_is_there = false
	_is_up = false
	await game.wait(1.0) # (the area is still being filled)
	var tree := game.object("rising_tree/tree")
	if tree.here:
		_down = tree.position
		_is_there = true


func on_frame(_seconds: float) -> void:
	if not _is_there:
		return
	var is_near := player.position.distance_to(_down) < NEAR
	if is_near != _is_up:
		_is_up = is_near
		game.object("rising_tree/tree").move_to(_down + RISE if is_near else _down, SECONDS)
