#ifndef SV_SAVEGAME_H
#define SV_SAVEGAME_H
#include "../../shared/qcommon/obp_savegame.h"

void SV_CampaignSave_f(void);
void SV_CampaignLoad_f(void);
void SV_CampaignDeleteSave_f(void);
void SV_CampaignRefreshSaves_f(void);
int SV_SaveGameIO(int operation, unsigned int tag, void *data, int bytes);
int SV_SaveWrite(unsigned int tag, const void *data, int bytes);
int SV_SaveRead(unsigned int tag, void *data, int bytes);
qboolean SV_CampaignLoadClient(int clientNum);
void SV_CampaignCancelLoad(void);
qboolean SV_CampaignQueueCommand(client_t *client, const char *command);
qboolean SV_CampaignPumpCheckpoint(void);
qboolean SV_CampaignCheckpointSnapshot(const client_t *client);
qboolean GVM_SaveGame(int operation);
#endif
