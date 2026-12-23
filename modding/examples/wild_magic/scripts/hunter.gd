## It turns to the nearest creature in front of it, a little every frame
extends ZeptarMagicBehavior

const SPEED := 9.0
const TURNS := 3.0 # radians a second
const SEES := 14.0
const MIDDLE := Vector3.UP * 0.8 # of a creature, over where it stands


func on_shot(shot: ZeptarShot) -> void:
	shot.velocity = shot.velocity.normalized() * SPEED
	shot.seconds_left = 5.0


func on_flight(shot: ZeptarShot, seconds: float) -> void:
	var way := shot.velocity.normalized()
	var nearest := way * SEES
	for creature in game.creatures():
		var to := creature.position + MIDDLE - shot.position
		if creature.alive and to.length() < nearest.length() and to.dot(way) > 0.0:
			nearest = to
	var angle := way.angle_to(nearest)
	if angle > 0.01:
		shot.velocity = way.slerp(nearest.normalized(), minf(TURNS * seconds / angle, 1.0)) * SPEED
