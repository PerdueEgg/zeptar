## It slows down, and is six that fly apart
extends ZeptarMagicBehavior

const RIPENS := 0.5 # seconds
const PETALS := 6
const SPEED := 7.0


func on_shot(shot: ZeptarShot) -> void:
	shot.velocity *= 0.5
	await game.wait(RIPENS)
	if not shot.is_flying():
		return
	var ahead := shot.velocity.normalized()
	var aside := ahead.cross(Vector3.UP).normalized()
	for petal in PETALS:
		var out := aside.rotated(ahead, TAU * petal / PETALS)
		var one := shot.split((ahead + out).normalized() * SPEED)
		if one != null:
			one.size = 0.7
			one.seconds_left = 1.5
	shot.end()
