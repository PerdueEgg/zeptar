extends ZeptarModBehavior


func on_area_entered(area: int) -> void:
	if area == 17:
		await game.wait(1.0)
		game.spawn(5)
