/* Native campaign world serialization. */
#ifndef G_SAVEGAME_H
#define G_SAVEGAME_H
#include "../shared/qcommon/obp_savegame.h"

typedef void (*saveFunction_t)(void);
void G_SaveRegisterFunction(const char *name, saveFunction_t function);
int G_SaveGame(int operation);
void G_SaveBlock(qboolean reading, unsigned int tag, void *data, int bytes);
void G_SaveString(qboolean reading, char **text);
void G_SaveTimers(qboolean reading);
void G_SaveScriptState(qboolean reading);
int trap_SaveGameIO(int operation, unsigned int tag, void *data, int bytes);
#endif
