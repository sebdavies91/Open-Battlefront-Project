/* Data-driven pregame army presets. Included by ui_main.c; no new VM exports. */
#define OBP_ARMY_MAX_PRESETS 512
#define OBP_ARMY_TEXT_SIZE 65536
#define OBP_ARMY_LABEL_SIZE 96

typedef struct {
    char label[OBP_ARMY_LABEL_SIZE];
    char file[MAX_QPATH];
} obpArmyPreset_t;

static obpArmyPreset_t obpArmyPresets[OBP_ARMY_MAX_PRESETS];
static int obpArmyCount;
static int obpArmyCursor; /* zero = None; otherwise one-based catalogue index */
static const char *obpArmyError; /* short UI diagnostic; full detail goes to console */
static char obpArmyText[OBP_ARMY_TEXT_SIZE];

/* Read through the virtual filesystem, so loose files and PK3 overrides work. */
static qboolean UI_ArmyRead(const char *path)
{
    fileHandle_t f = 0;
    int len = trap_FS_FOpenFile(path, &f, FS_READ);
    if (!f || len < 0 || len >= (int)sizeof(obpArmyText)) {
        if (f) trap_FS_FCloseFile(f);
        trap_Print(va("Army presets: cannot read %s (missing or too large)\n", path));
        return qfalse;
    }
    if (len) trap_FS_Read(obpArmyText, len, f);
    trap_FS_FCloseFile(f);
    obpArmyText[len] = '\0';
    return qtrue;
}

/* One logical record per line; accepts CRLF, LF, UTF-8 BOM, blank lines,
 * and // or # comments outside quoted fields. Names may contain spaces. */
static char *UI_ArmyNextLine(char **cursor)
{
    char *start, *p, *end;
    qboolean quoted;
    while (**cursor) {
        start = *cursor;
        p = start;
        while (*p && *p != '\n' && *p != '\r') ++p;
        if (*p) {
            *p++ = '\0';
            while (*p == '\n' || *p == '\r') ++p;
        }
        *cursor = p;
        if (strlen(start) >= 3 && (unsigned char)start[0] == 0xef && (unsigned char)start[1] == 0xbb &&
            (unsigned char)start[2] == 0xbf) start += 3;
        while (*start == ' ' || *start == '\t') ++start;
        quoted = qfalse;
        for (p = start; *p; ++p) {
            if (*p == '"') quoted = !quoted;
            if (!quoted && (*p == '#' || (p[0] == '/' && p[1] == '/'))) {
                *p = '\0';
                break;
            }
        }
        end = start + strlen(start);
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
        if (*start) return start;
    }
    return NULL;
}

/* Restrict references to .txt files directly in botfiles. */
static qboolean UI_ArmyValidFile(const char *file)
{
    const unsigned char *p = (const unsigned char *)file;
    size_t len = strlen(file);
    if (len <= 4 || len + sizeof("botfiles/") > MAX_QPATH ||
        Q_stricmp(file + len - 4, ".txt") ||
        !Q_stricmp(file, "armieslist.txt") || !Q_stricmp(file, "bots.txt") ||
        strstr(file, "..")) return qfalse;
    for (; *p; ++p) {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '.' || *p == ' '))
            return qfalse;
    }
    return qtrue;
}

/* Catalogue format: "Display name" "file.txt"; a single filename also works. */
static qboolean UI_ArmyCatalogueEntry(char *line, char *label, char *file)
{
    char *end, *second;
    if (*line == '"') {
        ++line;
        end = strchr(line, '"');
        if (!end) return qfalse;
        *end++ = '\0';
        while (*end == ' ' || *end == '\t') ++end;
        if (*end) {
            second = end;
            if (*second == '"') {
                ++second;
                end = strchr(second, '"');
                if (!end || end[1]) return qfalse;
                *end = '\0';
            }
            if (!*line || strlen(line) >= OBP_ARMY_LABEL_SIZE || !UI_ArmyValidFile(second))
                return qfalse;
            Q_strncpyz(label, line, OBP_ARMY_LABEL_SIZE);
            Q_strncpyz(file, second, MAX_QPATH);
            return qtrue;
        }
    }
    if (!UI_ArmyValidFile(line)) return qfalse;
    Q_strncpyz(file, line, MAX_QPATH);
    Q_strncpyz(label, line, OBP_ARMY_LABEL_SIZE);
    label[strlen(label) - 4] = '\0';
    for (end = label; *end; ++end) if (*end == '_') *end = ' ';
    return qtrue;
}

static void UI_LoadBotArmies(void)
{
    char *cursor, *line;
    char saved[MAX_QPATH];
    int i;
    obpArmyCount = 0;
    if (UI_ArmyRead("botfiles/armieslist.txt")) {
        cursor = obpArmyText;
        while ((line = UI_ArmyNextLine(&cursor)) != NULL) {
            obpArmyPreset_t entry;
            if (!UI_ArmyCatalogueEntry(line, entry.label, entry.file)) {
                trap_Print("Army presets: invalid catalogue entry (ignored)\n");
                continue;
            }
            for (i = 0; i < obpArmyCount; ++i)
                if (!Q_stricmp(obpArmyPresets[i].file, entry.file)) break;
            if (i < obpArmyCount) continue;
            if (obpArmyCount >= OBP_ARMY_MAX_PRESETS) {
                trap_Print("Army presets: catalogue limit reached\n");
                break;
            }
            obpArmyPresets[obpArmyCount++] = entry;
        }
    }
    /* Restore the selected label without overwriting manual slot edits. */
    obpArmyCursor = 0;
    obpArmyError = NULL;
    trap_Cvar_VariableStringBuffer("ui_armyPreset", saved, sizeof(saved));
    for (i = 0; i < obpArmyCount; ++i) {
        if (!Q_stricmp(saved, obpArmyPresets[i].file)) {
            obpArmyCursor = i + 1;
            break;
        }
    }
    if (!obpArmyCursor && saved[0]) trap_Cvar_Set("ui_armyPreset", "");
}

/* Use the exact name from bots.txt, including faction colour codes if present.
 * A colour-free name is accepted only when it resolves unambiguously. */
static int UI_ArmyBotIndex(const char *name)
{
    int i, match = -1;
    char cleanName[MAX_STRING_CHARS], cleanBot[MAX_STRING_CHARS];
    for (i = 0; i < UI_GetNumBots(); ++i)
        if (!Q_stricmp(name, UI_GetBotNameByNumber(i))) return i;
    Q_StripColorStrings(name, cleanName, sizeof(cleanName));
    for (i = 0; i < UI_GetNumBots(); ++i) {
        Q_StripColorStrings(UI_GetBotNameByNumber(i), cleanBot, sizeof(cleanBot));
        if (!Q_stricmp(cleanName, cleanBot)) {
            if (match >= 0) return -1;
            match = i;
        }
    }
    return match;
}

/* Each logical line is the actual numbered UI slot (1..128), not a team list.
 * Validate the complete file before committing either side. HUMAN is an
 * explicit vacancy and consumes a slot, so uneven armies retain their parity. */
static qboolean UI_ApplyBotArmy(int selection)
{
    int slots[2 * PLAYERS_PER_TEAM], count = 0, i, index;
    char path[MAX_QPATH], *cursor, *line;
    obpArmyError = NULL;
    if (selection < 0 || selection > obpArmyCount) return qfalse;
    for (i = 0; i < 2 * PLAYERS_PER_TEAM; ++i) slots[i] = 1;
    if (selection) {
        Com_sprintf(path, sizeof(path), "botfiles/%s", obpArmyPresets[selection - 1].file);
        if (!UI_ArmyRead(path)) {
            obpArmyError = "file missing/unreadable";
            return qfalse;
        }
        cursor = obpArmyText;
        while ((line = UI_ArmyNextLine(&cursor)) != NULL) {
            size_t len = strlen(line);
            if (line[0] == '"' && len >= 2 && line[len - 1] == '"') {
                line[len - 1] = '\0';
                ++line;
            }
            if (count >= 2 * PLAYERS_PER_TEAM) {
                obpArmyError = "too many slots";
                trap_Print(va("Army presets: %s exceeds %d slots; roster unchanged\n", path, 2 * PLAYERS_PER_TEAM));
                return qfalse;
            }
            if (!*line || strlen(line) >= MAX_STRING_CHARS || strchr(line, '"')) {
                obpArmyError = "bad entry";
                trap_Print(va("Army presets: %s, slot %d: malformed bot name; roster unchanged\n", path, count + 1));
                return qfalse;
            }
            if (!Q_stricmp(line, "HUMAN") || !Q_stricmp(line, "NONE")) {
                slots[count++] = 1;
                continue;
            }
            index = UI_ArmyBotIndex(line);
            if (index < 0) {
                obpArmyError = UI_GetNumBots() ? "unknown/ambiguous bot" : "no bots loaded";
                trap_Print(va("Army presets: %s, slot %d: bot '%s' not uniquely found among %d loaded bots; roster unchanged\n",
                    path, count + 1, line, UI_GetNumBots()));
                return qfalse;
            }
            slots[count++] = index + 2;
        }
        if (!count) {
            obpArmyError = "empty roster";
            trap_Print(va("Army presets: %s is empty; roster unchanged\n", path));
            return qfalse;
        }
    }
    for (i = 0; i < 2 * PLAYERS_PER_TEAM; ++i) {
        char cvar[32], value[16];
        Com_sprintf(cvar, sizeof(cvar), (i & 1) ? "ui_redteam%d" : "ui_blueteam%d", i / 2 + 1);
        Com_sprintf(value, sizeof(value), "%d", slots[i]);
        trap_Cvar_Set(cvar, value);
    }
    trap_Cvar_Set("ui_armyPreset", selection ? obpArmyPresets[selection - 1].file : "");
    if (selection) trap_Cvar_Set("ui_botList", "1");
    return qtrue;
}

static void UI_ResetBotArmies(void)
{
    obpArmyCursor = 0;
    obpArmyError = NULL;
    trap_Cvar_Set("ui_armyPreset", "");
}

static qboolean UI_BotArmySelected(void)
{
    char saved[MAX_QPATH];
    trap_Cvar_VariableStringBuffer("ui_armyPreset", saved, sizeof(saved));
    return saved[0] ? qtrue : qfalse;
}

static const char *UI_BotArmyLabel(void)
{
    return obpArmyCursor > 0 && obpArmyCursor <= obpArmyCount ? obpArmyPresets[obpArmyCursor - 1].label : "None";
}

static qboolean UI_BotArmyHandleKey(int key)
{
    int next;
    if (key != A_MOUSE1 && key != A_MOUSE2 && key != A_ENTER && key != A_KP_ENTER)
        return qfalse;
    if (!obpArmyCount) return qtrue;
    next = obpArmyCursor + (key == A_MOUSE2 ? -1 : 1);
    if (next < 0) next = obpArmyCount;
    if (next > obpArmyCount) next = 0;
    obpArmyCursor = next;
    UI_ApplyBotArmy(next);
    return qtrue;
}

static void UI_DrawBotArmy(rectDef_t *rect, float scale, vec4_t color, int style, int font)
{
    char text[OBP_ARMY_LABEL_SIZE + 64];
    int width, available;
    if (obpArmyError)
        Com_sprintf(text, sizeof(text), "%s (%s)", UI_BotArmyLabel(), obpArmyError);
    else
        Q_strncpyz(text, UI_BotArmyLabel(), sizeof(text));
    available = rect->w - Text_Width("Armies:", scale, font) - 12;
    width = Text_Width(text, scale, font);
    if (available > 0 && width > available) scale *= (float)available / width;
    Text_Paint(rect->x, rect->y, scale, color, text, 0, 0, style, font);
}
