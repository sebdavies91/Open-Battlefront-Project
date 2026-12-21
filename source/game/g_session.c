// Copyright (C) 1999-2000 Id Software, Inc.
//
#include "g_local.h"


/*
=======================================================================

  SESSION DATA

Session data is the only data that stays persistant across level loads
and tournament restarts.
=======================================================================
*/

/*
================
G_WriteClientSessionData

Called on game shutdown
================
*/
void G_WriteClientSessionData( gclient_t *client ) {
	const char	*s;
	const char	*var;
	int			i = 0;
	char		siegeClass[64];
	char		siegeClassTeam1[64];
	char		siegeClassTeam2[64];
	char		saberType[64];
	char		saber2Type[64];

	Q_strncpyz(siegeClass, client->sess.siegeClass, sizeof(siegeClass));

	while (siegeClass[i])
	{ //sort of a hack.. we don't want spaces by siege class names have spaces so convert them all to unused chars
		if (siegeClass[i] == ' ')
		{
			siegeClass[i] = 1;
		}

		i++;
	}

	if (!siegeClass[0])
	{ //make sure there's at least something
		Q_strncpyz(siegeClass, "none", sizeof(siegeClass));
	}

	Q_strncpyz(siegeClassTeam1, client->sess.siegeClassTeam1, sizeof(siegeClassTeam1));
	i = 0;
	while (siegeClassTeam1[i])
	{
		if (siegeClassTeam1[i] == ' ')
		{
			siegeClassTeam1[i] = 1;
		}
		i++;
	}
	if (!siegeClassTeam1[0])
	{
		Q_strncpyz(siegeClassTeam1, "none", sizeof(siegeClassTeam1));
	}

	Q_strncpyz(siegeClassTeam2, client->sess.siegeClassTeam2, sizeof(siegeClassTeam2));
	i = 0;
	while (siegeClassTeam2[i])
	{
		if (siegeClassTeam2[i] == ' ')
		{
			siegeClassTeam2[i] = 1;
		}
		i++;
	}
	if (!siegeClassTeam2[0])
	{
		Q_strncpyz(siegeClassTeam2, "none", sizeof(siegeClassTeam2));
	}

	//Do the same for the saber
	Q_strncpyz(saberType, client->sess.saberType, sizeof(saberType));

	i = 0;
	while (saberType[i])
	{
		if (saberType[i] == ' ')
		{
			saberType[i] = 1;
		}

		i++;
	}

	Q_strncpyz(saber2Type, client->sess.saber2Type, sizeof(saber2Type));

	i = 0;
	while (saber2Type[i])
	{
		if (saber2Type[i] == ' ')
		{
			saber2Type[i] = 1;
		}

		i++;
	}

	/* R96: %s cannot represent an empty field.  Fresh sessions intentionally
	 * start with no saved saber snapshot; writing two empty strings collapsed
	 * the 18-field session layout and made the immediate read-back ambiguous. */
	if (!saberType[0])
	{
		Q_strncpyz(saberType, "none", sizeof(saberType));
	}
	if (!saber2Type[0])
	{
		Q_strncpyz(saber2Type, "none", sizeof(saber2Type));
	}

	//[ExpSys]
	s = va("%i %i %i %i %i %i %i %i %i %i %i %i %s %s %s %s %s %f",
	//s = va("%i %i %i %i %i %i %i %i %i %i %i %i %s %s %s",
	//[/ExpSys]
		client->sess.sessionTeam,
		client->sess.spectatorTime,
		client->sess.spectatorState,
		client->sess.spectatorClient,
		client->sess.wins,
		client->sess.losses,
		client->sess.teamLeader,
		client->sess.setForce,
		client->sess.saberLevel,
		client->sess.selectedFP,
		client->sess.duelTeam,
		client->sess.siegeDesiredTeam,
		siegeClass,
		siegeClassTeam1,
		siegeClassTeam2,
		saberType,
		//[ExpSys]
		saber2Type,
		client->sess.skillPoints
		//saber2Type
		//[/ExpSys]
		);

	var = va( "session%i", client - level.clients );

	trap_Cvar_Set( var, s );
}

/*
================
G_ReadSessionData

Called on a reconnect
================
*/
void G_ReadSessionData(gclient_t* client) {
	char s[MAX_STRING_CHARS];
	const char* var;
	int i = 0;
	int parsed;
	int teamLeader = qfalse;
	int spectatorState = SPECTATOR_FREE;
	int sessionTeam = TEAM_SPECTATOR;
	int spectatorTime = level.time;
	int spectatorClient = 0;
	int wins = 0;
	int losses = 0;
	int setForce = 0;
	int saberLevel = 0;
	int selectedFP = 0;
	int duelTeam = DUELTEAM_FREE;
	int siegeDesiredTeam = TEAM_FREE;
	float skillPoints = g_minForceRank.value;
	char siegeClass[64] = "";
	char siegeClassTeam1[64] = "";
	char siegeClassTeam2[64] = "";
	char saberType[64] = "";
	char saber2Type[64] = "";

	var = va("session%i", client - level.clients);
	trap_Cvar_VariableStringBuffer(var, s, sizeof(s));

	/*
	 * R96 session integrity:
	 * - G_WriteClientSessionData writes exactly 18 fields.
	 * - R95 accidentally supplied saberLevel twice to this sscanf. Every
	 *   destination after it was shifted, including string data into an integer
	 *   and the trailing float into a saber buffer.
	 * Parse into locals first so a malformed/stale cvar cannot partially corrupt
	 * client->sess before the legacy fallback gets a chance to run.
	 */
	parsed = sscanf(s,
		"%i %i %i %i %i %i %i %i %i %i %i %i %63s %63s %63s %63s %63s %f",
		&sessionTeam,
		&spectatorTime,
		&spectatorState,
		&spectatorClient,
		&wins,
		&losses,
		&teamLeader,
		&setForce,
		&saberLevel,
		&selectedFP,
		&duelTeam,
		&siegeDesiredTeam,
		siegeClass,
		siegeClassTeam1,
		siegeClassTeam2,
		saberType,
		saber2Type,
		&skillPoints);

	if (parsed != 18)
	{
		/* Legacy 16-field sessions did not store a per-side Siege class. */
		teamLeader = qfalse;
		spectatorState = SPECTATOR_FREE;
		sessionTeam = TEAM_SPECTATOR;
		spectatorTime = level.time;
		spectatorClient = 0;
		wins = 0;
		losses = 0;
		setForce = 0;
		saberLevel = 0;
		selectedFP = 0;
		duelTeam = DUELTEAM_FREE;
		siegeDesiredTeam = TEAM_FREE;
		skillPoints = g_minForceRank.value;
		siegeClass[0] = '\0';
		siegeClassTeam1[0] = '\0';
		siegeClassTeam2[0] = '\0';
		saberType[0] = '\0';
		saber2Type[0] = '\0';

		parsed = sscanf(s,
			"%i %i %i %i %i %i %i %i %i %i %i %i %63s %63s %63s %f",
			&sessionTeam,
			&spectatorTime,
			&spectatorState,
			&spectatorClient,
			&wins,
			&losses,
			&teamLeader,
			&setForce,
			&saberLevel,
			&selectedFP,
			&duelTeam,
			&siegeDesiredTeam,
			siegeClass,
			saberType,
			saber2Type,
			&skillPoints);
	}

	if (parsed != 18 && parsed != 16)
	{
		/* A bad session must fail closed as a spectator, never as TEAM_FREE. */
		sessionTeam = TEAM_SPECTATOR;
		spectatorState = SPECTATOR_FREE;
		spectatorTime = level.time;
		spectatorClient = 0;
		teamLeader = qfalse;
		setForce = 0;
		saberLevel = 0;
		selectedFP = 0;
		duelTeam = DUELTEAM_FREE;
		siegeDesiredTeam = TEAM_FREE;
		skillPoints = g_minForceRank.value;
		siegeClass[0] = '\0';
		siegeClassTeam1[0] = '\0';
		siegeClassTeam2[0] = '\0';
		saberType[0] = '\0';
		saber2Type[0] = '\0';
	}

	if (sessionTeam < TEAM_FREE || sessionTeam >= TEAM_NUM_TEAMS)
	{
		sessionTeam = TEAM_SPECTATOR;
	}

	client->sess.spectatorTime = spectatorTime;
	client->sess.spectatorClient = spectatorClient;
	client->sess.wins = wins;
	client->sess.losses = losses;
	client->sess.setForce = setForce;
	client->sess.saberLevel = saberLevel;
	client->sess.selectedFP = selectedFP;
	client->sess.duelTeam = (duelTeam_t)duelTeam;
	client->sess.siegeDesiredTeam = (team_t)siegeDesiredTeam;
	client->sess.skillPoints = skillPoints;
	Q_strncpyz(client->sess.siegeClass, siegeClass, sizeof(client->sess.siegeClass));
	Q_strncpyz(client->sess.siegeClassTeam1, siegeClassTeam1, sizeof(client->sess.siegeClassTeam1));
	Q_strncpyz(client->sess.siegeClassTeam2, siegeClassTeam2, sizeof(client->sess.siegeClassTeam2));
	Q_strncpyz(client->sess.saberType, saberType, sizeof(client->sess.saberType));
	Q_strncpyz(client->sess.saber2Type, saber2Type, sizeof(client->sess.saber2Type));

	while (client->sess.siegeClass[i]) {
		if (client->sess.siegeClass[i] == 1) {
			client->sess.siegeClass[i] = ' ';
		}
		i++;
	}
	if (!Q_stricmp(client->sess.siegeClass, "none")) {
		client->sess.siegeClass[0] = '\0';
	}

	i = 0;
	while (client->sess.siegeClassTeam1[i]) {
		if (client->sess.siegeClassTeam1[i] == 1) {
			client->sess.siegeClassTeam1[i] = ' ';
		}
		i++;
	}
	if (!Q_stricmp(client->sess.siegeClassTeam1, "none")) {
		client->sess.siegeClassTeam1[0] = '\0';
	}

	i = 0;
	while (client->sess.siegeClassTeam2[i]) {
		if (client->sess.siegeClassTeam2[i] == 1) {
			client->sess.siegeClassTeam2[i] = ' ';
		}
		i++;
	}
	if (!Q_stricmp(client->sess.siegeClassTeam2, "none")) {
		client->sess.siegeClassTeam2[0] = '\0';
	}

	i = 0;
	while (client->sess.saberType[i]) {
		if (client->sess.saberType[i] == 1) {
			client->sess.saberType[i] = ' ';
		}
		i++;
	}
	if (!Q_stricmp(client->sess.saberType, "none")) {
		client->sess.saberType[0] = '\0';
	}

	i = 0;
	while (client->sess.saber2Type[i]) {
		if (client->sess.saber2Type[i] == 1) {
			client->sess.saber2Type[i] = ' ';
		}
		i++;
	}
	if (!Q_stricmp(client->sess.saber2Type, "none")) {
		client->sess.saber2Type[0] = '\0';
	}

	client->sess.sessionTeam = (team_t)sessionTeam;
	client->sess.spectatorState = (spectatorState_t)spectatorState;
	client->sess.teamLeader = (qboolean)teamLeader;

	client->ps.fd.saberAnimLevel = client->sess.saberLevel;
	client->ps.fd.saberDrawAnimLevel = client->sess.saberLevel;
	client->ps.fd.forcePowerSelected = client->sess.selectedFP;
}


/*
================
G_InitSessionData

Called on a first-time connect
================
*/
//[ExpSys]
//added firsttime input so we'll know if we need to reset our skill point totals or not.
void G_InitSessionData(gclient_t* client, char* userinfo, qboolean isBot, qboolean firstTime) {
	clientSession_t* sess;
	const char* value;

	sess = &client->sess;

	client->sess.siegeDesiredTeam = TEAM_FREE;
	client->sess.siegeClassTeam1[0] = '\0';
	client->sess.siegeClassTeam2[0] = '\0';

	// Explicit bot rosters keep their requested faction even with auto-join.
	// Humans retain the existing auto-join/spectator policy.
	if (BG_IsTeamGametype(g_gametype.integer)) {
		value = Info_ValueForKey(userinfo, "team");
		if (isBot && (value[0] == 'r' || value[0] == 'R')) {
			sess->sessionTeam = TEAM_RED;
		}
		else if (isBot && (value[0] == 'b' || value[0] == 'B')) {
			sess->sessionTeam = TEAM_BLUE;
		}
		else if (g_teamAutoJoin.integer || isBot) {
			// Singleplayer follows the same auto-join policy, without choosing a faction.
			sess->sessionTeam = (g_gametype.integer == GT_SINGLEPLAYER) ? TEAM_RED : PickTeam(-1, isBot);
		}
		else {
			sess->sessionTeam = TEAM_SPECTATOR;
		}
		if (sess->sessionTeam != TEAM_SPECTATOR) {
			BroadcastTeamChange(client, -1);
		}
	}
	else {
		value = Info_ValueForKey(userinfo, "team");
		if (value[0] == 's') {
			sess->sessionTeam = TEAM_SPECTATOR;
		}
		else {
			switch (g_gametype.integer) {
			default:
			case GT_FFA:
			case GT_HOLOCRON:
			case GT_JEDIMASTER:
				// Match Duel/Power Duel startup behavior: when auto-join is
				// disabled, human players should connect as free spectators and
				// explicitly press Join Game before spawning.  Bots may still
				// auto-fill the match.
				if (!g_teamAutoJoin.integer && !isBot) {
					sess->sessionTeam = TEAM_SPECTATOR;
				}
				else if (g_maxGameClients.integer > 0 && level.numNonSpectatorClients >= g_maxGameClients.integer) {
					sess->sessionTeam = TEAM_SPECTATOR;
				}
				else {
					sess->sessionTeam = TEAM_FREE;
				}
				break;
			case GT_DUEL:
				// Match the auto-join behavior used by other modes: when
				// g_teamAutoJoin is disabled, human clients should enter as
				// free spectators instead of being immediately queued/spawned.
				if (!g_teamAutoJoin.integer && !isBot) {
					sess->sessionTeam = TEAM_SPECTATOR;
				}
				else if (level.numNonSpectatorClients >= 2) {
					sess->sessionTeam = TEAM_SPECTATOR;
				}
				else {
					sess->sessionTeam = TEAM_FREE;
				}
				break;
			case GT_POWERDUEL:
			{
				int loners = 0;
				int doubles = 0;

				G_PowerDuelCount(&loners, &doubles, qtrue);

				if (!doubles || loners > (doubles / 2)) {
					sess->duelTeam = DUELTEAM_DOUBLE;
				}
				else {
					sess->duelTeam = DUELTEAM_LONE;
				}
			}
			sess->sessionTeam = TEAM_SPECTATOR;
			break;
			}
		}
	}

	sess->spectatorState = SPECTATOR_FREE;
	sess->spectatorTime = level.time;

	sess->siegeClass[0] = 0;
	sess->saberType[0] = 0;
	sess->saber2Type[0] = 0;

	// Reset skill points for new players
	if (firstTime) {
		sess->skillPoints = g_minForceRank.value;
	}
	else {
		/* R96: skillPoints is the final field in both the legacy 16-field and
		 * current 18-field session formats.  The old recovery sscanf still used
		 * the 16-field layout, so current sessions failed conversion at the new
		 * saber/class fields and silently left skillPoints at zero on a new
		 * session/gametype transition.  Read the final token instead. */
		char s[MAX_STRING_CHARS];
		const char *var;
		const char *lastField;
		float savedSkillPoints = g_minForceRank.value;

		var = va("session%i", client - level.clients);
		trap_Cvar_VariableStringBuffer(var, s, sizeof(s));

		lastField = strrchr(s, ' ');
		if (lastField && lastField[1] && sscanf(lastField + 1, "%f", &savedSkillPoints) == 1)
		{
			client->sess.skillPoints = savedSkillPoints;
		}
		else
		{
			client->sess.skillPoints = g_minForceRank.value;
		}
	}

	G_WriteClientSessionData(client);
}


/*
==================
G_InitWorldSession

==================
*/
void G_InitWorldSession( void ) {
	char	s[MAX_STRING_CHARS];
	int			gt;

	trap_Cvar_VariableStringBuffer( "session", s, sizeof(s) );
	gt = atoi( s );
	
	// if the gametype changed since the last session, don't use any
	// client sessions
	if ( g_gametype.integer != gt ) {
		level.newSession = qtrue;
		G_Printf( "Gametype changed, clearing session data.\n" );
	}
}

/*
==================
G_WriteSessionData

==================
*/
void G_WriteSessionData( void ) {
	int		i;

	trap_Cvar_Set( "session", va("%i", g_gametype.integer) );

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( level.clients[i].pers.connected == CON_CONNECTED ) {
			G_WriteClientSessionData( &level.clients[i] );
		}
	}
}
