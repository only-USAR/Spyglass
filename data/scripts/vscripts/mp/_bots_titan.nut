// Pilot bots and Titans: call it, board it, fight with it, eject

function main()
{
	Globalize( BotDashes )
	Globalize( BotOwnTitan )
	Globalize( BotTitan )
}

function Rider( titan )		// enemy on top of this Titan
{
	local soul = titan.GetTitanSoul(), rider = IsValid( soul ) ? soul.GetRiderEnt() : null
	return IsAlive( rider ) && rider.GetTeam() != titan.GetTeam() ? rider : null
}

function BotOwnTitan( player, mind )		// true = the bot is on its way to the Titan
{
	local titan = player.GetPetTitan()
	if ( !IsAlive( titan ) )
	{
		if ( !IsReplacementTitanAvailable( player ) )		// a different delay for each bot
			mind.call = Time() + RandomFloat( 1, 8 )
		else if ( Time() > mind.call && RandomInt( 5 ) == 0 && ( Time() > mind.call + 12 || Distance( GetTitanReplacementPoint( player, true ).origin, player.GetOrigin() ) < 900 ) )		// only if it lands nearby
			CodeCallback_ClientCommand( player, [ "ReplacementTitan" ] )
		return false
	}
	if ( mind.guard && Time() > mind.guard )
	{
		mind.guard = 0.0
		if ( player.GetPetTitanMode() == eNPCTitanMode.FOLLOW )
			CodeCallback_ClientCommand( player, [ "TitanNextMode" ] )
	}

	local rider = Rider( titan )
	if ( !rider && mind.rider )		// the rider is gone: back in
		mind.foot = mind.rider = 0.0
	else if ( rider && !mind.rider )
		mind.rider = Time() + 12.0
	if ( rider && Time() < mind.rider )
		return ShootsOff( player, mind, titan, rider )

	if ( Time() < mind.foot || mind.task && mind.task.kind == "home" )		// on foot on purpose, or carrying the flag
		return false
	mind.post = null
	if ( player.s.replacementDropInProgress )		// keep clear of the landing Titan
	{
		if ( !mind.visible && !player.BotGoing() )
		{
			local place = titan.GetOrigin()
			place.z = player.GetOrigin().z
			player.BotGo( place + Vector( RandomFloat( 250, 450 ) * ( CoinFlip() ? 1 : -1 ), RandomFloat( -400, 400 ), 0 ), 60.0 )
		}
		return !mind.visible
	}

	if ( player.GetPetTitanMode() != eNPCTitanMode.FOLLOW && Distance( player.GetOrigin(), titan.GetOrigin() ) > 1200 )		// calls the Titan
		CodeCallback_ClientCommand( player, [ "TitanNextMode" ] )
	player.BotGo( titan.GetOrigin(), 100.0 )
	if ( PlayerCanEmbarkTitan( player, titan ) )
	{
		player.BotFire( 0.0, 0.0 )
		player.BotLook( titan.GetWorldSpaceCenter() )
		player.BotHold( 0 )
		player.BotTap( BOT_USE )
	}
	return true
}

function ShootsOff( player, mind, titan, rider )		// circles the Titan until the rider is visible, then fights as usual
{
	mind.attacker = rider
	mind.from = rider.GetOrigin()
	mind.hurt = Time()
	mind.post = null
	if ( mind.visible )
		return false
	if ( Time() > mind.move )
	{
		player.BotGo( titan.GetOrigin() + Vector( 0, RandomFloat( 0, 360 ), 0 ).AnglesToForward() * 450, 60.0 )
		mind.move = Time() + 1.2
	}
	player.BotLook( rider.GetWorldSpaceCenter() )
	return true
}

function ShakesOff( player, mind, tactical )		// electric smoke, otherwise leave the Titan and shoot the rider; a duel that goes well comes first
{
	mind.shake = Time() + 3.0
	if ( tactical == "mp_titanability_smoke" && player.GetOffhandWeapon( 1 ).IsReadyToFire() )
		player.BotTap( BOT_TACTICAL )
	else if ( !player.GetDoomedState() && !( mind.visible && BotNeedsRockets( mind.enemy ) && player.GetHealth() > player.GetMaxHealth() * 0.4 ) )
	{
		mind.rider = 0.0
		CodeCallback_ClientCommand( player, [ "TitanDisembark" ] )
	}
}

function BotDashes( player )		// not with a rider: the dash would throw it across the map
{
	if ( !Rider( player ) )
		player.BotTap( BOT_DASH )
}

function Strength( titan )		// health and shield, 0 to 1
{
	local soul = titan.GetTitanSoul()
	return ( titan.GetHealth() + soul.GetShieldHealth() ) / ( titan.GetMaxHealth() + soul.GetShieldHealthMax() ).tofloat()
}

function Losing( player, mind, enemy )		// compares both Titans and the players nearby
{
	local place = player.GetOrigin(), odds = Strength( player ) - ( enemy.IsTitan() && IsValid( enemy.GetTitanSoul() ) ? Strength( enemy ) : 0.2 )
	odds += 0.2 * ( BotNumber( player.GetTeam(), place, 1500 ) - 1 - BotNumber( enemy.GetTeam(), place, 1500 ) )
	return odds + mind.nerve < ( IsTitanEliminationBased() ? -0.15 : -0.35 )
}

function Vortexing( titan )
{
	local weapon = titan.IsTitan() ? titan.GetOffhandWeapon( 1 ) : null
	return weapon && weapon.GetClassname() == "mp_titanweapon_vortex_shield" && weapon.IsWeaponCharging()
}

// Ordnance: most of it fires at once, some needs a lock first; returns the button to hold
function Ordnance( player, mind, enemy )
{
	local weapon = player.GetOffhandWeapon( 0 )
	if ( !weapon || Time() < mind.grenade )
		return 0
	if ( weapon.GetWeaponInfoFileKeyField( "smart_ammo_search_distance" ) )
	{
		player.BotLock( weapon, enemy )
		if ( weapon.GetWeaponInfoFileKeyField( "charge_time" ) )		// locks while held, fires on release
		{
			if ( !mind.salvo )
				mind.salvo = Time() + RandomFloat( 1.0, 2.5 )
			if ( Time() < mind.salvo )
				return BOT_ORDNANCE
			mind.salvo = 0.0
			mind.grenade = Time() + RandomFloat( 6, 12 )
			return 0
		}
		local locked = false
		foreach ( target in weapon.SmartAmmo_IsEnabled() ? weapon.SmartAmmo_GetTargets() : [] )
			if ( IsValid( target.entity ) && target.fraction >= SmartAmmo_GetTargetMaxLocks( weapon, target.entity ) )
				locked = true
		if ( !locked )
			return 0
	}
	player.BotTap( BOT_ORDNANCE )
	mind.grenade = Time() + RandomFloat( 4, 9 )
	return 0
}

function BotTitan( player, mind )
{
	local soul = player.GetTitanSoul(), enemy = mind.enemy
	if ( !IsValid( soul ) )
		return
	if ( BotShipWaits( player ) && Distance( player.GetOrigin(), level.evacNode.GetOrigin() ) < 1500 )		// the evacuation ship takes no Titans
		CodeCallback_ClientCommand( player, [ "TitanDisembark" ] )
	if ( player.GetDoomedState() )
	{
		if ( !mind.doomed )
			mind.doomed = Time() + RandomFloat( 0.3, 2.5 )
		if ( Time() > mind.doomed )
			for ( local i = 1; i <= 3; i++ )
				CodeCallback_ClientCommand( player, [ "TitanEject", i.tostring() ] )
	}

	local tactical = player.GetOffhandWeapon( 1 )
	tactical = tactical ? tactical.GetClassname() : ""
	local rider = Rider( player )
	if ( !rider )
		mind.shake = Time() + RandomFloat( 0.5, 1.5 )		// delay before the rider is noticed
	else if ( Time() > mind.shake )
		ShakesOff( player, mind, tactical )

	if ( Time() < mind.flee && !player.BotGoing() && ( mind.visible || soul.GetShieldHealth() > soul.GetShieldHealthMax() * 0.7 ) )		// found, or shield restored
		mind.flee = Time()

	local weapon = player.GetActiveWeapon()
	if ( !enemy || !mind.visible || !weapon )
	{
		player.BotWatch( null, 0.0, 0.0 )
		player.BotFire( 0.0, 0.0 )
		player.BotHold( 0 )
		BotReload( player, 0.7 )
		if ( Time() < mind.flee )		// in cover, facing the enemy
		{
			if ( !player.BotGoing() && mind.place )
				player.BotLook( mind.place + Vector( 0, 0, 150 ) )
		}
		else if ( Time() > mind.move )
			BotTravel( player, mind )
		return
	}

	local hold = BotAttack( player, enemy, weapon ), distance = Distance( player.GetOrigin(), enemy.GetOrigin() )
	if ( BotNeedsRockets( enemy ) )
	{
		hold = hold | Ordnance( player, mind, enemy )
		if ( Time() > mind.core && Time() > soul.GetNextCoreChargeAvailable() )
		{
			player.BotTap( BOT_CORE )
			mind.core = Time() + 5.0
		}
	}
	if ( Time() - mind.hurt < 1.0 && Time() > mind.shield )		// under fire
		mind.shield = Time() + RandomFloat( 6, 10 )
	if ( mind.shield - Time() > 4.5 )
	{
		if ( tactical == "mp_titanweapon_vortex_shield" )
		{
			hold = BOT_TACTICAL
			mind.salvo = 0.0
			player.BotFire( 0.0, 0.0 )
		}
		else if ( tactical == "mp_titanability_bubble_shield" || distance < 500 )
			player.BotTap( BOT_TACTICAL )
	}
	else if ( Vortexing( enemy ) && player.BotSkill() > 0.5 )		// the Vortex Shield would return everything
		player.BotFire( 0.0, 0.0 )
	player.BotHold( hold )

	if ( distance < ( enemy.IsTitan() ? 280 : 200 ) && Time() > mind.melee && !rider )
	{
		player.BotTap( BOT_MELEE )
		mind.melee = Time() + RandomFloat( 1, 2 )
	}
	if ( Time() < mind.flee || Time() < mind.move && player.BotGoing() )
		return

	mind.move = Time() + RandomFloat( 0.8, 2.0 )
	if ( BotNeedsRockets( enemy ) && soul.GetShieldHealth() <= 0 && Time() - mind.flee > 6.0 && Losing( player, mind, enemy ) && player.BotCover( enemy.EyePosition() ) )		// retreat until the shield is back
	{
		BotDashes( player )
		mind.flee = Time() + RandomFloat( 8, 14 )
		return
	}
	if ( !enemy.IsTitan() && distance > 900 )
	{
		BotTravel( player, mind )
		return
	}
	local to = enemy.GetOrigin() - player.GetOrigin()
	local side = to.GetAngles().AnglesToRight(), best = weapon.GetClassname() == "mp_titanweapon_triple_threat" || weapon.GetClassname() == "mp_titanweapon_arc_cannon" ? 700.0 : 1400.0
	to.Norm()
	player.BotGo( player.GetOrigin() + side * RandomFloat( -500, 500 ) + to * clamp( distance - best, -400, 600 ), 60.0 )
	if ( enemy.IsTitan() && RandomFloat( 0, 1 ) < 0.35 )
		BotDashes( player )
}
