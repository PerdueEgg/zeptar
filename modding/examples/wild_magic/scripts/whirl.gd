## It goes round the line it was cast along, and grows
extends ZeptarMagicBehavior

const AHEAD := 5.0
const ROUND := 6.0
const TURNS := 1.5 # a second
const GROWS := 0.8 # a second

var _ahead := {} # shot's handle -> [the direction it was cast in, the angle it is at]


func on_shot(shot: ZeptarShot) -> void:
	_ahead[shot.handle] = [shot.velocity.normalized(), 0.0]
	shot.seconds_left = 4.0


func on_flight(shot: ZeptarShot, seconds: float) -> void:
	var kept: Array = _ahead.get(shot.handle, [])
	if kept.is_empty():
		return
	kept[1] += TAU * TURNS * seconds
	var ahead: Vector3 = kept[0]
	shot.velocity = ahead * AHEAD + ahead.cross(Vector3.UP).normalized().rotated(ahead, kept[1]) * ROUND
	shot.size += GROWS * seconds


func on_frame(_seconds: float) -> void:
	for handle: int in _ahead.keys():
		var shot := ZeptarShot.new(handle, magic)
		if not shot.is_flying():
			_ahead.erase(handle)
