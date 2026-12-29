// Titan timer of retail: the client shows when the next Titan is ready

const TITAN_NOT_AVAILABLE = 1000000

function main()
{
	Globalize( InitTitanBuildRule )
	Globalize( StartTitanBuildProgress )
	Globalize( ResetTitanBuildCompleteCondition )
	Globalize( ForceTitanBuildComplete )
	Globalize( TitanDeployed )
	Globalize( GetRemain )
	Globalize( DecrementBuild )
	Globalize( DecrementBuildTimer )
	Globalize( AddTitanBuildPoint )
	Globalize( SetTitanRespawnTimer )

	RegisterSignal( "TitanTimer" )
}

function InitTitanBuildRule( player )
{
	player.Signal( "TitanTimer" )
	player.SetTitanBuildStarted( false )
	player.SetTitanReady( false )
	player.SetNextTitanRespawnAvailable( TITAN_NOT_AVAILABLE )
}

function StartTitanBuildProgress( player, now = false )
{
	if ( level.nv.titanAvailability == eTitanAvailability.Never )
		return
	if ( level.nv.titanAvailability == eTitanAvailability.Once && player.titansBuilt > 0 )
		return
	if ( player.IsTitanBuildStarted() || player.IsTitanReady() || player.IsTitanDeployed() )
		return

	player.SetTitanBuildStarted( true )
	player.SetNextTitanRespawnAvailable( now ? Time() : Time() + GetTitanBuildTime( player ) )
	thread TimerThink( player )
}

function TimerThink( player )
{
	player.EndSignal( "Disconnected" )
	player.Signal( "TitanTimer" )
	player.EndSignal( "TitanTimer" )

	while ( Time() < player.GetNextTitanRespawnAvailable() )
		wait 0

	player.SetTitanBuildStarted( false )
	player.SetTitanReady( true )
}

function ResetTitanBuildCompleteCondition( player, now = false )
{
	if ( player.IsTitanBuildStarted() )
		player.SetNextTitanRespawnAvailable( now ? Time() : Time() + GetTitanBuildTime( player ) )
}

function ForceTitanBuildComplete( player )
{
	if ( player.IsTitanReady() )
		return
	player.SetTitanBuildStarted( false )
	StartTitanBuildProgress( player, true )
}

function TitanDeployed( player )
{
	player.Signal( "TitanTimer" )
	thread CountTitan( player )
	player.SetTitanDeployed( true )
	player.SetTitanBuildStarted( false )
	player.SetTitanReady( false )
	player.SetNextTitanRespawnAvailable( TITAN_NOT_AVAILABLE )
}

function CountTitan( player )	// one frame later: the announcement still checks whether this is the first Titan
{
	player.EndSignal( "Disconnected" )
	WaitEndFrame()
	player.titansBuilt++
}

function GetRemain( player )
{
	return player.IsTitanBuildStarted() ? player.GetNextTitanRespawnAvailable() - Time() : -1
}

function DecrementBuild( player, amount )
{
	if ( player.IsTitanBuildStarted() )
		player.SetNextTitanRespawnAvailable( player.GetNextTitanRespawnAvailable() - amount )
}

// Kills and damage shorten the wait for the core while in a Titan, otherwise for the next Titan
function DecrementBuildTimer( player, amount )
{
	if ( player.IsTitan() )
		DecrementBuildCondition( player, amount )
	else
		DecrementBuild( player, amount )
}

function AddTitanBuildPoint( player, event ) {}

function SetTitanRespawnTimer( player, seconds )
{
	player.SetNextTitanRespawnAvailable( seconds >= 999999 ? TITAN_NOT_AVAILABLE : Time() + seconds )
}
