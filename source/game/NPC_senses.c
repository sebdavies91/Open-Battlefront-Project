//[SPPortComplete]
//NPC_senses.cpp

#include "b_local.h"


extern int eventClearTime;
/*
qboolean G_ClearLineOfSight(const vec3_t point1, const vec3_t point2, int ignore, int clipmask)

returns true if can see from point 1 to 2, even through glass (1 pane)- doesn't work with portals
*/
qboolean G_ClearLineOfSight(const vec3_t point1, const vec3_t point2, int ignore, int clipmask)
{
	trace_t		tr;
	gentity_t	*hit;

	trap_Trace ( &tr, point1, NULL, NULL, point2, ignore, clipmask );
	if ( tr.fraction == 1.0 ) 
	{
		return qtrue;
	}

	hit = &g_entities[ tr.entityNum ];
	if(EntIsGlass(hit))
	{
		vec3_t	newpoint1;
		VectorCopy(tr.endpos, newpoint1);
		trap_Trace (&tr, newpoint1, NULL, NULL, point2, hit->s.number, clipmask );

		if ( tr.fraction == 1.0 ) 
		{
			return qtrue;
		}
	}

	return qfalse;
}

/*
CanSee
determine if NPC can see an entity

This is a straight line trace check.  This function does not look at PVS or FOV,
or take any AI related factors (for example, the NPC's reaction time) into account

FIXME do we need fat and thin version of this?
*/
qboolean CanSee ( gentity_t *ent ) 
{
	trace_t		tr;
	vec3_t		eyes;
	vec3_t		spot;

	CalcEntitySpot( NPC, SPOT_HEAD_LEAN, eyes );

	CalcEntitySpot( ent, SPOT_ORIGIN, spot );
	trap_Trace ( &tr, eyes, NULL, NULL, spot, NPC->s.number, MASK_OPAQUE );
	ShotThroughGlass (&tr, ent, spot, MASK_OPAQUE);
	if ( tr.fraction == 1.0 ) 
	{
		return qtrue;
	}

	CalcEntitySpot( ent, SPOT_HEAD, spot );
	trap_Trace ( &tr, eyes, NULL, NULL, spot, NPC->s.number, MASK_OPAQUE );
	ShotThroughGlass (&tr, ent, spot, MASK_OPAQUE);
	if ( tr.fraction == 1.0 ) 
	{
		return qtrue;
	}

	CalcEntitySpot( ent, SPOT_LEGS, spot );
	trap_Trace ( &tr, eyes, NULL, NULL, spot, NPC->s.number, MASK_OPAQUE );
	ShotThroughGlass (&tr, ent, spot, MASK_OPAQUE);
	if ( tr.fraction == 1.0 ) 
	{
		return qtrue;
	}

	return qfalse;
}

float DotToSpot( vec3_t spot, vec3_t from, vec3_t fromAngles )
{
	vec3_t	dir, forward, angles;
	float	dot;

	VectorSubtract( spot, from, dir );
	dir[2] = 0;
	VectorNormalize( dir );

	VectorCopy( fromAngles, angles );
	angles[0] = 0;
	AngleVectors( angles, forward, NULL, NULL );

	dot = DotProduct( dir, forward );

	return dot;
}

qboolean InFront( vec3_t spot, vec3_t from, vec3_t fromAngles, float threshHold )
{//RACC - checks to see if spot is in front of from based on the viewangles fromAngle.
	vec3_t	dir, forward, angles;
	float	dot;

	VectorSubtract( spot, from, dir );
	dir[2] = 0;
	VectorNormalize( dir );

	VectorCopy( fromAngles, angles );
	angles[0] = 0;
	AngleVectors( angles, forward, NULL, NULL );

	dot = DotProduct( dir, forward );

	return (dot > threshHold);
}

/*
InFOV

IDEA: further off to side of FOV range, higher chance of failing even if technically in FOV,
	keep core of 50% to sides as always succeeding
*/

//Position compares

qboolean InFOV3( const vec3_t spot, const vec3_t from, const vec3_t fromAngles, int hFOV, int vFOV )
{
	vec3_t	deltaVector, angles, deltaAngles;

	VectorSubtract ( spot, from, deltaVector );
	vectoangles ( deltaVector, angles );
	
	deltaAngles[PITCH]	= AngleDelta ( fromAngles[PITCH], angles[PITCH] );
	deltaAngles[YAW]	= AngleDelta ( fromAngles[YAW], angles[YAW] );

	if ( fabs ( deltaAngles[PITCH] ) <= vFOV && fabs ( deltaAngles[YAW] ) <= hFOV ) 
	{
		return qtrue;
	}

	return qfalse;
}

//NPC to position

qboolean InFOV2( const vec3_t origin, gentity_t *from, int hFOV, int vFOV ) 
{//RAC - view angle check from an entity to a point
	vec3_t	fromAngles, eyes;

	if( from->client )
	{
		VectorCopy(from->client->ps.viewangles, fromAngles);
	}
	else
	{
		VectorCopy(from->s.angles, fromAngles);
	}

	CalcEntitySpot( from, SPOT_HEAD, eyes );

	return InFOV3( origin, eyes, fromAngles, hFOV, vFOV );
}


//[CoOp] SP code
//[RAFIXME] - Impliment this function when we actually need it (later)
//Entity to entity
/*
qboolean InFOVFromPlayerView ( gentity_t *ent, int hFOV, int vFOV ) 
{
	vec3_t	eyes;
	vec3_t	spot;
	vec3_t	deltaVector;
	vec3_t	angles, fromAngles;
	vec3_t	deltaAngles;

	if ( !player || !player->client )
	{
		return qfalse;
	}
	if ( cg.time )
	{
		VectorCopy( cg.refdefViewAngles, fromAngles );
	}
	else
	{
		VectorCopy( player->client->ps.viewangles, fromAngles );
	}

	if( cg.time )
	{
		VectorCopy( cg.refdef.vieworg, eyes );
	}
	else
	{
		CalcEntitySpot( player, SPOT_HEAD_LEAN, eyes );
	}

	CalcEntitySpot( ent, SPOT_ORIGIN, spot );
	VectorSubtract ( spot, eyes, deltaVector);

	vectoangles ( deltaVector, angles );
	deltaAngles[PITCH] = AngleDelta ( fromAngles[PITCH], angles[PITCH] );
	deltaAngles[YAW] = AngleDelta ( fromAngles[YAW], angles[YAW] );
	if ( fabs ( deltaAngles[PITCH] ) <= vFOV && fabs ( deltaAngles[YAW] ) <= hFOV ) 
	{
		return qtrue;
	}

	CalcEntitySpot( ent, SPOT_HEAD, spot );
	VectorSubtract ( spot, eyes, deltaVector);
	vectoangles ( deltaVector, angles );
	deltaAngles[PITCH] = AngleDelta ( fromAngles[PITCH], angles[PITCH] );
	deltaAngles[YAW] = AngleDelta ( fromAngles[YAW], angles[YAW] );
	if ( fabs ( deltaAngles[PITCH] ) <= vFOV && fabs ( deltaAngles[YAW] ) <= hFOV ) 
	{
		return qtrue;
	}

	CalcEntitySpot( ent, SPOT_LEGS, spot );
	VectorSubtract ( spot, eyes, deltaVector);
	vectoangles ( deltaVector, angles );
	deltaAngles[PITCH] = AngleDelta ( fromAngles[PITCH], angles[PITCH] );
	deltaAngles[YAW] = AngleDelta ( fromAngles[YAW], angles[YAW] );
	if ( fabs ( deltaAngles[PITCH] ) <= vFOV && fabs ( deltaAngles[YAW] ) <= hFOV ) 
	{
		return qtrue;
	}

	return qfalse;
}
*/
//[/RAFIXME]
//[/CoOp]

//Entity to entity

qboolean InFOV ( gentity_t *ent, gentity_t *from, int hFOV, int vFOV ) 
{//RACC - check to see if the from entity can see the ent based on it's viewangles.
	//DOESN'T check for obstructions, just the viewangle.
	vec3_t	eyes;
	vec3_t	spot;
	vec3_t	deltaVector;
	vec3_t	angles, fromAngles;
	vec3_t	deltaAngles;

	if( from->client )
	{
		//[CoOp] SP Code
		if( from->client->NPC_class != CLASS_RANCOR 
			&& from->client->NPC_class != CLASS_WAMPA
			&& !VectorCompare( from->client->renderInfo.eyeAngles, vec3_origin ) )
		//if( !VectorCompare( from->client->renderInfo.eyeAngles, vec3_origin ) )
		//[/CoOp]
		{//Actual facing of tag_head!
			//NOTE: Stasis aliens may have a problem with this?
			VectorCopy( from->client->renderInfo.eyeAngles, fromAngles );
		}
		else
		{
			VectorCopy( from->client->ps.viewangles, fromAngles );
		}
	}
	else
	{
		VectorCopy(from->s.angles, fromAngles);
	}

	CalcEntitySpot( from, SPOT_HEAD_LEAN, eyes );

	CalcEntitySpot( ent, SPOT_ORIGIN, spot );
	VectorSubtract ( spot, eyes, deltaVector);

	vectoangles ( deltaVector, angles );
	deltaAngles[PITCH] = AngleDelta ( fromAngles[PITCH], angles[PITCH] );
	deltaAngles[YAW] = AngleDelta ( fromAngles[YAW], angles[YAW] );
	if ( fabs ( deltaAngles[PITCH] ) <= vFOV && fabs ( deltaAngles[YAW] ) <= hFOV ) 
	{
		return qtrue;
	}

	CalcEntitySpot( ent, SPOT_HEAD, spot );
	VectorSubtract ( spot, eyes, deltaVector);
	vectoangles ( deltaVector, angles );
	deltaAngles[PITCH] = AngleDelta ( fromAngles[PITCH], angles[PITCH] );
	deltaAngles[YAW] = AngleDelta ( fromAngles[YAW], angles[YAW] );
	if ( fabs ( deltaAngles[PITCH] ) <= vFOV && fabs ( deltaAngles[YAW] ) <= hFOV ) 
	{
		return qtrue;
	}

	CalcEntitySpot( ent, SPOT_LEGS, spot );
	VectorSubtract ( spot, eyes, deltaVector);
	vectoangles ( deltaVector, angles );
	deltaAngles[PITCH] = AngleDelta ( fromAngles[PITCH], angles[PITCH] );
	deltaAngles[YAW] = AngleDelta ( fromAngles[YAW], angles[YAW] );
	if ( fabs ( deltaAngles[PITCH] ) <= vFOV && fabs ( deltaAngles[YAW] ) <= hFOV ) 
	{
		return qtrue;
	}

	return qfalse;
}

qboolean InVisrange ( gentity_t *ent ) 
{//FIXME: make a calculate visibility for ents that takes into account
	//lighting, movement, turning, crouch/stand up, other anims, hide brushes, etc.
	//RACC - entity is inside NPC's visual range.
	vec3_t	eyes;
	vec3_t	spot;
	vec3_t	deltaVector;
	float	visrange = (NPCInfo->stats.visrange*NPCInfo->stats.visrange);

	CalcEntitySpot( NPC, SPOT_HEAD_LEAN, eyes );

	CalcEntitySpot( ent, SPOT_ORIGIN, spot );
	VectorSubtract ( spot, eyes, deltaVector);

	/*if(ent->client)
	{
		float	vel, avel;
		if(ent->client->ps.velocity[0] || ent->client->ps.velocity[1] || ent->client->ps.velocity[2])
		{
			vel = VectorLength(ent->client->ps.velocity);
			if(vel > 128)
			{
				visrange += visrange * (vel/256);
			}
		}

		if(ent->avelocity[0] || ent->avelocity[1] || ent->avelocity[2])
		{//FIXME: shouldn't they need to have line of sight to you to detect this?
			avel = VectorLength(ent->avelocity);
			if(avel > 15)
			{
				visrange += visrange * (avel/60);
			}
		}
	}*/

	if(VectorLengthSquared(deltaVector) > visrange)
	{
		return qfalse;
	}

	return qtrue;
}

/*
NPC_CheckVisibility
*/

visibility_t NPC_CheckVisibility ( gentity_t *ent, int flags ) 
{//RACC - general function to check for visibility to ent.  Uses flags to determine
	//which checks to do.  Returns the best visiblity check that passed. 
	// flags should never be 0
	if ( !flags ) 
	{
		return VIS_NOT;
	}

	// check PVS
	if ( flags & CHECK_PVS ) 
	{
		if ( !trap_InPVS ( ent->r.currentOrigin, NPC->r.currentOrigin ) ) 
		{
			return VIS_NOT;
		}
	}
	if ( !(flags & (CHECK_360|CHECK_FOV|CHECK_SHOOT)) ) 
	{
		return VIS_PVS;
	}

	// check within visrange
	if (flags & CHECK_VISRANGE)
	{
		if( !InVisrange ( ent ) ) 
		{
			return VIS_PVS;
		}
	}

	// check 360 degree visibility
	//Meaning has to be a direct line of site
	if ( flags & CHECK_360 ) 
	{
		if ( !CanSee ( ent ) ) 
		{
			return VIS_PVS;
		}
	}
	if ( !(flags & (CHECK_FOV|CHECK_SHOOT)) ) 
	{
		return VIS_360;
	}

	// check FOV
	if ( flags & CHECK_FOV ) 
	{
		if ( !InFOV ( ent, NPC, NPCInfo->stats.hfov, NPCInfo->stats.vfov) ) 
		{
			return VIS_360;
		}
	}

	if ( !(flags & CHECK_SHOOT) ) 
	{
		return VIS_FOV;
	}

	// check shootability
	if ( flags & CHECK_SHOOT ) 
	{
		if ( !CanShoot ( ent, NPC ) ) 
		{
			return VIS_FOV;
		}
	}

	return VIS_SHOOT;
}

/*
-------------------------
NPC_CheckSoundEvents
-------------------------
*/
//[CoOp]
static int G_CheckSoundEvents( gentity_t *self, float maxHearDist, int ignoreAlert, qboolean mustHaveOwner, int minAlertLevel, qboolean onGroundOnly )
//static int G_CheckSoundEvents( gentity_t *self, float maxHearDist, int ignoreAlert, qboolean mustHaveOwner, int minAlertLevel )
//[/CoOp]
{
	int	bestEvent = -1;
	int bestAlert = -1;
	int i;
	float dist, radius;

	maxHearDist *= maxHearDist;

	/* OBP R87: alerts are appended in time order, so scan newest-to-oldest.
	 * Once a valid alert of a given level is found, an older alert at the
	 * same (or lower) level cannot beat it.  This preserves the original
	 * priority semantics while avoiding redundant distance/radius/LOS work
	 * during dense 64-actor firefights. */
	for ( i = level.numAlertEvents - 1; i >= 0; i-- )
	{
		//are we purposely ignoring this alert?
		//[CoOp]
		//ignoreAlert is supposed to be ID based
		if ( level.alertEvents[i].ID == ignoreAlert )
		//if ( i == ignoreAlert )
		//[/CoOp]
			continue;
		//We're only concerned about sounds
		if ( level.alertEvents[i].type != AET_SOUND )
			continue;
		//must be at least this noticable
		if ( level.alertEvents[i].level < minAlertLevel )
			continue;
		//must have an owner?
		if ( mustHaveOwner && !level.alertEvents[i].owner )
			continue;
		//[CoOp]
		//must be on the ground?
		if ( onGroundOnly && !level.alertEvents[i].onGround )
			continue;
		//[/CoOp]

		/* Newest equal-priority alert already wins.  Lower-priority alerts
		 * cannot replace a valid higher-priority candidate. */
		if ( bestEvent >= 0 && level.alertEvents[i].level <= bestAlert )
			continue;

		//Must be within range
		dist = DistanceSquared( level.alertEvents[i].position, self->r.currentOrigin );

		//can't hear it
		if ( dist > maxHearDist )
			continue;

		//[CoOp]
		if ( self->client && self->client->NPC_class != CLASS_SAND_CREATURE )
		{//sand creatures hear all in within their earshot, regardless of quietness and alert sound radius!
			radius = level.alertEvents[i].radius * level.alertEvents[i].radius;
			if ( dist > radius )
				continue;

			if ( level.alertEvents[i].addLight )
			{//a quiet sound, must have LOS to hear it
				if ( G_ClearLOS5( self, level.alertEvents[i].position ) == qfalse )
				{//no LOS, didn't hear it
					continue;
				}
			}
		}
		/*
		radius = level.alertEvents[i].radius * level.alertEvents[i].radius;
		if ( dist > radius )
			continue;

		if ( level.alertEvents[i].addLight )
		{//a quiet sound, must have LOS to hear it
			if ( G_ClearLOS5( self, level.alertEvents[i].position ) == qfalse )
			{//no LOS, didn't hear it
				continue;
			}
		}
		*/
		//[/CoOp]

		bestEvent = i;
		bestAlert = level.alertEvents[i].level;

		/* Nothing can outrank GREAT danger, and because we are scanning
		 * backwards this is also the newest valid event at that level. */
		if ( bestAlert == AEL_DANGER_GREAT )
			break;
	}

	return bestEvent;
}

float G_GetLightLevel( vec3_t pos, vec3_t fromDir )
{
	//[RAFIXME] impliment this stuff somehow?
	/*
	vec3_t	ambient={0}, directed, lightDir;

	cgi_R_GetLighting( pos, ambient, directed, lightDir );
	lightLevel = VectorLength( ambient ) + (VectorLength( directed )*DotProduct( lightDir, fromDir ));
	*/
	float	lightLevel;
	//rwwFIXMEFIXME: ...this is evil. We can possibly read from the server BSP data, or load the lightmap along
	//with collision data and whatnot, but is it worth it?
	lightLevel = 255;

	return lightLevel;
}
/*
-------------------------
NPC_CheckSightEvents
-------------------------
*/
static int G_CheckSightEvents( gentity_t *self, int hFOV, int vFOV, float maxSeeDist, int ignoreAlert, qboolean mustHaveOwner, int minAlertLevel )
{
	int	bestEvent = -1;
	int bestAlert = -1;
	int i;
	float	dist, radius;

	maxSeeDist *= maxSeeDist;

	/* OBP R87: newest-to-oldest priority scan.  Equal/lower alert levels
	 * can be rejected before PVS/FOV/LOS once a valid newer candidate exists. */
	for ( i = level.numAlertEvents - 1; i >= 0; i-- )
	{
		//are we purposely ignoring this alert?
		//[CoOp]
		//ignoreAlert is supposed to be ID based
		if ( level.alertEvents[i].ID == ignoreAlert )
		//if ( i == ignoreAlert )
		//[/CoOp]
			continue;
		//We're only concerned about sight events
		if ( level.alertEvents[i].type != AET_SIGHT )
			continue;
		//must be at least this noticable
		if ( level.alertEvents[i].level < minAlertLevel )
			continue;
		//must have an owner?
		if ( mustHaveOwner && !level.alertEvents[i].owner )
			continue;

		/* An older event of equal/lower priority cannot replace the newest
		 * valid candidate, so do not pay for PVS/FOV/LOS again. */
		if ( bestEvent >= 0 && level.alertEvents[i].level <= bestAlert )
			continue;

		//Must be within range before asking the engine for PVS/LOS work.
		dist = DistanceSquared( level.alertEvents[i].position, self->r.currentOrigin );
		if ( dist > maxSeeDist )
			continue;

		radius = level.alertEvents[i].radius * level.alertEvents[i].radius;
		if ( dist > radius )
			continue;

		// If it's not even potentially visible (not in PVS), don't spend time
		// doing FOV and LOS checks.
		if ( !trap_InPVS( level.alertEvents[i].position, self->r.currentOrigin ) )
			continue;

		//Must be visible
		if ( InFOV2( level.alertEvents[i].position, self, hFOV, vFOV ) == qfalse )
			continue;

		if ( G_ClearLOS5( self, level.alertEvents[i].position ) == qfalse )
			continue;

		//FIXME: possibly have the light level at this point affect the 
		//			visibility/alert level of this event?  Would also
		//			need to take into account how bright the event
		//			itself is.  A lightsaber would stand out more
		//			in the dark... maybe pass in a light level that
		//			is added to the actual light level at this position?

		bestEvent = i;
		bestAlert = level.alertEvents[i].level;

		if ( bestAlert == AEL_DANGER_GREAT )
			break;
	}

	return bestEvent;
}


//[CoOp] SP code
qboolean G_RememberAlertEvent( gentity_t *self, int alertIndex )
{//remember this alert.  Also add this to NPC's danger sense for navigation purposes.
	alertEvent_t *at = NULL;
	qboolean	IsDangerous;
	qboolean	IsFromNPC;
	qboolean	IsFromEnemy;

	if ( !self || !self->NPC )
	{//not a valid ent
		return qfalse;
	}

	if ( alertIndex < 0 || alertIndex >= level.numAlertEvents || alertIndex >= MAX_ALERT_EVENTS )
	{//not a valid event
		return qfalse;
	}

	// Get The Event Struct
	//----------------------
	at = &level.alertEvents[alertIndex];

	if ( at->ID == self->NPC->lastAlertID )
	{//already know this one
		return qfalse;
	}

	if (at->owner==self)
	{//don't care about events that I made
		return qfalse;
	}

	self->NPC->lastAlertID = at->ID;

	// Now, If It Is Dangerous Enough, We Want To Register This With The Pathfinding System
	//--------------------------------------------------------------------------------------
	IsDangerous = (at->level >= AEL_DANGER);
	IsFromNPC	= (at->owner && at->owner->client);
	IsFromEnemy = ( IsFromNPC && G_ValidEnemy( at->owner, self ) );

	//[RAFIXME] - impliment SP nav code.
	/*
	if (IsDangerous && (!IsFromNPC || IsFromEnemy))
	{
		NAV::RegisterDangerSense(self, alertIndex);
	}
	*/

	return qtrue;
}
//[/CoOp]


/*
-------------------------
NPC_CheckAlertEvents

    NOTE: Should all NPCs create alertEvents too so they can detect each other?
-------------------------
*/
//[CoOp]
int G_CheckAlertEvents( gentity_t *self, qboolean checkSight, qboolean checkSound, float maxSeeDist, float maxHearDist, int ignoreAlert, qboolean mustHaveOwner, int minAlertLevel, qboolean onGroundOnly )
//int G_CheckAlertEvents( gentity_t *self, qboolean checkSight, qboolean checkSound, float maxSeeDist, float maxHearDist, int ignoreAlert, qboolean mustHaveOwner, int minAlertLevel )
//[/CoOp]
{
	int bestSoundEvent = -1;
	int bestSightEvent = -1;
	int bestSoundAlert = -1;
	int bestSightAlert = -1;

	//[CoOp]
	/*  Yeah, we don't want this to happen
	if ( &g_entities[0] == NULL || g_entities[0].health <= 0 )
	{
		//player is dead
		return -1;
	}
	*/

	if ( checkSound )
	{
		//get sound event
		bestSoundEvent = G_CheckSoundEvents( self, maxHearDist, ignoreAlert, mustHaveOwner, minAlertLevel, onGroundOnly );
		//get sound event alert level
		if ( bestSoundEvent >= 0 )
		{
			bestSoundAlert = level.alertEvents[bestSoundEvent].level;
		}
	}

	/* OBP R87: a sound at the maximum alert level cannot be beaten by
	 * sight (sound wins ties below), so skip the expensive sight scan. */
	if ( checkSight && bestSoundAlert < AEL_DANGER_GREAT )
	{
		//get sight event
		if ( self->NPC )
		{
			bestSightEvent = G_CheckSightEvents( self, self->NPC->stats.hfov, self->NPC->stats.vfov, maxSeeDist, ignoreAlert, mustHaveOwner, minAlertLevel );
		}
		else
		{
			bestSightEvent = G_CheckSightEvents( self, 80, 80, maxSeeDist, ignoreAlert, mustHaveOwner, minAlertLevel );//FIXME: look at cg_view to get more accurate numbers?
		}
		//get sight event alert level
		if ( bestSightEvent >= 0 )
		{
			bestSightAlert = level.alertEvents[bestSightEvent].level;
		}

		//return the one that has a higher alert (or sound if equal)
		//FIXME:	This doesn't take the distance of the event into account

		if ( bestSightEvent >= 0 && bestSightAlert > bestSoundAlert )
		{//valid best sight event, more important than the sound event
			//get the light level of the alert event for this checker
			vec3_t	eyePoint, sightDir;
			//get eye point
			CalcEntitySpot( self, SPOT_HEAD_LEAN, eyePoint );
			VectorSubtract( level.alertEvents[bestSightEvent].position, eyePoint, sightDir );
			level.alertEvents[bestSightEvent].light = level.alertEvents[bestSightEvent].addLight + G_GetLightLevel( level.alertEvents[bestSightEvent].position, sightDir );
			//return the sight event
			if ( G_RememberAlertEvent( self, bestSightEvent ) )
			{
				return bestSightEvent;
			}
		}
	}
	//return the sound event
	if ( G_RememberAlertEvent( self, bestSoundEvent ) )
	{
		return bestSoundEvent;
	}
	//no event or no new event
	return -1;

	/* basejka
	//get sound event
	bestSoundEvent = G_CheckSoundEvents( self, maxHearDist, ignoreAlert, mustHaveOwner, minAlertLevel );
	//get sound event alert level
	if ( bestSoundEvent >= 0 )
	{
		bestSoundAlert = level.alertEvents[bestSoundEvent].level;
	}

	//get sight event
	if ( self->NPC )
	{
		bestSightEvent = G_CheckSightEvents( self, self->NPC->stats.hfov, self->NPC->stats.vfov, maxSeeDist, ignoreAlert, mustHaveOwner, minAlertLevel );
	}
	else
	{
		bestSightEvent = G_CheckSightEvents( self, 80, 80, maxSeeDist, ignoreAlert, mustHaveOwner, minAlertLevel );//FIXME: look at cg_view to get more accurate numbers?
	}
	//get sight event alert level
	if ( bestSightEvent >= 0 )
	{
		bestSightAlert = level.alertEvents[bestSightEvent].level;
	}

	//return the one that has a higher alert (or sound if equal)
	//FIXME:	This doesn't take the distance of the event into account

	if ( bestSightEvent >= 0 && bestSightAlert > bestSoundAlert )
	{//valid best sight event, more important than the sound event
		//get the light level of the alert event for this checker
		vec3_t	eyePoint, sightDir;
		//get eye point
		CalcEntitySpot( self, SPOT_HEAD_LEAN, eyePoint );
		VectorSubtract( level.alertEvents[bestSightEvent].position, eyePoint, sightDir );
		level.alertEvents[bestSightEvent].light = level.alertEvents[bestSightEvent].addLight + G_GetLightLevel( level.alertEvents[bestSightEvent].position, sightDir );
		//return the sight event
		return bestSightEvent;
	}
	//return the sound event
	return bestSoundEvent;
	*/
	//[/CoOp]
}


//[CoOp]
int NPC_CheckAlertEvents( qboolean checkSight, qboolean checkSound, int ignoreAlert, qboolean mustHaveOwner, int minAlertLevel, qboolean onGroundOnly )
{
	return G_CheckAlertEvents( NPC, checkSight, checkSound, NPCInfo->stats.visrange, NPCInfo->stats.earshot, ignoreAlert, mustHaveOwner, minAlertLevel, onGroundOnly );
}
/*
int NPC_CheckAlertEvents( qboolean checkSight, qboolean checkSound, int ignoreAlert, qboolean mustHaveOwner, int minAlertLevel )
{
	return G_CheckAlertEvents( NPC, checkSight, checkSound, NPCInfo->stats.visrange, NPCInfo->stats.earshot, ignoreAlert, mustHaveOwner, minAlertLevel );
}
*/
//[/CoOp]


qboolean G_CheckForDanger( gentity_t *self, int alertEvent )
{//FIXME: more bStates need to call this?
	if ( alertEvent < 0 || alertEvent >= level.numAlertEvents || alertEvent >= MAX_ALERT_EVENTS )
	{
		return qfalse;
	}

	if ( level.alertEvents[alertEvent].level >= AEL_DANGER )
	{//run away!
		if ( !level.alertEvents[alertEvent].owner || !level.alertEvents[alertEvent].owner->client || ( level.alertEvents[alertEvent].owner != self && G_ValidEnemy( level.alertEvents[alertEvent].owner, self ) ) )
		{
			if ( self->NPC )
			{
				if ( self->NPC->scriptFlags & SCF_DONT_FLEE )
				{//can't flee
					return qfalse;
				}
				else
				{//racc - flee!
					//[CoOp]
					if ( level.alertEvents[alertEvent].level >= AEL_DANGER_GREAT || self->s.weapon == WP_NONE || self->s.weapon == WP_MELEE )
					{//flee for a longer period of time
						NPC_StartFlee( level.alertEvents[alertEvent].owner, level.alertEvents[alertEvent].position, level.alertEvents[alertEvent].level, 3000, 6000 );
					}
					else if ( !Q_irand( 0, 10 ) )//FIXME: base on rank?  aggression?
					{//just normal danger and I have a weapon, so just a 25% chance of fleeing only for a few seconds
						//FIXME: used to just find a better combat point, need that functionality back
						NPC_StartFlee( level.alertEvents[alertEvent].owner, level.alertEvents[alertEvent].position, level.alertEvents[alertEvent].level, 1000, 3000 );
					}
					else
					{//didn't flee
						TIMER_Set( NPC, "duck", 2000);	// something dangerous going on...
						return qfalse;
					}
					//NPC_StartFlee( level.alertEvents[alertEvent].owner, level.alertEvents[alertEvent].position, level.alertEvents[alertEvent].level, 3000, 6000 );
					//[/CoOp]
					return qtrue;
				}
			}
			else
			{
				return qtrue;
			}
		}
	}
	return qfalse;
}
qboolean NPC_CheckForDanger( int alertEvent )
{//FIXME: more bStates need to call this?
	return G_CheckForDanger( NPC, alertEvent );
}

#define OBP_ALERT_DEDUP_LOOKBACK 8

/*
-------------------------
AddSoundEvent
-------------------------
*/
qboolean RemoveOldestAlert( void )
{
	int oldestEvent = -1;
	int oldestTime = Q3_INFINITE;
	int i;

	for ( i = 0; i < level.numAlertEvents; i++ )
	{
		if ( level.alertEvents[i].timestamp < oldestTime )
		{
			oldestEvent = i;
			oldestTime = level.alertEvents[i].timestamp;
		}
	}

	if ( oldestEvent != -1 )
	{
		const int tailCount = level.numAlertEvents - oldestEvent - 1;
		if ( tailCount > 0 )
		{
			memmove( &level.alertEvents[oldestEvent], &level.alertEvents[oldestEvent + 1],
				sizeof(alertEvent_t) * tailCount );
		}
		level.numAlertEvents--;
		memset( &level.alertEvents[level.numAlertEvents], 0, sizeof(alertEvent_t) );
	}

	assert( level.numAlertEvents >= 0 && level.numAlertEvents <= MAX_ALERT_EVENTS );
	return (level.numAlertEvents < MAX_ALERT_EVENTS);
}


/*
-------------------------
AddSoundEvent
-------------------------
*/
void AddSoundEvent(gentity_t* owner, vec3_t position, float radius, alertEventLevel_e alertLevel, qboolean needLOS, qboolean onGround)
{
	int i;
	int firstAlert;
	float addLight = needLOS ? 1.0f : 0.0f;

	/* Reject events that will never be stored before touching a full alert list. */
	if (owner == NULL && alertLevel < AEL_DANGER)
	{
		return;
	}

	if (owner && owner->client && owner->client->NPC_class == CLASS_SAND_CREATURE)
	{
		return;
	}

	/* OBP R87: collapse only truly identical alerts emitted in the same
	 * server frame.  Bound the look-back so duplicate filtering itself stays
	 * O(1) as combat density rises.  Do not merge different stimuli. */
	firstAlert = level.numAlertEvents - OBP_ALERT_DEDUP_LOOKBACK;
	if ( firstAlert < 0 )
		firstAlert = 0;
	for ( i = level.numAlertEvents - 1; i >= firstAlert; i-- )
	{
		alertEvent_t *event = &level.alertEvents[i];

		if ( event->timestamp != level.time )
		{
			break;
		}
		if ( event->type == AET_SOUND &&
			event->owner == owner &&
			event->level == alertLevel &&
			event->radius == radius &&
			event->addLight == addLight &&
			event->onGround == onGround &&
			VectorCompare( event->position, position ) )
		{
			return;
		}
	}

	if (level.numAlertEvents >= MAX_ALERT_EVENTS)
	{
		if (!RemoveOldestAlert())
		{
			return;
		}
	}

	if (level.numAlertEvents >= MAX_ALERT_EVENTS)
	{
		return;
	}

	VectorCopy(position, level.alertEvents[level.numAlertEvents].position);
	level.alertEvents[level.numAlertEvents].radius = radius;
	level.alertEvents[level.numAlertEvents].level = alertLevel;
	level.alertEvents[level.numAlertEvents].type = AET_SOUND;
	level.alertEvents[level.numAlertEvents].owner = owner;
	level.alertEvents[level.numAlertEvents].addLight = addLight;
	level.alertEvents[level.numAlertEvents].onGround = onGround;
	level.alertEvents[level.numAlertEvents].ID = level.curAlertID++;
	level.alertEvents[level.numAlertEvents].timestamp = level.time;
	level.numAlertEvents++;
}



/*
-------------------------
AddSightEvent
-------------------------
*/

void AddSightEvent(gentity_t* owner, vec3_t position, float radius, alertEventLevel_e alertLevel, float addLight)
{
	int i;
	int firstAlert;

	if (owner == NULL && alertLevel < AEL_DANGER)  // Allows un-owned danger alerts
		return;

	/* OBP R87: suppress only exact same-frame duplicates.  Nearby but distinct
	 * sight events remain independent, and the look-back is strictly bounded. */
	firstAlert = level.numAlertEvents - OBP_ALERT_DEDUP_LOOKBACK;
	if ( firstAlert < 0 )
		firstAlert = 0;
	for ( i = level.numAlertEvents - 1; i >= firstAlert; i-- )
	{
		alertEvent_t *event = &level.alertEvents[i];

		if ( event->timestamp != level.time )
		{
			break;
		}
		if ( event->type == AET_SIGHT &&
			event->owner == owner &&
			event->level == alertLevel &&
			event->radius == radius &&
			event->addLight == addLight &&
			VectorCompare( event->position, position ) )
		{
			return;
		}
	}

	// Check if we have room for more alert events
	if (level.numAlertEvents >= MAX_ALERT_EVENTS)
	{
		if (!RemoveOldestAlert())
		{
			// If we can't remove the oldest alert, just return
			return;
		}
	}

	// Ensure we don't exceed the array size (limit to MAX_ALERT_EVENTS - 1)
	if (level.numAlertEvents >= MAX_ALERT_EVENTS)
	{
		return;  // Don't add the event if we have reached the max size
	}

	// Copy position to the alert event
	VectorCopy(position, level.alertEvents[level.numAlertEvents].position);

	level.alertEvents[level.numAlertEvents].radius = radius;
	level.alertEvents[level.numAlertEvents].level = alertLevel;
	level.alertEvents[level.numAlertEvents].type = AET_SIGHT;
	level.alertEvents[level.numAlertEvents].owner = owner;
	level.alertEvents[level.numAlertEvents].addLight = addLight;  // Add light value
	level.alertEvents[level.numAlertEvents].ID = level.curAlertID++;
	level.alertEvents[level.numAlertEvents].timestamp = level.time;

	// Increment the number of alert events
	level.numAlertEvents++;
}


/*
-------------------------
ClearPlayerAlertEvents
-------------------------
*/

void ClearPlayerAlertEvents( void )
{
	int readIndex;
	int writeIndex = 0;
	const int oldCount = level.numAlertEvents;

	/* OBP R79: compact in one pass. The old remove+memmove loop could skip the
	 * event shifted into the current slot and became unnecessarily expensive as
	 * alert capacity grew for large 64-player/NPC firefights. */
	for ( readIndex = 0; readIndex < oldCount; readIndex++ )
	{
		if ( level.alertEvents[readIndex].timestamp &&
			level.alertEvents[readIndex].timestamp + ALERT_CLEAR_TIME < level.time )
		{
			continue;
		}

		if ( writeIndex != readIndex )
		{
			level.alertEvents[writeIndex] = level.alertEvents[readIndex];
		}
		writeIndex++;
	}

	if ( writeIndex < oldCount )
	{
		memset( &level.alertEvents[writeIndex], 0,
			sizeof(alertEvent_t) * (oldCount - writeIndex) );
	}
	level.numAlertEvents = writeIndex;
	assert( level.numAlertEvents >= 0 && level.numAlertEvents <= MAX_ALERT_EVENTS );

	if ( eventClearTime < level.time )
	{
		eventClearTime = level.time + ALERT_CLEAR_TIME;
	}
}


/*
-------------------------
G_ClearLOS
-------------------------
*/

// Position to position
qboolean G_ClearLOS(gentity_t* self, const vec3_t start, const vec3_t end)
{
	trace_t tr;
	int traceCount = 0;

	// Perform the initial trace
	trap_Trace(&tr, start, NULL, NULL, end, ENTITYNUM_NONE, CONTENTS_OPAQUE);

	while (tr.fraction < 1.0 && traceCount < 3) {
		if (tr.entityNum < ENTITYNUM_WORLD) {
			// Check if the entity is valid and is not NULL
			gentity_t* trEntity = &g_entities[tr.entityNum];

			if (trEntity != NULL && (trEntity->r.svFlags & SVF_GLASS_BRUSH)) {
				// Can see through glass, so perform another trace, ignoring the current entity
				trap_Trace(&tr, tr.endpos, NULL, NULL, end, tr.entityNum, MASK_OPAQUE);
				traceCount++;
				continue;
			}
		}
		// If the trace is blocked by a non-glass entity, return false
		return qfalse;
	}

	// If the fraction is 1.0, then there was a clear line of sight
	if (tr.fraction == 1.0)
		return qtrue;

	return qfalse;
}


//Entity to position
qboolean G_ClearLOS2( gentity_t *self, gentity_t *ent, const vec3_t end )
{//RACC - visual trace checks for a clear line of sight between entity and a point
	vec3_t	eyes;

	CalcEntitySpot( ent, SPOT_HEAD_LEAN, eyes );

	return G_ClearLOS( self, eyes, end );
}

//Position to entity
qboolean G_ClearLOS3( gentity_t *self, const vec3_t start, gentity_t *ent )
{//RACC - visual trace checks for a clear line of sight from some point to an entity
	vec3_t		spot;

	//Look for the chest first
	CalcEntitySpot( ent, SPOT_ORIGIN, spot );

	if ( G_ClearLOS( self, start, spot ) )
		return qtrue;

	//Look for the head next
	CalcEntitySpot( ent, SPOT_HEAD_LEAN, spot );

	if ( G_ClearLOS( self, start, spot ) )
		return qtrue;

	return qfalse;
}

//NPC's eyes to entity
qboolean G_ClearLOS4( gentity_t *self, gentity_t *ent ) 
{//RACC - visual trace checks for a clear line of sight from an entity to an entity.
	vec3_t	eyes;

	//Calculate my position
	CalcEntitySpot( self, SPOT_HEAD_LEAN, eyes );
	
	return G_ClearLOS3( self, eyes, ent );
}

//NPC's eyes to position
qboolean G_ClearLOS5( gentity_t *self, const vec3_t end )
{
	vec3_t	eyes;

	//Calculate the my position
	CalcEntitySpot( self, SPOT_HEAD_LEAN, eyes );
	
	return G_ClearLOS( self, eyes, end );
}

/*
-------------------------
NPC_GetFOVPercentage
-------------------------
*/

float NPC_GetHFOVPercentage( vec3_t spot, vec3_t from, vec3_t facing, float hFOV )
{//RACC - gives a percentage of how far spot is from the facing direction in the horizontal
	//plane.  Drops to zero outside hFOV.
	vec3_t	deltaVector, angles;
	float	delta;

	VectorSubtract ( spot, from, deltaVector );

	vectoangles ( deltaVector, angles );
	
	delta = fabs( AngleDelta ( facing[YAW], angles[YAW] ) );

	if ( delta > hFOV )
		return 0.0f; 

	return ( ( hFOV - delta ) / hFOV );
}

/*
-------------------------
NPC_GetVFOVPercentage
-------------------------
*/

float NPC_GetVFOVPercentage( vec3_t spot, vec3_t from, vec3_t facing, float vFOV )
{//RACC - gives a percentage of how far spot is from the facing direction in the vertical
	//plane.  Drops to zero outside vFOV.
	vec3_t	deltaVector, angles;
	float	delta;

	VectorSubtract ( spot, from, deltaVector );

	vectoangles ( deltaVector, angles );
	
	delta = fabs( AngleDelta ( facing[PITCH], angles[PITCH] ) );

	if ( delta > vFOV )
		return 0.0f; 

	return ( ( vFOV - delta ) / vFOV );
}

#define MAX_INTEREST_DIST	( 256 * 256 )
/*
-------------------------
NPC_FindLocalInterestPoint 
-------------------------
*/

int G_FindLocalInterestPoint( gentity_t *self )
{//RACC - finds the closest visible "interest point" to self. Used for determining
	//the client's/NPC's view target in SP.
	int		i, bestPoint = ENTITYNUM_NONE;
	float	dist, bestDist = Q3_INFINITE;
	vec3_t	diffVec, eyes;

	CalcEntitySpot( self, SPOT_HEAD_LEAN, eyes );
	for ( i = 0; i < level.numInterestPoints; i++ )
	{
		//Don't ignore portals?  If through a portal, need to look at portal!
		if ( trap_InPVS( level.interestPoints[i].origin, eyes ) )
		{
			VectorSubtract( level.interestPoints[i].origin, eyes, diffVec );
			if ( (fabs(diffVec[0]) + fabs(diffVec[1])) / 2 < 48 &&
				fabs(diffVec[2]) > (fabs(diffVec[0]) + fabs(diffVec[1])) / 2 )
			{//Too close to look so far up or down
				continue;
			}
			dist = VectorLengthSquared( diffVec );
			//Some priority to more interesting points
			//dist -= ((int)level.interestPoints[i].lookMode * 5) * ((int)level.interestPoints[i].lookMode * 5);
			if ( dist < MAX_INTEREST_DIST && dist < bestDist )
			{
				if ( G_ClearLineOfSight( eyes, level.interestPoints[i].origin, self->s.number, MASK_OPAQUE ) )
				{
					bestDist = dist;
					bestPoint = i;
				}
			}
		}
	}
	if ( bestPoint != ENTITYNUM_NONE && level.interestPoints[bestPoint].target )
	{//RACC - this interest point has a use target, use it since someone is looking
		//at us.
		G_UseTargets2( self, self, level.interestPoints[bestPoint].target );
	}
	return bestPoint;
}

/*QUAKED target_interest (1 0.8 0.5) (-4 -4 -4) (4 4 4)
A point that a squadmate will look at if standing still

target - thing to fire when someone looks at this thing
*/

void SP_target_interest( gentity_t *self )
{//FIXME: rename point_interest
	if(level.numInterestPoints >= MAX_INTEREST_POINTS)
	{
		Com_Printf("ERROR:  Too many interest points, limit is %d\n", MAX_INTEREST_POINTS);
		G_FreeEntity(self);
		return;
	}

	VectorCopy(self->r.currentOrigin, level.interestPoints[level.numInterestPoints].origin);

	if(self->target && self->target[0])
	{
		level.interestPoints[level.numInterestPoints].target = G_NewString( self->target );
	}

	level.numInterestPoints++;

	G_FreeEntity(self);
}


//[CoOp]
void G_CheckSpecialPersistentEvents( gentity_t *ent )
{//special-case alerts that would be a pain in the ass to have the ent's think funcs generate
	//performs special case sight/sound events
	if ( ent == NULL )
	{
		return;
	}
	if ( ent->s.eType == ET_MISSILE && ent->s.weapon == WP_THERMAL && ent->s.pos.trType == TR_STATIONARY )
	{
		if ( eventClearTime == level.time + ALERT_CLEAR_TIME )
		{//events were just cleared out so add me again
			AddSoundEvent( &g_entities[ent->s.owner], ent->r.currentOrigin, ent->splashRadius*2, AEL_DANGER, qfalse, qtrue );
			AddSightEvent( &g_entities[ent->s.owner], ent->r.currentOrigin, ent->splashRadius*2, AEL_DANGER, 0 );
		}
	}
	/* RAFIXME - impliment this forcePushTime check?
	if ( ent->forcePushTime >= level.time )
	{//being pushed
		if ( eventClearTime == level.time + ALERT_CLEAR_TIME )
		{//events were just cleared out so add me again
			//NOTE: presumes the player did the pushing, this is not always true, but shouldn't really matter?
			if ( ent->item && ent->item->giTag == INV_SECURITY_KEY )
			{
				AddSightEvent( player, ent->r.currentOrigin, 128, AEL_DISCOVERED );//security keys are more important
			}
			else
			{
				AddSightEvent( player, ent->r.currentOrigin, 128, AEL_SUSPICIOUS );//hmm... or should this always be discovered?
			}
		}
	}
	*/
	if ( ent->r.contents == CONTENTS_LIGHTSABER && !Q_stricmp( "lightsaber", ent->classname ) )
	{//lightsaber
		if( g_entities[ent->s.owner].inuse && g_entities[ent->s.owner].client )
		{
			if ( !g_entities[ent->s.owner].client->ps.saberHolstered )
			{//it's on
				//sight event
				AddSightEvent( &g_entities[ent->s.owner], ent->r.currentOrigin, 512, AEL_DISCOVERED, 0 );
			}
		}
	}
}
//[/CoOp]
//[/SPPortComplete]

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_NPC_senses
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_NPC_senses
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
