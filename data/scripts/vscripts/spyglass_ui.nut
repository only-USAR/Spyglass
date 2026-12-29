// Runs after the scripts of the menus

// Ranked play was an online service: no invitation to it
PlayerQualifiedForRanked = function( player = null ) { return false }

// No data centers: the main menu asks for the ping all the time
GetDatacenterPing = function()
{
	foreach ( name in [ "DatacenterPC", "DatacenterGamepad" ] )
		GetMenu( "MainMenu" ).GetChild( name ).Hide()
	return 0
}
DataCenterDialog = function( button = null ) {}
GetPlaylistCountDescForWorldTotal = function( playlist ) { return "" }		// number of players online: there are none

// The campaign page of the game: its files still exist, an update only stopped loading them.
// Every chapter can be played at any time.
IncludeFile( "ui/menu_campaign" )
local campaign = __fileScopes[ "ui/menu_campaign" ], footer = __fileScopes[ "ui/_footer" ]
campaign.UpdateCampaignMenuFooter = UpdateFooterButtons
campaign.StartCampaignMatchmaking = function( chapter, _, __, team ) { ClientCommand( "PlayMission " + chapter + " " + team ) }
campaign.OnMapButton_Focus = function( button )
{
	GetMenu( "CampaignMenu" ).GetChild( "FocusDescription" ).SetText( GetMapDescription( button.GetScriptID().tointeger() ) )
}
campaign.OnMapButton_Activate = function( button )
{
	StartCampaignMatchmaking( button.GetScriptID().tointeger(), 0, 0, file.campaignTeam )
	CloseTopMenu()
}
campaign.ShowChapters <- function( side = null )		// with a side: changes the side of the open page
{
	local page = GetMenu( "CampaignMenu" )
	if ( !side )
	{
		file.campaignLevelCount = GetMapCountForPlaylist( "Campaign" )
		DetermineCampaignState()
		AdvanceMenu( page )
	}
	if ( side || file.campaignTeam == TEAM_ANY )
		SetCampaignTeam( side ? side : TEAM_IMC )
	local finished = file.campaignTeam == TEAM_IMC ? "campaignMapFinishedIMC[" : "campaignMapFinishedMCOR["
	foreach ( button in GetElementsByClassname( page, "MapButtonClass" ) )
	{
		local i = button.GetScriptID().tointeger(), name = button.GetChild( "MapName" )
		button.GetChild( "MapImage" ).SetImage( "../ui/menu/campaign_menu/map_button_" + GetPlaylistMapByIndex( "Campaign", i ) )
		name.SetText( GetMapDisplayName( i ) )
		if ( GetPersistentVar( finished + i + "]" ) )		// finished: golden
			name.SetColor( 255, 200, 50, 255 )
		else
			name.SetColor( 204, 234, 255, 255 )
		ShowName( button )
	}
	page.GetChild( "AutoAssignButton" ).SetText( GetCampaignStarted() ? "#RESUME_CAMPAIGN" : "#START_CAMPAIGN" )
	page.GetChild( "MyTeamLogo" ).SetImage( GetTeamImage( file.campaignTeam ) )
	page.GetChild( "MyTeamLogo" ).Show()
	page.GetChild( "MyTeamName" ).SetText( GetTeamName( file.campaignTeam ) )
	page.GetChild( "MyTeamName" ).Show()
}
campaign.ShowName <- function( button )
{
	button.GetChild( "MapNameBG" ).Show()
	button.GetChild( "MapName" ).Show()
}
campaign.OnMapButton_LoseFocus <- function( button ) { delaythread( 0.02 ) ShowName( button ) }		// the game hides the name here
AddMenu( "CampaignMenu", "resource/ui/menus/campaign.menu", "#CAMPAIGN" )
local page = GetMenu( "CampaignMenu" )
campaign.InitCampaignMenu( page )
AddEventHandlerToButtonClass( page, "MapButtonClass", UIE_LOSE_FOCUS, campaign.OnMapButton_LoseFocus.bindenv( campaign ) )
footer.InitFooterButtonsForMenu( page )
AddOldPCFooterButtonHandlers( page )
InitFocusFade( page )

// "Campaign" in the list of modes opens this page
local search = StartMatchmaking, connect = ShowMatchConnectDialog
uiGlobal.chapters <- false
StartMatchmaking = function() : ( search )
{
	uiGlobal.chapters = uiGlobal.activeMenu == GetMenu( "ClassicMenu" ) && uiGlobal.playlistList.GetListSelectedItem().GetScriptID() == "Campaign"
	if ( !uiGlobal.chapters )
		search()
}
ShowMatchConnectDialog = function() : ( connect )
{
	if ( !uiGlobal.chapters )
		return connect()
	uiGlobal.chapters = false
	__fileScopes[ "ui/menu_campaign" ].ShowChapters()
}

// Choice of the side: in the lobby for all modes, on the campaign page for the campaign, in a match lobby for the next match
uiGlobal.side <- null
local update = footer.UpdateFooters
footer.UpdateFooters = function( data ) : ( update )
{
	if ( uiGlobal.activeMenu == GetMenu( "CampaignMenu" ) )
	{
		data.pc.append( { label = "#BACK", func = PCBackButton_Activate } )
		data.gamepad.append( { label = "#B_BUTTON_BACK" } )
	}
	local label = SideLabel()
	if ( label )
	{
		data.pc.append( { label = label, func = SideButton } )
		data.gamepad.append( { label = "%[STICK2]% ^798B9800" + label } )
	}
	update.call( this, data )
}

function SideLabel()
{
	local menu = uiGlobal.activeMenu, side = null
	if ( !menu || !IsFullyConnected() || !IsLobby() || IsPrivateMatch() )
		return null
	if ( menu == GetMenu( "CampaignMenu" ) )
		side = __fileScopes[ "ui/menu_campaign" ].file.campaignTeam
	else if ( menu != GetMenu( "LobbyMenu" ) && menu != GetMenu( "ClassicMenu" ) )
		return null
	else if ( GetLobbyTypeScript() == eLobbyType.MATCH )
		return IsCoopMatch() ? null : "Switch Teams"
	else
	{
		if ( uiGlobal.side == null )
			uiGlobal.side = GetPersistentVarAsInt( "chosenSide" )
		side = uiGlobal.side
	}
	return "Side: " + ( side == TEAM_IMC ? "IMC" : side == TEAM_MILITIA ? "Militia" : "Any" )
}

function SideButton( button )
{
	if ( !SideLabel() )
		return
	EmitUISound( "Menu_GameSummary_ScreenSlideIn" )
	if ( uiGlobal.activeMenu == GetMenu( "CampaignMenu" ) )
	{
		local campaign = __fileScopes[ "ui/menu_campaign" ]
		campaign.ShowChapters( GetEnemyTeam( campaign.file.campaignTeam ) )
	}
	else if ( GetLobbyTypeScript() == eLobbyType.MATCH )
		return ClientCommand( "SwitchTeams" )
	else
	{
		uiGlobal.side = uiGlobal.side == TEAM_IMC ? TEAM_MILITIA : uiGlobal.side == TEAM_MILITIA ? 0 : TEAM_IMC
		ClientCommand( "ChooseSide " + uiGlobal.side )
	}
	UpdateFooterButtons()
}
RegisterButtonPressedCallback( BUTTON_STICK_RIGHT, SideButton )

function WatchSide()		// the lobby opens before the connection is complete
{
	local last = null
	while ( true )
	{
		while ( !uiGlobal.activeMenu )
			WaitSignal( uiGlobal.signalDummy, "ActiveMenuChanged" )
		local label = SideLabel()
		if ( label != last )
			UpdateFooterButtons()
		last = label
		wait 0
	}
}
thread WatchSide()
