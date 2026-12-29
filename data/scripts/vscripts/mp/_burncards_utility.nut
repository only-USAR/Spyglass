// Helper functions for burn cards

function main()
{
	Globalize( GetActiveBurnCard )
	Globalize( ShouldBurnCardGiveWeapon )
}

function GetActiveBurnCard( player )
{
	return GetPlayerActiveBurnCard( player )
}

function ShouldBurnCardGiveWeapon( cardRef, table, titan )
{
	return GetBurnCardWeapon( cardRef ) != null && ( titan != null ) == ( GetBurnCardLastsUntil( cardRef ) == BC_NEXTTITANDROP )
}
