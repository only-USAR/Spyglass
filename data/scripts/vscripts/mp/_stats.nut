// Career statistics of the player, not of bots. Their names are defined by the game (_stats_shared), challenges follow them.

const KILOMETER = 39370.1

function main()
{
	Globalize( InitPlayerStats )
	Globalize( UpdatePlayerStat )
	Globalize( UpdatePlayerWeaponStat )
	Globalize( StatsOfScore )
	Globalize( StatsOfMatch )

	file.sources <- {}
	foreach ( name, id in getconsttable().eDamageSourceId )
		file.sources[ id ] <- name
	file.events <- {
		FlagCapture = "flagsCaptured", FlagReturn = "flagsReturned", ControlPointCapture = "hardpointsCaptured", LeechSpectre = "spectreLeeches", KillingSpree = "killingSprees",
		Titanfall = "titanFalls", FirstTitanfall = "titanFallsFirst", RodeoEnemyTitan = "rodeos", GetToChopper = "evacsSurvived", UsedBurnCard_Common = "burnCardsSpent", UsedBurnCard_Rare = "burnCardsSpent"
	}
	file.ways <- { human_melee = "pilotKickMelee", human_execution = "pilotExecution", titan_melee = "titanMelee", titan_step = "titanStepCrush", titan_fall = "titanFallKill", rodeo = "rodeo_total", nuclear_core = "nuclearCore" }

	if ( IsLobby() || IsTrainingLevel() )
		return
	AddCallback_OnClientConnected( StatsBegin )
	AddCallback_PlayerOrNPCKilled( StatsKill )
	AddDamageByCallback( "player", StatsHit )
}

function InitPlayerStats( player ) {}

function UpdatePlayerWeaponStat( player, category, alias, weapon, amount = 1 )
{
	UpdatePlayerStat( player, category, alias, amount, weapon )
}

function UpdatePlayerStat( player, category, alias, amount = 1, weapon = null )
{
	if ( !IsValid( player ) || !player.IsPlayer() || player.IsBot() || !IsValidStat( category, alias, weapon ) )
		return
	local place = GetPersistentStatVar( category, alias, weapon )
	if ( place.find( "%" ) != null )
		place = StatStringReplace( StatStringReplace( place, "%mapname%", GetMapName() ), "%gamemode%", GAMETYPE )
	player.SetPersistentVar( place, player.GetPersistentVar( place ) + amount )
	ChallengeStat( player, category, alias, weapon, amount )
}

function Count( player, category, list, amount = 1, weapon = null )
{
	foreach ( alias in list )
		UpdatePlayerStat( player, category, alias, amount, weapon )
}

function Kind( titan )
{
	local soul = titan.GetTitanSoul()
	return IsValid( soul ) ? GetSoulTitanType( soul ) : ""
}

function StatsBegin( player )
{
	if ( player.IsBot() )
		return
	InitPlayerChallenges( player )
	UpdatePlayerStat( player, "game_stats", "game_joined" )
	thread StatsLife( player )
}

// Shots are counted ten times per second, time and distance once per second
function StatsLife( player )
{
	player.EndSignal( "Disconnected" )
	local place = player.GetOrigin(), weapon = null, clip = 0, step = 0

	while ( true )
	{
		wait 0.1
		local now = player.GetActiveWeapon(), left = IsValid( now ) ? now.GetWeaponPrimaryClipCount() : 0
		if ( IsValid( now ) && now == weapon && left < clip )
			UpdatePlayerStat( player, "weapon_stats", "shotsFired", clip - left, now.GetClassname() )
		weapon = now
		clip = left
		if ( ++step % 10 || !GamePlaying() )
			continue

		local far = Distance( player.GetOrigin(), place ) / KILOMETER, time = [ "hours_total" ], ways = [ "total" ]
		place = player.GetOrigin()
		if ( far > 0.06 )		// respawned somewhere else
			far = 0.0
		if ( !IsAlive( player ) )
			time.append( "hours_dead" )
		else if ( player.IsTitan() )
		{
			time.extend( [ "hours_as_titan", "hours_as_titan_" + Kind( player ) ] )
			ways.extend( [ "asTitan", "asTitan_" + Kind( player ) ] )
		}
		else
		{
			time.append( "hours_as_pilot" )
			ways.append( "asPilot" )
			local how = player.IsWallRunning() ? "wallrunning" : player.IsWallHanging() ? "wallhanging" : player.IsZiplining() ? "ziplining" : player.IsOnGround() ? "" : "inAir"
			time.append( "hours_" + how )
			ways.append( how )
			local soul = player.GetTitanSoulBeingRodeoed()
			if ( IsValid( soul ) )
				ways.append( soul.GetTeam() == player.GetTeam() ? "onFriendlyTitan" : "onEnemyTitan" )
		}
		local hour = 1.0 / 3600
		Count( player, "time_stats", time, hour )
		Count( player, "distance_stats", ways, far )
		UpdatePlayerStat( player, "game_stats", "hoursPlayed", hour )
		if ( IsValid( now ) )
			UpdatePlayerStat( player, "weapon_stats", "hoursUsed", hour, now.GetClassname() )
		foreach ( carried in player.GetMainWeapons() )
			UpdatePlayerStat( player, "weapon_stats", "hoursEquipped", hour, carried.GetClassname() )
	}
}

function StatsHit( victim, damageInfo )		// all pellets of a shot count as one hit
{
	local player = damageInfo.GetAttacker(), type = damageInfo.GetCustomDamageType(), id = damageInfo.GetDamageSourceIdentifier()
	if ( player.IsBot() || victim == player || !( id in file.sources ) )
		return
	if ( "lastHit" in player.s && player.s.lastHit == Time() )
		return
	player.s.lastHit <- Time()
	Count( player, "weapon_stats", [ "shotsHit", type & DF_HEADSHOT ? "headshots" : "", type & DF_CRITICAL ? "critHits" : "" ], 1, file.sources[ id ] )
}

function StatsKill( victim, attacker, damageInfo )
{
	if ( victim.IsPlayer() && !victim.IsBot() )
		StatsDeath( victim, attacker )
	if ( !IsValid( attacker ) || attacker.GetTeam() == victim.GetTeam() )
		return
	if ( attacker.IsNPC() && attacker.IsTitan() && IsValid( attacker.GetBossPlayer() ) )		// the player's Titan without a pilot
		UpdatePlayerStat( attacker.GetBossPlayer(), "kills_stats", attacker.GetBossPlayer().GetPetTitanMode() == eNPCTitanMode.FOLLOW ? "petTitanKillsFollowMode" : "petTitanKillsGuardMode" )
	if ( !attacker.IsPlayer() || attacker.IsBot() )
		return

	local id = damageInfo.GetDamageSourceIdentifier(), way = id in file.sources ? file.sources[ id ] : ""
	local human = victim.IsPlayer(), pilot = human && !victim.IsTitan()
	local kinds = [ "total", human ? "totalPVP" : "totalNPC", attacker.IsTitan() ? "asTitan_" + Kind( attacker ) : "asPilot" ], arms = [ "total" ]
	if ( victim.IsTitan() )
	{
		kinds.extend( [ "totalTitans", attacker.IsTitan() ? "" : "titanKillsAsPilot" ] )
		arms.extend( [ "titansTotal", ( human ? "titans_" : "npcTitans_" ) + Kind( victim ) ] )
	}
	else if ( pilot )
	{
		kinds.extend( [ "pilots", "totalPilots", attacker.IsTitan() ? "pilotKillsAsTitan" : "", victim.pilotEjecting ? "ejectingPilots" : "", victim.IsCloaked( true ) ? "cloakedPilots" : "" ] )
		kinds.extend( [ victim.IsWallRunning() ? "wallrunningPilots" : "", victim.IsWallHanging() ? "wallhangingPilots" : "", damageInfo.GetCustomDamageType() & DF_HEADSHOT ? "pilot_headshots_total" : "" ] )
		arms.extend( [ "pilots", victim.pilotEjecting ? "ejecting_pilots" : "" ] )
	}
	else
	{
		local kind = victim.IsSpectre() ? "spectres" : victim.IsMarvin() ? "marvins" : victim.IsSoldier() ? "grunts" : ""
		kinds.append( kind )
		arms.append( kind )
	}
	kinds.extend( [ attacker.pilotEjecting ? "whileEjecting" : "", attacker.IsCloaked( true ) ? "whileCloaked" : "", attacker.IsWallRunning() ? "whileWallrunning" : "", attacker.IsWallHanging() ? "whileWallhanging" : "" ] )
	if ( way in file.ways )
		kinds.extend( [ file.ways[ way ], !pilot ? "" : way == "human_execution" ? "pilotExecutePilot" : file.ways[ way ] + "Pilot" ] )
	if ( way == "titan_execution" )
		kinds.append( "titanExocution" + GetSoulTitanTypeName( attacker.GetTitanSoul() ) )

	Count( attacker, "kills_stats", kinds )
	Count( attacker, "weapon_kill_stats", arms, 1, way )
}

function StatsDeath( player, attacker )
{
	local kinds = [ "total", player.IsTitan() ? "asTitan_" + Kind( player ) : "asPilot", player.pilotEjecting ? "whileEjecting" : "" ]
	if ( !IsValid( attacker ) || attacker == player )
		kinds.append( "suicides" )
	else if ( attacker.IsPlayer() )
		kinds.extend( [ "totalPVP", attacker.IsTitan() ? "byTitans_" + Kind( attacker ) : "byPilots" ] )
	else if ( attacker.IsNPC() )
		kinds.append( attacker.IsTitan() ? "byNPCTitans_" + Kind( attacker ) : attacker.IsSpectre() ? "bySpectres" : attacker.IsSoldier() ? "byGrunts" : "" )
	Count( player, "deaths_stats", kinds )
}

function StatsOfScore( player, event )
{
	local name = event.GetName()
	if ( name in file.events )
		UpdatePlayerStat( player, "misc_stats", file.events[ name ] )
	if ( name == "FirstTitanfall" )
		UpdatePlayerStat( player, "misc_stats", "titanFalls" )
	if ( name == "FirstStrike" )
		UpdatePlayerStat( player, "kills_stats", "firstStrikes" )
	if ( name == "LeechSpectre" )
		UpdatePlayerStat( player, "misc_stats", "spectreLeechesByMap" )
}

function StatsOfMatch( player )
{
	local side = player.GetTeam() == TEAM_IMC ? "imc" : "militia", won = level.nv.winningTeam == player.GetTeam()
	local place = 0
	foreach ( mate in GetSortedPlayers( GetScoreboardCompareFunc(), player.GetTeam() ) )
	{
		if ( mate == player )
			break
		place++
	}
	local list = [ "game_completed", "game_completed_total", "mode_played_" + GAMETYPE, "games_completed_as_" + side ]
	list.extend( won ? [ "game_won", "mode_won", "mode_won_" + GAMETYPE, "games_won_as_" + side ] : [ "game_lost" ] )
	list.extend( place == 0 ? [ "mvp", "mvp_total", "top3OnTeam" ] : place < 3 ? [ "top3OnTeam" ] : [] )
	if ( GetCinematicMode() )
		list.append( "game_completed_total_campaign" )
	if ( GAMETYPE == ATTRITION && player.GetAssaultScore() >= 100 )
		list.extend( [ "timesScored100AttritionPoints", "timesScored100AttritionPoints_total" ] )
	Count( player, "game_stats", list )
	if ( player.GetTeam() == level.evacTeam )
		UpdatePlayerStat( player, "misc_stats", "evacsAttempted" )

	local deaths = max( 1, player.GetDeathCount() ).tofloat(), pilots = player.GetKillCount()
	KeepRatio( player, "", ( pilots + player.GetTitanKillCount() + player.GetNPCKillCount() ) / deaths, "total" )
	KeepRatio( player, "pvp", pilots / deaths, "totalPVP" )
}

function KeepRatio( player, kind, ratio, alias )		// kills per death: the last ten matches, newest first, and overall
{
	for ( local i = 9; i > 0; i-- )
		player.SetPersistentVar( "kdratio" + kind + "_match[" + i + "]", player.GetPersistentVar( "kdratio" + kind + "_match[" + ( i - 1 ) + "]" ) )
	player.SetPersistentVar( "kdratio" + kind + "_match[0]", ratio )
	player.SetPersistentVar( "kdratio_lifetime" + ( kind == "" ? "" : "_" + kind ), StatToFloat( "kills_stats", alias, null, player ) / max( 1, StatToInt( "deaths_stats", alias, null, player ) ) )
}
