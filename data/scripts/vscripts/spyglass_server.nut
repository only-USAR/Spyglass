// First script on the server: defines what the original mp scripts expect and the retail shared scripts lack

srand( GetUnixTimestamp() )		// different random weapons in every match

function AddConst( name, value )
{
	if ( !( name in getconsttable() ) )
		getconsttable()[name] <- value
}

function AddEnum( name, entries )
{
	AddConst( name, {} )
	foreach ( key, value in entries )
		if ( !( key in getconsttable()[name] ) )
			getconsttable()[name][key] <- value
}

// Additional modes and settings of Titanfall Online: the names must exist, the values stay on the server
AddEnum( "eNPCTitanMode", { WAIT = 100 } )
AddEnum( "eSubClass", { atdmFreeTitan = 100 } )
AddEnum( "eTitanBuildRule", { RULE_TIME = 0, RULE_TIME_ATDM = 1, RULE_POINT = 2, _count_ = 3 } )
AddEnum( "eTrainingButtonPrompts", { TITAN_MOSH_PIT_EMERGENCY = 100, TITAN_OFFENSIVE_MELEE = 101, TITAN_RODEO = 102, TITAN_RODEO_COMBAT = 103 } )

foreach ( name, id in getconsttable().eTrainingModules )
	AddConst( "TRAINING_" + name, id )

AddConst( "TITAN_RUSH", "titan_rush" )
AddConst( "SURVIVAL", "survival" )
AddConst( "TUTORIAL", "tutorial" )
AddConst( "TITAN_TUTORIAL", "titan_tutorial" )
AddConst( "DEVTEST", "devtest" )
for ( local i = 0; i < 16; i++ )
	AddConst( "TEAM_SURVIVAL" + i, 6 + i )
AddConst( "TEAM_SPECTRE", 5 )
AddConst( "EVAC_PREVENT_TITANFALL_RADIUS", 600 )
AddConst( "EVAC_TRIGGER_RADIUS", 120 )
AddConst( "SHIELD_FADE_ARBITRARY_DELAY", 3.0 )
AddConst( "SHIELD_FADE_ENDCAP_DELAY", 1.0 )
AddConst( "MODEL_BIGBROTHER_PANEL", "models/communication/terminal_usable_dead.mdl" )
AddConst( "TITAN_DOOMED_EFFECT", "xo_exp_doomed" )
AddConst( "MIA_DEV_DISABLE_SKYSHOW", false )

foreach ( name in [ "onTryGameModeAnnouncement", "onCheckGameResult", "onCustomPilotPreset", "onChangeLoadout" ] )
	level[ name ] <- null

// All Titans of retail have the same shield
CTitanSoul.shieldRegenDelay <- TITAN_SHIELD_REGEN_DELAY
CTitanSoul.shieldRegenTime <- TITAN_SHIELD_REGEN_TIME
CTitanSoul.shieldPermamentDamageFrac <- TITAN_SHIELD_PERMAMENT_DAMAGE_FRAC
CTitanSoul.shieldPermamentDamageFracPilot <- TITAN_SHIELD_PERMAMENT_DAMAGE_FRAC_PILOT

// Values of the three Titans: Titanfall Online moved them from the scripts to class files that retail lacks
level.titans <- [ "Atlas", "Ogre", "Stryder" ]
level.titanFields <- {}
foreach ( i, name in level.titans )
{
	local type = name.tolower()
	level.titanFields[ "titan_" + type ] <- {
		scriptName = name, baseTitanType = type,
		titanmodel = "models/titans/" + type + "/" + type + "_titan.mdl", nametext = "#CHASSIS_" + type.toupper() + "_NAME",
		RodeoViewCone_MinYaw = [ -140, -110, -100 ][ i ], RodeoViewCone_MaxYaw = [ 35, 70, 60 ][ i ],
		RodeoViewCone_MinPitch = [ -60, -60, -35 ][ i ], RodeoViewCone_MaxPitch = [ 40, 40, 35 ][ i ],
		MeleeAnimationsTimer = [ 0.45, 0.0, 0.9 ][ i ], healthCore = [ 2000, 3000, 1000 ][ i ]
	}
}

local field = GetPlayerSettingsFieldForClassName
getroottable().GetPlayerSettingsFieldForClassName = function( name, key ) : ( field )
{
	return name in level.titanFields && key in level.titanFields[ name ] ? level.titanFields[ name ][ key ] : field( name, key )
}
getroottable().Native_GetTitanCount = function() { return level.titans.len() }
getroottable().Native_GetTitanName = function( i ) { return "titan_" + level.titans[ i ].tolower() }
getroottable().Native_GetTitanScriptType = function( i ) { return level.titans[ i ] }
getroottable().Native_GetTitanNameByType = function( type ) { return "titan_" + type }
getroottable().Native_GetTitanTypeByName = function( name ) { return name in level.titanFields ? level.titanFields[ name ].baseTitanType : null }

// Teams as bit masks
function GetTeamIndex( mask )
{
	for ( local i = 0; i < 31; i++ )
		if ( mask & ( 1 << i ) )
			return i
	return TEAM_UNASSIGNED
}

function GetOtherTeams( who )
{
	local team = type( who ) == "integer" ? GetTeamIndex( who ) : who.GetTeam()
	return 1 << ( team == TEAM_IMC ? TEAM_MILITIA : team == TEAM_MILITIA ? TEAM_IMC : TEAM_UNASSIGNED )
}

function IsWinningTeam( team )
{
	return level.nv.winningTeam == team
}

function IsTeamElimination( team )
{
	foreach ( player in GetPlayerArrayOfTeam( team ) )
		if ( IsAlive( player ) )
			return false
	return true
}

function IsMyTeamElimination( player )
{
	return IsTeamElimination( player.GetTeam() )
}

function IsSameVector( a, b )
{
	return a.x == b.x && a.y == b.y && a.z == b.z
}

// "Atlas", "Ogre" or "Stryder", as in the names of the sounds
function GetSoulTitanTypeName( soul )
{
	local name = split( GetSoulPlayerSettings( soul ), "_" )[ 1 ]
	return name.slice( 0, 1 ).toupper() + name.slice( 1 )
}

function SetPlayerActiveObjectiveWithTime( player, name, time )
{
	if ( !( name in level.objToIndex ) )
		return
	player.EndSignal( "Disconnected" )
	SetPlayerActiveObjective( player, name )
	wait time
	ClearPlayerActiveObjective( player )
}

// Called when all scripts are loaded, before the entities of the map
function EntitiesWillLoad()
{
	AddCallback_OnClientConnecting( ChooseTeam )
	if ( IsLobby() )
		return
	if ( !IsTrainingLevel() )
		FillWithBots( GetCurrentPlaylistVarInt( "max players", 12 ) - 1 )
	KeepText( "lastMap", GetMapName() )
	KeepText( "lastMode", GAMETYPE )
	if ( GetMapName() == "mp_wargames" )
		AddCallback_OnPlayerRespawned( StopDissolving )

	local root = getroottable()
	local addDock = Evac_AddLocation
	root.Evac_AddLocation = function( name, place, angles, anims = null ) : ( addDock )		// tells the bots where the evacuation ship may stop
	{
		addDock( name, place, angles, anims )
		BotDock( GetEnt( name ).GetOrigin() + Vector( 0, 0, 71 ) )
	}

	// Titanfall Online has more objectives and one more argument
	local setTeam = SetTeamActiveObjective
	root.SetTeamActiveObjective = function( team, name, time = 0, ent = null, _ = null ) : ( setTeam )
	{
		if ( name in level.objToIndex && ( team == TEAM_IMC || team == TEAM_MILITIA ) )
			setTeam( team, name, time, ent )
	}
	local setPlayer = SetPlayerActiveObjective
	root.SetPlayerActiveObjective = function( player, name, time = 0, ent = null ) : ( setPlayer )
	{
		if ( name in level.objToIndex )
			setPlayer( player, name, time, ent )
	}

	// Titanfall Online names both bodies in the data of the Titan
	root.GetPlayerClassDataTable = function( player, name )
	{
		local data = player.playerClassData[ name ]
		local pilot = player.playerClassData[ level.pilotClass ]
		if ( name == "titan" && "playerSetFile" in data && "playerSetFile" in pilot )
		{
			data.titanSetFile <- data.playerSetFile
			data.pilotSetFile <- pilot.playerSetFile
		}
		return data
	}
}

// War Games dissolves the dead for two seconds: a player who respawns earlier would be killed again
function StopDissolving( player )
{
	foreach ( effect in GetEntArrayByClass_Expensive( "env_entity_dissolver" ) )
		if ( effect.GetParent() == player )
			effect.Destroy()
}

// Without an online service: the player gets the side from the lobby, everyone else the smaller team
function ChooseTeam( player )
{
	local team = player.GetTeam(), kept = KeptText( "team" ), own = player.IsBot() ? KeptText( player.GetPlayerName() ) : kept
	if ( own != "" && !( player.IsBot() && ( IsLobby() || GAMETYPE == COOPERATIVE ) ) )		// side from the lobby
		return player.SetTeam( own.tointeger() )
	if ( team == TEAM_IMC || team == TEAM_MILITIA )
		return
	local more = GetPlayerArrayOfTeam( TEAM_IMC ).len() - GetPlayerArrayOfTeam( TEAM_MILITIA ).len(), here = false
	foreach ( other in GetPlayerArray() )
		here = here || !other.IsBot()
	if ( kept != "" && !here )
		more += kept.tointeger() == TEAM_IMC ? 1 : -1
	player.SetTeam( more > 0 || more == 0 && CoinFlip() ? TEAM_MILITIA : TEAM_IMC )
}

function print_digm( ... ) {}

// Modes of Titanfall Online that retail lacks
function IsBigBrotherPanelHacked() { return false }
function IsBigBrotherPanelExplosion() { return false }
function GetHackedBBPanelIndex() { return false }
function IsAtdmFreeTitan( npc ) { return false }
function IsTitanBuildTimeRule() { return true }
function IsTitanBuildPointRule() { return false }
function GetTitanBuildRule() { return 0 }
function GM_SetMatchJoinableThinkFunc( func ) {}
function SetTitanSkin( code, titan ) {}
