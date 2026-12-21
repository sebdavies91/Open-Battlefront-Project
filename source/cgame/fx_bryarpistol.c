// Bryar Pistol Weapon Effects

#include "cg_local.h"
#include "fx_local.h"
#include "../shared/obp_force_charge.h"

static qboolean CG_ShouldRenderFarProjectileFX( const centity_t *cent )
{
	vec3_t toViewer;
	float distSq;
	const int phase = cg.clientFrame + cent->currentState.number;
	const int snapshotLoad = cg.snap ? cg.snap->numEntities : 0;

	VectorSubtract( cent->lerpOrigin, cg.refdef.vieworg, toViewer );
	distSq = VectorLengthSquared( toViewer );

	/* R147: once a snapshot represents a dense mass battle, every ordinary
	 * projectile uses the single-primitive line path.  Do not intermittently
	 * allocate full glow/trail FX in the same frame that hundreds of actors and
	 * missiles are being rendered; the cheap path is intentionally continuous. */
	if ( snapshotLoad >= 384 )
		return qfalse;

	/* R146: when snapshots contain a genuine mass-fire population, spend the
	 * renderer/FX budget on the cheap line that is always visible and sample the
	 * expensive glow/trail less often. */
	if ( snapshotLoad >= 1536 )
	{
		if ( distSq > (1000.0f * 1000.0f) )
			return ( (phase & 7) == 0 );
		if ( distSq > (600.0f * 600.0f) )
			return ( (phase & 3) == 0 );
	}
	else if ( snapshotLoad >= 1024 )
	{
		if ( distSq > (1600.0f * 1600.0f) )
			return ( (phase & 7) == 0 );
		if ( distSq > (900.0f * 900.0f) )
			return ( (phase & 3) == 0 );
	}

	if ( distSq > (1600.0f * 1600.0f) )
	{
		return ( (phase & 3) == 0 );
	}

	if ( distSq > (900.0f * 900.0f) )
	{
		return ( (phase & 1) == 0 );
	}

	return qtrue;
}

/*
-------------------------

	MAIN FIRE

-------------------------
FX_BryarProjectileThink
-------------------------
*/
void FX_BryarProjectileThink(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 38.0f, 2.8f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );
	
}
void FX_BryarProjectileThink2(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 45, 255, 55, 38.0f, 2.8f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.greenShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarProjectileThink3(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 70, 130, 255, 38.0f, 2.8f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.blueShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarProjectileThink4(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 220, 45, 38.0f, 2.8f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.yellowShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarProjectileThink5(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 190, 70, 255, 38.0f, 2.8f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.purpleShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarProjectileThink6(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 55, 45, 38.0f, 2.8f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
/*
-------------------------
FX_BryarHitWall
-------------------------
*/
void FX_BryarHitWall( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.blasterWallImpactEffect, origin, normal, -1, -1 );
}

/*
-------------------------
FX_BryarHitPlayer
-------------------------
*/
void FX_BryarHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{

		trap_FX_PlayEffectID( cgs.effects.blasterFleshImpactEffect, origin, normal, -1, -1 );

}


/*
-------------------------

	ALT FIRE

-------------------------
FX_BryarAltProjectileThink
-------------------------
*/
void FX_BryarAltProjectileThink(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{

			// just add ourselves over, and over, and over when we are charged
		trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );
	

	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );
	
}
void FX_BryarAltProjectileThink2(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 45, 255, 55, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{

			// just add ourselves over, and over, and over when we are charged
		trap_FX_PlayEffectID( cgs.effects.greenShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.greenShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarAltProjectileThink3(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 70, 130, 255, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{

			// just add ourselves over, and over, and over when we are charged
		trap_FX_PlayEffectID( cgs.effects.blueShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.blueShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarAltProjectileThink4(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 220, 45, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{

			// just add ourselves over, and over, and over when we are charged
		trap_FX_PlayEffectID( cgs.effects.yellowShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.yellowShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarAltProjectileThink5(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 190, 70, 255, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{

			// just add ourselves over, and over, and over when we are charged
		trap_FX_PlayEffectID( cgs.effects.purpleShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.purpleShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarAltProjectileThink6(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 55, 45, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{

			// just add ourselves over, and over, and over when we are charged
		trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
/*
-------------------------
FX_BryarAltHitWall
-------------------------
*/
void FX_BryarAltHitWall( vec3_t origin, vec3_t normal, int power )
{

		trap_FX_PlayEffectID( cgs.effects.blasterWallImpactEffect, origin, normal, -1, -1 );

	
}

/*
-------------------------
FX_BryarAltHitPlayer
-------------------------
*/
void FX_BryarAltHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{

		trap_FX_PlayEffectID( cgs.effects.blasterFleshImpactEffect, origin, normal, -1, -1 );

}

/*
-------------------------

	MAIN FIRE

-------------------------
FX_BryarOldProjectileThink
-------------------------
*/
void FX_BryarOldProjectileThink(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 45, 255, 55, 40.0f, 3.0f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.greenShotEffect, cent->lerpOrigin, forward, -1, -1 );
	

}
void FX_BryarOldProjectileThink2(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 40.0f, 3.0f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );


}
void FX_BryarOldProjectileThink3(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 55, 45, 40.0f, 3.0f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );


}
void FX_BryarOldProjectileThink4(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 55, 45, 40.0f, 3.0f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );


}
void FX_BryarOldProjectileThink5(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 255, 255, 40.0f, 3.0f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.whiteShotEffect, cent->lerpOrigin, forward, -1, -1 );


}
void FX_BryarOldProjectileThink6(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 40.0f, 3.0f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );


}

/*
-------------------------
FX_BryarOldHitWall
-------------------------
*/
void FX_BryarOldHitWall( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.blasterWallImpactEffect, origin, normal, -1, -1 );
}

/*
-------------------------
FX_BryarOldHitPlayer
-------------------------
*/
void FX_BryarOldHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{

		trap_FX_PlayEffectID( cgs.effects.blasterFleshImpactEffect, origin, normal, -1, -1 );

}


/*
-------------------------

	ALT FIRE

-------------------------
FX_BryarOldAltProjectileThink
-------------------------
*/
void FX_BryarOldAltProjectileThink(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 45, 255, 55, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{
		// just add ourselves over, and over, and over when we are charged

	
		trap_FX_PlayEffectID( cgs.effects.greenShotEffect, cent->lerpOrigin, forward, -1, -1 );
	

	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.greenShotEffect, cent->lerpOrigin, forward, -1, -1 );
	
}
void FX_BryarOldAltProjectileThink2(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{
		// just add ourselves over, and over, and over when we are charged

		trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarOldAltProjectileThink3(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 55, 45, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{
		// just add ourselves over, and over, and over when we are charged

		trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarOldAltProjectileThink4(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 55, 45, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{
		// just add ourselves over, and over, and over when we are charged

		trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarOldAltProjectileThink5(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 255, 255, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{
		// just add ourselves over, and over, and over when we are charged

		trap_FX_PlayEffectID( cgs.effects.whiteShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.whiteShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BryarOldAltProjectileThink6(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;
	int t;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 40.0f, 3.0f );
		return;
	}

	// see if we have some sort of extra charge going on
	for (t = 1; t < cent->currentState.generic1; t++ )
	{
		// just add ourselves over, and over, and over when we are charged

		trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );


	}

	//	for ( int t = 1; t < cent->gent->count; t++ )	// The single player stores the charge in count, which isn't accessible on the client


	trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
/*
-------------------------
FX_BryarOldAltHitWall
-------------------------
*/
void FX_BryarOldAltHitWall( vec3_t origin, vec3_t normal, int power )
{

		trap_FX_PlayEffectID( cgs.effects.blasterWallImpactEffect, origin, normal, -1, -1 );

}

/*
-------------------------
FX_BryarOldAltHitPlayer
-------------------------
*/
void FX_BryarOldAltHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{

		trap_FX_PlayEffectID( cgs.effects.blasterFleshImpactEffect, origin, normal, -1, -1 );

}
//TURRET
/*
-------------------------
FX_TurretProjectileThink
-------------------------
*/
void FX_TurretProjectileThink(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 70, 45, 40.0f, 3.0f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.turretShotEffect, cent->lerpOrigin, forward, -1, -1 );
}

/*
-------------------------
FX_TurretHitWall
-------------------------
*/
void FX_TurretHitWall( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.blasterWallImpactEffect, origin, normal, -1, -1 );
}

/*
-------------------------
FX_TurretHitPlayer
-------------------------
*/
void FX_TurretHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{

		trap_FX_PlayEffectID( cgs.effects.blasterFleshImpactEffect, origin, normal, -1, -1 );

}



//CONCUSSION (yeah, should probably make a new file for this.. or maybe just move all these stupid semi-redundant fx_ functions into one file)
/*
-------------------------
FX_ConcussionHitWall
-------------------------
*/
void FX_ConcussionHitWall( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.concussionImpactEffect, origin, normal, -1, -1 );		
}
void FX_ConcussionHitWall2( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.concussionImpactEffect2, origin, normal, -1, -1 );		
}
void FX_ConcussionHitWall3( vec3_t origin, vec3_t normal )
{	
	trap_FX_PlayEffectID( cgs.effects.concussionImpactEffect3, origin, normal, -1, -1 );	
}
void FX_ConcussionHitWall4( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.concussionImpactEffect4, origin, normal, -1, -1 );	
}
void FX_ConcussionHitWall5( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.repeaterWallImpactEffect, origin, normal, -1, -1 );		
}
void FX_ConcussionHitWall6( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.repeaterWallImpactEffect, origin, normal, -1, -1 );		
}
/*
-------------------------
FX_ConcussionHitPlayer
-------------------------
*/
void FX_ConcussionHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{
	trap_FX_PlayEffectID( cgs.effects.concussionImpactEffect, origin, normal, -1, -1 );	
}
void FX_ConcussionHitPlayer2( vec3_t origin, vec3_t normal, qboolean humanoid )
{
	trap_FX_PlayEffectID( cgs.effects.concussionImpactEffect2, origin, normal, -1, -1 );		
}
void FX_ConcussionHitPlayer3( vec3_t origin, vec3_t normal, qboolean humanoid )
{
	trap_FX_PlayEffectID( cgs.effects.concussionImpactEffect3, origin, normal, -1, -1 );
}
void FX_ConcussionHitPlayer4( vec3_t origin, vec3_t normal, qboolean humanoid )
{
	trap_FX_PlayEffectID( cgs.effects.concussionImpactEffect4, origin, normal, -1, -1 );
}
void FX_ConcussionHitPlayer5( vec3_t origin, vec3_t normal, qboolean humanoid )
{
	trap_FX_PlayEffectID( cgs.effects.repeaterWallImpactEffect, origin, normal, -1, -1 );	
}
void FX_ConcussionHitPlayer6( vec3_t origin, vec3_t normal, qboolean humanoid )
{
	trap_FX_PlayEffectID( cgs.effects.repeaterWallImpactEffect, origin, normal, -1, -1 );	
}
/*
-------------------------
FX_ConcussionProjectileThink
-------------------------
*/
void FX_ConcussionProjectileThink(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 255, 255, 40.0f, 3.0f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.concussionShotEffect, cent->lerpOrigin, forward, -1, -1 );
	
	
}
void FX_ConcussionProjectileThink2(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 45, 45, 40.0f, 3.0f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.concussionShotEffect2, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_ConcussionProjectileThink3(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 40.0f, 3.0f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.concussionShotEffect3, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_ConcussionProjectileThink4(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 235, 40, 40.0f, 3.0f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.concussionShotEffect4, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_ConcussionProjectileThink5(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 40.0f, 3.0f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_ConcussionProjectileThink6(  centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 255, 255, 44.0f, 3.2f );
		return;
	}
	

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect, cent->lerpOrigin, forward, -1, -1 );

	
}
/*
---------------------------
FX_ConcAltShot
---------------------------
*/
static vec3_t WHITE	={1.0f,1.0f,1.0f};


void FX_ConcAltShot( vec3_t start, vec3_t end )
{
	//"concussion/beam"
	trap_FX_AddLine( start, end, 0.1f, 10.0f, 0.0f, 
							1.0f, 0.0f, 0.0f,
							WHITE, WHITE, 0.0f,
							175, trap_R_RegisterShader( "gfx/misc/whiteline2" ), 
							FX_SIZE_LINEAR | FX_ALPHA_LINEAR );

	// add some beef
	trap_FX_AddLine( start, end, 0.1f, 7.0f, 0.0f, 
						1.0f, 0.0f, 0.0f,
						WHITE, WHITE, 0.0f,
						150, trap_R_RegisterShader( "gfx/misc/whiteline2" ), 
						FX_SIZE_LINEAR | FX_ALPHA_LINEAR );
}



/* Pulse Cannon: original orange primary projectile and matched orange beam
 * and its endpoint is exactly the server trace endpoint, in either view. */
void FX_PulseCannonBeam(vec3_t start, vec3_t end)
{
	vec3_t pulseOrange = {1.0f, 0.43f, 0.06f};
	vec3_t core = {1.0f, 0.77f, 0.35f};
	qhandle_t shader = trap_R_RegisterShader("gfx/misc/whiteline2");

	trap_FX_AddLine(start, end, 2.4f, 0.1f, 0.0f,
		0.85f, 0.0f, 0.0f, pulseOrange, pulseOrange, 0.0f,
		160, shader, FX_SIZE_LINEAR | FX_ALPHA_LINEAR);
	trap_FX_AddLine(start, end, 0.8f, 0.1f, 0.0f,
		1.0f, 0.0f, 0.0f, core, core, 0.0f,
		120, shader, FX_SIZE_LINEAR | FX_ALPHA_LINEAR);
}

/* A ring is geometry, not an alpha-dependent quad texture. The draw path
 * builds a thick curved pressure front from each local entity every frame. */
static int sonicReceipt[MAX_GENTITIES][2];

void FX_ResetGeonosianShockwaves(void)
{
    memset(sonicReceipt, 0, sizeof(sonicReceipt));
}

void FX_GeonosianShockwave(vec3_t start, vec3_t direction, qboolean altFire)
{
    vec3_t forward;
    int i;
    const int duration = altFire ? 700 : 850;
    const float range = altFire ? 768.0f : 1200.0f;
    qhandle_t shader;
    if (!CG_OBP_ProjectileVectorIsFinite(start) || !CG_OBP_ProjectileVectorIsFinite(direction) ||
        VectorNormalize2(direction, forward) <= 0.0f) return;
    /* This material is created natively by both OBP renderers. */
    shader = trap_R_RegisterShader("*obp_fx_fallback");
    for (i = 0; i < 3; i++)
    {
        localEntity_t *le = CG_AllocLocalEntity();
        refEntity_t *re;
        if (!le) break;
        re = &le->refEntity;
        le->leType = LE_OBP_SONIC_RING;
        le->startTime = cg.time + i * 95;
        le->endTime = le->startTime + duration;
        le->radius = altFire ? 160.0f : 96.0f;
        le->pos.trType = TR_LINEAR;
        le->pos.trTime = le->startTime;
        VectorMA(start, 32.0f, forward, le->pos.trBase);
        VectorScale(forward, (range - 32.0f) * 1000.0f / duration, le->pos.trDelta);
        re->customShader = shader;
        VectorCopy(forward, re->axis[0]);
        MakeNormalVectors(forward, re->axis[1], re->axis[2]);
        le->color[3] = 1.0f - 0.12f * i;
        CG_MarkLocalEntityImportant(le);
    }
}

/* Normal actor fire event is the reliable local/remote visual trigger. The
 * precise server wave event independently covers missing predicted events.
 * Do not play both for a single shot. Sonic's minimum cycle is 2000 ms. */
void FX_GeonosianShockwaveOnce(int shooter, vec3_t start, vec3_t direction, qboolean altFire)
{
    int *stamp;
    if (shooter < 0 || shooter >= ENTITYNUM_WORLD) return;
    if (!CG_OBP_ProjectileVectorIsFinite(start) || !CG_OBP_ProjectileVectorIsFinite(direction) ||
        VectorLengthSquared(direction) < 0.0001f) return;
    stamp = &sonicReceipt[shooter][altFire ? 1 : 0];
    if (*stamp && cg.time + 1 >= *stamp && cg.time + 1 - *stamp < 1000)
        return;
    *stamp = cg.time + 1;
    FX_GeonosianShockwave(start, direction, altFire);
}

//DESTRUCTION (yeah, should probably make a new file for this.. or maybe just move all these stupid semi-redundant fx_ functions into one file)
/*
-------------------------
FX_DestructionHitWall
-------------------------
*/
void FX_DestructionHitWall( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.forceDestructionExplosion, origin, normal, -1, -1 );
}

/*
-------------------------
FX_DestructionHitPlayer
-------------------------
*/
void FX_DestructionHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{
	trap_FX_PlayEffectID( cgs.effects.forceDestructionExplosion, origin, normal, -1, -1 );
}

/*
-------------------------
FX_DestructionProjectileThink
-------------------------
*/
/* A brief renderer-native light remains visible independently of the FX
 * scheduler, even in busy scenes. The authored effects still play below. */
static void FX_ChargedReleaseLight(vec3_t origin, int percent, qboolean white)
{
    localEntity_t *le = CG_AllocLocalEntity();
    if (percent < OBP_FORCE_MIN_PERCENT || percent > 100) percent = 100;
    le->leType = LE_FADE_RGB;
    le->startTime = cg.time;
    le->endTime = cg.time + 350;
    le->lifeRate = 1.0f / 350.0f;
    le->color[0] = 1.0f;
    le->color[1] = le->color[2] = white ? 1.0f : 0.13f;
    le->color[3] = 0.75f;
    le->refEntity.reType = RT_SPRITE;
    le->refEntity.customShader = trap_R_RegisterShader("*obp_fx_fallback");
    le->refEntity.radius = 45.0f + percent;
    VectorCopy(origin, le->refEntity.origin);
}

void FX_ChargedDestructionImpact(vec3_t origin, vec3_t dir, int percent)
{
    int i = OBP_ForceChargeEffectIndex(percent);
    fxHandle_t effect = i == 3 ? cgs.effects.forceDestructionExplosion : cgs.effects.forceChargeExplosion[i];
    trap_FX_PlayEffectID(effect ? effect : cgs.effects.forceDestructionExplosion, origin, dir, -1, -1);
    FX_ChargedReleaseLight(origin, percent, qfalse);
}

void FX_ChargedBlindingRelease(vec3_t origin, vec3_t dir, int percent)
{
    int i = OBP_ForceChargeEffectIndex(percent);
    fxHandle_t effect = i == 3 ? cgs.effects.forceBlinding : cgs.effects.forceChargeBlinding[i];
    trap_FX_PlayEffectID(effect ? effect : cgs.effects.forceBlinding, origin, dir, -1, -1);
    FX_ChargedReleaseLight(origin, percent, qtrue);
}

void FX_DestructionProjectileThink(centity_t *cent, const struct weaponInfo_s *weapon)
{
    vec3_t forward;
    int percent = cent->currentState.generic1;
    int i;
    fxHandle_t effect;
    if (percent < OBP_FORCE_MIN_PERCENT || percent > 100) percent = 100;
    i = OBP_ForceChargeEffectIndex(percent);
    if (VectorNormalize2(cent->currentState.pos.trDelta, forward) == 0.0f)
        VectorSet(forward, 0, 0, 1);
    CG_DrawChargedForceOrb(cent->lerpOrigin, qfalse, 5.0f + 0.19f * percent);
    if (!CG_ShouldRenderFarProjectileFX(cent)) return;
    effect = i == 3 ? cgs.effects.forceDestructionShot : cgs.effects.forceChargeShot[i];
    trap_FX_PlayEffectID(effect ? effect : cgs.effects.forceDestructionShot, cent->lerpOrigin, forward, -1, -1);
}
