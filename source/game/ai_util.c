#include "g_local.h"
#include "q_shared.h"
#include "botlib.h"
#include "ai_main.h"

#ifdef BOT_ZMALLOC
#define MAX_BALLOC 8192

void *BAllocList[MAX_BALLOC];
#endif

#define BOT_PERSONALITY_BUF_SIZE      131072
#define BOT_PERSONALITY_READBUF_SIZE  2048

char gBotChatBuffer[MAX_CLIENTS][MAX_CHAT_BUFFER_SIZE];

void *B_TempAlloc(int size)
{
	return BG_TempAlloc(size);
}

void B_TempFree(int size)
{
	BG_TempFree(size);
}


void *B_Alloc(int size)
{
#ifdef BOT_ZMALLOC
	void *ptr = NULL;
	int i = 0;

#ifdef BOTMEMTRACK
	int free = 0;
	int used = 0;

	while (i < MAX_BALLOC)
	{
		if (!BAllocList[i])
		{
			free++;
		}
		else
		{
			used++;
		}

		i++;
	}

	G_Printf("Allocations used: %i\nFree allocation slots: %i\n", used, free);

	i = 0;
#endif

	ptr = trap_BotGetMemoryGame(size);

	while (i < MAX_BALLOC)
	{
		if (!BAllocList[i])
		{
			BAllocList[i] = ptr;
			break;
		}
		i++;
	}

	if (i == MAX_BALLOC)
	{
		//If this happens we'll have to rely on this chunk being freed manually with B_Free, which it hopefully will be
#ifdef DEBUG
		G_Printf("WARNING: MAXIMUM B_ALLOC ALLOCATIONS EXCEEDED\n");
#endif
	}

	return ptr;
#else

	return BG_Alloc(size);

#endif
}

void B_Free(void *ptr)
{
#ifdef BOT_ZMALLOC
	int i = 0;

#ifdef BOTMEMTRACK
	int free = 0;
	int used = 0;

	while (i < MAX_BALLOC)
	{
		if (!BAllocList[i])
		{
			free++;
		}
		else
		{
			used++;
		}

		i++;
	}

	G_Printf("Allocations used: %i\nFree allocation slots: %i\n", used, free);

	i = 0;
#endif

	while (i < MAX_BALLOC)
	{
		if (BAllocList[i] == ptr)
		{
			BAllocList[i] = NULL;
			break;
		}

		i++;
	}

	if (i == MAX_BALLOC)
	{
		//Likely because the limit was exceeded and we're now freeing the chunk manually as we hoped would happen
#ifdef DEBUG
		G_Printf("WARNING: Freeing allocation which is not in the allocation structure\n");
#endif
	}

	trap_BotFreeMemoryGame(ptr);
#endif
}

void B_InitAlloc(void)
{
#ifdef BOT_ZMALLOC
	memset(BAllocList, 0, sizeof(BAllocList));
#endif

	memset(gWPArray, 0, sizeof(gWPArray));
}

void B_CleanupAlloc(void)
{
#ifdef BOT_ZMALLOC
	int i = 0;

	while (i < MAX_BALLOC)
	{
		if (BAllocList[i])
		{
			trap_BotFreeMemoryGame(BAllocList[i]);
			BAllocList[i] = NULL;
		}

		i++;
	}
#endif
}

/* Personality files are text, not a fixed CRLF layout. Return raw token
 * spans so group contents (including chat lines) remain unchanged. */
static int BotPersonalityToken(const char **text, const char **start, size_t *length)
{
	const char *p = *text;
	for (;;) {
		while (*p && (unsigned char)*p <= ' ') p++;
		if (p[0] == '/' && p[1] == '/') {
			while (*p && *p != '\n') p++;
		} else if (p[0] == '/' && p[1] == '*') {
			p += 2;
			while (*p && !(p[0] == '*' && p[1] == '/')) p++;
			if (!*p) { *text = p; return -1; }
			p += 2;
		} else break;
	}
	*start = p;
	*length = 0;
	if (!*p) { *text = p; return 0; }
	if (*p == '{' || *p == '}') {
		const int kind = *p == '{' ? 2 : 3;
		*length = 1; *text = p + 1; return kind;
	}
	if (*p == '"') {
		*start = ++p;
		while (*p && *p != '"') {
			if (*p == '\\' && p[1]) p++;
			p++;
		}
		if (!*p) { *text = p; return -1; }
		*length = (size_t)(p - *start); *text = p + 1;
	} else {
		while (*p && (unsigned char)*p > ' ' && *p != '{' && *p != '}' &&
			!(p[0] == '/' && (p[1] == '/' || p[1] == '*'))) p++;
		*length = (size_t)(p - *start); *text = p;
	}
	return 1;
}

static int GetValueGroup(const char *buf, const char *group, char *outbuf, size_t outSize)
{
	const char *cursor = buf, *token, *begin;
	size_t length;
	int kind, depth = 0;
	if (!buf || !group || !outbuf || !outSize) return 0;
	outbuf[0] = '\0';
	while ((kind = BotPersonalityToken(&cursor, &token, &length)) > 0) {
		if (kind == 1 && !depth && length == strlen(group) &&
			!Q_stricmpn(token, group, (int)length)) {
			if (BotPersonalityToken(&cursor, &token, &length) != 2) return 0;
			begin = cursor;
			depth = 1;
			while ((kind = BotPersonalityToken(&cursor, &token, &length)) > 0) {
				if (kind == 2) depth++;
				else if (kind == 3 && !--depth) {
					length = (size_t)(token - begin);
					if (length >= outSize) return 0;
					memcpy(outbuf, begin, length); outbuf[length] = '\0';
					return 1;
				}
			}
			return 0;
		}
		if (kind == 2) depth++;
		else if (kind == 3) {
			if (!depth) return 0;
			depth--;
		}
	}
	return 0;
}

static int GetPairedValue(const char *buf, const char *key, char *outbuf, size_t outSize)
{
	const char *cursor = buf, *token;
	size_t length;
	int kind, depth;
	qboolean match;
	if (!buf || !key || !outbuf || !outSize) return 0;
	outbuf[0] = '\0';
	while ((kind = BotPersonalityToken(&cursor, &token, &length)) > 0) {
		if (kind != 1) return 0;
		match = length == strlen(key) && !Q_stricmpn(token, key, (int)length);
		kind = BotPersonalityToken(&cursor, &token, &length);
		if (kind == 2) {
			depth = 1;
			while (depth && (kind = BotPersonalityToken(&cursor, &token, &length)) > 0) {
				if (kind == 2) depth++;
				else if (kind == 3) depth--;
			}
			if (depth) return 0;
			continue;
		}
		if (kind != 1) return 0;
		if (match) {
			if (length >= outSize) return 0;
			memcpy(outbuf, token, length); outbuf[length] = '\0';
			return 1;
		}
	}
	return 0;
}


//[BotTweaks]
int G_CountHumanPlayers( int ignoreClientNum, int team );
//[/BotTweaks]
int BotDoChat(bot_state_t *bs, char *section, int always)
{
	char *chatgroup;
	int rVal;
	int inc_1;
	int inc_2;
	int inc_n;
	int lines;
	int checkedline;
	int getthisline;
	gentity_t *cobject;

	if (!bs->canChat)
	{
		return 0;
	}

	if (bs->doChat)
	{ //already have a chat scheduled
		return 0;
	}

	if (trap_Cvar_VariableIntegerValue("se_language"))
	{ //no chatting unless English.
		return 0;
	}

	if (Q_irand(1, 10) > bs->chatFrequency && !always)
	{
		return 0;
	}

	//[BotTweaks]
	//don't talk unless there are human players in the game.  
	//Otherwise, we're just clogging up the games.log with crap
	if(!G_CountHumanPlayers( -1, -1 ))
	{//no humans in the game.  don't chat.
		return 0;
	}
	//[/BotTweaks]

	bs->chatTeam = 0;

	chatgroup = (char *)B_TempAlloc(MAX_CHAT_BUFFER_SIZE);

	rVal = GetValueGroup(gBotChatBuffer[bs->client], section, chatgroup, MAX_CHAT_BUFFER_SIZE);

	if (!rVal) //the bot has no group defined for the specified chat event
	{
		B_TempFree(MAX_CHAT_BUFFER_SIZE); //chatgroup
		return 0;
	}

	inc_1 = 0;
	inc_2 = 0;
	while (chatgroup[inc_2] == '\r' || chatgroup[inc_2] == '\n') inc_2++;

	while (chatgroup[inc_2] && chatgroup[inc_2] != '\0')
	{
		if (chatgroup[inc_2] != 13 && chatgroup[inc_2] != 9)
		{
			chatgroup[inc_1] = chatgroup[inc_2];
			inc_1++;
		}
		inc_2++;
	}
	chatgroup[inc_1] = '\0';

	inc_1 = 0;

	lines = 0;

	while (chatgroup[inc_1] && chatgroup[inc_1] != '\0')
	{
		if (chatgroup[inc_1] == '\n')
		{
			lines++;
		}
		inc_1++;
	}

	if (!lines)
	{
		B_TempFree(MAX_CHAT_BUFFER_SIZE); //chatgroup
		return 0;
	}

	getthisline = Q_irand(0, (lines+1));

	if (getthisline < 1)
	{
		getthisline = 1;
	}
	if (getthisline > lines)
	{
		getthisline = lines;
	}

	checkedline = 1;

	inc_1 = 0;

	while (checkedline != getthisline)
	{
		if (chatgroup[inc_1] && chatgroup[inc_1] != '\0')
		{
			if (chatgroup[inc_1] == '\n')
			{
				inc_1++;
				checkedline++;
			}
		}

		if (checkedline == getthisline)
		{
			break;
		}

		inc_1++;
	}

	//we're at the starting position of the desired line here
	inc_2 = 0;

	while (chatgroup[inc_1] != '\n')
	{
		chatgroup[inc_2] = chatgroup[inc_1];
		inc_2++;
		inc_1++;
	}
	chatgroup[inc_2] = '\0';

	//trap_EA_Say(bs->client, chatgroup);
	inc_1 = 0;
	inc_2 = 0;

	if (strlen(chatgroup) > MAX_CHAT_LINE_SIZE)
	{
		B_TempFree(MAX_CHAT_BUFFER_SIZE); //chatgroup
		return 0;
	}

	while (chatgroup[inc_1])
	{
		if (chatgroup[inc_1] == '%' && chatgroup[inc_1+1] != '%')
		{
			inc_1++;

			if (chatgroup[inc_1] == 's' && bs->chatObject)
			{
				cobject = bs->chatObject;
			}
			else if (chatgroup[inc_1] == 'a' && bs->chatAltObject)
			{
				cobject = bs->chatAltObject;
			}
			else
			{
				cobject = NULL;
			}

			if (cobject && cobject->client)
			{
				inc_n = 0;

				while (cobject->client->pers.netname[inc_n])
				{
					bs->currentChat[inc_2] = cobject->client->pers.netname[inc_n];
					inc_2++;
					inc_n++;
				}
				inc_2--; //to make up for the auto-increment below
			}
		}
		else
		{
			bs->currentChat[inc_2] = chatgroup[inc_1];
		}
		inc_2++;
		inc_1++;
	}
	bs->currentChat[inc_2] = '\0';

	if (strcmp(section, "GeneralGreetings") == 0)
	{
		bs->doChat = 2;
	}
	else
	{
		bs->doChat = 1;
	}
	bs->chatTime_stored = (strlen(bs->currentChat)*45)+Q_irand(1300, 1500);
	bs->chatTime = level.time + bs->chatTime_stored;

	B_TempFree(MAX_CHAT_BUFFER_SIZE); //chatgroup

	return 1;
}

void ParseEmotionalAttachments(bot_state_t *bs, char *buf)
{
	int i = 0;
	int i_c = 0;
	char tbuf[16];

	while (buf[i] && buf[i] != '}')
	{
		if (bs->lovednum >= MAX_LOVED_ONES) return;
		while (buf[i] == ' ' || buf[i] == '{' || buf[i] == 9 || buf[i] == 13 || buf[i] == '\n')
		{
			i++;
		}

		if (buf[i] && buf[i] != '}')
		{
			i_c = 0;
			while (buf[i] && buf[i] != '{' && buf[i] != 9 && buf[i] != 13 && buf[i] != '\n')
			{
				if (i_c >= sizeof(bs->loved[0].name) - 1) return;
				bs->loved[bs->lovednum].name[i_c] = buf[i];
				i_c++;
				i++;
			}
			bs->loved[bs->lovednum].name[i_c] = '\0';

			while (buf[i] == ' ' || buf[i] == '{' || buf[i] == 9 || buf[i] == 13 || buf[i] == '\n')
			{
				i++;
			}

			i_c = 0;

			if (!buf[i]) return;
			while (buf[i] && buf[i] != '{' && buf[i] != 9 && buf[i] != 13 && buf[i] != '\n')
			{
				if (i_c >= sizeof(tbuf) - 1) return;
				tbuf[i_c] = buf[i];
				i_c++;
				i++;
			}
			tbuf[i_c] = '\0';

			bs->loved[bs->lovednum].level = atoi(tbuf);

			bs->lovednum++;
		}
		else
		{
			break;
		}

		if (bs->lovednum >= MAX_LOVED_ONES)
		{
			return;
		}

		if (buf[i]) i++;
	}
}

int ReadChatGroups(bot_state_t *bs, char *buf)
{
	char *cgroupbegin;
	int cgbplace;
	int i;

	cgroupbegin = strstr(buf, "BEGIN_CHAT_GROUPS");

	if (!cgroupbegin)
	{
		return 0;
	}

	if (strlen(cgroupbegin) >= MAX_CHAT_BUFFER_SIZE)
	{
		G_Printf(S_COLOR_RED "Error: Personality chat section exceeds max size\n");
		return 0;
	}

	cgbplace = cgroupbegin - buf+1;

	while (buf[cgbplace] && buf[cgbplace] != '\n')
	{
		cgbplace++;
	}
	if (!buf[cgbplace]) return 0;

	i = 0;

	while (buf[cgbplace] && buf[cgbplace] != '\0')
	{
		gBotChatBuffer[bs->client][i] = buf[cgbplace];
		i++;
		cgbplace++;
	}

	gBotChatBuffer[bs->client][i] = '\0';

	return 1;
}

void BotUtilizePersonality(bot_state_t *bs)
{
	fileHandle_t f;
	int len, rlen;
	int failed;
	int i;
	char *buf;
	char *readbuf, *group;
	char *forceRanks;
	char authoredRanks[NUM_TOTAL_SKILLS];
	int authoredCount = 0;
	qboolean authoredProfile = qfalse, migratedSpecial = qfalse;

	if (!bs || bs->client < 0 || bs->client >= MAX_CLIENTS) return;
	// A missing personality must leave the bot's own userinfo profile usable.
	bs->forceinfo[0] = '\0';
	buf = (char *)B_TempAlloc(BOT_PERSONALITY_BUF_SIZE);

	len = trap_FS_FOpenFile(bs->settings.personalityfile, &f, FS_READ);

	failed = 0;

if (!f)
{
    G_Printf(S_COLOR_RED "Error: Specified personality not found\n");
    B_TempFree(131072); // buf
    return;
}

if (len < 0 || len >= BOT_PERSONALITY_BUF_SIZE)
{
    G_Printf(S_COLOR_RED "Personality file exceeds maximum length\n");
    trap_FS_FCloseFile(f);//[TicketFix143]
    B_TempFree(131072); // buf
    return;
}

	trap_FS_Read(buf, len, f);

	rlen = len;

	while (len < 131072)
	{ //kill all characters after the file length, since sometimes FS_Read doesn't do that entirely (or so it seems)
		buf[len] = '\0';
		len++;
	}

	len = rlen;

	readbuf = (char *)B_TempAlloc(2048);
	group = (char *)B_TempAlloc(131072);

	if (!GetValueGroup(buf, "GeneralBotInfo", group, BOT_PERSONALITY_BUF_SIZE))
	{
		G_Printf(S_COLOR_RED "Personality file contains no GeneralBotInfo group\n");
		failed = 1; //set failed so we know to set everything to default values
	}

	if (!failed && GetPairedValue(group, "reflex", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->skills.reflex = atoi(readbuf);
	}
	else
	{
		bs->skills.reflex = 500; //default
	}

	if (!failed && GetPairedValue(group, "accuracy", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->skills.accuracy = atof(readbuf);
	}
	else
	{
		bs->skills.accuracy = 1; //default
	}

	if (!failed && GetPairedValue(group, "turnspeed", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->skills.turnspeed = atof(readbuf);
	}
	else
	{
		bs->skills.turnspeed = 0.01f; //default
	}

	if (!failed && GetPairedValue(group, "turnspeed_combat", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->skills.turnspeed_combat = atof(readbuf);
	}
	else
	{
		bs->skills.turnspeed_combat = 0.05f; //default
	}

	if (!failed && GetPairedValue(group, "maxturn", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->skills.maxturn = atof(readbuf);
	}
	else
	{
		bs->skills.maxturn = 360; //default
	}

	if (!failed && GetPairedValue(group, "perfectaim", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->skills.perfectaim = atoi(readbuf);
	}
	else
	{
		bs->skills.perfectaim = 1; //default
	}

	if (!failed && GetPairedValue(group, "chatability", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->canChat = atoi(readbuf);
	}
	else
	{
		bs->canChat = 1; //default
	}

	if (!failed && GetPairedValue(group, "chatfrequency", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->chatFrequency = atoi(readbuf);
	}
	else
	{
		bs->chatFrequency = 5; //default
	}

	if (!failed && GetPairedValue(group, "hatelevel", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->loved_death_thresh = atoi(readbuf);
	}
	else
	{
		bs->loved_death_thresh = 3; //default
	}

	if (!failed && GetPairedValue(group, "camper", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->isCamper = atoi(readbuf);
	}
	else
	{
		bs->isCamper = 0; //default
	}

	if (!failed && GetPairedValue(group, "saberspecialist", readbuf, BOT_PERSONALITY_READBUF_SIZE))
	{
		bs->saberSpecialist = atoi(readbuf);
	}
	else
	{
		bs->saberSpecialist = 0; //default
	}

	if (!failed && GetPairedValue(group, "forceinfo", readbuf, BOT_PERSONALITY_READBUF_SIZE) &&
		WP_ForceProfileStructurallyValid(readbuf))
	{
		Q_strncpyz(bs->forceinfo, readbuf, sizeof(bs->forceinfo));
		// The built-in placeholder also occurs in legacy personality files;
		// its short zero suffix means to keep the established weighted defaults.
		authoredProfile = strcmp(readbuf, DEFAULT_FORCEPOWERS) != 0;
	}
	else
	{
		char userinfo[MAX_INFO_STRING];
		const char *profile;
		trap_GetUserinfo(bs->client, userinfo, sizeof(userinfo));
		profile = Info_ValueForKey(userinfo, "forcepowers");
		if (Info_Validate(userinfo) && WP_ForceProfileStructurallyValid(profile))
		{
			Q_strncpyz(bs->forceinfo, profile, sizeof(bs->forceinfo));
			// G_AddBot supplies this exact default when its file has no profile.
			authoredProfile = strcmp(profile, DEFAULT_FORCEPOWERS) != 0;
		}
		else
		{
			Q_strncpyz(bs->forceinfo, DEFAULT_FORCEPOWERS, sizeof(bs->forceinfo));
		}
	}

	forceRanks = strchr(strchr(bs->forceinfo, '-') + 1, '-') + 1;
	if (authoredProfile)
	{
		authoredCount = (int)strcspn(forceRanks, "\r\n");
		// Original 18-power bot files keep their established derived defaults.
		if (authoredCount <= NUM_FORCE_POWERS) authoredCount = 0;
		migratedSpecial = authoredCount > NUM_FORCE_POWERS + SK_SPECIALCHARACTERA &&
			authoredCount <= NUM_FORCE_POWERS + SK_SPECIALCHARACTER &&
			forceRanks[NUM_FORCE_POWERS + SK_SPECIALCHARACTERA] != '0';
	}
	// Preserve legacy Mark 1/Droideka choices before appending the new slots.
	BG_UpgradeSpecialCharacterProfile(bs->forceinfo, sizeof(bs->forceinfo));
	forceRanks = strchr(strchr(bs->forceinfo, '-') + 1, '-') + 1;
	if (authoredCount) memcpy(authoredRanks, forceRanks, NUM_TOTAL_SKILLS);
	// Never leave a stale trailing digit, and support multi-digit profile ranks.
	forceRanks[NUM_TOTAL_SKILLS] = '\0';
	
	
	
	int skillLevel = FORCE_LEVEL_0;
	if (bs->settings.skill <= 1)
	{	
	skillLevel = FORCE_LEVEL_0;	
	}
	else if (bs->settings.skill <= 3)
	{	
	skillLevel = FORCE_LEVEL_1;	
	}
	else if (bs->settings.skill <= 4)
	{	
	skillLevel = FORCE_LEVEL_2;	
	}
	else if (bs->settings.skill >= 5)
	{	
	skillLevel = FORCE_LEVEL_3;	
	}	
	forceRanks[NUM_FORCE_POWERS+SK_HEALTH] = '0' + skillLevel;
	forceRanks[NUM_FORCE_POWERS+SK_SHIELDS] = '0' + skillLevel;
	forceRanks[NUM_FORCE_POWERS+SK_AGILITY] = '0' + skillLevel;
	forceRanks[NUM_FORCE_POWERS+SK_STRENGTH] = '0' + skillLevel;	
	forceRanks[NUM_FORCE_POWERS+SK_POWER] = '0' + skillLevel;
	forceRanks[NUM_FORCE_POWERS+SK_RESISTANCE] = '0' + skillLevel;		
	forceRanks[NUM_FORCE_POWERS+SK_RADAR] = '0' + skillLevel;	
	for(i = 0; i < NUM_FORCE_POWERS; i++)
	{
		int forcePower = i;

		if(forcePower == FP_SABER_OFFENSE)
		{//saber offense is physical saber training, not Force sensitivity.
			continue;
		}

		if(forceRanks[i] != '0')
		{//bot is using a real force power, make sure that they have at least one rank of force seeing
			if(forceRanks[FP_SEE] == '0')
			{//bot file doesn't normally have force seeing, give them some
				forceRanks[FP_SEE] = '1';
			}
		}
	}

	//[/ExpSys]

	//[StanceSelection]
	//add stance skills for Bots
	if(forceRanks[FP_SABER_OFFENSE] > '0')
	{

		int count;
		//just bump all the NPC's other saber styles to their saber offense skill level
		
		for(count = SK_BLUESTYLE; count <= SK_STAFFSTYLE; count++)
		{
			forceRanks[NUM_FORCE_POWERS + count] = forceRanks[FP_SABER_OFFENSE];
		}
		
	}
	//[/StanceSelection]	

	i = 0;

	while (i < MAX_CHAT_BUFFER_SIZE)
	{ //clear out the chat buffer for this bot
		gBotChatBuffer[bs->client][i] = '\0';
		i++;
	}

	if (bs->canChat)
	{
		if (!ReadChatGroups(bs, buf))
		{
			bs->canChat = 0;
		}
	}

	if (GetValueGroup(buf, "BotWeaponWeights", group, BOT_PERSONALITY_BUF_SIZE))
	{
		if (GetPairedValue(group, "WP_MELEE", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_MELEE] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WP_STUN_BATON", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_STUN_BATON] = atoi(readbuf);

		}

		if (GetPairedValue(group, "WP_SABER", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_SABER] = atoi(readbuf);
		}

		if (GetPairedValue(group, "WP_BRYAR_PISTOL", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_BRYAR_PISTOL] = atoi(readbuf);
		}

		if (GetPairedValue(group, "WP_BLASTER", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_BLASTER] = atoi(readbuf);
		}

		if (GetPairedValue(group, "WP_DISRUPTOR", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_DISRUPTOR] = atoi(readbuf);
		}

		
		if (GetPairedValue(group, "WP_BOWCASTER", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_BOWCASTER] = atoi(readbuf);
		}
		
		if (GetPairedValue(group, "WP_REPEATER", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_REPEATER] = atoi(readbuf);
		}
		
		if (GetPairedValue(group, "WP_DEMP2", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_DEMP2] = atoi(readbuf);
		}

		if (GetPairedValue(group, "WP_FLECHETTE", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_FLECHETTE] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WP_ROCKET_LAUNCHER", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_ROCKET_LAUNCHER] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WP_CONCUSSION", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_CONCUSSION] = atoi(readbuf);
		}


		if (GetPairedValue(group, "WP_THERMAL", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_THERMAL] = atoi(readbuf);
		}

		if (GetPairedValue(group, "WP_TRIP_MINE", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_TRIP_MINE] = atoi(readbuf);
		}

		if (GetPairedValue(group, "WP_DET_PACK", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_DET_PACK] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WP_BRYAR_OLD", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponWeights[WP_BRYAR_OLD] = atoi(readbuf);
			}
	}

	//[ExpSys]
	if(!bs->saberSpecialist)
	{//give bots weapon skills based on their weapon weights if they aren't a saber specialist.
		for(i=0; i < WP_NUM_WEAPONS; i++)
		{
			int skillLevel = FORCE_LEVEL_0;
			if(bs->botWeaponWeights[i] >= 30)
			{//master level
				skillLevel = FORCE_LEVEL_3;
			}
			else if(bs->botWeaponWeights[i] >= 20)
			{
				skillLevel = FORCE_LEVEL_2;
			}
			else if(bs->botWeaponWeights[i] > 0)
			{//has weapon
				skillLevel = FORCE_LEVEL_1;
			}
			else
			{//don't want this weapon.
				continue;
			}

			switch(i)
			{	
			case WP_STUN_BATON:
				forceRanks[NUM_FORCE_POWERS+SK_WRIST] = '0' + skillLevel;
				break;
			case WP_BRYAR_PISTOL:
				forceRanks[NUM_FORCE_POWERS+SK_PISTOL] = '0' + skillLevel;
				break;
			case WP_BLASTER:
				forceRanks[NUM_FORCE_POWERS+SK_BLASTER] = '0' + skillLevel;
				break;
			case WP_DISRUPTOR:
				forceRanks[NUM_FORCE_POWERS+SK_DISRUPTOR] = '0' + skillLevel;
				break;
			case WP_REPEATER:
				forceRanks[NUM_FORCE_POWERS+SK_REPEATER] = '0' + skillLevel;
				break;
			case WP_BOWCASTER:
				forceRanks[NUM_FORCE_POWERS+SK_BOWCASTER] = '0' + skillLevel;
				break;
			case WP_DEMP2:
				forceRanks[NUM_FORCE_POWERS+SK_DEMP2] = '0' + skillLevel;
				break;	
			case WP_FLECHETTE:
				forceRanks[NUM_FORCE_POWERS+SK_FLECHETTE] = '0' + skillLevel;
				break;
			case WP_ROCKET_LAUNCHER:
				forceRanks[NUM_FORCE_POWERS+SK_ROCKET] = '0' + skillLevel;
				break;				
			case WP_CONCUSSION:
				forceRanks[NUM_FORCE_POWERS+SK_CONCUSSION] = '0' + skillLevel;
				break;	
			case WP_THERMAL:
				forceRanks[NUM_FORCE_POWERS+SK_THERMAL] = '0' + skillLevel;
				break;
			case WP_TRIP_MINE:
				forceRanks[NUM_FORCE_POWERS+SK_TRIPMINE] = '0' + skillLevel;
				break;
			case WP_DET_PACK:
				forceRanks[NUM_FORCE_POWERS+SK_DETPACK] = '0' + skillLevel;
				break;
			case WP_BRYAR_OLD:
				forceRanks[NUM_FORCE_POWERS+SK_OLD] = '0' + skillLevel;
				break;
			};
		}
	}
	//[/ExpSys]


	if (GetValueGroup(buf, "BotItemWeights", group, BOT_PERSONALITY_BUF_SIZE))
	{
		if (GetPairedValue(group, "HI_SEEKER", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_SEEKER] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HI_SHIELD", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_SHIELD] = atoi(readbuf);

		}

		if (GetPairedValue(group, "HI_MEDPAC", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_MEDPAC] = atoi(readbuf);
		}
		
		if (GetPairedValue(group, "HI_SHIELDBOOSTER", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_SHIELDBOOSTER] = atoi(readbuf);
		}
		
		if (GetPairedValue(group, "HI_BINOCULARS", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_BINOCULARS] = atoi(readbuf);
		}

		if (GetPairedValue(group, "HI_SENTRY_GUN", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_SENTRY_GUN] = atoi(readbuf);
		}

		if (GetPairedValue(group, "HI_JETPACK", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_JETPACK] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HI_SQUADTEAM", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_SQUADTEAM] = atoi(readbuf);
		}
		
		if (GetPairedValue(group, "HI_VEHICLEMOUNT", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_VEHICLEMOUNT] = atoi(readbuf);
		}
		
		if (GetPairedValue(group, "HI_EWEB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_EWEB] = atoi(readbuf);
		}
		
		if (GetPairedValue(group, "HI_CLOAK", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_CLOAK] = atoi(readbuf);
		}
		
		if (GetPairedValue(group, "HI_FLAMETHROWER", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_FLAMETHROWER] = atoi(readbuf);
		}

		if (GetPairedValue(group, "HI_ELECTROSHOCKER", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_ELECTROSHOCKER] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HI_SPHERESHIELD", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_SPHERESHIELD] = atoi(readbuf);
		}


		if (GetPairedValue(group, "HI_OVERLOAD", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_OVERLOAD] = atoi(readbuf);
		}

		if (GetPairedValue(group, "HI_GRAPPLE", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemWeights[HI_GRAPPLE] = atoi(readbuf);
		}

	}
	//[ExpSys]
	if(!bs->saberSpecialist)
	{//give bots item skills based on their item weights if they aren't a saber specialist.
		for(i=0; i < HI_NUM_HOLDABLE; i++)
		{
			int skillLevel = FORCE_LEVEL_0;
			if(bs->botItemWeights[i] >= 30)
			{//master level
				skillLevel = FORCE_LEVEL_3;
			}
			else if(bs->botItemWeights[i] >= 20)
			{
				skillLevel = FORCE_LEVEL_2;
			}
			else if(bs->botItemWeights[i] > 0)
			{//has weapon
				skillLevel = FORCE_LEVEL_1;
			}
			else
			{//don't want this weapon.
				continue;
			}

			switch(i)
			{	
			case HI_SEEKER:
				forceRanks[NUM_FORCE_POWERS+SK_SEEKER] = '0' + skillLevel;
				break;
			case HI_SHIELD:
				forceRanks[NUM_FORCE_POWERS+SK_FORCEFIELD] = '0' + skillLevel;
				break;
			case HI_MEDPAC:
				forceRanks[NUM_FORCE_POWERS+SK_BACTA] = '0' + skillLevel;
				break;
			case HI_SHIELDBOOSTER:
				forceRanks[NUM_FORCE_POWERS+SK_REPAIR] = '0' + skillLevel;
				break;
			case HI_BINOCULARS:
				forceRanks[NUM_FORCE_POWERS+SK_BINOCULARS] = '0' + skillLevel;
				break;
			case HI_SENTRY_GUN:
				forceRanks[NUM_FORCE_POWERS+SK_SENTRY] = '0' + skillLevel;
				break;
			case HI_JETPACK:
				forceRanks[NUM_FORCE_POWERS+SK_JETPACK] = '0' + skillLevel;
				break;
			case HI_SQUADTEAM:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAM] = '0' + skillLevel;
				break;	
			case HI_VEHICLEMOUNT:
				forceRanks[NUM_FORCE_POWERS+SK_VEHICLEMOUNT] = '0' + skillLevel;
				break;	
			case HI_EWEB:
				forceRanks[NUM_FORCE_POWERS+SK_EWEB] = '0' + skillLevel;
				break;	
			case HI_CLOAK:
				forceRanks[NUM_FORCE_POWERS+SK_CLOAK] = '0' + skillLevel;
				break;
			case HI_FLAMETHROWER:
				forceRanks[NUM_FORCE_POWERS+SK_FLAMETHROWER] = '0' + skillLevel;
				break;					
			case HI_ELECTROSHOCKER:
				forceRanks[NUM_FORCE_POWERS+SK_ELECTROSHOCKER] = '0' + skillLevel;
				break;
			case HI_SPHERESHIELD:
				forceRanks[NUM_FORCE_POWERS+SK_SPHERESHIELD] = '0' + skillLevel;
				break;
			case HI_OVERLOAD:
				forceRanks[NUM_FORCE_POWERS+SK_OVERLOAD] = '0' + skillLevel;
				break;
			case HI_GRAPPLE:
				forceRanks[NUM_FORCE_POWERS+SK_GRAPPLE] = '0' + skillLevel;
				break;
			};
			
		}
	}
	


	if (GetValueGroup(buf, "BotForceTypeWeights", group, BOT_PERSONALITY_BUF_SIZE))
	{
		if (GetPairedValue(group, "FT_PUSHA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_PUSHA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "FT_PULLA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_PULLA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "FT_HEALA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_HEALA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "FT_PROTECTA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_PROTECTA] = atoi(readbuf);
		}		
		if (GetPairedValue(group, "FT_ABSORBA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_ABSORBA] = atoi(readbuf);
		}		
		if (GetPairedValue(group, "FT_TELEPATHYA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_TELEPATHYA] = atoi(readbuf);
		}	
		if (GetPairedValue(group, "FT_STASISA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_STASISA] = atoi(readbuf);
		}	
		if (GetPairedValue(group, "FT_GRIPA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_GRIPA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "FT_LIGHTNINGA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_LIGHTNINGA] = atoi(readbuf);
		}	
		if (GetPairedValue(group, "FT_DRAINA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_DRAINA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "FT_RAGEA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_RAGEA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "FT_DESTRUCTIONA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botForceTypeWeights[FT_DESTRUCTIONA] = atoi(readbuf);
		}	

	}

	//[ExpSys]
	if(bs->saberSpecialist)
	{//give bots item skills based on their item weights if they aren't a saber specialist.
		for(i=0; i < FT_NUM_TYPE; i++)
		{
			int skillLevel = FORCE_LEVEL_0;
			if(bs->botForceTypeWeights[i] >= 30)
			{//master level
				skillLevel = FORCE_LEVEL_3;
			}
			else if(bs->botForceTypeWeights[i] >= 20)
			{
				skillLevel = FORCE_LEVEL_2;
			}
			else if(bs->botForceTypeWeights[i] > 0)
			{//has weapon
				skillLevel = FORCE_LEVEL_1;
			}
			else
			{//don't want this weapon.
				continue;
			}

			switch(i)
			{	
			case FT_PUSHA:
				forceRanks[NUM_FORCE_POWERS+SK_PUSHA] = '0' + skillLevel;
				break;
			case FT_PULLA:
				forceRanks[NUM_FORCE_POWERS+SK_PULLA] = '0' + skillLevel;
				break;
			case FT_HEALA:
				forceRanks[NUM_FORCE_POWERS+SK_HEALA] = '0' + skillLevel;
				break;
			case FT_PROTECTA:
				forceRanks[NUM_FORCE_POWERS+SK_PROTECTA] = '0' + skillLevel;
				break;				
			case FT_ABSORBA:
				forceRanks[NUM_FORCE_POWERS+SK_ABSORBA] = '0' + skillLevel;
				break;	
			case FT_TELEPATHYA:
				forceRanks[NUM_FORCE_POWERS+SK_TELEPATHYA] = '0' + skillLevel;
				break;
			case FT_STASISA:
				forceRanks[NUM_FORCE_POWERS+SK_STASISA] = '0' + skillLevel;
				break;	
			case FT_GRIPA:
				forceRanks[NUM_FORCE_POWERS+SK_GRIPA] = '0' + skillLevel;
				break;
			case FT_LIGHTNINGA:
				forceRanks[NUM_FORCE_POWERS+SK_LIGHTNINGA] = '0' + skillLevel;
				break;
			case FT_DRAINA:
				forceRanks[NUM_FORCE_POWERS+SK_DRAINA] = '0' + skillLevel;
				break;
			case FT_RAGEA:
				forceRanks[NUM_FORCE_POWERS+SK_RAGEA] = '0' + skillLevel;
				break;
			case FT_DESTRUCTIONA:
				forceRanks[NUM_FORCE_POWERS+SK_DESTRUCTIONA] = '0' + skillLevel;
				break;		
			};
			
		}
	}



	if (GetValueGroup(buf, "BotWeaponTypeWeights", group, BOT_PERSONALITY_BUF_SIZE))
	{
		if (GetPairedValue(group, "WT_WRISTA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_WRISTA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_WRISTB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_WRISTB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_PISTOLA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_PISTOLA] = atoi(readbuf);
		}	
		if (GetPairedValue(group, "WT_PISTOLB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_PISTOLB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_BLASTERA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_BLASTERA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_BLASTERB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_BLASTERB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_DISRUPTORA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_DISRUPTORA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_DISRUPTORB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_DISRUPTORB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_BOWCASTERA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_BOWCASTERA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_BOWCASTERB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_BOWCASTERB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_REPEATERA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_REPEATERA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_REPEATERB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_REPEATERB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_DEMP2A", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_DEMP2A] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_DEMP2B", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_DEMP2B] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_FLECHETTEA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_FLECHETTEA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_FLECHETTEB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_FLECHETTEB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_CONCUSSIONA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_CONCUSSIONA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_CONCUSSIONB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_CONCUSSIONB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_ROCKETA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_ROCKETA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_ROCKETB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_ROCKETB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_THERMALA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_THERMALA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_THERMALB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_THERMALB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_TRIPMINEA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_TRIPMINEA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_TRIPMINEB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_TRIPMINEB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_DETPACKA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_DETPACKA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_DETPACKB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_DETPACKB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_OLDA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_OLDA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "WT_OLDB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botWeaponTypeWeights[WT_OLDB] = atoi(readbuf);
		}
	}



	//[ExpSys]
	if(!bs->saberSpecialist)
	{//give bots item skills based on their item weights if they aren't a saber specialist.
		for(i=0; i < WT_NUM_TYPE; i++)
		{
			int skillLevel = FORCE_LEVEL_0;
			if(bs->botWeaponTypeWeights[i] >= 30)
			{//master level
				skillLevel = FORCE_LEVEL_3;
			}
			else if(bs->botWeaponTypeWeights[i] >= 20)
			{
				skillLevel = FORCE_LEVEL_2;
			}
			else if(bs->botWeaponTypeWeights[i] > 0)
			{//has weapon
				skillLevel = FORCE_LEVEL_1;
			}
			else
			{//don't want this weapon.
				continue;
			}

			switch(i)
			{							
			case WT_PISTOLA:
				forceRanks[NUM_FORCE_POWERS+SK_PISTOLA] = '0' + skillLevel;
				break;
			case WT_PISTOLB:
				forceRanks[NUM_FORCE_POWERS+SK_PISTOLB] = '0' + skillLevel;
				break;	
			case WT_BLASTERA:
				forceRanks[NUM_FORCE_POWERS+SK_BLASTERA] = '0' + skillLevel;
				break;
			case WT_BLASTERB:
				forceRanks[NUM_FORCE_POWERS+SK_BLASTERB] = '0' + skillLevel;
				break;		
			case WT_DISRUPTORA:
				forceRanks[NUM_FORCE_POWERS+SK_DISRUPTORA] = '0' + skillLevel;
				break;
			case WT_DISRUPTORB:
				forceRanks[NUM_FORCE_POWERS+SK_DISRUPTORB] = '0' + skillLevel;
				break;	
			case WT_BOWCASTERA:
				forceRanks[NUM_FORCE_POWERS+SK_BOWCASTERA] = '0' + skillLevel;
				break;
			case WT_BOWCASTERB:
				forceRanks[NUM_FORCE_POWERS+SK_BOWCASTERB] = '0' + skillLevel;
				break;	
			case WT_REPEATERA:
				forceRanks[NUM_FORCE_POWERS+SK_REPEATERA] = '0' + skillLevel;
				break;
			case WT_REPEATERB:
				forceRanks[NUM_FORCE_POWERS+SK_REPEATERB] = '0' + skillLevel;
				break;	
			case WT_DEMP2A:
				forceRanks[NUM_FORCE_POWERS+SK_DEMP2A] = '0' + skillLevel;
				break;
			case WT_DEMP2B:
				forceRanks[NUM_FORCE_POWERS+SK_DEMP2B] = '0' + skillLevel;
				break;	
			case WT_FLECHETTEA:
				forceRanks[NUM_FORCE_POWERS+SK_FLECHETTEA] = '0' + skillLevel;
				break;
			case WT_FLECHETTEB:
				forceRanks[NUM_FORCE_POWERS+SK_FLECHETTEB] = '0' + skillLevel;
				break;	
			case WT_CONCUSSIONA:
				forceRanks[NUM_FORCE_POWERS+SK_CONCUSSIONA] = '0' + skillLevel;
				break;
			case WT_CONCUSSIONB:
				forceRanks[NUM_FORCE_POWERS+SK_CONCUSSIONB] = '0' + skillLevel;
				break;	
			case WT_ROCKETA:
				forceRanks[NUM_FORCE_POWERS+SK_ROCKETA] = '0' + skillLevel;
				break;
			case WT_ROCKETB:
				forceRanks[NUM_FORCE_POWERS+SK_ROCKETB] = '0' + skillLevel;
				break;		
			case WT_THERMALA:
				forceRanks[NUM_FORCE_POWERS+SK_THERMALA] = '0' + skillLevel;
				break;
			case WT_THERMALB:
				forceRanks[NUM_FORCE_POWERS+SK_THERMALB] = '0' + skillLevel;
				break;	
			case WT_TRIPMINEA:
				forceRanks[NUM_FORCE_POWERS+SK_TRIPMINEA] = '0' + skillLevel;
				break;
			case WT_TRIPMINEB:
				forceRanks[NUM_FORCE_POWERS+SK_TRIPMINEB] = '0' + skillLevel;
				break;	
			case WT_DETPACKA:
				forceRanks[NUM_FORCE_POWERS+SK_DETPACKA] = '0' + skillLevel;
				break;
			case WT_DETPACKB:
				forceRanks[NUM_FORCE_POWERS+SK_DETPACKB] = '0' + skillLevel;
				break;		
			case WT_OLDA:
				forceRanks[NUM_FORCE_POWERS+SK_OLDA] = '0' + skillLevel;
				break;
			case WT_OLDB:
				forceRanks[NUM_FORCE_POWERS+SK_OLDB] = '0' + skillLevel;
				break;					
			};
			
		}
	}



	if (GetValueGroup(buf, "BotItemTypeWeights", group, BOT_PERSONALITY_BUF_SIZE))
	{
		if (GetPairedValue(group, "HT_FLAMETHROWERA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_FLAMETHROWERA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_ELECTROSHOCKERA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_ELECTROSHOCKERA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_JETPACKA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_JETPACKA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_JETPACKB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_JETPACKB] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_JETPACKC", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_JETPACKC] = atoi(readbuf);
		}		
		if (GetPairedValue(group, "HT_JETPACKD", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_JETPACKD] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_JETPACKE", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_JETPACKE] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_JETPACKF", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_JETPACKF] = atoi(readbuf);
		}		
		
		
		if (GetPairedValue(group, "HT_SQUADTEAMA", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMA] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAMB", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMB] = atoi(readbuf);
		}		
		if (GetPairedValue(group, "HT_SQUADTEAMC", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMC] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAMD", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMD] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAME", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAME] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAMF", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMF] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAMG", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMG] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAMH", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMH] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAMI", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMI] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAMJ", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMJ] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAMK", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAMK] = atoi(readbuf);
		}
		if (GetPairedValue(group, "HT_SQUADTEAML", readbuf, BOT_PERSONALITY_READBUF_SIZE))
		{
			bs->botItemTypeWeights[HT_SQUADTEAML] = atoi(readbuf);
		}
	}



	//[ExpSys]
	if(!bs->saberSpecialist)
	{//give bots item skills based on their item weights if they aren't a saber specialist.
		for(i=0; i < HT_NUM_TYPE; i++)
		{
			int skillLevel = FORCE_LEVEL_0;
			if(bs->botItemTypeWeights[i] >= 30)
			{//master level
				skillLevel = FORCE_LEVEL_3;
			}
			else if(bs->botItemTypeWeights[i] >= 20)
			{
				skillLevel = FORCE_LEVEL_2;
			}
			else if(bs->botItemTypeWeights[i] > 0)
			{//has weapon
				skillLevel = FORCE_LEVEL_1;
			}
			else
			{//don't want this weapon.
				continue;
			}

			switch(i)
			{	
			case HT_FLAMETHROWERA:
				forceRanks[NUM_FORCE_POWERS+SK_FLAMETHROWERA] = '0' + skillLevel;
				break;
			case HT_ELECTROSHOCKERA:
				forceRanks[NUM_FORCE_POWERS+SK_ELECTROSHOCKERA] = '0' + skillLevel;
				break;
			case HT_JETPACKA:
				forceRanks[NUM_FORCE_POWERS+SK_JETPACKA] = '0' + skillLevel;
				break;
			case HT_JETPACKB:
				forceRanks[NUM_FORCE_POWERS+SK_JETPACKB] = '0' + skillLevel;
				break;	
			case HT_JETPACKC:
				forceRanks[NUM_FORCE_POWERS+SK_JETPACKC] = '0' + skillLevel;
				break;	
			case HT_JETPACKD:
				forceRanks[NUM_FORCE_POWERS+SK_JETPACKD] = '0' + skillLevel;
				break;
			case HT_JETPACKE:
				forceRanks[NUM_FORCE_POWERS+SK_JETPACKE] = '0' + skillLevel;
				break;	
			case HT_JETPACKF:
				forceRanks[NUM_FORCE_POWERS+SK_JETPACKF] = '0' + skillLevel;
				break;	
			case HT_SQUADTEAMA:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMA] = '0' + skillLevel;
				break;
			case HT_SQUADTEAMB:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMB] = '0' + skillLevel;
				break;				
			case HT_SQUADTEAMC:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMC] = '0' + skillLevel;
				break;
			case HT_SQUADTEAMD:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMD] = '0' + skillLevel;
				break;
			case HT_SQUADTEAME:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAME] = '0' + skillLevel;
				break;
			case HT_SQUADTEAMF:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMF] = '0' + skillLevel;
				break;
			case HT_SQUADTEAMG:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMG] = '0' + skillLevel;
				break;
			case HT_SQUADTEAMH:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMH] = '0' + skillLevel;
				break;
			case HT_SQUADTEAMI:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMI] = '0' + skillLevel;
				break;
			case HT_SQUADTEAMJ:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMJ] = '0' + skillLevel;
				break;
			case HT_SQUADTEAMK:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAMK] = '0' + skillLevel;
				break;
			case HT_SQUADTEAML:
				forceRanks[NUM_FORCE_POWERS+SK_SQUADTEAML] = '0' + skillLevel;
				break;
			};
			
		}
	}
	
	
	


	
	/* Weights still drive bot decisions and missing legacy skill slots. Explicit
	 * extended-profile ranks (including zero) are loadout choices, so difficulty
	 * and preference weights must not silently replace them. Server legality,
	 * point budgets and disable flags are still applied by WP_InitForcePowers. */
	if (authoredCount)
	{
		memcpy(forceRanks, authoredRanks, authoredCount);
		if (migratedSpecial)
		{
			forceRanks[NUM_FORCE_POWERS + SK_SPECIALCHARACTER] = authoredRanks[NUM_FORCE_POWERS + SK_SPECIALCHARACTER];
			forceRanks[NUM_FORCE_POWERS + SK_SPECIALCHARACTERA] = authoredRanks[NUM_FORCE_POWERS + SK_SPECIALCHARACTERA];
			forceRanks[NUM_FORCE_POWERS + SK_SPECIALCHARACTERB] = authoredRanks[NUM_FORCE_POWERS + SK_SPECIALCHARACTERB];
		}
	}
	bs->lovednum = 0;

	if (GetValueGroup(buf, "EmotionalAttachments", group, BOT_PERSONALITY_BUF_SIZE))
	{
		ParseEmotionalAttachments(bs, group);
	}

	B_TempFree(131072); //group
	B_TempFree(2048); //readbuf
	B_TempFree(131072); //buf

	trap_FS_FCloseFile(f);
}


//[AotCAI]
int FindBotType(int clientNum)
{//find and return the type of bot this player is.  We use this in the bg code for game only
	bot_state_t *bs;

	// bot stuff for the AotCAI.  NPC entity numbers are not bot client indices.
	if (!BotAI_IsValidClientIndex(clientNum) ||
		!g_entities[clientNum].inuse ||
		!(g_entities[clientNum].r.svFlags & SVF_BOT))
	{//not a bot
		return -1;
	}

	bs = BotAI_GetState(clientNum);
	return bs ? bs->settings.botType : -1;
}
//[/AotCAI]


//[TABBots]
//Return the closest human player to position that is on this team.
//acts just like FindClosestPlayer
gentity_t *FindClosestHumanPlayer(vec3_t position, int enemyTeam)
{
	gentity_t *player;
	int i;
	float dist;
	float bestdist = 9999;
	gentity_t *closestplayer = NULL;
	for(i = 0; i < MAX_CLIENTS; i++)
	{
		player = &g_entities[i];
		if(!player || !player->client || !player->inuse)
		{//player not active
			continue;
		}

		if(player->r.svFlags & SVF_BOT)
		{//player bot.
			continue;
		}

		if(player->client->playerTeam != enemyTeam)
		{//this player isn't on the team I hate.
			continue;
		}

		if(player->health <= 0 || player->s.eFlags & EF_DEAD)
		{//player is dead, dont use
			continue;
		}

		dist = Distance(player->client->ps.origin, position);
		if(dist < bestdist)
		{
			closestplayer = player;
			bestdist = dist;
		}
	}

	return closestplayer;
}
//[/TABBots]


/* R186: shared physical lift queue and steering for player-slot bots and
 * autonomous squadteam NPCs. Both controllers live in the five ai* files.
 * Generic gameplay, NPC and mover subsystems only provide dispatch hooks.
 * Movement follows the current usercmd yaw; no teleportation or non-solid AI. */
static void G_TrafficSetMove(gentity_t *self, usercmd_t *cmd,
    const vec3_t intended, float requestedSpeed)
{
    vec3_t direction, forward, right, angles = {0,0,0};
    playerState_t *ps;
    float speed, ratio;
    if (!self || !self->client || !cmd) return;
    VectorSet(direction, intended[0], intended[1], 0);
    if (VectorNormalize(direction) < 0.001f) {
        cmd->forwardmove = cmd->rightmove = 0;
        return;
    }
    ps = &self->client->ps;
    speed = ps->speed;
    /* An NPC's stand-and-fire update may leave both speeds at zero. Grant
     * ordinary walking speed for this traffic-only command. Pmove restores
     * basespeed every substep, so modifying only speed does not work. */
    if (speed < 75.0f && self->NPC) {
        speed = fmaxf(175.0f, (float)self->NPC->stats.walkSpeed);
        ps->speed = ps->basespeed = speed;
    }
    if (speed < 1.0f) {
        cmd->forwardmove = cmd->rightmove = 0;
        return;
    }
    angles[YAW] = SHORT2ANGLE((short)(cmd->angles[YAW] + ps->delta_angles[YAW]));
    AngleVectors(angles, forward, right, NULL);
    ratio = Com_Clamp(0.15f, 1.0f, requestedSpeed / speed);
    cmd->forwardmove = Com_Clampi(-127, 127,
        (int)roundf(127.0f * ratio * DotProduct(direction, forward)));
    cmd->rightmove = Com_Clampi(-127, 127,
        (int)roundf(127.0f * ratio * DotProduct(direction, right)));
    VectorCopy(direction, ps->moveDir);
}

/* Shared bot/NPC platform state machine, authored in ai_util.c so no
 * separate ai_lift_traffic.inc source file is required. */
extern qboolean G_FindCrowdStep(gentity_t *self, const vec3_t direction, float distance, float drop);
extern qboolean PM_InKnockDown(playerState_t *ps);
extern void NAVNEW_OBPInvalidateRouteStep(const gentity_t *self);
extern void G_CrowdRequestYield(gentity_t *blocker, const vec3_t flow, int priority, const vec3_t origin);
/*
 * R186 - shared physical elevator traffic for autonomous infantry.
 * Implemented directly in game/ai_util.c (one of the five bot AI files).
 * One queue/occupancy/exit decision is shared by player-slot bots and NPCs.
 * No entity collision flags, waypoint data, player inputs or mover physics change.
 */
#define OBP_LIFT_RIDERS 4
#define OBP_LIFT_MAX_QUEUE 2
#define OBP_LIFT_QUEUE_CHECK_MS 350
#define OBP_LIFT_MAX_WAIT 6500
#define OBP_LIFT_BOARD_TIMEOUT 5300
#define OBP_LIFT_STALL_TIMEOUT 1700
#define OBP_LIFT_DEPARTURE_TIMEOUT 6500
#define OBP_LIFT_RETRY_MS 2700
#define OBP_LIFT_ABANDON_COOLDOWN 22000
#define OBP_LIFT_ESCAPE_RANGE 148.0f
/* R186: AI without WAITFORFUNC still has to *discover* a stopped car while
 * standing at its entrance. A zeroed final movement command is not evidence
 * that the actor does not intend to board: traffic and bot wait can zero it. */
#define OBP_LIFT_PROXIMITY_RANGE 110.0f
#define OBP_LIFT_PROXIMITY_SCAN_MS 260

typedef enum {
    OBP_LIFT_NONE, OBP_LIFT_WAIT, OBP_LIFT_BOARD,
    OBP_LIFT_RIDE, OBP_LIFT_EXIT
} obpLiftPhase_t;

typedef struct {
    /* Detect recycled client/NPC slots: the previous occupant's lift ban,
     * reservation and queue position must never leak to its successor. */
    gclient_t *client;
    gNPC_t *npc;
    int generation, spawnCount;
    int moverPlusOne, since, lastRun, retryUntil, reserveUntil;
    int progressTime, boardSince, slot, phase, rideSince, moved, exitTries;
    int rideStoppedSince, rideAborted;
    int routePointValid, activateTriggerPlusOne, nextActivateProbe, exitProbeAfter;
    int callTriggerPlusOne, callSafeUntil, nextCallProbe;
    int exitSince, clearSide, exitStage;
    int edge, lastBlockNotice, queuePointIndex, boardAlternateTries;
    int queueRank, queueCheckedAt, queueProbeOriginTime;
    /* R190: a WAIT actor asked to clear an active boarding lane. This is
     * private physical traffic state, not a waypoint/formation change. */
    int boardYieldUntil, nextBoardBlockProbe, boardCrossing;
    vec3_t boardYieldAway;
    vec3_t queueTarget, queueProbeOrigin;
    float floorZ, rideStartZ, rideGoalZ, goalZ;
    vec3_t approach, lastPosition, exitDirection, exitStagePoint, exitBegin;
    vec3_t routePoint, activatePoint, exitProbePosition;
    vec3_t callPoint;
    float exitProbeTop;
} obpLiftActor_t;

typedef struct {
    int validUntil, absentSince, absentRetryUntil, nextSearch;
    vec3_t waypoint, goal;
} obpLiftHint_t;

static obpLiftActor_t obpLiftActors[MAX_GENTITIES];
static obpLiftHint_t obpLiftHints[MAX_CLIENTS];
static int obpLiftMapStart = -1, obpLiftLastTime = -1;
static int obpLiftDebugNext;
static int obpLiftProbeNext[MAX_GENTITIES];
static int obpLiftProbeMover[MAX_GENTITIES];
static int obpLiftExitDebugNext[MAX_GENTITIES];
/* Cached once per server tick; actor crowd scans must not become an O(N^2)
 * mover search in large-battle matches. */
typedef struct {
    int checkedAt, busy, laneAt, laneFound, lastUnloadTime;
    vec3_t lane;
} obpLiftUnloadCache_t;
static obpLiftUnloadCache_t obpLiftUnloadCache[MAX_GENTITIES];
static int obpLiftActiveSearchTime=-1, obpLiftActiveCount;
static int obpLiftActiveMovers[32];
/* Lift brushes are static in normal maps. Rebuild a shared inventory once per
 * second instead of having 512 actors search every entity independently. */
static int obpLiftKnownNext, obpLiftKnownCount;
static int obpLiftKnownMovers[MAX_GENTITIES];
static int obpLiftKnownTriggerCount, obpLiftKnownTriggers[MAX_GENTITIES];
/* Occupancy of a lift used to require a full entity-table walk for each
 * waiting actor. Cache it for this simulation tick, and invalidate after a
 * reservation changes. Every player/NPC still occupies a real car slot. */
typedef struct {
    int checkedAt, epoch, occupied;
    unsigned char used[OBP_LIFT_RIDERS];
} obpLiftOccupancy_t;
static obpLiftOccupancy_t obpLiftOccupancy[MAX_GENTITIES];
static int obpLiftOccupancyEpoch[MAX_GENTITIES];
static void OBP_LiftInvalidateCount(int moverNum)
{
    if (moverNum >= 0 && moverNum < MAX_GENTITIES)
        ++obpLiftOccupancyEpoch[moverNum];
}
/* Dedicated NPC follower hint. Bot waypoint hints are indexed by client slot;
 * using them for NPCs previously aliased several followers to one player. */
static int obpLiftNPCMover[MAX_GENTITIES];
static int obpLiftNPCHintUntil[MAX_GENTITIES];
static float obpLiftNPCGoalZ[MAX_GENTITIES];
/* A mover must not depart while previously admitted bots are walking onto
 * the car. This is distinct from the unload hold and is strictly bounded. */
#define OBP_LIFT_BOARD_DEPARTURE_HOLD_MS 3200
/* Absolute deadlines and failed-visit bans survive queue state resets. */
static int obpLiftFirstApproach[MAX_GENTITIES];
static int obpLiftAttemptMover[MAX_GENTITIES];
static int obpLiftBanUntil[MAX_GENTITIES];
static int obpLiftBanMover[MAX_GENTITIES];
static int obpLiftFailedMover[MAX_GENTITIES];
static int obpLiftFailedCount[MAX_GENTITIES];
static int obpLiftFailedAt[MAX_GENTITIES];
static int obpLiftEscapeUntil[MAX_GENTITIES];
static int obpLiftEscapeLogNext[MAX_GENTITIES];
/* Unreserved bots are not allowed to step into an empty shaft simply because
 * no WAITFORFUNC/escort hint claimed that elevator this frame. */
static int obpLiftGuardMover[MAX_GENTITIES];
static int obpLiftGuardStarted[MAX_GENTITIES];
static vec3_t obpLiftBanPosition[MAX_GENTITIES];
static vec3_t obpLiftEscapeDirection[MAX_GENTITIES];
extern qboolean BotTrafficLiftReroute(int clientNum,int moverNum);
extern void BotTrafficLiftSetAvoidUntil(int clientNum,const vec3_t centre,int until);
extern void BotTrafficLiftExitComplete(int clientNum);

static void OBP_LiftMapCheck(void)
{
    if (obpLiftMapStart != level.startTime || level.time < obpLiftLastTime) {
        memset(obpLiftActors, 0, sizeof(obpLiftActors));
        memset(obpLiftFirstApproach,0,sizeof(obpLiftFirstApproach));
        memset(obpLiftAttemptMover,0,sizeof(obpLiftAttemptMover));
        memset(obpLiftBanUntil,0,sizeof(obpLiftBanUntil));
        memset(obpLiftBanMover,0,sizeof(obpLiftBanMover));
        memset(obpLiftFailedMover,0,sizeof(obpLiftFailedMover));
        memset(obpLiftFailedCount,0,sizeof(obpLiftFailedCount));
        memset(obpLiftFailedAt,0,sizeof(obpLiftFailedAt));
        memset(obpLiftEscapeUntil,0,sizeof(obpLiftEscapeUntil));
        memset(obpLiftEscapeLogNext,0,sizeof(obpLiftEscapeLogNext));
        memset(obpLiftGuardMover,0,sizeof(obpLiftGuardMover));
        memset(obpLiftGuardStarted,0,sizeof(obpLiftGuardStarted));
        memset(obpLiftBanPosition,0,sizeof(obpLiftBanPosition));
        memset(obpLiftEscapeDirection,0,sizeof(obpLiftEscapeDirection));
        memset(obpLiftHints, 0, sizeof(obpLiftHints));
        memset(obpLiftProbeNext,0,sizeof(obpLiftProbeNext));
        memset(obpLiftProbeMover,0,sizeof(obpLiftProbeMover));
        memset(obpLiftUnloadCache, 0, sizeof(obpLiftUnloadCache));
        obpLiftActiveCount=0;
        obpLiftActiveSearchTime=-1;
        obpLiftKnownNext=obpLiftKnownCount=0;
        obpLiftKnownTriggerCount=0;
        memset(obpLiftOccupancy,0,sizeof(obpLiftOccupancy));
        memset(obpLiftOccupancyEpoch,0,sizeof(obpLiftOccupancyEpoch));
        memset(obpLiftNPCMover,0,sizeof(obpLiftNPCMover));
        memset(obpLiftNPCHintUntil,0,sizeof(obpLiftNPCHintUntil));
        memset(obpLiftNPCGoalZ,0,sizeof(obpLiftNPCGoalZ));
        obpLiftMapStart = level.startTime;
        obpLiftDebugNext = 0;
        memset(obpLiftExitDebugNext,0,sizeof(obpLiftExitDebugNext));
    }
    obpLiftLastTime = level.time;
}

void G_AIRegisterLiftWaypoint(int clientNum, const vec3_t waypoint, const vec3_t goal)
{
    if (clientNum < 0 || clientNum >= MAX_CLIENTS || !waypoint) return;
    OBP_LiftMapCheck();
    // A WAITFORFUNC reappears from the bot's route every think tick. Do not
    // let it resurrect a banned lift hint for the same failed shaft.
    if(obpLiftBanUntil[clientNum]>level.time) {
        float dx=waypoint[0]-obpLiftBanPosition[clientNum][0];
        float dy=waypoint[1]-obpLiftBanPosition[clientNum][1];
        if(dx*dx+dy*dy<190.0f*190.0f)return;
    }
    obpLiftHints[clientNum].validUntil = level.time + 1000;
    VectorCopy(waypoint, obpLiftHints[clientNum].waypoint);
    VectorCopy(goal ? goal : waypoint, obpLiftHints[clientNum].goal);
}

static qboolean OBP_LiftPlatformSoundSet(const char *soundSet)
{
    const char *suffix;
    if (!soundSet || !soundSet[0]) return qfalse;
    if (!Q_stricmp(soundSet,"platform")) return qtrue;
    suffix=strrchr(soundSet,'_');
    return suffix && !Q_stricmp(suffix+1,"platform");
}

qboolean G_AIVerticalLift(const gentity_t *m)
{
    if (!m || !m->inuse || m->s.eType!=ET_MOVER || !m->classname) return qfalse;
    if (!Q_stricmp(m->classname,"func_plat")) return qtrue;
    if (!Q_stricmp(m->classname,"func_train")) return m->genericValue2>=2;
    /* R192: one recognition rule for route finding, physical boarding and
     * mover departure holds. Retail maps also build elevators as tall solid
     * func_door pillars: the moving TOP is the deck. Brush height is not a
     * measure of whether an actor can board it (ctf4's pillars are 408/640
     * units tall). For a tall door, the authored platform sound set supplies
     * the missing distinction from a blast gate or draining fuel brush.
     * Existing thin cars remain valid without a sound set. Horizontal gates
     * and narrow upward-sliding doors are excluded. Admission proves a deck at this
     * floor, full hull support and an unobstructed approach. */
    return !Q_stricmp(m->classname,"func_door") &&
        fabsf(m->pos2[2]-m->pos1[2])>55.0f &&
        fabsf(m->pos2[0]-m->pos1[0])<8.0f &&
        fabsf(m->pos2[1]-m->pos1[1])<8.0f &&
        ((m->r.absmax[2]-m->r.absmin[2])<86.0f ||
         OBP_LiftPlatformSoundSet(m->soundSet)) &&
        (m->r.absmax[0]-m->r.absmin[0])>48.0f &&
        (m->r.absmax[1]-m->r.absmin[1])>48.0f;
}

static qboolean OBP_LiftIsMover(const gentity_t *m)
{
    return G_AIVerticalLift(m);
}

static void OBP_LiftRefreshMovers(void)
{
    if(obpLiftKnownNext>level.time)return;
    obpLiftKnownNext=level.time+1000;
    obpLiftKnownCount=0;
    obpLiftKnownTriggerCount=0;
    for(int i=level.maxclients;i<level.num_entities && i<MAX_GENTITIES;i++) {
        if(OBP_LiftIsMover(&g_entities[i]))
            obpLiftKnownMovers[obpLiftKnownCount++]=i;
        if(g_entities[i].inuse && g_entities[i].classname &&
           (!Q_stricmp(g_entities[i].classname,"trigger_multiple") ||
            !Q_stricmp(g_entities[i].classname,"trigger_once")))
            obpLiftKnownTriggers[obpLiftKnownTriggerCount++]=i;
    }
}

/* The follower's existing leader search can identify a car even when it is
 * moving at another landing. This is a REQUEST, not an NPC movement command. */
void G_AIRegisterLiftCandidate(gentity_t *self,const gentity_t *mover,float goalZ)
{
    int n;
    if(!self || !mover || !self->NPC || !self->client ||
       !OBP_LiftIsMover(mover))return;
    n=self->s.number;
    if(n<0 || n>=MAX_GENTITIES)return;
    OBP_LiftMapCheck();
    if(obpLiftBanUntil[n]>level.time &&
       obpLiftBanMover[n]==mover->s.number+1)return;
    obpLiftNPCMover[n]=mover->s.number+1;
    obpLiftNPCHintUntil[n]=level.time+650;
    obpLiftNPCGoalZ[n]=goalZ;
}

static qboolean OBP_LiftStopped(const gentity_t *m)
{
    if (!Q_stricmp(m->classname,"func_train"))
        return m->s.pos.trType == TR_STATIONARY;
    return m->moverState == MOVER_POS1 || m->moverState == MOVER_POS2;
}

static qboolean OBP_LiftEligible(const gentity_t *ent)
{
    return ent && ent->inuse && ent->client && ent->health > 0 &&
        (ent->NPC || (ent->r.svFlags & SVF_BOT)) &&
        (ent->s.eType == ET_PLAYER || ent->s.eType == ET_NPC) &&
        ent->client->ps.pm_type == PM_NORMAL &&
        !ent->m_pVehicle && !ent->client->ps.m_iVehicleNum &&
        !ent->client->jetPackOn && !ent->client->hook &&
        !(ent->client->ps.pm_flags & (PMF_STUCK_TO_WALL | PMF_TIME_KNOCKBACK |
                                       PMF_GRAPPLE_PULL)) &&
        !(ent->client->ps.eFlags2 & (EF2_FLYING | EF2_HELD_BY_MONSTER)) &&
        ent->client->ps.forceHandExtend == HANDEXTEND_NONE &&
        ent->client->ps.gravity>0 && !ent->client->noclip &&
        !ent->client->ps.heldByClient && !ent->client->ps.forceGripChangeMovetype &&
        !(ent->client->ps.userInt1 & LOCK_ALL_MASK) &&
        !(ent->r.svFlags & SVF_ICARUS_FREEZE) &&
        ent->next_roff_time<=level.time && ent->waterlevel<=1 &&
        !(ent->client->ps.eFlags & (EF_JETPACK_ACTIVE | EF_JETPACK_FLAMING)) &&
        !(ent->client->ps.pm_flags & PMF_TIME_NOFRICTION) &&
        ent->client->ps.saberLockTime<=level.time &&
        !PM_InKnockDown(&ent->client->ps) &&
        !BG_InRoll(&ent->client->ps,ent->client->ps.legsAnim) &&
        (ent->r.maxs[0]-ent->r.mins[0])<96.0f &&
        (ent->r.maxs[1]-ent->r.mins[1])<96.0f &&
        (!ent->NPC ||
         (ent->NPC->behaviorState!=BS_CINEMATIC &&
          ent->NPC->tempBehavior!=BS_CINEMATIC &&
          !(ent->NPC->scriptFlags & SCF_FORCED_MARCH) &&
          !(ent->NPC->aiFlags & NPCAI_CUSTOM_GRAVITY) &&
          ent->NPC->jumpState==JS_WAITING));
}

static qboolean OBP_LiftSameActor(const obpLiftActor_t *s,const gentity_t *a)
{
    return s && a && a->inuse && a->client &&
        s->client==a->client && s->npc==a->NPC &&
        s->generation==a->s.userInt2 &&
        s->spawnCount==a->client->ps.persistant[PERS_SPAWN_COUNT];
}


static float OBP_LiftDistanceXY(const vec3_t point, const gentity_t *m)
{
    float dx = fmaxf(0.0f, fmaxf(m->r.absmin[0] - point[0], point[0] - m->r.absmax[0]));
    float dy = fmaxf(0.0f, fmaxf(m->r.absmin[1] - point[1], point[1] - m->r.absmax[1]));
    return sqrtf(dx*dx + dy*dy);
}

static int OBP_LiftFind(gentity_t *self, const vec3_t location, qboolean explicitHint)
{
    int best = -1;
    float bestScore = 999999.0f;
    if (explicitHint) {
        vec3_t start,end;
        trace_t tr;
        VectorCopy(location,start);
        start[2] += 15.0f;
        VectorCopy(location,end);
        end[2] -= 128.0f;
        trap_Trace(&tr,start,NULL,NULL,end,self->s.number,MASK_SOLID);
        if (tr.entityNum >= 0 && tr.entityNum < level.num_entities &&
            OBP_LiftIsMover(&g_entities[tr.entityNum]))
            return tr.entityNum;
    }
    OBP_LiftRefreshMovers();
    for (int k=0;k<obpLiftKnownCount;k++) {
        int i=obpLiftKnownMovers[k];
        gentity_t *m = &g_entities[i];
        float xy, z, score;
        if (!OBP_LiftIsMover(m)) continue;
        xy = OBP_LiftDistanceXY(location, m);
        z = fabsf(m->r.absmax[2] - (location[2] + self->r.mins[2]));
        if (xy > (explicitHint ? 125.0f : 64.0f) || z > (explicitHint ? 4096.0f : 1250.0f)) continue;
        score = xy*xy + z*z*0.015f;
        if (score < bestScore) { bestScore = score; best = i; }
    }
    return best;
}

/* At some authored stops the car deck is slightly above the floor.
 * Allow normal PMove jump (never a teleport) for a verified stationary deck
 * up to 52 units higher. A car elsewhere is NOT at this floor. */
#define OBP_LIFT_MAX_RISE 52.0f
#define OBP_LIFT_MAX_DROP 28.0f
static qboolean OBP_LiftBoardableHeight(float top,float foot)
{
    float rise=top-foot;
    return (rise>=-OBP_LIFT_MAX_DROP && rise<=OBP_LIFT_MAX_RISE) ? qtrue : qfalse;
}

/* Detect actors physically about to enter a car even if their map's
 * waypoint lacks WAITFORFUNC. This prevents unmarked SquadTeam NPCs from
 * bypassing the occupancy limit; never seize ordinary movement far away. */
static qboolean OBP_LiftApproaching(gentity_t *self,const usercmd_t *cmd,const gentity_t *m)
{
    vec3_t to,drive,forward,right,angles={0,0,0};
    float foot=self->client->ps.origin[2]+self->r.mins[2];
    if (self->client->ps.groundEntityNum!=ENTITYNUM_WORLD ||
        !OBP_LiftBoardableHeight(m->r.absmax[2],foot) ||
        OBP_LiftDistanceXY(self->client->ps.origin,m)>49.0f) return qfalse;
    if (!cmd->forwardmove && !cmd->rightmove) return qfalse;
    VectorSet(to,(m->r.absmin[0]+m->r.absmax[0])*0.5f-self->r.currentOrigin[0],
        (m->r.absmin[1]+m->r.absmax[1])*0.5f-self->r.currentOrigin[1],0);
    if (VectorNormalize(to)<0.1f) return qfalse;
    angles[YAW]=SHORT2ANGLE((short)(cmd->angles[YAW]+self->client->ps.delta_angles[YAW]));
    AngleVectors(angles,forward,right,NULL);
    VectorScale(forward,(float)cmd->forwardmove,drive);
    VectorMA(drive,(float)cmd->rightmove,right,drive);
    drive[2]=0;
    return VectorNormalize(drive)>0.01f && DotProduct(drive,to)>0.42f;
}

/* A real boarding request can survive a stationary/zero input command.
 * In earlier revisions the fallback required nonzero forward/right movement,
 * which was precisely what the packed 128-bot corridor and WAITFORFUNC code
 * suppressed. Verify the car is physically here, almost floor-level, and in
 * front of the actor. This only grants permission to REQUEST a queue slot;
 * it does NOT bypass collision, passenger capacity or the floor/shaft guard. */
static qboolean OBP_LiftStandingAtEntrance(const gentity_t *self,
    const usercmd_t *cmd,const gentity_t *m)
{
    vec3_t forward,right,angles={0,0,0},toward,desired;
    float foot,dist,face,approach;
    if (!self || !self->client || !m || !OBP_LiftStopped(m) ||
        self->client->ps.groundEntityNum==ENTITYNUM_NONE) return qfalse;
    foot=self->client->ps.origin[2]+self->r.mins[2];
    if(!OBP_LiftBoardableHeight(m->r.absmax[2],foot)) return qfalse;
    dist=OBP_LiftDistanceXY(self->client->ps.origin,m);
    if(dist>OBP_LIFT_PROXIMITY_RANGE) return qfalse;
    /* R191: earlier crowd/cliff processing can zero the final command.
     * Preserve a real current route through this car, without treating an
     * unrelated fighter merely looking at a platform as a passenger. */
    if((self->r.svFlags&SVF_BOT) &&
       BotTrafficWantsLift(self->s.number,m)) return qtrue;
    VectorSet(toward,0.5f*(m->r.absmin[0]+m->r.absmax[0])-self->client->ps.origin[0],
        0.5f*(m->r.absmin[1]+m->r.absmax[1])-self->client->ps.origin[1],0);
    if(VectorNormalize(toward)<0.01f) return qfalse;
    angles[YAW]=SHORT2ANGLE((short)(cmd->angles[YAW]+self->client->ps.delta_angles[YAW]));
    AngleVectors(angles,forward,right,NULL);
    forward[2]=right[2]=0;
    face=DotProduct(forward,toward);
    VectorScale(forward,(float)cmd->forwardmove,desired);
    VectorMA(desired,(float)cmd->rightmove,right,desired);
    desired[2]=0;
    approach=VectorNormalize(desired)>0.1f ? DotProduct(desired,toward) : 0.0f;
    /* A near rim facing the lift is sufficient even when a crowd controller
     * just zeroed cmd. A more distant actor must actually drive toward it.
     * Do not commandeer unrelated AI simply because it can see a lift. */
    /* Looking at an elevator is not a request to board it. Unrelated
     * combatants should never abandon their current fight just because a
     * crowded corridor zeroed their input while they faced a lift. */
    if(dist<=56.0f && approach>0.30f)return qtrue;
    // NPCs with a real elevated navigation goal can aim at enemies sideways
    // while waiting beside a lift. Face-only gating was losing their queue
    // request on every combat turn (but only when the car is actually here).
    if(dist<=72.0f && self->NPC && self->NPC->goalEntity &&
       self->NPC->goalEntity->inuse &&
       fabsf(self->NPC->goalEntity->r.currentOrigin[2]-
             self->r.currentOrigin[2])>64.0f) return qtrue;
    if(dist<=90.0f && approach>0.62f)return qtrue;
    return dist<=OBP_LIFT_PROXIMITY_RANGE && face>0.65f && approach>0.25f;
}

/* Throttled acquisition of an UNMARKED nearby stopped platform. Keep the
 * candidate stable for at least one scan even if a collision stops this NPC.
 * A separately authored WAITFORFUNC hint still takes precedence. */
static int OBP_LiftFindEntrance(gentity_t *self,const usercmd_t *cmd)
{
    int n=self->s.number,best=-1;
    float bestScore=1.0e20f;
    if(level.time<obpLiftProbeNext[n]) {
        int old=obpLiftProbeMover[n]-1;
        if(old>=0 && old<level.num_entities &&
           OBP_LiftIsMover(&g_entities[old]) &&
           OBP_LiftStandingAtEntrance(self,cmd,&g_entities[old])) return old;
        return -1;
    }
    obpLiftProbeNext[n]=level.time+OBP_LIFT_PROXIMITY_SCAN_MS+(n%7)*19;
    obpLiftProbeMover[n]=0;
    OBP_LiftRefreshMovers();
    for(int k=0;k<obpLiftKnownCount;k++) {
        int i=obpLiftKnownMovers[k];
        gentity_t *lift=&g_entities[i];
        float dx,dy,score;
        if(!OBP_LiftIsMover(lift) ||
           !OBP_LiftStandingAtEntrance(self,cmd,lift))continue;
        dx=OBP_LiftDistanceXY(self->client->ps.origin,lift);
        dy=fabsf(self->client->ps.origin[2]+self->r.mins[2]-lift->r.absmax[2]);
        score=dx*dx+dy*dy*0.45f;
        if(score<bestScore){best=i;bestScore=score;}
    }
    if(best>=0) {
        obpLiftProbeMover[n]=best+1;
    }
    return best;
}

/* A multi-brush platform may have its walkable deck on a mover team
 * slave instead of on the team master. The player's groundEntityNum and the
 * down trace then name that slave. Both share the same mover trajectory; do
 * not reject the real deck solely because its entity number differs. */
static qboolean OBP_LiftIsCarDeckEntity(int entityNum, const gentity_t *m)
{
    const gentity_t *deck, *master, *deckMaster;
    if (!m) return qfalse;
    if(entityNum==m->s.number) return qtrue;
    if(entityNum<0 || entityNum>=level.num_entities) return qfalse;
    deck=&g_entities[entityNum];
    if(!deck->inuse || deck->s.eType!=ET_MOVER) return qfalse;
    master=m->teammaster ? m->teammaster : m;
    deckMaster=deck->teammaster ? deck->teammaster : deck;
    return deckMaster==master &&
        fabsf(deck->r.absmax[2]-m->r.absmax[2])<14.0f ? qtrue : qfalse;
}

static qboolean OBP_LiftOnCar(const gentity_t *actor, const gentity_t *m)
{
    float foot;
    vec3_t end;
    trace_t support;
    if (!actor || !actor->inuse || !actor->client || actor->health <= 0) return qfalse;
    foot = actor->client->ps.origin[2] + actor->r.mins[2];
    /* A stale groundEntityNum is NOT proof that the actor is safely aboard:
     * its hull may already overhang the shaft. Check the entire body before
     * accepting either the direct ground reference or the fallback trace. */
    if (fabsf(foot-m->r.absmax[2]) >= 17.0f ||
        actor->client->ps.origin[0]+actor->r.mins[0] <= m->r.absmin[0]+2 ||
        actor->client->ps.origin[0]+actor->r.maxs[0] >= m->r.absmax[0]-2 ||
        actor->client->ps.origin[1]+actor->r.mins[1] <= m->r.absmin[1]+2 ||
        actor->client->ps.origin[1]+actor->r.maxs[1] >= m->r.absmax[1]-2 ||
        fabsf(actor->client->ps.velocity[2]) >= 100.0f) return qfalse;
    if (OBP_LiftIsCarDeckEntity(actor->client->ps.groundEntityNum,m))
        return qtrue;
    // Near the rim, a player can have the right height but be supported by
    // WORLD outside the car. This geometric false positive previously made
    // NPCs "riders" while actually standing in the swept shaft boundary.
    // Verify an actual supporting mover brush when PMove grounding lags.
    VectorCopy(actor->client->ps.origin,end);
    end[2]-=fabsf(actor->r.mins[2])+30.0f;
    trap_Trace(&support,actor->client->ps.origin,NULL,NULL,end,
        actor->s.number,MASK_SOLID);
    return !support.startsolid && !support.allsolid &&
        OBP_LiftIsCarDeckEntity(support.entityNum,m) &&
        fabsf(support.endpos[2]-m->r.absmax[2])<15.0f;
}

static int OBP_LiftCapacity(const gentity_t *m, const gentity_t *actor)
{
    float x = (m->r.absmax[0]-m->r.absmin[0])*0.5f -
        fmaxf(fabsf(actor->r.mins[0]),fabsf(actor->r.maxs[0])) - 9.0f;
    float y = (m->r.absmax[1]-m->r.absmin[1])*0.5f -
        fmaxf(fabsf(actor->r.mins[1]),fabsf(actor->r.maxs[1])) - 9.0f;
    // Slots must be separated by at least one complete actor hull. Fixed
    // +/-18 slots caused wide NPCs to physically overlap at the centre,
    // keeping a supposedly admitted boarding party stuck on the rim.
    float needX=fmaxf(18.0f,
        fmaxf(fabsf(actor->r.mins[0]),fabsf(actor->r.maxs[0]))+2.0f);
    float needY=fmaxf(18.0f,
        fmaxf(fabsf(actor->r.mins[1]),fabsf(actor->r.maxs[1]))+2.0f);
    if (x >= needX && y >= needY) return 4;
    if (x >= needX || y >= needY) return 2;
    return 1;
}

static void OBP_LiftSlot(const gentity_t *m, const gentity_t *self, int slot, vec3_t dest)
{
    int capacity = OBP_LiftCapacity(m,self);
    dest[0] = (m->r.absmin[0]+m->r.absmax[0])*0.5f;
    dest[1] = (m->r.absmin[1]+m->r.absmax[1])*0.5f;
    dest[2] = m->r.absmax[2] - self->r.mins[2] + 1.0f;
    {
        float spreadX=fmaxf(18.0f,fmaxf(fabsf(self->r.mins[0]),
            fabsf(self->r.maxs[0]))+2.0f);
        float spreadY=fmaxf(18.0f,fmaxf(fabsf(self->r.mins[1]),
            fabsf(self->r.maxs[1]))+2.0f);
        if (capacity==4) {
            dest[0] += (slot & 1) ? spreadX : -spreadX;
            dest[1] += (slot & 2) ? spreadY : -spreadY;
        } else if (capacity==2) {
            float availX=(m->r.absmax[0]-m->r.absmin[0])*0.5f-
                fmaxf(fabsf(self->r.mins[0]),fabsf(self->r.maxs[0]))-9.0f;
            if (availX>=spreadX)
                dest[0] += (slot & 1) ? spreadX : -spreadX;
            else dest[1] += (slot & 1) ? spreadY : -spreadY;
        }
    }
}

/* R191: a brush bounding box is not a walkable deck. Rounded platforms,
 * cutouts and railings can leave the nearest nominal slot unsupported or
 * obstructed. Prove a standing hull and its supporting footprint before
 * reserving it; do not make a passenger spend its whole turn on a bad slot. */
static qboolean OBP_LiftSlotSupported(const gentity_t *m,
    const gentity_t *self,const vec3_t slot)
{
    trace_t hit;
    vec3_t top,bottom;
    /* Admission and completion use the same inner border. A hull that fits
     * the brush but cannot fit this safe interior must not reserve a slot it
     * can never finish boarding. */
    for(int k=0;k<2;k++)
        if(slot[k]+self->r.mins[k]<=m->r.absmin[k]+2.0f ||
           slot[k]+self->r.maxs[k]>=m->r.absmax[k]-2.0f)
            return qfalse;
    trap_Trace(&hit,slot,self->r.mins,self->r.maxs,slot,
        self->s.number,MASK_SOLID|CONTENTS_BOTCLIP);
    if(hit.startsolid || hit.allsolid) return qfalse;
    for(int k=0;k<5;k++) {
        VectorCopy(slot,top);
        if(k) {
            top[0]+=(k&1)?self->r.mins[0]+1.0f:self->r.maxs[0]-1.0f;
            top[1]+=(k&2)?self->r.mins[1]+1.0f:self->r.maxs[1]-1.0f;
        }
        top[2]=m->r.absmax[2]+12.0f;
        VectorCopy(top,bottom);bottom[2]=m->r.absmax[2]-16.0f;
        trap_Trace(&hit,top,NULL,NULL,bottom,self->s.number,
            MASK_SOLID|CONTENTS_BOTCLIP);
        if(hit.startsolid || hit.allsolid || hit.fraction>=1.0f ||
           !OBP_LiftIsCarDeckEntity(hit.entityNum,m) ||
           hit.plane.normal[2]<0.70f ||
           fabsf(hit.endpos[2]-m->r.absmax[2])>12.0f)
            return qfalse;
    }
    return qtrue;
}

/* R191: centre a passenger using the actual free hull clearance. A fixed
 * 10/11-unit arrival radius can be wider than a small car's entire safe
 * interior. Counter horizontal momentum as the passenger reaches its slot
 * so a fast boarding step does not coast across the opposite border. */
static void OBP_LiftSettleOnCar(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,const vec3_t slot)
{
    vec3_t error,steer;
    float clearance=99999.0f,arrival,speed;
    for(int k=0;k<2;k++) {
        clearance=fminf(clearance,slot[k]+self->r.mins[k]-m->r.absmin[k]-2.0f);
        clearance=fminf(clearance,m->r.absmax[k]-slot[k]-self->r.maxs[k]-2.0f);
    }
    arrival=Com_Clamp(0.5f,6.0f,clearance*0.25f);
    VectorSubtract(slot,self->client->ps.origin,error);error[2]=0;
    speed=self->client->ps.velocity[0]*self->client->ps.velocity[0]+
        self->client->ps.velocity[1]*self->client->ps.velocity[1];
    if(VectorLengthSquared(error)<=arrival*arrival && speed<12.0f*12.0f &&
       OBP_LiftOnCar(self,m)) {
        cmd->forwardmove=cmd->rightmove=0;
        return;
    }
    VectorScale(error,4.0f,steer);
    steer[0]-=0.5f*self->client->ps.velocity[0];
    steer[1]-=0.5f*self->client->ps.velocity[1];
    speed=VectorLength(steer);
    if(speed<0.05f)cmd->forwardmove=cmd->rightmove=0;
    else {
        G_TrafficSetMove(self,cmd,steer,fminf(110.0f,speed));
        /* Traffic walking has a 15% minimum command. Settling needs smaller
         * corrections on tiny decks, without changing ordinary queue flow. */
        if(self->client->ps.speed>0 && speed<0.15f*self->client->ps.speed) {
            float scale=speed/(0.15f*self->client->ps.speed);
            cmd->forwardmove=(signed char)roundf(cmd->forwardmove*scale);
            cmd->rightmove=(signed char)roundf(cmd->rightmove*scale);
        }
    }
}

static qboolean OBP_LiftWorldStep(const gentity_t *self, const vec3_t direction,
    float distance, int forbiddenMover)
{
    trace_t tr;
    vec3_t end, floor, mins;
    VectorCopy(self->r.mins, mins);
    mins[2] = fminf(mins[2]+STEPSIZE, self->r.maxs[2]);
    VectorMA(self->client->ps.origin, distance, direction, end);
    trap_Trace(&tr,self->client->ps.origin,mins,self->r.maxs,end,
        self->s.number,MASK_SOLID|CONTENTS_BOTCLIP);
    if (tr.startsolid || tr.allsolid || tr.fraction < 0.97f) return qfalse;
    VectorCopy(end,floor); floor[2] -= STEPSIZE*3 + 28.0f;
    trap_Trace(&tr,end,mins,self->r.maxs,floor,
        self->s.number,MASK_SOLID|CONTENTS_BOTCLIP);
    // Trace fraction alone is insufficient: a floor 70 units below is NOT
    // a safe step (and was incorrectly accepted at the side of a shaft).
    return !tr.startsolid && !tr.allsolid && tr.fraction < 1.0f &&
        tr.plane.normal[2] > 0.67f && tr.entityNum != forbiddenMover &&
        fabsf(tr.endpos[2]-self->client->ps.origin[2]) <= STEPSIZE*2+9.0f;
}

static qboolean OBP_LiftMove(gentity_t *self,usercmd_t *cmd, const vec3_t target,
    int forbiddenMover, float velocity)
{
    vec3_t dir;
    float length;
    VectorSubtract(target,self->client->ps.origin,dir); dir[2] = 0;
    length = VectorNormalize(dir);
    if (length < 11.0f) { cmd->forwardmove=cmd->rightmove=0; return qtrue; }
    // The floor/wall probe is mandatory. A body-clear trace may otherwise
    // steer a queued bot onto the car or into an unguarded shaft.
    if (!OBP_LiftWorldStep(self,dir,fminf(20.0f,length),forbiddenMover)) {
        cmd->forwardmove=cmd->rightmove=0; return qfalse;
    }
    G_TrafficSetMove(self,cmd,dir,velocity);
    return qtrue;
}

static void OBP_LiftCount(const gentity_t *m, int selfNumber,
    int *occupied, int used[OBP_LIFT_RIDERS])
{
    obpLiftOccupancy_t *cache;
    int moverNum=m->s.number;
    if (moverNum<0 || moverNum>=MAX_GENTITIES) {
        *occupied=0;
        for(int k=0;k<OBP_LIFT_RIDERS;k++)used[k]=0;
        return;
    }
    cache=&obpLiftOccupancy[moverNum];
    if(cache->checkedAt==level.time && cache->epoch==obpLiftOccupancyEpoch[moverNum]) {
        /* Cached totals include the caller, which must not count itself.
         * Its current reservation/rider is removed below if present. */
        *occupied=cache->occupied;
        for(int k=0;k<OBP_LIFT_RIDERS;k++)used[k]=cache->used[k];
        if(selfNumber>=0 && selfNumber<level.num_entities) {
            const gentity_t *self=&g_entities[selfNumber];
            const obpLiftActor_t *state=&obpLiftActors[selfNumber];
            if(OBP_LiftSameActor(state,self) && state->moverPlusOne==moverNum+1 &&
               (state->phase==OBP_LIFT_BOARD || state->phase==OBP_LIFT_RIDE ||
                state->phase==OBP_LIFT_EXIT) &&
               (state->reserveUntil>level.time || OBP_LiftOnCar(self,m))) {
                if(*occupied>0)--*occupied;
                /* Keep a second occupant's claim if two bodies temporarily
                 * overlap one slot; a boolean reset would admit a third. */
                if (used[state->slot%OBP_LIFT_RIDERS]>0)
                    --used[state->slot%OBP_LIFT_RIDERS];
            }
        }
        return;
    }
    /* Store all passengers, including the caller. Callers must never be
     * counted twice when the cache is reused by later actors this tick. */
    cache->occupied=0;
    memset(cache->used,0,sizeof(cache->used));
    for (int j=0;j<level.num_entities;j++) {
        gentity_t *actor = &g_entities[j];
        obpLiftActor_t *state = &obpLiftActors[j];
        qboolean on, reserved;
        if (!actor->inuse || !actor->client || actor->health<=0) continue;
        reserved = OBP_LiftSameActor(state,actor) &&
            state->phase==OBP_LIFT_BOARD && state->moverPlusOne==m->s.number+1 &&
            state->reserveUntil>level.time && state->lastRun>=level.time-1100;
        /* In a 512-shooter battle, most actors are nowhere near this car.
         * Cull them before the potentially expensive downward support trace. */
        if (!reserved &&
            (actor->client->ps.origin[0]<m->r.absmin[0]-64.0f ||
             actor->client->ps.origin[0]>m->r.absmax[0]+64.0f ||
             actor->client->ps.origin[1]<m->r.absmin[1]-64.0f ||
             actor->client->ps.origin[1]>m->r.absmax[1]+64.0f ||
             fabsf(actor->client->ps.origin[2]+actor->r.mins[2]-m->r.absmax[2])>75.0f))
            continue;
        on = OBP_LiftOnCar(actor,m);
        if (!on && !reserved) continue;
        ++cache->occupied;
        if (reserved || (on && OBP_LiftSameActor(state,actor) &&
            (state->phase==OBP_LIFT_RIDE || state->phase==OBP_LIFT_EXIT) &&
            state->moverPlusOne==m->s.number+1)) {
            ++cache->used[state->slot % OBP_LIFT_RIDERS];
        } else if (on) {
            // Unmanaged human/rider: reserve its nearest geometric position.
            float bestD = 99999999.0f;
            int best = 0;
            for (int k=0;k<OBP_LiftCapacity(m,actor);k++) {
                vec3_t position;
                float d;
                OBP_LiftSlot(m,actor,k,position);
                d=DistanceSquared(actor->r.currentOrigin,position);
                if (d<bestD) { bestD=d; best=k; }
            }
            ++cache->used[best];
        }
    }
    cache->checkedAt=level.time;
    cache->epoch=obpLiftOccupancyEpoch[moverNum];
    *occupied=cache->occupied;
    for(int k=0;k<OBP_LIFT_RIDERS;k++)used[k]=cache->used[k];
    if(selfNumber>=0 && selfNumber<level.num_entities) {
        const gentity_t *self=&g_entities[selfNumber];
        const obpLiftActor_t *state=&obpLiftActors[selfNumber];
        if(OBP_LiftSameActor(state,self) && state->moverPlusOne==moverNum+1 &&
           (state->phase==OBP_LIFT_BOARD || state->phase==OBP_LIFT_RIDE ||
            state->phase==OBP_LIFT_EXIT) &&
           (state->reserveUntil>level.time || OBP_LiftOnCar(self,m))) {
            if(*occupied>0)--*occupied;
            /* Keep a second occupant's claim if two bodies temporarily
                 * overlap one slot; a boolean reset would admit a third. */
                if (used[state->slot%OBP_LIFT_RIDERS]>0)
                    --used[state->slot%OBP_LIFT_RIDERS];
        }
    }
}

/* A physical boarding reservation is a promise to keep the car at this
 * stop briefly. Do not wait for the first rider to touch the automatic
 * centre trigger and then depart with the rest of the party still outside.
 * Called by g_mover.c only on departure decisions, not every bot frame. */
qboolean G_AILiftHasBoardingPassengers(const gentity_t *m)
{
    if(!m || !OBP_LiftIsMover(m) || !OBP_LiftStopped(m)) return qfalse;
    OBP_LiftMapCheck();
    for(int i=0;i<level.num_entities;i++) {
        const obpLiftActor_t *a=&obpLiftActors[i];
        const gentity_t *r=&g_entities[i];
        if(a->moverPlusOne!=m->s.number+1 ||
           a->phase!=OBP_LIFT_BOARD ||
           a->reserveUntil<=level.time ||
           level.time-a->boardSince>OBP_LIFT_BOARD_DEPARTURE_HOLD_MS ||
           a->lastRun<level.time-1100 ||
           !OBP_LiftSameActor(a,r) ||
           !r->inuse || !r->client || r->health<=0 ||
           /* Rim contact alone must not release a reserved departure hold:
            * the trailing half of the actor can still be on the landing. */
           OBP_LiftOnCar(r,m) ||
           !OBP_LiftBoardableHeight(m->r.absmax[2],a->floorZ))
            continue;
        if(a->phase==OBP_LIFT_BOARD && a->reserveUntil>level.time &&
           level.time-a->boardSince<=OBP_LIFT_BOARD_DEPARTURE_HOLD_MS)
            return qtrue;
        /* R188: a WAIT queue does not own the platform motor. The previous
         * WAIT branch renewed a departure hold forever as arrivals rotated,
         * leaving both riders and a huge outer crowd stationary. Only a
         * currently admitted BOARD reservation holds departure, and it has
         * a fixed absolute deadline. EXIT has its own separate safety hold. */
    }
    return qfalse;
}

/* R190: a lift admits only one *approaching* actor per landing at a time.
 * Reserving four different interior slots did not reserve four distinct
 * doorways: the approaching bodies collided at the same lip. A rider already
 * on the deck does not monopolise entry, and actors at a different floor do
 * not block boarding here. No extra per-frame mover/entity scan is needed:
 * this is called only by at most two queued waiters for this car. */
static qboolean OBP_LiftBoardingLaneBusy(const gentity_t *m,
    const gentity_t *self, float floorZ)
{
    for (int i=0;i<level.num_entities;i++) {
        const obpLiftActor_t *b=&obpLiftActors[i];
        const gentity_t *actor=&g_entities[i];
        if (actor==self || b->moverPlusOne!=m->s.number+1 ||
            b->phase!=OBP_LIFT_BOARD || b->reserveUntil<=level.time ||
            b->lastRun<level.time-1100 ||
            level.time-b->boardSince>OBP_LIFT_BOARD_TIMEOUT ||
            fabsf(b->floorZ-floorZ)>54.0f ||
            !OBP_LiftSameActor(b,actor)) continue;
        if (!OBP_LiftOnCar(actor,m)) return qtrue;
    }
    return qfalse;
}

static void OBP_LiftResetActor(obpLiftActor_t *s)
{
    int retry = s->retryUntil;
    gclient_t *client=s->client;
    gNPC_t *npc=s->npc;
    int generation=s->generation,spawnCount=s->spawnCount;
    memset(s,0,sizeof(*s));
    s->retryUntil=retry;
    s->client=client;
    s->npc=npc;
    s->generation=generation;
    s->spawnCount=spawnCount;
}

/* Select a reachable world-supported waiting bay, not a point across the
 * platform or an adjacent cliff. The car and shaft footprint must stay empty.
 * The bay is stable once chosen; try alternative sides when it is obstructed. */
/* A full, continuously supported world-floor path to the waiting bay.
 * The old 20-unit probe allowed a distant bay across a missing corner of
 * the shaft: the actor then walked into the rim and waited forever. */
static qboolean OBP_LiftQueuePath(gentity_t *self,const gentity_t *m,
    const vec3_t target)
{
    vec3_t here,delta,direction,endpoint;
    VectorCopy(self->client->ps.origin,here);
    VectorSubtract(target,here,delta);delta[2]=0;
    float length=VectorNormalize(delta);
    if (length>240.0f) return qfalse;
    if (length<10.0f) return qtrue;
    VectorCopy(delta,direction);
    for (int step=0;step<3 && length>0.0f;step++) {
        const float span=fminf(80.0f,length);
        if (!G_FindGroundPathAt(self,here,direction,span,STEPSIZE*2,endpoint))
            return qfalse;
        /* A path which cuts through the moving car is not a world waiting
         * bay. Real boarding is owned exclusively by the BOARD state. */
        if (endpoint[0]>m->r.absmin[0]-self->r.maxs[0]-2 &&
            endpoint[0]<m->r.absmax[0]-self->r.mins[0]+2 &&
            endpoint[1]>m->r.absmin[1]-self->r.maxs[1]-2 &&
            endpoint[1]<m->r.absmax[1]-self->r.mins[1]+2)
            return qfalse;
        VectorCopy(endpoint,here);
        length-=span;
    }
    return length<=1.0f;
}

static qboolean OBP_LiftQueuePlace(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,obpLiftActor_t *s,int rank)
{
    const float centreX=0.5f*(m->r.absmin[0]+m->r.absmax[0]);
    const float centreY=0.5f*(m->r.absmin[1]+m->r.absmax[1]);
    const float rx=0.5f*(m->r.absmax[0]-m->r.absmin[0]);
    const float ry=0.5f*(m->r.absmax[1]-m->r.absmin[1]);
    vec3_t options[4],target,fromCar,selected={0,0,0};
    float best=-9999999.0f;
    int chosen=-1;
    /* A small queue is offset from the doorway. Later arrivals detour rather
     * than being stacked atop the same two waiting coordinates. */
    const int row=rank/2;
    const float spread=(rank&1)?40.0f:-40.0f;
    VectorSet(options[0],1,0,0);
    VectorSet(options[1],-1,0,0);
    VectorSet(options[2],0,1,0);
    VectorSet(options[3],0,-1,0);
    VectorSet(fromCar,self->client->ps.origin[0]-centreX,
        self->client->ps.origin[1]-centreY,0);
    if(VectorNormalize(fromCar)<0.01f) {
        VectorCopy(s->approach,fromCar);
        if(VectorNormalize(fromCar)<0.01f)VectorSet(fromCar,1,0,0);
    }
    /* Cache successful geometry briefly. Bodies may move every frame; the
     * actual issued command is still step-checked on each invocation. */
    if(s->queueRank==rank && s->queuePointIndex &&
       s->queueCheckedAt>level.time &&
       DistanceSquared(self->client->ps.origin,s->queueProbeOrigin)<56.0f*56.0f)
        return OBP_LiftMove(self,cmd,s->queueTarget,m->s.number,125.0f);
    for (int k=0;k<4;k++) {
        vec3_t lateral,step;
        float extent=(k<2)?rx:ry;
        if (DotProduct(fromCar,options[k])<0.12f) continue;
        VectorSet(lateral,-options[k][1],options[k][0],0);
        VectorSet(target,centreX,centreY,self->client->ps.origin[2]);
        VectorMA(target,extent+70.0f+row*40.0f,options[k],target);
        VectorMA(target,spread,lateral,target);
        VectorSubtract(target,self->client->ps.origin,step);step[2]=0;
        if (VectorNormalize(step)<0.01f) continue;
        /* A floor-checked target, not merely a 20-unit initial step. */
        if (!OBP_LiftQueuePath(self,m,target)) continue;
        float score=-DistanceSquared(target,self->client->ps.origin)*0.003f+
            DotProduct(options[k],s->approach)*80.0f;
        if(k==s->queuePointIndex-1)score+=110.0f;
        if(score>best) {best=score;chosen=k;VectorCopy(target,selected);}
    }
    s->queueCheckedAt=level.time+OBP_LIFT_QUEUE_CHECK_MS+(self->s.number&63);
    if(chosen<0) {
        s->queuePointIndex=0;
        cmd->forwardmove=cmd->rightmove=0;
        return qfalse;
    }
    s->queuePointIndex=chosen+1;
    s->queueRank=rank;
    VectorCopy(selected,s->queueTarget);
    VectorCopy(self->client->ps.origin,s->queueProbeOrigin);
    return OBP_LiftMove(self,cmd,selected,m->s.number,125.0f);
}

/* R191: prove one continuous boarding corridor on actual collision surfaces.
 * A short seam may join the landing to this stopped car, including a cutout
 * inside its broad-phase box. Build walking momentum on supported ground
 * before takeoff; jumping from a standstill far back on the landing does not
 * carry the player hull across the seam with ordinary Pmove air acceleration. */
static qboolean OBP_LiftCrossLip(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,const vec3_t slot)
{
    vec3_t dir,top,bottom,upper,mins;
    trace_t tr;
    const float foot=self->client->ps.origin[2]+self->r.mins[2];
    const float rise=m->r.absmax[2]-foot;
    const float hull=fmaxf(fmaxf(fabsf(self->r.mins[0]),fabsf(self->r.maxs[0])),
        fmaxf(fabsf(self->r.mins[1]),fabsf(self->r.maxs[1])));
    const float distance=OBP_LiftDistanceXY(self->client->ps.origin,m);
    const qboolean airborne=self->client->ps.groundEntityNum==ENTITYNUM_NONE;
    qboolean seamNeedsJump=qfalse;
    float travel;

    if(!OBP_LiftStopped(m) || distance>hull+94.0f)
        return qfalse;
    if (airborne) {
        /* Keep the BOARD command through the jump arc; current foot height
         * rises above the deck while airborne and must NOT be tested against
         * the ground-only 52-unit step-up rule each frame. */
        if (foot>m->r.absmax[2]+115.0f ||
            foot<m->r.absmax[2]-OBP_LIFT_MAX_RISE-22.0f ||
            self->client->ps.velocity[2]<-290.0f)
            return qfalse;
    } else if(!OBP_LiftBoardableHeight(m->r.absmax[2],foot))
        return qfalse;

    /* Point trace confirms a genuine, walkable platform top.  A decorative
     * grill, an absent car or a shaft world floor cannot authorize movement. */
    VectorCopy(slot,top);
    top[2]=m->r.absmax[2]+40.0f;
    VectorCopy(top,bottom); bottom[2]=m->r.absmax[2]-40.0f;
    trap_Trace(&tr,top,NULL,NULL,bottom,self->s.number,
        MASK_SOLID|CONTENTS_BOTCLIP);
    if(tr.startsolid || tr.allsolid || tr.fraction>=1.0f ||
       !OBP_LiftIsCarDeckEntity(tr.entityNum,m) || tr.plane.normal[2]<0.70f ||
       fabsf(tr.endpos[2]-m->r.absmax[2])>12.0f)
        return qfalse;

    VectorSubtract(slot,self->client->ps.origin,dir); dir[2]=0;
    travel=VectorNormalize(dir);
    if(travel<8.0f) {
        /* Close to an interior slot is NOT the same as physically riding.
         * If the hull is still on the landing lip, report a blocked step so
         * the finite BOARD timeout and alternate-edge recovery remain live. */
        cmd->forwardmove=cmd->rightmove=0;
        return OBP_LiftOnCar(self,m);
    }

    if(!airborne) {
        qboolean seenCar=qfalse, seamClosed=qfalse;
        float gapStart=-1.0f, firstCar=-1.0f;
        /* Eight-unit samples bound a seam conservatively: the two uncertain
         * edge intervals count toward the 64-unit maximum. Check INSIDE the
         * AABB as well. A bounding box can contain a large empty notch. */
        for(float d=0.0f;;d=fminf(d+8.0f,travel)) {
            vec3_t sample,drop;
            qboolean support,carSupport;
            VectorMA(self->client->ps.origin,d,dir,sample);
            sample[2]=fmaxf(foot,m->r.absmax[2])+26.0f;
            VectorCopy(sample,drop); drop[2]=foot-84.0f;
            trap_Trace(&tr,sample,NULL,NULL,drop,self->s.number,
                MASK_SOLID|CONTENTS_BOTCLIP);
            if(tr.startsolid || tr.allsolid ||
               (tr.fraction<1.0f &&
                (tr.plane.normal[2]<0.65f || (tr.contents&CONTENTS_BOTCLIP))))
                return qfalse;
            carSupport=tr.fraction<1.0f &&
                OBP_LiftIsCarDeckEntity(tr.entityNum,m) &&
                fabsf(tr.endpos[2]-m->r.absmax[2])<12.0f;
            support=carSupport || (tr.fraction<1.0f &&
                fabsf(tr.endpos[2]-foot)<=STEPSIZE+12.0f);
            if(!support) {
                /* The only permitted gap ends on this car. Interior holes,
                 * a second gap, and an unrelated pit remain hard vetoes. */
                if(seenCar || seamClosed)return qfalse;
                if(gapStart<0.0f)gapStart=fmaxf(0.0f,d-8.0f);
                if(d-gapStart>64.0f)return qfalse;
            } else if(carSupport) {
                if(firstCar<0.0f)firstCar=d;
                if(gapStart>=0.0f && !seamClosed) {
                    if(d-gapStart>64.0f)return qfalse;
                    seamClosed=qtrue;
                }
                seenCar=qtrue;
            } else if(gapStart>=0.0f || seenCar) {
                return qfalse;
            }
            if(d>=travel)break;
        }
        if(!seenCar || (gapStart>=0.0f && !seamClosed))return qfalse;
        /* Move along the supported runway first, then jump near its actual
         * edge. The current WORLD contact is also valid when the centre has
         * just overhung the edge and the rear of the hull remains grounded. */
        seamNeedsJump=gapStart>=0.0f && gapStart<=8.0f;
        cmd->upmove=(seamNeedsJump ||
            (gapStart<0.0f && rise>STEPSIZE-4.0f && firstCar<=hull+8.0f))?127:0;
    }

    /* Check a short raised sweep for an ordinary WORLD wall. The car's own
     * climbable rim is not a wall; the engine's real player/body physics
     * still decides the actual contact and step/jump. */
    VectorCopy(self->r.mins,mins);
    mins[2]=fminf(mins[2]+STEPSIZE,self->r.maxs[2]);
    VectorMA(self->client->ps.origin,fminf(18.0f,travel),dir,upper);
    trap_Trace(&tr,self->client->ps.origin,mins,self->r.maxs,
        upper,self->s.number,MASK_SOLID|CONTENTS_BOTCLIP);
    if((tr.startsolid || tr.allsolid || tr.fraction<0.85f) &&
       !OBP_LiftIsCarDeckEntity(tr.entityNum,m))
        return qfalse;

    G_TrafficSetMove(self,cmd,dir,185.0f);
    if((self->r.svFlags&SVF_BOT) && self->client->ps.speed<90 &&
       self->client->ps.pm_type==PM_NORMAL) {
        self->client->ps.speed=250;
        self->client->ps.basespeed=250;
    }
    return qtrue;
}

/* Approach the centre of one platform EDGE before the assigned interior slot.
 * The previous straight-line diagonal could enter the shaft beside the car.
 * Both legs use the same short supported-step check as ordinary navigation. */
static qboolean OBP_LiftBoardStep(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,obpLiftActor_t *s)
{
    vec3_t slot,entry,side,relative;
    float foot=self->client->ps.origin[2]+self->r.mins[2];
    float cx=0.5f*(m->r.absmin[0]+m->r.absmax[0]);
    float cy=0.5f*(m->r.absmin[1]+m->r.absmax[1]);
    float botWidth=fmaxf(fabsf(self->r.mins[0]),fabsf(self->r.maxs[0]));
    float botDepth=fmaxf(fabsf(self->r.mins[1]),fabsf(self->r.maxs[1]));
    int edge=s->edge;
    if(!OBP_LiftStopped(m) ||
       (self->client->ps.groundEntityNum==ENTITYNUM_NONE ?
        (s->phase!=OBP_LIFT_BOARD ||
         !OBP_LiftBoardableHeight(m->r.absmax[2],s->floorZ) ||
         foot>m->r.absmax[2]+115.0f) :
        !OBP_LiftBoardableHeight(m->r.absmax[2],foot)))
        return qfalse;
    OBP_LiftSlot(m,self,s->slot,slot);
    if(OBP_LiftOnCar(self,m)) {
        VectorSubtract(slot,self->client->ps.origin,side);side[2]=0;
        if(VectorNormalize(side)<0.01f) cmd->forwardmove=cmd->rightmove=0;
        else G_TrafficSetMove(self,cmd,side,115.0f);
        return qtrue;
    }
    /* Preserve the real jump arc once Pmove leaves the world floor. The
     * world-floor alignment proof is valid only before takeoff. */
    if(self->client->ps.groundEntityNum==ENTITYNUM_NONE || s->boardCrossing)
        return OBP_LiftCrossLip(self,cmd,m,slot);
    /* Every admitted actor uses the SAME physical lane protocol. Do not cut
     * diagonally across a shaft corner toward a convenient interior slot:
     * first reach a proved world-supported point outside a single car edge,
     * then cross that edge onto the stopped deck. A partially boarded actor
     * may continue toward its slot without being sent back off the car. */
    if (self->client->ps.origin[0]>=m->r.absmin[0] &&
        self->client->ps.origin[0]<=m->r.absmax[0] &&
        self->client->ps.origin[1]>=m->r.absmin[1] &&
        self->client->ps.origin[1]<=m->r.absmax[1] &&
        OBP_LiftDistanceXY(self->client->ps.origin,m)<0.01f)
        return OBP_LiftCrossLip(self,cmd,m,slot);
    if(!edge) {
        VectorSet(relative,self->client->ps.origin[0]-cx,
            self->client->ps.origin[1]-cy,0);
        if(fabsf(relative[0])/(botWidth+0.5f*(m->r.absmax[0]-m->r.absmin[0])) >=
           fabsf(relative[1])/(botDepth+0.5f*(m->r.absmax[1]-m->r.absmin[1])))
            edge=relative[0]>=0.0f?1:2;
        else edge=relative[1]>=0.0f?3:4;
        s->edge=edge;
    }
    /* R191: align on the landing the actor actually occupies. The old
     * hull+9 staging coordinate could lie over the shaft seam. Requiring a
     * world-floor path to it prevented reaching CrossLip's verified jump,
     * so no passenger could board even an otherwise reachable stopped car. */
    VectorCopy(self->client->ps.origin,entry);
    if(edge<=2) {
        entry[1]=Com_Clamp(m->r.absmin[1]-self->r.mins[1]+6.0f,
                           m->r.absmax[1]-self->r.maxs[1]-6.0f,slot[1]);
    } else {
        entry[0]=Com_Clamp(m->r.absmin[0]-self->r.mins[0]+6.0f,
                           m->r.absmax[0]-self->r.maxs[0]-6.0f,slot[0]);
    }
    /* A whole hull must fit across this edge; proximity to a central slot
     * alone permits a diagonal shortcut across an unsupported corner. Once
     * aligned, CrossLip owns the complete landing-to-car corridor, including
     * a bounded seam. Never demand a WORLD-only step into that seam first. */
    if (self->client->ps.origin[edge<=2?1:0]+self->r.mins[edge<=2?1:0]>
            m->r.absmin[edge<=2?1:0]+2.0f &&
        self->client->ps.origin[edge<=2?1:0]+self->r.maxs[edge<=2?1:0]<
            m->r.absmax[edge<=2?1:0]-2.0f &&
        fabsf(self->client->ps.origin[edge<=2?1:0]-
              entry[edge<=2?1:0])<=
        12.0f) {
        if (OBP_LiftDistanceXY(self->client->ps.origin,m)<=
            fmaxf(botWidth,botDepth)+94.0f) {
            if (!OBP_LiftCrossLip(self,cmd,m,slot)) return qfalse;
            s->boardCrossing=1;
            /* On a flush deck the PMove hull sometimes presses against the
             * platform's vertical face. A normal, floor-checked short hop
             * clears that lip after observed physical stagnation. */
            if (self->client->ps.groundEntityNum==ENTITYNUM_WORLD &&
                level.time-s->progressTime>600 && cmd->upmove==0)
                cmd->upmove=127;
            return qtrue;
        }
        /* Still well back from the car: advance only a supported local
         * segment. The final seam is handled on a later invocation. */
        if(edge<=2)
            entry[0]+=(edge==1?-24.0f:24.0f);
        else entry[1]+=(edge==3?-24.0f:24.0f);
    }
    VectorSubtract(entry,self->client->ps.origin,side);side[2]=0;
    if(VectorLengthSquared(side)>12.0f*12.0f) {
        /* Validate the COMPLETE approach, not the first 20-unit step. The
         * ordinary world-only solver forbids crossing the absent car or a
         * nearby shaft while aligning to the edge. */
        if (!OBP_LiftQueuePath(self,m,entry)) return qfalse;
        return OBP_LiftMove(self,cmd,entry,m->s.number,185.0f);
    }
    return qfalse;
}

/* When a reserved passenger stops at the lip, clear the actual blocking
 * BODY rather than repeatedly picking a different slot on the same doorway.
 * A WAIT actor cannot answer the ordinary crowd request because the final
 * lift controller owns its command; give it a separate short, supported
 * clearance instruction instead. Never displace riders or other boarders. */
static void OBP_LiftRequestBoardingClearance(gentity_t *self,
    const gentity_t *m,obpLiftActor_t *s)
{
    int n=self->s.number;
    vec3_t slot,aim,end,away;
    trace_t hit;
    if(s->nextBoardBlockProbe>level.time ||
       level.time-s->progressTime<550) return;
    s->nextBoardBlockProbe=level.time+275+(n%7)*17;
    OBP_LiftSlot(m,self,s->slot,slot);
    VectorSubtract(slot,self->client->ps.origin,aim);aim[2]=0;
    if(VectorNormalize(aim)<0.01f) return;
    VectorMA(self->client->ps.origin,58.0f,aim,end);
    trap_Trace(&hit,self->client->ps.origin,self->r.mins,self->r.maxs,
        end,n,CONTENTS_BODY);
    if(hit.entityNum<0 || hit.entityNum>=level.num_entities ||
       hit.entityNum==n) return;
    gentity_t *blocker=&g_entities[hit.entityNum];
    if(!blocker->inuse || !blocker->client || blocker->health<=0 ||
       OBP_LiftOnCar(blocker,m)) return;
    obpLiftActor_t *b=&obpLiftActors[hit.entityNum];
    if(OBP_LiftSameActor(b,blocker) && b->moverPlusOne==m->s.number+1 &&
       (b->phase==OBP_LIFT_BOARD || b->phase==OBP_LIFT_RIDE ||
        b->phase==OBP_LIFT_EXIT))return;
    G_CrowdRequestYield(blocker,aim,2,self->client->ps.origin);
    if(!OBP_LiftSameActor(b,blocker) || b->moverPlusOne!=m->s.number+1 ||
       b->phase!=OBP_LIFT_WAIT) return;
    VectorSet(away,blocker->client->ps.origin[0]-
        0.5f*(m->r.absmin[0]+m->r.absmax[0]),
        blocker->client->ps.origin[1]-
        0.5f*(m->r.absmin[1]+m->r.absmax[1]),0);
    if(VectorNormalize(away)<0.1f)VectorNegate(aim,away);
    VectorCopy(away,b->boardYieldAway);
    b->boardYieldUntil=level.time+1050;
}

/* The current BOARD actor owns the entrance. Yielding WAIT actors step only
 * onto a proved stationary world floor and are released automatically after
 * a finite interval, even if an alternate aisle is blocked by other bodies. */
static qboolean OBP_LiftYieldBoardingLane(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,obpLiftActor_t *s)
{
    if(s->phase!=OBP_LIFT_WAIT || s->boardYieldUntil<=level.time ||
       self->client->ps.groundEntityNum!=ENTITYNUM_WORLD ||
       OBP_LiftOnCar(self,m)) return qfalse;
    vec3_t direction,side,choice;
    if(VectorNormalize2(s->boardYieldAway,direction)<0.1f) return qfalse;
    VectorSet(side,-direction[1],direction[0],0);
    for(int k=0;k<5;k++) {
        if(k==0)VectorCopy(direction,choice);
        else if(k==1)VectorAdd(direction,side,choice);
        else if(k==2)VectorSubtract(direction,side,choice);
        else if(k==3)VectorCopy(side,choice);
        else VectorNegate(side,choice);
        if(VectorNormalize(choice)<0.01f ||
           !OBP_LiftWorldStep(self,choice,24.0f,m->s.number))continue;
        vec3_t goal;
        VectorMA(self->client->ps.origin,85.0f,choice,goal);
        goal[2]=self->client->ps.origin[2];
        cmd->upmove=0;
        if(OBP_LiftMove(self,cmd,goal,m->s.number,170.0f))return qtrue;
    }
    /* Do not shove the waiter toward the active passenger's entry lane. */
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    return qtrue;
}

/* A world-grounded actor inside the shaft while the car is elsewhere blocks
 * the moving platform. Evacuate in a tested direction, before queueing. */
static qboolean OBP_LiftEvacuateShaft(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,qboolean admittedToBoard)
{
    vec3_t directions[4],target,delta;
    float foot=self->client->ps.origin[2]+self->r.mins[2];
    float best=999999.0f;
    int choice=-1;
    if(self->client->ps.groundEntityNum==ENTITYNUM_NONE ||
       self->client->ps.groundEntityNum==m->s.number ||
       OBP_LiftOnCar(self,m) ||
       // Admitted BOARD actors may cross the platform boundary at this stop;
       // anyone else standing on WORLD inside the car footprint is a shaft
       // obstruction, even when the lift happens to be aligned with this floor.
       (OBP_LiftStopped(m) && fabsf(foot-m->r.absmax[2])<54.0f &&
        (admittedToBoard || OBP_LiftDistanceXY(self->client->ps.origin,m)>1.0f)) ||
       self->client->ps.origin[0]<m->r.absmin[0]-26 ||
       self->client->ps.origin[0]>m->r.absmax[0]+26 ||
       self->client->ps.origin[1]<m->r.absmin[1]-26 ||
       self->client->ps.origin[1]>m->r.absmax[1]+26)
        return qfalse;
    VectorSet(directions[0],1,0,0);VectorSet(directions[1],-1,0,0);
    VectorSet(directions[2],0,1,0);VectorSet(directions[3],0,-1,0);
    for(int k=0;k<4;k++) {
        VectorCopy(self->client->ps.origin,target);
        if(k==0)target[0]=m->r.absmax[0]+self->r.maxs[0]+34.0f;
        if(k==1)target[0]=m->r.absmin[0]+self->r.mins[0]-34.0f;
        if(k==2)target[1]=m->r.absmax[1]+self->r.maxs[1]+34.0f;
        if(k==3)target[1]=m->r.absmin[1]+self->r.mins[1]-34.0f;
        VectorSubtract(target,self->client->ps.origin,delta);delta[2]=0;
        if(VectorLengthSquared(delta)>best)continue;
        if(OBP_LiftWorldStep(self,directions[k],16.0f,m->s.number)) {
            best=VectorLengthSquared(delta);choice=k;
        }
    }
    if(choice<0) {cmd->forwardmove=cmd->rightmove=0;return qtrue;}
    VectorCopy(self->client->ps.origin,target);
    if(choice==0)target[0]=m->r.absmax[0]+self->r.maxs[0]+34.0f;
    if(choice==1)target[0]=m->r.absmin[0]+self->r.mins[0]-34.0f;
    if(choice==2)target[1]=m->r.absmax[1]+self->r.maxs[1]+34.0f;
    if(choice==3)target[1]=m->r.absmin[1]+self->r.mins[1]-34.0f;
    cmd->upmove=0;
    OBP_LiftMove(self,cmd,target,m->s.number,160.0f);
    return qtrue;
}

/* R192: prove support along an exit/staging path, including the part INSIDE
 * a large or cutout deck. A clear horizontal sweep and a floor at the far end
 * alone do not rule out an open shaft in between. Ignore bodies only while
 * selecting the lane; Pmove and the issued local step still collide with them.
 * Eight-unit full-hull samples follow normal steps and bridge only seams that
 * physically keep the hull supported. Never substitute another moving car. */
static qboolean OBP_LiftSupportedExitPath(const gentity_t *self,
    const gentity_t *m,const vec3_t start,const vec3_t target,qboolean deckOnly)
{
    vec3_t direction,current,next,raised,across,below,feet;
    float distance;
    int steps;
    const int mask=MASK_SOLID|CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME;
    VectorSubtract(target,start,direction);direction[2]=0;
    distance=VectorNormalize(direction);
    if (!(distance>=0.0f && distance<=2048.0f)) return qfalse;
    steps=distance>0.0f ? (int)ceilf(distance/8.0f) : 1;
    VectorCopy(start,current);
    for (int step=1;step<=steps;step++) {
        trace_t trace;
        VectorMA(start,distance*step/steps,direction,next);
        next[2]=current[2]+0.25f;
        VectorCopy(current,raised);raised[2]+=0.25f;
        trap_Trace(&trace,current,self->r.mins,self->r.maxs,raised,
            self->s.number,mask);
        if (trace.startsolid || trace.allsolid || trace.fraction<1.0f)
            return qfalse;
        trap_Trace(&trace,raised,self->r.mins,self->r.maxs,next,
            self->s.number,mask);
        if (trace.startsolid || trace.allsolid) return qfalse;
        if (trace.fraction<1.0f) {
            VectorCopy(current,raised);raised[2]+=STEPSIZE;
            trap_Trace(&trace,current,self->r.mins,self->r.maxs,raised,
                self->s.number,mask);
            if (trace.startsolid || trace.allsolid || trace.fraction<1.0f)
                return qfalse;
            VectorCopy(next,across);across[2]=raised[2];
            trap_Trace(&trace,raised,self->r.mins,self->r.maxs,across,
                self->s.number,mask);
            if (trace.startsolid || trace.allsolid || trace.fraction<1.0f)
                return qfalse;
            VectorCopy(across,next);
        }
        VectorCopy(next,below);below[2]=current[2]-STEPSIZE*2-0.25f;
        trap_Trace(&trace,next,self->r.mins,self->r.maxs,below,
            self->s.number,mask);
        if (trace.startsolid || trace.allsolid || trace.fraction>=1.0f ||
            trace.plane.normal[2]<0.70f ||
            (trace.contents&(CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME)) ||
            trace.endpos[2]-current[2]>STEPSIZE+0.25f ||
            current[2]-trace.endpos[2]>STEPSIZE*2+0.25f ||
            (!OBP_LiftIsCarDeckEntity(trace.entityNum,m) &&
             (deckOnly || trace.entityNum!=ENTITYNUM_WORLD)))
            return qfalse;
        VectorCopy(trace.endpos,current);
        VectorCopy(current,feet);feet[2]+=self->r.mins[2]+1.0f;
        if (trap_PointContents(feet,self->s.number)&
            (CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME))
            return qfalse;
    }
    return fabsf(current[2]-target[2])<=STEPSIZE*2+1.0f;
}

/* A map's real trigger remains authoritative. These helpers only choose a
 * supported place to stand and ordinary view/use input; they never invoke a
 * trigger, bypass a team/script condition or start a mover directly. */
static qboolean OBP_LiftTriggerServesActor(const gentity_t *trigger,
    const gentity_t *m,const gentity_t *self)
{
    if (!trigger || !trigger->inuse || !trigger->r.linked || !trigger->touch ||
        !(trigger->r.contents&CONTENTS_TRIGGER) || (trigger->flags&FL_INACTIVE) ||
        !trigger->target || !m->targetname ||
        Q_stricmp(trigger->target,m->targetname) || (trigger->spawnflags&8))
        return qfalse;
    if ((trigger->spawnflags&1) && self->s.eType==ET_NPC) return qfalse;
    if (!(trigger->spawnflags&1) && (trigger->spawnflags&16) && !self->NPC)
        return qfalse;
    if (trigger->alliedTeam && self->client->sess.sessionTeam!=trigger->alliedTeam)
        return qfalse;
    if (BG_IsCooperativeGametype(g_gametype.integer) && trigger->campaignTriggerTeamSet &&
        self->client->playerTeam!=trigger->campaignTriggerTeam) return qfalse;
    if (!(trigger->spawnflags&1) && trigger->NPC_targetname && trigger->NPC_targetname[0] &&
        (!self->script_targetname || Q_stricmp(trigger->NPC_targetname,self->script_targetname)))
        return qfalse;
    return qtrue;
}

static qboolean OBP_LiftTriggerContact(const gentity_t *self,
    const gentity_t *trigger,const vec3_t point)
{
    vec3_t lo,hi;
    VectorAdd(point,self->r.mins,lo);
    VectorAdd(point,self->r.maxs,hi);
    for (int k=0;k<3;k++)
        if (hi[k]<trigger->r.absmin[k] || lo[k]>trigger->r.absmax[k]) return qfalse;
    return trap_EntityContact(lo,hi,trigger);
}

/* A remote car can be called by touching an authored trigger at the lip.
 * Its padded trigger box is not permission to enter the shaft: the caller's
 * centre stays outside the car, the standing hull is clear, and its centre
 * plus four inset footprint corners must all rest on real WORLD ground. */
static qboolean OBP_LiftCallWorldSupport(const gentity_t *self,
    const gentity_t *m,const vec3_t point)
{
    const int mask=MASK_SOLID|CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME;
    vec3_t above,below;
    trace_t hit;
    if (OBP_LiftDistanceXY(point,m)<=2.0f) return qfalse;
    VectorCopy(point,above);above[2]+=0.25f;
    VectorCopy(point,below);below[2]-=2.0f;
    trap_Trace(&hit,above,self->r.mins,self->r.maxs,below,self->s.number,mask);
    if (hit.startsolid || hit.allsolid || hit.fraction>=1.0f ||
        hit.entityNum!=ENTITYNUM_WORLD || hit.plane.normal[2]<0.70f ||
        (hit.contents&(CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME))) return qfalse;
    for (int corner=0;corner<5;corner++) {
        VectorCopy(point,above);
        if (corner) {
            above[0]+=(corner&1)?self->r.mins[0]+1.0f:self->r.maxs[0]-1.0f;
            above[1]+=(corner&2)?self->r.mins[1]+1.0f:self->r.maxs[1]-1.0f;
        }
        above[2]+=self->r.mins[2]+0.25f;
        VectorCopy(above,below);below[2]-=2.25f;
        trap_Trace(&hit,above,NULL,NULL,below,self->s.number,mask);
        if (hit.startsolid || hit.allsolid || hit.fraction>=1.0f ||
            hit.entityNum!=ENTITYNUM_WORLD || hit.plane.normal[2]<0.70f ||
            (hit.contents&(CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME)) ||
            (trap_PointContents(above,self->s.number)&
                (CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME))) return qfalse;
    }
    return qtrue;
}

/* Only a recently validated FIFO head may approach this close to an absent
 * car. Moving cars, stale leases and actors without real landing support
 * continue through the ordinary shaft evacuation rule. */
static qboolean OBP_LiftSafeCaller(const gentity_t *self,const gentity_t *m,
    const obpLiftActor_t *s)
{
    int id=s->callTriggerPlusOne-1;
    return s->phase==OBP_LIFT_WAIT && s->queueRank==0 &&
        s->moverPlusOne==m->s.number+1 && s->callSafeUntil>level.time &&
        id>=0 && id<level.num_entities && OBP_LiftStopped(m) &&
        self->client->ps.groundEntityNum==ENTITYNUM_WORLD &&
        !OBP_LiftBoardableHeight(m->r.absmax[2],s->floorZ) &&
        OBP_LiftTriggerServesActor(&g_entities[id],m,self) &&
        OBP_LiftCallWorldSupport(self,m,self->client->ps.origin);
}

static qboolean OBP_LiftMoveToCall(gentity_t *self,usercmd_t *cmd,
    obpLiftActor_t *s)
{
    gentity_t *trigger=&g_entities[s->callTriggerPlusOne-1];
    vec3_t direction,step;
    float distance,wanted,actual;
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    if (OBP_LiftTriggerContact(self,trigger,self->client->ps.origin)) return qtrue;
    VectorSubtract(s->callPoint,self->client->ps.origin,direction);direction[2]=0;
    distance=VectorNormalize(direction);
    if (distance<0.125f) return qfalse;
    VectorMA(self->client->ps.origin,fminf(20.0f,distance),direction,step);
    step[2]=self->client->ps.origin[2];
    /* A NULL car makes this existing hull-path proof WORLD-only. */
    if (!OBP_LiftSupportedExitPath(self,NULL,self->client->ps.origin,step,qfalse))
        return qfalse;
    /* Pmove's stop friction consumes very small walking requests each tick.
     * Keep a small, bounded final command so a real hull touch is reached
     * promptly instead of spending the whole queue deadline approaching it. */
    wanted=fminf(90.0f,fmaxf(8.0f,distance*8.0f));
    G_TrafficSetMove(self,cmd,direction,wanted);
    /* Ordinary traffic keeps at least 15% walking speed. A call target is
     * only a hull touch away from a shaft, so reduce that floor for the last
     * few units instead of stopping eleven units short or overshooting it. */
    actual=fmaxf(wanted,self->client->ps.speed*0.15f);
    if (actual>wanted && actual>0.0f) {
        cmd->forwardmove=(signed char)roundf(cmd->forwardmove*wanted/actual);
        cmd->rightmove=(signed char)roundf(cmd->rightmove*wanted/actual);
    }
    return qtrue;
}

static qboolean OBP_LiftCallFromLanding(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,obpLiftActor_t *s)
{
    int id=s->callTriggerPlusOne-1;
    if (!m->targetname || self->client->ps.groundEntityNum!=ENTITYNUM_WORLD ||
        !OBP_LiftCallWorldSupport(self,m,self->client->ps.origin)) return qfalse;
    if (id>=0 && id<level.num_entities &&
        OBP_LiftTriggerServesActor(&g_entities[id],m,self) &&
        OBP_LiftTriggerContact(self,&g_entities[id],s->callPoint) &&
        OBP_LiftCallWorldSupport(self,m,s->callPoint) &&
        DistanceSquared(self->client->ps.origin,s->callPoint)<192.0f*192.0f) {
        if (s->nextCallProbe>level.time ||
            OBP_LiftSupportedExitPath(self,NULL,self->client->ps.origin,s->callPoint,qfalse)) {
            if (s->nextCallProbe<=level.time) s->nextCallProbe=level.time+350;
            s->callSafeUntil=level.time+200;
            if (OBP_LiftMoveToCall(self,cmd,s)) return qtrue;
        }
    }
    s->callTriggerPlusOne=s->callSafeUntil=0;
    if (s->nextCallProbe>level.time) return qfalse;
    s->nextCallProbe=level.time+350+(self->s.number&7)*19;
    OBP_LiftRefreshMovers();
    for (int k=0;k<obpLiftKnownTriggerCount;k++) {
        gentity_t *trigger=&g_entities[obpLiftKnownTriggers[k]];
        if (!OBP_LiftTriggerServesActor(trigger,m,self) ||
            self->client->ps.origin[2]+self->r.maxs[2]<trigger->r.absmin[2] ||
            self->client->ps.origin[2]+self->r.mins[2]>trigger->r.absmax[2]) continue;
        for (int face=0;face<4;face++) {
            int axis=face/2,across=1-axis;
            float sign=(face&1)?-1.0f:1.0f;
            if ((sign>0 && self->client->ps.origin[axis]<=m->r.absmax[axis]) ||
                (sign<0 && self->client->ps.origin[axis]>=m->r.absmin[axis])) continue;
            for (int lane=0;lane<2;lane++) for (int inset=0;inset<=6;inset++) {
                vec3_t candidate,inside;
                trace_t body;
                VectorCopy(self->client->ps.origin,candidate);
                candidate[axis]=sign>0 ? trigger->r.absmax[axis]-self->r.mins[axis]-inset :
                    trigger->r.absmin[axis]-self->r.maxs[axis]+inset;
                candidate[across]=lane ?
                    0.5f*(trigger->r.absmin[across]+trigger->r.absmax[across]) :
                    Com_Clamp(trigger->r.absmin[across]+1.0f,
                        trigger->r.absmax[across]-1.0f,candidate[across]);
                if (DistanceSquared(candidate,self->client->ps.origin)>192.0f*192.0f ||
                    !OBP_LiftTriggerContact(self,trigger,candidate) ||
                    !OBP_LiftCallWorldSupport(self,m,candidate)) continue;
                /* Half a unit of contact tolerance avoids a quantized
                 * movement command stopping just outside the trigger. It
                 * is accepted only with the same five WORLD floor proofs. */
                VectorCopy(candidate,inside);inside[axis]-=sign*0.5f;
                if (OBP_LiftTriggerContact(self,trigger,inside) &&
                    OBP_LiftCallWorldSupport(self,m,inside)) VectorCopy(inside,candidate);
                if (!OBP_LiftSupportedExitPath(self,NULL,self->client->ps.origin,
                    candidate,qfalse)) continue;
                trap_Trace(&body,candidate,self->r.mins,self->r.maxs,candidate,
                    self->s.number,CONTENTS_BODY);
                if (body.startsolid || body.allsolid) continue;
                VectorCopy(candidate,s->callPoint);
                s->callTriggerPlusOne=trigger->s.number+1;
                s->queueRank=0;
                s->callSafeUntil=level.time+200;
                if (trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=1)
                    G_Printf("AI_LIFT CALL_APPROACH actor=%d mover=%d trigger=%d target=(%.1f %.1f %.1f)\n",
                        self->s.number,m->s.number,trigger->s.number,
                        (double)candidate[0],(double)candidate[1],(double)candidate[2]);
                return OBP_LiftMoveToCall(self,cmd,s);
            }
        }
    }
    return qfalse;
}

/* FACING triggers test the complete view vector, including pitch. Looking
 * steeply down at the next lower waypoint can fail a horizontal call trigger.
 * Preserve the already chosen world movement while turning the command, so
 * this correction cannot rotate a safe step toward the open shaft. */
static void OBP_LiftContactInput(gentity_t *self,usercmd_t *cmd,const gentity_t *m)
{
    OBP_LiftRefreshMovers();
    for (int k=0;k<obpLiftKnownTriggerCount;k++) {
        gentity_t *trigger=&g_entities[obpLiftKnownTriggers[k]];
        if (!OBP_LiftTriggerServesActor(trigger,m,self) ||
            !OBP_LiftTriggerContact(self,trigger,self->client->ps.origin)) continue;
        if (trigger->spawnflags&2) {
            vec3_t oldAngles,newAngles,forward,right,world;
            for (int axis=0;axis<3;axis++)
                oldAngles[axis]=SHORT2ANGLE((short)(cmd->angles[axis]+
                    self->client->ps.delta_angles[axis]));
            AngleVectors(oldAngles,forward,NULL,NULL);
            if (VectorLengthSquared(trigger->movedir)>0.5f &&
                DotProduct(trigger->movedir,forward)<0.65f) {
                oldAngles[PITCH]=oldAngles[ROLL]=0;
                AngleVectors(oldAngles,forward,right,NULL);
                VectorScale(forward,(float)cmd->forwardmove,world);
                VectorMA(world,(float)cmd->rightmove,right,world);
                vectoangles(trigger->movedir,newAngles);
                cmd->angles[PITCH]=ANGLE2SHORT(newAngles[PITCH])-self->client->ps.delta_angles[PITCH];
                cmd->angles[YAW]=ANGLE2SHORT(newAngles[YAW])-self->client->ps.delta_angles[YAW];
                newAngles[PITCH]=newAngles[ROLL]=0;
                AngleVectors(newAngles,forward,right,NULL);
                cmd->forwardmove=Com_Clampi(-127,127,(int)roundf(DotProduct(world,forward)));
                cmd->rightmove=Com_Clampi(-127,127,(int)roundf(DotProduct(world,right)));
                cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
            }
        }
        if (trigger->spawnflags&4) {
            cmd->buttons|=BUTTON_USE;
            cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        }
        return;
    }
}

extern void Use_BinaryMover_Go(gentity_t *ent);
extern void ReturnToPos1(gentity_t *ent);

/* Fixed seating corners can lie entirely outside an angled touch trigger.
 * One real rider reaches a proved activation point before returning to its
 * seat. Prefer the authored on-car waypoint, then the deck centre and inset
 * samples. Only real trigger contact counts, never trigger AABB overlap. */
static qboolean OBP_LiftReachRideTrigger(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,obpLiftActor_t *s)
{
    const int n=self->s.number;
    if (s->moved || !OBP_LiftStopped(m) || !m->targetname ||
        !OBP_LiftOnCar(self,m) ||
        ((m->think==Use_BinaryMover_Go || m->think==ReturnToPos1) && m->nextthink>0))
        return qfalse;
    for (int i=0;i<level.num_entities;i++) {
        const obpLiftActor_t *other=&obpLiftActors[i];
        if (i==n || other->moverPlusOne!=m->s.number+1 || other->phase!=OBP_LIFT_RIDE ||
            other->moved || other->lastRun<level.time-1100 ||
            !OBP_LiftSameActor(other,&g_entities[i])) continue;
        if ((other->rideSince<s->rideSince || (other->rideSince==s->rideSince && i<n)) &&
            OBP_LiftOnCar(&g_entities[i],m)) return qfalse;
    }
    if (s->activateTriggerPlusOne>0) {
        int id=s->activateTriggerPlusOne-1;
        if (id<level.num_entities && OBP_LiftTriggerServesActor(&g_entities[id],m,self) &&
            OBP_LiftSlotSupported(m,self,s->activatePoint) &&
            OBP_LiftTriggerContact(self,&g_entities[id],s->activatePoint) &&
            OBP_LiftSupportedExitPath(self,m,self->client->ps.origin,s->activatePoint,qtrue)) {
            cmd->upmove=0;
            OBP_LiftSettleOnCar(self,cmd,m,s->activatePoint);
            return qtrue;
        }
        s->activateTriggerPlusOne=0;
    }
    if (s->nextActivateProbe>level.time) return qfalse;
    s->nextActivateProbe=level.time+350+(n&7)*19;
    OBP_LiftRefreshMovers();
    for (int point=0;point<11;point++) {
        vec3_t candidate;
        if (!point) {
            if (!s->routePointValid ||
                fabsf(s->routePoint[2]+self->r.mins[2]-m->r.absmax[2])>54.0f) continue;
            VectorCopy(s->routePoint,candidate);
        } else if (point==1) {
            VectorSet(candidate,0.5f*(m->r.absmin[0]+m->r.absmax[0]),
                0.5f*(m->r.absmin[1]+m->r.absmax[1]),0);
        } else {
            float left=m->r.absmin[0]-self->r.mins[0]+8.0f;
            float right=m->r.absmax[0]-self->r.maxs[0]-8.0f;
            float bottom=m->r.absmin[1]-self->r.mins[1]+8.0f;
            float top=m->r.absmax[1]-self->r.maxs[1]-8.0f;
            int grid=point-2;
            if (left>right || bottom>top) continue;
            VectorSet(candidate,left+(right-left)*(grid%3)*0.5f,
                bottom+(top-bottom)*(grid/3)*0.5f,0);
        }
        candidate[2]=m->r.absmax[2]-self->r.mins[2]+1.0f;
        for (int k=0;k<obpLiftKnownTriggerCount;k++) {
            int id=obpLiftKnownTriggers[k];
            trace_t body;
            if (!OBP_LiftTriggerServesActor(&g_entities[id],m,self) ||
                !OBP_LiftTriggerContact(self,&g_entities[id],candidate) ||
                !OBP_LiftSlotSupported(m,self,candidate) ||
                !OBP_LiftSupportedExitPath(self,m,self->client->ps.origin,candidate,qtrue)) continue;
            trap_Trace(&body,candidate,self->r.mins,self->r.maxs,candidate,n,CONTENTS_BODY);
            if (body.startsolid || body.allsolid) continue;
            VectorCopy(candidate,s->activatePoint);
            s->activateTriggerPlusOne=id+1;
            cmd->upmove=0;
            OBP_LiftSettleOnCar(self,cmd,m,candidate);
            return qtrue;
        }
    }
    return qfalse;
}

/* Validate a complete hull path to a REAL landing beyond the platform.
 * When evaluating an exit shared with waiting AI, ignore bodies ONLY during
 * lane selection; ordinary movement collision still prevents phasing. */
static qboolean OBP_LiftExitPointFrom(gentity_t *self,const gentity_t *m,
    const vec3_t start,const vec3_t direction,vec3_t out,
    qboolean requireClearBody)
{
    vec3_t target,down,mins;
    trace_t tr;
    float edge=999999.0f;
    float radius=fmaxf(fmaxf(fabsf(self->r.mins[0]),fabsf(self->r.maxs[0])),
                       fmaxf(fabsf(self->r.mins[1]),fabsf(self->r.maxs[1])));
    float clearance=fmaxf(35.0f,radius+17.0f);
    for (int axis=0;axis<2;axis++) {
        float component=direction[axis],steps;
        if (fabsf(component)<0.10f) continue;
        steps = component>0 ? (m->r.absmax[axis]-start[axis])/component :
            (m->r.absmin[axis]-start[axis])/component;
        /* Ground contact can persist until the trailing hull clears the
         * rim. Keep the saved outward direction during that final overlap,
         * instead of sending a disembarking actor back to an on-car stage. */
        if (steps>=-(radius+4.0f) && steps<edge) edge=fmaxf(0.0f,steps);
    }
    if (edge>230.0f) return qfalse;
    VectorMA(start,edge+clearance,direction,target);
    VectorCopy(self->r.mins,mins); mins[2]+=STEPSIZE;
    trap_Trace(&tr,start,mins,self->r.maxs,target,
        self->s.number,MASK_SOLID|CONTENTS_BOTCLIP);
    if (tr.startsolid || tr.allsolid || tr.fraction<0.98f) return qfalse;
    // Probe the landing AND its first body-width outside the car. A distant
    // floor across an uncovered gap is not safe to walk to.
    for (int k=0;k<2;k++) {
        vec3_t probe;
        VectorMA(start,edge+(k ? clearance : radius+6.0f),direction,probe);
        VectorCopy(probe,down);
        down[2]-=STEPSIZE*3+24.0f;
        trap_Trace(&tr,probe,mins,self->r.maxs,down,
            self->s.number,MASK_SOLID|CONTENTS_BOTCLIP);
        if (tr.startsolid || tr.allsolid || tr.fraction>=1.0f ||
            tr.plane.normal[2]<0.70f || tr.entityNum==m->s.number ||
            fabsf(tr.endpos[2]-start[2])>STEPSIZE+26.0f)
            return qfalse;
    }
    if (requireClearBody) {
        trap_Trace(&tr,target,self->r.mins,self->r.maxs,target,
            self->s.number,CONTENTS_BODY);
        if (tr.startsolid || tr.allsolid) return qfalse;
    }
    if (!OBP_LiftSupportedExitPath(self,m,start,target,qfalse)) return qfalse;
    VectorCopy(target,out);
    return qtrue;
}

static qboolean OBP_LiftExitPoint(gentity_t *self,const gentity_t *m,
    const vec3_t direction,vec3_t out,qboolean requireClearBody)
{
    return OBP_LiftExitPointFrom(self,m,self->client->ps.origin,
        direction,out,requireClearBody);
}

/* R190: Automatic and manually triggered elevators must unload first.
 * This query is intentionally independent of the mover's own think function.
 * It is also used when admitting a fresh boarding turn at the same landing. */
static qboolean OBP_LiftReadyToExit(const obpLiftActor_t *s,const gentity_t *m,const gentity_t *rider)
{
    if (s->phase == OBP_LIFT_EXIT) return qtrue;
    if (s->phase != OBP_LIFT_RIDE ||
        level.time-s->rideSince < 500) return qfalse;
    /* R192: named/manual platforms may deliberately wait while a rider is
     * touching them. Waiting for vertical travel before ever allowing an
     * exit made that self-hold permanent. After one bounded stationary wait,
     * try the normal, collision-checked exit at THIS landing. The caller
     * keeps the actor aboard if no supported exit exists. */
    if (!s->moved)
        return OBP_LiftStopped(m) && s->rideStoppedSince > 0 &&
            level.time-s->rideStoppedSince >= OBP_LIFT_DEPARTURE_TIMEOUT;
    // Any completed ride of a two-stop car ends at its opposite physical
    // landing. A stale global waypoint Z must not prevent disembarkation.
    if (Q_stricmp(m->classname,"func_train")) return qtrue;
    return fabsf(m->r.absmax[2]-s->rideGoalZ)<76.0f ||
        (!Q_stricmp(m->classname,"func_train") &&
         fabsf((m->r.absmax[2]-rider->r.mins[2])-s->goalZ)<95.0f) ||
        level.time-s->rideSince>19000;
}

static qboolean OBP_LiftHasUnload(const gentity_t *m)
{
    obpLiftUnloadCache_t *cache;
    if (!m || !OBP_LiftIsMover(m) ||
        m->s.number<0 || m->s.number>=MAX_GENTITIES) return qfalse;
    cache=&obpLiftUnloadCache[m->s.number];
    if (!OBP_LiftStopped(m)) {
        cache->lastUnloadTime=0;
        cache->busy=0;
        cache->laneFound=0;
        return qfalse;
    }
    if(cache->checkedAt==level.time && cache->checkedAt>0)
        return cache->busy ? qtrue : qfalse;
    cache->checkedAt=level.time;
    cache->busy=0;
    for (int i=0;i<level.num_entities;i++) {
        const obpLiftActor_t *a=&obpLiftActors[i];
        const gentity_t *rider=&g_entities[i];
        if (a->moverPlusOne!=m->s.number+1 ||
            !OBP_LiftSameActor(a,rider) ||
            !(a->phase==OBP_LIFT_EXIT || a->phase==OBP_LIFT_RIDE) ||
            a->lastRun<level.time-1200 ||
            !OBP_LiftOnCar(rider,m)) continue;
        if (OBP_LiftReadyToExit(a,m,rider)) {
            cache->busy=1;
            cache->lastUnloadTime=level.time;
            return qtrue;
        }
    }
    // Bodies only a few units beyond the car can still block the threshold.
    // Give the last disembarked passenger a brief clear-the-rim head start.
    if (cache->lastUnloadTime>0 &&
        level.time-cache->lastUnloadTime<850) cache->busy=1;
    return cache->busy ? qtrue : qfalse;
}

/* Mover physics uses this only at a stationary floor to extend the dwell
 * while disembarkation is active. It never holds a car without live riders. */
qboolean G_AILiftHasUnloadingPassengers(const gentity_t *m)
{
    OBP_LiftMapCheck();
    return OBP_LiftHasUnload(m);
}

/* Determine an exit independent of body occupancy.  A standing waiter must
 * not make the lift believe its landing is missing or force riders back to
 * the centre.  Solid walls, missing floors and drops remain disallowed. */
static qboolean OBP_LiftChooseExit(gentity_t *rider,const gentity_t *m,
    obpLiftActor_t *s,vec3_t exitDir)
{
    vec3_t goal,dirs[6],landing;
    if (s->exitProbeAfter>level.time && fabsf(s->exitProbeTop-m->r.absmax[2])<1.0f &&
        DistanceSquared(s->exitProbePosition,rider->client->ps.origin)<16.0f*16.0f)
        return qfalse;
    if (s->exitTries==0 && s->exitStage && VectorLengthSquared(s->exitDirection)>0.4f &&
        OBP_LiftExitPointFrom(rider,m,s->exitStagePoint,
            s->exitDirection,landing,qfalse)) {
        VectorCopy(s->exitDirection,exitDir);
        return qtrue;
    }
    if (s->exitTries==0 && VectorLengthSquared(s->exitDirection)>0.4f &&
        OBP_LiftExitPoint(rider,m,s->exitDirection,landing,qfalse)) {
        s->exitStage=0;
        VectorCopy(s->exitDirection,exitDir);
        return qtrue;
    }
    if (rider->s.number < MAX_CLIENTS &&
        obpLiftHints[rider->s.number].validUntil>level.time) {
        VectorSubtract(obpLiftHints[rider->s.number].goal,
            rider->client->ps.origin,goal);
    } else if (rider->NPC && rider->NPC->goalEntity && rider->NPC->goalEntity->inuse) {
        VectorSubtract(rider->NPC->goalEntity->r.currentOrigin,
            rider->client->ps.origin,goal);
    } else VectorCopy(s->approach,goal);
    goal[2]=0;
    if (VectorNormalize(goal)<0.01f) {
        VectorCopy(s->approach,goal);
        if (VectorNormalize(goal)<0.01f) VectorSet(goal,1,0,0);
    }
    if (fabsf(goal[0])>=fabsf(goal[1])) {
        VectorSet(dirs[0],goal[0]>=0?1:-1,0,0);
        VectorSet(dirs[1],0,goal[1]>=0?1:-1,0);
    } else {
        VectorSet(dirs[0],0,goal[1]>=0?1:-1,0);
        VectorSet(dirs[1],goal[0]>=0?1:-1,0,0);
    }
    VectorNegate(dirs[1],dirs[2]);
    VectorNegate(dirs[0],dirs[3]);
    VectorCopy(goal,dirs[4]);
    VectorNegate(goal,dirs[5]);
    for (int k=0;k<6;k++) {
        int choice=(k+s->exitTries)%6;
        if (OBP_LiftExitPoint(rider,m,dirs[choice],landing,qfalse)) {
            VectorCopy(dirs[choice],s->exitDirection);
            VectorCopy(dirs[choice],exitDir);
            s->exitStage=0;
            return qtrue;
        }
    }
    /* R192: a broad deck can put every real landing more than the bounded
     * 230-unit exit probe away from the centre. First find a valid exit from
     * an inset point near that edge, then prove the whole on-deck approach.
     * The stage is kept stable while the rider walks to it; this never turns
     * the platform's bounding box into permission to cross a hole. */
    for (int k=0;k<4;k++) {
        int choice=(k+s->exitTries)%4;
        int axis=fabsf(dirs[choice][0])>0.5f ? 0 : 1;
        int across=1-axis;
        float radius=fmaxf(fabsf(rider->r.mins[axis]),fabsf(rider->r.maxs[axis]));
        float inset=fmaxf(56.0f,radius+24.0f);
        if (m->r.absmax[axis]-m->r.absmin[axis]<=2.0f*inset) continue;
        for (int lane=0;lane<2;lane++) {
            vec3_t staging;
            VectorCopy(rider->client->ps.origin,staging);
            staging[axis]=dirs[choice][axis]>0 ?
                m->r.absmax[axis]-inset : m->r.absmin[axis]+inset;
            if (lane)
                staging[across]=0.5f*(m->r.absmin[across]+m->r.absmax[across]);
            staging[2]=m->r.absmax[2]-rider->r.mins[2]+1.0f;
            if (!OBP_LiftSlotSupported(m,rider,staging) ||
                !OBP_LiftExitPointFrom(rider,m,staging,dirs[choice],landing,qfalse) ||
                !OBP_LiftSupportedExitPath(rider,m,rider->client->ps.origin,
                    staging,qtrue)) continue;
            VectorCopy(staging,s->exitStagePoint);
            s->exitStage=1;
            VectorCopy(dirs[choice],s->exitDirection);
            VectorCopy(dirs[choice],exitDir);
            return qtrue;
        }
    }
    // A corner slot may face a narrow doorframe: check a short alignment
    // point IN the platform's central aisle before concluding no exit exists.
    // The world path from that point must still be supported and unobstructed.
    for(int k=0;k<4;k++) {
        vec3_t staging,mins;
        trace_t travel;
        float cx=0.5f*(m->r.absmin[0]+m->r.absmax[0]);
        float cy=0.5f*(m->r.absmin[1]+m->r.absmax[1]);
        VectorSet(staging,cx,cy,rider->client->ps.origin[2]);
        if(k==1)staging[0]+=12.0f;
        if(k==2)staging[0]-=12.0f;
        if(k==3)staging[1]+=(s->slot&1)?12.0f:-12.0f;
        VectorCopy(rider->r.mins,mins);mins[2]+=STEPSIZE;
        trap_Trace(&travel,rider->client->ps.origin,mins,rider->r.maxs,
            staging,rider->s.number,MASK_SOLID|CONTENTS_BOTCLIP);
        if(travel.startsolid || travel.allsolid || travel.fraction<0.98f)
            continue;
        if (!OBP_LiftSupportedExitPath(rider,m,rider->client->ps.origin,
            staging,qtrue)) continue;
        for (int dir=0;dir<6;dir++) {
            if (OBP_LiftExitPointFrom(rider,m,staging,dirs[dir],landing,qfalse)) {
                VectorCopy(staging,s->exitStagePoint);
                s->exitStage=1;
                VectorCopy(dirs[dir],s->exitDirection);
                VectorCopy(dirs[dir],exitDir);
                return qtrue;
            }
        }
    }
    /* A failed geometric search ignores bodies already, so doing it again
     * on every AI tick cannot clear a crowd. Retry after a short staggered
     * interval, or immediately after the rider or car actually moves. */
    s->exitProbeAfter=level.time+500+(rider->s.number&7)*19;
    s->exitProbeTop=m->r.absmax[2];
    VectorCopy(rider->client->ps.origin,s->exitProbePosition);
    return qfalse;
}

/* An elevator's active exit lane is established by the passengers rather
 * than by the waiting queue.  At each stop, any active unloading passenger
 * may nominate a supported direction.  All waiters yield that lane. */
static qboolean OBP_LiftActiveExitLane(const gentity_t *m,vec3_t direction)
{
    obpLiftUnloadCache_t *cache;
    if (!OBP_LiftHasUnload(m)) return qfalse;
    cache=&obpLiftUnloadCache[m->s.number];
    if(cache->laneAt==level.time && cache->laneAt>0) {
        if(cache->laneFound) VectorCopy(cache->lane,direction);
        return cache->laneFound ? qtrue : qfalse;
    }
    cache->laneAt=level.time;
    cache->laneFound=0;
    for (int i=0;i<level.num_entities;i++) {
        obpLiftActor_t *r=&obpLiftActors[i];
        gentity_t *actor=&g_entities[i];
        if (r->moverPlusOne!=m->s.number+1 ||
            !OBP_LiftSameActor(r,actor) ||
            !OBP_LiftOnCar(actor,m) ||
            !OBP_LiftReadyToExit(r,m,actor)) continue;
        if (OBP_LiftChooseExit(actor,m,r,direction)) {
            cache->laneFound=1;
            VectorCopy(direction,cache->lane);
            return qtrue;
        }
    }
    if (cache->lastUnloadTime>0 &&
        level.time-cache->lastUnloadTime<850 &&
        VectorLengthSquared(cache->lane)>0.5f) {
        cache->laneFound=1;
        VectorCopy(cache->lane,direction);
        return qtrue;
    }
    return qfalse;
}

/* Evacuate the arrival/exit corridor as soon as the car settles at a stop.
 * Waiters, followers and unmarked AI already on the landing are controlled
 * alike. They must not walk back across a shaft to reach their waiting bay.
 * No teleportation or non-solid mode: every move is floor/hull-checked. */
static qboolean OBP_LiftClearLanding(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,obpLiftActor_t *s,const vec3_t exitDir)
{
    vec3_t centre,from,side,target,tryDirs[4];
    float along,across,dist,foot,half;
    int preferred;
    if (OBP_LiftOnCar(self,m) ||
        self->client->ps.groundEntityNum!=ENTITYNUM_WORLD) return qfalse;
    foot=self->client->ps.origin[2]+self->r.mins[2];
    if(fabsf(foot-m->r.absmax[2])>STEPSIZE+38.0f) return qfalse;
    VectorSet(centre,0.5f*(m->r.absmin[0]+m->r.absmax[0]),
        0.5f*(m->r.absmin[1]+m->r.absmax[1]),foot);
    VectorSubtract(self->client->ps.origin,centre,from);from[2]=0;
    VectorSet(side,-exitDir[1],exitDir[0],0);
    if (VectorNormalize(side)<0.01f) return qfalse;
    along=DotProduct(from,exitDir);
    across=DotProduct(from,side);
    half=fmaxf(m->r.absmax[0]-m->r.absmin[0],
        m->r.absmax[1]-m->r.absmin[1])*0.5f;
    dist=VectorLength(from);
    if (dist>half+155.0f || along<-(half+35.0f) || along>half+155.0f ||
        fabsf(across)>66.0f) {
        // The NPC is ALREADY clear of the passenger exit. Previous versions
        // immobilised all of these actors and made new corridor traffic jams.
        // Unmarked actors resume their own navigation; queued actors remain
        // subject to the separate WAIT state below.
        return qfalse;
    }
    preferred=(across>=0?1:-1);
    if (s->clearSide) preferred=s->clearSide;
    VectorScale(side,(float)preferred,tryDirs[0]);
    VectorNegate(tryDirs[0],tryDirs[1]);
    // In a narrow corridor there may be no lateral room. Move away from
    // the car *along* the exit corridor (not inward toward the shaft) so
    // approaching passengers obtain clearance without a sideways detour.
    VectorCopy(exitDir,tryDirs[2]);
    VectorMA(tryDirs[0],0.4f,exitDir,tryDirs[3]);
    VectorNormalize(tryDirs[3]);
    for (int i=0;i<4;i++) {
        if(!OBP_LiftWorldStep(self,tryDirs[i],fminf(22.0f,dist+12.0f),m->s.number))
            continue;
        if (i<2) s->clearSide=(i==0?preferred:-preferred);
        VectorCopy(self->client->ps.origin,target);
        // Travel away from the full exit corridor; later checks re-evaluate
        // its width and end the command automatically outside the lane.
        VectorMA(target,i<2 ? 95.0f:75.0f,tryDirs[i],target);
        target[2]=self->client->ps.origin[2];
        cmd->upmove=0;
        OBP_LiftMove(self,cmd,target,m->s.number,125.0f);
        return qtrue;
    }
    // A packed landing may need another mover tick to open an escape route.
    // Do not approach or board a car while the exit is obstructed.
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    return qtrue;
}

/* Even an NPC with no WAITFORFUNC waypoint can physically obstruct the
 * landing.  Collect currently unloading cars once per 100ms, and inspect
 * only a small nearby landing zone for each actor, never every map mover. */
static qboolean OBP_LiftClearUnmarkedLanding(gentity_t *self,usercmd_t *cmd,
    obpLiftActor_t *state)
{
    if (self->client->ps.groundEntityNum!=ENTITYNUM_WORLD) return qfalse;
    if (obpLiftActiveSearchTime<0 ||
        level.time-obpLiftActiveSearchTime>=100) {
        obpLiftActiveSearchTime=level.time;
        obpLiftActiveCount=0;
        for(int i=level.maxclients;i<level.num_entities;i++) {
            gentity_t *m=&g_entities[i];
            if(OBP_LiftHasUnload(m) && obpLiftActiveCount<32)
                obpLiftActiveMovers[obpLiftActiveCount++]=i;
        }
    }
    for(int k=0;k<obpLiftActiveCount;k++) {
        gentity_t *m=&g_entities[obpLiftActiveMovers[k]];
        vec3_t lane,centre,delta,perp;
        float across,along,half,foot;
        if(!OBP_LiftIsMover(m) ||
            OBP_LiftDistanceXY(self->client->ps.origin,m)>115.0f ||
            !OBP_LiftActiveExitLane(m,lane) || OBP_LiftOnCar(self,m)) continue;
        foot=self->client->ps.origin[2]+self->r.mins[2];
        if(fabsf(foot-m->r.absmax[2])>STEPSIZE+38.0f)continue;
        VectorSet(centre,0.5f*(m->r.absmin[0]+m->r.absmax[0]),
            0.5f*(m->r.absmin[1]+m->r.absmax[1]),foot);
        VectorSubtract(self->client->ps.origin,centre,delta);delta[2]=0;
        VectorSet(perp,-lane[1],lane[0],0);
        along=DotProduct(delta,lane);
        across=fabsf(DotProduct(delta,perp));
        half=fmaxf(m->r.absmax[0]-m->r.absmin[0],
            m->r.absmax[1]-m->r.absmin[1])*0.5f;
        // Do not seize an NPC standing well away from the actual exit lane.
        if (across>67.0f || along<-half-35 || along>half+148)continue;
        return OBP_LiftClearLanding(self,cmd,m,state,lane);
    }
    return qfalse;
}

/* R192: a failed elevator visit cannot re-register every server tick.
 * Leave at an absolute deadline, keep a persistent mover-specific ban, and
 * walk toward supported ground outside the shaft. Real riders are exempt. */
static qboolean OBP_LiftCooldownRetreat(gentity_t *self,usercmd_t *cmd,int n)
{
    int id=obpLiftBanMover[n]-1;
    const gentity_t *m=NULL;
    vec3_t center,away,right,candidate,best;
    float dist,bestScore=-999999.0f;
    int found=0;
    if(obpLiftBanUntil[n]<=level.time ||
       self->client->ps.groundEntityNum!=ENTITYNUM_WORLD)
        return qfalse;
    if(id>=0 && id<level.num_entities && OBP_LiftIsMover(&g_entities[id])) {
        m=&g_entities[id];
        if(OBP_LiftOnCar(self,m))return qfalse;
        VectorSet(center,(m->r.absmin[0]+m->r.absmax[0])*0.5f,
            (m->r.absmin[1]+m->r.absmax[1])*0.5f,self->client->ps.origin[2]);
        dist=OBP_LiftDistanceXY(self->client->ps.origin,m);
    } else {
        VectorCopy(obpLiftBanPosition[n],center);
        center[2]=self->client->ps.origin[2];
        dist=Distance(self->client->ps.origin,center);
    }
    if(dist>=OBP_LIFT_ESCAPE_RANGE || level.time>=obpLiftEscapeUntil[n])
        return qfalse;
    VectorSubtract(self->client->ps.origin,center,away);away[2]=0;
    if(VectorNormalize(away)<0.02f) {
        VectorCopy(obpLiftEscapeDirection[n],away);
        if(VectorNormalize(away)<0.02f) {
            VectorSet(away,(n&1)?1.0f:-1.0f,(n&2)?0.6f:-0.6f,0);
            VectorNormalize(away);
        }
    }
    VectorSet(right,-away[1],away[0],0);
    // Prefer a body-clear step. With 128 packed actors, fall back to a
    // floor-checked pressure step; PMove still enforces BODY collisions.
    for(int pass=0;pass<2 && !found;pass++) for(int k=0;k<7;k++) {
        float front=(k==0)?1.0f:(k<3?0.8f:(k<5?0.32f:-0.2f));
        float side=(k==0)?0.0f:((k&1)?1.0f:-1.0f);
        float score;
        VectorScale(away,front,candidate);
        VectorMA(candidate,side,right,candidate);
        if(VectorNormalize(candidate)<0.02f ||
           !OBP_LiftWorldStep(self,candidate,22.0f,m?m->s.number:-1)) continue;
        if(pass==0 && !G_FindCrowdStep(self,candidate,22.0f,STEPSIZE*2)) continue;
        score=35.0f*DotProduct(candidate,away) +
            11.0f*DotProduct(candidate,obpLiftEscapeDirection[n]);
        if(score>bestScore) {
            found=1;bestScore=score;VectorCopy(candidate,best);
        }
    }
    if(found) {
        VectorCopy(best,obpLiftEscapeDirection[n]);
        cmd->upmove=0;
        G_TrafficSetMove(self,cmd,best,127.0f);
        return qtrue;
    }
    if(trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=2 &&
       level.time>=obpLiftEscapeLogNext[n]) {
        obpLiftEscapeLogNext[n]=level.time+2400;
        G_Printf("AI_LIFT GIVEUP_NO_SAFE_STEP actor=%d mover=%d\n",n,id);
    }
    return qfalse;
}

/* A failed elevator must NOT turn an actor into a stationary obstacle for
 * the entire cooldown. Let a new navigation plan escape on walkable WORLD
 * floor, but still reject any step that points back into the banned shaft. */
static qboolean OBP_LiftAllowsBannedDetour(gentity_t *self,usercmd_t *cmd,
    int n,const gentity_t *m)
{
    vec3_t forward,right,angles={0,0,0},direction,away,centre;
    if(!cmd->forwardmove && !cmd->rightmove)return qfalse;
    angles[YAW]=SHORT2ANGLE((short)(cmd->angles[YAW]+self->client->ps.delta_angles[YAW]));
    AngleVectors(angles,forward,right,NULL);
    VectorScale(forward,(float)cmd->forwardmove,direction);
    VectorMA(direction,(float)cmd->rightmove,right,direction);
    direction[2]=0;
    if(VectorNormalize(direction)<0.1f)return qfalse;
    if(m)VectorSet(centre,(m->r.absmin[0]+m->r.absmax[0])*0.5f,
        (m->r.absmin[1]+m->r.absmax[1])*0.5f,self->client->ps.origin[2]);
    else VectorCopy(obpLiftBanPosition[n],centre);
    VectorSubtract(self->client->ps.origin,centre,away);away[2]=0;
    if(VectorNormalize(away)<0.02f) {
        VectorCopy(obpLiftEscapeDirection[n],away);
        if(VectorNormalize(away)<0.02f)return qfalse;
    }
    {
        vec3_t start,step,endpoint;
        float oldRadius,newRadius;
        VectorCopy(self->client->ps.origin,start);
        VectorMA(start,22.0f,direction,step);
        oldRadius=DistanceSquared(start,centre);
        newRadius=DistanceSquared(step,centre);
        /* Sideways escape along a crowded landing is valid. Only forbid
         * movement back toward the shaft or across missing world support. */
        if(newRadius+25.0f<oldRadius || DotProduct(direction,away)<-0.18f)
            return qfalse;
        return G_FindGroundPathAt(self,start,direction,22.0f,
            STEPSIZE*2,endpoint);
    }
}

static qboolean OBP_LiftGiveUp(gentity_t *self,usercmd_t *cmd,
    const gentity_t *m,const vec3_t missingWaypoint,const char *reason)
{
    int n=self->s.number,started=obpLiftFirstApproach[n];
    int failedMover=m?m->s.number+1:-1;
    int cooldown;
    obpLiftActor_t *s=&obpLiftActors[n];
    if(s->moverPlusOne>0 && s->phase==OBP_LIFT_BOARD)
        OBP_LiftInvalidateCount(s->moverPlusOne-1);
    // Back off on repeated failures at this SAME elevator. Other lifts are
    // unaffected. A recent map-wide repeated failure no longer crowds the
    // same shaft every 30 seconds throughout a 128-bot match.
    if(obpLiftFailedMover[n]==failedMover &&
       level.time-obpLiftFailedAt[n]<180000 &&
       obpLiftFailedCount[n]>0) {
        if(obpLiftFailedCount[n]<3)obpLiftFailedCount[n]++;
    } else obpLiftFailedCount[n]=1;
    obpLiftFailedMover[n]=failedMover;
    obpLiftFailedAt[n]=level.time;
    cooldown=OBP_LIFT_ABANDON_COOLDOWN << (obpLiftFailedCount[n]-1);
    if(m) {
        obpLiftBanMover[n]=m->s.number+1;
        VectorSet(obpLiftBanPosition[n],
            (m->r.absmin[0]+m->r.absmax[0])*0.5f,
            (m->r.absmin[1]+m->r.absmax[1])*0.5f,
            self->client->ps.origin[2]);
    } else {
        obpLiftBanMover[n]=0;
        if(missingWaypoint)VectorCopy(missingWaypoint,obpLiftBanPosition[n]);
        else VectorCopy(self->client->ps.origin,obpLiftBanPosition[n]);
    }
    obpLiftBanUntil[n]=level.time+cooldown;
    obpLiftEscapeUntil[n]=obpLiftBanUntil[n];
    obpLiftFirstApproach[n]=obpLiftAttemptMover[n]=0;
    VectorSubtract(self->client->ps.origin,obpLiftBanPosition[n],
        obpLiftEscapeDirection[n]);
    obpLiftEscapeDirection[n][2]=0;
    VectorNormalize(obpLiftEscapeDirection[n]);
    if(n<level.maxclients && (self->r.svFlags & SVF_BOT)) {
        BotTrafficLiftReroute(n,m?m->s.number:-1);
        BotTrafficLiftSetAvoidUntil(n,obpLiftBanPosition[n],obpLiftBanUntil[n]);
    } else if(self->NPC) {
        NAVNEW_OBPInvalidateRouteStep(self);
        self->NPC->consecutiveBlockedMoves=0;
    }
    if(n<MAX_CLIENTS) {
        obpLiftHints[n].validUntil=0;
        obpLiftHints[n].absentSince=0;
        obpLiftHints[n].absentRetryUntil=obpLiftBanUntil[n];
    }
    OBP_LiftResetActor(s);
    s->retryUntil=level.time+500;
    if(trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>0)
        G_Printf("AI_LIFT GIVEUP actor=%d type=%s mover=%d reason=%s waited=%d cooldown=%d\n",
            n,self->NPC?"NPC":"bot",m?m->s.number:-1,reason,
            started?level.time-started:0,cooldown);
    if(OBP_LiftCooldownRetreat(self,cmd,n))return qtrue;
    if(OBP_LiftAllowsBannedDetour(self,cmd,n,m))return qfalse;
    /* R188: if a packed body is blocking the physically supported retreat,
     * request its existing ground-clearance behavior instead of repeatedly
     * issuing a stationary command while dozens more actors arrive. */
    {
        vec3_t backward,endpoint;
        trace_t obstruction;
        VectorSubtract(self->client->ps.origin,obpLiftBanPosition[n],backward);
        backward[2]=0;
        if(VectorNormalize(backward)>0.01f) {
            VectorMA(self->client->ps.origin,56.0f,backward,endpoint);
            trap_Trace(&obstruction,self->client->ps.origin,self->r.mins,
                self->r.maxs,endpoint,n,CONTENTS_BODY);
            if(obstruction.entityNum>=0 &&
               obstruction.entityNum<ENTITYNUM_WORLD &&
               g_entities[obstruction.entityNum].client)
                G_CrowdRequestYield(&g_entities[obstruction.entityNum],
                    backward,1,self->client->ps.origin);
        }
    }
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    return qtrue;
}

/* Do not cancel the old five-second waypoint timeout until the real final
 * command controller has actually taken ownership of this client. This
 * keeps unsupported/mocked routes alive and preserves physical reentry. */
qboolean G_AILiftOwnsClient(int clientNum)
{
    const obpLiftActor_t *state;
    const gentity_t *ent;
    if(clientNum<0 || clientNum>=MAX_CLIENTS)return qfalse;
    OBP_LiftMapCheck();
    ent=&g_entities[clientNum];
    state=&obpLiftActors[clientNum];
    if (!OBP_LiftSameActor(state,ent))return qfalse;
    if (obpLiftBanUntil[clientNum]>level.time &&
        obpLiftBanMover[clientNum]>0 &&
        DistanceSquared(ent->client->ps.origin,obpLiftBanPosition[clientNum])<190*190)
        return qtrue;
    return state->moverPlusOne>0 && state->phase!=OBP_LIFT_NONE &&
        state->lastRun>0 && state->lastRun<=level.time &&
        level.time-state->lastRun<650 ? qtrue : qfalse;
}

/* Last-command shaft guard for AI that has NO boarding reservation.
 * It runs only near a live lift footprint and proves continuous WORLD support.
 * It never changes entity solidity, player input, real elevator riders, or
 * ability/script-driven jumps. Failed attempts temporarily exclude the shaft
 * from bot routing instead of creating another idle crowd at its edge. */
static qboolean OBP_LiftGuardUnownedMove(gentity_t *self,usercmd_t *cmd)
{
    const int n=self->s.number;
    vec3_t angles={0,0,0},forward,right,travel,next,from,side,choice;
    const float foot=self->client->ps.origin[2]+self->r.mins[2];
    gentity_t *hazard=NULL;
    float bestNear=1.0e20f;
    if(self->client->ps.groundEntityNum!=ENTITYNUM_WORLD ||
       (!cmd->forwardmove && !cmd->rightmove)) {
        obpLiftGuardStarted[n]=obpLiftGuardMover[n]=0;
        return qfalse;
    }
    /* Force/jetpack traversal and NPC scripted vertical moves have their own
     * safety and should not be converted into a ground-only sidestep. */
    if(cmd->upmove>0 && self->client->ps.fd.forcePowerLevel[FP_LEVITATION]>0)
        return qfalse;
    angles[YAW]=SHORT2ANGLE((short)(cmd->angles[YAW]+self->client->ps.delta_angles[YAW]));
    AngleVectors(angles,forward,right,NULL);
    VectorScale(forward,(float)cmd->forwardmove,travel);
    VectorMA(travel,(float)cmd->rightmove,right,travel);
    travel[2]=0;
    if(VectorNormalize(travel)<0.02f)return qfalse;
    VectorMA(self->client->ps.origin,40.0f,travel,next);
    OBP_LiftRefreshMovers();
    for(int k=0;k<obpLiftKnownCount;k++) {
        gentity_t *m=&g_entities[obpLiftKnownMovers[k]];
        vec3_t centre;
        float nowDist,afterDist,span;
        if(!OBP_LiftIsMover(m) || OBP_LiftOnCar(self,m))continue;
        nowDist=OBP_LiftDistanceXY(self->client->ps.origin,m);
        if(nowDist>77.0f) continue;
        afterDist=OBP_LiftDistanceXY(next,m);
        VectorSet(centre,0.5f*(m->r.absmin[0]+m->r.absmax[0]),
            0.5f*(m->r.absmin[1]+m->r.absmax[1]),foot);
        VectorSubtract(self->client->ps.origin,centre,from);from[2]=0;
        if(afterDist>=nowDist-2.0f &&
           (nowDist>0 || DistanceSquared(next,centre)>=DistanceSquared(self->client->ps.origin,centre)))
            continue;
        /* Do not impose one lift's edges on a different altitude floor. */
        span=fmaxf(400.0f,fabsf(m->pos1[2]-m->pos2[2])+100.0f);
        if(fabsf(foot-m->r.absmax[2])>span+64.0f)continue;
        if(nowDist<bestNear) {bestNear=nowDist;hazard=m;}
    }
    if(!hazard) {
        obpLiftGuardStarted[n]=obpLiftGuardMover[n]=0;
        return qfalse;
    }
    /* Normal world-floor traversal remains allowed; e.g. a corridor passing
     * in front of an elevator does not become an artificial obstacle. */
    {
        vec3_t endpoint;
        if(G_FindGroundPathAt(self,self->client->ps.origin,travel,40.0f,
            STEPSIZE*2,endpoint)) {
            obpLiftGuardStarted[n]=obpLiftGuardMover[n]=0;
            return qfalse;
        }
    }
    if(obpLiftGuardMover[n]!=hazard->s.number+1 || !obpLiftGuardStarted[n]) {
        obpLiftGuardMover[n]=hazard->s.number+1;
        obpLiftGuardStarted[n]=level.time ? level.time : 1;
    }
    if(level.time-obpLiftGuardStarted[n]>=1250) {
        obpLiftGuardStarted[n]=0;
        return OBP_LiftGiveUp(self,cmd,hazard,NULL,"UNRESERVED_SHAFT");
    }
    VectorSet(from,self->client->ps.origin[0]-0.5f*(hazard->r.absmin[0]+hazard->r.absmax[0]),
        self->client->ps.origin[1]-0.5f*(hazard->r.absmin[1]+hazard->r.absmax[1]),0);
    if(VectorNormalize(from)<0.05f)VectorNegate(travel,from);
    VectorSet(side,-from[1],from[0],0);
    for(int k=0;k<5;k++) {
        vec3_t endpoint;
        if(k==0)VectorCopy(from,choice);
        else if(k==1)VectorCopy(side,choice);
        else if(k==2)VectorNegate(side,choice);
        else if(k==3)VectorAdd(from,side,choice);
        else VectorSubtract(from,side,choice);
        if(VectorNormalize(choice)<0.01f)continue;
        if(G_FindGroundPathAt(self,self->client->ps.origin,choice,28.0f,
            STEPSIZE*2,endpoint)) {
            cmd->upmove=0;
            G_TrafficSetMove(self,cmd,choice,130.0f);
            return qtrue;
        }
    }
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    return qtrue;
}

/* Returns true only when the server actually owns this AI's elevator move. */
static qboolean OBP_LiftCommand(gentity_t *self,usercmd_t *cmd)
{
    obpLiftActor_t *s;
    obpLiftHint_t *hint = NULL;
    gentity_t *m;
    int n,moverNum=-1,cap,rank,occupied,used[OBP_LIFT_RIDERS];
    float foot;
    qboolean onCar, searched=qfalse, safetyOnly=qfalse;
    vec3_t position,delta;

    if(!self || !cmd) return qfalse;
    n=self->s.number;
    if(n<0 || n>=MAX_GENTITIES) return qfalse;
    OBP_LiftMapCheck();
    if(!OBP_LiftEligible(self)) {
        if(!self->inuse || !self->client || self->health<=0) {
            obpLiftFirstApproach[n]=obpLiftAttemptMover[n]=0;
            obpLiftBanUntil[n]=obpLiftBanMover[n]=obpLiftEscapeUntil[n]=0;
            obpLiftFailedMover[n]=obpLiftFailedCount[n]=obpLiftFailedAt[n]=0;
            memset(&obpLiftActors[n],0,sizeof(obpLiftActors[n]));
        }
        return qfalse;
    }
    s=&obpLiftActors[n];
    if(!OBP_LiftSameActor(s,self)) {
        /* A recycled NPC or respawned client must never inherit a lift
         * reservation, stale abort timer or long failure ban. */
        memset(s,0,sizeof(*s));
        s->client=self->client;
        s->npc=self->NPC;
        s->generation=self->s.userInt2;
        s->spawnCount=self->client->ps.persistant[PERS_SPAWN_COUNT];
        obpLiftFirstApproach[n]=obpLiftAttemptMover[n]=0;
        obpLiftBanUntil[n]=obpLiftBanMover[n]=obpLiftEscapeUntil[n]=0;
        obpLiftFailedMover[n]=obpLiftFailedCount[n]=obpLiftFailedAt[n]=0;
        obpLiftGuardStarted[n]=obpLiftGuardMover[n]=0;
    }
    if(s->lastRun && level.time-s->lastRun>1800) OBP_LiftResetActor(s);
    // Run the ABSOLUTE deadline before shaft/landing safety can return.
    if(s->phase!=OBP_LIFT_BOARD && obpLiftFirstApproach[n] &&
       obpLiftAttemptMover[n]>0 &&
       level.time-obpLiftFirstApproach[n]>=OBP_LIFT_MAX_WAIT) {
        int old=obpLiftAttemptMover[n]-1;
        if(old>=0 && old<level.num_entities &&
           OBP_LiftIsMover(&g_entities[old]) &&
           !OBP_LiftOnCar(self,&g_entities[old]))
            return OBP_LiftGiveUp(self,cmd,&g_entities[old],NULL,"TIMEOUT");
        obpLiftFirstApproach[n]=obpLiftAttemptMover[n]=0;
    }
    if(obpLiftBanUntil[n]>level.time) {
        int old=obpLiftBanMover[n]-1;
        if(old>=0 && old<level.num_entities &&
           OBP_LiftIsMover(&g_entities[old]) &&
           OBP_LiftOnCar(self,&g_entities[old])) {
            // A genuine passenger is never forced off a moving platform.
            obpLiftBanUntil[n]=obpLiftBanMover[n]=obpLiftEscapeUntil[n]=0;
        } else {
            if(OBP_LiftCooldownRetreat(self,cmd,n))return qtrue;
            // Ignore the banned lift around its shaft, but let the route
            // planner and other (different) elevators operate elsewhere.
            vec3_t pos;
            VectorCopy(obpLiftBanPosition[n],pos);
            if(old>=0 && old<level.num_entities && OBP_LiftIsMover(&g_entities[old])) {
                if(OBP_LiftDistanceXY(self->client->ps.origin,&g_entities[old])<185.0f) {
                    if(OBP_LiftDistanceXY(self->client->ps.origin,&g_entities[old])<
                       OBP_LIFT_ESCAPE_RANGE) {
                        // No supported escape found: forbid the old move
                        // into the car; NEVER step blindly into the shaft.
                        if(OBP_LiftAllowsBannedDetour(self,cmd,n,&g_entities[old]))
                            return qfalse;
                        cmd->forwardmove=cmd->rightmove=0;
                        return qtrue;
                    }
                    return qfalse;
                }
            } else {
                pos[2]=self->client->ps.origin[2];
                if(Distance(self->client->ps.origin,pos)<OBP_LIFT_ESCAPE_RANGE) {
                    if(OBP_LiftAllowsBannedDetour(self,cmd,n,NULL))return qfalse;
                    cmd->forwardmove=cmd->rightmove=0;
                    return qtrue;
                }
                if(Distance(self->client->ps.origin,pos)<185.0f)return qfalse;
            }
        }
    }
    if(s->phase!=OBP_LIFT_RIDE && s->phase!=OBP_LIFT_EXIT &&
       OBP_LiftClearUnmarkedLanding(self,cmd,s)) {
        s->lastRun=level.time;
        return qtrue;
    }
    if (n<MAX_CLIENTS && obpLiftHints[n].validUntil>level.time)
        hint=&obpLiftHints[n];

    if (s->moverPlusOne>0) {
        moverNum=s->moverPlusOne-1;
        if (moverNum>=level.num_entities || !OBP_LiftIsMover(&g_entities[moverNum])) {
            OBP_LiftResetActor(s); moverNum=-1;
        }
    }
    if (moverNum<0 && self->NPC &&
        obpLiftNPCHintUntil[n]>level.time && obpLiftNPCMover[n]>0) {
        int candidate=obpLiftNPCMover[n]-1;
        if(candidate<level.num_entities && OBP_LiftIsMover(&g_entities[candidate]) &&
           (obpLiftBanUntil[n]<=level.time || obpLiftBanMover[n]!=candidate+1) &&
           OBP_LiftDistanceXY(self->client->ps.origin,&g_entities[candidate])<205.0f)
            moverNum=candidate;
    }
    if (moverNum<0) {
        int ground=self->client->ps.groundEntityNum;
        if (ground>=0 && ground<level.num_entities && OBP_LiftIsMover(&g_entities[ground]))
            moverNum=ground;
    }
    if (moverNum<0 && self->NPC && self->originalactivator &&
        self->originalactivator->inuse &&
        self->originalactivator->s.number>=0 &&
        self->originalactivator->s.number<MAX_GENTITIES &&
        G_IsSquadTeamClass(self->client->NPC_class)) {
        const gentity_t *owner=self->originalactivator;
        const obpLiftActor_t *leader=&obpLiftActors[owner->s.number];
        int leaderMover=leader->moverPlusOne-1;
        if(leaderMover>=0 && leaderMover<level.num_entities &&
           OBP_LiftIsMover(&g_entities[leaderMover]) &&
           OBP_LiftDistanceXY(self->client->ps.origin,
                &g_entities[leaderMover])<175.0f &&
           fabsf(owner->r.currentOrigin[2]-self->r.currentOrigin[2])<95.0f)
            moverNum=leaderMover;
    }
    if (moverNum<0 && level.time>=s->retryUntil) {
        if (hint && level.time>=hint->nextSearch) {
            moverNum=OBP_LiftFind(self,hint->waypoint,qtrue);
            searched=qtrue;
            hint->nextSearch=level.time+300+(n%7)*29;
        }
        else if (!hint && self->NPC &&
                 ((self->NPC->goalEntity && self->NPC->goalEntity->inuse &&
                   (fabsf(self->NPC->goalEntity->r.currentOrigin[2]-self->r.currentOrigin[2])>64.0f ||
                    (self->NPC->goalEntity->s.number>=0 &&
                     self->NPC->goalEntity->s.number<MAX_GENTITIES &&
                     obpLiftActors[self->NPC->goalEntity->s.number].phase!=OBP_LIFT_NONE))) ||
                  (G_IsSquadTeamClass(self->client->NPC_class) &&
                   self->originalactivator && self->originalactivator->inuse &&
                   self->originalactivator->s.number>=0 &&
                   self->originalactivator->s.number<MAX_GENTITIES &&
                   obpLiftActors[self->originalactivator->s.number].phase!=OBP_LIFT_NONE)) &&
                 (!self->enemy || !self->enemy->inuse ||
                  DistanceSquared(self->r.currentOrigin,self->enemy->r.currentOrigin)>250.0f*250.0f)) {
            moverNum=OBP_LiftFind(self,self->client->ps.origin,qfalse);
            searched=qtrue;
            if (moverNum>=0) {
                m=&g_entities[moverNum];
                VectorSet(position,(m->r.absmin[0]+m->r.absmax[0])*0.5f,
                    (m->r.absmin[1]+m->r.absmax[1])*0.5f,self->client->ps.origin[2]);
                VectorSubtract(position,self->client->ps.origin,delta);delta[2]=0;
                if (VectorNormalize(delta)>0.1f) {
                    vec3_t angles={0,0,0},forward,right,wanted;
                    angles[YAW]=SHORT2ANGLE((short)(cmd->angles[YAW]+self->client->ps.delta_angles[YAW]));
                    AngleVectors(angles,forward,right,NULL);
                    VectorScale(forward,(float)cmd->forwardmove,wanted);
                    VectorMA(wanted,(float)cmd->rightmove,right,wanted);
                    wanted[2]=0;
                    if (VectorNormalize(wanted)<0.1f || DotProduct(wanted,delta)<0.38f)
                        moverNum=-1;
                }
            }
        }
        // R186: real stopped lift + an actor facing its entrance is
        // sufficient intent, EVEN IF crowd traffic or waypoint waiting has
        // reduced its move command to zero. The old !searched guard also
        // suppressed this path for many NPCs following an elevated goal.
        // This is ALSO the fallback for WAITFORFUNC hints whose authored
        // waypoint is beside the shaft, not directly over the lift brush.
        if(moverNum<0 &&
           self->client->ps.groundEntityNum!=ENTITYNUM_NONE) {
            moverNum=OBP_LiftFindEntrance(self,cmd);
            if(moverNum>=0 && trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=2 &&
               level.time>=obpLiftDebugNext) {
                obpLiftDebugNext=level.time+900;
                G_Printf("AI_LIFT ENTRANCE actor=%d mover=%d class=%s dist=%.0f\n",
                    n,moverNum,g_entities[moverNum].classname,
                    (double)OBP_LiftDistanceXY(self->client->ps.origin,&g_entities[moverNum]));
            }
        }
        // A remote or moving elevator still requires shaft safety even when
        // there is no reason to board it at this floor.
        if(moverNum<0 && !searched && !hint &&
           self->client->ps.groundEntityNum==ENTITYNUM_WORLD) {
            int possible=OBP_LiftFind(self,self->client->ps.origin,qfalse);
            if(possible>=0) {
                gentity_t *candidate=&g_entities[possible];
                if(OBP_LiftApproaching(self,cmd,candidate))moverNum=possible;
                else if(OBP_LiftDistanceXY(self->client->ps.origin,candidate)<26.0f &&
                    (!OBP_LiftStopped(candidate) ||
                     fabsf(self->client->ps.origin[2]+self->r.mins[2]-
                         candidate->r.absmax[2])>54.0f)) {
                    moverNum=possible;
                    safetyOnly=qtrue;
                }
            }
        }
    }
    // If an authored waypoint points beside the shaft or an older queue
    // selected a car that is NOT at this actor's landing, the physically
    // present, face-on platform wins. Never switch during BOARD or RIDE.
    if(moverNum>=0 && s->phase!=OBP_LIFT_BOARD &&
       s->phase!=OBP_LIFT_RIDE && s->phase!=OBP_LIFT_EXIT &&
       self->client->ps.groundEntityNum!=ENTITYNUM_NONE) {
        const gentity_t *selected=&g_entities[moverNum];
        float feet=self->client->ps.origin[2]+self->r.mins[2];
        if(!OBP_LiftStopped(selected) ||
           !OBP_LiftBoardableHeight(selected->r.absmax[2],feet) ||
           OBP_LiftDistanceXY(self->client->ps.origin,selected)>OBP_LIFT_PROXIMITY_RANGE) {
            int local=OBP_LiftFindEntrance(self,cmd);
            if(local>=0)moverNum=local;
        }
    }
    if (moverNum<0) {
        // A distant SquadTeam goal is common on large maps: do not scan all
        // mover entities again on every server frame when none is nearby.
        if (!hint && s->retryUntil<=level.time)
            s->retryUntil=level.time+450+(n%9)*47;
        if (hint && level.time>=hint->absentRetryUntil &&
            DistanceSquared(self->r.currentOrigin,hint->waypoint)<190.0f*190.0f) {
            if (level.time>=obpLiftDebugNext) {
                obpLiftDebugNext=level.time+2400;
                if (trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>0)
                    G_Printf("AI_LIFT actor=%d no matching vertical mover at WAITFORFUNC waypoint\n",n);
            }
            vec3_t away, staging;
            if (!hint->absentSince) hint->absentSince=level.time ? level.time : 1;
            if(level.time-hint->absentSince>5600)
                return OBP_LiftGiveUp(self,cmd,NULL,hint->waypoint,"NO_MOVER");
            VectorSubtract(self->client->ps.origin,hint->waypoint,away);
            away[2]=0;
            if (VectorNormalize(away)<0.01f) VectorSet(away,(n&1)?1.0f:-1.0f,0,0);
            VectorMA(hint->waypoint,96.0f,away,staging);
            staging[2]=self->client->ps.origin[2];
            cmd->upmove=0;
            OBP_LiftMove(self,cmd,staging,-1,85.0f);
            return qtrue;
        }
        return OBP_LiftGuardUnownedMove(self,cmd);
    }
    if (hint) hint->absentSince=0;
    m=&g_entities[moverNum];
    if(obpLiftBanUntil[n]>level.time && obpLiftBanMover[n]==moverNum+1 &&
       !OBP_LiftOnCar(self,m)) {
        if(OBP_LiftCooldownRetreat(self,cmd,n))return qtrue;
        return qfalse;
    }
    // Clearing the shaft is NOT a request to board. Do not create a queue
    // entry for an NPC whose only association is the car's swept area.
    if(safetyOnly) {
        // Without a waypoint the safety scanner would otherwise search
        // every mover AGAIN on the next server frame. Keep a short bounded
        // sampling cadence; detected shaft occupants are always tested now.
        s->retryUntil=level.time+180+(n%7)*23;
        if(OBP_LiftEvacuateShaft(self,cmd,m,qfalse)) return qtrue;
        return OBP_LiftGuardUnownedMove(self,cmd);
    }
    onCar=OBP_LiftOnCar(self,m);
    foot=self->client->ps.origin[2]+self->r.mins[2];
    if(onCar) {
        obpLiftFirstApproach[n]=obpLiftAttemptMover[n]=0;
        if(obpLiftFailedMover[n]==moverNum+1) {
            obpLiftFailedCount[n]=0;
            obpLiftFailedAt[n]=0;
        }
    } else {
        // A first-visit timestamp cannot be extended by reservation retries.
        if(!obpLiftFirstApproach[n] || obpLiftAttemptMover[n]!=moverNum+1) {
            obpLiftFirstApproach[n]=level.time?level.time:1;
            obpLiftAttemptMover[n]=moverNum+1;
        }
        if(s->phase!=OBP_LIFT_BOARD &&
           level.time-obpLiftFirstApproach[n]>=OBP_LIFT_MAX_WAIT)
            return OBP_LiftGiveUp(self,cmd,m,NULL,"TIMEOUT");
    }
    /* A disembarking rider necessarily leaves the strict full-hull interior
     * before its last ground contact leaves the deck. It owns this lane;
     * treating that rim contact as an outside waiter cancels its own exit. */
    if(!onCar && s->phase!=OBP_LIFT_RIDE && s->phase!=OBP_LIFT_EXIT &&
       OBP_LiftStopped(m)) {
        vec3_t unloadingLane;
        if(OBP_LiftActiveExitLane(m,unloadingLane)) {
            // A departing rider owns the doorway. Abort pending boarding,
            // move everyone on the landing out of the exit lane and do not
            // admit another party until all outgoing passengers are clear.
            if(s->phase==OBP_LIFT_BOARD) {
                OBP_LiftInvalidateCount(moverNum);
                s->phase=OBP_LIFT_WAIT;
                s->reserveUntil=0;
            }
            if(OBP_LiftClearLanding(self,cmd,m,s,unloadingLane)) return qtrue;
            cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
            return qtrue;
        }
    }
    /* R191: a rounded/cutout car can have a fixed landing inside its AABB.
     * A stopped, present car must be allowed to admit this legitimate request
     * before shaft evacuation. Moving/absent cars still evacuate immediately;
     * a present car that cannot admit the actor is handled after admission. */
    if(!onCar &&
       (!OBP_LiftStopped(m) || !OBP_LiftBoardableHeight(m->r.absmax[2],foot)) &&
       !OBP_LiftSafeCaller(self,m,s) &&
       OBP_LiftEvacuateShaft(self,cmd,m,s->phase==OBP_LIFT_BOARD))
        return qtrue;
    // Do not hand an admitted jumping boarder back to ordinary bot/NPC
    // waypoint steering mid-air: it cancels the horizontal lip crossing.
    // Only the actively reserved BOARD phase may continue in the air.
    if (!onCar && self->client->ps.groundEntityNum==ENTITYNUM_NONE &&
        s->phase!=OBP_LIFT_BOARD) return qfalse;
    if (s->moverPlusOne==moverNum+1 && s->phase!=OBP_LIFT_NONE &&
        s->phase!=OBP_LIFT_RIDE && s->phase!=OBP_LIFT_EXIT &&
        OBP_LiftDistanceXY(self->client->ps.origin,m)>270.0f) {
        OBP_LiftResetActor(s);
        obpLiftFirstApproach[n]=obpLiftAttemptMover[n]=0;
        return qfalse;
    }

    if (s->moverPlusOne!=moverNum+1) {
        OBP_LiftResetActor(s);
        s->moverPlusOne=moverNum+1;
        s->since=level.time ? level.time:1;
        // A bot and its associated SquadTeam NPCs are a boarding party, but
        // EVERY physical member still occupies an individual car slot.
        // This works for several distinct SquadTeams belonging to one client.
        if (self->NPC && G_IsSquadTeamClass(self->client->NPC_class) &&
            self->originalactivator && self->originalactivator->inuse &&
            self->originalactivator->s.number>=0 &&
            self->originalactivator->s.number<MAX_GENTITIES) {
            const obpLiftActor_t *leader=&obpLiftActors[self->originalactivator->s.number];
            if (leader->moverPlusOne==moverNum+1 && leader->phase!=OBP_LIFT_NONE &&
                fabsf(leader->floorZ-foot)<54.0f) s->since=leader->since+1;
        }
        s->lastRun=level.time;
        s->progressTime=level.time;
        s->floorZ=foot;
        s->goalZ=hint ? hint->goal[2] :
            (self->NPC && obpLiftNPCHintUntil[n]>level.time &&
             obpLiftNPCMover[n]==moverNum+1 ? obpLiftNPCGoalZ[n] :
             (self->NPC && self->NPC->goalEntity ?
             self->NPC->goalEntity->r.currentOrigin[2] : self->client->ps.origin[2]));
        if (hint) {
            s->routePointValid=1;
            VectorCopy(hint->waypoint,s->routePoint);
        }
        VectorCopy(self->client->ps.origin,s->lastPosition);
        /* Inline BSP models often have origin (0,0,0) and world-space bounds.
         * The approach is relative to the actual car, not that map origin. */
        VectorSet(s->approach,self->client->ps.origin[0]-0.5f*(m->r.absmin[0]+m->r.absmax[0]),
            self->client->ps.origin[1]-0.5f*(m->r.absmin[1]+m->r.absmax[1]),0);
        VectorNormalize(s->approach);
        s->slot=0;
        s->phase=OBP_LIFT_WAIT;
    }
    s->lastRun=level.time;
    if (level.time>=obpLiftDebugNext) {
        obpLiftDebugNext=level.time+2400;
        if (trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>0)
            G_Printf("AI_LIFT actor=%d type=%s mover=%d/%s state=%d car=%d floor=%.0f top=%.0f waited=%dms\n",
                n,self->NPC ? "NPC":"bot",moverNum,m->classname,(int)s->phase,
                onCar,(double)s->floorZ,(double)m->r.absmax[2],level.time-s->since);
    }

    if (s->phase==OBP_LIFT_EXIT && !onCar &&
        self->client->ps.groundEntityNum==ENTITYNUM_WORLD &&
        (self->client->ps.origin[0]<=m->r.absmin[0] ||
         self->client->ps.origin[0]>=m->r.absmax[0] ||
         self->client->ps.origin[1]<=m->r.absmin[1] ||
         self->client->ps.origin[1]>=m->r.absmax[1])) {
        /* Do not immediately reacquire a car that never departed. Only
         * abandon/replan AFTER the rider has reached real world ground. */
        if (s->rideAborted)
            return OBP_LiftGiveUp(self,cmd,m,NULL,"NO_DEPARTURE");
        s->retryUntil=level.time+1500;
        OBP_LiftResetActor(s);
        if (n<level.maxclients && (self->r.svFlags & SVF_BOT))
            BotTrafficLiftExitComplete(n);
        else if (self->NPC) {
            NAVNEW_OBPInvalidateRouteStep(self);
            self->NPC->consecutiveBlockedMoves=0;
        }
        return qfalse;
    }
    if (onCar && s->phase!=OBP_LIFT_RIDE && s->phase!=OBP_LIFT_EXIT) {
        int busy, slots[OBP_LIFT_RIDERS];
        OBP_LiftCount(m,n,&busy,slots);
        if (s->phase!=OBP_LIFT_BOARD) {
            for(int i=0;i<OBP_LiftCapacity(m,self);i++)
                if(!slots[i]) {s->slot=i;break;}
        }
        s->phase=OBP_LIFT_RIDE;
        if(trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=1)
            G_Printf("AI_LIFT BOARDED actor=%d mover=%d elapsed=%dms\n",
                n,moverNum,s->boardSince?level.time-s->boardSince:0);
        s->rideSince=level.time;
        s->rideStartZ=m->r.absmax[2];
        s->rideGoalZ=s->goalZ;
        if (Q_stricmp(m->classname,"func_train")) {
            float span=m->pos2[2]-m->pos1[2];
            // Remember the opposite physical landing, not a global waypoint
            // elevation that this two-stop platform can never reach.
            s->rideGoalZ=s->rideStartZ +
                ((m->moverState==MOVER_POS2 || m->moverState==MOVER_2TO1) ? -span : span);
        }
        s->moved=0;
        s->rideStoppedSince=0;
        s->rideAborted=0;
        s->activateTriggerPlusOne=s->nextActivateProbe=0;
        s->exitStage=0;
        s->reserveUntil=0;
    }
    if (s->phase==OBP_LIFT_RIDE || s->phase==OBP_LIFT_EXIT) {
        // Short authored platform trips must also count as actual travel.
        if (fabsf(m->r.absmax[2]-s->rideStartZ)>4.0f) s->moved=1;
        if (OBP_LiftStopped(m)) {
            if (!s->rideStoppedSince)
                s->rideStoppedSince=level.time ? level.time : 1;
        } else s->rideStoppedSince=0;
        if (s->phase==OBP_LIFT_EXIT && !OBP_LiftStopped(m)) {
            // The desired floor has already departed before we cleared the
            // rim. Stay aboard for the next visit rather than exiting at an
            // unrelated floor and restarting the entire route.
            s->phase=OBP_LIFT_RIDE;
            s->rideAborted=0;
            s->exitTries=0;
            s->exitStage=0;
            VectorClear(s->exitDirection);
        }
        if (s->phase==OBP_LIFT_RIDE && OBP_LiftStopped(m) &&
            OBP_LiftReadyToExit(s,m,self)) {
            s->phase=OBP_LIFT_EXIT;
            s->rideAborted=!s->moved;
            if (s->rideAborted && trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=1)
                G_Printf("AI_LIFT NO_DEPARTURE_EXIT actor=%d mover=%d waited=%dms\n",
                    n,moverNum,level.time-s->rideStoppedSince);
            s->exitSince=level.time;
            s->exitTries=0;
            s->progressTime=level.time;
            VectorCopy(self->client->ps.origin,s->lastPosition);
            VectorCopy(self->client->ps.origin,s->exitBegin);
        }
        if (s->phase==OBP_LIFT_EXIT && OBP_LiftStopped(m)) {
            vec3_t direction,common;
            qboolean found=qfalse;
            if(DistanceSquared(self->client->ps.origin,s->lastPosition)>12.0f*12.0f) {
                s->progressTime=level.time;
                VectorCopy(self->client->ps.origin,s->lastPosition);
                s->exitTries=0;
            } else if(level.time-s->progressTime>1350) {
                /* Repeatedly ramming the same packed doorway only pins the
                 * front body. Ask the blocker to yield, then test another
                 * physically supported landing side. */
                trace_t hit;
                vec3_t target,flow;
                VectorCopy(s->exitDirection,flow);
                if(VectorNormalize(flow)<0.1f)
                    VectorCopy(s->approach,flow);
                if(VectorNormalize(flow)>0.1f) {
                    VectorMA(self->client->ps.origin,42.0f,flow,target);
                    trap_Trace(&hit,self->client->ps.origin,self->r.mins,
                        self->r.maxs,target,n,MASK_PLAYERSOLID);
                    if(hit.entityNum>=0 && hit.entityNum<level.num_entities &&
                       g_entities[hit.entityNum].client)
                        G_CrowdRequestYield(&g_entities[hit.entityNum],flow,2,
                            self->client->ps.origin);
                }
                s->exitTries=(s->exitTries+1)%6;
                s->exitStage=0;
                VectorClear(s->exitDirection);
                s->progressTime=level.time;
                obpLiftUnloadCache[moverNum].laneAt=0;
            }
            if(s->exitTries==0 && OBP_LiftActiveExitLane(m,common) &&
                OBP_LiftExitPoint(self,m,common,position,qfalse)) {
                VectorCopy(common,s->exitDirection);
                VectorCopy(common,direction);
                found=qtrue;
            }
            if(!found) found=OBP_LiftChooseExit(self,m,s,direction);
            if (found) {
                if (s->exitStage) {
                    vec3_t toStage;
                    VectorSubtract(s->exitStagePoint,self->client->ps.origin,toStage);
                    toStage[2]=0;
                    if(VectorLength(toStage)>11.0f) {
                        cmd->upmove=0;
                        if(!OBP_LiftMove(self,cmd,s->exitStagePoint,-1,120.0f))
                            cmd->forwardmove=cmd->rightmove=0;
                        return qtrue;
                    }
                    s->exitStage=0;
                }
                // Two pairs of riders occupy separate centre lanes. A brief
                // stagger reduces the chance of four riders striking the same
                // doorframe in one server frame; unloading still starts now.
                if(level.time-s->exitSince>=(s->slot%OBP_LIFT_RIDERS)*100) {
                    cmd->upmove=0;
                    G_TrafficSetMove(self,cmd,direction,127.0f);
                    if (level.time-s->exitSince>2600 &&
                        DistanceSquared(self->client->ps.origin,s->exitBegin)<28.0f*28.0f &&
                        level.time>=obpLiftExitDebugNext[n] &&
                        trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=2) {
                        obpLiftExitDebugNext[n]=level.time+2200;
                        G_Printf("AI_LIFT EXIT_BLOCKED actor=%d mover=%d height=%.1f slot=%d\n",
                            n,moverNum,(double)m->r.absmax[2],s->slot);
                    }
                    return qtrue;
                }
                cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
                return qtrue;
            }
            // No physically supported landing was found at this stop. Stay
            // on the lift (no blind disembark or arbitrary wall-clipping).
            if (level.time>=obpLiftExitDebugNext[n] &&
                trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=2) {
                obpLiftExitDebugNext[n]=level.time+2200;
                G_Printf("AI_LIFT EXIT_NO_FLOOR actor=%d mover=%d height=%.1f slot=%d\n",
                    n,moverNum,(double)m->r.absmax[2],s->slot);
            }
            cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
            return qtrue;
        }
        if (OBP_LiftReachRideTrigger(self,cmd,m,s)) return qtrue;
        OBP_LiftSlot(m,self,s->slot,position);
        cmd->upmove=0;
        if (OBP_LiftOnCar(self,m) ||
            (OBP_LiftIsCarDeckEntity(self->client->ps.groundEntityNum,m) &&
             fabsf(foot-m->r.absmax[2])<17.0f &&
             fabsf(self->client->ps.velocity[2])<100.0f &&
             self->client->ps.origin[0]+self->r.maxs[0]>m->r.absmin[0]+2.0f &&
             self->client->ps.origin[0]+self->r.mins[0]<m->r.absmax[0]-2.0f &&
             self->client->ps.origin[1]+self->r.maxs[1]>m->r.absmin[1]+2.0f &&
             self->client->ps.origin[1]+self->r.mins[1]<m->r.absmax[1]-2.0f)) {
            /* Real rim contact is enough to RECENTRE a known passenger,
             * even if its hull briefly overhangs the strict inside border.
             * It is never enough to admit a new passenger or declare BOARD
             * complete; those still require OBP_LiftOnCar's full hull test. */
            OBP_LiftSettleOnCar(self,cmd,m,position);
        } else OBP_LiftMove(self,cmd,position,-1,65.0f);
        // Keep using an authored button-operated lift if it does not depart.
        if (OBP_LiftStopped(m) && level.time-s->rideSince>1800 &&
            (level.time/1300)!=( (level.time-50)/1300) )
            cmd->buttons |= BUTTON_USE;
        return qtrue;
    }

    if (s->phase==OBP_LIFT_BOARD) {
        /* An admitted passenger either enters or finishes one bounded direct
         * attempt. Never recycle WAIT->BOARD->WAIT until the general 11.5s
         * timer expires: it created the permanent no-boarding queues. */
        if (level.time-s->boardSince>OBP_LIFT_BOARD_TIMEOUT || level.time>s->reserveUntil)
            return OBP_LiftGiveUp(self,cmd,m,NULL,"BOARD_TIMEOUT");
        if (!OBP_LiftStopped(m) || !OBP_LiftBoardableHeight(m->r.absmax[2],s->floorZ)) {
            /* Car departed while a client was approaching: don't walk into
             * an absent car, and don't re-reserve the wrong floor. */
            OBP_LiftInvalidateCount(moverNum);
            s->phase=OBP_LIFT_WAIT;
            s->retryUntil=level.time+300;
        } else {
            OBP_LiftSlot(m,self,s->slot,position);
            if (DistanceSquared(s->lastPosition,self->client->ps.origin)>9.0f*9.0f) {
                VectorCopy(self->client->ps.origin,s->lastPosition);
                s->progressTime=level.time;
            }
            if (level.time-s->progressTime > OBP_LIFT_STALL_TIMEOUT &&
                s->boardAlternateTries < 2) {
                // Do not revoke a valid slot and restart the queue because
                // the first entry edge is crowded. Try another floor-checked
                // approach while retaining this turn and its hard deadline.
                s->boardAlternateTries++;
                s->boardCrossing=0;
                // The previous attempt keeps selecting its blocked side.
                // Try the adjacent entrance facing our present world floor.
                if(s->edge==1 || s->edge==2)
                    s->edge=(self->client->ps.origin[1]>=
                        0.5f*(m->r.absmin[1]+m->r.absmax[1]))?3:4;
                else if(s->edge==3 || s->edge==4)
                    s->edge=(self->client->ps.origin[0]>=
                        0.5f*(m->r.absmin[0]+m->r.absmax[0]))?1:2;
                s->progressTime=level.time;
                if(trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=2 &&
                   level.time-s->lastBlockNotice>1800) {
                    s->lastBlockNotice=level.time;
                    trace_t blocking;
                    vec3_t aim,probe;
                    OBP_LiftSlot(m,self,s->slot,probe);
                    VectorSubtract(probe,self->client->ps.origin,aim);aim[2]=0;
                    if(VectorNormalize(aim)>0.01f)
                        VectorMA(self->client->ps.origin,28.0f,aim,probe);
                    else VectorCopy(self->client->ps.origin,probe);
                    trap_Trace(&blocking,self->client->ps.origin,self->r.mins,
                        self->r.maxs,probe,n,MASK_PLAYERSOLID);
                    G_Printf("AI_LIFT BOARD_STALL actor=%d mover=%d retry=%d edge=%d xy=%.1f foot=%.1f top=%.1f blocker=%d fraction=%.2f grounded=%d\n",
                        n,moverNum,s->boardAlternateTries,s->edge,
                        (double)OBP_LiftDistanceXY(self->client->ps.origin,m),
                        (double)foot,(double)m->r.absmax[2],
                        blocking.entityNum,(double)blocking.fraction,
                        self->client->ps.groundEntityNum);
                }
            }
            // Keep the assigned slot through a short local blockage. Only
            // the independent BOARD_TIMEOUT or loss of the floor ends it.
            if (s->reserveUntil-level.time<1000 &&
                level.time-s->progressTime<1000 &&
                level.time-s->boardSince<4000)
                s->reserveUntil=level.time+1700;
            OBP_LiftRequestBoardingClearance(self,m,s);
            cmd->upmove=0;
            if (!OBP_LiftBoardStep(self,cmd,m,s)) {
                cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
                if(level.time-s->lastBlockNotice>1200 &&
                   trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=2) {
                    s->lastBlockNotice=level.time;
                    G_Printf("AI_LIFT BOARD_BLOCKED actor=%d mover=%d class=%s top=%.1f foot=%.1f edge=%d waiting=%dms\n",
                        n,moverNum,m->classname,(double)m->r.absmax[2],
                        (double)foot,s->edge,level.time-s->boardSince);
                }
            }
            return qtrue;
        }
    }

    if (s->phase!=OBP_LIFT_WAIT) s->phase=OBP_LIFT_WAIT;
    if(level.time-s->since>OBP_LIFT_MAX_WAIT)
        return OBP_LiftGiveUp(self,cmd,m,NULL,"QUEUE_EXPIRED");

    // The same FIFO queue must apply when the platform is elsewhere.
    // Previously the absent-car path staged every bot with (id*13)%9,
    // stacking 128 actors at nine points and blocking the entrance on arrival.
    rank=0;
    for(int i=0;i<level.num_entities;i++) {
        obpLiftActor_t *w=&obpLiftActors[i];
        if(i==n || w->moverPlusOne!=moverNum+1 || w->phase!=OBP_LIFT_WAIT ||
           w->lastRun<level.time-1100 ||
           fabsf(w->floorZ-s->floorZ)>54.0f) continue;
        if(!OBP_LiftSameActor(w,&g_entities[i]))continue;
        if(w->since<s->since || (w->since==s->since && i<n)) rank++;
    }
    cap=OBP_LiftCapacity(m,self);
    // R188: reserve no more than TWO nearby outside waiters per landing.
    // The actively boarding passengers have their own physical car slots;
    // the other 100+ actors must choose a different route, not occupy the
    // next ring around the door or block passengers exiting this lift.
    if(rank>=OBP_LIFT_MAX_QUEUE)
        return OBP_LiftGiveUp(self,cmd,m,NULL,"QUEUE_OVERFLOW");
    /* Followers can have an authored route through the car, but are not
     * permitted to take its doorway for unrelated fighting while two people
     * are already waiting. Overflow receives a mover-specific route ban. */
    if(!OBP_LiftStopped(m) ||
       !OBP_LiftBoardableHeight(m->r.absmax[2],s->floorZ)) {
        cmd->upmove=0;
        /* One FIFO head may physically call an absent stationary car from
         * proved WORLD support. Everyone else keeps the existing queue and
         * timeout rules. No trigger or mover callback is invoked here. */
        if (rank==0 && OBP_LiftStopped(m) &&
            OBP_LiftCallFromLanding(self,cmd,m,s)) return qtrue;
        s->callTriggerPlusOne=s->callSafeUntil=0;
        if(!OBP_LiftQueuePlace(self,cmd,m,s,rank))
            return OBP_LiftGiveUp(self,cmd,m,NULL,"NO_SAFE_QUEUE_BAY");
        return qtrue;
    }
    s->callTriggerPlusOne=s->callSafeUntil=0;
    OBP_LiftCount(m,n,&occupied,used);
    if (OBP_LiftYieldBoardingLane(self,cmd,m,s)) return qtrue;
    if (level.time>=s->retryUntil && rank<cap && occupied<cap &&
        !OBP_LiftBoardingLaneBusy(m,self,s->floorZ) &&
        !OBP_LiftHasUnload(m) &&
        OBP_LiftStopped(m) && OBP_LiftBoardableHeight(m->r.absmax[2],s->floorZ)) {
        /* Allocate the closest AVAILABLE central slot, not the first slot
         * in numeric order. Four simultaneous paths to a distant corner
         * crossed through one another and could block the only entrance. */
        int bestSlot=-1;
        float bestCost=1.0e30f;
        for(int k=0;k<cap;k++) {
            trace_t hit;
            float cost;
            if(used[k])continue;
            OBP_LiftSlot(m,self,k,position);
            if(!OBP_LiftSlotSupported(m,self,position))continue;
            trap_Trace(&hit,position,self->r.mins,self->r.maxs,
                position,n,CONTENTS_BODY);
            if(hit.startsolid || hit.allsolid)continue;
            cost=DistanceSquared(position,self->client->ps.origin);
            if(cost<bestCost) {bestCost=cost;bestSlot=k;}
        }
        if(bestSlot>=0) {
            s->slot=bestSlot;
            s->phase=OBP_LIFT_BOARD;
            OBP_LiftInvalidateCount(moverNum);
            if(trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=1)
                G_Printf("AI_LIFT ADMITTED actor=%d mover=%d slot=%d xy=%.1f foot=%.1f car=%.1f\n",
                    n,moverNum,bestSlot,(double)OBP_LiftDistanceXY(self->client->ps.origin,m),
                    (double)foot,(double)m->r.absmax[2]);
            s->reserveUntil=level.time+OBP_LIFT_BOARD_TIMEOUT;
            s->boardSince=level.time;
            s->edge=0;
            s->boardCrossing=0;
            s->boardAlternateTries=0;
            s->progressTime=level.time;
            VectorCopy(self->client->ps.origin,s->lastPosition);
            cmd->upmove=0;
            if (!OBP_LiftBoardStep(self,cmd,m,s)) {
                cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
                if(trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=2)
                    G_Printf("AI_LIFT BOARD_FIRST_STEP_BLOCKED actor=%d mover=%d class=%s\n",
                        n,moverNum,m->classname);
            }
            return qtrue;
        }
    }
    if(OBP_LiftStopped(m) &&
       trap_Cvar_VariableIntegerValue("g_aiLiftDebug")>=2 &&
       level.time>=obpLiftDebugNext) {
        obpLiftDebugNext=level.time+1200;
        G_Printf("AI_LIFT WAIT_NOT_ADMITTED actor=%d mover=%d rank=%d cap=%d occupied=%d heightOK=%d unload=%d retry=%d\n",
            n,moverNum,rank,cap,occupied,
            OBP_LiftBoardableHeight(m->r.absmax[2],s->floorZ),
            OBP_LiftHasUnload(m),s->retryUntil-level.time);
    }
    if(OBP_LiftEvacuateShaft(self,cmd,m,qfalse))return qtrue;
    // Leave the car approach clear, even if arriving from the far side.
    cmd->upmove=0;
    if(!OBP_LiftQueuePlace(self,cmd,m,s,rank))
        return OBP_LiftGiveUp(self,cmd,m,NULL,"NO_SAFE_QUEUE_BAY");
    return qtrue;
}

qboolean G_AILiftCommand(gentity_t *self,usercmd_t *cmd)
{
    qboolean owned=OBP_LiftCommand(self,cmd);
    if (owned && self && self->client && self->s.number>=0 && self->s.number<MAX_GENTITIES) {
        const obpLiftActor_t *s=&obpLiftActors[self->s.number];
        int mover=s->moverPlusOne-1;
        if (mover>=0 && mover<level.num_entities &&
            (s->phase==OBP_LIFT_WAIT || s->phase==OBP_LIFT_BOARD ||
             (s->phase==OBP_LIFT_RIDE && !s->moved)) &&
            OBP_LiftIsMover(&g_entities[mover]) && OBP_LiftStopped(&g_entities[mover]))
            OBP_LiftContactInput(self,cmd,&g_entities[mover]);
    }
    return owned;
}


