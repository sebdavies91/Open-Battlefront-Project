/*
 * Campaign rail grid, adapted from OpenJK code/game/g_rail.cpp.
 * Copyright (C) 2000-2013 Raven Software, 2001-2013 Activision,
 * 2013-2015 OpenJK contributors. GNU General Public License version 2.
 *
 * Tracks own a scrolling occupancy grid; lanes restrict its columns. Authored
 * mover brushes are recycled through that grid using networked trajectories.
 */
#include "g_local.h"
#include "g_savegame.h"

#define RAIL_TRACKS 4
#define RAIL_LANES 8
#define RAIL_MOVERS 150
#define RAIL_COLS 32
#define RAIL_ROWS 96
#define RAIL_HISTORY 10

typedef struct {
	char name[MAX_QPATH];
	vec3_t mins, maxs, center, corner, direction, velocity;
	float cell, travelTime;
	int widthAxis, travelAxis, cols, rows, row, perRow;
	int startTime, nextTime, interval;
	qboolean negative, centerLocked;
	int moverCount, movers[RAIL_MOVERS];
	byte occupied[RAIL_COLS][RAIL_ROWS];
} railTrack_t;

typedef struct {
	char name[MAX_QPATH], trackName[MAX_QPATH];
	vec3_t mins, maxs;
	int track, minCol, maxCol, startTime;
} railLane_t;

typedef struct {
	int entityNum, track, lane, cols, rows;
	vec3_t offset;
	qboolean centered, soundPlayed;
} railMover_t;

typedef struct {
	int version, numTracks, numLanes, numMovers;
	qboolean initialized;
	railTrack_t tracks[RAIL_TRACKS];
	railLane_t lanes[RAIL_LANES];
	railMover_t movers[RAIL_MOVERS];
	int sounds[30];
} railState_t;

static railState_t rails;

static float RailSnap(float value, float cell)
{
	int whole = (int)value;
	int offset = abs(whole) % (int)cell;
	if (offset > cell * 0.5f) offset -= (int)cell;
	return whole < 0 ? whole + offset : whole - offset;
}

void Rail_Reset(void)
{
	memset(&rails, 0, sizeof(rails));
	rails.version = 1;
}

static qboolean RailBrush(gentity_t *ent)
{
	if (!ent->model || ent->model[0] != '*') {
		G_Printf("Campaign: %s requires an authored brush model\n", ent->classname);
		G_FreeEntity(ent);
		return qfalse;
	}
	trap_SetBrushModel(ent, ent->model);
	return qtrue;
}

qboolean Rail_Spawn(gentity_t *ent)
{
	int i;
	if (!BG_IsCooperativeGametype(g_gametype.integer) || !ent || !ent->classname) return qfalse;
	if (!strcmp(ent->classname, "rail_track")) {
		railTrack_t *track;
		float travel;
		if (!RailBrush(ent)) return qtrue;
		if (rails.numTracks >= RAIL_TRACKS || !ent->targetname || !*ent->targetname ||
			!isfinite(ent->radius) || ent->radius < 1 || ent->radius > 32768 ||
			!isfinite(ent->speed) || ent->speed <= 0 || ent->speed > 4096) {
			G_Printf("Campaign: invalid rail track %s\n", ent->targetname ? ent->targetname : "(unnamed)");
			G_FreeEntity(ent);
			return qtrue;
		}
		track = &rails.tracks[rails.numTracks++];
		Q_strncpyz(track->name, ent->targetname, sizeof(track->name));
		track->cell = (int)ent->radius;
		track->travelAxis = ent->s.angles[YAW] == 90 || ent->s.angles[YAW] == 270 ? 1 : 0;
		track->widthAxis = 1 - track->travelAxis;
		track->negative = ent->s.angles[YAW] == 180 || ent->s.angles[YAW] == 270;
		VectorCopy(ent->r.mins, track->mins);
		VectorCopy(ent->r.maxs, track->maxs);
		travel = track->maxs[track->travelAxis] - track->mins[track->travelAxis];
		for (i = 0; i < 2; ++i) {
			track->mins[i] = RailSnap(track->mins[i], track->cell);
			track->maxs[i] = RailSnap(track->maxs[i], track->cell);
		}
		track->rows = (int)((track->maxs[track->travelAxis] - track->mins[track->travelAxis]) / track->cell);
		track->cols = (int)((track->maxs[track->widthAxis] - track->mins[track->widthAxis]) / track->cell);
		if (track->rows < 1 || track->cols < 1 || travel <= 0) {
			--rails.numTracks;
			memset(track, 0, sizeof(*track));
			G_Printf("Campaign: empty rail track %s\n", ent->targetname);
			G_FreeEntity(ent);
			return qtrue;
		}
		if (track->rows >= RAIL_ROWS) track->rows = RAIL_ROWS - 1;
		if (track->cols >= RAIL_COLS) track->cols = RAIL_COLS - 1;
		VectorAdd(track->mins, track->maxs, track->center);
		VectorScale(track->center, 0.5f, track->center);
		for (i = 0; i < 2; ++i) track->center[i] = RailSnap(track->center[i], track->cell);
		VectorCopy(track->mins, track->corner);
		if (track->negative) track->corner[track->travelAxis] = track->maxs[track->travelAxis];
		AngleVectors(ent->s.angles, track->direction, NULL, NULL);
		VectorNormalize(track->direction);
		VectorScale(track->direction, ent->speed * track->cell, track->velocity);
		track->travelTime = travel / (ent->speed * track->cell / 1000.0f);
		track->interval = (int)(1000.0f / ent->speed);
		if (track->interval < 1) track->interval = 1;
		track->perRow = ent->count > 0 ? ent->count : 3;
		if (track->perRow > RAIL_MOVERS) track->perRow = RAIL_MOVERS;
		G_SpawnInt("delay", "0", &ent->delay);
		track->startTime = level.time + ent->delay;
		G_FreeEntity(ent);
		return qtrue;
	}
	if (!strcmp(ent->classname, "rail_lane")) {
		railLane_t *lane;
		if (!RailBrush(ent)) return qtrue;
		if (rails.numLanes >= RAIL_LANES || !ent->targetname || !ent->target) {
			G_Printf("Campaign: invalid rail lane\n");
			G_FreeEntity(ent);
			return qtrue;
		}
		lane = &rails.lanes[rails.numLanes++];
		Q_strncpyz(lane->name, ent->targetname, sizeof(lane->name));
		Q_strncpyz(lane->trackName, ent->target, sizeof(lane->trackName));
		VectorCopy(ent->r.mins, lane->mins);
		VectorCopy(ent->r.maxs, lane->maxs);
		G_SpawnInt("delay", "0", &ent->delay);
		lane->startTime = level.time + ent->delay;
		lane->track = -1;
		G_FreeEntity(ent);
		return qtrue;
	}
	if (!strcmp(ent->classname, "rail_mover")) {
		railMover_t *mover;
		if (!RailBrush(ent)) return qtrue;
		if (rails.numMovers >= RAIL_MOVERS || !ent->target) {
			G_Printf("Campaign: invalid rail mover\n");
			G_FreeEntity(ent);
			return qtrue;
		}
		mover = &rails.movers[rails.numMovers++];
		mover->entityNum = ent->s.number;
		mover->centered = (ent->spawnflags & 1) != 0;
		mover->track = mover->lane = -1;
		VectorAdd(ent->r.mins, ent->r.maxs, mover->offset);
		VectorScale(mover->offset, 0.5f, mover->offset);
		mover->offset[2] = 0;
		ent->reached = NULL;
		ent->moverState = MOVER_POS1;
		ent->r.svFlags |= SVF_USE_CURRENT_ORIGIN;
		ent->s.eType = ET_MOVER;
		ent->s.eFlags |= EF_NODRAW;
		ent->r.contents = ent->clipmask = 0;
		ent->s.pos.trType = TR_STATIONARY;
		ent->s.pos.trDuration = ent->s.pos.trTime = 0;
		VectorCopy(ent->pos1, ent->r.currentOrigin);
		VectorCopy(ent->pos1, ent->s.pos.trBase);
		trap_LinkEntity(ent);
		return qtrue;
	}
	return qfalse;
}

void Rail_Initialize(void)
{
	int i, j;
	if (!BG_IsCooperativeGametype(g_gametype.integer) || rails.initialized) return;
	rails.initialized = qtrue;
	for (i = 0; i < rails.numLanes; ++i) {
		railLane_t *lane = &rails.lanes[i];
		for (j = 0; j < rails.numTracks; ++j) {
			railTrack_t *track = &rails.tracks[j];
			if (strcmp(track->name, lane->trackName)) continue;
			lane->track = j;
			lane->minCol = (int)((RailSnap(lane->mins[track->widthAxis], track->cell) - track->mins[track->widthAxis]) / track->cell);
			lane->maxCol = (int)((RailSnap(lane->maxs[track->widthAxis], track->cell) - track->mins[track->widthAxis] - track->cell * 0.5f) / track->cell);
			if (lane->minCol < 0) lane->minCol = 0;
			if (lane->maxCol >= track->cols) lane->maxCol = track->cols - 1;
			break;
		}
		if (lane->track < 0) G_Printf("Campaign: rail lane %s has no track %s\n", lane->name, lane->trackName);
	}
	for (i = 0; i < rails.numMovers; ++i) {
		railMover_t *mover = &rails.movers[i];
		gentity_t *ent = &g_entities[mover->entityNum];
		railTrack_t *track;
		for (j = 0; j < rails.numTracks; ++j)
			if (!strcmp(ent->target, rails.tracks[j].name)) { mover->track = j; break; }
		if (mover->track < 0) {
			for (j = 0; j < rails.numLanes; ++j)
				if (!strcmp(ent->target, rails.lanes[j].name)) {
					mover->lane = j;
					mover->track = rails.lanes[j].track;
					break;
				}
		}
		if (mover->track < 0) {
			G_Printf("Campaign: rail mover has no track/lane %s\n", ent->target);
			continue;
		}
		track = &rails.tracks[mover->track];
		track->movers[track->moverCount++] = i;
		mover->cols = (int)((ent->r.maxs[track->widthAxis] - ent->r.mins[track->widthAxis]) / track->cell) + 1;
		mover->rows = (int)((ent->r.maxs[track->travelAxis] - ent->r.mins[track->travelAxis]) / track->cell) + 1;
		if (mover->rows > track->rows) mover->rows = track->rows;
		if (mover->cols > track->cols) mover->cols = track->cols;
		if (mover->lane >= 0) {
			railLane_t *lane = &rails.lanes[mover->lane];
			int columns = lane->maxCol - lane->minCol + 1;
			if (mover->cols > columns) mover->cols = columns;
		}
	}
	if (rails.numMovers) {
		for (i = 1; i <= 29; ++i) rails.sounds[i-1] = G_SoundIndex(va("sound/effects/woosh%d", i));
		rails.sounds[29] = G_SoundIndex("sound/effects/whoosh_tunnel");
	}
}

static qboolean RailMoverActive(const railMover_t *mover)
{
	const gentity_t *ent = &g_entities[mover->entityNum];
	return ent->inuse && level.time < ent->s.pos.trTime + ent->s.pos.trDuration;
}

static void RailInsert(railTrack_t *track, railMover_t *mover, int column)
{
	int x, y;
	vec3_t start;
	gentity_t *ent = &g_entities[mover->entityNum];
	for (x = 0; x < mover->cols; ++x)
		for (y = 0; y < mover->rows; ++y)
			track->occupied[column+x][(track->row+y) % track->rows] = 1;
	VectorCopy(track->corner, start);
	start[track->widthAxis] += (column + mover->cols * 0.5f) * track->cell;
	start[track->travelAxis] += mover->rows * 0.5f * track->cell * (track->negative ? 1 : -1);
	start[2] = 0;
	if (mover->centered) {
		float delta = track->center[track->widthAxis] - mover->offset[track->widthAxis];
		start[track->widthAxis] = track->center[track->widthAxis];
		if (delta < track->cell * 0.5f) start[track->widthAxis] -= delta;
	}
	VectorSubtract(start, mover->offset, start);
	G_SetOrigin(ent, start);
	VectorCopy(start, ent->s.pos.trBase);
	VectorCopy(track->velocity, ent->s.pos.trDelta);
	ent->s.pos.trTime = level.time;
	ent->s.pos.trDuration = (int)track->travelTime + track->interval * mover->rows;
	ent->s.pos.trType = TR_LINEAR_STOP;
	ent->s.eFlags &= ~EF_NODRAW;
	mover->soundPlayed = qfalse;
	trap_LinkEntity(ent);
}

static void RailTrackUpdate(railTrack_t *track)
{
	int attempt, eraseRow, column;
	track->nextTime = level.time + track->interval;
	for (attempt = 0; attempt < track->perRow; ++attempt) {
		railMover_t *mover = &rails.movers[track->movers[Q_irand(0, track->moverCount-1)]];
		railLane_t *lane = mover->lane >= 0 ? &rails.lanes[mover->lane] : NULL;
		int start = lane ? lane->minCol : 0;
		int stop = (lane ? lane->maxCol + 1 : track->cols) - (mover->cols - 1);
		int choices[RAIL_COLS], count = 0;
		if (RailMoverActive(mover) || !g_entities[mover->entityNum].inuse ||
			level.time < (lane ? lane->startTime : track->startTime) ||
			(mover->centered && track->centerLocked) || mover->cols <= 0 || mover->rows <= 0) continue;
		if (stop <= start) continue;
		if (mover->centered && stop != start + 1) {
			// Center within the authored lane when it is narrower than its track.
			start = (start + stop - 1) / 2;
			stop = start + 1;
		}
		for (column = start; column < stop && count < RAIL_COLS; ++column) choices[count++] = column;
		while (count) {
			int selected = Q_irand(0, count-1), x;
			qboolean freeCell = qtrue;
			column = choices[selected];
			choices[selected] = choices[--count];
			if (column < 0 || column + mover->cols > track->cols) continue;
			for (x = 0; x < mover->cols; ++x)
				if (track->occupied[column+x][track->row]) { freeCell = qfalse; break; }
			if (!freeCell) continue;
			RailInsert(track, mover, column);
			break;
		}
	}
	track->row = (track->row + 1) % track->rows;
	eraseRow = (track->row - (RAIL_HISTORY % track->rows) + track->rows) % track->rows;
	for (column = 0; column < track->cols; ++column) track->occupied[column][eraseRow] = 0;
}

static void RailSound(railMover_t *mover, gentity_t *player)
{
	static const int small[] = {2,4,6,13,17};
	static const int medium[] = {1,3,14,15,16,18,19,20,21,26,27,28};
	static const int large[] = {5,10,11,12,22,23,29};
	static const int support[] = {7,8,9,24,25};
	vec3_t origin, dir, soundPos;
	float distance, fraction;
	int sound;
	gentity_t *event;
	railTrack_t *track = &rails.tracks[mover->track];
	VectorAdd(g_entities[mover->entityNum].r.currentOrigin, mover->offset, origin);
	VectorSubtract(origin, player->r.currentOrigin, dir);
	dir[2] = 0;
	distance = VectorNormalize(dir);
	if (mover->centered && mover->lane < 0) {
		if (distance >= (mover->rows > 10 ? 3000 : 2500)) return;
		VectorCopy(player->r.currentOrigin, soundPos);
		soundPos[2] += 50;
		sound = mover->rows > 10 ? rails.sounds[29] : rails.sounds[support[Q_irand(0,3)]-1];
	} else {
		if (distance >= 1500 || DotProduct(dir, track->direction) <= -0.45f) return;
		fraction = distance / 1500;
		VectorMA(player->r.currentOrigin, distance * fraction * fraction * 0.6f, dir, soundPos);
		if (mover->rows > 4) sound = rails.sounds[large[Q_irand(0,6)]-1];
		else if (mover->rows > 2) sound = rails.sounds[medium[Q_irand(0,11)]-1];
		else sound = rails.sounds[small[Q_irand(0,4)]-1];
	}
	mover->soundPlayed = qtrue;
	if (sound > 0) {
		event = G_TempEntity(soundPos, EV_GENERAL_SOUND);
		if (event) event->s.eventParm = sound;
	}
}

void Rail_Update(void)
{
	int i;
	gentity_t *player;
	if (!BG_IsCooperativeGametype(g_gametype.integer) || !rails.initialized) return;
	for (i = 0; i < rails.numTracks; ++i)
		if (level.time > rails.tracks[i].nextTime && rails.tracks[i].moverCount)
			RailTrackUpdate(&rails.tracks[i]);
	player = G_CampaignPlayer();
	if (player)
		for (i = 0; i < rails.numMovers; ++i)
			if (rails.movers[i].track >= 0 && !rails.movers[i].soundPlayed && RailMoverActive(&rails.movers[i]))
				RailSound(&rails.movers[i], player);
}

void Rail_LockCenterOfTrack(const char *name)
{
	int i;
	if (!name) return;
	for (i = 0; i < rails.numTracks; ++i)
		if (!strcmp(rails.tracks[i].name, name)) rails.tracks[i].centerLocked = qtrue;
}

void Rail_UnLockCenterOfTrack(const char *name)
{
	int i;
	if (!name) return;
	for (i = 0; i < rails.numTracks; ++i)
		if (!strcmp(rails.tracks[i].name, name)) rails.tracks[i].centerLocked = qfalse;
}

void G_SaveRail(qboolean reading)
{
	static railState_t saved;
	int i, j;
	if (!reading) saved = rails;
	G_SaveBlock(reading, OBP_SAVE_TAG('R','A','I','L'), &saved, sizeof(saved));
	if (!reading) return;
	if (saved.version != 1 || saved.numTracks < 0 || saved.numTracks > RAIL_TRACKS ||
		saved.numLanes < 0 || saved.numLanes > RAIL_LANES || saved.numMovers < 0 || saved.numMovers > RAIL_MOVERS)
		G_Error("Invalid campaign rail save header");
	for (i = 0; i < saved.numTracks; ++i) {
		railTrack_t *track = &saved.tracks[i];
		if (!memchr(track->name, 0, MAX_QPATH) || track->cols < 1 || track->cols >= RAIL_COLS ||
			track->rows < 1 || track->rows >= RAIL_ROWS || track->row < 0 || track->row >= track->rows ||
			track->moverCount < 0 || track->moverCount > saved.numMovers || track->interval < 1 ||
			track->widthAxis < 0 || track->widthAxis > 1 || track->travelAxis != 1-track->widthAxis ||
			!isfinite(track->cell) || track->cell < 1 || !isfinite(track->travelTime) || track->travelTime <= 0)
			G_Error("Invalid campaign rail track in save");
		for (j = 0; j < track->moverCount; ++j)
			if (track->movers[j] < 0 || track->movers[j] >= saved.numMovers) G_Error("Invalid campaign rail mover index");
	}
	for (i = 0; i < saved.numLanes; ++i) {
		railLane_t *lane = &saved.lanes[i];
		if (lane->track < -1 || lane->track >= saved.numTracks || !memchr(lane->name,0,MAX_QPATH) ||
			!memchr(lane->trackName,0,MAX_QPATH)) G_Error("Invalid campaign rail lane in save");
	}
	for (i = 0; i < saved.numMovers; ++i) {
		railMover_t *mover = &saved.movers[i];
		if (mover->entityNum < MAX_CLIENTS || mover->entityNum >= MAX_GENTITIES ||
			mover->track < -1 || mover->track >= saved.numTracks || mover->lane < -1 || mover->lane >= saved.numLanes ||
			mover->cols < 0 || mover->cols >= RAIL_COLS || mover->rows < 0 || mover->rows >= RAIL_ROWS)
			G_Error("Invalid campaign rail mover in save");
	}
	rails = saved;
}
