DEBUG_MapScripts::
	.byte 0

Debug_EventScript_DebugTrainers::
	trainerbattle_double TRAINER_DEBUG Debug_Text_TrainerIntro, Debug_Text_TrainerDefeat, Debug_Text_NotEnoughMons
	msgbox Debug_Text_TrainerPostBattle, MSGBOX_DEFAULT
	release
	end

