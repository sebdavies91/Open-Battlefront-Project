#include "g_headers.h"
#include "bg_vehicles.h"
#include "b_local.h"
#include "../ghoul2/g2.h"

extern void G_SetEnemy( gentity_t *self, gentity_t *enemy );
extern void WP_CalcVehMuzzle(gentity_t *ent, int muzzleNum);
extern gentity_t *WP_FireVehicleWeapon( gentity_t *ent, vec3_t start, vec3_t dir, vehWeaponInfo_t *vehWeapon, qboolean alt_fire, qboolean isTurretWeap );

extern void G_VehMuzzleFireFX( gentity_t *ent, gentity_t *broadcaster, int muzzlesFired );
extern float g_cullDistance;
extern void WP_GetVehicleCamPos( gentity_t *ent, gentity_t *pilot, vec3_t camPos );

/*
 * Open Battlefront Project R110: converge a pilot-controlled articulated
 * turret shot on the same world-space point used by the dynamic crosshair.
 *
 * R109 made the T3-B crosshair trace from the averaged rotated turret
 * muzzles.  The projectile, however, still left one individual muzzle along
 * that muzzle's parallel forward vector.  With twin offset barrels this can
 * leave the bolt visibly beside the crosshair, especially at short range.
 *
 * Reconstruct the R109 crosshair ray on the server from the same turret
 * muzzles, trace it to the server cull distance, then converge the active
 * muzzle on that exact aim point.  This only runs for the negative-passenger
 * pilot turret path below; ordinary vehicle weapons and AI/passenger turrets
 * are unchanged.
 */
static void VEH_TurretAimShotAtPilotCrosshair( Vehicle_t *pVeh, gentity_t *parent,
                                    turretStats_t *turretStats, int curMuzzle,
                                    const vec3_t shotStart, vec3_t shotDir )
{
    gentity_t *pilot;
    vec3_t crosshairStart, crosshairDir;
    vec3_t traceEnd, aimPoint;
    trace_t trace;
    float traceDist;

    if ( !pVeh || !parent || !turretStats
        || curMuzzle < 0 || curMuzzle >= MAX_VEHICLE_MUZZLES )
    {
        return;
    }

    pilot = (gentity_t *)pVeh->m_pPilot;
    if ( !pilot || !pilot->client || pilot->health <= 0 )
    {
        VectorCopy( pVeh->m_vMuzzleDir[curMuzzle], shotDir );
        return;
    }

    /*
     * Open Battlefront Project Khetanna V10 / generic pilot-turret correction:
     *
     * The reticle is a camera-space target.  R110 reconstructed the target from
     * the articulated muzzle ray itself, which is only visually equivalent on
     * compact vehicles.  On a very long vehicle the third-person camera can be
     * hundreds of units away from the physical cannon, so the two parallel rays
     * hit noticeably different points.
     *
     * Reconstruct the server camera origin and use the pilot's current view as
     * the centre-screen ray.  Trace THAT ray to obtain the world point under the
     * crosshair, then converge the real Ghoul2 muzzle on that point.  This stays
     * generic for every negative-passenger pilot turret and contains no vehicle
     * name check.
     */
    WP_GetVehicleCamPos( parent, pilot, crosshairStart );
    AngleVectors( pilot->client->ps.viewangles, crosshairDir, NULL, NULL );
    if ( VectorNormalize( crosshairDir ) <= 0.0f )
    {
        VectorCopy( pVeh->m_vMuzzleDir[curMuzzle], shotDir );
        return;
    }

    traceDist = ( g_cullDistance > 0.0f ) ? g_cullDistance : 12000.0f;
    VectorMA( crosshairStart, traceDist, crosshairDir, traceEnd );
    trap_Trace( &trace, crosshairStart, vec3_origin, vec3_origin, traceEnd,
        parent->s.number, CONTENTS_SOLID | CONTENTS_BODY );

    if ( !trace.allsolid && !trace.startsolid && trace.fraction < 1.0f )
    {
        VectorCopy( trace.endpos, aimPoint );
    }
    else
    {
        VectorCopy( traceEnd, aimPoint );
    }

    VectorSubtract( aimPoint, shotStart, shotDir );
    if ( VectorNormalize( shotDir ) <= 0.0f )
    {
        VectorCopy( pVeh->m_vMuzzleDir[curMuzzle], shotDir );
    }
}

/* R83: match a human passenger gunner's two-barrel crosshair to the
 * projectile from the actual firing muzzle.  The client computes its reticle
 * from the AVERAGE of all valid turret muzzles.  Preserve that convention
 * (including rotation) here; do not affect AI or pilot-turret volleys. */
static void VEH_PassengerTurretShotDirection( Vehicle_t *pVeh, gentity_t *parent,
    turretStats_t *stats, const vec3_t shotStart, vec3_t shotDir )
{
    vec3_t avgPos = {0.0f, 0.0f, 0.0f};
    vec3_t avgDir = {0.0f, 0.0f, 0.0f};
    vec3_t rayEnd, target;
    trace_t tr;
    int i, count = 0;
    float dist;

    if ( !pVeh || !parent || !stats ) return;
    for ( i = 0; i < MAX_VEHICLE_TURRET_MUZZLES; i++ )
    {
        int m = stats->iMuzzle[i] - 1;
        if ( m < 0 || m >= MAX_VEHICLE_MUZZLES || pVeh->m_iMuzzleTag[m] == -1 ) continue;
        pVeh->m_iMuzzleTime[m] = 0; /* bone may have just rotated */
        WP_CalcVehMuzzle( parent, m );
        VectorAdd( avgPos, pVeh->m_vMuzzlePos[m], avgPos );
        VectorAdd( avgDir, pVeh->m_vMuzzleDir[m], avgDir );
        count++;
    }
    if ( count == 0 || VectorNormalize( avgDir ) <= 0.0f ) return;
    VectorScale( avgPos, 1.0f / (float)count, avgPos );
    dist = (g_cullDistance > 0.0f) ? g_cullDistance : 12000.0f;
    VectorMA( avgPos, dist, avgDir, rayEnd );
    trap_Trace( &tr, avgPos, vec3_origin, vec3_origin, rayEnd,
        parent->s.number, CONTENTS_SOLID | CONTENTS_BODY );
    if ( tr.allsolid || tr.startsolid ) VectorCopy( rayEnd, target );
    else VectorCopy( tr.endpos, target );
    VectorSubtract( target, shotStart, shotDir );
    if ( VectorNormalize( shotDir ) <= 0.0f ) VectorCopy( avgDir, shotDir );
}

//-----------------------------------------------------
void VEH_TurretCheckFire( Vehicle_t *pVeh, 
						 gentity_t *parent,
						 //gentity_t *turretEnemy,
						 turretStats_t *turretStats, 
						 vehWeaponInfo_t *vehWeapon, 
						 int turretNum, int curMuzzle )
{
	if ( !pVeh || !parent || !turretStats || !vehWeapon )
	{
		return;
	}
	if ( turretNum < 0 || turretNum >= MAX_VEHICLE_TURRETS )
	{
		return;
	}
	if ( curMuzzle < 0 || curMuzzle >= MAX_VEHICLE_MUZZLES )
	{
		return;
	}

	// if it's time to fire and we have an enemy, then gun 'em down!  pushDebounce time controls next fire time
	if ( pVeh->m_iMuzzleTag[curMuzzle] == -1 )
	{//invalid muzzle?
		return;
	}	if ( pVeh->m_iMuzzleWait[curMuzzle] >= level.time )
	{//can't fire yet
		return;
	}

	if ( pVeh->turretStatus[turretNum].ammo < vehWeapon->iAmmoPerShot )
	{//no ammo, can't fire
		return;
	}
	
	//if ( turretEnemy )
	{
		//FIXME: check to see if I'm aiming generally where I want to
		int nextMuzzle = 0, muzzlesFired = (1<<curMuzzle);
		gentity_t *missile;
		WP_CalcVehMuzzle( parent, curMuzzle );

		/* Passenger-controlled turrets converge at the reticle.  AI still
		 * uses its physical muzzle aim and lead (never camera auto-aim). */
		{
			vec3_t shotDir;
			VectorCopy( pVeh->m_vMuzzleDir[curMuzzle], shotDir );
			if ( turretStats->passengerNum > 0
				&& turretStats->passengerNum <= pVeh->m_iNumPassengers
				&& turretStats->passengerNum <= pVeh->m_pVehicleInfo->maxPassengers )
			{
				gentity_t *gunner = (gentity_t *)pVeh->m_ppPassengers[turretStats->passengerNum - 1];
				if ( gunner && gunner->client && gunner->health > 0 )
				{
					VEH_PassengerTurretShotDirection( pVeh, parent, turretStats,
						pVeh->m_vMuzzlePos[curMuzzle], shotDir );
				}
			}
			missile = WP_FireVehicleWeapon( parent, pVeh->m_vMuzzlePos[curMuzzle], shotDir,
				vehWeapon, (turretNum!=0), qtrue );
		}


		//play the weapon's muzzle effect if we have one
		G_VehMuzzleFireFX(parent, missile, muzzlesFired );

		//take the ammo away
		pVeh->turretStatus[turretNum].ammo -= vehWeapon->iAmmoPerShot;
		//toggle to the next muzzle on this turret, if there is one
		nextMuzzle = ((curMuzzle+1)==pVeh->m_pVehicleInfo->turret[turretNum].iMuzzle[0])?pVeh->m_pVehicleInfo->turret[turretNum].iMuzzle[1]:pVeh->m_pVehicleInfo->turret[turretNum].iMuzzle[0];
		if ( nextMuzzle )
		{//a valid muzzle to toggle to
			pVeh->turretStatus[turretNum].nextMuzzle = nextMuzzle-1;//-1 because you type muzzles 1-10 in the .veh file
		}
			// add delay to the next muzzle so it doesn't fire right away on the next frame.
			// Be defensive: nextMuzzle can be stale/invalid if the .veh is misconfigured
			// or if we're in an unexpected state.
			{
				int delayMuzzle = pVeh->turretStatus[turretNum].nextMuzzle;
				if ( delayMuzzle < 0 || delayMuzzle >= MAX_VEHICLE_MUZZLES )
				{
					delayMuzzle = curMuzzle;
				}
				if ( delayMuzzle >= 0 && delayMuzzle < MAX_VEHICLE_MUZZLES )
				{
					pVeh->m_iMuzzleWait[delayMuzzle] = level.time + turretStats->iDelay;
				}
			}
	}
}

void VEH_TurretAnglesToEnemy( Vehicle_t *pVeh, int curMuzzle, float fSpeed, gentity_t *turretEnemy, qboolean bAILead, vec3_t desiredAngles )
{
	vec3_t	enemyDir, org;
	VectorCopy( turretEnemy->r.currentOrigin, org );
	if ( bAILead && fSpeed > 1.0f )
	{//we want to lead them a bit
		vec3_t diff, velocity;
		float dist;
		VectorSubtract( org, pVeh->m_vMuzzlePos[curMuzzle], diff );
		dist = VectorNormalize( diff );
		if ( turretEnemy->client )
		{
			VectorCopy( turretEnemy->client->ps.velocity, velocity );
		}
		else
		{
			VectorCopy( turretEnemy->s.pos.trDelta, velocity );
		}
		VectorMA( org, (dist/fSpeed), velocity, org );
	}

	//FIXME: this isn't quite right, it's aiming from the muzzle, not the center of the turret...
	VectorSubtract( org, pVeh->m_vMuzzlePos[curMuzzle], enemyDir );
	//Get the desired absolute, world angles to our target
	vectoangles( enemyDir, desiredAngles );
}

//-----------------------------------------------------
qboolean VEH_TurretAim( Vehicle_t *pVeh, 
						 gentity_t *parent, 
						 gentity_t *turretEnemy,
						 turretStats_t *turretStats, 
						 vehWeaponInfo_t *vehWeapon, 
						 int turretNum, int curMuzzle, vec3_t desiredAngles )
//-----------------------------------------------------
{
	vec3_t	curAngles, addAngles, newAngles, yawAngles, pitchAngles;
	float	aimCorrect = qfalse;

	WP_CalcVehMuzzle( parent, curMuzzle );
	//get the current absolute angles of the turret right now
	vectoangles( pVeh->m_vMuzzleDir[curMuzzle], curAngles );
	//subtract out the vehicle's angles to get the relative alignment
	AnglesSubtract( curAngles, pVeh->m_vOrientation, curAngles );

	if ( turretEnemy )
	{
		aimCorrect = qtrue;
		// ...then we'll calculate what new aim adjustments we should attempt to make this frame
		// Aim at enemy
		VEH_TurretAnglesToEnemy( pVeh, curMuzzle, vehWeapon->fSpeed, turretEnemy, turretStats->bAILead, desiredAngles ); 
	}
	//subtract out the vehicle's angles to get the relative desired alignment
	AnglesSubtract( desiredAngles, pVeh->m_vOrientation, desiredAngles );
	//Now clamp the desired relative angles
	//clamp yaw
	desiredAngles[YAW] = AngleNormalize180( desiredAngles[YAW] );
	if ( pVeh->m_pVehicleInfo->turret[turretNum].yawClampLeft
		&& desiredAngles[YAW] > pVeh->m_pVehicleInfo->turret[turretNum].yawClampLeft )
	{
		aimCorrect = qfalse;
		desiredAngles[YAW] = pVeh->m_pVehicleInfo->turret[turretNum].yawClampLeft;
	}
	if ( pVeh->m_pVehicleInfo->turret[turretNum].yawClampRight
		&& desiredAngles[YAW] < pVeh->m_pVehicleInfo->turret[turretNum].yawClampRight )
	{
		aimCorrect = qfalse;
		desiredAngles[YAW] = pVeh->m_pVehicleInfo->turret[turretNum].yawClampRight;
	}
	//clamp pitch
	desiredAngles[PITCH] = AngleNormalize180( desiredAngles[PITCH] );
	if ( pVeh->m_pVehicleInfo->turret[turretNum].pitchClampDown
		&& desiredAngles[PITCH] > pVeh->m_pVehicleInfo->turret[turretNum].pitchClampDown )
	{
		aimCorrect = qfalse;
		desiredAngles[PITCH] = pVeh->m_pVehicleInfo->turret[turretNum].pitchClampDown;
	}
	if ( pVeh->m_pVehicleInfo->turret[turretNum].pitchClampUp
		&& desiredAngles[PITCH] < pVeh->m_pVehicleInfo->turret[turretNum].pitchClampUp )
	{
		aimCorrect = qfalse;
		desiredAngles[PITCH] = pVeh->m_pVehicleInfo->turret[turretNum].pitchClampUp;
	}
	//Now get the offset we want from our current relative angles
	AnglesSubtract( desiredAngles, curAngles, addAngles );
	//Now cap the addAngles for our fTurnSpeed
	if ( addAngles[PITCH] > turretStats->fTurnSpeed )
	{
		//aimCorrect = qfalse;//???
		addAngles[PITCH] = turretStats->fTurnSpeed;
	}
	else if ( addAngles[PITCH] < -turretStats->fTurnSpeed )
	{
		//aimCorrect = qfalse;//???
		addAngles[PITCH] = -turretStats->fTurnSpeed;
	}
	if ( addAngles[YAW] > turretStats->fTurnSpeed )
	{
		//aimCorrect = qfalse;//???
		addAngles[YAW] = turretStats->fTurnSpeed;
	}
	else if ( addAngles[YAW] < -turretStats->fTurnSpeed )
	{
		//aimCorrect = qfalse;//???
		addAngles[YAW] = -turretStats->fTurnSpeed;
	}
	//Now add the additional angles back in to our current relative angles
	//FIXME: add some AI aim error randomness...?
	newAngles[PITCH] = AngleNormalize180( curAngles[PITCH]+addAngles[PITCH] );
	newAngles[YAW] = AngleNormalize180( curAngles[YAW]+addAngles[YAW] );
	//Now set the bone angles to the new angles
	//set yaw
	if ( turretStats->yawBone )
	{
		VectorClear( yawAngles );
		yawAngles[turretStats->yawAxis] = newAngles[YAW];
		NPC_SetBoneAngles( parent, turretStats->yawBone, yawAngles );
	}
	//set pitch
	if ( turretStats->pitchBone )
	{
		VectorClear( pitchAngles );
		pitchAngles[turretStats->pitchAxis] = newAngles[PITCH];
		NPC_SetBoneAngles( parent, turretStats->pitchBone, pitchAngles );
	}
	//force muzzle to recalc next check
	pVeh->m_iMuzzleTime[curMuzzle] = 0;

	return aimCorrect;
}

//-----------------------------------------------------
static qboolean VEH_TurretFindEnemies( Vehicle_t *pVeh, 
						 gentity_t *parent, 
						 turretStats_t *turretStats, 
						 int turretNum, int curMuzzle )
//-----------------------------------------------------
{
	qboolean	found = qfalse;
	int			i, count;
	float		bestDist = turretStats->fAIRange * turretStats->fAIRange;
	float		enemyDist;
	vec3_t		enemyDir, org, org2;
	qboolean	foundClient = qfalse;
	gentity_t	*entity_list[MAX_GENTITIES], *target, *bestTarget = NULL;

	WP_CalcVehMuzzle( parent, curMuzzle );
	VectorCopy( pVeh->m_vMuzzlePos[curMuzzle], org2 );

	count = G_RadiusList( org2, turretStats->fAIRange, parent, qtrue, entity_list );

	for ( i = 0; i < count; i++ )
	{
		trace_t	tr;
		target = entity_list[i];

		if ( target == parent 
			|| !target->takedamage 
			|| target->health <= 0 
			|| ( target->flags & FL_NOTARGET ))
		{
			continue;
		}
		if ( !target->client )
		{// only attack clients
			if ( !(target->flags&FL_BBRUSH)//not a breakable brush
				|| !target->takedamage//is a bbrush, but invincible
				|| (target->NPC_targetname&&parent->targetname&&Q_stricmp(target->NPC_targetname,parent->targetname)!=0) )//not in invicible bbrush, but can only be broken by an NPC that is not me
			{
				if ( target->s.weapon == WP_TURRET
					&& target->classname
					&& Q_strncmp( "misc_turret", target->classname, 11 ) == 0 )
				{//these guys we want to shoot at
				}
				else
				{
					continue;
				}
			}
			//else: we will shoot at bbrushes!
		}
		else if ( target->client->sess.sessionTeam == TEAM_SPECTATOR )
		{
			continue;
		}
		if ( target == ((gentity_t*)pVeh->m_pPilot)
			|| target->r.ownerNum == parent->s.number )
		{//don't get angry at my pilot or passengers?
			continue;
		}
		if ( parent->client
			&& parent->client->sess.sessionTeam )
		{
			if ( target->client )
			{
				if ( target->client->sess.sessionTeam == parent->client->sess.sessionTeam )
				{ 
					// A bot/client/NPC we don't want to shoot
					continue;
				}
			}
			else if ( target->teamnodmg == parent->client->sess.sessionTeam )
			{//some other entity that's allied with us
				continue;
			}
		}
		if ( !trap_InPVS( org2, target->r.currentOrigin ))
		{
			continue;
		}

		VectorCopy( target->r.currentOrigin, org );

		trap_Trace( &tr, org2, NULL, NULL, org, parent->s.number, MASK_SHOT );

		if ( tr.entityNum == target->s.number
			|| (!tr.allsolid && !tr.startsolid && tr.fraction == 1.0 ) )
		{
			// Only acquire if have a clear shot, Is it in range and closer than our best?
			VectorSubtract( target->r.currentOrigin, org2, enemyDir );
			enemyDist = VectorLengthSquared( enemyDir );

			if ( enemyDist < bestDist || (target->client && !foundClient))// all things equal, keep current
			{
				bestTarget = target;
				bestDist = enemyDist;
				found = qtrue;
				if ( target->client )
				{//prefer clients over non-clients
					foundClient = qtrue;
				}
			}
		}
	}

	if ( found )
	{
		pVeh->turretStatus[turretNum].enemyEntNum = bestTarget->s.number;
	}

	return found;
}


// Open Battlefront Project: single-seat pilot-controlled articulated turret.
// A negative passengerNum means the vehicle pilot controls the turret bones.
// Use the stored Ghoul2 bone angles as feedback so normal weapon/crosshair
// correction cannot make a single-seat pilot turret appear fixed.
static qboolean VEH_TurretGetStoredBoneAngle( gentity_t *parent, const char *boneName, int axis, float *angle )
{
	int boneIndex;

	if ( !parent || !boneName || !boneName[0] || !angle || axis < 0 || axis > 2 )
	{
		return qfalse;
	}

	boneIndex = G_BoneIndex( boneName );
	if ( boneIndex <= 0 )
	{
		return qfalse;
	}

	if ( parent->s.boneIndex1 == boneIndex )
	{
		*angle = parent->s.boneAngles1[axis];
		return qtrue;
	}
	if ( parent->s.boneIndex2 == boneIndex )
	{
		*angle = parent->s.boneAngles2[axis];
		return qtrue;
	}
	if ( parent->s.boneIndex3 == boneIndex )
	{
		*angle = parent->s.boneAngles3[axis];
		return qtrue;
	}
	if ( parent->s.boneIndex4 == boneIndex )
	{
		*angle = parent->s.boneAngles4[axis];
		return qtrue;
	}

	return qfalse;
}

static float VEH_TurretStepAngle( float current, float desired, float turnSpeed )
{
	float delta = AngleSubtract( desired, current );

	if ( turnSpeed <= 0.0f )
	{
		return desired;
	}
	if ( delta > turnSpeed )
	{
		delta = turnSpeed;
	}
	else if ( delta < -turnSpeed )
	{
		delta = -turnSpeed;
	}

	return AngleNormalize180( current + delta );
}

/*
 * MTT v20 complete model rebuild.
 *
 * The two genuine Pandemic front mounts have symmetrical bind directions.
 * Turret 0 remains on the proven generic A5/T1-B controller; this helper only
 * copies its FINAL stored yaw/pitch pose to turret 1 before the four-muzzle
 * primary volley.  There is no second input, camera or muzzle-feedback loop.
 */
static void VEH_MTTMirrorSecondaryFromPrimary( Vehicle_t *pVeh, gentity_t *parent )
{
	turretStats_t *primary;
	turretStats_t *secondary;
	float yaw = 0.0f;
	float pitch = 0.0f;
	vec3_t angles;
	int i;

	if ( !pVeh || !parent || !pVeh->m_pVehicleInfo || !pVeh->m_pVehicleInfo->name
		|| Q_stricmp( pVeh->m_pVehicleInfo->name, "mtt" ) )
	{
		return;
	}

	primary = &pVeh->m_pVehicleInfo->turret[0];
	secondary = &pVeh->m_pVehicleInfo->turret[1];
	if ( secondary->passengerNum >= 0 || secondary->iWeapon <= VEH_WEAPON_BASE )
	{
		return;
	}

	if ( primary->yawBone && secondary->yawBone
		&& primary->yawAxis >= 0 && primary->yawAxis < 3
		&& secondary->yawAxis >= 0 && secondary->yawAxis < 3
		&& VEH_TurretGetStoredBoneAngle( parent, primary->yawBone, primary->yawAxis, &yaw ) )
	{
		VectorClear( angles );
		angles[secondary->yawAxis] = yaw;
		NPC_SetBoneAngles( parent, secondary->yawBone, angles );
	}

	if ( primary->pitchBone && secondary->pitchBone
		&& primary->pitchAxis >= 0 && primary->pitchAxis < 3
		&& secondary->pitchAxis >= 0 && secondary->pitchAxis < 3
		&& VEH_TurretGetStoredBoneAngle( parent, primary->pitchBone, primary->pitchAxis, &pitch ) )
	{
		VectorClear( angles );
		angles[secondary->pitchAxis] = pitch;
		NPC_SetBoneAngles( parent, secondary->pitchBone, angles );
	}

	for ( i = 0; i < MAX_VEHICLE_TURRET_MUZZLES; i++ )
	{
		int muzzle = secondary->iMuzzle[i] - 1;
		if ( muzzle >= 0 && muzzle < MAX_VEHICLE_MUZZLES )
		{
			pVeh->m_iMuzzleTime[muzzle] = 0;
		}
	}
}


/*
 * Open Battlefront Project R112: pilot-turret volley helper.
 *
 * The A5 Juggernaut has a four-laser primary battery (twin articulated top
 * turret + one fixed cannon on each side of the cockpit) and a twin
 * articulated rear rocket launcher.  Keep the crosshair defined by turret 1,
 * but converge every physical muzzle in a volley on that same world-space
 * point.  T1-B/T3-B retain their existing two-muzzle behavior because they do
 * not define extra weapMuzzle entries or a second pilot turret.
 */
/*
 * Open Battlefront Project R127: identify the R114 "same physical battery,
 * two projectile modes" configuration without treating every one-turret
 * vehicle as if its alternate weapon belonged to the central turret.
 *
 * AT-AA-style vehicles map additional ordinary weapMuzzle entries to the
 * turret PRIMARY weapon because all tubes are the same articulated battery.
 * T1-B/T3-B instead map their ordinary muzzles to the SECONDARY rocket weapon;
 * their central turret muzzles must therefore remain laser-only.
 */
static qboolean VEH_PilotTurretSharesSecondaryBattery( Vehicle_t *pVeh, int turretNum )
{
    turretStats_t *turretStats;
    int i;

    if ( !pVeh || !pVeh->m_pVehicleInfo
        || turretNum < 0 || turretNum >= MAX_VEHICLE_TURRETS )
    {
        return qfalse;
    }

    turretStats = &pVeh->m_pVehicleInfo->turret[turretNum];
    if ( turretStats->iWeapon <= VEH_WEAPON_BASE || turretStats->iWeapon >= MAX_VEH_WEAPONS )
    {
        return qfalse;
    }

    for ( i = 0; i < MAX_VEHICLE_MUZZLES; i++ )
    {
        if ( pVeh->m_pVehicleInfo->weapMuzzle[i] == turretStats->iWeapon )
        {
            return qtrue;
        }
    }

    return qfalse;
}

static qboolean VEH_PilotVolleyHasMuzzle( const int *muzzles, int count, int muzzle )
{
    int i;
    for ( i = 0; i < count; i++ )
    {
        if ( muzzles[i] == muzzle )
        {
            return qtrue;
        }
    }
    return qfalse;
}

/* R86: recover the five confirmed non-firing articulated top batteries only.
 * In particular, do NOT modify working AAC-1, MTT or Canderous turrets. */
static qboolean VEH_R86AffectedTopTurret( const Vehicle_t *pVeh )
{
    const char *name;
    if ( !pVeh || !pVeh->m_pVehicleInfo ) return qfalse;
    name = pVeh->m_pVehicleInfo->name;
    return name && ( !Q_stricmp( name, "t1b" )
        || !Q_stricmp( name, "t3b" )
        || !Q_stricmp( name, "t4b" )
        || !Q_stricmp( name, "a5juggernaut" )
        || !Q_stricmp( name, "a6juggernaut" ) );
}

static void VEH_PilotTurretFireVolley( Vehicle_t *pVeh, gentity_t *parent, gentity_t *pilot,
                                       int turretNum, int weaponNum, qboolean includeVehicleMuzzles )
{
    turretStats_t *turretStats;
    turretStats_t *aimTurretStats;
    vehWeaponInfo_t *vehWeapon;
    int vehWeaponIndex;
    int muzzles[MAX_VEHICLE_MUZZLES];
    int muzzleCount = 0;
    int i;
    int ammoCost;
    int shotDelay;
    int muzzlesFired = 0;
    qboolean sameTurretSecondary = qfalse;
    gentity_t *lastMissile = NULL;

    if ( !pVeh || !parent || !pilot || !pVeh->m_pVehicleInfo
        || turretNum < 0 || turretNum >= MAX_VEHICLE_TURRETS
        || weaponNum < 0 || weaponNum > 1 )
    {
        return;
    }

    turretStats = &pVeh->m_pVehicleInfo->turret[turretNum];

    /*
     * Open Battlefront Project R114: allow a ONE-turret vehicle to use the
     * same articulated physical battery for two projectile modes.  The AT-AA
     * uses primary fire for unguided flak and alternate fire for guided flak;
     * both modes must leave the same five elevated launcher tubes.
     *
     * Keep R112/R113 dual-turret vehicles unchanged.  If turret 1 is a real
     * negative-passenger pilot turret (A5 rear launcher), it remains the
     * authoritative secondary turret and this same-turret mode is disabled.
     */
    if ( weaponNum == 1 && turretNum == 0
        && VEH_PilotTurretSharesSecondaryBattery( pVeh, turretNum )
        && ( pVeh->m_pVehicleInfo->turret[1].iWeapon <= VEH_WEAPON_BASE
             || pVeh->m_pVehicleInfo->turret[1].iWeapon >= MAX_VEH_WEAPONS
             || pVeh->m_pVehicleInfo->turret[1].passengerNum >= 0 )
        && pVeh->m_pVehicleInfo->weapon[1].ID > VEH_WEAPON_BASE
        && pVeh->m_pVehicleInfo->weapon[1].ID < MAX_VEH_WEAPONS )
    {
        sameTurretSecondary = qtrue;
        vehWeaponIndex = pVeh->m_pVehicleInfo->weapon[1].ID;
    }
    else
    {
        /*
         * R112: the articulated turret definition is authoritative for its own
         * projectile type.  Fall back to the ordinary vehicle weapon slot only
         * for older one-turret definitions.  This keeps turret 2 independent of
         * the stock secondary-weapon dispatch path.
         */
        vehWeaponIndex = turretStats->iWeapon;
        if ( vehWeaponIndex <= VEH_WEAPON_BASE || vehWeaponIndex >= MAX_VEH_WEAPONS )
        {
            vehWeaponIndex = pVeh->m_pVehicleInfo->weapon[weaponNum].ID;
        }
    }
    if ( vehWeaponIndex <= VEH_WEAPON_BASE || vehWeaponIndex >= MAX_VEH_WEAPONS )
    {
        return;
    }
    vehWeapon = &g_vehWeaponInfo[vehWeaponIndex];

    /* Always include the two physical muzzles owned by this articulated turret. */
    for ( i = 0; i < MAX_VEHICLE_TURRET_MUZZLES; i++ )
    {
        int muzzle = turretStats->iMuzzle[i] - 1;
        if ( muzzle >= 0 && muzzle < MAX_VEHICLE_MUZZLES
            && !VEH_PilotVolleyHasMuzzle( muzzles, muzzleCount, muzzle ) )
        {
            muzzles[muzzleCount++] = muzzle;
        }
    }

    /*
     * Primary A5 side cannons are declared with ordinary weapMuzzle entries.
     * R112 folds those matching muzzles into the same pilot-turret salvo; the
     * stock vehicle path is suppressed for a weapon owned by a pilot turret.
     */
    if ( includeVehicleMuzzles )
    {
        for ( i = 0; i < MAX_VEHICLE_MUZZLES; i++ )
        {
            qboolean belongsToVolley =
                ( pVeh->m_pVehicleInfo->weapMuzzle[i] == vehWeaponIndex );

            /*
             * R114 AT-AA: the extra physical tubes (3..5) are registered to
             * the turret's primary projectile because a muzzle has only one
             * .veh weapon mapping.  When alt-fire selects the secondary guided
             * projectile, retain those SAME physical tubes in the volley.
             */
            if ( sameTurretSecondary
                && pVeh->m_pVehicleInfo->weapMuzzle[i] == turretStats->iWeapon )
            {
                belongsToVolley = qtrue;
            }

            if ( belongsToVolley
                && !VEH_PilotVolleyHasMuzzle( muzzles, muzzleCount, i )
                && muzzleCount < MAX_VEHICLE_MUZZLES )
            {
                muzzles[muzzleCount++] = i;
            }
        }
    }

    if ( muzzleCount <= 0 )
    {
        return;
    }

    /* R86: on the five affected heavy vehicles, one unregistered Ghoul2
     * barrel must not lock their whole linked battery permanently. Preserve
     * the linked firing rule for all valid physical muzzles and preserve the
     * original all-or-nothing behavior for other vehicle types. */
    if ( VEH_R86AffectedTopTurret( pVeh ) )
    {
        int valid = 0;
        for ( i = 0; i < muzzleCount; i++ )
        {
            if ( pVeh->m_iMuzzleTag[muzzles[i]] != -1 )
            {
                muzzles[valid++] = muzzles[i];
            }
        }
        muzzleCount = valid;
    }
    if ( muzzleCount <= 0 ) return;
    for ( i = 0; i < muzzleCount; i++ )
    {
        int muzzle = muzzles[i];
        if ( pVeh->m_iMuzzleTag[muzzle] == -1 || pVeh->m_iMuzzleWait[muzzle] >= level.time )
        {
            return;
        }
    }

    ammoCost = vehWeapon->iAmmoPerShot * muzzleCount;
    if ( pVeh->weaponStatus[weaponNum].ammo < ammoCost )
    {
        if ( pilot->s.number < MAX_CLIENTS )
        {
            G_AddEvent( pilot, EV_NOAMMO, weaponNum );
        }
        return;
    }

    /* Turret 0 defines the screen crosshair for pilot-controlled vehicles. */
    aimTurretStats = &pVeh->m_pVehicleInfo->turret[0];
    if ( !aimTurretStats->iAmmoMax || aimTurretStats->passengerNum >= 0 )
    {
        aimTurretStats = turretStats;
    }

    for ( i = 0; i < muzzleCount; i++ )
    {
        int muzzle = muzzles[i];
        vec3_t shotDir;

        pVeh->m_iMuzzleTime[muzzle] = 0;
        WP_CalcVehMuzzle( parent, muzzle );
        VectorCopy( pVeh->m_vMuzzleDir[muzzle], shotDir );
        if (!pVeh->m_pVehicleInfo->stationary)
            VEH_TurretAimShotAtPilotCrosshair( pVeh, parent, aimTurretStats, muzzle,
            pVeh->m_vMuzzlePos[muzzle], shotDir );

        lastMissile = WP_FireVehicleWeapon( parent,
            pVeh->m_vMuzzlePos[muzzle], shotDir, vehWeapon,
            (weaponNum == 1) ? qtrue : qfalse, qtrue );
        muzzlesFired |= (1 << muzzle);
        /* R114 same-turret alt-fire uses the secondary slot's own cadence. */
        shotDelay = ( sameTurretSecondary )
            ? pVeh->m_pVehicleInfo->weapon[weaponNum].delay
            : ((turretStats->iDelay > 0) ? turretStats->iDelay
                                         : pVeh->m_pVehicleInfo->weapon[weaponNum].delay);
        pVeh->m_iMuzzleWait[muzzle] = level.time + shotDelay;
    }

    pVeh->weaponStatus[weaponNum].ammo -= ammoCost;
    if ( pVeh->m_pParentEntity && ((gentity_t *)pVeh->m_pParentEntity)->client )
    {
        ((gentity_t *)pVeh->m_pParentEntity)->client->ps.ammo[weaponNum] =
            pVeh->weaponStatus[weaponNum].ammo;
    }

    if ( muzzlesFired )
    {
        G_VehMuzzleFireFX( parent, lastMissile, muzzlesFired );
    }
}


/* R86: the stock FireVehicleWeapon path suppresses a pilot-turret
 * weapon, expecting TurretThink to have consumed the input. On affected
 * tanks and Juggernauts that can silently discard primary-fire events.
 * Explicitly send them through the EXISTING articulated turret firing
 * routine. Per-muzzle waits prevent duplicate projectiles when Think also
 * receives the button in the same frame.
 *
 * A6 alt-fire is intentionally excluded: its a6_concussion turret is not
 * the same as the vehicle's ordinary rocket secondary, and the reported
 * concussion launcher already works. T1-B/T3-B rocket alt is also left in
 * the existing ordinary hull muzzle path. */
qboolean VEH_R86FireTopTurretWeaponEvent( Vehicle_t *pVeh, gentity_t *parent,
                                           qboolean altFire )
{
    gentity_t *pilot;
    turretStats_t *turret;
    int weaponNum = altFire ? 1 : 0;
    int turretNum = altFire ? 1 : 0;
    int id;
    const char *name;

    if ( !VEH_R86AffectedTopTurret( pVeh ) || !parent ) return qfalse;
    pilot = (gentity_t *)pVeh->m_pPilot;
    if ( !pilot || !pilot->client || pilot->health <= 0 ) return qfalse;
    name = pVeh->m_pVehicleInfo->name;

    if ( altFire )
    {
        /* A5 and T4-B have an independently articulated alt-fire turret.
         * On other affected vehicles stock secondary fire must be preserved. */
        if ( Q_stricmp( name, "a5juggernaut" )
          && Q_stricmp( name, "t4b" ) ) return qfalse;
    }
    id = pVeh->m_pVehicleInfo->weapon[weaponNum].ID;
    if ( id <= VEH_WEAPON_BASE || id >= MAX_VEH_WEAPONS ) return qfalse;
    turret = &pVeh->m_pVehicleInfo->turret[turretNum];
    if ( turret->iAmmoMax <= 0 || turret->passengerNum >= 0
        || turret->iWeapon != id ) return qfalse;

    VEH_PilotTurretFireVolley( pVeh, parent, pilot, turretNum,
                               weaponNum, altFire ? qfalse : qtrue );
    return qtrue;
}

/*
 * Open Battlefront Project R113: secondary pilot turret physical-follow path.
 *
 * A second turret can have a different rest direction from turret 0 (the A5
 * rear launcher faces the opposite end of the hull in the source model).  A
 * raw "bone angle = pilot relative view angle" assignment therefore works for
 * the forward turret but makes a rear-facing turret appear tied to the hull.
 *
 * Turret 0 remains the authoritative pilot/crosshair turret.  For turret 1,
 * compare the REAL Ghoul2 muzzle direction against turret 0's real muzzle
 * direction and apply that angular error incrementally to turret 1's own
 * stored yaw/pitch bones.  This automatically accounts for the secondary
 * turret's bind/rest orientation and keeps it world-aimed while the hull turns.
 */
static void VEH_PilotSecondaryTurretFollowPrimary( Vehicle_t *pVeh, gentity_t *parent, gentity_t *pilot )
{
    turretStats_t *primary;
    turretStats_t *secondary;
    int primaryMuzzle = -1;
    int secondaryMuzzle = -1;
    int i;
    float currentYaw = 0.0f;
    float currentPitch = 0.0f;
    float yawError;
    float pitchError;
    float desiredYaw;
    float desiredPitch;
    vec3_t primaryWorldAngles;
    vec3_t secondaryWorldAngles;
    vec3_t yawAngles;
    vec3_t pitchAngles;

    if ( !pVeh || !parent || !pilot || !pilot->client || !pVeh->m_pVehicleInfo )
    {
        return;
    }

    primary = &pVeh->m_pVehicleInfo->turret[0];
    secondary = &pVeh->m_pVehicleInfo->turret[1];

    if ( primary->passengerNum >= 0 || secondary->passengerNum >= 0
        || secondary->iWeapon <= VEH_WEAPON_BASE
        || !secondary->yawBone || !secondary->yawBone[0]
        || !secondary->pitchBone || !secondary->pitchBone[0] )
    {
        return;
    }

    for ( i = 0; i < MAX_VEHICLE_TURRET_MUZZLES; i++ )
    {
        int muzzle = primary->iMuzzle[i] - 1;
        if ( muzzle >= 0 && muzzle < MAX_VEHICLE_MUZZLES && pVeh->m_iMuzzleTag[muzzle] != -1 )
        {
            primaryMuzzle = muzzle;
            break;
        }
    }
    for ( i = 0; i < MAX_VEHICLE_TURRET_MUZZLES; i++ )
    {
        int muzzle = secondary->iMuzzle[i] - 1;
        if ( muzzle >= 0 && muzzle < MAX_VEHICLE_MUZZLES && pVeh->m_iMuzzleTag[muzzle] != -1 )
        {
            secondaryMuzzle = muzzle;
            break;
        }
    }

    if ( primaryMuzzle < 0 || secondaryMuzzle < 0 )
    {
        return;
    }

    /* Recalculate after turret 0 has already been posed this frame. */
    pVeh->m_iMuzzleTime[primaryMuzzle] = 0;
    pVeh->m_iMuzzleTime[secondaryMuzzle] = 0;
    WP_CalcVehMuzzle( parent, primaryMuzzle );
    WP_CalcVehMuzzle( parent, secondaryMuzzle );
    vectoangles( pVeh->m_vMuzzleDir[primaryMuzzle], primaryWorldAngles );
    vectoangles( pVeh->m_vMuzzleDir[secondaryMuzzle], secondaryWorldAngles );

    VEH_TurretGetStoredBoneAngle( parent, secondary->yawBone, secondary->yawAxis, &currentYaw );
    VEH_TurretGetStoredBoneAngle( parent, secondary->pitchBone, secondary->pitchAxis, &currentPitch );

    /*
     * Increment the secondary BONE angle by the error between the two actual
     * muzzle directions.  Unlike assigning the relative view angle directly,
     * this remains correct for a turret whose model is rear-facing at bind.
     */
    yawError = AngleSubtract( primaryWorldAngles[YAW], secondaryWorldAngles[YAW] );
    pitchError = AngleSubtract( primaryWorldAngles[PITCH], secondaryWorldAngles[PITCH] );

    desiredYaw = AngleNormalize180( currentYaw + yawError );
    desiredPitch = AngleNormalize180( currentPitch + pitchError );

    /* Keep the secondary launcher within its physical elevation range. */
    if ( secondary->pitchClampDown && desiredPitch < -secondary->pitchClampDown )
    {
        desiredPitch = -secondary->pitchClampDown;
    }
    if ( secondary->pitchClampUp && desiredPitch > -secondary->pitchClampUp )
    {
        desiredPitch = -secondary->pitchClampUp;
    }

    VectorClear( yawAngles );
    yawAngles[secondary->yawAxis] = VEH_TurretStepAngle( currentYaw, desiredYaw, secondary->fTurnSpeed );
    NPC_SetBoneAngles( parent, secondary->yawBone, yawAngles );

    VectorClear( pitchAngles );
    pitchAngles[secondary->pitchAxis] = VEH_TurretStepAngle( currentPitch, desiredPitch, secondary->fTurnSpeed );
    NPC_SetBoneAngles( parent, secondary->pitchBone, pitchAngles );

    for ( i = 0; i < MAX_VEHICLE_TURRET_MUZZLES; i++ )
    {
        int muzzle = secondary->iMuzzle[i] - 1;
        if ( muzzle >= 0 && muzzle < MAX_VEHICLE_MUZZLES )
        {
            pVeh->m_iMuzzleTime[muzzle] = 0;
        }
    }

    if ( (pVeh->m_ucmd.buttons & BUTTON_ALT_ATTACK)
        || (VEH_R86AffectedTopTurret(pVeh)
            && (pilot->client->pers.cmd.buttons & BUTTON_ALT_ATTACK)) )
    {
        VEH_PilotTurretFireVolley( pVeh, parent, pilot, 1, 1, qfalse );
    }
}

static void VEH_TurretObeyPilotControl( Vehicle_t *pVeh, gentity_t *parent, int turretNum )
{
	turretStats_t *turretStats;
	gentity_t *pilot;
	vec3_t desiredAngles, yawAngles, pitchAngles;
	float currentYaw = 0.0f;
	float currentPitch = 0.0f;
	float newYaw, newPitch;
	int muzzle;
	int i;

	if ( !pVeh || !parent || !pVeh->m_pVehicleInfo || turretNum < 0 || turretNum >= MAX_VEHICLE_TURRETS )
	{
		return;
	}

	turretStats = &pVeh->m_pVehicleInfo->turret[turretNum];
	pilot = (gentity_t *)pVeh->m_pPilot;
	if ( !pilot || !pilot->client || pilot->health <= 0 )
	{
		// Rebase raw pitch input when a pilot next takes control.
		pVeh->m_bPilotTurretPitchCmdValid = qfalse;
		return;
	}

	{
		vec3_t pilotAimAngles;

		/*
		 * Open Battlefront Project R107:
		 * Keep the already-correct horizontal/yaw path exactly as it was.
		 * Vertical turret control is handled separately below from raw usercmd
		 * pitch DELTAS, because the speeder/player view-angle pipeline can alter
		 * the absolute pitch independently of the visible camera.
		 */
		VectorCopy( pilot->client->ps.viewangles, pilotAimAngles );
		AnglesSubtract( pilotAimAngles, pVeh->m_vOrientation, desiredAngles );
	}
	desiredAngles[YAW] = AngleNormalize180( desiredAngles[YAW] );
	desiredAngles[PITCH] = AngleNormalize180( desiredAngles[PITCH] );

	if ( turretStats->yawClampLeft && desiredAngles[YAW] > turretStats->yawClampLeft )
	{
		desiredAngles[YAW] = turretStats->yawClampLeft;
	}
	if ( turretStats->yawClampRight && desiredAngles[YAW] < turretStats->yawClampRight )
	{
		desiredAngles[YAW] = turretStats->yawClampRight;
	}
	if ( turretStats->pitchClampDown && desiredAngles[PITCH] > turretStats->pitchClampDown )
	{
		desiredAngles[PITCH] = turretStats->pitchClampDown;
	}
	if ( turretStats->pitchClampUp && desiredAngles[PITCH] < turretStats->pitchClampUp )
	{
		desiredAngles[PITCH] = turretStats->pitchClampUp;
	}

	if ( turretStats->yawBone && turretStats->yawBone[0] && turretStats->yawAxis >= 0 && turretStats->yawAxis < 3 )
	{
		VEH_TurretGetStoredBoneAngle( parent, turretStats->yawBone, turretStats->yawAxis, &currentYaw );
		newYaw = VEH_TurretStepAngle( currentYaw, desiredAngles[YAW], turretStats->fTurnSpeed );
		VectorClear( yawAngles );
		yawAngles[turretStats->yawAxis] = newYaw;
		NPC_SetBoneAngles( parent, turretStats->yawBone, yawAngles );
	}

	if ( turretStats->pitchBone && turretStats->pitchBone[0] && turretStats->pitchAxis >= 0 && turretStats->pitchAxis < 3 )
	{
		int pitchCmd = pVeh->m_ucmd.angles[PITCH];
		float pitchInputDelta;
		float minBonePitch = -turretStats->pitchClampDown;
		float maxBonePitch = -turretStats->pitchClampUp;

		VEH_TurretGetStoredBoneAngle( parent, turretStats->pitchBone, turretStats->pitchAxis, &currentPitch );

		/*
		 * Open Battlefront Project R107: vertical aiming now mirrors the proven
		 * horizontal turret behaviour.  Horizontal aiming has a persistent desired
		 * yaw and VEH_TurretStepAngle() chases it every update.  Do the same for
		 * elevation, but build the desired pitch from the pilot's raw usercmd pitch
		 * motion so the speeder view-angle path cannot swallow vertical input.
		 *
		 * usercmd angles wrap at 16 bits.  A signed-short difference gives the real
		 * per-command mouse motion across the wrap boundary.  R108 applies the
		 * conventional sign for ground-vehicle turrets below, while preserving the
		 * inverted convention for fighter-style controls.
		 */
		/*
		 * R111: only turret 0 consumes the raw mouse-pitch delta.  Additional
		 * pilot turrets follow the same persistent desired elevation.  Without
		 * this, turret 0 updates m_iPilotTurretPrevPitchCmd first and turret 1
		 * sees a zero delta every frame, so the rear launcher never elevates.
		 */
		if ( turretNum == 0 )
		{
			if ( !pVeh->m_bPilotTurretPitchCmdValid
				|| pVeh->m_iPilotTurretPitchPilotNum != pilot->s.number )
			{
				pVeh->m_iPilotTurretPrevPitchCmd = pitchCmd;
				pVeh->m_iPilotTurretPitchPilotNum = pilot->s.number;
				pVeh->m_fPilotTurretDesiredPitch = currentPitch;
				pVeh->m_bPilotTurretPitchCmdValid = qtrue;
			}
			else
			{
				short rawDelta = (short)( pitchCmd - pVeh->m_iPilotTurretPrevPitchCmd );
				pVeh->m_iPilotTurretPrevPitchCmd = pitchCmd;
			/*
			 * R108: ground-vehicle turrets use conventional mouse pitch:
			 * mouse UP elevates the cannon and mouse DOWN depresses it.
			 * Keep the legacy/inverted sign for fighter-style vehicle control;
			 * this changes only articulated turret input, never ship movement.
			 */
			if ( pVeh->m_pVehicleInfo->type == VH_SPEEDER || pVeh->m_pVehicleInfo->type == VH_WALKER )
			{
				pitchInputDelta = SHORT2ANGLE( rawDelta );
			}
			else
			{
				pitchInputDelta = -SHORT2ANGLE( rawDelta );
			}
				pVeh->m_fPilotTurretDesiredPitch = AngleNormalize180(
					pVeh->m_fPilotTurretDesiredPitch + pitchInputDelta );
			}
		}
		else if ( !pVeh->m_bPilotTurretPitchCmdValid
			|| pVeh->m_iPilotTurretPitchPilotNum != pilot->s.number )
		{
			/* Robust fallback if a secondary turret happens to think first. */
			pVeh->m_iPilotTurretPrevPitchCmd = pitchCmd;
			pVeh->m_iPilotTurretPitchPilotNum = pilot->s.number;
			pVeh->m_fPilotTurretDesiredPitch = currentPitch;
			pVeh->m_bPilotTurretPitchCmdValid = qtrue;
		}

		// Clamp the persistent desired elevation to the .veh physical limits.
		if ( turretStats->pitchClampDown && pVeh->m_fPilotTurretDesiredPitch < minBonePitch )
		{
			pVeh->m_fPilotTurretDesiredPitch = minBonePitch;
		}
		if ( turretStats->pitchClampUp && pVeh->m_fPilotTurretDesiredPitch > maxBonePitch )
		{
			pVeh->m_fPilotTurretDesiredPitch = maxBonePitch;
		}

		// Same response mechanism and same degrees-per-update limit as sideways yaw.
		newPitch = VEH_TurretStepAngle( currentPitch, pVeh->m_fPilotTurretDesiredPitch, turretStats->fTurnSpeed );
		VectorClear( pitchAngles );
		pitchAngles[turretStats->pitchAxis] = newPitch;
		NPC_SetBoneAngles( parent, turretStats->pitchBone, pitchAngles );
	}

	for ( i = 0; i < MAX_VEHICLE_TURRET_MUZZLES; i++ )
	{
		muzzle = turretStats->iMuzzle[i] - 1;
		if ( muzzle >= 0 && muzzle < MAX_VEHICLE_MUZZLES )
		{
			pVeh->m_iMuzzleTime[muzzle] = 0;
		}
	}

	/* Fresh MTT v20: right twin receives the final primary pose before any bolt is spawned. */
	if ( turretNum == 0 )
	{
		VEH_MTTMirrorSecondaryFromPrimary( pVeh, parent );
	}

	/*
	 * Open Battlefront Project R112 pilot weapon mapping.
	 *
	 * Turret 0 is the master pilot-control pass.  It fires the primary linked
	 * laser volley itself, then explicitly updates turret 1 in the same pass.
	 * This is important for dual-turret vehicles such as the A5 Juggernaut:
	 * relying on the later generic turret loop for turret 1 could leave the
	 * secondary launcher inactive even though turret 0 was working correctly.
	 */
	if ( turretNum == 0 && ((pVeh->m_ucmd.buttons & BUTTON_ATTACK)
        || (VEH_R86AffectedTopTurret(pVeh)
            && (pilot->client->pers.cmd.buttons & BUTTON_ATTACK))) )
	{
		VEH_PilotTurretFireVolley( pVeh, parent, pilot, turretNum, 0, qtrue );
	}

	/*
	 * Open Battlefront Project R114: one articulated battery may expose a
	 * separate secondary projectile mode.  This is used by the AT-AA: primary
	 * = unguided five-tube flak, alternate = guided five-tube AA flak.  A real
	 * secondary pilot turret still takes precedence (A5 behavior unchanged).
	 */
	if ( turretNum == 0 && (pVeh->m_ucmd.buttons & BUTTON_ALT_ATTACK)
		&& VEH_PilotTurretSharesSecondaryBattery( pVeh, turretNum )
		&& ( pVeh->m_pVehicleInfo->turret[1].iWeapon <= VEH_WEAPON_BASE
			 || pVeh->m_pVehicleInfo->turret[1].iWeapon >= MAX_VEH_WEAPONS
			 || pVeh->m_pVehicleInfo->turret[1].passengerNum >= 0 )
		&& pVeh->m_pVehicleInfo->weapon[1].ID > VEH_WEAPON_BASE
		&& pVeh->m_pVehicleInfo->weapon[1].ID < MAX_VEH_WEAPONS )
	{
		VEH_PilotTurretFireVolley( pVeh, parent, pilot, turretNum, 1, qtrue );
	}

	/*
	 * Open Battlefront Project R113: turret 0 is still the master pilot pass,
	 * but the rear/secondary turret now follows turret 0 from PHYSICAL Ghoul2
	 * muzzle direction feedback.  This keeps a rear-facing launcher independent
	 * of hull rotation exactly like the proven T1-B/T3-B articulated turret.
	 */
	if ( turretNum == 0
		&& ( !pVeh->m_pVehicleInfo->name || Q_stricmp( pVeh->m_pVehicleInfo->name, "mtt" ) ) )
	{
		VEH_PilotSecondaryTurretFollowPrimary( pVeh, parent, pilot );
	}


}

void VEH_TurretObeyPassengerControl( Vehicle_t *pVeh, gentity_t *parent, int turretNum )
{
	turretStats_t *turretStats = &pVeh->m_pVehicleInfo->turret[turretNum];
	gentity_t *passenger = (gentity_t *)pVeh->m_ppPassengers[turretStats->passengerNum-1];

	if ( passenger && passenger->client && passenger->health > 0 )
	{//a valid, living passenger client
		vehWeaponInfo_t	*vehWeapon = &g_vehWeaponInfo[turretStats->iWeapon];
		int	curMuzzle = pVeh->turretStatus[turretNum].nextMuzzle;
		vec3_t aimAngles;
		VectorCopy( passenger->client->ps.viewangles, aimAngles );

		VEH_TurretAim( pVeh, parent, NULL, turretStats, vehWeapon, turretNum, curMuzzle, aimAngles );
		if ( (passenger->client->pers.cmd.buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK)) )
		{//he's pressing an attack button, so fire!
			VEH_TurretCheckFire( pVeh, parent, turretStats, vehWeapon, turretNum, curMuzzle );
		}
	}
}

// Emplacements use the actual operator's aim and the actual muzzle axes.
static void VEH_StationaryTurretThink(Vehicle_t *pVeh, gentity_t *parent)
{
    turretStats_t *t = &pVeh->m_pVehicleInfo->turret[0];
    gentity_t *pilot = G_VehicleOccupant(parent, 0);
    vec3_t angles;
    float yaw = 0, pitch = 0, targetYaw, targetPitch;
    int i;
    if (!pilot || !pilot->client || pilot->health <= 0 || pVeh->m_iBoarding ||
        parent->health <= 0 || !t->yawBone || !t->pitchBone ||
        t->yawAxis < 0 || t->yawAxis > 2 || t->pitchAxis < 0 || t->pitchAxis > 2)
        return;

    targetYaw = AngleSubtract(pilot->client->ps.viewangles[YAW], pVeh->m_vOrientation[YAW]);
    targetPitch = AngleNormalize180(pilot->client->ps.viewangles[PITCH]);
    if (targetPitch < t->pitchClampUp) targetPitch = t->pitchClampUp;
    if (targetPitch > t->pitchClampDown) targetPitch = t->pitchClampDown;
    VEH_TurretGetStoredBoneAngle(parent, t->yawBone, t->yawAxis, &yaw);
    VEH_TurretGetStoredBoneAngle(parent, t->pitchBone, t->pitchAxis, &pitch);
    VectorClear(angles);
    angles[t->yawAxis] = VEH_TurretStepAngle(yaw, targetYaw, t->fTurnSpeed);
    NPC_SetBoneAngles(parent, t->yawBone, angles);
    VectorClear(angles);
    angles[t->pitchAxis] = VEH_TurretStepAngle(pitch, targetPitch, t->fTurnSpeed);
    NPC_SetBoneAngles(parent, t->pitchBone, angles);
    for (i = 0; i < MAX_VEHICLE_MUZZLES; ++i) pVeh->m_iMuzzleTime[i] = 0;
    if (parent->client->ps.electrifyTime <= level.time &&
        (pilot->client->pers.cmd.buttons & BUTTON_ATTACK))
        VEH_PilotTurretFireVolley(pVeh, parent, pilot, 0, 0, qtrue);
}

void VEH_TurretThink( Vehicle_t *pVeh, gentity_t *parent, int turretNum )
//-----------------------------------------------------
{
	qboolean	doAim = qfalse;
	float		enemyDist, rangeSq;
	vec3_t		enemyDir;
	turretStats_t *turretStats = &pVeh->m_pVehicleInfo->turret[turretNum];
	vehWeaponInfo_t	*vehWeapon = NULL;
	gentity_t	*turretEnemy = NULL;
	int			curMuzzle = 0;//?
	

	if (pVeh->m_pVehicleInfo->stationary)
	{
		if (turretNum == 0) VEH_StationaryTurretThink(pVeh, parent);
		return;
	}

	if ( !turretStats || !turretStats->iAmmoMax )
	{//not a valid turret
		return;
	}

	if ( turretStats->passengerNum < 0 )
	{//OBP: pilot controls this single-seat articulated turret
		/*
		 * R112: when turret 0 is also pilot-controlled, it is the master pass and
		 * explicitly updates turret 1 after capturing the raw pitch input.  Skip
		 * the later outer-loop call for turret 1 so the secondary turret is not
		 * stepped/fired twice in one frame.
		 */
		if ( turretNum == 1
			&& pVeh->m_pVehicleInfo->turret[0].passengerNum < 0
			&& pVeh->m_pVehicleInfo->turret[0].iWeapon > VEH_WEAPON_BASE )
		{
			return;
		}

		VEH_TurretObeyPilotControl( pVeh, parent, turretNum );
		return;
	}
	
	if ( turretStats->passengerNum > 0
		&& pVeh->m_iNumPassengers >= turretStats->passengerNum )
	{//the passenger that has control of this turret is on the ship
		VEH_TurretObeyPassengerControl( pVeh, parent, turretNum );
		return;
	}
	else if ( !turretStats->bAI )//try AI
	{//this turret does not think on its own.
		return;
	}

	//[Asteroids]
	//okay, so it has AI, but still don't think if there's no pilot!
	if ( !pVeh->m_pPilot )
	{
		return;
	}
	//[/Asteroids]

	vehWeapon = &g_vehWeaponInfo[turretStats->iWeapon];
	rangeSq = (turretStats->fAIRange*turretStats->fAIRange);
	curMuzzle = pVeh->turretStatus[turretNum].nextMuzzle;

	if ( pVeh->turretStatus[turretNum].enemyEntNum < ENTITYNUM_WORLD )
	{
		turretEnemy = &g_entities[pVeh->turretStatus[turretNum].enemyEntNum];
		if ( turretEnemy->health < 0 
			|| !turretEnemy->inuse
			|| turretEnemy == ((gentity_t*)pVeh->m_pPilot)//enemy became my pilot///?
			|| turretEnemy == parent
			|| turretEnemy->r.ownerNum == parent->s.number // a passenger?
			|| ( turretEnemy->client && turretEnemy->client->sess.sessionTeam == TEAM_SPECTATOR ) )
		{//don't keep going after spectators, pilot, self, dead people, etc.
			turretEnemy = NULL;
			pVeh->turretStatus[turretNum].enemyEntNum = ENTITYNUM_NONE;
		}
	}

	if ( pVeh->turretStatus[turretNum].enemyHoldTime < level.time )
	{
		if ( VEH_TurretFindEnemies( pVeh, parent, turretStats, turretNum, curMuzzle ) )
		{
			turretEnemy = &g_entities[pVeh->turretStatus[turretNum].enemyEntNum];
			doAim = qtrue;
		}
		else if ( parent->enemy && parent->enemy->s.number < ENTITYNUM_WORLD )
		{
			//[Asteroids]
			if ( !BG_IsTeamGametype(g_gametype.integer)
				|| !OnSameTeam( parent->enemy, parent ) )
			{//either not in a team game or the enemy isn't on the same team
				turretEnemy = parent->enemy;
				doAim = qtrue;
			}
			//[/Asteroids]
		}
		if ( turretEnemy )
		{//found one
			if ( turretEnemy->client )
			{//hold on to clients for a min of 3 seconds
				pVeh->turretStatus[turretNum].enemyHoldTime = level.time + 3000;
			}
			else
			{//hold less
				pVeh->turretStatus[turretNum].enemyHoldTime = level.time + 500;
			}
		}
	}
	if ( turretEnemy != NULL )
	{
		if ( turretEnemy->health > 0 )
		{
			// enemy is alive
			WP_CalcVehMuzzle( parent, curMuzzle );
			VectorSubtract( turretEnemy->r.currentOrigin, pVeh->m_vMuzzlePos[curMuzzle], enemyDir );
			enemyDist = VectorLengthSquared( enemyDir );

			if ( enemyDist < rangeSq )
			{
				// was in valid radius
				if ( trap_InPVS( pVeh->m_vMuzzlePos[curMuzzle], turretEnemy->r.currentOrigin ) )
				{
					// Every now and again, check to see if we can even trace to the enemy
					trace_t tr;
					vec3_t start, end;
					VectorCopy( pVeh->m_vMuzzlePos[curMuzzle], start );

					VectorCopy( turretEnemy->r.currentOrigin, end );
					trap_Trace( &tr, start, NULL, NULL, end, parent->s.number, MASK_SHOT );

					if ( tr.entityNum == turretEnemy->s.number
						|| (!tr.allsolid && !tr.startsolid ) )
					{
						doAim = qtrue;	// Can see our enemy
					}
				}
			}
		}
	}

	if ( doAim )
	{
		vec3_t aimAngles;
		if ( VEH_TurretAim( pVeh, parent, turretEnemy, turretStats, vehWeapon, turretNum, curMuzzle, aimAngles ) )
		{
			VEH_TurretCheckFire( pVeh, parent, /*turretEnemy,*/ turretStats, vehWeapon, turretNum, curMuzzle );
		}
	}
}
