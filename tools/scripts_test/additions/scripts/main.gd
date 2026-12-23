## A new item and a creature of another area's, by the mod's lists alone
extends ZeptarModBehavior


func on_area_entered(area: int) -> void:
	game.log("test: area %s" % game.area_name(area))
	if area == 17:
		game.give(70)
		game.log("test: have %d %s" % [game.count_of(70), game.item_name(70)])
