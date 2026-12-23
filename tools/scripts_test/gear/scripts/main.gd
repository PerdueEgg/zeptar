## tools/scripts_test/run.py, part "gear": things put on and taken off by the game's rules, magic in a hand, ailments given and cured
extends ZeptarModBehavior

const SHIELD := 161
const GLOVES := 121
const BOOTS := 141
const TWO_HANDED := 39 # a great sword
const SUIT := 115 # full plate

var _was_given := false


func on_loaded() -> void:
	if save.has("tested"):
		game.log("test: loaded")
		return
	await game.wait(2.0)
	save.tested = true
	_was_given = true
	await _hands()
	_armour()
	_magic()
	await _ailments()
	player.equip("gear/blade", ZeptarPlayer.Slot.RIGHT_HAND)
	player.equip("gear/band")
	player.hold_magic(4, ZeptarPlayer.Hand.LEFT)
	game.log("test: at the end %s, magic %d" % [player.worn().map(_name_of), player.left_magic])


func on_equipped(slot: ZeptarPlayer.Slot, item: int, before: int) -> void:
	if slot == ZeptarPlayer.Slot.LEFT_HAND and _was_given:
		game.log("test: left hand %d for %d" % [item, before])


func _hands() -> void:
	for item: int in [SHIELD, TWO_HANDED]:
		game.give(item)
	game.log("test: not carried %s" % player.equip("gear/blade"))
	game.give("gear/blade")
	game.log("test: on %s, wearing %s" % [player.equip("gear/blade", ZeptarPlayer.Slot.RIGHT_HAND), player.is_wearing("gear/blade")])
	player.equip(SHIELD)
	await game.wait(0.2) # (what is on and off again in one frame is not told)
	var before := player.equipped(ZeptarPlayer.Slot.LEFT_HAND)
	player.equip("gear/blade", ZeptarPlayer.Slot.RIGHT_RESERVE)
	game.log("test: shield %d, moved %s" % [before, player.weapon() == -1 and not player.is_wearing("gear/blade")])
	player.equip(TWO_HANDED, ZeptarPlayer.Slot.RIGHT_HAND)
	game.log("test: two hands, shield %d" % player.equipped(ZeptarPlayer.Slot.LEFT_HAND))


func _armour() -> void:
	for item: int in [SUIT, GLOVES, BOOTS]:
		game.give(item)
	player.equip(GLOVES)
	player.equip(BOOTS)
	player.equip(SUIT)
	var bare := player.equipped(ZeptarPlayer.Slot.GLOVES) == -1 and player.equipped(ZeptarPlayer.Slot.BOOTS) == -1
	player.equip(BOOTS)
	game.log("test: a suit alone %s, then none %s" % [bare, player.equipped(ZeptarPlayer.Slot.ARMOR) == -1])


func _magic() -> void:
	player.take_off(ZeptarPlayer.Slot.LEFT_RING)
	var without := player.hold_magic(4, ZeptarPlayer.Hand.LEFT)
	game.give("gear/band")
	player.equip("gear/band", ZeptarPlayer.Slot.LEFT_RING)
	var with := player.hold_magic(4, ZeptarPlayer.Hand.LEFT)
	game.log("test: magic without a ring %s, with one %s" % [without, with])


func _ailments() -> void:
	var poison := ZeptarPlayer.Ailment.POISON
	var hp := player.hp
	player.afflict(poison, 20.0, 2)
	player.afflict(ZeptarPlayer.Ailment.SLOWNESS, 1.0)
	game.log("test: poison %d for %.0f s, slowness %d, curse %d" % [player.ailment(poison), player.ailment_seconds(poison),
			player.ailment(ZeptarPlayer.Ailment.SLOWNESS), player.ailment(ZeptarPlayer.Ailment.CURSE)])
	await game.wait(2.0)
	game.log("test: it hurt %s, %.0f s left, slowness is over %s" % [player.hp < hp, player.ailment_seconds(poison),
			player.ailment(ZeptarPlayer.Ailment.SLOWNESS) == 0])
	player.cure(poison)
	hp = player.hp
	await game.wait(2.0)
	game.log("test: cured %s, hurts no more %s" % [player.ailment(poison) == 0, player.hp >= hp])


func _name_of(item: int) -> String:
	return game.item_key(item) if game.item_key(item) != "" else str(item)
