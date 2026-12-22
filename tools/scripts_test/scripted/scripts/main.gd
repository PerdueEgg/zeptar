## What the game tells a mod, and what a mod can ask of it: each line of the log is one the test looks for.
extends ZeptarModBehavior

const Shared := preload("shared.gd")

var _frames := 0


func on_loaded() -> void:
	save.starts = save.get("starts", 0) + 1
	Shared.say(game, "loaded, start %d, noted %s" % [save.starts, save.get("noted", "nothing")])


func on_area_entered(area: int) -> void:
	Shared.say(game, "area %d %s" % [area, game.area_name(area)])
	if area == 17:
		_tour()


func on_item_used(use: ZeptarUse) -> void:
	Shared.say(game, "used %d, used up %s" % [use.item, use.used_up])


func on_player_hurt(hit: ZeptarHit) -> void:
	hit.damage = 0


func on_creature_spawned(creature: ZeptarCreature) -> void:
	Shared.say(game, "arrived <%s>" % creature.name)


func on_creature_killed(creature: ZeptarCreature) -> void:
	Shared.say(game, "killed %s, alive %s" % [creature.name, creature.alive])


func _tour() -> void:
	await game.wait(1.0)
	Shared.say(game, "attributes %s to %s" % [game.attribute_name(ZeptarPlayer.Attribute.STRENGTH),
			game.attribute_name(ZeptarPlayer.Attribute.SOUL)])
	Shared.say(game, "player hp %d/%d at %s heading %.0f" % [player.hp, player.max_hp, player.position, player.heading])
	player.hp = 40
	player.heal(5)
	Shared.say(game, "hp %d" % player.hp)
	Shared.say(game, "had %d, gave" % game.count_of(284))
	game.give(284, 3)
	Shared.say(game, "took %s, have %d, too many %s" % [game.take(284), game.count_of(284), game.take(284, 50)])
	game.set_flag(20)
	Shared.say(game, "flag %s %s" % [game.flag(20), game.flag(21)])
	var strength := player.attribute(ZeptarPlayer.Attribute.STRENGTH)
	player.raise(ZeptarPlayer.Attribute.STRENGTH, 3)
	Shared.say(game, "raised by %d" % (player.attribute(ZeptarPlayer.Attribute.STRENGTH) - strength))
	for creature in game.creatures():
		Shared.say(game, "creature %d %s kind %d hp %d/%d %.1f m away, actions %s" % [creature.place, creature.name,
				creature.kind, creature.hp, creature.max_hp, creature.player_distance, creature.actions()])
	save.noted = {"list": [1, 2.5, "three"], "yes": true}
	Shared.say(game, "spawned %s, again %s, none there %s" % [game.spawn(5), game.spawn(5), game.spawn(40)])
	game.notice("The tour is over")


func on_frame(_seconds: float) -> void:
	_frames += 1
	if _frames == 5:
		Shared.say(game, "frames run")
