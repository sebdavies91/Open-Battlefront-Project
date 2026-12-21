// Heavy Repeater Weapon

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
FX_RepeaterProjectileThink
---------------------------
*/

void FX_RepeaterProjectileThink( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 255, 255, 46.0f, 3.3f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect, cent->lerpOrigin, forward, -1, -1 );
	
	
}
void FX_RepeaterProjectileThink2( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 55, 45, 46.0f, 3.3f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect2, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_RepeaterProjectileThink3( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 70, 130, 255, 46.0f, 3.3f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect3, cent->lerpOrigin, forward, -1, -1 );		

	
}
void FX_RepeaterProjectileThink4( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 95, 45, 46.0f, 3.3f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect4, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_RepeaterProjectileThink5( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 0, 255, 255, 46.0f, 3.3f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect5, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_RepeaterProjectileThink6( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 0, 0, 46.0f, 3.3f );
		return;
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect6, cent->lerpOrigin, forward, -1, -1 );

	
}
/*
------------------------
FX_RepeaterHitWall
------------------------
*/

void FX_RepeaterHitWall( vec3_t origin, vec3_t normal )
{
	trap_FX_PlayEffectID( cgs.effects.repeaterWallImpactEffect, origin, normal, -1, -1 );
}

/*
------------------------
FX_RepeaterHitPlayer
------------------------
*/

void FX_RepeaterHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{
	trap_FX_PlayEffectID( cgs.effects.repeaterFleshImpactEffect, origin, normal, -1, -1 );
}

static void CG_DistortionOrb( centity_t *cent )
{
	refEntity_t ent;
	vec3_t ang;
	float scale = 0.5f;
	float vLen;

	if (!cg_renderToTextureFX.integer)
	{
		return;
	}
	memset( &ent, 0, sizeof( ent ) );

	VectorCopy( cent->lerpOrigin, ent.origin );

	VectorSubtract(ent.origin, cg.refdef.vieworg, ent.axis[0]);
	vLen = VectorLength(ent.axis[0]);
	if (VectorNormalize(ent.axis[0]) <= 0.1f)
	{	// Entity is right on vieworg.  quit.
		return;
	}

//	VectorCopy(cg.refdef.viewaxis[2], ent.axis[2]);
//	CrossProduct(ent.axis[0], ent.axis[2], ent.axis[1]);
	vectoangles(ent.axis[0], ang);
	ang[ROLL] = cent->trickAlpha;
	cent->trickAlpha += 16; //spin the half-sphere to give a "screwdriver" effect
	AnglesToAxis(ang, ent.axis);

	//radius must be a power of 2, and is the actual captured texture size
	if (vLen < 128)
	{
		ent.radius = 256;
	}
	else if (vLen < 256)
	{
		ent.radius = 128;
	}
	else if (vLen < 512)
	{
		ent.radius = 64;
	}
	else
	{
		ent.radius = 32;
	}

	VectorScale(ent.axis[0], scale, ent.axis[0]);
	VectorScale(ent.axis[1], scale, ent.axis[1]);
	VectorScale(ent.axis[2], -scale, ent.axis[2]);

	ent.hModel = cgs.media.halfShieldModel;
	ent.customShader = 0;//cgs.media.halfShieldShader;	

#if 1
	ent.renderfx = (RF_DISTORTION|RF_RGB_TINT);

	/* Distortion shell must match the selected repeater projectile. */
	if (!(cent->currentState.eFlags2 & EF2_WP_OPTION_MASK))
		ent.shaderRGBA[0] = ent.shaderRGBA[1] = ent.shaderRGBA[2] = 255;
	else if (cent->currentState.eFlags2 & EF2_WP_OPTION_6)
		{ ent.shaderRGBA[0] = 255; ent.shaderRGBA[1] = ent.shaderRGBA[2] = 0; }
	else if (cent->currentState.eFlags2 & EF2_WP_OPTION_5)
		{ ent.shaderRGBA[0] = 0; ent.shaderRGBA[1] = ent.shaderRGBA[2] = 255; }
	else
		{ ent.shaderRGBA[0] = ent.shaderRGBA[1] = 200; ent.shaderRGBA[2] = 255; }
#else //no tint
	ent.renderfx = RF_DISTORTION;
#endif

	trap_R_AddRefEntityToScene( &ent );
}

/*
------------------------------
FX_RepeaterAltProjectileThink
-----------------------------
*/

void FX_RepeaterAltProjectileThink( centity_t *cent, const struct weaponInfo_s *weapon )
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

	if (cg_repeaterOrb.integer)
	{
		CG_DistortionOrb(cent);
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterAltProjectileEffect, cent->lerpOrigin, forward, -1, -1 );
	
	
}
void FX_RepeaterAltProjectileThink2( centity_t *cent, const struct weaponInfo_s *weapon )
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

	if (cg_repeaterOrb.integer)
	{
		CG_DistortionOrb(cent);
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect2, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_RepeaterAltProjectileThink3( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 70, 150, 255, 44.0f, 3.2f );
		return;
	}

	if (cg_repeaterOrb.integer)
	{
		CG_DistortionOrb(cent);
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterAltProjectileEffect2, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_RepeaterAltProjectileThink4( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 95, 45, 44.0f, 3.2f );
		return;
	}

	if (cg_repeaterOrb.integer)
	{
		CG_DistortionOrb(cent);
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect4, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_RepeaterAltProjectileThink5( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 0, 255, 255, 44.0f, 3.2f );
		return;
	}

	if (cg_repeaterOrb.integer)
	{
		CG_DistortionOrb(cent);
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterAltProjectileEffect3, cent->lerpOrigin, forward, -1, -1 );

	
}
void FX_RepeaterAltProjectileThink6( centity_t *cent, const struct weaponInfo_s *weapon )
{
	vec3_t forward;

	if ( VectorNormalize2( cent->currentState.pos.trDelta, forward ) == 0.0f )
	{
		forward[2] = 1.0f;
	}

	if ( !CG_ShouldRenderFarProjectileFX( cent ) )
	{
		CG_OBP_DrawCheapProjectileBolt( cent, forward, 255, 0, 0, 44.0f, 3.2f );
		return;
	}

	if (cg_repeaterOrb.integer)
	{
		CG_DistortionOrb(cent);
	}

	trap_FX_PlayEffectID( cgs.effects.repeaterProjectileEffect6, cent->lerpOrigin, forward, -1, -1 );

	
}
/*
------------------------
FX_RepeaterAltHitWall
------------------------
*/

void FX_RepeaterAltHitWall( vec3_t origin, vec3_t normal )
{


	trap_FX_PlayEffectID( cgs.effects.repeaterAltWallImpactEffect, origin, normal, -1, -1 );
	

}
void FX_RepeaterAltHitWall2( vec3_t origin, vec3_t normal )
{


	trap_FX_PlayEffectID( cgs.effects.repeaterWallImpactEffect, origin, normal, -1, -1 );
	

}
void FX_RepeaterAltHitWall3( vec3_t origin, vec3_t normal )
{


	trap_FX_PlayEffectID( cgs.effects.repeaterAltWallImpactEffect2, origin, normal, -1, -1 );
	

}
void FX_RepeaterAltHitWall4( vec3_t origin, vec3_t normal )
{


	trap_FX_PlayEffectID( cgs.effects.repeaterWallImpactEffect, origin, normal, -1, -1 );
	

}
void FX_RepeaterAltHitWall5( vec3_t origin, vec3_t normal )
{


	trap_FX_PlayEffectID( cgs.effects.repeaterAltWallImpactEffect3, origin, normal, -1, -1 );
	

}
void FX_RepeaterAltHitWall6( vec3_t origin, vec3_t normal )
{


	trap_FX_PlayEffectID( cgs.effects.repeaterWallImpactEffect, origin, normal, -1, -1 );
	

}
/*
------------------------
FX_RepeaterAltHitPlayer
------------------------
*/

void FX_RepeaterAltHitPlayer( vec3_t origin, vec3_t normal, qboolean humanoid )
{

	trap_FX_PlayEffectID( cgs.effects.repeaterAltWallImpactEffect, origin, normal, -1, -1 );
	
}
void FX_RepeaterAltHitPlayer2( vec3_t origin, vec3_t normal, qboolean humanoid )
{

	trap_FX_PlayEffectID( cgs.effects.repeaterFleshImpactEffect, origin, normal, -1, -1 );
	
}
void FX_RepeaterAltHitPlayer3( vec3_t origin, vec3_t normal, qboolean humanoid )
{

	trap_FX_PlayEffectID( cgs.effects.repeaterAltWallImpactEffect2, origin, normal, -1, -1 );
	
}
void FX_RepeaterAltHitPlayer4( vec3_t origin, vec3_t normal, qboolean humanoid )
{

	trap_FX_PlayEffectID( cgs.effects.repeaterFleshImpactEffect, origin, normal, -1, -1 );
	
}
void FX_RepeaterAltHitPlayer5( vec3_t origin, vec3_t normal, qboolean humanoid )
{

	trap_FX_PlayEffectID( cgs.effects.repeaterAltWallImpactEffect3, origin, normal, -1, -1 );
	
}
void FX_RepeaterAltHitPlayer6( vec3_t origin, vec3_t normal, qboolean humanoid )
{

	trap_FX_PlayEffectID( cgs.effects.repeaterFleshImpactEffect, origin, normal, -1, -1 );
	
}