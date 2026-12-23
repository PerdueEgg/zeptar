## tools/scripts_test/run.py, part "shots": the first shot is turned back, made larger and split; what becomes of it and of the new one
extends ZeptarMagicBehavior

const SPEED := 4.0

var _is_done := false
var _flights := 0


func on_shot(shot: ZeptarShot) -> void:
	if _is_done:
		return
	_is_done = true
	var ahead := shot.velocity
	var from := shot.position
	game.log("test: shot of %d, ahead %.1f m/s, up to %.1f s, size %.2f" % [shot.magic, ahead.length(), shot.seconds_left, shot.size])
	shot.velocity = ahead.normalized() * SPEED
	shot.size *= 2.0
	var size := shot.size
	var other := shot.split(ahead.normalized().rotated(Vector3.UP, PI / 2.0) * SPEED)
	game.log("test: split %s, moving %.1f" % [other != null and other.is_flying(), other.velocity.length()])
	shot.seconds_left = 0.6
	other.seconds_left = 0.4
	await game.wait(0.3)
	var way := shot.position - from
	var its_way := other.position - from
	game.log("test: went %.2f and %.2f, %d degrees apart, size %.2f times" % [way.length(), its_way.length(),
		roundi(rad_to_deg(way.angle_to(its_way))), shot.size / size])
	other.end()
	game.log("test: ended %s, the first flies %s" % [not other.is_flying(), shot.is_flying()])
	await game.wait(0.6)
	game.log("test: faded %s, told of its flight %s" % [not shot.is_flying(), _flights > 12])


func on_flight(_shot: ZeptarShot, _seconds: float) -> void:
	_flights += 1
