// Movement shared by the authoritative game and cgame prediction.
#include "q_shared.h"
#ifdef QAGAME
#include "g_local.h"
#else
#include "bg_public.h"
#endif

#ifdef QAGAME
extern void G_AllocateVehicleObject( Vehicle_t **vehicle );
extern void Vehicle_SetAnim( gentity_t *ent, int parts, int anim, int flags, int blend );
#else
extern void AttachRidersGeneric( Vehicle_t *vehicle );
#endif

void G_CreateFloaterNPC( Vehicle_t **vehicle, int vehicleIndex )
{
#ifdef QAGAME
	G_AllocateVehicleObject( vehicle );
#else
	if ( !*vehicle )
	{
		*vehicle = (Vehicle_t *)BG_Alloc( sizeof(Vehicle_t) );
	}
	memset( *vehicle, 0, sizeof(Vehicle_t) );
#endif
	(*vehicle)->m_pVehicleInfo = &g_vehicleInfo[vehicleIndex];
}

static void FloaterOrient( Vehicle_t *vehicle )
{
	if ( vehicle->m_pPilot && vehicle->m_pPilot->playerState )
	{
		vehicle->m_vOrientation[YAW] = vehicle->m_pPilot->playerState->viewangles[YAW];
	}
	vehicle->m_vOrientation[PITCH] = 0.0f;
	vehicle->m_vOrientation[ROLL] = 0.0f;
}

static void FloaterMove( Vehicle_t *vehicle )
{
	playerState_t *ps = vehicle->m_pParentEntity->playerState;
	const vehicleInfo_t *info = vehicle->m_pVehicleInfo;
	const usercmd_t *cmd = &vehicle->m_ucmd;
	vec3_t target = { 0 }, change;
	float rate = info->decelIdle;
	float distance, step;

	// Let ordinary dead-vehicle physics handle a destroyed hull.
	if ( ps->stats[STAT_HEALTH] <= 0 )
	{
		return;
	}

	// The saved pilot command retains all three axes on both modules. The
	// server's generic vehicle pmove command masks strafe and jump.
	if ( ps->m_iVehicleNum && vehicle->m_pPilot && !ps->vehBoarding
		&& !(cmd->buttons & BUTTON_TALK)
		&& (cmd->forwardmove || cmd->rightmove || cmd->upmove) )
	{
		vec3_t yaw = { 0 }, forward, right, input;
		float length, scale, forwardSpeed;

		yaw[YAW] = vehicle->m_vOrientation[YAW];
		AngleVectors( yaw, forward, right, NULL );
		VectorSet( input, cmd->forwardmove, cmd->rightmove, cmd->upmove );
		length = VectorLength( input );
		scale = 1.0f / (length > 127.0f ? length : 127.0f);
		forwardSpeed = input[0] < 0.0f ? -info->speedMin : info->speedMax;
		VectorScale( forward, input[0] * scale * forwardSpeed, target );
		VectorMA( target, input[1] * scale * info->speedMax * info->strafePerc, right, target );
		target[2] = input[2] * scale * info->speedMax;
		rate = info->acceleration;
	}

	// Approach the desired world velocity as a vector. Releasing the keys
	// brakes horizontal and vertical motion together, all the way to rest.
	VectorSubtract( target, ps->velocity, change );
	distance = VectorLength( change );
	step = rate * vehicle->m_fTimeModifier;
	if ( rate <= 0.0f || distance <= step )
	{
		VectorCopy( target, ps->velocity );
	}
	else
	{
		VectorMA( ps->velocity, step / distance, change, ps->velocity );
	}
	ps->speed = VectorLength( ps->velocity );
}

#ifdef QAGAME
static void FloaterAnimate( Vehicle_t *vehicle )
{
	gentity_t *ent = (gentity_t *)vehicle->m_pParentEntity;
	int anim = BOTH_RUN1; // The probe hovers and travels in this pose.
	int flags = SETANIM_FLAG_NORMAL;

	if ( ent->health <= 0 )
	{
		return;
	}
	if ( BG_HasAnimation( ent->localAnimIndex, BOTH_FLY_SHIELDED ) )
	{
		// The sentry folds its guns when parked and exposes them for the pilot.
		anim = vehicle->m_pPilot ? BOTH_ATTACK1 : BOTH_FLY_SHIELDED;
		flags = SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD;
	}
	if ( BG_HasAnimation( ent->localAnimIndex, anim ) )
	{
		Vehicle_SetAnim( ent, SETANIM_BOTH, anim, flags, 100 );
	}
}
#endif

void G_SetFloaterVehicleFunctions( vehicleInfo_t *info )
{
	info->ProcessOrientCommands = FloaterOrient;
	info->ProcessMoveCommands = FloaterMove;
#ifdef QAGAME
	info->AnimateVehicle = FloaterAnimate;
#else
	info->AttachRiders = AttachRidersGeneric;
#endif
}
