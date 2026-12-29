// Pilot bots, destinations: where a bot goes in each mode

function main()
{
	Globalize( BotGoal )
	Globalize( BotStands )
	Globalize( BotLob )
	Globalize( BotLeavesTitan )
	Globalize( BotShipWaits )
	Globalize( PlaceTurret )
}

function BotGoal( player, mind )
{
	mind.hurry = false
	mind.near = 120.0
	mind.goalUntil = Time() + RandomFloat( 6, 14 )

	local place = null
	if ( GetGameState() == eGameState.Epilogue )
		place = GoalEvac( player, mind )
	else if ( GAMETYPE == MARKED_FOR_DEATH || GAMETYPE == MARKED_FOR_DEATH_PRO )
		place = GoalMark( player, mind )
	else if ( GAMETYPE == COOPERATIVE )
		place = GoalHarvester( player, mind )
	else if ( mind.task )
		place = GoalTask( player, mind, mind.task )
	mind.goal = place ? place : GoalHunt( player )
}

// Carries out the task from the team
function GoalTask( player, mind, task )
{
	local place = task.place, far = Distance( player.GetOrigin(), place )
	switch ( task.kind )
	{
		case "take":
			if ( !IsValid( task.what ) )
				return null
			mind.goalUntil = Time() + RandomFloat( 1.5, 3 )
			if ( player.IsTitan() )		// a Titan holds a hardpoint alone; leaves it only if it does not fit in
			{
				if ( far > 900 || player.GetHardpointEntity() == task.what )
					mind.waited = 0.0
				else if ( !mind.waited )
					mind.waited = Time() + 4.0
				else if ( Time() > mind.waited )
					BotLeavesTitan( player, mind, far, 1000 )
				return Around( place, 100 )
			}
			if ( Time() < mind.foot )		// back into the Titan when the hardpoint is captured
				mind.foot = Time() + 6.0
			if ( far > 1100 )
				return place
			local enemies = task.what.GetHardpointPlayerCount( GetOtherTeam( player.GetTeam() ) ), zone = task.what.s.trigger.GetBoundingMaxs()
			if ( enemies && far > 450 && !mind.waited )		// enemies inside: waits some seconds for others, throws a grenade first
			{
				mind.waited = Time() + ( BotNumber( player.GetTeam(), place, 1300 ) > enemies ? 0.0 : RandomFloat( 3, 7 ) )
				BotLob( player, mind, place )
				if ( Time() < mind.waited && BotStands( player, mind, player.GetOrigin(), 500.0, place ) )
				{
					mind.post = mind.goalUntil = mind.waited
					return null
				}
			}
			mind.hurry = task.what.GetTeam() != player.GetTeam()
			return BotStands( player, mind, place, min( zone.x, zone.y ) * 0.85 ) ? null : Around( place, min( zone.x, zone.y ) * 0.5 )

		case "hold":
			if ( player.IsTitan() )
				return Around( place, 600 )
			if ( far > 1500 )
				return place
			return BotStands( player, mind, place, 800.0 ) ? null : Around( place, 400 )

		case "fetch":
			mind.goalUntil = Time() + 2.0
			if ( !IsValid( task.what ) )
				return null
			if ( player.IsTitan() )
				return BotLeavesTitan( player, mind, far, 900 ) ? place : Around( place, 600 )
			mind.hurry = far < 1800
			mind.near = 10.0
			return task.what.GetOrigin()

		case "return":
			mind.goalUntil = Time() + 1.5
			if ( player.IsTitan() && IsValid( task.what ) && !task.what.GetParent() )
				BotLeavesTitan( player, mind, far, 700 )
			mind.hurry = far < 700
			mind.near = 10.0
			return place

		case "home":
			mind.goalUntil = Time() + 2.0
			mind.hurry = true
			mind.near = 10.0
			return place

		case "escort":
		case "with":
			mind.goalUntil = Time() + RandomFloat( 2, 4 )
			if ( !IsAlive( task.what ) )
				return null
			place = task.what.GetOrigin()
			if ( !player.IsTitan() && far < 700 && task.what.GetVelocity().Length() < 60 && BotStands( player, mind, place, 500.0 ) )		// the player stands still: cover the position
			{
				mind.post = mind.goalUntil = Time() + RandomFloat( 3, 6 )
				return null
			}
			return Around( place + task.what.GetViewVector() * 350, 300 )		// the player moves: stay ahead

		case "hunt":
			if ( !player.IsTitan() && far < 3500 && mind.type.far > 900 && RandomFloat( 0, 1 ) < ( mind.type.far > 1500 ? 0.8 : 0.4 ) && BotStands( player, mind, place, 2500.0 ) )		// long-range weapons prefer high positions
				return null
			if ( !player.IsTitan() && far < 1500 && CoinFlip() && BotStands( player, mind, far < 700 ? place : player.GetOrigin(), 600.0, far < 700 ? null : place ) )		// waits for the enemy
			{
				mind.post = mind.goalUntil = Time() + RandomFloat( 5, 11 )
				return null
			}
			if ( player.IsTitan() && RandomInt( 40 ) == 0 )
				BotLeavesTitan( player, mind, 0, 1 )
			return Around( place, 800 )
	}
	return null
}

// Holds a position with a view of the approach; false = none found
function BotStands( player, mind, place, radius, from = null )
{
	local least = 1000000.0
	if ( !from ) foreach ( enemy in GetPlayerArrayOfTeam( GetOtherTeam( player.GetTeam() ) ) )
	{
		local far = Distance( enemy.GetOrigin(), place ) * RandomFloat( 0.7, 1.3 )
		if ( IsAlive( enemy ) && far > 300 && far < least )
		{
			least = far
			from = enemy.GetOrigin()
		}
	}
	if ( !from || !player.BotPost( place, from, radius ) )
		return false
	mind.post = Time() + RandomFloat( 7, 14 ) * mind.type.stay * ( 1.0 - 2.0 * mind.nerve )
	mind.duck = RandomFloat( -0.2, 0.2 ) > mind.nerve
	mind.goalUntil = mind.post
	return true
}

function BotLob( player, mind, place )		// throws a grenade there if one is due
{
	if ( Time() > mind.grenade && !BotCarriesMines( player ) && Distance( player.GetOrigin(), place ) < 1300 )
		mind.lob = place
}

// Leaves the Titan for a place it cannot reach; the Titan guards meanwhile
function BotLeavesTitan( player, mind, far, near )
{
	if ( far > near || IsTitanEliminationBased() || Time() < mind.foot || mind.visible || player.GetDoomedState() || Time() - mind.hurt < 4.0 )
		return false
	mind.foot = Time() + RandomFloat( 12, 25 )
	CodeCallback_ClientCommand( player, [ "TitanDisembark" ] )
	if ( far && player.GetPetTitanMode() == eNPCTitanMode.FOLLOW )
		mind.guard = Time() + 3.0
	return true
}

function Around( place, radius )
{
	return place + Vector( RandomFloat( -radius, radius ), RandomFloat( -radius, radius ), 0 )
}

function GoalHunt( player )			// where most enemies are; soldiers count in Attrition only
{
	local other = GetOtherTeam( player.GetTeam() ), best = null, value = 0.0
	local targets = GetPlayerArrayOfTeam( other )
	targets.extend( GetNPCArrayEx( "any", other, player.GetOrigin(), 8000 ) )
	foreach ( target in targets )
	{
		if ( !IsAlive( target ) || target.IsPlayer() && target.IsCloaked( true ) )
			continue
		local v = target.IsPlayer() == ( GAMETYPE == ATTRITION ) ? 0.4 : 1.0
		v *= RandomFloat( 0.3, 1.0 ) / ( 800.0 + Distance( player.GetOrigin(), target.GetOrigin() ) )
		if ( v > value )
		{
			value = v
			best = target
		}
	}
	return best ? Around( best.GetOrigin(), 300 ) : null
}

function GoalMark( player, mind )
{
	local mine = GetMarked( player.GetTeam() ), theirs = GetMarked( GetOtherTeam( player.GetTeam() ) )
	mind.goalUntil = Time() + RandomFloat( 3, 7 )
	local guarded = null
	if ( player != mine )
		guarded = IsAlive( mine ) && player.entindex() % 3 == 0 ? mine : null
	else foreach ( mate in GetPlayerArrayOfTeam( player.GetTeam() ) )		// last life: stay near the others
		if ( mate != player && IsAlive( mate ) )
			guarded = mate
	if ( guarded )
	{
		if ( player.IsTitan() || !BotStands( player, mind, guarded.GetOrigin(), 600.0 ) )
			return Around( guarded.GetOrigin(), 400 )
		mind.post = mind.goalUntil = Time() + RandomFloat( 4, 9 )
		return null
	}
	return IsAlive( theirs ) ? theirs.GetOrigin() : null
}

function GoalHarvester( player, mind )			// Frontier Defense: mortar Titans and enemies near the harvester first, then the rest
{
	local harvester = level.TowerDefenseGenerator, best = null, least = 100000.0
	if ( !IsValid( harvester ) )
		return null
	mind.goalUntil = Time() + RandomFloat( 3, 7 )
	foreach ( enemy in GetNPCArrayEx( "any", GetOtherTeam( player.GetTeam() ), harvester.GetOrigin(), 30000 ) )
	{
		local far = ( Distance( enemy.GetOrigin(), harvester.GetOrigin() ) + 0.5 * Distance( enemy.GetOrigin(), player.GetOrigin() ) ) * RandomFloat( 0.7, 1.3 )
		local kind = enemy.GetSubclass()
		if ( kind == eSubClass.mortarTitan || kind == eSubClass.nukeTitan )
			far *= 0.4
		if ( IsAlive( enemy ) && far < least )
		{
			least = far
			best = enemy
		}
	}
	local home = harvester.GetOrigin(), place = best ? best.GetOrigin() : null
	if ( BotHasTurret( player ) && Distance( player.GetOrigin(), home ) < 2500 && BotStands( player, mind, home, 1000.0, place ) )		// with a view of the approaching enemies
	{
		mind.turret = true
		return null
	}
	if ( !best )
		return Around( home, 500 )
	if ( !player.IsTitan() && place.z > player.GetOrigin().z + 250 && Distance( player.GetOrigin(), place ) < 3500 && BotStands( player, mind, place, 2000.0, place ) )		// sniper on a roof: go to a position with a line of fire
	{
		mind.post = mind.goalUntil = Time() + RandomFloat( 8, 14 )
		return null
	}
	if ( !player.IsTitan() && best.IsTitan() && Distance( player.GetOrigin(), place ) < 2500 && CoinFlip() && BotStands( player, mind, player.GetOrigin(), 700.0, place ) )		// rockets from cover
	{
		mind.post = mind.goalUntil = Time() + RandomFloat( 3, 6 )
		return null
	}
	return Around( place, best.IsTitan() ? 600 : 300 )
}

function BotHasTurret( player )
{
	return "sentryTurretCount" in player.s && player.s.sentryTurretCount && !player.IsTitan()
}

function PlaceTurret( player, mind )		// places a turret in front of the bot
{
	mind.turret = false
	if ( !BotHasTurret( player ) || mind.visible || Time() < mind.busy )
		return
	player.EndSignal( "OnDeath" )
	player.EndSignal( "Disconnected" )
	mind.busy = Time() + 1.5
	CodeCallback_ClientCommand( player, [ "InitSentryTurretPlacement" ] )
	wait 1.0
	local yaw = player.EyeAngles().y, place = player.GetOrigin() + Vector( 0, yaw, 0 ).AnglesToForward() * 60
	local floor = TraceLine( place + Vector( 0, 0, 40 ), place - Vector( 0, 0, 60 ), player, TRACE_MASK_SOLID, TRACE_COLLISION_GROUP_NONE )
	local command = [ player.IsTitan() || floor.startSolid || floor.fraction == 1.0 ? "AbortSentryTurret" : "PlaceSentryTurret" ]
	foreach ( n in command[0] == "AbortSentryTurret" ? [] : [ floor.endPos.x, floor.endPos.y, floor.endPos.z, 0, yaw, 0 ] )
		command.append( n.tointeger().tostring() )
	CodeCallback_ClientCommand( player, command )
}

function BotShipWaits( player )		// the evacuation ship has landed
{
	return GetGameState() == eGameState.Epilogue && player.GetTeam() == level.evacTeam && IsAlive( level.dropship ) && Flag( "EvacShipArrive" )
}

function GoalEvac( player, mind )
{
	mind.goalUntil = Time() + 1.0
	if ( !IsValid( level.evacNode ) )
		return null
	local place = level.evacNode.GetOrigin(), far = Distance( player.GetOrigin(), place )
	if ( player.GetTeam() != level.evacTeam )		// enemies: some guard the ship, the others search the way there
	{
		mind.goalUntil = Time() + RandomFloat( 4, 9 )
		return Around( place, player.entindex() % 3 ? 2500 : 900 )
	}
	if ( !BotShipWaits( player ) )		// hides nearby until the ship lands, with a Titan next to it
	{
		mind.hurry = far > 900
		mind.near = 200.0
		mind.goalUntil = Time() + RandomFloat( 3, 7 )
		if ( player.IsTitan() || far > 1200 || !BotStands( player, mind, place, 650.0 ) )
			return place
		mind.post = mind.goalUntil = Time() + 60.0
		mind.duck = true
		return null
	}
	mind.hurry = true
	mind.near = 1.0
	mind.goalUntil = 0.0
	if ( mind.ability < Time() + 1000 )		// uses every ability for the last run
	{
		mind.ability = 0.0
		BotAbility( player, mind )
		mind.ability = Time() + 2000
	}
	return level.dropship.s.trigger.GetOrigin()
}
