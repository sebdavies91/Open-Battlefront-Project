// Bowcaster Weapon

#include "cg_local.h"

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
---------------------------
FX_BowcasterProjectileThink
---------------------------
*/

void FX_BowcasterProjectileThink( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 45, 255, 55, 44.0f, 3.2f );
		return;
	}

	if (cent->currentState.generic1 == OBP_PROJTAG_EWEB && cent->currentState.weapon == WP_BOWCASTER && cent->currentState.teamowner == TEAM_BLUE)
	{
		CG_OBP_DrawEWebProjectileBolt( cent, forward, TEAM_BLUE );
	}
	else
	{
		trap_FX_PlayEffectID( cgs.effects.greenShotEffect, cent->lerpOrigin, forward, -1, -1 );
	}
	

}
void FX_BowcasterProjectileThink2( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 55, 45, 44.0f, 3.2f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );


}
void FX_BowcasterProjectileThink3( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 70, 130, 255, 44.0f, 3.2f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.blueShotEffect, cent->lerpOrigin, forward, -1, -1 );


}
void FX_BowcasterProjectileThink4( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 220, 45, 44.0f, 3.2f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.yellowShotEffect, cent->lerpOrigin, forward, -1, -1 );
	

}
void FX_BowcasterProjectileThink5( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 190, 70, 255, 44.0f, 3.2f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.purpleShotEffect, cent->lerpOrigin, forward, -1, -1 );
	

}
void FX_BowcasterProjectileThink6( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 44.0f, 3.2f );
		return;
	}

	if (cent->currentState.generic1 == OBP_PROJTAG_EWEB && cent->currentState.weapon == WP_BOWCASTER && cent->currentState.teamowner == TEAM_RED)
	{
		CG_OBP_DrawEWebProjectileBolt( cent, forward, TEAM_RED );
	}
	else
	{
		trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );
	}
	

}
/*
---------------------------
FX_BowcasterHitWall
---------------------------
*/

void FX_BowcasterHitWall( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.blasterWallImpactEffect, origin, normal, -1, -1 );
}

/*
---------------------------
FX_BowcasterHitPlayer
---------------------------
*/

void FX_BowcasterHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{
	trap_FX_PlayEffectID( cgs.effects.blasterFleshImpactEffect, origin, normal, -1, -1 );
}

/*
------------------------------
FX_BowcasterAltProjectileThink
------------------------------
*/

void FX_BowcasterAltProjectileThink( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 45, 255, 55, 44.0f, 3.2f );
		return;
	}


	if (cent->currentState.generic1 == OBP_PROJTAG_EWEB && cent->currentState.weapon == WP_BOWCASTER && cent->currentState.teamowner == TEAM_BLUE)
	{
		CG_OBP_DrawEWebProjectileBolt( cent, forward, TEAM_BLUE );
	}
	else
	{
		trap_FX_PlayEffectID( cgs.effects.greenShotEffect, cent->lerpOrigin, forward, -1, -1 );
	}
	
}
void FX_BowcasterAltProjectileThink2( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 55, 45, 44.0f, 3.2f );
		return;
	}


	trap_FX_PlayEffectID( cgs.effects.redShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BowcasterAltProjectileThink3( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 70, 130, 255, 44.0f, 3.2f );
		return;
	}


	trap_FX_PlayEffectID( cgs.effects.blueShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BowcasterAltProjectileThink4( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 220, 45, 44.0f, 3.2f );
		return;
	}


	trap_FX_PlayEffectID( cgs.effects.yellowShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BowcasterAltProjectileThink5( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 190, 70, 255, 44.0f, 3.2f );
		return;
	}


	trap_FX_PlayEffectID( cgs.effects.purpleShotEffect, cent->lerpOrigin, forward, -1, -1 );

}
void FX_BowcasterAltProjectileThink6( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 145, 35, 44.0f, 3.2f );
		return;
	}


	if (cent->currentState.generic1 == OBP_PROJTAG_EWEB && cent->currentState.weapon == WP_BOWCASTER && cent->currentState.teamowner == TEAM_RED)
	{
		CG_OBP_DrawEWebProjectileBolt( cent, forward, TEAM_RED );
	}
	else
	{
		trap_FX_PlayEffectID( cgs.effects.orangeShotEffect, cent->lerpOrigin, forward, -1, -1 );
	}

}