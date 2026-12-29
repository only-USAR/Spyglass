// Loadouts of all players: weapons, sidearm, passives, burn cards

function main()
{
	Globalize( UpdateLoadouts )
	Globalize( SetBotPilotLoadout )
	Globalize( SetBotTitanLoadout )
	Globalize( Wallrun_GiveLoadout )
	Globalize( GiveTitanWeaponsForPlayer )

	level.women <- [ "Sable", "Juno", "Tamsin", "Wren", "Cass" ]		// one in three, as in the default loadouts of the game
}

function UpdateLoadouts( player )
{
	InitPersistentData( player )
	player.SetPersistentVar( "xp", GetXPForLevel( MAX_LEVEL ) )	// everything is unlocked
	player.XPChanged()
	Loader_InitAllLoadoutTables( player )
	SetPilotLoadout( player, player.s.pilotLoadoutCustom, player.s.pilotLoadoutIndex )
	SetTitanLoadout( player, player.s.titanLoadoutCustom, player.s.titanLoadoutIndex )
}

// Bots choose from everything a player can use
function Draw( items )
{
	return Random( items ).ref
}

function DrawMods( weapon )		// a sight if available, usually another mod too
{
	local mods = []
	if ( GetAllItemAttachments( weapon ).len() )
		mods.append( Draw( GetAllItemAttachments( weapon ) ) )
	if ( GetAllItemMods( weapon ).len() && RandomInt( 4 ) )
		mods.append( Draw( GetAllItemMods( weapon ) ) )
	return mods
}

function DrawKit( type )
{
	return PassiveBitfieldFromEnum( Draw( GetAllItemsOfType( type ) ) )
}

function SetBotTitanLoadout( player )
{
	Loader_InitAllLoadoutTables( player )
	SetTitanLoadout( player, false, RandomInt( GetTitanPresets().len() ) )

	local data = player.playerClassData[ "titan" ]
	RandomizeBotLoadout( data, true )
	data.playerSetFile = Random( [ "titan_atlas", "titan_ogre", "titan_stryder" ] )
	data.primaryWeaponMods = DrawMods( data.primaryWeapon )
	data.passive1 = DrawKit( itemType.TITAN_PASSIVE1 )
	data.passive2 = DrawKit( itemType.TITAN_PASSIVE2 )
	data.decal = CoinFlip() ? Draw( GetAllItemsOfType( itemType.TITAN_DECAL ) ) : null
}

function SetBotPilotLoadout( player )
{
	SetPilotLoadout( player, false, RandomInt( GetPilotPresets().len() ) )

	local data = player.playerClassData[ level.pilotClass ]
	RandomizeBotLoadout( data, false )
	data.primaryWeaponMods = DrawMods( data.primaryWeapon )
	data.passive1 = DrawKit( itemType.PILOT_PASSIVE1 )
	data.passive2 = DrawKit( itemType.PILOT_PASSIVE2 )
	foreach ( type in level.botTypes )			// usually what suits the weapon
	{
		if ( !ArrayContains( type.guns, data.primaryWeapon ) )
			continue
		if ( type.ability && RandomInt( 4 ) )
			data.offhandWeapons[ 1 ] = { weapon = type.ability, mods = [] }
		if ( CoinFlip() )
			data.passive1 = PassiveBitfieldFromEnum( type.kit )
	}
	data.playerSetFile = __fileScopes[ "_menu_callbacks" ].GetSetFileFromPrimaryWeaponAndPersistentData( data.primaryWeapon, ArrayContains( level.women, player.GetPlayerName() ) )
}

function CardWeapon( card, type )
{
	return card && card.weaponType == type ? card : null
}

function GiveOffhand( player, ent, offhands, index, card, unlocks )
{
	ent.TakeOffhandWeapon( index )
	if ( card )
		ent.GiveOffhandWeapon( card.weapon, index, card.mods )
	else if ( index in offhands && offhands[ index ].weapon )
		TryAssignOffhand( player, ent, offhands, index, unlocks )
}

function Wallrun_GiveLoadout( player, table )
{
	local card = GetBurnCardWeaponTable( player, table )

	UpdateLastPilotLoadout( player )
	TakeAllPassives( player )
	OnSpawned_GivePassiveLifeLong_Pilot( player )

	local primary = table.primaryWeapon
	local mods = table.primaryWeaponMods
	if ( CardWeapon( card, "PRIMARY" ) )
	{
		primary = card.weapon
		mods = card.mods
	}
	if ( Riff_OSPState() == eOSPState.PistolsOnly || Riff_OSPState() == eOSPState.FirstSpawnOnly && player.s.respawnCount > 1 )
		primary = null

	local first = null
	if ( primary )
	{
		player.GiveWeapon( primary, mods )
		first = primary
	}

	local secondary = CardWeapon( card, "SECONDARY" )
	if ( secondary )
		player.GiveWeapon( secondary.weapon, secondary.mods )
	else if ( table.secondaryWeapon )
		player.GiveWeapon( table.secondaryWeapon, [] )

	local sidearm = CardWeapon( card, "SIDEARM" )
	if ( sidearm )
		player.GiveWeapon( sidearm.weapon, sidearm.mods )
	else if ( table.sidearmWeapon )
		player.GiveWeapon( table.sidearmWeapon, [] )
	if ( !first )
		first = sidearm ? sidearm.weapon : table.sidearmWeapon

	GiveOffhand( player, player, table.offhandWeapons, 0, CardWeapon( card, "OFFHAND0" ), "weapons_pilot_offhands" )
	GiveOffhand( player, player, table.offhandWeapons, 1, CardWeapon( card, "OFFHAND1" ), "weapons_pilot_offhands" )
	LimitAmmo( player )

	if ( first )
		player.SetActiveWeapon( first )
	if ( table.playerSetFile )
	{
		player.SetPlayerSettings( table.playerSetFile )
		player.SetPlayerPilotSettings( table.playerSetFile )
	}
	if ( level.onChangeLoadout )
		level.onChangeLoadout.func.acall( [ level.onChangeLoadout.scope, player ] )
}

function LimitAmmo( player )
{
	local limit = Riff_AmmoLimit()
	if ( limit == eAmmoLimit.Default )
		return

	foreach ( weapon in player.GetMainWeapons() )
	{
		local clip = player.GetWeaponAmmoMaxLoaded( weapon )
		if ( clip > 0 || limit == eAmmoLimit.None )
			weapon.SetWeaponPrimaryAmmoCount( limit == eAmmoLimit.None ? 0 : clip * 2 )
	}

	local offhand = player.GetOffhandWeapon( 0 )
	if ( offhand )
		offhand.SetWeaponPrimaryClipCount( limit == eAmmoLimit.None ? 1 : max( 1, player.GetWeaponAmmoMaxLoaded( offhand ) - 2 ) )
}

function GiveTitanWeaponsForPlayer( player, titan, existingTitan = false )
{
	if ( IsTrainingLevel() )
		return

	local table = player.playerClassData[ "titan" ]
	local card = existingTitan ? null : GetBurnCardWeaponTable( player, table, titan )
	local soul = titan.GetTitanSoul()
	if ( !IsValid( soul ) )
		soul = player.GetTitanSoul()

	UpdateLastTitanLoadout( player )
	if ( table.passive1 )
		GivePassive( soul, table.passive1 )
	if ( table.passive2 )
		GivePassive( soul, table.passive2 )

	local primary = CardWeapon( card, "TITAN_PRIMARY" )
	if ( primary )
		titan.GiveWeapon( primary.weapon, primary.mods )
	else if ( table.primaryWeapon )
		titan.GiveWeapon( table.primaryWeapon, table.primaryWeaponMods )

	GiveOffhand( player, titan, table.offhandWeapons, 0, CardWeapon( card, "TITAN_OFFHAND0" ), "offhands_titans_offensive" )
	GiveOffhand( player, titan, table.offhandWeapons, 1, CardWeapon( card, "TITAN_OFFHAND1" ), "offhands_titans_defensive" )
	if ( titan.IsNPC() )
		GiveNPCTitanTacticalAbility( titan )

	titan.TakeOffhandWeapon( 2 )
	titan.GiveOffhandWeapon( "mp_titanability_fusion_core", 2 )

	if ( IsValid( soul.rocketPod.model ) )
		soul.rocketPod.model.Kill()
	soul.rocketPod.model = null
	if ( LoadoutContainsRocketPodWeapon( player ) )
		CreateTitanRocketPods( soul, titan )
}
