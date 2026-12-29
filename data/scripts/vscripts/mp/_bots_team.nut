// Pilot bots, strategy: every few seconds each team checks the match and gives tasks to the nearest bots.
// The player counts as a member: bots do what the player leaves open.

function main()
{
	Globalize( BotNumber )
	thread BotCommand( TEAM_IMC )
	thread BotCommand( TEAM_MILITIA )
}

function BotCommand( team )
{
	while ( true )
	{
		wait RandomFloat( 1.5, 2.5 )
		if ( GetGameState() == eGameState.Playing || GetGameState() == eGameState.SuddenDeath )
			try BotPlan( team )
			catch ( mistake )
				printl( "BOT ERROR " + mistake )
	}
}

function BotPlan( team )
{
	local free = []
	foreach ( player in GetPlayerArrayOfTeam( team ) )
		if ( IsAlive( player ) && "bot" in player.s )
			free.append( player )
	if ( GAMETYPE == CAPTURE_POINT )
		PlanPoints( team, free )
	else if ( GAMETYPE == CAPTURE_THE_FLAG )
		PlanFlags( team, free )
	PlanHunt( team, free )
}

function BotNumber( team, place, radius )		// living pilots and Titans of a team near a place
{
	local n = 0
	foreach ( player in GetPlayerArrayOfTeam( team ) )
		if ( IsAlive( player ) && Distance( player.GetOrigin(), place ) < radius )
			n++
	return n
}

function Give( free, number, kind, place, what = null )		// whoever has the task keeps it if possible
{
	foreach ( player in GetPlayerArrayOfTeam( free.len() ? free[0].GetTeam() : TEAM_UNASSIGNED ) )
		if ( !player.IsBot() && IsAlive( player ) && Distance( player.GetOrigin(), place ) < 1000 )
			number--
	for ( ; number > 0 && free.len(); number-- )
	{
		local best = 0, least = 1000000.0
		foreach ( i, player in free )
		{
			local task = player.s.bot.task, far = Distance( player.GetOrigin(), place )
			if ( task && task.kind == kind && task.what == what )
				far = far * 0.5 - 500.0
			if ( ArrayContains( player.s.bot.type.jobs, kind ) )
				far -= 700.0
			if ( far < least )
			{
				least = far
				best = i
			}
		}
		local mind = free[ best ].s.bot
		if ( !mind.task || mind.task.kind != kind || mind.task.what != what )
		{
			mind.goalUntil = 0.0		// new task: choose the destination again
			mind.post = null
			mind.waited = 0.0
		}
		mind.task = { kind = kind, what = what, place = place }
		free.remove( best )
	}
}

// Hardpoint: hold two. First those under attack, then the next one to capture, then one guard for each quiet one.
function PlanPoints( team, free )
{
	local other = GetOtherTeam( team ), own = [], targets = [], all = free.len()
	foreach ( point in GetHardpoints() )
	{
		local place = point.s.trigger.GetOrigin(), enemies = BotNumber( other, place, 1300 ), near = 0.0
		foreach ( player in free )
			near += Distance( player.GetOrigin(), place )
		local entry = { point = point, place = place, enemies = enemies, value = near / max( 1, all ) + enemies * 500 }
		if ( point.GetTeam() == team )
			own.append( entry )
		else
			targets.append( entry )
	}
	targets.sort( function( a, b ) { return a.value > b.value ? 1 : a.value < b.value ? -1 : 0 } )

	foreach ( entry in own )
		if ( entry.enemies )
			Give( free, min( entry.enemies + 1, 3 ), "hold", entry.place, entry.point )
	if ( own.len() < 2 && targets.len() )
		Give( free, ( all + 1 ) / 2, "take", targets[0].place, targets[0].point )
	foreach ( entry in own )
		if ( !entry.enemies )
			Give( free, 1, "hold", entry.place, entry.point )
	foreach ( entry in targets )
		Give( free, 2, "take", entry.place, entry.point )
	foreach ( entry in own )
		Give( free, 1, "hold", entry.place, entry.point )
}

// Capture the Flag: recover the own flag, bring the other one home, one or two defend, the rest attacks
function PlanFlags( team, free )
{
	local other = GetOtherTeam( team ), mine = GetFlagForTeam( team ), theirs = GetFlagForTeam( other ), all = free.len()
	if ( !IsValid( mine ) || !IsValid( theirs ) )
		return
	local home = GetFlagSpawnOriginForTeam( team ), base = GetFlagSpawnOriginForTeam( other )
	if ( !IsFlagHome( mine ) )
	{
		local place = mine.GetOrigin()
		Give( free, ( all + 1 ) / 2, "return", mine.GetParent() ? place + ( base - place ) * 0.3 : place, mine )		// cut off the carrier
	}
	local carrier = theirs.GetParent()
	if ( IsValid( carrier ) )
	{
		foreach ( i, player in free )
			if ( player == carrier )
			{
				player.s.bot.task = { kind = "home", what = theirs, place = home }
				free.remove( i )
				break
			}
		Give( free, 2, "escort", carrier.GetOrigin(), carrier )
	}
	Give( free, IsFlagHome( mine ) ? 1 + all / 5 : 0, "hold", home, mine )
	Give( free, carrier ? 1 : all, "fetch", theirs.GetOrigin(), theirs )
}

// Other modes, and everyone without a task: groups of three towards the enemies, the first one with the player
function PlanHunt( team, free )
{
	foreach ( player in GetPlayerArrayOfTeam( team ) )
		if ( !player.IsBot() && IsAlive( player ) && free.len() > 1 )
			for ( local n = 0; n < 2 && free.len(); n++ )
				Give( free, 2, "with", player.GetOrigin(), player )		// the player counts as one
	if ( !free.len() )
		return

	local other = GetOtherTeam( team ), enemies = GetPlayerArrayOfTeam( other ), crowds = []
	if ( GAMETYPE == ATTRITION )
		enemies.extend( GetNPCArrayEx( "any", other, Vector( 0, 0, 0 ), 30000 ) )
	foreach ( enemy in enemies )
	{
		if ( !IsAlive( enemy ) || enemy.IsPlayer() && enemy.IsCloaked( true ) )
			continue
		local place = enemy.GetOrigin(), weight = enemy.IsPlayer() ? 1.0 : 0.4, found = false
		foreach ( crowd in crowds )
			if ( Distance( crowd.place, place ) < 900 )
			{
				crowd.weight += weight
				found = true
				break
			}
		if ( !found )
			crowds.append( { place = place, weight = weight + 1.0 } )
	}
	while ( free.len() && crowds.len() )
	{
		local first = free[0], best = null, value = -1.0, task = first.s.bot.task
		foreach ( crowd in crowds )
		{
			local v = crowd.weight / ( 1500.0 + Distance( first.GetOrigin(), crowd.place ) ) * RandomFloat( 0.7, 1.0 )
			if ( task && task.kind == "hunt" && Distance( task.place, crowd.place ) < 1200 )
				v *= 1.6
			if ( v > value )
			{
				value = v
				best = crowd
			}
		}
		best.weight *= 0.5		// the next group chooses another place
		Give( free, 3, "hunt", best.place )
	}
}
