// Server campaign camera and PVS handling. Derived from Raven/OpenJK (GPL-2.0-or-later).
#include "g_local.h"
#include "g_ICARUScb.h"
#include "g_camera.h"
#include "g_roff.h"
#include "../icarus/Q3_Interface.h"
#include <float.h>

qboolean in_camera;
camera_t client_camera;
vec3_t camerapos, cameraang;

typedef struct {
	vec3_t origin, viewangles;
	qboolean inuse, noclip;
	int entityNoDraw, playerNoDraw, saberHolstered, enterTime, contents;
} playerPos_t;
static playerPos_t playerCamPos[MAX_CLIENTS];
static qboolean cameraUpdating;
/* A reached path node may synchronously issue a new camera request, including
 * a restart of the same node. This call-lifetime token is not saved state. */
static unsigned int cameraTrackRequestSerial;
static void EnablePlayerCameraPos(gentity_t *player);

static float CameraClamp(float x, float lo, float hi) { return !(x >= lo) ? lo : x > hi ? hi : x; }
static float CameraFraction(float start, float duration)
{
	return duration <= 0 ? 1 : CameraClamp((level.time - start) / duration, 0, 1);
}
static qboolean CameraPlayer(const gentity_t *ent)
{
	return ent && ent->inuse && ent->client && !ent->NPC && ent->s.number >= 0 && ent->s.number < level.maxclients &&
		!(ent->r.svFlags & SVF_BOT) && ent->client->pers.connected == CON_CONNECTED && ent->client->sess.sessionTeam != TEAM_SPECTATOR;
}
void GCam_Send(int clientNum, const char *format, ...)
{
	char command[900];
	va_list args;
	va_start(args, format);
	Q_vsnprintf(command, sizeof(command), format, args);
	va_end(args);
	trap_SendServerCommand(clientNum, va("spCam %d %s", level.time, command));
}
void GCam_Init(void)
{
	int i;
	++cameraTrackRequestSerial;
	memset(&client_camera, 0, sizeof(client_camera));
	memset(playerCamPos, 0, sizeof(playerCamPos));
	for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) { client_camera.cameraGroup[i] = -1; client_camera.cameraGroupGeneration[i] = 0; }
	client_camera.trackEntNum = ENTITYNUM_NONE;
	client_camera.FOV = client_camera.FOV2 = CAMERA_DEFAULT_FOV;
	client_camera.lastUpdateTime = level.time;
	VectorClear(camerapos); VectorClear(cameraang);
	in_camera = cameraUpdating = qfalse;
}
void GCam_SetPosition(vec3_t org)
{
	VectorCopy(org, client_camera.origin); VectorCopy(org, camerapos);
}
void GCam_SetAngles(vec3_t ang)
{
	VectorCopy(ang, client_camera.angles); VectorCopy(ang, cameraang);
}
void GCam_FollowDisable(void)
{
	int i;
	client_camera.info_state &= ~CAMERA_FOLLOWING;
	for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) { client_camera.cameraGroup[i] = -1; client_camera.cameraGroupGeneration[i] = 0; }
	// Focus overrides are local to the authored follow shot, matching SP.
	client_camera.cameraGroupZOfs = 0;
	client_camera.cameraGroupTag[0] = 0;
}
void GCam_TrackDisable(void)
{
	++cameraTrackRequestSerial;
	client_camera.info_state &= ~CAMERA_TRACKING;
	client_camera.trackEntNum = ENTITYNUM_NONE;
}
void GCam_DistanceDisable(void) { client_camera.distance = 0; }

static void CameraSubject(gentity_t *ent, vec3_t point)
{
	vec3_t origin, angles;
	qboolean focused = qfalse;
	VectorCopy(ent->r.currentOrigin, origin);
	VectorCopy(ent->r.currentAngles, angles);
	if (ent->s.number >= 0 && ent->s.number < MAX_CLIENTS && playerCamPos[ent->s.number].inuse)
	{
		VectorCopy(playerCamPos[ent->s.number].origin, origin);
		VectorCopy(playerCamPos[ent->s.number].viewangles, angles);
	}
	if (ent->ghoul2 && client_camera.cameraGroupTag[0])
	{
		int bolt = trap_G2API_AddBolt(ent->ghoul2, 0, client_camera.cameraGroupTag);
		if (bolt >= 0)
		{
			mdxaBone_t matrix;
			if (ent->client) angles[PITCH] = angles[ROLL] = 0;
			if (trap_G2API_GetBoltMatrix(ent->ghoul2, 0, bolt, &matrix, angles, origin, level.time, NULL, ent->modelScale))
			{
				BG_GiveMeVectorFromMatrix(&matrix, ORIGIN, point);
				focused = qtrue;
			}
		}
	}
	if (!focused)
	{
		VectorCopy(origin, point);
		if (ent->client) point[2] += ent->client->ps.viewheight;
	}
	point[2] += client_camera.cameraGroupZOfs;
}
void GCam_FollowUpdate(void)
{
	vec3_t center = {0, 0, 0}, point, direction, desired;
	int i, count = 0;
	qboolean changed = qfalse;
	float dt = CameraClamp(level.time - client_camera.lastUpdateTime, 0, 200);
	for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i)
	{
		int id = client_camera.cameraGroup[i];
		if (id < 0) continue;
		if (id >= ENTITYNUM_WORLD || !g_entities[id].inuse || g_entities[id].s.userInt2 != client_camera.cameraGroupGeneration[i])
		{ client_camera.cameraGroup[i] = -1; client_camera.cameraGroupGeneration[i] = 0; changed = qtrue; continue; }
		CameraSubject(&g_entities[id], point); VectorAdd(center, point, center); ++count;
	}
	if (changed)
	{
		char command[512];
		Com_sprintf(command, sizeof(command), "follow %f 1 %d", client_camera.followSpeed, count);
		for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) if (client_camera.cameraGroup[i] >= 0)
			Q_strcat(command, sizeof(command), va(" %d", client_camera.cameraGroup[i]));
		GCam_Send(-1, "%s", command);
		// Refreshing surviving members is the same shot. Follow resets on the
		// client, so restore its current overrides after the new ID list.
		if (count)
		{
			if (client_camera.cameraGroupTag[0]) GCam_Send(-1, "tag %s", client_camera.cameraGroupTag);
			GCam_Send(-1, "zoffset %f", client_camera.cameraGroupZOfs);
		}
	}
	if (!count) { GCam_FollowDisable(); return; }
	VectorScale(center, 1.0f / count, center);
	VectorSubtract(center, client_camera.subjectPos, direction);
	client_camera.subjectSpeed = dt > 0 ? VectorLength(direction) * 1000 / dt : 0;
	VectorCopy(center, client_camera.subjectPos);
	VectorSubtract(center, camerapos, direction);
	if (VectorNormalize(direction) == 0) return;
	vectoangles(direction, desired);
	if (client_camera.followInitLerp)
	{
		float fraction = CameraClamp(dt * client_camera.followSpeed / 10000.0f, 0, 1);
		for (i = 0; i < 2; ++i) desired[i] = cameraang[i] + fraction * AngleDelta(desired[i], cameraang[i]);
	}
	client_camera.followInitLerp = qtrue;
	for (i = 0; i < 2; ++i) client_camera.angles[i] = cameraang[i] = desired[i];
}
void GCam_Follow(int subjects[MAX_CAMERA_GROUP_SUBJECTS], float speed, float initLerp)
{
	int i, count = 0;
	GCam_Update(); GCam_FollowDisable();
	for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i)
		if (subjects[i] >= 0 && subjects[i] < ENTITYNUM_WORLD && g_entities[subjects[i]].inuse)
			{ client_camera.cameraGroup[count] = subjects[i]; client_camera.cameraGroupGeneration[count++] = g_entities[subjects[i]].s.userInt2; }
	if (!count) return;
	VectorCopy(cameraang, client_camera.angles);
	client_camera.info_state = (client_camera.info_state & ~CAMERA_PANNING) | CAMERA_FOLLOWING;
	client_camera.followSpeed = speed > 0 ? speed : 100;
	client_camera.followInitLerp = initLerp != 0;
	GCam_FollowUpdate();
}
void GCam_SetGroupTag(const char *tag)
{
	Q_strncpyz(client_camera.cameraGroupTag, tag ? tag : "", sizeof(client_camera.cameraGroupTag));
}
void GCam_SetGroupZOffset(float offset) { client_camera.cameraGroupZOfs = offset; }
void GCam_Move(vec3_t dest, float duration)
{
	GCam_Update();
	VectorCopy(camerapos, client_camera.origin);
	client_camera.info_state &= ~(CAMERA_ROFFING | CAMERA_TRACKING | CAMERA_CUT);
	client_camera.distance = 0;
	VectorCopy(dest, client_camera.origin2);
	client_camera.move_time = level.time; client_camera.move_duration = duration > 0 ? duration : 0;
	if (duration <= 0) { GCam_SetPosition(dest); client_camera.info_state &= ~CAMERA_MOVING; }
	else client_camera.info_state |= CAMERA_MOVING;
}
void GCam_Pan(vec3_t dest, vec3_t direction, float duration)
{
	int i;
	GCam_Update();
	VectorCopy(cameraang, client_camera.angles);
	GCam_FollowDisable();
	GCam_DistanceDisable();
	client_camera.info_state &= ~CAMERA_CUT;
	for (i = 0; i < 3; ++i)
	{
		float delta = AngleDelta(dest[i], cameraang[i]);
		if (direction[i] > 0 && delta < 0) delta += 360;
		if (direction[i] < 0 && delta > 0) delta -= 360;
		client_camera.angles2[i] = delta;
	}
	client_camera.pan_time = level.time; client_camera.pan_duration = duration > 0 ? duration : 0;
	if (duration <= 0) { GCam_SetAngles(dest); client_camera.info_state &= ~CAMERA_PANNING; }
	else client_camera.info_state |= CAMERA_PANNING;
}
void GCam_Roll(float dest, float duration)
{
	GCam_Update();
	client_camera.rollSource = cameraang[ROLL]; client_camera.rollDest = dest;
	client_camera.rollTime = level.time; client_camera.rollDuration = duration > 0 ? duration : 0;
	client_camera.rollActive = qtrue;
}
void GCam_SetFOV(float fov)
{
	client_camera.FOV = client_camera.FOV2 = CameraClamp(fov, 1, 179);
	client_camera.info_state &= ~(CAMERA_ZOOMING | CAMERA_ACCEL);
}
void GCam_Zoom2(float start, float end, float duration)
{
	GCam_SetFOV(start);
	client_camera.FOV2 = CameraClamp(end, 1, 179);
	client_camera.FOV_vel = client_camera.FOV;
	client_camera.FOV_time = level.time; client_camera.FOV_duration = duration;
	if (duration <= 0) GCam_SetFOV(end);
	else client_camera.info_state |= CAMERA_ZOOMING;
}
void GCam_Zoom(float fov, float duration)
{
	GCam_Update(); GCam_Zoom2(client_camera.FOV, fov, duration);
}
void GCam_ZoomAccel(float start, float velocity, float acceleration, float duration)
{
	GCam_SetFOV(start);
	client_camera.FOV2 = start; client_camera.FOV_vel = velocity; client_camera.FOV_acc = acceleration;
	client_camera.FOV_time = level.time; client_camera.FOV_duration = duration;
	if (duration > 0) client_camera.info_state |= CAMERA_ACCEL;
}
void GCam_Fade(vec4_t source, vec4_t dest, float duration)
{
	VectorCopy4(source, client_camera.fade_source); VectorCopy4(dest, client_camera.fade_dest);
	VectorCopy4(source, client_camera.fade_color);
	client_camera.fade_time = level.time; client_camera.fade_duration = duration;
	client_camera.info_state |= CAMERA_FADING;
}
void GCam_UpdateFade(void)
{
	int i;
	float fraction = CameraFraction(client_camera.fade_time, client_camera.fade_duration);
	for (i = 0; i < 4; ++i) client_camera.fade_color[i] = client_camera.fade_source[i] +
		fraction * (client_camera.fade_dest[i] - client_camera.fade_source[i]);
	if (fraction >= 1) client_camera.info_state &= ~CAMERA_FADING;
}
void GCam_Shake(float intensity, int duration)
{
	client_camera.shake_intensity = intensity; client_camera.shake_duration = duration; client_camera.shake_start = level.time;
}
void GCam_Track(const char *name, float speed, float initLerp)
{
	gentity_t *target;
	GCam_Update(); GCam_TrackDisable();
	if (!name || !*name || !Q_stricmp(name, "none") || !Q_stricmp(name, "null")) return;
	target = G_Find(NULL, FOFS(targetname), name);
	if (!target) { G_Printf("Camera track target not found: %s\n", name); return; }
	VectorCopy(camerapos, client_camera.origin);
	client_camera.info_state = (client_camera.info_state & ~(CAMERA_MOVING | CAMERA_ROFFING)) | CAMERA_TRACKING;
	client_camera.trackEntNum = target->s.number; client_camera.trackGeneration = target->s.userInt2;
	// Raven's camera uses units per 100 ms initially, then treats a negative
	// path-node speed as the original script value in world units per second.
	client_camera.initSpeed = speed > 0 ? speed : 0;
	client_camera.speed = client_camera.initSpeed * 10;
	client_camera.trackInitLerp = initLerp;
	if (!initLerp) GCam_SetPosition(target->r.currentOrigin);
	client_camera.lastPoseTime = level.time - 100;
}
void GCam_Distance(float distance, float initLerp)
{
	client_camera.distance = distance > 0 ? distance : 0;
	client_camera.distanceInitLerp = initLerp != 0;
}
static void CameraTrackUpdate(int dt)
{
	int budget = 64;
	int initialId = client_camera.trackEntNum;
	float remaining = client_camera.speed * dt / 1000.0f;
	if (initialId < 0 || initialId >= ENTITYNUM_WORLD || !g_entities[initialId].inuse ||
		g_entities[initialId].s.userInt2 != client_camera.trackGeneration)
	{
		GCam_TrackDisable(); return;
	}
	if (client_camera.distance > 0 && (client_camera.info_state & CAMERA_FOLLOWING))
	{
		vec3_t toward;
		float distance;
		VectorSubtract(client_camera.subjectPos, camerapos, toward);
		distance = VectorNormalize(toward);
		if (client_camera.trackEntNum >= 0 && client_camera.trackEntNum < ENTITYNUM_WORLD)
		{
			vec3_t path;
			VectorSubtract(g_entities[client_camera.trackEntNum].r.currentOrigin, camerapos, path);
			VectorNormalize(path);
			remaining += (distance - client_camera.distance) * DotProduct(toward, path) * dt / 100.0f;
			if (remaining < 0) remaining = 0;
		}
	}
	while ((client_camera.info_state & CAMERA_TRACKING) && budget-- > 0)
	{
		gentity_t *target, *next, *expectedNext;
		const char *oldTargetName;
		vec3_t direction;
		float distance;
		int id = client_camera.trackEntNum;
		int generation = client_camera.trackGeneration, expectedNextGeneration;
		unsigned int request = cameraTrackRequestSerial;
		if (id < 0 || id >= ENTITYNUM_WORLD || !g_entities[id].inuse || g_entities[id].s.userInt2 != client_camera.trackGeneration) { GCam_TrackDisable(); return; }
		target = &g_entities[id];
		VectorSubtract(target->r.currentOrigin, camerapos, direction); distance = VectorNormalize(direction);
		if (distance > remaining && distance > 0.01f)
		{
			VectorMA(camerapos, remaining, direction, camerapos); break;
		}
		VectorCopy(target->r.currentOrigin, camerapos);
		remaining -= distance;
		oldTargetName = target->target;
		expectedNext = oldTargetName ? G_Find(NULL, FOFS(targetname), oldTargetName) : NULL;
		expectedNextGeneration = expectedNext ? expectedNext->s.userInt2 : 0;
		// path_corner targets can carry script/use behavior at the reached node.
		G_UseTargets(target, G_CampaignPlayer());
		if (!in_camera || !(client_camera.info_state & CAMERA_TRACKING) ||
			cameraTrackRequestSerial != request || client_camera.trackEntNum != id ||
			client_camera.trackGeneration != generation) return;
		if (!target->inuse || target->s.userInt2 != generation)
		{
			GCam_TrackDisable(); return;
		}
		/* Like SP, resolve the outgoing target after its use callbacks so an
		 * authored retarget takes effect. Entity strings are level allocations;
		 * a target that kept the same name must still identify the same node. */
		next = target->target ? G_Find(NULL, FOFS(targetname), target->target) : NULL;
		if (!next || next == target) { GCam_TrackDisable(); break; }
		if (expectedNext && oldTargetName && target->target &&
			!Q_stricmp(oldTargetName, target->target) &&
			(next != expectedNext || !expectedNext->inuse ||
			 expectedNext->s.userInt2 != expectedNextGeneration))
		{
			GCam_TrackDisable(); break;
		}
		client_camera.trackEntNum = next->s.number; client_camera.trackGeneration = next->s.userInt2;
		if (next->radius > 0) client_camera.distance = next->radius;
		else if (next->radius < 0) { client_camera.distance = 0; client_camera.speed = client_camera.initSpeed; }
		if (next->speed > 0) client_camera.speed = next->speed;
		else if (next->speed < 0) client_camera.speed = client_camera.initSpeed;
	}
	VectorCopy(camerapos, client_camera.origin);
}
static void CameraRoffNote(const char *note)
{
	char op[32], start[64];
	float a, b, c, d;
	const char *cursor = note;
	Q_strncpyz(op, COM_Parse(&cursor), sizeof(op));
	if (!Q_stricmp(op, "cut")) { client_camera.info_state |= CAMERA_CUT; if (cursor && *cursor) CameraRoffNote(cursor); }
	else if (!Q_stricmp(op, "fov") && cursor && sscanf(cursor, "%f", &a) == 1)
	{
		GCam_SetFOV(a); GCam_Send(-1, "zoom %f 0", a);
	}
	else if (!Q_stricmp(op, "fovzoom") && cursor && sscanf(cursor, "%63s %f %f", start, &b, &c) == 3)
	{
		a = (!Q_stricmp(start, "current") || !Q_stricmp(start, "cur")) ? client_camera.FOV : atof(start);
		GCam_Zoom2(a, b, c); GCam_Send(-1, "zoom2 %f %f %f", a, b, c);
	}
	else if (!Q_stricmp(op, "fovaccel") && cursor && sscanf(cursor, "%63s %f %f %f", start, &b, &c, &d) == 4)
	{
		a = (!Q_stricmp(start, "current") || !Q_stricmp(start, "cur")) ? client_camera.FOV : atof(start);
		GCam_ZoomAccel(a, b, c, d); GCam_Send(-1, "zoomaccel %f %f %f %f", a, b, c, d);
	}
}
void GCam_StartRoff(char *name)
{
	if (!G_LoadRoff(name)) return;
	GCam_Update(); GCam_FollowDisable(); GCam_TrackDisable();
	VectorCopy(camerapos, client_camera.origin); VectorCopy(cameraang, client_camera.angles);
	VectorCopy(camerapos, client_camera.origin2); VectorClear(client_camera.angles2);
	Q_strncpyz(client_camera.sRoff, name, sizeof(client_camera.sRoff));
	client_camera.roff_frame = 0; client_camera.next_roff_time = level.time;
	client_camera.info_state |= CAMERA_ROFFING;
	client_camera.lastPoseTime = level.time - 100;
}
static void CameraRoffUpdate(void)
{
	int id = G_LoadRoff(client_camera.sRoff), budget = MAXNUMDATA;
	roff_list_t *roff;
	if (!id) { client_camera.info_state &= ~CAMERA_ROFFING; return; }
	roff = &roffs[id - 1];
	while (client_camera.next_roff_time <= level.time && budget-- > 0)
	{
		move_rotate2_t *sample;
		int i;
		if (client_camera.roff_frame >= roff->frames) { client_camera.info_state &= ~CAMERA_ROFFING; break; }
		if (client_camera.roff_frame)
		{
			VectorCopy(client_camera.origin2, client_camera.origin);
			if (!(client_camera.info_state & CAMERA_FOLLOWING)) VectorAdd(client_camera.angles, client_camera.angles2, client_camera.angles);
		}
		sample = &roff->data[client_camera.roff_frame++];
		client_camera.info_state &= ~CAMERA_CUT;
		for (i = 0; i < sample->mNumNotes; ++i) CameraRoffNote(roff->mNoteTrackIndexes[sample->mStartNote + i]);
		VectorAdd(client_camera.origin, sample->origin_delta, client_camera.origin2);
		VectorCopy(sample->rotate_delta, client_camera.angles2); client_camera.angles2[ROLL] *= -1;
		client_camera.move_time = client_camera.pan_time = client_camera.next_roff_time;
		client_camera.move_duration = client_camera.pan_duration = (client_camera.info_state & CAMERA_CUT) ? 0 : roff->mFrameTime;
		client_camera.info_state |= CAMERA_MOVING;
		if (!(client_camera.info_state & CAMERA_FOLLOWING)) client_camera.info_state |= CAMERA_PANNING;
		client_camera.next_roff_time += roff->mFrameTime;
	}
}
void GCam_Update(void)
{
	int i, dt = level.time - client_camera.lastUpdateTime;
	qboolean authoritative = (client_camera.info_state & (CAMERA_ROFFING | CAMERA_TRACKING)) != 0;
	float fraction;
	if (cameraUpdating) return;
	cameraUpdating = qtrue;
	if (dt < 0) dt = 0;
	if (client_camera.info_state & CAMERA_ROFFING) CameraRoffUpdate();
	if (client_camera.info_state & CAMERA_MOVING)
	{
		fraction = CameraFraction(client_camera.move_time, client_camera.move_duration);
		for (i = 0; i < 3; ++i) camerapos[i] = client_camera.origin[i] + fraction * (client_camera.origin2[i] - client_camera.origin[i]);
		if (fraction >= 1) { VectorCopy(camerapos, client_camera.origin); client_camera.info_state &= ~CAMERA_MOVING; }
	}
	if (client_camera.info_state & CAMERA_TRACKING) CameraTrackUpdate(dt);
	if (client_camera.info_state & CAMERA_PANNING)
	{
		fraction = CameraFraction(client_camera.pan_time, client_camera.pan_duration);
		for (i = 0; i < 3; ++i) cameraang[i] = client_camera.angles[i] + fraction * client_camera.angles2[i];
		if (fraction >= 1) { if (!(client_camera.info_state & CAMERA_ROFFING)) VectorCopy(cameraang, client_camera.angles); client_camera.info_state &= ~CAMERA_PANNING; }
	}
	if (client_camera.info_state & CAMERA_FOLLOWING) GCam_FollowUpdate();
	if (client_camera.rollActive)
	{
		fraction = CameraFraction(client_camera.rollTime, client_camera.rollDuration);
		cameraang[ROLL] = client_camera.rollSource + fraction * AngleDelta(client_camera.rollDest, client_camera.rollSource);
		if (fraction >= 1) { client_camera.angles[ROLL] = cameraang[ROLL]; client_camera.rollActive = qfalse; }
	}
	if (client_camera.info_state & CAMERA_ZOOMING)
	{
		// FOV is the current value; FOV_vel holds the source for interpolation.
		fraction = CameraFraction(client_camera.FOV_time, client_camera.FOV_duration);
		client_camera.FOV = client_camera.FOV_vel + fraction * (client_camera.FOV2 - client_camera.FOV_vel);
		if (fraction >= 1) client_camera.info_state &= ~CAMERA_ZOOMING;
	}
	else if (client_camera.info_state & CAMERA_ACCEL)
	{
		float elapsed = CameraClamp(level.time - client_camera.FOV_time, 0, client_camera.FOV_duration) * 0.001f;
		client_camera.FOV = CameraClamp(client_camera.FOV2 + client_camera.FOV_vel * elapsed + .5f * client_camera.FOV_acc * elapsed * elapsed, 1, 179);
		if (level.time >= client_camera.FOV_time + client_camera.FOV_duration) client_camera.info_state &= ~CAMERA_ACCEL;
	}
	if (client_camera.info_state & CAMERA_FADING) GCam_UpdateFade();
	client_camera.lastUpdateTime = level.time;
	if (in_camera && authoritative && (level.time - client_camera.lastPoseTime >= 100 || !(client_camera.info_state & (CAMERA_ROFFING | CAMERA_TRACKING))))
	{
		int duration = (client_camera.info_state & CAMERA_CUT) ? 0 : 100;
		GCam_Send(-1, "move %f %f %f %d", camerapos[0], camerapos[1], camerapos[2], duration);
		if (!(client_camera.info_state & CAMERA_FOLLOWING)) GCam_Send(-1, "pan %f %f %f 0 0 0 %d", cameraang[0], cameraang[1], cameraang[2], duration);
		client_camera.lastPoseTime = level.time;
	}
	cameraUpdating = qfalse;
}
void GCam_Enable(void)
{
	gentity_t *actor;
	int i;
	if (in_camera) return;
	actor = G_CampaignPlayer();
	if (actor)
	{
		vec3_t eye;
		VectorCopy(actor->client->ps.origin, eye); eye[2] += actor->client->ps.viewheight;
		GCam_SetPosition(eye); GCam_SetAngles(actor->client->ps.viewangles);
	}
	client_camera.lastUpdateTime = level.time;
	in_camera = qtrue;
	// Capture every participant before a same-frame script can reposition them.
	for (i = 0; i < level.maxclients; ++i)
	{ Q3_RemoteViewRelease(&g_entities[i]); EnablePlayerCameraPos(&g_entities[i]); }
}
void GCam_Disable(void)
{
	qboolean wasActive = in_camera;
	GCam_Update();
	in_camera = qfalse;
	client_camera.info_state &= ~(CAMERA_ROFFING | CAMERA_MOVING | CAMERA_PANNING | CAMERA_TRACKING | CAMERA_FOLLOWING);
	client_camera.rollActive = qfalse;
	DisablePlayerCameraPos();
	// An opening can follow a movie or delayed script after the initial save.
	// Defer a replacement until this frame's remaining authored work is done.
	// Reset/sync calls with no active camera do not create new checkpoints.
	if (wasActive) G_CampaignRequestAutosave();
}
static void EnablePlayerCameraPos(gentity_t *player)
{
	playerPos_t *saved;
	if (!CameraPlayer(player)) return;
	saved = &playerCamPos[player->s.number];
	if (saved->inuse) return;
	VectorCopy(player->client->ps.origin, saved->origin); VectorCopy(player->client->ps.viewangles, saved->viewangles);
	saved->noclip = player->client->noclip;
	saved->entityNoDraw = player->s.eFlags & EF_NODRAW; saved->playerNoDraw = player->client->ps.eFlags & EF_NODRAW;
	saved->saberHolstered = player->client->ps.saberHolstered; saved->enterTime = player->client->pers.enterTime;
	saved->contents = player->r.contents;
	saved->inuse = qtrue;
	player->client->ps.zoomMode = 0; player->client->ps.saberHolstered = 2;
	VectorClear(player->client->ps.velocity);
	player->s.eFlags |= EF_NODRAW; player->client->ps.eFlags |= EF_NODRAW;
	player->client->noclip = qtrue;
	// Noclip only bypasses this player's movement traces. The hidden camera
	// carrier must also stop obstructing the cinematic actors' traces.
	player->r.contents = 0;
	trap_LinkEntity(player);
}
void UpdatePlayerCameraPos(void)
{
	int i;
	GCam_Update();
	if (!in_camera) return;
	for (i = 0; i < level.maxclients; ++i)
	{
		gentity_t *player = &g_entities[i];
		if (!CameraPlayer(player)) { playerCamPos[i].inuse = qfalse; continue; }
		if (playerCamPos[i].inuse && playerCamPos[i].enterTime != player->client->pers.enterTime) playerCamPos[i].inuse = qfalse;
		EnablePlayerCameraPos(player);
		G_SetOrigin(player, camerapos); VectorCopy(cameraang, player->client->ps.viewangles);
		VectorClear(player->client->ps.velocity);
		player->r.contents = 0;
		trap_LinkEntity(player);
	}
}
void DisablePlayerCameraPos(void)
{
	int i;
	for (i = 0; i < level.maxclients; ++i)
	{
		gentity_t *player = &g_entities[i];
		playerPos_t *saved = &playerCamPos[i];
		if (!saved->inuse) continue;
		saved->inuse = qfalse;
		if (!CameraPlayer(player) || saved->enterTime != player->client->pers.enterTime) continue;
		player->client->noclip = saved->noclip;
		player->r.contents = saved->contents;
		player->s.eFlags = (player->s.eFlags & ~EF_NODRAW) | saved->entityNoDraw;
		player->client->ps.eFlags = (player->client->ps.eFlags & ~EF_NODRAW) | saved->playerNoDraw;
		player->client->ps.saberHolstered = saved->saberHolstered;
		player->client->ps.eFlags ^= EF_TELEPORT_BIT;
		SetClientViewAngle(player, saved->viewangles);
		G_SetOrigin(player, saved->origin); VectorCopy(saved->origin, player->client->ps.origin);
		VectorClear(player->client->ps.velocity); trap_LinkEntity(player);
	}
}
void UpdatePlayerCameraOrigin(gentity_t *ent, vec3_t origin)
{
	if (ent && ent->s.number >= 0 && ent->s.number < MAX_CLIENTS && playerCamPos[ent->s.number].inuse)
		VectorCopy(origin, playerCamPos[ent->s.number].origin);
}
void UpdatePlayerCameraAngle(gentity_t *ent, vec3_t angles)
{
	if (ent && ent->s.number >= 0 && ent->s.number < MAX_CLIENTS && playerCamPos[ent->s.number].inuse)
		VectorCopy(angles, playerCamPos[ent->s.number].viewangles);
}
void G_CampaignCameraSync(int clientNum)
{
	int i, remaining;
	char follow[512];
	GCam_Update();
	G_CampaignActorSync(clientNum);
	GCam_Send(clientNum, "reset %d %f %f %f %f %f %f %f", in_camera, camerapos[0], camerapos[1], camerapos[2], cameraang[0], cameraang[1], cameraang[2], client_camera.FOV);
	if (client_camera.info_state & CAMERA_MOVING)
	{
		remaining = client_camera.move_time + client_camera.move_duration - level.time;
		GCam_Send(clientNum, "move %f %f %f %d", client_camera.origin2[0], client_camera.origin2[1], client_camera.origin2[2], remaining > 0 ? remaining : 0);
	}
	if (client_camera.info_state & CAMERA_PANNING)
	{
		vec3_t dest;
		VectorAdd(client_camera.angles, client_camera.angles2, dest);
		remaining = client_camera.pan_time + client_camera.pan_duration - level.time;
		GCam_Send(clientNum, "pan %f %f %f %f %f %f %d", dest[0], dest[1], dest[2], client_camera.angles2[0], client_camera.angles2[1], client_camera.angles2[2], remaining > 0 ? remaining : 0);
	}
	if (client_camera.info_state & CAMERA_ZOOMING)
		GCam_Send(clientNum, "zoom %f %f", client_camera.FOV2, client_camera.FOV_time + client_camera.FOV_duration - level.time);
	if (client_camera.info_state & CAMERA_ACCEL)
	{
		float elapsed = (level.time - client_camera.FOV_time) * .001f;
		GCam_Send(clientNum, "zoomaccel %f %f %f %f", client_camera.FOV, client_camera.FOV_vel + client_camera.FOV_acc * elapsed, client_camera.FOV_acc, client_camera.FOV_time + client_camera.FOV_duration - level.time);
	}
	GCam_Send(clientNum, "fade %f %f %f %f %f %f %f %f %f", client_camera.fade_color[0], client_camera.fade_color[1], client_camera.fade_color[2], client_camera.fade_color[3], client_camera.fade_dest[0], client_camera.fade_dest[1], client_camera.fade_dest[2], client_camera.fade_dest[3],
		(client_camera.info_state & CAMERA_FADING) ? client_camera.fade_time + client_camera.fade_duration - level.time : 0);
	if (client_camera.info_state & CAMERA_FOLLOWING)
	{
		int count = 0;
		for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) if (client_camera.cameraGroup[i] >= 0) ++count;
		Com_sprintf(follow, sizeof(follow), "follow %f 1 %d", client_camera.followSpeed, count);
		for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) if (client_camera.cameraGroup[i] >= 0) Q_strcat(follow, sizeof(follow), va(" %d", client_camera.cameraGroup[i]));
		GCam_Send(clientNum, "%s", follow);
		if (client_camera.cameraGroupTag[0]) GCam_Send(clientNum, "tag %s", client_camera.cameraGroupTag);
		GCam_Send(clientNum, "zoffset %f", client_camera.cameraGroupZOfs);
		GCam_Send(clientNum, "distance %f 1", client_camera.distance);
	}
	if (client_camera.rollActive) GCam_Send(clientNum, "roll %f %f", client_camera.rollDest, client_camera.rollTime + client_camera.rollDuration - level.time);
	remaining = client_camera.shake_start + client_camera.shake_duration - level.time;
	if (remaining > 0) GCam_Send(clientNum, "shake %f %d", client_camera.shake_intensity, remaining);
}

// The engine sends canonical numeric camera arguments through one game callback.
// Keep quoted authored names out of the client protocol: follow resolves IDs here.
qboolean G_CampaignCameraCommand(const char *command)
{
	const char *cursor = command;
	char op[32], name[MAX_QPATH];
	float values[10];
	int count = 0, i;
	if (!command || !BG_IsCooperativeGametype(g_gametype.integer)) return qfalse;
	Q_strncpyz(op, COM_Parse(&cursor), sizeof(op));
	if (!Q_stricmp(op, "enable")) { ICam_Enable(); return qtrue; }
	if (!Q_stricmp(op, "disable")) { ICam_Disable(); return qtrue; }
	if (!Q_stricmp(op, "follow") || !Q_stricmp(op, "track") || !Q_stricmp(op, "path"))
		Q_strncpyz(name, COM_Parse(&cursor), sizeof(name));
	while (cursor && *cursor && count < 10)
	{
		const char *token = COM_Parse(&cursor);
		char *end;
		double number;
		if (!*token) break;
		number = strtod(token, &end);
		if (end == token || *end || !(number >= -10000000 && number <= 10000000)) return qfalse;
		values[count++] = (float)number;
	}
	if (cursor && *COM_Parse(&cursor)) return qfalse;
	if (!Q_stricmp(op, "move") && count == 4) ICam_Move(values, CameraClamp(values[3], 0, 3600000));
	else if (!Q_stricmp(op, "pan") && count == 7) ICam_Pan(values, values + 3, CameraClamp(values[6], 0, 3600000));
	else if (!Q_stricmp(op, "zoom") && count == 2) ICam_Zoom(values[0], CameraClamp(values[1], 0, 3600000));
	else if (!Q_stricmp(op, "fade") && count == 9)
	{
		for (i = 0; i < 8; ++i) values[i] = CameraClamp(values[i], 0, 1);
		ICam_Fade(values, values + 4, CameraClamp(values[8], 0, 3600000));
	}
	else if (!Q_stricmp(op, "shake") && count == 2) ICam_Shake(CameraClamp(values[0], 0, 16), (int)CameraClamp(values[1], 0, 3600000));
	else if (!Q_stricmp(op, "follow") && count == 2) ICam_Follow(name, values[0], values[1]);
	else if (!Q_stricmp(op, "track") && count == 2) GCam_Track(name, values[0], values[1]);
	else if (!Q_stricmp(op, "path") && count == 0) GCam_StartRoff(name);
	else if (!Q_stricmp(op, "distance") && count == 2)
	{
		GCam_Distance(values[0], values[1]);
		GCam_Send(-1, "distance %f %f", values[0], values[1]);
	}
	else if (!Q_stricmp(op, "roll") && count == 2)
	{
		GCam_Roll(values[0], CameraClamp(values[1], 0, 3600000));
		GCam_Send(-1, "roll %f %f", values[0], values[1]);
	}
	else { G_Printf("Invalid campaign camera command: %s\n", op); return qfalse; }
	return qtrue;
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_camera
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_camera
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
