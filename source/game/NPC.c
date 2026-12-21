//[SPPortComplete]
//
// NPC.cpp - generic functions
//
#include "b_local.h"
#include "g_ICARUScb.h"
#include "anims.h"
#include "say.h"
#include "../icarus/Q3_Interface.h"
extern vec3_t playerMins;
extern vec3_t playerMaxs;
//extern void PM_SetAnimFinal(int *torsoAnim,int *legsAnim,int type,int anim,int priority,int *torsoAnimTimer,int *legsAnimTimer,gentity_t *gent);
extern void G_SoundOnEnt( gentity_t *ent, int channel, const char *soundPath );
extern void PM_SetTorsoAnimTimer( int time );
extern void PM_SetLegsAnimTimer( int time );
extern void NPC_BSNoClip ( void );
extern void G_AddVoiceEvent( gentity_t *self, int event, int speakDebounceTime );
extern void NPC_ApplyRoff (void);
extern void NPC_TempLookTarget ( gentity_t *self, int lookEntNum, int minLookTime, int maxLookTime );
//extern void NPC_CheckPlayerAim ( void );
//extern void NPC_CheckAllClear ( void );
extern void G_AddVoiceEvent( gentity_t *self, int event, int speakDebounceTime );
extern qboolean NPC_CheckLookTarget( gentity_t *self );
extern void NPC_SetLookTarget( gentity_t *self, int entNum, int clearTime );
extern void Mark1_dying( gentity_t *self );
extern void NPC_BSCinematic( void );
extern int BG_GetTime(void);
//[CoOp]
extern void G_CheckCharmed( gentity_t *self );
extern qboolean Jedi_CultistDestroyer( gentity_t *self );
extern qboolean G_ValidEnemy( gentity_t *self, gentity_t *enemy );
//[/CoOp]
extern void NPC_BSGM_Default( void );
extern qboolean Boba_Flying( gentity_t *self );

extern vmCvar_t		g_saberRealisticCombat;

//Local Variables
gentity_t		*NPC;
gNPC_t			*NPCInfo;
gclient_t		*client;
usercmd_t		ucmd;

unsigned int obp_aiNpcThinkCalls = 0;
unsigned int obp_aiNpcBStateCalls = 0;
unsigned int obp_aiNpcBStatePeakPerFrame = 0;
unsigned int obp_aiNpcIdleBStateCalls = 0;
unsigned int obp_aiNpcCombatBStateCalls = 0;
unsigned int obp_aiNpcScheduleStaggers = 0;
unsigned int obp_aiNpcSolidChecks = 0;
unsigned int obp_aiNpcSolidSkips = 0;
unsigned int obp_aiNpcSolidRecoveries = 0;
unsigned int obp_aiNpcGroupFastHits = 0;
unsigned int obp_aiNpcGroupFullSearches = 0;
unsigned int obp_aiNpcGroupRefreshes = 0;
unsigned int obp_aiNpcGroupRefreshSkips = 0;

static int obp_npcStatsFrameTime = -1;
static unsigned int obp_npcBStateCallsThisFrame = 0;
static qboolean obp_npcScheduleInitialized[MAX_GENTITIES];
static gNPC_t *obp_npcTrackedInfo[MAX_GENTITIES];
static int obp_npcNextSolidCheck[MAX_GENTITIES];
static qboolean obp_npcSolidOriginInitialized[MAX_GENTITIES];
static vec3_t obp_npcSolidOrigin[MAX_GENTITIES];

void NPC_OBPResetOptimizationStats(void)
{
	obp_aiNpcBStatePeakPerFrame = 0;
	obp_aiNpcIdleBStateCalls = 0;
	obp_aiNpcCombatBStateCalls = 0;
	obp_aiNpcScheduleStaggers = 0;
	obp_aiNpcSolidChecks = 0;
	obp_aiNpcSolidSkips = 0;
	obp_aiNpcSolidRecoveries = 0;
	obp_aiNpcGroupFastHits = 0;
	obp_aiNpcGroupFullSearches = 0;
	obp_aiNpcGroupRefreshes = 0;
	obp_aiNpcGroupRefreshSkips = 0;
	obp_npcStatsFrameTime = -1;
	obp_npcBStateCallsThisFrame = 0;
	memset(obp_npcScheduleInitialized, 0, sizeof(obp_npcScheduleInitialized));
	memset(obp_npcTrackedInfo, 0, sizeof(obp_npcTrackedInfo));
	memset(obp_npcNextSolidCheck, 0, sizeof(obp_npcNextSolidCheck));
	memset(obp_npcSolidOriginInitialized, 0, sizeof(obp_npcSolidOriginInitialized));
	memset(obp_npcSolidOrigin, 0, sizeof(obp_npcSolidOrigin));
}

// Allow NPCs to think/fight while piloting vehicles (but not as passive passengers).
static qboolean NPC_IsVehiclePilot( const gentity_t *self )
{
	int vehNum;
	gentity_t *veh;
	if (!self || !self->client)
	{
		return qfalse;
	}
	vehNum = self->s.m_iVehicleNum;
	if (vehNum <= 0 || vehNum >= MAX_GENTITIES)
	{
		return qfalse;
	}
	veh = &g_entities[vehNum];
	if (!veh->inuse || !veh->m_pVehicle)
	{
		return qfalse;
	}
	return (veh->m_pVehicle->m_pPilot == (bgEntity_t *)self) ? qtrue : qfalse;
}

visibility_t	enemyVisibility;
	
//[CoOp]
static bState_t G_CurrentBState( gNPC_t *gNPC );
//[/CoOp]

// Forward declarations for functions defined later in this file (C89-friendly).
static void NPC_CheckInSolidFix( void );
static qboolean NPC_ApplyCombatOrdnance( bState_t bState, qboolean refreshScriptFacing, qboolean *ownsCommand );

void pitch_roll_for_slope( gentity_t *forwhom, vec3_t pass_slope );
extern void GM_Dying( gentity_t *self );

extern int eventClearTime;

void CorpsePhysics( gentity_t *self )
{
	// run the bot through the server like it was a real client
	memset( &ucmd, 0, sizeof( ucmd ) );
	ClientThink( self->s.number, &ucmd );
	//[CoOp]
	VectorCopy( self->s.origin, self->s.origin2 );
	//[/CoOp]
	//rww - don't get why this is happening.
	
	//[CoOp]
	/* This isn't in the SP Code but I suspect that this is JK2 code.
	//RAFIXME - reimpliment?
	if ( self->client->NPC_class == CLASS_GALAKMECH )
	{
		GM_Dying( self );
	}
	*/
	//[/CoOp]
	//FIXME: match my pitch and roll for the slope of my groundPlane
	if ( self->client->ps.groundEntityNum != ENTITYNUM_NONE && !(self->s.eFlags&EF_DISINTEGRATION) )
	{//on the ground
		//FIXME: check 4 corners
		pitch_roll_for_slope( self, NULL );
	}

	if ( eventClearTime == level.time + ALERT_CLEAR_TIME )
	{//events were just cleared out so add me again
		//RACC - dead NPCs give off sight events to alert other NPCs.
		if ( !(self->client->ps.eFlags&EF_NODRAW) )
		{
			AddSightEvent( self->enemy, self->r.currentOrigin, 384, AEL_DISCOVERED, 0.0f );
		}
	}

	//[CoOp]
	/* doesn't work in MP yet.  Besides, I don't think we want body dismemberment
	//to turn off anyway.
	if ( level.time - self->s.time > 3000 )
	{//been dead for 3 seconds
		if ( g_dismember.integer < 11381138 && !g_saberRealisticCombat.integer )
		{//can't be dismembered once dead
			if ( self->client->NPC_class != CLASS_PROTOCOL )
			{
			//	self->client->dismembered = qtrue;
			}
		}
	}
	*/
	//[/CoOp]

	//RACC - control contents of dead NPCs
	//if ( level.time - self->s.time > 500 )
	if (self->client->respawnTime < (level.time+500))
	{//don't turn "nonsolid" until about 1 second after actual death
		
		//[CoOp]
		//RAFIXME - not in SP code.  Still use?
		/*
		if (self->client->ps.eFlags & EF_DISINTEGRATION)
		{
			self->r.contents = 0;
		}
		else if ((self->client->NPC_class != CLASS_MARK1) && (self->client->NPC_class != CLASS_INTERROGATOR))	// The Mark1 & Interrogator stays solid.
		*/
		if ((self->client->NPC_class != CLASS_MARK1) && (self->client->NPC_class != CLASS_INTERROGATOR))	// The Mark1 & Interrogator stays solid.
		//[/CoOp]
		{
			self->r.contents = CONTENTS_CORPSE;
			//self->r.maxs[2] = -8;
		}

		if ( self->message )
		{//racc - I have a key. set me as a trigger so the key can be picked up.
			self->r.contents |= CONTENTS_TRIGGER;
		}
	}
}

/*
----------------------------------------
NPC_RemoveBody

Determines when it's ok to ditch the corpse
----------------------------------------
*/
//[CoOp] SP Code
qboolean G_OkayToRemoveCorpse( gentity_t *self )
{//racc - check to see if it's ok to remove this body.
	//if we're still on a vehicle, we won't remove ourselves until we get ejected
	if ( self->client && self->client->NPC_class != CLASS_VEHICLE )
	{
		int vehNum = self->s.m_iVehicleNum;
		gentity_t *vehEnt = NULL;
		Vehicle_t *pVeh = NULL;
		qboolean stillInVehicle = qfalse;
		int i;

		if ( !vehNum && self->client->ps.m_iVehicleNum )
		{
			vehNum = self->client->ps.m_iVehicleNum;
		}

		if ( vehNum )
		{
			if ( vehNum > 0 && vehNum < MAX_GENTITIES )
			{
				vehEnt = &g_entities[vehNum];
				if ( vehEnt->inuse && vehEnt->client && vehEnt->m_pVehicle && vehEnt->m_pVehicle->m_pVehicleInfo )
				{
					pVeh = vehEnt->m_pVehicle;
				}
			}

			if ( pVeh )
			{
				if ( pVeh->m_pPilot == (bgEntity_t *)self || pVeh->m_pOldPilot == (bgEntity_t *)self || pVeh->m_pDroidUnit == (bgEntity_t *)self )
				{
					stillInVehicle = qtrue;
				}
				else
				{
					for ( i = 0; i < pVeh->m_pVehicleInfo->maxPassengers; i++ )
					{
						if ( pVeh->m_ppPassengers[i] == (bgEntity_t *)self )
						{
							stillInVehicle = qtrue;
							break;
						}
					}
				}

				if ( stillInVehicle )
				{
					if ( !pVeh->m_pVehicleInfo->Eject( pVeh, (bgEntity_t *)self, qtrue ) )
					{//dammit, still can't get off the vehicle...
						return qfalse;
					}
				}
				else
				{
					// Stale vehicle reference: the corpse is no longer registered as a rider.
					self->s.m_iVehicleNum = 0;
					self->client->ps.m_iVehicleNum = 0;
					self->r.ownerNum = ENTITYNUM_NONE;
					self->s.owner = ENTITYNUM_NONE;
				}
			}
			else
			{//racc - this is bad.  We're on a vehicle, but the vehicle doesn't exist.
				// Do not assert here: vehicle alt-fire/explosion cleanup can leave a dead
				// rider with a stale vehicle number after the vehicle entity has already
				// been freed.  Clear the stale link and allow normal corpse cleanup.
#ifndef FINAL_BUILD
				Com_Printf(S_COLOR_YELLOW"WARNING: Dead pilot's vehicle was already removed while corpse was riding it (pilot: %s, vehNum: %i). Clearing stale vehicle link.\n", self->targetname ? self->targetname : "<unnamed>", vehNum);
#endif
				self->s.m_iVehicleNum = 0;
				self->client->ps.m_iVehicleNum = 0;
				self->r.ownerNum = ENTITYNUM_NONE;
				self->s.owner = ENTITYNUM_NONE;
			}
		}
	}

	if ( self->message )
	{//I still have a key
		return qfalse;
	}
	
	/* OBP R94 corpse timing: once a non-key NPC has reached the same
	 * g_corpseRemovalTime deadline used by player/bot bodies, a lingering
	 * death/follower ICARUS task must not pin the corpse forever.  Key
	 * carriers are protected above until the key is actually collected. */

	if ( self->activator 
		&& self->activator->client 
		&& self->activator->client->ps.eFlags2 & EF2_HELD_BY_MONSTER )
		/* RAFIXME - impliment this flag style instead?
		&& ((self->activator->client->ps.eFlags&EF_HELD_BY_RANCOR)
			|| (self->activator->client->ps.eFlags&EF_HELD_BY_SAND_CREATURE)
			|| (self->activator->client->ps.eFlags&EF_HELD_BY_WAMPA)) )
		*/
	{//still holding a victim?
		return qfalse;
	}

	if ( self->client 
		&& self->client->ps.eFlags2 & EF2_HELD_BY_MONSTER )
		/* RAFIXME - impliment this flag style instead?
		&& ((self->client->ps.eFlags&EF_HELD_BY_RANCOR) 
			|| (self->client->ps.eFlags&EF_HELD_BY_SAND_CREATURE) 
			|| (self->client->ps.eFlags&EF_HELD_BY_WAMPA) ) )
		*/
	{//being held by a creature
		return qfalse;
	}

	//RAFIXME - looks like SP has a better implimentation for this.  What about client 0?
	if (self->client && self->client->ps.heldByClient )
	//if ( self->client->ps.heldByClient < ENTITYNUM_WORLD )
	{//being dragged
		return qfalse;
	}

	//okay, well okay to remove us...?
	return qtrue;
}


//[/CoOp]
void NPC_RemoveBody( gentity_t *self )
{
	// Keep corpse physics/task maintenance alive while a protected corpse waits.
	self->nextthink = level.time + FRAMETIME/2;
	CorpsePhysics( self );

	if ( self->NPC->nextBStateThink <= level.time )
	{
		trap_ICARUS_MaintainTaskManager( self->s.number );
		self->NPC->nextBStateThink = level.time + FRAMETIME;

		/* All dead NPCs use the same removal deadline as player/bot bodies.
		 * The only persistent gameplay/objective exception is a corpse still
		 * carrying a key (self->message).  Vehicle/monster/drag safety gates
		 * inside G_OkayToRemoveCorpse remain so we never free an entity while
		 * another live system still owns it. */
		if ( !G_OkayToRemoveCorpse( self ) )
		{
			return;
		}

		/* Preserve Mark1's final dead-state processing before cleanup. */
		if ( self->client->NPC_class == CLASS_MARK1 )
		{
			Mark1_dying( self );
		}

		/* Remove an attached saber entity before freeing the NPC entity itself. */
		if ( self->client->ps.saberEntityNum > 0 &&
			 self->client->ps.saberEntityNum < ENTITYNUM_WORLD )
		{
			gentity_t *saberent = &g_entities[self->client->ps.saberEntityNum];
			if ( saberent->inuse )
			{
				G_FreeEntity( saberent );
			}
		}

		G_FreeEntity( self );
	}
}

/*
----------------------------------------
NPC_RemoveBody

Determines when it's ok to ditch the corpse
----------------------------------------
*/

int BodyRemovalPadTime( gentity_t *ent )
{
	int removalTime;

	if ( !ent || !ent->client )
	{
		return 0;
	}

	/* Vanilla SP removes droids that destroy/explode immediately instead of
	 * leaving their intact corpse model around for the general corpse timer.
	 * Keep R94's configurable corpse lifetime for ordinary NPC bodies only. */
	switch ( ent->client->NPC_class )
	{
	case CLASS_MOUSE:
	case CLASS_GONK:
	case CLASS_R2D2:
	case CLASS_R5D2:
	case CLASS_MARK1:
	case CLASS_MARK2:
	case CLASS_PROBE:
	case CLASS_SEEKER:
	case CLASS_REMOTE:
	case CLASS_SENTRY:
	case CLASS_INTERROGATOR:
		return 0;
	default:
		break;
	}

	removalTime = g_corpseRemovalTime.integer;
	if ( removalTime <= 0 )
	{
		/* Preserve OBP's finite fallback for normal corpses/entity pressure. */
		removalTime = 30;
	}

	return removalTime * 1000;
}


/*
----------------------------------------
NPC_RemoveBodyEffect

Effect to be applied when ditching the corpse
----------------------------------------
*/

//[CoOp]
/* doesn't do anything here or in SP code.  removing.
static void NPC_RemoveBodyEffect(void)
{//racc - I think this is for some special effects to be done on body removal.
	//This doesn't actually do anything anymore.
//	vec3_t		org;
//	gentity_t	*tent;

	if ( !NPC || !NPC->client || (NPC->s.eFlags & EF_NODRAW) )
		return;
*//*
	switch(NPC->client->playerTeam)
	{
	case NPCTEAM_STARFLEET:
		//FIXME: Starfleet beam out
		break;

	case NPCTEAM_BOTS:
//		VectorCopy( NPC->r.currentOrigin, org );
//		org[2] -= 16;
//		tent = G_TempEntity( org, EV_BOT_EXPLODE );
//		tent->owner = NPC;

		break;

	default:
		break;
	}
*//*


	// team no longer indicates species/race, so in this case we'd use NPC_class, but
	
	// stub code
	switch(NPC->client->NPC_class)
	{
	case CLASS_PROBE:
	case CLASS_SEEKER:
	case CLASS_REMOTE:
	case CLASS_SENTRY:
	case CLASS_GONK:
	case CLASS_R2D2:
	case CLASS_R5D2:
	//case CLASS_PROTOCOL:
	case CLASS_MARK1:
	case CLASS_MARK2:
	case CLASS_INTERROGATOR:
	case CLASS_ATST: // yeah, this is a little weird, but for now I'm listing all droids
	//	VectorCopy( NPC->r.currentOrigin, org );
	//	org[2] -= 16;
	//	tent = G_TempEntity( org, EV_BOT_EXPLODE );
	//	tent->owner = NPC;
		break;
	default:
		break;
	}


}
*/
//[/CoOp]


/*
====================================================================
void pitch_roll_for_slope( gentity_t *forwhom, vec3_t pass_slope )

MG

This will adjust the pitch and roll of a monster to match
a given slope - if a non-'0 0 0' slope is passed, it will
use that value, otherwise it will use the ground underneath
the monster.  If it doesn't find a surface, it does nothinh\g
and returns.
====================================================================
*/

void pitch_roll_for_slope( gentity_t *forwhom, vec3_t pass_slope )
{
	vec3_t	slope;
	vec3_t	nvf, ovf, ovr, startspot, endspot, new_angles = { 0, 0, 0 };
	float	pitch, mod, dot;

	//if we don't have a slope, get one
	if( !pass_slope || VectorCompare( vec3_origin, pass_slope ) )
	{
		trace_t trace;

		VectorCopy( forwhom->r.currentOrigin, startspot );
		startspot[2] += forwhom->r.mins[2] + 4;
		VectorCopy( startspot, endspot );
		endspot[2] -= 300;
		trap_Trace( &trace, forwhom->r.currentOrigin, vec3_origin, vec3_origin, endspot, forwhom->s.number, MASK_SOLID );
//		if(trace_fraction>0.05&&forwhom.movetype==MOVETYPE_STEP)
//			forwhom.flags(-)FL_ONGROUND;

		if ( trace.fraction >= 1.0 )
			return;

		if ( VectorCompare( vec3_origin, trace.plane.normal ) )
			return;

		VectorCopy( trace.plane.normal, slope );
	}
	else
	{
		VectorCopy( pass_slope, slope );
	}


	//[CoOp] SP Code
	if ( forwhom->client && forwhom->client->NPC_class == CLASS_VEHICLE )
	{//special code for vehicles
		Vehicle_t *pVeh = forwhom->m_pVehicle;

		vec3_t tempAngles;
		tempAngles[PITCH] = tempAngles[ROLL] = 0;
		tempAngles[YAW] = pVeh->m_vOrientation[YAW];
		AngleVectors( tempAngles, ovf, ovr, NULL );
	}
	else
	{
		AngleVectors( forwhom->r.currentAngles, ovf, ovr, NULL );
	}
	//AngleVectors( forwhom->r.currentAngles, ovf, ovr, NULL );
	//[/CoOp]

	vectoangles( slope, new_angles );
	pitch = new_angles[PITCH] + 90;
	new_angles[ROLL] = new_angles[PITCH] = 0;

	AngleVectors( new_angles, nvf, NULL, NULL );

	mod = DotProduct( nvf, ovr );

	if ( mod<0 )
		mod = -1;
	else
		mod = 1;

	dot = DotProduct( nvf, ovf );

	if ( forwhom->client )
	{
		float oldmins2;

		forwhom->client->ps.viewangles[PITCH] = dot * pitch;
		forwhom->client->ps.viewangles[ROLL] = ((1-Q_fabs(dot)) * pitch * mod);
		oldmins2 = forwhom->r.mins[2];
		forwhom->r.mins[2] = -24 + 12 * fabs(forwhom->client->ps.viewangles[PITCH])/180.0f;
		//FIXME: if it gets bigger, move up
		if ( oldmins2 > forwhom->r.mins[2] )
		{//our mins is now lower, need to move up
			//FIXME: trace?
			forwhom->client->ps.origin[2] += (oldmins2 - forwhom->r.mins[2]);
			forwhom->r.currentOrigin[2] = forwhom->client->ps.origin[2];
			trap_LinkEntity( forwhom );
		}
	}
	else
	{
		forwhom->r.currentAngles[PITCH] = dot * pitch;
		forwhom->r.currentAngles[ROLL] = ((1-Q_fabs(dot)) * pitch * mod);
	}
}


/*
----------------------------------------
DeadThink
----------------------------------------
*/
static void DeadThink ( void ) 
{
	trace_t	trace;

	//HACKHACKHACKHACKHACK
	//We should really have a seperate G2 bounding box (seperate from the physics bbox) for G2 collisions only
	//FIXME: don't ever inflate back up?
	//[CoOp] SP Code
	float oldMaxs2 = NPC->r.maxs[2];
	//[/CoOp]
	NPC->r.maxs[2] = NPC->client->renderInfo.eyePoint[2] - NPC->r.currentOrigin[2] + 4;
	if ( NPC->r.maxs[2] < -8 )
	{
		NPC->r.maxs[2] = -8;
	}
	//[CoOp] SP code
	if ( NPC->r.maxs[2] > oldMaxs2 )
	{//inflating maxs, make sure we're not inflating into solid
		trap_Trace (&trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, NPC->r.currentOrigin, NPC->s.number, NPC->clipmask );
		if ( trace.allsolid )
		{//must be inflating
			NPC->r.maxs[2] = oldMaxs2;
		}
	}
	/* not in SP code
	if ( VectorCompare( NPC->client->ps.velocity, vec3_origin ) )
	{//not flying through the air
		if ( NPC->r.mins[0] > -32 )
		{
			NPC->r.mins[0] -= 1;
			trap_Trace (&trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, NPC->r.currentOrigin, NPC->s.number, NPC->clipmask );
			if ( trace.allsolid )
			{
				NPC->r.mins[0] += 1;
			}
		}
		if ( NPC->r.maxs[0] < 32 )
		{
			NPC->r.maxs[0] += 1;
			trap_Trace (&trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, NPC->r.currentOrigin, NPC->s.number, NPC->clipmask );
			if ( trace.allsolid )
			{
				NPC->r.maxs[0] -= 1;
			}
		}
		if ( NPC->r.mins[1] > -32 )
		{
			NPC->r.mins[1] -= 1;
			trap_Trace (&trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, NPC->r.currentOrigin, NPC->s.number, NPC->clipmask );
			if ( trace.allsolid )
			{
				NPC->r.mins[1] += 1;
			}
		}
		if ( NPC->r.maxs[1] < 32 )
		{
			NPC->r.maxs[1] += 1;
			trap_Trace (&trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, NPC->r.currentOrigin, NPC->s.number, NPC->clipmask );
			if ( trace.allsolid )
			{
				NPC->r.maxs[1] -= 1;
			}
		}
	}
	//HACKHACKHACKHACKHACK
	*/
	//[/CoOp]

	//FIXME: tilt and fall off of ledges?
	//NPC_PostDeathThink();

	/*
	if ( !NPCInfo->timeOfDeath && NPC->client != NULL && NPCInfo != NULL ) 
	{
		//haven't finished death anim yet and were NOT given a specific amount of time to wait before removal
		int				legsAnim	= NPC->client->ps.legsAnim;
		animation_t		*animations	= knownAnimFileSets[NPC->client->clientInfo.animFileIndex].animations;

		NPC->bounceCount = -1; // This is a cheap hack for optimizing the pointcontents check below

		//ghoul doesn't tell us this anymore
		//if ( NPC->client->renderInfo.legsFrame == animations[legsAnim].firstFrame + (animations[legsAnim].numFrames - 1) )
		{
			//reached the end of the death anim
			NPCInfo->timeOfDeath = level.time + BodyRemovalPadTime( NPC );
		}
	}
	else
	*/
	{
		//death anim done (or were given a specific amount of time to wait before removal), wait the requisite amount of time them remove
		if ( level.time >= NPCInfo->timeOfDeath + BodyRemovalPadTime( NPC ) )
		{
			/* R94: every dead NPC reaches the same timed cleanup path.
			 * Key/message corpses are not deleted here; NPC_RemoveBody keeps
			 * them alive and touchable until NPC_Touch clears self->message. */
			NPC->think = NPC_RemoveBody;
			NPC->nextthink = level.time + FRAMETIME/2;
			return;
		}
	}

	// If the player is on the ground and the resting position contents haven't been set yet...(BounceCount tracks the contents)
	if ( NPC->bounceCount < 0 && NPC->s.groundEntityNum >= 0 )
	{
		// if client is in a nodrop area, make him/her nodraw
		int contents = NPC->bounceCount = trap_PointContents( NPC->r.currentOrigin, -1 );

		if ( ( contents & CONTENTS_NODROP ) ) 
		{
			NPC->client->ps.eFlags |= EF_NODRAW;
		}
	}

	CorpsePhysics( NPC );
}


/*
===============
SetNPCGlobals

local function to set globals used throughout the AI code
===============
*/
void SetNPCGlobals( gentity_t *ent ) 
{
	NPC = ent;
	NPCInfo = ent->NPC;
	client = ent->client;
	memset( &ucmd, 0, sizeof( usercmd_t ) );
}

gentity_t	*_saved_NPC;
gNPC_t		*_saved_NPCInfo;
gclient_t	*_saved_client;
usercmd_t	_saved_ucmd;

void SaveNPCGlobals(void) 
{//racc - save the current NPCGlobals to a back up
	_saved_NPC = NPC;
	_saved_NPCInfo = NPCInfo;
	_saved_client = client;
	memcpy( &_saved_ucmd, &ucmd, sizeof( usercmd_t ) );
}

void RestoreNPCGlobals(void) 
{//racc - load the saved NPCGlobals from the back up
	NPC = _saved_NPC;
	NPCInfo = _saved_NPCInfo;
	client = _saved_client;
	memcpy( &ucmd, &_saved_ucmd, sizeof( usercmd_t ) );
}

//We MUST do this, other funcs were using NPC illegally when "self" wasn't the global NPC
void ClearNPCGlobals( void ) 
{//racc - clear the current NPCGlobals.
	NPC = NULL;
	NPCInfo = NULL;
	client = NULL;
}

/* A vehicle can lose its last hostile rider between behavior updates. Check
 * the retained target on the intervening physics step as well: replaying the
 * previous command must not keep firing at an abandoned or friendly hull. */
static qboolean NPC_ClearInvalidVehicleEnemy( gentity_t *self, usercmd_t *command )
{
	int attackButtons = BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_FORCEGRIP |
		BUTTON_FORCE_LIGHTNING | BUTTON_FORCE_DRAIN | BUTTON_SABERTHROW | BUTTON_THERMALTHROW;
	if ( !self || !self->NPC || !self->client || !G_IsVehicleEntity(self->enemy) ||
		G_VehicleEnemyOccupant(self, self->enemy) )
	{
		return qfalse;
	}
	switch ( self->client->ps.fd.forcePowerSelected )
	{
	case FP_PUSH: case FP_PULL: case FP_TELEPATHY:
	case FP_GRIP: case FP_LIGHTNING: case FP_DRAIN:
		attackButtons |= BUTTON_FORCEPOWER;
		break;
	default:
		break; // Retain selected healing, protection and movement powers.
	}

	G_ClearEnemy( self );
	self->NPC->attackHoldTime = 0;
	self->NPC->last_ucmd.buttons &= ~attackButtons;
	self->client->pers.cmd.buttons &= ~attackButtons;
	if ( command ) command->buttons &= ~attackButtons;
	G_CancelAIWeaponCharge( self );
	G_AIOrdnanceCancel( self );
	return qtrue;
}

/* Movement contacts can destroy a prop whose targets remove or replace this
 * NPC. Keep the physics result from resuming the retired actor's AI epilogue. */
static qboolean NPC_ClientMoveAlive( gentity_t *self, usercmd_t *command )
{
	gclient_t *moveClient = self->client;
	gNPC_t *moveInfo = self->NPC;
	const int moveGeneration = self->s.userInt2;

	NPC_ClearInvalidVehicleEnemy( self, command );
	ClientThink( self->s.number, command );
	if ( !self->inuse || self->client != moveClient || self->NPC != moveInfo ||
		self->s.userInt2 != moveGeneration )
	{
		if ( NPC == self ) ClearNPCGlobals();
		return qfalse;
	}
	/* A synchronous target may have run a different actor's logic. */
	NPC = self;
	NPCInfo = moveInfo;
	client = moveClient;
	return qtrue;
}

//===============

extern	qboolean	showBBoxes;
vec3_t NPCDEBUG_RED = {1.0, 0.0, 0.0};
vec3_t NPCDEBUG_GREEN = {0.0, 1.0, 0.0};
vec3_t NPCDEBUG_BLUE = {0.0, 0.0, 1.0};
vec3_t NPCDEBUG_LIGHT_BLUE = {0.3f, 0.7f, 1.0};
extern void G_Cube( vec3_t mins, vec3_t maxs, vec3_t color, float alpha );
extern void G_Line( vec3_t start, vec3_t end, vec3_t color, float alpha );
//extern void G_Cylinder( vec3_t start, vec3_t end, float radius, vec3_t color );

//[CoOp]
/* Not Used by anything.
void NPC_ShowDebugInfo (void)
{
	if ( showBBoxes )
	{
		gentity_t	*found = NULL;
		vec3_t		mins, maxs;

		while( (found = G_Find( found, FOFS(classname), "NPC" ) ) != NULL )
		{
			if ( trap_InPVS( found->r.currentOrigin, g_entities[0].r.currentOrigin ) )
			{
				VectorAdd( found->r.currentOrigin, found->r.mins, mins );
				VectorAdd( found->r.currentOrigin, found->r.maxs, maxs );
				G_Cube( mins, maxs, NPCDEBUG_RED, 0.25 );
			}
		}
	}
}
*/



extern qboolean InPlayersPVS(vec3_t point);
//[/CoOp]

/* Autonomous skill weapons must not take over a script's facing, movement,
 * animation or explicit firing command. Recheck this on the 50 ms physics
 * continuation as well as the full behavior update. */
static qboolean NPC_OrdnanceBehaviorAllows( bState_t state )
{
	switch ( state )
	{
	case BS_CINEMATIC:
	case BS_WAIT:
	case BS_SLEEP:
	case BS_REMOVE:
	case BS_NOCLIP:
	case BS_JUMP:
	case BS_FLEE:
		return qfalse;
	default:
		return qtrue;
	}
}

static qboolean NPC_AutonomousOrdnanceAllowed( bState_t bState )
{
	if ( !NPC || !NPCInfo || !NPC->client || !NPC->inuse ||
		NPC->s.eType != ET_NPC || NPC->health <= 0 ||
		(NPC->client->skillLevel[SK_BACKPACKROCKET] < FORCE_LEVEL_1 &&
		 NPC->client->skillLevel[SK_THERMAL] < FORCE_LEVEL_1 &&
		 NPC->client->skillLevel[SK_TRIPMINE] < FORCE_LEVEL_1 &&
		 NPC->client->skillLevel[SK_DETPACK] < FORCE_LEVEL_1 &&
		 NPC->client->ps.weapon != WP_THERMAL &&
		 NPC->client->ps.weapon != WP_TRIP_MINE &&
		 NPC->client->ps.weapon != WP_DET_PACK) ||
		NPCInfo->controlledTime > level.time || NPCInfo->surrenderTime > level.time ||
		NPC->s.m_iVehicleNum || NPC->m_pVehicle || NPC->client->NPC_class == CLASS_VEHICLE ||
		(NPC->r.svFlags & SVF_ICARUS_FREEZE) ||
		(NPC->next_roff_time && NPC->next_roff_time >= level.time) ||
		(NPCInfo->scriptFlags & (SCF_DONT_FIRE | SCF_FIRE_WEAPON |
		 SCF_FIRE_WEAPON_NO_ANIM | SCF_IGNORE_ENEMIES | SCF_FORCED_MARCH |
		 SCF_LEAN_LEFT | SCF_LEAN_RIGHT | SCF_FACE_MOVE_DIR | SCF_SAFE_REMOVE)) ||
		!NPC_OrdnanceBehaviorAllows( bState ) ||
		!NPC_OrdnanceBehaviorAllows( G_CurrentBState( NPCInfo ) ) )
	{
		return qfalse;
	}

	if ( trap_ICARUS_TaskIDPending( NPC, TID_MOVE_NAV ) ||
		trap_ICARUS_TaskIDPending( NPC, TID_ANGLE_FACE ) ||
		trap_ICARUS_TaskIDPending( NPC, TID_ANIM_UPPER ) ||
		trap_ICARUS_TaskIDPending( NPC, TID_ANIM_LOWER ) ||
		trap_ICARUS_TaskIDPending( NPC, TID_ANIM_BOTH ) ||
		trap_ICARUS_TaskIDPending( NPC, TID_BSTATE ) ||
		trap_ICARUS_TaskIDPending( NPC, TID_SHOOT ) )
	{
		return qfalse;
	}

	/* Target validity belongs to the shared safety path: losing a target or
	 * observing its surrender must also cancel an equipped explosive charge. */
	return qtrue;
}

static qboolean NPC_ApplyCombatOrdnance( bState_t bState, qboolean refreshScriptFacing, qboolean *ownsCommand )
{
	gentity_t *self = NPC;
	gclient_t *savedClient;
	gNPC_t *savedInfo;
	int savedGeneration;
	qboolean allowed, owned;

	if ( !self || !self->inuse || !self->client || !self->NPC )
	{
		return qfalse;
	}
	savedClient = self->client;
	savedInfo = self->NPC;
	savedGeneration = self->s.userInt2;
	allowed = NPC_AutonomousOrdnanceAllowed( bState );
	if ( refreshScriptFacing && !allowed )
	{
		/* New authored facing takes priority over a cached combat heading. */
		NPC_UpdateAngles( qtrue, qtrue );
	}

	/* Authored control cancels only the reservation. Ordinary AI still runs
	 * the safety path after losing its enemy, so clearing fire cannot release
	 * an old equipped-explosive charge. Both paths retain committed cooldowns. */
	if ( allowed )
	{
		owned = G_AIOrdnanceUpdate( self, self->enemy, &ucmd );
	}
	else
	{
		G_AIOrdnanceCancel( self );
		owned = qfalse;
	}
	if ( !self->inuse || self->client != savedClient || self->NPC != savedInfo ||
		self->s.userInt2 != savedGeneration )
	{
		if ( NPC == self ) ClearNPCGlobals();
		return qfalse;
	}
	/* A synchronous launch-side callback may have selected another actor. */
	NPC = self;
	NPCInfo = savedInfo;
	client = savedClient;
	if ( ownsCommand ) *ownsCommand = owned;
	return qtrue;
}

void NPC_ApplyScriptFlags (void)
{//racc - apply the scriptflags assigned to this NPC
	if ( NPCInfo->scriptFlags & SCF_CROUCHED )
	{//racc - crouch flag
		if ( NPCInfo->charmedTime > level.time && (ucmd.forwardmove || ucmd.rightmove) )
		{//ugh, if charmed and moving, ignore the crouched command
		}
		else
		{
			ucmd.upmove = -127;
		}
	}

	if(NPCInfo->scriptFlags & SCF_RUNNING)
	{//racc - running flag
		ucmd.buttons &= ~BUTTON_WALKING;
	}
	else if(NPCInfo->scriptFlags & SCF_WALKING)
	{//racc - walk!
		if ( NPCInfo->charmedTime > level.time && (ucmd.forwardmove || ucmd.rightmove) )
		{//ugh, if charmed and moving, ignore the walking command
		}
		else
		{
			ucmd.buttons |= BUTTON_WALKING;
		}
	}
/*
	if(NPCInfo->scriptFlags & SCF_CAREFUL)
	{
		ucmd.buttons |= BUTTON_CAREFUL;
	}
*/
	if(NPCInfo->scriptFlags & SCF_LEAN_RIGHT)
	{
		ucmd.buttons |= BUTTON_USE;
		ucmd.rightmove = 127;
		ucmd.forwardmove = 0;
		ucmd.upmove = 0;
	}
	else if(NPCInfo->scriptFlags & SCF_LEAN_LEFT)
	{
		ucmd.buttons |= BUTTON_USE;
		ucmd.rightmove = -127;
		ucmd.forwardmove = 0;
		ucmd.upmove = 0;
	}

	if ( (NPCInfo->scriptFlags & SCF_ALT_FIRE) && (ucmd.buttons & BUTTON_ATTACK) )
	{//Use altfire instead
		ucmd.buttons |= BUTTON_ALT_ATTACK;
	}

	//[CoOp] SP Code
	// only removes NPC when it's safe too (Player is out of PVS)
	if( NPCInfo->scriptFlags & SCF_SAFE_REMOVE )
	{
		// take from BSRemove
		if(!InPlayersPVS( NPC->r.currentOrigin ))
		//if( !gi.inPVS( NPC->currentOrigin, g_entities[0].currentOrigin ) )//FIXME: use cg.vieworg?
		{//racc - we can be safely removed.
			G_UseTargets2( NPC, NPC, NPC->target3 );
			NPC->s.eFlags |= EF_NODRAW;
			//NPC->r.svFlags &= ~SVF_NPC; //RAFIXME - impliment this flag?
			NPC->s.eType = ET_INVISIBLE;
			NPC->r.contents = 0;
			NPC->health = 0;
			NPC->targetname = NULL;

			//Disappear in half a second
			NPC->think = G_FreeEntity;
			NPC->nextthink = level.time + FRAMETIME;
		}//FIXME: else allow for out of FOV???

	}
	//[/CoOp]
}

//extern void Q3_DebugPrint( int level, const char *format, ... );
void NPC_HandleAIFlags (void)
{
	//[CoOp] SP Code
	/* RAFIXME - impliment the flying stuff!
	// Update Guys With Jet Packs
	//----------------------------
	if (NPCInfo->scriptFlags & SCF_FLY_WITH_JET)
	{
		qboolean	ShouldFly  = !!(NPCInfo->aiFlags & NPCAI_FLY);
		qboolean	IsFlying   = !!(JET_Flying(NPC));
		qboolean	IsInTheAir = (NPC->client->ps.groundEntityNum==ENTITYNUM_NONE);

		if (IsFlying)
		{
			// Don't Stop Flying Until Near The Ground
			//-----------------------------------------
			if (IsInTheAir)
			{
				vec3_t	ground;
				trace_t	trace;
				VectorCopy(NPC->r.currentOrigin, ground);
				ground[2] -= 60.0f;
                trap_Trace(&trace, NPC->r.currentOrigin, 0, 0, ground, NPC->s.number, NPC->clipmask);

				IsInTheAir	= (!trace.allsolid && !trace.startsolid && trace.fraction>0.9f);
			}

			// If Flying, Remember The Last Time
			//-----------------------------------
			if (IsInTheAir)
			{
				NPC->lastInAirTime = level.time;
				ShouldFly = qtrue;
			}


			// Auto Turn Off Jet Pack After 1 Second On The Ground
			//-----------------------------------------------------
			else if (!ShouldFly && (level.time - NPC->lastInAirTime)>3000)
			{
				NPCInfo->aiFlags &= ~NPCAI_FLY;
			}
		}


		// If We Should Be Flying And Are Not, Start Er Up
		//-------------------------------------------------
		if (ShouldFly && !IsFlying)
		{
			JET_FlyStart(NPC);				// EVENTUALLY, Remove All Other Calls
		}

		// Otherwise, If Needed, Shut It Off
		//-----------------------------------
		else if (!ShouldFly && IsFlying)
		{
			JET_FlyStop(NPC);				// EVENTUALLY, Remove All Other Calls
		}
	}
	*/
	//[/CoOp]

	//FIXME: make these flags checks a function call like NPC_CheckAIFlagsAndTimers
	if ( NPCInfo->aiFlags & NPCAI_LOST )
	{//Print that you need help!
		//FIXME: shouldn't remove this just yet if cg_draw needs it
		NPCInfo->aiFlags &= ~NPCAI_LOST;
		
		/*
		if ( showWaypoints )
		{
			Q3_DebugPrint(WL_WARNING, "%s can't navigate to target %s (my wp: %d, goal wp: %d)\n", NPC->targetname, NPCInfo->goalEntity->targetname, NPC->waypoint, NPCInfo->goalEntity->waypoint );
		}
		*/

		if ( NPCInfo->goalEntity && NPCInfo->goalEntity == NPC->enemy )
		{//We can't nav to our enemy
			//Drop enemy and see if we should search for him
			NPC_LostEnemyDecideChase();
		}
	}

	//MRJ Request:
	/*
	if ( NPCInfo->aiFlags & NPCAI_GREET_ALLIES && !NPC->enemy )//what if "enemy" is the greetEnt?
	{//If no enemy, look for teammates to greet
		//FIXME: don't say hi to the same guy over and over again.
		if ( NPCInfo->greetingDebounceTime < level.time )
		{//Has been at least 2 seconds since we greeted last
			if ( !NPCInfo->greetEnt )
			{//Find a teammate whom I'm facing and who is facing me and within 128
				NPCInfo->greetEnt = NPC_PickAlly( qtrue, 128, qtrue, qtrue );
			}

			if ( NPCInfo->greetEnt && !Q_irand(0, 5) )
			{//Start greeting someone
				qboolean	greeted = qfalse;

				//TODO:  If have a greetscript, run that instead?

				//FIXME: make them greet back?
				if( !Q_irand( 0, 2 ) )
				{//Play gesture anim (press gesture button?)
					greeted = qtrue;
					NPC_SetAnim(NPC, SETANIM_TORSO, Q_irand( BOTH_GESTURE1, BOTH_GESTURE3 ), SETANIM_FLAG_NORMAL|SETANIM_FLAG_HOLD);
					//NOTE: play full-body gesture if not moving?
				}

				if( !Q_irand( 0, 2 ) )
				{//Play random voice greeting sound
					greeted = qtrue;
					//FIXME: need NPC sound sets

					//G_AddVoiceEvent( NPC, Q_irand(EV_GREET1, EV_GREET3), 2000 );
				}

				if( !Q_irand( 0, 1 ) )
				{//set looktarget to them for a second or two
					greeted = qtrue;
					NPC_TempLookTarget( NPC, NPCInfo->greetEnt->s.number, 1000, 3000 );
				}

				if ( greeted )
				{//Did at least one of the things above
					//Don't greet again for 2 - 4 seconds
					NPCInfo->greetingDebounceTime = level.time + Q_irand( 2000, 4000 );
					NPCInfo->greetEnt = NULL;
				}
			}
		}
	}
	*/
	//been told to play a victory sound after a delay
	if ( NPCInfo->greetingDebounceTime && NPCInfo->greetingDebounceTime < level.time )
	{
		G_AddVoiceEvent( NPC, Q_irand(EV_VICTORY1, EV_VICTORY3), Q_irand( 2000, 4000 ) );
		NPCInfo->greetingDebounceTime = 0;
	}

	if ( NPCInfo->ffireCount > 0 )
	{//racc - I'm guessing that this is to keep track of how often an ally has shot you for
		//friendly fire/turn on your ally reasons.  This reduces the ffireCount over time.
		if ( NPCInfo->ffireFadeDebounce < level.time )
		{
			NPCInfo->ffireCount--;
			//Com_Printf( "drop: %d < %d\n", NPCInfo->ffireCount, 3+((2-g_spskill.integer)*2) );
			NPCInfo->ffireFadeDebounce = level.time + 3000;
		}
	}
	//RAFIXME - Impliment the SP Nav code.
	if ( d_patched.integer )
	{//use patch-style navigation
		if ( NPCInfo->consecutiveBlockedMoves > 20 )
		{//been stuck for a while, try again?
			NPCInfo->consecutiveBlockedMoves = 0;
		}
	}
}


//[CoOp]
/* doesn't actually do anything.
void NPC_AvoidWallsAndCliffs (void)
{
	//...
}
*/
//[/CoOp]

void NPC_CheckAttackScript(void)
{//racc - trigger attack script if we're attacking.
	if(!(ucmd.buttons & BUTTON_ATTACK))
	{
		return;
	}

	G_ActivateBehavior(NPC, BSET_ATTACK);
}

float NPC_MaxDistSquaredForWeapon (void);
void NPC_CheckAttackHold(void)
{
	vec3_t		vec;

	// If they don't have an enemy they shouldn't hold their attack anim.
	if ( !NPC->enemy )
	{
		NPCInfo->attackHoldTime = 0;
		return;
	}

/*	if ( ( NPC->client->ps.weapon == WP_BORG_ASSIMILATOR ) || ( NPC->client->ps.weapon == WP_BORG_DRILL ) )
	{//FIXME: don't keep holding this if can't hit enemy?

		// If they don't have shields ( been disabled) they shouldn't hold their attack anim.
		if ( !(NPC->NPC->aiFlags & NPCAI_SHIELDS) )
		{
			NPCInfo->attackHoldTime = 0;
			return;
		}

		VectorSubtract(NPC->enemy->r.currentOrigin, NPC->r.currentOrigin, vec);
		if( VectorLengthSquared(vec) > NPC_MaxDistSquaredForWeapon() )
		{
			NPCInfo->attackHoldTime = 0;
			PM_SetTorsoAnimTimer(NPC, &NPC->client->ps.torsoAnimTimer, 0);
		}
		else if( NPCInfo->attackHoldTime && NPCInfo->attackHoldTime > level.time )
		{
			ucmd.buttons |= BUTTON_ATTACK;
		}
		else if ( ( NPCInfo->attackHold ) && ( ucmd.buttons & BUTTON_ATTACK ) )
		{
			NPCInfo->attackHoldTime = level.time + NPCInfo->attackHold;
			PM_SetTorsoAnimTimer(NPC, &NPC->client->ps.torsoAnimTimer, NPCInfo->attackHold);
		}
		else
		{
			NPCInfo->attackHoldTime = 0;
			PM_SetTorsoAnimTimer(NPC, &NPC->client->ps.torsoAnimTimer, 0);
		}
	}
	else*/
	{//everyone else...?  FIXME: need to tie this into AI somehow?
		VectorSubtract(NPC->enemy->r.currentOrigin, NPC->r.currentOrigin, vec);
		if( VectorLengthSquared(vec) > NPC_MaxDistSquaredForWeapon() )
		{
			NPCInfo->attackHoldTime = 0;
		}
		else if( NPCInfo->attackHoldTime && NPCInfo->attackHoldTime > level.time )
		{
			ucmd.buttons |= BUTTON_ATTACK;
		}
		else if ( ( NPCInfo->attackHold ) && ( ucmd.buttons & BUTTON_ATTACK ) )
		{
			NPCInfo->attackHoldTime = level.time + NPCInfo->attackHold;
		}
		else
		{
			NPCInfo->attackHoldTime = 0;
		}
	}
}

/*
void NPC_KeepCurrentFacing(void)

Fills in a default ucmd to keep current angles facing
*/
void NPC_KeepCurrentFacing(void)
{
	if(!ucmd.angles[YAW])
	{
		ucmd.angles[YAW] = ANGLE2SHORT( client->ps.viewangles[YAW] ) - client->ps.delta_angles[YAW];
	}

	if(!ucmd.angles[PITCH])
	{
		ucmd.angles[PITCH] = ANGLE2SHORT( client->ps.viewangles[PITCH] ) - client->ps.delta_angles[PITCH];
	}
}

/*
-------------------------
NPC_BehaviorSet_Charmed
-------------------------
*/

void NPC_BehaviorSet_Charmed( int bState )
{
	switch( bState )
	{
	case BS_FOLLOW_LEADER://# 40: Follow your leader and shoot any enemies you come across
		NPC_BSFollowLeader();
		break;
	case BS_REMOVE:
		NPC_BSRemove();
		break;
	case BS_SEARCH:			//# 43: Using current waypoint as a base, search the immediate branches of waypoints for enemies
		NPC_BSSearch();
		break;
	case BS_WANDER:			//# 46: Wander down random waypoint paths
		NPC_BSWander();
		break;
	case BS_FLEE:
		NPC_BSFlee();
		break;
	default:
	case BS_DEFAULT://whatever
		NPC_BSDefault();
		break;
	}
}
/*
-------------------------
NPC_BehaviorSet_Default
-------------------------
*/

void NPC_BehaviorSet_Default( int bState )
{
	switch( bState )
	{
	case BS_ADVANCE_FIGHT://head toward captureGoal, shoot anything that gets in the way
		NPC_BSAdvanceFight ();
		break;
	case BS_SLEEP://Follow a path, looking for enemies
		NPC_BSSleep ();
		break;
	case BS_FOLLOW_LEADER://# 40: Follow your leader and shoot any enemies you come across
		NPC_BSFollowLeader();
		break;
	case BS_JUMP:			//41: Face navgoal and jump to it.
		NPC_BSJump();
		break;
	case BS_REMOVE:
		NPC_BSRemove();
		break;
	case BS_SEARCH:			//# 43: Using current waypoint as a base, search the immediate branches of waypoints for enemies
		NPC_BSSearch();
		break;
	case BS_NOCLIP:
		NPC_BSNoClip();
		break;
	case BS_WANDER:			//# 46: Wander down random waypoint paths
		NPC_BSWander();
		break;
	case BS_FLEE:
		NPC_BSFlee();
		break;
	case BS_WAIT:
		NPC_BSWait();
		break;
	case BS_CINEMATIC:
		NPC_BSCinematic();
		break;
	default:
	case BS_DEFAULT://whatever
		NPC_BSDefault();
		break;
	}
	
}

/*
-------------------------
NPC_BehaviorSet_Interrogator
-------------------------
*/
void NPC_BehaviorSet_Interrogator( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSInterrogator_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}

void ImperialProbe_AttackDecision( void );
void ImperialProbe_Patrol( void );
void ImperialProbe_Wait(void);

/*
-------------------------
NPC_BehaviorSet_ImperialProbe
-------------------------
*/
void NPC_BehaviorSet_ImperialProbe( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSImperialProbe_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}


void NPC_BSSeeker_Default( void );

/*
-------------------------
NPC_BehaviorSet_Seeker
-------------------------
*/
void NPC_BehaviorSet_Seeker( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
	//[CoOp] SP Code
	default:
		NPC_BSSeeker_Default();
		break;
	/*
		NPC_BSSeeker_Default();
		break; 
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	*/
	//[/CoOp]
	}
}

void NPC_BSRemote_Default( void );

/*
-------------------------
NPC_BehaviorSet_Remote
-------------------------
*/
void NPC_BehaviorSet_Remote( int bState )
{
	//[CoOp] SP Code
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSRemote_Default();
		break; 
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
	//NPC_BSRemote_Default();
	//[/CoOp]
}

void NPC_BSSentry_Default( void );

/*
-------------------------
NPC_BehaviorSet_Sentry
-------------------------
*/
extern void NPC_NonSaber_GroupEnemyThink( int distributeThreshold );

void NPC_BehaviorSet_Sentry( int bState )
{
	// SP-inspired: conservative group enemy sharing for non-saber squad NPCs.
	NPC_NonSaber_GroupEnemyThink( 0 );

	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSSentry_Default();
		break; 
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}

/*
-------------------------
NPC_BehaviorSet_Grenadier
-------------------------
*/
void NPC_BehaviorSet_Grenadier( int bState )
{
	// SP-inspired: conservative group enemy sharing for non-saber squad NPCs.
	NPC_NonSaber_GroupEnemyThink( 0 );

	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSGrenadier_Default();
		break;

	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}


//[CoOp]  SP Code RAFIXME - impliment tuskens
/*
-------------------------
NPC_BehaviorSet_Tusken
-------------------------
*/
/*
void NPC_BehaviorSet_Tusken( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSTusken_Default();
		break;

	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}
*/
//[/CoOp]

/*
-------------------------
NPC_BehaviorSet_Sniper
-------------------------
*/
void NPC_BehaviorSet_Sniper( int bState )
{
	// SP-inspired: conservative group enemy sharing for non-saber squad NPCs.
	NPC_NonSaber_GroupEnemyThink( 0 );

	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSSniper_Default();
		break;

	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}
/*
-------------------------
NPC_BehaviorSet_Stormtrooper
-------------------------
*/

extern void NPC_HazardTrooper_PreThink( int bState );

void NPC_BehaviorSet_Stormtrooper( int bState )
{
	// SP-inspired: conservative group enemy sharing for non-saber squad NPCs.
	NPC_NonSaber_GroupEnemyThink( 0 );

	// SP Hazard Trooper uses a more elaborate troop/formation AI.
	// In MP we conservatively emulate one low-risk piece (extra squad spacing)
	// via NPC_HazardTrooper_PreThink, only for CLASS_HAZARD_TROOPER.
	if ( NPC && NPC->client && NPC->client->NPC_class == CLASS_HAZARD_TROOPER )
	{
		NPC_HazardTrooper_PreThink( bState );
	}


	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSST_Default();
		break;

	case BS_INVESTIGATE:
		NPC_BSST_Investigate();
		break;

	case BS_SLEEP:
		NPC_BSST_Sleep();
		break;

	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}





/*
-------------------------
NPC_BehaviorSet_Jedi
-------------------------
*/

void NPC_BehaviorSet_Jedi( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	//[CoOp]
	case BS_INVESTIGATE://WTF???!!
	//[/CoOp]
	case BS_DEFAULT:
		NPC_BSJedi_Default();
		break;

	case BS_FOLLOW_LEADER:
		NPC_BSJedi_FollowLeader();
		break;

	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}
/* Boba Fett behavior lives in NPC_AI_BobaFett.c. */

//[CoOp]  SP Code RAFIXME - impliment this function into the other files.
qboolean G_JediInNormalAI( gentity_t *ent )
{//NOTE: should match above func's switch!
	//check our bState
	bState_t bState = G_CurrentBState( ent->NPC );
	switch ( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_INVESTIGATE:
	case BS_DEFAULT:
	case BS_FOLLOW_LEADER:
		return qtrue;
		break;
	default:
		return qfalse;
		break;


	}
	return qfalse;
}
//[/CoOp]


/*
-------------------------
NPC_BehaviorSet_Droid
-------------------------
*/
void NPC_BehaviorSet_Droid( int bState )
{
	switch( bState )
	{
	case BS_DEFAULT:
	case BS_STAND_GUARD:
	case BS_PATROL:
		NPC_BSDroid_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}

/*
-------------------------
NPC_BehaviorSet_Mark1
-------------------------
*/
void NPC_BehaviorSet_Mark1( int bState )
{
	switch( bState )
	{
	case BS_DEFAULT:
	case BS_STAND_GUARD:
	case BS_PATROL:
		NPC_BSMark1_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}

/*
-------------------------
NPC_BehaviorSet_Mark2
-------------------------
*/
void NPC_BehaviorSet_Mark2( int bState )
{
	switch( bState )
	{
	case BS_DEFAULT:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
		NPC_BSMark2_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}

/*
-------------------------
NPC_BehaviorSet_ATST
-------------------------
*/
void NPC_BehaviorSet_ATST( int bState )
{
	switch( bState )
	{
	case BS_DEFAULT:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
		NPC_BSATST_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}

/*
-------------------------
NPC_BehaviorSet_MineMonster
-------------------------
*/
void NPC_BehaviorSet_MineMonster( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSMineMonster_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}

/*
-------------------------
NPC_BehaviorSet_Howler
-------------------------
*/
void NPC_BehaviorSet_Howler( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSHowler_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}

/*
-------------------------
NPC_BehaviorSet_Rancor
-------------------------
*/
void NPC_BehaviorSet_Rancor( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSRancor_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}


//[CoOp] SP Code
/*
-------------------------
NPC_BehaviorSet_Wampa
-------------------------
*/
void NPC_BehaviorSet_Wampa( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSWampa_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}


/*
-------------------------
NPC_BehaviorSet_SandCreature
-------------------------
*/
void NPC_BehaviorSet_SandCreature( int bState )
{
	switch( bState )
	{
	case BS_STAND_GUARD:
	case BS_PATROL:
	case BS_STAND_AND_SHOOT:
	case BS_HUNT_AND_KILL:
	case BS_DEFAULT:
		NPC_BSSandCreature_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}

/*
-------------------------
NPC_BehaviorSet_Droid
-------------------------
*/
// Added 01/21/03 by AReis.
void NPC_BehaviorSet_Animal( int bState )
{
	switch( bState )
	{
	case BS_DEFAULT:
	case BS_STAND_GUARD:
	case BS_PATROL:
		NPC_BSAnimal_Default();
		break;
	default:
		NPC_BehaviorSet_Default( bState );
		break;
	}
}
//[/CoOp]

/*
-------------------------
NPC_RunBehavior
-------------------------
*/
extern void NPC_BSEmplaced( void );
extern qboolean NPC_CheckSurrender( void );
extern void Boba_FlyStop( gentity_t *self );
extern qboolean RT_Flying( gentity_t *self );
//extern void NPC_BSRT_Default( void );
//[CoOp]
										  
extern void BubbleShield_Update(void);
extern void NPC_BSSD_Default( void );
extern void NPC_BSCivilian_Default( int bState );
//[/CoOp]
extern qboolean Jedi_CultistDestroyer( gentity_t *self );												 
void NPC_RunBehavior( int team, int bState )
{

	/* pet / owner validity */
	if ( NPC->originalactivator
		&& NPC->originalactivator->client )
	{
		if ( NPC->client->NPC_class == CLASS_SEEKER
			|| G_IsSquadTeamClass(NPC->client->NPC_class) )
		{
			if ( NPC->originalactivator->health <= 0 )
			{
				G_Damage( NPC, NPC, NPC, NULL, NULL, 999, 0, MOD_COLLISION );
				return;
			}
			else if ( NPC->originalactivator->client->sess.sessionTeam == TEAM_SPECTATOR )
			{
				G_Damage( NPC, NPC, NPC, NULL, NULL, 999, 0, MOD_COLLISION );
				return;
			}
			else if ( level.intermissionQueued || level.intermissiontime )
			{
				if ( level.intermissiontime )
				{
					G_FreeEntity( NPC );
				}
				else
				{
					G_Damage( NPC, NPC, NPC, NULL, NULL, 999, 0, MOD_COLLISION );
				}
				return;
			}
		}
	}
	
	if ( bState == BS_CINEMATIC )
	{
		NPC_BSCinematic();
	}
	//[CoOp] SP Code
	/* RAFIXME - impliment pilot AI
	else if ( (NPCInfo->scriptFlags&SCF_PILOT) && Pilot_MasterUpdate())
	{
		return;
	}
	*/
	else if ( NPC_JumpBackingUp() )
	{//racc - NPC is backing up for a large jump
		return;
	}
	else if ( !TIMER_Done(NPC, "DEMP2_StunTime"))
	{//we've been stunned by a demp2 shot.
		NPC_UpdateAngles(qtrue, qtrue);
		return;
	}
	//[/CoOp]
	else if ( NPC->client->ps.weapon == WP_EMPLACED_GUN )
	{
		NPC_BSEmplaced();
		//[CoOp] SP Code
		G_CheckCharmed( NPC );
		//NPC_CheckCharmed();
		//[CoOp]
		return;
	}
	//[CoOp] SP Code
	//from SP
	else if ( NPC->client->NPC_class == CLASS_HOWLER )
	{
		NPC_BehaviorSet_Howler( bState );
		return;
	}
	else if ( Jedi_CultistDestroyer( NPC ) )
	{
		NPC_BSJedi_Default();

	}
	else if ( NPC->client->NPC_class == CLASS_SABER_DROID )
	{//saber droid
		NPC_BSSD_Default();
	}
	//[/CoOp]
	else if ( G_IsSquadTeamClass(NPC->client->NPC_class) && !(NPCInfo->scriptFlags & SCF_FORCED_MARCH) )
	{
		G_CheckCharmed(NPC);
		if (NPCInfo->charmedTime > level.time)
		{
			NPC_BehaviorSet_Charmed(bState);
			return;
		}
		if (NPC->originalactivator && NPC->client->leader && bState == BS_HUNT_AND_KILL &&
			NPCInfo->behaviorState == BS_HUNT_AND_KILL &&
			!G_ValidEnemy(NPC, NPC->enemy))
		{
			G_ClearEnemy(NPC);
			NPCInfo->goalEntity = NPC->client->leader;
			NPCInfo->scriptFlags &= ~SCF_CHASE_ENEMIES;
			NPCInfo->tempBehavior = BS_DEFAULT;
			bState = NPCInfo->behaviorState = BS_FOLLOW_LEADER;
		}
		if (NPC->client->NPC_class == CLASS_SQUADTEAM_MELEE || NPC->client->ps.weapon == WP_SABER)
			NPC_BehaviorSet_Jedi(bState);
		else
			NPC_BehaviorSet_Stormtrooper(bState);
	}
	else if ( NPC->client->ps.weapon == WP_SABER )
	{//jedi
		NPC_BehaviorSet_Jedi( bState );

	}
	//[CoOp] SP Code
	else if ( NPC->client->NPC_class == CLASS_REBORN && NPC->client->ps.weapon == WP_MELEE )
	{//force-only reborn
		NPC_BehaviorSet_Jedi( bState );

	}
	else if ( NPC->client->NPC_class == CLASS_BOBAFETT )
	{
		NPC_BehaviorSet_BobaFett( bState );

	}
	// RAFIXME - impliment 
	else if ( NPC->client->NPC_class == CLASS_ROCKETTROOPER )
	{
		NPC_BehaviorSet_RocketTrooper( bState );

	}
	
	else if ( NPC->client->NPC_class == CLASS_RANCOR )
	{
		NPC_BehaviorSet_Rancor( bState );
	}
	else if ( NPC->client->NPC_class == CLASS_SAND_CREATURE )
	{
		NPC_BehaviorSet_SandCreature( bState );
	}
	//[/CoOp]
	else if ( NPC->client->NPC_class == CLASS_WAMPA )
	{//wampa
		//[CoOp] SP Code
		NPC_BehaviorSet_Wampa( bState );
		G_CheckCharmed( NPC );
		//NPC_BSWampa_Default();
		//[/CoOp]
	}
	//[CoOp] SP Code
	else if ( NPCInfo->scriptFlags & SCF_FORCED_MARCH )
	{//being forced to march
		NPC_BSDefault();
	}
	else if ( NPC->client->NPC_class == CLASS_ATST )
	{
		NPC_BehaviorSet_ATST(bState);
	}
	else if ( NPC->client->ps.weapon == WP_TUSKEN_RIFLE )
	{
		NPC_BehaviorSet_Tusken( bState );
		G_CheckCharmed( NPC );
		return;
	}
	else if ( NPC->client->ps.weapon == WP_TUSKEN_STAFF )
	{
		NPC_BehaviorSet_Tusken( bState );
		G_CheckCharmed( NPC );
		return;
	}
	else if ( NPC->client->ps.weapon == WP_NOGHRI_STICK )
	{
		NPC_BehaviorSet_Stormtrooper( bState );
		G_CheckCharmed( NPC );
	}
	else if ( NPC->client->NPC_class == CLASS_SEEKER )
			{
				NPC_BehaviorSet_Seeker(bState);
			}
	/* old code
	else if ( NPC->client->NPC_class == CLASS_RANCOR )
	{//rancor
		NPC_BehaviorSet_Rancor( bState );
	}
	else if ( NPC->client->NPC_class == CLASS_REMOTE )
	{
		NPC_BehaviorSet_Remote( bState );
	}
	else if ( NPC->client->NPC_class == CLASS_SEEKER )
	{
		NPC_BehaviorSet_Seeker( bState );
	}
	else if ( NPC->client->NPC_class == CLASS_BOBAFETT )
	{//bounty hunter
		if ( Boba_Flying( NPC ) )
		{
			NPC_BehaviorSet_Seeker(bState);
		}
		else
		{
			NPC_BehaviorSet_Jedi( bState );
		}
		dontSetAim = qtrue;
	}
	else if ( NPCInfo->scriptFlags & SCF_FORCED_MARCH )
	{//being forced to march
		NPC_BSDefault();
	}
	*/
	//[/CoOp]
	else
	{
		switch( team )
		{
		
	//	case NPCTEAM_SCAVENGERS:
	//	case NPCTEAM_IMPERIAL:
	//	case NPCTEAM_KLINGON:
	//	case NPCTEAM_HIROGEN:
	//	case NPCTEAM_MALON:
		// not sure if TEAM_ENEMY is appropriate here, I think I should be using NPC_class to check for behavior - dmv
		case NPCTEAM_ENEMY:
			// special cases for enemy droids
			switch( NPC->client->NPC_class)
			{
			case CLASS_PROBE:
				NPC_BehaviorSet_ImperialProbe(bState);
				return;
			case CLASS_REMOTE:
				NPC_BehaviorSet_Remote( bState );
				return;
			case CLASS_SENTRY:
				NPC_BehaviorSet_Sentry(bState);
				return;
			case CLASS_INTERROGATOR:
				NPC_BehaviorSet_Interrogator( bState );
				return;
			case CLASS_MINEMONSTER:
				NPC_BehaviorSet_MineMonster( bState );
				return;
			case CLASS_HOWLER:
				NPC_BehaviorSet_Howler( bState );
				return;
			//[CoOp] SP Code
			case CLASS_RANCOR:
				NPC_BehaviorSet_Rancor( bState );
				return;
			case CLASS_SAND_CREATURE:
				NPC_BehaviorSet_SandCreature( bState );
				return;
			//[/CoOp]
			case CLASS_MARK1:
				NPC_BehaviorSet_Mark1( bState );
				return;
			case CLASS_MARK2:
				NPC_BehaviorSet_Mark2( bState );
				return;
			case CLASS_GALAKMECH:
				NPC_BSGM_Default();
				return;
			default:
				break;
			}

			//[CoOp]
			if (NPC->client->NPC_class==CLASS_ASSASSIN_DROID)
			{
				BubbleShield_Update();
			}

			/* RAFIXME - impliment Hazard trooper
			if (NPC_IsTrooper(NPC))
			{
				NPC_BehaviorSet_Trooper( bState);
				return;
			}
			*/
			//[/CoOp]

			if ( NPC->enemy && NPC->s.weapon == WP_NONE && bState != BS_HUNT_AND_KILL && !trap_ICARUS_TaskIDPending( NPC, TID_MOVE_NAV ) )
			{//if in battle and have no weapon, run away, fixme: when in BS_HUNT_AND_KILL, they just stand there
				if ( bState != BS_FLEE )
				{
					NPC_StartFlee( NPC->enemy, NPC->enemy->r.currentOrigin, AEL_DANGER_GREAT, 5000, 10000 );
				}
				else
				{
					NPC_BSFlee();
				}
				return;
			}
			if ( NPC->client->ps.weapon == WP_SABER )
			{//special melee exception
				NPC_BehaviorSet_Default( bState );
				return;
			}
			if ( NPC->client->ps.weapon == WP_DISRUPTOR && (NPCInfo->scriptFlags & SCF_ALT_FIRE) )
			{//a sniper
				NPC_BehaviorSet_Sniper( bState );
				return;
			}
			//[CoOp]
			if ( NPC->client->ps.weapon == WP_THERMAL 
				|| NPC->client->ps.weapon == WP_MELEE )//FIXME: separate AI for melee fighters
			//if ( NPC->client->ps.weapon == WP_THERMAL || NPC->client->ps.weapon == WP_STUN_BATON )//FIXME: separate AI for melee fighters
			//[/CoOp]
			{//a grenadier
				NPC_BehaviorSet_Grenadier( bState );
				return;
			}
			if ( NPC_CheckSurrender() )
			{
				return;
			}
			NPC_BehaviorSet_Stormtrooper( bState );
			break;

		case NPCTEAM_NEUTRAL: 

			//[CoOp] SP Code
			// special cases for enemy droids
			if ( NPC->client->NPC_class == CLASS_PROTOCOL )
			{
				NPC_BehaviorSet_Default(bState);
			}
			else if ( NPC->client->NPC_class == CLASS_UGNAUGHT 
				|| NPC->client->NPC_class == CLASS_JAWA )
			{//others, too?
				NPC_BSCivilian_Default( bState );
				return;
			}
			// Add special vehicle behavior here.
			else if ( NPC->client->NPC_class == CLASS_VEHICLE )
			{
				Vehicle_t *pVehicle = NPC->m_pVehicle;
				if ( !pVehicle->m_pPilot && pVehicle->m_iBoarding==0 )
				{//racc - no pilot
					if (pVehicle->m_pVehicleInfo->type == VH_ANIMAL)
					{//animal vehicles act like animals while not being rode.
						NPC_BehaviorSet_Animal( bState );
					}

					// TODO: The only other case were we want a vehicle to do something specifically is
					// perhaps in multiplayer where we want the shuttle to be able to lift off when not
					// occupied and in a landing zone.
				}
			}

			/*
			// special cases for enemy droids
			if ( NPC->client->NPC_class == CLASS_PROTOCOL || NPC->client->NPC_class == CLASS_UGNAUGHT ||
				NPC->client->NPC_class == CLASS_JAWA)
			{
				NPC_BehaviorSet_Default(bState);
			}
			else if ( NPC->client->NPC_class == CLASS_VEHICLE )
			{
				// TODO: Add vehicle behaviors here.
				NPC_UpdateAngles( qtrue, qtrue );//just face our spawn angles for now
			}
			*/
			//[/CoOp]
			else
			{
				// Just one of the average droids
				NPC_BehaviorSet_Droid( bState );
			}
			break;

		default:
			{
				if ( NPCInfo->charmedTime > level.time )
				{
					NPC_BehaviorSet_Charmed( bState );
				}
				else
				{
					NPC_BehaviorSet_Default( bState );
				}

				//[CoOp] SP Code
				G_CheckCharmed( NPC );
				//NPC_CheckCharmed();
				//[/CoOp]

			}
			break;
		}
	}
}


//[CoOp] SP Code
static bState_t G_CurrentBState( gNPC_t *gNPC )
{
	if ( gNPC->tempBehavior != BS_DEFAULT )
	{//Overrides normal behavior until cleared
		return (gNPC->tempBehavior);
	}

	if( gNPC->behaviorState == BS_DEFAULT )
	{
		gNPC->behaviorState = gNPC->defaultBehavior;
	}

	return (gNPC->behaviorState);
}
//[/CoOp]


/*
===============
NPC_ExecuteBState

  MCG

NPC Behavior state thinking

===============
*/
void NPC_ExecuteBState ( gentity_t *self)//, int msec ) 
{
	bState_t	bState;
	usercmd_t ordinaryCommand;
	qboolean ordnanceAim;

	// Defensive programming: this function relies heavily on the NPC globals
	// (NPC/NPCInfo/client). In MP codebases it is possible for other paths to
	// call NPC_ExecuteBState without SetNPCGlobals having been run, or for an
	// entity to briefly exist without a client during spawn/teardown.
	// If we don't have the required state, bail safely.
	if ( !self || !self->inuse || !self->NPC || !self->client )
	{
		return;
	}

	// Make sure NPC globals match the entity we are about to run.
	SetNPCGlobals( self );
	if ( !NPC || !NPCInfo || !client )
	{
		return;
	}
	NPC_ClearInvalidVehicleEnemy( self, &ucmd );

	// NPCMod: avoid some duel oddities
	if ( self->enemy && self->enemy->client && ( self->enemy->client->ps.duelInProgress ) )
	{
		// Use 'self' here; relying on the global NPC pointer is unsafe if globals
		// ever get out of sync.
		G_ClearEnemy( self );
	}

	NPC_HandleAIFlags();

	//FIXME: these next three bits could be a function call, some sort of setup/cleanup func
	//Lookmode must be reset every think cycle
	if(NPC->delayScriptTime && NPC->delayScriptTime <= level.time)
	{
		G_ActivateBehavior( NPC, BSET_DELAYED);
		NPC->delayScriptTime = 0;
	}

	//Clear this and let bState set it itself, so it automatically handles changing bStates... but we need a set bState wrapper func
	NPCInfo->combatMove = qfalse;

	//[CoOp]
	//Falling to our death code.
	/*ok, removed the code.  Let's hope the true SP version turns up.
	if (NPCInfo->jumpState != JS_JUMPING &&
		NPCInfo->jumpState != JS_LANDING &&
		G_GroundDistance( NPC ) > 512 &&
		((NPC->client->ps.lastOnGround + 500) < level.time) &&
		!(NPC->noFallDamage) &&
		!(NPC->client->ps.eFlags2 & EF2_FLYING) &&
		NPC->client->ps.velocity[2] < -15.0f &&
		abs(NPC->client->ps.velocity[2]) > abs(NPC->client->ps.velocity[0]) &&
		!(NPC->client->ps.fallingToDeath) && 
		(!self->client->ps.fd.forceJumpZStart || (NPC->client->ps.origin[2] < self->client->ps.fd.forceJumpZStart)) && 
		(NPC->client->NPC_class != CLASS_BOBAFETT *//*&& NPC->client->NPC_class != CLASS_ROCKETTROOPER*//*))
	{
#ifdef _DEBUG
		//Com_Printf("Stupid...\n");
#endif
		//G_Damage(NPC,NPC,NPC,NPC->client->ps.velocity,NPC->client->ps.origin,Q3_INFINITE,0,MOD_FALLING);
		NPC_SetAnim(NPC, SETANIM_BOTH, BOTH_FALLDEATH1INAIR, SETANIM_FLAG_HOLD|SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_RESTART);
		G_EntitySound( NPC, CHAN_VOICE, G_SoundIndex("*falling1.wav") );
		NPCInfo->aiFlags |= NPCAI_DIE_ON_IMPACT;
		if (NPC->client->ps.otherKillerTime > level.time)
		{ //we're as good as dead, so if someone pushed us into this then remember them
			NPC->client->ps.otherKillerTime = level.time + 20000;
			NPC->client->ps.otherKillerDebounceTime = level.time + 10000;
		}
		NPC->client->ps.fallingToDeath = level.time;

		//rag on the way down, this flag will automatically be cleared for us on respawn
		NPC->client->ps.eFlags |= EF_RAG;
		return;
	}
	*/
	//[/CoOp]
																	 
	//[CoOp] SP code
	//Execute our bState
	bState = G_CurrentBState( NPCInfo );
	

	/* old MP code

	//Execute our bState
	if(NPCInfo->tempBehavior)
	{//Overrides normal behavior until cleared
		bState = NPCInfo->tempBehavior;
	}
	else
	{
		if(!NPCInfo->behaviorState)
			NPCInfo->behaviorState = NPCInfo->defaultBehavior;

		bState = NPCInfo->behaviorState;
	}
	*/
	//[/CoOp]
	//Pick the proper bstate for us and run it
	NPC_RunBehavior( self->client->playerTeam, bState );
	

//	if(bState != BS_POINT_COMBAT && NPCInfo->combatPoint != -1)
//	{
		//level.combatPoints[NPCInfo->combatPoint].occupied = qfalse;
		//NPCInfo->combatPoint = -1;
//	}

	//Here we need to see what the scripted stuff told us to do
//Only process snapshot if independant and in combat mode- this would pick enemies and go after needed items
//	ProcessSnapshot();

//Ignore my needs if I'm under script control- this would set needs for items
//	CheckSelf();

	//Back to normal?  All decisions made?
	
	//FIXME: don't walk off ledges unless we can get to our goal faster that way, or that's our goal's surface
	//NPCPredict();
	//Temporary Fix
	if (!NPC)
	{
		return;
	}
	if ( NPC->enemy )
	{
		if ( !NPC->enemy->inuse )
		{//just in case bState doesn't catch this
			G_ClearEnemy( NPC );
		}
	}

	if (NPC->client && NPC->client->ps.saberLockTime && NPC->client->ps.saberLockEnemy != ENTITYNUM_NONE )
	{//racc - force looking at our saberlock target
		NPC_SetLookTarget( NPC, NPC->client->ps.saberLockEnemy, level.time+1000 );
	}
	else if ( !NPC_CheckLookTarget( NPC ) )
	{
		if ( NPC->enemy )
		{
			NPC_SetLookTarget( NPC, NPC->enemy->s.number, 0 );
		}
	}

	if ( NPC->enemy )
	{
		if(NPC->enemy->flags & FL_DONT_SHOOT)
		{
			ucmd.buttons &= ~BUTTON_ATTACK;
			ucmd.buttons &= ~BUTTON_ALT_ATTACK;
		}
		//[CoOp] SP Code
		else if ( NPC->client->playerTeam != NPCTEAM_ENEMY //not an enemy
			&& (NPC->client->playerTeam != NPCTEAM_FREE 
			|| (NPC->client->NPC_class == CLASS_TUSKEN && Q_irand( 0, 4 )))//not a rampaging creature or I'm a tusken and I feel generous (temporarily)
			&& NPC->enemy->NPC 
			&& (NPC->enemy->NPC->surrenderTime > level.time || (NPC->enemy->NPC->scriptFlags&SCF_FORCED_MARCH)) )
		//else if ( NPC->client->playerTeam != NPCTEAM_ENEMY && NPC->enemy->NPC && (NPC->enemy->NPC->surrenderTime > level.time || (NPC->enemy->NPC->scriptFlags&SCF_FORCED_MARCH)) )
		//[/CoOp]
		{//don't shoot someone who's surrendering if you're a good guy
			ucmd.buttons &= ~BUTTON_ATTACK;
			ucmd.buttons &= ~BUTTON_ALT_ATTACK;
		}

		if(client->ps.weaponstate == WEAPON_IDLE)
		{//racc - override weapon state if we have an enemy
			client->ps.weaponstate = WEAPON_READY;
		}
	}
	else 
	{
		if(client->ps.weaponstate == WEAPON_READY)
		{//racc - set weapon to idle if we don't have an enemy.
			client->ps.weaponstate = WEAPON_IDLE;
		}
	}

	if(!(ucmd.buttons & BUTTON_ATTACK) && NPC->attackDebounceTime > level.time)
	{//We just shot but aren't still shooting, so hold the gun up for a while
		if(client->ps.weapon == WP_SABER )
		{//One-handed
			NPC_SetAnim(NPC, SETANIM_TORSO, TORSO_WEAPONREADY1, SETANIM_FLAG_NORMAL);
		}
		else if(client->ps.weapon == WP_BRYAR_PISTOL)
		{//Sniper pose
			NPC_SetAnim(NPC, SETANIM_TORSO, TORSO_WEAPONREADY3, SETANIM_FLAG_NORMAL);
		}
		/*//FIXME: What's the proper solution here?
		else
		{//heavy weapon
			NPC_SetAnim(NPC, SETANIM_TORSO, TORSO_WEAPONREADY3, SETANIM_FLAG_NORMAL);
		}
		*/
	}
	//[CoOp]
	/* not in SP code
	else if ( !NPC->enemy )//HACK!
	{
//		if(client->ps.weapon != WP_TRICORDER)
		{
			if( NPC->s.torsoAnim == TORSO_WEAPONREADY1 || NPC->s.torsoAnim == TORSO_WEAPONREADY3 )
			{//we look ready for action, using one of the first 2 weapon, let's rest our weapon on our shoulder
				NPC_SetAnim(NPC, SETANIM_TORSO, TORSO_WEAPONIDLE3, SETANIM_FLAG_NORMAL);
			}
		}
	}
	*/
	//[/CoOp]

	NPC_CheckAttackHold();
	NPC_ApplyScriptFlags();
	NPC_KeepCurrentFacing();
	/* Cache the ordinary behavior's movement/facing, not a ballistic aim
	 * reservation. The no-think physics phase reapplies the shared helper,
	 * which can then observe a new script command or a lost/replaced target. */
	ordinaryCommand = ucmd;
	if ( !NPC_ApplyCombatOrdnance( bState, qfalse, &ordnanceAim ) ) return;
	
	//[CoOp] SP Code
	//doesn't actually do anything.
	//cliff and wall avoidance
	//NPC_AvoidWallsAndCliffs();
	//[/CoOp]

	// run the bot through the server like it was a real client
//=== Save the ucmd for the second no-think Pmove ============================
	ucmd.serverTime = level.time - 50;
	ordinaryCommand.serverTime = ucmd.serverTime;
	memcpy( &NPCInfo->last_ucmd, &ordinaryCommand, sizeof( usercmd_t ) );
	if ( ordnanceAim || !NPCInfo->attackHoldTime )
	{
		NPCInfo->last_ucmd.buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);//so we don't fire twice in one think
	}
//============================================================================
	NPC_CheckAttackScript();

	if ( !NPC->next_roff_time || NPC->next_roff_time < level.time )
	{//If we were following a roff, we don't do normal pmoves.
		if ( !NPC_ClientMoveAlive(self, &ucmd) ) return;
	}
	else
	{
		NPC_ApplyRoff();
	}

	NPC_CheckInSolidFix();
	// end of thinking cleanup
	//Temporary Fix
	if (NPCInfo)
	{
		NPCInfo->touchedByPlayer = NULL;
	}
	//[CoOp] SP Code
	/* this feature isn't used anymore.  Maybe enable later?
	NPC_CheckPlayerAim();
	NPC_CheckAllClear();
	*/
	//[/CoOp]
	
	
	/*if( ucmd.forwardmove || ucmd.rightmove )
	{
		int	i, la = -1, ta = -1;

		for(i = 0; i < MAX_ANIMATIONS; i++)
		{
			if( NPC->client->ps.legsAnim == i )
			{
				la = i;
			}

			if( NPC->client->ps.torsoAnim == i )
			{
				ta = i;
			}
			
			if(la != -1 && ta != -1)
			{
				break;
			}
		}

		if(la != -1 && ta != -1)
		{//FIXME: should never play same frame twice or restart an anim before finishing it
			Com_Printf("LegsAnim: %s(%d) TorsoAnim: %s(%d)\n", animTable[la].name, NPC->renderInfo.legsFrame, animTable[ta].name, NPC->client->renderInfo.torsoFrame);
		}
	}*/
}


//[CoOp] SP Code
/* function not used anymore.
void NPC_CheckInSolid(void)
{//RACC - checks to make sure that the NPC doesn't get stuck in an solid.
	//If it does, the game moves it to the last known safe area.
	trace_t	trace;
	vec3_t	point;
	VectorCopy(NPC->r.currentOrigin, point);
	point[2] -= 0.25;

	trap_Trace(&trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, point, NPC->s.number, NPC->clipmask);
	if(!trace.startsolid && !trace.allsolid)
	{
		VectorCopy(NPC->r.currentOrigin, NPCInfo->lastClearOrigin);
	}
	else
	{
		if(VectorLengthSquared(NPCInfo->lastClearOrigin))
		{
//			Com_Printf("%s stuck in solid at %s: fixing...\n", NPC->script_targetname, vtos(NPC->r.currentOrigin));
			G_SetOrigin(NPC, NPCInfo->lastClearOrigin);
			trap_LinkEntity(NPC);
		}
	}
}
*/


/* Not in SP Code.
void G_DroidSounds( gentity_t *self )
{//have the droids make some random beeps and noises.
	if ( self->client )
	{//make the noises
		if ( TIMER_Done( self, "patrolNoise" ) && !Q_irand( 0, 20 ) )
		{
			switch( self->client->NPC_class )
			{
			case CLASS_R2D2:				// droid
				G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/r2d2/misc/r2d2talk0%d.wav",Q_irand(1, 3)) );
				break;
			case CLASS_R5D2:				// droid
				G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/r5d2/misc/r5talk%d.wav",Q_irand(1, 4)) );
				break;
			case CLASS_PROBE:				// droid
				G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/probe/misc/probetalk%d.wav",Q_irand(1, 3)) );
				break;
			case CLASS_MOUSE:				// droid
				G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/mouse/misc/mousego%d.wav",Q_irand(1, 3)) );
				break;
			case CLASS_GONK:				// droid
				G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/gonk/misc/gonktalk%d.wav",Q_irand(1, 2)) );
				break;
			}
			TIMER_Set( self, "patrolNoise", Q_irand( 2000, 4000 ) );
		}
	}
}
*/
//[/CoOp]



/*
===================
NPC_CheckInSolidFix

SP has support for tracking a "last clear" position for NPCs.
In MP, NPCs can occasionally end up embedded in solid after teleports, movers, or spawn overlaps.
This is a conservative fix: only runs when we have a valid lastClearOrigin AND the NPC is not currently on a ROFF.
===================
*/
static qboolean NPC_OBPIsIdleSchedulingCandidate(void)
{
	bState_t state;

	if (!NPC || !NPCInfo || !NPC->client || NPC->enemy || NPCInfo->goalEntity ||
		NPCInfo->tempGoal || NPCInfo->eventualGoal || NPCInfo->captureGoal ||
		(NPCInfo->scriptFlags & (SCF_FIRE_WEAPON | SCF_FORCED_MARCH | SCF_CHASE_ENEMIES)))
	{
		return qfalse;
	}

	state = G_CurrentBState(NPCInfo);
	return (state == BS_DEFAULT || state == BS_SLEEP || state == BS_WAIT ||
		state == BS_STAND_GUARD || state == BS_PATROL) ? qtrue : qfalse;
}

static int NPC_OBPNextBehaviorInterval(qboolean *idleSchedule)
{
	int interval = FRAMETIME;
	*idleSchedule = qfalse;

	if (NPC && NPC->s.weapon == WP_SABER && g_spskill.integer >= 2 &&
		NPCInfo && NPCInfo->rank > RANK_LT_JG)
	{
		return FRAMETIME / 2;
	}

	if (NPC_OBPIsIdleSchedulingCandidate())
	{
		interval = g_aiNpcIdleThinkMsec.integer;
		if (interval < FRAMETIME)
		{
			interval = FRAMETIME;
		}
		else if (interval > 1000)
		{
			interval = 1000;
		}
		*idleSchedule = qtrue;
	}

	return interval;
}

static void NPC_CheckInSolidFix( void )
{
	trace_t	trace;
	vec3_t	point;
	int entityNum;
	int interval;

	if ( !NPC || !NPCInfo || !NPC->client )
	{
		return;
	}

	entityNum = NPC->s.number;
	if (entityNum < 0 || entityNum >= MAX_GENTITIES)
	{
		return;
	}

	/* Don't fight scripted ROFF movement. */
	if (NPC->next_roff_time && NPC->next_roff_time >= level.time)
	{
		return;
	}

	interval = g_aiNpcSolidCheckMsec.integer;
	if (interval < 0)
	{
		interval = 0;
	}
	else if (interval > 2000)
	{
		interval = 2000;
	}

	if (interval > 0 && obp_npcSolidOriginInitialized[entityNum] &&
		level.time < obp_npcNextSolidCheck[entityNum])
	{
		vec3_t moved;
		VectorSubtract(NPC->r.currentOrigin, obp_npcSolidOrigin[entityNum], moved);
		if (VectorLengthSquared(moved) < 96.0f * 96.0f)
		{
			obp_aiNpcSolidSkips++;
			return;
		}
	}

	obp_aiNpcSolidChecks++;
	obp_npcSolidOriginInitialized[entityNum] = qtrue;
	VectorCopy(NPC->r.currentOrigin, obp_npcSolidOrigin[entityNum]);
	obp_npcNextSolidCheck[entityNum] = level.time + interval;

	VectorCopy( NPC->r.currentOrigin, point );
	point[2] -= 0.25f;

	trap_Trace( &trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, point, NPC->s.number, NPC->clipmask );

	if ( !trace.startsolid && !trace.allsolid )
	{
		VectorCopy( NPC->r.currentOrigin, NPCInfo->lastClearOrigin );
		return;
	}

	/* Stuck in solid: revert to last known clear origin */
	if ( VectorLengthSquared( NPCInfo->lastClearOrigin ) )
	{
		G_SetOrigin( NPC, NPCInfo->lastClearOrigin );
		trap_LinkEntity( NPC );
		obp_aiNpcSolidRecoveries++;
	}
}

/*
===============
NPC_Think

Main NPC AI - called once per frame
===============
*/
#if	AI_TIMERS
extern int AITime;
#endif//	AI_TIMERS
void NPC_Think ( gentity_t *self)//, int msec ) 
{

	if ( !self || !self->NPC || !self->client )
	{
		return;
	}

	obp_aiNpcThinkCalls++;




	
	vec3_t	oldMoveDir;
	//[CoOp]
	//NUAM?
	//int i = 0;
				   

	//SP Code
	//gentity_t *player;

	self->nextthink = level.time + FRAMETIME/2;
	//self->nextthink = level.time + FRAMETIME;
	//[/CoOp]
	//RACC - set up the NPC global
	SetNPCGlobals( self );
	if ( Q3_RemoteNPCThink( self ) )
	{
		G_AIOrdnanceCancel( self );
		return;
	}

	/* Entity slots are reusable. Clear V28 per-NPC scheduling state whenever
	 * the NPCInfo allocation occupying a slot changes. */
	if (self->s.number >= 0 && self->s.number < MAX_GENTITIES &&
		obp_npcTrackedInfo[self->s.number] != self->NPC)
	{
		obp_npcTrackedInfo[self->s.number] = self->NPC;
		obp_npcScheduleInitialized[self->s.number] = qfalse;
		obp_npcNextSolidCheck[self->s.number] = 0;
		obp_npcSolidOriginInitialized[self->s.number] = qfalse;
		VectorClear(obp_npcSolidOrigin[self->s.number]);
	}

	memset( &ucmd, 0, sizeof( ucmd ) );
	NPC_ClearInvalidVehicleEnemy( self, &ucmd );

	VectorCopy( self->client->ps.moveDir, oldMoveDir );
	//[CoOp] SP Code
	if (self->s.NPC_class != CLASS_VEHICLE)
	{ //YOU ARE BREAKING MY PREDICTION. Bad clear.
		VectorClear( self->client->ps.moveDir );
	}
	//RAFIXME - impliment this?
	//VectorClear( self->client->ps.moveDir );
	//[/CoOp]

	//[CoOp] SP Code
	if ( debugNPCFreeze.integer || (NPC->r.svFlags&SVF_ICARUS_FREEZE) ) 
	{//our AI is frozen.
		G_AIOrdnanceCancel( self );
		NPC_UpdateAngles( qtrue, qtrue );
		if ( !NPC_ClientMoveAlive(self, &ucmd) ) return;
		VectorCopy(self->s.origin, self->s.origin2 );
		return;
	}
	//[/CoOp]

	if(!self || !self->NPC || !self->client)
	{
		return;
	}

	// dead NPCs have a special think, don't run scripts (for now)
	//FIXME: this breaks deathscripts
	if ( self->health <= 0 ) 
	{
		G_AIOrdnanceCancel( self );
		DeadThink();
		/* G_RunThink maintains ICARUS for every in-use entity after the think
		 * callback returns, including dead NPCs. */
		//[CoOp]
		//not in SP code.  Why is MP doing that?
		//VectorCopy(self->r.currentOrigin, self->client->ps.origin);
		//[/CoOp]
		return;
	}

	//[CoOp] SP code.
	//done above in SP code
	/*
	// see if NPC ai is frozen
	if ( debugNPCFreeze.value || (NPC->r.svFlags&SVF_ICARUS_FREEZE) ) 
	{
		NPC_UpdateAngles( qtrue, qtrue );
		ClientThink(self->s.number, &ucmd);
		//VectorCopy(self->s.origin, self->s.origin2 );
		VectorCopy(self->r.currentOrigin, self->client->ps.origin);
		return;
	}

	self->nextthink = level.time + FRAMETIME/2;
	*/

	// TODO! Tauntaun's (and other creature vehicles?) think, we'll need to make an exception here to allow that.

	if ( self->client 
		&& self->client->NPC_class == CLASS_VEHICLE
		&& self->NPC_type
		&& ( !self->m_pVehicle->m_pVehicleInfo->Inhabited( self->m_pVehicle ) ) )
	{//empty swoop logic
		if ( self->s.owner != ENTITYNUM_NONE )
		{//still have attached owner, check and see if can forget him (so he can use me later)
			vec3_t dir2owner;
			gentity_t *oldOwner = &g_entities[self->s.owner];

			VectorSubtract( g_entities[self->s.owner].r.currentOrigin, self->r.currentOrigin, dir2owner );

			self->s.owner = ENTITYNUM_NONE;//clear here for that SpotWouldTelefrag check...?

			if ( VectorLengthSquared( dir2owner ) > 128*128
				|| !(self->clipmask & oldOwner->clipmask) 
				|| (DotProduct( self->client->ps.velocity, oldOwner->client->ps.velocity ) < -200.0f &&!G_BoundsOverlap( self->r.absmin, self->r.absmin, oldOwner->r.absmin, oldOwner->r.absmax )) )
			{//all clear, become solid to our owner now
				trap_LinkEntity( self );
			}
			else
			{//blocked, retain owner
				self->s.owner = oldOwner->s.number;
			}
		}
	}
	/* RAFIXME - impliment controlable viewEntities?
	if ( player->client->ps.viewEntity == self->s.number )
	{//being controlled by player
		if ( self->client )
		{//make the noises
			if ( TIMER_Done( self, "patrolNoise" ) && !Q_irand( 0, 20 ) )
			{
				switch( self->client->NPC_class )
				{
				case CLASS_R2D2:				// droid
					G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/r2d2/misc/r2d2talk0%d.wav",Q_irand(1, 3)) );
					break;
				case CLASS_R5D2:				// droid
					G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/r5d2/misc/r5talk%d.wav",Q_irand(1, 4)) );
					break;
				case CLASS_PROBE:				// droid
					G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/probe/misc/probetalk%d.wav",Q_irand(1, 3)) );
					break;
				case CLASS_MOUSE:				// droid
					G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/mouse/misc/mousego%d.wav",Q_irand(1, 3)) );
					break;
				case CLASS_GONK:				// droid
					G_SoundOnEnt(self, CHAN_AUTO, va("sound/chars/gonk/misc/gonktalk%d.wav",Q_irand(1, 2)) );
					break;
				}
				TIMER_Set( self, "patrolNoise", Q_irand( 2000, 4000 ) );
			}
		}
		//FIXME: might want to at least make sounds or something?
		//NPC_UpdateAngles(qtrue, qtrue);
		//Which ucmd should we send?  Does it matter, since it gets overridden anyway?
		NPCInfo->last_ucmd.serverTime = level.time - 50;
		ClientThink( NPC->s.number, &ucmd );
		VectorCopy(self->s.origin, self->s.origin2 );
		return;
	}
	*/

	if ( NPCInfo->nextBStateThink <= level.time )
	{
		qboolean idleSchedule;
		int behaviorInterval;
		int entityNum;
#if	AI_TIMERS
		int	startTime = GetTime(0);
#endif//	AI_TIMERS
		if ( NPC->s.eType != ET_NPC )
		{//Something drastic happened in our script
			return;
		}

		entityNum = NPC->s.number;
		behaviorInterval = NPC_OBPNextBehaviorInterval(&idleSchedule);
		NPCInfo->nextBStateThink = level.time + behaviorInterval;

		/* Phase-shift subsequent normal/idle behavior updates over the two 50 ms
		 * NPC physics phases. The first update remains immediate, while sustained
		 * synchronized spikes are reduced without changing combat cadence. */
		if (entityNum >= 0 && entityNum < MAX_GENTITIES &&
			!obp_npcScheduleInitialized[entityNum])
		{
			obp_npcScheduleInitialized[entityNum] = qtrue;
			if ((entityNum & 1) && behaviorInterval >= FRAMETIME)
			{
				NPCInfo->nextBStateThink += FRAMETIME / 2;
				obp_aiNpcScheduleStaggers++;
			}
		}

		if (obp_npcStatsFrameTime != level.time)
		{
			obp_npcStatsFrameTime = level.time;
			obp_npcBStateCallsThisFrame = 0;
		}
		obp_npcBStateCallsThisFrame++;
		if (obp_npcBStateCallsThisFrame > obp_aiNpcBStatePeakPerFrame)
		{
			obp_aiNpcBStatePeakPerFrame = obp_npcBStateCallsThisFrame;
		}

		// nextBStateThink is set before this so scripts can still override it.
		obp_aiNpcBStateCalls++;
		if (idleSchedule)
		{
			obp_aiNpcIdleBStateCalls++;
		}
		else
		{
			obp_aiNpcCombatBStateCalls++;
		}
		NPC_ExecuteBState( self );

#if	AI_TIMERS
		int addTime = GetTime( startTime );
		if ( addTime > 50 )
		{
			gi.Printf( S_COLOR_RED"ERROR: NPC number %d, %s %s at %s, weaponnum: %d, using %d of AI time!!!\n", NPC->s.number, NPC->NPC_type, NPC->targetname, vtos(NPC->currentOrigin), NPC->s.weapon, addTime );
		}
		AITime += addTime;
#endif//	AI_TIMERS
	}
	else
	{
		if ( NPC->client 
			&& NPC->client->NPC_class == CLASS_ROCKETTROOPER
			&& NPC->client->ps.fd.forceGripBeingGripped > level.time  //SP version - && (NPC->client->ps.eFlags&EF_FORCE_GRIPPED)
			&& NPC->client->ps.eFlags2&EF2_FLYING	//SP version - && NPC->client->moveType == MT_FLYSWIM
			&& NPC->client->ps.groundEntityNum == ENTITYNUM_NONE )
		{//reduce velocity
			VectorScale( NPC->client->ps.velocity, 0.75f, NPC->client->ps.velocity );
		}
		VectorCopy( oldMoveDir, self->client->ps.moveDir );
		//or use client->pers.lastCommand?
		NPCInfo->last_ucmd.serverTime = level.time - 50;
		if ( !NPC->next_roff_time || NPC->next_roff_time < level.time )
		{//If we were following a roff, we don't do normal pmoves.
			//FIXME: firing angles (no aim offset) or regular angles?
			NPC_UpdateAngles(qtrue, qtrue);
			memcpy( &ucmd, &NPCInfo->last_ucmd, sizeof( usercmd_t ) );
			if ( !NPC_ApplyCombatOrdnance( G_CurrentBState( NPCInfo ), qtrue, NULL ) ) return;
			if ( !NPC_ClientMoveAlive(self, &ucmd) ) return;
		}
		else
		{
			if ( !NPC_ApplyCombatOrdnance( G_CurrentBState( NPCInfo ), qfalse, NULL ) ) return;
			NPC_ApplyRoff();
		}
		VectorCopy(self->s.origin, self->s.origin2 );
	}
	/* G_RunThink performs the required every-frame ICARUS update.  Calling it
	 * here as well doubled script/task-manager work for every active NPC think. */
	/* equivilent SP code.
	if( self->m_iIcarusID != IIcarusInterface::ICARUS_INVALID && !stop_icarus )
	{
		IIcarusInterface::GetIcarus()->Update( self->m_iIcarusID );
	}
	*/

	/* old MP code.  We might need some of this stuff.
	while (i < MAX_CLIENTS)
	{
		player = &g_entities[i];

		if (player->inuse && player->client && player->client->sess.sessionTeam != TEAM_SPECTATOR &&
			!(player->client->ps.pm_flags & PMF_FOLLOW))
		{
			//if ( player->client->ps.viewEntity == self->s.number )
			if (0) //rwwFIXMEFIXME: Allow controlling ents
			{//being controlled by player
				G_DroidSounds( self );
				//FIXME: might want to at least make sounds or something?
				//NPC_UpdateAngles(qtrue, qtrue);
				//Which ucmd should we send?  Does it matter, since it gets overridden anyway?
				NPCInfo->last_ucmd.serverTime = level.time - 50;
				ClientThink( NPC->s.number, &ucmd );
				//VectorCopy(self->s.origin, self->s.origin2 );
				VectorCopy(self->r.currentOrigin, self->client->ps.origin);
				return;
			}
		}
		i++;
	}

	if ( self->client->NPC_class == CLASS_VEHICLE)
	{
		if (self->client->ps.m_iVehicleNum)
		{//we don't think on our own
			//well, run scripts, though...
			trap_ICARUS_MaintainTaskManager(self->s.number);
			return;
		}
		else
		{
			VectorClear(self->client->ps.moveDir);
			self->client->pers.cmd.forwardmove = 0;
			self->client->pers.cmd.rightmove = 0;
			self->client->pers.cmd.upmove = 0;
			self->client->pers.cmd.buttons = 0;
			memcpy(&self->m_pVehicle->m_ucmd, &self->client->pers.cmd, sizeof(usercmd_t));
		}
	}
	else if ( NPC->s.m_iVehicleNum )
	{//droid in a vehicle?
		G_DroidSounds( self );
	}

	if ( NPCInfo->nextBStateThink <= level.time
		&& ( !NPC->s.m_iVehicleNum || NPC_IsVehiclePilot(NPC) ) )//NPCs in vehicles think only if they are the pilot
	{
#if	AI_TIMERS
		int	startTime = GetTime(0);
#endif//	AI_TIMERS
		if ( NPC->s.eType != ET_NPC )
		{//Something drastic happened in our script
			return;
		}

		if ( NPC->s.weapon == WP_SABER && g_spskill.integer >= 2 && NPCInfo->rank > RANK_LT_JG )
		{//Jedi think faster on hard difficulty, except low-rank (reborn)
			NPCInfo->nextBStateThink = level.time + FRAMETIME/2;
		}
		else
		{//Maybe even 200 ms?
			NPCInfo->nextBStateThink = level.time + FRAMETIME;
		}

		//nextthink is set before this so something in here can override it
		if (self->s.NPC_class != CLASS_VEHICLE ||
			!self->m_pVehicle)
		{ //ok, let's not do this at all for vehicles.
			NPC_ExecuteBState( self );
		}

#if	AI_TIMERS
		int addTime = GetTime( startTime );
		if ( addTime > 50 )
		{
			Com_Printf( S_COLOR_RED"ERROR: NPC number %d, %s %s at %s, weaponnum: %d, using %d of AI time!!!\n", NPC->s.number, NPC->NPC_type, NPC->targetname, vtos(NPC->r.currentOrigin), NPC->s.weapon, addTime );
		}
		AITime += addTime;
#endif//	AI_TIMERS
	}
	else
	{
		VectorCopy( oldMoveDir, self->client->ps.moveDir );
		//or use client->pers.lastCommand?
		NPCInfo->last_ucmd.serverTime = level.time - 50;
		if ( !NPC->next_roff_time || NPC->next_roff_time < level.time )
		{//If we were following a roff, we don't do normal pmoves.
			//FIXME: firing angles (no aim offset) or regular angles?
			NPC_UpdateAngles(qtrue, qtrue);
			memcpy( &ucmd, &NPCInfo->last_ucmd, sizeof( usercmd_t ) );
			ClientThink(NPC->s.number, &ucmd);
		}
		else
		{
			NPC_ApplyRoff();
		}
		//		NPC_CheckInSolidFix();
VectorCopy(self->s.origin, self->s.origin2 );
	}
	//must update icarus *every* frame because of certain animation completions in the pmove stuff that can leave a 50ms gap between ICARUS animation commands
	trap_ICARUS_MaintainTaskManager(self->s.number);
	VectorCopy(self->r.currentOrigin, self->client->ps.origin);
	*/
	//[/CoOp]
}


//[CoOp] SP Code
//all this stuff is implimented in g_main.c
/*
void NPC_InitAI ( void ) 
{
	*//*
	trap_Cvar_Register(&g_saberRealisticCombat, "g_saberRealisticCombat", "0", CVAR_CHEAT);

	trap_Cvar_Register(&debugNoRoam, "d_noroam", "0", CVAR_CHEAT);
	trap_Cvar_Register(&debugNPCAimingBeam, "d_npcaiming", "0", CVAR_CHEAT);
	trap_Cvar_Register(&debugBreak, "d_break", "0", CVAR_CHEAT);
	trap_Cvar_Register(&debugNPCAI, "d_npcai", "0", CVAR_CHEAT);
	trap_Cvar_Register(&debugNPCFreeze, "d_npcfreeze", "0", CVAR_CHEAT);
	trap_Cvar_Register(&d_JediAI, "d_JediAI", "0", CVAR_CHEAT);
	trap_Cvar_Register(&d_noGroupAI, "d_noGroupAI", "0", CVAR_CHEAT);
	trap_Cvar_Register(&d_asynchronousGroupAI, "d_asynchronousGroupAI", "0", CVAR_CHEAT);
	
	//0 = never (BORING)
	//1 = kyle only
	//2 = kyle and last enemy jedi
	//3 = kyle and any enemy jedi
	//4 = kyle and last enemy in a group
	//5 = kyle and any enemy
	//6 = also when kyle takes pain or enemy jedi dodges player saber swing or does an acrobatic evasion

	trap_Cvar_Register(&d_slowmodeath, "d_slowmodeath", "0", CVAR_CHEAT);

	trap_Cvar_Register(&d_saberCombat, "d_saberCombat", "0", CVAR_CHEAT);

	trap_Cvar_Register(&g_spskill, "g_npcspskill", "0", CVAR_ARCHIVE | CVAR_USERINFO);
	*//*
}
*/
//[/CoOp]

/*
==================================
void NPC_InitAnimTable( void )

  Need to initialize this table.
  If someone tried to play an anim
  before table is filled in with
  values, causes tasks that wait for
  anim completion to never finish.
  (frameLerp of 0 * numFrames of 0 = 0)
==================================
*/
/*
void NPC_InitAnimTable( void )
{//racc - MP uses a different, probably better method for the animation table data.
	int i;

	for ( i = 0; i < MAX_ANIM_FILES; i++ )
	{
		for ( int j = 0; j < MAX_ANIMATIONS; j++ )
		{
			level.knownAnimFileSets[i].animations[j].firstFrame = 0;
			level.knownAnimFileSets[i].animations[j].frameLerp = 100;
			level.knownAnimFileSets[i].animations[j].initialLerp = 100;
			level.knownAnimFileSets[i].animations[j].numFrames = 0;
		}
	}
}
*/

void NPC_InitGame( void ) 
{
//	globals.NPCs = (gNPC_t *) gi.TagMalloc(game.maxclients * sizeof(game.bots[0]), TAG_GAME);

//RAFIXME - impliment this cvar?
//	trap_Cvar_Register(&debugNPCName, "d_npc", "0", CVAR_CHEAT);

	NPC_LoadParms();
	//[CoOp] SP Code
	//this function's code is done in g_mainc.c in MP
	//NPC_InitAI();
	//[/CoOp]
//	NPC_InitAnimTable();
	/*
	ResetTeamCounters();
	for ( int team = NPCTEAM_FREE; team < NPCTEAM_NUM_TEAMS; team++ )
	{
		teamLastEnemyTime[team] = -10000;
	}
	*/
}

void NPC_SetAnim(gentity_t *ent, int setAnimParts, int anim, int setAnimFlags)
{	// Wrapper to unify NPC animation setting with player code.
	// Uses the shared G_SetAnim path so blend times are respected consistently.
	G_SetAnim(ent, NULL, setAnimParts, anim, setAnimFlags, 100);
}

//[/SPPortComplete]

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_NPC
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_NPC
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
