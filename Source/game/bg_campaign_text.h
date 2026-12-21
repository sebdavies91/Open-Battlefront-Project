/* Shared speech lookup for the original JKA and JK2 campaign packages.
 * Package aliases follow OpenJK code[JK2]/cgame/cg_servercmds.cpp (GPL v2+).
 * Keep server fallback timing and client captions on the same resolved text. */
#ifndef BG_CAMPAIGN_TEXT_H
#define BG_CAMPAIGN_TEXT_H

typedef int (*campaignStringLookup_t)(const char *, char *, int);

static qboolean BG_CampaignReadText(const char *key, char *text, int size,
    campaignStringLookup_t lookup)
{
    text[0] = 0;
    if (!key || !*key || !lookup(key, text, size) || !*text ||
        (text[0] == '?' && text[1] == '?')) {
        text[0] = 0;
        return qfalse;
    }
    return qtrue;
}

static qboolean BG_CampaignSubtitleText(const char *mapName, const char *soundName,
    char *text, int size, campaignStringLookup_t lookup)
{
    char map[MAX_QPATH], sound[MAX_QPATH], key[2 * MAX_QPATH];
    const char *packages[3], *name, *slash;
    char *extension;
    int i;

    if (!text || size < 1 || !lookup) return qfalse;
    text[0] = 0;
    if (!soundName || !*soundName) return qfalse;
    /* Original scripts may put #PACKAGE_REFERENCE after the audio directory. */
    slash = (*soundName == '#' || *soundName == '@') ? NULL : strrchr(soundName, '/');
    name = slash ? slash + 1 : soundName;
    if (strlen(name) >= sizeof(sound)) return qfalse;
    Q_strncpyz(sound, name, sizeof(sound));
    extension = strrchr(sound, '.');
    if (extension && ((*sound != '#' && *sound != '@') ||
        !Q_stricmp(extension, ".wav") || !Q_stricmp(extension, ".mp3"))) *extension = 0;
    if (*sound == '#' || *sound == '@')
        return BG_CampaignReadText(sound + 1, text, size, lookup);

    if (!mapName) mapName = "";
    slash = strrchr(mapName, '/');
    name = slash ? slash + 1 : mapName;
    if (strlen(name) >= sizeof(map)) return qfalse;
    Q_strncpyz(map, name, sizeof(map));
    extension = strrchr(map, '.');
    if (extension) *extension = 0;
    packages[0] = map;
    packages[1] = packages[2] = NULL;

    if (!Q_stricmp(map, "yavin1b")) packages[1] = "YAVIN1";
    else if (!Q_stricmp(map, "kejim_base") || !Q_stricmp(map, "kejim_post"))
        packages[1] = "ARTUS_MINE";
    else if (!Q_stricmp(map, "doom_detention") || !Q_stricmp(map, "doom_shields"))
        packages[1] = "DOOM_COMM";
    else if (!Q_stricmp(map, "doom_comm")) packages[1] = "CAIRN_BAY";
    else if (!Q_stricmp(map, "ns_starpad")) {
        packages[1] = "ARTUS_TOPSIDE";
        packages[2] = "BESPIN_UNDERCITY";
    }
    else if (!Q_stricmp(map, "bespin_platform")) packages[1] = "BESPIN_UNDERCITY";
    else if (!Q_stricmp(map, "yavin_final") || !Q_stricmp(map, "yavin_swamp"))
        packages[1] = "YAVIN_CANYON";
    else if (!Q_stricmp(map, "yavin_trial")) packages[1] = "YAVIN_TEMPLE";
    else if (!Q_stricmp(map, "valley")) packages[1] = "ARTUS_TOPSIDE";

    for (i = 0; i < 3; ++i) {
        if (!packages[i] || !*packages[i]) continue;
        Com_sprintf(key, sizeof(key), "%s_%s", packages[i], sound);
        if (BG_CampaignReadText(key, text, size, lookup)) return qtrue;
    }
    Com_sprintf(key, sizeof(key), "zobp_coop_%s", sound);
    if (BG_CampaignReadText(key, text, size, lookup)) return qtrue;
    return BG_CampaignReadText(sound, text, size, lookup);
}

#endif
