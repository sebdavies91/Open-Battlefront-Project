// Copyright (C) 1999-2000 Id Software, Inc.
//
// g_utils.c -- misc utility functions for game module

#include "g_local.h"
#include "g_ICARUScb.h"
#include "bg_saga.h"
#include "q_shared.h"
//[CoOp]
#include "g_nav.h" //needed for WAYPOINT_NONE define
//[/CoOp]

typedef struct {
  char oldShader[MAX_QPATH];
  char newShader[MAX_QPATH];
  float timeOffset;
} shaderRemap_t;

#define MAX_SHADER_REMAPS 128

int remapCount = 0;
shaderRemap_t remappedShaders[MAX_SHADER_REMAPS];

unsigned int obp_entitySpawnCalls = 0;
unsigned int obp_entityFreeCalls = 0;
unsigned int obp_entityRecentSlotReuses = 0;
unsigned int obp_entityPressureReclaims = 0;
unsigned int obp_entityExpiredEventsFreed = 0;
unsigned int obp_entityOrphanTrackersFreed = 0;
unsigned int obp_entityNpcGoalsFreed = 0;
unsigned int obp_entityBodiesFreed = 0;
unsigned int obp_entityDeadNpcsFreed = 0;
unsigned int obp_entityClientSabersFreed = 0;
unsigned int obp_entityOrphanSabersFreed = 0;
unsigned int obp_entityDisconnectTrackersFreed = 0;
unsigned int obp_entityClientOwnedFreed = 0;
unsigned int obp_entityDeployablesReclaimed = 0;
unsigned int obp_entityMissilesReclaimed = 0;
unsigned int obp_entitySoundTrackersReclaimed = 0;
unsigned int obp_entityMuteEventsAvoided = 0;
unsigned int obp_entitySpawnFailures = 0;
unsigned int obp_entitySpawnSlotChecks = 0;
unsigned int obp_entityFastAppends = 0;
unsigned int obp_entityEventSweeps = 0;
unsigned int obp_entityEarlyEventFrees = 0;

/* R94 allocator state: maintained independently from resettable telemetry. */
static int obp_entityFreeSlots = 0;
static int obp_entitySpawnCursor = MAX_CLIENTS;
static int obp_entityLastEventSweepTime = -1;
static int obp_entityLastOldSlotMissTime = -1;
unsigned int obp_g2QueueCommands = 0;
unsigned int obp_g2QueueEntities = 0;
unsigned int obp_g2QueueDuplicates = 0;
unsigned int obp_g2QueueOverflowSends = 0;

void OBP_ResetEntityLifecycleStats(void)
{
	obp_entitySpawnCalls = 0;
	obp_entityFreeCalls = 0;
	obp_entityRecentSlotReuses = 0;
	obp_entityPressureReclaims = 0;
	obp_entityExpiredEventsFreed = 0;
	obp_entityOrphanTrackersFreed = 0;
	obp_entityNpcGoalsFreed = 0;
	obp_entityBodiesFreed = 0;
	obp_entityDeadNpcsFreed = 0;
	obp_entityClientSabersFreed = 0;
	obp_entityOrphanSabersFreed = 0;
	obp_entityDisconnectTrackersFreed = 0;
	obp_entityClientOwnedFreed = 0;
	obp_entityDeployablesReclaimed = 0;
	obp_entityMissilesReclaimed = 0;
	obp_entitySoundTrackersReclaimed = 0;
	obp_entityMuteEventsAvoided = 0;
	obp_entitySpawnFailures = 0;
	obp_entitySpawnSlotChecks = 0;
	obp_entityFastAppends = 0;
	obp_entityEventSweeps = 0;
	obp_entityEarlyEventFrees = 0;
	obp_g2QueueCommands = 0;
	obp_g2QueueEntities = 0;
	obp_g2QueueDuplicates = 0;
	obp_g2QueueOverflowSends = 0;
}


void OBP_ResetEntityAllocatorState(void)
{
	obp_entityFreeSlots = 0;
	obp_entitySpawnCursor = MAX_CLIENTS;
	obp_entityLastEventSweepTime = -1;
	obp_entityLastOldSlotMissTime = -1;
	/* Used for both map initialization and checkpoint world replacement. */
	G_ResetPendingMissileLinks();
}

void OBP_RebuildEntityAllocatorState(void)
{
	int i;

	/* A restored world replaces the freshly spawned map's slot table. Rebuild
	 * its summary from G_FreeEntity's marker without treating untouched holes
	 * or reserved entity numbers as allocator-owned free slots. Restart the
	 * rotating scan and discard per-frame misses from the previous world. */
	OBP_ResetEntityAllocatorState();
	for (i = MAX_CLIENTS; i < level.num_entities && i < ENTITYNUM_MAX_NORMAL; ++i)
	{
		gentity_t *ent = &g_entities[i];
		if (!ent->inuse && ent->classname && !Q_stricmp(ent->classname, "freed"))
			++obp_entityFreeSlots;
	}
}

void AddRemap(const char *oldShader, const char *newShader, float timeOffset) {
	int i;

	for (i = 0; i < remapCount; i++) {
		if (Q_stricmp(oldShader, remappedShaders[i].oldShader) == 0) {
			// found it, just update this one
			Q_strncpyz(remappedShaders[i].newShader, newShader, sizeof(remappedShaders[i].newShader));
			remappedShaders[i].timeOffset = timeOffset;
			return;
		}
	}
	if (remapCount < MAX_SHADER_REMAPS) {
		Q_strncpyz(remappedShaders[remapCount].newShader, newShader, sizeof(remappedShaders[remapCount].newShader));
		Q_strncpyz(remappedShaders[remapCount].oldShader, oldShader, sizeof(remappedShaders[remapCount].oldShader));
		remappedShaders[remapCount].timeOffset = timeOffset;
		remapCount++;
	}
}

const char *BuildShaderStateConfig(void) {
	static char	buff[MAX_STRING_CHARS*4];
	char out[(MAX_QPATH * 2) + 5];
	int i;
	size_t buffLen = 0;

	memset(buff, 0, sizeof(buff));
	for (i = 0; i < remapCount; i++) {
		size_t outLen;

		Com_sprintf(out, sizeof(out), "%s=%s:%5.2f@",
			remappedShaders[i].oldShader,
			remappedShaders[i].newShader,
			remappedShaders[i].timeOffset);
		out[sizeof(out) - 1] = '\0';
		outLen = strlen(out);

		if (buffLen + outLen >= sizeof(buff))
		{
			break;
		}

		Q_strcat( buff, sizeof( buff ), out);
		buffLen += outLen;
	}
	return buff;
}

/*
=========================================================================

model / sound configstring indexes

=========================================================================
*/

/* R182: sound/effect lookup is a firing hot path, as well as a loading path.
 * Index each asset table once instead of crossing the VM boundary for every
 * preceding configstring on every shot. Store hashes and indices, not copied
 * paths: the engine remains the authority and hash matches are compared with
 * the complete configstring. This also preserves case-sensitive names.
 *
 * All game writes pass through trap_SetConfigstring, which invalidates the
 * affected table. G_InitGame resets the cache, including on map_restart. */
#define OBP_CONFIG_INDEX_BUCKETS 1024
typedef struct {
	int start;
	int max;
	int firstEmpty;
	qboolean ready;
	int heads[OBP_CONFIG_INDEX_BUCKETS];
} obpConfigIndexTable_t;

static obpConfigIndexTable_t obp_configIndexTables[] = {
	{ CS_MODELS, MAX_MODELS },
	{ CS_SOUNDS, MAX_SOUNDS },
	{ CS_ICONS, MAX_ICONS },
	{ CS_G2BONES, MAX_G2BONES },
	{ CS_AMBIENT_SET, MAX_AMBIENT_SETS },
	{ CS_EFFECTS, MAX_FX },
	{ CS_BSP_MODELS, MAX_SUB_BSP }
};
static unsigned int obp_configIndexHashes[MAX_CONFIGSTRINGS];
static int obp_configIndexNext[MAX_CONFIGSTRINGS];

void G_ResetConfigstringIndexCache(void)
{
	unsigned int t;
	for (t = 0; t < (sizeof(obp_configIndexTables) / sizeof(obp_configIndexTables[0])); ++t)
	{
		obp_configIndexTables[t].ready = qfalse;
	}
}

void G_InvalidateConfigstringIndexCache(int num)
{
	unsigned int t;
	for (t = 0; t < (sizeof(obp_configIndexTables) / sizeof(obp_configIndexTables[0])); ++t)
	{
		obpConfigIndexTable_t *table = &obp_configIndexTables[t];
		if (num > table->start && num < table->start + table->max)
		{
			table->ready = qfalse;
			return;
		}
	}
}

static unsigned int G_ConfigstringIndexHash(const char *name)
{
	unsigned int hash = 2166136261u;
	while (*name)
	{
		hash = (hash ^ (unsigned char)*name++) * 16777619u;
	}
	return hash;
}

static void G_CacheConfigstringIndex(obpConfigIndexTable_t *table,
	int index, const char *name)
{
	unsigned int hash = G_ConfigstringIndexHash(name);
	unsigned int bucket = hash & (OBP_CONFIG_INDEX_BUCKETS - 1);
	int absoluteIndex = table->start + index;
	obp_configIndexHashes[absoluteIndex] = hash;
	obp_configIndexNext[absoluteIndex] = table->heads[bucket];
	table->heads[bucket] = index;
}

static int G_FindConfigstringIndex(const char *name, int start, int max, qboolean create)
{
	obpConfigIndexTable_t *table = NULL;
	unsigned int t, hash;
	int i, match = 0;
	char s[MAX_STRING_CHARS];

	if (!name || !name[0])
	{
		return 0;
	}
	for (t = 0; t < (sizeof(obp_configIndexTables) / sizeof(obp_configIndexTables[0])); ++t)
	{
		if (obp_configIndexTables[t].start == start && obp_configIndexTables[t].max == max)
		{
			table = &obp_configIndexTables[t];
			break;
		}
	}
	if (!table)
	{
		G_Error("G_FindConfigstringIndex: unknown asset table %d/%d", start, max);
		return 0;
	}
	if (!table->ready)
	{
		memset(table->heads, 0, sizeof(table->heads));
		for (i = 1; i < max; ++i)
		{
			trap_GetConfigstring(start + i, s, sizeof(s));
			if (!s[0]) break;
			G_CacheConfigstringIndex(table, i, s);
		}
		table->firstEmpty = i;
		table->ready = qtrue;
	}

	hash = G_ConfigstringIndexHash(name);
	for (i = table->heads[hash & (OBP_CONFIG_INDEX_BUCKETS - 1)]; i;
		i = obp_configIndexNext[start + i])
	{
		if (obp_configIndexHashes[start + i] != hash) continue;
		trap_GetConfigstring(start + i, s, sizeof(s));
		if (!strcmp(s, name) && (!match || i < match)) match = i;
	}
	if (match) return match;
	if (!create) return 0;

	i = table->firstEmpty;
	if (i == max)
	{
		G_Error("G_FindConfigstringIndex: overflow (%d/%d, %s)", start, max, name);
		return 0;
	}
	trap_SetConfigstring(start + i, name);
	G_CacheConfigstringIndex(table, i, name);

	/* The setter invalidates the cache. This known append can update it directly.
	 * Also read past a filled hole: external table edits must retain the original
	 * first-empty allocation and lowest-index match behavior. */
	for (table->firstEmpty = i + 1; table->firstEmpty < max; ++table->firstEmpty)
	{
		trap_GetConfigstring(start + table->firstEmpty, s, sizeof(s));
		if (!s[0]) break;
		G_CacheConfigstringIndex(table, table->firstEmpty, s);
	}
	table->ready = qtrue;
	return i;
}

/*
Ghoul2 Insert Start
*/

int G_BoneIndex( const char *name ) {
	return G_FindConfigstringIndex (name, CS_G2BONES, MAX_G2BONES, qtrue);
}
/*
Ghoul2 Insert End
*/

int G_ModelIndex( const char *name ) {
#ifdef _DEBUG_MODEL_PATH_ON_SERVER
	//debug to see if we are shoving data into configstrings for models that don't exist, and if
	//so, where we are doing it from -rww
	fileHandle_t fh;

	trap_FS_FOpenFile(name, &fh, FS_READ);
	if (!fh)
	{ //try models/ then, this is assumed for registering models
		trap_FS_FOpenFile(va("models/%s", name), &fh, FS_READ);
		if (!fh)
		{
			Com_Printf("ERROR: Server tried to modelindex %s but it doesn't exist.\n", name);
		}
	}

	if (fh)
	{
		trap_FS_FCloseFile(fh);
	}
#endif
	return G_FindConfigstringIndex (name, CS_MODELS, MAX_MODELS, qtrue);
}

int	G_IconIndex( const char* name ) 
{
	assert(name && name[0]);
	return G_FindConfigstringIndex (name, CS_ICONS, MAX_ICONS, qtrue);
}

int G_SoundIndex( const char *name ) {
	int soundIndex;

	assert(name && name[0]);
	soundIndex = G_FindConfigstringIndex(name, CS_SOUNDS, MAX_SOUNDS, qtrue);
	if (soundIndex < 0 || soundIndex >= MAX_SOUNDS)
	{
		Com_Error(ERR_DROP, "G_SoundIndex: invalid sound index %d for %s", soundIndex, name);
	}
	return soundIndex;
}


/*
=================
G_SoundSetExists

JA/MP can load JK2 single-player BSPs that reference ambient soundSets not
present in the active sound/sound.txt.  Do not publish those missing names into
CS_AMBIENT_SET, because the client ambient parser treats missing precache
entries as fatal during loading.
=================
*/
static qboolean G_SoundSetExists( const char *name )
{
	static char		*soundText = NULL;
	static int		soundTextLoaded = 0;
	fileHandle_t	f;
	int				len;
	const char		*p;
	char			*token;

	if ( !name || !name[0] )
	{
		return qfalse;
	}

	if ( !soundTextLoaded )
	{
		soundTextLoaded = 1;

		len = trap_FS_FOpenFile( "sound/sound.txt", &f, FS_READ );
		if ( !f || len <= 0 )
		{
			if ( f )
			{
				trap_FS_FCloseFile( f );
			}

			// Preserve original behavior if sound.txt cannot be inspected.
			return qtrue;
		}

		soundText = (char *)G_Alloc( len + 1 );
		if ( !soundText )
		{
			trap_FS_FCloseFile( f );
			return qtrue;
		}

		trap_FS_Read( soundText, len, f );
		soundText[len] = '\0';
		trap_FS_FCloseFile( f );
	}

	if ( !soundText )
	{
		return qtrue;
	}

	p = soundText;
	while ( 1 )
	{
		token = COM_ParseExt( &p, qtrue );
		if ( !token || !token[0] )
		{
			break;
		}

		if ( !Q_stricmp( token, "generalSet" ) ||
			 !Q_stricmp( token, "localSet" ) ||
			 !Q_stricmp( token, "bmodelSet" ) )
		{
			token = COM_ParseExt( &p, qtrue );
			if ( token && token[0] && !Q_stricmp( token, name ) )
			{
				return qtrue;
			}
		}
	}

	return qfalse;
}

int G_SoundSetIndex(const char *name)
{
	if ( !G_SoundSetExists( name ) )
	{
		G_Printf( S_COLOR_YELLOW "WARNING: skipping missing ambient soundSet '%s'\n", name ? name : "<NULL>" );
		return 0;
	}

	return G_FindConfigstringIndex (name, CS_AMBIENT_SET, MAX_AMBIENT_SETS, qtrue);
}

int G_EffectIndex( const char *name )
{
	return G_FindConfigstringIndex (name, CS_EFFECTS, MAX_FX, qtrue);
}

int G_BSPIndex( const char *name )
{
	return G_FindConfigstringIndex (name, CS_BSP_MODELS, MAX_SUB_BSP, qtrue);
}

//=====================================================================


//see if we can or should allow this guy to use a custom skeleton -rww
qboolean G_PlayerHasCustomSkeleton(gentity_t *ent)
{
	/*
	siegeClass_t *scl;

	if (g_gametype.integer != GT_SIEGE)
	{ //only in siege
		return qfalse;
	}

	if (ent->s.number >= MAX_CLIENTS ||
		!ent->client ||
		ent->client->siegeClass == -1)
	{ //invalid class
		return qfalse;
	}

	scl = &bgSiegeClasses[ent->client->siegeClass];
	if (!(scl->classflags & (1<<CFL_CUSTOMSKEL)))
	{ //class is not flagged for this
		return qfalse;
	}

	return qtrue;
	*/
	return qfalse;
}

/*
================
G_TeamCommand

Broadcasts a command to only a specific team
================
*/
void G_TeamCommand( team_t team, char *cmd ) {
	int		i;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( level.clients[i].pers.connected == CON_CONNECTED ) {
			if ( level.clients[i].sess.sessionTeam == team ) {
				trap_SendServerCommand( i, va("%s", cmd ));
			}
		}
	}
}


/*
=============
G_Find

Searches all active entities for the next one that holds
the matching string at fieldofs (use the FOFS() macro) in the structure.

Searches beginning at the entity after from, or the beginning if NULL
NULL will be returned if the end of the list is reached.

=============
*/
gentity_t *G_Find (gentity_t *from, int fieldofs, const char *match)
{
	char	*s;

	if (!from)
		from = g_entities;
	else
		from++;

	for ( ; from < &g_entities[level.num_entities] ; from++)
	{
		if (!from->inuse)
			continue;
		s = *(char **) ((byte *)from + fieldofs);
		if (!s)
			continue;
		if (!Q_stricmp (s, match))
			return from;
	}

	return NULL;
}



/*
============
G_RadiusList - given an origin and a radius, return all entities that are in use that are within the list
============
*/
int G_RadiusList ( vec3_t origin, float radius,	gentity_t *ignore, qboolean takeDamage, gentity_t *ent_list[MAX_GENTITIES])					  
{
	float		dist;
	gentity_t	*ent;
	int			entityList[MAX_GENTITIES];
	int			numListedEntities;
	vec3_t		mins, maxs;
	vec3_t		v;
	int			i, e;
	int			ent_count = 0;

	if ( radius < 1 ) 
	{
		radius = 1;
	}

	for ( i = 0 ; i < 3 ; i++ ) 
	{
		mins[i] = origin[i] - radius;
		maxs[i] = origin[i] + radius;
	}

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES );

	for ( e = 0 ; e < numListedEntities ; e++ ) 
	{
		ent = &g_entities[entityList[ e ]];

		if ((ent == ignore) || !(ent->inuse) || ent->takedamage != takeDamage)
			continue;

		// find the distance from the edge of the bounding box
		for ( i = 0 ; i < 3 ; i++ ) 
		{
			if ( origin[i] < ent->r.absmin[i] ) 
			{
				v[i] = ent->r.absmin[i] - origin[i];
			} else if ( origin[i] > ent->r.absmax[i] ) 
			{
				v[i] = origin[i] - ent->r.absmax[i];
			} else 
			{
				v[i] = 0;
			}
		}

		dist = VectorLength( v );
		if ( dist >= radius ) 
		{
			continue;
		}
		
		// ok, we are within the radius, add us to the incoming list
		ent_list[ent_count] = ent;
		ent_count++;

	}
	// we are done, return how many we found
	return(ent_count);
}


//----------------------------------------------------------
void G_Throw( gentity_t *targ, vec3_t newDir, float push )
//----------------------------------------------------------
{
	vec3_t	kvel;
	float	mass;

	if ( targ->physicsBounce > 0 )	//overide the mass
	{
		mass = targ->physicsBounce;
	}
	else
	{
		mass = 200;
	}

	if ( g_gravity.value > 0 )
	{
		VectorScale( newDir, g_knockback.value * (float)push / mass * 0.8, kvel );
		kvel[2] = newDir[2] * g_knockback.value * (float)push / mass * 1.5;
	}
	else
	{
		VectorScale( newDir, g_knockback.value * (float)push / mass, kvel );
	}

	kvel[2]*=2;

	if ( targ->client )
	{
		VectorAdd( targ->client->ps.velocity, kvel, targ->client->ps.velocity );
	}
	else if ( targ->s.pos.trType != TR_STATIONARY && targ->s.pos.trType != TR_LINEAR_STOP && targ->s.pos.trType != TR_NONLINEAR_STOP )
	{
		VectorAdd( targ->s.pos.trDelta, kvel, targ->s.pos.trDelta );
		VectorCopy( targ->r.currentOrigin, targ->s.pos.trBase );
		targ->s.pos.trTime = level.time;
	}
	else
	{
		targ->s.pos.trType = TR_GRAVITY;
		VectorAdd( targ->s.pos.trDelta, kvel, targ->s.pos.trDelta );
		VectorCopy( targ->r.currentOrigin, targ->s.pos.trBase );

		targ->s.pos.trTime = level.time;
	}

	// set the timer so that the other client can't cancel
	// out the movement immediately
	if ( targ->client && !targ->client->ps.pm_time ) 
	{
		int		t;

		t = push * 2;

		if ( t < 50 ) 
		{
			t = 50;
		}
		if ( t > 200 ) 
		{
			t = 200;
		}
		targ->client->ps.pm_time = t;
		targ->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
	}
}

//methods of creating/freeing "fake" dynamically allocated client entity structures.
//You ABSOLUTELY MUST free this client after creating it before game shutdown. If
//it is left around you will have a memory leak, because true dynamic memory is
//allocated by the exe.
void G_FreeFakeClient(gclient_t **cl)
{ //or not, the dynamic stuff is busted somehow at the moment. Yet it still works in the test.
  //I think something is messed up in being able to cast the memory to stuff to modify it,
  //while modifying it directly seems to work fine.
	//trap_TrueFree((void **)cl);
}

//allocate a veh object
#define MAX_VEHICLES_AT_A_TIME		(4 * MAX_CLIENTS)
static Vehicle_t g_vehiclePool[MAX_VEHICLES_AT_A_TIME];
static qboolean g_vehiclePoolOccupied[MAX_VEHICLES_AT_A_TIME];
static qboolean g_vehiclePoolInit = qfalse;
void G_AllocateVehicleObject(Vehicle_t **pVeh)
{
	int i = 0;

	if (!g_vehiclePoolInit)
	{
		g_vehiclePoolInit = qtrue;
		memset(g_vehiclePoolOccupied, 0, sizeof(g_vehiclePoolOccupied));
	}

	while (i < MAX_VEHICLES_AT_A_TIME)
	{ //iterate through and try to find a free one
		if (!g_vehiclePoolOccupied[i])
		{
			g_vehiclePoolOccupied[i] = qtrue;
			memset(&g_vehiclePool[i], 0, sizeof(Vehicle_t));
			*pVeh = &g_vehiclePool[i];
			return;
		}
		i++;
	}
	Com_Error(ERR_DROP, "Ran out of vehicle pool slots.");
}

//free the pointer, sort of a lame method
void G_FreeVehicleObject(Vehicle_t *pVeh)
{
	int i = 0;
	while (i < MAX_VEHICLES_AT_A_TIME)
	{
		if (g_vehiclePoolOccupied[i] &&
			&g_vehiclePool[i] == pVeh)
		{ //guess this is it
			g_vehiclePoolOccupied[i] = qfalse;
			break;
		}
		i++;
	}
}

gclient_t *gClPtrs[MAX_GENTITIES];

void G_ResetVehiclePool(void)
{
	memset(g_vehiclePool, 0, sizeof(g_vehiclePool));
	memset(g_vehiclePoolOccupied, 0, sizeof(g_vehiclePoolOccupied));
	g_vehiclePoolInit = qtrue;
}

void G_ResetEntityPools(void)
{
	memset(gClPtrs, 0, sizeof(gClPtrs));
	G_ResetVehiclePool();
}

void G_CreateFakeClient(int entNum, gclient_t **cl)
{
	if (!cl)
	{
		return;
	}

	*cl = NULL;
	if (entNum < MAX_CLIENTS || entNum >= MAX_GENTITIES)
	{
		Com_Printf("G_CreateFakeClient: invalid NPC entity number %d\n", entNum);
		return;
	}

	//trap_TrueMalloc((void **)cl, sizeof(gclient_t));
	if (!gClPtrs[entNum])
	{
		gClPtrs[entNum] = (gclient_t *) BG_Alloc(sizeof(gclient_t));
	}
	*cl = gClPtrs[entNum];
}

//call this on game shutdown to run through and get rid of all the lingering client pointers.
void G_CleanAllFakeClients(void)
{
	int i = MAX_CLIENTS; //start off here since all ents below have real client structs.
	gentity_t *ent;

	while (i < MAX_GENTITIES)
	{
		ent = &g_entities[i];

		if (ent->inuse && ent->s.eType == ET_NPC && ent->client)
		{
			G_FreeFakeClient(&ent->client);
		}
		i++;
	}
}

/*
=============
G_SetAnim

Finally reworked PM_SetAnim to allow non-pmove calls, so we take our
local anim index into account and make the call -rww
=============
*/
void BG_SetAnim(playerState_t *ps, animation_t *animations, int setAnimParts,int anim,int setAnimFlags, int blendTime);

void G_SetAnim(gentity_t *ent, usercmd_t *ucmd, int setAnimParts, int anim, int setAnimFlags, int blendTime)
{
#if 0 //old hackish way
	pmove_t pmv;

	assert(ent && ent->inuse && ent->client);

	memset (&pmv, 0, sizeof(pmv));
	pmv.ps = &ent->client->ps;
	pmv.animations = bgAllAnims[ent->localAnimIndex].anims;
	if (!ucmd)
	{
		pmv.cmd = ent->client->pers.cmd;
	}
	else
	{
		pmv.cmd = *ucmd;
	}
	pmv.trace = trap_Trace;
	pmv.pointcontents = trap_PointContents;
	pmv.gametype = g_gametype.integer;

	//don't need to bother with ghoul2 stuff, it's not even used in PM_SetAnim.
	pm = &pmv;
	PM_SetAnim(setAnimParts, anim, setAnimFlags, blendTime);
#else //new clean and shining way!
	assert(ent->client);
    BG_SetAnim(&ent->client->ps, bgAllAnims[ent->localAnimIndex].anims, setAnimParts,
		anim, setAnimFlags, blendTime);
#endif
}


/*
=============
G_PickTarget

Selects a random entity from among the targets
=============
*/
#define MAXCHOICES	32

gentity_t *G_PickTarget (char *targetname)
{
	gentity_t	*ent = NULL;
	int		num_choices = 0;
	gentity_t	*choice[MAXCHOICES];

	if (!targetname)
	{
		G_Printf("G_PickTarget called with NULL targetname\n");
		return NULL;
	}

	while(1)
	{
		ent = G_Find (ent, FOFS(targetname), targetname);
		if (!ent)
			break;
		choice[num_choices++] = ent;
		if (num_choices == MAXCHOICES)
			break;
	}

	if (!num_choices)
	{
		G_Printf("G_PickTarget: target %s not found\n", targetname);
		return NULL;
	}

	return choice[rand() % num_choices];
}

void GlobalUse(gentity_t *self, gentity_t *other, gentity_t *activator)
{
	if (!self || (self->flags & FL_INACTIVE))
	{
		return;
	}

	if (!self->use)
	{
		return;
	}
	self->use(self, other, activator);
}

void G_UseTargets2( gentity_t *ent, gentity_t *activator, const char *string ) {
	gentity_t		*t;
	
	if ( !ent ) {
		return;
	}

	if (ent->targetShaderName && ent->targetShaderNewName) {
		float f = level.time * 0.001;
		AddRemap(ent->targetShaderName, ent->targetShaderNewName, f);
		trap_SetConfigstring(CS_SHADERSTATE, BuildShaderStateConfig());
	}

	if ( !string || !string[0] ) {
		return;
	}

	t = NULL;
	while ( (t = G_Find (t, FOFS(targetname), string)) != NULL ) {
		if ( t == ent ) {
			G_Printf ("WARNING: Entity used itself.\n");
		} else {
			if ( t->use ) {
				GlobalUse(t, ent, activator);
			}
		}
		if ( !ent->inuse ) {
			G_Printf("entity was removed while using targets\n");
			return;
		}
	}
}
/*
==============================
G_UseTargets

"activator" should be set to the entity that initiated the firing.

Search for (string)targetname in all entities that
match (string)self.target and call their .use function

==============================
*/
void G_UseTargets( gentity_t *ent, gentity_t *activator )
{
	if (!ent)
	{
		return;
	}
	G_UseTargets2(ent, activator, ent->target);
}


/*
=============
TempVector

This is just a convenience function
for making temporary vectors for function calls
=============
*/
float	*tv( float x, float y, float z ) {
	static	int		index;
	static	vec3_t	vecs[8];
	float	*v;

	// use an array so that multiple tempvectors won't collide
	// for a while
	v = vecs[index];
	index = (index + 1)&7;

	v[0] = x;
	v[1] = y;
	v[2] = z;

	return v;
}


/*
=============
VectorToString

This is just a convenience function
for printing vectors
=============
*/
char	*vtos( const vec3_t v ) {
	static	int		index;
	static	char	str[8][32];
	char	*s;

	// use an array so that multiple vtos won't collide
	s = str[index];
	index = (index + 1)&7;

	Com_sprintf (s, 32, "(%i %i %i)", (int)v[0], (int)v[1], (int)v[2]);

	return s;
}


/*
===============
G_SetMovedir

The editor only specifies a single value for angles (yaw),
but we have special constants to generate an up or down direction.
Angles will be cleared, because it is being used to represent a direction
instead of an orientation.
===============
*/
void G_SetMovedir( vec3_t angles, vec3_t movedir ) {
	static vec3_t VEC_UP		= {0, -1, 0};
	static vec3_t MOVEDIR_UP	= {0, 0, 1};
	static vec3_t VEC_DOWN		= {0, -2, 0};
	static vec3_t MOVEDIR_DOWN	= {0, 0, -1};

	if ( VectorCompare (angles, VEC_UP) ) {
		VectorCopy (MOVEDIR_UP, movedir);
	} else if ( VectorCompare (angles, VEC_DOWN) ) {
		VectorCopy (MOVEDIR_DOWN, movedir);
	} else {
		AngleVectors (angles, movedir, NULL, NULL);
	}
	VectorClear( angles );
}


/*
====================
G_EntityActivatorRoot

Resolve the controlling entity for spawned AI/helpers.  Keep this deliberately
bounded: malformed map relationships must never form an infinite owner loop.
====================
*/
static gentity_t *G_EntityActivatorRoot( gentity_t *ent )
{
	gentity_t *visited[8];
	gentity_t *current = ent;
	int depth;

	if ( !current || !current->inuse )
	{
		return NULL;
	}

	for ( depth = 0; depth < 8; ++depth )
	{
		gentity_t *next = NULL;
		int i;

		visited[depth] = current;

		if ( current->originalactivator && current->originalactivator->inuse &&
			 current->originalactivator != current )
		{
			next = current->originalactivator;
		}
		else if ( current->activator && current->activator->inuse &&
				  current->activator != current )
		{
			next = current->activator;
		}
		else if ( current->r.ownerNum >= 0 && current->r.ownerNum < ENTITYNUM_WORLD &&
				  current->r.ownerNum != current->s.number &&
				  g_entities[current->r.ownerNum].inuse )
		{
			next = &g_entities[current->r.ownerNum];
		}
		else if ( current->parent && current->parent->inuse && current->parent != current )
		{
			next = current->parent;
		}

		if ( !next )
		{
			break;
		}

		for ( i = 0; i <= depth; ++i )
		{
			if ( visited[i] == next )
			{
				return next;
			}
		}
		current = next;
	}

	return current;
}

qboolean G_EntitiesShareActivator( gentity_t *first, gentity_t *second )
{
	gentity_t *firstRoot;
	gentity_t *secondRoot;

	if ( !first || !second || first == second )
	{
		return ( first && second && first == second ) ? qtrue : qfalse;
	}

	firstRoot = G_EntityActivatorRoot( first );
	secondRoot = G_EntityActivatorRoot( second );

	return ( firstRoot && secondRoot && firstRoot == secondRoot ) ? qtrue : qfalse;
}

void G_InitGentity( gentity_t *e ) {
	const int entNum = (int)(e - g_entities);

	/* Direct slot reuse must never inherit a previous missile's pending link. */
	G_ClearPendingMissileLink(entNum);

	/* G_FreeEntity marks allocator-owned free slots with classname "freed".
	 * Account for direct slot reuse (notably saber helpers) as well as G_Spawn. */
	if (!e->inuse && entNum >= MAX_CLIENTS && e->classname &&
		!Q_stricmp(e->classname, "freed") && obp_entityFreeSlots > 0)
	{
		obp_entityFreeSlots--;
	}

	e->inuse = qtrue;
	e->classname = "noclass";
	e->s.number = entNum;
	G_CampaignEntityInit(e);
	e->r.ownerNum = ENTITYNUM_NONE;
	e->s.modelGhoul2 = 0; //assume not

	trap_ICARUS_FreeEnt( e );	//ICARUS information must be added after this point
}

//give us some decent info on all the active ents -rww
//[CoOp] - unstaticed this function to be able to do some testing to see what entities
//are causing map crashes.
void G_SpewEntList(void)
//static void G_SpewEntList(void)
//[/CoOp]
{
	int i = 0;
	int numNPC = 0;

	int numProjectile = 0;
	int numTempEnt = 0;
	int numTempEntST = 0;
	char className[MAX_STRING_CHARS];
	gentity_t *ent;
	char *str;
#ifdef FINAL_BUILD
	#define VM_OR_FINAL_BUILD
#elif defined Q3_VM
	#define VM_OR_FINAL_BUILD
#endif

#ifndef VM_OR_FINAL_BUILD
	fileHandle_t fh;
	trap_FS_FOpenFile("entspew.txt", &fh, FS_WRITE);
#endif

	while (i < ENTITYNUM_MAX_NORMAL)
	{
		ent = &g_entities[i];
		if (ent->inuse)
		{
			if (ent->s.eType == ET_NPC)
			{
				numNPC++;
			}
			else if (ent->s.eType == ET_MISSILE)
			{
				numProjectile++;
			}
			else if (ent->freeAfterEvent)
			{
				numTempEnt++;
				if (ent->s.eFlags & EF_SOUNDTRACKER)
				{
					numTempEntST++;
				}

				str = va("TEMPENT %4i: EV %i\n", ent->s.number, ent->s.eType-ET_EVENTS);
				Com_Printf(str);
#ifndef VM_OR_FINAL_BUILD
				if (fh)
				{
					trap_FS_Write(str, strlen(str), fh);
				}
#endif
			}

			if (ent->classname && ent->classname[0])
			{
				Q_strncpyz(className, ent->classname, sizeof(className));
			}
			else
			{
				Q_strncpyz(className, "Unknown", sizeof(className));
			}
			str = va("ENT %4i: Classname %s\n", ent->s.number, className);
			Com_Printf(str);
#ifndef VM_OR_FINAL_BUILD
			if (fh)
			{
				trap_FS_Write(str, strlen(str), fh);
			}
#endif
		}

		i++;
	}

	str = va("TempEnt count: %i\nTempEnt ST: %i\nNPC count: %i\nProjectile count: %i\n", numTempEnt, numTempEntST, numNPC, numProjectile);
	Com_Printf(str);
#ifndef VM_OR_FINAL_BUILD
	if (fh)
	{
		trap_FS_Write(str, strlen(str), fh);
		trap_FS_FCloseFile(fh);
	}
#endif
}


//[NOBODYQUE]
static qboolean G_SoundTrackerReferenced(const gentity_t *tracker)
{
	int ownerNum;
	int ch;
	gentity_t *owner;

	if (!tracker || !tracker->inuse || !(tracker->s.eFlags & EF_SOUNDTRACKER))
	{
		return qfalse;
	}

	ownerNum = tracker->s.trickedentindex[0];
	if (ownerNum < 0 || ownerNum >= level.num_entities)
	{
		return qfalse;
	}

	owner = &g_entities[ownerNum];
	if (!owner->inuse || !owner->client)
	{
		return qfalse;
	}

	for (ch = 0; ch < TRACK_CHANNEL_MAX; ch++)
	{
		if (owner->client->ps.fd.killSoundEntIndex[ch] == tracker->s.number)
		{
			return qtrue;
		}
	}
	return qfalse;
}

static qboolean G_ClientSaberReferenced(const gentity_t *saber)
{
	int ownerNum;
	gentity_t *owner;

	if (!saber || !saber->inuse || !saber->classname ||
		Q_stricmp(saber->classname, "lightsaber"))
	{
		return qfalse;
	}

	ownerNum = saber->r.ownerNum;
	if (ownerNum < 0 || ownerNum >= level.num_entities)
	{
		return qfalse;
	}

	owner = &g_entities[ownerNum];
	if (!owner->inuse || !owner->client)
	{
		return qfalse;
	}
	if (ownerNum < MAX_CLIENTS && owner->client->pers.connected == CON_DISCONNECTED)
	{
		return qfalse;
	}

	return owner->client->ps.saberEntityNum == saber->s.number ||
		owner->client->saberStoredIndex == saber->s.number;
}

qboolean G_FinishSoundTrackerEvent(gentity_t *ent)
{
	if (!G_SoundTrackerReferenced(ent))
	{
		obp_entityOrphanTrackersFreed++;
		G_FreeEntity(ent);
		return qfalse;
	}

	ent->s.event = 0;
	ent->s.eventParm = 0;
	ent->s.eType = ET_GENERAL;
	ent->eventTime = 0;
	ent->freeAfterEvent = qfalse;
	ent->classname = "soundTracker";
	return qtrue;
}

static gentity_t *G_FindPressureReclaimEntity(void)
{
	int i;
	gentity_t *e;

	/* Client sabers are neverFree only while their owner still references them. */
	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		e = &g_entities[i];
		if (e->inuse && !e->isSaberEntity && e->classname &&
			!Q_stricmp(e->classname, "lightsaber") &&
			!G_ClientSaberReferenced(e))
		{
			e->neverFree = qfalse;
			obp_entityOrphanSabersFreed++;
			return e;
		}
	}

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		e = &g_entities[i];
		if (!e->inuse || e->neverFree || e->isSaberEntity)
		{
			continue;
		}
		if (e->freeAfterEvent && level.time - e->eventTime > EVENT_VALID_MSEC)
		{
			if ((e->s.eFlags & EF_SOUNDTRACKER) && G_SoundTrackerReferenced(e))
			{
				G_FinishSoundTrackerEvent(e);
				continue;
			}
			obp_entityExpiredEventsFreed++;
			return e;
		}
	}

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		e = &g_entities[i];
		if (e->inuse && !e->neverFree && !e->isSaberEntity &&
			(e->s.eFlags & EF_SOUNDTRACKER) && !G_SoundTrackerReferenced(e))
		{
			obp_entityOrphanTrackersFreed++;
			return e;
		}
	}

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		e = &g_entities[i];
		if (!e->inuse || e->neverFree || e->isSaberEntity || !e->classname)
		{
			continue;
		}
		if (!Q_stricmp(e->classname, "NPC_goal") &&
			(!e->parent || !e->parent->inuse || !e->parent->NPC || e->parent->NPC->tempGoal != e))
		{
			obp_entityNpcGoalsFreed++;
			return e;
		}
	}

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		e = &g_entities[i];
		if (e->inuse && !e->neverFree && !e->isSaberEntity && e->s.eType == ET_BODY)
		{
			obp_entityBodiesFreed++;
			return e;
		}
	}

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		e = &g_entities[i];
		if (e->inuse && !e->neverFree && !e->isSaberEntity &&
			e->s.eType == ET_NPC && e->NPC && e->health <= 0 &&
			/* Spawn_Do leaves health zero until NPC_Begin. Only a recorded
			 * death makes this an aged corpse; a pending birth is not one. */
			e->NPC->timeOfDeath > 0 &&
			e->NPC->timeOfDeath + 1000 < level.time)
		{
			obp_entityDeadNpcsFreed++;
			return e;
		}
	}



	/*
	 * Sound trackers are passive bookkeeping entities: they never execute game
	 * logic. Under hard pressure, retiring the oldest tracker is safe because
	 * G_FreeEntity clears the owning client's channel reference and broadcasts
	 * the reliable kls cleanup command. Never reclaim a live missile, sentry or
	 * detpack from this generic allocator path; it may be the entity whose think
	 * or impact routine is currently requesting the new slot.
	 */
	{
		gentity_t *oldest = NULL;
		int oldestTime = level.time + 1;
		for (i = MAX_CLIENTS; i < level.num_entities; i++)
		{
			e = &g_entities[i];
			if (!e->inuse || e->neverFree || e->isSaberEntity ||
				!(e->s.eFlags & EF_SOUNDTRACKER))
			{
				continue;
			}
			if (e->eventTime < oldestTime)
			{
				oldest = e;
				oldestTime = e->eventTime;
			}
		}
		if (oldest)
		{
			obp_entitySoundTrackersReclaimed++;
			return oldest;
		}
	}

	return NULL;
}
//[/NOBODYQUE]


/*
=============================
OBP_R94_SweepExpiredEvents

If the allocator has no reusable slots, reclaim event entities whose mandatory
EVENT_VALID_MSEC lifetime has already elapsed.  The sweep runs at most once per
server frame, so a burst of 64 shooters cannot make every G_Spawn rescan the
entire table.  Referenced sound trackers retain their existing transition to a
persistent tracker entity.
=============================
*/
static void OBP_R94_SweepExpiredEvents(void)
{
	int i;

	if (obp_entityLastEventSweepTime == level.time)
	{
		return;
	}
	obp_entityLastEventSweepTime = level.time;
	obp_entityEventSweeps++;

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *e = &g_entities[i];

		if (!e->inuse || !e->freeAfterEvent ||
			level.time - e->eventTime <= EVENT_VALID_MSEC)
		{
			continue;
		}

		if (e->s.eFlags & EF_SOUNDTRACKER)
		{
			if (G_FinishSoundTrackerEvent(e))
			{
				continue;
			}
			/* Orphan tracker was freed by G_FinishSoundTrackerEvent. */
			obp_entityEarlyEventFrees++;
			continue;
		}

		obp_entityEarlyEventFrees++;
		G_FreeEntity(e);
	}
}

/*
=============================
OBP_R94_FindReusableSlot

Use a rotating cursor rather than starting every allocation at MAX_CLIENTS.
The free-slot count lets G_Spawn skip this scan entirely when the allocated
range is dense, which is the common case during a simultaneous weapon burst.
=============================
*/
static gentity_t *OBP_R94_FindReusableSlot(qboolean forceRecentReuse)
{
	int range;
	int start;
	int step;

	if (obp_entityFreeSlots <= 0)
	{
		return NULL;
	}

	/* R183: once every free slot has failed the one-second reuse delay, no
	 * later allocation in this frame can discover an older slot. Slots freed
	 * during this frame receive level.time, and consuming/appending slots
	 * cannot create an older one. Avoid repeating the full unsuccessful scan
	 * for every bolt/impact event; the forced pass keeps its original order.
	 * During the map's first two seconds newly freed slots qualify immediately,
	 * so do not use this negative result then. A new frame retries normally. */
	if (!forceRecentReuse && level.time > level.startTime + 2000 &&
		obp_entityLastOldSlotMissTime == level.time)
	{
		return NULL;
	}

	range = level.num_entities - MAX_CLIENTS;
	if (range <= 0)
	{
		return NULL;
	}

	start = obp_entitySpawnCursor;
	if (start < MAX_CLIENTS || start >= level.num_entities)
	{
		start = MAX_CLIENTS;
	}

	for (step = 0; step < range; step++)
	{
		int i = MAX_CLIENTS + ((start - MAX_CLIENTS + step) % range);
		gentity_t *e = &g_entities[i];
		obp_entitySpawnSlotChecks++;

		if (e->inuse)
		{
			continue;
		}
		if (!forceRecentReuse && e->freetime > level.startTime + 2000 &&
			level.time - e->freetime < 1000)
		{
			continue;
		}

		if (forceRecentReuse)
		{
			obp_entityRecentSlotReuses++;
		}

		obp_entitySpawnCursor = i + 1;
		if (obp_entitySpawnCursor >= level.num_entities)
		{
			obp_entitySpawnCursor = MAX_CLIENTS;
		}
		G_InitGentity(e);
		return e;
	}

	if (!forceRecentReuse)
	{
		obp_entityLastOldSlotMissTime = level.time;
	}
	return NULL;
}

/*
=================
G_Spawn

Either finds a free entity, or allocates a new one.

The slots from 0 to MAX_CLIENTS-1 are always reserved for clients. The first
pass avoids very recently freed slots; the second pass must reuse any free slot
rather than reporting exhaustion while recyclable slots exist.
=================
*/
gentity_t *G_Spawn(void)
{
	gentity_t *e;

	obp_entitySpawnCalls++;

	/* R94: if known free slots exist, search from the rotating cursor. */
	e = OBP_R94_FindReusableSlot(qfalse);
	if (!e && obp_entityFreeSlots > 0)
	{
		/* Preserve the original emergency rule: a recently freed slot is still
		 * preferable to growing/failing the table when no older free slot exists. */
		e = OBP_R94_FindReusableSlot(qtrue);
	}
	if (e)
	{
		return e;
	}

	/* No free slot is known.  Before growing the high-water mark, sweep expired
	 * event entities once this frame; impact/sound bursts otherwise leave valid
	 * recyclable slots occupied until the main entity loop reaches them. */
	if (obp_entityFreeSlots <= 0)
	{
		OBP_R94_SweepExpiredEvents();
		if (obp_entityFreeSlots > 0)
		{
			e = OBP_R94_FindReusableSlot(qfalse);
			if (!e)
			{
				e = OBP_R94_FindReusableSlot(qtrue);
			}
			if (e)
			{
				return e;
			}
		}
	}

	/* Dense allocated range: append in O(1) instead of rescanning every occupied
	 * entity for every bolt/event in the same 64-shooter burst. */
	if (level.num_entities < ENTITYNUM_MAX_NORMAL)
	{
		e = &g_entities[level.num_entities++];
		trap_LocateGameData(level.gentities, level.num_entities, sizeof(gentity_t),
			&level.clients[0].ps, sizeof(level.clients[0]));
		obp_entityFastAppends++;
		G_InitGentity(e);
		return e;
	}

	/* At the hard ceiling, retain the existing conservative pressure reclaim
	 * policy.  Live missiles/deployables are never generically culled here. */
	e = G_FindPressureReclaimEntity();
	if (e)
	{
		obp_entityPressureReclaims++;
		G_FreeEntity(e);
		G_InitGentity(e);
		return e;
	}

	obp_entitySpawnFailures++;
	G_SpewEntList();
	G_Error("G_Spawn: no free entities (allocated %d, normal capacity %d)",
		level.num_entities, ENTITYNUM_MAX_NORMAL);
	return NULL;
}

/*
=================
G_EntitiesFree
=================
*/
qboolean G_EntitiesFree( void ) {
	return (obp_entityFreeSlots > 0) ? qtrue : qfalse;
}

#define MAX_G2_KILL_QUEUE (4 * MAX_CLIENTS)

int gG2KillIndex[MAX_G2_KILL_QUEUE];
int gG2KillNum = 0;

void G_DiscardG2KillQueue(void)
{
	// A loaded world reuses entity numbers but owns new model instances.
	gG2KillNum = 0;
}

void G_SendG2KillQueue(void)
{
	char g2KillString[1024];
	int sendCount;
	int remaining;
	int i;

	if (gG2KillNum <= 0)
	{
		return;
	}

	sendCount = gG2KillNum < 64 ? gG2KillNum : 64;
	Com_sprintf(g2KillString, sizeof(g2KillString), "kg2");
	for (i = 0; i < sendCount; i++)
	{
		Q_strcat(g2KillString, sizeof(g2KillString), va(" %i", gG2KillIndex[i]));
	}

	trap_SendServerCommand(-1, g2KillString);
	obp_g2QueueCommands++;
	obp_g2QueueEntities += sendCount;

	remaining = gG2KillNum - sendCount;
	if (remaining > 0)
	{
		memmove(gG2KillIndex, gG2KillIndex + sendCount, remaining * sizeof(gG2KillIndex[0]));
	}
	gG2KillNum = remaining;
}

void G_FlushG2KillQueue(void)
{
	while (gG2KillNum > 0)
	{
		G_SendG2KillQueue();
	}
}

void G_KillG2Queue(int entNum)
{
	int i;

	for (i = 0; i < gG2KillNum; i++)
	{
		if (gG2KillIndex[i] == entNum)
		{
			obp_g2QueueDuplicates++;
			return;
		}
	}

	if (gG2KillNum >= MAX_G2_KILL_QUEUE)
	{
		obp_g2QueueOverflowSends++;
		trap_SendServerCommand(-1, va("kg2 %i", entNum));
		return;
	}

	gG2KillIndex[gG2KillNum++] = entNum;
}

void G_FreeClientSoundTrackers(gclient_t *client)
{
	int ch;

	if (!client)
	{
		return;
	}

	for (ch = 0; ch < TRACK_CHANNEL_MAX; ch++)
	{
		int trackerNum = client->ps.fd.killSoundEntIndex[ch];
		client->ps.fd.killSoundEntIndex[ch] = 0;
		if (trackerNum >= MAX_CLIENTS && trackerNum < level.num_entities &&
			g_entities[trackerNum].inuse &&
			(g_entities[trackerNum].s.eFlags & EF_SOUNDTRACKER))
		{
			obp_entityDisconnectTrackersFreed++;
			G_FreeEntity(&g_entities[trackerNum]);
		}
	}
}

void G_FreeClientSaberEntity(gentity_t *owner)
{
	int saberNums[2];
	int i;

	if (!owner || !owner->client)
	{
		return;
	}

	saberNums[0] = owner->client->ps.saberEntityNum;
	saberNums[1] = owner->client->saberStoredIndex;
	owner->client->ps.saberEntityNum = 0;
	owner->client->saberStoredIndex = 0;

	for (i = 0; i < 2; i++)
	{
		int saberNum = saberNums[i];
		gentity_t *saber;

		if (saberNum < MAX_CLIENTS || saberNum >= level.num_entities ||
			(i == 1 && saberNum == saberNums[0]))
		{
			continue;
		}

		saber = &g_entities[saberNum];
		if (!saber->inuse || saber->isSaberEntity || !saber->classname ||
			Q_stricmp(saber->classname, "lightsaber") ||
			saber->r.ownerNum != owner->s.number)
		{
			continue;
		}

		saber->neverFree = qfalse;
		obp_entityClientSabersFreed++;
		G_FreeEntity(saber);
	}
}

void G_ReclaimClientEntitySlot(int clientNum)
{
	int i;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *ent = &g_entities[i];
		if (!ent->inuse)
		{
			continue;
		}

		if ((ent->s.eFlags & EF_SOUNDTRACKER) &&
			ent->s.trickedentindex[0] == clientNum)
		{
			obp_entityOrphanTrackersFreed++;
			G_FreeEntity(ent);
			continue;
		}

		if (!ent->isSaberEntity && ent->classname &&
			!Q_stricmp(ent->classname, "lightsaber") &&
			ent->r.ownerNum == clientNum)
		{
			ent->neverFree = qfalse;
			obp_entityOrphanSabersFreed++;
			G_FreeEntity(ent);
		}
	}
}


static qboolean G_IsOwnedTransientEntity(const gentity_t *ent, const gentity_t *owner)
{
	const int ownerNum = owner ? owner->s.number : ENTITYNUM_NONE;

	if (!ent || !owner || !ent->inuse || ent == owner || ent->isSaberEntity)
	{
		return qfalse;
	}

	if (ent->s.eType == ET_MISSILE &&
		(ent->r.ownerNum == ownerNum || ent->parent == owner || ent->activator == owner))
	{
		return qtrue;
	}

	if (!ent->classname)
	{
		return qfalse;
	}

	if ((!Q_stricmp(ent->classname, "detpack") ||
		 !Q_stricmp(ent->classname, "sentryGun") ||
		 !Q_stricmp(ent->classname, "hook") ||
		 !Q_stricmp(ent->classname, "deadsaber") ||
		 !Q_stricmp(ent->classname, "playerlimb")) &&
		(ent->r.ownerNum == ownerNum || ent->s.owner == ownerNum ||
		 ent->parent == owner || ent->activator == owner ||
		 ent->originalactivator == owner || ent->genericValue3 == ownerNum))
	{
		return qtrue;
	}

	return qfalse;
}

void G_FreeClientOwnedEntities(gentity_t *owner)
{
	int i;

	if (!owner)
	{
		return;
	}

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *ent = &g_entities[i];
		if (!G_IsOwnedTransientEntity(ent, owner))
		{
			continue;
		}
		ent->neverFree = qfalse;
		G_FreeEntity(ent);
		obp_entityClientOwnedFreed++;
	}

	if (owner->client && owner->client->remote &&
		owner->client->remote != owner && owner->client->remote->inuse)
	{
		gentity_t *remote = owner->client->remote;
		owner->client->remote = NULL;
		remote->neverFree = qfalse;
		G_FreeEntity(remote);
		obp_entityClientOwnedFreed++;
	}
}


/*
=================
G_FreeEntity

Marks the entity as free
=================
*/
void G_FreeEntity( gentity_t *ed ) {
	//gentity_t *te;

	if (!ed || !ed->inuse)
	{
		return;
	}

	if (ed->isSaberEntity)
	{
#ifdef _DEBUG
		Com_Printf("Tried to remove JM saber!\n");
#endif
		return;
	}

	/* Retire the owning player's reference before this entity slot can be
	 * reused. Ordinary vehicles and companion ownership are unaffected. */
	if (ed->specialCharacterMaxShields > 0 && ed->originalactivator &&
		ed->originalactivator->inuse && ed->originalactivator->client &&
		ed->originalactivator->client->SpecialCharacter == ed)
	{
		ed->originalactivator->client->SpecialCharacter = NULL;
		ed->originalactivator->client->specialcharacterSpawn = 0;
		ed->originalactivator->client->ps.stats[STAT_SPECIAL_CHARACTER] = 0;
	}

	/* CLASS_SQUADTEAM entities are referenced directly by their owning
	 * player's three squad slots.  Clear those references before the entity
	 * number becomes reusable; otherwise a later entity occupying the same
	 * slot can be mistaken for the old follower.  This runs only when the
	 * follower is actually being freed, so live owner/follow semantics are
	 * untouched. */
	if ( ed->client && G_IsSquadTeamClass(ed->client->NPC_class) )
	{
		gentity_t *owner = ed->originalactivator;

		if ( owner && owner->inuse && owner->client )
		{
			if ( owner->client->SquadTeam == ed )
			{
				owner->client->SquadTeam = NULL;
			}
			if ( owner->client->SquadTeam2 == ed )
			{
				owner->client->SquadTeam2 = NULL;
			}
			if ( owner->client->SquadTeam3 == ed )
			{
				owner->client->SquadTeam3 = NULL;
			}
		}
	}

	/* This also cancels a neverFree entity's pending birth when it is hidden. */
	G_ClearPendingMissileLink((int)(ed - g_entities));
	trap_UnlinkEntity (ed);		// unlink from world

	trap_ICARUS_FreeEnt( ed );	//ICARUS information must be added after this point

	if ( ed->neverFree ) {
		return;
	}

	//rww - this may seem a bit hackish, but unfortunately we have no access
	//to anything ghoul2-related on the server and thus must send a message
	//to let the client know he needs to clean up all the g2 stuff for this
	//now-removed entity
	if (ed->s.modelGhoul2)
	{ //force all clients to accept an event to destroy this instance, right now
		/*
		te = G_TempEntity( vec3_origin, EV_DESTROY_GHOUL2_INSTANCE );
		te->r.svFlags |= SVF_BROADCAST;
		te->s.eventParm = ed->s.number;
		*/
		//Or not. Events can be dropped, so that would be a bad thing.
		G_KillG2Queue(ed->s.number);
	}

	//And, free the server instance too, if there is one.
	if (ed->ghoul2)
	{
		trap_G2API_CleanGhoul2Models(&(ed->ghoul2));
	}

	if (ed->s.eType == ET_NPC && ed->NPC && ed->NPC->tempGoal)
	{
		gentity_t *tempGoal = ed->NPC->tempGoal;
		ed->NPC->tempGoal = NULL;
		if (tempGoal != ed && tempGoal->inuse)
		{
			obp_entityNpcGoalsFreed++;
			G_FreeEntity(tempGoal);
		}
	}

	if (ed->s.eType == ET_NPC && ed->client)
	{
		G_FreeClientSoundTrackers(ed->client);
	}

	if (ed->s.eType == ET_NPC && ed->m_pVehicle)
	{ //tell the "vehicle pool" that this one is now free
		// Make sure no rider keeps a stale m_iVehicleNum after a vehicle is removed.
		// Some vehicle alt-fire/death paths can schedule the vehicle for removal while
		// a dead rider/corpse still points at it, which later trips NPC corpse cleanup.
		if ( ed->m_pVehicle->m_pVehicleInfo
			&& ed->m_pVehicle->m_pVehicleInfo->Inhabited
			&& ed->m_pVehicle->m_pVehicleInfo->EjectAll
			&& ed->m_pVehicle->m_pVehicleInfo->Inhabited( ed->m_pVehicle ) )
		{
			ed->m_pVehicle->m_pVehicleInfo->EjectAll( ed->m_pVehicle );
		}
		G_FreeVehicleObject(ed->m_pVehicle);
	}

	if (ed->s.eType == ET_NPC && ed->client)
	{ //this "client" structure is one of our dynamically allocated ones, so free the memory
		int i = 0;

		G_FreeClientSaberEntity(ed);

		while (i < MAX_SABERS)
		{
			if (ed->client->weaponGhoul2[i] && trap_G2_HaveWeGhoul2Models(ed->client->weaponGhoul2[i]))
			{
				trap_G2API_CleanGhoul2Models(&ed->client->weaponGhoul2[i]);
			}
			i++;
		}

		G_FreeFakeClient(&ed->client);
	}

	if (ed->s.eFlags & EF_SOUNDTRACKER)
	{
		int i = 0;
		gentity_t *ent;

		while (i < level.num_entities)
		{
			ent = &g_entities[i];

			if (ent && ent->inuse && ent->client)
			{
				int ch = TRACK_CHANNEL_NONE-50;

				while (ch < NUM_TRACK_CHANNELS-50)
				{
					if (ent->client->ps.fd.killSoundEntIndex[ch] == ed->s.number)
					{
						ent->client->ps.fd.killSoundEntIndex[ch] = 0;
					}

					ch++;
				}
			}

			i++;
		}

		//make sure clientside loop sounds are killed on the tracker and client
		trap_SendServerCommand(-1, va("kls %i %i", ed->s.trickedentindex[0], ed->s.number));
	}

	obp_entityFreeCalls++;
	{
		const int freedNum = (int)(ed - g_entities);
		if (freedNum >= MAX_CLIENTS && freedNum < level.num_entities)
		{
			obp_entityFreeSlots++;
			/* Keep the same-frame miss valid, but discard it if a slot is freed
			 * under a different clock value (including a clock rollback). */
			if (obp_entityLastOldSlotMissTime != level.time)
			{
				obp_entityLastOldSlotMissTime = -1;
			}
		}
	}
	memset (ed, 0, sizeof(*ed));
	ed->classname = "freed";
	ed->freetime = level.time;
	ed->inuse = qfalse;
}

/*
=================
G_TempEntity

Spawns an event entity that will be auto-removed
The origin will be snapped to save net bandwidth, so care
must be taken if the origin is right on a surface (snap towards start vector first)
=================
*/
gentity_t *G_TempEntity( vec3_t origin, int event ) {
	gentity_t		*e;
	vec3_t		snapped;

	e = G_Spawn();
	e->s.eType = ET_EVENTS + event;

	e->classname = "tempEntity";
	e->eventTime = level.time;
	e->freeAfterEvent = qtrue;

	VectorCopy( origin, snapped );
	SnapVector( snapped );		// save network bandwidth
	G_SetOrigin( e, snapped );
	//WTF?  Why aren't we setting the s.origin? (like below)
	//cg_events.c code checks origin all over the place!!!
	//Trying to save bandwidth...?
	//VectorCopy( snapped, e->s.origin );

	// find cluster for PVS
	trap_LinkEntity( e );

	return e;
}


/*
=================
G_SoundTempEntity

Special event entity that keeps sound trackers in mind
=================
*/
gentity_t *G_SoundTempEntity( vec3_t origin, int event, int channel ) {
	gentity_t		*e;
	vec3_t		snapped;

	e = G_Spawn();

	e->s.eType = ET_EVENTS + event;
	e->inuse = qtrue;

	e->classname = "tempEntity";
	e->eventTime = level.time;
	e->freeAfterEvent = qtrue;

	VectorCopy( origin, snapped );
	SnapVector( snapped );		// save network bandwidth
	G_SetOrigin( e, snapped );

	// find cluster for PVS
	trap_LinkEntity( e );

	return e;
}


//scale health down below 1024 to fit in health bits
void G_ScaleNetHealth(gentity_t *self)
{
	int maxHealth = self->maxHealth;

    if (maxHealth < 1000)
	{ //it's good then
		self->s.maxhealth = maxHealth;
		self->s.health = self->health;

		if (self->s.health < 0)
		{ //don't let it wrap around
			self->s.health = 0;
		}
		return;
	}

	//otherwise, scale it down
	self->s.maxhealth = (maxHealth/100);
	self->s.health = (self->health/100);

	if (self->s.health < 0)
	{ //don't let it wrap around
		self->s.health = 0;
	}

	if (self->health > 0 &&
		self->s.health <= 0)
	{ //don't let it scale to 0 if the thing is still not "dead"
		self->s.health = 1;
	}
}



/*
==============================================================================

Kill box

==============================================================================
*/

/*
=================
G_KillBox

Kills all entities that would touch the proposed new positioning
of ent.  Ent should be unlinked before calling this!
=================
*/
void G_KillBox (gentity_t *ent) {
	int			i, num;
	int			touch[MAX_GENTITIES];
	gentity_t	*hit;
	vec3_t		mins, maxs;

	VectorAdd( ent->client->ps.origin, ent->r.mins, mins );
	VectorAdd( ent->client->ps.origin, ent->r.maxs, maxs );
	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES );

	for (i=0 ; i<num ; i++) {
		hit = &g_entities[touch[i]];
		if ( !hit->client ) {
			continue;
		}

		if (hit->s.number == ent->s.number)
		{ //don't telefrag yourself!
			continue;
		}

		if (ent->r.ownerNum == hit->s.number)
		{ //don't telefrag your vehicle!
			continue;
		}

		// nail it
		G_Damage ( hit, ent, ent, NULL, NULL,
			100000, DAMAGE_NO_PROTECTION, MOD_TELEFRAG);
	}

}

//==============================================================================

/*
===============
G_AddPredictableEvent

Use for non-pmove events that would also be predicted on the
client side: jumppads and item pickups
Adds an event+parm and twiddles the event counter
===============
*/
void G_AddPredictableEvent( gentity_t *ent, int event, int eventParm ) {
	if ( !ent->client ) {
		return;
	}
	BG_AddPredictableEventToPlayerstate( event, eventParm, &ent->client->ps );
}


/*
===============
G_AddEvent

Adds an event+parm and twiddles the event counter
===============
*/
void G_AddEvent( gentity_t *ent, int event, int eventParm ) {
	int		bits;

	if ( !event ) {
		G_Printf( "G_AddEvent: zero event added for entity %i\n", ent->s.number );
		return;
	}

	// clients need to add the event in playerState_t instead of entityState_t
	if ( ent->client ) {
		bits = ent->client->ps.externalEvent & EV_EVENT_BITS;
		bits = ( bits + EV_EVENT_BIT1 ) & EV_EVENT_BITS;
		ent->client->ps.externalEvent = event | bits;
		ent->client->ps.externalEventParm = eventParm;
		ent->client->ps.externalEventTime = level.time;
	} else {
		bits = ent->s.event & EV_EVENT_BITS;
		bits = ( bits + EV_EVENT_BIT1 ) & EV_EVENT_BITS;
		ent->s.event = event | bits;
		ent->s.eventParm = eventParm;
	}
	ent->eventTime = level.time;
}

/*
=============
G_PlayEffect
=============
*/
gentity_t *G_PlayEffect(int fxID, vec3_t org, vec3_t ang)
{
	gentity_t	*te;

	te = G_TempEntity( org, EV_PLAY_EFFECT );
	VectorCopy(ang, te->s.angles);
	VectorCopy(org, te->s.origin);
	te->s.eventParm = fxID;

	return te;
}

/*
=============
G_PlayEffectID
=============
*/
gentity_t *G_PlayEffectID(const int fxID, vec3_t org, vec3_t ang)
{ //play an effect by the G_EffectIndex'd ID instead of a predefined effect ID
	gentity_t	*te;

	te = G_TempEntity( org, EV_PLAY_EFFECT_ID );
	VectorCopy(ang, te->s.angles);
	VectorCopy(org, te->s.origin);
	te->s.eventParm = fxID;

	if (!te->s.angles[0] &&
		!te->s.angles[1] &&
		!te->s.angles[2])
	{ //play off this dir by default then.
		te->s.angles[1] = 1;
	}

	return te;
}

//[Bolted effect]
/*
=============
G_PlayBoltedEffect
=============
*/
extern qboolean OBP_AllPlayersHaveClientPlugin(void);
gentity_t *G_PlayBoltedEffect( int fxID, gentity_t *owner, const char *bolt )
{	//send request to client to play an effect bolted to a bolt on a ghoul2 entity
	//trap_FX_PlayBoltedEffectID doesn't take inputs for angle or lifetime however :(
	gentity_t	*te = NULL;

	if(OBP_AllPlayersHaveClientPlugin())
	{//only transmit this effect if all players are running the OBP client.  If we send this and they don't have the client,
		//they will drop due to a "unknown event" error.
		te = G_TempEntity( owner->r.currentOrigin, EV_PLAY_EFFECT_BOLTED );

		te->s.eventParm = fxID;
		te->s.owner = owner->s.number;
		te->s.generic1 = trap_G2API_AddBolt( owner->ghoul2, 0, bolt );
	}

	return te;
}
//[/Bolted effect]


/*
=============
G_ScreenShake
=============
*/
gentity_t *G_ScreenShake(vec3_t org, gentity_t *target, float intensity, int duration, qboolean global)
{
	gentity_t	*te;

	te = G_TempEntity( org, EV_SCREENSHAKE );
	VectorCopy(org, te->s.origin);
	te->s.angles[0] = intensity;
	te->s.time = duration;

	if (target)
	{
		te->s.modelindex = target->s.number+1;
	}
	else
	{
		te->s.modelindex = 0;
	}

	if (global)
	{
		te->r.svFlags |= SVF_BROADCAST;
	}

	return te;
}

/*
=========================
G_TrackedSoundEntityLimit

Keep looping sound bookkeeping proportional to the client capacity. Five
channels per client can otherwise consume 320 server entities before missiles,
deployables, corpses and map helpers are considered. Two concurrent trackers
per configured client is sufficient for the common movement/Force loops and
preserves a large entity reserve on 64-client matches.
=========================
*/
static int G_TrackedSoundEntityLimit(void)
{
	int clientCapacity = level.maxclients > 0 ? level.maxclients : MAX_CLIENTS;
	int limit = clientCapacity * 2;
	if (limit < 32) limit = 32;
	if (limit > 128) limit = 128;
	return limit;
}

static void G_EnforceTrackedSoundEntityLimit(void)
{
	int count;
	int i;
	const int limit = G_TrackedSoundEntityLimit();

	for (;;)
	{
		gentity_t *oldest = NULL;
		int oldestTime = level.time + 1;
		count = 0;
		for (i = MAX_CLIENTS; i < level.num_entities; i++)
		{
			gentity_t *candidate = &g_entities[i];
			if (!candidate->inuse || !(candidate->s.eFlags & EF_SOUNDTRACKER))
			{
				continue;
			}
			count++;
			if (!candidate->neverFree && candidate->eventTime < oldestTime)
			{
				oldest = candidate;
				oldestTime = candidate->eventTime;
			}
		}
		if (count < limit || !oldest)
		{
			break;
		}
		obp_entitySoundTrackersReclaimed++;
		G_FreeEntity(oldest);
	}
}

/*
=============
G_MuteSound
=============
*/
void G_MuteSound( int entnum, int channel )
{
	gentity_t *te;

	/*
	 * Tracked sounds already use the reliable kls cleanup in G_FreeEntity.
	 * Release the tracker first and avoid allocating a mute temp entity, so
	 * stopping a loop can never fail merely because the entity table is full.
	 */
	if (entnum >= MAX_CLIENTS && entnum < level.num_entities)
	{
		gentity_t *e = &g_entities[entnum];
		if (e->inuse && (e->s.eFlags & EF_SOUNDTRACKER))
		{
			obp_entityMuteEventsAvoided++;
			G_FreeEntity(e);
			return;
		}
	}

	te = G_TempEntity( vec3_origin, EV_MUTE_SOUND );
	te->r.svFlags = SVF_BROADCAST;
	te->s.trickedentindex[1] = entnum;
	te->s.trickedentindex[0] = channel;
}

static qboolean G_ValidateSoundIndex( int soundIndex, const char *caller )
{
	if (soundIndex <= 0 || soundIndex >= MAX_SOUNDS)
	{
		Com_Printf("%s: rejected invalid sound index %d\n", caller, soundIndex);
		return qfalse;
	}

	return qtrue;
}

/*
=============
G_Sound
=============
*/
void G_Sound( gentity_t *ent, int channel, int soundIndex ) {
	gentity_t	*te;

	if (!G_ValidateSoundIndex(soundIndex, "G_Sound"))
	{
		return;
	}

	if (ent && ent->client && channel > TRACK_CHANNEL_NONE)
	{
		const int oldSoundEnt = ent->client->ps.fd.killSoundEntIndex[channel-50];
		if (oldSoundEnt >= MAX_CLIENTS && oldSoundEnt < level.num_entities &&
			g_entities[oldSoundEnt].inuse &&
			(g_entities[oldSoundEnt].s.eFlags & EF_SOUNDTRACKER))
		{
			G_MuteSound(oldSoundEnt, CHAN_VOICE);
		}
		ent->client->ps.fd.killSoundEntIndex[channel-50] = 0;
	}

	if (ent && ent->client && channel > TRACK_CHANNEL_NONE)
	{
		G_EnforceTrackedSoundEntityLimit();
	}

	te = G_SoundTempEntity( ent->r.currentOrigin, EV_GENERAL_SOUND, channel );
	te->s.eventParm = soundIndex;
	te->s.saberEntityNum = channel;

	if (ent && ent->client && channel > TRACK_CHANNEL_NONE)
	{ //let the client remember the index of the player entity so he can kill the most recent sound on request
		ent->client->ps.fd.killSoundEntIndex[channel-50] = te->s.number;
		te->s.trickedentindex[0] = ent->s.number;
		te->s.eFlags = EF_SOUNDTRACKER;
		te->classname = "soundTracker";
		//te->freeAfterEvent = qfalse;
	}
}

/*
=============
G_SoundAtLoc
=============
*/
void G_SoundAtLoc( vec3_t loc, int channel, int soundIndex ) {
	gentity_t	*te;

	if (!G_ValidateSoundIndex(soundIndex, "G_SoundAtLoc"))
	{
		return;
	}

	te = G_TempEntity( loc, EV_GENERAL_SOUND );
	te->s.eventParm = soundIndex;
	te->s.saberEntityNum = channel;
}

/*
=============
G_EntitySound
=============
*/
void G_EntitySound( gentity_t *ent, int channel, int soundIndex ) {
	gentity_t	*te;

	if (!G_ValidateSoundIndex(soundIndex, "G_EntitySound"))
	{
		return;
	}

	te = G_TempEntity( ent->r.currentOrigin, EV_ENTITY_SOUND );
	te->s.eventParm = soundIndex;
	te->s.clientNum = ent->s.number;
	te->s.trickedentindex[0] = channel;
}

//To make porting from SP easier.
void G_SoundOnEnt( gentity_t *ent, int channel, const char *soundPath )
{
	gentity_t	*te;

	te = G_TempEntity( ent->r.currentOrigin, EV_ENTITY_SOUND );
	te->s.eventParm = G_SoundIndex((char *)soundPath);
	te->s.clientNum = ent->s.number;
	te->s.trickedentindex[0] = channel;

}

//[CloakingVehicles]
//just like G_SoundOnEnt except uses a sound index input.
void G_SoundIndexOnEnt( gentity_t *ent, int channel, int soundIndex )
{
	gentity_t	*te;

	if (!G_ValidateSoundIndex(soundIndex, "G_SoundIndexOnEnt"))
	{
		return;
	}

	te = G_TempEntity( ent->r.currentOrigin, EV_ENTITY_SOUND );
	te->s.eventParm = soundIndex;
	te->s.clientNum = ent->s.number;
	te->s.trickedentindex[0] = channel;

}
//[/CloakingVehicles]

//==============================================================================

/*
==============
ValidUseTarget

Returns whether or not the targeted entity is useable
==============
*/
qboolean ValidUseTarget( gentity_t *ent )
{
	if ( !ent->use )
	{
		return qfalse;
	}

	if ( ent->flags & FL_INACTIVE )
	{//set by target_deactivate
		return qfalse;
	}

	if ( !(ent->r.svFlags & SVF_PLAYER_USABLE) )
	{//Check for flag that denotes BUTTON_USE useability
		return qfalse;
	}

	return qtrue;
}

qboolean TryHeal(gentity_t *ent, gentity_t *target)
{
	if (g_gametype.integer == GT_SIEGE && ent->client->siegeClass != -1 &&
		target && target->inuse && target->maxHealth && target->healingclass &&
		target->healingclass[0] && target->health > 0 && target->health < target->maxHealth)
	{ //it's not dead yet...
		siegeClass_t *scl = &bgSiegeClasses[ent->client->siegeClass];
		if (!Q_stricmp(scl->name, target->healingclass))

		{ //this thing can be healed by the class this player is using
			if (target->healingDebounce < level.time)
			{ //do the actual heal
				target->health += 10;
				if (target->health > target->maxHealth)
				{ //don't go too high
					target->health = target->maxHealth;
				}
				target->healingDebounce = level.time + target->healingrate;
				if (target->healingsound && target->healingsound[0])
				{ //play it
					if (target->s.solid == SOLID_BMODEL)
					{ //ok, well, just play it on the client then.
						G_Sound(ent, CHAN_AUTO, G_SoundIndex(target->healingsound));
					}
					else
					{
						G_Sound(target, CHAN_AUTO, G_SoundIndex(target->healingsound));
					}
				}

				//update net health for bar
				G_ScaleNetHealth(target);
				if (target->target_ent &&
					target->target_ent->maxHealth)
				{
					target->target_ent->health = target->health;
					G_ScaleNetHealth(target->target_ent);
				}
			}

			//keep them in the healing anim even when the healing debounce is not yet expired
			if (ent->client->ps.torsoAnim == BOTH_BUTTON_HOLD ||
				ent->client->ps.torsoAnim == BOTH_CONSOLE1)
			{ //extend the time
				ent->client->ps.torsoTimer = 500;
			}
			else
			{
				G_SetAnim( ent, NULL, SETANIM_TORSO, BOTH_BUTTON_HOLD, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD, 0 );

			}

			return qtrue;
		}
	}

	return qfalse;
}

/*
==============
TryUse

Try and use an entity in the world, directly ahead of us
==============
*/

#define USE_DISTANCE	64.0f

extern void Touch_Button(gentity_t *ent, gentity_t *other, trace_t *trace );
extern qboolean gSiegeRoundBegun;
static vec3_t	playerMins = {-15, -15, DEFAULT_MINS_2};
static vec3_t	playerMaxs = {15, 15, DEFAULT_MAXS_2};

// Some SP/CoOp BSPs (and some custom MP BSPs) make the simple point trace used by
// TryUse miss an emplaced gun / usable entity even when the player is right next to it.
// Fallback to a very conservative nearby search (forward cone + distance + LOS) that
// only considers SVF_PLAYER_USABLE entities and explicitly ignores missiles.
void TryUse( gentity_t *ent )
{
	gentity_t	*target;
	gentity_t	*characterBody;
	trace_t		trace;
	vec3_t		src, dest, vf;
	vec3_t		viewspot;
	int			traceEntityNum;

	if (g_gametype.integer == GT_SIEGE &&
		!gSiegeRoundBegun)
	{ //nothing can be used til the round starts.
		return;
	}

	if (!ent || !ent->client || (ent->client->ps.weaponTime > 0 && ent->client->ps.torsoAnim != BOTH_BUTTON_HOLD && ent->client->ps.torsoAnim != BOTH_CONSOLE1) || ent->health < 1 ||
		(ent->client->ps.pm_flags & PMF_FOLLOW) || ent->client->sess.sessionTeam == TEAM_SPECTATOR ||
		(ent->client->ps.forceHandExtend != HANDEXTEND_NONE && ent->client->ps.forceHandExtend != HANDEXTEND_DRAGGING))
	{
		return;
	}

	if (ent->client->ps.emplacedIndex)
	{ //on an emplaced gun or using a vehicle, don't do anything when hitting use key
		return;
	}
	characterBody = G_IsSpecialCharacterPilot(ent) ? ent->client->SpecialCharacter : NULL;
	traceEntityNum = characterBody ? characterBody->s.number : ent->s.number;

	if (!characterBody && ent->s.number < MAX_CLIENTS && ent->client && ent->client->ps.m_iVehicleNum)
	{
		gentity_t *currentVeh = &g_entities[ent->client->ps.m_iVehicleNum];
		if (currentVeh->inuse && currentVeh->m_pVehicle)
		{
			Vehicle_t *pVeh = currentVeh->m_pVehicle;
			if (!pVeh->m_iBoarding && (pVeh->m_pVehicleInfo->type != VH_FLOATER || !(ent->client->buttons & BUTTON_USE)))
			{
				pVeh->m_pVehicleInfo->Eject( pVeh, (bgEntity_t *)ent, qfalse );
			}
			return;
		}
	}

	if (ent->client->jetPackOn)
	{ //can't use anything else to jp is off
		goto tryJetPack;
	}

	if (ent->client->bodyGrabIndex != ENTITYNUM_NONE)
	{ //then hitting the use key just means let go
		if (ent->client->bodyGrabTime < level.time)
		{
			gentity_t *grabbed = &g_entities[ent->client->bodyGrabIndex];

			if (grabbed->inuse)
			{
				if (grabbed->client)
				{
					grabbed->client->ps.ragAttach = 0;
				}
				else
				{
					grabbed->s.ragAttach = 0;
				}
			}
			ent->client->bodyGrabIndex = ENTITYNUM_NONE;
			ent->client->bodyGrabTime = level.time + 1000;
		}
		return;
	}

	VectorCopy(ent->client->ps.origin, viewspot);
	viewspot[2] += ent->client->ps.viewheight;
	if (characterBody)
	{
		/* Use from the droid itself, with eye height inside its actual hull.
		 * The hidden controller's driver socket can sit above a small droid. */
		VectorCopy(characterBody->client->ps.origin, viewspot);
		viewspot[2] += Com_Clamp(characterBody->r.mins[2] + 4.0f,
			characterBody->r.maxs[2] - 4.0f, ent->client->ps.viewheight);
	}

	VectorCopy( viewspot, src );
	AngleVectors( ent->client->ps.viewangles, vf, NULL, NULL );

	VectorMA( src, USE_DISTANCE, vf, dest );

	//Trace ahead to find a valid target
	trap_Trace( &trace, src, vec3_origin, vec3_origin, dest, traceEntityNum, MASK_OPAQUE|CONTENTS_SOLID|CONTENTS_BODY|CONTENTS_ITEM|CONTENTS_CORPSE );
		if ( trace.fraction == 1.0f || trace.entityNum < 1 )
	{
		goto tryJetPack;
	}
	else
	{
		target = &g_entities[trace.entityNum];
	}

//Enable for corpse dragging
#if 0
	if (target->inuse && target->s.eType == ET_BODY &&
		ent->client->bodyGrabTime < level.time)
	{ //then grab the body
		target->s.eFlags |= EF_RAG; //make sure it's in rag state
		if (!ent->s.number)
		{ //switch cl 0 and entitynum_none, so we can operate on the "if non-0" concept
			target->s.ragAttach = ENTITYNUM_NONE;
		}
		else
		{
			target->s.ragAttach = ent->s.number;
		}
		ent->client->bodyGrabTime = level.time + 1000;
		ent->client->bodyGrabIndex = target->s.number;
		return;
	}
#endif

	if (target && target->m_pVehicle && target->client &&
		target->s.NPC_class == CLASS_VEHICLE &&
		!ent->client->ps.zoomMode)
	{ //if target is a vehicle then perform appropriate checks
		Vehicle_t *pVeh = target->m_pVehicle;
		if (characterBody)
		{
			/* This entity is the character's body, not a seat to leave or
			 * recursively board into another vehicle with the same client. */
			return;
		}

		if (pVeh->m_pVehicleInfo)
		{
			if ( pVeh->m_pVehicleInfo->type == VH_FLOATER && (ent->client->buttons & BUTTON_USE) )
			{
				return;
			}

			if ( ent->r.ownerNum == target->s.number )
			{ //user is already on this vehicle so eject him

			pVeh->m_pVehicleInfo->Eject( pVeh, (bgEntity_t *)ent, qfalse );

			}
			else
			{ // Otherwise board this vehicle.
				if (!BG_IsTeamGametype(g_gametype.integer) ||
					!target->alliedTeam ||
					(target->alliedTeam == ent->client->sess.sessionTeam))
				{ //not belonging to a team, or client is on same team
					pVeh->m_pVehicleInfo->Board( pVeh, (bgEntity_t *)ent );
				}
			}
			// Floaters use the original button state to detect the next press.
			if ( pVeh->m_pVehicleInfo->type != VH_FLOATER )
			{
				ent->client->pers.cmd.buttons &= ~BUTTON_USE;
			}
			return;
		}
		
	}


	//Check for a use command
	if ( ValidUseTarget( target ) 
		&& (g_gametype.integer != GT_SIEGE 
			|| !target->alliedTeam 
			|| target->alliedTeam != ent->client->sess.sessionTeam 
			|| g_ff_objectives.integer) )
	{
		if (ent->client->ps.torsoAnim == BOTH_BUTTON_HOLD ||
			ent->client->ps.torsoAnim == BOTH_CONSOLE1)
		{ //extend the time
			ent->client->ps.torsoTimer = 500;
		}
		else
		{
			G_SetAnim( ent, NULL, SETANIM_TORSO, BOTH_BUTTON_HOLD, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD, 0 );
		}
		ent->client->ps.weaponTime = ent->client->ps.torsoTimer;
		/*
		NPC_SetAnim(ent, SETANIM_TORSO, BOTH_FORCEPUSH, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
		if ( !VectorLengthSquared( ent->client->ps.velocity ) )
		{
			NPC_SetAnim(ent, SETANIM_LEGS, BOTH_FORCEPUSH, SETANIM_FLAG_NORMAL|SETANIM_FLAG_HOLD);
		}
		*/
		if ( target->touch == Touch_Button )
		{//pretend we touched it
			target->touch(target, ent, NULL);
		}
		else
		{
			GlobalUse(target, ent, ent);
		}
		return;
	}

	if (TryHeal(ent, target))
	{
		return;
	}

tryJetPack:
	//if we got here, we didn't actually use anything else, so try to toggle jetpack if we are in the air, or if it is already on
	if (ent->client->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK))
	{
		if (ent->client->jetPackOn || ent->client->ps.groundEntityNum == ENTITYNUM_NONE)
		{
			ItemUse_Jetpack(ent);
			return;
		}
	}

	
}

qboolean G_PointInBounds( vec3_t point, vec3_t mins, vec3_t maxs )
{
	int i;

	for(i = 0; i < 3; i++ )
	{
		if ( point[i] < mins[i] )
		{
			return qfalse;
		}
		if ( point[i] > maxs[i] )
		{
			return qfalse;
		}
	}

	return qtrue;
}

qboolean G_BoxInBounds( vec3_t point, vec3_t mins, vec3_t maxs, vec3_t boundsMins, vec3_t boundsMaxs )
{
	vec3_t boxMins;
	vec3_t boxMaxs;

	VectorAdd( point, mins, boxMins );
	VectorAdd( point, maxs, boxMaxs );

	if(boxMaxs[0]>boundsMaxs[0])
		return qfalse;

	if(boxMaxs[1]>boundsMaxs[1])
		return qfalse;

	if(boxMaxs[2]>boundsMaxs[2])
		return qfalse;

	if(boxMins[0]<boundsMins[0])
		return qfalse;

	if(boxMins[1]<boundsMins[1])
		return qfalse;

	if(boxMins[2]<boundsMins[2])
		return qfalse;

	//box is completely contained within bounds
	return qtrue;
}


void G_SetAngles( gentity_t *ent, vec3_t angles )
{
	VectorCopy( angles, ent->r.currentAngles );
	VectorCopy( angles, ent->s.angles );
	VectorCopy( angles, ent->s.apos.trBase );
}

qboolean G_ClearTrace( vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int ignore, int clipmask )
{
	static	trace_t	tr;

	trap_Trace( &tr, start, mins, maxs, end, ignore, clipmask );

	if ( tr.allsolid || tr.startsolid || tr.fraction < 1.0 )
	{
		return qfalse;
	}

	return qtrue;
}

/*
================
G_SetOrigin

Sets the pos trajectory for a fixed position
================
*/
//[SPPortComplete]
void G_SetOrigin( gentity_t *ent, vec3_t origin ) {
	VectorCopy( origin, ent->s.pos.trBase );
	//[CoOp]
	//SP code
	if(ent->client)
	{
		VectorCopy( origin, ent->client->ps.origin );
		VectorCopy( origin, ent->s.origin );
	}
	else
	{
		ent->s.pos.trType = TR_STATIONARY;
	}
	//ent->s.pos.trType = TR_STATIONARY;
	//[/CoOp]
	ent->s.pos.trTime = 0;
	ent->s.pos.trDuration = 0;
	VectorClear( ent->s.pos.trDelta );

	VectorCopy( origin, ent->r.currentOrigin );

	//[CoOp]
	//SP code
	// clear waypoints
	if( ent->client && ent->NPC )
	{
		//racc - the SP code shows the waypoints as being this.  However the rest of the code uses WAYPOINT_NONE, so I'm trying that.
		ent->waypoint = WAYPOINT_NONE;
		ent->lastWaypoint = WAYPOINT_NONE;
		//ent->waypoint = 0;
		//ent->lastWaypoint = 0;
		/* COOPFIXME RAFIXME - Impliment this nav code stuff?
		if( NAV::HasPath( ent ) )
		{
			NAV::ClearPath( ent );
		}
		*/
	}
	//[/CoOp]
}
//[/SPPortComplete]

qboolean G_CheckInSolid (gentity_t *self, qboolean fix)
{
	trace_t	trace;
	vec3_t	end, mins;

	VectorCopy(self->r.currentOrigin, end);
	end[2] += self->r.mins[2];
	VectorCopy(self->r.mins, mins);
	mins[2] = 0;

	trap_Trace(&trace, self->r.currentOrigin, mins, self->r.maxs, end, self->s.number, self->clipmask);
	if(trace.allsolid || trace.startsolid)
	{
		return qtrue;
	}
	
	if(trace.fraction < 1.0)
	{
		if(fix)
		{//Put them at end of trace and check again
			vec3_t	neworg;

			VectorCopy(trace.endpos, neworg);
			neworg[2] -= self->r.mins[2];
			G_SetOrigin(self, neworg);
			trap_LinkEntity(self);

			return G_CheckInSolid(self, qfalse);
		}
		else
		{
			return qtrue;
		}
	}
		
	return qfalse;
}

/*
================
DebugLine

  debug polygons only work when running a local game
  with r_debugSurface set to 2
================
*/
int DebugLine(vec3_t start, vec3_t end, int color) {
	vec3_t points[4], dir, cross, up = {0, 0, 1};
	float dot;

	VectorCopy(start, points[0]);
	VectorCopy(start, points[1]);
	//points[1][2] -= 2;
	VectorCopy(end, points[2]);
	//points[2][2] -= 2;
	VectorCopy(end, points[3]);


	VectorSubtract(end, start, dir);
	VectorNormalize(dir);
	dot = DotProduct(dir, up);
	if (dot > 0.99 || dot < -0.99) VectorSet(cross, 1, 0, 0);
	else CrossProduct(dir, up, cross);

	VectorNormalize(cross);

	VectorMA(points[0], 2, cross, points[0]);
	VectorMA(points[1], -2, cross, points[1]);
	VectorMA(points[2], -2, cross, points[2]);
	VectorMA(points[3], 2, cross, points[3]);

	return trap_DebugPolygonCreate(color, 4, points);
}

void G_ROFF_NotetrackCallback( gentity_t *cent, const char *notetrack)
{
	char type[256];
	int i = 0;
	int addlArg = 0;

	if (!cent || !notetrack)
	{
		return;
	}

	while (notetrack[i] && notetrack[i] != ' ')
	{
		type[i] = notetrack[i];
		i++;
	}

	type[i] = '\0';

	if (!i || !type[0])
	{
		return;
	}

	if (notetrack[i] == ' ')
	{
		addlArg = 1;
	}

	if (strcmp(type, "loop") == 0)
	{
		if (addlArg) //including an additional argument means reset to original position before loop
		{
			VectorCopy(cent->s.origin2, cent->s.pos.trBase);
			VectorCopy(cent->s.origin2, cent->r.currentOrigin);
			VectorCopy(cent->s.angles2, cent->s.apos.trBase);
			VectorCopy(cent->s.angles2, cent->r.currentAngles);
		}

		trap_ROFF_Play(cent->s.number, cent->roffid, qfalse);
	}
}

void G_SpeechEvent( gentity_t *self, int event )
{
	G_AddEvent(self, event, 0);
}

qboolean G_ExpandPointToBBox( vec3_t point, const vec3_t mins, const vec3_t maxs, int ignore, int clipmask )
{
	trace_t	tr;
	vec3_t	start, end;
	int i;

	VectorCopy( point, start );
	
	for ( i = 0; i < 3; i++ )
	{
		VectorCopy( start, end );
		end[i] += mins[i];
		trap_Trace( &tr, start, vec3_origin, vec3_origin, end, ignore, clipmask );
		if ( tr.allsolid || tr.startsolid )
		{
			return qfalse;
		}
		if ( tr.fraction < 1.0 )
		{
			VectorCopy( start, end );
			end[i] += maxs[i]-(mins[i]*tr.fraction);
			trap_Trace( &tr, start, vec3_origin, vec3_origin, end, ignore, clipmask );
			if ( tr.allsolid || tr.startsolid )
			{
				return qfalse;
			}
			if ( tr.fraction < 1.0 )
			{
				return qfalse;
			}
			VectorCopy( end, start );
		}
	}
	//expanded it, now see if it's all clear
	trap_Trace( &tr, start, mins, maxs, start, ignore, clipmask );
	if ( tr.allsolid || tr.startsolid )
	{
		return qfalse;
	}
	VectorCopy( start, point );
	return qtrue;
}


//[SaberLockSys]
/* moved this to q_math.c so that it could be used for the new saber lock effects on the client side.
extern qboolean G_FindClosestPointOnLineSegment( const vec3_t start, const vec3_t end, const vec3_t from, vec3_t result );
float ShortestLineSegBewteen2LineSegs( vec3_t start1, vec3_t end1, vec3_t start2, vec3_t end2, vec3_t close_pnt1, vec3_t close_pnt2 )
{
	float	current_dist, new_dist;
	vec3_t	new_pnt;
	//start1, end1 : the first segment
	//start2, end2 : the second segment

	//output, one point on each segment, the closest two points on the segments.

	//compute some temporaries:
	//vec start_dif = start2 - start1
	vec3_t	start_dif;
	vec3_t	v1;
	vec3_t	v2;
	float v1v1, v2v2, v1v2;
	float denom;

	VectorSubtract( start2, start1, start_dif );
	//vec v1 = end1 - start1
	VectorSubtract( end1, start1, v1 );
	//vec v2 = end2 - start2
	VectorSubtract( end2, start2, v2 );
	//
	v1v1 = DotProduct( v1, v1 );
	v2v2 = DotProduct( v2, v2 );
	v1v2 = DotProduct( v1, v2 );

	//the main computation

	denom = (v1v2 * v1v2) - (v1v1 * v2v2);

	//if denom is small, then skip all this and jump to the section marked below
	if ( fabs(denom) > 0.001f )
	{
		float s = -( (v2v2*DotProduct( v1, start_dif )) - (v1v2*DotProduct( v2, start_dif )) ) / denom;
		float t = ( (v1v1*DotProduct( v2, start_dif )) - (v1v2*DotProduct( v1, start_dif )) ) / denom;
		qboolean done = qtrue;

		if ( s < 0 )
		{
			done = qfalse;
			s = 0;// and see note below
		}

		if ( s > 1 ) 
		{
			done = qfalse;
			s = 1;// and see note below
		}

		if ( t < 0 ) 
		{
			done = qfalse;
			t = 0;// and see note below
		}

		if ( t > 1 ) 
		{
			done = qfalse;
			t = 1;// and see note below
		}

		//vec close_pnt1 = start1 + s * v1
		VectorMA( start1, s, v1, close_pnt1 );
		//vec close_pnt2 = start2 + t * v2
		VectorMA( start2, t, v2, close_pnt2 );

		current_dist = Distance( close_pnt1, close_pnt2 );
		//now, if none of those if's fired, you are done. 
		if ( done )
		{
			return current_dist;
		}
		//If they did fire, then we need to do some additional tests.

		//What we are gonna do is see if we can find a shorter distance than the above
		//involving the endpoints.
	}
	else
	{
		// ******start here for paralell lines with current_dist = infinity****
		current_dist = Q3_INFINITE;
	}

	//test 2 close_pnts first
	*//*
	G_FindClosestPointOnLineSegment( start1, end1, close_pnt2, new_pnt );
	new_dist = Distance( close_pnt2, new_pnt );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( new_pnt, close_pnt1 );
		VectorCopy( close_pnt2, close_pnt2 );
		current_dist = new_dist;
	}

	G_FindClosestPointOnLineSegment( start2, end2, close_pnt1, new_pnt );
	new_dist = Distance( close_pnt1, new_pnt );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( close_pnt1, close_pnt1 );
		VectorCopy( new_pnt, close_pnt2 );
		current_dist = new_dist;
	}
	*//*
	//test all the endpoints
	new_dist = Distance( start1, start2 );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( start1, close_pnt1 );
		VectorCopy( start2, close_pnt2 );
		current_dist = new_dist;
	}

	new_dist = Distance( start1, end2 );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( start1, close_pnt1 );
		VectorCopy( end2, close_pnt2 );
		current_dist = new_dist;
	}

	new_dist = Distance( end1, start2 );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( end1, close_pnt1 );
		VectorCopy( start2, close_pnt2 );
		current_dist = new_dist;
	}

	new_dist = Distance( end1, end2 );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( end1, close_pnt1 );
		VectorCopy( end2, close_pnt2 );
		current_dist = new_dist;
	}

	//Then we have 4 more point / segment tests

	G_FindClosestPointOnLineSegment( start2, end2, start1, new_pnt );
	new_dist = Distance( start1, new_pnt );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( start1, close_pnt1 );
		VectorCopy( new_pnt, close_pnt2 );
		current_dist = new_dist;
	}

	G_FindClosestPointOnLineSegment( start2, end2, end1, new_pnt );
	new_dist = Distance( end1, new_pnt );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( end1, close_pnt1 );
		VectorCopy( new_pnt, close_pnt2 );
		current_dist = new_dist;
	}

	G_FindClosestPointOnLineSegment( start1, end1, start2, new_pnt );
	new_dist = Distance( start2, new_pnt );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( new_pnt, close_pnt1 );
		VectorCopy( start2, close_pnt2 );
		current_dist = new_dist;
	}

	G_FindClosestPointOnLineSegment( start1, end1, end2, new_pnt );
	new_dist = Distance( end2, new_pnt );
	if ( new_dist < current_dist )
	{//then update close_pnt1 close_pnt2 and current_dist
		VectorCopy( new_pnt, close_pnt1 );
		VectorCopy( end2, close_pnt2 );
		current_dist = new_dist;
	}

	return current_dist;
}
*/
//[/SaberLockSys]


void GetAnglesForDirection( const vec3_t p1, const vec3_t p2, vec3_t out )
{
	vec3_t v;

	VectorSubtract( p2, p1, v );
	vectoangles( v, out );
}


//[AdminSys]
void TextWrapCenterPrint(char orgtext[CENTERPRINT_MAXSTRING], char output[CENTERPRINT_MAXSTRING])
{//this function auto text wraps a centersay message so that it will display correctly on clients that aren't 
	//running OBP.  Clients running OBP do this text wrapping on the client side.
	//scan thru print text and add new lines where needed.
	int orgIndex, outputIndex, charCounter;

	for(orgIndex = 0, outputIndex = 0, charCounter = 0;
		orgIndex < CENTERPRINT_MAXSTRING && outputIndex < CENTERPRINT_MAXSTRING; 
		orgIndex++, charCounter++, outputIndex++)
	{
		if(orgtext[orgIndex] == '\n')
		{//manual newline, reset charCounter
			charCounter = -1;
		}

		if(charCounter == 50)
		{//this line is too long for the basejka client, add a line break.
			if( !BG_IsWhiteSpace(orgtext[orgIndex]) && !BG_IsWhiteSpace(orgtext[orgIndex-1]) )
			{//we might have cut a word off, attempt to find a spot where we won't cut words off at.
				int savedOrgIndex = orgIndex;
				int savedOutputIndex = outputIndex;

				for(; orgIndex >= 0; orgIndex--, outputIndex--)
				{
					if(BG_IsWhiteSpace(orgtext[orgIndex]))
					{//this location is whitespace, line break from this position
						//advance the orgIndex back to the first letter of the word that we're going to
						//wrap to the next line.
						orgIndex++;
						break;
					}
				}
				if(orgIndex < 0)
				{//couldn't find a break in the text, just go ahead and cut off the word mid-word.
					orgIndex = savedOrgIndex;
					outputIndex = savedOutputIndex;
				}
			}
	
			//add line break at proper position.
			output[outputIndex] = '\n';

			//reset charCounter, set to -1 to account for autoincrement
			charCounter = -1;

			//decrement orgtext index so we'll try to recopy this char on the next pass.
			orgIndex--;
			continue;
		}

		//line isn't too long yet, just straight copy this char to the output.
		output[outputIndex] = orgtext[orgIndex];

		if(output[outputIndex] == '\0')
		{//we're done
			return;
		}
	}
}
//[/AdminSys]

//[SeekerItemNpc]
gentity_t *ViewTarget(gentity_t *ent, int length, vec3_t *target, cplane_t *plane){
	trace_t tr;
	vec3_t traceVec;

	AngleVectors(ent->client->ps.viewangles, traceVec, 0, 0);
	//VectorMA(traceVec, length, ent->client->renderInfo.eyePoint, traceVec);
	traceVec[0] = ent->client->renderInfo.eyePoint[0] + traceVec[0] * length;
	traceVec[1] = ent->client->renderInfo.eyePoint[1] + traceVec[1] * length;
	traceVec[2] = ent->client->renderInfo.eyePoint[2] + traceVec[2] * length;

	trap_Trace(&tr, ent->client->renderInfo.eyePoint, vec3_origin, vec3_origin, traceVec, ent->s.number, 
		CONTENTS_SOLID | CONTENTS_TERRAIN | CONTENTS_BODY);
	if(tr.fraction >= 1.0f){
		//in a rare case, we could validly aim at vec3_origin, but we can never aim at ourself.
		if(target)
			VectorCopy(ent->r.currentOrigin, *target); 
		return NULL;
	}
	if(plane)
		memcpy(plane, &tr.plane, sizeof(tr.plane));

	if(target)
		VectorCopy(tr.endpos, *target);

	if (tr.entityNum >= ENTITYNUM_MAX_NORMAL)
		return NULL;
	else
		return &g_entities[tr.entityNum];
}
//[/SeekerItemNpc]

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_utils
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_utils
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
