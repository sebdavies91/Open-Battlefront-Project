#include "b_local.h"

/* OpenJK's AT-ST combat uses the four articulated head muzzles. OBP
 * transforms those shots into the same data-driven weapons as ATST_vehicle:
 * front/left energy cannons -> atst_laser, right launcher -> atst_rocket.
 * The NPC itself never owns an out-of-range SP-only WP_ATST_* weapon. */

#define MIN_MELEE_RANGE         640
#define MIN_MELEE_RANGE_SQR     (MIN_MELEE_RANGE * MIN_MELEE_RANGE)
#define MIN_DISTANCE            128
#define MIN_DISTANCE_SQR       (MIN_DISTANCE * MIN_DISTANCE)
#define TURN_OFF                0x00000100 /* G2SURFACEFLAG_NODESCENDANTS */
#define SURFACE_OFF             0x00000002 /* G2SURFACEFLAG_OFF */
#define LEFT_ARM_HEALTH          40
#define RIGHT_ARM_HEALTH         40

extern void G_SoundOnEnt(gentity_t *ent, int channel, const char *soundPath);

void NPC_ATST_Precache(void)
{
    G_SoundIndex("sound/chars/atst/atst_damaged1");
    G_SoundIndex("sound/chars/atst/atst_damaged2");
    WP_PrecacheATSTVehicleWeapons();
    G_EffectIndex("env/med_explode2");
    G_EffectIndex("blaster/smoke_bolton");
    G_EffectIndex("explosions/droidexplosion1");
}

static qboolean ATST_EnsureBolts(void)
{
    static const char *tags[] = {"*flash1", "*flash2", "*flash3", "*flash4"};
    int i;

    /* This query takes the address of the instance pointer. Passing the
     * instance itself makes the renderer read model data as a pointer. */
    if (!NPC || !NPCInfo || !NPC->client || !NPC->ghoul2 ||
        !trap_G2API_HasGhoul2ModelOnIndex(&NPC->ghoul2, 0))
        return qfalse;
    if (NPCInfo->atstBoltModel != NPC->ghoul2)
    {
        for (i = 0; i < 4; ++i)
            NPCInfo->atstMuzzles[i] = trap_G2API_AddBolt(NPC->ghoul2, 0, tags[i]);
        NPC->client->renderInfo.headBolt = trap_G2API_AddBolt(NPC->ghoul2, 0, "*head");
        NPCInfo->atstBoltModel = NPC->ghoul2;
    }
    return qtrue;
}

typedef enum
{
    ATST_FIRE_MAIN = 0,
    ATST_FIRE_SIDE_BLASTER,
    ATST_FIRE_SIDE_ROCKET
} atstFireMode_t;

static qboolean ATST_SurfaceIntact(gentity_t *self, const char *surface)
{
    int status;
    if (!self || !self->ghoul2 ||
        !trap_G2API_HasGhoul2ModelOnIndex(&self->ghoul2, 0))
        return qfalse;
    status = trap_G2API_GetSurfaceRenderStatus(self->ghoul2, 0, surface);
    return status >= 0 && !(status & (TURN_OFF | SURFACE_OFF));
}

static qboolean ATST_FireWeapon(int muzzleNum)
{
    mdxaBone_t matrix;
    vec3_t start, dir, target, rootAngles;
    int bolt;

    if (muzzleNum < 0 || muzzleNum >= 4 || !ATST_EnsureBolts() || !NPC->enemy)
        return qfalse;
    bolt = NPCInfo->atstMuzzles[muzzleNum];
    /* G_G2NPCAngles and cgame keep the walker root upright and apply pitch to
     * thoracic. Using currentAngles here would pitch the entire tall model a
     * second time and move the muzzle away from the visible head cannon. */
    VectorSet(rootAngles, 0.0f, NPC->client->ps.viewangles[YAW], 0.0f);
    if (bolt < 0 || !trap_G2API_GetBoltMatrix(NPC->ghoul2, 0, bolt, &matrix,
        rootAngles, NPC->r.currentOrigin, level.time, NULL, NPC->modelScale))
        return qfalse;

    BG_GiveMeVectorFromMatrix(&matrix, ORIGIN, start);
    CalcEntitySpot(NPC->enemy, SPOT_HEAD, target);
    /* The vehicle adapter checks the actual projectile bounds from this barrel,
     * including walls and friendly blockers, before emitting any shot/flash. */
    if (!WP_FireATSTVehicleWeapon(NPC, start, target, muzzleNum))
        return qfalse;

    VectorSubtract(target, start, dir);
    VectorNormalize(dir);
    VectorCopy(start, NPC->client->renderInfo.muzzlePoint);
    VectorCopy(dir, NPC->client->renderInfo.muzzleDir);
    NPC->client->renderInfo.mPCalcTime = level.time;
    return qtrue;
}

static qboolean ATST_FireMain(void)
{
    const int muzzleNum = NPC->count > 0 ? 0 : 1;
    /* OpenJK alternates the front barrels. An obstructed or missing barrel must
     * not consume a shot or change the next successful shot's sequence. */
    if (!ATST_FireWeapon(muzzleNum))
        return qfalse;
    NPC->count = muzzleNum == 0 ? 0 : 1;
    return qtrue;
}

static qboolean ATST_FireSideBlaster(void)
{
    return ATST_SurfaceIntact(NPC, "head_light_blaster_cann") && ATST_FireWeapon(2);
}

static qboolean ATST_FireSideRocket(void)
{
    return ATST_SurfaceIntact(NPC, "head_concussion_charger") && ATST_FireWeapon(3);
}

static void ATST_DamageEffects(gentity_t *self, const char *tag)
{
    mdxaBone_t matrix;
    vec3_t origin, direction, rootAngles;
    const int bolt = trap_G2API_AddBolt(self->ghoul2, 0, tag);
    VectorSet(rootAngles, 0.0f, self->client->ps.viewangles[YAW], 0.0f);
    if (bolt < 0 || !trap_G2API_GetBoltMatrix(self->ghoul2, 0, bolt, &matrix,
        rootAngles, self->r.currentOrigin, level.time, NULL, self->modelScale))
        return;
    BG_GiveMeVectorFromMatrix(&matrix, ORIGIN, origin);
    BG_GiveMeVectorFromMatrix(&matrix, NEGATIVE_Y, direction);
    G_PlayEffectID(G_EffectIndex("env/med_explode2"), origin, direction);
    if (!G_PlayBoltedEffect(G_EffectIndex("blaster/smoke_bolton"), self, tag))
        G_PlayEffectID(G_EffectIndex("blaster/smoke_bolton"), origin, direction);
}

/*
-------------------------
G_ATSTCheckPain

Called by NPC's and player in an ATST
-------------------------
*/

void G_ATSTCheckPain(gentity_t *self, gentity_t *other, int damage)
{
    const char *surface, *tag;
    const int hitLoc = gPainHitLoc;
    (void)other;
    (void)damage;

    if (!self)
        return;
    G_SoundOnEnt(self, CHAN_LESS_ATTEN, (rand() & 1) ?
        "sound/chars/atst/atst_damaged1" : "sound/chars/atst/atst_damaged2");

    /* Vehicles retain their vehicle damage system. Only the campaign NPC uses
     * OpenJK's accumulated side-cannon damage and replicated surface removal. */
    if (!self->client || self->client->NPC_class != CLASS_ATST || self->m_pVehicle)
        return;
    if (hitLoc == HL_ARM_LT && self->locationDamage[HL_ARM_LT] > LEFT_ARM_HEALTH)
    {
        surface = "head_light_blaster_cann";
        tag = "*flash3";
    }
    else if (hitLoc == HL_ARM_RT && self->locationDamage[HL_ARM_RT] > RIGHT_ARM_HEALTH)
    {
        surface = "head_concussion_charger";
        tag = "*flash4";
    }
    else
        return;

    if (ATST_SurfaceIntact(self, surface))
    {
        ATST_DamageEffects(self, tag);
        NPC_SetSurfaceOnOff(self, surface, TURN_OFF);
    }
}
/*
-------------------------
NPC_ATST_Pain
-------------------------
*/
void NPC_ATST_Pain(gentity_t *self, gentity_t *attacker, int damage) 
{
	G_ATSTCheckPain( self, attacker, damage );
	NPC_Pain( self, attacker, damage );
}

/*
-------------------------
ATST_Hunt
-------------------------`
*/
void ATST_Hunt( qboolean visible, qboolean advance )
{
	if ( !NPC || !NPCInfo )
	{
		return;
	}

	if (visible && !advance && !trap_ICARUS_TaskIDPending(NPC, TID_MOVE_NAV))
		return;

	if ( NPCInfo->goalEntity == NULL )
	{
		NPCInfo->goalEntity = NPC->enemy;
	}
	NPCInfo->combatMove = qtrue;
	NPC_MoveToGoal( qtrue );
}

/*
-------------------------
ATST_Ranged
-------------------------
*/
static void ATST_Ranged( qboolean visible, qboolean advance, atstFireMode_t fireMode )
{
	vec3_t toEnemy;
	VectorSubtract(NPC->enemy->r.currentOrigin, NPC->r.currentOrigin, toEnemy);
	if ( TIMER_Done(NPC, "atkDelay") && visible && !(NPCInfo->scriptFlags & SCF_DONT_FIRE) &&
		!(NPC->enemy->flags & FL_DONT_SHOOT) && fabsf(AngleDelta(vectoyaw(toEnemy), NPC->client->ps.viewangles[YAW])) <= 32.0f )
	{
		qboolean fired;
		if (fireMode == ATST_FIRE_SIDE_ROCKET)
			fired = ATST_FireSideRocket();
		else if (fireMode == ATST_FIRE_SIDE_BLASTER)
			fired = ATST_FireSideBlaster();
		else
			fired = ATST_FireMain();
		if (fired) {
            /* The vehicle adapter emitted the shot already. Do not also ask
             * humanoid pmove to fire the NPC's (intentionally empty) weapon. */
			TIMER_Set(NPC, "atkDelay", Q_irand(500, 3000));
		} else {
			TIMER_Set(NPC, "atkDelay", 220);
		}
	}

	if ( NPCInfo->scriptFlags & SCF_CHASE_ENEMIES )
	{
		ATST_Hunt( visible, advance );
	}
}

/*
-------------------------
ATST_Attack
-------------------------
*/
void ATST_Attack( void )
{
	qboolean blasterIntact, chargerIntact;
	float distance;
	distance_e distRate;
	qboolean visible, advance;
	atstFireMode_t fireMode = ATST_FIRE_MAIN;

	if ( !NPC || !NPCInfo || !NPC->client )
	{
		return;
	}
	if ( NPC_CheckEnemyExt( qfalse ) == qfalse || !NPC->enemy )
	{
		NPC->enemy = NULL;
		return;
	}

	if (!ATST_EnsureBolts())
	{
		return;
	}
	/* Restore SP control: the normal NPC facing code drives the AT-ST.  Do not
	 * zero the model's look ranges or force an independent custom body yaw. */
	NPC_FaceEnemy( qtrue );

	/* Keep the unsupported SP-only weapon indices out of MP playerState/client
	 * weaponInfo arrays.  Weapon selection below is represented by fireMode. */
	if (NPC->client->ps.weapon != WP_NONE)
		NPC_ChangeWeapon(WP_NONE);

	distance = DistanceHorizontalSquared( NPC->r.currentOrigin, NPC->enemy->r.currentOrigin );
	distRate = ( distance > MIN_MELEE_RANGE_SQR ) ? DIST_LONG : DIST_MELEE;
	visible = NPC_ClearLOS4( NPC->enemy );
	advance = (qboolean)( distance > MIN_DISTANCE_SQR );

	if ( !visible && ( NPCInfo->scriptFlags & SCF_CHASE_ENEMIES ) )
	{
		ATST_Hunt( visible, advance );
		return;
	}

	if ( distRate == DIST_LONG )
	{
		/* Exactly mirror vanilla SP's side-weapon selection: *flash3 is the light
		 * blaster and *flash4 is the concussion launcher. */
        blasterIntact = ATST_SurfaceIntact(NPC, "head_light_blaster_cann");
        chargerIntact = ATST_SurfaceIntact(NPC, "head_concussion_charger");

        if (blasterIntact && chargerIntact)
		{
			fireMode = Q_irand( 0, 1 ) ? ATST_FIRE_SIDE_ROCKET : ATST_FIRE_SIDE_BLASTER;
		}
		else if (blasterIntact)
		{
			fireMode = ATST_FIRE_SIDE_BLASTER;
		}
		else if (chargerIntact)
		{
			fireMode = ATST_FIRE_SIDE_ROCKET;
		}
		else
		{
			if (NPCInfo->scriptFlags & SCF_CHASE_ENEMIES)
				ATST_Hunt(visible, advance);
			return;
		}
	}

	ATST_Ranged( visible, advance, fireMode );
}

/*
-------------------------
ATST_Patrol
-------------------------
*/
void ATST_Patrol( void )
{
	/* Scripted walker routes (for example Artus Topside) deliberately ignore
	 * enemies until their navgoals finish. The generic stealth scan does not
	 * enforce this script flag, so do not let it interrupt that route. */
	if ( !(NPCInfo->scriptFlags & SCF_IGNORE_ENEMIES) && NPC_CheckPlayerTeamStealth() )
	{
		NPC_UpdateAngles( qtrue, qtrue );
		return;
	}

	if ( !NPC->enemy && UpdateGoal() )
	{
		ucmd.buttons |= BUTTON_WALKING;
		NPC_MoveToGoal( qtrue );
		NPC_UpdateAngles( qtrue, qtrue );
	}
}

/*
-------------------------
ATST_Idle
-------------------------
*/
void ATST_Idle( void )
{
	NPC_BSIdle();
	NPC_SetAnim( NPC, SETANIM_BOTH, BOTH_STAND1, SETANIM_FLAG_NORMAL );
}

/*
-------------------------
NPC_BSDroid_Default
-------------------------
*/
void NPC_BSATST_Default( void )
{
    if (!NPC || !NPCInfo || !NPC->client)
        return;
    /* Preserve OpenJK's scripted idle/patrol distinction. An idle or cinematic
     * walker must not acquire an enemy merely because its AI tick ran. */

	if ( NPC->enemy )
	{
		if ((NPCInfo->scriptFlags & SCF_CHASE_ENEMIES) && !trap_ICARUS_TaskIDPending(NPC, TID_MOVE_NAV))
		{
			NPCInfo->goalEntity = NPC->enemy;
		}
		ATST_Attack();
	}
	else if ( NPCInfo->scriptFlags & SCF_LOOK_FOR_ENEMIES )
	{
		ATST_Patrol();
	} 
	else
	{
		ATST_Idle();
	}
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_NPC_AI_Atst
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_NPC_AI_Atst
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
