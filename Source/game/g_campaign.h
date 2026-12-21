// Campaign state shared with the save backend. Game-only pointers are excluded.
#ifndef G_CAMPAIGN_H
#define G_CAMPAIGN_H

#define CAMPAIGN_STATE_VERSION 3
#define CAMPAIGN_MAX_OBJECTIVES 256
#define CAMPAIGN_MAX_KEYS 16

typedef struct campaignSaveState_s {
	int version;
	char map[MAX_QPATH];
	char arrival[MAX_QPATH];
	char objectives[CAMPAIGN_MAX_OBJECTIVES];
	char securityKeys[CAMPAIGN_MAX_KEYS][MAX_QPATH];
	int goodieKeys;
	int missionState; // 0 = active, 1 = failed, 2 = complete
	int missionTime;
	char missionText[MAX_QPATH];
	qboolean missionVisible;
	qboolean started;
	int missionMenuTier; // 0 = no outstanding continue prompt, legacy tier marker 1..3
	qboolean autosavePending;
} campaignSaveState_t;

void G_CampaignInit(void);
gentity_t *G_CampaignPlayer(void);
qboolean G_CampaignPlayerDouble(const gentity_t *ent);
qboolean G_CampaignPlayerSaberAllowed(const gentity_t *ent);
void G_CampaignRestrictPlayerSaber(gentity_t *ent);
qboolean G_CampaignWaitingForPlayer(void);
qboolean G_CampaignCheckpointProfilePending(void);
qboolean G_CampaignDeferPlayerSetupThink(const gentity_t *ent);
qboolean G_CampaignPreparingActors(void);
qboolean G_CampaignBeginCheckpointWorld(void);
void G_CampaignEndCheckpointWorld(void);
qboolean G_CampaignPrivateCheckpointPlayer(const gentity_t *ent);
qboolean G_CampaignSetPrivateCheckpointSolid(gentity_t *ent, qboolean solid);
void G_CampaignSetPrivateCheckpointContents(gentity_t *ent, int contents);
void G_CampaignSetPrivateCheckpointNoClient(gentity_t *ent, qboolean noClient);
qboolean G_CampaignBeginCheckpointProfile(void);
qboolean G_CampaignConfirmCheckpointProfile(gentity_t *player);
void G_CampaignBegin(gentity_t *player);
void G_CampaignPrepareFrame(void);
qboolean G_CampaignPreviewNPC(gentity_t *ent);
qboolean G_CampaignDeferSpawnTargets(gentity_t *player, gentity_t *point);
void G_UseSpawnPointTargets(gentity_t *player, gentity_t *point);
void G_CampaignDeferSpawn(gentity_t *ent);
qboolean G_CampaignDeferBehavior(gentity_t *ent, int bset);
int G_CampaignScriptSkill(void);
void G_CampaignFrame(void);
qboolean G_CampaignRequestAutosave(void);
void G_CampaignAutosaveFrame(void);
void G_CampaignClearObjectives(void);
qboolean G_CampaignObjective(const char *key, int operation);
int G_CampaignLightSide(void);
void G_CampaignChangeLevel(const char *destination, const char *arrival);
void G_CampaignChangeLevelEx(const char *destination, const char *arrival, qboolean hub);
void G_CampaignChooseMission(gentity_t *player, const char *choice);
const char *G_CampaignArrival(void);
void G_CampaignVideo(const char *name);
void G_CampaignSkipCinematic(gentity_t *requester);
qboolean G_SecurityCameraInput(gentity_t *requester, const usercmd_t *cmd);
qboolean G_SecurityCameraExit(gentity_t *requester);
void G_SecurityCameraResetAll(void);
qboolean G_CampaignVideoActive(void);
qboolean G_CampaignVideoPaused(int serverTime);
void G_CampaignVideoReply(int clientNum, const char *token, qboolean finished);
void G_CampaignVideoSkip(int clientNum, const char *token);
void G_CampaignMissionFailed(void);
void G_CampaignMissionStatus(qboolean active);
qboolean G_CampaignMissionStatusActive(void);
void G_CampaignMissionStatusText(const char *key);
void G_CampaignMissionStatusTime(int delay);
int G_CampaignMissionStatusRemaining(void);
void G_CampaignCredits(void);
void G_CampaignRetry(void);
void G_CampaignMissionRetry(gentity_t *player, const char *choice, const char *timeToken);
void G_CampaignMissionComplete(gentity_t *player, const char *choice, const char *timeToken);
qboolean G_CampaignExitIntermission(void);
void G_CampaignSync(int clientNum);
qboolean G_CampaignSpawn(gentity_t *ent);
qboolean G_CampaignEntitySpawn(gentity_t *ent);
qboolean G_CampaignGiveKey(gentity_t *target, const char *key);
qboolean G_CampaignHasKey(const char *key);
qboolean G_CampaignTakeKey(const char *key);
qboolean G_CampaignGiveGoodieKey(void);
qboolean G_CampaignTakeGoodieKey(void);
void G_CampaignWriteState(campaignSaveState_t *state);
qboolean G_CampaignReadState(const campaignSaveState_t *state);

void UpdatePlayerScriptTarget(void);
void G_CampaignScriptInit(void);
void G_CampaignCameraSync(int clientNum);
void Q3_CheckTasksCompleted(gentity_t *ent);
void Q3_SetParm(int entID, int parmNum, const char *value);
void SP_item_security_key(gentity_t *ent);
void SP_misc_camera_focus(gentity_t *ent);
void SP_misc_camera_track(gentity_t *ent);

void G_CampaignSave(qboolean reading);
void Rail_Reset(void);
qboolean Rail_Spawn(gentity_t *ent);
void Rail_Initialize(void);
void Rail_Update(void);
void Rail_LockCenterOfTrack(const char *name);
void Rail_UnLockCenterOfTrack(const char *name);
void G_SaveRail(qboolean reading);

#endif
