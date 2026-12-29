// Burn cards: the selected card is used at the next spawn or Titanfall and lasts as long as its data defines

const WARNING_RANGE_NEAR = 700
const WARNING_RANGE_FAR = 1500

function main()
{
	Globalize( InitBurnCardPersistence )
	Globalize( BurnCard_PlayerConnected )
	Globalize( BurnCard_RefreshPlayer )
	Globalize( ChangedPlayerBurnCards )
	Globalize( FillBurnCardDeckFromArray )
	Globalize( OnPlayerSpawnedTryActivateBurnCard )
	Globalize( StopActiveBurnCard )
	Globalize( BurnCardOnDeath )
	Globalize( TryBecomeTitanBurnCard )
	Globalize( TryBurnCardRewardForLevel )
	Globalize( AddBurnCardToEntity )
	Globalize( EntityPickedUpBurnCard )
	Globalize( GenerateBurnCardPacks )
	Globalize( BurncardsAutoFillEmptyActiveSlots )
	Globalize( LogPlayerStat_BurncardDiscard )
	Globalize( IsPlainCard )
	Globalize( FreePlacesInDeck )
	Globalize( GiveBurnCards )

	RegisterSignal( "StartBurnCardEffect" )
	RegisterSignal( "StopBurnCardEffect" )
	RegisterSignal( "RefreshDice" )

	AddClientCommandCallback( "BCActivateCard", ClientCommand_BCActivateCard )
	AddClientCommandCallback( "BCDeActivateCard", ClientCommand_BCDeActivateCard )
	AddClientCommandCallback( "OpenBurnCardMenu", ClientCommand_OpenBurnCardMenu )
	AddCallback_OnPlayerKilled( EndCardWithLife )

	if ( IsLobby() )
		IncludeFile( "menu/_burncards_lobby" )			// selecting and selling
}

// A new deck contains every card once. Private matches have a deck of their own, chosen in their lobby.
function InitBurnCardPersistence( player )
{
	player.SetPersistentVar( "burncardStoryProgress", BURNCARD_STORY_PROGRESS_COMPLETE )
	SetPlayerBurnCardActiveSlotID( player, null )
	player.SetActiveBurnCardIndex( BURNCARD_INDEX_EMPTY )
	player.SetPersistentVar( "onDeckBurnCardIndex", -1 )
	if ( player.IsBot() || IsPrivateMatch() )
		return

	if ( !player.GetPersistentVar( "previouslyInitialized" ) )
	{
		foreach ( slot, cardRef in [ "bc_rspn101_m2", "bc_free_build_time_2", "bc_minimap" ] )
			SetPlayerLastActiveBurnCardFromSlot( player, slot, cardRef )
		player.SetPersistentVar( "bc.autofill", true )
		local cards = []
		foreach ( cardRef in level.burnCards )
			if ( IsPlainCard( cardRef ) )
				cards.append( { cardRef = cardRef, new = false } )
		FillBurnCardDeckFromArray( player, cards )
	}
	if ( player.GetPersistentVar( "bc.autofill" ) )
		BurncardsAutoFillEmptyActiveSlots( player )
}

// Refills an empty slot: the previous card, else one of the same group, else any
function BurncardsAutoFillEmptyActiveSlots( player )
{
	local deck = GetPlayerBurnCardDeck( player ), slots = __fileScopes[ "_burncards_shared" ]._GetActiveBurnCardsPersDataPrefix()
	for ( local slot = 0; slot < GetPlayerMaxActiveBurnCards( player ) && deck.len(); slot++ )
	{
		if ( GetPlayerActiveBurnCardSlotContents( player, slot ) )
			continue
		local last = player.GetPersistentVar( slots + "[" + slot + "].lastCardRef" ), best = 0, value = 0
		foreach ( i, card in deck )
		{
			local like = card.cardRef == last ? 2 : last in level.burnCardsByName && GetBurnCardGroup( card.cardRef ) == GetBurnCardGroup( last ) ? 1 : 0
			if ( like <= value )
				continue
			best = i
			value = like
		}
		SetPlayerActiveBurnCardSlotContents( player, slot, deck[ best ].cardRef, false )
		deck.remove( best )
	}
	FillBurnCardDeckFromArray( player, deck )
}

function IsPlainCard( cardRef )			// cards that were never released are excluded
{
	return cardRef != "bc_auto_refill" && cardRef != "bc_dice_ondeath"
}

function FreePlacesInDeck( player )
{
	return GetPlayerMaxStoredBurnCards( player ) - GetPlayerTotalBurnCards( player )
}

// Returns the deck positions of the cards that were added
function GiveBurnCards( player, cards )
{
	local deck = GetPlayerBurnCardDeck( player ), room = FreePlacesInDeck( player ), given = []
	foreach ( cardRef in cards )
	{
		if ( given.len() >= room )
			break
		if ( !( cardRef in level.burnCardsByName ) )			// "random"
			cardRef = Random( level.burnCardsOfRarity[ RandomInt( 8 ) ? BURNCARD_COMMON : BURNCARD_RARE ] )
		deck.append( { cardRef = cardRef, new = true } )
		given.append( GetBurnCardIndex( cardRef ) )
	}
	FillBurnCardDeckFromArray( player, deck )
	return given
}

function LogPlayerStat_BurncardDiscard( player, index ) {}

function FillBurnCardDeckFromArray( player, cards )
{
	local size = PersistenceGetArrayCount( __fileScopes[ "_burncards_shared" ]._GetBurnCardDeckPersDataPrefix() )
	for ( local i = 0; i < size; i++ )
		SetPlayerBurnCardFromDeck( player, i, i < cards.len() ? cards[ i ] : null )
}

function BurnCard_PlayerConnected( player ) {}
function BurnCard_RefreshPlayer( player )
{
	if ( IsLobby() )
		UpdateBurnCardSet( player, GetCurrentPlaylistVarInt( "burn_cards_set", 0 ) )			// private matches only
}

function ChangedPlayerBurnCards( player )
{
	Remote.CallFunction_NonReplay( player, "SCB_RefreshCards" )
	Remote.CallFunction_UI( player, "SCB_UpdateEmptySlots" )
}

function ClientCommand_BCActivateCard( player, ... )
{
	if ( vargc < 1 )
		return false
	local slot = vargv[ 0 ].tointeger()
	if ( slot < 0 || slot >= GetPlayerMaxActiveBurnCards( player ) || !GetPlayerActiveBurnCardSlotContents( player, slot ) )
		return false
	local again = vargc > 1 && vargv[ 1 ] == "toggle" && GetPlayerBurnCardOnDeckIndex( player ) == slot
	SetPlayerBurnCardOnDeckIndex( player, again ? null : slot )
	return true
}

function ClientCommand_OpenBurnCardMenu( player, ... )
{
	Remote.CallFunction_UI( player, "ServerCallback_OpenBurnCardMenu" )
	return true
}

function ClientCommand_BCDeActivateCard( player, ... )
{
	SetPlayerBurnCardOnDeckIndex( player, null )
	return true
}

function OnPlayerSpawnedTryActivateBurnCard( player, table, titan )
{
	local bot = player.IsBot(), slot = bot ? null : GetPlayerBurnCardOnDeckIndex( player ), cardRef = slot != null ? GetPlayerActiveBurnCardSlotContents( player, slot ) : null
	if ( bot && !RandomInt( 5 ) )
		cardRef = Random( IsPrivateMatch() ? GetBurnCardSetForIndex( GetCurrentPlaylistVarInt( "burn_cards_set", 0 ) ) : level.burnCardsOfRarity[ BURNCARD_COMMON ] )
	if ( bot && cardRef && GetBurnCardFlags( cardRef ) & CT_BUILDTIME )		// not for bots: they wait for their Titans
		return
	if ( !cardRef || !IsPlainCard( cardRef ) || ( titan != null ) != ( GetBurnCardLastsUntil( cardRef ) == BC_NEXTTITANDROP ) )
		return

	StopActiveBurnCard( player )
	if ( !bot )
	{
		SetPlayerActiveBurnCardSlotContents( player, slot, null, false )
		SetPlayerLastActiveBurnCardFromSlot( player, slot, cardRef )
		SetPlayerBurnCardOnDeckIndex( player, null )
		SetPlayerBurnCardActiveSlotID( player, slot )
	}

	local index = GetBurnCardIndex( cardRef )
	player.SetActiveBurnCardIndex( index )
	player.Signal( "StartBurnCardEffect" )
	AddPlayerScore( player, GetBurnCardRarity( cardRef ) == BURNCARD_COMMON ? "UsedBurnCard_Common" : "UsedBurnCard_Rare" )
	foreach ( other in GetPlayerArray() )
		Remote.CallFunction_NonReplay( other, "ServerCallback_PlayerUsesBurnCard", player.GetEncodedEHandle(), index, false )

	local flags = GetBurnCardServerFlags( cardRef )
	if ( flags )
	{
		GiveServerFlag( player, flags )
		player.UpdateMoveSpeedScale()
	}
	thread CardEffect( player, cardRef )

	if ( GetBurnCardLastsUntil( cardRef ) == BC_NEXTSPAWN )
		StopActiveBurnCard( player )
}

function StopActiveBurnCard( player )
{
	local cardRef = GetPlayerActiveBurnCard( player )
	if ( !cardRef )
		return

	local flags = GetBurnCardServerFlags( cardRef )
	if ( flags )
	{
		TakeServerFlag( player, flags )
		player.UpdateMoveSpeedScale()
	}
	local passive = GetBurnCardPassive( cardRef )
	if ( passive )
		TakePassive( player, passive )

	player.Signal( "StopBurnCardEffect" )
	player.SetActiveBurnCardIndex( BURNCARD_INDEX_EMPTY )
	if ( !player.IsBot() )
		SetPlayerBurnCardActiveSlotID( player, null )
}

function BurnCardOnDeath( player, attacker, lastsUntil )
{
	local cardRef = GetPlayerActiveBurnCard( player )
	if ( cardRef && GetBurnCardLastsUntil( cardRef ) == lastsUntil )
		StopActiveBurnCard( player )
}

function EndCardWithLife( player, damageInfo )
{
	BurnCardOnDeath( player, damageInfo.GetAttacker(), BC_NEXTDEATH )
}

function TryBecomeTitanBurnCard( player )
{
	if ( !player.IsBot() )
		Remote.CallFunction_NonReplay( player, "ServerCallback_TitanDialogueBurnCardVO" )
	BurnCardOnDeath( player, null, BC_NEXTTITAN )
}

function CardEffect( player, cardRef )
{
	player.EndSignal( "Disconnected" )
	player.EndSignal( "OnDeath" )
	if ( GetBurnCardLastsUntil( cardRef ) == BC_NEXTDEATH )
		player.EndSignal( "StopBurnCardEffect" )

	switch ( cardRef )
	{
		case "bc_free_build_time_1":
			DecrementBuildTimer( player, 40 )
			break

		case "bc_free_build_time_2":
			DecrementBuildTimer( player, 80 )
			break

		case "bc_cloak_forever":
			WaitEndFrame()
			EnableCloakForever( player )
			break

		case "bc_stim_forever":
			WaitEndFrame()
			StimPlayer( player, USE_TIME_INFINITE )
			break

		case "bc_sonar_forever":
		case "bc_auto_sonar":
			WaitEndFrame()
			waitthread LoopSonarAudioPing( player, true )
			break

		case "bc_minimap_scan":
			waitthread ScanMinimapUntilDeath( player )
			break

		case "bc_pilot_warning":
			waitthread WarnOfPilots( player )
			break

		case "bc_double_agent":
			player.SetNoTarget( true )
			OnThreadEnd(
				function() : ( player )
				{
					if ( IsValid( player ) )
						player.SetNoTarget( false )
				}
			)
			WaitForever()
			break

		case "bc_summon_atlas":
		case "bc_summon_ogre":
		case "bc_summon_stryder":
			player.playerClassData[ "titan" ].playerSetFile = "titan_" + cardRef.slice( 10 )
			ForceTitanBuildComplete( player )
			break
	}
}

function WarnOfPilots( player )
{
	for ( ;; )
	{
		local near = WARNING_RANGE_FAR
		foreach ( enemy in GetPlayerArrayOfTeam( GetOtherTeam( player.GetTeam() ) ) )
			if ( IsAlive( enemy ) && enemy.IsHuman() )
				near = min( near, Distance( enemy.GetOrigin(), player.GetOrigin() ) )

		if ( near < WARNING_RANGE_NEAR )
			EmitSoundOnEntityOnlyToPlayer( player, player, "BurnCard_SpiderSense_CloseWarn" )
		else if ( near < WARNING_RANGE_FAR )
			EmitSoundOnEntityOnlyToPlayer( player, player, "BurnCard_SpiderSense_DistantWarn" )
		wait 1.0
	}
}

// Not used: cards come from the black market and from challenges
function TryBurnCardRewardForLevel( player, newLevel ) {}
function AddBurnCardToEntity( ent, type, team ) {}
function EntityPickedUpBurnCard( player, ent ) {}
function GenerateBurnCardPacks() {}
