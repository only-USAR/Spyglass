// Pilot bots, decisions: whom they notice, how they fight, where they go. bots.cpp in server.dll executes them.

const BOT_ATTACK = 1
const BOT_JUMP = 2
const BOT_DUCK = 4
const BOT_USE = 0x20
const BOT_RELOAD = 0x2000
const BOT_ZOOM = 0x80000
const BOT_MELEE = 0x200000
const BOT_ORDNANCE = 0x800000
const BOT_TACTICAL = 0x1000000
const BOT_CORE = 0x2000000
const BOT_DASH = 0x20000000

function main()
{
	Globalize( BotAbility )
	Globalize( BotAttack )
	Globalize( BotNeedsRockets )
	Globalize( BotReload )
	Globalize( BotTravel )
	Globalize( BotWeaponFor )
	Globalize( BotCarriesMines )

	AddCallback_OnPlayerRespawned( BotRespawned )
	AddDamageCallback( "player", BotHurt )
	AddDeathCallback( "player", BotDied )

	// Projectile speeds in units per second, for leading the target
	level.botShots <- {
		mp_titanweapon_40mm = 8000.0, mp_titanweapon_rocket_launcher = 2300.0, mp_titanweapon_sniper = 10000.0, mp_titanweapon_triple_threat = 1500.0,
		mp_weapon_smr = 2800.0, mp_weapon_mgl = 1500.0, mp_weapon_dmr = 15000.0, mp_weapon_sniper = 10000.0
	}

	// The weapon defines the type: far = preferred distance, hip = range for hip fire, stay = how long it holds a position (factor),
	// ability and kit it prefers, jobs it is chosen for. Skill and nerve vary within a type.
	level.botTypes <- {
		sniper = { guns = [ "mp_weapon_sniper", "mp_weapon_dmr" ], far = 1800.0, hip = 150.0, stay = 1.3, ability = "mp_ability_cloak", kit = "pas_stealth_movement", jobs = [ "hold", "hunt" ] },
		marksman = { guns = [ "mp_weapon_g2", "mp_weapon_hemlok" ], far = 1000.0, hip = 200.0, stay = 1.0, ability = null, kit = "pas_fast_reload", jobs = [ "hold", "with" ] },
		rifleman = { guns = [ "mp_weapon_rspn101" ], far = 700.0, hip = 250.0, stay = 0.7, ability = null, kit = "pas_ordnance_pack", jobs = [ "take", "with", "escort" ] },
		gunner = { guns = [ "mp_weapon_lmg" ], far = 800.0, hip = 300.0, stay = 0.9, ability = "mp_ability_sonar", kit = "pas_power_cell", jobs = [ "take", "hold", "escort" ] },
		runner = { guns = [ "mp_weapon_r97", "mp_weapon_car" ], far = 450.0, hip = 400.0, stay = 0.4, ability = "mp_ability_heal", kit = "pas_run_and_gun", jobs = [ "fetch", "return", "take" ] },
		breacher = { guns = [ "mp_weapon_shotgun" ], far = 200.0, hip = 600.0, stay = 0.7, ability = "mp_ability_cloak", kit = "pas_wall_runner", jobs = [ "take", "hold" ] },
		hunter = { guns = [ "mp_weapon_smart_pistol" ], far = 600.0, hip = 900.0, stay = 0.6, ability = "mp_ability_cloak", kit = "pas_stealth_movement", jobs = [ "hunt", "fetch" ] }
	}
}

IncludeFile( "mp/_bots_titan" )
IncludeFile( "mp/_bots_goals" )
if ( !IsLobby() && !IsTrainingLevel() )
	IncludeFile( "mp/_bots_team" )

function BotRespawned( player )
{
	if ( !player.IsBot() || IsTrainingLevel() )
		return
	local now = Time(), type = level.botTypes.rifleman
	foreach ( t in level.botTypes )
		foreach ( weapon in player.GetMainWeapons() )
			if ( ArrayContains( t.guns, weapon.GetClassname() ) )
				type = t
	player.s.bot <- {
		type = type,
		enemy = null, place = null, visible = false, seen = -100.0, noticed = 0.0,		// current enemy
		attacker = null, hurt = -100.0, from = null, react = 0.0, flee = 0.0, nerve = RandomFloat( -0.2, 0.2 ),		// last hit: by whom, when, from where; when to react, until when to retreat, courage
		heard = null, listen = 0.0,													// last gunshot heard
		goal = null, near = 120.0, goalUntil = 0.0, hurry = false, move = 0.0,			// destination, required distance, time limit; end of the current manoeuvre
		task = null, post = null, duck = false, waited = 0.0, turret = false,			// task from the team; position to hold and until when; turret to place there
		hack = null, hackUntil = 0.0, knife = now + RandomFloat( 3, 10 ),				// target of the data knife, time limit, next search
		lob = null, foot = 0.0, guard = 0.0,											// target of the next grenade; until when to stay out of the Titan; when it is set to guard
		grenade = now + RandomFloat( 5, 20 ), ability = now + RandomFloat( 5, 20 ), melee = 0.0,
		detonate = 0.0, busy = 0.0, cook = 0.0,											// next satchel detonation, end of the current action, grenade held back until
		hip = type.hip * RandomFloat( 0.7, 1.4 ), aim = 0,								// range for hip fire; sights raised
		call = now + RandomFloat( 1, 8 ), doomed = 0.0, shield = 0.0, core = 0.0, salvo = 0.0,		// Titan: next call, doomed since, next shield, core and salvo
		rider = 0.0, shake = 0.0													// enemy on top of the Titan: until when to shoot at it, when to act
	}
	if ( GAMETYPE == COOPERATIVE )		// the three bots support the player: high skill
		player.BotTrain( RandomFloat( 0.7, 1.0 ) )
	thread BotEyes( player )
	thread BotMind( player )
}

function BotDied( player, damageInfo )		// sometimes changes the loadout for the next life
{
	if ( !player.IsBot() || IsTrainingLevel() || RandomInt( 3 ) )
		return
	SetBotPilotLoadout( player )
	if ( !player.IsTitan() && !IsAlive( player.GetPetTitan() ) )
		SetBotTitanLoadout( player )
}

function BotHurt( player, damageInfo )
{
	local attacker = damageInfo.GetAttacker()
	if ( !player.IsBot() || !( "bot" in player.s ) || !IsValid( attacker ) || attacker.GetTeam() == player.GetTeam() )
		return
	local mind = player.s.bot
	if ( Time() - mind.hurt > 2.0 && !mind.react )		// reaction time
		mind.react = Time() + RandomFloat( 0.15, 0.35 ) - 0.15 * player.BotSkill()
	mind.attacker = attacker
	mind.from = attacker.GetOrigin()
	mind.hurt = Time()
	if ( player.IsTitan() && damageInfo.GetDamage() > 400 && RandomInt( 3 ) == 0 )
		BotDashes( player )
	foreach ( mate in GetPlayerArrayOfTeam( player.GetTeam() ) )		// nearby bots of the team look there
		if ( mate != player && "bot" in mate.s && !mate.s.bot.enemy && Distance( mate.GetOrigin(), player.GetOrigin() ) < 800 )
			BotNotices( mate.s.bot, mind.from )
}

function BotNotices( mind, place )		// looks there for a moment
{
	if ( Time() < mind.listen )
		return
	mind.heard = place
	mind.listen = Time() + RandomFloat( 2, 5 )
}

function BotHears( player, target )
{
	local weapon = target.GetActiveWeapon()
	return weapon && Time() - weapon.GetPreviousAttackTime() < 0.4 && !( weapon.HasModDefined( "silencer" ) && weapon.HasMod( "silencer" ) ) && Distance( player.GetOrigin(), target.GetOrigin() ) < ( target.IsTitan() ? 3500 : 1800 )
}

function BotEyes( player )
{
	player.EndSignal( "OnDeath" )
	player.EndSignal( "Disconnected" )
	while ( true )
	{
		wait RandomFloat( 0.15, 0.25 )
		try BotLooks( player, player.s.bot, GetOtherTeam( player.GetTeam() ) )
		catch ( mistake )
			printl( "BOT ERROR " + mistake )
	}
}

function BotLooks( player, mind, other )
{
	local best = null, value = 0.0
	local targets = GetPlayerArrayOfTeam( other )
	targets.extend( GetNPCArrayEx( "any", other, player.GetOrigin(), player.IsTitan() ? 4000 : 2500 ) )
	if ( GetGameState() == eGameState.Epilogue && level.evacTeam == other )
		targets.append( level.dropship )
	foreach ( target in targets )
	{
		if ( !IsAlive( target ) || player.IsTitan() && target.IsPlayer() && IsValid( target.GetTitanSoulBeingRodeoed() ) && target.GetTitanSoulBeingRodeoed() == player.GetTitanSoul() )		// not whoever rides its own Titan
			continue
		local interest = BotInterest( player, mind, target )
		if ( interest > value && BotSees( player, mind, target ) )
		{
			value = interest
			best = target
		}
	}

	if ( !best )
		foreach ( target in targets )
			if ( IsAlive( target ) && target.IsPlayer() && BotHears( player, target ) )
			{
				BotNotices( mind, target.GetOrigin() )
				break
			}

	if ( best )
	{
		if ( best != mind.enemy || Time() - mind.seen > 2.0 )
			mind.noticed = Time()
		mind.enemy = best
		mind.seen = Time()
		mind.place = best.GetOrigin()
	}
	mind.visible = best != null
	if ( mind.enemy && ( !IsAlive( mind.enemy ) || Time() - mind.seen > 6.0 ) )
		mind.enemy = null
}

function BotInterest( player, mind, target )
{
	local value = target.IsPlayer() ? 3.0 : 1.0
	if ( target == level.dropship )			// the evacuation ship of the enemy comes first
		value = player.IsTitan() || BotWeaponFor( player, true ) ? 10.0 : 3.0
	else if ( target.IsTitan() )
		value = player.IsTitan() ? 4.0 : BotWeaponFor( player, true ) ? 2.0 : 0.3
	else if ( target.IsTurret() || target.IsDropship() )
		value = 0.3
	if ( target.IsPlayer() && IsValid( target.GetTitanSoulBeingRodeoed() ) || IsBomb( target ) )		// enemies on a friendly Titan and exploding Spectres are urgent
		value *= 2.0
	if ( target == mind.enemy )
		value *= 1.5
	if ( target == mind.attacker && Time() - mind.hurt < 3.0 )
		value *= 2.5
	return value / ( 400.0 + Distance( player.GetOrigin(), target.GetOrigin() ) )
}

function BotSees( player, mind, target )
{
	local eyes = player.EyePosition(), center = target.GetWorldSpaceCenter()
	local to = center - eyes, distance = to.Length(), hidden = target.IsPlayer() && target.IsCloaked( true )
	local known = target == mind.enemy && mind.visible || target == mind.attacker && Time() - mind.hurt < 1.0 && !mind.react
	if ( hidden || !known && distance > 250 )		// a new target has to be in view; the farther away, the later it is noticed
	{
		local range = BotNeedsRockets( target ) ? 6000.0 : hidden ? BotShimmer( player, target ) : 2200.0
		if ( to.Dot( player.GetViewVector() ) < 0.5 * distance || RandomFloat( 0.0, BotNeedsRockets( target ) ? 1.0 : 1.5 ) > 1.1 - distance / range )
			return false
	}
	if ( target.IsPlayer() && IsValid( target.GetTitanSoulBeingRodeoed() ) )		// the Titan itself is often in between
		return TraceLine( eyes, target.EyePosition(), player, TRACE_MASK_SHOT, TRACE_COLLISION_GROUP_NONE ).hitEnt == target
	local free = distance - ( target.IsDropship() ? 500 : 60 )
	return TraceLineSimple( eyes, center, player ) * distance > free && TraceLine( eyes, center, player, TRACE_MASK_BLOCKLOS, TRACE_COLLISION_GROUP_NONE ).fraction * distance > free		// not through walls or smoke
}

function BotShimmer( player, target )		// distance at which a cloaked pilot is noticed: more if it moves, half for Titans
{
	return ( 180.0 + target.GetVelocity().Length() * 0.6 ) * ( player.IsTitan() ? 0.5 : 1.0 )
}

function IsBomb( target )		// Spectre that explodes near its target
{
	return target.IsNPC() && target.GetSubclass() == eSubClass.suicideSpectre
}

function BotNeedsRockets( target )
{
	return target.IsTitan() || target.IsDropship()
}

function BotMind( player )		// a script error in one decision must not stop the bot
{
	player.EndSignal( "OnDeath" )
	player.EndSignal( "Disconnected" )
	while ( true )
	{
		wait 0.1
		try BotThinks( player, player.s.bot )
		catch ( mistake )
			printl( "BOT ERROR " + mistake )
	}
}

function BotThinks( player, mind )
{
	if ( !IsAlive( mind.enemy ) )
	{
		mind.enemy = null
		mind.visible = false
	}
	if ( IsValid( player.GetTitanSoulBeingRodeoed() ) )
		return BotRides( player, mind )
	if ( mind.hack )
		return BotHacks( player, mind )
	if ( player.IsZiplining() )
		return BotHands( player, mind )
	if ( player.GetParent() || player.ContextAction_IsActive() )
		return BotWaits( player )
	if ( player.IsTitan() )
		return BotTitan( player, mind )

	if ( BotShipWaits( player ) && !mind.hurry )		// the evacuation ship waits: run
	{
		mind.goal = mind.post = null
		mind.flee = 0.0
		mind.hurry = true
	}
	if ( mind.react && Time() > mind.react )
		BotReacts( player, mind )
	if ( Time() < mind.flee )
		return BotHides( player, mind )
	BotKnife( player, mind )
	BotTactical( player, mind )
	BotHands( player, mind )
	BotFeet( player, mind )
}

function BotWaits( player )
{
	player.BotStop()
	player.BotWatch( null, 0.0, 0.0 )
	player.BotFire( 0.0, 0.0 )
	player.BotHold( 0 )
}

// Reaction to a hit: sidestep and fight back, or retreat behind the next corner. Health, magazine and courage decide.
function BotReacts( player, mind )
{
	mind.react = 0.0
	local him = mind.attacker
	if ( !IsAlive( him ) || mind.hurry && player.GetHealth() > player.GetMaxHealth() * 0.5 )
		return
	local odds = player.GetHealth() / player.GetMaxHealth().tofloat() + mind.nerve
	if ( him.IsTitan() )
		odds -= 0.8
	else if ( him.IsPlayer() )
		odds -= BotNeedsAmmo( player, 0.3 ) ? 0.6 : him == mind.enemy && mind.visible ? 0.0 : 0.25		// empty magazine, or the attacker is not visible
	else
		odds += 0.2
	odds += 0.15 * ( min( BotNumber( player.GetTeam(), player.GetOrigin(), 900 ), 3 ) - BotNumber( GetOtherTeam( player.GetTeam() ), mind.from, 900 ) )		// numbers on both sides nearby
	if ( mind.post && !player.BotGoing() )
		odds += 0.2
	if ( odds < 0.4 && BotBreaksAway( player, mind ) )
		return

	if ( him != mind.enemy || !mind.visible )
		BotNotices( mind, mind.from )
	if ( mind.post )
		return
	local to = mind.from - player.GetOrigin()
	player.BotGo( player.GetOrigin() + to.GetAngles().AnglesToRight() * ( CoinFlip() ? 250 : -250 ), 40.0 )
	if ( CoinFlip() )
		player.BotTap( BOT_JUMP )
	if ( BotHas( player, "mp_ability_heal" ) )
		player.BotTap( BOT_TACTICAL )
	mind.move = Time() + RandomFloat( 0.5, 0.9 )
}

function BotBreaksAway( player, mind, him = null )
{
	if ( him )
	{
		mind.attacker = him
		mind.from = him.GetOrigin()
	}
	if ( IsAlive( player.GetPetTitan() ) && Time() > mind.foot )		// its own Titan is the best cover
		return false
	if ( !mind.from || !player.BotCover( IsAlive( mind.attacker ) ? mind.attacker.EyePosition() : mind.from + Vector( 0, 0, 60 ) ) )
		return false
	mind.flee = Time() + RandomFloat( 4, 8 )
	mind.move = 0.0
	mind.hack = null
	mind.post = null
	mind.lob = null
	if ( !BotHas( player, "mp_ability_sonar" ) )
		player.BotTap( BOT_TACTICAL )		// cloak or stim
	return true
}

function BotHides( player, mind )		// retreat: run to cover, heal, reload, continue from another side
{
	player.BotFire( 0.0, 0.0 )
	if ( player.BotGoing() )
	{
		player.BotWatch( null, 0.0, 0.0 )
		player.BotHold( 0 )
		return
	}
	local close = mind.visible && mind.enemy && Distance( player.GetOrigin(), mind.enemy.GetOrigin() ) < 700
	if ( close || player.GetHealth() > player.GetMaxHealth() * ( 0.75 - mind.nerve ) && !BotNeedsAmmo( player, 0.7 ) )
	{
		mind.flee = Time()
		mind.goal = null
		if ( close || !mind.from )
			return
		local to = mind.from - player.GetOrigin()
		mind.goal = mind.from + to.GetAngles().AnglesToRight() * RandomFloat( 400, 800 ) * ( CoinFlip() ? 1 : -1 )
		mind.goalUntil = Time() + RandomFloat( 5, 9 )
		mind.near = 200.0
		player.BotGo( mind.goal, mind.near )
		return
	}
	player.BotLook( mind.from + Vector( 0, 0, 50 ) )
	player.BotHold( BOT_DUCK )
	BotReload( player, 0.9 )
}

function BotHas( player, tactical )
{
	local weapon = player.GetOffhandWeapon( 1 )
	return weapon && weapon.GetClassname() == tactical
}

function BotNeedsAmmo( player, part )
{
	local weapon = player.GetActiveWeapon()
	return weapon && ( weapon.IsReloading() || weapon.GetWeaponPrimaryClipCount() < player.GetWeaponAmmoMaxLoaded( weapon ) * part )
}

function BotReady( player, mind )
{
	return mind.enemy && mind.visible && Time() - mind.noticed > 0.55 - 0.45 * player.BotSkill()
}

// Weapons

function BotWeaponFor( player, titan, loaded = true )		// best loaded weapon against Titans or against the rest; the sidearm if there is no time to reload
{
	local empty = null
	foreach ( weapon in player.GetMainWeapons() )
	{
		if ( ( weapon.GetWeaponInfoFileKeyField( "ordnance" ) == 1 ) != titan )
			continue
		if ( weapon.GetWeaponPrimaryClipCount() > 0 )
			return empty && !loaded ? empty : weapon
		if ( !empty && player.GetWeaponAmmoStockpile( weapon ) > 0 )
			empty = weapon
	}
	return empty
}

function BotAttack( player, enemy, weapon )		// aims and fires the way the weapon needs it, returns the buttons to hold
{
	local name = weapon.GetClassname(), distance = Distance( player.GetOrigin(), enemy.GetOrigin() )
	player.BotWatch( enemy, enemy.IsDropship() ? -1.0 : enemy.IsTitan() ? 0.7 : 0.8, name in level.botShots ? level.botShots[ name ] : 0.0 )

	local charge = weapon.GetWeaponInfoFileKeyField( "charge_time" ), rate = weapon.GetWeaponInfoFileKeyField( "fire_rate" )
	if ( weapon.GetWeaponInfoFileKeyField( "smart_ammo_search_distance" ) && ( name != "mp_weapon_sniper" || weapon.HasMod( "sniper_assist" ) ) )		// smart weapon: waits for the lock
	{
		player.BotLock( weapon, enemy )
		local locked = false
		foreach ( target in weapon.SmartAmmo_IsEnabled() ? weapon.SmartAmmo_GetTargets() : [] )
			if ( IsValid( target.entity ) && target.fraction >= SmartAmmo_GetTargetMaxLocks( weapon, target.entity ) )
				locked = true
		player.BotFire( locked ? 0.1 : 0.0, 0.15 )
		return weapon.GetWeaponInfoFileKeyField( "smart_ammo_allow_hip_fire_lock" ) == 0 ? BOT_ZOOM : 0
	}
	if ( charge && weapon.GetWeaponInfoFileKeyField( "charge_is_triggered_by_ADS" ) )
	{
		player.BotFire( 0.05, charge.tofloat() * 0.7 )
		return BOT_ZOOM
	}
	if ( charge )
		player.BotFire( charge.tofloat() * 0.7, 0.3 )
	else if ( weapon.GetWeaponInfoFileKeyField( "fire_mode" ) == "semi-auto" )
		player.BotFire( 0.05, ( rate && rate.tofloat() < 5 ? 1.0 / rate.tofloat() : 0.15 ) + RandomFloat( 0.0, 0.2 ) )
	else if ( distance > 800 && !player.IsTitan() )
		player.BotFire( 0.35, 0.35 )
	else
		player.BotFire( 1.2, 0.2 )
	return distance > ( player.IsTitan() ? 1200 : BotNeedsRockets( enemy ) ? 600 : player.s.bot.hip ) ? BOT_ZOOM : 0
}

// The Charge Rifle fires when fully charged: keep the trigger pressed while the Titan is in view, and shortly after
function Charges( player, mind )
{
	local weapon = BotWeaponFor( player, true ), enemy = mind.enemy
	if ( !enemy || !enemy.IsTitan() || !weapon || weapon.GetClassname() != "mp_weapon_defender" || Time() - mind.seen > 1.2 )
		return false
	if ( weapon != player.GetActiveWeapon() )
		player.SetActiveWeapon( "mp_weapon_defender" )
	player.BotFire( 0.0, 0.0 )
	player.BotWatch( enemy, 0.7, 0.0 )
	player.BotHold( weapon.IsReadyToFire() ? BOT_ZOOM | BOT_ATTACK : BOT_ZOOM )
	return true
}

function BotReload( player, part )
{
	local weapon = player.GetActiveWeapon()
	if ( weapon && !weapon.IsReloading() && weapon.GetWeaponPrimaryClipCount() < player.GetWeaponAmmoMaxLoaded( weapon ) * part )
		player.BotTap( BOT_RELOAD )
}

function BotThrow( player, mind, place = null )		// with a place: frag and arc grenades explode 2.55 seconds after the pin is pulled, so they are held back to explode on arrival
{
	local cook = place && ( BotCarries( player, "mp_weapon_frag_grenade" ) || BotCarries( player, "mp_weapon_grenade_emp" ) ) ? 2.2 - Distance( player.GetOrigin(), place ) / 1500.0 - RandomFloat( 0.0, 0.7 ) : 0.0
	player.BotHold( BOT_ORDNANCE )
	mind.grenade = Time() + RandomFloat( 15, 40 )
	mind.cook = Time() + max( cook, 0.05 )
	mind.busy = mind.cook + 0.9
	if ( BotCarries( player, "mp_weapon_satchel" ) )
		mind.detonate = Time() + RandomFloat( 1.3, 2.0 )
}

function BotCarries( player, ordnance )
{
	local weapon = player.GetOffhandWeapon( 0 )
	return weapon && weapon.GetClassname() == ordnance
}

function BotCarriesMines( player )
{
	return BotCarries( player, "mp_weapon_proximity_mine" )
}

function BotHands( player, mind )
{
	local enemy = mind.enemy
	if ( BotShipWaits( player ) )		// the evacuation ship waits: only run
	{
		player.BotWatch( null, 0.0, 0.0 )
		player.BotFire( 0.0, 0.0 )
		player.BotHold( 0 )
		return
	}
	if ( mind.cook && Time() > mind.cook )
	{
		mind.cook = 0.0
		player.BotHold( 0 )
	}
	if ( mind.detonate )
	{
		if ( Time() < mind.detonate )
			return
		player.BotTap( BOT_ATTACK )
		mind.detonate = 0.0
		mind.busy = Time() + 0.7
	}
	if ( Time() < mind.busy )
		return
	if ( mind.lob )
	{
		player.BotFire( 0.0, 0.0 )
		player.BotLook( mind.lob + Vector( 0, 0, Distance( mind.lob, player.GetOrigin() ) * 0.2 ) )
		if ( player.BotAimed() )
		{
			BotThrow( player, mind, mind.lob )
			mind.lob = null
		}
		else if ( Time() > mind.grenade + 2.0 )
			mind.lob = null
		return
	}
	if ( Charges( player, mind ) )
		return
	if ( !BotReady( player, mind ) )
	{
		player.BotFire( 0.0, 0.0 )
		player.BotHold( ( mind.duck && mind.post && !player.BotGoing() ? BOT_DUCK : 0 ) | ( enemy && Time() - mind.seen < 0.8 ? mind.aim : 0 ) )		// the enemy may appear again: sights stay up
		if ( enemy && !mind.visible && Time() - mind.seen > 0.6 && Time() - mind.seen < 2.5 && enemy.IsPlayer() && !enemy.IsTitan() )
			BotLob( player, mind, mind.place )		// grenade into the cover
		if ( mind.post && !player.BotGoing() && !mind.heard )
			player.BotGuard()
		else if ( enemy && Time() - mind.seen < 3.0 && Distance( mind.place, player.GetOrigin() ) > 200 )
			player.BotLook( mind.place + Vector( 0, 0, 50 ) )
		else if ( mind.heard && !mind.visible )
		{
			player.BotLook( mind.heard + Vector( 0, 0, 50 ) )
			if ( Time() > mind.listen - 1.5 )
				mind.heard = null
		}
		else
			player.BotWatch( null, 0.0, 0.0 )
		local weapon = enemy && BotNeedsRockets( enemy ) && Time() - mind.seen < 4.0 ? null : BotWeaponFor( player, false, false )		// the Titan may reappear: keep the launcher
		if ( !mind.visible && weapon && weapon != player.GetActiveWeapon() )
			player.SetActiveWeapon( weapon.GetClassname() )
		else if ( !mind.visible )
			BotReload( player, 0.6 )
		return
	}

	local weapon = BotWeaponFor( player, BotNeedsRockets( enemy ) ), distance = Distance( player.GetOrigin(), enemy.GetOrigin() )
	if ( !weapon )
		weapon = player.GetActiveWeapon()
	if ( !weapon )
		return
	if ( mind.type.far > 1500 && distance < 450 && !BotNeedsRockets( enemy ) )		// too near for a scope
		foreach ( other in player.GetMainWeapons() )
			if ( other.GetWeaponInfoFileKeyField( "ordnance" ) != 1 && other.GetWeaponPrimaryClipCount() > 0 )
				weapon = other		// the sidearm comes last
	if ( weapon != player.GetActiveWeapon() )
		player.SetActiveWeapon( weapon.GetClassname() )

	mind.aim = BotAttack( player, enemy, weapon )
	if ( mind.hurry && !BotNeedsRockets( enemy ) )		// no time for the sights
		mind.aim = 0
	player.BotHold( mind.aim | ( mind.post && mind.duck && !player.BotGoing() ? BOT_DUCK : 0 ) )
	if ( BotNeedsRockets( enemy ) )
	{
		if ( Time() > mind.grenade && distance > 250 && distance < 900 && ( BotCarries( player, "mp_weapon_grenade_emp" ) || BotCarries( player, "mp_weapon_satchel" ) ) )
			BotThrow( player, mind, enemy.GetOrigin() )
		return
	}
	if ( distance < 110 && Time() > mind.melee && !IsBomb( enemy ) )
	{
		player.BotTap( BOT_MELEE )
		mind.melee = Time() + 1.0
	}
	else if ( distance > 300 && distance < 1100 && Time() > mind.grenade && !BotCarriesMines( player ) )
		BotThrow( player, mind, enemy.IsPlayer() ? null : enemy.GetOrigin() )		// not held back against pilots
}

// Data knife: enemy Spectres and turret panels
function BotKnife( player, mind )
{
	if ( Time() < mind.knife || mind.hurry || mind.lob || IsAlive( player.GetPetTitan() ) && Time() > mind.foot || Time() - mind.hurt < 4.0 || mind.visible && mind.enemy && mind.enemy.IsPlayer() )
		return
	mind.knife = Time() + RandomFloat( 3, 8 )
	local best = null, least = BotHas( player, "mp_ability_cloak" ) ? 900.0 : 650.0
	local targets = GetNPCArrayEx( "npc_spectre", GetOtherTeam( player.GetTeam() ), player.GetOrigin(), least.tointeger() )
	targets.extend( GetAllControlPanels() )
	foreach ( target in targets )
	{
		local far = Distance( player.GetOrigin(), target.GetOrigin() ) * RandomFloat( 0.8, 1.6 )
		if ( target.GetTeam() == player.GetTeam() || target.IsNPC() && !IsLeechable( target ) || far > least )
			continue
		least = far
		best = target
	}
	if ( !best || RandomInt( 3 ) == 0 )
		return
	mind.hack = best
	mind.hackUntil = Time() + 14.0
	mind.post = null
	if ( BotHas( player, "mp_ability_cloak" ) )
		player.BotTap( BOT_TACTICAL )
}

function BotHacks( player, mind )
{
	local it = mind.hack
	local busy = player.ContextAction_IsLeeching() || IsValid( it ) && !it.IsNPC() && it.GetBossPlayer() == player
	if ( !IsValid( it ) || it.IsNPC() && !IsAlive( it ) || it.GetTeam() == player.GetTeam() || !busy && ( Time() > mind.hackUntil || Time() - mind.hurt < 0.5 || mind.visible && mind.enemy && mind.enemy.IsPlayer() ) )
	{
		mind.hack = null
		player.BotHold( 0 )
		return
	}
	local place = it.GetOrigin(), look = it.GetWorldSpaceCenter()
	if ( it.IsNPC() )
		place -= it.GetForwardVector() * 40			// from behind
	else
	{
		local screen = it.LookupAttachment( "PANEL_SCREEN_MIDDLE" )
		look = it.GetAttachmentOrigin( screen )
		place = look + it.GetAttachmentAngles( screen ).AnglesToForward() * 45
		place.z = it.GetOrigin().z
	}
	player.BotFire( 0.0, 0.0 )
	local far = Distance( player.GetOrigin(), place )
	if ( busy || far < ( it.IsNPC() ? 75 : 35 ) )
		player.BotStop()
	else
		player.BotGo( place, 15.0 )
	if ( busy || far < 200 )
		player.BotLook( look )
	else
		player.BotWatch( null, 0.0, 0.0 )
	player.BotHold( busy || far < 90 ? BOT_USE : 0 )
}

function BotTactical( player, mind )		// tactical ability
{
	if ( Time() < mind.ability )
		return
	local work = mind.task && ( mind.task.kind == "take" || mind.task.kind == "fetch" ) && Distance( player.GetOrigin(), mind.task.place ) < 1300, use = false
	if ( BotHas( player, "mp_ability_cloak" ) )				// cloak: near a hardpoint, past a Titan
		use = !mind.visible && work || mind.enemy && mind.enemy.IsTitan()
	else if ( BotHas( player, "mp_ability_heal" ) )			// stim: wounded or in a hurry
		use = player.GetHealth() < player.GetMaxHealth() * 0.7 || mind.hurry && player.BotGoing()
	else													// pulse: enemy lost
		use = mind.enemy && !mind.visible && Time() - mind.seen < 4.0 || work
	if ( !use )
		return
	mind.ability = Time() + RandomFloat( 10, 20 )
	player.BotTap( BOT_TACTICAL )
}

function BotAbility( player, mind )
{
	if ( Time() > mind.grenade && BotCarriesMines( player ) )
		BotThrow( player, mind )
	if ( Time() < mind.ability )
		return
	mind.ability = Time() + RandomFloat( 12, 30 )
	player.BotTap( BOT_TACTICAL )
}

// Movement

function BotFeet( player, mind )
{
	if ( !BotShipWaits( player ) && BotOwnTitan( player, mind ) )
		return
	if ( mind.post )
	{
		BotHoldsPost( player, mind )
		return
	}
	local enemy = mind.enemy
	if ( !mind.visible && !mind.hurry && mind.from && player.GetHealth() < player.GetMaxHealth() * ( 0.45 - mind.nerve ) && Time() - mind.hurt > 0.8 && Time() - mind.flee > 5.0 && BotBreaksAway( player, mind ) )
		return						// after a fight: heal first
	if ( !enemy || !mind.visible || mind.hurry )
	{
		if ( Time() > mind.move )
			BotTravel( player, mind )
		return
	}
	if ( Time() < mind.move && ( player.BotGoing() || enemy.IsTitan() ) )
		return

	local distance = Distance( player.GetOrigin(), enemy.GetOrigin() )
	if ( enemy.IsTitan() )
		BotFacesTitan( player, mind, enemy, distance )
	else if ( enemy.IsPlayer() && ( player.GetHealth() < player.GetMaxHealth() * ( 0.25 - mind.nerve ) || BotNeedsAmmo( player, 0.05 ) && distance > 700 ) && Time() - mind.flee > 5.0 )
	{
		if ( !BotBreaksAway( player, mind, enemy ) )
			BotDance( player, mind, enemy, distance )
	}
	else if ( distance < ( enemy.IsPlayer() ? BotHunts() ? 2000 : 800 : 700 ) )
		BotDance( player, mind, enemy, distance )
	else
		BotTravel( player, mind )
}

function BotHoldsPost( player, mind )
{
	if ( Time() > mind.post || mind.visible && mind.enemy && mind.enemy.IsPlayer() && Distance( player.GetOrigin(), mind.enemy.GetOrigin() ) < 400 )		// position left, or the enemy is close
	{
		mind.post = null
		mind.goal = null
	}
	else if ( !player.BotGoing() )
	{
		if ( mind.visible && Time() > mind.move )		// shoots over the cover, then ducks
		{
			mind.duck = !mind.duck
			mind.move = Time() + RandomFloat( 0.7, 1.8 )
		}
		if ( BotCarriesMines( player ) && Time() > mind.grenade )
			BotThrow( player, mind )
		if ( mind.turret && Time() > mind.waited )		// looks around first
			thread PlaceTurret( player, mind )
	}
	else
		mind.waited = Time() + 0.8
}

function BotHunts()			// modes in which kills matter most
{
	return GAMETYPE != CAPTURE_POINT && GAMETYPE != CAPTURE_THE_FLAG
}

function BotDance( player, mind, enemy, distance )		// combat movement
{
	local to = enemy.GetOrigin() - player.GetOrigin()
	local side = to.GetAngles().AnglesToRight()
	to.Norm()
	local best = IsBomb( enemy ) ? 1200.0 : mind.type.far * ( 1.0 - mind.nerve )
	if ( distance < best * 0.35 && mind.type.far > 900 && Time() - mind.flee > 6.0 && BotBreaksAway( player, mind, enemy ) )		// too near for this weapon
		return
	BotRunsAndGuns( player, mind, side, to * clamp( distance - best, -250, 600 ), 0.35 + mind.nerve )
}

function BotRunsAndGuns( player, mind, side, ahead, jumps )		// runs while shooting
{
	player.BotGo( player.GetOrigin() + side * RandomFloat( 180, 420 ) * ( CoinFlip() ? 1 : -1 ) + ahead, 40.0 )
	if ( RandomFloat( 0, 1 ) < jumps )
		player.BotTap( BOT_JUMP )
	mind.move = Time() + RandomFloat( 0.4, 1.1 )
}

function BotFacesTitan( player, mind, titan, distance )
{
	if ( titan.IsNPC() && titan.GetSubclass() == eSubClass.nukeTitan && distance < 1100 )		// a Nuke Titan: keep away
	{
		player.BotCover( titan.EyePosition() )
		mind.move = Time() + 1.0
	}
	else if ( distance < 800 && !titan.GetTitanSoul().GetRiderEnt() && player.entindex() % 3 )
	{
		player.BotGo( GetTitanHijackOrigin( titan ), 20.0 )			// rodeo
		mind.move = Time() + 0.3
	}
	else if ( BotWeaponFor( player, true ) && ( player.entindex() + Time().tointeger() / 4 ) % 2 )
	{
		local to = titan.GetOrigin() - player.GetOrigin()			// rockets while running
		BotRunsAndGuns( player, mind, to.GetAngles().AnglesToRight(), Vector( 0, 0, 0 ), 0.5 )
	}
	else
	{
		BotAbility( player, mind )
		player.BotCover( titan.EyePosition() )
		mind.move = Time() + 1.5
	}
}

function BotRides( player, mind )
{
	local soul = player.GetTitanSoulBeingRodeoed(), titan = soul.GetTitan()
	player.BotStop()
	if ( !IsValid( titan ) )
		return
	if ( titan.GetTeam() == player.GetTeam() )		// rides a friendly Titan for a while
	{
		BotHands( player, mind )
		if ( RandomInt( 60 ) == 0 )
			player.BotTap( BOT_JUMP )
	}
	else if ( IsValid( soul.rodeoPanel ) )			// shoots into the open hatch
	{
		player.BotLook( soul.rodeoPanel.GetWorldSpaceCenter() )
		player.BotFire( soul.rodeoPanel.s.opened ? 1.0 : 0.0, 0.1 )
		BotReload( player, 0.05 )
	}
}

function BotTravel( player, mind )
{
	if ( mind.enemy && !mind.hurry && Time() - mind.seen > 0.5 && player.entindex() % 2 )		// follows the enemy
	{
		if ( Distance( player.GetOrigin(), mind.place ) > 150 )
		{
			player.BotGo( mind.place, 80.0 )
			return
		}
		mind.enemy = null
	}
	if ( !mind.goal || Time() > mind.goalUntil || !player.BotGoing() )
	{
		if ( mind.goal && !mind.hurry )
			mind.move = Time() + RandomFloat( 0.2, 1.2 )		// looks around
		if ( mind.goal && !player.IsTitan() )
			BotAbility( player, mind )
		BotGoal( player, mind )
	}
	if ( mind.goal && !mind.post )
		player.BotGo( mind.goal, mind.near )
}
