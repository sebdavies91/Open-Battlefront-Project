// Campaign mission state and compatibility entities for the cooperative family.
#include "g_local.h"
#include "bg_campaign.h"
#include "g_ICARUScb.h"
#include "g_savegame.h"
#include <limits.h>
#include <errno.h>

extern void G_UpdateCvars(void);
extern void ExitLevel(void);
extern void ICam_Disable(void);

static campaignSaveState_t campaign;
static int campaignPlayer = -1;
static int scriptSkill;
static qboolean changingLevel;
// Completion cannot be saved while its intermission is queued/active. Keep the
// exact authored exit here without changing the checkpoint file layout.
static struct {
	qboolean active, hub;
	char destination[MAX_QPATH], arrival[MAX_QPATH];
	int lightSide;
} campaignNext;
static int videoOwner = -1, videoSerial, videoDeadline, campaignServerTime;
static qboolean videoStarted;
static qboolean preparingCampaign;
static qboolean campaignWorldReady;
static int campaignResultOwner = -1, campaignResultOwnerEnterTime;
static qboolean campaignChoicesPublished;
static struct {
	int owner, enterTime, state, time, ready, pending;
} campaignPublishedChoices;
static void CampaignPublishMissionChoices(int clientNum);
// Profile selection after a checkpoint load is separate from fresh-map setup.
// The saved campaign has already started and its ICARUS tasks must stay intact.
static qboolean checkpointProfilePending;
static qboolean checkpointCinematicSkipPending;
static int checkpointProfileGeneration;
// Keep the saved actor private while the public player is a spectator. Do not
// copy gclient_t/gentity_t: live profile edits can replace model pointers and
// usercmd angles while the menu is open.
static struct {
	qboolean valid, linked, takedamage;
	playerState_t ps;
	entityState_t entityState;
	team_t team;
	spectatorState_t spectatorState;
	int spectatorClient, spectatorTime;
	int contents, clipmask, svFlags, health, allowance;
	vec3_t origin, angles;
	char profile[MAX_FORCE_PROFILE_STRING], saber1[MAX_QPATH], saber2[MAX_QPATH];
} checkpointPlayer;
// World scripts see the private actor, never the free-camera transform. These
// large state buffers are static; no game-frame stack copy is introduced.
static struct {
	qboolean active, takedamage;
	playerState_t ps;
	entityState_t entityState;
	usercmd_t cmd;
	int contents, clipmask, svFlags, health, buttons, oldbuttons, latchedButtons;
	vec3_t origin, angles;
} checkpointWorld;
static qboolean campaignPreparedThinks[MAX_GENTITIES];
static struct {
	gentity_t *point;
	const char *target;
} campaignSpawnTargets[MAX_CLIENTS];

// These are the two asynchronous stages of a map's initial NPC spawns.
void NPC_Spawn_Go(gentity_t *ent);
void NPC_Begin(gentity_t *ent);
void ref_link(gentity_t *ent);
extern qboolean skippingCutscene;
extern char cinematicSkipScript[1024];
extern qboolean in_camera;

static qboolean CampaignEnabled(void)
{
	return BG_IsCooperativeGametype(g_gametype.integer);
}

static qboolean CampaignToken(const char *value)
{
	const unsigned char *p = (const unsigned char *)value;
	if (!p || !*p || strlen(value) >= MAX_QPATH) return qfalse;
	for (; *p; ++p)
		if (*p < 32 || *p == 127 || *p == '"' || *p == '\\' || *p == ';') return qfalse;
	return qtrue;
}

static qboolean CampaignPath(const char *value)
{
	const unsigned char *p = (const unsigned char *)value;
	if (!p || !*p || *p == '/' || strlen(value) >= MAX_QPATH - 12 || strstr(value, "//")) return qfalse;
	for (; *p; ++p)
		if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
			(*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '/')) return qfalse;
	return qtrue;
}

static qboolean CampaignPlayerEligible(int clientNum)
{
	gentity_t *ent;
	if (clientNum < 0 || clientNum >= level.maxclients || clientNum >= MAX_CLIENTS) return qfalse;
	if (g_gametype.integer == GT_SINGLEPLAYER && clientNum != 0) return qfalse;
	ent = &g_entities[clientNum];
	return ent->inuse && ent->client && !ent->NPC && !(ent->r.svFlags & SVF_BOT) &&
		ent->client->pers.connected == CON_CONNECTED &&
		ent->client->sess.sessionTeam != TEAM_SPECTATOR && ent->health > 0;
}

gentity_t *G_CampaignPlayer(void)
{
	int i;
	if (!CampaignEnabled()) return NULL;
	if (checkpointWorld.active && checkpointPlayer.valid) return &g_entities[0];
	if (CampaignPlayerEligible(campaignPlayer)) return &g_entities[campaignPlayer];
	campaignPlayer = -1;
	for (i = 0; i < level.maxclients && i < MAX_CLIENTS; ++i) {
		if (CampaignPlayerEligible(i)) {
			campaignPlayer = i;
			return &g_entities[i];
		}
	}
	return NULL;
}

/* Classified cinematic doubles represent the elected human profile. Their
 * default NPC definition and authored scripts must not grant saber training. */
qboolean G_CampaignPlayerSaberAllowed(const gentity_t *ent)
{
    const gentity_t *player = ent;
    if (!CampaignEnabled() || !ent || !ent->client) return qtrue;
    if (ent->NPC) {
        if (!G_CampaignPlayerDouble(ent)) return qtrue;
        player = G_CampaignPlayer();
    } else if (ent->s.number < 0 || ent->s.number >= level.maxclients ||
        (ent->r.svFlags & SVF_BOT)) return qtrue;
    return player && player->client &&
        player->client->ps.fd.forcePowerLevel[FP_SABER_OFFENSE] > FORCE_LEVEL_0;
}

void G_CampaignRestrictPlayerSaber(gentity_t *ent)
{
    int saber, blade;
    qboolean hadSaber;
    if (G_CampaignPlayerSaberAllowed(ent)) return;
    hadSaber = (ent->client->ps.stats[STAT_WEAPONS] & (1 << WP_SABER)) != 0;
    ent->client->ps.stats[STAT_WEAPONS] &= ~(1 << WP_SABER);
    ent->client->ps.saberHolstered = ent->s.saberHolstered = 2;
    ent->client->ps.saberInFlight = ent->s.saberInFlight = qfalse;
    if (ent->client->ps.weapon == WP_SABER) ent->client->ps.weapon = WP_NONE;
    ent->s.weapon = ent->client->ps.weapon;
    for (saber = 0; saber < MAX_SABERS; ++saber) {
        for (blade = 0; blade < ent->client->saber[saber].numBlades && blade < MAX_BLADES; ++blade) {
            bladeInfo_t *info = &ent->client->saber[saber].blade[blade];
            info->active = qfalse;
            info->length = info->desiredLength = 0;
        }
    }
    if (hadSaber) G_AddEvent(ent, EV_WEAPINVCHANGE, ent->client->ps.stats[STAT_WEAPONS]);
}

int G_CampaignScriptSkill(void)
{
	return scriptSkill;
}

static void CampaignPublishStatus(int clientNum)
{
	int state = campaign.missionVisible ? campaign.missionState : 0;
	const char *status = va("%d %d \"%s\"", state, campaign.missionTime, campaign.missionText);
	trap_SetConfigstring(CS_CAMPAIGN_STATUS, status);
	trap_SendServerCommand(clientNum, va("spMission %s", status));
	CampaignPublishMissionChoices(clientNum);
}

void G_CampaignClearObjectives(void)
{
	if (!CampaignEnabled()) return;
	memset(campaign.objectives, '0', CAMPAIGN_OBJECTIVE_COUNT);
	campaign.objectives[CAMPAIGN_OBJECTIVE_COUNT] = 0;
	trap_SetConfigstring(CS_CAMPAIGN_OBJECTIVES, campaign.objectives);
}

void G_CampaignInit(void)
{
	char expected[MAX_QPATH];
	vmCvar_t difficulty, profileSelecting;
	trap_Cvar_Register(&profileSelecting, "g_campaignProfileSelecting", "0", CVAR_ROM);
	trap_Cvar_Set("ui_campaignRetryPending", "0");
	memset(&campaign, 0, sizeof(campaign));
	campaign.version = CAMPAIGN_STATE_VERSION;
	campaignPlayer = videoOwner = -1;
	campaignResultOwner = -1;
	campaignResultOwnerEnterTime = 0;
	campaignChoicesPublished = qfalse;
	changingLevel = videoStarted = qfalse;
	memset(&campaignNext, 0, sizeof(campaignNext));
	preparingCampaign = qfalse;
	campaignWorldReady = qfalse;
	checkpointProfilePending = qfalse;
	checkpointCinematicSkipPending = qfalse;
	memset(&checkpointPlayer, 0, sizeof(checkpointPlayer));
	memset(&checkpointWorld, 0, sizeof(checkpointWorld));
	checkpointProfileGeneration = trap_Cvar_VariableIntegerValue("sv_serverid") & 0x3fffffff;
	memset(campaignPreparedThinks, 0, sizeof(campaignPreparedThinks));
	memset(campaignSpawnTargets, 0, sizeof(campaignSpawnTargets));
	videoDeadline = 0;
	campaignServerTime = trap_Milliseconds();
	videoSerial = trap_Cvar_VariableIntegerValue("sv_serverid") & 0x3fffffff;
	trap_Cvar_Register(&difficulty, "g_spskill", "1", CVAR_ARCHIVE);
	scriptSkill = difficulty.integer < 0 ? 0 : (difficulty.integer > 2 ? 2 : difficulty.integer);
	trap_Cvar_VariableStringBuffer("mapname", campaign.map, sizeof(campaign.map));
	trap_Cvar_VariableStringBuffer("g_spCarryMap", expected, sizeof(expected));
	if (CampaignEnabled()) {
		G_CampaignClearObjectives();
		if (*expected && !Q_stricmp(expected, campaign.map)) {
			int state = trap_Cvar_VariableIntegerValue("g_spCarryLight");
			trap_Cvar_VariableStringBuffer("g_spCarrySpawn", campaign.arrival, sizeof(campaign.arrival));
			if (state >= 0 && state <= 5) campaign.objectives[0] = '0' + state;
			trap_SetConfigstring(CS_CAMPAIGN_OBJECTIVES, campaign.objectives);
		}
	} else {
		trap_SetConfigstring(CS_CAMPAIGN_OBJECTIVES, "");
	}
	trap_SetConfigstring(CS_CAMPAIGN_STATUS, "");
	trap_Cvar_Set("g_spCarryMap", "");
	trap_Cvar_Set("g_spCarrySpawn", "");
	// Retire any interrupted skip before clearing its engine-side latch.
	G_CampaignStopCinematicSkip();
	trap_Cvar_Set("g_campaignVideo", "0");
	// Profile selection is a spectator state, not a pause of the world.
	trap_Cvar_Set("g_campaignPause", "0");
	trap_Cvar_Set("g_campaignProfileSelecting", CampaignEnabled() ? "1" : "0");
	Rail_Reset();
	G_CampaignScriptInit();
}

qboolean G_CampaignWaitingForPlayer(void)
{
	return CampaignEnabled() && !campaign.started;
}

qboolean G_CampaignCheckpointProfilePending(void)
{
	return g_gametype.integer == GT_SINGLEPLAYER && checkpointProfilePending;
}

static qboolean CampaignCheckpointViewerEligible(int clientNum)
{
	gentity_t *player;
	if (clientNum != 0 || !G_CampaignCheckpointProfilePending() || !checkpointPlayer.valid)
		return qfalse;
	player = &g_entities[0];
	return player->inuse && player->client && !player->NPC &&
		!(player->r.svFlags & SVF_BOT) && player->client->pers.localClient &&
		player->client->pers.connected == CON_CONNECTED && checkpointPlayer.health > 0;
}

qboolean G_CampaignPlayerDouble(const gentity_t *ent)
{
	const char *name;
	int i;
	/* Outcast casts its protagonist doubles as Kyle. These exact authored
	 * map/actor pairs represent the player; Academy's companion Kyle must
	 * keep his own appearance, including actors named fake_kyle. */
	static const struct { const char *map, *actor; } outcastDoubles[] = {
		{ "artus_detention", "fake_kyle" },
		{ "artus_mine", "cinematic4_kyle" },
		{ "artus_mine", "cinematic5_kyle" },
		{ "artus_topside", "cinematic9_kyle" },
		{ "artus_topside", "fake_kyle" },
		{ "bespin_platform", "cinematic22_kyle" },
		{ "bespin_platform", "cinematic23_kyle" },
		{ "bespin_undercity", "kyle_tube" },
		{ "cairn_bay", "cinematic24_kyle" },
		{ "cairn_bay", "cinematic25_kyle" },
		{ "cairn_dock1", "cinematic26_kyle" },
		{ "cairn_dock1", "prison_kyle" },
		{ "doom_comm", "cinematic27_kyle" },
		{ "doom_comm", "cinematic28_kyle" },
		{ "doom_detention", "cinematic29_kyle" },
		{ "doom_detention", "cinematic30_kyle" },
		{ "doom_detention", "cinematic31_kyle" },
		{ "doom_shields", "cinematic32_kyle" },
		{ "doom_shields", "cinematic32a_kyle" },
		{ "jodemo", "hiding_kyle" },
		{ "kejim_base", "cinematic2_kyle" },
		{ "kejim_base", "cinematic3_kyle" },
		{ "kejim_post", "cinematic1_kyle" },
		{ "kejim_post", "ww_fake_kyle" },
		{ "ns_hideout", "cinematic18_kyle" },
		{ "ns_hideout", "cinematic19_kyle" },
		{ "ns_hideout", "cinematic_kyle" },
		{ "ns_starpad", "cinematic20_kyle" },
		{ "ns_starpad", "cinematic21_kyle" },
		{ "ns_starpad", "cockpit_kyle" },
		{ "ns_streets", "cinematic14_kyle" },
		{ "ns_streets", "cinematic15_kyle" },
		{ "ns_streets", "cinematic15_kyle2" },
		{ "ns_streets", "cinematic16_kyle" },
		{ "valley", "cinematic10_kyle" },
		{ "yavin_canyon", "atst_kyle" },
		{ "yavin_courtyard", "fake_end_kyle" },
		{ "yavin_final", "cinematic34_kyle" },
		{ "yavin_final", "cinematic35_kyle" },
		{ "yavin_final", "cinematic36_kyle" },
		{ "yavin_final", "cinematic37_kyle" },
		{ "yavin_final", "illusionkyle" },
		{ "yavin_swamp", "cinematic33_kyle" },
		{ "yavin_temple", "cinematic12_kyle" },
		{ "yavin_trial", "cinematic13_kyle" },
	};
	if (!ent) return qfalse;
	if ((ent->NPC_type && (!Q_stricmp(ent->NPC_type, "player") ||
		!Q_stricmp(ent->NPC_type, "test"))) ||
		(ent->NPC && ent->client && ent->client->NPC_class == CLASS_PLAYER)) return qtrue;
	if (!CampaignEnabled()) return qfalse;
	if ((!ent->NPC_type || (Q_stricmp(ent->NPC_type, "kyle") &&
		Q_stricmp(ent->NPC_type, "kylejk2"))) &&
		(!ent->classname || Q_stricmp(ent->classname, "NPC_Kyle"))) return qfalse;
	/* Spawners name their future actor in NPC_targetname. Spawned and saved
	 * actors retain that identity in script_targetname/targetname. */
	name = ent->NPC_targetname;
	if (!name || !*name) name = ent->script_targetname;
	if (!name || !*name) name = ent->targetname;
	if (!name || !*name) return qfalse;
	for (i = 0; i < (int)(sizeof(outcastDoubles) / sizeof(outcastDoubles[0])); ++i)
		if (!Q_stricmp(campaign.map, outcastDoubles[i].map) &&
			!Q_stricmp(name, outcastDoubles[i].actor)) return qtrue;
	return qfalse;
}

static qboolean CampaignPlayerSetupEntity(const gentity_t *ent)
{
	return G_CampaignPlayerDouble(ent);
}

qboolean G_CampaignDeferPlayerSetupThink(const gentity_t *ent)
{
	// A cinematic double needs the confirmed human's model/loadout. This
	// construction dependency never stops other actors or the world clock.
	return ent && (ent->think == NPC_Spawn_Go || ent->think == NPC_Begin) &&
		CampaignPlayerSetupEntity(ent) && G_CampaignWaitingForPlayer() &&
		!G_CampaignPlayer();
}

static void CampaignPublishCheckpointProfile(int clientNum)
{
	double points;
	int allowance = 0;
	char info[MAX_INFO_STRING];
	gclient_t *client;
	if (g_gametype.integer != GT_SINGLEPLAYER || clientNum != 0 || !g_entities[0].client) return;
	client = g_entities[0].client;
	// Experience is fractional internally; the existing profile budget is an
	// integer. Bound the conversion before putting it on the reliable wire.
	points = client->sess.skillPoints;
	if (points > 0 && points <= INT_MAX) allowance = (int)points;
	if (checkpointProfilePending) allowance = checkpointPlayer.allowance;
	// Publish the actual spectator/playing team without reinitializing the
	// character's model, health or equipment just to update a configstring.
	trap_GetConfigstring(CS_PLAYERS + clientNum, info, sizeof(info));
	if (info[0] && Info_Validate(info)) {
		Info_SetValueForKey(info, "t", va("%d", client->sess.sessionTeam));
		trap_SetConfigstring(CS_PLAYERS + clientNum, info);
	}
	// ui_myteam follows nfr, independently of the CS_PLAYERS team field.
	trap_SendServerCommand(clientNum, va("nfr %d 0 %d", allowance, client->sess.sessionTeam));
	if (checkpointProfilePending)
		trap_SendServerCommand(clientNum, va("spcheckpointprofile 1 %d %d \"%s\" \"%s\" \"%s\"",
			allowance, checkpointProfileGeneration, checkpointPlayer.profile,
			checkpointPlayer.saber1, checkpointPlayer.saber2));
	else
		trap_SendServerCommand(clientNum, va("spcheckpointprofile 0 %d %d",
			allowance, checkpointProfileGeneration));
}

static qboolean CampaignCheckpointHilt(char *out, const char *value, const char *fallback)
{
	const unsigned char *p;
	if (!value || !*value) value = fallback;
	if (!value || !*value || strlen(value) >= MAX_QPATH) return qfalse;
	for (p = (const unsigned char *)value; *p; ++p)
		if (*p <= 32 || *p >= 127 || *p == '"' || *p == '\\' || *p == ';') return qfalse;
	Q_strncpyz(out, value, MAX_QPATH);
	return qtrue;
}

static qboolean CampaignCaptureCheckpointPlayer(gentity_t *player)
{
	gclient_t *client = player->client;
	char info[MAX_INFO_STRING];
	const char *profile;
	const unsigned char *p;
	long rank;
	trap_GetUserinfo(player->s.number, info, sizeof(info));
	if (!Info_Validate(info)) return qfalse;
	profile = Info_ValueForKey(info, "forcepowers");
	if (strlen(profile) >= sizeof(checkpointPlayer.profile)) return qfalse;
	Q_strncpyz(checkpointPlayer.profile, profile, sizeof(checkpointPlayer.profile));
	if (!WP_ForceProfileStructurallyValid(checkpointPlayer.profile)) return qfalse;
	errno = 0;
	rank = strtol(checkpointPlayer.profile, NULL, 10);
	if (errno == ERANGE || rank < 0 || rank > INT_MAX) return qfalse;
	for (p = (const unsigned char *)checkpointPlayer.profile; *p; ++p)
		if (*p <= 32 || *p >= 127) return qfalse;
	if (!CampaignCheckpointHilt(checkpointPlayer.saber1, Info_ValueForKey(info, "saber1"),
		client->sess.saberType[0] ? client->sess.saberType : DEFAULT_SABER) ||
		!CampaignCheckpointHilt(checkpointPlayer.saber2, Info_ValueForKey(info, "saber2"),
		client->sess.saber2Type[0] ? client->sess.saber2Type : "none")) return qfalse;
	if (strlen(checkpointPlayer.profile) + strlen(checkpointPlayer.saber1) +
		strlen(checkpointPlayer.saber2) + 64 >= MAX_STRING_CHARS) return qfalse;
	// Reliable handoff carries the actual saved choices. Local UI/cgame resets
	// cannot replace them with a later death profile or an empty spectator ps.
	checkpointPlayer.ps = client->ps;
	checkpointPlayer.entityState = player->s;
	checkpointPlayer.team = client->sess.sessionTeam;
	checkpointPlayer.spectatorState = client->sess.spectatorState;
	checkpointPlayer.spectatorClient = client->sess.spectatorClient;
	checkpointPlayer.spectatorTime = client->sess.spectatorTime;
	checkpointPlayer.linked = player->r.linked;
	checkpointPlayer.contents = player->r.contents;
	checkpointPlayer.clipmask = player->clipmask;
	checkpointPlayer.svFlags = player->r.svFlags;
	checkpointPlayer.takedamage = player->takedamage;
	checkpointPlayer.health = player->health;
	checkpointPlayer.allowance = client->sess.skillPoints > 0 && client->sess.skillPoints <= INT_MAX
		? (int)client->sess.skillPoints : 0;
	VectorCopy(player->r.currentOrigin, checkpointPlayer.origin);
	VectorCopy(player->r.currentAngles, checkpointPlayer.angles);
	checkpointPlayer.valid = qtrue;
	return qtrue;
}

static void CampaignClearCheckpointFeedback(gentity_t *player)
{
	playerState_t *ps = &player->client->ps;
	// Changing to spectator must not rewind event counters and replay old shots,
	// ability sounds or damage when the saved player returns. New events from
	// the confirmed loadout are appended after this reset and remain visible.
	ps->eventSequence = ps->entityEventSequence = checkpointPlayer.ps.eventSequence;
	memset(ps->events, 0, sizeof(ps->events));
	memset(ps->eventParms, 0, sizeof(ps->eventParms));
	ps->externalEvent = ps->externalEventParm = ps->externalEventTime = 0;
	ps->damageEvent = checkpointPlayer.ps.damageEvent;
	ps->damageCount = ps->damageYaw = ps->damagePitch = ps->damageType = 0;
	player->s.event = player->s.eventParm = 0;
}

static void CampaignHoldCheckpointPlayer(gentity_t *player)
{
	gclient_t *client = player->client;
	// A fresh spectator snapshot exposes none of the checkpoint's old weapon,
	// Force/item effects, zoom, mounted weapon or vehicle view. Their saved
	// state remains available for proper shutdown/application when Join succeeds.
	memset(&client->ps, 0, sizeof(client->ps));
	memcpy(client->ps.persistant, checkpointPlayer.ps.persistant, sizeof(client->ps.persistant));
	client->ps.clientNum = player->s.number;
	client->ps.pm_type = PM_SPECTATOR;
	client->ps.pm_flags = PMF_RESPAWNED;
	client->ps.persistant[PERS_TEAM] = TEAM_SPECTATOR;
	client->ps.commandTime = level.time;
	client->ps.ping = checkpointPlayer.ps.ping;
	client->ps.weapon = WP_NONE;
	client->ps.groundEntityNum = ENTITYNUM_NONE;
	client->ps.rocketLockIndex = ENTITYNUM_NONE;
	client->ps.genericEnemyIndex = -1;
	client->ps.fd.forceGripEntityNum = ENTITYNUM_NONE;
	// First-person camera code treats zero health as a death view even for a
	// spectator. Match the normal living spectator camera without granting gear.
	client->ps.stats[STAT_HEALTH] = client->ps.stats[STAT_MAX_HEALTH] = 100;
	client->ps.viewheight = DEFAULT_VIEWHEIGHT;
	client->ps.speed = client->ps.basespeed = 400;
	// Keep this bit until G_ApplyCheckpointProfile toggles it on explicit Join.
	client->ps.eFlags = checkpointPlayer.ps.eFlags & EF_TELEPORT_BIT;
	VectorCopy(checkpointPlayer.ps.origin, client->ps.origin);
	VectorCopy(checkpointPlayer.ps.viewangles, client->ps.viewangles);
	client->sess.sessionTeam = TEAM_SPECTATOR;
	client->sess.spectatorState = SPECTATOR_FREE;
	client->sess.spectatorClient = 0;
	client->sess.spectatorTime = level.time;
	if (player->r.linked) trap_UnlinkEntity(player);
	player->r.contents = 0;
	player->r.svFlags |= SVF_NOCLIENT;
	player->clipmask = 0;
	player->takedamage = qfalse;
	memset(&player->s, 0, sizeof(player->s));
	player->s.number = player->s.clientNum = client->ps.clientNum;
	player->s.eType = ET_INVISIBLE;
	player->s.eFlags = client->ps.eFlags;
	// The resident client still has its live mouse angles, not the raw input
	// serialized at the checkpoint. Rebase the free camera to its saved heading
	// using the current connection command before the first spectator move.
	trap_GetUsercmd(player->s.number, &client->pers.cmd);
	SetClientViewAngle(player, checkpointPlayer.ps.viewangles);
	CampaignClearCheckpointFeedback(player);
}

static void CampaignRestoreCheckpointPlayer(gentity_t *player)
{
	gclient_t *client = player->client;
	// Restore only captured actor state; retain current userinfo, model pointers
	// and raw commands so profile edits and view-angle rebasing remain valid.
	client->ps = checkpointPlayer.ps;
	player->s = checkpointPlayer.entityState;
	client->sess.sessionTeam = checkpointPlayer.team;
	client->playerTeam = player->s.teamowner = NPCTEAM_PLAYER;
	client->enemyTeam = NPCTEAM_ENEMY;
	client->sess.spectatorState = checkpointPlayer.spectatorState;
	client->sess.spectatorClient = checkpointPlayer.spectatorClient;
	client->sess.spectatorTime = checkpointPlayer.spectatorTime;
	player->r.contents = checkpointPlayer.contents;
	player->clipmask = checkpointPlayer.clipmask;
	player->r.svFlags = checkpointPlayer.svFlags;
	player->takedamage = checkpointPlayer.takedamage;
	player->health = checkpointPlayer.health;
	VectorCopy(checkpointPlayer.origin, player->r.currentOrigin);
	VectorCopy(checkpointPlayer.angles, player->r.currentAngles);
	CampaignClearCheckpointFeedback(player);
	// Relinking is deferred until the new profile has been accepted.
}

qboolean G_CampaignPrivateCheckpointPlayer(const gentity_t *ent)
{
	return checkpointWorld.active && ent == &g_entities[0];
}

static qboolean CampaignCheckpointPositionClear(const gentity_t *player, const vec3_t origin, int mask)
{
	trace_t trace;
	trap_Trace(&trace, origin, player->r.mins, player->r.maxs, origin, player->s.number, mask);
	return !trace.startsolid && !trace.allsolid && trace.fraction >= 1.0f;
}

qboolean G_CampaignSetPrivateCheckpointSolid(gentity_t *ent, qboolean solid)
{
	if (!G_CampaignPrivateCheckpointPlayer(ent)) return qfalse;
	if (solid) {
		// Keep the normal solidification retry without temporarily exposing a
		// BODY to other callbacks in this live world frame.
		if (!CampaignCheckpointPositionClear(ent, ent->r.currentOrigin, CONTENTS_BODY)) return qfalse;
		checkpointPlayer.contents = CONTENTS_BODY;
		checkpointPlayer.clipmask |= CONTENTS_BODY;
	} else {
		checkpointPlayer.contents = (ent->s.eFlags & EF_NODRAW) ? 0 : CONTENTS_CORPSE;
		if (ent->NPC) checkpointPlayer.clipmask &= ~CONTENTS_BODY;
	}
	checkpointPlayer.linked = qtrue;
	return qtrue;
}

void G_CampaignSetPrivateCheckpointContents(gentity_t *ent, int contents)
{
	if (G_CampaignPrivateCheckpointPlayer(ent)) checkpointPlayer.contents = contents;
}

void G_CampaignSetPrivateCheckpointNoClient(gentity_t *ent, qboolean noClient)
{
	if (!G_CampaignPrivateCheckpointPlayer(ent)) return;
	if (noClient) checkpointPlayer.svFlags |= SVF_NOCLIENT;
	else checkpointPlayer.svFlags &= ~SVF_NOCLIENT;
	ent->r.svFlags |= SVF_NOCLIENT;
}

qboolean G_CampaignBeginCheckpointWorld(void)
{
	gentity_t *player = &g_entities[0];
	gclient_t *client = player->client;
	if (checkpointWorld.active || !G_CampaignCheckpointProfilePending() ||
		!checkpointPlayer.valid || !player->inuse || !client ||
		client->pers.connected != CON_CONNECTED || client->sess.sessionTeam != TEAM_SPECTATOR ||
		client->ps.pm_type != PM_SPECTATOR || trap_Cvar_VariableIntegerValue("g_campaignLoading")) return qfalse;
	checkpointWorld.ps = client->ps;
	checkpointWorld.entityState = player->s;
	checkpointWorld.cmd = client->pers.cmd;
	checkpointWorld.contents = player->r.contents;
	checkpointWorld.clipmask = player->clipmask;
	checkpointWorld.svFlags = player->r.svFlags;
	checkpointWorld.takedamage = player->takedamage;
	checkpointWorld.health = player->health;
	checkpointWorld.buttons = client->buttons;
	checkpointWorld.oldbuttons = client->oldbuttons;
	checkpointWorld.latchedButtons = client->latched_buttons;
	VectorCopy(player->r.currentOrigin, checkpointWorld.origin);
	VectorCopy(player->r.currentAngles, checkpointWorld.angles);
	client->ps = checkpointPlayer.ps;
	client->ps.persistant[PERS_TEAM] = TEAM_SPECTATOR;
	player->s = checkpointPlayer.entityState;
	player->health = checkpointPlayer.health;
	VectorCopy(checkpointPlayer.origin, player->r.currentOrigin);
	VectorCopy(checkpointPlayer.angles, player->r.currentAngles);
	// This is an actor view for ROFF/ICARUS and script references, not a joined
	// body. Free-camera input must not drive a saved vehicle or weapon either.
	if (player->r.linked) trap_UnlinkEntity(player);
	player->r.contents = player->clipmask = 0;
	player->r.svFlags = checkpointPlayer.svFlags | SVF_NOCLIENT;
	player->takedamage = qfalse;
	memset(&client->pers.cmd, 0, sizeof(client->pers.cmd));
	client->pers.cmd.serverTime = level.time;
	client->pers.cmd.weapon = client->ps.weapon;
	client->buttons = client->oldbuttons = client->latched_buttons = 0;
	checkpointWorld.active = qtrue;
	return qtrue;
}

void G_CampaignEndCheckpointWorld(void)
{
	gentity_t *player = &g_entities[0];
	gclient_t *client = player->client;
	int actorTeam;
	if (!checkpointWorld.active) return;
	actorTeam = checkpointPlayer.ps.persistant[PERS_TEAM];
	checkpointPlayer.ps = client->ps;
	checkpointPlayer.ps.persistant[PERS_TEAM] = actorTeam;
	checkpointPlayer.entityState = player->s;
	checkpointPlayer.health = player->health;
	checkpointPlayer.svFlags = (player->r.svFlags & ~SVF_NOCLIENT) |
		(checkpointPlayer.svFlags & SVF_NOCLIENT);
	VectorCopy(player->r.currentOrigin, checkpointPlayer.origin);
	VectorCopy(player->r.currentAngles, checkpointPlayer.angles);
	// Do not capture spectator participation flags into the saved actor. Any
	// script that linked it is retired before snapshots expose the camera.
	if (player->r.linked) trap_UnlinkEntity(player);
	client->ps = checkpointWorld.ps;
	player->s = checkpointWorld.entityState;
	client->pers.cmd = checkpointWorld.cmd;
	client->sess.sessionTeam = TEAM_SPECTATOR;
	player->r.contents = checkpointWorld.contents;
	player->clipmask = checkpointWorld.clipmask;
	player->r.svFlags = checkpointWorld.svFlags;
	player->takedamage = checkpointWorld.takedamage;
	player->health = checkpointWorld.health;
	client->buttons = checkpointWorld.buttons;
	client->oldbuttons = checkpointWorld.oldbuttons;
	client->latched_buttons = checkpointWorld.latchedButtons;
	VectorCopy(checkpointWorld.origin, player->r.currentOrigin);
	VectorCopy(checkpointWorld.angles, player->r.currentAngles);
	checkpointWorld.active = qfalse;
}

qboolean G_CampaignBeginCheckpointProfile(void)
{
	gentity_t *player = &g_entities[0];
	if (g_gametype.integer != GT_SINGLEPLAYER || level.maxclients != 1 ||
		!campaign.started || !player->inuse || !player->client || player->NPC ||
		(player->r.svFlags & SVF_BOT) || !player->client->pers.localClient ||
		player->client->pers.connected != CON_CONNECTED) return qfalse;
	if (checkpointProfilePending) {
		// A repeated request must not capture the spectator over the checkpoint
		// or reset menu edits. Spectators are deliberately not campaign players.
		if (!checkpointPlayer.valid || player->client->sess.sessionTeam != TEAM_SPECTATOR) return qfalse;
	} else {
		if (!CampaignPlayerEligible(0)) return qfalse;
		if (!CampaignCaptureCheckpointPlayer(player)) return qfalse;
		checkpointProfilePending = qtrue;
		checkpointProfileGeneration = (checkpointProfileGeneration & 0x3fffffff) + 1;
		CampaignHoldCheckpointPlayer(player);
	}
	trap_Cvar_Set("g_campaignPause", "0");
	trap_Cvar_Set("g_campaignProfileSelecting", "1");
	CampaignPublishCheckpointProfile(0);
	return qtrue;
}

qboolean G_CampaignConfirmCheckpointProfile(gentity_t *player)
{
	gclient_t *client;
	int consumedCommandTime;
	vec3_t spectatorOrigin, spectatorAngles, spectatorVelocity;
	int spectatorDeltaAngles[3];
	if (checkpointWorld.active || !G_CampaignCheckpointProfilePending() || player != &g_entities[0] ||
		!checkpointPlayer.valid || !player->inuse || !player->client || player->NPC ||
		(player->r.svFlags & SVF_BOT) || !player->client->pers.localClient ||
		player->client->pers.connected != CON_CONNECTED ||
		player->client->sess.sessionTeam != TEAM_SPECTATOR ||
		player->client->ps.pm_type != PM_SPECTATOR ||
		trap_Cvar_VariableIntegerValue("g_campaignLoading")) return qfalse;
	if (checkpointPlayer.linked && (checkpointPlayer.contents & CONTENTS_BODY) &&
		!player->client->noclip && checkpointPlayer.ps.pm_type != PM_NOCLIP &&
		!CampaignCheckpointPositionClear(player, checkpointPlayer.origin,
			checkpointPlayer.clipmask | CONTENTS_BODY)) {
		trap_Cvar_Set("ui_spSaveStatus", "Checkpoint position is occupied. Try Join again.");
		return qfalse;
	}
	consumedCommandTime = player->client->ps.commandTime;
	VectorCopy(player->client->ps.origin, spectatorOrigin);
	VectorCopy(player->client->ps.viewangles, spectatorAngles);
	VectorCopy(player->client->ps.velocity, spectatorVelocity);
	memcpy(spectatorDeltaAngles, player->client->ps.delta_angles, sizeof(spectatorDeltaAngles));
	// Only explicit Join restores the saved actor. ClientSpawn and SetTeam
	// would relocate it, clear saved state, and restart its script tasks.
	// Menu settings may change while the world continues behind the profile.
	// Apply the current rules before validating the selected equipment.
	G_UpdateCvars();
	CampaignRestoreCheckpointPlayer(player);
	if (!G_ApplyCheckpointProfile(player)) {
		CampaignHoldCheckpointPlayer(player);
		if (consumedCommandTime > player->client->ps.commandTime)
			player->client->ps.commandTime = consumedCommandTime;
		// A rejected profile leaves the camera where the spectator put it.
		VectorCopy(spectatorOrigin, player->client->ps.origin);
		VectorCopy(spectatorOrigin, player->r.currentOrigin);
		VectorCopy(spectatorOrigin, player->s.origin);
		VectorCopy(spectatorAngles, player->client->ps.viewangles);
		VectorCopy(spectatorAngles, player->s.angles);
		VectorCopy(spectatorVelocity, player->client->ps.velocity);
		memcpy(player->client->ps.delta_angles, spectatorDeltaAngles, sizeof(spectatorDeltaAngles));
		CampaignPublishCheckpointProfile(0);
		return qfalse;
	}
	client = player->client;
	client->pers.cmd.buttons = client->pers.cmd.generic_cmd = 0;
	client->pers.cmd.forwardmove = client->pers.cmd.rightmove = client->pers.cmd.upmove = 0;
	client->pers.cmd.weapon = client->ps.weapon;
	// The free spectator camera uses its own input clock while the world runs.
	// The transport resets its command history on this authoritative
	// spectator-to-player transition, so gameplay uses the current world clock.
	client->pers.cmd.serverTime = client->ps.commandTime = level.time;
	client->buttons = client->oldbuttons = client->latched_buttons = 0;
	client->lastCmdTime = level.time;
	client->ps.pm_flags |= PMF_RESPAWNED;
	if (checkpointPlayer.linked) trap_LinkEntity(player);
	checkpointProfilePending = qfalse;
	checkpointCinematicSkipPending = qfalse;
	memset(&checkpointPlayer, 0, sizeof(checkpointPlayer));
	trap_Cvar_Set("g_campaignPause", "0");
	trap_Cvar_Set("g_campaignProfileSelecting", "0");
	trap_Cvar_Set("ui_spSaveStatus", "Checkpoint resumed.");
	CampaignPublishCheckpointProfile(0);
	return qtrue;
}

void G_CampaignDeferSpawn(gentity_t *ent)
{
	if (!ent) return;
	if (G_CampaignPreparingActors() || (G_CampaignWaitingForPlayer() &&
		CampaignPlayerSetupEntity(ent))) {
		ent->campaignBehaviorPending |= 1u << BSET_SPAWN;
	} else if (G_ActivateBehavior(ent, BSET_SPAWN) && ent->NPC) {
		trap_ICARUS_MaintainTaskManager(ent->s.number);
	}
}

qboolean G_CampaignDeferBehavior(gentity_t *ent, int bset)
{
	if (!G_CampaignWaitingForPlayer() || !ent || bset < 0 || bset >= NUM_BSETS) return qfalse;
	if (!G_CampaignPreparingActors() && !CampaignPlayerSetupEntity(ent)) return qfalse;
	ent->campaignBehaviorPending |= 1u << bset;
	return qtrue;
}

qboolean G_CampaignPreparingActors(void)
{
	// ClientSpawn makes the first human eligible before its initial ClientThink
	// touches map triggers, and before G_CampaignBegin/NPC_Player preparation.
	// Re-arm the actor gate for that entire Join interval. Ordinary world/NPC
	// scripts remain live while only spectators or bots are present.
	return G_CampaignWaitingForPlayer() &&
		(!campaignWorldReady || preparingCampaign || G_CampaignPlayer() != NULL);
}

void G_CampaignBegin(gentity_t *player)
{
	if (!CampaignEnabled() || !player || campaign.started || player != G_CampaignPlayer()) return;
	if (preparingCampaign) return;
	preparingCampaign = qtrue;
	trap_Cvar_Set("g_campaignPause", "0");
	trap_Cvar_Set("g_campaignProfileSelecting", "0");
	// Ordinary map-start actors are already being prepared. Do not clear the
	// per-map preparation progress on Join (or on a replacement human joining).
	// Only the player's cinematic doubles and actual spawn targets wait for Join.
	UpdatePlayerScriptTarget();
}

qboolean G_CampaignDeferSpawnTargets(gentity_t *player, gentity_t *point)
{
	int clientNum;
	if (!G_CampaignWaitingForPlayer()) return qfalse;
	if (!player || !player->client) return qtrue;
	clientNum = player->s.number;
	if (clientNum < 0 || clientNum >= level.maxclients || clientNum >= MAX_CLIENTS) return qtrue;
	// Spectators and bots cannot start a campaign. Remember the target as well
	// as the entity so an initializer cannot free/reuse the slot underneath us.
	campaignSpawnTargets[clientNum].point = CampaignPlayerEligible(clientNum) ? point : NULL;
	campaignSpawnTargets[clientNum].target = point ? point->target : NULL;
	return qtrue;
}

// Finish the ordinary initial NPC associations before opening scripts refer to
// them. Only cinematic doubles need the human's confirmed model and loadout.
static qboolean CampaignEarlySetupThink(const gentity_t *ent)
{
	if (ent->think == ref_link) return qtrue;
	if (ent->think != NPC_Spawn_Go && ent->think != NPC_Begin) return qfalse;
	return !G_CampaignDeferPlayerSetupThink(ent);
}

static void CampaignReleaseBehaviors(qboolean includePlayer)
{
	int i;
	for (i = 0; i < level.num_entities; ++i) {
		gentity_t *ent = &g_entities[i];
		unsigned int pending = ent->campaignBehaviorPending;
		int bset;
		if (!includePlayer && CampaignPlayerSetupEntity(ent)) continue;
		ent->campaignBehaviorPending = 0;
		if (!ent->inuse) continue;
		for (bset = 0; bset < NUM_BSETS && ent->inuse; ++bset)
			if (pending & (1u << bset)) G_ActivateBehavior(ent, bset);
	}
}

void G_CampaignPrepareFrame(void)
{
	unsigned int processed[(MAX_GENTITIES + 31) / 32] = {0};
	qboolean joined;
	int i, next;
	// A native load may run loading frames before the saved entities replace
	// the BSP entities. Never create fresh NPCs during that interval.
	if (!G_CampaignWaitingForPlayer() || G_CampaignCheckpointProfilePending() ||
		trap_Cvar_VariableIntegerValue("g_campaignLoading")) return;
	if (preparingCampaign && !G_CampaignPlayer()) {
		preparingCampaign = qfalse;
		// Release ordinary behaviors held during an abandoned Join after any
		// outstanding initial NPC_Begin completes; keep existing actors intact.
		campaignWorldReady = qfalse;
		memset(campaignSpawnTargets, 0, sizeof(campaignSpawnTargets));
		trap_Cvar_Set("g_campaignPause", "0");
		trap_Cvar_Set("g_campaignProfileSelecting", "1");
	}
	joined = preparingCampaign;

	// Preserve the original order of overdue setup callbacks:
	// reference tags must link before their temporary info_null targets are
	// freed. Give ordinary entities one initial callback; leave their recurring
	// successors to normal gameplay. NPC creation has a second, separate Begin
	// stage, which must finish its first attempt before opening scripts run.
	// Established actors continue through the ordinary world loop afterward.
	for (;;) {
		next = -1;
		for (i = MAX_CLIENTS; i < level.num_entities; ++i) {
			gentity_t *ent = &g_entities[i];
			if ((processed[i >> 5] & (1u << (i & 31))) || !ent->inuse || !ent->think || ent->nextthink <= 0 ||
				ent->nextthink > level.time ||
				(ent->NPC && (ent->think != NPC_Begin || ent->campaignSpawnBlocked))) continue;
			if (!joined && !CampaignEarlySetupThink(ent)) continue;
			if (campaignPreparedThinks[i] && ent->think != NPC_Spawn_Go && ent->think != NPC_Begin) continue;
			if (next < 0 || ent->nextthink < g_entities[next].nextthink) next = i;
		}
		if (next < 0) break;
		processed[next >> 5] |= 1u << (next & 31);
		// A spawner may free its slot; don't mark a future entity in that slot
		// as having completed an ordinary setup callback.
		if (g_entities[next].think != NPC_Spawn_Go && g_entities[next].think != NPC_Begin &&
			g_entities[next].think != ref_link) campaignPreparedThinks[next] = qtrue;
		g_entities[next].nextthink = 0;
		g_entities[next].think(&g_entities[next]);
	}

	// A spawner is not an actor yet: NPC_Begin installs its ICARUS association
	// on the following frame. Missing affect recipients are discarded by the
	// interpreter, so never release an opening script between these stages.
	for (i = MAX_CLIENTS; i < level.num_entities; ++i) {
		gentity_t *ent = &g_entities[i];
		if (ent->inuse && ent->nextthink > 0 && !G_CampaignDeferPlayerSetupThink(ent) &&
			(ent->think == NPC_Spawn_Go || ent->think == ref_link ||
			 (ent->think == NPC_Begin && !ent->campaignSpawnBlocked))) return;
	}
	// Ordinary world scripts do not wait for profile selection. Keep only the
	// player double's construction and actual player spawn targets for Join.
	if (!campaignWorldReady) {
		campaignWorldReady = qtrue;
		CampaignReleaseBehaviors(qfalse);
	}
	if (!joined) return;
	preparingCampaign = qfalse;
	campaign.started = qtrue;
	trap_Cvar_Set("g_campaignProfileSelecting", "0");
	UpdatePlayerScriptTarget();
	G_CampaignRequestAutosave();
	CampaignReleaseBehaviors(qtrue);
	for (i = 0; i < level.maxclients && i < MAX_CLIENTS; ++i) {
		gentity_t *point = campaignSpawnTargets[i].point;
		const char *target = campaignSpawnTargets[i].target;
		campaignSpawnTargets[i].point = NULL;
		campaignSpawnTargets[i].target = NULL;
		if (point && point->inuse && point->target == target && CampaignPlayerEligible(i))
			G_UseSpawnPointTargets(&g_entities[i], point);
	}
}

int G_CampaignLightSide(void)
{
	if (!CampaignEnabled()) return 0;
	return (campaign.objectives[0] - '0') / 2;
}

qboolean G_CampaignObjective(const char *key, int op)
{
	int i;
	if (!CampaignEnabled() || !key || !*key) return qfalse;
	for (i = 0; i < CAMPAIGN_OBJECTIVE_COUNT; ++i) {
		int old, state;
		if (Q_stricmp(key, campaignObjectives[i])) continue;
		old = campaign.objectives[i] - '0';
		state = old;
		switch (op) {
		case 1: state = 1; break;
		case 2: state = old & ~1; break;
		case 3: case 5: state = 2 | (old & 1); break;
		case 4: state = 4 | (old & 1); break;
		default: return qfalse;
		}
		if (state != old) {
			campaign.objectives[i] = '0' + state;
			trap_SetConfigstring(CS_CAMPAIGN_OBJECTIVES, campaign.objectives);
			if ((state & 1) && op != 5)
				trap_SendServerCommand(-1, va("spObjective %d %d", i, state / 2));
		}
		return qtrue;
	}
	G_Printf("Campaign: unknown objective %s\n", key);
	return qfalse;
}

static void CampaignEndVideo(void)
{
	checkpointCinematicSkipPending = qfalse;
	if (videoOwner >= 0) trap_SendServerCommand(-1, va("spVideoStop %d", videoSerial));
	videoOwner = -1;
	videoDeadline = 0;
	videoStarted = qfalse;
	trap_Cvar_Set("g_campaignVideo", "0");
	trap_Cvar_Set("g_campaignPause", "0");
}

static void CampaignRecordMapComplete(void)
{
	char completed[2048], check[2048];
	const char *cursor;
	int i;
	trap_Cvar_VariableStringBuffer("tiers_complete", completed, sizeof(completed));
	Q_strncpyz(check, completed, sizeof(check));
	// Native saves use pipes; accept both that format and whitespace lists.
	for (i = 0; check[i]; ++i) if (check[i] == '|') check[i] = ' ';
	cursor = check;
	while (cursor) {
		const char *token = COM_Parse(&cursor);
		if (!*token) break;
		if (!Q_stricmp(token, campaign.map)) return;
	}
	if (strlen(completed) + strlen(campaign.map) + 2 >= sizeof(completed)) return;
	if (*completed) Q_strcat(completed, sizeof(completed), " ");
	Q_strcat(completed, sizeof(completed), campaign.map);
	trap_Cvar_Set("tiers_complete", completed);
}

/* Mission-menu progression uses the ordered campaign arena, not the native
 * Academy tier picker or the multiplayer nextmap rotation (which may wrap or
 * select another gametype). Keep the original file order and current mode. */
static qboolean CampaignNextArenaMap(char destination[MAX_QPATH])
{
    char data[MAX_ARENAS_TEXT], map[MAX_QPATH], type[MAX_TOKEN_CHARS];
    const char *cursor, *token, *fallbackAnchor = NULL;
    char fallbackDestination[MAX_QPATH] = "";
    fileHandle_t file = 0;
    int size;
    qboolean found = qfalse, foundFallback = qfalse;
    destination[0] = 0;
    /* The original Hoth/Vjun exits visit Academy story-only maps that are not
     * listed in coop.arena. Continue from their preceding listed map. */
    if (!Q_stricmp(campaign.map, "academy3")) fallbackAnchor = "hoth3";
    else if (!Q_stricmp(campaign.map, "academy5")) fallbackAnchor = "vjun3";
    size = trap_FS_FOpenFile("scripts/coop.arena", &file, FS_READ);
    if (!file || size <= 0 || size >= (int)sizeof(data)) {
        if (file) trap_FS_FCloseFile(file);
        return qfalse;
    }
    trap_FS_Read(data, size, file);
    trap_FS_FCloseFile(file);
    data[size] = 0;
    cursor = data;
    while (*(token = COM_Parse(&cursor))) {
        if (strcmp(token, "{")) return qfalse;
        map[0] = type[0] = 0;
        for (;;) {
            char key[MAX_TOKEN_CHARS];
            token = COM_Parse(&cursor);
            if (!*token) return qfalse;
            if (!strcmp(token, "}")) break;
            Q_strncpyz(key, token, sizeof(key));
            token = COM_Parse(&cursor);
            if (!*token || !strcmp(token, "{") || !strcmp(token, "}")) return qfalse;
            if (!Q_stricmp(key, "map")) {
                if (!CampaignPath(token)) return qfalse;
                Q_strncpyz(map, token, sizeof(map));
            } else if (!Q_stricmp(key, "type")) {
                Q_strncpyz(type, token, sizeof(type));
            }
        }
        if (!*map || !(BG_GetArenaTypeBits(type) & (1 << g_gametype.integer))) continue;
        if (!Q_stricmp(campaign.map, map)) { found = qtrue; continue; }
        if (found) {
            Q_strncpyz(destination, map, MAX_QPATH);
            return qtrue;
        }
        if (fallbackAnchor && !Q_stricmp(fallbackAnchor, map)) foundFallback = qtrue;
        else if (foundFallback && !*fallbackDestination)
            Q_strncpyz(fallbackDestination, map, sizeof(fallbackDestination));
    }
    if (!found && *fallbackDestination) {
        Q_strncpyz(destination, fallbackDestination, MAX_QPATH);
        return qtrue;
    }
    return qfalse; // No wrapping, cross-mode fallback, or replay of a tier.
}

/* A global result keeps its elected human owner after death.  Neither an
 * ordinary spectator nor an NPC/bot may choose the shared next/restart action. */
static qboolean CampaignResultParticipant(int clientNum)
{
	gentity_t *player;
	if (!CampaignEnabled() || clientNum < 0 || clientNum >= level.maxclients || clientNum >= MAX_CLIENTS)
		return qfalse;
	player = &g_entities[clientNum];
	return player->inuse && player->client && !player->NPC && !(player->r.svFlags & SVF_BOT) &&
		player->client->pers.connected == CON_CONNECTED && player->client->sess.sessionTeam != TEAM_SPECTATOR &&
		(g_gametype.integer != GT_SINGLEPLAYER || (clientNum == 0 && player->client->pers.localClient));
}

static int CampaignResultOwner(void)
{
	int previous = campaignResultOwner, owner = -1, i, living;
	if (CampaignResultParticipant(previous) &&
		g_entities[previous].client->pers.enterTime == campaignResultOwnerEnterTime) return previous;
	// Prefer the existing campaign election on first presentation. If that
	// connection has gone, another participant takes over before a reused slot.
	if (campaignPlayer != previous && CampaignResultParticipant(campaignPlayer)) owner = campaignPlayer;
	for (living = 1; owner < 0 && living >= 0; --living)
		for (i = 0; i < level.maxclients && i < MAX_CLIENTS; ++i)
			if (i != previous && CampaignResultParticipant(i) && (!living || g_entities[i].health > 0)) {
				owner = i;
				break;
			}
	if (owner < 0 && CampaignResultParticipant(previous)) owner = previous;
	campaignResultOwner = owner;
	campaignResultOwnerEnterTime = owner >= 0 ? g_entities[owner].client->pers.enterTime : 0;
	return owner;
}

static const char *CampaignNextMission(char destination[MAX_QPATH])
{
	fileHandle_t file = 0;
	int size;
	destination[0] = 0;
	if (campaignNext.active) Q_strncpyz(destination, campaignNext.destination, MAX_QPATH);
	else if (!CampaignNextArenaMap(destination)) return "no_next";
	if (!*destination) return "no_next";
	size = trap_FS_FOpenFile(va("maps/%s.bsp", destination), &file, FS_READ);
	if (file) trap_FS_FCloseFile(file);
	if (!file || size <= 0) { destination[0] = 0; return "missing_next"; }
	return "ready";
}

static int CampaignChoicePending(void)
{
	return changingLevel || level.restarted || trap_Cvar_VariableIntegerValue("ui_campaignRetryPending");
}

static int CampaignChoiceReady(void)
{
	return CampaignEnabled() && campaign.missionVisible && campaign.missionState &&
		!CampaignChoicePending() && !G_CampaignMissionStatusRemaining() &&
		!trap_Cvar_VariableIntegerValue("g_campaignLoading");
}

static void CampaignPublishMissionChoices(int clientNum)
{
	char destination[MAX_QPATH];
	int state = campaign.missionVisible ? campaign.missionState : 0;
	int owner = state ? CampaignResultOwner() : -1;
	int pending = CampaignChoicePending(), ready = CampaignChoiceReady();
	int first = clientNum < 0 ? 0 : clientNum, last = clientNum < 0 ? level.maxclients : clientNum + 1, i;
	const char *nextStatus = state == 2 && ready ? CampaignNextMission(destination) : "ready";
	for (i = first; i < last && i < MAX_CLIENTS; ++i) {
		int authorized, checkpoint, restart, next;
		const char *status;
		if (i < 0 || !g_entities[i].inuse || !g_entities[i].client || g_entities[i].NPC ||
			g_entities[i].client->pers.connected != CON_CONNECTED || (g_entities[i].r.svFlags & SVF_BOT)) continue;
		authorized = owner >= 0 && i == owner &&
			(state != 2 || g_gametype.integer == GT_SINGLEPLAYER);
		checkpoint = authorized && ready && state == 1 && g_gametype.integer == GT_SINGLEPLAYER;
		restart = authorized && ready && (state == 1 || state == 2);
		next = restart && state == 2 && !strcmp(nextStatus, "ready");
		status = !state ? "inactive" : !authorized ? "not_owner" : pending ? "pending" :
			!ready ? "waiting" : state == 2 ? nextStatus : "ready";
		trap_SendServerCommand(i, va("spMissionChoices %d %d %d %d %d %d %s",
			state, campaign.missionTime, checkpoint, restart, next, pending != 0, status));
	}
	if (clientNum < 0) {
		campaignPublishedChoices.owner = owner;
		campaignPublishedChoices.enterTime = campaignResultOwnerEnterTime;
		campaignPublishedChoices.state = state;
		campaignPublishedChoices.time = campaign.missionTime;
		campaignPublishedChoices.ready = ready;
		campaignPublishedChoices.pending = pending;
		campaignChoicesPublished = qtrue;
	}
}

static qboolean CampaignCanChooseResult(gentity_t *player, int state, const char *timeToken)
{
	int owner;
	if (!CampaignChoiceReady() || campaign.missionState != state || !timeToken ||
		strcmp(timeToken, va("%d", campaign.missionTime)) || !player) return qfalse;
	owner = CampaignResultOwner();
	return owner >= 0 && player == &g_entities[owner] && CampaignResultParticipant(owner);
}

static void CampaignStartFreshMission(const char *destination)
{
	// A normal map/map_restart rebuild clears each human's server-side profile
	// in ClientConnect and sends obpmapreset to that client in ClientBegin.
	// Do not use the save-loading path or carry the previous mission's actors.
	CampaignEndVideo();
	G_CampaignStopCinematicSkip();
	trap_Cvar_Set("timescale", "1");
	trap_Cvar_Set("g_spCarryMap", destination ? destination : "");
	trap_Cvar_Set("g_spCarrySpawn", destination && campaignNext.active ? campaignNext.arrival : "");
	trap_Cvar_Set("g_spCarryLight", destination ? va("%d", campaignNext.active ?
		campaignNext.lightSide : campaign.objectives[0] - '0') : "0");
	trap_Cvar_Set("g_spCarryHub", destination && campaignNext.active && campaignNext.hub ? "1" : "0");
	trap_Cvar_Set("ui_spSaveStatus", "");
	trap_Cvar_Set("ui_campaignRetryPending", "1");
	campaign.autosavePending = qfalse;
	campaign.missionMenuTier = 0;
	G_WriteSessionData();
	changingLevel = qtrue;
	level.restarted = qtrue;
	CampaignPublishMissionChoices(-1);
	trap_SendConsoleCommand(EXEC_APPEND, destination ? va("map %s\n", destination) : "map_restart 0\n");
}

void G_CampaignMissionComplete(gentity_t *player, const char *choice, const char *timeToken)
{
	char destination[MAX_QPATH];
	if (g_gametype.integer != GT_SINGLEPLAYER || !choice ||
		(strcmp(choice, "next") && strcmp(choice, "restart")) ||
		!CampaignCanChooseResult(player, 2, timeToken)) return;
	if (!strcmp(choice, "restart")) { CampaignStartFreshMission(NULL); return; }
	if (strcmp(CampaignNextMission(destination), "ready")) {
		CampaignPublishMissionChoices(player - g_entities);
		return;
	}
	CampaignStartFreshMission(destination);
}

void G_CampaignChooseMission(gentity_t *player, const char *choice)
{
	// Accept the old Continue command only for an outstanding legacy save.
	// Its destination now enters the same completion result as a fresh exit.
	if (!CampaignEnabled() || !player || player != G_CampaignPlayer() ||
		campaign.missionState || changingLevel || checkpointProfilePending ||
		trap_Cvar_VariableIntegerValue("g_campaignLoading") || !choice || strcmp(choice, "5") ||
		campaign.missionMenuTier < 1 || campaign.missionMenuTier > 3) return;
	G_CampaignChangeLevel("+ingameMissionSelect", NULL);
}

static void CampaignCompleteMission(const char *destination, const char *arrival, qboolean hub)
{
	if (!CampaignEnabled() || changingLevel || campaign.missionState) return;
	memset(&campaignNext, 0, sizeof(campaignNext));
	campaignNext.active = qtrue;
	if (destination) Q_strncpyz(campaignNext.destination, destination, sizeof(campaignNext.destination));
	else CampaignNextArenaMap(campaignNext.destination);
	if (arrival) Q_strncpyz(campaignNext.arrival, arrival, sizeof(campaignNext.arrival));
	campaignNext.hub = hub;
	campaignNext.lightSide = campaign.objectives[0] - '0';
	campaign.missionState = 2;
	campaign.missionVisible = qtrue;
	campaign.missionTime = level.time;
	campaign.missionText[0] = 0;
	campaign.autosavePending = qfalse;
	campaign.missionMenuTier = 0;
	CampaignEndVideo();
	// Authored exits used to replace the map immediately. Release an outro's
	// camera at this same boundary so it cannot hide the result/scoreboard.
	if (in_camera) ICam_Disable();
	G_CampaignStopCinematicSkip();
	trap_Cvar_Set("timescale", "1");
	CampaignRecordMapComplete();
	// The queued/active intermission also prevents manual saves of a result
	// whose destination is deliberately outside the checkpoint save state.
	G_LogExit("Campaign complete.");
	CampaignPublishStatus(-1);
}

void G_CampaignChangeLevelEx(const char *destination, const char *arrival, qboolean hub)
{
	fileHandle_t file = 0;
	int size;
	if (!CampaignEnabled() || !destination || !*destination || changingLevel || campaign.missionState) return;
	if (!G_CampaignPlayer() && (g_gametype.integer != GT_COOPERATIVE || !campaign.started)) return;
	if (*destination == '+') {
		if (!CampaignPath(destination + 1)) return;
		// Preserve authored level-change triggers; selection prompts follow coop.arena.
		CampaignRecordMapComplete();
		if (!Q_stricmp(destination+1, "ingameWpnSelect")) {
			const char *storyMap = !Q_stricmp(campaign.map, "academy2") ? "hoth2" :
				!Q_stricmp(campaign.map, "academy4") ? "vjun1" :
				!Q_stricmp(campaign.map, "academy6") ? "taspir1" : NULL;
			if (storyMap) { G_CampaignChangeLevel(storyMap, NULL); return; }
		}
		if (!Q_stricmpn(destination+1, "ingameMissionSelect", 19) ||
			!Q_stricmp(destination+1, "ingameGotoTier") ||
			!Q_stricmp(destination+1, "saberstyleMenu") ||
			!Q_stricmp(destination+1, "saberMenu")) {
			CampaignCompleteMission(NULL, NULL, qfalse);
			return;
		}
		trap_Cvar_Set("ui_menubrief", destination + 1);
		trap_SendServerCommand(-1, va("briefmenu %s", destination + 1));
		return;
	}
	if (!Q_stricmp(destination, "disconnect")) {
		CampaignRecordMapComplete();
		G_CampaignCredits();
		return;
	}
	if (!CampaignPath(destination) || (arrival && *arrival && !CampaignToken(arrival))) return;
	size = trap_FS_FOpenFile(va("maps/%s.bsp", destination), &file, FS_READ);
	if (file) trap_FS_FCloseFile(file);
	if (!file || size <= 0) {
		G_Printf("Campaign: missing maps/%s.bsp (exit from %s)\n", destination, campaign.map);
		return;
	}
	CampaignCompleteMission(destination, arrival, hub);
}

void G_CampaignChangeLevel(const char *destination, const char *arrival)
{
	G_CampaignChangeLevelEx(destination, arrival, qfalse);
}

const char *G_CampaignArrival(void)
{
	return CampaignEnabled() ? campaign.arrival : "";
}

void G_CampaignSkipCinematic(gentity_t *requester)
{
	char script[sizeof(cinematicSkipScript)], path[MAX_QPATH];
	char *extension;
	const char *relative;
	gentity_t *actor;
	if (!CampaignEnabled() || !requester || !in_camera || G_CampaignVideoActive()) return;
	if (!CampaignPlayerEligible(requester - g_entities)) {
		if (!CampaignCheckpointViewerEligible(requester - g_entities) || level.restarted ||
			changingLevel || trap_Cvar_VariableIntegerValue("g_campaignLoading")) return;
		// Reliable commands arrive while the public player is a spectator.
		// Run the authored skip only when the world has restored its private
		// actor, never against the free-camera transform or empty loadout.
		if (!checkpointWorld.active) {
			checkpointCinematicSkipPending = qtrue;
			return;
		}
	}
	checkpointCinematicSkipPending = qfalse;
	// Escape/Space explicitly leaves an interactive terminal, never skips it.
	if (G_SecurityCameraExit(requester)) return;
	if (skippingCutscene && !cinematicSkipScript[0]) return;
	// The authored script expects the same player that owns the campaign,
	// even when a different cooperative participant presses Skip.
	actor = G_CampaignPlayer();
	if (!actor) return;
	// Use the authored cleanup when one exists. Otherwise run the scene to its
	// normal end at fast-forward speed, as native SP does: never abandon its
	// pending tasks, actor placement, mission targets or camera cleanup.
	Q_strncpyz(script, cinematicSkipScript, sizeof(script));
	cinematicSkipScript[0] = 0;
	skippingCutscene = qtrue;
	trap_Cvar_Set("g_campaignFastForward", "1");
	trap_Cvar_Set("timescale", "4");
	trap_SendServerCommand(-1, "spCaptionStop");
	if (*script) {
		// Native SP RunScript adds scripts/; the MP trap expects the complete
		// VFS path without .ibi. Stock scripts store a relative name.
		relative = !Q_stricmpn(script, "scripts/", 8) ? script + 8 : script;
		if (strlen(relative) < MAX_QPATH - 12) {
			Com_sprintf(path, sizeof(path), "scripts/%s", relative);
			extension = strrchr(path, '.');
			if (extension && !Q_stricmp(extension, ".ibi")) *extension = 0;
			Q_strlwr(path);
			if (CampaignPath(path + 8) && trap_ICARUS_RunScript(actor, path)) return;
		}
		G_Printf("Campaign: unable to run authored cinematic skip '%s'; continuing the original scene at 4x.\n", script);
	}
}

static qboolean CampaignVideoOwnerEligible(int clientNum)
{
	// The local viewer still owns a restored script's movie while its actor
	// is private. This does not elect the spectator as a gameplay participant.
	return CampaignPlayerEligible(clientNum) || CampaignCheckpointViewerEligible(clientNum);
}

void G_CampaignVideo(const char *name)
{
	char clip[MAX_QPATH];
	char *ext;
	gentity_t *owner;
	if (!CampaignEnabled() || !name || !*name || strlen(name) >= sizeof(clip)) return;
	if (!Q_stricmpn(name, "video/", 6)) name += 6;
	Q_strncpyz(clip, name, sizeof(clip));
	ext = strrchr(clip, '.');
	if (ext) {
		if (Q_stricmp(ext, ".roq")) {
			G_Printf("Campaign: unsupported movie format '%s' on %s.\n", name, campaign.map);
			return;
		}
		*ext = 0;
	}
	if (!CampaignPath(clip)) return;
	owner = G_CampaignPlayer();
	if (!owner && CampaignVideoOwnerEligible(0)) owner = &g_entities[0];
	if (!owner) return;
	CampaignEndVideo();
	// A script may reach a movie while the preceding in-engine scene is being
	// fast-forwarded. Restore ordinary simulation speed before playback;
	// the campaign movie decoder also uses an independent real-time clock.
	skippingCutscene = qfalse;
	trap_Cvar_Set("g_campaignFastForward", "0");
	trap_Cvar_Set("timescale", "1");
	videoOwner = owner - g_entities;
	videoSerial = (videoSerial & 0x3fffffff) + 1;
	videoStarted = qfalse;
	campaignServerTime = trap_Milliseconds();
	videoDeadline = campaignServerTime + 5000;
	// The engine task manager observes this before executing its next queued
	// command, including recursive callbacks in this same game frame.
	trap_Cvar_Set("g_campaignVideo", "1");
	trap_Cvar_Set("g_campaignPause", "1");
	trap_SendServerCommand(-1, va("spVideo %d %s", videoSerial, clip));
}

qboolean G_CampaignVideoActive(void)
{
	return CampaignEnabled() && videoOwner >= 0;
}

qboolean G_CampaignVideoPaused(int serverTime)
{
	(void)serverTime;
	campaignServerTime = trap_Milliseconds();
	if (!CampaignEnabled() || videoOwner < 0) return qfalse;
	if (!CampaignVideoOwnerEligible(videoOwner)) CampaignEndVideo();
	else if (campaignServerTime >= videoDeadline) {
		CampaignEndVideo();
		// A missing or stalled movie still releases the authored continuation.
		// Save only after that continuation reaches a safe world-frame boundary.
		G_CampaignRequestAutosave();
	}
	return videoOwner >= 0;
}

void G_CampaignVideoReply(int clientNum, const char *id, qboolean finished)
{
	if (!CampaignEnabled() || videoOwner != clientNum || !id ||
		strcmp(id, va("%d", videoSerial))) return;
	if (finished) {
		qboolean ownerEligible = CampaignVideoOwnerEligible(videoOwner);
		CampaignEndVideo();
		// The initial checkpoint may precede a delayed or chained opening.
		// Refresh it after playback/skip, without replaying completed scripts
		// when the player subsequently resumes this mission's checkpoint.
		if (ownerEligible) G_CampaignRequestAutosave();
	}
	else if (!videoStarted) {
		videoStarted = qtrue;
		campaignServerTime = trap_Milliseconds();
		videoDeadline = campaignServerTime + 20 * 60 * 1000;
	}
}

void G_CampaignVideoSkip(int clientNum, const char *id)
{
	if (!G_CampaignVideoActive() || !CampaignVideoOwnerEligible(clientNum) || !id ||
		strcmp(id, va("%d", videoSerial))) return;
	// All active cooperative players may request a shared skip. An unrelated
	// client's missing file or ordinary EOF must never end the owner's movie.
	G_CampaignVideoReply(videoOwner, id, qtrue);
}

void G_CampaignMissionStatusText(const char *key)
{
	if (!CampaignEnabled()) return;
	Q_strncpyz(campaign.missionText, CampaignToken(key) ? key : "", sizeof(campaign.missionText));
	CampaignPublishStatus(-1);
}

void G_CampaignMissionStatusTime(int delay)
{
	if (!CampaignEnabled()) return;
	if (delay < 0) delay = 0;
	if (delay > 600000) delay = 600000;
	campaign.missionTime = level.time + delay;
	CampaignPublishStatus(-1);
}

int G_CampaignMissionStatusRemaining(void)
{
	return CampaignEnabled() && campaign.missionTime > level.time ? campaign.missionTime - level.time : 0;
}

void G_CampaignMissionStatus(qboolean active)
{
	if (!CampaignEnabled()) return;
	campaign.missionVisible = active;
	CampaignPublishStatus(-1);
}

qboolean G_CampaignMissionStatusActive(void)
{
	return CampaignEnabled() && campaign.missionVisible;
}

void G_CampaignMissionFailed(void)
{
	if (!CampaignEnabled() || campaign.missionState) return;
	CampaignEndVideo();
	campaign.missionState = 1;
	campaign.missionVisible = qtrue;
	if (campaign.missionTime < level.time) campaign.missionTime = level.time + 2000;
	CampaignPublishStatus(-1);
	if (g_gametype.integer == GT_SINGLEPLAYER) {
		// Waiting for an explicit retry is not multiplayer intermission.
		// Keep the death view and the world running behind the recovery menu;
		// do not relocate the player or suppress NPC/mover simulation.
		G_LogPrintf("Campaign mission failed.\n");
	} else {
		G_LogExit("Campaign mission failed.");
		level.intermissionQueued = level.time + 2000;
	}
}

void G_CampaignCredits(void)
{
	CampaignCompleteMission(NULL, NULL, qfalse);
}

void G_CampaignRetry(void)
{
	// Legacy death/ready commands can report a Singleplayer failure, but a
	// failed mission in either mode waits for an explicit bound retry choice.
	if (g_gametype.integer == GT_SINGLEPLAYER && !campaign.missionState && !level.restarted)
		G_CampaignMissionFailed();
}

void G_CampaignMissionRetry(gentity_t *player, const char *choice, const char *timeToken)
{
	if (!choice || (strcmp(choice, "checkpoint") && strcmp(choice, "restart")) ||
		!CampaignCanChooseResult(player, 1, timeToken)) return;
	if (!strcmp(choice, "restart")) { CampaignStartFreshMission(NULL); return; }
	// Shared Cooperative checkpoints are not supported. An individual death
	// still follows ordinary Cooperative respawn and never reaches this menu.
	if (g_gametype.integer != GT_SINGLEPLAYER) return;
	CampaignEndVideo();
	campaign.autosavePending = qfalse;
	trap_Cvar_Set("ui_spSaveStatus", "");
	trap_Cvar_Set("ui_campaignRetryPending", "1");
	CampaignPublishMissionChoices(-1);
	// The engine validates this mission's AUTO checkpoint, restoring its saved
	// profile/world. Rejection clears pending and leaves Restart available.
	trap_SendConsoleCommand(EXEC_APPEND, "load *checkpoint\n");
}

qboolean G_CampaignExitIntermission(void)
{
	char destination[MAX_QPATH];
	const char *status;
	if (!CampaignEnabled() || !campaign.missionState) return qfalse;
	if (g_gametype.integer != GT_COOPERATIVE || campaign.missionState != 2 || CampaignChoicePending())
		return qtrue;
	if (!level.intermissiontime || level.time - level.intermissiontime < 5000) return qtrue;
	status = CampaignNextMission(destination);
	if (!strcmp(status, "ready")) {
		CampaignStartFreshMission(destination);
		return qtrue;
	}
	if (strcmp(status, "no_next")) return qtrue; // Never execute a missing authored successor.
	// The last campaign mission returns to the server's ordinary multiplayer
	// rotation. Clear branch/arrival carry so it cannot leak into that map.
	CampaignEndVideo();
	G_CampaignStopCinematicSkip();
	trap_Cvar_Set("timescale", "1");
	trap_Cvar_Set("g_spCarryMap", "");
	trap_Cvar_Set("g_spCarrySpawn", "");
	trap_Cvar_Set("g_spCarryLight", "0");
	trap_Cvar_Set("g_spCarryHub", "0");
	changingLevel = qtrue;
	CampaignPublishMissionChoices(-1);
	return qfalse;
}

void G_CampaignFrame(void)
{
	gentity_t *player;
	// A legacy save may hold the old Continue marker. Wait until checkpoint
	// loading/profile selection has finished before entering intermission;
	// that view still needs its spectator state in order to accept Join.
	if (CampaignEnabled() && campaign.started && !campaign.missionState &&
		campaign.missionMenuTier && !checkpointProfilePending &&
		!trap_Cvar_VariableIntegerValue("g_campaignLoading") && G_CampaignPlayer())
		CampaignCompleteMission(NULL, NULL, qfalse);
	// Cooperative completion uses the normal scoreboard intermission, but
	// nobody has to press Ready or own the story actor for the map to advance.
	if (g_gametype.integer == GT_COOPERATIVE && campaign.missionState == 2 &&
		!CampaignChoicePending() && level.intermissiontime &&
		level.time - level.intermissiontime >= 5000) ExitLevel();
	if (CampaignEnabled() && campaign.missionState) {
		int owner = CampaignResultOwner();
		int state = campaign.missionVisible ? campaign.missionState : 0;
		if (!campaignChoicesPublished || campaignPublishedChoices.owner != owner ||
			campaignPublishedChoices.enterTime != campaignResultOwnerEnterTime ||
			campaignPublishedChoices.state != state || campaignPublishedChoices.time != campaign.missionTime ||
			campaignPublishedChoices.ready != CampaignChoiceReady() ||
			campaignPublishedChoices.pending != CampaignChoicePending()) CampaignPublishMissionChoices(-1);
	}
	if (!in_camera || !CampaignEnabled() || !campaign.started || campaign.missionState ||
		changingLevel || level.restarted || trap_Cvar_VariableIntegerValue("g_campaignLoading") ||
		G_CampaignVideoActive() || !CampaignCheckpointViewerEligible(0))
		checkpointCinematicSkipPending = qfalse;
	// Some completion/abort paths clear the camera without ICam_Disable.
	if (!in_camera && (skippingCutscene || trap_Cvar_VariableIntegerValue("g_campaignFastForward")))
		G_CampaignStopCinematicSkip();
	if (!CampaignEnabled() || !campaign.started || campaign.missionState) return;
	if (checkpointCinematicSkipPending && checkpointWorld.active)
		G_CampaignSkipCinematic(&g_entities[0]);
	// A number of cinematics install a second skip script without disabling
	// the camera. Continue the requested skip at the next safe world tick.
	if (skippingCutscene && in_camera && cinematicSkipScript[0] && !G_CampaignVideoActive())
		G_CampaignSkipCinematic(G_CampaignPlayer());
	if (g_gametype.integer != GT_SINGLEPLAYER) return;
	player = &g_entities[0];
	if (player->inuse && player->client && player->client->pers.connected == CON_CONNECTED &&
		player->client->sess.sessionTeam != TEAM_SPECTATOR && player->health <= 0)
		G_CampaignMissionFailed();
}

qboolean G_CampaignRequestAutosave(void)
{
	if (g_gametype.integer != GT_SINGLEPLAYER || campaign.missionState || changingLevel) return qfalse;
	campaign.autosavePending = qtrue;
	return qtrue;
}

void G_CampaignAutosaveFrame(void)
{
	if (g_gametype.integer != GT_SINGLEPLAYER || !campaign.started ||
		!campaign.autosavePending || campaign.missionState || changingLevel) return;
	// Run after the world/ICARUS frame: a camera that starts during this frame
	// must defer the checkpoint, rather than discard its save request.
	if (!G_SaveGame(OBP_SAVE_CAN_WRITE)) return;
	campaign.autosavePending = qfalse;
	trap_SendConsoleCommand(EXEC_APPEND, "save auto\n");
}

void G_CampaignSync(int clientNum)
{
	if (!CampaignEnabled() || clientNum < 0 || clientNum >= level.maxclients) return;
	trap_SetConfigstring(CS_CAMPAIGN_OBJECTIVES, campaign.objectives);
	CampaignPublishStatus(clientNum);
	G_CampaignCameraSync(clientNum);
	if (G_CampaignCheckpointProfilePending()) CampaignPublishCheckpointProfile(clientNum);
}

qboolean G_CampaignHasKey(const char *key)
{
	int i;
	if (!CampaignEnabled() || !key || !*key) return qfalse;
	for (i = 0; i < CAMPAIGN_MAX_KEYS; ++i)
		if (!Q_stricmp(campaign.securityKeys[i], key)) return qtrue;
	return qfalse;
}

qboolean G_CampaignTakeKey(const char *key)
{
	int i;
	if (!CampaignEnabled() || !key || !*key) return qfalse;
	for (i = 0; i < CAMPAIGN_MAX_KEYS; ++i) {
		if (!Q_stricmp(campaign.securityKeys[i], key)) {
			int clientNum;
			campaign.securityKeys[i][0] = 0;
			for (clientNum = 0; clientNum < level.maxclients; ++clientNum)
				if (g_entities[clientNum].client && !Q_stricmp(g_entities[clientNum].client->securityKey, key))
					g_entities[clientNum].client->securityKey[0] = 0;
			return qtrue;
		}
	}
	return qfalse;
}

qboolean G_CampaignGiveKey(gentity_t *target, const char *key)
{
	int i;
	if (!CampaignEnabled() || !target || !target->client) return qfalse;
	if (!key || !*key || !Q_stricmp(key, "none") || !Q_stricmp(key, "null")) {
		if (target->NPC) { target->message = NULL; return qtrue; }
		G_CampaignTakeKey(target->client->securityKey);
		target->client->securityKey[0] = 0;
		return qtrue;
	}
	if (!CampaignToken(key)) return qfalse;
	if (target->NPC) {
		target->message = G_NewString(key);
		return qtrue;
	}
	if (G_CampaignHasKey(key)) return qtrue;
	for (i = 0; i < CAMPAIGN_MAX_KEYS; ++i) {
		if (!campaign.securityKeys[i][0]) {
			Q_strncpyz(campaign.securityKeys[i], key, sizeof(campaign.securityKeys[i]));
			Q_strncpyz(target->client->securityKey, key, sizeof(target->client->securityKey));
			return qtrue;
		}
	}
	return qfalse;
}

qboolean G_CampaignGiveGoodieKey(void)
{
	if (!CampaignEnabled() || campaign.goodieKeys >= 255) return qfalse;
	++campaign.goodieKeys;
	return qtrue;
}

qboolean G_CampaignTakeGoodieKey(void)
{
	if (!CampaignEnabled() || campaign.goodieKeys <= 0) return qfalse;
	--campaign.goodieKeys;
	return qtrue;
}

void G_CampaignWriteState(campaignSaveState_t *state)
{
	if (state) *state = campaign;
}

qboolean G_CampaignReadState(const campaignSaveState_t *state)
{
	int i;
	if (!CampaignEnabled() || !state || state->version != CAMPAIGN_STATE_VERSION ||
		!memchr(state->map, 0, sizeof(state->map)) || Q_stricmp(state->map, campaign.map) ||
		!memchr(state->arrival, 0, sizeof(state->arrival)) ||
		!memchr(state->missionText, 0, sizeof(state->missionText)) ||
		state->objectives[CAMPAIGN_OBJECTIVE_COUNT] != 0 ||
		state->goodieKeys < 0 || state->goodieKeys > 255 ||
		state->missionState < 0 || state->missionState > 2 ||
		state->missionMenuTier < 0 || state->missionMenuTier > 3 ||
		(state->autosavePending != qfalse && state->autosavePending != qtrue) ||
		state->started != qtrue ||
		(state->missionVisible != qfalse && state->missionVisible != qtrue)) return qfalse;
	for (i = 0; i < CAMPAIGN_OBJECTIVE_COUNT; ++i)
		if (state->objectives[i] < '0' || state->objectives[i] > '5') return qfalse;
	for (i = 0; i < CAMPAIGN_MAX_KEYS; ++i)
		if (!memchr(state->securityKeys[i], 0, MAX_QPATH) ||
			(state->securityKeys[i][0] && !CampaignToken(state->securityKeys[i]))) return qfalse;
	if (state->missionText[0] && !CampaignToken(state->missionText)) return qfalse;
	campaign = *state;
	memset(&campaignNext, 0, sizeof(campaignNext));
	campaignResultOwner = -1;
	campaignResultOwnerEnterTime = 0;
	campaignChoicesPublished = qfalse;
	preparingCampaign = qfalse;
	campaignWorldReady = qtrue;
	checkpointProfilePending = qfalse;
	checkpointCinematicSkipPending = qfalse;
	memset(&checkpointPlayer, 0, sizeof(checkpointPlayer));
	memset(&checkpointWorld, 0, sizeof(checkpointWorld));
	memset(campaignPreparedThinks, 0, sizeof(campaignPreparedThinks));
	memset(campaignSpawnTargets, 0, sizeof(campaignSpawnTargets));
	// A successful load must not overwrite the checkpoint it just restored.
	campaign.autosavePending = qfalse;
	// Restored ICARUS owns the running tasks; fresh-map spawn scripts must not replay.
	for (i = 0; i < level.num_entities; ++i) {
		g_entities[i].campaignBehaviorPending = 0;
		g_entities[i].campaignSpawnBlocked = qfalse;
	}
	campaignPlayer = -1;
	changingLevel = qfalse;
	CampaignEndVideo();
	trap_Cvar_Set("g_campaignPause", "0");
	trap_Cvar_Set("g_campaignProfileSelecting", "0");
	trap_SetConfigstring(CS_CAMPAIGN_OBJECTIVES, campaign.objectives);
	CampaignPublishStatus(-1);
	return qtrue;
}

static void UseChangeParm(gentity_t *self, gentity_t *other, gentity_t *activator)
{
	if (activator && self->parms)
		for (int i = 0; i < MAX_PARMS; ++i)
			if (self->parms->parm[i][0]) Q3_SetParm(activator->s.number, i, self->parms->parm[i]);
}

static void UseEntityDistance(gentity_t *self, gentity_t *other, gentity_t *activator)
{
	if (self->flags & FL_INACTIVE) return;
	G_ActivateBehavior(self, BSET_USE);
	self->flags |= FL_INACTIVE;
	self->activator = activator;
	gentity_t *owner = self->ownername ? G_Find(NULL, FOFS(targetname), self->ownername) : NULL;
	if (!owner) owner = self;
	float radius2 = self->count > 0 ? (float)self->count * self->count : 0;
	qboolean near = qfalse;
	if (self->spawnflags & 1)
		for (int i = 0; i < level.maxclients && !near; ++i) {
			gentity_t *p = &g_entities[i];
			if (p->inuse && p->client && p->client->pers.connected == CON_CONNECTED &&
				p->client->sess.sessionTeam != TEAM_SPECTATOR &&
				DistanceSquared(owner->r.currentOrigin, p->r.currentOrigin) < radius2) near = qtrue;
		}
	if (self->spawnflags & 2) {
		const char *names = self->NPC_target;
		while (names && !near) {
			const char *key = COM_Parse(&names);
			if (!*key) break;
			gentity_t *p = NULL;
			while ((p = G_Find(p, FOFS(targetname), key)) != NULL)
				if (DistanceSquared(owner->r.currentOrigin, p->r.currentOrigin) < radius2) {
					near = qtrue;
					break;
				}
		}
	}
	char *target = near ? self->target : self->target2;
	if (target) G_UseTargets2(self, activator, target);
}

extern void trigger_teleporter_touch(gentity_t *self, gentity_t *other, trace_t *trace);

static void UsePlasmaShooter(gentity_t *ent, gentity_t *other, gentity_t *activator)
{
	// Raven's SP shooter delegates firing to the authored use script.
	G_ActivateBehavior(ent, BSET_USE);
}

static void ReplicatorRemove(gentity_t *ent, gentity_t *other, gentity_t *activator);
static void ReplicatorReady(gentity_t *ent)
{
	ent->use = ReplicatorRemove;
}

static void ReplicatorSpawn(gentity_t *ent, gentity_t *other, gentity_t *activator)
{
	const char *models[] = {ent->model, ent->model2, ent->target, ent->target2, ent->target3, ent->target4};
	if (!ent->count) return;
	ent->s.modelindex = G_ModelIndex(models[Q_irand(0, ent->count - 1)]);
	ent->s.eFlags &= ~EF_NODRAW;
	ent->use = NULL;
	ent->think = ReplicatorReady;
	ent->nextthink = level.time + 4000;
}

static void ReplicatorRemove(gentity_t *ent, gentity_t *other, gentity_t *activator)
{
	ent->s.eFlags |= EF_NODRAW;
	ent->s.modelindex = 0;
	ent->use = ReplicatorSpawn;
	if (activator && activator->client && activator->health > 0)
		activator->health = (int)fminf(activator->health + 5, activator->client->ps.stats[STAT_MAX_HEALTH]);
}

extern void misc_model_breakable_die(gentity_t *, gentity_t *, gentity_t *, int, int);

static void CrystalPain(gentity_t *ent, gentity_t *attacker, int damage)
{
	vec3_t point, up = {0,0,1};
	VectorCopy(ent->r.currentOrigin, point);
	point[2] += 36;
	G_PlayEffectID(ent->genericValue1, point, up);
	point[2] += 32;
	G_RadiusDamage(point, ent, 16, 32, ent, ent, MOD_UNKNOWN);
}

static void UseCrystal(gentity_t *ent, gentity_t *other, gentity_t *activator)
{
	ent->use = NULL;
	misc_model_breakable_die(ent, other ? other : ent, activator, ent->health, MOD_UNKNOWN);
}

qboolean G_CampaignSpawn(gentity_t *ent)
{
	if (!CampaignEnabled() || !ent || !ent->classname) return qfalse;
	if (Rail_Spawn(ent) || G_CampaignEntitySpawn(ent)) return qtrue;
	if (!strcmp(ent->classname, "item_security_key") || !strcmp(ent->classname, "item_goodie_key")) {
		if (!strcmp(ent->classname, "item_goodie_key")) ent->message = "goodie";
		SP_item_security_key(ent);
		return qtrue;
	} else if (!strcmp(ent->classname, "misc_crystal_crate")) {
		G_SpawnInt("health", "80", &ent->health);
		G_SpawnInt("splashRadius", "80", &ent->splashRadius);
		G_SpawnInt("splashDamage", "40", &ent->splashDamage);
		ent->s.modelindex = G_ModelIndex("models/map_objects/imp_mine/crate_open.md3");
		ent->genericValue1 = G_EffectIndex("env/crystal_crate");
		G_EffectIndex("thermal/explosion");
		G_SoundIndex("sound/weapons/explosions/cargoexplode.wav");
		VectorSet(ent->r.mins, -34, -34, 0);
		VectorSet(ent->r.maxs, 34, 34, 44);
		ent->r.contents = (ent->spawnflags & 1) ? CONTENTS_SHOTCLIP :
			CONTENTS_SOLID | CONTENTS_OPAQUE | CONTENTS_BODY | CONTENTS_MONSTERCLIP | CONTENTS_BOTCLIP;
		ent->takedamage = qtrue;
		ent->material = MAT_CRATE2;
		ent->pain = CrystalPain;
		ent->die = misc_model_breakable_die;
		if (ent->targetname) ent->use = UseCrystal;
	} else if (!strcmp(ent->classname, "misc_replicator_item")) {
		G_SpawnString("model3", "", &ent->target);
		G_SpawnString("model4", "", &ent->target2);
		G_SpawnString("model5", "", &ent->target3);
		G_SpawnString("model6", "", &ent->target4);
		// Spawn strings refer to the temporary map parser's storage.
		ent->target = G_NewString(ent->target);
		ent->target2 = G_NewString(ent->target2);
		ent->target3 = G_NewString(ent->target3);
		ent->target4 = G_NewString(ent->target4);
		const char *models[] = {ent->model, ent->model2, ent->target, ent->target2, ent->target3, ent->target4};
		ent->count = 0;
		while (ent->count < 6 && models[ent->count] && *models[ent->count]) G_ModelIndex(models[ent->count++]);
		ent->s.eFlags |= EF_NODRAW;
		ent->use = ReplicatorSpawn;
		VectorSet(ent->r.mins, -4, -4, 0);
		VectorSet(ent->r.maxs, 4, 4, 8);
	} else if (!strcmp(ent->classname, "shooter_plasma")) {
		ent->s.weapon = WP_BRYAR_PISTOL;
		ent->use = UsePlasmaShooter;
	} else if (!strcmp(ent->classname, "shooter_grenade") || !strcmp(ent->classname, "shooter_rocket")) {
		// Both SP originals have empty spawn functions. Keep the entity for ICARUS.
	} else if (!strcmp(ent->classname, "misc_cubemap")) {
		G_FreeEntity(ent);
		return qtrue;
	} else if (!strcmp(ent->classname, "target_change_parm")) {
		ent->use = UseChangeParm;
	} else if (!strcmp(ent->classname, "trigger_entdist")) {
		G_SpawnInt("distance", "0", &ent->count);
		ent->use = UseEntityDistance;
	} else if (!strcmp(ent->classname, "misc_camera_focus") || !strcmp(ent->classname, "misc_camera_track")) {
		if (!ent->targetname) { G_FreeEntity(ent); return qtrue; }
		ent->script_targetname = ent->targetname;
		if (!strcmp(ent->classname, "misc_camera_focus")) ent->speed = 0;
	} else if (!strcmp(ent->classname, "misc_teleporter")) {
		if (!ent->target) { G_FreeEntity(ent); return qtrue; }
		ent->s.modelindex = G_ModelIndex("models/objects/dmspot.md3");
		ent->r.contents = CONTENTS_SOLID;
		VectorSet(ent->r.mins, -32, -32, -24);
		VectorSet(ent->r.maxs, 32, 32, -16);
		gentity_t *trigger = G_Spawn();
		trigger->target = ent->target;
		trigger->touch = trigger_teleporter_touch;
		trigger->r.contents = CONTENTS_TRIGGER;
		trigger->r.svFlags |= SVF_NOCLIENT;
		trigger->r.ownerNum = ent->s.number;
		VectorSet(trigger->r.mins, -8, -8, 8);
		VectorSet(trigger->r.maxs, 8, 8, 24);
		G_SetOrigin(trigger, ent->s.origin);
		trap_LinkEntity(trigger);
	} else if (!strcmp(ent->classname, "trigger_bidirectional")) {
		// Both Raven implementations immediately discard this obsolete entity.
		G_FreeEntity(ent);
		return qtrue;
	} else return qfalse;
	G_SetOrigin(ent, ent->s.origin);
	trap_LinkEntity(ent);
	return qtrue;
}

void G_CampaignSave(qboolean reading)
{
	campaignSaveState_t state;
	if (!reading) G_CampaignWriteState(&state);
	else memset(&state, 0, sizeof(state));
	G_SaveBlock(reading, OBP_SAVE_TAG('C','A','M','P'), &state, sizeof(state));
	if (reading && !G_CampaignReadState(&state)) G_Error("Invalid campaign mission state in save");
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_campaign
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_campaign
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
