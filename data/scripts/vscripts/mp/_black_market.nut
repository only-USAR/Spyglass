// Black market. Everything is free (shop_price_modifier in playlists.txt), packs contain what their descriptions say.

const PERISHABLES = "bm.blackMarketPerishables"
const RARE_CARD_IN = 8

function main()
{
	Globalize( BlackMarket_PlayerConnected )
	Globalize( AddCoins )
	Globalize( GetItemInPlayerPerishables )
	Globalize( CanBuyPerishable )

	level.shopLootTable <- level.shopInventoryData
	AddClientCommandCallback( "ShopPurchaseRequest", ShopPurchaseRequest )
}

// The offered cards change every day
function BlackMarket_PlayerConnected( player )
{
	if ( player.IsBot() || !IsLobby() )
		return
	if ( GetPlayerPerishable( player, 0 ).nextRestockDate > Daily_GetCurrentTime() )
		return
	local cards = CardsLike( "" )
	ArrayRandomize( cards )
	for ( local i = 0; i < PersistenceGetArrayCount( PERISHABLES ); i++ )
	{
		local offer = PERISHABLES + "[" + i + "]."
		player.SetPersistentVar( offer + "nextRestockDate", ( Daily_GetDay() + 1 ) * SECONDS_PER_DAY )
		player.SetPersistentVar( offer + "perishableType", "perishable_burncard" )
		player.SetPersistentVar( offer + "cardRef", cards[ i ] )
		player.SetPersistentVar( offer + "coinCost", GetBurnCardRarity( cards[ i ] ) == BURNCARD_RARE ? 10000 : 2500 )
		player.SetPersistentVar( offer + "new", true )
	}
	player.SetPersistentVar( "bm.newBlackMarketItems", true )
}

function GetItemInPlayerPerishables( player, itemID )
{
	for ( local i = 0; i < PersistenceGetArrayCount( PERISHABLES ); i++ )
	{
		local perishable = GetPlayerPerishable( player, i )
		if ( perishable.perishableType != null && perishable.cardRef == itemID )
			return { perishable = perishable, index = i }
	}
	return null
}

function CanBuyPerishable( player, perishable )
{
	return FreePlacesInDeck( player ) > 0 ? eShopResponseType.SUCCESS_PERISHABLE : eShopResponseType.FAIL_BURN_CARDS_FULL
}

function ShopPurchaseRequest( player, itemID )
{
	local answer = IsLobby() ? CanBuyItem( itemID, player ) : eShopResponseType.FAIL_UNKNOWN_ERROR
	if ( answer == eShopResponseType.SUCCESS_PERISHABLE )
	{
		player.SetPersistentVar( PERISHABLES + "[" + GetItemInPlayerPerishables( player, itemID ).index + "].perishableType", null )
		GiveBurnCards( player, [ itemID ] )
	}
	Remote.CallFunction_UI( player, "ServerCallback_ShopPurchaseStatus", answer )
	if ( answer != eShopResponseType.SUCCESS )
		return true

	local item = level.shopInventoryData[ itemID ]
	SetCoins( player, player.GetPersistentVar( "bm.coinCount" ) - item.coinCost )
	if ( item.itemType == eShopItemType.BURNCARD_PACK )
	{
		local cards = GiveBurnCards( player, OpenPack( item ) )
		cards.resize( 6, null )
		Remote.CallFunction_UI( player, "ServerCallback_ShopOpenBurnCardPack", cards[0], cards[1], cards[2], cards[3], cards[4], cards[5] )
		return true
	}
	if ( item.itemType == eShopItemType.CHALLENGE_SKIP )
		player.SetPersistentVar( "bm.challengeSkips", player.GetPersistentVar( "bm.challengeSkips" ) + 1 )
	Remote.CallFunction_UI( player, "ServerCallback_ShopOpenGenericItem", item.itemIndex )
	return true
}

function OpenPack( item )
{
	local common = [], rare = [], cards = []
	foreach ( cardRef in CardsLike( item.itemID ) )
		( GetBurnCardRarity( cardRef ) == BURNCARD_RARE ? rare : common ).append( cardRef )
	for ( local i = 0; i < item.itemCount; i++ )
		cards.append( Random( item.itemID == "shop_bc_pack_core_premium" || item.rareCount && rare.len() && !RandomInt( RARE_CARD_IN ) ? rare : common ) )
	return cards
}

function CardsLike( pack )
{
	local wanted = 0, unwanted = 0, cards = []
	switch ( pack )
	{
		case "shop_bc_ability_pack":
			wanted = CT_CLOAK | CT_STIM | CT_SONAR | CT_TACTICAL
			break
		case "shop_bc_ordnance_pack":
			wanted = CT_FRAG | CT_ORDNANCE
			break
		case "shop_bc_boost_pack":
			wanted = CT_BUILDTIME | CT_XP
			break
		case "shop_bc_weapons_pack":
			wanted = CT_WEAPON | CT_PRIMARY
			unwanted = CT_FRAG
			break
		case "shop_bc_intel_pack":
			wanted = CT_INTEL | CT_NPC
			break
		case "shop_bc_pack_titan":
			wanted = CT_TITAN | CT_TITAN_WPN
			break
		case "shop_bc_pack_team_defense":
			wanted = CT_ANTI_TITAN | CT_FRAG | CT_TITAN_WPN | CT_HUNT
			break
	}
	foreach ( cardRef in level.burnCards )
	{
		local flags = GetBurnCardFlags( cardRef )
		if ( !IsPlainCard( cardRef ) || wanted && !( flags & wanted ) || flags & unwanted )
			continue
		cards.append( cardRef )
	}
	return cards
}

function AddCoins( player, amount, type )
{
	amount = ( amount * GetCoinEarnModifier() ).tointeger()
	foreach ( name, more in { ["bm.coin_rewards[" + type + "]"] = amount, ["bm.coin_reward_counts[" + type + "]"] = 1, ["cu8achievement.ach_blackMarketCreditsEarned"] = amount } )
		player.SetPersistentVar( name, player.GetPersistentVar( name ) + more )
	SetCoins( player, player.GetPersistentVar( "bm.coinCount" ) + amount )
}

function SetCoins( player, coins )
{
	player.SetPersistentVar( "bm.coinCount", min( coins, CURRENCY_COIN_WALLET_MAX ).tointeger() )
}
