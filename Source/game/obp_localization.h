/* OBP localization: explicit StringEd reference, with safe English fallback.
 * Do not pass runtime file names, commands, cvar keys or multiplayer netnames here. */
#ifndef OBP_LOCALIZATION_H
#define OBP_LOCALIZATION_H

static qboolean OBP_FormatCompatible(const char *a, const char *b)
{
    while (1) {
        while (*a && *a != '%') ++a;
        while (*b && *b != '%') ++b;
        if (!*a || !*b) return (!*a && !*b) ? qtrue : qfalse;
        ++a; ++b;
        /* Match flags, precision, length and conversion verbatim. */
        while (*a && *b && *a == *b &&
               !strchr("diuoxXfFeEgGaAcspn%", *a)) { ++a; ++b; }
        if (!*a || !*b || *a != *b || !strchr("diuoxXfFeEgGaAcsp%", *a)) return qfalse;
        ++a; ++b;
    }
}
static const char *OBP_LocalText(const char *key, const char *english)
{
    static char slots[8][2048];
    static unsigned int next;
    char *result = slots[(next++) & 7];
    result[0] = 0;
    trap_SP_GetStringTextString(key, result, sizeof(slots[0]));
    if (!result[0] || !strncmp(result, "??", 2) ||
        ((strchr(english, '%') || strchr(result, '%')) && !OBP_FormatCompatible(english, result))) return english;
    return result;
}
/* Server-side formatted messages keep the command and printf arguments intact.
 * Simple notifications are resolved independently on each receiving client. */
static const char *OBP_ServerFormat(const char *command, const char *key,
                                   const char *english, const char *original)
{
    static char buffer[2048];
    const char *localized = OBP_LocalText(key, english);
    if (!strcmp(localized, english) || strchr(localized, '"') ||
        strchr(localized, '\r') || strlen(localized) + strlen(command) + 4 >= sizeof(buffer))
        return original;
    Com_sprintf(buffer, sizeof(buffer), "%s \"%s\"", command, localized);
    return buffer;
}
static const char *OBP_LocalName(const char *kind, const char *english)
{
    unsigned int h = 2166136261u;
    char key[96];
    const unsigned char *p;
    if (!english || !*english) return english;
    if (*english == '@') return OBP_LocalText(english + 1, english);
    for (p = (const unsigned char *)english; *p; ++p) h = (h ^ *p) * 16777619u;
    Com_sprintf(key, sizeof(key), "OBP_NAMES_%s_%08X", kind, h);
    return OBP_LocalText(key, english);
}
#endif
