// ROFF campaign movement, derived from Raven/OpenJK (GPL-2.0-or-later).
#include "g_local.h"
#include "g_roff.h"
#include <float.h>

roff_list_t roffs[MAX_ROFFS];
int num_roffs;
qboolean g_bCollidableRoffs;

// Disk integers are always 32 bits. sizeof(long), alignment and byte order
// differ across builds, so never cast the file to a native header struct.
static unsigned int RoffUInt(const unsigned char *p)
{
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
		((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}
static float RoffFloat(const unsigned char *p)
{
	unsigned int bits = RoffUInt(p);
	float value;
	memcpy(&value, &bits, sizeof(value));
	return value;
}
void G_RoffInit(void)
{
	// Cached data belongs to the allocator reset by G_InitGame.
	memset(roffs, 0, sizeof(roffs));
	num_roffs = 0;
	g_bCollidableRoffs = qfalse;
}
static qboolean RoffName(const char *name, char *path, int size)
{
	char base[MAX_QPATH];
	const char *p;
	if (!name || !*name || strlen(name) >= sizeof(base) - 12) return qfalse;
	if (!Q_stricmpn(name, "scripts/", 8)) name += 8;
	Q_strncpyz(base, name, sizeof(base));
	if (strlen(base) > 4 && !Q_stricmp(base + strlen(base) - 4, ".rof")) base[strlen(base) - 4] = 0;
	if (!base[0] || base[0] == '/' || strstr(base, "..") || strstr(base, "//")) return qfalse;
	for (p = base; *p; ++p)
		if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
			(*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '/')) return qfalse;
	Com_sprintf(path, size, "%s/%s.rof", Q3_SCRIPT_DIR, base);
	return qtrue;
}
int G_LoadRoff(const char *fileName)
{
	char file[MAX_QPATH];
	fileHandle_t handle = 0;
	unsigned char *bytes;
	int len, version, count, frameTime, notes, headerSize, stride, offset, i, j;
	int noteOffsets[MAXNOTETRACKS];
	roff_list_t *roff;
	if (!RoffName(fileName, file, sizeof(file))) return 0;
	for (i = 0; i < num_roffs; ++i)
		if (!Q_stricmp(file, roffs[i].fileName)) return i + 1;
	if (num_roffs >= MAX_ROFFS) { G_Printf("ROFF cache full: %s\n", file); return 0; }
	len = trap_FS_FOpenFile(file, &handle, FS_READ);
	if (!handle || len < 12 || len > ROFF_INFO_SIZE)
	{
		if (handle) trap_FS_FCloseFile(handle);
		G_Printf("ROFF missing or invalid size: %s\n", file);
		return 0;
	}
	bytes = (unsigned char *)BG_TempAlloc(len);
	trap_FS_Read(bytes, len, handle);
	trap_FS_FCloseFile(handle);
	if (memcmp(bytes, "ROFF", 4)) goto invalid;
	version = (int)RoffUInt(bytes + 4);
	if (version == ROFF_VERSION)
	{
		float frames = RoffFloat(bytes + 8);
		if (!(frames >= 1 && frames <= MAXNUMDATA)) goto invalid;
		count = (int)frames;
		if (frames != count) goto invalid;
		headerSize = 12; stride = 24; frameTime = 100; notes = 0;
	}
	else if (version == ROFF_VERSION2 && len >= 20)
	{
		count = (int)RoffUInt(bytes + 8);
		frameTime = (int)RoffUInt(bytes + 12);
		notes = (int)RoffUInt(bytes + 16);
		headerSize = 20; stride = 32;
	}
	else goto invalid;
	if (count < 1 || count > MAXNUMDATA || frameTime < 1 || frameTime > 60000 ||
		notes < 0 || notes > MAXNOTETRACKS || count > (len - headerSize) / stride) goto invalid;
	for (i = 0; i < count; ++i)
	{
		const unsigned char *row = bytes + headerSize + i * stride;
		for (j = 0; j < 6; ++j)
		{
			float f = RoffFloat(row + j * 4);
			if (!(f >= -FLT_MAX && f <= FLT_MAX)) goto invalid;
		}
		if (version == ROFF_VERSION2)
		{
			int first = (int)RoffUInt(row + 24), number = (int)RoffUInt(row + 28);
			if (number < 0 || number > notes || (number && (first < 0 || first > notes - number))) goto invalid;
		}
	}
	offset = headerSize + count * stride;
	for (i = 0; i < notes; ++i)
	{
		int start = offset;
		while (offset < len && bytes[offset] && offset - start < NOTETRACKSSIZE) ++offset;
		if (offset >= len || bytes[offset] || offset - start >= NOTETRACKSSIZE) goto invalid;
		noteOffsets[i] = start;
		++offset;
	}
	// Allocate only after every sample, length and note reference is validated.
	roff = &roffs[num_roffs];
	roff->fileName = G_NewString(file);
	roff->type = version;
	roff->frames = roff->NumData = count;
	roff->mFrameTime = frameTime;
	roff->mLerp = 1000.0f / frameTime;
	roff->mNumNoteTracks = notes;
	roff->data = (move_rotate2_t *)G_Alloc(count * sizeof(*roff->data));
	for (i = 0; i < count; ++i)
	{
		const unsigned char *row = bytes + headerSize + i * stride;
		for (j = 0; j < 3; ++j)
		{
			roff->data[i].origin_delta[j] = RoffFloat(row + j * 4);
			roff->data[i].rotate_delta[j] = RoffFloat(row + 12 + j * 4);
		}
		roff->data[i].mStartNote = version == 2 ? (int)RoffUInt(row + 24) : -1;
		roff->data[i].mNumNotes = version == 2 ? (int)RoffUInt(row + 28) : 0;
	}
	if (notes)
	{
		roff->mNoteTrackIndexes = (char **)G_Alloc(notes * sizeof(*roff->mNoteTrackIndexes));
		for (i = 0; i < notes; ++i) roff->mNoteTrackIndexes[i] = G_NewString((char *)bytes + noteOffsets[i]);
	}
	BG_TempFree(len);
	return ++num_roffs;
invalid:
	G_Printf("Invalid ROFF data: %s\n", file);
	BG_TempFree(len);
	return 0;
}
void G_RoffStop(gentity_t *ent)
{
	ent->next_roff_time = 0;
	VectorClear(ent->s.pos.trDelta);
	VectorClear(ent->s.apos.trDelta);
	ent->s.pos.trType = ent->s.apos.trType = TR_STATIONARY;
	VectorCopy(ent->r.currentOrigin, ent->s.pos.trBase);
	VectorCopy(ent->r.currentAngles, ent->s.apos.trBase);
	trap_ICARUS_TaskIDComplete(ent, TID_MOVE_NAV);
}
static int RoffNote(gentity_t *ent, const char *note)
{
	char kind[32], arg[MAX_QPATH], rest[NOTETRACKSSIZE];
	const char *cursor = note;
	Q_strncpyz(kind, COM_Parse(&cursor), sizeof(kind));
	Q_strncpyz(arg, COM_Parse(&cursor), sizeof(arg));
	Q_strncpyz(rest, cursor ? cursor : "", sizeof(rest));
	if (!Q_stricmp(kind, "sound")) G_EntitySound(ent, CHAN_BODY, G_SoundIndex(arg));
	else if (!Q_stricmp(kind, "USE")) trap_ICARUS_RunScript(ent, arg);
	else if (!Q_stricmp(kind, "effect"))
	{
		vec3_t org, angles, offset = {0, 0, 0}, rotation = {0, 0, 0}, forward, right, up;
		char *p;
		for (p = rest; *p; ++p) if (*p == '+') *p = ' ';
		sscanf(rest, "%f %f %f %f %f %f", &offset[0], &offset[1], &offset[2], &rotation[0], &rotation[1], &rotation[2]);
		VectorAdd(ent->r.currentAngles, rotation, angles);
		AngleVectors(ent->r.currentAngles, forward, right, up);
		VectorCopy(ent->r.currentOrigin, org);
		VectorMA(org, offset[0], forward, org); VectorMA(org, offset[1], right, org); VectorMA(org, offset[2], up, org);
		AngleVectors(angles, forward, NULL, NULL);
		G_PlayEffectID(G_EffectIndex(arg), org, forward);
	}
	else if (!Q_stricmp(kind, "loop"))
	{
		Q_strncpyz(rest, COM_Parse(&cursor), sizeof(rest));
		if (!Q_stricmp(arg, "sfx")) ent->s.loopSound = !Q_stricmp(rest, "kill") ? 0 : G_SoundIndex(rest);
		else if (!Q_stricmp(arg, "rof"))
		{
			if (!Q_stricmp(rest, "absolute")) return 2;
			if (!Q_stricmp(rest, "relative")) return 1;
		}
	}
	return 0;
}
void G_Roff(gentity_t *ent)
{
	int id, budget = MAXNUMDATA;
	roff_list_t *roff;
	const char *playingName;
	int generation;
	if (!ent || !ent->inuse || !ent->next_roff_time || ent->next_roff_time > level.time) return;
	id = G_LoadRoff(ent->roffname);
	if (!id) { G_RoffStop(ent); return; }
	roff = &roffs[id - 1];
	playingName = ent->roffname; generation = ent->s.userInt2;
	// Catch up using the original sample timeline, including cinematic skips.
	while (ent->next_roff_time <= level.time && budget-- > 0)
	{
		move_rotate2_t *sample;
		int when = ent->next_roff_time, i, loop = 0;
		if (ent->roff_ctr < 0 || ent->roff_ctr >= roff->frames)
		{
			VectorCopy(ent->pos1, ent->r.currentOrigin);
			VectorCopy(ent->pos2, ent->r.currentAngles);
			G_RoffStop(ent); trap_LinkEntity(ent); return;
		}
		sample = &roff->data[ent->roff_ctr];
		VectorCopy(ent->pos1, ent->s.pos.trBase);
		VectorCopy(ent->pos2, ent->s.apos.trBase);
		VectorScale(sample->origin_delta, roff->mLerp, ent->s.pos.trDelta);
		VectorScale(sample->rotate_delta, roff->mLerp, ent->s.apos.trDelta);
		VectorAdd(ent->pos1, sample->origin_delta, ent->pos1);
		VectorAdd(ent->pos2, sample->rotate_delta, ent->pos2);
		ent->s.pos.trTime = ent->s.apos.trTime = when;
		ent->s.pos.trDuration = ent->s.apos.trDuration = roff->mFrameTime;
		ent->s.pos.trType = ent->s.apos.trType = TR_LINEAR_STOP;
		if (ent->client)
		{
			VectorCopy(ent->pos1, ent->client->ps.origin);
			SetClientViewAngle(ent, ent->pos2);
			VectorCopy(ent->pos1, ent->r.currentOrigin);
			VectorCopy(ent->pos2, ent->r.currentAngles);
			if (ent->NPC) ent->NPC->desiredYaw = ent->pos2[YAW];
		}
		else
		{
			BG_EvaluateTrajectory(&ent->s.pos, level.time, ent->r.currentOrigin);
			BG_EvaluateTrajectory(&ent->s.apos, level.time, ent->r.currentAngles);
		}
		++ent->roff_ctr;
		ent->next_roff_time += roff->mFrameTime;
		for (i = 0; i < sample->mNumNotes && ent->inuse; ++i)
		{
			int action = RoffNote(ent, roff->mNoteTrackIndexes[sample->mStartNote + i]);
			if (action) loop = action;
		}
		if (!ent->inuse || ent->s.userInt2 != generation || ent->roffname != playingName || !ent->next_roff_time) return;
		if (loop)
		{
			ent->roff_ctr = 0;
			if (loop == 2) { VectorClear(ent->pos1); VectorClear(ent->pos2); }
		}
		trap_LinkEntity(ent);
	}
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_roff
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_roff
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
