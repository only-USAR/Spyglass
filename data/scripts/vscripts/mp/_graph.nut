// Runs when server.dll has built the node graph of a map (graph.cpp): Respawn's own search for landing spots of Titans, pods and ships,
// a few nodes per frame. The finished graph is saved.

function Analyse()
{
	local paths = __fileScopes[ "_flightpath_shared" ]
	level.ainTestTitan <- CreateNPCTitanFromSettings( "titan_atlas", TEAM_IMC, Vector( 0, 0, 0 ), Vector( 0, 0, 0 ) )
	level.ainTestTitan.SetInvulnerable()
	level.ainTestTitan.SetNoTarget( true )
	level.ainTestTitan.Hide()
	DisableRodeo( level.ainTestTitan )
	level.testHardPoints = GetEntArrayByClass_Expensive( "info_hardpoint" )
	level.testFlagSpawnPoints = GetEntArrayByClass_Expensive( "info_spawnpoint_flag" )

	foreach ( model, anims in level.ainAnalysisIndices )
	{
		foreach ( anim, _ in anims )
		{
			local step = GetAnalysisForModel( model, anim ).iterator
			for ( local node = 0, done = 0; node < GetNodeCount(); node += step )
			{
				level.activeNodeAnalysis = true
				paths.AddNewAnalysis( model, anim, node )
				level.activeNodeAnalysis = false
				if ( ++done % 25 == 0 )
					wait 0
			}
		}
	}

	if ( IsValid( level.ainTestTitan ) )
		level.ainTestTitan.Destroy()
	GraphFinished()
	paths.CreateFallbackNodes()
}

thread Analyse()
