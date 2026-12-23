## tools/scripts_test/run.py, part "moves": how far the player gets by walking, pushed and leaping. The key that walks ahead is held
## all the time.
extends ZeptarModBehavior

const AREA := 17


func on_loaded() -> void:
	game.log("test: pace %.2f" % player.pace)


func on_area_entered(area: int) -> void:
	if area != AREA:
		return
	await game.wait(0.25)
	game.log("test: on the ground %s, looks %s" % [player.on_ground, player.forward().snapped(Vector3.ONE * 0.01)])
	var walked := await _walked(1.0)
	var ran := await _walked(2.0)
	player.pace = 0.0
	await game.wait(0.5)
	game.log("test: walked %.2f, at twice the pace %.2f, ratio %.1f" % [walked, ran, ran / walked])
	var from := player.position
	player.push(player.forward() * -9.0)
	await game.wait(1.0)
	game.log("test: pushed %.2f" % (player.position - from).length())
	await _leap(5.0)
	await _leap(30.0)


func _leap(up: float) -> void:
	var from := player.position
	var highest := 0.0
	var in_air := false
	player.push(Vector3.UP * up)
	for i in 80:
		await game.wait(0.05)
		highest = maxf(highest, player.position.y - from.y)
		in_air = in_air or not player.on_ground
	game.log("test: leapt %.2f, in the air %s, down again %s, moved %.2f" % [highest, in_air, player.on_ground, (player.position - from).length()])


func _walked(pace: float) -> float:
	player.pace = pace
	await game.wait(0.35)
	var from := player.position
	await game.wait(0.35)
	return (player.position - from).length()
