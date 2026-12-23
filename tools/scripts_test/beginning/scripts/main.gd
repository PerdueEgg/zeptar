## What the mod's new_game.json gives the player
extends ZeptarModBehavior


func on_area_entered(area: int) -> void:
	const Slot := ZeptarPlayer.Slot
	var worn := [Slot.RIGHT_HAND, Slot.RIGHT_RESERVE, Slot.RIGHT_RING, Slot.LEFT_RING].map(func(slot: int) -> String:
			var item := player.equipped(slot)
			return game.item_key(item) if game.item_key(item) != "" else str(item))
	game.log("test: in %s at %.1v heading %.0f" % [game.area_key(area), player.position, player.heading])
	game.log("test: wears %s, magic %s, %d herbs, %d cunes, %d swords, %d blades" % [", ".join(worn), game.magic_key(player.right_magic),
			game.count_of("beginning/herb"), game.count_of(266), game.count_of(0), game.count_of("beginning/blade")])
	game.log("test: soul %d, flags %s %s %s, full %s" % [player.attribute(ZeptarPlayer.Attribute.SOUL), game.flag(3), game.flag(31), game.flag(4),
			player.hp == player.max_hp and player.mp == player.max_mp])
