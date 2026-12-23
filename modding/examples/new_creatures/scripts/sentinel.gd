## Stands where it is until someone strikes it
extends ZeptarCreatureBehavior

var _angry := false


func on_hurt(_hit: ZeptarHit) -> void:
	_angry = true


func on_choose() -> void:
	if not _angry:
		creature.stand()
