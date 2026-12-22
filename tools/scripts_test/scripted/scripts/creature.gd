extends ZeptarCreatureBehavior

const Shared := preload("shared.gd")

var _chosen := 0


func on_spawn() -> void:
	Shared.say(game, "%s %d came, hp %d facing %.0f" % [creature.name, creature.place, creature.hp, creature.facing])
	await game.wait(2.0)
	if creature.alive:
		creature.hurt(1)
		var before := creature.hp
		creature.hurt(5)
		Shared.say(game, "%d hurt by %d" % [creature.place, before - creature.hp])
		creature.kill()


func on_choose() -> void:
	_chosen += 1
	if _chosen == 1:
		creature.turn_to(player.position)
		creature.act(0)
		Shared.say(game, "%d does %d" % [creature.place, creature.action])


func on_hurt(_hit: ZeptarHit) -> void:
	Shared.say(game, "this is not told: a script's own")


func on_death() -> void:
	Shared.say(game, "%d dies" % creature.place)
