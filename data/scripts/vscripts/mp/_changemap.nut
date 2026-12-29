// Map changes. The game asked its online service for the next server; here the next map always runs on this one.

function main()
{
	Globalize( GetPartyLeader )
	Globalize( GetPartyMembers )
	Globalize( SendPlayersToPartyScreen )
	Globalize( ToMatchLobby )
	Globalize( GetLastServerMap )
	Globalize( GetLastServerGameMode )

	local root = getroottable()
	root.IsMatchmakingServer = function() { return true }
	root.Matchmaking_MayProceedToGame = function() { return true }
	root.ServerHasDLCMapGroupEnabled = function( group ) { return true }
	root.GetRequestedNextMapForAnyPlayer = function() { return KeptText( "wantedMap" ) }
	root.SendAllPlayersToMatchmaking = function() { ToMatchLobby( GetConVarString( "match_playlist" ) ) }
	root.SendAllPlayersToPrivateMatch = function() { ToMatchLobby( "private_match" ) }
	root.SendAllPlayersToCoopMatch = function( map, closed ) { ToMatchLobby( "coop", map ) }
	root.SendPlayerToTraining = function( player ) { GameRules.ChangeMap( "mp_npe", "at" ) }
	foreach ( name in [ "AbortMatchSearchesForPlayer", "AbortPrivateMatchSearchesForPlayer", "AbortTrainingSearchesForPlayer", "NoteLobbyState", "RefreshPlayerSkillRatings" ] )
		root[ name ] = function( ... ) {}

	FillWithBots( 0 )

	if ( !IsLobby() )
		return
	local init = InitPersistentData			// everything is unlocked from the start
	root.InitPersistentData = function( player ) : ( init )
	{
		init( player )
		if ( player.IsBot() )
			return
		player.SetPersistentVar( "xp", GetXPForLevel( MAX_LEVEL ) )
		player.SetPersistentVar( "gen", MAX_GEN )
		player.XPChanged()
	}
	IncludeFile( "_ranked_shared" )
	IncludeFile( "mp/_ranked" )
	AddClientCommandCallback( "ChooseSide", ChooseSide )
	AddClientCommandCallback( "SwitchTeams", SwitchTeams )
	AddClientCommandCallback( "SetCampaignTeam", ChooseCampaign )
	AddClientCommandCallback( "PlayMission", PlayMission )
	MarkTeamsAsBalanced_Off()
	if ( GetLobbyType() != "game" )
		return
	root.MarkTeamsAsBalanced_Off = function() {}		// team names and colours are shown at once, not only in the last ten seconds
	thread PlayersArrive()
}

// Opens the match lobby: players, map, mode, countdown
function ToMatchLobby( playlist, map = "" )
{
	KeepText( "wantedMap", map )
	SetCurrentPlaylist( playlist )
	SetSetting( "match_searching", "0" )
	SetSetting( "sv_lobbyType", "1" )
	GameRules.ChangeMap( "mp_lobby", GameRules.GetGameMode() )
}

// Leaves a match or its lobby
function SendPlayersToPartyScreen( players )
{
	SetSetting( "sv_lobbyType", "0" )
	KeepText( "team", "" )
	GameRules.ChangeMap( "mp_lobby", GameRules.GetGameMode() )
	return players
}

function PlayersArrive()
{
	SetPlaylistVarOverride( "lobby_countdown_min", KeptText( "played" ) == "" ? "30" : "60" )			// enough time for the summary
	KeepText( "played", "" )
	local person = null
	while ( !person )
	{
		wait 0
		foreach ( player in GetPlayerArray() )
			if ( !player.IsBot() && player.hasConnected )
				person = player
	}
	if ( GetCinematicMode() )
		NextMission( person )
	else if ( person.GetPersistentVar( "chosenSide" ) && !IsCoopMatch() )
		KeepText( "team", person.GetPersistentVar( "chosenSide" ).tostring() )
	if ( KeptText( "team" ) != "" )
		person.SetTeam( KeptText( "team" ).tointeger() )
	MarkTeamsAsBalanced_On()

	local others = GetCurrentPlaylistVarInt( "max players", 12 ) - 1
	for ( local i = 1; i <= others; i++ )
	{
		wait RandomFloat( 0.1, 0.8 )
		FillWithBots( i )
	}
	while ( !IsCoopMatch() )		// after a change of sides a bot restores the balance
	{
		wait 0.5
		foreach ( player in GetPlayerArray() )
			KeepText( player == person ? "team" : player.GetPlayerName(), player.GetTeam().tostring() )
		local more = GetTeamPlayerCount( TEAM_IMC ) - GetTeamPlayerCount( TEAM_MILITIA )
		if ( abs( more ) > 1 )
			foreach ( player in GetPlayerArrayOfTeam( more > 0 ? TEAM_IMC : TEAM_MILITIA ) )
				if ( player.IsBot() )
				{
					player.TrueTeamSwitch()
					break
				}
	}
}

// Side of the player: for all modes (0 = any), for the next match, for the campaign
function ChooseSide( player, team )
{
	player.SetPersistentVar( "chosenSide", team.tointeger() )
	return true
}

function SwitchTeams( player )
{
	if ( GetLobbyType() != "game" || IsCoopMatch() )
		return true
	player.TrueTeamSwitch()
	if ( GetCinematicMode() )
		ChooseCampaign( player, player.GetTeam() )
	return true
}

function ChooseCampaign( player, team )
{
	player.SetPersistentVar( "campaignTeam", team.tointeger() )
	return true
}

function PlayMission( player, chapter, team )
{
	ChooseCampaign( player, team )
	player.SetPersistentVar( "campaignStarted", true )
	KeepText( "team", team )
	KeepText( "mission", chapter )
	SetSetting( "match_playlist", "Campaign" )
	ToMatchLobby( "Campaign" )
	return true
}

// Campaign: the chosen chapter, then the following ones; after the last one the first chapter of the other side
function NextMission( person )
{
	local mission = KeptText( "mission" )
	if ( mission == "" )
	{
		if ( KeptText( "lastMap" ) != GetCurrentPlaylistMapByIndex( CAMPAIGN_LEVEL_COUNT - 1 ) )
			return
		ChooseCampaign( person, GetOtherTeam( KeptText( "team" ).tointeger() ) )
		KeepText( "team", person.GetPersistentVar( "campaignTeam" ).tostring() )
		mission = "0"
	}
	KeepText( "mission", "" )
	local before = mission.tointeger() - 1
	KeepText( "lastMap", before < 0 ? "" : GetCurrentPlaylistMapByIndex( before ) )
	KeepText( "lastMode", before < 0 ? "" : GetCurrentPlaylistGamemodeByIndex( before ) )
}

function GetPartyLeader( player )
{
	return player
}

function GetPartyMembers( player )
{
	return [ player ]
}

function GetLastServerMap()
{
	return KeptText( "lastMap" )
}

function GetLastServerGameMode()
{
	return KeptText( "lastMode" )
}
