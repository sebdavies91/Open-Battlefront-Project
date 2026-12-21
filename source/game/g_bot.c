// Copyright (C) 1999-2000 Id Software, Inc.
//
// g_bot.c

#include "g_local.h"


static int		g_numBots;
static char		*g_botInfos[MAX_BOTS];


int				g_numArenas;
static char		*g_arenaInfos[MAX_ARENAS];


#define BOT_BEGIN_DELAY_BASE		2000
#define BOT_BEGIN_DELAY_INCREMENT	1500
/*
 * Never begin a large bot batch in one server frame.  ClientConnect/userinfo
 * setup may still be queued by the engine together, but actual ClientBegin
 * calls are serialized so spawn occupancy, AI startup, Ghoul2 attachment and
 * snapshot work cannot avalanche at one spawn point.
 */
#define BOT_BEGIN_STAGGER_MSEC	750

#define BOT_SPAWN_QUEUE_DEPTH	MAX_CLIENTS

typedef struct {
	int		clientNum;
	int		spawnTime;
} botSpawnQueue_t;

//static int			botBeginDelay = 0;  // bk001206 - unused, init
static botSpawnQueue_t	botSpawnQueue[BOT_SPAWN_QUEUE_DEPTH];
static int			botNextBeginTime;
static int			botCheckMinimumPlayersTime;

vmCvar_t bot_minplayers;

extern gentity_t	*podium1;
extern gentity_t	*podium2;
extern gentity_t	*podium3;

float trap_Cvar_VariableValue( const char *var_name ) {
	char buf[128];

	trap_Cvar_VariableStringBuffer(var_name, buf, sizeof(buf));
	return atof(buf);
}


/*
===============
G_ParseInfos
===============
*/
int G_ParseInfos( char *buf, int max, char *infos[] ) {
	char	*token;
	int		count;
	char	key[MAX_TOKEN_CHARS];
	char	info[MAX_INFO_STRING];

	count = 0;

	while ( 1 ) {
		token = COM_Parse( (const char **)(&buf) );
		if ( !token[0] ) {
			break;
		}
		if ( strcmp( token, "{" ) ) {
			Com_Printf( "Missing { in info file\n" );
			break;
		}

		if ( count == max ) {
			Com_Printf( "Max infos exceeded\n" );
			break;
		}

		info[0] = '\0';
		while ( 1 ) {
			token = COM_ParseExt( (const char **)(&buf), qtrue );
			if ( !token[0] ) {
				Com_Printf( "Unexpected end of info file\n" );
				break;
			}
			if ( !strcmp( token, "}" ) ) {
				break;
			}
			Q_strncpyz( key, token, sizeof( key ) );

			token = COM_ParseExt( (const char **)(&buf), qfalse );
			if ( !token[0] ) {
				token = "<NULL>";
			}
			Info_SetValueForKey( info, key, token );
		}
		//NOTE: extra space for arena number
		infos[count] = (char *) G_Alloc(strlen(info) + strlen("\\num\\") + strlen(va("%d", MAX_ARENAS)) + 1);
		if (infos[count]) {
			strcpy(infos[count], info);
			count++;
		}
	}
	return count;
}

/*
===============
G_LoadArenasFromFile
===============
*/
static void G_LoadArenasFromFile(char* filename) {
    int len;
    fileHandle_t f;
    char* buf = (char*)BG_TempAlloc(MAX_ARENAS_TEXT);  // Replaced BG_Alloc with BG_TempAlloc

    if (!buf) {
        trap_Printf(va(S_COLOR_RED "memory allocation failed for arena buffer\n"));
        return;
    }

    len = trap_FS_FOpenFile(filename, &f, FS_READ);
    if (!f) {
        trap_Printf(va(S_COLOR_RED "file not found: %s\n", filename));
        BG_TempFree(MAX_ARENAS_TEXT);  // Replaced memset with BG_TempFree to clear the buffer
        return;
    }

    if (len >= MAX_ARENAS_TEXT) {
        trap_Printf(va(S_COLOR_RED "file too large: %s is %i, max allowed is %i\n", filename, len, MAX_ARENAS_TEXT));
        trap_FS_FCloseFile(f);
        BG_TempFree(MAX_ARENAS_TEXT);  // Zero out the buffer instead of freeing
        return;
    }

    trap_FS_Read(buf, len, f);
    buf[len] = 0;
    trap_FS_FCloseFile(f);

    g_numArenas += G_ParseInfos(buf, MAX_ARENAS - g_numArenas, &g_arenaInfos[g_numArenas]);

    BG_TempFree(MAX_ARENAS_TEXT);  // Zero out the buffer instead of freeing
}




int G_GetMapTypeBits(char *type)
{
    int typeBits = BG_GetArenaTypeBits(type);

    /* Keep the existing multiplayer compatibility rules. Campaign membership
     * comes only from its own arena token and never from another gametype. */
    if (typeBits & (1 << GT_FFA))
        typeBits |= 1 << GT_JEDIMASTER;
    if (typeBits & ((1 << GT_DUEL) | (1 << GT_POWERDUEL)))
        typeBits |= (1 << GT_DUEL) | (1 << GT_POWERDUEL);
    if (typeBits & (1 << GT_CTF))
        typeBits |= 1 << GT_CTY;
    return typeBits;
}

qboolean G_DoesMapSupportGametype(const char *mapname, int gametype)
{
	int			typeBits = 0;
	int			n = 0;
	char		*type = NULL;

	if (!g_arenaInfos[0])
	{
		return qfalse;
	}

	if (!mapname || !mapname[0])
	{
		return qfalse;
	}

	// OBP: A map can be listed in more than one .arena file with different
	// type strings.  Do not stop on the first matching map entry, or a CTF/FFA
	// copy can incorrectly hide the later TEAM copy and make map votes fail.
	for( n = 0; n < g_numArenas; n++ )
	{
		type = Info_ValueForKey( g_arenaInfos[n], "map" );

		if (Q_stricmp(mapname, type) != 0)
		{
			continue;
		}

		type = Info_ValueForKey(g_arenaInfos[n], "type");

		typeBits = G_GetMapTypeBits(type);
		if (typeBits & (1 << gametype))
		{ //the map in question supports the gametype in question, so..
			return qtrue;
		}
	}

	return qfalse;
}

//rww - auto-obtain nextmap. I could've sworn Q3 had something like this, but I guess not.
const char *G_RefreshNextMap(int gametype, qboolean forced)
{
	int			typeBits = 0;
	int			thisLevel = 0;
	int			desiredMap = 0;
	int			n = 0;
	char		*type = NULL;
	char		*mapName = NULL;
	qboolean	loopingUp = qfalse;
	qboolean	bypassGametype = qfalse;
	//[RawMapName]
	//vmCvar_t	mapname;
	//[/RawMapName]

	if (!g_autoMapCycle.integer && !forced)
	{
		return NULL;
	}

	if (!g_arenaInfos[0])
	{
		return NULL;
	}

	/*
	OBP: Normal automatic map cycling is a map rotation, not a gametype
	rotation.  Let it advance to the next arena entry even when that entry is
	listed for another gametype; the nextmap/callvote-nextmap path simply
	executes the prepared map command and should not be trapped in one type.

	Keep forced refreshes gametype-filtered.  Those are used after a successful
	g_gametype vote to find a map that actually supports the newly voted
	gametype.
	*/
	bypassGametype = (g_autoMapCycle.integer && !forced);

	//[RawMapName]
	//trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );
	//[/RawMapName]
	for( n = 0; n < g_numArenas; n++ )
	{
		mapName = Info_ValueForKey( g_arenaInfos[n], "map" );

		//[RawMapName]
		if (Q_stricmp(level.rawmapname, mapName) == 0)
		//if (Q_stricmp(mapname.string, mapName) == 0)
		//[/RawMapName]
		{
			thisLevel = n;
			break;
		}
	}

	desiredMap = thisLevel;

	n = thisLevel+1;
	while (n != thisLevel)
	{
		if (n >= g_numArenas || !g_arenaInfos[n])
		{
			if (loopingUp)
			{ //this shouldn't happen, but if it does we have a null entry break in the arena file
			  //if this is the case just break out of the loop instead of sticking in an infinite loop
				break;
			}
			n = 0;
			loopingUp = qtrue;
			continue;
		}

		mapName = Info_ValueForKey( g_arenaInfos[n], "map" );
		if (!mapName || !mapName[0])
		{
			n++;
			continue;
		}

		/*
		Avoid cycling to another .arena entry for the same BSP when using the
		automatic cross-gametype rotation.  OBP can list a map in multiple
		arena categories, and choosing the duplicate would look like the
		auto-cycle restarted the current map instead of advancing.
		*/
		if (bypassGametype && Q_stricmp(level.rawmapname, mapName) == 0)
		{
			n++;
			continue;
		}

		if (bypassGametype)
		{
			desiredMap = n;
			break;
		}

		type = Info_ValueForKey(g_arenaInfos[n], "type");
		
		typeBits = G_GetMapTypeBits(type);
		if (typeBits & (1 << gametype))
		{
			desiredMap = n;
			break;
		}

		n++;
	}

	if (desiredMap == thisLevel)
	{ //If this is the only level for this game mode or we just can't find a map for this game mode, then nextmap
	  //will always restart.
		trap_Cvar_Set( "nextmap", "map_restart 0");
	}
	else
	{ //otherwise we have a valid nextmap to cycle to, so use it.
		mapName = Info_ValueForKey( g_arenaInfos[desiredMap], "map" );
		trap_Cvar_Set( "nextmap", va("map %s", mapName));
	}

	return Info_ValueForKey( g_arenaInfos[desiredMap], "map" );
}

/*
===============
G_LoadArenas
===============
*/
//[BugFix44]
void G_LoadArenas( void ) {
//static void G_LoadArenas( void ) {
//[//BugFix44]
	int			numdirs;
	char		filename[128];
	char		dirlist[1024];
	char*		dirptr;
	int			i, n;
	int			dirlen;

	g_numArenas = 0;

	// get all arenas from .arena files
	numdirs = trap_FS_GetFileList("scripts", ".arena", dirlist, 1024 );
	dirptr  = dirlist;
	for (i = 0; i < numdirs; i++, dirptr += dirlen+1) {
		dirlen = strlen(dirptr);
		Q_strncpyz( filename, "scripts/", sizeof(filename) );		Q_strcat( filename, sizeof(filename), dirptr);
		G_LoadArenasFromFile(filename);
	}
//	trap_Printf( va( "%i arenas parsed\n", g_numArenas ) );
	
	for( n = 0; n < g_numArenas; n++ ) {
		Info_SetValueForKey( g_arenaInfos[n], "num", va( "%i", n ) );
	}

	G_RefreshNextMap(g_gametype.integer, qfalse);
}


/*
===============
G_GetArenaInfoByNumber
===============
*/
const char *G_GetArenaInfoByMap( const char *map ) {
	int			n;

	for( n = 0; n < g_numArenas; n++ ) {
		if( Q_stricmp( Info_ValueForKey( g_arenaInfos[n], "map" ), map ) == 0 ) {
			return g_arenaInfos[n];
		}
	}

	return NULL;
}

#if 0
/*
=================
PlayerIntroSound
=================
*/
static void PlayerIntroSound( const char *modelAndSkin ) {
	char	model[MAX_QPATH];
	char	*skin;

	Q_strncpyz( model, modelAndSkin, sizeof(model) );
	skin = Q_strrchr( model, '/' );
	if ( skin ) {
		*skin++ = '\0';
	}
	else {
		skin = model;
	}

	if( Q_stricmp( skin, "default" ) == 0 ) {
		skin = model;
	}

	trap_SendConsoleCommand( EXEC_APPEND, va( "play sound/player/announce/%s.wav\n", skin ) );
}
#endif
//[RandomBotNames]
static const char *firstNames[] = {
	"Evil",
	"Dark",
	"Redneck",
	"Braindead",
	"Killer",
	"Last",
	"First",
	"John",
	"Light",
	"Fast",
	"Slow",
	"Nooby",
	"Professor",
	"Master",
	"Looser",
	"Owned",
	"Red",
	"Shadow",
	"Sneaky",
	"Broken",
	"Lost",
	"Hidden",
	"Silent",
	"The",
	"Da",
	"Your",
	"Laggy",
	"JKA",
	"Angry",
	"Confused",
	"Lucky",
	"Bad",
	"Charlie",
	"Hungry",
	"Living",
	"Dead",
	"Johnny",
	"Defiant",
	"Green",
	"Lazy",
	"Mr",
	"Miss",
	"Mrs",
	"Young",
	"Old",
	"New",
	"Ancient",
	"Falling",
	"Fallen",
	"Darkened",
	"Idiot",
	"Moron",
	"Stupid",
	"Running",
	"Hiding",
	"Rising",
	"Jumping",
	"Retreating",
	"Commander",
	"Funny",
	"Faster",
	"Slower",
	"Grand",
	"Shallow",
	"Hollow",
	"Under",
	"Lesser",
	"Micro",
	"Macro",
	"Jack",
	"Dickie",
	"Dancing",
	"Lasting",
	"Fastest",
	"Slowest",
	"Needy",
	"Sniping",
	"Medic",
	"Hero",
	"Our",
	"My",
	"Holy",
	"The",
	"The",
	"The",
	"The",
	"Da",
	"Da",
	"Da",
	"Da",
	"Big",
	"Small",
	"Mad",
	"Crazy",
	"Jedi",
	"Jedi",
	"Jedi",
	"Jedi",
	"Sith",
	"Sith",
	"Sith",
	"Sith",
	"Sith",
	"Smiling",
	"Black"
}; // 105

static const char *lastNames[] = {
	"One",
	"Avenger",
	"Destroyer",
	"Apprentice",
	"Sniper",
	"Killer",
	"Protector",
	"Assassin",
	"Defender",
	"Attacker",
	"Master",
	"Knight",
	"1",
	"Lagalot",
	"Spacefiller",
	"Player",
	"69",
	"101",
	"Hunter",
	"Jack",
	"Lamer",
	"Death",
	"Hidden",
	"Runner",
	"Skywalker",
	"Soul",
	"Hacker",
	"Hack",
	"Noob",
	"Missfire",
	"Gunfire",
	"Gunslinger",
	"Stabber",
	"Backstab",
	"Swiftkick",
	"Swift",
	"Slasher",
	"007",
	"Leadridden",
	"Leadrush",
	"Killer",
	"Jr",
	"Virus",
	"Trojan",
	"Guardmaster",
	"Attacker",
	"Battlemaster",
	"Kitty",
	"Wolf",
	"Fox",
	"Idiot",
	"Jack",
	"John",
	"Joe",
	"Mac",
	"Frontrunner",
	"Man",
	"Woman",
	"Dog",
	"Hog",
	"Fist",
	"Core",
	"Jackson",
	"Voss",
	"Vlad",
	"Voodoo",
	"Lost",
	"Doom",
	"Death",
	"Demise",
	"Maul",
	"Vader",
	"Skywalker",
	"Solo",
	"Lando",
	"Falcon",
	"Raven",
	"Hawk",
	"Skull",
	"Sith",
	"Jedi",
	"Carnage",
	"Rumble",
	"Botman"
}; // 84

char *PickName ( void )
{// Choose a random name by combining!
	int choice1 = rand()%105;
	int choice2 = rand()%84;
	int color1 = rand()%7;
	int color2 = rand()%7;

	return va("^%i%s^%i%s", color1, firstNames[choice1], color2, lastNames[choice2]);
}
//[/RandomBotNames]

/*
===============
G_AddRandomBot
===============
*/
//RACC - Randomly add a bot to team.  -1 = any team.
void G_AddRandomBot( int team ) {
	int		i, n, num;
	float	skill;
	//[RandomBotNames]
	char	*value, netname[36], *teamstr, fullname[36];
	//char	*value, netname[36], *teamstr;
	//[/RandomBotNames]
	gclient_t	*cl;

	num = 0;
	for ( n = 0; n < g_numBots ; n++ ) {
		value = Info_ValueForKey( g_botInfos[n], "name" );
		//
		for ( i=0 ; i< g_maxclients.integer ; i++ ) {
			cl = level.clients + i;
			if ( cl->pers.connected != CON_CONNECTED ) {
				continue;
			}
			//[ClientNumFix]
			if ( !(g_entities[i].r.svFlags & SVF_BOT) ) {
			//if ( !(g_entities[cl->ps.clientNum].r.svFlags & SVF_BOT) ) {
			//[/ClientNumFix]
				continue;
			}
			if (g_gametype.integer == GT_SIEGE)
			{
				if ( team >= 0 && cl->sess.siegeDesiredTeam != team ) {
					continue;
				}
			}
			else
			{
				if ( team >= 0 && cl->sess.sessionTeam != team ) {
					continue;
				}
			}
			if ( !Q_stricmp( value, cl->pers.netname ) ) {
				break;
			}
		}
		if (i >= g_maxclients.integer) {
			num++;
		}
	}
	num = random() * num;
	for ( n = 0; n < g_numBots ; n++ ) {
		value = Info_ValueForKey( g_botInfos[n], "name" );
		//
		for ( i=0 ; i< g_maxclients.integer ; i++ ) {
			cl = level.clients + i;
			if ( cl->pers.connected != CON_CONNECTED ) {
				continue;
			}
			//[ClientNumFix]
			if ( !(g_entities[i].r.svFlags & SVF_BOT) ) {
			//if ( !(g_entities[cl->ps.clientNum].r.svFlags & SVF_BOT) ) {
			//[/ClientNumFix]
				continue;
			}
			if (g_gametype.integer == GT_SIEGE)
			{
				if ( team >= 0 && cl->sess.siegeDesiredTeam != team ) {
					continue;
				}
			}
			else
			{
				if ( team >= 0 && cl->sess.sessionTeam != team ) {
					continue;
				}
			}
			if ( !Q_stricmp( value, cl->pers.netname ) ) {
				break;
			}
		}
		if (i >= g_maxclients.integer) {
			num--;
			if (num <= 0) {
				skill = trap_Cvar_VariableValue( "g_spSkill" );
				if (team == TEAM_RED) teamstr = "red";
				else if (team == TEAM_BLUE) teamstr = "blue";
				else teamstr = "";
				strncpy(netname, value, sizeof(netname)-1);
				//[RandomBotNames]
				strncpy(fullname, PickName(), sizeof(fullname)-1);
				//[/RandomBotNames]
				netname[sizeof(netname)-1] = '\0';
				Q_CleanStr(netname);
				//[RandomBotNames]
				//trap_SendConsoleCommand( EXEC_INSERT, va("addbot \"%s\" %f %s %i\n", netname, skill, teamstr, 0) );
				//[TABBots]
				//make random bots be TABBots.
				trap_SendConsoleCommand( EXEC_INSERT, va("addbot \"%s\" %f \"%s\" %i \"%s\" %i\n", netname, skill, teamstr, 0, fullname, BOT_DEFAULT) );
				//[/TABBots]
				//[RandomBotNames]
				return;
			}
		}
	}
} 

/*
===============
G_RemoveRandomBot
===============
*/
//RACC - Randomly remove a bot from team.  -1 = any team.
int G_RemoveRandomBot( int team ) {
	int i;
	char netname[36];
	gclient_t	*cl;

	for ( i=0 ; i< g_maxclients.integer ; i++ ) {
		cl = level.clients + i;
		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}
		//[ClientNumFix]
		if ( !(g_entities[i].r.svFlags & SVF_BOT) ) {
		//if ( !(g_entities[cl->ps.clientNum].r.svFlags & SVF_BOT) ) {
		//[/ClientNumFix]
			continue;
		}
		//[BugFix9]
		if ( cl->sess.sessionTeam == TEAM_SPECTATOR 
			&& cl->sess.spectatorState == SPECTATOR_FOLLOW )
		{//this entity is actually following another entity so the ps data is for a
			//different entity.  Bots never spectate like this so, skip this player.
			continue;
		}
		//[/BugFix9]

		if (g_gametype.integer == GT_SIEGE)
		{
			if ( team >= 0 && cl->sess.siegeDesiredTeam != team ) {
				continue;
			}
		}
		else
		{
			if ( team >= 0 && cl->sess.sessionTeam != team ) {
				continue;
			}
		}
		Q_strncpyz( netname, cl->pers.netname, sizeof(netname) );		Q_CleanStr(netname);
		//[test]
		//hmmm, this method seems to be breaking stuff.  doublechecking.
		//bots that left disconnect instead of being kicked.  I think it's scaring
		//players
		//trap_DropClient( cl->ps.clientNum, va(S_COLOR_WHITE "%s\n", G_GetStringEdString("MP_SVGAME", "DISCONNECTED")) );
		//[/test]
		trap_SendConsoleCommand( EXEC_INSERT, va("kick \"%s\"\n", netname) );
		return qtrue;
	}
	return qfalse;
}

/*
===============
G_CountHumanPlayers
===============
*/
//RACC - checks for the number of human players on a given team. team = -1 for all teams.
//[AdminSys]
int G_CountHumanPlayers( int ignoreClientNum, int team ) {
//int G_CountHumanPlayers( int team ) {
//[/AdminSys]
	int i, num;
	gclient_t	*cl;

	num = 0;
	for ( i=0 ; i< g_maxclients.integer ; i++ ) {
		cl = level.clients + i;
		//[AdminSys]
		if ( i == ignoreClientNum ) {
			continue;
		}
		//[/AdminSys]

		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}
		//[BugFix17]
		//can't use cl->ps.clientNum since the ps.clientNum might be for the clientNum of the player that this client is specing.
		if ( g_entities[i].r.svFlags & SVF_BOT ) {
		//if ( g_entities[cl->ps.clientNum].r.svFlags & SVF_BOT ) {
		//[/BugFix17]
			continue;
		}
		if ( team >= 0 && cl->sess.sessionTeam != team ) {
			continue;
		}

		//[BotTweaks]
		//don't count as a human player (for the bot_minplayers stuff) until
		//the player isn't a specator.
		if(g_gametype.integer != GT_DUEL && g_gametype.integer != GT_POWERDUEL 
			//human players in the game are specators while not in the duel.  Don't 
			//use this rule for those gametypes.
			&& cl->sess.sessionTeam == TEAM_SPECTATOR)
		{
			continue;
		}
		//[/BotTweaks]

		num++;
	}
	return num;
}

/*
===============
G_CountBotPlayers
===============
*/
//RACC - checks for the number of human players on a given team. team = -1 for all teams.
int G_CountBotPlayers( int team ) {
	int i, n, num;
	gclient_t	*cl;

	num = 0;
	for ( i=0 ; i< g_maxclients.integer ; i++ ) {
		cl = level.clients + i;
		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}

		//[BugFix17]
		//can't use cl->ps.clientNum since the ps.clientNum might be for the clientNum of the player that this client is specing.
		if ( !(g_entities[i].r.svFlags & SVF_BOT) ) {
		//if ( !(g_entities[cl->ps.clientNum].r.svFlags & SVF_BOT) ) {
			continue;
		}
		//[/BugFix17]

		if (g_gametype.integer == GT_SIEGE)
		{
			if ( team >= 0 && cl->sess.siegeDesiredTeam != team ) {
				continue;
			}
		}
		else
		{
			if ( team >= 0 && cl->sess.sessionTeam != team ) {
				continue;
			}
		}
		num++;
	}
	/* A queued bot already owns a client slot and must count toward population
	   even before its delayed ClientBegin time.  Ignoring future queue entries
	   makes bot_minplayers add duplicates while a large staggered batch is still
	   joining. */
	for( n = 0; n < BOT_SPAWN_QUEUE_DEPTH; n++ ) {
		int queuedClient;
		if( !botSpawnQueue[n].spawnTime ) {
			continue;
		}
		queuedClient = botSpawnQueue[n].clientNum;
		if ( queuedClient < 0 || queuedClient >= level.maxclients ) {
			continue;
		}
		cl = &level.clients[queuedClient];
		if ( g_gametype.integer == GT_SIEGE ) {
			if ( team >= 0 && cl->sess.siegeDesiredTeam != team ) {
				continue;
			}
		}
		else if ( team >= 0 && cl->sess.sessionTeam != team ) {
			continue;
		}
		num++;
	}
	return num;
}

/*
===============
G_CheckMinimumPlayers
===============
*/
//[BotTweaks]
extern	vmCvar_t	g_allowBotLimit;
extern	vmCvar_t	g_minHumans;
extern	vmCvar_t	g_maxBots;
extern int OBP_PointSpread(void);
//[/BotTweaks]
//RACC - Adds/removes bots to maintain the minimum player limit.
void G_CheckMinimumPlayers( void ) {
	int minplayers;
	int humanplayers, botplayers;
	//[BotTweaks]
	int humanplayers2, botplayers2;
	//[/BotTweaks]

	if (g_gametype.integer == GT_SINGLEPLAYER) return;

	//[TABBot]
	//We want the minimum players system to work in siege.
	/*
	if (g_gametype.integer == GT_SIEGE)
	{
		return;
	}
	*/
	//[/TABBot]

	//[NewGameTypes][EnhancedImpliment]
	/*
	if (g_gametype.integer == GT_RPG)// MJN - Not implementing this for RPG
	{
		return;
	}
	*/
	//[/NewGameTypes]

	//[TABBots]
	if(level.time - level.startTime < 10000)
	{//don't spawn in new bots for 10 seconds.  Otherwise we're going to be adding/removing
		//bots before the original ones spawn in.
		return;
	}
	//[/TABBots]

	if (level.intermissiontime) return;
	//only check once each 10 seconds
	if (botCheckMinimumPlayersTime > level.time - 10000) {
		return;
	}
	botCheckMinimumPlayersTime = level.time;
	if (trap_Cvar_VariableIntegerValue("g_obpArmyRosterLock")) return;
	trap_Cvar_Update(&bot_minplayers);
	minplayers = bot_minplayers.integer;

	//[BotTweaks]	
	//MJN - All that new fancy bot auto limiting code. :)
	if(g_allowBotLimit.integer == 0)
	{
		if (minplayers <= 0) 
			return;
	}

	if(g_allowBotLimit.integer == 1)
	{
		if ( g_minHumans.integer < 0 )
		{//clamp g_minHumans to positive values.
			g_minHumans.integer = 0;
		}
			
		if(g_maxBots.integer <= 0) 
		{//just don't do anything if g_maxBots is zero or negative.
			return;
		}
	}
	
	if(g_allowBotLimit.integer == 1)
	{//use the new bot code that Chosen One did for us.
		// Teams each get Max Bots specified
		if (BG_IsTeamGametype(g_gametype.integer)) 
		{//team gametypes
			// MJN - Make sure numbers don't exceed maxclients
			if (minplayers >= g_maxclients.integer / 2) 
			{
				minplayers = (g_maxclients.integer / 2) -1;
			}
			if (g_maxBots.integer >= g_maxclients.integer / 2) 
			{
				g_maxBots.integer = (g_maxclients.integer / 2) -1;
			}
			if (g_minHumans.integer >= g_maxclients.integer / 2) 
			{
				g_minHumans.integer = (g_maxclients.integer / 2) -1;
			}

			//Handle Red Team Count

			//[AdminSys]
			humanplayers = G_CountHumanPlayers( -1, TEAM_RED );
			//humanplayers = G_CountHumanPlayers( TEAM_RED );
			//[/AdminSys]
			botplayers = G_CountBotPlayers(	TEAM_RED );

			if(botplayers < g_maxBots.integer && humanplayers < g_minHumans.integer )
			{
				G_AddRandomBot( TEAM_RED );
			}
			else if (humanplayers + botplayers > g_maxBots.integer 
						&& humanplayers >= g_minHumans.integer ) 
			{
				G_RemoveRandomBot( TEAM_RED );
			} 

			//Handle Blue Team Count
			//[AdminSys]
			humanplayers2 = G_CountHumanPlayers( -1, TEAM_BLUE );
			//humanplayers2 = G_CountHumanPlayers( TEAM_BLUE );
			//[/AdminSys]
			botplayers2 = G_CountBotPlayers( TEAM_BLUE );

			// MJN - Max Bots/Min Humans added here	
			if(botplayers2 < g_maxBots.integer && humanplayers2 < g_minHumans.integer)
			{
				G_AddRandomBot( TEAM_BLUE );
			}
			else if (humanplayers2 + botplayers2 > g_maxBots.integer 
						&& humanplayers2 >= g_minHumans.integer) 
			{
				G_RemoveRandomBot( TEAM_BLUE );
			} 
		}
		else if (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL) 
		{//duel gametypes
			// MJN - Make sure numbers don't exceed maxclients
			if (minplayers >= g_maxclients.integer) 
			{
				minplayers = g_maxclients.integer-1;
			}
			if (g_maxBots.integer >= g_maxclients.integer) 
			{
				g_maxBots.integer = g_maxclients.integer-1;
			}
			if (g_minHumans.integer >= g_maxclients.integer) 
			{
				g_minHumans.integer = g_maxclients.integer-1;
			}

			//[AdminSys]
			humanplayers = G_CountHumanPlayers( -1, -1 );
			//humanplayers = G_CountHumanPlayers( -1 );
			//[/AdminSys]
			botplayers = G_CountBotPlayers( -1 );

			if(botplayers < g_maxBots.integer && humanplayers < g_minHumans.integer)
			{
				G_AddRandomBot( TEAM_FREE );
			}
			else if (humanplayers + botplayers > g_maxBots.integer 
						&& humanplayers >= g_minHumans.integer) 
			{
				// try to remove spectators first
				if (!G_RemoveRandomBot( TEAM_SPECTATOR )) 
				{
					// just remove the bot that is playing
					G_RemoveRandomBot( -1 );
				}
			} 
		}
		else if (g_gametype.integer == GT_FFA) 
		{//ffa gametype
			// MJN - Make sure numbers don't exceed maxclients
			if (minplayers >= g_maxclients.integer) 
			{
				minplayers = g_maxclients.integer-1;
			}
			if (g_maxBots.integer >= g_maxclients.integer) 
			{
				g_maxBots.integer = g_maxclients.integer-1;
			}
			if (g_minHumans.integer >= g_maxclients.integer) 
			{
				g_minHumans.integer = g_maxclients.integer-1;
			}

			//[AdminSys]
			humanplayers = G_CountHumanPlayers( -1, TEAM_FREE );
			//humanplayers = G_CountHumanPlayers( TEAM_FREE );
			//[/AdminSys]
			botplayers = G_CountBotPlayers( TEAM_FREE );

			if(botplayers < g_maxBots.integer && humanplayers < g_minHumans.integer)
			{
				G_AddRandomBot( TEAM_FREE );
			}
			else if (humanplayers + botplayers > g_maxBots.integer 
						&& humanplayers >= g_minHumans.integer) 
			{
				G_RemoveRandomBot( TEAM_FREE );
			} 
		}
		else if (g_gametype.integer == GT_HOLOCRON || g_gametype.integer == GT_JEDIMASTER) 
		{//special ffa gametypes
			// MJN - Make sure numbers don't exceed maxclients
			if (minplayers >= g_maxclients.integer) 
			{
				minplayers = g_maxclients.integer-1;
			}

			if (g_maxBots.integer >= g_maxclients.integer) 
			{
				g_maxBots.integer = g_maxclients.integer-1;
			}
			if (g_minHumans.integer >= g_maxclients.integer) 
			{
				g_minHumans.integer = g_maxclients.integer-1;
			}

			//[AdminSys]
			humanplayers = G_CountHumanPlayers( -1, TEAM_FREE );
			//humanplayers = G_CountHumanPlayers( TEAM_FREE );
			//[/AdminSys]
			botplayers = G_CountBotPlayers( TEAM_FREE );
			
			if(botplayers < g_maxBots.integer && humanplayers < g_minHumans.integer)
			{
				G_AddRandomBot( TEAM_FREE );
			}else if (humanplayers + botplayers > g_maxBots.integer 
						&& humanplayers >= g_minHumans.integer) 
			{
				G_RemoveRandomBot( TEAM_FREE );
			} 
		}
	}
	else
	{//use the basejka system for redundency's sake.
		if (minplayers <= 0) return;

		if (minplayers > g_maxclients.integer)
		{
			minplayers = g_maxclients.integer;
		}

		//[AdminSys]
		humanplayers = G_CountHumanPlayers( -1, -1 );
		//humanplayers = G_CountHumanPlayers( -1 );
		//[/AdminSys]
		botplayers = G_CountBotPlayers(	-1 );

		if ((humanplayers+botplayers) < minplayers)
		{
			G_AddRandomBot(-1);
		}
		else if ((humanplayers+botplayers) > minplayers && botplayers)
		{
			// try to remove spectators first
			if (!G_RemoveRandomBot(TEAM_SPECTATOR))
			{
				//[AdminSys]
				if(!BG_IsTeamGametype(g_gametype.integer))
				{//no teams, just remove a bot.
					G_RemoveRandomBot(-1);
				}
				else if( g_teamForceBalance.integer > 1 )
				{//team game, determine which team to pull from.
					int botRemoveTeam = -1;
					int	counts[TEAM_NUM_TEAMS];

					counts[TEAM_BLUE] = TeamCount( -1, TEAM_BLUE );
					counts[TEAM_RED] = TeamCount( -1, TEAM_RED );

					//always remove bot from the team with the most players on it.
					//that should always balance the teams properly, except for human/bot
					//balancing.
					if(counts[TEAM_RED] > counts[TEAM_BLUE])
					{//red team has too many players
						botRemoveTeam = TEAM_RED;
					}
					else if(counts[TEAM_BLUE] > counts[TEAM_RED])
					{//blue team has too many players
						botRemoveTeam = TEAM_BLUE;
					}

					if(botRemoveTeam == -1 || !G_RemoveRandomBot(botRemoveTeam))
					{//didn't have a specific team to remove from or we couldn't remove from the team
						//we wanted.
						G_RemoveRandomBot(-1);
					}
				}

				// just remove the bot that is playing
				//G_RemoveRandomBot(-1);
				//[/AdminSys]
			}
		}
	}

	/* basejka code
	if (minplayers <= 0) return;

	if (minplayers > g_maxclients.integer)
	{
		minplayers = g_maxclients.integer;
	}

	humanplayers = G_CountHumanPlayers( -1 );
	botplayers = G_CountBotPlayers(	-1 );

	if ((humanplayers+botplayers) < minplayers)
	{
		G_AddRandomBot(-1);
	}
	else if ((humanplayers+botplayers) > minplayers && botplayers)
	{
		// try to remove spectators first
		if (!G_RemoveRandomBot(TEAM_SPECTATOR))
		{
			// just remove the bot that is playing
			G_RemoveRandomBot(-1);
		}
	}
	*/
	//[/BotTweaks]

	/*
	if (g_gametype.integer >= GT_TEAM) {
		int humanplayers2, botplayers2;
		if (minplayers >= g_maxclients.integer / 2) {
			minplayers = (g_maxclients.integer / 2) -1;
		}

		humanplayers = G_CountHumanPlayers( TEAM_RED );
		botplayers = G_CountBotPlayers(	TEAM_RED );
		humanplayers2 = G_CountHumanPlayers( TEAM_BLUE );
		botplayers2 = G_CountBotPlayers( TEAM_BLUE );
		//
		if ((humanplayers+botplayers+humanplayers2+botplayers) < minplayers)
		{
			if ((humanplayers+botplayers) < (humanplayers2+botplayers2))
			{
				G_AddRandomBot( TEAM_RED );
			}
			else
			{
				G_AddRandomBot( TEAM_BLUE );
			}
		}
		else if ((humanplayers+botplayers+humanplayers2+botplayers) > minplayers && botplayers)
		{
			if ((humanplayers+botplayers) < (humanplayers2+botplayers2))
			{
				G_RemoveRandomBot( TEAM_BLUE );
			}
			else
			{
				G_RemoveRandomBot( TEAM_RED );
			}
		}
	}
	else if (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL) {
		if (minplayers >= g_maxclients.integer) {
			minplayers = g_maxclients.integer-1;
		}
		humanplayers = G_CountHumanPlayers( -1 );
		botplayers = G_CountBotPlayers( -1 );
		//
		if (humanplayers + botplayers < minplayers) {
			G_AddRandomBot( TEAM_FREE );
		} else if (humanplayers + botplayers > minplayers && botplayers) {
			// try to remove spectators first
			if (!G_RemoveRandomBot( TEAM_SPECTATOR )) {
				// just remove the bot that is playing
				G_RemoveRandomBot( -1 );
			}
		}
	}
	else if (g_gametype.integer == GT_FFA) {
		if (minplayers >= g_maxclients.integer) {
			minplayers = g_maxclients.integer-1;
		}
		humanplayers = G_CountHumanPlayers( TEAM_FREE );
		botplayers = G_CountBotPlayers( TEAM_FREE );
		//
		if (humanplayers + botplayers < minplayers) {
			G_AddRandomBot( TEAM_FREE );
		} else if (humanplayers + botplayers > minplayers && botplayers) {
			G_RemoveRandomBot( TEAM_FREE );
		}
	}
	else if (g_gametype.integer == GT_HOLOCRON || g_gametype.integer == GT_JEDIMASTER) {
		if (minplayers >= g_maxclients.integer) {
			minplayers = g_maxclients.integer-1;
		}
		humanplayers = G_CountHumanPlayers( TEAM_FREE );
		botplayers = G_CountBotPlayers( TEAM_FREE );
		//
		if (humanplayers + botplayers < minplayers) {
			G_AddRandomBot( TEAM_FREE );
		} else if (humanplayers + botplayers > minplayers && botplayers) {
			G_RemoveRandomBot( TEAM_FREE );
		}
	}
	*/
}

/*
===============
G_CheckBotSpawn
===============
*/
//RACC - Checks and does all the bot spawning stuff needed for this frame.
void G_CheckBotSpawn( void ) {
	int n;
	int best = -1;
	int bestTime = 0x7fffffff;

	if (g_gametype.integer == GT_SINGLEPLAYER) {
		memset(botSpawnQueue, 0, sizeof(botSpawnQueue));
		return;
	}

	G_CheckMinimumPlayers();

	if ( level.intermissiontime || botNextBeginTime > level.time ) {
		return;
	}

	/* Spawn at most one queued bot per interval.  This is deliberately based on
	   actual ClientBegin time, not only the requested addbot delay: after a long
	   frame/hitch several queue entries can be overdue simultaneously, and the
	   old loop would begin every overdue bot in that single frame. */
	for( n = 0; n < BOT_SPAWN_QUEUE_DEPTH; n++ ) {
		if( !botSpawnQueue[n].spawnTime || botSpawnQueue[n].spawnTime > level.time ) {
			continue;
		}
		if ( botSpawnQueue[n].spawnTime < bestTime ) {
			bestTime = botSpawnQueue[n].spawnTime;
			best = n;
		}
	}

	if ( best >= 0 ) {
		const int clientNum = botSpawnQueue[best].clientNum;
		botSpawnQueue[best].spawnTime = 0;
		botSpawnQueue[best].clientNum = -1;
		ClientBegin( clientNum, qfalse );
		botNextBeginTime = level.time + BOT_BEGIN_STAGGER_MSEC;
	}
}


/*
===============
G_QueueBotBegin
===============
*/
void G_QueueBotBegin( int clientNum, int delay ) {
	int n;

	if (g_gametype.integer == GT_SINGLEPLAYER) return;

	if ( delay < 0 ) {
		delay = 0;
	}

	/* A map-load reconnect and an addbot command must never queue the same
	   client twice.  This also makes the map-transition interception idempotent. */
	for( n = 0; n < BOT_SPAWN_QUEUE_DEPTH; n++ ) {
		if ( botSpawnQueue[n].spawnTime && botSpawnQueue[n].clientNum == clientNum ) {
			return;
		}
	}

	for( n = 0; n < BOT_SPAWN_QUEUE_DEPTH; n++ ) {
		if( !botSpawnQueue[n].spawnTime ) {
			/* level.time can legitimately be zero at map start; use +1 so zero
			   remains the queue's unambiguously-empty sentinel. */
			botSpawnQueue[n].spawnTime = level.time + delay;
			if ( botSpawnQueue[n].spawnTime <= 0 ) {
				botSpawnQueue[n].spawnTime = 1;
			}
			botSpawnQueue[n].clientNum = clientNum;
			return;
		}
	}

	/* With queue depth == MAX_CLIENTS this should be impossible after the map
	   reset below.  Do not defeat the safety mechanism by beginning the bot
	   immediately; release the client cleanly instead. */
	G_Printf( S_COLOR_RED "Bot spawn queue overflow for client %i\n", clientNum );
	trap_DropClient( clientNum, "Bot spawn queue overflow" );
}


/*
===============
G_RemoveQueuedBotBegin

Called on client disconnect to make sure the delayed spawn
doesn't happen on a freed index
===============
*/
void G_RemoveQueuedBotBegin( int clientNum ) {
	int		n;

	for( n = 0; n < BOT_SPAWN_QUEUE_DEPTH; n++ ) {
		if( botSpawnQueue[n].spawnTime && botSpawnQueue[n].clientNum == clientNum ) {
			botSpawnQueue[n].spawnTime = 0;
			botSpawnQueue[n].clientNum = -1;
		}
	}
}


/*
===============
G_BotConnect
===============
*/
qboolean G_BotConnect( int clientNum, qboolean restart ) {
	bot_settings_t	settings;
	char			userinfo[MAX_INFO_STRING];

	if (g_gametype.integer == GT_SINGLEPLAYER) return qfalse;

	trap_GetUserinfo( clientNum, userinfo, sizeof(userinfo) );

	Q_strncpyz( settings.personalityfile, Info_ValueForKey( userinfo, "personality" ), sizeof(settings.personalityfile) );
	settings.skill = atof( Info_ValueForKey( userinfo, "skill" ) );
	Q_strncpyz( settings.team, Info_ValueForKey( userinfo, "team" ), sizeof(settings.team) );
	//[TABBot]
	settings.botType = atoi( Info_ValueForKey( userinfo, "bottype" ) );
	//[/TABBot]

	if (!BotAISetupClient( clientNum, &settings, restart )) {
		trap_DropClient( clientNum, "BotAISetupClient failed" );
		return qfalse;
	}

	return qtrue;
}


/*
===============
G_AddBot
===============
*/
//[TABBot]
//added bot type varible
static void G_AddBot( const char *name, float skill, const char *team, int delay, char *altname, int bottype) {
//static void G_AddBot( const char *name, float skill, const char *team, int delay, char *altname) {
//[/TABBot]
	int				clientNum;
	char			*botinfo;
	gentity_t		*bot;
	char			*key;
	char			*s;
	char			*botname;
	char			*model;
	char			*denied;
//	char			*headmodel;
	char			userinfo[MAX_INFO_STRING];
	int				preTeam = 0;
	//[DuelGuns][EnhancedImpliment]
	/*
	char			*firearm; // ** change gun model	
	qboolean		bot_dualguns = qfalse;
	int				gunoption=0;
	*/
	//[/DuelGuns][EnhancedImpliment]

	if (g_gametype.integer == GT_SINGLEPLAYER) return;

	// get the botinfo from bots.txt
	botinfo = G_GetBotInfoByName( name );
	if ( !botinfo ) {
		G_Printf( S_COLOR_RED "Error: Bot '%s' not defined\n", name );
		return;
	}

	// create the bot's userinfo
	userinfo[0] = '\0';

	botname = Info_ValueForKey( botinfo, "funname" );
	if( !botname[0] ) {
		botname = Info_ValueForKey( botinfo, "name" );
	}
	// check for an alternative name
	if (altname && altname[0]) {
		botname = altname;
	}
	Info_SetValueForKey( userinfo, "name", botname );
	Info_SetValueForKey( userinfo, "rate", "25000" );
	Info_SetValueForKey( userinfo, "snaps", "20" );
	Info_SetValueForKey( userinfo, "skill", va("%1.2f", skill) );

	if ( skill >= 1 && skill < 2 ) {
		Info_SetValueForKey( userinfo, "handicap", "50" );
	}
	else if ( skill >= 2 && skill < 3 ) {
		Info_SetValueForKey( userinfo, "handicap", "70" );
	}
	else if ( skill >= 3 && skill < 4 ) {
		Info_SetValueForKey( userinfo, "handicap", "90" );
	}
	else
	{
		Info_SetValueForKey( userinfo, "handicap", "100" );
	}
  
													 
	key = "model";
	model = Info_ValueForKey( botinfo, key );
				 
	if ( !*model )	model = DEFAULT_MODEL"/default";
  
	Info_SetValueForKey( userinfo, key, model );

	key = "sex";
											  
					 
					
  
												 
						
												 
  
				
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = Info_ValueForKey( botinfo, "gender" );
	if ( !*s )	s = "male";
  
	Info_SetValueForKey( userinfo, key, s );

	key = "color1";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = "4";
		  
  
	Info_SetValueForKey( userinfo, key, s );

	key = "color2";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = "4";
		  
  
	Info_SetValueForKey( userinfo, key, s );

	key = "saber1";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = DEFAULT_SABER;
				 
  
	Info_SetValueForKey( userinfo, key, s );

	key = "saber2";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = "none";
	Info_SetValueForKey( userinfo, key, s );

	key = "forcepowers";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = DEFAULT_FORCEPOWERS;
	Info_SetValueForKey( userinfo, key, s );

	key = "cg_predictItems";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = "1";
	Info_SetValueForKey( userinfo, key, s );

	key = "char_color_red";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = "255";
	Info_SetValueForKey( userinfo, key, s );

	key = "char_color_green";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = "255";
			 
  
	Info_SetValueForKey( userinfo, key, s );

	key = "char_color_blue";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = "255";
  
																		 
  
	 
  
	Info_SetValueForKey( userinfo, key, s );
  

								
   
							 
	
	key = "teamtask";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = "0";
	Info_SetValueForKey( userinfo, key, s );
					   
   
				 
						
	

	key = "personality";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s )	s = "botfiles/default.jkb";
  
													  
  
	 
  
	Info_SetValueForKey( userinfo, key, s );

	//[RGBSabers]
	key = "rgb_saber1";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s ) {
		s = "255,0,0";
	}
	Info_SetValueForKey( userinfo, key, s );

	key = "rgb_saber2";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s ) {
		s = "0,255,255";
	}
	Info_SetValueForKey( userinfo, key, s );

	key = "rgb_script1";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s ) {
		s = "none";
	}
	Info_SetValueForKey( userinfo, key, s );

	key = "rgb_script2";
	s = Info_ValueForKey( botinfo, key );
	if ( !*s ) {
		s = "none";
	}
	Info_SetValueForKey( userinfo, key, s );
	//[/RGBSabers]

	//[ClientPlugInDetect]
	//set it so that the bots are assumed to have the OBP client plugin
	//this should be CURRENT_OPENBATTLEFRONTPROJECT_CLIENTVERSION
	Info_SetValueForKey( userinfo, "obp_clientplugin", CURRENT_OPENBATTLEFRONTPROJECT_CLIENTVERSION );
	//[/ClientPlugInDetect]

	// have the server allocate a client slot
	clientNum = trap_BotAllocateClient();
	if ( clientNum == -1 ) {
//		G_Printf( S_COLOR_RED "Unable to add bot.  All player slots are in use.\n" );
//		G_Printf( S_COLOR_RED "Start server with more 'open' slots.\n" );
		trap_SendServerCommand( -1, va("print \"%s\n\"", G_GetStringEdString("MP_SVGAME", "UNABLE_TO_ADD_BOT")));
		return;
	}
	
	
// Preserve bot team across map changes / match restarts.
//
// Bots are (re)spawned via G_AddBot on every new level/game init. If the caller
// did not explicitly request a team ("bot_add <name>" with no team argument),
// the old logic re-runs PickTeam() and can move the bot to the opposite team.
//
// However, client session data is persisted across level loads in cvars named
// "session<clientNum>" where the first integer is sess.sessionTeam.
// If a prior session exists for this client slot, prefer it.
if( (!team || !*team) && BG_IsTeamGametype(g_gametype.integer) )
{
    char sessionStr[MAX_STRING_CHARS];
    int sessionTeam = TEAM_FREE;

    trap_Cvar_VariableStringBuffer( va("session%i", clientNum), sessionStr, sizeof(sessionStr) );
    if ( sessionStr[0] && sscanf(sessionStr, "%i", &sessionTeam) == 1 )
    {
        if ( sessionTeam == TEAM_RED )
        {
            team = "red";
        }
        else if ( sessionTeam == TEAM_BLUE )
        {
            team = "blue";
        }
    }
}
	
	
	//[DuelGuns][EnhancedImpliment]
	/*
	if(bot_dualguns)
	{
		g_entities[clientNum].client->ps.dualguns = 1;		
	}
	*/
	//[/DuelGuns][EnhancedImpliment]

	// initialize the bot settings
	if( !team || !*team ) {
		if( BG_IsTeamGametype(g_gametype.integer) ) {
			//[AdminSys]
			if( PickTeam(clientNum, qtrue) == TEAM_RED) {
			//if( PickTeam(clientNum) == TEAM_RED) {
			//[/AdminSys]
				team = "red";
			}
			else {
				team = "blue";
			}
		}
		else {
			team = "red";
		}
	}
//	Info_SetValueForKey( userinfo, "characterfile", Info_ValueForKey( botinfo, "aifile" ) );
	Info_SetValueForKey( userinfo, "skill", va( "%5.2f", skill ) );
	Info_SetValueForKey( userinfo, "team", team );
	//[TABBot]
	Info_SetValueForKey( userinfo, "bottype", va( "%i", bottype) );
	//[/TABBot]

	bot = &g_entities[ clientNum ];
	bot->r.svFlags |= SVF_BOT;
	bot->inuse = qtrue;

	// register the userinfo
	trap_SetUserinfo( clientNum, userinfo );

	//[NewGameTypes][EnhancedImpliment]
	//if (g_gametype.integer >= GT_TEAM && g_gametype.integer != GT_RPG)
	if (BG_IsTeamGametype(g_gametype.integer))
	//[/NewGameTypes][EnhancedImpliment]
	{
		if (team && Q_stricmp(team, "red") == 0)
		{
			bot->client->sess.sessionTeam = TEAM_RED;
		}
		else if (team && Q_stricmp(team, "blue") == 0)
		{
			bot->client->sess.sessionTeam = TEAM_BLUE;
		}
		else
		{
			//[AdminSys]
			bot->client->sess.sessionTeam = PickTeam( -1, qtrue );
			//bot->client->sess.sessionTeam = PickTeam( -1 );
			//[/AdminSys]
		}
	}

	if (g_gametype.integer == GT_SIEGE)
	{
		bot->client->sess.siegeDesiredTeam = bot->client->sess.sessionTeam;
		bot->client->sess.sessionTeam = TEAM_SPECTATOR;
	}

	preTeam = bot->client->sess.sessionTeam;

	// have it connect to the game as a normal client
	denied = ClientConnect( clientNum, qtrue, qtrue );
	if ( denied ) {
		G_Printf(S_COLOR_RED "Bot '%s' was rejected during ClientConnect: %s\n", name, denied);
		bot->r.svFlags &= ~SVF_BOT;
		bot->inuse = qfalse;
		trap_SetUserinfo(clientNum, "");
		trap_BotFreeClient(clientNum);
		return;
	}

	if (bot->client->sess.sessionTeam != preTeam)
	{
		trap_GetUserinfo(clientNum, userinfo, MAX_INFO_STRING);

		if (bot->client->sess.sessionTeam == TEAM_SPECTATOR)
		{
			bot->client->sess.sessionTeam = preTeam;
		}

		if (bot->client->sess.sessionTeam == TEAM_RED)
		{
			team = "Red";
		}
		else
		{
			if (g_gametype.integer == GT_SIEGE)
			{
				if (bot->client->sess.sessionTeam == TEAM_BLUE)
				{
					team = "Blue";
				}
				else
				{
					team = "s";
				}
			}
			else
			{
				team = "Blue";
			}
		}

		Info_SetValueForKey( userinfo, "team", team );

		trap_SetUserinfo( clientNum, userinfo );

		bot->client->ps.persistant[ PERS_TEAM ] = bot->client->sess.sessionTeam;

		/* Persist the corrected team.  Reading the session cvar here restores
		   the stale spectator value that caused otherwise valid addbot clients
		   to remain in the spectator list. */
		G_WriteClientSessionData( bot->client );
		ClientUserinfoChanged( clientNum );
 
	}

	if (g_gametype.integer == GT_DUEL ||
		g_gametype.integer == GT_POWERDUEL)
	{
		if (g_gametype.integer == GT_POWERDUEL)
		{
			// Power Duel spectators should remain unassigned until the rotation
			// code actually promotes them into an active LONE/DOUBLE slot.
			bot->client->sess.duelTeam = DUELTEAM_FREE;
		}
		else
		{
			int loners = 0;
			int doubles = 0;

			bot->client->sess.duelTeam = 0;
			G_PowerDuelCount(&loners, &doubles, qtrue);

			if (!doubles || loners > (doubles/2))
			{
				bot->client->sess.duelTeam = DUELTEAM_DOUBLE;
			}
			else
			{
				bot->client->sess.duelTeam = DUELTEAM_LONE;
			}
		}

		bot->client->sess.sessionTeam = TEAM_SPECTATOR;
		SetTeam(bot, "s");
	}
	else
	{
		/* Always use the begin queue, including addbot commands with delay 0.
		   Large cfg/menu bot batches commonly specify zero for every bot; bypassing
		   the queue here was the path that let dozens of bots spawn in one frame. */
		G_QueueBotBegin( clientNum, delay );
	}
}


/*
===============
Svcmd_AddBot_f
===============
*/
void Svcmd_AddBot_f( void ) {
	float			skill;
	int				delay;
	char			name[MAX_TOKEN_CHARS];
	char			altname[MAX_TOKEN_CHARS];
	char			string[MAX_TOKEN_CHARS];
	char			team[MAX_TOKEN_CHARS];
	//[TABBot]
	int				bottype;
	//[/TABBot]

	// Singleplayer never accepts bots, even if a cfg changes bot_enable.
	if (g_gametype.integer == GT_SINGLEPLAYER ||
		!trap_Cvar_VariableIntegerValue( "bot_enable" ) ) {
		return;
	}

	// name
	trap_Argv( 1, name, sizeof( name ) );
	if ( !name[0] ) {
		//[TABBots]
		trap_Printf( "Usage: Addbot <botname> [skill 1-5] [team] [msec delay] [altname] [bottype]\n" );
		//trap_Printf( "Usage: Addbot <botname> [skill 1-5] [team] [msec delay] [altname]\n" );
		//[/TABBots]
		return;
	}

	// skill
	trap_Argv( 2, string, sizeof( string ) );
	if ( !string[0] ) {
		skill = 4;
	}
	else {
		skill = atof( string );
	}

	// team
	trap_Argv( 3, team, sizeof( team ) );

	// delay
	trap_Argv( 4, string, sizeof( string ) );
	if ( !string[0] ) {
		delay = 0;
	}
	else {
		delay = atoi( string );
	}

	// alternative name
	trap_Argv( 5, altname, sizeof( altname ) );

	//[TABBot]
	trap_Argv( 6, string, sizeof( string ) );
	if ( !string[0] ) 
	{
		bottype = BOT_TAB;
	}
	else 
	{
		bottype = atoi( string );
	}
	G_AddBot( name, skill, team, delay, altname, bottype );
	//G_AddBot( name, skill, team, delay, altname );
	//[/TABBot]

	// if this was issued during gameplay and we are playing locally,
	// go ahead and load the bot's media immediately
	if ( level.time - level.startTime > 1000 &&
		trap_Cvar_VariableIntegerValue( "cl_running" ) ) {
		trap_SendServerCommand( -1, "loaddefered\n" );	// FIXME: spelled wrong, but not changing for demo
	}
}

/*
===============
Svcmd_BotList_f
===============
*/
void Svcmd_BotList_f( void ) {
	int i;
	char name[MAX_TOKEN_CHARS];
	char funname[MAX_TOKEN_CHARS];
	char model[MAX_TOKEN_CHARS];
	char personality[MAX_TOKEN_CHARS];

	trap_Printf("^1name             model            personality              funname\n");
	for (i = 0; i < g_numBots; i++) {
		Q_strncpyz( name, Info_ValueForKey( g_botInfos[i], "name" ), sizeof(name) );		if ( !*name ) {
			Q_strncpyz( name, "Padawan", sizeof(name) );		}
		Q_strncpyz( funname, Info_ValueForKey( g_botInfos[i], "funname" ), sizeof(funname) );		if ( !*funname ) {
			Q_strncpyz( funname, "", sizeof(funname) );		}
		Q_strncpyz( model, Info_ValueForKey( g_botInfos[i], "model" ), sizeof(model) );		if ( !*model ) {
			Q_strncpyz( model, DEFAULT_MODEL"/default", sizeof(model) );		}
		Q_strncpyz( personality, Info_ValueForKey( g_botInfos[i], "personality"), sizeof(personality) );		if (!*personality ) {
			Q_strncpyz( personality, "botfiles/kyle.jkb", sizeof(personality) );		}
		trap_Printf(va("%-16s %-16s %-20s %-20s\n", name, model, personality, funname));
	}
}

#if 0
/*
===============
G_SpawnBots
===============
*/
static void G_SpawnBots( char *botList, int baseDelay ) {
	char		*bot;
	char		*p;
	float		skill;
	int			delay;
	char		bots[MAX_INFO_VALUE];



	skill = trap_Cvar_VariableValue( "g_spSkill" );
	if( skill < 1 ) {
		trap_Cvar_Set( "g_spSkill", "1" );
		skill = 1;
	}
	else if ( skill > 5 ) {
		trap_Cvar_Set( "g_spSkill", "5" );
		skill = 5;
	}

	Q_strncpyz( bots, botList, sizeof(bots) );
	p = &bots[0];
	delay = baseDelay;
	while( *p ) {
		//skip spaces
		while( *p && *p == ' ' ) {
			p++;
		}
		if( !p ) {
			break;
		}

		// mark start of bot name
		bot = p;

		// skip until space of null
		while( *p && *p != ' ' ) {
			p++;
		}
		if( *p ) {
			*p++ = 0;
		}

		// we must add the bot this way, calling G_AddBot directly at this stage
		// does "Bad Things"
		trap_SendConsoleCommand( EXEC_INSERT, va("addbot \"%s\" %f free %i\n", bot, skill, delay) );

		delay += BOT_BEGIN_DELAY_INCREMENT;
	}
}
#endif


/*
===============
G_LoadBotsFromFile
===============
*/
static void G_LoadBotsFromFile(char* filename) {
    int len;
    fileHandle_t f;
    char* buf = (char*)BG_TempAlloc(MAX_BOTS_TEXT);  // Replaced BG_Alloc with BG_TempAlloc

    if (!buf) {
        trap_Printf(S_COLOR_RED "ERROR: BG_TempAlloc failed in G_LoadBotsFromFile\n");
        return;
    }

    len = trap_FS_FOpenFile(filename, &f, FS_READ);
    if (!f) {
        trap_Printf(va(S_COLOR_RED "file not found: %s\n", filename));
        BG_TempFree(MAX_BOTS_TEXT);  // Replaced memset with BG_TempFree to zero out the buffer
        return;
    }

    if (len >= MAX_BOTS_TEXT) {
        trap_Printf(va(S_COLOR_RED "file too large: %s is %i, max allowed is %i", filename, len, MAX_BOTS_TEXT));
        trap_FS_FCloseFile(f);
        BG_TempFree(MAX_BOTS_TEXT);  // Zero out the buffer instead of freeing
        return;
    }

    trap_FS_Read(buf, len, f);
    buf[len] = 0;
    trap_FS_FCloseFile(f);

    g_numBots += G_ParseInfos(buf, MAX_BOTS - g_numBots, &g_botInfos[g_numBots]);

    BG_TempFree(MAX_BOTS_TEXT);  // Zero out the buffer instead of freeing
}




/*
===============
G_LoadBots
===============
*/
static void G_LoadBots( void ) {
	vmCvar_t	botsFile;
	int			numdirs;
	char		filename[128];
	char		dirlist[1024];
	char*		dirptr;
	int			i;
	int			dirlen;

	if ( !trap_Cvar_VariableIntegerValue( "bot_enable" ) ) {
		return;
	}

	g_numBots = 0;

	trap_Cvar_Register( &botsFile, "g_botsFile", "", CVAR_INIT|CVAR_ROM );
	if( *botsFile.string ) {
		G_LoadBotsFromFile(botsFile.string);
	}
	else {
		//G_LoadBotsFromFile("scripts/bots.txt");
		G_LoadBotsFromFile("botfiles/bots.txt");
	}

	// get all bots from .bot files
	numdirs = trap_FS_GetFileList("scripts", ".bot", dirlist, 1024 );
	dirptr  = dirlist;
	for (i = 0; i < numdirs; i++, dirptr += dirlen+1) {
		dirlen = strlen(dirptr);
		Q_strncpyz( filename, "scripts/", sizeof(filename) );		Q_strcat( filename, sizeof(filename), dirptr);
		G_LoadBotsFromFile(filename);
	}
//	trap_Printf( va( "%i bots parsed\n", g_numBots ) );
}



/*
===============
G_GetBotInfoByNumber
===============
*/
char *G_GetBotInfoByNumber( int num ) {
	if( num < 0 || num >= g_numBots ) {
		trap_Printf( va( S_COLOR_RED "Invalid bot number: %i\n", num ) );
		return NULL;
	}
	return g_botInfos[num];
}


/*
===============
G_GetBotInfoByName
===============
*/
char *G_GetBotInfoByName( const char *name ) {
	int		n;
	char	*value;

	for ( n = 0; n < g_numBots ; n++ ) {
		value = Info_ValueForKey( g_botInfos[n], "name" );
		if ( !Q_stricmp( value, name ) ) {
			return g_botInfos[n];
		}
	}

	return NULL;
}

//rww - pd
void LoadPath_ThisLevel(void);
//end rww

/*
===============
G_InitBots
===============
*/
void G_InitBots( qboolean restart ) {
	/* Native game modules survive map changes, so file-static queue state must be
	   cleared explicitly.  Otherwise delayed ClientBegin records from the prior
	   level can fire on the next map using recycled client slots. */
	memset( botSpawnQueue, 0, sizeof(botSpawnQueue) );
	botNextBeginTime = 0;
	botCheckMinimumPlayersTime = level.time;

	G_LoadBots();
	G_LoadArenas();

	trap_Cvar_Register( &bot_minplayers, "bot_minplayers", "0", CVAR_SERVERINFO );

	//rww - new bot route stuff
	LoadPath_ThisLevel();
	//end rww
}
