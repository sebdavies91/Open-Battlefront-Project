// leave this line at the top of all AI_xxxx.cpp files for PCH reasons...
#include "g_headers.h"

	    
#include "b_local.h"

extern void G_GetBoltPosition( gentity_t *self, int boltIndex, vec3_t pos, int modelIndex );
extern void G_UcmdMoveForDir(gentity_t *self, usercmd_t *cmd, vec3_t dir);

// These define the working combat range for these suckers
#define MIN_DISTANCE		128
#define MIN_DISTANCE_SQR	( MIN_DISTANCE * MIN_DISTANCE )

#define MAX_DISTANCE		1024
#define MAX_DISTANCE_SQR	( MAX_DISTANCE * MAX_DISTANCE )

#define SPF_RANCOR_MUTANT 1
#define SPF_RANCOR_FASTKILL 2

static qboolean Rancor_IsMutant(const gentity_t *ent)
{
	return ent && ((ent->spawnflags & SPF_RANCOR_MUTANT) ||
		(ent->NPC_type && !Q_stricmp(ent->NPC_type,"mutant_rancor"))) ? qtrue : qfalse;
}
static float Rancor_Scale(const gentity_t *ent)
{
	return ent->modelScale[0] > 0.0f ? ent->modelScale[0] : 1.0f;
}
static float Rancor_CombatRange(const gentity_t *ent)
{
	return ent->r.maxs[0] + MIN_DISTANCE * Rancor_Scale(ent);
}
extern qboolean G_EntIsBreakable(int entityNum);
extern qboolean G_ValidEnemy(gentity_t *self,gentity_t *enemy);
extern gentity_t *G_CampaignPlayer(void);

// Damage only genuinely breakable objects, respecting authored NPC ownership.
static qboolean Rancor_CanBreak(gentity_t *self, gentity_t *ent)
{
	return ent && ent->inuse && !ent->client && ent->takedamage && ent->health > 0 &&
		ent->classname && G_EntIsBreakable(ent->s.number) &&
		(!ent->NPC_targetname || !*ent->NPC_targetname ||
		 (self->script_targetname && !Q_stricmp(ent->NPC_targetname,self->script_targetname))) ? qtrue : qfalse;
}

#define LSTATE_CLEAR		0
#define LSTATE_WAITING		1

void Rancor_SetBolts( gentity_t *self )
{
	if ( self && self->client )
	{
		renderInfo_t *ri = &self->client->renderInfo;
		ri->handRBolt = trap_G2API_AddBolt( self->ghoul2, 0, "*r_hand" );
		ri->handLBolt = trap_G2API_AddBolt( self->ghoul2, 0, "*l_hand" );
		ri->headBolt = trap_G2API_AddBolt( self->ghoul2, 0, "*head_eyes" );
		ri->torsoBolt = trap_G2API_AddBolt( self->ghoul2, 0, "jaw_bone" );
		// Stock SP uses *head_mouth for breath and bite; keep the MP jaw bolt for held actors.
		ri->crotchBolt = trap_G2API_AddBolt(self->ghoul2,0,"*head_mouth");
		if (ri->torsoBolt < 0) ri->torsoBolt = ri->crotchBolt;
	}
}

/*
-------------------------
NPC_Rancor_Precache
-------------------------
*/
void NPC_Rancor_Precache( void )
{
	int i;
	for ( i = 1; i < 3; i ++ )
	{
		G_SoundIndex( va("sound/chars/rancor/snort_%d.wav", i) );
	}
	G_SoundIndex( "sound/chars/rancor/swipehit.wav" );
	G_SoundIndex( "sound/chars/rancor/chomp.wav" );
}

void NPC_MutantRancor_Precache( void )
{
	G_SoundIndex( "sound/chars/rancor/breath_start.wav" );
	G_SoundIndex( "sound/chars/rancor/breath_loop.wav" );
	G_EffectIndex( "mrancor/breath" );
}


/*
-------------------------
Rancor_Idle
-------------------------
*/
void Rancor_Idle( void )
{
	NPCInfo->localState = LSTATE_CLEAR;

	//If we have somewhere to go, then do that
	if ( UpdateGoal() )
	{
		ucmd.buttons &= ~BUTTON_WALKING;
		NPC_MoveToGoal( qtrue );
	}
}


qboolean Rancor_CheckRoar( gentity_t *self )
{
	if (!(self->client->ps.eFlags2 & EF2_ALERTED))
	{// wait is the MP spawner retry delay, not the roar state.
		self->client->ps.eFlags2 |= EF2_ALERTED;
		NPC_SetAnim(self, SETANIM_BOTH, BOTH_STAND1TO2, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
		TIMER_Set( self, "rageTime", self->client->ps.legsTimer );
		return qtrue;
	}
	return qfalse;
}
/*
-------------------------
Rancor_Patrol
-------------------------
*/
void Rancor_Patrol( void )
{
	NPCInfo->localState = LSTATE_CLEAR;

	//If we have somewhere to go, then do that
	if ( UpdateGoal() )
	{
		ucmd.buttons &= ~BUTTON_WALKING;
		NPC_MoveToGoal( qtrue );
	}
	else
	{
		if ( TIMER_Done( NPC, "patrolTime" ))
		{
			TIMER_Set( NPC, "patrolTime", crandom() * 5000 + 5000 );
		}
	}

	if ( NPC_CheckEnemyExt( qtrue ) == qfalse )
	{
		Rancor_Idle();
		return;
	}
	Rancor_CheckRoar( NPC );
	TIMER_Set( NPC, "lookForNewEnemy", Q_irand( 5000, 15000 ) );
}
 
/*
-------------------------
Rancor_Move
-------------------------
*/
void Rancor_Move( qboolean visible )
{
	if ( NPCInfo->localState != LSTATE_WAITING )
	{
		float savYaw;
		qboolean savWalking;

		NPCInfo->goalEntity = NPC->enemy;
		NPCInfo->goalRadius = Rancor_CombatRange(NPC);	// just get us within combat range

		// NOTE: NPC_MoveToGoal() can stomp desiredYaw and BUTTON_WALKING.
		savYaw = NPCInfo->desiredYaw;
		savWalking = (qboolean)((ucmd.buttons & BUTTON_WALKING) != 0);

		if ( !NPC_MoveToGoal( qtrue ) )
		{
			vec3_t delta, dest;
			trace_t tr;
			NPCInfo->consecutiveBlockedMoves++;
			VectorSubtract(NPC->enemy->r.currentOrigin,NPC->r.currentOrigin,delta);
			delta[2]=0;
			NPCInfo->distToGoal=VectorNormalize(delta);
			if (NPCInfo->distToGoal > Rancor_CombatRange(NPC)) {
				VectorMA(NPC->r.currentOrigin,64,delta,dest);
				trap_Trace(&tr,NPC->r.currentOrigin,NPC->r.mins,NPC->r.maxs,dest,NPC->s.number,NPC->clipmask);
				if (!tr.startsolid && !tr.allsolid && tr.fraction > 0.9f) {
					vec3_t floor;
					VectorCopy(dest,floor); floor[2]-=64;
					trap_Trace(&tr,dest,NPC->r.mins,NPC->r.maxs,floor,NPC->s.number,NPC->clipmask);
					if (!tr.startsolid && !tr.allsolid && tr.fraction < 1.0f && tr.plane.normal[2] >= 0.7f) {
						NPCInfo->desiredYaw=vectoyaw(delta);
						NPCInfo->combatMove=qtrue;
						NPC->client->ps.speed=(ucmd.buttons & BUTTON_WALKING) ? NPCInfo->stats.walkSpeed : NPCInfo->stats.runSpeed;
						G_UcmdMoveForDir(NPC,&ucmd,delta);
						NPCInfo->consecutiveBlockedMoves=0;
						return;
					}
				} else if (Rancor_IsMutant(NPC) && tr.entityNum >= 0 && tr.entityNum < ENTITYNUM_WORLD &&
					Rancor_CanBreak(NPC, &g_entities[tr.entityNum]) && TIMER_Done(NPC,"attacking")) {
					NPC_SetAnim(NPC,SETANIM_BOTH,BOTH_MELEE1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
					TIMER_Set(NPC,"attacking",NPC->client->ps.legsTimer+200);
					TIMER_Set(NPC,"attack_dmg",900);
					return;
				}
			}

			// If we failed to move, don't let MoveToGoal force our facing.
			NPCInfo->lockedDesiredYaw = NPCInfo->desiredYaw = savYaw;
			if ( savWalking )
			{
				ucmd.buttons |= BUTTON_WALKING;
			}
			else
			{
				ucmd.buttons &= ~BUTTON_WALKING;
			}
		}
		else
		{
			NPCInfo->consecutiveBlockedMoves = 0;
		}
	}
}

//---------------------------------------------------------
//[KnockdownSys]
extern void G_Knockdown( gentity_t *self, gentity_t *attacker, const vec3_t pushDir, float strength, qboolean breakSaberLock );
//extern void G_Knockdown( gentity_t *victim );
//[/KnockdownSys]
extern void G_Dismember( gentity_t *ent, gentity_t *enemy, vec3_t point, int limbType, float limbRollBase, float limbPitchBase, int deathAnim, qboolean postDeath );
//extern qboolean G_DoDismemberment( gentity_t *self, vec3_t point, int mod, int damage, int hitLoc, qboolean force );
extern float NPC_EntRangeFromBolt( gentity_t *targEnt, int boltIndex );
extern int NPC_GetEntsNearBolt( int *radiusEnts, float radius, int boltIndex, vec3_t boltOrg );

void Rancor_DropVictim( gentity_t *self )
{
	//FIXME: if Rancor dies, it should drop its victim.
	//FIXME: if Rancor is removed, it must remove its victim.
	if ( self->activator )
	{
		if ( self->activator->client )
		{
			self->activator->client->ps.eFlags2 &= ~EF2_HELD_BY_MONSTER;
			self->activator->client->ps.hasLookTarget = qfalse;
			self->activator->client->ps.lookTarget = ENTITYNUM_NONE;
			self->activator->client->ps.viewangles[ROLL] = 0;
			SetClientViewAngle( self->activator, self->activator->client->ps.viewangles );
			self->activator->r.currentAngles[PITCH] = self->activator->r.currentAngles[ROLL] = 0;
			G_SetAngles( self->activator, self->activator->r.currentAngles );
		}
		if ( self->activator->health <= 0 )
		{
			//if ( self->activator->s.number )
			{//never free player
				if ( self->count == 1 )
				{//in my hand, just drop them
					if ( self->activator->client )
					{
						self->activator->client->ps.legsTimer = self->activator->client->ps.torsoTimer = 0;
						//FIXME: ragdoll?
					}
				}
				else
				{
					if ( self->activator->client )
					{
						self->activator->client->ps.eFlags |= EF_NODRAW;//so his corpse doesn't drop out of me...
					}
					//G_FreeEntity( self->activator );
				}
			}
		}
		else
		{
			if ( self->activator->NPC )
			{//start thinking again
				self->activator->NPC->nextBStateThink = level.time;
			}
			//clear their anim and let them fall
			if (self->activator->client)
			{
				self->activator->client->ps.legsTimer = self->activator->client->ps.torsoTimer = 0;
			}

		}
		if ( self->enemy == self->activator )
		{
			self->enemy = NULL;
		}
		self->activator = NULL;
	}
	self->count = 0;//drop him
}

static void Rancor_SwingFromBolt( int boltIndex, qboolean tryGrab )
{
	int			radiusEntNums[OBP_MAX_SPATIAL_QUERY_ENTITIES];
	int			numEnts;
	const float	radius = Rancor_IsMutant(NPC) ? 200 : 88;
	const float	radiusSquared = (radius*radius);
	int			i;
	vec3_t		boltOrg;

	numEnts = NPC_GetEntsNearBolt( radiusEntNums, radius, boltIndex, boltOrg );

	for ( i = 0; i < numEnts; i++ )
	{
		gentity_t *radiusEnt = &g_entities[radiusEntNums[i]];
		if ( !radiusEnt->inuse )
		{
			continue;
		}
		
		if ( radiusEnt == NPC )
		{//Skip the rancor ent
			continue;
		}
		
		if ( radiusEnt->client == NULL )
		{
			if (Rancor_IsMutant(NPC) && Rancor_CanBreak(NPC, radiusEnt)) {
				vec3_t point; int axis;
				for(axis=0;axis<3;axis++) point[axis]=Com_Clamp(radiusEnt->r.absmin[axis],radiusEnt->r.absmax[axis],boltOrg[axis]);
				if (DistanceSquared(point,boltOrg)<=radiusSquared)
					G_Damage(radiusEnt,NPC,NPC,NULL,point,200,DAMAGE_NO_KNOCKBACK,MOD_MELEE);
			}
			continue;
		}

		if ( (radiusEnt->client->ps.eFlags2&EF2_HELD_BY_MONSTER) )
		{//can't be one already being held
			continue;
		}
		
		if ( DistanceSquared( radiusEnt->r.currentOrigin, boltOrg ) <= radiusSquared )
		{
			if ( tryGrab 
				&& NPC->count != 1 //don't have one in hand or in mouth already - FIXME: allow one in hand and any number in mouth!
				&& radiusEnt->client->NPC_class != CLASS_RANCOR
				&& radiusEnt->client->NPC_class != CLASS_GALAKMECH
				&& radiusEnt->client->NPC_class != CLASS_ATST
				&& radiusEnt->client->NPC_class != CLASS_GONK
				&& radiusEnt->client->NPC_class != CLASS_R2D2
				&& radiusEnt->client->NPC_class != CLASS_R5D2
				&& radiusEnt->client->NPC_class != CLASS_MARK1
				&& radiusEnt->client->NPC_class != CLASS_MARK2
				&& radiusEnt->client->NPC_class != CLASS_MOUSE
				&& radiusEnt->client->NPC_class != CLASS_PROBE
				&& radiusEnt->client->NPC_class != CLASS_SEEKER
				&& radiusEnt->client->NPC_class != CLASS_REMOTE
				&& radiusEnt->client->NPC_class != CLASS_SENTRY
				&& radiusEnt->client->NPC_class != CLASS_INTERROGATOR
				&& radiusEnt->client->NPC_class != CLASS_VEHICLE )
			{//grab
				if ( NPC->count == 2 )
				{//have one in my mouth, remove him
					TIMER_Remove( NPC, "clearGrabbed" );
					Rancor_DropVictim( NPC );
				}
				NPC->enemy = radiusEnt;//make him my new best friend
				radiusEnt->client->ps.eFlags2 |= EF2_HELD_BY_MONSTER;
				//FIXME: this makes it so that the victim can't hit us with shots!  Just use activator or something
				radiusEnt->client->ps.hasLookTarget = qtrue;
				radiusEnt->client->ps.lookTarget = NPC->s.number;
				NPC->activator = radiusEnt;//remember him
				NPC->count = 1;//in my hand
				//wait to attack
				TIMER_Set( NPC, "attacking", NPC->client->ps.legsTimer + Q_irand(500, 2500) );
				if ( radiusEnt->health > 0 && radiusEnt->pain )
				{//do pain on enemy
					radiusEnt->pain( radiusEnt, NPC, 100 );
					//GEntity_PainFunc( radiusEnt, NPC, NPC, radiusEnt->r.currentOrigin, 0, MOD_CRUSH );
				}
				else if ( radiusEnt->client )
				{
					radiusEnt->client->ps.forceHandExtend = HANDEXTEND_NONE;
					radiusEnt->client->ps.forceHandExtendTime = 0;
					NPC_SetAnim(radiusEnt, SETANIM_BOTH, BOTH_SWIM_IDLE1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
				}
			}
			else
			{//smack
				vec3_t pushDir;
				vec3_t angs;

				G_Sound( radiusEnt, CHAN_AUTO, G_SoundIndex( "sound/chars/rancor/swipehit.wav" ) );
				//actually push the enemy
				/*
				//VectorSubtract( radiusEnt->r.currentOrigin, boltOrg, pushDir );
				VectorSubtract( radiusEnt->r.currentOrigin, NPC->r.currentOrigin, pushDir );
				pushDir[2] = Q_flrand( 100, 200 );
				VectorNormalize( pushDir );
				*/
				VectorCopy( NPC->client->ps.viewangles, angs );
				angs[YAW] += flrand( 25, 50 );
				angs[PITCH] = flrand( -25, -15 );
				AngleVectors( angs, pushDir, NULL, NULL );
				if ( radiusEnt->client->NPC_class != CLASS_RANCOR
					&& radiusEnt->client->NPC_class != CLASS_ATST )
				{
					G_Damage( radiusEnt, NPC, NPC, vec3_origin, radiusEnt->r.currentOrigin, Q_irand( 25, 40 ), DAMAGE_NO_ARMOR|DAMAGE_NO_KNOCKBACK, MOD_MELEE );
					G_Throw( radiusEnt, pushDir, 250 );
					if ( radiusEnt->health > 0 )
					{//do pain on enemy
						//[KnockdownSys]
						//reenabled multi-direction knockdowns.
						G_Knockdown( radiusEnt, NPC, pushDir, 100, qtrue );
						//G_Knockdown( radiusEnt );//, NPC, pushDir, 100, qtrue );
						//[/KnockdownSys]
					}
				}
			}
		}
	}
}

void Rancor_Swing( qboolean tryGrab )
{
	Rancor_SwingFromBolt(NPC->client->renderInfo.handRBolt, tryGrab);
}

// SP checks the moving hands independently of the delayed smash/bite timer.
// Elevated grab animations and the two-handed sweep have their own windows.
static void Rancor_CheckAnimDamage( void )
{
	const int anim = NPC->client->ps.legsAnim;
	const int remaining = NPC->client->ps.legsTimer;
	if (anim == BOTH_ATTACK2 || anim == BOTH_ATTACK10 || anim == BOTH_ATTACK11)
	{
		if (remaining >= 1200 && remaining <= 1350)
			Rancor_Swing((qboolean)(Q_irand(0, 2) == 0));
		else if (remaining >= 1100 && remaining <= 1550)
			Rancor_Swing(qtrue);
	}
	else if (anim == BOTH_ATTACK5)
	{
		if (remaining >= 750 && remaining <= 1300)
			Rancor_SwingFromBolt(NPC->client->renderInfo.handLBolt, qfalse);
		else if (remaining >= 1700 && remaining <= 2300)
			Rancor_Swing(qfalse);
	}
}

void Rancor_Smash( void )
{
	int			radiusEntNums[OBP_MAX_SPATIAL_QUERY_ENTITIES];
	int			numEnts;
	const float	radius = Rancor_IsMutant(NPC) ? 256 : 128;
	const float	halfRadSquared = ((radius/2)*(radius/2));
	const float	radiusSquared = (radius*radius);
	float		distSq;
	int			i;
	vec3_t		boltOrg;

	//[CoOp] SP Code
	//Added sight/sound event based on SP code.
	AddSoundEvent( NPC, NPC->r.currentOrigin, 512, AEL_DANGER, qfalse, qtrue );
	//AddSoundEvent( NPC, NPC->r.currentOrigin, 512, AEL_DANGER, qfalse );//, qtrue );
	//[/CoOp]

	numEnts = NPC_GetEntsNearBolt( radiusEntNums, radius, NPC->client->renderInfo.handLBolt, boltOrg );

	for ( i = 0; i < numEnts; i++ )
	{
		gentity_t *radiusEnt = &g_entities[radiusEntNums[i]];
		if ( !radiusEnt->inuse )
		{
			continue;
		}
		
		if ( radiusEnt == NPC )
		{//Skip the rancor ent
			continue;
		}
		
		if ( radiusEnt->client == NULL )
		{
			if (Rancor_IsMutant(NPC) && Rancor_CanBreak(NPC, radiusEnt)) {
				vec3_t point; int axis;
				for(axis=0;axis<3;axis++) point[axis]=Com_Clamp(radiusEnt->r.absmin[axis],radiusEnt->r.absmax[axis],boltOrg[axis]);
				if (DistanceSquared(point,boltOrg)<=radiusSquared)
					G_Damage(radiusEnt,NPC,NPC,NULL,point,200,DAMAGE_NO_KNOCKBACK,MOD_MELEE);
			}
			continue;
		}

		if ( (radiusEnt->client->ps.eFlags2&EF2_HELD_BY_MONSTER) )
		{//can't be one being held
			continue;
		}
		
		distSq = DistanceSquared( radiusEnt->r.currentOrigin, boltOrg );
		if ( distSq <= radiusSquared )
		{
			G_Sound( radiusEnt, CHAN_AUTO, G_SoundIndex( "sound/chars/rancor/swipehit.wav" ) );
			if ( distSq < halfRadSquared )
			{//close enough to do damage, too
				G_Damage( radiusEnt, NPC, NPC, vec3_origin, radiusEnt->r.currentOrigin, Q_irand( 10, 25 ), DAMAGE_NO_ARMOR|DAMAGE_NO_KNOCKBACK, MOD_MELEE );
			}
			if ( radiusEnt->health > 0 
				&& radiusEnt->client
				&& radiusEnt->client->NPC_class != CLASS_RANCOR
				&& radiusEnt->client->NPC_class != CLASS_ATST )
			{
				if ( distSq < halfRadSquared 
					|| radiusEnt->client->ps.groundEntityNum != ENTITYNUM_NONE )
				{//within range of my fist or withing ground-shaking range and not in the air
					//[KnockdownSys]
					//ported multi-direction knockdowns from SP.
					G_Knockdown( radiusEnt, NPC, vec3_origin, 100, qtrue );
					//G_Knockdown( radiusEnt );//, NPC, vec3_origin, 100, qtrue );
					//[/KnockdownSys]
				}
			}
		}
	}
}

void Rancor_Bite( void )
{
	int			radiusEntNums[OBP_MAX_SPATIAL_QUERY_ENTITIES];
	int			numEnts;
	const float	radius = 100;
	const float	radiusSquared = (radius*radius);
	int			i;
	vec3_t		boltOrg;

	numEnts = NPC_GetEntsNearBolt( radiusEntNums, radius, NPC->client->renderInfo.crotchBolt, boltOrg );//was gutBolt?

	for ( i = 0; i < numEnts; i++ )
	{
		gentity_t *radiusEnt = &g_entities[radiusEntNums[i]];
		if ( !radiusEnt->inuse )
		{
			continue;
		}
		
		if ( radiusEnt == NPC )
		{//Skip the rancor ent
			continue;
		}
		
		if ( radiusEnt->client == NULL )
		{//must be a client
			continue;
		}

		if ( (radiusEnt->client->ps.eFlags2&EF2_HELD_BY_MONSTER) )
		{//can't be one already being held
			continue;
		}
		
		if ( DistanceSquared( radiusEnt->r.currentOrigin, boltOrg ) <= radiusSquared )
		{
			G_Damage( radiusEnt, NPC, NPC, vec3_origin, radiusEnt->r.currentOrigin, Q_irand( 15, 30 ), DAMAGE_NO_ARMOR|DAMAGE_NO_KNOCKBACK, MOD_MELEE );
			if ( radiusEnt->health <= 0 && radiusEnt->client )
			{//killed them, chance of dismembering
				if ( !Q_irand( 0, 1 ) )
				{//bite something off
					int hitLoc = Q_irand( G2_MODELPART_HEAD, G2_MODELPART_RLEG );
					if ( hitLoc == G2_MODELPART_HEAD )
					{
						NPC_SetAnim(radiusEnt, SETANIM_BOTH, BOTH_DEATH17, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
					}
					else if ( hitLoc == G2_MODELPART_WAIST )
					{
						NPC_SetAnim(radiusEnt, SETANIM_BOTH, BOTH_DEATHBACKWARD2, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
					}
					//radiusEnt->client->dismembered = qfalse;
					//FIXME: the limb should just disappear, cuz I ate it
					G_Dismember( radiusEnt, NPC, radiusEnt->r.currentOrigin, hitLoc, 90, 0, radiusEnt->client->ps.torsoAnim, qtrue);
					//G_DoDismemberment( radiusEnt, radiusEnt->r.currentOrigin, MOD_SABER, 1000, hitLoc, qtrue );
				}
			}
			G_Sound( radiusEnt, CHAN_AUTO, G_SoundIndex( "sound/chars/rancor/chomp.wav" ) );
		}
	}
}
//------------------------------
extern void TossClientItems( gentity_t *self );
static qboolean Rancor_StartBreath(void)
{
	int anim=BOTH_ATTACK4, duration;
	float height;
	if (!Rancor_IsMutant(NPC) || !NPC->enemy || !NPC->enemy->client || NPC->client->renderInfo.crotchBolt<0) return qfalse;
	height=NPC->enemy->r.currentOrigin[2]-NPC->r.currentOrigin[2];
	if (height>=128*Rancor_Scale(NPC)) anim=BOTH_ATTACK7;
	else if (height>=64*Rancor_Scale(NPC)) anim=BOTH_ATTACK6;
	NPC_SetAnim(NPC,SETANIM_BOTH,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
	duration=NPC->client->ps.legsTimer-500;
	if (NPC->client->ps.legsAnim!=anim || duration<=0) return qfalse;
	TIMER_Set(NPC,"breathAttack",duration);
	TIMER_Set(NPC,"breathPulse",0);
	TIMER_Set(NPC,"breathFx",0);
	G_SoundOnEnt(NPC,CHAN_WEAPON,"sound/chars/rancor/breath_start.wav");
	NPC->s.loopSound=G_SoundIndex("sound/chars/rancor/breath_loop.wav");
	return qtrue;
}

static qboolean Rancor_RunBreath(void)
{
	if (!TIMER_Exists(NPC,"breathAttack")) return qfalse;
	if (TIMER_Done(NPC,"breathAttack") || NPC->health<=0 ||
		(NPC->client->ps.legsAnim!=BOTH_ATTACK4 && NPC->client->ps.legsAnim!=BOTH_ATTACK6 && NPC->client->ps.legsAnim!=BOTH_ATTACK7)) {
		TIMER_Remove(NPC,"breathAttack"); TIMER_Remove(NPC,"breathPulse");
		TIMER_Remove(NPC,"breathFx"); NPC->s.loopSound=0; return qfalse;
	}
	if (TIMER_Done(NPC,"breathPulse")) {
		mdxaBone_t mat; vec3_t yaw,start,dir,end,angles,mins={-4,-4,-4},maxs={4,4,4}; trace_t tr;
		TIMER_Set(NPC,"breathPulse",100);
		VectorSet(yaw,0,NPC->client->ps.viewangles[YAW],0);
		if (NPC->ghoul2 && NPC->client->renderInfo.crotchBolt>=0 && trap_G2API_GetBoltMatrix(NPC->ghoul2,0,NPC->client->renderInfo.crotchBolt,&mat,yaw,NPC->r.currentOrigin,level.time,NULL,NPC->modelScale)) {
			BG_GiveMeVectorFromMatrix(&mat,ORIGIN,start); BG_GiveMeVectorFromMatrix(&mat,NEGATIVE_Z,dir);
			VectorNormalize(dir);
			if (TIMER_Done(NPC,"breathFx")) {
				gentity_t *effect;
				// The SP effect emits along the mouth bolt's local -Z axis.
				// A forward-only effect builds a new axis with forward at +X,
				// turning the visible acid away from its damage trace.
				TIMER_Set(NPC,"breathFx",280); // mrancor/breath.efx repeatDelay
				effect=G_PlayBoltedEffect(G_EffectIndex("mrancor/breath"),NPC,"*head_mouth");
				if (effect) {
					// Spawn from the animated mouth, then let acid particles
					// travel in world space, as in SP (isRelative=qfalse).
					effect->s.time2=1;
				} else {
					// Preserve the established fallback for clients without
					// the OBP bolted-effect event.
					vectoangles(dir,angles);
					G_PlayEffectID(G_EffectIndex("mrancor/breath"),start,angles);
				}
			}
			VectorMA(start,512,dir,end); trap_Trace(&tr,start,mins,maxs,end,NPC->s.number,MASK_SHOT);
			if (tr.entityNum>=0 && tr.entityNum<ENTITYNUM_WORLD && g_entities[tr.entityNum].client && g_entities[tr.entityNum].takedamage)
				G_Damage(&g_entities[tr.entityNum],NPC,NPC,dir,tr.endpos,Q_irand(20,30),DAMAGE_NO_ARMOR|DAMAGE_NO_KNOCKBACK|DAMAGE_NO_HIT_LOC|DAMAGE_IGNORE_TEAM,MOD_LAVA);
			if(tr.fraction<1.0f) G_RadiusDamage(tr.endpos,NPC,Q_irand(10,15),250,NPC,NULL,MOD_LAVA);
		}
	}
	ucmd.forwardmove=ucmd.rightmove=ucmd.upmove=0;
	NPC_UpdateAngles(qtrue,qtrue);
	return qtrue;
}

void Rancor_Attack( float distance, qboolean doCharge )
{
	if ( !TIMER_Exists( NPC, "attacking" ) )
	{
		if ( NPC->count == 2 && NPC->activator )
		{
		}
		else if ( NPC->count == 1 && NPC->activator )
		{//holding enemy
			if ( NPC->activator->health > 0 && !(NPC->spawnflags & SPF_RANCOR_FASTKILL) && Q_irand( 0, 1 ) )
			{//quick bite
				NPC_SetAnim(NPC, SETANIM_BOTH, BOTH_ATTACK1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
				TIMER_Set( NPC, "attack_dmg", 450 );
			}
			else
			{//full eat
				NPC_SetAnim(NPC, SETANIM_BOTH, BOTH_ATTACK3, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
				TIMER_Set( NPC, "attack_dmg", 900 );
				//Make victim scream in fright
				if ( NPC->activator->health > 0 && NPC->activator->client )
				{
					G_AddEvent( NPC->activator, Q_irand(EV_DEATH1, EV_DEATH3), 0 );
					NPC_SetAnim(NPC->activator, SETANIM_TORSO, BOTH_FALLDEATH1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
					if ( NPC->activator->NPC )
					{//no more thinking for you
						TossClientItems( NPC->activator );
						NPC->activator->NPC->nextBStateThink = Q3_INFINITE;
					}
				}
			}
		}
		else if (NPC->enemy && NPC->enemy->health > 0 && doCharge && Rancor_StartBreath())
		{ /* Animated mutant breath is serviced once per AI tick. */ }
		else if ( NPC->enemy && NPC->enemy->health > 0 && doCharge )
		{//charge
			vec3_t	fwd, yawAng;
			VectorSet( yawAng, 0, NPC->client->ps.viewangles[YAW], 0 );
			AngleVectors( yawAng, fwd, NULL, NULL );
			VectorScale( fwd, distance*1.5f, NPC->client->ps.velocity );
			NPC->client->ps.velocity[2] = 150;
			NPC->client->ps.groundEntityNum = ENTITYNUM_NONE;

			NPC_SetAnim(NPC, SETANIM_BOTH, BOTH_MELEE2, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
			TIMER_Set( NPC, "attack_dmg", 1250 );
		}
		else if ( !Q_irand(0, 1) )
		{//smash
			NPC_SetAnim(NPC, SETANIM_BOTH, BOTH_MELEE1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
			TIMER_Set( NPC, "attack_dmg", 1000 );
		}
		else
		{//try to grab
			int grabAnim = BOTH_ATTACK2;
			if (NPC->enemy && NPC->enemy->inuse) {
				float height = NPC->enemy->r.currentOrigin[2] - NPC->r.currentOrigin[2];
				float scaleZ = NPC->modelScale[2] > 0.0f ? NPC->modelScale[2] : 1.0f;
				if (height >= 128.0f * scaleZ) grabAnim = BOTH_ATTACK11;
				else if (height >= 64.0f * scaleZ) grabAnim = BOTH_ATTACK10;
				if (!BG_HasAnimation(NPC->localAnimIndex, grabAnim)) grabAnim = BOTH_ATTACK2;
			}
			NPC_SetAnim(NPC, SETANIM_BOTH, grabAnim, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
			TIMER_Set( NPC, "attack_dmg", 1000 );
		}

		TIMER_Set( NPC, "attacking", NPC->client->ps.legsTimer + Q_irand(0,200) );
	}

	// Need to do delayed damage since the attack animations encapsulate multiple mini-attacks

	if ( TIMER_Done2( NPC, "attack_dmg", qtrue ) )
	{
		vec3_t shakePos;
		switch ( NPC->client->ps.legsAnim )
		{
		case BOTH_MELEE1:
			Rancor_Smash();
			G_GetBoltPosition( NPC, NPC->client->renderInfo.handLBolt, shakePos, 0 );
			G_ScreenShake( shakePos, NULL, 4.0f, 1000, qfalse );
			//CGCam_Shake( 1.0f*playerDist/128.0f, 1000 );
			break;
		case BOTH_MELEE2:
			Rancor_Bite();
			TIMER_Set( NPC, "attack_dmg2", 450 );
			break;
		case BOTH_ATTACK1:
			if ( NPC->count == 1 && NPC->activator )
			{
				G_Damage( NPC->activator, NPC, NPC, vec3_origin, NPC->activator->r.currentOrigin, Q_irand( 25, 40 ), DAMAGE_NO_ARMOR|DAMAGE_NO_KNOCKBACK, MOD_MELEE );
				if ( NPC->activator->health <= 0 )
				{//killed him
					//make it look like we bit his head off
					//NPC->activator->client->dismembered = qfalse;
					G_Dismember( NPC->activator, NPC, NPC->activator->r.currentOrigin, G2_MODELPART_HEAD, 90, 0, NPC->activator->client->ps.torsoAnim, qtrue);
					//G_DoDismemberment( NPC->activator, NPC->activator->r.currentOrigin, MOD_SABER, 1000, HL_HEAD, qtrue );
					NPC->activator->client->ps.forceHandExtend = HANDEXTEND_NONE;
					NPC->activator->client->ps.forceHandExtendTime = 0;
					NPC_SetAnim(NPC->activator, SETANIM_BOTH, BOTH_SWIM_IDLE1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
				}
				G_Sound( NPC->activator, CHAN_AUTO, G_SoundIndex( "sound/chars/rancor/chomp.wav" ) );
			}
			break;
		case BOTH_ATTACK2:
		case BOTH_ATTACK10:
		case BOTH_ATTACK11:
			//try to grab
			Rancor_Swing( qtrue );
			break;
		case BOTH_ATTACK3:
			if ( NPC->count == 1 && NPC->activator )
			{
				//cut in half
				if ( NPC->activator->client )
				{
					//NPC->activator->client->dismembered = qfalse;
					G_Dismember( NPC->activator, NPC, NPC->activator->r.currentOrigin, G2_MODELPART_WAIST, 90, 0, NPC->activator->client->ps.torsoAnim, qtrue);
					//G_DoDismemberment( NPC->activator, NPC->enemy->r.currentOrigin, MOD_SABER, 1000, HL_WAIST, qtrue );
				}
				//KILL
				G_Damage( NPC->activator, NPC, NPC, vec3_origin, NPC->activator->r.currentOrigin, NPC->activator->health+10, DAMAGE_NO_PROTECTION|DAMAGE_NO_ARMOR|DAMAGE_NO_KNOCKBACK|DAMAGE_NO_HIT_LOC, MOD_MELEE );//, HL_NONE );//
				if ( NPC->activator->client )
				{
					NPC->activator->client->ps.forceHandExtend = HANDEXTEND_NONE;
					NPC->activator->client->ps.forceHandExtendTime = 0;
					NPC_SetAnim(NPC->activator, SETANIM_BOTH, BOTH_SWIM_IDLE1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
				}
				TIMER_Set( NPC, "attack_dmg2", 1350 );
				G_Sound( NPC->activator, CHAN_AUTO, G_SoundIndex( "sound/chars/rancor/swipehit.wav" ) );
				G_AddEvent( NPC->activator, EV_JUMP, NPC->activator->health );
			}
			break;
		}
	}
	else if ( TIMER_Done2( NPC, "attack_dmg2", qtrue ) )
	{
		switch ( NPC->client->ps.legsAnim )
		{
		case BOTH_MELEE1:
			break;
		case BOTH_MELEE2:
			Rancor_Bite();
			break;
		case BOTH_ATTACK1:
			break;
		case BOTH_ATTACK2:
			break;
		case BOTH_ATTACK3:
			if ( NPC->count == 1 && NPC->activator )
			{//swallow victim
				G_Sound( NPC->activator, CHAN_AUTO, G_SoundIndex( "sound/chars/rancor/chomp.wav" ) );
				//FIXME: sometimes end up with a live one in our mouths?
				//just make sure they're dead
				if ( NPC->activator->health > 0 )
				{
					//cut in half
					//NPC->activator->client->dismembered = qfalse;
					G_Dismember( NPC->activator, NPC, NPC->activator->r.currentOrigin, G2_MODELPART_WAIST, 90, 0, NPC->activator->client->ps.torsoAnim, qtrue);
					//G_DoDismemberment( NPC->activator, NPC->enemy->r.currentOrigin, MOD_SABER, 1000, HL_WAIST, qtrue );
					//KILL
					G_Damage( NPC->activator, NPC, NPC, vec3_origin, NPC->activator->r.currentOrigin, NPC->activator->health+10, DAMAGE_NO_PROTECTION|DAMAGE_NO_ARMOR|DAMAGE_NO_KNOCKBACK|DAMAGE_NO_HIT_LOC, MOD_MELEE );//, HL_NONE );
					NPC->activator->client->ps.forceHandExtend = HANDEXTEND_NONE;
					NPC->activator->client->ps.forceHandExtendTime = 0;
					NPC_SetAnim(NPC->activator, SETANIM_BOTH, BOTH_SWIM_IDLE1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
					G_AddEvent( NPC->activator, EV_JUMP, NPC->activator->health );
				}
				if ( NPC->activator->client )
				{//*sigh*, can't get tags right, just remove them?
					NPC->activator->client->ps.eFlags |= EF_NODRAW;
				}
				NPC->count = 2;
				TIMER_Set( NPC, "clearGrabbed", 2600 );
			}
			break;
		}
	}

	// Just using this to remove the attacking flag at the right time
	TIMER_Done2( NPC, "attacking", qtrue );
}

//----------------------------------
void Rancor_Combat( void )
{
	if (NPCInfo->localState == LSTATE_WAITING && !TIMER_Done(NPC,"takingPain")) return;
	if ( NPC->count )
	{//holding my enemy
		if ( TIMER_Done2( NPC, "takingPain", qtrue ))
		{
			NPCInfo->localState = LSTATE_CLEAR;
		}
		else
		{
			Rancor_Attack( 0, qfalse );
		}
		NPC_UpdateAngles( qtrue, qtrue );
		return;
	}
	if (TIMER_Exists(NPC,"attacking")) {
		if (NPC->enemy) NPC_FaceEnemy(qtrue);
		Rancor_Attack(0,qfalse);
		return;
	}
	// If we cannot see our target or we have somewhere to go, then do that
	if ( !NPC->enemy ) return;
	if ( !NPC_ClearLOS4( NPC->enemy ) )//|| UpdateGoal( ))
	{
		NPCInfo->combatMove = qtrue;
		NPCInfo->goalEntity = NPC->enemy;
		Rancor_Move(qfalse);
		return;
	}

	// Sometimes I have problems with facing the enemy I'm attacking, so force the issue so I don't look dumb
	NPC_FaceEnemy( qtrue );

	{
		float	distance;
		qboolean	advance;
		qboolean	doCharge;

		distance	= Distance( NPC->r.currentOrigin, NPC->enemy->r.currentOrigin );	
		advance = (qboolean)( distance > Rancor_CombatRange(NPC) ? qtrue : qfalse  );
		doCharge = qfalse;

		if ( advance )
		{//have to get closer
			vec3_t	yawOnlyAngles;
			VectorSet( yawOnlyAngles, 0, NPC->r.currentAngles[YAW], 0 );
			if ( NPC->enemy->health > 0
				&& fabs(distance-250*Rancor_Scale(NPC)) <= 80*Rancor_Scale(NPC) 
				&& InFOV3( NPC->enemy->r.currentOrigin, NPC->r.currentOrigin, yawOnlyAngles, 30, 30 ) )
			{
				if ( !Q_irand( 0, Rancor_IsMutant(NPC) ? 5 : 9 ) )
				{//go for the charge
					doCharge = qtrue;
					advance = qfalse;
				}
			}
		}

		if (( advance /*|| NPCInfo->localState == LSTATE_WAITING*/ ) && TIMER_Done( NPC, "attacking" )) // waiting monsters can't attack
		{
			if ( TIMER_Done2( NPC, "takingPain", qtrue ))
			{
				NPCInfo->localState = LSTATE_CLEAR;
			}
			else
			{
				Rancor_Move( 1 );
			}
		}
		else
		{
			Rancor_Attack( distance, doCharge );
		}
	}
}


//[SPPortComplete]
/*
-------------------------
NPC_Rancor_Pain
-------------------------
*/
//void NPC_Rancor_Pain( gentity_t *self, gentity_t *inflictor, gentity_t *other, const vec3_t point, int damage, int mod,int hitLoc ) 
void NPC_Rancor_Pain( gentity_t *self, gentity_t *attacker, int damage ) 
{
	qboolean hitByRancor = qfalse;

	//[CoOp]
	if ( self->NPC && self->NPC->ignorePain )
	{
		return;
	}
	if ( !TIMER_Done( self, "breathAttack" ) )
	{//nothing interrupts breath attack
		return;
	}

	TIMER_Remove( self, "confusionTime" );
	//[/CoOp]
	if ( attacker&&attacker->client&&attacker->client->NPC_class==CLASS_RANCOR )
	{
		hitByRancor = qtrue;
	}
	if ( attacker 
		&& attacker->inuse 
		&& attacker != self->enemy
		&& !(attacker->flags&FL_NOTARGET) )
	{
		if ( !self->count )
		{
			//[CoOp]
			//adjusting for more than one player
			if ( (attacker->s.number < level.maxclients &&!Q_irand(0,3))
			//if ( (!attacker->s.number&&!Q_irand(0,3))
			//[/CoOp]
				|| !self->enemy
				//[CoOp]
				//can be dead below 0 in MP
				|| self->enemy->health <= 0
				//|| self->enemy->health == 0
				//[/CoOp]
				|| (self->enemy->client&&self->enemy->client->NPC_class == CLASS_RANCOR)
				//[CoOp] SP Code
				|| (!Q_irand(0, 4 ) && DistanceSquared( attacker->r.currentOrigin, self->r.currentOrigin ) < DistanceSquared( self->enemy->r.currentOrigin, self->r.currentOrigin )) )
				//|| (self->NPC && self->NPC->consecutiveBlockedMoves>=10 && DistanceSquared( attacker->r.currentOrigin, self->r.currentOrigin ) < DistanceSquared( self->enemy->r.currentOrigin, self->r.currentOrigin )) ) 
				///[CoOp]
			{//if my enemy is dead (or attacked by player) and I'm not still holding/eating someone, turn on the attacker
				//FIXME: if can't nav to my enemy, take this guy if I can nav to him
				//[CoOp]
				self->lastEnemy = self->enemy;
				//[/CoOp]
				G_SetEnemy( self, attacker );

				//[CoOp]
				//RAFIXME - useDebounceTime not implimented
				/* SP Code
				if ( self->enemy != self->lastEnemy )
				{//clear this so that we only sniff the player the first time we pick them up
					self->useDebounceTime = 0;
				}
				*/
				//[/CoOp]

				TIMER_Set( self, "lookForNewEnemy", Q_irand( 5000, 15000 ) );
				if ( hitByRancor )
				{//stay mad at this Rancor for 2-5 secs before looking for attacker enemies
					TIMER_Set( self, "rancorInfight", Q_irand( 2000, 5000 ) );
				}

			}
		}
	}
	if ( (hitByRancor|| (self->count==1&&self->activator&&!Q_irand(0,4)) || Q_irand( 0, 200 ) < damage )//hit by rancor, hit while holding live victim, or took a lot of damage
		&& self->client->ps.legsAnim != BOTH_STAND1TO2
		&& TIMER_Done( self, "takingPain" ) )
	{
		if ( !Rancor_CheckRoar( self ) )
		{
			if ( self->client->ps.legsAnim != BOTH_MELEE1
				&& self->client->ps.legsAnim != BOTH_MELEE2
				//[CoOp]
				//move animations are uninterruptable in SP.
				&& self->client->ps.legsAnim != BOTH_ATTACK2
				&& self->client->ps.legsAnim != BOTH_ATTACK10
				&& self->client->ps.legsAnim != BOTH_ATTACK11 )
				//&& self->client->ps.legsAnim != BOTH_ATTACK2 )
				//[/CoOp]
			{//cant interrupt one of the big attack anims
				/*
				if ( self->count != 1 
					|| attacker == self->activator
					|| (self->client->ps.legsAnim != BOTH_ATTACK1&&self->client->ps.legsAnim != BOTH_ATTACK3) )
				*/
				{//if going to bite our victim, only victim can interrupt that anim
					if ( self->health > 100 || hitByRancor )
					{
						TIMER_Remove( self, "attacking" );
						if (self->NPC)
						{
							VectorCopy(self->NPC->lastPathAngles, self->s.angles);
						}


						if ( self->count == 1 )
						{
							NPC_SetAnim(self, SETANIM_BOTH, BOTH_PAIN2, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
						}
						else
						{
							NPC_SetAnim(self, SETANIM_BOTH, BOTH_PAIN1, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
						}
						
						//[CoOp] SP Code
						TIMER_Set( self, "takingPain", self->client->ps.legsTimer+Q_irand(0, 500*(2-g_spskill.integer)) );
						//TIMER_Set( self, "takingPain", self->client->ps.legsTimer+Q_irand(0, 500) );
						//[CoOp]

						if ( self->NPC )
						{
							self->NPC->localState = LSTATE_WAITING;
						}
					}
				}
			}
		}
		//let go
		/*
		if ( !Q_irand( 0, 3 ) && self->count == 1 )
		{
			Rancor_DropVictim( self );
		}
		*/
	}
}
//[/SPPortComplete]

void Rancor_CheckDropVictim( void )
{
	vec3_t mins;
	vec3_t maxs;
	vec3_t start; 
	vec3_t end; 
	trace_t	trace;

	VectorSet( mins, NPC->activator->r.mins[0]-1, NPC->activator->r.mins[1]-1, 0 );
	VectorSet( maxs, NPC->activator->r.maxs[0]+1, NPC->activator->r.maxs[1]+1, 1 );
	VectorSet( start, NPC->activator->r.currentOrigin[0], NPC->activator->r.currentOrigin[1], NPC->activator->r.absmin[2] ); 
	VectorSet( end, NPC->activator->r.currentOrigin[0], NPC->activator->r.currentOrigin[1], NPC->activator->r.absmax[2]-1 ); 

	trap_Trace( &trace, start, mins, maxs, end, NPC->activator->s.number, NPC->activator->clipmask );
	if ( !trace.allsolid && !trace.startsolid && trace.fraction >= 1.0f )
	{
		Rancor_DropVictim( NPC );
	}
}

/* Use the walker's existing per-victim debounce: a support check, several
 * movement contacts, or two Rancors must not multiply one crush every frame.
 * Keep the established Rancor damage and ordinary authored damage protections. */
static void Rancor_ApplyCrushDamage( gentity_t *self, gentity_t *other, vec3_t point )
{
	if ( !other || other == self || !other->inuse || other->health <= 0 ||
		!other->takedamage || other->nDamageFromVehicleTimer > level.time )
	{
		return;
	}
	if ( !other->client && other->NPC_targetname && *other->NPC_targetname &&
		(!self->script_targetname || Q_stricmp(other->NPC_targetname, self->script_targetname)) )
	{
		return;
	}
	/* Reserve before damage callbacks can re-enter movement or free the victim. */
	other->nDamageFromVehicleTimer = level.time + 500;
	G_Damage( other, self, self, NULL, point, 200, 0, MOD_CRUSH );
}

static qboolean Rancor_CanStepOn( gentity_t *self, gentity_t *other )
{
	if ( other == self || !other->inuse || !other->r.linked || other->health <= 0 ||
		!other->takedamage || !(other->r.contents & (CONTENTS_SOLID|CONTENTS_BODY)) ||
		(other->s.eFlags & EF_NODRAW) || other->nDamageFromVehicleTimer > level.time )
	{
		return qfalse;
	}
	if ( other->client )
	{
		return !other->client->noclip && other->client->ps.pm_type != PM_SPECTATOR &&
			other->client->sess.sessionTeam != TEAM_SPECTATOR &&
			!(other->client->ps.eFlags2 & EF2_HELD_BY_MONSTER);
	}
	/* Door switches, triggers and merely damageable mission objects are not
	 * walking debris. Breakables retain their NPC ownership and weapon gates. */
	return Rancor_CanBreak( self, other );
}

static void Rancor_TryStepContact( gentity_t *self, int entityNum,
	const vec3_t mins, const vec3_t maxs, const vec3_t center )
{
	gentity_t *other;
	trace_t trace;
	vec3_t point;
	int axis;

	if ( entityNum < 0 || entityNum >= ENTITYNUM_WORLD )
	{
		return;
	}
	other = &g_entities[entityNum];
	if ( !Rancor_CanStepOn(self, other) || !trap_EntityContact(mins, maxs, other) )
	{
		return;
	}
	for ( axis = 0; axis < 3; ++axis )
	{
		/* Use the actual overlap, not a brush's often unrelated map origin. */
		float low = fmaxf(mins[axis], other->r.absmin[axis]);
		float high = fminf(maxs[axis], other->r.absmax[axis]);
		if ( low > high )
		{
			return;
		}
		point[axis] = Com_Clamp(low, high, center[axis]);
	}
	/* Even an overlapping bounds query may include something behind a thin
	 * wall. Only an unobstructed physical contact can deliver the crush. */
	trap_Trace( &trace, center, NULL, NULL, point, self->s.number,
		self->clipmask | CONTENTS_SOLID | CONTENTS_BODY );
	if ( trace.entityNum != entityNum &&
		(trace.startsolid || trace.allsolid || trace.fraction < 1.0f) )
	{
		return;
	}
	Rancor_ApplyCrushDamage( self, other, point );
}

/* A breakable's death targets may synchronously enter movement again. This
 * guard exists only for the duration of a call; it is not saved gameplay state. */
static qboolean rancorStepDamageActive[MAX_GENTITIES];

qboolean Rancor_ApplyStepDamage( gentity_t *self, const pmove_t *move )
{
	const int entityBytes = 2 * sizeof(int) * OBP_MAX_SPATIAL_QUERY_ENTITIES;
	int *entities = NULL;
	int *entityGeneration = NULL;
	int contactGeneration[MAXTOUCH];
	byte visited[(MAX_GENTITIES + 7) / 8];
	vec3_t mins, maxs, center;
	gclient_t *movingClient;
	int i, count = 0, number, generation;
	float dx, dy;
	qboolean valid = qtrue;

	if ( !self || !self->inuse || !self->client || !move || move->ps != &self->client->ps ||
		self->client->NPC_class != CLASS_RANCOR || self->health <= 0 ||
		self->client->noclip || move->ps->pm_type != PM_NORMAL || move->campaignPreview ||
		move->ps->groundEntityNum < 0 || move->ps->groundEntityNum >= ENTITYNUM_NONE ||
		(!move->cmd.forwardmove && !move->cmd.rightmove) || move->ps->speed <= 0 )
	{
		return qtrue;
	}
	number = self->s.number;
	if ( number < 0 || number >= ENTITYNUM_WORLD ) return qtrue;
	if ( rancorStepDamageActive[number] ) return qfalse;
	rancorStepDamageActive[number] = qtrue;
	movingClient = self->client;
	generation = self->s.userInt2; /* G_InitGentity assigns a new incarnation. */
	memset( visited, 0, sizeof(visited) );

	/* The current movement hull already incorporates the NPC's configured
	 * width/height and model scale. Do not apply modelScale a second time.
	 * Limit the damaging part to the existing 64-unit giant step height. */
	VectorAdd( move->ps->origin, move->mins, mins );
	VectorAdd( move->ps->origin, move->maxs, maxs );
	maxs[2] = fminf(maxs[2], mins[2] + 64.0f);
	for ( i = 0; i < 3; ++i )
	{
		center[i] = (mins[i] + maxs[i]) * 0.5f;
		/* Match the small separation left by a successful collision trace. */
		mins[i] -= 1.0f;
		maxs[i] += 1.0f;
	}
	for ( i = 0; i < move->numtouch && i < MAXTOUCH; ++i )
	{
		int n = move->touchents[i];
		contactGeneration[i] = (n >= 0 && n < ENTITYNUM_WORLD) ? g_entities[n].s.userInt2 : -1;
	}
	dx = move->ps->origin[0] - movingClient->oldOrigin[0];
	dy = move->ps->origin[1] - movingClient->oldOrigin[1];
	if ( dx*dx + dy*dy > 0.01f )
	{
		/* Capture candidates and their incarnations before damage targets can
		 * remove/spawn actors. Allocate scratch only for a moving footprint. */
		entities = (int *)BG_TempAlloc(entityBytes);
		if ( entities )
		{
			entityGeneration = entities + OBP_MAX_SPATIAL_QUERY_ENTITIES;
			count = trap_EntitiesInBox( mins, maxs, entities, OBP_MAX_SPATIAL_QUERY_ENTITIES );
			count = Com_Clampi(0, OBP_MAX_SPATIAL_QUERY_ENTITIES, count);
			for ( i = 0; i < count; ++i )
			{
				int n = entities[i];
				entityGeneration[i] = (n >= 0 && n < ENTITYNUM_WORLD) ? g_entities[n].s.userInt2 : -1;
			}
		}
	}

	/* A blocked walking command still has real contacts even if Pmove clips
	 * final velocity to zero. This lets feet break a low obstacle in the way. */
	for ( i = 0; i < move->numtouch && i < MAXTOUCH; ++i )
	{
		int n = move->touchents[i];
		if ( n < 0 || n >= ENTITYNUM_WORLD || (visited[n >> 3] & (1 << (n & 7))) ||
			contactGeneration[i] != g_entities[n].s.userInt2 ) continue;
		visited[n >> 3] |= (1 << (n & 7));
		Rancor_TryStepContact( self, n, mins, maxs, center );
		if ( !self->inuse || self->health <= 0 || self->client != movingClient || self->s.userInt2 != generation )
		{
			valid = qfalse;
			goto done;
		}
	}

	/* With no travel there is no query and no standing damage aura. */
	for ( i = 0; i < count; ++i )
	{
		int n = entities[i];
		if ( n < 0 || n >= ENTITYNUM_WORLD || (visited[n >> 3] & (1 << (n & 7))) ||
			entityGeneration[i] != g_entities[n].s.userInt2 ) continue;
		visited[n >> 3] |= (1 << (n & 7));
		Rancor_TryStepContact( self, n, mins, maxs, center );
		if ( !self->inuse || self->health <= 0 || self->client != movingClient || self->s.userInt2 != generation )
		{
			valid = qfalse;
			goto done;
		}
	}
done:
	if ( entities ) BG_TempFree(entityBytes);
	rancorStepDamageActive[number] = qfalse;
	return valid;
}

//if he's stepping on things then crush them -rww
void Rancor_Crush(void)
{
	gentity_t *crush;

	if (!NPC ||
		!NPC->client ||
		NPC->client->ps.groundEntityNum < 0 ||
		NPC->client->ps.groundEntityNum >= ENTITYNUM_WORLD)
	{ //nothing to crush
		return;
	}

	crush = &g_entities[NPC->client->ps.groundEntityNum];
	if (crush != NPC && crush->inuse && crush->health > 0 && crush->takedamage)
	{ // SP crushes the damageable entity actually supporting the rancor.
		// Skeleton index is not an immunity flag (rockettroopers use index 1,
		// and custom player/NPC skeletons can use higher indices).
		Rancor_ApplyCrushDamage(NPC, crush, NPC->r.currentOrigin);
	}
}

/*
-------------------------
NPC_BSRancor_Default
-------------------------
*/
void NPC_BSRancor_Default( void )
{
	AddSightEvent( NPC, NPC->r.currentOrigin, 1024, AEL_DANGER_GREAT, 50 );

	Rancor_Crush();
	if (NPC->count && (!NPC->activator || !NPC->activator->inuse || !NPC->activator->client)) {
		NPC->count=0; NPC->activator=NULL;
	}
	Rancor_CheckAnimDamage();
	if (Rancor_RunBreath()) return;
	if (NPCInfo->localState==LSTATE_WAITING && TIMER_Done2(NPC,"takingPain",qtrue)) NPCInfo->localState=LSTATE_CLEAR;
	if (Rancor_IsMutant(NPC) && !NPC->count && !(NPCInfo->scriptFlags & SCF_IGNORE_ENEMIES) &&
		!(NPCInfo->aiFlags & NPCAI_LOCKEDENEMY) && (!NPC->enemy || !NPC->enemy->inuse || NPC->enemy->health<=0)) {
		gentity_t *player=G_CampaignPlayer();
		if (player && G_ValidEnemy(NPC,player)) G_SetEnemy(NPC,player);
	}

	NPC->client->ps.eFlags2 &= ~(EF2_USE_ALT_ANIM|EF2_GENERIC_NPC_FLAG);
	if ( NPC->count )
	{//holding someone
		NPC->client->ps.eFlags2 |= EF2_USE_ALT_ANIM;
		if ( NPC->count == 2 )
		{//in my mouth
			NPC->client->ps.eFlags2 |= EF2_GENERIC_NPC_FLAG;
		}
	}
	else
	{
		NPC->client->ps.eFlags2 &= ~(EF2_USE_ALT_ANIM|EF2_GENERIC_NPC_FLAG);
	}

	if ( TIMER_Done2( NPC, "clearGrabbed", qtrue ) )
	{
		Rancor_DropVictim( NPC );
	}
	else if ( NPC->client->ps.legsAnim == BOTH_PAIN2 
		&& NPC->count == 1 
		&& NPC->activator )
	{
		if ( !Q_irand( 0, 3 ) )
		{
			Rancor_CheckDropVictim();
		}
	}
	if ( !TIMER_Done( NPC, "rageTime" ) )
	{//do nothing but roar first time we see an enemy
		//[CoOp]
		//Added sight/sound event based on SP code.
		AddSoundEvent( NPC, NPC->r.currentOrigin, 1024, AEL_DANGER_GREAT, qfalse, qfalse );
		//AddSoundEvent( NPC, NPC->r.currentOrigin, 1024, AEL_DANGER_GREAT, qfalse );//, qfalse );
		//[/CoOp]
		NPC_FaceEnemy( qtrue );
		return;
	}
	if ( NPC->enemy )
	{
		/*
		if ( NPC->enemy->client //enemy is a client
			&& (NPC->enemy->client->NPC_class == CLASS_UGNAUGHT || NPC->enemy->client->NPC_class == CLASS_JAWA )//enemy is a lowly jawa or ugnaught
			&& NPC->enemy->enemy != NPC//enemy's enemy is not me
			&& (!NPC->enemy->enemy || !NPC->enemy->enemy->client || NPC->enemy->enemy->client->NPC_class!=CLASS_RANCOR) )//enemy's enemy is not a client or is not a rancor (which is as scary as me anyway)
		{//they should be scared of ME and no-one else
			G_SetEnemy( NPC->enemy, NPC );
		}
		*/
		if ( TIMER_Done(NPC,"angrynoise") )
		{
			G_Sound( NPC, CHAN_AUTO, G_SoundIndex( va("sound/chars/rancor/misc/anger%d.wav", Q_irand(1, 3))) );

			TIMER_Set( NPC, "angrynoise", Q_irand( 5000, 10000 ) );
		}
		else
		{//RACC - Make NPC know that hell is coming their way.
			//[CoOp]
			//Added sight/sound event based on SP code.
			AddSoundEvent( NPC, NPC->r.currentOrigin, 512, AEL_DANGER_GREAT, qfalse, qfalse );
			//AddSoundEvent( NPC, NPC->r.currentOrigin, 512, AEL_DANGER_GREAT, qfalse );//, qfalse );
			//[/CoOp]
		}
		if ( NPC->count == 2 && NPC->client->ps.legsAnim == BOTH_ATTACK3 )
		{//we're still chewing our enemy up
			NPC_UpdateAngles( qtrue, qtrue );
			return;
		}
		//else, if he's in our hand, we eat, else if he's on the ground, we keep attacking his dead body for a while
		if( NPC->enemy->client && NPC->enemy->client->NPC_class == CLASS_RANCOR )
		{//got mad at another Rancor, look for a valid enemy
			if (!(NPCInfo->aiFlags & NPCAI_LOCKEDENEMY) && TIMER_Done( NPC, "rancorInfight" ))
			{
				NPC_CheckEnemyExt( qtrue );
			}
		}
		else if ( !NPC->count )
		{
			if (ValidEnemy(NPC->enemy) == qfalse &&
				(!(NPCInfo->aiFlags & NPCAI_LOCKEDENEMY) || !NPC->enemy->inuse || NPC->enemy->health <= 0))
			{
				TIMER_Remove( NPC, "lookForNewEnemy" );//make them look again right now
				if ( !NPC->enemy->inuse || level.time - NPC->enemy->s.time > Q_irand( 10000, 15000 ) )
				{//it's been a while since the enemy died, or enemy is completely gone, get bored with him
					NPC->enemy = NULL;
					Rancor_Patrol();
					NPC_UpdateAngles( qtrue, qtrue );
					return;
				}
			}
			if (!(NPCInfo->aiFlags & NPCAI_LOCKEDENEMY) && TIMER_Done( NPC, "lookForNewEnemy" ))
			{
				gentity_t *newEnemy, *sav_enemy = NPC->enemy;//FIXME: what about NPC->lastEnemy?
				NPC->enemy = NULL;
				newEnemy = NPC_CheckEnemy( NPCInfo->confusionTime < level.time, qfalse, qfalse );
				NPC->enemy = sav_enemy;
				if ( newEnemy && newEnemy != sav_enemy )
				{//picked up a new enemy!
					NPC->lastEnemy = NPC->enemy;
					G_SetEnemy( NPC, newEnemy );
					//hold this one for at least 5-15 seconds
					TIMER_Set( NPC, "lookForNewEnemy", Q_irand( 5000, 15000 ) );
				}
				else
				{//look again in 2-5 secs
					TIMER_Set( NPC, "lookForNewEnemy", Q_irand( 2000, 5000 ) );
				}
			}
		}
		Rancor_Combat();
	}
	else 
	{
		if ( TIMER_Done(NPC,"idlenoise") )
		{
			G_Sound( NPC, CHAN_AUTO, G_SoundIndex( va("sound/chars/rancor/snort_%d.wav", Q_irand(1, 2))) );

			TIMER_Set( NPC, "idlenoise", Q_irand( 2000, 4000 ) );
			//[CoOp]
			//snorts warn NPCs of the danger of Da Rancor.
			AddSoundEvent( NPC, NPC->r.currentOrigin, 384, AEL_DANGER, qfalse, qfalse );
			//AddSoundEvent( NPC, NPC->r.currentOrigin, 384, AEL_DANGER, qfalse );//, qfalse );
			//[/CoOp]
		}
		if ( NPCInfo->scriptFlags & SCF_LOOK_FOR_ENEMIES )
		{
			Rancor_Patrol();
		}
		else
		{
			Rancor_Idle();
		}
	}

	NPC_UpdateAngles( qtrue, qtrue );
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_NPC_AI_Rancor
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_NPC_AI_Rancor
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
