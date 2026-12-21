// Dynamic map music: resolve original Raven definitions and OBP overrides.
#include "g_local.h"
#include "g_dynmusic.h"
#include "bg_saga.h"

DynamicMusicGroup_t DMSData;

void DMS_ClearData(void)
{
    memset(&DMSData, 0, sizeof(DMSData));
    DMSData.dmDebounceTime = -1;
    DMSData.dmState = DMSData.olddmState = DM_AUTO;
}

static qboolean DMS_ReadText(const char *path, char *buffer)
{
    fileHandle_t f = 0;
    int len = trap_FS_FOpenFile(path, &f, FS_READ);
    if (!f) return qfalse;
    if (len <= 0 || len >= DMS_INFO_SIZE) {
        trap_FS_FCloseFile(f);
        G_Printf("OBP music: invalid table size for %s\n", path);
        return qfalse;
    }
    trap_FS_Read(buffer, len, f);
    trap_FS_FCloseFile(f);
    buffer[len] = '\0';
    return qtrue;
}

static qboolean DMS_FileExists(const char *path)
{
    fileHandle_t f = 0;
    int len = trap_FS_FOpenFile(path, &f, FS_READ);
    if (f) trap_FS_FCloseFile(f);
    return len > 0 && f != 0;
}

static qboolean DMS_TrackPath(char *path, const char *map, const char *song)
{
    if (!song[0] || !Q_stricmp(song, "placeholder") || strstr(song, "..") ||
        strchr(song, '/') || strchr(song, '\\') ||
        strlen(map) + strlen(song) + sizeof("music//.mp3") > MAX_QPATH) return qfalse;
    Com_sprintf(path, MAX_QPATH, "music/%s/%s.mp3", map, song);
    if (!DMS_FileExists(path)) { path[0] = 0; return qfalse; }
    return qtrue;
}

// The stock table contains 'uses' aliases and 'useboss' references. Resolve
// aliases with a bounded chain; reject missing/looping definitions cleanly.
static qboolean DMS_ResolveGroup(char *table, const char *name, char *group, char *resolved)
{
    char alias[MAX_QPATH];
    int depth;
    if (strlen(name) >= MAX_QPATH) return qfalse;
    Q_strncpyz(resolved, name, MAX_QPATH);
    for (depth = 0; depth < 16; ++depth) {
        if (!BG_SiegeGetValueGroup(table, "levelmusic", group) ||
            !BG_SiegeGetValueGroup(group, resolved, group)) return qfalse;
        if (!BG_SiegeGetPairedValue(group, "uses", alias)) return qtrue;
        if (!alias[0] || !Q_stricmp(alias, resolved)) return qfalse;
        Q_strncpyz(resolved, alias, MAX_QPATH);
    }
    return qfalse;
}

static void DMS_LoadSong(char *table, const char *map, char *song, DynamicMusicSet_t *out)
{
    char *group, *exitGroup, *cursor;
    char value[MAX_QPATH];
    int n, k;
    if (!DMS_TrackPath(out->fileName, map, song)) return;
    out->valid = qtrue;
    out->fileLength = DMS_MUSICFILE_DEFAULT;
    // Playback does not depend on a transition definition being present.
    group = (char *)BG_TempAlloc(DMS_INFO_SIZE);
    exitGroup = (char *)BG_TempAlloc(DMS_INFO_SIZE);
    if (BG_SiegeGetValueGroup(table, "musicfiles", group) &&
        BG_SiegeGetValueGroup(group, song, group)) {
        cursor = group;
        while ((cursor = strstr(cursor, "exit")) != NULL && out->numTransitions < MAX_DMS_TRANSITIONS) {
            DynamicTransition_t *transition = &out->Transitions[out->numTransitions];
            // Only process actual exit groups (not comments or substrings).
            if (BG_SiegeGetValueGroup(cursor, "exit", exitGroup) &&
                BG_SiegeGetPairedValue(exitGroup, "nextfile", value) &&
                DMS_TrackPath(transition->fileName, map, value)) {
                transition->numExitPoints = 0;
                transition->fileLength = DMS_MUSICFILE_DEFAULT;
                for (n = 0; n < MAX_DMS_EXITPOINTS; ++n) {
                    if (!BG_SiegeGetPairedValue(exitGroup, va("time%d", n), value)) break;
                    k = (int)(atof(value) * 1000.0);
                    if (k >= 0) transition->exitPoints[transition->numExitPoints++] = k;
                }
                if (transition->numExitPoints) ++out->numTransitions;
            }
            cursor += 4;
        }
    }
    BG_TempFree(DMS_INFO_SIZE);
    BG_TempFree(DMS_INFO_SIZE);
}

static int DMS_Length(char *group, const char *path)
{
    char key[MAX_QPATH], value[MAX_QPATH], *dot;
    const char *base = strrchr(path, '/');
    int length;
    Q_strncpyz(key, base ? base + 1 : path, sizeof(key));
    dot = strrchr(key, '.'); if (dot) *dot = 0;
    if (!BG_SiegeGetPairedValue(group, key, value)) return DMS_MUSICFILE_DEFAULT;
    length = (int)(atof(value) * 1000.0);
    return length > 0 ? length : DMS_MUSICFILE_DEFAULT;
}

static void DMS_LoadLengths(void)
{
    char *buffer = (char *)BG_TempAlloc(DMS_INFO_SIZE);
    DynamicMusicSet_t *sets[] = {&DMSData.exploreMusic, &DMSData.actionMusic, &DMSData.bossMusic};
    int i, j;
    if (DMS_ReadText(DMS_MUSICLENGTH_FILENAME, buffer) &&
        BG_SiegeGetValueGroup(buffer, "musiclengths", buffer)) {
        for (i = 0; i < 3; ++i) if (sets[i]->valid) {
            sets[i]->fileLength = DMS_Length(buffer, sets[i]->fileName);
            for (j = 0; j < sets[i]->numTransitions; ++j)
                sets[i]->Transitions[j].fileLength = DMS_Length(buffer, sets[i]->Transitions[j].fileName);
        }
    }
    BG_TempFree(DMS_INFO_SIZE);
}

static qboolean DMS_LoadTable(const char *path, const char *map, qboolean requireOwnMap)
{
    char *table = (char *)BG_TempAlloc(DMS_INFO_SIZE);
    char *group = (char *)BG_TempAlloc(DMS_INFO_SIZE);
    char resolved[MAX_QPATH], song[MAX_QPATH], bossMap[MAX_QPATH];
    DMS_ClearData();
    if (DMS_ReadText(path, table) && DMS_ResolveGroup(table, map, group, resolved) &&
        (!requireOwnMap || !Q_stricmp(map, resolved))) {
        if (BG_SiegeGetPairedValue(group, "explore", song))
            DMS_LoadSong(table, resolved, song, &DMSData.exploreMusic);
        if (BG_SiegeGetPairedValue(group, "action", song))
            DMS_LoadSong(table, resolved, song, &DMSData.actionMusic);
        if (BG_SiegeGetPairedValue(group, "boss", song))
            DMS_LoadSong(table, resolved, song, &DMSData.bossMusic);
        else if (BG_SiegeGetPairedValue(group, "useboss", song) &&
                 DMS_ResolveGroup(table, song, group, bossMap) &&
                 BG_SiegeGetPairedValue(group, "boss", song))
            DMS_LoadSong(table, bossMap, song, &DMSData.bossMusic);
        DMSData.valid = DMSData.exploreMusic.valid || DMSData.actionMusic.valid;
    }
    BG_TempFree(DMS_INFO_SIZE);
    BG_TempFree(DMS_INFO_SIZE);
    return DMSData.valid;
}

static qboolean DMS_Suffix(const char *name, const char *suffix)
{
    size_t a = strlen(name), b = strlen(suffix);
    return a >= b && !Q_stricmp(name + a - b, suffix);
}

// If the original table is not mounted, use only unambiguous tracks from
// the actual map's folder. Never substitute a different map or theme by guess.
static qboolean DMS_LoadMapFolder(const char *map)
{
    char dir[MAX_QPATH], files[16384], explore[MAX_QPATH] = "", action[MAX_QPATH] = "";
    int n, i, ex = 0, ac = 0;
    char *p = files;
    DMS_ClearData();
    if (strlen(map) + sizeof("music/") >= MAX_QPATH) return qfalse;
    Com_sprintf(dir, sizeof(dir), "music/%s", map);
    memset(files, 0, sizeof(files));
    n = trap_FS_GetFileList(dir, ".mp3", files, sizeof(files));
    for (i = 0; i < n && p < files + sizeof(files) && *p; ++i) {
        size_t length = strlen(p);
        if (length > 4 && length + strlen(dir) + 2 <= MAX_QPATH && !strchr(p, '/')) {
            if (DMS_Suffix(p, "_explore.mp3") || DMS_Suffix(p, "_ambience.mp3") ||
                DMS_Suffix(p, "_nowhere.mp3")) {
                Com_sprintf(explore, sizeof(explore), "%s/%s", dir, p); ++ex;
            } else if (DMS_Suffix(p, "_action.mp3")) {
                Com_sprintf(action, sizeof(action), "%s/%s", dir, p); ++ac;
            }
        }
        p += length + 1;
    }
    if (ex == 1 && DMS_FileExists(explore)) {
        Q_strncpyz(DMSData.exploreMusic.fileName, explore, MAX_QPATH);
        DMSData.exploreMusic.valid = qtrue;
        DMSData.exploreMusic.fileLength = DMS_MUSICFILE_DEFAULT;
    }
    if (ac == 1 && DMS_FileExists(action)) {
        Q_strncpyz(DMSData.actionMusic.fileName, action, MAX_QPATH);
        DMSData.actionMusic.valid = qtrue;
        DMSData.actionMusic.fileLength = DMS_MUSICFILE_DEFAULT;
    }
    DMSData.valid = DMSData.exploreMusic.valid || DMSData.actionMusic.valid;
    return DMSData.valid;
}

static qboolean DMS_IsAcademyCampaign(const char *map)
{
    static const char *const maps[] = {"yavin1","yavin1b","yavin2","hoth2","hoth3",
        "t1_sour","t1_danger","t1_fatal","t1_rail","t1_surprise","t1_inter",
        "t2_trip","t2_rancor","t2_rogue","t2_wedge","t2_dpred","vjun1","vjun2","vjun3",
        "t3_rift","t3_stamp","t3_hevil","t3_byss","t3_bounty","taspir1","taspir2","kor1","kor2","kor_dark","kor_lite",
        "academy1","academy2","academy3","academy4","academy5","academy6"};
    unsigned int i;
    for (i = 0; i < sizeof(maps)/sizeof(maps[0]); ++i)
        if (!Q_stricmp(map, maps[i])) return qtrue;
    return qfalse;
}

void LoadDynamicMusic(void)
{
    char map[MAX_QPATH];
    qboolean loaded = qfalse;
    const char *stock = "ext_data/obp_stock_dms.dat";
    const char *custom = "ext_data/dms.dat";
    trap_Cvar_VariableStringBuffer("mapname", map, sizeof(map));
    DMS_ClearData();
    trap_SetConfigstring(CS_MUSIC, "");
    // Canonical Academy missions should not inherit the partial OBP alias
    // table (e.g. t3_hevil -> t2_wedge). Preserve OBP/Outcast map mappings.
    if (DMS_IsAcademyCampaign(map)) {
        loaded = DMS_LoadTable(stock, map, qfalse);
        if (!loaded) loaded = DMS_LoadMapFolder(map);
        // Preserve deliberately supplied OBP tracks only if their table has
        // a direct map group (not a generic alias to an unrelated mission).
        if (!loaded) loaded = DMS_LoadTable(custom, map, qtrue);
    } else {
        loaded = DMS_LoadTable(custom, map, qfalse);
        if (!loaded) loaded = DMS_LoadTable(stock, map, qfalse);
        if (!loaded) loaded = DMS_LoadMapFolder(map);
    }
    if (!loaded) {
        G_Printf("OBP music: no playable map-specific track for %s (check original game PK3s).\n", map);
        return;
    }
    DMS_LoadLengths();
    if (DMSData.exploreMusic.valid) {
        trap_SetConfigstring(CS_MUSIC, DMSData.exploreMusic.fileName);
        DMSData.dmState = DMSData.olddmState = DM_EXPLORE;
    } else {
        trap_SetConfigstring(CS_MUSIC, DMSData.actionMusic.fileName);
        DMSData.dmState = DMSData.olddmState = DM_ACTION;
    }
    DMSData.dmStartTime = level.time;
}

//Do the transitions between DMS action/explore DMS states
void TransitionBetweenState(void)
{
	DynamicMusicSet_t *oldSongGroup;
	DynamicMusicSet_t *newSongGroup;
	int	songTime;
	int i, x;
	int TransitionTime;

	if((DMSData.olddmState != DM_ACTION && DMSData.olddmState != DM_EXPLORE) 
		|| !DMSData.dmStartTime)
	{//not transitioning between action and explore, just start the music
		if ( DMSData.dmState == DM_ACTION && DMSData.actionMusic.valid )
		{//want to switch to action
 			trap_SetConfigstring( CS_MUSIC, DMSData.actionMusic.fileName );
		}
		else if ( DMSData.exploreMusic.valid )
		{//want to switch to explore
			trap_SetConfigstring( CS_MUSIC, DMSData.exploreMusic.fileName );
		}
		else
		{
			return;
		}
		DMSData.olddmState = DMSData.dmState;
		DMSData.dmStartTime = level.time;
		return;
	}

	if(DMSData.dmState == DM_ACTION)
	{//transition is from explore's group
		oldSongGroup = &DMSData.exploreMusic;
		newSongGroup = &DMSData.actionMusic;
	}
	else
	{//transition from action
		oldSongGroup = &DMSData.actionMusic;
		newSongGroup = &DMSData.exploreMusic;
	}

	//find the closest transition point for this song state
	songTime = level.time - DMSData.dmStartTime;
	if (songTime < 0) return; // previous transition still playing
	if (oldSongGroup->fileLength > 0) songTime %= oldSongGroup->fileLength;
	if (!newSongGroup->valid) return;

	//have the relative songTime, check to see if we're at one of the transition points
	for(i = 0; i <oldSongGroup->numTransitions; i++)
	{
		for(x = 0; x < oldSongGroup->Transitions[i].numExitPoints; x++)
		{
			TransitionTime = songTime - oldSongGroup->Transitions[i].exitPoints[x];
			if( TransitionTime == 0 
				|| (TransitionTime > 0 && TransitionTime < DMS_TRANSITIONFUDGEFACTOR))
			{//on the money or close enough
				trap_SetConfigstring( CS_MUSIC, va("%s %s", 
					oldSongGroup->Transitions[i].fileName, 
					newSongGroup->fileName));
				DMSData.olddmState = DMSData.dmState;
				DMSData.dmStartTime = level.time + oldSongGroup->Transitions[i].fileLength;
				return;
			}
		}
	}
	// If there are usable authored exit points, retain Raven's transition.
	// If metadata is missing or invalid, play the correct next track directly.
	for (i = 0; i < oldSongGroup->numTransitions; ++i)
		for (x = 0; x < oldSongGroup->Transitions[i].numExitPoints; ++x)
			if (oldSongGroup->Transitions[i].exitPoints[x] < oldSongGroup->fileLength)
				return;
	trap_SetConfigstring(CS_MUSIC, newSongGroup->fileName);
	DMSData.olddmState = DMSData.dmState;
	DMSData.dmStartTime = level.time;
}


//ported from SP
void G_DynamicMusicUpdate( void )
{
	int			battle = 0;
	vec3_t		center;
	qboolean	clearLOS = qfalse;
	int			distSq, radius = 2048;
	int			i, e, x;
	gentity_t	*ent;
	int entityList[MAX_GENTITIES];
	int			entTeam;
	vec3_t		mins, maxs;
	int			numListedEntities;
	gentity_t	*player;

	if( DMSData.dmDebounceTime >= 0 && DMSData.dmDebounceTime < level.time )
	{//debounce over, reset to default music
		DMSData.dmDebounceTime = -1;
		DMSData.dmState = DM_AUTO;
		DMSData.olddmState = DM_AUTO;
	}

	if ( DMSData.dmState == DM_DEATH)
	{//Play the death music
		if(DMSData.olddmState != DM_DEATH)
		{//haven't set the state yet
			trap_SetConfigstring( CS_MUSIC, DMS_DEATH_MUSIC );
			DMSData.olddmState = DM_DEATH;
			DMSData.dmDebounceTime = level.time + DMS_DEATH_MUSIC_TIME;
		}
		return;
	}

	if ( DMSData.dmState == DM_BOSS )
	{
		if(DMSData.olddmState != DM_BOSS)
		{
			trap_SetConfigstring( CS_MUSIC, DMSData.bossMusic.fileName );
			DMSData.olddmState = DM_BOSS;
		}
		return;
	}

	if ( DMSData.dmState == DM_SILENCE )
	{//turn off the music
		if(DMSData.olddmState != DM_SILENCE)
		{
			trap_SetConfigstring( CS_MUSIC, "" );
			DMSData.olddmState = DM_SILENCE;
		}
		return;
	}

	if ( DMSData.dmBeatTime > level.time )
	{//not on a beat
		return;
	}

	DMSData.dmBeatTime = level.time + 1000;//1 second beats

	for(i = 0; i < MAX_CLIENTS; i++)
	{
		player = &g_entities[i];

		//check to make sure this player is valid
		if ( !player || !player->inuse || !player->client
			|| player->client->pers.connected == CON_DISCONNECTED
			|| player->client->sess.sessionTeam == TEAM_SPECTATOR )
		{
			continue;
		}

		//enemy-based
		VectorCopy( player->r.currentOrigin, center );
		for ( x = 0 ; x < 3 ; x++ ) 
		{
			mins[x] = center[x] - radius;
			maxs[x] = center[x] + radius;
		}
	
		numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES );
		for ( e = 0 ; e < numListedEntities ; e++ ) 
		{
			ent = &g_entities[entityList[e]];
			if ( !ent || !ent->inuse )
			{
				continue;
			}

			if ( !ent->client || !ent->NPC )
			{
				if ( ent->classname && (!Q_stricmp( "PAS", ent->classname )||!Q_stricmp( "misc_turret", ent->classname )) )
				{//a turret
					entTeam = ent->teamnodmg;
					//entTeam = ent->noDamageTeam;
				}
				else
				{
					continue;
				}
			}
			else
			{//an NPC
				entTeam = ent->client->playerTeam;
			}

			if ( entTeam == player->client->playerTeam )
			{//ally
				continue;
			}

			if ( entTeam == TEAM_FREE && (!ent->enemy || !ent->enemy->client || ent->enemy->client->playerTeam != player->client->playerTeam) )
			{//a droid that is not mad at me or my allies
				continue;
			}

			if ( !trap_InPVS( player->r.currentOrigin, ent->r.currentOrigin ) )
			{//not potentially visible
				continue;
			}

			if ( ent->client && ent->s.weapon == WP_NONE )
			{//they don't have a weapon... FIXME: only do this for droids?
				continue;
			}

			clearLOS = qfalse;
			if ( (ent->enemy==player&&(!ent->NPC||ent->NPC->confusionTime<level.time)) || (ent->client&&ent->client->ps.weaponTime) || (!ent->client&&ent->attackDebounceTime>level.time))
			{//mad
				if ( ent->health > 0 )
				{//alive
					//FIXME: do I really need this check?
					if ( ent->s.weapon == WP_SABER && ent->client && ent->client->ps.saberHolstered == 2 && ent->enemy != player )
					{//a Jedi who has not yet gotten mad at me
						continue;
					}
					if ( ent->NPC && ent->NPC->behaviorState == BS_CINEMATIC )
					{//they're not actually going to do anything about being mad at me...
						continue;
					}
					//okay, they're in my PVS, but how close are they?  Are they actively attacking me?
					if ( !ent->client && ent->s.weapon == WP_TURRET && ent->fly_sound_debounce_time && ent->fly_sound_debounce_time - level.time < 10000 )
					{//a turret that shot at me less than ten seconds ago
					}
					else if( ent->NPC && level.time < ent->NPC->shotTime )
					{//npc that fired recently
					}
					/* changed from SP
					else if ( ent->client && ent->client->ps.lastShotTime && ent->client->ps.lastShotTime - level.time < 10000 )
					{//an NPC that shot at me less than ten seconds ago
					}
					*/
					else
					{//not actively attacking me lately, see how far away they are
						distSq = DistanceSquared( ent->r.currentOrigin, player->r.currentOrigin );
						if ( distSq > 4194304 )
						{//> 2048 away
							continue;
						}
						else if ( distSq > 1048576 )
						{//> 1024 away
							clearLOS = G_ClearLOS3( player, player->client->renderInfo.eyePoint, ent );
							if ( clearLOS == qfalse )
							{//No LOS
								continue;
							}
						}
					}
					battle++;
				}
			}
		}

		if ( !battle )
		{//no active enemies, but look for missiles, shot impacts, etc...
			//[CoOp]
			int alert = G_CheckAlertEvents( player, qtrue, qtrue, 1024, 1024, -1, qfalse, AEL_SUSPICIOUS, qfalse );
			//int alert = G_CheckAlertEvents( player, qtrue, qtrue, 1024, 1024, -1, qfalse, AEL_SUSPICIOUS );
			//[/CoOp]
			if ( alert != -1 )
			{//FIXME: maybe tripwires and other FIXED things need their own sound, some kind of danger/caution theme
				if ( G_CheckForDanger( player, alert ) )
				{//found danger near by
					battle = 1;
				}
			}
		}
	}

	if ( battle && DMSData.actionMusic.valid )
	{
		SetDMSState(DM_ACTION);
	}
	else if ( DMSData.exploreMusic.valid )
	{//switch to explore
		SetDMSState(DM_EXPLORE);
	}
	else if ( DMSData.actionMusic.valid )
	{//some maps may only define action music
		SetDMSState(DM_ACTION);
	}

	if(DMSData.dmState != DMSData.olddmState)
	{//switching between action and explore modes
		TransitionBetweenState();
	}
}


//set the dynamic music system's desired state
void SetDMSState( int DMSState )
{
	if ( !DMSData.valid || DMSData.olddmState == DMSState )
	{
		return;
	}

	if ( DMSState == DM_EXPLORE && !DMSData.exploreMusic.valid )
	{
		return;
	}
	if ( DMSState == DM_ACTION && !DMSData.actionMusic.valid )
	{
		return;
	}
	if ( DMSState == DM_BOSS && !DMSData.bossMusic.valid )
	{
		return;
	}

	DMSData.dmState = DMSState;
	DMSData.dmDebounceTime = -1;
}
//[/dynamicMusic]

