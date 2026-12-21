// Scripted camera presentation. Paths and script completion belong to the server.
#include "cg_local.h"
#include "cg_camera.h"

qboolean in_camera = qfalse;
camera_t client_camera;
static int commandTime = -1;
static qboolean rolling;
static float rollSource, rollDelta, rollDuration;
static int rollTime;

extern qboolean CG_CalcFOVFromX(float fov);
extern void CG_CalcVrect(void);

static int CameraTime(void) { return commandTime >= 0 ? commandTime : cg.time; }
static float CameraClamp(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}
static float CameraFraction(int now, float start, float duration)
{
    return duration <= 0 ? 1.0f : CameraClamp(((float)now - start) / duration, 0, 1);
}

/* Evaluate from the operation's source values, not from the previous frame.
 * Interruptions are sampled at the server timestamp before installing new work. */
static void CameraSample(int now, vec3_t origin, vec3_t angles, float *fov)
{
    int i;
    float f;
    VectorCopy(client_camera.origin, origin);
    VectorCopy(client_camera.angles, angles);
    *fov = client_camera.FOV;
    if (client_camera.info_state & CAMERA_MOVING) {
        f = CameraFraction(now, client_camera.move_time, client_camera.move_duration);
        for (i = 0; i < 3; ++i)
            origin[i] += f * (client_camera.origin2[i] - client_camera.origin[i]);
    }
    if (client_camera.info_state & CAMERA_PANNING) {
        f = CameraFraction(now, client_camera.pan_time, client_camera.pan_duration);
        for (i = 0; i < 3; ++i) angles[i] += f * client_camera.angles2[i];
    }
    if (rolling) {
        f = CameraFraction(now, rollTime, rollDuration);
        angles[ROLL] = rollSource + f * rollDelta;
    }
    if (client_camera.info_state & CAMERA_ACCEL) {
        float seconds = CameraClamp((float)now - client_camera.FOV_time, 0,
            client_camera.FOV_duration) / 1000.0f;
        *fov = client_camera.FOV2 + seconds * client_camera.FOV_vel +
            0.5f * seconds * seconds * client_camera.FOV_acc;
    } else if (client_camera.info_state & CAMERA_ZOOMING) {
        f = CameraFraction(now, client_camera.FOV_time, client_camera.FOV_duration);
        *fov += f * (client_camera.FOV2 - client_camera.FOV);
    }
    *fov = CameraClamp(*fov, 1, 179);
}

void CGCam_Init(void)
{
    int i;
    memset(&client_camera, 0, sizeof(client_camera));
    for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) client_camera.cameraGroup[i] = -1;
    client_camera.trackEntNum = ENTITYNUM_NONE;
    client_camera.FOV = client_camera.FOV2 = CAMERA_DEFAULT_FOV;
    in_camera = rolling = qfalse;
    commandTime = -1;
}

void CGCam_FollowDisable(void)
{
    int i;
    client_camera.info_state &= ~CAMERA_FOLLOWING;
    for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) client_camera.cameraGroup[i] = -1;
    // Authored offsets and tags belong to this follow shot, as in SP.
    client_camera.cameraGroupZOfs = 0;
    client_camera.cameraGroupTag[0] = 0;
}

void CGCam_Enable(void)
{
    if (!in_camera) {
        VectorCopy(cg.predictedPlayerState.origin, client_camera.origin);
        client_camera.origin[2] += cg.predictedPlayerState.viewheight;
        VectorCopy(cg.predictedPlayerState.viewangles, client_camera.angles);
        client_camera.info_state &= CAMERA_FADING;
        CGCam_FollowDisable();
        client_camera.distance = 0;
        client_camera.cameraGroupTag[0] = 0;
        client_camera.cameraGroupZOfs = 0;
        client_camera.FOV = client_camera.FOV2 = CAMERA_DEFAULT_FOV;
        rolling = qfalse;
    }
    client_camera.bar_time = CameraTime();
    client_camera.bar_alpha_source = client_camera.bar_alpha;
    client_camera.bar_alpha_dest = 1;
    client_camera.bar_height_source = client_camera.bar_height;
    client_camera.bar_height_dest = BAR_RATIO;
    client_camera.info_state |= CAMERA_BAR_FADING;
    in_camera = qtrue;
}

void CGCam_Disable(void)
{
    in_camera = qfalse;
    rolling = qfalse;
    client_camera.info_state &= CAMERA_FADING;
    CGCam_FollowDisable();
    client_camera.bar_time = CameraTime();
    client_camera.bar_alpha_source = client_camera.bar_alpha;
    client_camera.bar_alpha_dest = 0;
    client_camera.bar_height_source = client_camera.bar_height;
    client_camera.bar_height_dest = 0;
    client_camera.info_state |= CAMERA_BAR_FADING;
}

void CGCam_SetPosition(vec3_t origin)
{
    client_camera.info_state &= ~CAMERA_MOVING;
    VectorCopy(origin, client_camera.origin);
}
void CGCam_Move(vec3_t dest, float duration)
{
    vec3_t origin, angles;
    float fov;
    CameraSample(CameraTime(), origin, angles, &fov);
    CGCam_SetPosition(origin);
    client_camera.distance = 0;
    if (duration <= 0) { CGCam_SetPosition(dest); return; }
    VectorCopy(dest, client_camera.origin2);
    client_camera.move_time = CameraTime();
    client_camera.move_duration = duration;
    client_camera.info_state |= CAMERA_MOVING;
}

void CGCam_SetAngles(vec3_t angles)
{
    client_camera.info_state &= ~CAMERA_PANNING;
    rolling = qfalse;
    VectorCopy(angles, client_camera.angles);
}
void CGCam_Pan(vec3_t dest, vec3_t direction, float duration)
{
    vec3_t origin, angles;
    float fov, delta;
    int i;
    CameraSample(CameraTime(), origin, angles, &fov);
    CGCam_SetAngles(angles);
    CGCam_FollowDisable();
    client_camera.distance = 0;
    if (duration <= 0) { CGCam_SetAngles(dest); return; }
    for (i = 0; i < 3; ++i) {
        delta = AngleSubtract(dest[i], angles[i]);
        if (direction[i] > 0 && delta < 0) delta += 360;
        if (direction[i] < 0 && delta > 0) delta -= 360;
        client_camera.angles2[i] = delta;
    }
    client_camera.pan_time = CameraTime();
    client_camera.pan_duration = duration;
    client_camera.info_state |= CAMERA_PANNING;
}
void CGCam_SetRoll(float roll)
{
    rolling = qtrue;
    rollSource = roll;
    rollDelta = rollDuration = 0;
    rollTime = CameraTime();
}
void CGCam_Roll(float dest, float duration)
{
    vec3_t origin, angles;
    float fov;
    CameraSample(CameraTime(), origin, angles, &fov);
    rollSource = angles[ROLL];
    rollDelta = AngleSubtract(dest, rollSource);
    rollTime = CameraTime();
    rollDuration = duration > 0 ? duration : 0;
    rolling = qtrue;
}

void CGCam_SetFOV(float fov)
{
    client_camera.info_state &= ~(CAMERA_ZOOMING | CAMERA_ACCEL);
    client_camera.FOV = client_camera.FOV2 = CameraClamp(fov, 1, 179);
}
void CGCam_Zoom(float fov, float duration)
{
    vec3_t origin, angles;
    float current;
    CameraSample(CameraTime(), origin, angles, &current);
    CGCam_SetFOV(current);
    if (duration <= 0) { CGCam_SetFOV(fov); return; }
    client_camera.FOV2 = CameraClamp(fov, 1, 179);
    client_camera.FOV_time = CameraTime();
    client_camera.FOV_duration = duration;
    client_camera.info_state |= CAMERA_ZOOMING;
}
void CGCam_Zoom2(float from, float to, float duration)
{
    CGCam_SetFOV(from);
    CGCam_Zoom(to, duration);
}
void CGCam_ZoomAccel(float initial, float velocity, float acceleration, float duration)
{
    CGCam_SetFOV(initial);
    if (duration <= 0) return;
    client_camera.FOV_vel = velocity;
    client_camera.FOV_acc = acceleration;
    client_camera.FOV_time = CameraTime();
    client_camera.FOV_duration = duration;
    client_camera.info_state |= CAMERA_ACCEL;
}

void CGCam_SetFade(vec4_t dest)
{
    int i;
    client_camera.info_state &= ~CAMERA_FADING;
    for (i = 0; i < 4; ++i)
        client_camera.fade_color[i] = client_camera.fade_source[i] =
            client_camera.fade_dest[i] = CameraClamp(dest[i], 0, 1);
}
void CGCam_Fade(vec4_t source, vec4_t dest, float duration)
{
    int i;
    if (duration <= 0) { CGCam_SetFade(dest); return; }
    for (i = 0; i < 4; ++i) {
        client_camera.fade_source[i] = CameraClamp(source[i], 0, 1);
        client_camera.fade_dest[i] = CameraClamp(dest[i], 0, 1);
    }
    client_camera.fade_time = CameraTime();
    client_camera.fade_duration = duration;
    client_camera.info_state |= CAMERA_FADING;
}
void CGCam_UpdateFade(void)
{
    float f;
    int i;
    if (client_camera.info_state & CAMERA_FADING) {
        f = CameraFraction(cg.time, client_camera.fade_time, client_camera.fade_duration);
        for (i = 0; i < 4; ++i)
            client_camera.fade_color[i] = client_camera.fade_source[i] +
                f * (client_camera.fade_dest[i] - client_camera.fade_source[i]);
        if (f >= 1) client_camera.info_state &= ~CAMERA_FADING;
    }
    if (client_camera.info_state & CAMERA_BAR_FADING) {
        f = CameraFraction(cg.time, client_camera.bar_time, BAR_DURATION);
        client_camera.bar_alpha = client_camera.bar_alpha_source +
            f * (client_camera.bar_alpha_dest - client_camera.bar_alpha_source);
        client_camera.bar_height = client_camera.bar_height_source +
            f * (client_camera.bar_height_dest - client_camera.bar_height_source);
        if (f >= 1) client_camera.info_state &= ~CAMERA_BAR_FADING;
    }
}

void CGCam_Follow(int group[MAX_CAMERA_GROUP_SUBJECTS], float speed, float initLerp)
{
    int i, count = 0;
    vec3_t origin, angles;
    float fov;
    CameraSample(CameraTime(), origin, angles, &fov);
    VectorCopy(angles, client_camera.angles);
    client_camera.info_state &= ~CAMERA_PANNING;
    CGCam_FollowDisable();
    for (i = 0; group && i < MAX_CAMERA_GROUP_SUBJECTS; ++i)
        if (group[i] >= 0 && group[i] < ENTITYNUM_WORLD)
            client_camera.cameraGroup[count++] = group[i];
    if (count) client_camera.info_state |= CAMERA_FOLLOWING;
    client_camera.followSpeed = speed > 0 ? speed : 100;
    client_camera.followInitLerp = initLerp != 0;
}
void CGCam_Distance(float distance, float initLerp)
{
    client_camera.distance = distance > 0 ? distance : 0;
    client_camera.distanceInitLerp = initLerp != 0;
}

static void CameraFollow(vec3_t origin, vec3_t angles)
{
    vec3_t center = {0, 0, 0}, point, direction, desired;
    int i, count = 0;
    float fraction;
    for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) {
        int entnum = client_camera.cameraGroup[i];
        centity_t *ent;
        qboolean tagged = qfalse;
        if (entnum < 0 || entnum >= ENTITYNUM_WORLD) continue;
        ent = &cg_entities[entnum];
        if (!ent->currentValid || ent->currentState.number != entnum) continue;
        CG_CampaignLerpEntity(ent);
        if (ent->ghoul2 && client_camera.cameraGroupTag[0]) {
            int bolt = trap_G2API_AddBolt(ent->ghoul2, 0, client_camera.cameraGroupTag);
            mdxaBone_t matrix;
            if (bolt >= 0 && trap_G2API_GetBoltMatrix(ent->ghoul2, 0, bolt, &matrix,
                ent->lerpAngles, ent->lerpOrigin, cg.time, cgs.gameModels, ent->modelScale)) {
                BG_GiveMeVectorFromMatrix(&matrix, ORIGIN, point);
                tagged = qtrue;
            }
        }
        if (!tagged) {
            VectorCopy(ent->lerpOrigin, point);
            if (ent->currentState.eType == ET_PLAYER || ent->currentState.eType == ET_NPC)
                point[2] += DEFAULT_VIEWHEIGHT;
        }
        point[2] += client_camera.cameraGroupZOfs;
        VectorAdd(center, point, center);
        ++count;
    }
    if (!count) return; // Retain the last good framing while an entity leaves the PVS.
    VectorScale(center, 1.0f / count, center);
    VectorCopy(center, client_camera.subjectPos);
    VectorSubtract(center, origin, direction);
    if (VectorLengthSquared(direction) < 0.0001f) return;
    vectoangles(direction, desired);
    fraction = client_camera.followInitLerp ?
        CameraClamp(cg.frametime * client_camera.followSpeed / 10000.0f, 0, 1) : 1;
    for (i = 0; i < 2; ++i)
        angles[i] = client_camera.angles[i] + fraction * AngleSubtract(desired[i], client_camera.angles[i]);
    client_camera.followInitLerp = qtrue;
    VectorCopy(angles, client_camera.angles);
    if (client_camera.distance > 0) {
        VectorNormalize(direction);
        VectorMA(center, -client_camera.distance, direction, point);
        fraction = client_camera.distanceInitLerp ? CameraClamp(cg.frametime / 100.0f, 0, 1) : 1;
        for (i = 0; i < 3; ++i) origin[i] += fraction * (point[i] - origin[i]);
        client_camera.distanceInitLerp = qtrue;
        VectorCopy(origin, client_camera.origin);
    }
}

void CGCam_Update(void)
{
    float fov;
    CameraSample(cg.time, cg.refdef.vieworg, cg.refdef.viewangles, &fov);
    if ((client_camera.info_state & CAMERA_MOVING) &&
        CameraFraction(cg.time, client_camera.move_time, client_camera.move_duration) >= 1) {
        VectorCopy(cg.refdef.vieworg, client_camera.origin);
        client_camera.info_state &= ~CAMERA_MOVING;
    }
    if ((client_camera.info_state & CAMERA_PANNING) &&
        CameraFraction(cg.time, client_camera.pan_time, client_camera.pan_duration) >= 1) {
        VectorCopy(cg.refdef.viewangles, client_camera.angles);
        client_camera.info_state &= ~CAMERA_PANNING;
    }
    if ((client_camera.info_state & (CAMERA_ZOOMING | CAMERA_ACCEL)) &&
        CameraFraction(cg.time, client_camera.FOV_time, client_camera.FOV_duration) >= 1) {
        CGCam_SetFOV(fov);
    }
    if (client_camera.info_state & CAMERA_FOLLOWING)
        CameraFollow(cg.refdef.vieworg, cg.refdef.viewangles);
    CG_CalcFOVFromX(fov);
    CGCam_UpdateFade();
    CGCam_UpdateShake(cg.refdef.vieworg, cg.refdef.viewangles);
    AnglesToAxis(cg.refdef.viewangles, cg.refdef.viewaxis);
}
void CGCam_RenderScene(void)
{
    memset(&cg.refdef, 0, sizeof(cg.refdef));
    CG_CalcVrect();
    CGCam_Update();
}
void CGCam_DrawWideScreen(void)
{
    vec4_t black = {0, 0, 0, 1};
    CGCam_UpdateFade();
    black[3] = client_camera.bar_alpha;
    if (black[3] > 0 && client_camera.bar_height > 0) {
        CG_FillRect(0, 0, SCREEN_WIDTH, client_camera.bar_height, black);
        CG_FillRect(0, SCREEN_HEIGHT - client_camera.bar_height, SCREEN_WIDTH, client_camera.bar_height, black);
    }
    if (client_camera.fade_color[3] > 0)
        CG_FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, client_camera.fade_color);
}
void CGCam_Shake(float intensity, int duration)
{
    client_camera.shake_intensity = CameraClamp(intensity, 0, MAX_SHAKE_INTENSITY);
    client_camera.shake_duration = duration > 0 ? duration : 0;
    client_camera.shake_start = CameraTime();
}
void CGCam_UpdateShake(vec3_t origin, vec3_t angles)
{
    int i;
    float scale;
    if (client_camera.shake_duration <= 0) return;
    scale = 1 - CameraFraction(cg.time, client_camera.shake_start, client_camera.shake_duration);
    if (scale <= 0) { client_camera.shake_duration = 0; return; }
    scale *= client_camera.shake_intensity;
    for (i = 0; i < 3; ++i) origin[i] += crandom() * scale;
    for (i = 0; i < 2; ++i) angles[i] += crandom() * scale;
}

void CGCam_Smooth( float intensity, int duration )
{
	client_camera.smooth_active= qfalse; // means smooth_origin and angles are valid
	if ( intensity>1.0f||intensity==0.0f||duration<1)
	{
		client_camera.info_state &= ~CAMERA_SMOOTHING;
		return;
	}
	client_camera.info_state |= CAMERA_SMOOTHING;
	client_camera.smooth_intensity = intensity;
	client_camera.smooth_duration = duration;
	client_camera.smooth_start = cg.time;
}

void CGCam_UpdateSmooth( vec3_t origin, vec3_t angles )
{
	float factor;
	int i;

	if (!(client_camera.info_state&CAMERA_SMOOTHING)||cg.time > ( client_camera.smooth_start + client_camera.smooth_duration ))
	{
		client_camera.info_state &= ~CAMERA_SMOOTHING;
		return;
	}
	if (!client_camera.smooth_active)
	{
		client_camera.smooth_active= qtrue;
		VectorCopy(origin,client_camera.smooth_origin);
		return;
	}
	factor=client_camera.smooth_intensity;
	if (client_camera.smooth_duration>200&&cg.time > ( client_camera.smooth_start + client_camera.smooth_duration-100 ))
	{
		factor+=(1.0f-client_camera.smooth_intensity)*
			(100.0f-(client_camera.smooth_start + client_camera.smooth_duration-cg.time))/100.0f;
	}

	for (i=0;i<3;i++)
	{
		client_camera.smooth_origin[i]*=(1.0f-factor);
		client_camera.smooth_origin[i]+=factor*origin[i];
		origin[i]=client_camera.smooth_origin[i];
	}
}


/* All camera operations arrive through the reliable command stream. Track and
 * ROFF traversal stay on the server and produce ordinary pose operations here. */
static qboolean CameraNumber(const char *text, float *out)
{
    char *end;
    double value;
    if (!text || !*text) return qfalse;
    value = strtod(text, &end);
    if (*end || !(value >= -1000000000.0 && value <= 1000000000.0)) return qfalse;
    *out = (float)value;
    return qtrue;
}

qboolean CG_CameraCommand(void)
{
    char op[32], token[MAX_QPATH];
    float args[32];
    long stamp;
    char *stampEnd;
    int argc = trap_Argc(), count, i;
    qboolean valid = qtrue;
    if (!BG_IsCooperativeGametype(cgs.gametype) || argc < 3 || argc > 35) return qfalse;
    trap_Argv(1, token, sizeof(token));
    stamp = strtol(token, &stampEnd, 10);
    if (!*token || *stampEnd || stamp < 0 || stamp > 2147483647) return qfalse;
    trap_Argv(2, op, sizeof(op));
    count = argc - 3;
    if (!Q_stricmp(op, "tag")) {
        if (count != 1) return qfalse;
        trap_Argv(3, token, sizeof(token));
        Q_strncpyz(client_camera.cameraGroupTag, token, sizeof(client_camera.cameraGroupTag));
        return qtrue;
    }
    for (i = 0; i < count; ++i) {
        trap_Argv(i + 3, token, sizeof(token));
        if (!CameraNumber(token, &args[i])) return qfalse;
    }
    commandTime = (int)stamp;
    if (!Q_stricmp(op, "reset") && count == 8 && (args[0] == 0 || args[0] == 1)) {
        CGCam_Init();
        commandTime = (int)stamp;
        in_camera = args[0] != 0;
        CGCam_SetPosition(args + 1);
        CGCam_SetAngles(args + 4);
        CGCam_SetFOV(args[7]);
        client_camera.bar_alpha = client_camera.bar_alpha_dest = in_camera ? 1 : 0;
        client_camera.bar_height = client_camera.bar_height_dest = in_camera ? BAR_RATIO : 0;
    } else if (!Q_stricmp(op, "enable") && !count) CGCam_Enable();
    else if (!Q_stricmp(op, "disable") && !count) CGCam_Disable();
    else if (!Q_stricmp(op, "move") && count == 4) CGCam_Move(args, args[3]);
    else if (!Q_stricmp(op, "pan") && count == 7) CGCam_Pan(args, args + 3, args[6]);
    else if (!Q_stricmp(op, "roll") && count == 2) CGCam_Roll(args[0], args[1]);
    else if (!Q_stricmp(op, "zoom") && count == 2) CGCam_Zoom(args[0], args[1]);
    else if (!Q_stricmp(op, "zoom2") && count == 3) CGCam_Zoom2(args[0], args[1], args[2]);
    else if (!Q_stricmp(op, "zoomaccel") && count == 4) CGCam_ZoomAccel(args[0], args[1], args[2], args[3]);
    else if (!Q_stricmp(op, "fade") && count == 9) CGCam_Fade(args, args + 4, args[8]);
    else if (!Q_stricmp(op, "shake") && count == 2) CGCam_Shake(args[0], (int)args[1]);
    else if (!Q_stricmp(op, "distance") && count == 2) CGCam_Distance(args[0], args[1]);
    else if (!Q_stricmp(op, "zoffset") && count == 1) client_camera.cameraGroupZOfs = args[0];
    else if (!Q_stricmp(op, "follow") && count >= 3 && args[2] >= 0 &&
        args[2] <= MAX_CAMERA_GROUP_SUBJECTS && args[2] == (int)args[2] && count == 3 + (int)args[2]) {
        int subjects[MAX_CAMERA_GROUP_SUBJECTS];
        for (i = 0; i < MAX_CAMERA_GROUP_SUBJECTS; ++i) subjects[i] = -1;
        for (i = 0; i < (int)args[2]; ++i) {
            if (args[3+i] < 0 || args[3+i] >= ENTITYNUM_WORLD || args[3+i] != (int)args[3+i]) {
                valid = qfalse;
                break;
            }
            subjects[i] = (int)args[3+i];
        }
        if (valid) CGCam_Follow(subjects, args[0], args[1]);
    } else valid = qfalse;
    commandTime = -1;
    return valid;
}
