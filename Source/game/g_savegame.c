/* Campaign world saves retain OBP character/profile state. Pointers are never
 * written as addresses: entity/group/item references use validated indices,
 * strings are bounded records, and callbacks use a compiled symbol registry.
 * Native structure layouts are protected by the exact build identifier. */
#include "g_local.h"
#include "g_camera.h"
#include "g_campaign.h"
#include "g_roff.h"
#include "g_savegame.h"
#include <stddef.h>

#define SG_TAG OBP_SAVE_TAG
#define ARRAY_LEN(a) ((int)(sizeof(a)/sizeof((a)[0])))
#define SG_MAX_FUNCTIONS 2048
#define SG_MAX_STRING 8192

typedef enum { SG_ZERO, SG_STRING, SG_ENTITY, SG_ITEM, SG_GROUP, SG_FUNCTION, SG_VEHICLE_INFO } saveKind_t;
typedef struct { size_t offset; saveKind_t kind; int count; } saveField_t;
#define SF(type,field,kind,count) { offsetof(type,field), SG_##kind, count }

static const saveField_t gentity_tFields[] = {
    SF(gentity_t, playerState, ZERO, 1),
    SF(gentity_t, m_pVehicle, ZERO, 1),
    SF(gentity_t, ghoul2, ZERO, 1),
    SF(gentity_t, parms, ZERO, 1),
    SF(gentity_t, behaviorSet, STRING, NUM_BSETS),
    SF(gentity_t, script_targetname, STRING, 1),
    SF(gentity_t, fullName, STRING, 1),
    SF(gentity_t, targetname, STRING, 1),
    SF(gentity_t, classname, STRING, 1),
    SF(gentity_t, client, ZERO, 1),
    SF(gentity_t, NPC, ZERO, 1),
    SF(gentity_t, roffname, STRING, 1),
    SF(gentity_t, rofftarget, STRING, 1),
    SF(gentity_t, healingclass, STRING, 1),
    SF(gentity_t, healingsound, STRING, 1),
    SF(gentity_t, ownername, STRING, 1),
    SF(gentity_t, model, STRING, 1),
    SF(gentity_t, model2, STRING, 1),
    SF(gentity_t, NPC_type, STRING, 1),
    SF(gentity_t, NPC_targetname, STRING, 1),
    SF(gentity_t, NPC_target, STRING, 1),
    SF(gentity_t, parent, ENTITY, 1),
    SF(gentity_t, nextTrain, ENTITY, 1),
    SF(gentity_t, prevTrain, ENTITY, 1),
    SF(gentity_t, message, STRING, 1),
    SF(gentity_t, target, STRING, 1),
    SF(gentity_t, target2, STRING, 1),
    SF(gentity_t, target3, STRING, 1),
    SF(gentity_t, target4, STRING, 1),
    SF(gentity_t, target5, STRING, 1),
    SF(gentity_t, target6, STRING, 1),
    SF(gentity_t, team, STRING, 1),
    SF(gentity_t, targetShaderName, STRING, 1),
    SF(gentity_t, targetShaderNewName, STRING, 1),
    SF(gentity_t, target_ent, ENTITY, 1),
    SF(gentity_t, closetarget, STRING, 1),
    SF(gentity_t, opentarget, STRING, 1),
    SF(gentity_t, paintarget, STRING, 1),
    SF(gentity_t, goaltarget, STRING, 1),
    SF(gentity_t, idealclass, STRING, 1),
    SF(gentity_t, think, FUNCTION, 1),
    SF(gentity_t, reached, FUNCTION, 1),
    SF(gentity_t, blocked, FUNCTION, 1),
    SF(gentity_t, touch, FUNCTION, 1),
    SF(gentity_t, use, FUNCTION, 1),
    SF(gentity_t, pain, FUNCTION, 1),
    SF(gentity_t, die, FUNCTION, 1),
    SF(gentity_t, chain, ENTITY, 1),
    SF(gentity_t, enemy, ENTITY, 1),
    SF(gentity_t, lastEnemy, ENTITY, 1),
    SF(gentity_t, activator, ENTITY, 1),
    SF(gentity_t, originalactivator, ENTITY, 1),
    SF(gentity_t, confusionactivator, ENTITY, 1),
    SF(gentity_t, corruptionactivator, ENTITY, 1),
    SF(gentity_t, stasisactivator, ENTITY, 1),
    SF(gentity_t, insanityactivator, ENTITY, 1),
    SF(gentity_t, teamchain, ENTITY, 1),
    SF(gentity_t, teammaster, ENTITY, 1),
    SF(gentity_t, soundSet, STRING, 1),
    SF(gentity_t, item, ITEM, 1),
    SF(gentity_t, cameraGroup, STRING, 1),
};
static const saveField_t gclient_tFields[] = {
    SF(gclient_t, weaponGhoul2, ZERO, MAX_SABERS),
    SF(gclient_t, hook, ENTITY, 1),
    SF(gclient_t, areabits, ZERO, 1),
    SF(gclient_t, squadname, STRING, 1),
    SF(gclient_t, team_leader, ENTITY, 1),
    SF(gclient_t, leader, ENTITY, 1),
    SF(gclient_t, follower, ENTITY, 1),
    SF(gclient_t, formationGoal, ENTITY, 1),
    SF(gclient_t, remote, ENTITY, 1),
    SF(gclient_t, SquadTeam, ENTITY, 1),
    SF(gclient_t, SquadTeam2, ENTITY, 1),
    SF(gclient_t, SquadTeam3, ENTITY, 1),
    SF(gclient_t, SpecialCharacter, ENTITY, 1),
    SF(gclient_t, VehicleMount, ENTITY, 1),
    SF(gclient_t, renderInfo.lastG2, ZERO, 1),
};
static const saveField_t gNPC_tFields[] = {
    SF(gNPC_t, touchedByPlayer, ENTITY, 1),
    SF(gNPC_t, aimingBeam, ENTITY, 1),
    SF(gNPC_t, eventOwner, ENTITY, 1),
    SF(gNPC_t, coverTarg, ENTITY, 1),
    SF(gNPC_t, tempGoal, ENTITY, 1),
    SF(gNPC_t, goalEntity, ENTITY, 1),
    SF(gNPC_t, lastGoalEntity, ENTITY, 1),
    SF(gNPC_t, eventualGoal, ENTITY, 1),
    SF(gNPC_t, captureGoal, ENTITY, 1),
    SF(gNPC_t, defendEnt, ENTITY, 1),
    SF(gNPC_t, greetEnt, ENTITY, 1),
    SF(gNPC_t, group, GROUP, 1),
    SF(gNPC_t, jumpTarget, ENTITY, 1),
    SF(gNPC_t, atstBoltModel, ZERO, 1),
    SF(gNPC_t, watchTarget, ENTITY, 1),
};
static const saveField_t Vehicle_tFields[] = {
    SF(Vehicle_t, m_pPilot, ENTITY, 1),
    SF(Vehicle_t, m_ppPassengers, ENTITY, VEH_MAX_PASSENGERS),
    SF(Vehicle_t, m_pDroidUnit, ENTITY, 1),
    SF(Vehicle_t, m_pParentEntity, ENTITY, 1),
    SF(Vehicle_t, m_vOrientation, ZERO, 1),
    SF(Vehicle_t, m_pVehicleInfo, VEHICLE_INFO, 1),
    SF(Vehicle_t, m_pOldPilot, ENTITY, 1),
};

typedef struct { const char *name; saveFunction_t function; } saveFunctionEntry_t;
static saveFunctionEntry_t saveFunctions[SG_MAX_FUNCTIONS];
static int saveFunctionCount;
extern void G_SaveRegisterAllFunctions(void);
extern gNPC_t *New_NPC_t(int entNum);
extern int bgNumAllAnims;
extern gclient_t g_clients[MAX_CLIENTS];
extern void G_SaveRail(qboolean reading);
extern void G_CampaignSave(qboolean reading);
extern void G_UpdateCvars(void);
extern void ref_link(gentity_t *ent);

static void SaveError(const char *message) { trap_Error(message); }

void G_SaveBlock(qboolean reading, unsigned int tag, void *data, int bytes)
{
    if (bytes < 0 || (unsigned int)bytes > OBP_SAVE_MAX_BYTES || (!data && bytes)) {
        SaveError("Invalid campaign save block"); return;
    }
    if (!trap_SaveGameIO(reading ? OBP_SAVE_IO_READ : OBP_SAVE_IO_WRITE, tag, data, bytes))
        SaveError("Campaign save stream failed");
}

void G_SaveString(qboolean reading, char **text)
{
    int length = -1;
    if (!reading && *text) {
        size_t n = strlen(*text);
        if (n >= SG_MAX_STRING) { SaveError("Campaign save string is too long"); return; }
        length = (int)n + 1;
    }
    G_SaveBlock(reading, SG_TAG('S','L','E','N'), &length, sizeof(length));
    if (length < -1 || length == 0 || length > SG_MAX_STRING) {
        SaveError("Invalid campaign save string length"); return;
    }
    if (reading) *text = length < 0 ? NULL : (char *)G_Alloc(length);
    if (length > 0) {
        G_SaveBlock(reading, SG_TAG('S','T','E','X'), *text, length);
        if ((*text)[length-1] || (int)strlen(*text) != length-1)
            SaveError("Invalid campaign save string terminator");
    }
}

void G_SaveRegisterFunction(const char *name, saveFunction_t function)
{
    int i;
    for (i = 0; i < saveFunctionCount; ++i)
        if (!strcmp(saveFunctions[i].name, name)) return;
    if (saveFunctionCount >= SG_MAX_FUNCTIONS) { SaveError("Campaign callback registry is full"); return; }
    saveFunctions[saveFunctionCount].name = name;
    saveFunctions[saveFunctionCount++].function = function;
}

static int SaveIndex(const void *pointer, const void *base, size_t size, int count)
{
    uintptr_t p = (uintptr_t)pointer, b = (uintptr_t)base;
    if (!pointer) return -1;
    if (p < b || p-b >= size*(size_t)count || (p-b)%size) {
        SaveError("Unregistered campaign save reference"); return -1;
    }
    return (int)((p-b)/size);
}

static void SaveReference(qboolean reading, void *address, saveKind_t kind)
{
    void *pointer = NULL;
    int index = -1, count = 0, i;
    size_t stride = 0;
    void *base = NULL;
    memcpy(&pointer, address, sizeof(pointer));
    if (kind == SG_ZERO) { if (reading) memset(address, 0, sizeof(pointer)); return; }
    if (kind == SG_STRING) { G_SaveString(reading, (char **)address); return; }
    if (kind == SG_FUNCTION) {
        saveFunction_t function = NULL;
        char *name = NULL;
        memcpy(&function, address, sizeof(function));
        if (!reading && function) {
            for (i=0; i<saveFunctionCount; ++i)
                if (saveFunctions[i].function == function) { name=(char *)saveFunctions[i].name; break; }
            if (!name) { SaveError("Campaign save encountered an unregistered callback"); return; }
        }
        G_SaveString(reading, &name);
        if (reading) {
            function = NULL;
            if (name) {
                for (i=0; i<saveFunctionCount; ++i)
                    if (!strcmp(saveFunctions[i].name,name)) { function=saveFunctions[i].function; break; }
                if (!function) { SaveError("Unknown callback in campaign save"); return; }
            }
            memcpy(address, &function, sizeof(function));
        }
        return;
    }
    if (kind == SG_VEHICLE_INFO) {
        char *name = !reading && pointer ? ((vehicleInfo_t *)pointer)->name : NULL;
        G_SaveString(reading, &name);
        if (reading) {
            index = name ? BG_VehicleGetIndex(name) : -1;
            if (name && (index <= 0 || index >= MAX_VEHICLES)) { SaveError("Missing vehicle definition in campaign save"); return; }
            pointer = name ? &g_vehicleInfo[index] : NULL;
            memcpy(address,&pointer,sizeof(pointer));
        }
        return;
    }
    switch (kind) {
    case SG_ENTITY: base=g_entities; stride=sizeof(gentity_t); count=MAX_GENTITIES; break;
    case SG_ITEM: base=bg_itemlist; stride=sizeof(gitem_t); count=bg_numItems; break;
    case SG_GROUP: base=level.groups; stride=sizeof(AIGroupInfo_t); count=MAX_FRAME_GROUPS; break;
    default: SaveError("Invalid campaign reference type"); return;
    }
    if (!reading) index=SaveIndex(pointer,base,stride,count);
    G_SaveBlock(reading, SG_TAG('R','E','F','S'), &index, sizeof(index));
    if (index < -1 || index >= count) { SaveError("Invalid campaign entity reference"); return; }
    if (reading) { pointer=index < 0 ? NULL : (byte *)base+stride*index; memcpy(address,&pointer,sizeof(pointer)); }
}

static void SaveStruct(qboolean reading, unsigned int tag, void *value, int bytes,
                       const saveField_t *fields, int fieldCount)
{
    byte *copy = (byte *)malloc(bytes);
    int i,j;
    if (!copy) { SaveError("Out of memory saving campaign"); return; }
    if (!reading) {
        memcpy(copy,value,bytes);
        for (i=0;i<fieldCount;++i) memset(copy+fields[i].offset,0,sizeof(void *)*fields[i].count);
    }
    G_SaveBlock(reading,tag,copy,bytes);
    if (reading) {
        for (i=0;i<fieldCount;++i) {
            for (j=0;j<fields[i].count*(int)sizeof(void *);++j)
                if (copy[fields[i].offset+j]) { free(copy); SaveError("Pointer data in campaign save"); return; }
        }
        memcpy(value,copy,bytes);
    }
    free(copy);
    for (i=0;i<fieldCount;++i)
        for (j=0;j<fields[i].count;++j)
            SaveReference(reading,(byte *)value+fields[i].offset+j*sizeof(void *),fields[i].kind);
}
#define SAVE_STRUCT(reading,tag,value,type) SaveStruct(reading,tag,value,sizeof(type),type##Fields,ARRAY_LEN(type##Fields))

static void SaveAnimations(qboolean reading)
{
    int count=bgNumAllAnims,i,present;
    G_SaveBlock(reading,SG_TAG('A','N','U','M'),&count,sizeof(count));
    if (count<0 || count>MAX_ANIM_FILES) { SaveError("Invalid saved animation cache"); return; }
    for (i=0;i<count;++i) {
        present=reading ? 0 : (bgAllAnims[i].anims != NULL);
        G_SaveBlock(reading,SG_TAG('A','F','I','L'),bgAllAnims[i].filename,sizeof(bgAllAnims[i].filename));
        if (!memchr(bgAllAnims[i].filename,0,sizeof(bgAllAnims[i].filename))) { SaveError("Invalid animation filename"); return; }
        G_SaveBlock(reading,SG_TAG('A','U','S','E'),&present,sizeof(present));
        if (present!=0 && present!=1) { SaveError("Invalid saved animation state"); return; }
        if (reading) {
            if (present && !bgAllAnims[i].anims) bgAllAnims[i].anims=(animation_t *)BG_Alloc(sizeof(animation_t)*MAX_TOTALANIMATIONS);
            if (!present) bgAllAnims[i].anims=NULL;
        }
        if (present) G_SaveBlock(reading,SG_TAG('A','D','A','T'),bgAllAnims[i].anims,sizeof(animation_t)*MAX_TOTALANIMATIONS);
    }
    if (reading) bgNumAllAnims=count;
}

static void SaveLevel(qboolean reading)
{
    static const saveField_t fields[] = {
        SF(level_locals_t,clients,ZERO,1), SF(level_locals_t,gentities,ZERO,1),
        SF(level_locals_t,spawnVars,ZERO,MAX_SPAWN_VARS*2),
        SF(level_locals_t,changemap,STRING,1), SF(level_locals_t,locationHead,ENTITY,1),
        SF(level_locals_t,mTargetAdjust,STRING,1)
    };
    level_locals_t *copy=(level_locals_t *)malloc(sizeof(level));
    fileHandle_t log=level.logFile;
    int i;
    if (!copy) { SaveError("Out of memory saving level"); return; }
    if (!reading) {
        *copy=level;
        copy->logFile=0;
        for (i=0;i<MAX_ALERT_EVENTS;++i) copy->alertEvents[i].owner=NULL;
        for (i=0;i<MAX_FRAME_GROUPS;++i) copy->groups[i].enemy=copy->groups[i].commander=NULL;
        for (i=0;i<MAX_INTEREST_POINTS;++i) copy->interestPoints[i].target=NULL;
    }
    SaveStruct(reading,SG_TAG('L','E','V','L'),copy,sizeof(*copy),fields,ARRAY_LEN(fields));
    if (reading) {
        for (i=0;i<MAX_ALERT_EVENTS;++i)
            if (copy->alertEvents[i].owner) { free(copy); SaveError("Pointer data in saved alert state"); return; }
        for (i=0;i<MAX_FRAME_GROUPS;++i)
            if (copy->groups[i].enemy || copy->groups[i].commander) { free(copy); SaveError("Pointer data in saved AI group"); return; }
        for (i=0;i<MAX_INTEREST_POINTS;++i)
            if (copy->interestPoints[i].target) { free(copy); SaveError("Pointer data in saved interest point"); return; }
        if (copy->num_entities<MAX_CLIENTS || copy->num_entities>MAX_GENTITIES || copy->maxclients!=1 ||
            copy->numConnectedClients<0 || copy->numConnectedClients>1 ||
            copy->numNonSpectatorClients<0 || copy->numNonSpectatorClients>1 ||
            copy->numPlayingClients<0 || copy->numPlayingClients>1 ||
            copy->numAlertEvents<0 || copy->numAlertEvents>MAX_ALERT_EVENTS ||
            copy->numCombatPoints<0 || copy->numCombatPoints>MAX_COMBAT_POINTS ||
            copy->numInterestPoints<0 || copy->numInterestPoints>MAX_INTEREST_POINTS) {
            free(copy); SaveError("Invalid campaign level state"); return;
        }
        for (i=0;i<copy->numConnectedClients;++i)
            if (copy->sortedClients[i]!=0) { free(copy); SaveError("Invalid saved player index"); return; }
        level=*copy;
        level.clients=g_clients; level.gentities=g_entities; level.gentitySize=sizeof(gentity_t); level.logFile=log;
        level.spawning=qfalse; level.numSpawnVars=level.numSpawnVarChars=0;
    }
    free(copy);
    for (i=0;i<MAX_ALERT_EVENTS;++i) SaveReference(reading,&level.alertEvents[i].owner,SG_ENTITY);
    for (i=0;i<MAX_FRAME_GROUPS;++i) {
        int j;
        SaveReference(reading,&level.groups[i].enemy,SG_ENTITY);
        SaveReference(reading,&level.groups[i].commander,SG_ENTITY);
        if (level.groups[i].numGroup<0 || level.groups[i].numGroup>MAX_GROUP_MEMBERS)
            SaveError("Invalid saved AI group");
        for (j=0;j<level.groups[i].numGroup;++j)
            if (level.groups[i].member[j].number<0 || level.groups[i].member[j].number>=MAX_GENTITIES)
                SaveError("Invalid saved AI member");
    }
    for (i=0;i<MAX_INTEREST_POINTS;++i)
        SaveReference(reading,&level.interestPoints[i].target,SG_STRING);
    {
        int escape[2]={gEscaping,gEscapeTime};
        G_SaveBlock(reading,SG_TAG('E','S','C','P'),escape,sizeof(escape));
        if ((escape[0]!=qfalse && escape[0]!=qtrue) || escape[1]<0) {
            SaveError("Invalid saved escape state"); return;
        }
        if (reading) { gEscaping=(qboolean)escape[0]; gEscapeTime=escape[1]; }
    }
}

static void SaveGhoul(qboolean reading, void **instance, qboolean weaponTemplate)
{
    const unsigned int owner=weaponTemplate ? OBP_SAVE_GHOUL2_WEAPON_TEMPLATE : OBP_SAVE_GHOUL2_ENTITY;
    if (!trap_SaveGameIO(reading ? OBP_SAVE_IO_GHOUL2_READ : OBP_SAVE_IO_GHOUL2_WRITE,owner,instance,0))
        SaveError("Campaign model serialization failed");
}

static void SaveEntities(qboolean reading)
{
    int i,j,flags;
    for (i=0;i<MAX_GENTITIES;++i) {
        gentity_t *ent=&g_entities[i];
        flags=0;
        if (!reading) {
            if (ent->inuse) flags=1|(ent->client ? 2 : 0)|(ent->NPC ? 4 : 0)|
                (ent->m_pVehicle ? 8 : 0)|(ent->parms ? 16 : 0);
            else if (ent->classname && !Q_stricmp(ent->classname,"freed")) flags=32;
        }
        G_SaveBlock(reading,SG_TAG('E','F','L','G'),&flags,sizeof(flags));
        if (flags<0 || flags>63 || ((flags&4) && i<MAX_CLIENTS) ||
            ((flags&1) ? (flags&32) : (flags&31))) { SaveError("Invalid saved entity flags"); return; }
        if (!(flags&1)) {
            int freetime=reading ? 0 : ent->freetime;
            // Quarantine time and the allocator-owned marker remain meaningful
            // even though an inactive entity has no serializable live payload.
            G_SaveBlock(reading,SG_TAG('E','F','R','E'),&freetime,sizeof(freetime));
            if (freetime<0) { SaveError("Invalid saved entity free time"); return; }
            if (reading) {
                memset(ent,0,sizeof(*ent)); ent->s.number=i;
                ent->freetime=freetime;
                if (flags&32) ent->classname="freed";
            }
            continue;
        }
        SAVE_STRUCT(reading,SG_TAG('E','N','T','Y'),ent,gentity_t);
        if (ent->s.number!=i || !ent->inuse || ent->localAnimIndex < -1 || ent->localAnimIndex >= MAX_ANIM_FILES) {
            SaveError("Invalid saved entity state"); return;
        }
        if (reading) {
            if (flags&2) { if(i<MAX_CLIENTS) ent->client=&g_clients[i]; else G_CreateFakeClient(i,&ent->client); }
            if (flags&4) ent->NPC=New_NPC_t(i);
            if (flags&8) G_AllocateVehicleObject(&ent->m_pVehicle);
            if (flags&16) ent->parms=(parms_t *)G_Alloc(sizeof(parms_t));
        }
        if (flags&2) {
            SAVE_STRUCT(reading,SG_TAG('C','L','N','T'),ent->client,gclient_t);
            for(j=0;j<MAX_SABERS;++j)
                if (ent->client->saber[j].numBlades<0 || ent->client->saber[j].numBlades>MAX_BLADES) {
                    SaveError("Invalid saved saber blade count"); return;
                }
            for(j=0;j<MAX_SABERS;++j) {
                SaveGhoul(reading,&ent->client->weaponGhoul2[j],qtrue);
                if (reading && ent->client->weaponGhoul2[j]) {
                    /* G_SaberModelSetup stores this future player attachment
                     * on the standalone weapon before copying it into slots
                     * 1/2. Recreate it from the restored saber definition after
                     * the engine has validated the detached weapon model. */
                    const int bolt=(ent->client->saber[j].saberFlags&SFL_BOLT_TO_WRIST) ? 3+j : j;
                    trap_G2API_SetBoltInfo(ent->client->weaponGhoul2[j],0,bolt);
                }
            }
            if (reading) { ent->playerState=&ent->client->ps; ent->client->renderInfo.lastG2=NULL; }
        }
        if (flags&4) SAVE_STRUCT(reading,SG_TAG('N','P','C','D'),ent->NPC,gNPC_t);
        if (flags&8) {
            SAVE_STRUCT(reading,SG_TAG('V','E','H','D'),ent->m_pVehicle,Vehicle_t);
            if (ent->m_pVehicle->m_iNumPassengers<0 || ent->m_pVehicle->m_iNumPassengers>VEH_MAX_PASSENGERS) {
                SaveError("Invalid saved vehicle passengers"); return;
            }
            if (reading) {
                if (!ent->client || !ent->m_pVehicle->m_pVehicleInfo) { SaveError("Saved vehicle has no client or definition"); return; }
                ent->m_pVehicle->m_vOrientation=ent->client->ps.vehOrientation;
            }
        }
        if (flags&16) G_SaveBlock(reading,SG_TAG('P','A','R','M'),ent->parms,sizeof(parms_t));
        SaveGhoul(reading,&ent->ghoul2,qfalse);
    }
    if (reading) {
        OBP_RebuildEntityAllocatorState();
        trap_LocateGameData(g_entities,level.num_entities,sizeof(gentity_t),&g_clients[0].ps,sizeof(gclient_t));
        for (i=0;i<MAX_GENTITIES;++i) {
            gentity_t *ent=&g_entities[i];
            if (!ent->inuse) continue;
            if (ent->r.bmodel && ent->model && ent->model[0]=='*') {
                const int contents=ent->r.contents;
                vec3_t mins,maxs;
                VectorCopy(ent->r.mins,mins);VectorCopy(ent->r.maxs,maxs);
                /* Rebind the map model without resetting saved collision state.
                 * Hidden/toggled brushes can have no contents; their saved
                 * bounds also belong to the restored world, not a fresh spawn. */
                trap_SetBrushModel(ent,ent->model);
                ent->r.contents=contents;
                VectorCopy(mins,ent->r.mins);VectorCopy(maxs,ent->r.maxs);
            }
            if (ent->r.linked) { ent->r.linked=qfalse; trap_LinkEntity(ent); }
            if (ent->ghoul2) trap_G2API_AttachInstanceToEntNum(ent->ghoul2,i,qtrue);
            if (ent->roffname && ent->next_roff_time) G_LoadRoff(ent->roffname);
        }
    }
}

static void SavePrepareReferenceTags(void)
{
    int i;
    // Reference tags and navgoals are static map data. Immediate spawners have
    // already registered their tags, but target-bearing refs defer registration
    // until all map targets exist. The campaign profile gate holds those thinks
    // during a native load. Finish only that registration before the saved world
    // replaces these fresh entities and their temporary info_null targets.
    for (i=MAX_CLIENTS;i<level.num_entities;++i) {
        gentity_t *ent=&g_entities[i];
        if (!ent->inuse || ent->think!=ref_link || ent->nextthink<=0) continue;
        ent->nextthink=0;
        ref_link(ent);
    }
}

int G_SaveGame(int operation)
{
    int i,layout[5]={sizeof(gentity_t),sizeof(gclient_t),sizeof(gNPC_t),sizeof(Vehicle_t),sizeof(level_locals_t)};
    int expected[5];
    qboolean reading=(operation==OBP_SAVE_READ);
    if (g_gametype.integer!=GT_SINGLEPLAYER || level.maxclients!=1) return qfalse;
    if (operation==OBP_SAVE_CAN_WRITE)
        return g_entities[0].inuse && g_entities[0].client &&
            g_clients[0].pers.connected==CON_CONNECTED && g_clients[0].sess.sessionTeam!=TEAM_SPECTATOR &&
            g_entities[0].health>0 && !level.intermissionQueued && !level.intermissiontime && !level.restarted &&
            !in_camera && !G_CampaignCheckpointProfilePending() && !trap_Cvar_VariableIntegerValue("g_campaignPause");
    if (operation==OBP_SAVE_FINISH || operation==OBP_SAVE_FINISH_CHECKPOINT) {
        G_UpdateCvars();
        g_clients[0].pers.connected=CON_CONNECTED;
        g_entities[0].playerState=&g_clients[0].ps;
        g_clients[0].ps.eFlags ^= EF_TELEPORT_BIT;
        G_ResetConfigstringIndexCache();
        UpdatePlayerScriptTarget();
        if (operation==OBP_SAVE_FINISH_CHECKPOINT && !G_CampaignBeginCheckpointProfile()) return qfalse;
        G_CampaignSync(0);
        if (operation==OBP_SAVE_FINISH) trap_Cvar_Set("g_campaignPause","0");
        return qtrue;
    }
    if (operation!=OBP_SAVE_READ && operation!=OBP_SAVE_WRITE) return qfalse;
    saveFunctionCount=0;
    G_SaveRegisterAllFunctions();
    memcpy(expected,layout,sizeof(layout));
    G_SaveBlock(reading,SG_TAG('L','A','Y','T'),layout,sizeof(layout));
    if (memcmp(layout,expected,sizeof(layout))) { SaveError("Campaign save uses a different game layout"); return qfalse; }
    if (reading) {
        SavePrepareReferenceTags();
        for (i=0;i<level.num_entities;++i) {
            gentity_t *ent=&g_entities[i];
            if(ent->r.linked) trap_UnlinkEntity(ent);
            if(ent->ghoul2) trap_G2API_CleanGhoul2Models(&ent->ghoul2);
            if(ent->client) for(int j=0;j<MAX_SABERS;++j)
                if(ent->client->weaponGhoul2[j]) trap_G2API_CleanGhoul2Models(&ent->client->weaponGhoul2[j]);
        }
        // The normal spawn/free path owns vehicle capacity. Keep existing NPC
        // and fake-client allocations reusable instead of consuming them twice.
        G_DiscardG2KillQueue();
        trap_G2API_CleanEntAttachments();
        G_ResetVehiclePool();
        G_RoffInit();
    }
    SaveLevel(reading);
    SaveAnimations(reading);
    SaveEntities(reading);
    G_SaveTimers(reading);
    G_SaveScriptState(reading);
    G_CampaignSave(reading);
    G_SaveRail(reading);
    return qtrue;
}
