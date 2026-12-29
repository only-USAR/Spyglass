// Card sets of private matches, by the names in the menu. The first three cards are active, the rest is the deck.
function main()
{
	Globalize( InitBurnCardSets )
	Globalize( AddBurnCardLevelingPack )
	Globalize( InitBurncardPackLevels )
	Globalize( GetBurnCardSetForIndex )
}

function GetBurnCardSetForIndex( index )
{
	local set = []
	foreach ( cardRef in level.burnCards )
		if ( IsPlainCard( cardRef ) && BelongsTo( cardRef, index ) )
			set.append( cardRef )
	ArrayRandomize( set )
	return set
}

function BelongsTo( cardRef, index )
{
	local flags = GetBurnCardFlags( cardRef ), group = GetBurnCardGroup( cardRef ), common = GetBurnCardRarity( cardRef ) == BURNCARD_COMMON
	switch ( index )
	{
		case 0:		// Fair and Balanced
		case 2:		// No Rares
			return common
		case 1:		// All Cards
			return true
		case 3:		// Ghost Match
			return group == BCGROUP_STEALTH || flags & CT_SONAR
		case 4:		// High Velocity
			return group == BCGROUP_SPEED
		case 5:		// Machine War
			return group == BCGROUP_NPC || flags & CT_SPECTRE
		case 6:		// Fightin' Titans
			return flags & ( CT_TITAN | CT_TITAN_WPN )
		case 7:		// Amped Up
			return group == BCGROUP_WEAPON
		case 8:		// CTF Competitive
			return common && ( group == BCGROUP_SPEED || group == BCGROUP_STEALTH || group == BCGROUP_INTEL )
		case 9:		// LTS Competitive
			return common && flags & ( CT_TITAN | CT_TITAN_WPN )
	}
	return false	// No Burn Cards
}

// Packs of the first levels: not needed, the profile starts above them
function InitBurnCardSets() {}
function AddBurnCardLevelingPack( name, cards ) {}
function InitBurncardPackLevels( commons, rares ) {}
