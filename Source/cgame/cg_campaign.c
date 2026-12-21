// Campaign presentation for GT_SINGLEPLAYER and GT_COOPERATIVE.
// The server owns script waits, mission outcomes, path traversal and participation.
#include "cg_local.h"
#include "../qcommon/obp_ui_typography.h"
#include "cg_camera.h"
#include "../ui/ui_shared.h"
#include "../ui/ui_public.h"
#include "../game/bg_campaign.h"
#include "../game/bg_campaign_text.h"
#include <errno.h>

#define CAMPAIGN_TEXT_LINES 64
#define CAMPAIGN_LINE_BYTES 256
#define CAMPAIGN_TEXT_WIDTH 560
#define CAMPAIGN_TEXT_SCALE OBP_UI_DESCRIPTION_SCALE
#define CAMPAIGN_LINE_HEIGHT (CG_Text_Height("Ag", CAMPAIGN_TEXT_SCALE, FONT_SMALL) + 3)

typedef struct {
    char lines[CAMPAIGN_TEXT_LINES][CAMPAIGN_LINE_BYTES];
    int count, start, duration;
    vec4_t color;
} campaignText_t;

qboolean InCinematic = qfalse;
int CinematicNum = -1;
static int videoToken, videoStart, videoLastToken;
static qboolean videoSkipArmed;
static qboolean hudVisible = qtrue, interfaceVisible = qtrue;
static int missionState, missionTime;
static int remoteViewEntity = -1, remoteViewGeneration;
static qboolean remoteViewPanel;
extern qboolean InBriefing;
static float remoteViewHeight = DEFAULT_VIEWHEIGHT;
static char missionKey[MAX_STRING_CHARS];
static qboolean failureMenuOpened, completionMenuOpened;
/* Checkpoint retries keep the player in spectator while the restored world
 * continues. Only an explicit Join confirms the edited loadout. */
static qboolean checkpointProfilePending;
static int checkpointProfileGeneration;
static campaignText_t caption, scrollText, centerText;

static qboolean CampaignMode(void) { return BG_IsCooperativeGametype(cgs.gametype); }
static qboolean CampaignInteger(int arg, int minimum, int maximum, int *out)
{
    char token[64], *end;
    long value;
    trap_Argv(arg, token, sizeof(token));
    if (!*token) return qfalse;
    errno = 0;
    value = strtol(token, &end, 10);
    if (errno == ERANGE || *end || value < minimum || value > maximum) return qfalse;
    *out = (int)value;
    return qtrue;
}
/* Script cosmetics belong to one entity lifetime. Reliable commands can arrive
 * before the matching snapshot: retain future generations but never apply them
 * to an older occupant of the same entity slot. */
typedef struct {
    char path[MAX_QPATH];
    void *ghoul2;
    qhandle_t model;
    qboolean attempted;
} campaignHand_t;
typedef struct {
    int generation;
    int weaponOwner; // elected real-client index + 1; zero means ordinary actor
    int jetpackChoice, jetpackModel; // cosmetic only: no flight/exhaust state
    void *jetpackBody;
    qboolean moreLight, noAngles;
    int faceAnim, faceUntil, eyes, eyesUntil;
    char skin[MAX_QPATH];
    qhandle_t skinHandle;
    qboolean skinAttempted;
    void *skinBody;
    campaignHand_t hand[2];
    unsigned bladeKnown[MAX_SABERS], bladeOff[MAX_SABERS], colorKnown[MAX_SABERS];
    saber_colors_t color[MAX_SABERS][MAX_BLADES], oldColor[MAX_SABERS][MAX_BLADES];
    unsigned oldColorKnown[MAX_SABERS];
    clientInfo_t *colorClient;
    int colorSaberIndex[MAX_SABERS];
} campaignActor_t;
static campaignActor_t campaignActors[MAX_GENTITIES];

static clientInfo_t *CampaignActorClient(centity_t *cent)
{
    if (cent->currentState.eType == ET_NPC) return cent->npcClient;
    if (cent->currentState.eType == ET_PLAYER && cent->currentState.number >= 0 &&
        cent->currentState.number < MAX_CLIENTS) return &cgs.clientinfo[cent->currentState.number];
    return NULL;
}
static void CampaignActorClear(campaignActor_t *actor, centity_t *cent)
{
    int i, j;
    clientInfo_t *ci = cent ? CampaignActorClient(cent) : NULL;
    if (cent && actor->skinBody && actor->skinBody == cent->ghoul2) {
        qhandle_t skin = ci ? ci->torsoSkin : 0;
        trap_G2API_SetSkin(cent->ghoul2, 0, skin, skin);
    }
    if (ci && ci == actor->colorClient)
        for (i = 0; i < MAX_SABERS; ++i) for (j = 0; j < MAX_BLADES; ++j)
            if (actor->oldColorKnown[i] & (1u << j)) ci->saber[i].blade[j].color = actor->oldColor[i][j];
    for (i = 0; i < 2; ++i)
        if (actor->hand[i].ghoul2) trap_G2API_CleanGhoul2Models(&actor->hand[i].ghoul2);
    memset(actor, 0, sizeof(*actor));
    actor->faceAnim = actor->eyes = -1;
}
void CG_CampaignResetActors(void)
{
    int i;
    for (i = 0; i < MAX_GENTITIES; ++i)
        CampaignActorClear(&campaignActors[i], &cg_entities[i]);
}
static campaignActor_t *CampaignActorFor(centity_t *cent)
{
    campaignActor_t *actor;
    int id;
    if (!CampaignMode() || !cent || !cent->currentValid) return NULL;
    id = cent->currentState.number;
    if (id < 0 || id >= ENTITYNUM_WORLD) return NULL;
    actor = &campaignActors[id];
    if (!actor->generation) return NULL;
    if (cent->currentState.userInt2 > actor->generation) CampaignActorClear(actor, cent);
    if (actor->generation <= 0 || actor->generation != cent->currentState.userInt2) return NULL;
    return actor;
}
static qboolean CampaignAssetPath(const char *path, qboolean empty)
{
    const char *p;
    if (!path || !*path) return empty;
    if (strlen(path) >= MAX_QPATH || *path == '/' || strstr(path, "..")) return qfalse;
    for (p = path; *p; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
            (*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '/' || *p == '.')) return qfalse;
    return p[-1] != '/';
}
static void CampaignActorCommand(void)
{
    int id, generation, a = 0, b = 0, c = 0, face = -1, eyes = -1;
    int count = trap_Argc();
    char operation[24], value[MAX_STRING_CHARS];
    campaignActor_t *actor;
    centity_t *cent;
    if (count < 5 || !CampaignInteger(1, 0, ENTITYNUM_WORLD - 1, &id) ||
        !CampaignInteger(2, 1, 2147483647, &generation)) return;
    trap_Argv(3, operation, sizeof(operation));
    trap_Argv(4, value, sizeof(value));
    if (!strcmp(operation, "light") || !strcmp(operation, "noangles")) {
        if (count != 5 || !CampaignInteger(4, 0, 1, &a)) return;
    } else if (!strcmp(operation, "playerweapon")) {
        if (count != 6 || !CampaignInteger(4, 0, MAX_CLIENTS - 1, &a) ||
            !CampaignInteger(5, 0, OBP_JETPACK_CHOICES, &b)) return;
    } else if (!strcmp(operation, "face")) {
        if (count != 6 || !CampaignInteger(5, -1, 20 * 60 * 1000, &a)) return;
        if (!Q_stricmp(value, "SET_FACEEYESCLOSED")) eyes = 1;
        else if (!Q_stricmp(value, "SET_FACEEYESOPENED")) eyes = 0;
        else if (!Q_stricmp(value, "SET_FACEBLINK")) eyes = 1;
        else if (!Q_stricmp(value, "SET_FACEAUX")) face = FACE_ALERT;
        else if (!Q_stricmp(value, "SET_FACEFROWN")) face = FACE_FROWN;
        else if (!Q_stricmp(value, "SET_FACEBLINKFROWN")) { face = FACE_FROWN; eyes = 1; }
        else if (!Q_stricmp(value, "SET_FACESMILE")) face = FACE_SMILE;
        else if (!Q_stricmp(value, "SET_FACEGLAD")) { face = FACE_TALK1; eyes = 1; }
        else if (!Q_stricmp(value, "SET_FACEHAPPY")) face = FACE_TALK1;
        else if (!Q_stricmp(value, "SET_FACESHOCKED")) { face = FACE_TALK3; eyes = 0; }
        else if (Q_stricmp(value, "SET_FACENORMAL")) return;
        if (a < 0 && Q_stricmp(value, "SET_FACEEYESCLOSED") && Q_stricmp(value, "SET_FACEEYESOPENED")) return;
    } else if (!strcmp(operation, "hand")) {
        const char *ext;
        if (count != 6 || !CampaignInteger(4, 0, 1, &a)) return;
        trap_Argv(5, value, sizeof(value));
        if (!Q_stricmp(value, "none")) value[0] = 0;
        ext = strrchr(value, '.');
        if (!CampaignAssetPath(value, qtrue) || (*value && (!ext ||
            (Q_stricmp(ext, ".glm") && Q_stricmp(ext, ".md3"))))) return;
    } else if (!strcmp(operation, "skin")) {
        const char *ext = strrchr(value, '.');
        if (count != 5 || !CampaignAssetPath(value, qfalse) || !ext || Q_stricmp(ext, ".skin")) return;
    } else if (!strcmp(operation, "blade")) {
        if (count != 7 || !CampaignInteger(4, 0, MAX_SABERS - 1, &a) ||
            !CampaignInteger(5, 0, MAX_BLADES - 1, &b) || !CampaignInteger(6, 0, 1, &c)) return;
    } else if (!strcmp(operation, "blades")) {
        if (count != 6 || !CampaignInteger(4, 0, MAX_SABERS - 1, &a) ||
            !CampaignInteger(5, 0, (1 << MAX_BLADES) - 1, &b)) return;
    } else if (!strcmp(operation, "color")) {
        if (count != 7 || !CampaignInteger(4, 0, MAX_SABERS - 1, &a) ||
            !CampaignInteger(5, 0, MAX_BLADES - 1, &b) || !CampaignInteger(6, 0, NUM_SABER_COLORS - 1, &c)) return;
    } else return;
    cent = &cg_entities[id];
    actor = &campaignActors[id];
    if (generation < actor->generation ||
        (cent->currentValid && generation < cent->currentState.userInt2)) return;
    if (generation != actor->generation) {
        CampaignActorClear(actor, cent);
        actor->generation = generation;
    }
    if (!strcmp(operation, "playerweapon")) { actor->weaponOwner = a + 1; actor->jetpackChoice = b; }
    else if (!strcmp(operation, "light")) actor->moreLight = a != 0;
    else if (!strcmp(operation, "noangles")) actor->noAngles = a != 0;
    else if (!strcmp(operation, "face")) {
        if (!Q_stricmp(value, "SET_FACEEYESCLOSED") || !Q_stricmp(value, "SET_FACEEYESOPENED")) {
            actor->eyes = eyes;
            actor->eyesUntil = !Q_stricmp(value, "SET_FACEEYESCLOSED") ? 2147483647 : cg.time + 1;
        } else {
            actor->faceAnim = face;
            actor->faceUntil = cg.time + a;
            actor->eyes = eyes;
            actor->eyesUntil = cg.time + (a ? a : 300);
            if (!Q_stricmp(value, "SET_FACENORMAL")) { actor->eyes = 0; actor->eyesUntil = cg.time + 1; }
        }
    } else if (!strcmp(operation, "hand")) {
        if (strcmp(actor->hand[a].path, value)) {
            if (actor->hand[a].ghoul2) trap_G2API_CleanGhoul2Models(&actor->hand[a].ghoul2);
            memset(&actor->hand[a], 0, sizeof(actor->hand[a]));
            Q_strncpyz(actor->hand[a].path, value, sizeof(actor->hand[a].path));
        }
    } else if (!strcmp(operation, "skin")) {
        Q_strncpyz(actor->skin, value, sizeof(actor->skin));
        actor->skinHandle = 0; actor->skinAttempted = qfalse;
    } else if (!strcmp(operation, "blade")) {
        actor->bladeKnown[a] |= 1u << b;
        if (c) actor->bladeOff[a] &= ~(1u << b); else actor->bladeOff[a] |= 1u << b;
    } else if (!strcmp(operation, "blades")) {
        actor->bladeKnown[a] = (1u << MAX_BLADES) - 1;
        actor->bladeOff[a] = b;
    } else if (!strcmp(operation, "color")) {
        actor->colorKnown[a] |= 1u << b;
        actor->color[a][b] = (saber_colors_t)c;
    }
}
qboolean CG_CampaignNoAngles(centity_t *cent)
{
    campaignActor_t *actor = CampaignActorFor(cent);
    return actor && actor->noAngles;
}
void CG_CampaignFace(centity_t *cent, int *animation, int *eyes)
{
    campaignActor_t *actor = CampaignActorFor(cent);
    *animation = *eyes = -1;
    if (!actor) return;
    if (actor->faceAnim >= 0 && cg.time < actor->faceUntil) *animation = actor->faceAnim;
    if (actor->eyes >= 0) {
        *eyes = actor->eyes;
        if (cg.time >= actor->eyesUntil) { *eyes = 0; actor->eyes = -1; }
    }
}
int CG_CampaignPlayerWeaponOwner(int entityNum)
{
    campaignActor_t *actor;
    if (entityNum < MAX_CLIENTS || entityNum >= ENTITYNUM_WORLD ||
        cg_entities[entityNum].currentState.eType != ET_NPC) return -1;
    actor = CampaignActorFor(&cg_entities[entityNum]);
    if (!actor || actor->weaponOwner <= 0 || actor->weaponOwner > MAX_CLIENTS ||
        !cgs.clientinfo[actor->weaponOwner - 1].infoValid) return -1;
    return actor->weaponOwner - 1;
}

/* -1 keeps ordinary entity rules; 0 is a player double with no owned pack. */
int CG_CampaignPlayerJetpackChoice(int entityNum)
{
    if (CG_CampaignPlayerWeaponOwner(entityNum) < 0) return -1;
    return campaignActors[entityNum].jetpackChoice;
}

void CG_CampaignPlayerJetpackSurfaces(centity_t *cent)
{
    static const char bobaModel[] = "models/players/boba_fett/model.glm";
    campaignActor_t *actor;
    const char *model;
    if (!cent || !cent->ghoul2 || CG_CampaignPlayerWeaponOwner(cent->currentState.number) < 0 ||
        cent->currentState.modelindex <= 0 || cent->currentState.modelindex >= MAX_MODELS) return;
    actor = &campaignActors[cent->currentState.number];
    if (actor->jetpackBody == cent->ghoul2 && actor->jetpackModel == cent->currentState.modelindex) return;
    model = CG_ConfigString(CS_MODELS + cent->currentState.modelindex);
    if (!model || !*model) return;
    actor->jetpackBody = cent->ghoul2;
    actor->jetpackModel = cent->currentState.modelindex;
    /* Match human Boba registration: the selected attachment replaces the
     * baked pack, including when the player owns no pack or selects boots. */
    if (!Q_stricmpn(model, bobaModel, sizeof(bobaModel) - 1) &&
        (!model[sizeof(bobaModel) - 1] || model[sizeof(bobaModel) - 1] == '*')) {
        trap_G2API_SetSurfaceOnOff(cent->ghoul2, "torso_rjet", 0x00000100 /* G2SURFACEFLAG_NODESCENDANTS */);
        trap_G2API_SetSurfaceOnOff(cent->ghoul2, "torso_cjet", 0x00000100);
        trap_G2API_SetSurfaceOnOff(cent->ghoul2, "torso_ljet", 0x00000100);
    }
}

void CG_CampaignSaber(centity_t *cent, clientInfo_t *ci, int saber)
{
    campaignActor_t *actor = CampaignActorFor(cent);
    int i, owner;
    if (!actor || !ci || saber < 0 || saber >= MAX_SABERS) return;
    owner = CG_CampaignPlayerWeaponOwner(cent->currentState.number);
    if (actor->colorClient != ci) {
        memset(actor->oldColorKnown, 0, sizeof(actor->oldColorKnown));
        actor->colorClient = ci;
    }
    if (cent->currentState.eType == ET_NPC) {
        int model = saber ? cent->currentState.npcSaber2 : cent->currentState.npcSaber1;
        if (actor->colorSaberIndex[saber] != model) {
            actor->colorSaberIndex[saber] = model;
            actor->oldColorKnown[saber] = 0;
        }
    }
    for (i = 0; i < ci->saber[saber].numBlades && i < MAX_BLADES; ++i) {
        bladeInfo_t *blade = &ci->saber[saber].blade[i];
        if (owner >= 0 || (actor->colorKnown[saber] & (1u << i))) {
            if (!(actor->oldColorKnown[saber] & (1u << i))) {
                actor->oldColor[saber][i] = blade->color;
                actor->oldColorKnown[saber] |= 1u << i;
            }
            blade->color = owner >= 0 ? (saber_colors_t)(saber ?
                cgs.clientinfo[owner].icolor2 : cgs.clientinfo[owner].icolor1) : actor->color[saber][i];
        }
        if (actor->bladeKnown[saber] & (1u << i)) {
            blade->active = !(actor->bladeOff[saber] & (1u << i));
            blade->desiredLength = blade->active ? blade->lengthMax : 0;
            // Individual script switches also govern multi-blade light emission.
            if (!blade->active) blade->length = 0;
        }
    }
}
void CG_CampaignActorRender(centity_t *cent, refEntity_t *body, vec3_t angles)
{
    campaignActor_t *actor = CampaignActorFor(cent);
    int i, j;
    if (CG_CampaignIsViewEntity(cent)) body->renderfx |= RF_THIRD_PERSON;
    if (!actor) return;
    /* MP RF_MINLIGHT is the blue hologram effect, not SP's neutral fill. */
    if (actor->moreLight) body->renderfx |= RF_MORELIGHT;
    if (*actor->skin && cent->ghoul2) {
        if (!actor->skinAttempted) {
            actor->skinHandle = trap_R_RegisterSkin(actor->skin);
            actor->skinAttempted = qtrue; actor->skinBody = NULL;
        }
        if (actor->skinHandle && actor->skinBody != cent->ghoul2) {
            trap_G2API_SetSkin(cent->ghoul2, 0, actor->skinHandle, actor->skinHandle);
            actor->skinBody = cent->ghoul2;
        }
    }
    if (!cent->ghoul2 || (cent->currentState.eFlags & (EF_NODRAW | EF_DISINTEGRATION)) ||
        (cent->currentState.powerups & (1 << PW_CLOAKED))) return;
    for (i = 0; i < 2; ++i) {
        campaignHand_t *hand = &actor->hand[i];
        refEntity_t item;
        mdxaBone_t bolt;
        int boltIndex;
        if (!*hand->path) continue;
        if (!hand->attempted) {
            const char *ext = strrchr(hand->path, '.');
            hand->attempted = qtrue;
            if (ext && !Q_stricmp(ext, ".glm")) {
                trap_G2API_InitGhoul2Model(&hand->ghoul2, hand->path, 0, 0, 0, 0, 0);
                if (hand->ghoul2 && trap_G2API_SkinlessModel(hand->ghoul2, 0)) {
                    char skin[MAX_QPATH], *slash;
                    qhandle_t skinHandle;
                    Q_strncpyz(skin, hand->path, sizeof(skin)); slash = strrchr(skin, '/');
                    if (slash) { slash[1] = 0; Q_strcat(skin, sizeof(skin), "model_default.skin"); }
                    skinHandle = slash ? trap_R_RegisterSkin(skin) : 0;
                    if (skinHandle) trap_G2API_SetSkin(hand->ghoul2, 0, skinHandle, skinHandle);
                }
            } else hand->model = trap_R_RegisterModel(hand->path);
        }
        if (!hand->ghoul2 && !hand->model) continue;
        boltIndex = trap_G2API_AddBolt(cent->ghoul2, 0, i ? "*l_hand" : "*r_hand");
        if (boltIndex < 0 || !trap_G2API_GetBoltMatrix(cent->ghoul2, 0, boltIndex, &bolt,
            angles, body->origin, cg.time, cgs.gameModels, cent->modelScale)) continue;
        memset(&item, 0, sizeof(item));
        item.reType = RT_MODEL; item.hModel = hand->model; item.ghoul2 = hand->ghoul2;
        item.renderfx = body->renderfx; item.radius = 64;
        VectorCopy(body->lightingOrigin, item.lightingOrigin); item.shadowPlane = body->shadowPlane;
        memcpy(item.shaderRGBA, body->shaderRGBA, sizeof(item.shaderRGBA));
        for (j = 0; j < 3; ++j) {
            item.origin[j] = bolt.matrix[j][3];
            item.axis[0][j] = bolt.matrix[j][0];
            item.axis[1][j] = bolt.matrix[j][1];
            item.axis[2][j] = bolt.matrix[j][2];
        }
        VectorCopy(item.origin, item.oldorigin);
        for (j = 0; j < 3; ++j) VectorNormalize(item.axis[j]);
        vectoangles(item.axis[0], item.angles);
        item.angles[ROLL] = atan2(item.axis[1][2], item.axis[2][2]) * 180.0f / M_PI;
        VectorCopy(cent->modelScale, item.modelScale);
        // Separate instances preserve all OBP weapon and jetpack attachment slots.
        trap_R_AddRefEntityToScene(&item);
    }
}

static qboolean CampaignString(const char *key, char *text, int size)
{
    if (*key == '#' || *key == '@') ++key;
    text[0] = 0;
    if (!*key || !trap_SP_GetStringTextString(key, text, size) ||
        !*text || !strncmp(text, "??", 2)) {
        text[0] = 0;
        return qfalse;
    }
    return qtrue;
}
static const char *CampaignLabel(const char *key, const char *fallback)
{
    static char text[4][512];
    static unsigned slot;
    char *result = text[(slot++) & 3];
    if (!CampaignString(key, result, 512)) Q_strncpyz(result, fallback, 512);
    return result;
}
static void CampaignResolveText(const char *key, char *text, int size)
{
    if (!CampaignString(key, text, size)) Q_strncpyz(text, key, size);
}

/* Font-measured wrapping, preserving language characters and explicit newlines.
 * Every iteration consumes a token or ends a bounded line, even for malformed input. */
static int CampaignWrap(const char *text, char lines[][CAMPAIGN_LINE_BYTES], int limit, float width)
{
    int count = 0;
    char color[16] = "";
    while (*text && count < limit) {
        char *line = lines[count];
        const char *wordBreak = NULL;
        int used = 0, breakUsed = 0;
        char breakColor[16] = "";
        while (*text == ' ' || *text == '\r') ++text;
        Q_strncpyz(line, color, CAMPAIGN_LINE_BYTES);
        used = strlen(line);
        while (*text && *text != '\n') {
            int advance = Q_ColorStringLength(text);
            qboolean isColor = advance > 0;
            if (!advance) {
                trap_AnyLanguage_ReadCharFromString(text, &advance, NULL);
                if (advance < 1 || advance > 4 || advance > (int)strlen(text)) advance = 1;
            }
            if (used + advance >= CAMPAIGN_LINE_BYTES) break;
            memcpy(line + used, text, advance);
            line[used + advance] = 0;
            if (!isColor && CG_Text_Width(line, CAMPAIGN_TEXT_SCALE, FONT_SMALL) > width && used > (int)strlen(color)) {
                line[used] = 0;
                if (wordBreak) {
                    text = wordBreak;
                    used = breakUsed;
                    Q_strncpyz(color, breakColor, sizeof(color));
                }
                break;
            }
            if (isColor) {
                int n = advance < (int)sizeof(color) - 1 ? advance : sizeof(color) - 1;
                memcpy(color, text, n); color[n] = 0;
            }
            used += advance;
            text += advance;
            if (!isColor && (text[-1] == ' ' || !trap_Language_UsesSpaces())) {
                wordBreak = text;
                breakUsed = used;
                Q_strncpyz(breakColor, color, sizeof(breakColor));
            }
        }
        line[used] = 0;
        ++count;
        if (*text == '\n') ++text;
    }
    return count;
}
static void CampaignSetText(campaignText_t *target, const char *text, int duration)
{
    target->count = CampaignWrap(text, target->lines, CAMPAIGN_TEXT_LINES, CAMPAIGN_TEXT_WIDTH);
    target->start = cg.time;
    target->duration = duration > 0 ? duration : 5000;
}
static void CampaignDrawLine(const char *text, float y, vec4_t color, qboolean centered)
{
    float x = centered ? (SCREEN_WIDTH - CG_Text_Width(text, CAMPAIGN_TEXT_SCALE, FONT_SMALL)) * 0.5f : 40;
    CG_Text_Paint(x, y, CAMPAIGN_TEXT_SCALE, color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED, FONT_SMALL);
}
static void CampaignDrawPagedText(campaignText_t *text, float centerY)
{
    int i, page = 0, total = 0, elapsed, before = 0, pages;
    if (!text->count) return;
    elapsed = cg.time - text->start;
    if (elapsed < 0) elapsed = 0;
    if (elapsed >= text->duration) { text->count = 0; return; }
    pages = (text->count + 1) / 2;
    for (i = 0; i < text->count; ++i) total += strlen(text->lines[i]) + 1;
    for (page = 0; page < pages - 1; ++page) {
        before += strlen(text->lines[page * 2]) + 1;
        if (page * 2 + 1 < text->count) before += strlen(text->lines[page * 2 + 1]) + 1;
        if ((double)elapsed * total < (double)before * text->duration) break;
    }
    for (i = page * 2; i < text->count && i < page * 2 + 2; ++i)
        CampaignDrawLine(text->lines[i], centerY + (i - page * 2) * CAMPAIGN_LINE_HEIGHT -
            ((page * 2 + 1 < text->count) ? CAMPAIGN_LINE_HEIGHT * 0.5f : 0), text->color, qtrue);
}

static void ObjectiveText(int id, char *text, int size)
{
    if (!CampaignString(va("OBJECTIVES_%s", campaignObjectives[id]), text, size))
        Q_strncpyz(text, campaignObjectives[id], size);
}
void CG_CampaignObjectives_f(void)
{
    char open[16];
    if (!CampaignMode() || in_camera || InCinematic) return;
    trap_Cvar_VariableStringBuffer("ui_campaignObjectivesOpen", open, sizeof(open));
    if (atoi(open)) {
        trap_OpenUIMenu(UIMENU_NONE);
    } else {
        trap_Cvar_Set("ui_campaignObjectivePage", "0");
        trap_OpenUIMenu(UIMENU_CAMPAIGN_OBJECTIVES);
    }
}
void CG_CampaignObjectivesNext_f(void)
{
    char pageText[16], pagesText[16];
    int page, pages;
    if (!CampaignMode() || in_camera || InCinematic) return;
    trap_Cvar_VariableStringBuffer("ui_campaignObjectivePage", pageText, sizeof(pageText));
    trap_Cvar_VariableStringBuffer("ui_campaignObjectivePages", pagesText, sizeof(pagesText));
    page = atoi(pageText); pages = atoi(pagesText);
    // This command and the mouse buttons share the native menu's page state.
    if (page < 0 || pages < 1 || page >= pages - 1) page = 0;
    else ++page;
    trap_Cvar_Set("ui_campaignObjectivePage", va("%d", page));
    trap_OpenUIMenu(UIMENU_CAMPAIGN_OBJECTIVES);
}
static void CampaignObjectiveNotice(void)
{
    int id, status;
    char text[4096], message[4608];
    const char *heading;
    if (trap_Argc() != 3 || !CampaignInteger(1, 0, CAMPAIGN_OBJECTIVE_COUNT - 1, &id) ||
        !CampaignInteger(2, 0, 2, &status)) return;
    ObjectiveText(id, text, sizeof(text));
    heading = status == 0 ? CampaignLabel("SP_INGAME_NEW_OBJECTIVE_INFO", "New mission objective") :
        status == 1 ? CampaignLabel("MENUS_OBJECTIVE_COMPLETED", "Objective complete") :
        CampaignLabel("OBP_MENUS_OBJECTIVE_FAILED", "Objective failed");
    Com_sprintf(message, sizeof(message), "%s\n%s", heading, text);
    CG_CenterPrint(message, 128, BIGCHAR_WIDTH);
    CG_Printf("%s: %s\n", heading, text);
}
static void CampaignCinematicState(void)
{
    // The engine owns Escape before cgame sees usercmds. Publish only the
    // current presentation state so Escape/Space can request a skip without
    // opening the pause menu. Reset and shutdown always clear this state.
    trap_Cvar_Set("cg_campaignCinematic", !CampaignMode() ? "0" :
        InCinematic ? "2" : in_camera ? "1" : "0");
}
static void CampaignVideoStop(const char *reply)
{
    int token = videoToken, handle = CinematicNum;
    InCinematic = qfalse;
    CinematicNum = -1;
    videoToken = 0;
    CampaignCinematicState();
    if (handle >= 0) trap_CIN_StopCinematic(handle);
    if (reply && token > 0) trap_SendClientCommand(va("%s %d", reply, token));
}
static qboolean CampaignVideoPath(const char *name, char *path, int size)
{
    const char *p, *extension;
    if (!name || !*name || strlen(name) >= MAX_QPATH - 11 || strstr(name, "..") || *name == '/') return qfalse;
    for (p = name; *p; ++p)
        if (!( (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
            (*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '/' || *p == '.')) return qfalse;
    extension = strrchr(name, '.');
    // Bink requires a Bink decoder. Never silently play a differently named ROQ.
    if (extension && Q_stricmp(extension, ".roq")) return qfalse;
    if (!Q_stricmpn(name, "video/", 6)) name += 6;
    Com_sprintf(path, size, "video/%s", name);
    COM_DefaultExtension(path, size, ".roq");
    return qtrue;
}
static void CampaignVideoStart(int token, const char *name)
{
    char path[MAX_QPATH];
    if (token <= 0 || token == videoToken || token == videoLastToken) return;
    CampaignVideoStop("spVideoFailed");
    videoLastToken = videoToken = token;
    videoSkipArmed = qfalse;
    videoStart = trap_Milliseconds();
    if (!CampaignVideoPath(name, path, sizeof(path))) {
        CG_Printf("Campaign video path or format is unsupported: %s\n", name);
        CampaignVideoStop("spVideoFailed");
        return;
    }
    // Restore normal simulation speed and use the independent full-screen
    // campaign movie clock, even if another scene was being fast-forwarded.
    trap_Cvar_Set("timescale", "1");
    CinematicNum = trap_CIN_PlayCinematic(path, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, CIN_obpRealtime);
    if (CinematicNum < 0) {
        CG_Printf("Campaign video unavailable: %s\n", path);
        CampaignVideoStop("spVideoFailed");
        return;
    }
    InCinematic = qtrue;
    CampaignCinematicState();
    caption.count = scrollText.count = 0;
    trap_SendClientCommand(va("spVideoStarted %d", token));
}
void CG_CampaignSkip_f(void)
{
    if (!CampaignMode() || trap_Key_GetCatcher()) return;
    if (InCinematic) {
        // Explicit Escape/Space is a deliberate skip, unlike a held attack
        // button carried over from gameplay when the movie starts.
        CampaignVideoStop("spVideoSkip");
    } else if (in_camera) {
        trap_SendClientCommand("spCinematicSkip");
    }
}
qboolean CG_CampaignVideoFrame(void)
{
    usercmd_t cmd;
    e_status status;
    qboolean pressed;
    if (!InCinematic) return qfalse;
    trap_GetUserCmd(trap_GetCurrentCmdNumber(), &cmd);
    pressed = (cmd.buttons & (BUTTON_USE | BUTTON_ATTACK)) != 0;
    if (!pressed) videoSkipArmed = qtrue;
    if (videoSkipArmed && pressed && !trap_Key_GetCatcher() && trap_Milliseconds() - videoStart >= 250) {
        CampaignVideoStop("spVideoSkip");
        return qfalse;
    }
    if (trap_Milliseconds() - videoStart > 20 * 60 * 1000) {
        CampaignVideoStop("spVideoFailed");
        return qfalse;
    }
    status = trap_CIN_RunCinematic(CinematicNum);
    if (status == FMV_EOF || status == FMV_IDLE || status == FMV_ID_IDLE) {
        CampaignVideoStop("spVideoDone");
        return qfalse;
    }
    if (status != FMV_PLAY && status != FMV_LOOPED && status != FMV_ID_BLT && status != FMV_ID_WAIT) {
        CampaignVideoStop("spVideoFailed");
        return qfalse;
    }
    trap_CIN_SetExtents(CinematicNum, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    trap_CIN_DrawCinematic(CinematicNum);
    return qtrue;
}

static void CampaignCaption(void)
{
    int entnum, duration, flags, mode;
    char key[MAX_QPATH], text[8192], map[MAX_QPATH], setting[16];
    if (trap_Argc() != 5 || !CampaignInteger(1, 0, ENTITYNUM_WORLD, &entnum) ||
        !CampaignInteger(2, 1, 20 * 60 * 1000, &duration) || !CampaignInteger(3, 0, 3, &flags)) return;
    trap_Cvar_VariableStringBuffer("g_subtitles", setting, sizeof(setting));
    mode = atoi(setting);
    if (!(flags & 2) && (mode == 0 || (mode == 2 && !in_camera))) return;
    if (!in_camera && !(flags & 1) && entnum < ENTITYNUM_WORLD && cg.snap) {
        centity_t *speaker = &cg_entities[entnum];
        if (!speaker->currentValid || DistanceSquared(speaker->lerpOrigin, cg.snap->ps.origin) > 1200 * 1200) return;
    }
    trap_Argv(4, key, sizeof(key));
    Q_strncpyz(map, Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "mapname"), sizeof(map));
    BG_CampaignSubtitleText(map, key, text, sizeof(text), trap_SP_GetStringTextString);
    if (!*text) return; // A missing speech translation must not display a sound filename.
    scrollText.count = 0;
    CampaignSetText(&caption, text, duration);
}
static campaignText_t *CampaignTextChannel(const char *channel)
{
    if (!Q_stricmp(channel, "caption")) return &caption;
    if (!Q_stricmp(channel, "center")) return &centerText;
    if (!Q_stricmp(channel, "scroll")) return &scrollText;
    return NULL;
}

static void CampaignClearMissionChoices(void)
{
    trap_Cvar_Set("ui_campaignChoicesKnown", "0");
    trap_Cvar_Set("ui_campaignChoiceTime", "");
    trap_Cvar_Set("ui_campaignCheckpointAllowed", "0");
    trap_Cvar_Set("ui_campaignRestartAllowed", "0");
    trap_Cvar_Set("ui_campaignNextAllowed", "0");
    trap_Cvar_Set("ui_campaignRetryPending", "0");
    trap_Cvar_Set("ui_campaignChoiceStatus", "");
}

static void CampaignMissionChoices(void)
{
    int state, time, checkpoint, restart, next, pending;
    char status[32];
    const char *text;
    if (cg.demoPlayback || trap_Argc() != 8 ||
        !CampaignInteger(1, 0, 2, &state) || !CampaignInteger(2, 0, 2147483647, &time) ||
        !CampaignInteger(3, 0, 1, &checkpoint) || !CampaignInteger(4, 0, 1, &restart) ||
        !CampaignInteger(5, 0, 1, &next) || !CampaignInteger(6, 0, 1, &pending) ||
        state != missionState || time != missionTime ||
        (state != 1 && checkpoint) || (state != 2 && next) ||
        (cgs.gametype != GT_SINGLEPLAYER && checkpoint) ||
        (!state && (checkpoint || restart || next || pending))) return;
    trap_Argv(7, status, sizeof(status));
    if (!strcmp(status, "inactive") || !strcmp(status, "ready")) text = "";
    else if (!strcmp(status, "not_owner"))
        text = CampaignLabel("OBP_MENUS_MISSION_NOT_OWNER", "Waiting for the campaign leader to choose.");
    else if (!strcmp(status, "waiting"))
        text = CampaignLabel("OBP_MENUS_MISSION_WAITING", "Please wait for the mission result.");
    else if (!strcmp(status, "pending"))
        text = CampaignLabel("OBP_MENUS_MISSION_PENDING", "Starting the mission...");
    else if (!strcmp(status, "no_next"))
        text = CampaignLabel("OBP_MENUS_MISSION_NO_NEXT", "There is no next mission. You can restart this mission.");
    else if (!strcmp(status, "missing_next"))
        text = CampaignLabel("OBP_MENUS_MISSION_MISSING_NEXT", "The next mission is unavailable. You can restart this mission.");
    else return;
    // Apply the server's result identity and permissions together. The UI never
    // chooses a map, elects an owner, or derives a result time from its clock.
    trap_Cvar_Set("ui_campaignChoiceTime", va("%d", time));
    trap_Cvar_Set("ui_campaignCheckpointAllowed", checkpoint ? "1" : "0");
    trap_Cvar_Set("ui_campaignRestartAllowed", restart ? "1" : "0");
    trap_Cvar_Set("ui_campaignNextAllowed", next ? "1" : "0");
    trap_Cvar_Set("ui_campaignRetryPending", pending ? "1" : "0");
    trap_Cvar_Set("ui_campaignChoiceStatus", text);
    trap_Cvar_Set("ui_campaignChoicesKnown", "1");
}

static void CampaignSetMission(int state, int time, const char *key)
{
    if (state != missionState || time != missionTime || strcmp(key, missionKey)) {
        if (failureMenuOpened || completionMenuOpened) trap_OpenUIMenu(UIMENU_NONE);
        failureMenuOpened = completionMenuOpened = qfalse;
        trap_Cvar_Set("ui_campaignMissionFailed", state == 1 ? "1" : "0");
        trap_Cvar_Set("ui_campaignRetryPending", "0");
        trap_Cvar_Set("ui_campaignFailureReason", "");
        trap_Cvar_Set("ui_campaignMissionComplete", state == 2 && cgs.gametype == GT_SINGLEPLAYER ? "1" : "0");
        CampaignClearMissionChoices();
        missionState = state;
        missionTime = time;
        Q_strncpyz(missionKey, key, sizeof(missionKey));
        if (state) {
            char open[16];
            trap_Cvar_VariableStringBuffer("ui_campaignObjectivesOpen", open, sizeof(open));
            if (atoi(open)) trap_OpenUIMenu(UIMENU_NONE);
            trap_Cvar_VariableStringBuffer("ui_campaignSelectionActive", open, sizeof(open));
            if (InBriefing && atoi(open)) {
                /* A result replaces the old campaign picker, including one
                 * restored from an earlier save. Its UI catcher must not
                 * obstruct SP choices or Cooperative intermission. */
                trap_OpenUIMenu(UIMENU_NONE);
                InBriefing = qfalse;
                trap_Cvar_Set("ui_campaignSelectionActive", "0");
                trap_Cvar_Set("ui_campaignContinue", "0");
                trap_Cvar_Set("ui_campaignContinueMap", "");
            }
            CGCam_Disable();
            CampaignVideoStop("spVideoFailed");
            caption.count = scrollText.count = centerText.count = 0;
        }
    }
}

qboolean CG_CampaignCheckpointProfilePending(void)
{
    return cgs.gametype == GT_SINGLEPLAYER && !cg.demoPlayback && checkpointProfilePending;
}

static void CampaignClearCheckpointProfile(void)
{
    qboolean closeMenu = checkpointProfilePending;
    checkpointProfilePending = qfalse;
    trap_Cvar_Set("ui_campaignCheckpointProfile", "0");
    trap_Cvar_Set("ui_campaignCheckpointReset", "0");
    if (closeMenu) trap_OpenUIMenu(UIMENU_NONE);
}

static qboolean CampaignCheckpointHiltValid(const char *name)
{
    const unsigned char *p = (const unsigned char *)name;
    if (!name || !*name || strlen(name) >= MAX_QPATH) return qfalse;
    for (; *p; ++p)
        if (*p <= 32 || *p >= 127 || *p == '"' || *p == '\\' || *p == ';') return qfalse;
    return qtrue;
}

static qboolean CampaignCheckpointLoadoutValid(const char *profile)
{
    const char *p = profile;
    char *end;
    long rank, side;
    int count = 0;
    if (!p || *p < '0' || *p > '9' || strlen(p) >= MAX_FORCE_PROFILE_STRING) return qfalse;
    errno = 0;
    rank = strtol(p, &end, 10);
    if (errno == ERANGE || rank < 0 || rank > 2147483647L || *end != '-') return qfalse;
    p = end + 1;
    if (*p < '0' || *p > '9') return qfalse;
    errno = 0;
    side = strtol(p, &end, 10);
    if (errno == ERANGE || (side != FORCE_LIGHTSIDE && side != FORCE_DARKSIDE) || *end != '-') return qfalse;
    for (p = end + 1; *p; ++p) {
        if (*p < '0' || *p > '3') return qfalse;
        ++count;
    }
    return count >= NUM_FORCE_POWERS && count <= NUM_TOTAL_SKILLS;
}

static void CampaignCheckpointProfileCommand(void)
{
    int pending, points, generation;
    char profile[MAX_FORCE_PROFILE_STRING + 1], saber1[MAX_QPATH + 1], saber2[MAX_QPATH + 1];
    if (cgs.gametype != GT_SINGLEPLAYER || cg.demoPlayback || trap_Argc() < 4 ||
        !CampaignInteger(1, 0, 1, &pending) || !CampaignInteger(2, 0, 2147483647, &points) ||
        !CampaignInteger(3, 1, 2147483647, &generation)) return;

    if (!pending) {
        if (trap_Argc() != 4) return;
        if (generation == checkpointProfileGeneration) CampaignClearCheckpointProfile();
        return;
    }
    /* spSync can repeat this notification after the player has begun editing.
     * A completed or older generation must never reopen/reset the profile. */
    if (generation <= checkpointProfileGeneration || trap_Argc() != 7) return;
    trap_Argv(4, profile, sizeof(profile));
    trap_Argv(5, saber1, sizeof(saber1));
    trap_Argv(6, saber2, sizeof(saber2));
    if (!CampaignCheckpointLoadoutValid(profile) || !CampaignCheckpointHiltValid(saber1) ||
        !CampaignCheckpointHiltValid(saber2)) return;
    checkpointProfileGeneration = generation;
    // Restore authoritative saved choices after VM initialization, before the
    // UI consumes its one-time editor reset. Older Sync replies cannot undo edits.
    trap_Cvar_Set("forcepowers", profile);
    trap_Cvar_Set("saber1", saber1);
    trap_Cvar_Set("saber2", saber2);
    CampaignSetMission(0, 0, "");
    trap_Cvar_Set("ui_campaignMissionFailed", "0");
    trap_Cvar_Set("ui_campaignRetryPending", "0");
    trap_Cvar_Set("ui_campaignFailureReason", "");
    checkpointProfilePending = qtrue;
    trap_Cvar_Set("ui_rankChange", va("%d", points));
    trap_Cvar_Set("ui_campaignCheckpointReset", "1");
    trap_Cvar_Set("ui_campaignCheckpointProfile", "1");
}

void CG_CampaignConfigChanged(void)
{
    const char *data = CG_ConfigString(CS_CAMPAIGN_STATUS);
    char *end;
    const char *token;
    long state, time;
    char key[MAX_STRING_CHARS];
    if (!CampaignMode()) return;
    if (!*data) { CampaignSetMission(0, 0, ""); return; }
    token = COM_Parse(&data);
    if (!*token) return;
    state = strtol(token, &end, 10);
    if (*end || state < 0 || state > 2) return;
    token = COM_Parse(&data);
    if (!*token) return;
    time = strtol(token, &end, 10);
    if (*end || time < 0 || time > 2147483647) return;
    Q_strncpyz(key, COM_Parse(&data), sizeof(key));
    if (*COM_Parse(&data)) return;
    CampaignSetMission((int)state, (int)time, key);
}

qboolean CG_CampaignServerCommand(const char *command)
{
    int value, time;
    char key[MAX_STRING_CHARS];
    if (!CampaignMode()) return qfalse;
    if (!strcmp(command, "spcheckpointprofile")) { CampaignCheckpointProfileCommand(); return qtrue; }
    if (!strcmp(command, "spActor")) { CampaignActorCommand(); return qtrue; }
    if (!strcmp(command, "spMissionSelect")) {
        if (trap_Argc() == 4 && CampaignInteger(1, 1, 3, &value) && CampaignInteger(2, 0, 31, &time)) {
            trap_Argv(3, key, sizeof(key));
            if (CampaignAssetPath(key, qfalse)) {
                trap_Cvar_Set("ui_campaignContinue", strcmp(key, "-") ? "1" : "0");
                trap_Cvar_Set("ui_campaignTier", va("%d", value));
                trap_Cvar_Set("ui_campaignCompleted", va("%d", time));
                trap_Cvar_Set("ui_campaignContinueMap", key);
                trap_Cvar_Set("ui_campaignSelectionActive", "1");
                trap_Cvar_Set("ui_menubrief", "ingameMissionSelect");
                InBriefing = qtrue;
                trap_OpenUIMenu(UIMENU_BRIEFING);
            }
        }
        return qtrue;
    }
    if (!strcmp(command, "spView")) {
        int generation, panel = 0;
        if (trap_Argc() == 2 && CampaignInteger(1, -1, -1, &value)) {
            remoteViewEntity = -1;
            remoteViewPanel = qfalse;
        }
        else if ((trap_Argc() == 4 || (trap_Argc() == 5 && CampaignInteger(4, 1, 1, &panel))) &&
            CampaignInteger(1, MAX_CLIENTS, ENTITYNUM_WORLD - 1, &value) &&
            CampaignInteger(2, -128, 256, &time) && CampaignInteger(3, 1, 2147483647, &generation)) {
            remoteViewEntity = value;
            remoteViewHeight = time;
            remoteViewGeneration = generation;
            remoteViewPanel = panel != 0;
        }
        return qtrue;
    }
    if (!strcmp(command, "spCam")) { CG_CameraCommand(); CampaignCinematicState(); return qtrue; }
    if (!strcmp(command, "spObjective")) { CampaignObjectiveNotice(); return qtrue; }
    if (!strcmp(command, "spVideo")) {
        if (trap_Argc() == 3 && CampaignInteger(1, 1, 2147483647, &value)) {
            trap_Argv(2, key, sizeof(key)); CampaignVideoStart(value, key);
        }
        return qtrue;
    }
    if (!strcmp(command, "spVideoStop")) {
        if (trap_Argc() == 2 && CampaignInteger(1, 1, 2147483647, &value) && value == videoToken)
            CampaignVideoStop(NULL);
        return qtrue;
    }
    if (!strcmp(command, "spMissionChoices")) { CampaignMissionChoices(); return qtrue; }
    if (!strcmp(command, "spMission")) {
        if (trap_Argc() == 4 && CampaignInteger(1, 0, 2, &value) && CampaignInteger(2, 0, 2147483647, &time)) {
            trap_Argv(3, key, sizeof(key)); CampaignSetMission(value, time, key);
        }
        return qtrue;
    }
    if (!strcmp(command, "spCaption")) { CampaignCaption(); return qtrue; }
    if (!strcmp(command, "spCaptionStop")) { caption.count = scrollText.count = 0; return qtrue; }
    if (!strcmp(command, "spHud") || !strcmp(command, "spInterface")) {
        if (trap_Argc() == 2 && CampaignInteger(1, 0, 1, &value)) {
            if (!strcmp(command, "spHud")) hudVisible = value != 0;
            else interfaceVisible = value != 0;
        }
        return qtrue;
    }
    if (!strcmp(command, "spText")) {
        campaignText_t *target;
        char channel[16], text[8192];
        trap_Argv(1, channel, sizeof(channel)); target = CampaignTextChannel(channel);
        if (!target || (trap_Argc() != 3 && trap_Argc() != 4)) return qtrue;
        value = 5000;
        if (trap_Argc() == 4 && !CampaignInteger(3, 1, 20 * 60 * 1000, &value)) return qtrue;
        trap_Argv(2, key, sizeof(key)); CampaignResolveText(key, text, sizeof(text));
        CampaignSetText(target, text, value);
        return qtrue;
    }
    if (!strcmp(command, "spTextColor")) {
        campaignText_t *target;
        char channel[16], number[64], *end;
        vec4_t color;
        int i;
        if (trap_Argc() != 6) return qtrue;
        trap_Argv(1, channel, sizeof(channel)); target = CampaignTextChannel(channel);
        if (!target) return qtrue;
        for (i = 0; i < 4; ++i) {
            double component;
            trap_Argv(i + 2, number, sizeof(number)); component = strtod(number, &end);
            if (!*number || *end || !(component >= 0 && component <= 1)) return qtrue;
            color[i] = component;
        }
        Vector4Copy(color, target->color);
        return qtrue;
    }
    return qfalse;
}

qboolean CG_CampaignHideHUD(void)
{
    /* Cooperative completion uses the multiplayer intermission/scoreboard.
     * A cinematic's old HUD flags must not hide that automatic transition. */
    if (cgs.gametype == GT_COOPERATIVE && missionState == 2) return qfalse;
    return CampaignMode() && (missionState || !hudVisible || !interfaceVisible);
}

void CG_CampaignUpdateMissionMenu(void)
{
    char reason[4096];
    if (!CampaignMode() || !missionState || cg.demoPlayback || cg.time < missionTime ||
        trap_Key_GetCatcher()) return;
    if (missionState == 2) {
        if (cgs.gametype != GT_SINGLEPLAYER) return;
        if (completionMenuOpened) return;
        trap_Cvar_Set("ui_campaignMissionComplete", "1");
        completionMenuOpened = qtrue;
        trap_OpenUIMenu(UIMENU_CAMPAIGN_COMPLETE);
        return;
    }
    if (failureMenuOpened) return;
    if (!CampaignString(missionKey, reason, sizeof(reason)) &&
        !CampaignString(va("SP_INGAME_%s", missionKey), reason, sizeof(reason)))
        Q_strncpyz(reason, missionKey, sizeof(reason));
    trap_Cvar_Set("ui_campaignMissionFailed", "1");
    trap_Cvar_Set("ui_campaignFailureReason", reason);
    trap_Cvar_Set("ui_spSaveStatus", "");
    failureMenuOpened = qtrue;
    trap_OpenUIMenu(UIMENU_CAMPAIGN_FAILED);
}

void CG_CampaignDraw(void)
{
    int i;
    if (!CampaignMode()) return;
    if (cgs.gametype == GT_COOPERATIVE && missionState == 2) return;
    if (missionState) {
        vec4_t background = {0, 0, 0, 0.72f};
        char reason[4096], lines[16][CAMPAIGN_LINE_BYTES];
        int count;
        // Native result menus own their title and explicit choices.
        // Gameplay buttons never select a result action.
        if ((missionState == 1 && failureMenuOpened) ||
            (missionState == 2 && completionMenuOpened)) return;
        CG_FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, background);
        CampaignDrawLine(missionState == 1 ? CampaignLabel("SP_INGAME_MISSIONFAILED", "Mission failed") :
            CampaignLabel("OBP_MENUS_MISSION_COMPLETE", "Mission complete"), 160, colorWhite, qtrue);
        if (!CampaignString(missionKey, reason, sizeof(reason)) &&
            !CampaignString(va("SP_INGAME_%s", missionKey), reason, sizeof(reason)))
            Q_strncpyz(reason, missionKey, sizeof(reason));
        count = CampaignWrap(reason, lines, 16, CAMPAIGN_TEXT_WIDTH);
        for (i = 0; i < count && i < 8; ++i) CampaignDrawLine(lines[i], 200 + i * CAMPAIGN_LINE_HEIGHT, colorWhite, qtrue);
        return;
    }
    if (!interfaceVisible) return;
    if (hudVisible && CG_CampaignPanelView()) {
        const entityState_t *panel = &cg_entities[remoteViewEntity].currentState;
        if (panel->maxhealth > 0) {
            float fraction = Com_Clamp(0, 1, (float)panel->health / panel->maxhealth);
            vec4_t color = {0.6f, 0.12f, 0.08f, 0.9f};
            CG_FillRect(SCREEN_WIDTH - 28, 200, 12, 100, colorBlack);
            CG_FillRect(SCREEN_WIDTH - 27, 201 + 98 * (1 - fraction), 10, 98 * fraction, color);
            CG_DrawRect(SCREEN_WIDTH - 28, 200, 12, 100, 1, colorWhite);
        }
    }
    if (scrollText.count) {
        float y = SCREEN_HEIGHT - (cg.time - scrollText.start) * 0.035f;
        if (y + scrollText.count * CAMPAIGN_LINE_HEIGHT < 0) scrollText.count = 0;
        for (i = 0; i < scrollText.count; ++i) {
            float lineY = y + i * CAMPAIGN_LINE_HEIGHT;
            if (lineY > 0 && lineY < SCREEN_HEIGHT - CAMPAIGN_LINE_HEIGHT)
                CampaignDrawLine(scrollText.lines[i], lineY, scrollText.color, qtrue);
        }
    }
    CampaignDrawPagedText(&caption, in_camera ? SCREEN_HEIGHT - BAR_RATIO * 0.5f - 5 : 394);
    CampaignDrawPagedText(&centerText, 190);
}
void CG_CampaignReset(qboolean requestSync)
{
    CampaignClearCheckpointProfile();
    checkpointProfileGeneration = 0;
    if (failureMenuOpened || completionMenuOpened) trap_OpenUIMenu(UIMENU_NONE);
    failureMenuOpened = completionMenuOpened = qfalse;
    trap_Cvar_Set("ui_campaignMissionFailed", "0");
    trap_Cvar_Set("ui_campaignMissionComplete", "0");
    trap_Cvar_Set("ui_campaignRetryPending", "0");
    trap_Cvar_Set("ui_campaignFailureReason", "");
    CampaignVideoStop(NULL);
    CG_CampaignResetActors();
    InBriefing = qfalse;
    trap_Cvar_Set("ui_campaignSelectionActive", "0");
    trap_Cvar_Set("ui_campaignContinue", "0");
    trap_Cvar_Set("ui_campaignContinueMap", "");
    trap_Cvar_Set("ui_campaignObjectivesOpen", "0");
    videoLastToken = 0;
    missionState = missionTime = 0;
    remoteViewEntity = -1;
    remoteViewPanel = qfalse;
    missionKey[0] = 0;
    CampaignClearMissionChoices();
    hudVisible = interfaceVisible = qtrue;
    memset(&caption, 0, sizeof(caption));
    memset(&scrollText, 0, sizeof(scrollText));
    memset(&centerText, 0, sizeof(centerText));
    Vector4Copy(colorWhite, caption.color);
    Vector4Copy(colorWhite, scrollText.color);
    Vector4Copy(colorWhite, centerText.color);
    CGCam_Init();
    CampaignCinematicState();
    if (requestSync && CampaignMode()) {
        CG_CampaignConfigChanged();
        trap_SendClientCommand("spSync");
    }
}
void CG_CampaignShutdown(void)
{
    CampaignClearCheckpointProfile();
    checkpointProfileGeneration = 0;
    if (failureMenuOpened || completionMenuOpened) trap_OpenUIMenu(UIMENU_NONE);
    failureMenuOpened = completionMenuOpened = qfalse;
    trap_Cvar_Set("ui_campaignMissionFailed", "0");
    trap_Cvar_Set("ui_campaignMissionComplete", "0");
    trap_Cvar_Set("ui_campaignRetryPending", "0");
    trap_Cvar_Set("ui_campaignFailureReason", "");
    if (CampaignMode() && (in_camera || InCinematic)) trap_Cvar_Set("timescale", "1");
    CampaignClearMissionChoices();
    CampaignVideoStop("spVideoFailed");
    CG_CampaignResetActors();
    InBriefing = qfalse;
    trap_Cvar_Set("ui_campaignSelectionActive", "0");
    trap_Cvar_Set("ui_campaignContinue", "0");
    trap_Cvar_Set("ui_campaignContinueMap", "");
    trap_Cvar_Set("ui_campaignObjectivesOpen", "0");
    CGCam_Init();
    CampaignCinematicState();
}

qboolean CG_CampaignRemoteView(void)
{
    return CampaignMode() && !CG_CampaignCheckpointProfilePending() &&
        !in_camera && remoteViewEntity >= 0 && remoteViewEntity < ENTITYNUM_WORLD &&
        cg_entities[remoteViewEntity].currentValid &&
        cg_entities[remoteViewEntity].currentState.number == remoteViewEntity &&
        (remoteViewPanel ? (cg_entities[remoteViewEntity].currentState.eType == ET_GENERAL &&
            cg_entities[remoteViewEntity].currentState.weapon == WP_TURRET) :
            cg_entities[remoteViewEntity].currentState.eType == ET_NPC) &&
        cg_entities[remoteViewEntity].currentState.userInt2 == remoteViewGeneration;
}
qboolean CG_CampaignPanelView(void)
{
    return remoteViewPanel && CG_CampaignRemoteView();
}
qboolean CG_CampaignIsViewEntity(centity_t *cent)
{
    return cent && CG_CampaignRemoteView() && cent->currentState.number == remoteViewEntity;
}
void CG_CampaignLerpEntity(centity_t *cent)
{
    // View construction precedes CG_AddPacketEntities. Evaluate the same snapshot
    // interpolation now rather than reading last frame's actor position.
    if (!cg.snap || !cent || !cent->currentValid) return;
    cg.frameInterpolation = 0;
    if (cg.nextSnap && cg.nextSnap->serverTime > cg.snap->serverTime)
        cg.frameInterpolation = (float)(cg.time - cg.snap->serverTime) /
            (cg.nextSnap->serverTime - cg.snap->serverTime);
    CG_CalcEntityLerpPositions(cent);
}
void CG_CampaignApplyView(void)
{
    centity_t *entity;
    if (!CG_CampaignRemoteView()) return;
    entity = &cg_entities[remoteViewEntity];
    CG_CampaignLerpEntity(entity);
    VectorCopy(entity->lerpOrigin, cg.refdef.vieworg);
    cg.refdef.vieworg[2] += remoteViewHeight;
    VectorCopy(entity->lerpAngles, cg.refdef.viewangles);
    AnglesToAxis(cg.refdef.viewangles, cg.refdef.viewaxis);
    cg.renderingThirdPerson = qfalse;
}
