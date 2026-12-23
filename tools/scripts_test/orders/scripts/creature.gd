## Walks two metres away from the player, then runs up to them and strikes
extends ZeptarCreatureBehavior

enum { AWAY, BACK, STRIKING, DONE }

var _doing := AWAY
var _goal := Vector3.ZERO


func on_spawn() -> void:
	game.log("test: it walks %s, runs %s, stands %s" % [creature.walk_to_player(), creature.run_to_player(), creature.stand()])
	# (open floor beside the player: the game moves no creature over 28 metres away)
	creature.position = player.position + Vector3(2.5, 0.0, 0.0)
	var away := creature.position - player.position
	away.y = 0.0
	_goal = creature.position + away.normalized() * 2.0


func on_choose() -> void:
	if _doing == AWAY:
		creature.walk_to(_goal)
	elif _doing == BACK:
		creature.run_to_player()
	elif _doing == STRIKING:
		game.log("test: attacks %s" % creature.attack())
		_doing = DONE


func on_frame(_seconds: float) -> void:
	var off := creature.position - _goal
	if _doing == AWAY and Vector2(off.x, off.z).length() < 1.0:
		game.log("test: went there, %.1f m away" % creature.player_distance)
		_doing = BACK
	elif _doing == BACK and creature.player_distance < 3.0:
		game.log("test: came to the player, noticed %s" % creature.noticed)
		_doing = STRIKING
