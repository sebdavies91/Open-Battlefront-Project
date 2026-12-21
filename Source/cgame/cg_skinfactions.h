/* Skin-faction visuals. Included by cg_players.c; no build-system entry needed. */
#define OBP_FACTION_COUNT 12
#define OBP_FACTION_SKINS 4096
static const char *obpFactionTags[OBP_FACTION_COUNT] = { "TOR", "TSE", "MAN", "REP", "CIS", "BH", "REB", "EMP", "PIR", "RES", "FO", "CIV" };
static const char *obpFactionIcons[OBP_FACTION_COUNT] = { "oldrepublic", "sithempire", "mandalorians", "republic", "separatists", "bountyhunters", "rebellion", "empire", "pirates", "resistance", "firstorder", "civilians" };
static const byte obpFactionRGB[OBP_FACTION_COUNT][3] = { {255,255,255}, {16,16,16}, {255,213,42}, {160,32,112}, {41,156,214}, {185,154,69}, {240,68,50}, {146,157,170}, {184,106,36}, {245,166,35}, {181,22,50}, {255,241,204} };
static struct { char key[MAX_QPATH * 2]; int faction; } obpFactionSkins[OBP_FACTION_SKINS];
static struct { char key[MAX_QPATH * 2]; int faction; } obpFactionCache[MAX_GENTITIES];
static int obpFactionSkinCount;
static qhandle_t obpFactionIconShaders[OBP_FACTION_COUNT];

void CG_InitSkinFactionVisuals(void)
{
 static char buffer[65536];
 int i, len; fileHandle_t f; char path[MAX_QPATH]; const char *p, *token;
 obpFactionSkinCount = 0;
 memset(obpFactionCache, 0, sizeof(obpFactionCache));
 for (i = 0; i < OBP_FACTION_COUNT; i++) {
  Com_sprintf(path, sizeof(path), "gfx/hud/i_icon_%s", obpFactionIcons[i]);
  obpFactionIconShaders[i] = trap_R_RegisterShaderNoMip(path);
  Com_sprintf(path, sizeof(path), "models/factionskins/%s.txt", obpFactionTags[i]);
  len = trap_FS_FOpenFile(path, &f, FS_READ);
  if (!f) continue;
  if (len <= 0 || len >= sizeof(buffer)) { trap_FS_FCloseFile(f); continue; }
  trap_FS_Read(buffer, len, f); trap_FS_FCloseFile(f); buffer[len] = 0;
  p = buffer;
  while (p) {
   token = COM_ParseExt(&p, qtrue);
   if (!token[0]) break;
   if (obpFactionSkinCount >= OBP_FACTION_SKINS) { CG_Printf("Faction skin table full\n"); break; }
   Q_strncpyz(obpFactionSkins[obpFactionSkinCount].key, token, sizeof(obpFactionSkins[0].key));
   obpFactionSkins[obpFactionSkinCount++].faction = i;
  }
 }
}

/* NPCs do not populate player modelName/skinName fields. Decode the same
 * CS_MODELS path used by CG_G2AnimEntModelLoad, including its *skin suffix. */
static qboolean CG_NPCFactionSkinKey(const char *path, char *model, int modelSize,
                                    char *skin, int skinSize)
{
 char buffer[MAX_QPATH * 2], *suffix, *end;
 const char *prefix = "models/players/";
 if (!path || Q_stricmpn(path, prefix, strlen(prefix))) return qfalse;
 if (strlen(path) >= sizeof(buffer)) return qfalse;
 Q_strncpyz(buffer, path + strlen(prefix), sizeof(buffer));
 suffix = strrchr(buffer, '*');
 if (suffix) { *suffix++ = 0; }
 end = strrchr(buffer, '/');
 if (!end || end == buffer || strlen(end) < 5 ||
     Q_stricmp(end + strlen(end) - 4, ".glm")) return qfalse;
 *end = 0;
 if (strlen(buffer) >= modelSize) return qfalse;
 Q_strncpyz(model, buffer, modelSize);
 Q_strncpyz(skin, suffix && suffix[0] ? suffix : "default", skinSize);
 return qtrue;
}

static int CG_SkinFaction(centity_t *cent, const clientInfo_t *ci)
{
 char key[MAX_QPATH * 2]; int i, found = -1, exact = -1, modelLen, entity;
 char model[MAX_QPATH], skin[MAX_QPATH];
 if (!cent || !ci) return -1;
 Q_strncpyz(model, ci->modelName, sizeof(model));
 Q_strncpyz(skin, ci->skinName[0] ? ci->skinName : "default", sizeof(skin));
 if (cent->currentState.eType == ET_NPC &&
     cent->currentState.modelindex > 0 && cent->currentState.modelindex < MAX_MODELS) {
  if (!CG_NPCFactionSkinKey(CG_ConfigString(CS_MODELS + cent->currentState.modelindex),
                            model, sizeof(model), skin, sizeof(skin))) return 11;
 }
 if (!model[0]) return 11;
 entity = cent->currentState.number;
 if (entity < 0 || entity >= MAX_GENTITIES) return -1;
 Com_sprintf(key, sizeof(key), "%s/%s", model, skin);
 if (!Q_stricmp(key, obpFactionCache[entity].key)) return obpFactionCache[entity].faction;
 modelLen = strlen(model);
 for (i = 0; i < obpFactionSkinCount; i++) {
  if (!Q_stricmp(key, obpFactionSkins[i].key)) { exact = obpFactionSkins[i].faction; break; }
  if (!Q_stricmpn(model, obpFactionSkins[i].key, modelLen) && obpFactionSkins[i].key[modelLen] == '/') {
   if (found == -1) found = obpFactionSkins[i].faction;
   else if (found != obpFactionSkins[i].faction) found = -2;
  }
 }
 /* Team-forced skins may fall back only to an unambiguous model family. */
 if (exact < 0) exact = found >= 0 ? found : 11;
 Q_strncpyz(obpFactionCache[entity].key, key, sizeof(obpFactionCache[entity].key));
 obpFactionCache[entity].faction = exact;
 return exact;
}

static qboolean CG_ShowSkinFaction(centity_t *cent, const clientInfo_t *ci)
{
 const entityState_t *state = &cent->currentState;

 /* Cinematic cameras show the scene without floating gameplay faction icons. */
 if (in_camera && BG_IsCooperativeGametype(cgs.gametype)) return qfalse;

 if (!cg_drawFaction.integer || !cg.snap || !ci || ci->team == TEAM_SPECTATOR ||
     state->NPC_class == CLASS_VEHICLE || (state->eFlags & (EF_DEAD | EF_NODRAW)))
  return qfalse;

 /* The model updates its cloak transition after this marker would be submitted.
  * Check both the snapshot and the transition to cover the first decloak frame. */
 if ((state->powerups & (1 << PW_CLOAKED)) || cent->cloaked || cent->uncloaking > cg.time)
  return qfalse;

 return !CG_MindTrickHidesOwner(cent);
}

static qboolean CG_FactionPointVisible(const centity_t *cent, const vec3_t point)
{
 trace_t trace;
 CG_Trace(&trace, cg.refdef.vieworg, NULL, NULL, point, cg.snap->ps.clientNum,
          CONTENTS_SOLID | CONTENTS_OPAQUE);
 return !trace.startsolid && !trace.allsolid &&
        (trace.fraction == 1.0f || trace.entityNum == cent->currentState.number);
}

static qboolean CG_FactionSensorReveals(const centity_t *cent)
{
 const playerState_t *viewer = &cg.snap->ps;
 if (cent->currentState.number == viewer->clientNum) return qfalse;
 if (CG_BinocularXRayShellActive()) return qtrue;
 if ((viewer->fd.forcePowersActive & (1 << FP_SEE)) &&
     viewer->fd.forcePowerLevel[FP_SEE] >= FORCE_LEVEL_3 &&
     DistanceSquared(cent->lerpOrigin, cg.refdef.vieworg) <= 1024.0f * 1024.0f)
  return qtrue;
 /* Radar contacts belong to the radar HUD. Only active Force See level 3
  * or x-ray binoculars may reveal a world faction marker through a wall. */
 return qfalse;
}

static void CG_SkinFactionFloatSprite(centity_t *cent, qhandle_t shader)
{
 refEntity_t sprite;
 vec3_t target;
 if (!cg.snap) return;
 memset(&sprite, 0, sizeof(sprite));
 VectorCopy(cent->lerpOrigin, sprite.origin);
 sprite.origin[2] += 96.0f;
 /* Trace the body as well as the icon: the icon may clear a wall that
  * completely conceals the character below it. */
 VectorCopy(cent->lerpOrigin, target);
 target[2] += 24.0f;
 if (!CG_FactionPointVisible(cent, target) || !CG_FactionPointVisible(cent, sprite.origin)) {
  if (!CG_FactionSensorReveals(cent)) return;
  sprite.renderfx |= RF_NODEPTH;
 }
 sprite.reType = RT_SPRITE; sprite.customShader = shader; sprite.radius = 8.0f;
 if (cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson)
  sprite.renderfx |= RF_THIRD_PERSON;
 sprite.shaderRGBA[0] = sprite.shaderRGBA[1] = sprite.shaderRGBA[2] = sprite.shaderRGBA[3] = 255;
 trap_R_AddRefEntityToScene(&sprite);
}

