// Copyright (C) 1999-2000 Id Software, Inc.
//

#include "g_local.h"
#include "bg_saga.h"

//[TABBots]
//moved to g_local.h
/*
typedef struct teamgame_s {
	float			last_flag_capture;
	int				last_capture_team;
	flagStatus_t	redStatus;	// CTF
	flagStatus_t	blueStatus;	// CTF
	flagStatus_t	flagStatus;	// One Flag CTF
	int				redTakenTime;
	int				blueTakenTime;
} teamgame_t;
*/
//[/TABBots]

teamgame_t teamgame;

void Team_SetFlagStatus( int team, flagStatus_t status );

void Team_InitGame( void ) {
	memset(&teamgame, 0, sizeof teamgame);

	switch( g_gametype.integer ) {
	case GT_CTF:
	case GT_CTY:
		teamgame.redStatus = teamgame.blueStatus = -1; // Invalid to force update
		Team_SetFlagStatus( TEAM_RED, FLAG_ATBASE );
		Team_SetFlagStatus( TEAM_BLUE, FLAG_ATBASE );
		break;
	default:
		break;
	}
}

int OtherTeam(int team) {
	if (team==TEAM_RED)
		return TEAM_BLUE;
	else if (team==TEAM_BLUE)
		return TEAM_RED;
	return team;
}

const char *TeamName(int team)  {
	if (team==TEAM_RED)
		return "RED";
	else if (team==TEAM_BLUE)
		return "BLUE";
	else if (team==TEAM_SPECTATOR)
		return "SPECTATOR";
	return "FREE";
}

const char *OtherTeamName(int team) {
	if (team==TEAM_RED)
		return "BLUE";
	else if (team==TEAM_BLUE)
		return "RED";
	else if (team==TEAM_SPECTATOR)
		return "SPECTATOR";
	return "FREE";
}

const char *TeamColorString(int team) {
	if (team==TEAM_RED)
		return S_COLOR_RED;
	else if (team==TEAM_BLUE)
		return S_COLOR_BLUE;
	else if (team==TEAM_SPECTATOR)
		return S_COLOR_YELLOW;
	return S_COLOR_WHITE;
}

// NULL for everyone
/*
void QDECL PrintMsg( gentity_t *ent, const char *fmt, ... ) {
	char		msg[1024];
	va_list		argptr;
	char		*p;
	
	va_start (argptr,fmt);
	if (vsprintf (msg, fmt, argptr) > sizeof(msg)) {
		G_Error ( "PrintMsg overrun" );
	}
	va_end (argptr);

	// double quotes are bad
	while ((p = strchr(msg, '"')) != NULL)
		*p = '\'';

	trap_SendServerCommand ( ( (ent == NULL) ? -1 : ent-g_entities ), va("print \"%s\"", msg ));
}
*/
//Printing messages to players via this method is no longer done, StringEd stuff is client only.


//plIndex used to print pl->client->pers.netname
//teamIndex used to print team name
void PrintCTFMessage(int plIndex, int teamIndex, int ctfMessage)
{
	gentity_t *te;

	if (plIndex == -1)
	{
		plIndex = MAX_CLIENTS+1;
	}
	if (teamIndex == -1)
	{
		teamIndex = 50;
	}

	te = G_TempEntity(vec3_origin, EV_CTFMESSAGE);
	te->r.svFlags |= SVF_BROADCAST;
	te->s.eventParm = ctfMessage;
	te->s.trickedentindex[0] = plIndex;
	if (ctfMessage == CTFMESSAGE_PLAYER_CAPTURED_FLAG)
	{
		if (teamIndex == TEAM_RED)
		{
			te->s.trickedentindex[1] = TEAM_BLUE;
		}
		else
		{
			te->s.trickedentindex[1] = TEAM_RED;
		}
	}
	else
	{
		te->s.trickedentindex[1] = teamIndex;
	}
}

/*
==============
AddTeamScore

 used for gametype > GT_TEAM
 for gametype GT_TEAM the level.teamScores is updated in AddScore in g_combat.c
==============
*/
void AddTeamScore(vec3_t origin, int team, int score) {
	gentity_t	*te;

	te = G_TempEntity(origin, EV_GLOBAL_TEAM_SOUND );
	te->r.svFlags |= SVF_BROADCAST;

	if ( team == TEAM_RED ) {
		if ( level.teamScores[ TEAM_RED ] + score == level.teamScores[ TEAM_BLUE ] ) {
			//teams are tied sound
			te->s.eventParm = GTS_TEAMS_ARE_TIED;
		}
		else if ( level.teamScores[ TEAM_RED ] <= level.teamScores[ TEAM_BLUE ] &&
					level.teamScores[ TEAM_RED ] + score > level.teamScores[ TEAM_BLUE ]) {
			// red took the lead sound
			te->s.eventParm = GTS_REDTEAM_TOOK_LEAD;
		}
		else {
			// red scored sound
			te->s.eventParm = GTS_REDTEAM_SCORED;
		}
	}
	else {
		if ( level.teamScores[ TEAM_BLUE ] + score == level.teamScores[ TEAM_RED ] ) {
			//teams are tied sound
			te->s.eventParm = GTS_TEAMS_ARE_TIED;
		}
		else if ( level.teamScores[ TEAM_BLUE ] <= level.teamScores[ TEAM_RED ] &&
					level.teamScores[ TEAM_BLUE ] + score > level.teamScores[ TEAM_RED ]) {
			// blue took the lead sound
			te->s.eventParm = GTS_BLUETEAM_TOOK_LEAD;
		}
		else {
			// blue scored sound
			te->s.eventParm = GTS_BLUETEAM_SCORED;
		}
	}
	level.teamScores[ team ] += score;
}

/*
==============
OnSameTeam
==============
*/
//[Asteroids]
extern qboolean G_CheckVehicleNPCTeamDamage( gentity_t *ent );
//[/Asteroids]
qboolean OnSameTeam( gentity_t *ent1, gentity_t *ent2 ) {
	int sideA = -1;
	int sideB = -1;

	if ( ent1 && ent1->m_pVehicle )
	{
		if ( ent1->m_pVehicle->m_pPilot )
		{
			ent1 = (gentity_t *)ent1->m_pVehicle->m_pPilot;
		}
		else
		{
			return qfalse;
		}
	}
	if ( ent2 && ent2->m_pVehicle )
	{
		if ( ent2->m_pVehicle->m_pPilot )
		{
			ent2 = (gentity_t *)ent2->m_pVehicle->m_pPilot;
		}
		else
		{
			return qfalse;
		}
	}

	if ( !(ent1 && ent1->client) || !(ent2 && ent2->client) )
	{
		return qfalse;
	}

	if ( ent1 == ent2 )
	{
		return qtrue;
	}

	if ( (ent1->client->sess.sessionTeam == TEAM_SPECTATOR &&
		!( ent1->NPC && BG_IsCooperativeGametype(g_gametype.integer))) || ent1->client->playerTeam == NPCTEAM_NEUTRAL )
	{
		return qfalse;
	}
	if ( (ent2->client->sess.sessionTeam == TEAM_SPECTATOR &&
		!( ent2->NPC && BG_IsCooperativeGametype(g_gametype.integer))) || ent2->client->playerTeam == NPCTEAM_NEUTRAL )
	{
		return qfalse;
	}

	if ( ( ent1->client->NPC_class == CLASS_SEEKER || G_IsSquadTeamClass(ent1->client->NPC_class) )
		&& ent1->originalactivator && ent1->originalactivator->client )
	{
		ent1 = ent1->originalactivator;
	}
	if ( ( ent2->client->NPC_class == CLASS_SEEKER || G_IsSquadTeamClass(ent2->client->NPC_class) )
		&& ent2->originalactivator && ent2->originalactivator->client )
	{
		ent2 = ent2->originalactivator;
	}

	if ( ent1 == ent2 )
	{
		return qtrue;
	}

	if (BG_IsCooperativeGametype(g_gametype.integer)) {
		return ent1->client->playerTeam != NPCTEAM_FREE &&
			ent1->client->playerTeam == ent2->client->playerTeam;
	}

	if ( g_gametype.integer == GT_POWERDUEL )
	{
		if ( ent1->client->sess.duelTeam == ent2->client->sess.duelTeam )
		{
			return qtrue;
		}
		return qfalse;
	}

	if ( ent1->client->sess.sessionTeam == TEAM_BLUE || ent1->client->playerTeam == NPCTEAM_PLAYER || ent1->client->sess.duelTeam == DUELTEAM_DOUBLE || ent1->client->sess.sessionTeam == SIEGETEAM_TEAM2)
	{
		sideA = TEAM_BLUE;
	}
	else if ( ent1->client->sess.sessionTeam == TEAM_RED || ent1->client->playerTeam == NPCTEAM_ENEMY || ent1->client->sess.duelTeam == DUELTEAM_LONE || ent1->client->sess.sessionTeam == SIEGETEAM_TEAM1)
	{
		sideA = TEAM_RED;
	}
	else if ( ent1->client->sess.sessionTeam == TEAM_FREE || ent1->client->playerTeam == NPCTEAM_FREE || ent1->client->sess.duelTeam == DUELTEAM_FREE)
	{
		sideA = TEAM_FREE;
	}


	if ( ent2->client->sess.sessionTeam == TEAM_BLUE || ent2->client->playerTeam == NPCTEAM_PLAYER || ent2->client->sess.duelTeam == DUELTEAM_DOUBLE || ent2->client->sess.sessionTeam == SIEGETEAM_TEAM2)
	{
		sideB = TEAM_BLUE;
	}
	else if ( ent2->client->sess.sessionTeam == TEAM_RED || ent2->client->playerTeam == NPCTEAM_ENEMY || ent2->client->sess.duelTeam == DUELTEAM_LONE || ent2->client->sess.sessionTeam == SIEGETEAM_TEAM1)
	{
		sideB = TEAM_RED;
	}
	else if ( ent2->client->sess.sessionTeam == TEAM_FREE || ent2->client->playerTeam == NPCTEAM_FREE || ent2->client->sess.duelTeam == DUELTEAM_FREE)
	{
		sideB = TEAM_FREE;
	}


	if ( sideA == -1 || sideB == -1 )
	{
		return qfalse;
	}

	if ( sideA == TEAM_FREE || sideB == TEAM_FREE )
	{
		return qfalse;
	}
	else if ( sideA == sideB )
	{
		return qtrue;
	}
	else
	{
		return qfalse;
	}

}

static char ctfFlagStatusRemap[] = { '0', '1', '*', '*', '2' };

void Team_SetFlagStatus( int team, flagStatus_t status ) {
	qboolean modified = qfalse;

	switch( team ) {
	case TEAM_RED:	// CTF
		if( teamgame.redStatus != status ) {
			teamgame.redStatus = status;
			modified = qtrue;
		}
		break;

	case TEAM_BLUE:	// CTF
		if( teamgame.blueStatus != status ) {
			teamgame.blueStatus = status;
			modified = qtrue;
		}
		break;

	case TEAM_FREE:	// One Flag CTF
		if( teamgame.flagStatus != status ) {
			teamgame.flagStatus = status;
			modified = qtrue;
		}
		break;
	}

	if( modified ) {
		char st[4];

		if( g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY ) {
			st[0] = ctfFlagStatusRemap[teamgame.redStatus];
			st[1] = ctfFlagStatusRemap[teamgame.blueStatus];
			st[2] = 0;
		}

		trap_SetConfigstring( CS_FLAGSTATUS, st );
	}
}

void Team_CheckDroppedItem( gentity_t *dropped ) {
	if( dropped->item->giTag == PW_REDFLAG ) {
		Team_SetFlagStatus( TEAM_RED, FLAG_DROPPED );
	}
	else if( dropped->item->giTag == PW_BLUEFLAG ) {
		Team_SetFlagStatus( TEAM_BLUE, FLAG_DROPPED );
	}
	else if( dropped->item->giTag == PW_NEUTRALFLAG ) {
		Team_SetFlagStatus( TEAM_FREE, FLAG_DROPPED );
	}
}

/*
================
Team_ForceGesture
================
*/
void Team_ForceGesture(int team) {
	int i;
	gentity_t *ent;

	for (i = 0; i < MAX_CLIENTS; i++) {
		ent = &g_entities[i];
		if (!ent->inuse)
			continue;
		if (!ent->client)
			continue;
		if (ent->client->sess.sessionTeam != team)
			continue;
		//
		ent->flags |= FL_FORCE_GESTURE;
	}
}

/*
================
Team_FragBonuses

Calculate the bonuses for flag defense, flag carrier defense, etc.
Note that bonuses are not cumulative.  You get one, they are in importance
order.
================
*/
void Team_FragBonuses(gentity_t *targ, gentity_t *inflictor, gentity_t *attacker)
{
	int i;
	gentity_t *ent;
	int flag_pw, enemy_flag_pw;
	int otherteam;
	int tokens;
	gentity_t *flag, *carrier = NULL;
	char *c;
	vec3_t v1, v2;
	int team;

	// no bonus for fragging yourself or team mates
	if (!targ->client || !attacker->client || targ == attacker || OnSameTeam(targ, attacker))
		return;

	team = targ->client->sess.sessionTeam;
	otherteam = OtherTeam(targ->client->sess.sessionTeam);
	if (otherteam < 0)
		return; // whoever died isn't on a team

	// same team, if the flag at base, check to he has the enemy flag
	if (team == TEAM_RED) {
		flag_pw = PW_REDFLAG;
		enemy_flag_pw = PW_BLUEFLAG;
	} else {
		flag_pw = PW_BLUEFLAG;
		enemy_flag_pw = PW_REDFLAG;
	}

	// did the attacker frag the flag carrier?
	tokens = 0;
	if (targ->client->ps.powerups[enemy_flag_pw]) {
		attacker->client->pers.teamState.lastfraggedcarrier = level.time;
		AddScore(attacker, targ->r.currentOrigin, CTF_FRAG_CARRIER_BONUS);
		attacker->client->pers.teamState.fragcarrier++;
		//PrintMsg(NULL, "%s" S_COLOR_WHITE " fragged %s's flag carrier!\n",
		//	attacker->client->pers.netname, TeamName(team));
		PrintCTFMessage(attacker->s.number, team, CTFMESSAGE_FRAGGED_FLAG_CARRIER);

		// the target had the flag, clear the hurt carrier
		// field on the other team
		for (i = 0; i < g_maxclients.integer; i++) {
			ent = g_entities + i;
			if (ent->inuse && ent->client->sess.sessionTeam == otherteam)
				ent->client->pers.teamState.lasthurtcarrier = 0;
		}
		return;
	}

	// did the attacker frag a head carrier? other->client->ps.generic1
	if (tokens) {
		attacker->client->pers.teamState.lastfraggedcarrier = level.time;
		AddScore(attacker, targ->r.currentOrigin, CTF_FRAG_CARRIER_BONUS * tokens * tokens);
		attacker->client->pers.teamState.fragcarrier++;
		//PrintMsg(NULL, "%s" S_COLOR_WHITE " fragged %s's skull carrier!\n",
		//	attacker->client->pers.netname, TeamName(team));

		// the target had the flag, clear the hurt carrier
		// field on the other team
		for (i = 0; i < g_maxclients.integer; i++) {
			ent = g_entities + i;
			if (ent->inuse && ent->client->sess.sessionTeam == otherteam)
				ent->client->pers.teamState.lasthurtcarrier = 0;
		}
		return;
	}

	if (targ->client->pers.teamState.lasthurtcarrier &&
		level.time - targ->client->pers.teamState.lasthurtcarrier < CTF_CARRIER_DANGER_PROTECT_TIMEOUT &&
		!attacker->client->ps.powerups[flag_pw]) {
		// attacker is on the same team as the flag carrier and
		// fragged a guy who hurt our flag carrier
		AddScore(attacker, targ->r.currentOrigin, CTF_CARRIER_DANGER_PROTECT_BONUS);

		attacker->client->pers.teamState.carrierdefense++;
		targ->client->pers.teamState.lasthurtcarrier = 0;

		attacker->client->ps.persistant[PERS_DEFEND_COUNT]++;
		team = attacker->client->sess.sessionTeam;
		attacker->client->rewardTime = level.time + REWARD_SPRITE_TIME;

		return;
	}

	if (targ->client->pers.teamState.lasthurtcarrier &&
		level.time - targ->client->pers.teamState.lasthurtcarrier < CTF_CARRIER_DANGER_PROTECT_TIMEOUT) {
		// attacker is on the same team as the skull carrier and
		AddScore(attacker, targ->r.currentOrigin, CTF_CARRIER_DANGER_PROTECT_BONUS);

		attacker->client->pers.teamState.carrierdefense++;
		targ->client->pers.teamState.lasthurtcarrier = 0;

		attacker->client->ps.persistant[PERS_DEFEND_COUNT]++;
		team = attacker->client->sess.sessionTeam;
		attacker->client->rewardTime = level.time + REWARD_SPRITE_TIME;

		return;
	}

	// flag and flag carrier area defense bonuses

	// we have to find the flag and carrier entities

	// find the flag
	switch (attacker->client->sess.sessionTeam) {
	case TEAM_RED:
		c = "team_CTF_redflag";
		break;
	case TEAM_BLUE:
		c = "team_CTF_blueflag";
		break;		
	default:
		return;
	}
	// find attacker's team's flag carrier
	for (i = 0; i < g_maxclients.integer; i++) {
		carrier = g_entities + i;
		if (carrier->inuse && carrier->client->ps.powerups[flag_pw])
			break;
		carrier = NULL;
	}
	flag = NULL;
	while ((flag = G_Find (flag, FOFS(classname), c)) != NULL) {
		if (!(flag->flags & FL_DROPPED_ITEM))
			break;
	}

	if (!flag)
		return; // can't find attacker's flag

	// ok we have the attackers flag and a pointer to the carrier

	// check to see if we are defending the base's flag
	VectorSubtract(targ->r.currentOrigin, flag->r.currentOrigin, v1);
	VectorSubtract(attacker->r.currentOrigin, flag->r.currentOrigin, v2);

	if ( ( ( VectorLength(v1) < CTF_TARGET_PROTECT_RADIUS &&
		trap_InPVS(flag->r.currentOrigin, targ->r.currentOrigin ) ) ||
		( VectorLength(v2) < CTF_TARGET_PROTECT_RADIUS &&
		trap_InPVS(flag->r.currentOrigin, attacker->r.currentOrigin ) ) ) &&
		attacker->client->sess.sessionTeam != targ->client->sess.sessionTeam) {

		// we defended the base flag
		AddScore(attacker, targ->r.currentOrigin, CTF_FLAG_DEFENSE_BONUS);
		attacker->client->pers.teamState.basedefense++;

		attacker->client->ps.persistant[PERS_DEFEND_COUNT]++;
		attacker->client->rewardTime = level.time + REWARD_SPRITE_TIME;

		return;
	}

	if (carrier && carrier != attacker) {
		VectorSubtract(targ->r.currentOrigin, carrier->r.currentOrigin, v1);
		VectorSubtract(attacker->r.currentOrigin, carrier->r.currentOrigin, v1);

		if ( ( ( VectorLength(v1) < CTF_ATTACKER_PROTECT_RADIUS &&
			trap_InPVS(carrier->r.currentOrigin, targ->r.currentOrigin ) ) ||
			( VectorLength(v2) < CTF_ATTACKER_PROTECT_RADIUS &&
				trap_InPVS(carrier->r.currentOrigin, attacker->r.currentOrigin ) ) ) &&
			attacker->client->sess.sessionTeam != targ->client->sess.sessionTeam) {
			AddScore(attacker, targ->r.currentOrigin, CTF_CARRIER_PROTECT_BONUS);
			attacker->client->pers.teamState.carrierdefense++;

			attacker->client->ps.persistant[PERS_DEFEND_COUNT]++;
			attacker->client->rewardTime = level.time + REWARD_SPRITE_TIME;

			return;
		}
	}
}

/*
================
Team_CheckHurtCarrier

Check to see if attacker hurt the flag carrier.  Needed when handing out bonuses for assistance to flag
carrier defense.
================
*/
void Team_CheckHurtCarrier(gentity_t *targ, gentity_t *attacker)
{
	int flag_pw;

	if (!targ->client || !attacker->client)
		return;

	if (targ->client->sess.sessionTeam == TEAM_RED)
		flag_pw = PW_BLUEFLAG;
	else
		flag_pw = PW_REDFLAG;

	// flags
	if (targ->client->ps.powerups[flag_pw] &&
		targ->client->sess.sessionTeam != attacker->client->sess.sessionTeam)
		attacker->client->pers.teamState.lasthurtcarrier = level.time;

	// skulls
	if (targ->client->ps.generic1 &&
		targ->client->sess.sessionTeam != attacker->client->sess.sessionTeam)
		attacker->client->pers.teamState.lasthurtcarrier = level.time;
}


gentity_t *Team_ResetFlag( int team ) {
	char *c;
	gentity_t *ent, *rent = NULL;

	switch (team) {
	case TEAM_RED:
		c = "team_CTF_redflag";
		break;
	case TEAM_BLUE:
		c = "team_CTF_blueflag";
		break;
	case TEAM_FREE:
		c = "team_CTF_neutralflag";
		break;
	default:
		return NULL;
	}

	ent = NULL;
	while ((ent = G_Find (ent, FOFS(classname), c)) != NULL) {
		if (ent->flags & FL_DROPPED_ITEM)
			G_FreeEntity(ent);
		else {
			rent = ent;
			RespawnItem(ent);
		}
	}

	Team_SetFlagStatus( team, FLAG_ATBASE );

	return rent;
}

void Team_ResetFlags( void ) {
	if( g_gametype.integer == GT_CTF || g_gametype.integer == GT_CTY ) {
		Team_ResetFlag( TEAM_RED );
		Team_ResetFlag( TEAM_BLUE );
	}
}

void Team_ReturnFlagSound( gentity_t *ent, int team ) {
	gentity_t	*te;

	if (ent == NULL) {
		G_Printf ("Warning:  NULL passed to Team_ReturnFlagSound\n");
		return;
	}

	te = G_TempEntity( ent->s.pos.trBase, EV_GLOBAL_TEAM_SOUND );
	if( team == TEAM_BLUE ) {
		te->s.eventParm = GTS_RED_RETURN;
	}
	else {
		te->s.eventParm = GTS_BLUE_RETURN;
	}
	te->r.svFlags |= SVF_BROADCAST;
}

void Team_TakeFlagSound( gentity_t *ent, int team ) {
	gentity_t	*te;

	if (ent == NULL) {
		G_Printf ("Warning:  NULL passed to Team_TakeFlagSound\n");
		return;
	}

	// only play sound when the flag was at the base
	// or not picked up the last 10 seconds
	switch(team) {
		case TEAM_RED:
			if( teamgame.blueStatus != FLAG_ATBASE ) {
				if (teamgame.blueTakenTime > level.time - 10000)
					return;
			}
			teamgame.blueTakenTime = level.time;
			break;

		case TEAM_BLUE:	// CTF
			if( teamgame.redStatus != FLAG_ATBASE ) {
				if (teamgame.redTakenTime > level.time - 10000)
					return;
			}
			teamgame.redTakenTime = level.time;
			break;
	}

	te = G_TempEntity( ent->s.pos.trBase, EV_GLOBAL_TEAM_SOUND );
	if( team == TEAM_BLUE ) {
		te->s.eventParm = GTS_RED_TAKEN;
	}
	else {
		te->s.eventParm = GTS_BLUE_TAKEN;
	}
	te->r.svFlags |= SVF_BROADCAST;
}

void Team_CaptureFlagSound( gentity_t *ent, int team ) {
	gentity_t	*te;

	if (ent == NULL) {
		G_Printf ("Warning:  NULL passed to Team_CaptureFlagSound\n");
		return;
	}

	te = G_TempEntity( ent->s.pos.trBase, EV_GLOBAL_TEAM_SOUND );
	if( team == TEAM_BLUE ) {
		te->s.eventParm = GTS_BLUE_CAPTURE;
	}
	else {
		te->s.eventParm = GTS_RED_CAPTURE;
	}
	te->r.svFlags |= SVF_BROADCAST;
}

void Team_ReturnFlag( int team ) {
	Team_ReturnFlagSound(Team_ResetFlag(team), team);
	if( team == TEAM_FREE ) {
		//PrintMsg(NULL, "The flag has returned!\n" );
	}
	else { //flag should always have team in normal CTF
		//PrintMsg(NULL, "The %s flag has returned!\n", TeamName(team));
		PrintCTFMessage(-1, team, CTFMESSAGE_FLAG_RETURNED);
	}
}

void Team_FreeEntity( gentity_t *ent ) {
	if( ent->item->giTag == PW_REDFLAG ) {
		Team_ReturnFlag( TEAM_RED );
	}
	else if( ent->item->giTag == PW_BLUEFLAG ) {
		Team_ReturnFlag( TEAM_BLUE );
	}
	else if( ent->item->giTag == PW_NEUTRALFLAG ) {
		Team_ReturnFlag( TEAM_FREE );
	}
}

/*
==============
Team_DroppedFlagThink

Automatically set in Launch_Item if the item is one of the flags

Flags are unique in that if they are dropped, the base flag must be respawned when they time out
==============
*/
void Team_DroppedFlagThink(gentity_t *ent) {
	int		team = TEAM_FREE;

	if( ent->item->giTag == PW_REDFLAG ) {
		team = TEAM_RED;
	}
	else if( ent->item->giTag == PW_BLUEFLAG ) {
		team = TEAM_BLUE;
	}
	else if( ent->item->giTag == PW_NEUTRALFLAG ) {
		team = TEAM_FREE;
	}

	Team_ReturnFlagSound( Team_ResetFlag( team ), team );
	// Reset Flag will delete this entity
}


/*
==============
Team_DroppedFlagThink
==============
*/
int Team_TouchOurFlag( gentity_t *ent, gentity_t *other, int team ) {
	int			i;
	gentity_t	*player;
	gclient_t	*cl = other->client;
	int			enemy_flag;

	if (cl->sess.sessionTeam == TEAM_RED) {
		enemy_flag = PW_BLUEFLAG;
	} else {
		enemy_flag = PW_REDFLAG;
	}

	if ( ent->flags & FL_DROPPED_ITEM ) {
		// hey, its not home.  return it by teleporting it back
		//PrintMsg( NULL, "%s" S_COLOR_WHITE " returned the %s flag!\n", 
		//	cl->pers.netname, TeamName(team));
		PrintCTFMessage(other->s.number, team, CTFMESSAGE_PLAYER_RETURNED_FLAG);

		AddScore(other, ent->r.currentOrigin, CTF_RECOVERY_BONUS);
		other->client->pers.teamState.flagrecovery++;
		other->client->pers.teamState.lastreturnedflag = level.time;
		//ResetFlag will remove this entity!  We must return zero
		Team_ReturnFlagSound(Team_ResetFlag(team), team);
		return 0;
	}

	// the flag is at home base.  if the player has the enemy
	// flag, he's just won!
	if (!cl->ps.powerups[enemy_flag])
		return 0; // We don't have the flag
	//PrintMsg( NULL, "%s" S_COLOR_WHITE " captured the %s flag!\n", cl->pers.netname, TeamName(OtherTeam(team)));
	PrintCTFMessage(other->s.number, team, CTFMESSAGE_PLAYER_CAPTURED_FLAG);

	cl->ps.powerups[enemy_flag] = 0;

	teamgame.last_flag_capture = level.time;
	teamgame.last_capture_team = team;

	// Increase the team's score
	AddTeamScore(ent->s.pos.trBase, other->client->sess.sessionTeam, 1);
//	Team_ForceGesture(other->client->sess.sessionTeam);
	//rww - don't really want to do this now. Mainly because performing a gesture disables your upper torso animations until it's done and you can't fire

	other->client->pers.teamState.captures++;
	other->client->rewardTime = level.time + REWARD_SPRITE_TIME;
	other->client->ps.persistant[PERS_CAPTURES]++;

	// other gets another 10 frag bonus
	AddScore(other, ent->r.currentOrigin, CTF_CAPTURE_BONUS);

	//[ExpSys]
	//give player a exp boost for capturing the flag.
	AddSkill(other, 10);
	//[/ExpSys]

	Team_CaptureFlagSound( ent, team );

	// Ok, let's do the player loop, hand out the bonuses
	for (i = 0; i < g_maxclients.integer; i++) {
		qboolean awardedAssist = qfalse;
		player = &g_entities[i];
		if (!player->inuse || !player->client)
			continue;

		if (player->client->sess.sessionTeam !=
			cl->sess.sessionTeam) {
			player->client->pers.teamState.lasthurtcarrier = -5;
		} else if (player->client->sess.sessionTeam ==
			cl->sess.sessionTeam) {
			if (player != other)
				AddScore(player, ent->r.currentOrigin, CTF_TEAM_BONUS);
			// award extra points for capture assists
			if (player->client->pers.teamState.lastreturnedflag + 
				CTF_RETURN_FLAG_ASSIST_TIMEOUT > level.time) {
				AddScore (player, ent->r.currentOrigin, CTF_RETURN_FLAG_ASSIST_BONUS);
				other->client->pers.teamState.assists++;

				player->client->ps.persistant[PERS_ASSIST_COUNT]++;
				player->client->rewardTime = level.time + REWARD_SPRITE_TIME;
				awardedAssist = qtrue;

			} else if (player->client->pers.teamState.lastfraggedcarrier + 
				CTF_FRAG_CARRIER_ASSIST_TIMEOUT > level.time) {
				AddScore(player, ent->r.currentOrigin, CTF_FRAG_CARRIER_ASSIST_BONUS);
				other->client->pers.teamState.assists++;
				player->client->ps.persistant[PERS_ASSIST_COUNT]++;
				player->client->rewardTime = level.time + REWARD_SPRITE_TIME;
				awardedAssist = qtrue;
			}

			// Optional OBP CTF/CTY improvement: give a small assist to teammates who
			// were actually escorting the carrier at the moment of capture.  Keep this
			// modest and cvar-controlled so vanilla scoring can be restored.
			if (!awardedAssist && player != other &&
				player->client->sess.sessionTeam != TEAM_SPECTATOR) {
				qboolean allowEscortAssist = qfalse;
				float escortRadius = 0.0f;

				if (g_gametype.integer == GT_CTF && g_ctfAssistScoring.integer) {
					allowEscortAssist = qtrue;
					escortRadius = g_ctfEscortAssistRadius.value;
				} else if (g_gametype.integer == GT_CTY && g_ctyAssistScoring.integer) {
					allowEscortAssist = qtrue;
					escortRadius = g_ctyEscortAssistRadius.value;
				}

				if (allowEscortAssist) {
					vec3_t escortDelta;

					if (escortRadius < 128.0f) {
						escortRadius = 128.0f;
					} else if (escortRadius > 2048.0f) {
						escortRadius = 2048.0f;
					}

					VectorSubtract(player->r.currentOrigin, other->r.currentOrigin, escortDelta);
					if (VectorLengthSquared(escortDelta) <= escortRadius * escortRadius &&
						trap_InPVS(player->r.currentOrigin, other->r.currentOrigin)) {
						AddScore(player, ent->r.currentOrigin, CTF_ESCORT_CAPTURE_ASSIST_BONUS);
						other->client->pers.teamState.assists++;
						player->client->ps.persistant[PERS_ASSIST_COUNT]++;
						player->client->rewardTime = level.time + REWARD_SPRITE_TIME;
					}
				}
			}
		}
	}
	Team_ResetFlags();

	CalculateRanks();


	return 0; // Do not respawn this automatically
}

int Team_TouchEnemyFlag( gentity_t *ent, gentity_t *other, int team ) {
	gclient_t *cl = other->client;

	//PrintMsg (NULL, "%s" S_COLOR_WHITE " got the %s flag!\n",
	//	other->client->pers.netname, TeamName(team));
	PrintCTFMessage(other->s.number, team, CTFMESSAGE_PLAYER_GOT_FLAG);

	if (team == TEAM_RED)
		cl->ps.powerups[PW_REDFLAG] = INT_MAX; // flags never expire
	else
		cl->ps.powerups[PW_BLUEFLAG] = INT_MAX; // flags never expire

	Team_SetFlagStatus( team, FLAG_TAKEN );

	AddScore(other, ent->r.currentOrigin, CTF_FLAG_BONUS);
	cl->pers.teamState.flagsince = level.time;
	Team_TakeFlagSound( ent, team );

	return -1; // Do not respawn this automatically, but do delete it if it was FL_DROPPED
}

int Pickup_Team( gentity_t *ent, gentity_t *other ) {
	int team;
	gclient_t *cl = other->client;

	// figure out what team this flag is
	if( strcmp(ent->classname, "team_CTF_redflag") == 0 ) {
		team = TEAM_RED;
	}
	else if( strcmp(ent->classname, "team_CTF_blueflag") == 0 ) {
		team = TEAM_BLUE;
	}
	else if( strcmp(ent->classname, "team_CTF_neutralflag") == 0  ) {
		team = TEAM_FREE;
	}
	else {
//		PrintMsg ( other, "Don't know what team the flag is on.\n");
		return 0;
	}
	// GT_CTF
	if( team == cl->sess.sessionTeam) {
		return Team_TouchOurFlag( ent, other, team );
	}
	return Team_TouchEnemyFlag( ent, other, team );
}

/*
===========
Team_GetLocation

Report a location for the player. Uses placed nearby target_location entities
============
*/
gentity_t *Team_GetLocation(gentity_t *ent)
{
	gentity_t		*eloc, *best;
	float			bestlen, len;
	vec3_t			origin;

	best = NULL;
	bestlen = 3*8192.0*8192.0;

	VectorCopy( ent->r.currentOrigin, origin );

	for (eloc = level.locationHead; eloc; eloc = eloc->nextTrain) {
		len = ( origin[0] - eloc->r.currentOrigin[0] ) * ( origin[0] - eloc->r.currentOrigin[0] )
			+ ( origin[1] - eloc->r.currentOrigin[1] ) * ( origin[1] - eloc->r.currentOrigin[1] )
			+ ( origin[2] - eloc->r.currentOrigin[2] ) * ( origin[2] - eloc->r.currentOrigin[2] );

		if ( len > bestlen ) {
			continue;
		}

		if ( !trap_InPVS( origin, eloc->r.currentOrigin ) ) {
			continue;
		}

		bestlen = len;
		best = eloc;
	}

	return best;
}


/*
===========
Team_GetLocation

Report a location for the player. Uses placed nearby target_location entities
============
*/
// Deployed equipment follows gameplay allegiance, not character faction or the
// Singleplayer protagonist's internal red session slot. FREE means owner-only.
int G_EquipmentTeam(const gentity_t *owner)
{
    if (!owner || !owner->client || !BG_IsTeamGametype(g_gametype.integer)) return TEAM_FREE;
    if (!owner->NPC && owner->client->sess.sessionTeam == TEAM_SPECTATOR) return TEAM_FREE;
    if (g_gametype.integer == GT_SINGLEPLAYER && !owner->NPC) return TEAM_BLUE;
    if (owner->NPC || BG_IsCooperativeGametype(g_gametype.integer)) {
        if (owner->client->playerTeam == NPCTEAM_ENEMY) return TEAM_RED;
        if (owner->client->playerTeam == NPCTEAM_PLAYER) return TEAM_BLUE;
        return TEAM_FREE;
    }
    if (owner->client->sess.sessionTeam == TEAM_RED) return TEAM_RED;
    if (owner->client->sess.sessionTeam == TEAM_BLUE) return TEAM_BLUE;
    return TEAM_FREE;
}

static int G_CombatFactionTag( gentity_t *ent )
{
	if ( !ent )
		return -1;

	// Vehicles are neutral unless occupied.
	// When occupied, the vehicle temporarily inherits the pilot's combat identity,
	// so bots/NPCs attack only enemy-piloted vehicles. When the pilot leaves,
	// the vehicle immediately becomes neutral again.
	// Important: some vehicle entities may still have a client struct in MP,
	// so this must happen before any client-based logic.
	if ( ent->m_pVehicle )
	{
		if ( ent->m_pVehicle->m_pPilot )
		{
			gentity_t *pilotEnt = (gentity_t *)ent->m_pVehicle->m_pPilot;
			if ( pilotEnt && pilotEnt->client )
			{
				return G_CombatFactionTag( pilotEnt );
			}
		}

		return -2;
	}

	if ( ent->client && ent->client->NPC_class == CLASS_VEHICLE )
	{
		return -2;
	}

	// Client-less non-vehicle combatants: try to resolve to their owner.
	if ( !ent->client )
	{
		// Some remote entities do not expose direct team data but do set ownerNum.
		if ( ent->r.ownerNum >= 0 && ent->r.ownerNum < MAX_CLIENTS )
		{
			gentity_t *owner = &g_entities[ent->r.ownerNum];
			if ( owner && owner->client )
			{
				return G_CombatFactionTag( owner );
			}
		}

		// Some scripted/placed entities use alliedTeam to indicate who "owns" them.
		// If it's set, map the TEAM_* value to an NPCTEAM bucket.
		if ( ent->alliedTeam )
		{
			switch ( ent->alliedTeam )
			{
			case TEAM_BLUE: return 10000 + (int)NPCTEAM_PLAYER;
			case TEAM_RED:  return 10000 + (int)NPCTEAM_ENEMY;
			case TEAM_FREE: return ent->s.number; // FFA-style unique faction
			default:
				break;
			}
		}

		return -1;
	}

	// Spectators / neutral never participate in combat target selection.
	// Both directions must ignore each other:
	// TEAM_SPECTATOR <-> NPCTEAM_NEUTRAL.
	if ( ent->client->ps.pm_type == PM_SPECTATOR
		|| (ent->client->sess.sessionTeam == TEAM_SPECTATOR &&
		    !(ent->NPC && BG_IsCooperativeGametype(g_gametype.integer)))
		|| ent->client->playerTeam == NPCTEAM_NEUTRAL )
	{
		return -2;
	}

	// Seeker/squadteam entities inherit their activator's faction first.
	// This keeps player/enemy-owned followers from becoming unrelated FREE actors.
	if ( ( ent->client->NPC_class == CLASS_SEEKER || G_IsSquadTeamClass(ent->client->NPC_class) )
		&& ent->originalactivator && ent->originalactivator->client )
	{
		return G_CombatFactionTag( ent->originalactivator );
	}

	if (BG_IsCooperativeGametype(g_gametype.integer)) {
		return ent->client->playerTeam == NPCTEAM_FREE ? ent->s.number :
			10000 + (int)ent->client->playerTeam;
	}

	{
		npcteam_t t = NPCTEAM_FREE;

		// Shared bidirectional combat bridge:
		// TEAM_BLUE      <-> NPCTEAM_PLAYER
		// TEAM_RED       <-> NPCTEAM_ENEMY
		// TEAM_FREE      <-> NPCTEAM_FREE
		// TEAM_SPECTATOR <-> NPCTEAM_NEUTRAL handled above as -2
		if ( ent->client->sess.sessionTeam == TEAM_BLUE
			|| ent->client->playerTeam == NPCTEAM_PLAYER
			|| ent->client->sess.duelTeam == DUELTEAM_DOUBLE )
		{
			t = NPCTEAM_PLAYER;
		}
		else if ( ent->client->sess.sessionTeam == TEAM_RED
			|| ent->client->playerTeam == NPCTEAM_ENEMY
			|| ent->client->sess.duelTeam == DUELTEAM_LONE )
		{
			t = NPCTEAM_ENEMY;
		}
		else if ( ent->client->sess.sessionTeam == TEAM_FREE
			|| ent->client->playerTeam == NPCTEAM_FREE
			|| ent->client->sess.duelTeam == DUELTEAM_FREE )
		{
			t = NPCTEAM_FREE;
		}
		else
		{
			return -1;
		}

		// FFA semantics: TEAM_FREE / NPCTEAM_FREE are NOT one big allied bucket.
		// Each FREE actor is its own faction, so BLUE/RED/PLAYER/ENEMY attack FREE
		// and FREE attacks BLUE/RED/PLAYER/ENEMY.
		if ( t == NPCTEAM_FREE )
		{
			if ( ent->originalactivator && ent->originalactivator->client )
			{
				return G_CombatFactionTag( ent->originalactivator );
			}
			return ent->s.number;
		}

		// Team modes: collapse BLUE/PLAYER and RED/ENEMY into stable buckets.
		return 10000 + (int)t;
	}
}

qboolean G_CombatAllied( gentity_t *ent1, gentity_t *ent2 )
{
	int a = G_CombatFactionTag( ent1 );
	int b = G_CombatFactionTag( ent2 );

	// Neutral/spectator never fights and is never a target.
	// Treat as allied so both bots and NPCs ignore them consistently.
	if ( a == -2 || b == -2 )
		return qtrue;

	if ( a < 0 || b < 0 )
		return qfalse;
	return ( a == b );
}

qboolean G_CombatEnemy( gentity_t *ent1, gentity_t *ent2 )
{
	int a = G_CombatFactionTag( ent1 );
	int b = G_CombatFactionTag( ent2 );

	// Neutral/spectator never fights and is never a target.
	if ( a == -2 || b == -2 )
		return qfalse;

	if ( a < 0 || b < 0 )
		return qfalse;
	return ( a != b );
}

qboolean Team_GetLocationMsg(gentity_t *ent, char *loc, int loclen)
{
	gentity_t *best;

	best = Team_GetLocation( ent );
	
	if (!best)
		return qfalse;

	if (best->count) {
		if (best->count < 0)
			best->count = 0;
		if (best->count > 7)
			best->count = 7;
		Com_sprintf(loc, loclen, "%c%c%s" S_COLOR_WHITE, Q_COLOR_ESCAPE, best->count + '0', best->message );
	} else
		Com_sprintf(loc, loclen, "%s", best->message);

	return qtrue;
}


/*---------------------------------------------------------------------------*/

static gentity_t *G_CTFCarrierForFlagTeam(team_t flagTeam)
{
	int i;
	int flagPowerup;

	if (flagTeam == TEAM_RED)
	{
		flagPowerup = PW_REDFLAG;
	}
	else if (flagTeam == TEAM_BLUE)
	{
		flagPowerup = PW_BLUEFLAG;
	}
	else
	{
		return NULL;
	}

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *ent = &g_entities[i];

		if (!ent->inuse || !ent->client)
		{
			continue;
		}

		if (ent->client->sess.sessionTeam == TEAM_SPECTATOR)
		{
			continue;
		}

		if (ent->client->ps.powerups[flagPowerup])
		{
			return ent;
		}
	}

	return NULL;
}

static gentity_t *G_CTFDroppedFlagForTeam(team_t flagTeam)
{
	gentity_t *flag = NULL;
	const char *classname;

	if (flagTeam == TEAM_RED)
	{
		classname = "team_CTF_redflag";
	}
	else if (flagTeam == TEAM_BLUE)
	{
		classname = "team_CTF_blueflag";
	}
	else
	{
		return NULL;
	}

	while ((flag = G_Find(flag, FOFS(classname), classname)) != NULL)
	{
		if (flag->flags & FL_DROPPED_ITEM)
		{
			return flag;
		}
	}

	return NULL;
}

static float G_CTFObjectiveSpawnScore(gentity_t *spot, team_t team)
{
	float score;
	gentity_t *enemyCarrier;
	gentity_t *ownDroppedFlag;

	if (!spot)
	{
		return -999999.0f;
	}

	/* Small random term preserves some vanilla variation among otherwise equal spots. */
	score = (float)(rand() & 127);

	/* If the enemy has our flag, avoid spawning directly on top of their escape path. */
	enemyCarrier = G_CTFCarrierForFlagTeam(team);
	if (enemyCarrier)
	{
		float dist = Distance(spot->s.origin, enemyCarrier->r.currentOrigin);

		if (dist < 512.0f)
		{
			score -= 5000.0f;
		}
		else if (dist < 1024.0f)
		{
			score -= (1024.0f - dist) * 2.0f;
		}
		else
		{
			if (dist > 4096.0f)
			{
				dist = 4096.0f;
			}
			score += dist * 0.10f;
		}
	}

	/* If our flag is dropped, prefer useful defensive spawns without making it mandatory. */
	ownDroppedFlag = G_CTFDroppedFlagForTeam(team);
	if (ownDroppedFlag)
	{
		float dist = Distance(spot->s.origin, ownDroppedFlag->r.currentOrigin);

		if (dist < 2048.0f)
		{
			score += (2048.0f - dist) * 0.25f;
		}
	}

	return score;
}

/*---------------------------------------------------------------------------*/

/*
================
SelectRandomDeathmatchSpawnPoint

go to a random point that doesn't telefrag
================
*/
#define	MAX_TEAM_SPAWN_POINTS	MAX_CLIENTS
gentity_t *SelectRandomTeamSpawnPoint( int teamstate, team_t team, int siegeClass ) {
	gentity_t	*spot;
	int			count;
	int			fallbackCount;
	int			selection;
	gentity_t	*spots[MAX_TEAM_SPAWN_POINTS];
	gentity_t	*fallbackSpots[MAX_TEAM_SPAWN_POINTS];
	const char	*classnames[2];
	int			classCount = 1;
	int			classPass;
	qboolean	mustBeEnabled = qfalse;

	if (g_gametype.integer == GT_SIEGE)
	{
		if (team == SIEGETEAM_TEAM1)
			classnames[0] = "info_player_siegeteam1";
		else
			classnames[0] = "info_player_siegeteam2";

		mustBeEnabled = qtrue;
	}
	else
	{
		if (team == TEAM_RED)
		{
			classnames[0] = (teamstate == TEAM_BEGIN) ? "team_CTF_redplayer" : "team_CTF_redspawn";
			classnames[1] = "team_CTF_redspawn";
		}
		else if (team == TEAM_BLUE)
		{
			classnames[0] = (teamstate == TEAM_BEGIN) ? "team_CTF_blueplayer" : "team_CTF_bluespawn";
			classnames[1] = "team_CTF_bluespawn";
		}
		else
		{
			return NULL;
		}

		if (teamstate == TEAM_BEGIN && Q_stricmp(classnames[0], classnames[1]))
			classCount = 2;
	}

	fallbackCount = 0;

	for (classPass = 0; classPass < classCount; classPass++)
	{
		int passFallbackCount = 0;
		gentity_t *passFallback[MAX_TEAM_SPAWN_POINTS];

		count = 0;
		spot = NULL;

		while ((spot = G_Find(spot, FOFS(classname), classnames[classPass])) != NULL)
		{
			if (mustBeEnabled && !spot->genericValue1)
				continue;

			if (passFallbackCount < MAX_TEAM_SPAWN_POINTS)
				passFallback[passFallbackCount++] = spot;

			if (SpotWouldTelefrag(spot))
				continue;

			spots[count++] = spot;
			if (count == MAX_TEAM_SPAWN_POINTS)
				break;
		}

		if (count > 0)
			break;

		if (passFallbackCount > 0)
		{
			int i;
			fallbackCount = passFallbackCount;
			for (i = 0; i < passFallbackCount; i++)
				fallbackSpots[i] = passFallback[i];
		}
	}

	if (!count)
	{
		if (fallbackCount > 0)
			return fallbackSpots[rand() % fallbackCount];
		return NULL;
	}

	if (g_gametype.integer == GT_SIEGE && siegeClass >= 0 &&
		bgSiegeClasses[siegeClass].name[0])
	{
		gentity_t *classSpots[MAX_TEAM_SPAWN_POINTS];
		int classSpotCount = 0;
		int i = 0;

		while (i < count)
		{
			if (spots[i] && spots[i]->idealclass && spots[i]->idealclass[0] &&
				!Q_stricmp(spots[i]->idealclass, bgSiegeClasses[siegeClass].name))
			{
				classSpots[classSpotCount++] = spots[i];
			}
			i++;
		}

		if (classSpotCount > 0)
			return classSpots[rand() % classSpotCount];
	}

	if ((g_gametype.integer == GT_CTF && g_ctfSpawnObjectiveAware.integer) ||
		(g_gametype.integer == GT_CTY && g_ctySpawnObjectiveAware.integer))
	{
		int bestIndex = -1;
		float bestScore = -999999.0f;
		int i;

		for (i = 0; i < count; i++)
		{
			float score = G_CTFObjectiveSpawnScore(spots[i], team);

			if (bestIndex < 0 || score > bestScore)
			{
				bestIndex = i;
				bestScore = score;
			}
		}

		if (bestIndex >= 0)
			return spots[bestIndex];
	}

	selection = rand() % count;
	return spots[selection];
}

/*
===========
SelectCTFSpawnPoint

============
*/
gentity_t *SelectCTFSpawnPoint ( team_t team, int teamstate, vec3_t origin, vec3_t angles ) {
	gentity_t	*spot;

	spot = SelectRandomTeamSpawnPoint ( teamstate, team, -1 );

	if (!spot) {
		return SelectSpawnPoint( vec3_origin, origin, angles, team );
	}

	VectorCopy (spot->s.origin, origin);
	origin[2] += 9;
	VectorCopy (spot->s.angles, angles);

	return spot;
}


//[CoOp]
static vec3_t	playerMins = {-15, -15, DEFAULT_MINS_2};
static vec3_t	playerMaxs = {15, 15, DEFAULT_MAXS_2};
extern qboolean CheckforGoodSpawnPoint(vec3_t location, qboolean playersolidcheck);

//checks to see if a certain location would telefrag.
qboolean PointWouldTelefrag( vec3_t point)
{
	int			i, num;
	int			touch[MAX_GENTITIES];
	gentity_t	*hit;
	vec3_t		mins, maxs;

	VectorAdd( point, playerMins, mins );
	VectorAdd( point, playerMaxs, maxs );
	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES );

	for (i=0 ; i<num ; i++) {
		hit = &g_entities[touch[i]];
		if ( hit->client) {
			return qtrue;
		}

	}

	return qfalse;
	/*
	trace_t tr;
	trap_Trace(&tr, point, playerMins, playerMaxs, point, -1, MASK_PLAYERSOLID);
	if(tr.startsolid)
	{
		return qtrue;
	}
	return qfalse;
	*/
}


//checks to see if a certain spawnpoint would telefrag, then scans around it see if it can
//open positions.
qboolean SPSpawnpointCheck( vec3_t spawnloc )
{
	int i;
	vec3_t originalLoc;

	//check first position
	if( CheckforGoodSpawnPoint(spawnloc, qtrue) && !PointWouldTelefrag(spawnloc) )
	{
		return qtrue;
	}

	//save original position
	VectorCopy(spawnloc, originalLoc);

	G_Printf("Default spawnpoint is occuped, checking for nearby safe spots.\n");

	for(i=0; i < 9; i++)
	{
		VectorCopy(originalLoc, spawnloc);

		//add in some location varision
		//012
		//7 3
		//654
		//8 = straight up
		//left/right movement
		if( i == 0 || i > 5 )
		{//left
			spawnloc[0] += 60;
		}
		else if( i > 1 && i < 5 )
		{//right
			spawnloc[0] -= 60;
		}

		//forward/back
		if( i >= 0 && i < 3 )
		{//forward
			spawnloc[1] += 60;
		}
		else if( i < 7 && i > 3 )
		{//backward
			spawnloc[1] -= 60;
		}
		else if( i == 8 )
		{//straight up
			spawnloc[2] += 90;
		}

		if(!CheckforGoodSpawnPoint(spawnloc, qtrue))
		{//bad spot
			continue;
		}

		if( !PointWouldTelefrag(spawnloc) )
		{
			return qtrue;
		}
	}

	return qfalse;
}

//special spawnpoint selection code for CoOp mode.  We need this because SP
//requires you to select the CLOSEST valid spawnpoint and because SP doesn't have enough
//read spawnpoints to start with
gentity_t* SelectSPSpawnPoint(vec3_t origin, vec3_t angles)
{
	gentity_t* spot = NULL;
	gentity_t* bestspot = NULL;
	vec3_t spawnloc, bestspawnloc;
	int bestSeq = 99;
	const char *arrival = G_CampaignArrival();

	if (*arrival) {
		spot = G_Find(NULL, FOFS(targetname), arrival);
		if (spot && spot->classname && !strcmp(spot->classname, "info_player_deathmatch") &&
			spot->genericValue1 == 0) {
			VectorCopy(spot->s.origin, origin);
			if (SPSpawnpointCheck(origin)) {
				origin[2] += 9;
				VectorCopy(spot->s.angles, angles);
				return spot;
			}
		}
		spot = NULL;
	}

	// Iterate over all "info_player_deathmatch" spawn points
	while ((spot = G_Find(spot, FOFS(classname), "info_player_deathmatch")) != NULL)
	{
		VectorCopy(spot->s.origin, spawnloc);

		if (!SPSpawnpointCheck(spawnloc))
		{
			continue;  // Skip if spawn point isn't valid
		}

		// Update best spawn point based on genericValue1
		if (spot->genericValue1 < bestSeq)
		{
			bestspot = spot;
			bestSeq = spot->genericValue1;
			VectorCopy(spawnloc, bestspawnloc);
		}
	}

	// If no valid spot found, fallback to the first spawn point
	if (!bestspot)
	{
		bestspot = G_Find(NULL, FOFS(classname), "info_player_deathmatch");

		if (bestspot) {
			VectorCopy(bestspot->s.origin, bestspawnloc);
		}
		else {
			// If still NULL, trigger error and exit function
			G_Error("SelectSPSpawnPoint couldn't find any spawn points.\n");
			return NULL;
		}
	}

	// Copy best spawn location and angles to the return values
	VectorCopy(bestspawnloc, origin);
	origin[2] += 9;  // Adjust height slightly
	if (bestspot) {
		VectorCopy(bestspot->s.angles, angles);
	}
	else {
		// If bestspot is NULL, set default angles
		angles[0] = angles[1] = angles[2] = 0.0f;
	}

	return bestspot;  // Return the selected spawn point
}

// Cooperative supports both client factions. Honor authored team starts on
// battle maps, while retaining the scripted checkpoint selector on campaign
// maps and as the fallback for maps without faction-specific spawn entities.
gentity_t *SelectSPTeamSpawnPoint(team_t team, int teamstate,
	vec3_t origin, vec3_t angles)
{
	gentity_t *spot;
	const char *teamStart;

	if (G_UsingSPMapProgression() || *G_CampaignArrival() ||
		(team != TEAM_RED && team != TEAM_BLUE)) {
		return SelectSPSpawnPoint(origin, angles);
	}

	spot = SelectRandomTeamSpawnPoint(teamstate, team, -1);
	if (spot) {
		VectorCopy(spot->s.origin, origin);
		origin[2] += 9;
		VectorCopy(spot->s.angles, angles);
		return spot;
	}

	teamStart = team == TEAM_RED ? "info_player_start_red" : "info_player_start_blue";
	if (G_Find(NULL, FOFS(classname), teamStart)) {
		return SelectSpawnPoint(vec3_origin, origin, angles, team);
	}
	return SelectSPSpawnPoint(origin, angles);
}

//[/CoOp]


/*
===========
SelectSiegeSpawnPoint

============
*/
gentity_t *SelectSiegeSpawnPoint ( int siegeClass, team_t team, int teamstate, vec3_t origin, vec3_t angles ) {
	gentity_t	*spot;

	spot = SelectRandomTeamSpawnPoint ( teamstate, team, siegeClass );

	if (!spot) {
		return SelectSpawnPoint( vec3_origin, origin, angles, team );
	}

	VectorCopy (spot->s.origin, origin);
	origin[2] += 9;
	VectorCopy (spot->s.angles, angles);

	return spot;
}

/*---------------------------------------------------------------------------*/

static int QDECL SortClients( const void *a, const void *b ) {
	return *(int *)a - *(int *)b;
}


/*
==================
TeamplayLocationsMessage

Format:
	clientNum location health armor weapon powerups

==================
*/

void TeamplayInfoMessage( gentity_t *ent ) {
	char		entry[1024];
	char		chunk[MAX_STRING_CHARS];
	int			chunkLength;
	int			i, j;
	gentity_t	*player;
	int			totalCount;
	int			chunkCount;
	int			h, a;
	int			clients[TEAM_MAXOVERLAY];

	if ( !ent->client->pers.teamInfo ) {
		return;
	}

	for ( i = 0, totalCount = 0;
		i < level.numConnectedClients && totalCount < TEAM_MAXOVERLAY;
		i++ ) {
		int clientNum = level.sortedClients[i];

		if ( clientNum < 0 || clientNum >= g_maxclients.integer ) {
			continue;
		}
		player = &g_entities[clientNum];
		if ( player->inuse && player->client &&
			player->client->sess.sessionTeam == ent->client->sess.sessionTeam ) {
			clients[totalCount++] = clientNum;
		}
	}

	qsort( clients, totalCount, sizeof(clients[0]), SortClients );
	trap_SendServerCommand( ent - g_entities, va( "tinfo_begin %i", totalCount ) );

	chunk[0] = '\0';
	chunkLength = 0;
	chunkCount = 0;

	for ( i = 0; i < totalCount; i++ ) {
		player = &g_entities[clients[i]];
		h = player->client->ps.stats[STAT_HEALTH];
		a = player->client->ps.stats[STAT_ARMOR];
		if ( h < 0 ) h = 0;
		if ( a < 0 ) a = 0;

		Com_sprintf( entry, sizeof(entry), " %i %i %i %i %i %i",
			clients[i], player->client->pers.teamState.location, h, a,
			player->client->ps.weapon, player->s.powerups );
		j = strlen( entry );

		if ( chunkCount && chunkLength + j > (int)sizeof(chunk) - 64 ) {
			trap_SendServerCommand( ent - g_entities,
				va( "tinfo %i%s", chunkCount, chunk ) );
			chunk[0] = '\0';
			chunkLength = 0;
			chunkCount = 0;
		}
		if ( j >= (int)sizeof(chunk) ) {
			continue;
		}
		memcpy( chunk + chunkLength, entry, j + 1 );
		chunkLength += j;
		chunkCount++;
	}

	if ( chunkCount ) {
		trap_SendServerCommand( ent - g_entities,
			va( "tinfo %i%s", chunkCount, chunk ) );
	}
}

void CheckTeamStatus(void) {
	int i;
	gentity_t *loc, *ent;

	if (level.time - level.lastTeamLocationTime > TEAM_LOCATION_UPDATE_TIME) {

		level.lastTeamLocationTime = level.time;

		for (i = 0; i < g_maxclients.integer; i++) {
			ent = g_entities + i;

			if ( !ent->client )
			{
				continue;
			}

			if ( ent->client->pers.connected != CON_CONNECTED ) {
				continue;
			}

			if (ent->inuse && (ent->client->sess.sessionTeam == TEAM_RED ||	ent->client->sess.sessionTeam == TEAM_BLUE)) {
				loc = Team_GetLocation( ent );
				if (loc)
					ent->client->pers.teamState.location = loc->health;
				else
					ent->client->pers.teamState.location = 0;
			}
		}

		for (i = 0; i < g_maxclients.integer; i++) {
			ent = g_entities + i;

			if ( !ent->client ) {
				continue;
			}

			if ( ent->client->pers.connected != CON_CONNECTED ) {
				continue;
			}

			if (ent->inuse && (ent->client->sess.sessionTeam == TEAM_RED ||	ent->client->sess.sessionTeam == TEAM_BLUE)) {
				TeamplayInfoMessage( ent );
			}
		}
	}
}

/*-----------------------------------------------------------------*/

/*QUAKED team_CTF_redplayer (1 0 0) (-16 -16 -16) (16 16 32)
Only in CTF games.  Red players spawn here at game start.
*/
void SP_team_CTF_redplayer( gentity_t *ent ) {
}


/*QUAKED team_CTF_blueplayer (0 0 1) (-16 -16 -16) (16 16 32)
Only in CTF games.  Blue players spawn here at game start.
*/
void SP_team_CTF_blueplayer( gentity_t *ent ) {
}


/*QUAKED team_CTF_redspawn (1 0 0) (-16 -16 -24) (16 16 32)
potential spawning position for red team in CTF games.
Targets will be fired when someone spawns in on them.
*/
void SP_team_CTF_redspawn(gentity_t *ent) {
}

/*QUAKED team_CTF_bluespawn (0 0 1) (-16 -16 -24) (16 16 32)
potential spawning position for blue team in CTF games.
Targets will be fired when someone spawns in on them.
*/
void SP_team_CTF_bluespawn(gentity_t *ent) {
}


//[AdminSys]
int OBP_PointSpread(void)
{//returns the approprate point spread required to force team balancing based on score
	switch(g_gametype.integer)
	{
	case GT_COOPERATIVE:
	case GT_SINGLEPLAYER:
	case GT_TEAM: //team ffa
		return 5;	//5 team kills.
		break;
	case GT_CTY:
	case GT_CTF:
		return 2;  //two captures?
		break;
	default:
		//we shouldn't be here since the other gametypes don't have teamscores!
		return 1;
		break;
	};
}
//[/AdminSys]



/*
================
G_CTFStalemateHintsThink

Optional, non-gameplay CTF stalemate hinting. This is deliberately short and
throttled so it behaves like a light objective reminder rather than a spammy
HUD replacement.
================
*/
void G_CTFStalemateHintsThink(void)
{
	static int bothFlagsHeldStart = 0;
	static int nextHintTime = 0;
	int staleTime;
	int interval;
	int i;
	qboolean bothFlagsHeld;

	if (g_gametype.integer != GT_CTF || !g_ctfStalemateTimer.integer)
	{
		bothFlagsHeldStart = 0;
		nextHintTime = 0;
		return;
	}

	bothFlagsHeld = (teamgame.redStatus == FLAG_TAKEN &&
		teamgame.blueStatus == FLAG_TAKEN);

	if (!bothFlagsHeld)
	{
		bothFlagsHeldStart = 0;
		nextHintTime = 0;
		return;
	}

	if (!bothFlagsHeldStart)
	{
		bothFlagsHeldStart = level.time;
		return;
	}

	staleTime = g_ctfStalemateTimer.integer;
	if (staleTime < 30)
	{
		staleTime = 30;
	}

	if (level.time - bothFlagsHeldStart < staleTime * 1000)
	{
		return;
	}

	interval = g_ctfStalemateHintInterval.integer;
	if (interval < 15)
	{
		interval = 15;
	}
	else if (interval > 120)
	{
		interval = 120;
	}

	if (nextHintTime > level.time)
	{
		return;
	}

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *ent = &g_entities[i];

		if (!ent->inuse || !ent->client ||
			(ent->r.svFlags & SVF_BOT) ||
			ent->client->sess.sessionTeam == TEAM_SPECTATOR)
		{
			continue;
		}

		trap_SendServerCommand(ent->s.number,
			"cp \"@@@OBP_EVENTS_BOTH_FLAGS_ARE_HELD_ESCORT_CARRIER_OR_RETURN_YOUR_FL_49879B29A5\"");
	}

	nextHintTime = level.time + interval * 1000;
}

/*
================
G_CTYYsalamiriFeedbackThink

Short, state-change-only feedback for CTY/Ysalamiri force suppression.
BG_HasYsalamiri/BG_CanUseFPNow and the force-protection checks handle gameplay;
this only tells human players when their own Force powers became protected/
suppressed or restored.
================
*/
void G_CTYYsalamiriFeedbackThink(void)
{
	static qboolean lastSuppressed[MAX_CLIENTS];
	static int nextFeedbackTime[MAX_CLIENTS];
	int i;

	if (g_gametype.integer != GT_CTY || !g_ctyYsalamiriFeedback.integer)
	{
		for (i = 0; i < MAX_CLIENTS; i++)
		{
			lastSuppressed[i] = qfalse;
			nextFeedbackTime[i] = 0;
		}
		return;
	}

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *ent = &g_entities[i];
		qboolean suppressed;

		if (!ent->inuse || !ent->client ||
			(ent->r.svFlags & SVF_BOT) ||
			ent->client->sess.sessionTeam == TEAM_SPECTATOR ||
			ent->client->ps.stats[STAT_HEALTH] <= 0)
		{
			lastSuppressed[i] = qfalse;
			nextFeedbackTime[i] = 0;
			continue;
		}

		suppressed = BG_HasYsalamiri(g_gametype.integer, &ent->client->ps);
		if (suppressed == lastSuppressed[i])
		{
			continue;
		}

		lastSuppressed[i] = suppressed;

		// Extra guard against pickup/drop spam in the same burst.
		if (nextFeedbackTime[i] > level.time)
		{
			continue;
		}

		trap_SendServerCommand(ent->s.number,
			va("cp \"%s\n\"", suppressed ? "Force suppressed/protected" : "Force restored"));
		nextFeedbackTime[i] = level.time + 3000;
	}
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_team
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_team
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
