// Copyright (C) 1999-2000 Id Software, Inc.
//

// this file holds commands that can be executed by the server console, but not remote clients

#include "g_local.h"
#include "../game/obp_localization.h"
#include "g_camera.h"


/*
==============================================================================

PACKET FILTERING
 

You can add or remove addresses from the filter list with:

addip <ip>
removeip <ip>

The ip address is specified in dot format, and any unspecified digits will match any value, so you can specify an entire class C network with "addip 192.246.40".

Removeip will only remove an address specified exactly the same way.  You cannot addip a subnet, then removeip a single host.

listip
Prints the current list of filters.

g_filterban <0 or 1>

If 1 (the default), then ip addresses matching the current list will be prohibited from entering the game.  This is the default setting.

If 0, then only addresses matching the list will be allowed.  This lets you easily set up a private game, or a game that only allows players from your local network.


==============================================================================
*/

// extern	vmCvar_t	g_banIPs;
// extern	vmCvar_t	g_filterBan;


typedef struct ipFilter_s
{
	unsigned	mask;
	unsigned	compare;
} ipFilter_t;

// VVFIXME - We don't need this at all, but this is the quick way.
#define	MAX_IPFILTERS	1024

static ipFilter_t	ipFilters[MAX_IPFILTERS];
static int			numIPFilters;

/*
=================
StringToFilter
=================
*/
static qboolean StringToFilter (char *s, ipFilter_t *f)
{
	char	num[128];
	int		i, j;
	byte	b[4];
	byte	m[4];
	
	for (i=0 ; i<4 ; i++)
	{
		b[i] = 0;
		m[i] = 0;
	}
	
	for (i=0 ; i<4 ; i++)
	{
		if (*s < '0' || *s > '9')
		{
			G_Printf( "Bad filter address: %s\n", s );
			return qfalse;
		}
		
		j = 0;
		while (*s >= '0' && *s <= '9')
		{
			num[j++] = *s++;
		}
		num[j] = 0;
		b[i] = atoi(num);
		if (b[i] != 0)
			m[i] = 255;

		if (!*s)
			break;
		s++;
	}
	
	f->mask = *(unsigned *)m;
	f->compare = *(unsigned *)b;
	
	return qtrue;
}

/*
=================
UpdateIPBans
=================
*/
static void UpdateIPBans (void)
{
	byte	b[4];
	int		i;
	char	iplist[MAX_INFO_STRING];

	*iplist = 0;
	for (i = 0 ; i < numIPFilters ; i++)
	{
		if (ipFilters[i].compare == 0xffffffff)
			continue;

		*(unsigned *)b = ipFilters[i].compare;
		Com_sprintf( iplist + strlen(iplist), sizeof(iplist) - strlen(iplist), 
			"%i.%i.%i.%i ", b[0], b[1], b[2], b[3]);
	}

	trap_Cvar_Set( "g_banIPs", iplist );
}

/*
=================
G_FilterPacket
=================
*/
qboolean G_FilterPacket (char *from)
{
	byte			m[4];// = {'\0','\0','\0','\0'};
	int				i = 0;
	unsigned int	in;
	char			*p;

	while (i < 4)
	{
		m[i] = 0;
		i++;
	}

	i = 0;
	p = from;
	while (*p && i < 4) {
		while (*p >= '0' && *p <= '9') {
			m[i] = m[i]*10 + (*p - '0');
			p++;
		}
		if (!*p || *p == ':')
			break;
		i++, p++;
	}
	
	in = *(unsigned int *)m;

	for (i=0 ; i<numIPFilters ; i++)
		if ( (in & ipFilters[i].mask) == ipFilters[i].compare)
			return g_filterBan.integer != 0;

	return g_filterBan.integer == 0;
}

/*
=================
AddIP
=================
*/
//[AdminCommands]
void AddIP( char *str )
//[/AdminCommands]
{
	int		i;

	for (i = 0 ; i < numIPFilters ; i++)
		if (ipFilters[i].compare == 0xffffffff)
			break;		// free spot
	if (i == numIPFilters)
	{
		if (numIPFilters == MAX_IPFILTERS)
		{
			G_Printf ("IP filter list is full\n");
			return;
		}
		numIPFilters++;
	}
	
	if (!StringToFilter (str, &ipFilters[i]))
		ipFilters[i].compare = 0xffffffffu;

	UpdateIPBans();
}

/*
=================
G_ProcessIPBans
=================
*/
void G_ProcessIPBans(void) 
{
	char *s, *t;
	char		str[MAX_TOKEN_CHARS];

	Q_strncpyz( str, g_banIPs.string, sizeof(str) );

	for (t = s = g_banIPs.string; *t; /* */ ) {
		s = strchr(s, ' ');
		if (!s)
			break;
		while (*s == ' ')
			*s++ = 0;
		if (*t)
			AddIP( t );
		t = s;
	}
}


/*
=================
Svcmd_AddIP_f
=================
*/
void Svcmd_AddIP_f (void)
{
	char		str[MAX_TOKEN_CHARS];

	if ( trap_Argc() < 2 ) {
		G_Printf("Usage:  addip <ip-mask>\n");
		return;
	}

	trap_Argv( 1, str, sizeof( str ) );

	AddIP( str );

}

/*
=================
Svcmd_RemoveIP_f
=================
*/
void Svcmd_RemoveIP_f (void)
{
	ipFilter_t	f;
	int			i;
	char		str[MAX_TOKEN_CHARS];

	if ( trap_Argc() < 2 ) {
		G_Printf("Usage:  sv removeip <ip-mask>\n");
		return;
	}

	trap_Argv( 1, str, sizeof( str ) );

	if (!StringToFilter (str, &f))
		return;

	for (i=0 ; i<numIPFilters ; i++) {
		if (ipFilters[i].mask == f.mask	&&
			ipFilters[i].compare == f.compare) {
			ipFilters[i].compare = 0xffffffffu;
			G_Printf ("Removed.\n");

			UpdateIPBans();
			return;
		}
	}

	G_Printf ( "Didn't find %s.\n", str );
}


//[AdminCommands]
void Svcmd_ListIPs_f( void )
{
	int		i;
	char	*str;
	byte	b[4];

	G_Printf ( "%d IP slots used.\n", numIPFilters );
	for ( i = 0 ; i < numIPFilters ; i++ ) 
	{
		G_Printf ( "%d: ", i );
		if (ipFilters[i].compare == 0xffffffff)
		{
			G_Printf ( "unused\n" );
		}
		else
		{
			*(unsigned *)b = ipFilters[i].compare;
			str = va("%i.%i.%i.%i \n", b[0], b[1], b[2], b[3]);
			G_Printf ( "%s\n", str );
		}
	}
}

void G_SaveBanIP( void )
{//save out all the banned IPs
	int		i;
	char	*str;
	fileHandle_t fh;
	byte	b[4];

	trap_FS_FOpenFile("banip.txt", &fh, FS_WRITE);
	if ( !fh )
	{
		G_Printf ( "G_SaveBanIP - ERROR: can't open banip.txt\n" );
		return;
	}
	
	str = va("%d \n", numIPFilters);
	trap_FS_Write(str, strlen(str), fh);
	for ( i = 0 ; i < numIPFilters ; i++ ) 
	{
		if (ipFilters[i].compare == 0xffffffff)
		{
			str = "unused \n";
			trap_FS_Write(str, strlen(str), fh);
		}
		else
		{
			*(unsigned *)b = ipFilters[i].compare;
			str = va("%i.%i.%i.%i \n", b[0], b[1], b[2], b[3]);
			trap_FS_Write(str, strlen(str), fh);
		}
	}

	trap_FS_FCloseFile(fh);
}

void G_LoadIPBans(void)
{
    int i, len;
    char* p, * token;
    fileHandle_t fh;
    char banIPFile[MAX_QPATH];
    char* banIPBuffer = NULL;

    len = trap_FS_FOpenFile("banip.txt", &fh, FS_READ);
    if (!fh)
    {
        G_Printf("G_LoadBanIP - ERROR: can't open banip.txt\n");
        return;
    }

    // Allocate on heap using BG_TempAlloc instead of BG_Alloc
    banIPBuffer = (char*)BG_TempAlloc(len + 1);
    if (!banIPBuffer)
    {
        G_Printf("G_LoadBanIP - ERROR: BG_TempAlloc failed\n");
        trap_FS_FCloseFile(fh);
        return;
    }

    trap_FS_Read(banIPBuffer, len, fh);
    banIPBuffer[len] = 0;
    trap_FS_FCloseFile(fh);

    p = banIPBuffer;
    COM_BeginParseSession(banIPFile);

    token = COM_ParseExt((const char**)&p, qtrue);
    if (token)
    {
        numIPFilters = atoi(token);

        for (i = 0; i < numIPFilters; i++)
        {
            token = COM_ParseExt((const char**)&p, qtrue);
            if (token)
            {
                if (!Q_stricmp("unused", token))
                {
                    ipFilters[i].compare = 0xffffffffu;
                }
                else
                {
                    StringToFilter(token, &ipFilters[i]);
                }
            }
            else
            {
                break;
            }
        }
    }

    // Use BG_TempFree instead of memset to clear the buffer
    BG_TempFree(len + 1);
}



//[/AdminCommands]


/*
===================
Svcmd_EntityList_f
===================
*/
void	Svcmd_EntityList_f (void) {
	int			e;
	gentity_t		*check;

	check = g_entities+1;
	for (e = 1; e < level.num_entities ; e++, check++) {
		if ( !check->inuse ) {
			continue;
		}
		G_Printf("%3i:", e);
		switch ( check->s.eType ) {
		case ET_GENERAL:
			G_Printf("ET_GENERAL          ");
			break;
		case ET_PLAYER:
			G_Printf("ET_PLAYER           ");
			break;
		case ET_ITEM:
			G_Printf("ET_ITEM             ");
			break;
		case ET_MISSILE:
			G_Printf("ET_MISSILE          ");
			break;
		case ET_MOVER:
			G_Printf("ET_MOVER            ");
			break;
		case ET_BEAM:
			G_Printf("ET_BEAM             ");
			break;
		case ET_PORTAL:
			G_Printf("ET_PORTAL           ");
			break;
		case ET_SPEAKER:
			G_Printf("ET_SPEAKER          ");
			break;
		case ET_PUSH_TRIGGER:
			G_Printf("ET_PUSH_TRIGGER     ");
			break;
		case ET_TELEPORT_TRIGGER:
			G_Printf("ET_TELEPORT_TRIGGER ");
			break;
		case ET_INVISIBLE:
			G_Printf("ET_INVISIBLE        ");
			break;
		case ET_NPC:
			G_Printf("ET_NPC              ");
			break;
		default:
			G_Printf("%3i                 ", check->s.eType);
			break;
		}

		if ( check->classname ) {
			G_Printf("%s", check->classname);
		}
		G_Printf("\n");
	}
}

gclient_t	*ClientForString( const char *s ) {
	gclient_t	*cl;
	int			i;
	int			idnum;

	// numeric values are just slot numbers
	if ( s[0] >= '0' && s[0] <= '9' ) {
		idnum = atoi( s );
		if ( idnum < 0 || idnum >= level.maxclients ) {
			Com_Printf( "Bad client slot: %i\n", idnum );
			return NULL;
		}

		cl = &level.clients[idnum];
		if ( cl->pers.connected == CON_DISCONNECTED ) {
			G_Printf( "Client %i is not connected\n", idnum );
			return NULL;
		}
		return cl;
	}

	// check for a name match
	for ( i=0 ; i < level.maxclients ; i++ ) {
		cl = &level.clients[i];
		if ( cl->pers.connected == CON_DISCONNECTED ) {
			continue;
		}
		if ( !Q_stricmp( cl->pers.netname, s ) ) {
			return cl;
		}
	}

	G_Printf( "User %s is not on the server\n", s );

	return NULL;
}

/*
===================
Svcmd_ForceTeam_f

forceteam <player> <team>
===================
*/
void	Svcmd_ForceTeam_f( void ) {
	gclient_t	*cl;
	char		str[MAX_TOKEN_CHARS];

	// find the player
	trap_Argv( 1, str, sizeof( str ) );
	cl = ClientForString( str );
	if ( !cl ) {
		return;
	}

	// set the team
	trap_Argv( 2, str, sizeof( str ) );
	SetTeam( &g_entities[cl - level.clients], str );
}

char	*ConcatArgs( int start );

/*
=================
Svcmd_OBPAIStats_f

Reports the game-module AI scheduling pressure that engine-side V23 telemetry
cannot see.  Use "obp_aistats reset" before a controlled stress test.
=================
*/
static void Svcmd_OBPAIStats_f(void)
{
	char arg[MAX_TOKEN_CHARS];
	int i;
	int activeNPCs = 0;
	int activeBots = BotAI_GetActiveBotCount();
	int thinkMsec = BotAI_GetEffectiveThinkMsec();

	if (trap_Argc() > 1)
	{
		trap_Argv(1, arg, sizeof(arg));
		if (!Q_stricmp(arg, "reset"))
		{
			OBP_ResetAISchedulingStats();
			G_Printf("OBP AI scheduling counters reset.\n");
			return;
		}
	}

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		if (g_entities[i].inuse && g_entities[i].s.eType == ET_NPC &&
			g_entities[i].NPC && g_entities[i].client)
		{
			activeNPCs++;
		}
	}

	G_Printf("\n--- OBP AI/navigation statistics ---\n");
	G_Printf("Active bots:                 %d / %d\n", activeBots, MAX_CLIENTS);
	G_Printf("Bot AI interval:             %d ms (~%d Hz)\n",
		thinkMsec, thinkMsec > 0 ? (1000 / thinkMsec) : 0);
	G_Printf("Bot AI calls since reset:    %u\n", obp_aiBotThinkCalls);
	G_Printf("Peak bot AI calls/frame:     %u\n", obp_aiBotThinkPeakPerFrame);
	G_Printf("Bot think loop time:         %u ms / %u frames (peak %u ms)\n",
		obp_aiBotThinkLoopMsec, obp_aiBotThinkLoopFrames, obp_aiBotThinkLoopPeakMsec);
	G_Printf("Bot input loop time:         %u ms / %u frames (peak %u ms)\n",
		obp_aiBotInputLoopMsec, obp_aiBotInputLoopFrames, obp_aiBotInputLoopPeakMsec);
	G_Printf("Nearest-waypoint queries:    %u (candidates %u, traces %u)\n",
		obp_aiNearestWaypointQueries, obp_aiNearestWaypointCandidates,
		obp_aiNearestWaypointTraces);
	G_Printf("Trail-distance cache:        %u / %u hits, %u rebuilds\n",
		obp_aiTrailDistanceCacheHits, obp_aiTrailDistanceQueries,
		obp_aiTrailDistanceCacheRebuilds);
	G_Printf("Trail steps avoided:         %u\n", obp_aiTrailDistanceStepsAvoided);
	G_Printf("Active NPCs:                 %d\n", activeNPCs);
	G_Printf("NPC think calls since reset: %u\n", obp_aiNpcThinkCalls);
	G_Printf("NPC behavior-state calls:    %u (idle %u, active %u)\n",
		obp_aiNpcBStateCalls, obp_aiNpcIdleBStateCalls, obp_aiNpcCombatBStateCalls);
	G_Printf("Peak NPC behavior calls:     %u / frame\n", obp_aiNpcBStatePeakPerFrame);
	G_Printf("NPC initial staggers:        %u\n", obp_aiNpcScheduleStaggers);
	G_Printf("NPC solid checks:            %u (skipped %u, recovered %u)\n",
		obp_aiNpcSolidChecks, obp_aiNpcSolidSkips, obp_aiNpcSolidRecoveries);
	G_Printf("NPC group membership:        fast %u, full scans %u\n",
		obp_aiNpcGroupFastHits, obp_aiNpcGroupFullSearches);
	G_Printf("NPC group maintenance:       refresh %u, stagger-skips %u\n",
		obp_aiNpcGroupRefreshes, obp_aiNpcGroupRefreshSkips);
	G_Printf("NPC macro-route cache:       %u / %u hits, %u rebuilds\n",
		obp_aiNpcRouteCacheHits, obp_aiNpcRouteQueries, obp_aiNpcRouteRebuilds);
	G_Printf("NPC local collision:         front %u, side traces %u, side cache hits %u\n",
		obp_aiNpcAvoidFrontChecks, obp_aiNpcAvoidSideTraceChecks, obp_aiNpcAvoidSideCacheHits);
	G_Printf("NPC blocker shove traces:    %u (retry skips %u)\n",
		obp_aiNpcPushTraceChecks, obp_aiNpcPushRetrySkips);
	G_Printf("NPC combat-point searches:   %u (candidates %u)\n",
		obp_aiNpcCombatPointSearches, obp_aiNpcCombatPointCandidates);
	G_Printf("NPC combat-point expensive:  LOS %u, route %u, solid %u\n",
		obp_aiNpcCombatPointLOSChecks, obp_aiNpcCombatPointRouteChecks,
		obp_aiNpcCombatPointSolidChecks);
	G_Printf("NPC firing-line traces:      live %u, blocked-cache hits %u, stores %u\n",
		obp_aiNpcFiringLineTraces, obp_aiNpcBlockedShotCacheHits,
		obp_aiNpcBlockedShotCacheStores);
	G_Printf("NPC specialized visibility:  live LOS %u, PVS skips %u\n",
		obp_aiNpcSpecializedLOSChecks, obp_aiNpcSpecializedPVSSkips);
	G_Printf("NPC Jedi/Sith visibility:    live LOS %u, PVS skips %u\n",
		obp_aiNpcJediLOSChecks, obp_aiNpcJediPVSSkips);
	G_Printf("NPC idle behavior cadence:   %d ms\n", g_aiNpcIdleThinkMsec.integer);
	G_Printf("NPC solid-check cadence:     %d ms\n", g_aiNpcSolidCheckMsec.integer);
	G_Printf("AI timing telemetry:         %s\n", g_aiTelemetry.integer ? "enabled" : "disabled");
	G_Printf("Player waypoint cadence:     %d ms (0 = every frame)\n",
		g_navPlayerWaypointMsec.integer);
	G_Printf("Waypoint queries:            %u\n", obp_aiNavWaypointQueries);
	G_Printf("Waypoint queries skipped:    %u\n", obp_aiNavWaypointSkips);
	G_Printf("Teleport/large-move refresh: %u\n", obp_aiNavWaypointForced);
	G_Printf("Peak waypoint queries/frame: %u\n", obp_aiNavWaypointPeakPerFrame);
	G_Printf("------------------------------------\n\n");
}

/*
=================
Svcmd_OBPEntityStats_f
=================
*/
static void Svcmd_OBPEntityStats_f(void)
{
	char arg[MAX_TOKEN_CHARS];
	int i;
	int live = 0;
	int npcs = 0;
	int goals = 0;
	int missiles = 0;
	int tempEvents = 0;
	int soundTrackers = 0;
	int detpacks = 0;
	int sentries = 0;
	int clientSabers = 0;
	int npcSabers = 0;
	int bodies = 0;
	int ghoul2 = 0;
	int neverFree = 0;

	if (trap_Argc() > 1)
	{
		trap_Argv(1, arg, sizeof(arg));
		if (!Q_stricmp(arg, "reset"))
		{
			OBP_ResetEntityLifecycleStats();
			G_Printf("OBP entity lifecycle counters reset.\n");
			return;
		}
	}

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *ent = &g_entities[i];
		if (!ent->inuse)
		{
			continue;
		}
		live++;
		if (ent->s.eType == ET_NPC) npcs++;
		if (ent->s.eType == ET_MISSILE) missiles++;
		if (ent->s.eType == ET_BODY) bodies++;
		if (ent->freeAfterEvent) tempEvents++;
		if (ent->s.eFlags & EF_SOUNDTRACKER) soundTrackers++;
		if (ent->classname && !Q_stricmp(ent->classname, "detpack")) detpacks++;
		if (ent->classname && !Q_stricmp(ent->classname, "sentryGun")) sentries++;
		if (!ent->isSaberEntity && ent->classname &&
			!Q_stricmp(ent->classname, "lightsaber"))
		{
			if (ent->r.ownerNum >= 0 && ent->r.ownerNum < MAX_CLIENTS) clientSabers++;
			else npcSabers++;
		}
		if (ent->classname && !Q_stricmp(ent->classname, "NPC_goal")) goals++;
		if (ent->ghoul2 || ent->s.modelGhoul2) ghoul2++;
		if (ent->neverFree) neverFree++;
	}

	G_Printf("\n--- OBP entity lifecycle statistics ---\n");
	G_Printf("Normal entity capacity:      %d\n", ENTITYNUM_MAX_NORMAL - MAX_CLIENTS);
	G_Printf("Allocated high-water slots:  %d\n", level.num_entities - MAX_CLIENTS);
	G_Printf("Live non-client entities:    %d\n", live);
	G_Printf("Free allocated slots:        %d\n", (level.num_entities - MAX_CLIENTS) - live);
	G_Printf("Unused capacity slots:       %d\n", ENTITYNUM_MAX_NORMAL - level.num_entities);
	G_Printf("NPC / NPC goals:             %d / %d\n", npcs, goals);
	G_Printf("Missiles / event entities:   %d / %d\n", missiles, tempEvents);
	G_Printf("Trackers / client sabers:    %d / %d\n", soundTrackers, clientSabers);
	G_Printf("Detpacks / sentries:         %d / %d\n", detpacks, sentries);
	G_Printf("NPC saber helpers:           %d\n", npcSabers);
	G_Printf("Bodies / Ghoul2:             %d / %d\n", bodies, ghoul2);
	G_Printf("Never-free entities:         %d\n", neverFree);
	G_Printf("Spawn / free calls:          %u / %u\n", obp_entitySpawnCalls, obp_entityFreeCalls);
	G_Printf("Recent-slot forced reuses:   %u\n", obp_entityRecentSlotReuses);
	G_Printf("Allocator slot checks:        %u\n", obp_entitySpawnSlotChecks);
	G_Printf("Dense fast appends:          %u\n", obp_entityFastAppends);
	G_Printf("Expired-event sweeps/frees:  %u / %u\n", obp_entityEventSweeps, obp_entityEarlyEventFrees);
	G_Printf("Pressure reclaims:           %u\n", obp_entityPressureReclaims);
	G_Printf("Expired events reclaimed:    %u\n", obp_entityExpiredEventsFreed);
	G_Printf("Orphan trackers reclaimed:   %u\n", obp_entityOrphanTrackersFreed);
	G_Printf("NPC goals released:          %u\n", obp_entityNpcGoalsFreed);
	G_Printf("Bodies / dead NPC reclaimed: %u / %u\n", obp_entityBodiesFreed, obp_entityDeadNpcsFreed);
	G_Printf("Client/orphan sabers freed:  %u / %u\n", obp_entityClientSabersFreed, obp_entityOrphanSabersFreed);
	G_Printf("Disconnect trackers freed:   %u\n", obp_entityDisconnectTrackersFreed);
	G_Printf("Client-owned entities freed: %u\n", obp_entityClientOwnedFreed);
	G_Printf("Deployable/missile reclaims: %u / %u\n", obp_entityDeployablesReclaimed, obp_entityMissilesReclaimed);
	G_Printf("Sound trackers reclaimed:    %u\n", obp_entitySoundTrackersReclaimed);
	G_Printf("Mute temp events avoided:    %u\n", obp_entityMuteEventsAvoided);
	G_Printf("Failed spawn attempts:       %u\n", obp_entitySpawnFailures);
	G_Printf("Ghoul2 queue commands/ents:  %u / %u\n", obp_g2QueueCommands, obp_g2QueueEntities);
	G_Printf("Ghoul2 duplicates/overflow:  %u / %u\n", obp_g2QueueDuplicates, obp_g2QueueOverflowSends);
	G_Printf("---------------------------------------\n\n");
}

/* The engine's obp_cinematicStatus command forwards here through the
 * existing ConsoleCommand entry point before showing interpreter tasks. Keep
 * native actor state on the game side of the ABI; this never spawns, frees,
 * advances scripts or changes a cvar. */
extern void NPC_Spawn_Go(gentity_t *ent);
extern void NPC_Begin(gentity_t *ent);
extern void NPC_Think(gentity_t *ent);
extern vmCvar_t debugNPCFreeze;
extern vmCvar_t g_spskill;
extern vec3_t camerapos, cameraang;

static void Svcmd_CampaignActorStatus(const char *alias, const char *trigger)
{
    int i, found = 0;
    for (i = MAX_CLIENTS; i < level.num_entities && i < MAX_GENTITIES; ++i) {
        gentity_t *ent = &g_entities[i];
        qboolean actor, spawner;
        char model[MAX_STRING_CHARS];
        const char *stage;
        if (!ent->inuse) continue;
        actor = ent->NPC && ((ent->script_targetname && !Q_stricmp(ent->script_targetname, alias)) ||
            (ent->targetname && !Q_stricmp(ent->targetname, alias)));
        spawner = !ent->NPC && ent->NPC_targetname && !Q_stricmp(ent->NPC_targetname, alias);
        if (!actor && !spawner) continue;
        ++found;
        if (spawner) {
            stage = ent->think == G_FreeEntity ? "discard_pending" :
                ent->think == NPC_Spawn_Go ? "spawn_scheduled" :
                ent->use ? "waiting_for_trigger" : "inactive_spawner";
            G_Printf("  %s slot=%d spawner=%s type=%s trigger=%s count=%d next=%d inactive=%d\n",
                alias, i, stage, ent->NPC_type ? ent->NPC_type : "-",
                ent->targetname ? ent->targetname : "-", ent->count,
                ent->nextthink, (ent->flags & FL_INACTIVE) != 0);
            continue;
        }
        stage = ent->think == NPC_Begin ? "begin_pending" :
            ent->health <= 0 ? "dead" : ent->think == NPC_Think ? "living" : "other_think";
        model[0] = 0;
        if (ent->s.modelindex > 0 && ent->s.modelindex < MAX_MODELS)
            trap_GetConfigstring(CS_MODELS + ent->s.modelindex, model, sizeof(model));
        G_Printf("  %s slot=%d actor=%s type=%s npcclass=%d health=%d origin=(%.1f %.1f %.1f)\n",
            alias, i, stage, ent->NPC_type ? ent->NPC_type : "-",
            ent->client ? ent->client->NPC_class : -1, ent->health,
            ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2]);
        G_Printf("    hidden=%d noclient=%d linked=%d noclip=%d contents=0x%x blocked=%d next=%d model=%d:%s ghoul2=%d anim=%d\n",
            (ent->s.eFlags & EF_NODRAW) != 0, (ent->r.svFlags & SVF_NOCLIENT) != 0,
            ent->r.linked, ent->client ? ent->client->noclip : 0, ent->r.contents,
            ent->campaignSpawnBlocked, ent->nextthink, ent->s.modelindex,
            model[0] ? model : "-", ent->ghoul2 != NULL, ent->localAnimIndex);
        G_Printf("    icarus=%d script=%s target=%s behavior=%d scriptflags=0x%x\n",
            trap_ICARUS_IsInitialized(i), ent->script_targetname ? ent->script_targetname : "-",
            ent->targetname ? ent->targetname : "-", ent->NPC->behaviorState, ent->NPC->scriptFlags);
    }
    if (!found)
        G_Printf("  %s absent (no live actor or spawner; authored trigger=%s)\n", alias, trigger ? trigger : "automatic");
}

static void Svcmd_OBPCinematicStatus_f(void)
{
    int group, cell, subjects = 0;
    static const char *triggers[4] = {"spec1_script", "spec4_script", "spec3_script", "spec2_script"};
    const qboolean campaignMode = BG_IsCooperativeGametype(g_gametype.integer);
    G_Printf("OBP native actor status: game=%s build=%s %s map=%s mode=%d gameTime=%d entities=%d\n",
        GAMEVERSION, __DATE__, __TIME__, level.rawmapname, g_gametype.integer, level.time, level.num_entities);
    G_Printf("  g_allowNPC=%d effectiveNPCs=%d scriptSkill=%d npcSkill=%d freeze=%d stop_icarus=%d camera=%d\n",
        g_allowNPC.integer, g_allowNPC.integer || campaignMode, G_CampaignScriptSkill(),
        g_spskill.integer, debugNPCFreeze.integer, stop_icarus, in_camera);
    G_Printf("  waitingForPlayer=%d preparingActors=%d checkpointProfile=%d profileSelecting=%d loading=%d\n",
        G_CampaignWaitingForPlayer(), G_CampaignPreparingActors(), G_CampaignCheckpointProfilePending(),
        trap_Cvar_VariableIntegerValue("g_campaignProfileSelecting"), trap_Cvar_VariableIntegerValue("g_campaignLoading"));
    for (group = 0; group < MAX_CAMERA_GROUP_SUBJECTS; ++group)
        if (client_camera.cameraGroup[group] >= 0) ++subjects;
    G_Printf("  cameraPose origin=(%.2f %.2f %.2f) angles=(%.2f %.2f %.2f) authoredFov=%.2f flags=0x%x followCount=%d tag=%s zOffset=%.2f\n",
        camerapos[0], camerapos[1], camerapos[2], cameraang[0], cameraang[1], cameraang[2],
        client_camera.FOV, client_camera.info_state, subjects,
        client_camera.cameraGroupTag[0] ? client_camera.cameraGroupTag : "-", client_camera.cameraGroupZOfs);
    if (subjects) {
        G_Printf("  cameraSubjects slot:generation");
        for (group = 0; group < MAX_CAMERA_GROUP_SUBJECTS; ++group)
            if (client_camera.cameraGroup[group] >= 0)
                G_Printf(" %d:%d", client_camera.cameraGroup[group], client_camera.cameraGroupGeneration[group]);
        G_Printf("\n");
    }
    if (Q_stricmp(level.rawmapname, "t2_rancor")) return;
    G_Printf("Nar Kreeta authored actors (prisoner groups wait for their viewing switches):\n");
    Svcmd_CampaignActorStatus("npc_rancor1", NULL);
    Svcmd_CampaignActorStatus("the_rancor", "spawned_rancor");
    for (group = 0; group < 4; ++group) for (cell = 1; cell <= 4; ++cell) {
        char alias[MAX_QPATH];
        Com_sprintf(alias, sizeof(alias), "jail%d_cell%d_prisoner1", group + 1, cell);
        Svcmd_CampaignActorStatus(alias, triggers[group]);
    }
    G_Printf("Missing definitions are logged at spawn as NPC_ParseParms / Couldn't spawn NPC errors; this inventory does not recreate missing actors.\n");
}

/*
=================
ConsoleCommand

=================
*/
//[AdminSys]
qboolean OBP_AllPlayersHaveClientPlugin(void);
//[/AdminSys]
qboolean	ConsoleCommand( void ) {
	char	cmd[MAX_TOKEN_CHARS];

	trap_Argv( 0, cmd, sizeof( cmd ) );

	if (Q_stricmp(cmd, "obp_cinematicStatus") == 0) {
		Svcmd_OBPCinematicStatus_f();
		return qtrue;
	}

	if ( Q_stricmp (cmd, "entitylist") == 0 ) {
		Svcmd_EntityList_f();
		return qtrue;
	}

	if ( Q_stricmp (cmd, "forceteam") == 0 ) {
		Svcmd_ForceTeam_f();
		return qtrue;
	}

	if (Q_stricmp (cmd, "game_memory") == 0) {
		Svcmd_GameMem_f();
		return qtrue;
	}

	if (Q_stricmp (cmd, "addbot") == 0) {
		Svcmd_AddBot_f();
		return qtrue;
	}

	if (Q_stricmp (cmd, "botlist") == 0) {
		Svcmd_BotList_f();
		return qtrue;
	}

	if (Q_stricmp(cmd, "obp_aistats") == 0) {
		Svcmd_OBPAIStats_f();
		return qtrue;
	}

	if (Q_stricmp(cmd, "obp_entitystats") == 0) {
		Svcmd_OBPEntityStats_f();
		return qtrue;
	}

/*	if (Q_stricmp (cmd, "abort_podium") == 0) {
		Svcmd_AbortPodium_f();
		return qtrue;
	}
*/
	if (Q_stricmp (cmd, "addip") == 0) {
		Svcmd_AddIP_f();
		return qtrue;
	}

	if (Q_stricmp (cmd, "removeip") == 0) {
		Svcmd_RemoveIP_f();
		return qtrue;
	}

	if (Q_stricmp (cmd, "listip") == 0) {
		//[AdminCommands]
		Svcmd_ListIPs_f();
		//trap_SendConsoleCommand( EXEC_NOW, "g_banIPs\n" );
		//[/AdminCommands]
		return qtrue;
	}

	//[AdminSys]
	//added bigsay command to be able to print things to the center of the screen as the server admin.
	if (Q_stricmp (cmd, "centersay") == 0)
	{
		if(OBP_AllPlayersHaveClientPlugin())
		{//just fire off the text without editting it for line breaks.
			trap_SendServerCommand( -1, va("cp \"%s\n\"", ConcatArgs(1) ) );
		}
		else
		{//since someone is running basejka, we need to add line breaks to make up for the 
			//50 chars per line limit of basejka's cp code.
			char temp[1024];  //MAX_STRINGED_SV_STRING
			char output[1024];
			
			//copy the print text.
			Q_strncpyz( temp, ConcatArgs(1), sizeof(temp) );			
			TextWrapCenterPrint(temp, output);

			trap_SendServerCommand( -1, va("cp \"%s\n\"", output ) );
		}
		
		//also duplicate the message in the chat buffer and in the game log. (so the admin can follow admin<->player
		//conversations
		trap_SendServerCommand( -1, va((char *)OBP_ServerFormat("print", "OBP_EVENTS_SERVER_S_20163441BA", "server: %s\n", "print \"server: %s\n\""), ConcatArgs(1) ) );
		G_LogPrintf( "server: %s\n", ConcatArgs(1) );
		return qtrue;
	}
	//[/AdminSys]

	if (g_dedicated.integer) {
		if (Q_stricmp (cmd, "say") == 0) {
			trap_SendServerCommand( -1, va((char *)OBP_ServerFormat("print", "OBP_EVENTS_SERVER_S_20163441BA", "server: %s\n", "print \"server: %s\n\""), ConcatArgs(1) ) );
			return qtrue;
		}
		// everything else will also be printed as a say command
		trap_SendServerCommand( -1, va((char *)OBP_ServerFormat("print", "OBP_EVENTS_SERVER_S_20163441BA", "server: %s\n", "print \"server: %s\n\""), ConcatArgs(0) ) );
		return qtrue;
	}

	return qfalse;
}

