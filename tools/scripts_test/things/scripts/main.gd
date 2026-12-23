## Items of the mod's own, by name: given, worn, used, dropped, and there again when the save is loaded
extends ZeptarModBehavior


func on_loaded() -> void:
	game.log("test: has %d of %s, wears %s, item %d is %s" % [game.count_of("things/moon_blade"), game.item_name("things/moon_blade"),
			game.item_key(player.weapon()), game.item_number("things/herb"), game.item_key(game.item_number("things/herb"))])


func on_area_entered(area: int) -> void:
	if area == 17 and not save.has("given"):
		save.given = true
		game.give("things/moon_blade")
		game.give("things/herb", 3)
		game.give("things/band")
		game.log("test: weighs less, band %d, none %d" % [game.count_of("things/band"), game.item_number("things/none")])


func on_item_picked_up(item: int) -> void:
	game.log("test: picked up %s" % game.item_name(item))


func on_creature_killed(creature: ZeptarCreature) -> void:
	creature.drop("things/moon_blade")
