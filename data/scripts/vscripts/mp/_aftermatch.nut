// End of a match: experience, credits, campaign progress and the data of the summary

function main()
{
	Globalize( CodeCallback_MatchIsOver )
	Globalize( SendAllPlayersToPartyScreen )

	AddCallback_OnClientConnected( MatchBegins )
	SetOnScoreEventFunc( ScoreGivesXP )
}

function MatchBegins( player )
{
	if ( player.IsBot() || IsTrainingLevel() )
		return
	InitXP( player )
	player.SetPersistentVar( "bm.previousCoinCount", player.GetPersistentVar( "bm.coinCount" ) )
	for ( local i = 0; i < eCoinRewardType._NUM_TYPES; i++ )
		foreach ( list in [ "bm.coin_rewards[", "bm.coin_reward_counts[" ] )
			player.SetPersistentVar( list + i + "]", 0 )
}

function ScoreGivesXP( player, event )
{
	if ( player.IsBot() )
		return
	StatsOfScore( player, event )
	if ( event.GetPointValue() > 0 )
		AddXP( event.GetPointValue(), player, event.GetXPType() )
}

function CodeCallback_MatchIsOver()
{
	if ( level.endingMatch )
		return
	level.endingMatch = true
	KeepText( "played", "yes" )
	SaveMatch()
	GameRules.ChangeMap( "mp_lobby", GAMETYPE )
}

// Frontier Defense ends in the private lobby
function SendAllPlayersToPartyScreen()
{
	SaveMatch()
	SendPlayersToPartyScreen( GetPlayerArray() )
}

function SaveMatch()
{
	foreach ( player in GetPlayerArray() )
		if ( !player.IsBot() )
		{
			SaveScoreboard( player )
			SaveStars( player )
			SaveCoop( player )
			SaveCampaign( player )
			StatsOfMatch( player )
			SaveCredits( player )
			local played = "gameStats.modesPlayed[" + GAMETYPE + "]"
			player.SetPersistentVar( "gameStats.previousModesPlayed[" + GAMETYPE + "]", player.GetPersistentVar( played ) )
			player.SetPersistentVar( played, player.GetPersistentVar( played ) + 1 )
		}
}

// Experience above the maximum level becomes credits
function SaveCredits( player )
{
	if ( IsPrivateMatch() )
		return
	AddCoins( player, COIN_REWARD_MATCH_COMPLETION, eCoinRewardType.MATCH_COMPLETION )
	if ( level.nv.winningTeam == player.GetTeam() )
	{
		AddCoins( player, COIN_REWARD_MATCH_VICTORY, eCoinRewardType.MATCH_VICTORY )
		if ( player.GetPersistentVar( "lastDayWon" ) != Daily_GetDay() )
			AddCoins( player, COIN_REWARD_FIRST_WIN_OF_DAY, eCoinRewardType.FIRST_WIN_OF_DAY )
		player.SetPersistentVar( "lastDayWon", Daily_GetDay() )
	}
	local xp = 0
	for ( local i = 0; i < XP_TYPE._NUM_TYPES; i++ )
		xp += player.GetPersistentVar( "xp_match[" + i + "]" )
	AddCoins( player, min( xp, MAX_XP_TO_COINS_AMOUNT ), eCoinRewardType.MAX_LEVEL_CONVERSION )
}

function SaveScoreboard( player )
{
	local save = function( key, value ) : ( player ) { player.SetPersistentVar( "savedScoreboardData." + key, value ) }
	save( "gameMode", PersistenceGetEnumIndexForItemName( "gameModes", GAMETYPE ) )
	save( "map", PersistenceGetEnumIndexForItemName( "maps", GetMapName() ) )
	save( "campaign", GetCinematicMode() > 0 )
	save( "privateMatch", IsPrivateMatch() )
	save( "playerTeam", player.GetTeam() )
	save( "maxTeamPlayers", GetCurrentPlaylistVarInt( "max players", 12 ) / 2 )

	foreach ( name, team in { IMC = TEAM_IMC, MCOR = TEAM_MILITIA } )
	{
		local list = GetSortedPlayers( GetScoreboardCompareFunc(), team )
		save( "score" + name, GameRules.GetTeamScore( team ) )
		save( "numPlayers" + name, min( list.len(), 8 ) )
		foreach ( i, other in list )
		{
			if ( i > 7 )
				break
			if ( other == player )
				save( "playerIndex", i )
			local row = {
				name = other.GetPlayerName(), xuid = "", level = other.GetLevel(), gen = other.GetGen(),
				score_kills = other.GetKillCount(), score_titanKills = other.GetTitanKillCount(), score_npcKills = other.GetNPCKillCount(), score_assists = other.GetAssistCount(),
				score_deaths = other.GetDeathCount(), score_assault = other.GetAssaultScore(), score_defense = other.GetDefenseScore(), score_total = other.GetScore()
			}
			foreach ( key, value in row )
				save( "players" + name + "[" + i + "]." + key, value )
		}
	}
}

// Up to three stars for the best score per mode and map
function SaveStars( player )
{
	local assault = player.GetAssaultScore()
	local scores = { at = assault, ctf = assault, mfd = assault, cp = assault + player.GetDefenseScore(), tdm = player.GetKillCount(), lts = player.GetTitanKillCount(), coop = 0 }
	if ( IsPrivateMatch() || !( GAMETYPE in scores ) )
		return
	if ( GAMETYPE == COOPERATIVE )
		scores.coop = level.nv.TDCurrentTeamScore
	local map = "mapStars[" + GetMapName() + "].", mode = "[" + GAMETYPE + "]"
	local before = player.GetPersistentVar( map + "bestScore" + mode )
	player.SetPersistentVar( map + "previousBestScore" + mode, before )
	player.SetPersistentVar( map + "bestScore" + mode, max( before, scores[ GAMETYPE ] ) )
}

// Summary of Frontier Defense
function SaveCoop( player )
{
	if ( GAMETYPE != COOPERATIVE )
		return
	local save = function( key, value ) : ( player ) { player.SetPersistentVar( "savedCoopData." + key, value ) }
	local score = level.nv.TDCurrentTeamScore, stars = 0
	foreach ( need in GetStarScoreRequirements( COOPERATIVE, GetMapName() ) )
		if ( score >= need )
			stars++
	save( "completedWaves", level.nv.winningTeam == player.GetTeam() ? level.nv.TDNumWaves : level.lastWaveIdx )
	save( "totalWaves", level.nv.TDNumWaves )
	save( "gameDuration", GameTime.Seconds() )
	save( "harvesterHealth", ( Generator_GetHealthRatio() * 100 ).tointeger() )
	save( "retriesUsed", Coop_GetMaxAllowedRestarts() - Coop_GetNumRestartsLeft() )
	save( "starsEarned", stars )

	local event = getconsttable().eCoopTeamScoreEvents, earned = level.coopScoreEventsPointsEarned
	foreach ( name, key in { EnemiesKilled = event.enemies_killed, WavesCompletedBonus = event.wave_complete, FinalWaveCompletedBonus = event.final_wave_complete, FlawlessWaveBonus = event.flawless_wave, HarvesterHealth = event.harvester_health, RetriesBonus = event.retry_bonus } )
	{
		save( "teamScore." + name.slice( 0, 1 ).tolower() + name.slice( 1 ), earned[ key ] )
		save( "teamScore.max" + name, level.coopEOGScoreEventMaxValues[ key ] )
	}
	save( "teamScore.retriesBonus", earned[ event.retry_bonus ] + earned[ event.retries_bonus ] )
	save( "teamScore.teamScore", score )

	SaveKills( save, "militiaKillCounts", 0 )
	for ( local i = 1; i <= COOP_MAX_PLAYER_COUNT; i++ )
	{
		local other = GetEntByIndex( i ), key = "players[" + ( i - 1 ) + "]."
		save( key + "name", IsValid( other ) && other.IsPlayer() ? other.GetPlayerName() : "" )
		save( key + "entityIndex", i )
		SaveKills( save, key + "enemyType", i )
	}
}

// Kills by type of enemy; types with a bubble shield count as their normal type
function SaveKills( save, key, index )
{
	local type = getconsttable().eCoopAIType, kills = level.killHistory[ index ]
	for ( local i = 0; i <= type.grunt; i++ )
	{
		local more = i == type.grunt ? kills[ type.bubbleShieldGrunt ] : i == type.spectre ? kills[ type.bubbleShieldSpectre ] : [ 0, 0 ]
		save( key + "[" + i + "].killCount", kills[ i ][0] + more[0] )
		save( key + "[" + i + "].turretKillCount", kills[ i ][1] + more[1] )
	}
}

function SaveCampaign( player )
{
	if ( !GetCinematicMode() )
		return
	local side = player.GetTeam() == TEAM_IMC ? "IMC" : "MCOR"
	for ( local i = 0; i < CAMPAIGN_LEVEL_COUNT; i++ )
		if ( GetCurrentPlaylistMapByIndex( i ) == GetMapName() )
		{
			player.SetPersistentVar( "campaignMapFinished" + side + "[" + i + "]", true )
			if ( level.nv.winningTeam == player.GetTeam() )
				player.SetPersistentVar( "campaignMapWon" + side + "[" + i + "]", true )
			player.SetPersistentVar( "desiredCampaignMapIndex[" + ( side == "IMC" ? 0 : 1 ) + "]", ( i + 1 ) % CAMPAIGN_LEVEL_COUNT )
		}
	local before = player.GetPersistentVar( "campaignLevelsFinished" + side )
	local done = side == "IMC" ? CampaignLevelsComplete_IMC( player ) : CampaignLevelsComplete_MIL( player )
	player.SetPersistentVar( "campaignLevelsFinished" + side, done )
	player.SetPersistentVar( "campaignFinished" + side + "justNow", done == CAMPAIGN_LEVEL_COUNT && before < done )
}
