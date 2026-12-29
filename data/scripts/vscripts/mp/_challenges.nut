// Challenges follow their statistic, the client displays them

function main()
{
	Globalize( InitChallenges )
	Globalize( ChallengeStat )
	level.challengesOfStat <- {}
}

function InitChallenges()
{
	foreach ( ref, data in level.challengeData )
	{
		local stat = data.linkedStat
		if ( !stat )
			continue
		local key = stat.category + stat.alias + stat.weapon
		if ( !( key in level.challengesOfStat ) )
			level.challengesOfStat[ key ] <- []
		level.challengesOfStat[ key ].append( ref )
	}
}

function ChallengeStat( player, category, alias, weapon, amount )
{
	local key = category + alias + weapon
	if ( !( key in level.challengesOfStat ) || !( "challengeProgress" in player.s ) )
		return
	foreach ( ref in level.challengesOfStat[ key ] )
	{
		if ( IsChallengeComplete( ref, player ) || IsDailyChallenge( ref ) && !IsActiveDailyChallenge( ref, player ) )
			continue
		local tier = GetCurrentChallengeTier( ref, player )
		UpdateLocalChallengeProgress( ref, player, amount )
		local progress = player.s.challengeProgress[ ref ], complete = IsChallengeComplete( ref, player )
		local done = complete || GetCurrentChallengeTier( ref, player ) > tier
		player.SetPersistentVar( GetChallengeStorageArrayNameForRef( ref ) + "[" + ref + "].progress", progress )
		if ( amount >= 1 || done )
			Remote.CallFunction_NonReplay( player, "ServerCallback_UpdateClientChallengeProgress", GetChallengeID( ref ), progress, done )
		if ( !done )
			continue
		AddPlayerScore( player, "ChallengeCompleted" )
		AddXP( GetChallengeXPReward( ref, tier ), player, XP_TYPE.CHALLENGE )
		if ( IsDailyChallenge( ref ) )
			AddCoins( player, COIN_REWARD_DAILY_CHALLENGE, eCoinRewardType.DAILY_CHALLENGE )
		foreach ( card in GiveBurnCards( player, GetChallengeBurnCardRewards( ref, tier, player ) ) )
			Remote.CallFunction_NonReplay( player, "ServerCallback_PlayerEarnedBurnCard", card )
		UpdatePlayerStat( player, "misc_stats", "challengeTiersCompleted" )
		if ( complete )
			UpdatePlayerStat( player, "misc_stats", IsDailyChallenge( ref ) ? "dailyChallengesCompleted" : IsCoopChallenge( ref ) ? "coopChallengesCompleted" : "challengesCompleted" )
	}
}
