// Training as in retail: all lessons in order, "continue", and the Titan lessons that Titanfall Online removed.
// Loaded by mp/mp_npe.nut, replaces its functions of the same name.

// Values known to the menu of the client: 0 and up = lesson to continue with, -1 all, -3 pilot only, -4 Titan only
foreach ( name in [ "trainingStarted", "trainingFinished", "resumeChoice" ] )
{
	level[ name ] <- null
	AddClientCommandCallback( name, function( player, value ) : ( name )
	{
		level[ name ] = SanitizeClientCommandInput( value )
		return true
	} )
}

function AddModule( id, func, start, flags = [], lights = [], playerMods = null )
{
	local module = CreateTrainingModuleInfo()
	module.id = id
	module.runFunc = func
	module.startEnt = start
	module.resetFlags = flags
	module.resetTrigs = []
	foreach ( light in lights )
		module.resetTrigs.append( "trigger_lightswitch" + light )
	module.playerMods = playerMods
	module.startAsTitan = id >= eTrainingModules.TITAN_DASH ? true : null
	module.showLoading = true
	if ( start == null )
	{
		module.startPos = Vector( -13536, -6643, 0 )
		module.startAng = Vector( 0, 100, 0 )
	}
	AddTrainingModuleInfo( module )
}

function SetupTrainingModules()
{
	level.trainingModuleInfos = []

	AddModule( eTrainingModules.BEDROOM, Module_Bedroom, null, [ "PlayerLookedAtTopTarget", "PlayerLookedAtBottomTarget" ] )
	AddModule( eTrainingModules.BEDROOM_END, Module_Bedroom_End, null )
	AddModule( eTrainingModules.JUMP, Module_RunAndJump, "destination_run_and_jump_training",
		[ "DoorsImpassable", "PlayerStartWalkSection", "PlayerPassedWalkDoors", "SafeToCloseWalkDoors", "SprintDoorsStartClosing", "PlayerNotSprintingThroughTrigger",
		"PlayerPassedSprintDoors", "SafeToCloseSprintDoors", "PlayerNearJump", "PlayerPastJump", "PlayerPastRunAndJump", "PlayerNearMantle", "PlayerPastMantle" ],
		[ "", 1, 2, 3, 4 ], [ "disable_doublejump", "disable_wallrun" ] )
	AddModule( eTrainingModules.WALLRUN, Module_Wallrun, "destination_wallrun_training",
		[ "PlayerEnteredWallrunArea", "DoingBasicWallrunVO", "DoingWallrunHelperVO", "PlayerReachedWallrunPlatform2", "PlayerReachedWallrunPlatform3",
		"PlayerReachedWallrunPlatform4", "PlayerReachedWallrunEnd" ], [ 8, 9, 10, 11 ], [ "disable_doublejump" ] )
	AddModule( eTrainingModules.WALLRUN_PLAYGROUND, Module_Wallrun_Playground, "destination_wallrun_playground",
		[ "WallrunPlayground_BonusEval", "WallrunPlayground_HighRoad_1", "WallrunPlayground_HighRoad_2", "WallrunPlayground_HighRoad_Fail",
		"WallrunPlayground_LowRoad_1", "WallrunPlayground_LowRoad_2" ], [], [ "disable_doublejump" ] )
	AddModule( eTrainingModules.DOUBLEJUMP, Module_Doublejump, "destination_doublejump_training",
		[ "PlayerReachedDoublejumpPlatform2", "PlayerPastDoubleJump2", "PlayerPassedDoubleJumpCeiling" ], [ 12, 13, 14 ] )
	AddModule( eTrainingModules.DOUBLEJUMP_PLAYGROUND, Module_Doublejump_Playground, "destination_doublejump_playground", [ "DoublejumpPlayground_PlayerEval" ] )
	AddModule( eTrainingModules.CLOAK, Module_Cloak, "destination_cloak_training", [ "PlayerPastCloakArea", "CloseCloakSwapDoors" ] )
	AddModule( eTrainingModules.BASIC_COMBAT, Module_BasicCombat, "destination_smart_pistol_training",
		[ "PlayerPressedWeaponSwitchButton", "PlayerReloaded", "PlayerNearMultikillSpot", "PlayerNearMultiLockSpot", "NotKilledUsingSmartPistol",
		"PlayerFailedMultiTarget", "SmartPistolMultiTargetsDead", "PlayerFailedMultiLock", "PlayerPassedMultiLock", "MultiLock_TargetWasMeleed" ] )
	AddModule( eTrainingModules.FIRINGRANGE, Module_FiringRange, "destination_weapons_training", [ "FiringRangeWeaponSwapped", "PlayerADSed", "PlayerReloaded", "NonHeadshot" ] )
	AddModule( eTrainingModules.FIRINGRANGE_GRENADES, Module_FiringRange_Grenades, "destination_grenade_training", [ "PlayerThrewGrenade", "GrenadeThrowingDone" ] )
	AddModule( eTrainingModules.MOSH_PIT, Module_MoshPit, "destination_mosh_pit_playground",
		[ "PilotMoshPit_AllSquadsSpawned", "TrainingPilotHealth", "PilotHealthTrainingStarted", "MoshPit_GroundTroops_Done", "FiringRangeWeaponSwapped",
		"PlayerCalledInTitan", "TitanDropped", "PlayerEnteredTitan" ] )
	AddModule( eTrainingModules.TITAN_DASH, Module_TitanDash, "teleport_titan_dash",
		[ "PlayerDashed", "PlayerDashMeterLow", "TitanDashFinishLine", "PlayerStartDashThreat", "PlayerPastDashThreat", "PlayerTookRocketDamage" ], [ 6 ] )
	AddModule( eTrainingModules.TITAN_VORTEX, Module_TitanVortex, "teleport_titan_train_vortex",
		[ "PlayerVortexed", "PlayerStartTitanVortex", "TitanVortex_NPCTitanDead", "TitanVortex_PlayerDamaged" ] )
	AddModule( eTrainingModules.TITAN_PET, Module_TitanPet, "teleport_titan_train_pet",
		[ "PlayerDisembarked", "PlayerInsideControlRoom", "TitanFollowModeEngaged", "TitanPetPassedGate", "PlayerEnteredTitan" ] )
	AddModule( eTrainingModules.TITAN_MOSH_PIT, Module_TitanMoshPit, "teleport_titan_mosh_pit",
		[ "TitanMoshPitCombatStarted", "TitanShieldTrainingStarted", "TrainingTitanShields", "TitanHealthTrainingStarted", "TrainingTitanHealth", "CombatTestDone" ] )
}

function TrainerStart()
{
	disable_npcs()
	SetGlobalForcedDialogueOnly( true )

	while ( !IsValidPlayer( level.player ) || level.resumeChoice == null )
		wait 0

	level.player.EndSignal( "OnDestroy" )
	level.player.EndSignal( "Disconnected" )

	level.doQuickIntro = level.trainingStarted == 1
	level.doQuickOutro = level.trainingFinished == 1
	level.pilotTrainingOnly = level.resumeChoice == -3

	// the cabin leads to the lesson after the current one
	level.currentTrainingModule = ( level.resumeChoice == -4 ? eTrainingModules.TITAN_DASH : max( level.resumeChoice, 0 ) ) - 1
	thread StartTrainingModule( eTrainingModules.BEDROOM )

	wait 0.5
	level.player.s.rodeoEnabled = false

	wait 5
	ModuleAdvanceTriggers_StartLoopedSFX()
}

function BedroomWelcome()
{
	if ( !level.doQuickIntro )
	{
		waitthread Say( "intro_welcome", 1.5 )
		waitthread LookTraining()
		return
	}
	local titan = level.currentTrainingModule + 1 >= eTrainingModules.TITAN_DASH
	waitthread Say( titan ? "intro_quickstart_titan" : "intro_quickstart_pilot", titan ? 4.5 : 3 )
	thread Say( "intro_simulator_initializing", 0 )
}

// Look at both lights, then choose the vertical look direction
function LookTraining()
{
	waitthread Say( "train_lookat", 3.5 )
	DisplayTrainingPrompt( eTrainingButtonPrompts.LOOK )

	local confirm = false
	for ( local tries = 0; true; tries++ )
	{
		Remote.CallFunction_Replay( level.player, "ScriptCallback_SetupLookTargets" )
		wait 0.5
		Remote.CallFunction_Replay( level.player, "ScriptCallback_LookTargets_WaitForLookat" )
		FlagWait( "PlayerLookedAtTopTarget" )
		FlagWait( "PlayerLookedAtBottomTarget" )

		if ( tries < 2 )
			waitthread Say( confirm ? "train_lookat_askIfInvertSettingIsGood_verbose" : "train_lookat_askIfInvertSettingIsGood", confirm ? 4.5 : 2 )
		Remote.CallFunction_UI( level.player, "ServerCallback_ShowInvertLookMenu", confirm )
		local good = confirm ? "InvertSettingsConfirmed" : "PlayerClickedNoButton"
		if ( WaitSignal( level.ent, good, confirm ? "PlayerClickedNoButton" : "PlayerInvertedLook" ).signal == good )
			break

		confirm = true
		Remote.CallFunction_Replay( level.player, "ScriptCallback_LookTargets_KillLights" )
		waitthread Say( "train_lookat_confirmInvertSetting", 2 )
		TrainingPod_ViewConeLock_PodClosed( level.player )
		FlagClear( "PlayerLookedAtTopTarget" )
		FlagClear( "PlayerLookedAtBottomTarget" )
	}
	HideTrainingPrompt()

	TrainingPod_ViewConeLock_PodClosed( level.player )
	waitthread Say( "train_lookat_pt2", 2 )
	TrainingPod_ViewConeLock_SemiStrict( level.player )
	Remote.CallFunction_Replay( level.player, "ScriptCallback_LookTargets_KillLights" )
}

function Say( line, time )
{
	ForcePlayConversationToPlayer( line, level.player )
	wait time
}

function EndWithModule()
{
	level.player.EndSignal( "OnDestroy" )
	level.player.EndSignal( "Disconnected" )
	level.ent.EndSignal( "ModuleChanging" )
}

// ---- Pilot: free combat, anti-Titan weapon, first Titanfall
function Module_MoshPit()
{
	EndWithModule()

	level.ent.WaitSignal( "ModuleChangeDone" )

	TakeAllWeapons( level.player )
	level.player.GiveWeapon( PILOT_WEAPON_3 )
	level.player.GiveWeapon( PILOT_WEAPON_1 )
	level.player.GiveOffhandWeapon( PILOT_WEAPON_OFFHAND_OFFENSIVE, GRENADE_SLOT )
	level.player.SetActiveWeapon( PILOT_WEAPON_3 )

	if ( "moshPitSquads" in level )
		foreach ( squad in level.moshPitSquads )
			KillGuys( squad )
	else
		level.moshPitSquads <- {}
	if ( !( "moshPitTitan" in level ) )
		level.moshPitTitan <- null
	KillGuys( [ level.moshPitTitan ] )
	if ( !( "pilotMoshPlayerDamage" in level ) )
		level.pilotMoshPlayerDamage <- 0
	level.moshPitSquads = {}
	level.moshPitTitan = null
	level.pilotMoshPlayerDamage = 0

	ShowMinimap()
	AddDamageCallback( "player", ScriptCallback_PilotMoshPit_PlayerDamaged )
	OnThreadEnd(
		function() : ()
		{
			if ( !IsValid( level.player ) )
				return
			StopControllerImageHint()
			if ( DamageCallbackExists( "player", ScriptCallback_PilotMoshPit_PlayerDamaged ) )
				RemoveDamageCallback( "player", ScriptCallback_PilotMoshPit_PlayerDamaged )
		}
	)

	thread RefillPlayerAmmo( level.player )
	thread RefillOffhandAmmoUntilSignal( level.player.GetOffhandWeapon( GRENADE_SLOT ), "MoshPit_GroundTroops_Done" )

	local spots = []
	foreach ( origin in [ Vector( 112, 3883, 6400 ), Vector( 318, 2686, 6400 ), Vector( 1360, 1919, 6400 ) ] )
		spots.append( CreateScriptRef( origin, Vector( 0, 50, 0 ) ) )
	delaythread( 12 ) DisplayTrainingPrompt( eTrainingButtonPrompts.MOSHPIT_KILLGUYS )
	waitthread PilotMoshPit_GroundTroops( spots )

	waitthread PilotMoshPit_KillTitanWithAT()
	waitthread MoshPit_CallTitan()
	waitthread MoshPit_PlayerMopsUpAsTitan()

	waitthread Say( "moshpit_done", 3 )
	if ( !level.pilotTrainingOnly )
		thread AdvanceToNextTrainingModule()
	else
		waitthread TrainingDone()
}

function KillGuys( guys )
{
	if ( guys )
		foreach ( guy in guys )
			if ( IsAlive( guy ) )
				guy.Kill()
}

function TrainingDone()
{
	waitthread Say( "pilot_cert_done", 5 )
	EmitSoundOnEntity( level.player, "NPE_Module_Finish" )
	thread StartTrainingModule( eTrainingModules.BEDROOM_END )
}

function MoshPit_CallTitan()
{
	waitthread Say( "train_titanfall", 9 )

	ForceTitanBuildComplete( level.player )
	Remote.CallFunction_Replay( level.player, "ServerCallback_EnableTitanModeHUD" )
	level.nv.titanAvailability = eTitanAvailability.Once
	ForcePlayConversationToPlayer( "train_call_in_titan", level.player )
	DisplayTrainingPrompt( eTrainingButtonPrompts.CALL_TITAN )
	ControllerImageHint_DPad_Down()
	thread SetFlagWhenPlayerTitanInMap( "PlayerCalledInTitan" )
	waitthread NagPlayerUntilFlag( "PlayerCalledInTitan", "train_call_in_titan_nag", 15 )
	HideTrainingPrompt()
	StopControllerImageHint()

	ForcePlayConversationToPlayer( "train_titanfall_lookup", level.player )
	local titan = GetPlayerTitanInMap( level.player )
	TakeAllWeapons( titan )
	titan.GiveWeapon( TITAN_WEAPON_1 )
	thread SetFlagWhenTitanHitsGround( titan, "TitanDropped" )
	FlagWait( "TitanDropped" )

	DisplayTrainingPrompt( eTrainingButtonPrompts.ENTER_TITAN )
	thread SetFlagWhenPlayerEntersTitan( titan, "PlayerEnteredTitan" )
	waitthread NagPlayerUntilFlag( "PlayerEnteredTitan", "train_titan_mountup", 20 )
	HideTrainingPrompt()
}

// ---- Titan: dash in every direction, then through a corridor under rocket fire
function Module_TitanDash()
{
	EndWithModule()

	CloseSwapDoors( "door_titan_dash_threat_enter" )
	CloseSwapDoors( "door_titan_dash_threat_start" )
	foreach ( side in [ "L", "R", "T", "B" ] )
		LightTrigger_On( "trigger_lightswitch_dash_" + side )
	level.ent.WaitSignal( "ModuleChangeDone" )

	OnThreadEnd(
		function() : ()
		{
			if ( !IsValid( level.player ) )
				return
			StopHintPulse()
			Remote.CallFunction_Replay( level.player, "ScriptCallback_NPE_TrackPlayerDashMeter_Stop" )
		}
	)

	waitthread Say( "titan_dash_speed_intro", 4.5 )
	waitthread TrainDash( "titandash_dash_anydirection", eTrainingButtonPrompts.TITAN_DASH )

	Remote.CallFunction_Replay( level.player, "ScriptCallback_NPE_TrackPlayerDashMeter" )
	DashMeterHintPulse()
	waitthread Say( "titan_dash_meter", 7.5 )
	waitthread Say( "titan_dash_meter_2", 6 )
	StopHintPulse()

	waitthread TrainDash( "titandash_left", eTrainingButtonPrompts.DASH_LEFT, 0, -1, "L" )
	waitthread TrainDash( "titandash_right", eTrainingButtonPrompts.DASH_RIGHT, 0, 1, "R" )
	waitthread TrainDash( "titandash_forward", eTrainingButtonPrompts.DASH_FORWARD, 1, 0, "T" )
	waitthread TrainDash( "titandash_back", eTrainingButtonPrompts.DASH_BACK, -1, 0, "B" )

	OpenSwapDoors( "door_titan_dash_threat_enter" )
	ForcePlayConversationToPlayer( "titandash_move_forward", level.player )
	thread NagPlayerUntilFlag( "TitanDashFinishLine", "titandash_move_forward", 15 )
	FlagWait( "TitanDashFinishLine" )

	waitthread Say( "titan_dash_threat", 6.5 )
	waitthread DashThroughRockets()

	ForcePlayConversationToPlayer( "nicelydone", level.player )
	level.ent.WaitSignal( "ModuleChanging" )
}

// forward and right = wanted direction, both 0 = any
function TrainDash( line, prompt, forward = 0, right = 0, light = null )
{
	EndWithModule()

	ForcePlayConversationToPlayer( line, level.player )
	DisplayTrainingPrompt( prompt )
	local nag = Time() + 10
	while ( true )
	{
		wait 0
		if ( Time() > nag )
		{
			nag = Time() + 15
			ForcePlayConversationToPlayer( line + "_nag", level.player )
		}
		if ( !Flag( "PlayerDashed" ) || !level.player.IsDodging() )
			continue

		local dir = level.player.GetVelocity()
		local angles = Vector( 0, level.player.EyeAngles().y, 0 )
		dir.Norm()
		if ( forward == 0 && right == 0 || dir.Dot( angles.AnglesToForward() ) * forward + dir.Dot( angles.AnglesToRight() ) * right > 0.7 )
			break
	}
	FlagClear( "PlayerDashed" )
	HideTrainingPrompt()
	EmitSoundOnEntity( level.player, "NPE_Player_Succeed" )
	if ( light )
		LightTrigger_On( "trigger_lightswitch_dash_" + light, FX_LIGHT_GREEN )
	wait 1.5
}

// A hit returns the player to the start of the corridor
function DashThroughRockets()
{
	EndWithModule()

	AddDamageCallback( "player", RocketHitsPlayer )
	OnThreadEnd(
		function() : ()
		{
			level.ent.Signal( "StopFiringRockets" )
			if ( IsValid( level.player ) )
				RemoveDamageCallback( "player", RocketHitsPlayer )
		}
	)

	local start = GetEnt( "teleport_titan_dash_2" )
	DisplayTrainingPrompt( eTrainingButtonPrompts.DASH_THREAT_HELP )
	while ( true )
	{
		FlagClear( "PlayerTookRocketDamage" )
		FlagClear( "PlayerPastDashThreat" )
		OpenSwapDoors( "door_titan_dash_threat_start" )
		thread FireRockets()

		local result = WaitSignal( level.ent, "PlayerPastDashThreat", "PlayerTookRocketDamage" )
		level.ent.Signal( "StopFiringRockets" )
		if ( result.signal == "PlayerPastDashThreat" )
			break

		wait 0.5
		EmitSoundOnEntity( level.player, "NPE_Player_Fail" )
		waitthread TeleportPlayer( start.GetOrigin(), start.GetAngles(), true, true )
		CloseSwapDoors( "door_titan_dash_threat_start" )
		level.player.SetHealth( level.player.GetMaxHealth() )
		waitthread Say( "titan_dash_hint_nodamage", 3 )
	}
	HideTrainingPrompt()
}

function RocketHitsPlayer( player, damageInfo )
{
	if ( damageInfo.GetDamageSourceIdentifier() != eDamageSourceId.mp_titanweapon_orbital_strike )
		return
	damageInfo.SetDamage( 1 )
	FlagSet( "PlayerTookRocketDamage" )
}

// The corridor is as wide as one Titan, only two alcoves are safe
function FireRockets()
{
	EndWithModule()
	level.ent.EndSignal( "StopFiringRockets" )

	LightTrigger_On( "trigger_lightswitch6", FX_LIGHT_GREEN )
	OnThreadEnd(
		function() : ()
		{
			LightTrigger_Off( "trigger_lightswitch6" )
			foreach ( rocket in level.dashRockets )
				if ( IsValid( rocket ) )
					rocket.Kill()
			level.dashRockets = []
		}
	)

	while ( true )
	{
		foreach ( x in [ 6606, 6706 ] )
			level.dashRockets.append( NPE_SpawnRocket( Vector( x, 2300, 150 ), Vector( 0, -90, 0 ), level.ent, GetOppositeTeam( level.player ), 1400 ) )
		ArrayRemoveInvalid( level.dashRockets )
		wait 3.5
	}
}

// ---- Titan: catch the shots of another Titan and return them
function Module_TitanVortex()
{
	EndWithModule()

	CloseSwapDoors( "door_titan_vortex_enter" )
	CloseSwapDoors( "door_titan_vortex_exit" )
	level.ent.WaitSignal( "ModuleChangeDone" )

	level.player.TakeOffhandWeapon( 1 )
	level.player.GiveOffhandWeapon( TITAN_WEAPON_OFFHAND_DEFENSIVE, 1 )
	waitthread Say( "titan_vortex", 10 )

	ControllerImageHint_OffhandDefensive()
	DisplayTrainingPrompt( eTrainingButtonPrompts.TITAN_VORTEX )
	local nag = Time() + 15
	while ( !PlayerUsesVortex() )
	{
		if ( Time() > nag )
		{
			nag = Time() + 15
			PlayTempConversationToPlayer( "titan_vortex_to_open_door", level.player )
		}
		wait 0
	}
	StopControllerImageHint()
	EmitSoundOnEntity( level.player, "NPE_Player_Succeed" )

	OpenSwapDoors( "door_titan_vortex_enter" )
	PlayTempConversationToPlayer( "titan_vortex_starting_line", level.player )
	DisplayTrainingPrompt( eTrainingButtonPrompts.TITAN_VORTEX_STARTINGLINE )
	FlagWait( "PlayerStartTitanVortex" )

	waitthread VortexDuel()

	HideTrainingPrompt()
	ForcePlayConversationToPlayer( "welldone", level.player )
	OpenSwapDoors( "door_titan_vortex_exit" )
	level.ent.WaitSignal( "ModuleChanging" )
}

function PlayerUsesVortex()
{
	local weapon = level.player.GetOffhandWeapon( 1 )
	return weapon && weapon.GetWeaponChargeFraction() > 0
}

function VortexDuel()
{
	EndWithModule()

	local spot = Vector( 8448, -2700, 32 )
	local titan = NPE_SpawnTitan( GetOppositeTeam( level.player ), spot, Vector( 0, -90, 0 ), 1 )
	titan.SetTitle( "#NPC_TITAN_TRAINING" )
	titan.TakeOffhandWeapon( 0 )
	titan.TakeOffhandWeapon( 1 )
	DisableRodeo( titan )
	DisableTitanShield( titan )
	titan.SetEnemy( level.player )
	thread NPE_NPCStayPut( titan )

	AddDamageCallback( "player", VortexPlayerDamaged )
	AddDamageCallback( "npc_titan", VortexTitanDamaged )
	OnThreadEnd(
		function() : ( titan )
		{
			KillGuys( [ titan ] )
			if ( DamageCallbackExists( "npc_titan", VortexTitanDamaged ) )
				RemoveDamageCallback( "npc_titan", VortexTitanDamaged )
			if ( IsValid( level.player ) )
				RemoveDamageCallback( "player", VortexPlayerDamaged )
		}
	)

	local prompt = null
	local hint = Time() + 4
	local refire = false
	while ( IsAlive( titan ) )
	{
		wait 0.1
		UpdateEnemyMemory( titan, level.player )
		local caught = VortexCatch() > 0
		local want = caught ? eTrainingButtonPrompts.VORTEX_REFIRE : eTrainingButtonPrompts.TITAN_VORTEX_NAG
		if ( want != prompt )
			DisplayTrainingPrompt( prompt = want )
		if ( caught && !refire )
		{
			refire = true
			hint = Time() + 12
			ForcePlayConversationToPlayer( "titan_vortex_refire", level.player )
		}
		if ( Flag( "TitanVortex_PlayerDamaged" ) && Time() > hint )
		{
			hint = Time() + 12
			ForcePlayConversationToPlayer( "titan_vortex_hint_nodamage", level.player )
		}
		FlagClear( "TitanVortex_PlayerDamaged" )
	}
	FlagSet( "TitanVortex_NPCTitanDead" )
	wait 1
}

function VortexCatch()
{
	local weapon = level.player.GetOffhandWeapon( 1 )
	return weapon && "vortexImpactData" in weapon.s ? weapon.s.vortexImpactData.len() : 0
}

function VortexPlayerDamaged( player, damageInfo )
{
	FlagSet( "TitanVortex_PlayerDamaged" )
	if ( player.GetHealth() - damageInfo.GetDamage() < player.GetMaxHealth() * 0.3 )
		damageInfo.SetDamage( 0 )
}

// the other Titan is destroyed only by its own shots
function VortexTitanDamaged( titan, damageInfo )
{
	if ( damageInfo.GetDamageSourceIdentifier() == eDamageSourceId.mp_titanweapon_vortex_shield )
	{
		FlagSet( "PlayerVortexed" )
		damageInfo.SetDamage( damageInfo.GetDamage() * 3 )
	}
	else if ( !Flag( "PlayerVortexed" ) && titan.GetHealth() - damageInfo.GetDamage() < titan.GetMaxHealth() / 2 )
		damageInfo.SetDamage( 0 )
}

// ---- Titan: disembark, open the gate, call the Titan through it
function Module_TitanPet()
{
	EndWithModule()

	foreach ( door in [ "door_titan_pet_gate", "door_titan_pet_exit_gate", "door_controlpanel_enter", "door_controlpanel_exit" ] )
		CloseSwapDoors( door )
	level.titanPetControlPanel.SetTeam( GetOppositeTeam( level.player ) )
	level.ent.WaitSignal( "ModuleChangeDone" )

	OnThreadEnd(
		function() : ()
		{
			if ( !IsValid( level.player ) )
				return
			StopHintPulse()
			StopControllerImageHint()
			Remote.CallFunction_Replay( level.player, "ServerCallback_DisableTitanModeChange" )
			DisableTitanDisembark()
		}
	)

	waitthread Say( "titan_pet_intro", 4 )
	EnableTitanDisembark()
	ForcePlayConversationToPlayer( "titan_pet_disembark", level.player )
	DisplayTrainingPrompt( eTrainingButtonPrompts.TITAN_DISEMBARK )
	thread SetFlagWhen( "PlayerDisembarked", function() { return !level.player.IsTitan() && !level.player.GetParent() && level.player.IsOnGround() } )
	waitthread NagPlayerUntilFlag( "PlayerDisembarked", "titan_pet_disembark", 15 )
	SetUpNPCTitanCurrentMode( level.player, eNPCTitanMode.STAY )

	OpenSwapDoors( "door_controlpanel_enter" )
	ForcePlayConversationToPlayer( "titan_pet_go_hack", level.player )
	DisplayTrainingPrompt( eTrainingButtonPrompts.MOVE_TO_CONTROL_ROOM )
	thread SetFlagWhen( "PlayerInsideControlRoom", function() { return Distance( level.player.GetOrigin(), level.titanPetControlPanel.GetOrigin() ) < 220 } )
	waitthread NagPlayerUntilFlag( "PlayerInsideControlRoom", "titan_pet_go_hack", 20 )

	DisplayTrainingPrompt( eTrainingButtonPrompts.DATA_KNIFE )
	level.titanPetControlPanel.WaitSignal( "PanelReprogram_Success" )
	HideTrainingPrompt()
	OpenSwapDoors( "door_titan_pet_gate" )
	OpenSwapDoors( "door_controlpanel_exit" )

	waitthread Say( "titan_aimode_intro", 9 )
	TitanAIControlHintPulse()
	waitthread Say( "titan_aimode_hud", 5 )
	ForcePlayConversationToPlayer( "titan_pet_toggle_follow", level.player )
	DisplayTrainingPrompt( eTrainingButtonPrompts.TITAN_AI_MODE )
	ControllerImageHint_DPad_Down()
	Remote.CallFunction_Replay( level.player, "ServerCallback_EnableTitanModeChange_Once" )
	thread SetFlagWhen( "TitanFollowModeEngaged", function() { return level.player.GetPetTitanMode() == eNPCTitanMode.FOLLOW } )
	waitthread NagPlayerUntilFlag( "TitanFollowModeEngaged", "titan_pet_toggle_follow", 15 )
	HideTrainingPrompt()
	StopHintPulse()
	StopControllerImageHint()

	ForcePlayConversationToPlayer( "titan_pet_follow_info", level.player )
	local late = Time() + 30
	while ( !Flag( "TitanPetPassedGate" ) && Time() < late )
		wait 0.1

	ForcePlayConversationToPlayer( "titan_pet_reembark", level.player )
	DisplayTrainingPrompt( eTrainingButtonPrompts.ENTER_TITAN )
	thread SetFlagWhenPlayerEntersTitan( null, "PlayerEnteredTitan" )
	waitthread NagPlayerUntilFlag( "PlayerEnteredTitan", "titan_pet_reembark", 20 )
	HideTrainingPrompt()

	OpenSwapDoors( "door_titan_pet_exit_gate" )
	ForcePlayConversationToPlayer( "titan_pet_exit", level.player )
	level.ent.WaitSignal( "ModuleChanging" )
}

function SetFlagWhen( flag, test )
{
	EndWithModule()
	while ( !test() )
		wait 0.1
	FlagSet( flag )
}

// ---- Titan: rocket salvo, waves of Titans, ejecting
function Module_TitanMoshPit()
{
	EndWithModule()

	level.player.WaitSignal( "Teleported" )
	InitMoshPitTitans()
	level.ent.WaitSignal( "ModuleChangeDone" )
	ShowMinimap()

	AddDamageCallback( "player", PlayerDamageCallback_TitanMoshPit )
	OnThreadEnd(
		function() : ()
		{
			if ( !IsValid( level.player ) )
				return
			level.player.EnableDemigod()
			RemoveDamageCallback( "player", PlayerDamageCallback_TitanMoshPit )
		}
	)

	waitthread Titan_OffensiveOffhandTraining()
	FlagSet( "TitanMoshPitCombatStarted" )
	waitthread TitanMoshPit_Combat()
	waitthread Titan_TrainEject()
	wait 1.2
	waitthread TrainingDone()
}

// per wave: Titans at a time, shields, better weapons, Vortex Shield, dialogue
function TitanMoshPit_SpawnTitans_OrForceStandDown( endSig )
{
	EndWithModule()
	level.ent.EndSignal( endSig )

	DisplayTrainingPrompt( eTrainingButtonPrompts.TITAN_MOSH_PIT_SURVIVE )
	local waves = [
		[ 1, false, false, false, "titan_mosh_wave_shields_disabled" ],
		[ 2, false, false, false, null ],
		[ 2, true, false, false, "titan_mosh_wave_shields_enabled" ],
		[ 2, true, true, false, "titan_mosh_wave_advanced_weapons" ],
		[ 3, true, true, true, "titan_mosh_wave_vortex" ]
	]
	wait 6
	foreach ( i, wave in waves )
	{
		if ( i > 0 )
		{
			waitthread Say( "titan_mosh_wave_survived", 6 )
			ForcePlayConversationToPlayer( "titan_mosh_wave_start", level.player )
		}
		for ( local n = 0; n < wave[0]; n++ )
			thread TitanMoshPit_SpawnEnemyTitan( endSig, ( i * 2 + n ) % 6, wave[1], wave[3], wave[2], false, ATLAS_MODEL )
		wait 3
		if ( wave[4] )
			ForcePlayConversationToPlayer( wave[4], level.player )

		while ( true )
		{
			wait 1
			ArrayRemoveDead( level.moshPitTitans )
			if ( !level.moshPitTitans.len() )
				break
		}
	}

	waitthread Say( "titan_mosh_wave_all_survived", 5 )
	waitthread Say( "titan_mosh_wave_forced_standdown", 2 )
	while ( Flag( "TrainingTitanShields" ) || Flag( "TrainingTitanHealth" ) )
		wait 0.1
	FlagSet( "TitanShieldTrainingStarted" )
	FlagSet( "TitanHealthTrainingStarted" )
	ForceDoomedState()
}
