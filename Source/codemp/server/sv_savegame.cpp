/* OBP native campaign persistence. World and ICARUS state are written to one
 * checked stream, with a fixed metadata prefix for the existing OBP menus. */
#include "server.h"
#include "sv_gameapi.h"
#include "sv_savegame.h"
#include "icarus/GameInterface.h"
#include "icarus/Q3_Registers.h"
#include "ghoul2/G2.h"
#include "ghoul2/g2_local.h"
#include "qcommon/cm_local.h"
#include <vector>
#include <limits>
#include <string>
extern void CM_FloodAreaConnections(clipMap_t &cm);

#ifndef OBP_SAVE_BUILD_ID
#define OBP_SAVE_BUILD_ID "unversioned-build"
#endif
#ifdef _DEBUG
#define OBP_SAVE_CONFIG "-debug"
#else
#define OBP_SAVE_CONFIG "-release"
#endif

static std::vector<byte> saveBytes;
static size_t saveCursor;
static int saveOperation=-1;
static bool loadPending=false, spawningSave=false;
// A failed-mission retry selects skills before continuing the restored actor.
// This is transient load context; ordinary named/quick loads still resume.
static bool checkpointProfileLoadPending=false;
// Configstrings can outnumber the wire reliable-command ring. Keep this one
// local restore's commands until they can be acknowledged in bounded batches,
// then publish a full snapshot after the complete ordered setup. The resident
// client's deeper received-command history holds the setup until that snapshot.
static std::vector<std::string> checkpointCommands;
static size_t checkpointCommandCursor;
static bool checkpointTransferPending=false, checkpointDraining=false;
static bool checkpointFinalSnapshot=false;
static int checkpointSnapshotSequence=-1, checkpointTransitionServerId;

static void ClearCheckpointTransfer(void)
{
    checkpointCommands.clear();checkpointCommandCursor=0;
    checkpointTransferPending=checkpointDraining=checkpointFinalSnapshot=false;
    checkpointSnapshotSequence=-1;checkpointTransitionServerId=0;
}

qboolean SV_CampaignCheckpointTransitionPending(void)
{
    if(checkpointSnapshotSequence>=0&&(!svs.clients||sv.state!=SS_GAME||
       svs.clients[0].state!=CS_ACTIVE||sv.serverId!=checkpointTransitionServerId))
        ClearCheckpointTransfer();
    return checkpointTransferPending||checkpointSnapshotSequence>=0?qtrue:qfalse;
}

void SV_CampaignAcknowledgeCheckpoint(client_t *client,int serverId)
{
    // The matching new server ID is applied while cgame executes CS_SYSTEMINFO.
    // A raw transport acknowledgment alone can arrive before that transition.
    if(checkpointSnapshotSequence>=0&&client==svs.clients&&
       serverId==checkpointTransitionServerId&&client->messageAcknowledge>=checkpointSnapshotSequence) {
        checkpointSnapshotSequence=-1;checkpointTransitionServerId=0;
    }
}

qboolean SV_CampaignQueueCommand(client_t *client,const char *command)
{
    if(!checkpointTransferPending||checkpointDraining||client!=svs.clients) return qfalse;
    // Reserve the entire pre-existing retransmit ring in the client's history.
    // Normal configstrings are bounded by MAX_GAMESTATE_CHARS; this also bounds
    // any unexpectedly noisy game-module restoration without cycling history.
    if(checkpointCommands.size()>=MAX_SERVER_COMMAND_HISTORY-MAX_RELIABLE_COMMANDS-1) {
        ClearCheckpointTransfer();
        Cvar_Set("g_campaignLoading","0");
        Com_Error(ERR_DROP,"Checkpoint reliable setup exceeds client history");
        return qtrue;
    }
    checkpointCommands.emplace_back(command);
    return qtrue;
}

qboolean SV_CampaignCheckpointSnapshot(const client_t *client)
{
    return checkpointFinalSnapshot&&client==svs.clients?qtrue:qfalse;
}

qboolean SV_CampaignPumpCheckpoint(void)
{
    if(!checkpointTransferPending&&checkpointSnapshotSequence<0) return qfalse;
    client_t *client=svs.clients;
    if(!client||client->state!=CS_ACTIVE||client->netchan.remoteAddress.type!=NA_LOOPBACK||
       sv.state!=SS_GAME||sv_gametype->integer!=GT_SINGLEPLAYER) {
        ClearCheckpointTransfer();Cvar_Set("g_campaignLoading","0");return qfalse;
    }
    // Keep transport acknowledgments running while preserving the user's menu
    // pause request. Game ticks remain held until the final full snapshot.
    Cvar_Set("sv_paused","0");
    if(!SV_CanSendClientMessage(client)) return qtrue;
    try {
        if(!checkpointTransferPending) {
            // Keep local transport live until the client actually consumes the
            // new server ID, even with an open paused menu. A lost final packet
            // must be retransmitted with its complete remaining reliable data.
            checkpointFinalSnapshot=true;
            client->deltaMessage=-1;
            SV_SendClientSnapshot(client);
            checkpointFinalSnapshot=false;
            return qtrue;
        }
        checkpointDraining=true;
        while(checkpointCommandCursor<checkpointCommands.size()&&
              client->reliableSequence-client->reliableAcknowledge<MAX_RELIABLE_COMMANDS/2) {
            SV_AddServerCommand(client,checkpointCommands[checkpointCommandCursor++].c_str());
        }
        checkpointDraining=false;
        if(checkpointCommandCursor==checkpointCommands.size()) {
            checkpointFinalSnapshot=true;
            client->deltaMessage=-1;
            const int snapshotSequence=client->netchan.outgoingSequence;
            SV_SendClientSnapshot(client);
            ClearCheckpointTransfer();
            checkpointSnapshotSequence=snapshotSequence;checkpointTransitionServerId=sv.serverId;
            Cvar_Set("g_campaignLoading","0");
            Cvar_Set("ui_spSaveStatus","Choose skills, then Join Game to continue from the checkpoint.");
            SV_BeginAutoRecordDemos();
        } else {
            // No snapshot: cgame must not see restored actors before their
            // models/configstrings, map_restart, and profile state are ready.
            static byte buffer[MAX_MSGLEN];
            msg_t message;
            MSG_Init(&message,buffer,sizeof(buffer));
            MSG_WriteLong(&message,client->lastClientCommand);
            SV_UpdateServerCommandsToClient(client,&message,0);
            SV_SendMessageToClient(&message,client);
        }
    } catch(...) {
        ClearCheckpointTransfer();Cvar_Set("g_campaignLoading","0");throw;
    }
    return qtrue;
}
static obpSaveHeader_t pendingHeader;
static char pendingUserinfo[MAX_INFO_STRING];
static const char *const slotNames[]={"slot1","slot2","slot3","slot4","slot5","slot6","quick","auto"};
static const char *const profileCvars[]={"model","forcepowers","saber1","saber2","color1","color2",
    "rgb_saber1","rgb_saber2","char_color_red","char_color_green","char_color_blue","sex","team_model"};
static const char *const campaignCvars[]={"g_spSkill","g_spCampaignSkill","g_spCarryLight",
    "ui_prisonerobj_currtotal","ui_prisonerobj_maxtotal","tiers_complete","tier_storyinfo","tier_1","tier_2","tier_3",
    "ui_tier1completed","ui_tier2completed","ui_tier3completed","g_gravity","timescale"};
static char pendingCvars[ARRAY_LEN(campaignCvars)][8192];

static void SaveFailure(const char *message)
{
    saveOperation=-1;
    spawningSave=false;
    loadPending=false;
    checkpointProfileLoadPending=false;
    ClearCheckpointTransfer();
    Cvar_Set("g_campaignLoading","0");
    Cvar_Set("g_campaignProfileSelecting","0");
    Cvar_Set("ui_campaignRetryPending","0");
    Cvar_Set("ui_spCheckpointAvailable","0");
    Cvar_Set("ui_spSaveStatus",va("Campaign save error: %s",message));
    Com_Error(ERR_DROP,"Campaign save: %s",message);
}
static bool SaveSlot(const char *name)
{
    for(const char *slot:slotNames) if(!strcmp(name,slot)) return true;
    return false;
}
static bool SaveMap(const char *name)
{
    if(!name || !*name || strlen(name)>=MAX_QPATH || *name=='/' || strstr(name,"..") || strstr(name,"//")) return false;
    for(const unsigned char *p=(const unsigned char *)name;*p;++p)
        if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-'||*p=='/')) return false;
    return true;
}
static const char *SavePath(const char *slot) { return va("saves/obp/%s.obps",slot); }

// Only files in the writable game directory belong to a local save slot.
// A valid save found through another search path can be loaded, but deleting a
// menu entry must never remove files from an archive or another installation.
static bool LocalSavePresent(const char *slot)
{
    char path[MAX_QPATH];
    Q_strncpyz(path,SavePath(slot),sizeof(path));
    return FS_FileExists(path)||FS_FileExists(va("%s.bak",path))||FS_FileExists(va("%s.tmp",path));
}

int SV_SaveWrite(unsigned int tag,const void *data,int bytes)
{
    if(saveOperation!=OBP_SAVE_WRITE || bytes<0 || (bytes && !data) ||
       (size_t)bytes>OBP_SAVE_MAX_BYTES-8 || saveBytes.size()>OBP_SAVE_MAX_BYTES-8-(size_t)bytes) {
        SaveFailure("invalid write size or state"); return 0;
    }
    uint32_t header[2]={tag,(uint32_t)bytes};
    const byte *p=(const byte *)header;
    saveBytes.insert(saveBytes.end(),p,p+sizeof(header));
    if(bytes) { p=(const byte *)data; saveBytes.insert(saveBytes.end(),p,p+bytes); }
    return 1;
}
int SV_SaveRead(unsigned int tag,void *data,int bytes)
{
    uint32_t header[2];
    if(saveOperation!=OBP_SAVE_READ || bytes<0 || (bytes&&!data) || saveCursor>saveBytes.size() ||
       saveBytes.size()-saveCursor<sizeof(header)) { SaveFailure("truncated read"); return 0; }
    memcpy(header,saveBytes.data()+saveCursor,sizeof(header));
    saveCursor+=sizeof(header);
    if(header[0]!=tag || header[1]!=(uint32_t)bytes || (size_t)bytes>saveBytes.size()-saveCursor) {
        SaveFailure("wrong chunk tag, size, or truncated data"); return 0;
    }
    if(bytes) memcpy(data,saveBytes.data()+saveCursor,bytes);
    saveCursor+=(size_t)bytes;
    return 1;
}

static void SaveText(bool reading,unsigned int tag,char *text,int capacity)
{
    int length=reading?0:(int)strlen(text)+1;
    if(reading) SV_SaveRead(OBP_SAVE_TAG('T','L','E','N'),&length,sizeof(length));
    else SV_SaveWrite(OBP_SAVE_TAG('T','L','E','N'),&length,sizeof(length));
    if(length<1 || length>capacity) { SaveFailure("invalid text length"); return; }
    if(reading) SV_SaveRead(tag,text,length); else SV_SaveWrite(tag,text,length);
    if(text[length-1] || (int)strlen(text)!=length-1) SaveFailure("invalid text terminator");
}

/* The renderer's legacy reader accepts a pointer without a length. Validate
 * every variable-size region before calling it, including model filenames. */
static bool ValidGhoulBlob(std::vector<byte> &blob)
{
    size_t at=0;
    auto number=[&](int &n)->bool { if(blob.size()-at<sizeof(n)) return false; memcpy(&n,blob.data()+at,sizeof(n));at+=sizeof(n);return true; };
    auto region=[&](size_t n)->bool { if(n>blob.size()-at) return false;at+=n;return true; };
    int models,count;
    CGhoul2Info info;
    const size_t block=(byte *)&info.mTransformedVertsArray-(byte *)&info.mModelindex;
    const size_t filename=(byte *)&info.mFileName-(byte *)&info.mModelindex;
    const size_t flags=(byte *)&info.mFlags-(byte *)&info.mModelindex;
#ifdef _G2_GORE
    const size_t gore=(byte *)&info.mGoreSetTag-(byte *)&info.mModelindex;
#endif
    if(!number(models)||models<0||models>256) return false;
    for(int i=0;i<models;++i) {
        size_t start=at;
        if(!region(block)||filename+sizeof(info.mFileName)>block||flags+sizeof(int)>block) return false;
        if(!memchr(blob.data()+start+filename,0,sizeof(info.mFileName))) return false;
        int modelFlags;
        memcpy(&modelFlags,blob.data()+start+flags,sizeof(modelFlags));
        modelFlags&=~GHOUL2_ZONETRANSALLOC;
        memcpy(blob.data()+start+flags,&modelFlags,sizeof(modelFlags));
#ifdef _G2_GORE
        // Renderer cleanup can run even when a later model-header check fails.
        // A saved cache tag must never release a current-process gore entry.
        if(gore+sizeof(int)>block) return false;
        const int noGore=0;
        memcpy(blob.data()+start+gore,&noGore,sizeof(noGore));
#endif
        for(size_t stride:{sizeof(surfaceInfo_t),sizeof(boneInfo_t),sizeof(boltInfo_t)-sizeof(mdxaBone_t)}) {
            if(!number(count)||count<0||count>65536) return false;
            size_t list=at;
            if(!region((size_t)count*stride)) return false;
            if(stride==sizeof(boneInfo_t)) {
                for(int bone=0;bone<count;++bone) {
                    boneInfo_t entry;
                    memcpy(&entry,blob.data()+list+(size_t)bone*stride,sizeof(entry));
                    // Addresses are never trusted, including in otherwise valid
                    // legacy renderer records. The renderer rebinds model poses.
                    entry.basepose=entry.baseposeInv=nullptr;
                    entry.baseposeParent=entry.baseposeInvParent=nullptr;
                    memcpy(blob.data()+list+(size_t)bone*stride,&entry,sizeof(entry));
                }
            }
        }
    }
    return at==blob.size();
}

/* Called only for gclient_t::weaponGhoul2, after byte-range validation. The
 * legacy weapon template records a future attachment to the player's model
 * zero, even while it is a standalone one-model instance. Loading that link
 * as an assembled graph invents a self-cycle (or a missing hand/wrist bolt).
 * Validate the template's shape and encoding, then load it detached. The game
 * restores the correct hand/wrist link from its saved saber definition. This
 * does not relax any attachment checks on an entity's assembled Ghoul2. */
static bool PrepareSavedWeaponTemplate(std::vector<byte> &blob)
{
    CGhoul2Info info;
    const size_t block=(byte *)&info.mTransformedVertsArray-(byte *)&info.mModelindex;
    const size_t linkOffset=sizeof(int)+(byte *)&info.mModelBoltLink-(byte *)&info.mModelindex;
    if(blob.size()<sizeof(int)+block) return false;
    int count,slot,link;
    memcpy(&count,blob.data(),sizeof(count));
    memcpy(&slot,blob.data()+sizeof(int),sizeof(slot));
    memcpy(&link,blob.data()+linkOffset,sizeof(link));
    if(count!=1 || slot!=0 || (link!=-1 && (link<0 || link>BOLT_AND))) return false;
    const int detached=-1;
    memcpy(blob.data()+linkOffset,&detached,sizeof(detached));
    return true;
}

struct SavedGhoul2Owner
{
    CGhoul2Info_v *models=nullptr;
    ~SavedGhoul2Owner() { if(models) re->G2API_CleanGhoul2Models(&models); }
    CGhoul2Info_v *release() { CGhoul2Info_v *result=models;models=nullptr;return result; }
};

int SV_SaveGameIO(int operation,unsigned int tag,void *data,int bytes)
{
    if(operation==OBP_SAVE_IO_WRITE) return SV_SaveWrite(tag,data,bytes);
    if(operation==OBP_SAVE_IO_READ) return SV_SaveRead(tag,data,bytes);
    if(operation==OBP_SAVE_IO_ERROR) { SaveFailure("game rejected invalid saved state"); return 0; }
    if((operation!=OBP_SAVE_IO_GHOUL2_WRITE && operation!=OBP_SAVE_IO_GHOUL2_READ)||!data ||
       (tag!=OBP_SAVE_GHOUL2_ENTITY && tag!=OBP_SAVE_GHOUL2_WEAPON_TEMPLATE) || bytes) {
        SaveFailure("unknown save operation"); return 0;
    }
    void **instance=(void **)data;
    int size=0;
    if(operation==OBP_SAVE_IO_GHOUL2_WRITE) {
        char *buffer=nullptr;
        if(*instance && !re->G2API_SaveGhoul2Models(*(CGhoul2Info_v *)*instance,&buffer,&size)) {
            SaveFailure("could not serialize model"); return 0;
        }
        SV_SaveWrite(OBP_SAVE_TAG('G','2','S','Z'),&size,sizeof(size));
        if(size) SV_SaveWrite(OBP_SAVE_TAG('G','2','D','A'),buffer,size);
        if(buffer) re->G2API_FreeSaveBuffer(buffer);
    } else {
        SV_SaveRead(OBP_SAVE_TAG('G','2','S','Z'),&size,sizeof(size));
        if(size<0 || size>16*1024*1024) { SaveFailure("invalid saved model size");return 0; }
        if(!size) { *instance=nullptr;return 1; }
        std::vector<byte> blob((size_t)size);
        SV_SaveRead(OBP_SAVE_TAG('G','2','D','A'),blob.data(),size);
        if(!ValidGhoulBlob(blob)) { SaveFailure("invalid model data");return 0; }
        if(tag==OBP_SAVE_GHOUL2_WEAPON_TEMPLATE && !PrepareSavedWeaponTemplate(blob)) {
            SaveFailure("invalid weapon model template");return 0;
        }
        // Allocate and delete the wrapper in the renderer's module. Its normal
        // destructor accesses the renderer-local Ghoul2 pool and cannot run in
        // the client engine. This source owns no pool entry (handle zero), so
        // its union destructor deliberately has no renderer work to perform.
        union EmptyGhoul2Source {
            CGhoul2Info_v model;
            EmptyGhoul2Source() : model() {}
            ~EmptyGhoul2Source() { assert(model.mItem==0); }
        } empty;
        SavedGhoul2Owner models;
        re->G2API_DuplicateGhoul2Instance(empty.model,&models.models);
        if(!models.models) { SaveFailure("could not allocate saved model");return 0; }
        re->G2API_LoadGhoul2Models(*models.models,(char *)blob.data());
        *instance=models.release();
    }
    return 1;
}

static bool ReadSavePath(const char *path,obpSaveHeader_t &header,std::vector<byte> *payload)
{
    fileHandle_t file=0;
    long length=FS_FOpenFileRead(path,&file,qtrue);
    if(!file) return false;
    bool ok=length>=(long)sizeof(header) && (unsigned long)length<=OBP_SAVE_MAX_BYTES+sizeof(header);
    if(ok) ok=FS_Read(&header,sizeof(header),file)==sizeof(header);
    if(ok) ok=!memcmp(header.magic,OBP_SAVE_MAGIC,8)&&header.version==OBP_SAVE_FORMAT&&
        header.headerBytes==sizeof(header)&&header.payloadBytes>0&&header.payloadBytes==(uint32_t)(length-sizeof(header))&&
        header.pointerBytes==sizeof(void *)&&header.endian==0x12345678&&
        memchr(header.build,0,sizeof(header.build))&&memchr(header.map,0,sizeof(header.map))&&
        memchr(header.timestamp,0,sizeof(header.timestamp))&&memchr(header.description,0,sizeof(header.description))&&
        !strcmp(header.build,OBP_SAVE_BUILD_ID OBP_SAVE_CONFIG)&&SaveMap(header.map)&&header.serverTime>=0;
    if(ok&&payload) {
        payload->resize(header.payloadBytes);
        ok=FS_Read(payload->data(),header.payloadBytes,file)==(int)header.payloadBytes&&
           Com_BlockChecksum(payload->data(),(int)payload->size())==header.payloadCRC;
        size_t at=0;
        while(ok&&at<payload->size()) {
            uint32_t chunk[2];
            if(payload->size()-at<sizeof(chunk)) {ok=false;break;}
            memcpy(chunk,payload->data()+at,sizeof(chunk));at+=sizeof(chunk);
            if(chunk[1]>payload->size()-at) {ok=false;break;}
            at+=chunk[1];
        }
    }
    FS_FCloseFile(file);
    return ok;
}

static bool ReadSave(const char *slot,obpSaveHeader_t &header,std::vector<byte> *payload)
{
    return ReadSavePath(SavePath(slot),header,payload);
}

static bool SavedMapAvailable(const obpSaveHeader_t &header)
{
    void *bsp=nullptr;
    const long bytes=FS_ReadFile(va("maps/%s.bsp",header.map),&bsp);
    const bool matches=bytes>0&&(uint32_t)LittleLong(Com_BlockChecksum(bsp,(int)bytes))==header.mapChecksum;
    if(bsp) FS_FreeFile(bsp);
    return matches;
}

static bool ReadCurrentCheckpoint(obpSaveHeader_t &header,std::vector<byte> &payload)
{
    if(com_dedicated->integer||!com_sv_running->integer||sv.state!=SS_GAME||
       sv_gametype->integer!=GT_SINGLEPLAYER||sv_maxclients->integer!=1||!svs.clients||
       svs.clients[0].state!=CS_ACTIVE||svs.clients[0].netchan.remoteAddress.type!=NA_LOOPBACK||
       loadPending||spawningSave||saveOperation!=-1) return false;
    const playerState_t *player=SV_GameClientNum(0);
    if(!player||player->persistant[PERS_TEAM]==TEAM_SPECTATOR||
       sv.serverId==std::numeric_limits<int>::max()) return false;
    // Continue means the mission's authored/initial checkpoint. A manual quick
    // save can be from a different point and is never a substitute for AUTO.
    return ReadSave("auto",header,&payload)&&!payload.empty()&&
        !Q_stricmp(header.map,Cvar_VariableString("mapname"))&&
        header.mapChecksum==(uint32_t)Cvar_VariableIntegerValue("sv_mapChecksum");
}

static void CheckpointRejected(const char *message)
{
    Cvar_Set("ui_spSaveStatus",message);
    Cvar_Set("ui_spCheckpointAvailable","0");
    Cvar_Set("ui_campaignRetryPending","0");
    Com_Printf("%s\n",message);
}

void SV_CampaignRefreshSaves_f(void)
{
    const bool canSave=com_sv_running->integer&&sv.state==SS_GAME&&sv_gametype->integer==GT_SINGLEPLAYER&&
        !com_dedicated->integer&&!loadPending&&!spawningSave&&saveOperation==-1&&sv_maxclients->integer==1&&svs.clients&&
        svs.clients[0].state==CS_ACTIVE&&svs.clients[0].netchan.remoteAddress.type==NA_LOOPBACK&&GVM_SaveGame(OBP_SAVE_CAN_WRITE);
    Cvar_Set("ui_spCanSave",canSave?"1":"0");
    obpSaveHeader_t checkpoint;
    std::vector<byte> checkpointPayload;
    // Requested when opening/refreshing a menu, not on each frame. Validate the
    // payload too so a readable header cannot enable a damaged checkpoint.
    // A checkpoint restores the already loaded map, whose checksum was checked
    // by ReadCurrentCheckpoint. Do not reread a potentially large BSP from disk
    // merely to open the retry menu or to reuse that same collision world.
    const bool canContinue=ReadCurrentCheckpoint(checkpoint,checkpointPayload);
    Cvar_Set("ui_spCheckpointAvailable",canContinue?"1":"0");
    for(size_t i=0;i<ARRAY_LEN(slotNames);++i) {
        obpSaveHeader_t h;
        const bool valid=ReadSave(slotNames[i],h,nullptr);
        const bool present=LocalSavePresent(slotNames[i]);
        Cvar_Set(va("ui_spSaveValid%u",(unsigned)i),valid?"1":"0");
        Cvar_Set(va("ui_spSavePresent%u",(unsigned)i),present?"1":"0");
        Cvar_Set(va("ui_spSaveSlot%u",(unsigned)i),valid?va("%s  %s",h.map,h.timestamp):
            (FS_FileExists(SavePath(slotNames[i]))?"Incompatible or damaged save":present?"Incomplete save":"Empty"));
    }
}

void SV_CampaignDeleteSave_f(void)
{
    // The UI confirms a selected slot before queuing this local console
    // command. Never accept filenames, paths, or a default slot here.
    if(Cmd_Argc()!=2||!SaveSlot(Cmd_Argv(1))) {
        Cvar_Set("ui_spSaveStatus","Choose slot1..slot6, quick, or auto to delete.");
        Com_Printf("%s\n",Cvar_VariableString("ui_spSaveStatus"));
        return;
    }
    if(com_dedicated->integer||loadPending||spawningSave||saveOperation!=-1) {
        Cvar_Set("ui_spSaveStatus","Cannot delete a save during a save or load operation, or on a dedicated server.");
        Com_Printf("%s\n",Cvar_VariableString("ui_spSaveStatus"));
        return;
    }

    char path[MAX_QPATH],file[MAX_QPATH];
    Q_strncpyz(path,SavePath(Cmd_Argv(1)),sizeof(path));
    bool present=false,removed=true;
    for(const char *suffix:{"",".bak",".tmp"}) {
        Com_sprintf(file,sizeof(file),"%s%s",path,suffix);
        if(!FS_FileExists(file)) continue;
        present=true;
        FS_HomeRemove(file);
        if(FS_FileExists(file)) removed=false;
    }
    Cvar_Set("ui_spSaveStatus",!present?"This slot has no local save to delete.":
        removed?"Save deleted.":"Could not remove all files for this save.");
    Com_Printf("%s\n",Cvar_VariableString("ui_spSaveStatus"));
    SV_CampaignRefreshSaves_f();
}

static void SaveSettings(bool reading)
{
    char value[8192];
    for(size_t i=0;i<ARRAY_LEN(campaignCvars);++i) {
        const char *name=campaignCvars[i];
        if(!reading) Q_strncpyz(value,Cvar_VariableString(name),sizeof(value));
        SaveText(reading,OBP_SAVE_TAG('C','V','A','R'),value,sizeof(value));
        if(reading) {
            Q_strncpyz(pendingCvars[i],value,sizeof(pendingCvars[i]));
            Cvar_Set(name,value);
        }
    }
}
static void SaveConfigstrings(bool reading)
{
    std::vector<char> text(MAX_GAMESTATE_CHARS);
    int count=reading?0:MAX_CONFIGSTRINGS;
    if(reading) SV_SaveRead(OBP_SAVE_TAG('C','S','N','M'),&count,sizeof(count));
    else SV_SaveWrite(OBP_SAVE_TAG('C','S','N','M'),&count,sizeof(count));
    if(count!=MAX_CONFIGSTRINGS) {SaveFailure("wrong configstring count");return;}
    for(int i=0;i<count;++i) {
        if(!reading) Q_strncpyz(text.data(),sv.configstrings[i]?sv.configstrings[i]:"",(int)text.size());
        SaveText(reading,OBP_SAVE_TAG('C','S','T','R'),text.data(),(int)text.size());
        // Connection/server IDs are recreated for this session.
        if(reading&&i!=CS_SYSTEMINFO&&i!=CS_SERVERINFO) SV_SetConfigstring(i,text.data());
    }
}
static void SavePortals(bool reading)
{
    int areas=cmg.numAreas;
    if(reading) SV_SaveRead(OBP_SAVE_TAG('A','R','E','A'),&areas,sizeof(areas));
    else SV_SaveWrite(OBP_SAVE_TAG('A','R','E','A'),&areas,sizeof(areas));
    if(areas!=cmg.numAreas||areas<0||areas>4096) {SaveFailure("wrong map portal count");return;}
    int bytes=areas*areas*(int)sizeof(int);
    if(reading) {
        SV_SaveRead(OBP_SAVE_TAG('P','O','R','T'),cmg.areaPortals,bytes);
        for(int i=0;i<areas*areas;++i) if(cmg.areaPortals[i]<0||cmg.areaPortals[i]>MAX_GENTITIES) SaveFailure("invalid portal references");
        CM_FloodAreaConnections(cmg);
    } else SV_SaveWrite(OBP_SAVE_TAG('P','O','R','T'),cmg.areaPortals,bytes);
}

void SV_CampaignSave_f(void)
{
    char slot[16];
    Q_strncpyz(slot,Cmd_Argc()==2?Cmd_Argv(1):"quick",sizeof(slot));
    if(!SaveSlot(slot)) {Com_Printf("Use save slot1..slot6, quick, or auto.\n");return;}
    if(loadPending||saveOperation!=-1||!com_sv_running->integer||sv.state!=SS_GAME||
        sv_gametype->integer!=GT_SINGLEPLAYER||com_dedicated->integer||sv_maxclients->integer!=1||
        svs.clients[0].state!=CS_ACTIVE||svs.clients[0].netchan.remoteAddress.type!=NA_LOOPBACK||!GVM_SaveGame(OBP_SAVE_CAN_WRITE)) {
        Cvar_Set("ui_spSaveStatus","Save after joining the mission, while alive and outside a cinematic.");
        Com_Printf("%s\n",Cvar_VariableString("ui_spSaveStatus"));return;
    }
    saveBytes.clear();saveCursor=0;saveOperation=OBP_SAVE_WRITE;
    obpSaveHeader_t header={};
    memcpy(header.magic,OBP_SAVE_MAGIC,8);header.version=OBP_SAVE_FORMAT;header.headerBytes=sizeof(header);
    header.pointerBytes=sizeof(void *);header.endian=0x12345678;header.serverTime=sv.time;
    header.mapChecksum=(uint32_t)Cvar_VariableIntegerValue("sv_mapChecksum");
    Q_strncpyz(header.build,OBP_SAVE_BUILD_ID OBP_SAVE_CONFIG,sizeof(header.build));
    Q_strncpyz(header.map,Cvar_VariableString("mapname"),sizeof(header.map));
    qtime_t date;Com_RealTime(&date);
    Com_sprintf(header.timestamp,sizeof(header.timestamp),"%04d-%02d-%02d %02d:%02d",date.tm_year+1900,date.tm_mon+1,date.tm_mday,date.tm_hour,date.tm_min);
    Q_strncpyz(header.description,header.map,sizeof(header.description));
    char info[MAX_INFO_STRING];SV_GetUserinfo(0,info,sizeof(info));
    SaveText(false,OBP_SAVE_TAG('U','I','N','F'),info,sizeof(info));
    SaveSettings(false);SaveConfigstrings(false);
    if(!GVM_SaveGame(OBP_SAVE_WRITE)||!iICARUS||!iICARUS->Save()||!Q3_VariableSave()) {
        saveOperation=-1;saveBytes.clear();Cvar_Set("ui_spSaveStatus","The game could not be saved.");return;
    }
    SavePortals(false);
    header.payloadBytes=(uint32_t)saveBytes.size();header.payloadCRC=Com_BlockChecksum(saveBytes.data(),(int)saveBytes.size());
    char path[MAX_QPATH],temporary[MAX_QPATH],backup[MAX_QPATH];
    Q_strncpyz(path,SavePath(slot),sizeof(path));Com_sprintf(temporary,sizeof(temporary),"%s.tmp",path);Com_sprintf(backup,sizeof(backup),"%s.bak",path);
    fileHandle_t file=FS_FOpenFileWrite(temporary);
    bool ok=file&&FS_Write(&header,sizeof(header),file)==sizeof(header)&&FS_Write(saveBytes.data(),(int)saveBytes.size(),file)==(int)saveBytes.size();
    if(file) {FS_ForceFlush(file);FS_FCloseFile(file);}
    saveOperation=-1;
    bool backedUp=false,restored=false;
    if(ok) {
        std::vector<byte> verify;obpSaveHeader_t checked;
        // Validate the complete temporary stream before touching the old slot.
        ok=ReadSavePath(temporary,checked,&verify)&&!memcmp(&checked,&header,sizeof(header));
        if(ok&&FS_FileExists(path)) { backedUp=FS_AtomicRename(path,backup);ok=backedUp; }
        if(ok) ok=FS_AtomicRename(temporary,path);
        if(ok) ok=ReadSave(slot,checked,&verify)&&!memcmp(&checked,&header,sizeof(header));
        if(!ok&&backedUp) restored=FS_AtomicRename(backup,path);
    }
    if(FS_FileExists(temporary)) FS_HomeRemove(temporary);
    saveBytes.clear();
    Cvar_Set("ui_spSaveStatus",ok?"Game saved.":
        backedUp&&!restored?"Save failed; the previous save is retained as .bak.":"Save failed; the previous slot was preserved.");
    Com_Printf("%s\n",Cvar_VariableString("ui_spSaveStatus"));
    SV_CampaignRefreshSaves_f();
}

void SV_CampaignCancelLoad(void)
{
    if(spawningSave) return;
    loadPending=false;saveOperation=-1;saveCursor=0;saveBytes.clear();
    checkpointProfileLoadPending=false;
    ClearCheckpointTransfer();
    Cvar_Set("g_campaignLoading","0");
    Cvar_Set("g_campaignProfileSelecting","0");
    Cvar_Set("ui_campaignRetryPending","0");
    Cvar_Set("ui_spCheckpointAvailable","0");
}

static void RestoreCheckpointInPlace(void)
{
    client_t *client=&svs.clients[0];
    std::vector<std::string> previousConfigstrings;
    previousConfigstrings.reserve(MAX_CONFIGSTRINGS);
    for(int i=0;i<MAX_CONFIGSTRINGS;++i)
        previousConfigstrings.emplace_back(sv.configstrings[i]?sv.configstrings[i]:"");

    SV_StopAutoRecordDemos();
    ClearCheckpointTransfer();
    checkpointTransferPending=true;
    // Reuse the same loaded map and client/renderer/UI, just as map_restart
    // does. A native game VM restart also releases its per-level G_Alloc arena
    // so repeated checkpoint restores cannot accumulate saved strings/NPC data.
    SV_AddServerCommand(client,"map_restart\n");
    svs.snapFlagServerBit^=SNAPFLAG_SERVERCOUNT;
    sv.serverId=Q_max(com_frameTime,sv.serverId+1);
    Cvar_Set("sv_serverid",va("%i",sv.serverId));
    sv.restartTime=0;
    sv.time=pendingHeader.serverTime;
    sv.timeResidual=0;
    sv.botFrameTime=sv.time;
    sv.state=SS_LOADING;
    // Suppress intermediate worldspawn configstrings. Only the final restored
    // values are sent below, after the world and spectator gate are complete.
    sv.restarting=qfalse;
    memset(client->csUpdated,0,sizeof(client->csUpdated));
    // Retire collision links while their owning game entities still exist.
    // VM restart zeroes r.linked, so waiting until saved-world loading would
    // leave actors created after the checkpoint in the server sector lists.
    for(int i=0;i<sv.num_entities;++i) {
        sharedEntity_t *entity=SV_GentityNum(i);
        if(entity->r.linked||sv.svEntities[i].worldSector) SV_UnlinkEntity(entity);
    }
    SV_RestartGame();
    for(size_t i=0;i<ARRAY_LEN(campaignCvars);++i) Cvar_Set(campaignCvars[i],pendingCvars[i]);
    re->G2API_SetTime(sv.time,0);
    SaveConfigstrings(true);
    loadPending=true;
    if(!SV_CampaignLoadClient(0)) {SaveFailure("could not restore local checkpoint player");return;}

    client->gentity=SV_GentityNum(0);
    client->gentity->s.number=0;
    client->lastUserInfoChange=client->lastUserInfoCount=0;
    memset(&client->lastUsercmd,0,sizeof(client->lastUsercmd));
    client->lastUsercmd.serverTime=sv.time;
    client->oldServerTime=0;
    // Do not replace entity baselines: they are still shared with the resident
    // client. Retire only old frame deltas and force a complete new snapshot.
    SV_ResetSnapshotHistory(1);
    client->deltaMessage=-1;
    client->nextSnapshotTime=svs.time;
    client->nextDatagramUsec=0;
    sv.state=SS_GAME;
    for(int i=0;i<MAX_CONFIGSTRINGS;++i)
        if(previousConfigstrings[i]!=(sv.configstrings[i]?sv.configstrings[i]:""))
            client->csUpdated[i]=qtrue;
    SV_UpdateConfigstrings(client);
    // Include the fresh server ID before the first restored snapshot. A paused
    // local menu can prevent the normal SV_Frame infostring update otherwise.
    SV_SetConfigstring(CS_SYSTEMINFO,Cvar_InfoString_Big(CVAR_SYSTEMINFO));
    cvar_modifiedFlags&=~CVAR_SYSTEMINFO;
    SV_SetConfigstring(CS_SERVERINFO,Cvar_InfoString(CVAR_SERVERINFO));
    cvar_modifiedFlags&=~CVAR_SERVERINFO;
}

void SV_CampaignLoad_f(void)
{
    char slot[16];
    const bool checkpoint=Cmd_Argc()>1&&!strcmp(Cmd_Argv(1),"*checkpoint");
    if(checkpoint&&Cmd_Argc()!=2) {CheckpointRejected("Use load *checkpoint without additional arguments.");return;}
    Q_strncpyz(slot,Cmd_Argc()==2?Cmd_Argv(1):"quick",sizeof(slot));
    std::vector<byte> payload;obpSaveHeader_t header;
    bool selected=false;
    const bool respawn=!strcmp(slot,"*respawn");
    if(loadPending||spawningSave||checkpointTransferPending||saveOperation!=-1) {
        const char *message="A save or load is already in progress.";
        if(checkpoint) CheckpointRejected(message);
        else { Cvar_Set("ui_spSaveStatus",message);Com_Printf("%s\n",message); }
        return;
    }
    if(checkpoint) {
        if(!ReadCurrentCheckpoint(header,payload)) {
            CheckpointRejected("No valid checkpoint is available for this mission.");
            return;
        }
        Q_strncpyz(slot,"auto",sizeof(slot));selected=true;
    }
    if(respawn) {
        if(com_dedicated->integer||!com_sv_running->integer||sv_gametype->integer!=GT_SINGLEPLAYER) return;
        const char *current=Cvar_VariableString("mapname");
        const uint32_t checksum=(uint32_t)Cvar_VariableIntegerValue("sv_mapChecksum");
        for(const char *candidate:{"auto","quick"}) {
            if(ReadSave(candidate,header,&payload)&&!Q_stricmp(header.map,current)&&header.mapChecksum==checksum) {
                Q_strncpyz(slot,candidate,sizeof(slot));selected=true;break;
            }
        }
        if(!selected) {
            Cvar_Set("ui_spSaveStatus","No checkpoint for this mission; restarting mission.");
            Cbuf_AddText("map_restart 0\n");
            return;
        }
    }
    if(!SaveSlot(slot)||com_dedicated->integer) {Com_Printf("Choose a local OBP singleplayer save slot.\n");return;}
    if(!selected&&!ReadSave(slot,header,&payload)) {Cvar_Set("ui_spSaveStatus","Save is missing, damaged, or belongs to a different build.");Com_Printf("%s\n",Cvar_VariableString("ui_spSaveStatus"));return;}
    if(!checkpoint&&!SavedMapAvailable(header)) {
        Cvar_Set("ui_spSaveStatus","The saved map is missing or has changed.");
        if(respawn) Cbuf_AddText("map_restart 0\n");
        return;
    }
    SV_CampaignCancelLoad();
    checkpointProfileLoadPending=checkpoint;
    if(checkpoint) Cvar_Set("ui_campaignRetryPending","1");
    saveBytes.swap(payload);saveCursor=0;saveOperation=OBP_SAVE_READ;pendingHeader=header;
    SaveText(true,OBP_SAVE_TAG('U','I','N','F'),pendingUserinfo,sizeof(pendingUserinfo));
    if(!Info_Validate(pendingUserinfo)) {SaveFailure("invalid player profile");return;}
    SaveSettings(true);
    // A load resumes the selected OBP profile. A normal New Game continues to use
    // the existing spectator/profile/join policy.
    Cvar_Set("g_gametype",va("%d",GT_SINGLEPLAYER));Cvar_Set("sv_maxclients","1");
    Cvar_Set("bot_enable","0");Cvar_Set("bot_minplayers","0");Cvar_Set("cl_paused","0");
    Cvar_Get("g_campaignLoading","0",CVAR_ROM);Cvar_Set("g_campaignLoading","1");
    for(const char *name:profileCvars) {
        const char *value=Info_ValueForKey(pendingUserinfo,name);
        if(*value) Cvar_Set(name,value);
    }
    spawningSave=true;
    try {
        if(checkpoint) {
            RestoreCheckpointInPlace();
            spawningSave=false;
            return;
        }
        SV_SpawnServer(header.map,qtrue,eForceReload_NOTHING);
    } catch (...) {
        spawningSave=false;
        SV_CampaignCancelLoad();
        throw;
    }
    spawningSave=false;
    // Worldspawn may reset gravity and other script settings. Restore the saved
    // values after spawning too, before the VM's resume cvar update.
    for(size_t i=0;i<ARRAY_LEN(campaignCvars);++i) Cvar_Set(campaignCvars[i],pendingCvars[i]);
    sv.time=header.serverTime;sv.timeResidual=0;re->G2API_SetTime(sv.time,0);
    SaveConfigstrings(true);
    loadPending=true;
    Cvar_Set("g_campaignPause","1");Cvar_Set("ui_spSaveStatus","Loading saved game...");
}

qboolean SV_CampaignLoadClient(int clientNum)
{
    if(!loadPending||clientNum!=0||sv_gametype->integer!=GT_SINGLEPLAYER||
        svs.clients[0].netchan.remoteAddress.type!=NA_LOOPBACK) return qfalse;
    loadPending=false;
    const bool checkpointProfile=checkpointProfileLoadPending;
    checkpointProfileLoadPending=false;
    SV_SetUserinfo(0,pendingUserinfo);
    ICARUS_Shutdown();ICARUS_Init();
    if(!GVM_SaveGame(OBP_SAVE_READ)||!iICARUS||!iICARUS->Load()||!Q3_VariableLoad()) {SaveFailure("could not restore scripts or world");return qfalse;}
    SavePortals(true);
    if(saveCursor!=saveBytes.size()) {SaveFailure("unexpected trailing data");return qfalse;}
    for(int i=0;i<sv.num_entities;++i) {
        sharedEntity_t *ent=SV_GentityNum(i);
        if(ent->script_targetname&&*ent->script_targetname) ICARUS_AssociateEnt(ent);
    }
    if(!GVM_SaveGame(checkpointProfile?OBP_SAVE_FINISH_CHECKPOINT:OBP_SAVE_FINISH)) {SaveFailure("could not resume player");return qfalse;}
    saveOperation=-1;saveBytes.clear();saveCursor=0;
    // The transfer/loading gate remains atomic. Once committed, a profile
    // spectator must not freeze the restored NPCs, scripts or world clock.
    Cvar_Set("g_campaignLoading",checkpointTransferPending?"1":"0");Cvar_Set("g_campaignPause","0");
    Cvar_Set("ui_spSaveStatus",checkpointTransferPending?"Restoring checkpoint...":
        checkpointProfile?"Choose skills, then Join Game to continue from the checkpoint.":"Game loaded.");
    Cvar_Set("ui_campaignRetryPending","0");Cvar_Set("ui_spCheckpointAvailable","0");
    SV_UpdateConfigstrings(&svs.clients[0]);
    svs.clients[0].lastUsercmd.serverTime=sv.time;
    Com_Printf("Loaded campaign save on %s.\n",pendingHeader.map);
    return qtrue;
}
