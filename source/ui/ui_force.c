//
/*
=======================================================================

FORCE INTERFACE 

=======================================================================
*/

// use this to get a demo build without an explicit demo build, i.e. to get the demo ui files to build
#include "ui_local.h"
#include "../qcommon/qfiles.h"
#include "ui_force.h"

int uiForceSide = FORCE_LIGHTSIDE;
int uiJediNonJedi = -1;  //racc - indicates if we're jedi or merc while in jediVsMerc mode.  -1 == unknown
int uiForceRank = FORCE_MASTERY_JEDI_KNIGHT;
int uiMaxRank = MAX_FORCE_RANK;
int uiMaxPoints = 20;
int	uiForceUsed = 0;
int uiForceAvailable=0;

extern const char *UI_TeamName(int team);

qboolean gTouchedForce = qfalse;
vmCvar_t	ui_freeSaber, ui_forcePowerDisable;

void Menu_ShowItemByName(menuDef_t *menu, const char *p, qboolean bShow);

int uiForceStarShaders[NUM_FORCE_STAR_IMAGES][2];
int uiSaberColorShaders[NUM_SABER_COLORS];
void UI_InitForceShaders(void)
{
	uiForceStarShaders[0][0] = trap_R_RegisterShaderNoMip("forcestar0");
	uiForceStarShaders[0][1] = trap_R_RegisterShaderNoMip("forcestar0");
	uiForceStarShaders[1][0] = trap_R_RegisterShaderNoMip("forcecircle1");
	uiForceStarShaders[1][1] = trap_R_RegisterShaderNoMip("forcestar1");
	uiForceStarShaders[2][0] = trap_R_RegisterShaderNoMip("forcecircle2");
	uiForceStarShaders[2][1] = trap_R_RegisterShaderNoMip("forcestar2");
	uiForceStarShaders[3][0] = trap_R_RegisterShaderNoMip("forcecircle3");
	uiForceStarShaders[3][1] = trap_R_RegisterShaderNoMip("forcestar3");
	uiForceStarShaders[4][0] = trap_R_RegisterShaderNoMip("forcecircle4");
	uiForceStarShaders[4][1] = trap_R_RegisterShaderNoMip("forcestar4");
	uiForceStarShaders[5][0] = trap_R_RegisterShaderNoMip("forcecircle5");
	uiForceStarShaders[5][1] = trap_R_RegisterShaderNoMip("forcestar5");
	uiForceStarShaders[6][0] = trap_R_RegisterShaderNoMip("forcecircle6");
	uiForceStarShaders[6][1] = trap_R_RegisterShaderNoMip("forcestar6");
	uiForceStarShaders[7][0] = trap_R_RegisterShaderNoMip("forcecircle7");
	uiForceStarShaders[7][1] = trap_R_RegisterShaderNoMip("forcestar7");
	uiForceStarShaders[8][0] = trap_R_RegisterShaderNoMip("forcecircle8");
	uiForceStarShaders[8][1] = trap_R_RegisterShaderNoMip("forcestar8");
	uiForceStarShaders[9][0] = trap_R_RegisterShaderNoMip("gfx/menus/forcecircle9");
	uiForceStarShaders[9][1] = trap_R_RegisterShaderNoMip("gfx/menus/forcestar9");
	uiForceStarShaders[10][0] = trap_R_RegisterShaderNoMip("gfx/menus/forcecircle10");
	uiForceStarShaders[10][1] = trap_R_RegisterShaderNoMip("gfx/menus/forcestar10");

	uiSaberColorShaders[SABER_RED]		= trap_R_RegisterShaderNoMip("menu/art/saber_red");
	uiSaberColorShaders[SABER_ORANGE]	= trap_R_RegisterShaderNoMip("menu/art/saber_orange");
	uiSaberColorShaders[SABER_YELLOW]	= trap_R_RegisterShaderNoMip("menu/art/saber_yellow");
	uiSaberColorShaders[SABER_GREEN]	= trap_R_RegisterShaderNoMip("menu/art/saber_green");
	uiSaberColorShaders[SABER_BLUE]		= trap_R_RegisterShaderNoMip("menu/art/saber_blue");
	uiSaberColorShaders[SABER_PURPLE]	= trap_R_RegisterShaderNoMip("menu/art/saber_purple");
	uiSaberColorShaders[SABER_CYAN]	= trap_R_RegisterShaderNoMip("menu/art/saber_cyan");
}


//[ExpSys]
int NumberOfSkillRanks(int skill)
{//returns the number of ranks that a given skill has.
	//[NewUI]
	int i=0;
	for(i=0;i<NUM_TOTAL_SKILLS;i++)
	{
		if(uiRank[i].skillNum == skill)
			return uiRank[i].numRanks;
	}
	//[/NewUI]
return 3;
}
//[/ExpSys]


// Draw the stars spent on the current force power
void UI_DrawForceStars(rectDef_t *rect, float scale, vec4_t color, int textStyle, int forceindex, int val, int min, int max) 
{
	int	i,pad = 4;
	int	xPos,width = 16;
	int starcolor;

	//[ExpSys]
	max = NumberOfSkillRanks(forceindex);
	//[/ExpSys]

	if (val < min || val > max) 
	{
		val = min;
	}

	if (1)	// if (val)
	{
		xPos = rect->x;

		for (i=FORCE_LEVEL_1;i<=max;i++)
		{
			starcolor = bgForcePowerCost[forceindex][i];

			if(uiRank[forceindex].disabled)
			{
				vec4_t grColor = {0.2f, 0.2f, 0.2f, 1.0f};
				trap_R_SetColor(grColor);
			}

			//[ExpSys]
			if(starcolor != 0)
			{//only render if the force skill at this level costs something.
				if (val >= i)
				{	// Draw a star.
					UI_DrawHandlePic( xPos, rect->y+6, width, width, uiForceStarShaders[starcolor][1] );
				}
				else
				{	// Draw a circle.
					UI_DrawHandlePic( xPos, rect->y+6, width, width, uiForceStarShaders[starcolor][0] );
				}
			}

			/*
			if (val >= i)
			{	// Draw a star.
				UI_DrawHandlePic( xPos, rect->y+6, width, width, uiForceStarShaders[starcolor][1] );
			}
			else
			{	// Draw a circle.
				UI_DrawHandlePic( xPos, rect->y+6, width, width, uiForceStarShaders[starcolor][0] );
			}
			*/
			//[/ExpSys]

			if(uiRank[forceindex].disabled)
			{
				trap_R_SetColor(NULL);
			}

			xPos += width + pad;
		}
	}
}

// Set the client's force power layout.
void UI_UpdateClientForcePowers(const char *teamArg)
{
	//[ExpSys]
	char newForceString[MAX_FORCE_PROFILE_STRING];
	char saber1[MAX_QPATH];
	char saber2[MAX_QPATH];
	int i;
	//Q_strcat
	strncpy(newForceString,va("%i-%i-",uiForceRank, uiForceSide),sizeof(newForceString));

	for(i = 0; i < NUM_TOTAL_SKILLS; i++)
	{
		int rank = uiRank[i].uiForcePowersRank;

		if (rank < FORCE_LEVEL_0)
		{
			rank = FORCE_LEVEL_0;
		}
		else if (rank > FORCE_LEVEL_3)
		{
			rank = FORCE_LEVEL_3;
		}

		Q_strcat(newForceString, sizeof(newForceString), va("%i", rank));
	}

	/* R96: mirror vanilla JKA's authoritative local profile write.  The OBP
	 * extended-skill version had dropped this Cvar_Set and only sent forcechanged
	 * to an already-running server.  Selections made before starting a map were
	 * therefore not archived/userinfo and the new map could receive the engine
	 * fallback profile instead. */
	trap_Cvar_Set("forcepowers", newForceString);

	/* R97: copy the hilt cvars into stable local buffers and send them in the
	 * same forcechanged command. CVAR_USERINFO propagation can arrive one packet
	 * after the team command; carrying them explicitly guarantees ClientSpawn
	 * sees the selected hilts on spawn 1. */
	Q_strncpyz(saber1, UI_Cvar_VariableString("ui_saber"), sizeof(saber1));
	Q_strncpyz(saber2, UI_Cvar_VariableString("ui_saber2"), sizeof(saber2));
	trap_Cvar_Set("saber1", saber1);
	trap_Cvar_Set("saber2", saber2);

	if (gTouchedForce)
	{
		if (teamArg && teamArg[0])
		{
			trap_Cmd_ExecuteText(EXEC_APPEND,
				va("forcechanged \"%s\" %s \"%s\" \"%s\"\n",
					teamArg, newForceString, saber1, saber2));
		}
		else
		{
			trap_Cmd_ExecuteText(EXEC_APPEND,
				va("forcechanged x %s \"%s\" \"%s\"\n",
					newForceString, saber1, saber2));
		}
	}

	gTouchedForce = qfalse;
}

//[ForceTypeVisibility]
// Keep Force type rows hidden until their corresponding base Force power has
// actually been acquired. This mirrors the weapon-type UI behavior below where
// setsk_pistola/setsk_pistolb etc. depend on SK_PISTOL being owned.
//
// This is intentionally separated from UpdateForceUsed because ingame force
// side/group refreshes can call Menu_ShowItemByName on broad groups later,
// making individual type rows visible again unless we re-apply this filter.
typedef struct forceTypeVisibility_s
{
	const char *menuName;
	const char *itemName;
	int basePower;
	int typeSkill;
} forceTypeVisibility_t;

void UI_UpdateForceTypeVisibility(void)
{
	static const forceTypeVisibility_t forceTypeVisibility[] =
	{
		{ "ingame_playerforce1", "setsk_pusha",        FP_PUSH,        SK_PUSHA },
		{ "ingame_playerforce1", "setsk_pulla",        FP_PULL,        SK_PULLA },
		{ "ingame_playerforce2", "setsk_heala",        FP_HEAL,        SK_HEALA },
		{ "ingame_playerforce2", "setsk_protecta",     FP_PROTECT,     SK_PROTECTA },
		{ "ingame_playerforce2", "setsk_absorba",      FP_ABSORB,      SK_ABSORBA },
		{ "ingame_playerforce2", "setsk_telepathya",   FP_TELEPATHY,   SK_TELEPATHYA },
		{ "ingame_playerforce2", "setsk_stasisa",      FP_TEAM_HEAL,   SK_STASISA },
		{ "ingame_playerforce2", "setsk_gripa",        FP_GRIP,        SK_GRIPA },
		{ "ingame_playerforce2", "setsk_lightninga",   FP_LIGHTNING,   SK_LIGHTNINGA },
		{ "ingame_playerforce2", "setsk_draina",       FP_DRAIN,       SK_DRAINA },
		{ "ingame_playerforce2", "setsk_ragea",        FP_RAGE,        SK_RAGEA },
		{ "ingame_playerforce2", "setsk_destructiona", FP_TEAM_FORCE,  SK_DESTRUCTIONA }
	};
	int i;

	for (i = 0; i < (int)(sizeof(forceTypeVisibility) / sizeof(forceTypeVisibility[0])); i++)
	{
		menuDef_t *menu = Menus_FindByName(forceTypeVisibility[i].menuName);
		qboolean show = (uiRank[forceTypeVisibility[i].basePower].uiForcePowersRank >= FORCE_LEVEL_1) ? qtrue : qfalse;

		if (!show)
		{
			uiRank[NUM_FORCE_POWERS + forceTypeVisibility[i].typeSkill].uiForcePowersRank = 0;
		}

		if (menu)
		{
			Menu_ShowItemByName(menu, forceTypeVisibility[i].itemName, show);
		}
	}
}
//[/ForceTypeVisibility]

int UI_TranslateFCFIndex(int index)
{
	if (uiForceSide == FORCE_LIGHTSIDE)
	{
		return index-uiInfo.forceConfigLightIndexBegin;
	}

	return index-uiInfo.forceConfigDarkIndexBegin;
}

void UI_SaveForceTemplate()
{
	char *selectedName = UI_Cvar_VariableString("ui_SaveFCF");
	char fcfString[MAX_FORCE_PROFILE_STRING];
	char forceStringValue[4];
	fileHandle_t f;
	int strPlace = 0;
	int forcePlace = 0;
	int i = 0;
	qboolean foundFeederItem = qfalse;

	if (!selectedName || !selectedName[0])
	{
		Com_Printf("You did not provide a name for the template.\n");
		return;
	}

	if (uiForceSide == FORCE_LIGHTSIDE)
	{ //write it into the light side folder
		trap_FS_FOpenFile(va("forcecfg/light/%s.fcf", selectedName), &f, FS_WRITE);
	}
	else
	{ //if it isn't light it must be dark
		trap_FS_FOpenFile(va("forcecfg/dark/%s.fcf", selectedName), &f, FS_WRITE);
	}

	if (!f)
	{
		Com_Printf("There was an error writing the template file (read-only?).\n");
		return;
	}

	Com_sprintf(fcfString, sizeof(fcfString), "%i-%i-", uiForceRank, uiForceSide);
	strPlace = strlen(fcfString);

	while (forcePlace < NUM_FORCE_POWERS)
	{
		Com_sprintf(forceStringValue, sizeof(forceStringValue), "%i", uiRank[forcePlace].uiForcePowersRank);
		//Just use the force digit even if multiple digits. Shouldn't be longer than 1.
		fcfString[strPlace] = forceStringValue[0];
		strPlace++;
		forcePlace++;
	}
	fcfString[strPlace] = '\n';
	fcfString[strPlace+1] = 0;

	trap_FS_Write(fcfString, strlen(fcfString), f);
	trap_FS_FCloseFile(f);

	Com_Printf("Template saved as \"%s\".\n", selectedName);

	//Now, update the FCF list
	UI_LoadForceConfig_List();

	//Then, scroll through and select the template for the file we just saved
	while (i < uiInfo.forceConfigCount)
	{
		if (!Q_stricmp(uiInfo.forceConfigNames[i], selectedName))
		{
			if ((uiForceSide == FORCE_LIGHTSIDE && uiInfo.forceConfigSide[i]) ||
				(uiForceSide == FORCE_DARKSIDE && !uiInfo.forceConfigSide[i]))
			{
				Menu_SetFeederSelection(NULL, FEEDER_FORCECFG, UI_TranslateFCFIndex(i), NULL);
				foundFeederItem = qtrue;
			}
		}

		i++;
	}

	//Else, go back to 0
	if (!foundFeederItem)
	{
		Menu_SetFeederSelection(NULL, FEEDER_FORCECFG, 0, NULL);
	}
}

/* The main skill unlocks one of the two character selector rows. */
static void UI_UpdateSpecialCharacterVisibility(void)
{
    menuDef_t *menu = Menus_FindByName("ingame_player3");
    const qboolean unlocked =
        (uiRank[NUM_FORCE_POWERS+SK_SPECIALCHARACTER].uiForcePowersRank >= FORCE_LEVEL_1);

    if (menu)
    {
        Menu_ShowItemByName(menu, "specialCharacterSkills", unlocked);
        Menu_ShowItemByName(menu, "specialChooseHint", unlocked);
        Menu_ShowItemByName(menu, "specialUnlockHint", !unlocked);
        if (!unlocked)
        {
            Menu_ShowItemByName(menu, "obp_word_specialcharactera", qfalse);
            Menu_ShowItemByName(menu, "obp_word_specialcharacterb", qfalse);
        }
    }
}

uiRank_t prevRank[NUM_TOTAL_SKILLS];
// 
extern qboolean UI_TrueJediEnabled( void );
void UpdateForceUsed()
{//racc - updates the current force powers setup based on current powers selected.
	int curpower, currank,spentInForce=0,i;
	menuDef_t *menu;
	menuDef_t *menu2;
	// Currently we don't make a distinction between those that wish to play Jedi of lower than maximum skill.
	uiForceRank = uiMaxRank;

	uiForceUsed = 0;
	//[ExpSys]
	uiForceAvailable = uiMaxRank;
	//uiForceAvailable = forceMasteryPoints[uiForceRank];
	//[/ExpSys]

	/*
	 * R95 profile-state safety: every serialized Force/skill rank is a single
	 * 0..3 digit.  Never let stale UI state index bgForcePowerCost outside that
	 * range while a rank-update/profile round trip is in progress.
	 */
	for (i = 0; i < NUM_TOTAL_SKILLS; i++)
	{
		if (uiRank[i].uiForcePowersRank < FORCE_LEVEL_0)
		{
			uiRank[i].uiForcePowersRank = FORCE_LEVEL_0;
		}
		else if (uiRank[i].uiForcePowersRank > FORCE_LEVEL_3)
		{
			uiRank[i].uiForcePowersRank = FORCE_LEVEL_3;
		}
	}

	//[ExpSys]
	/* don't automatically give Force jump
	// Make sure that we have one freebie in jump.
	if (uiRank[FP_LEVITATION].uiForcePowersRank<1)
	{
		uiRank[FP_LEVITATION].uiForcePowersRank=1;
	}
	*/
	//[/ExpSys]

	if ( UI_TrueJediEnabled() )
	{//true jedi mode is set
		if ( uiJediNonJedi == -1 )
		{//racc - we haven't determined if we're a jedi or merc yet.
			int x = 0;
			qboolean clear = qfalse, update = qfalse;
			uiJediNonJedi = FORCE_NONJEDI;
			while ( x < NUM_FORCE_POWERS )
			{//if any force power is set, we must be a jedi
				if ( x == FP_LEVITATION || x == FP_SABER_OFFENSE )
				{
					if ( uiRank[x].uiForcePowersRank > 1 )
					{
						uiJediNonJedi = FORCE_JEDI;
						break;
					}
					else if ( uiRank[x].uiForcePowersRank > 0 )
					{
						clear = qtrue;
					}
				}
				else if ( uiRank[x].uiForcePowersRank > 0 )
				{
					uiJediNonJedi = FORCE_JEDI;
					break;
				}
				x++;
			}
			if ( uiJediNonJedi == FORCE_JEDI )
			{
				if ( uiRank[FP_SABER_OFFENSE].uiForcePowersRank < 1 )
				{
					uiRank[FP_SABER_OFFENSE].uiForcePowersRank=1;
					update = qtrue;
				}
			}
			else if ( clear )
			{
				x = 0;
				while ( x < NUM_FORCE_POWERS )
				{//clear all force
					uiRank[x].uiForcePowersRank = 0;
					x++;
				}
				update = qtrue;
			}
			if ( update )
			{
				int myTeam;
				myTeam = (int)(trap_Cvar_VariableValue("ui_myteam"));
				if ( myTeam != TEAM_SPECTATOR )
				{
					UI_UpdateClientForcePowers(UI_TeamName(myTeam));//will cause him to respawn, if it's been 5 seconds since last one
				}
				else
				{
					UI_UpdateClientForcePowers(NULL);//just update powers
				}
			}
		}
	}

	menu = Menus_FindByName("ingame_playerforce1");
	menu2 = Menus_FindByName("ingame_playerforce2");
	// Set the cost of the saberattack according to whether its free.
	
	char info[MAX_INFO_VALUE];
	int wDisable = 0;
	int	gametype = 0;

	/* Serverinfo must be populated before Info_ValueForKey reads it. */
	info[0] = '\0';
	trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );
	gametype = atoi(Info_ValueForKey(info, "g_gametype"));

	if (gametype == GT_DUEL || gametype == GT_POWERDUEL)
	{
		wDisable = atoi(Info_ValueForKey(info, "g_duelWeaponDisable"));
	}
	else
	{
		wDisable = atoi(Info_ValueForKey(info, "g_weaponDisable"));
	}	
	
	
	
	
	if (ui_freeSaber.integer && wDisable == WP_SABERSONLY)
	{	// Make saber free
//		bgForcePowerCost[FP_SABER_OFFENSE][FORCE_LEVEL_1] = 0;
//		bgForcePowerCost[FP_SABER_DEFENSE][FORCE_LEVEL_1] = 0;
		// Make sure that we have one freebie in saber if applicable.
		


			
		if (uiRank[FP_SABER_OFFENSE].uiForcePowersRank<1)
		{
			uiRank[FP_SABER_OFFENSE].uiForcePowersRank=1;
		}
		if (uiRank[FP_SEE].uiForcePowersRank >= FORCE_LEVEL_1
			&& uiRank[FP_SABER_DEFENSE].uiForcePowersRank<1)
		{
			uiRank[FP_SABER_DEFENSE].uiForcePowersRank=1;
		}
		else if (uiRank[FP_SEE].uiForcePowersRank <= FORCE_LEVEL_0)
		{
			uiRank[FP_SABER_DEFENSE].uiForcePowersRank=0;
			uiRank[FP_SABERTHROW].uiForcePowersRank=0;
		}

		if (menu)
		{
				Menu_ShowItemByName(menu, "setfp_saberattack", qtrue);
				Menu_ShowItemByName(menu, "lightsaberpowers", (uiRank[FP_SEE].uiForcePowersRank >= FORCE_LEVEL_1 && uiRank[FP_SABER_OFFENSE].uiForcePowersRank >= FORCE_LEVEL_1));
				Menu_ShowItemByName(menu, "setfp_bluestyle", qtrue); // soresu
				Menu_ShowItemByName(menu, "setfp_redstyle", qtrue);//djem so
				Menu_ShowItemByName(menu, "setfp_greenstyle", qtrue);//makashi
				Menu_ShowItemByName(menu, "setfp_purplestyle", qtrue);//juyo
				Menu_ShowItemByName(menu, "setfp_dualstyle", qtrue);//Dual
				Menu_ShowItemByName(menu, "setfp_staffstyle", qtrue);//Staff


				Menu_ShowItemByName(menu, "lightsaberpowers", (uiRank[FP_SEE].uiForcePowersRank >= FORCE_LEVEL_1 && uiRank[FP_SABER_OFFENSE].uiForcePowersRank >= FORCE_LEVEL_1));
				Menu_ShowItemByName(menu, "effectentry", qtrue);
				Menu_ShowItemByName(menu, "effectfield", qtrue);
				Menu_ShowItemByName(menu, "nosaber", qfalse);
			

		}
		if ( menu2 )
		{
			


		}
	}
	else
	{	// Make saber normal cost
		//[ExpSys]
		//use defines since we're tweaking these values for the experience system.
		bgForcePowerCost[FP_SABER_OFFENSE][FORCE_LEVEL_1] = SABER_OFFENSE_L1;
		bgForcePowerCost[FP_SABER_DEFENSE][FORCE_LEVEL_1] = SABER_DEFENSE_L1;
		//bgForcePowerCost[FP_SABER_OFFENSE][FORCE_LEVEL_1] = 1;
		//bgForcePowerCost[FP_SABER_DEFENSE][FORCE_LEVEL_1] = 1;	


		//Made Force Seeing Level 1 a pre-req to taking real Force powers.
		// Saber offense and saber styles are physical saber training, so they
		// remain legal for non-Force users. Saber defense/throw still require FP_SEE.
		if(uiRank[FP_SEE].uiForcePowersRank <= FORCE_LEVEL_0)
		{//can't use Force-based saber abilities if we aren't Force sensitive.
			uiRank[FP_SABERTHROW].uiForcePowersRank=0;
			uiRank[FP_SABER_DEFENSE].uiForcePowersRank=0;

			if (menu)
			{
				Menu_ShowItemByName(menu, "setfp_saberattack", qtrue);
				//[StanceSelection]
				Menu_ShowItemByName(menu, "setfp_bluestyle", qtrue);
				Menu_ShowItemByName(menu, "setfp_redstyle", qtrue);
				Menu_ShowItemByName(menu, "setfp_greenstyle", qtrue);
				Menu_ShowItemByName(menu, "setfp_purplestyle", qtrue);
				Menu_ShowItemByName(menu, "setfp_dualstyle", qtrue);
				Menu_ShowItemByName(menu, "setfp_staffstyle", qtrue);
				//[/StanceSelection]
				Menu_ShowItemByName(menu, "lightsaberpowers", qfalse);
				Menu_ShowItemByName(menu, "effectentry", qtrue);
				Menu_ShowItemByName(menu, "effectfield", qtrue);
				Menu_ShowItemByName(menu, "nosaber", qfalse);
			}
		}
		// Also, check if there is no saberattack.  If there isn't, there had better not be any defense or throw!
		if (uiRank[FP_SABER_OFFENSE].uiForcePowersRank<1)
		//if (uiRank[FP_SABER_OFFENSE].uiForcePowersRank<1)
		{
			Menu_ShowItemByName(menu, "setfp_saberattack", qtrue);
			//[/ExpSys]
			//[StanceSelection]
			uiRank[NUM_FORCE_POWERS+SK_BLUESTYLE].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_REDSTYLE].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_PURPLESTYLE].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_GREENSTYLE].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_DUALSTYLE].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_STAFFSTYLE].uiForcePowersRank=0;
			//[/StanceSelection]
			uiRank[FP_SABER_DEFENSE].uiForcePowersRank=0;
			uiRank[FP_SABERTHROW].uiForcePowersRank=0;
			if (menu  )
			{
				//[StanceSelection]
				Menu_ShowItemByName(menu, "setfp_bluestyle", qfalse);
				Menu_ShowItemByName(menu, "setfp_redstyle", qfalse);
				Menu_ShowItemByName(menu, "setfp_greenstyle", qfalse);
				Menu_ShowItemByName(menu, "setfp_purplestyle", qfalse);
				Menu_ShowItemByName(menu, "setfp_dualstyle", qfalse);
				Menu_ShowItemByName(menu, "setfp_staffstyle", qfalse);
				//[/StanceSelection]
				Menu_ShowItemByName(menu, "lightsaberpowers", qfalse);
				Menu_ShowItemByName(menu, "effectentry", qfalse);
				Menu_ShowItemByName(menu, "effectfield", qfalse);
				Menu_ShowItemByName(menu, "nosaber", qtrue);
				

				

			}
			if ( menu2 )
			{
			


			}
		}
		else
		{
			if (menu  )
			{
				Menu_ShowItemByName(menu, "lightsaberpowers", (uiRank[FP_SEE].uiForcePowersRank >= FORCE_LEVEL_1 && uiRank[FP_SABER_OFFENSE].uiForcePowersRank >= FORCE_LEVEL_1));
				Menu_ShowItemByName(menu, "setfp_bluestyle", qtrue); // soresu
				Menu_ShowItemByName(menu, "setfp_redstyle", qtrue);//djem so
				Menu_ShowItemByName(menu, "setfp_greenstyle", qtrue);//makashi
				Menu_ShowItemByName(menu, "setfp_purplestyle", qtrue);//juyo
				Menu_ShowItemByName(menu, "setfp_dualstyle", qtrue);//Dual
				Menu_ShowItemByName(menu, "setfp_staffstyle", qtrue);//Staff


				Menu_ShowItemByName(menu, "lightsaberpowers", (uiRank[FP_SEE].uiForcePowersRank >= FORCE_LEVEL_1 && uiRank[FP_SABER_OFFENSE].uiForcePowersRank >= FORCE_LEVEL_1));
				Menu_ShowItemByName(menu, "effectentry", qtrue);
				Menu_ShowItemByName(menu, "effectfield", qtrue);
				Menu_ShowItemByName(menu, "nosaber", qfalse);


			}
			if ( menu2 )
			{
			


			}
			
			
		}
		

	}

	for(i=0;i<NUM_FORCE_POWERS;i++)
	{
		
		if(uiRank[i].uiForcePowersRank == FORCE_LEVEL_3)
		{
			spentInForce += bgForcePowerCost[i][1];
			spentInForce += bgForcePowerCost[i][2];
			spentInForce += bgForcePowerCost[i][3];
		}
		else if(uiRank[i].uiForcePowersRank == FORCE_LEVEL_2)
		{
			spentInForce += bgForcePowerCost[i][1];
			spentInForce += bgForcePowerCost[i][2];
		}
		else
			spentInForce += bgForcePowerCost[i][uiRank[i].uiForcePowersRank];
	}
/*
	if(spentInForce)
	{
		for(i=NUM_FORCE_POWERS;i<NUM_FORCE_POWERS+SK_DISRUPTOR+1;i++)
		{
			if(uiRank[i].uiForcePowersRank > FORCE_LEVEL_1)
				uiRank[i].uiForcePowersRank = FORCE_LEVEL_1;
		}
		if(uiRank[NUM_FORCE_POWERS+SK_FLECHETTE].uiForcePowersRank > FORCE_LEVEL_1)
			uiRank[NUM_FORCE_POWERS+SK_FLECHETTE].uiForcePowersRank = 1;
		
		for(i=NUM_FORCE_POWERS+SK_TRIPMINE;i<NUM_FORCE_POWERS+SK_WRIST+1;i++)
		{
			if(uiRank[i].uiForcePowersRank > FORCE_LEVEL_1)
				uiRank[i].uiForcePowersRank = FORCE_LEVEL_1;
		}
		for(i=NUM_FORCE_POWERS+SK_POISONGAS;i<NUM_FORCE_POWERS+SK_GRAPPLE+1;i++)
		{
			if(uiRank[i].uiForcePowersRank > FORCE_LEVEL_1)
				uiRank[i].uiForcePowersRank = FORCE_LEVEL_1;
		}

	}
*/

	if(uiRank[FP_LEVITATION].uiForcePowersRank >= FORCE_LEVEL_1)
	{
		if(uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank >= FORCE_LEVEL_1)
		{//We have both jump and JP
		// Ensi fixme prevRank is an array, checking boolean in if and else if is always true
			if(prevRank && prevRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank == 0)
			{//Just bought JP
				uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank = 0;
			}
			else if(prevRank && prevRank[FP_LEVITATION].uiForcePowersRank == 0)
			{//Just bought jump
				uiRank[FP_LEVITATION].uiForcePowersRank = 0;
			}
		}
		
	}


	/*
	if(uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank >= FORCE_LEVEL_1)
	{
		uiRank[FP_LEVITATION].uiForcePowersRank=0;
	}
	*/

	//[Repeater]
//	if(uiRank[NUM_FORCE_POWERS+SK_REPEATER].uiForcePowersRank < FORCE_LEVEL_3)
//	{
//		uiRank[NUM_FORCE_POWERS+SK_REPEATERUPGRADE].uiForcePowersRank = 0;
//		menu = Menus_FindByName("ingame_playergunnery");
//		if(menu)
//		Menu_ShowItemByName(menu, "repeaterupgrade", qfalse);
//	}
//	else
//	{
//		menu = Menus_FindByName("ingame_playergunnery");
//		if(menu)
//		Menu_ShowItemByName(menu, "repeaterupgrade", qtrue);
//	}
	//[/Repeater]
	//[BlasterRateOfFireUpgrade]
//	if(uiRank[NUM_FORCE_POWERS+SK_BLASTER].uiForcePowersRank < FORCE_LEVEL_3)
//	{
//		uiRank[NUM_FORCE_POWERS+SK_BLASTERRATEOFFIREUPGRADE].uiForcePowersRank = 0;
//		menu = Menus_FindByName("ingame_playergunnery");
//		if(menu)
//		Menu_ShowItemByName(menu, "blasterrateoffire", qfalse);
//	}
//	else
//	{
//		menu = Menus_FindByName("ingame_playergunnery");
//		if(menu)
//		Menu_ShowItemByName(menu, "blasterrateoffire", qtrue);
//	}
	//[/BlasterRateOfFireUpgrade]

	//[ExpSys]
	menu = Menus_FindByName("ingame_playerforce1");
	menu2 = Menus_FindByName("ingame_playerforce2");
	//Made Force Seeing Level 1 a pre-req to taking real Force powers; saber offense/styles are physical saber training.
	if(uiRank[FP_SEE].uiForcePowersRank <= FORCE_LEVEL_0)
	{//can't use the force if we aren't Force sensitive.
		int i;
		for(i = 0; i < FP_SEE; i++) //saber powers set above!
		{
			uiRank[i].uiForcePowersRank = 0;
		}
		uiRank[FP_SABER_DEFENSE].uiForcePowersRank = 0;
		uiRank[FP_SABERTHROW].uiForcePowersRank = 0;
			uiRank[NUM_FORCE_POWERS+SK_PUSHA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_PULLA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_HEALA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_PROTECTA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_ABSORBA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_TELEPATHYA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_STASISA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_GRIPA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_LIGHTNINGA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_DRAINA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_RAGEA].uiForcePowersRank=0;
			uiRank[NUM_FORCE_POWERS+SK_DESTRUCTIONA].uiForcePowersRank=0;
		
		if(menu )
		{
			Menu_ShowItemByName(menu, "notforcesensitive", qtrue);
			Menu_ShowItemByName(menu, "neutralpowers", qfalse);
			Menu_ShowItemByName(menu, "lightsaberpowers", qfalse);

			
			
		}
		if(menu2 )
		{
			Menu_ShowItemByName(menu2, "darkpowers", qfalse);
			Menu_ShowItemByName(menu2, "lightpowers", qfalse);
			
		}
	}
	else
	{
		if(menu  )
		{
			Menu_ShowItemByName(menu, "notforcesensitive", qfalse);
			Menu_ShowItemByName(menu, "neutralpowers", qtrue);
			Menu_ShowItemByName(menu, "lightsaberpowers", (uiRank[FP_SEE].uiForcePowersRank >= FORCE_LEVEL_1 && uiRank[FP_SABER_OFFENSE].uiForcePowersRank >= FORCE_LEVEL_1));

			

		}
		if( menu2 )
		{
			Menu_ShowItemByName(menu2, "darkpowers", qtrue);
			Menu_ShowItemByName(menu2, "lightpowers", qtrue);

		}

	}
	
	
	
	//[ForceTypeVisibility]
	// Force type rows follow the exact same pattern as weapon type rows below:
	// if the base power is not acquired, clear the dependent type rank and hide
	// all menu items with that name. If the base power is acquired, show them.
	if(uiRank[FP_PUSH].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_PUSHA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_pusha", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_pusha", qtrue);
	}

	if(uiRank[FP_PULL].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_PULLA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_pulla", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_pulla", qtrue);
	}

	if(uiRank[FP_HEAL].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_HEALA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_heala", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_heala", qtrue);
	}

	if(uiRank[FP_PROTECT].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_PROTECTA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_protecta", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_protecta", qtrue);
	}

	if(uiRank[FP_ABSORB].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_ABSORBA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_absorba", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_absorba", qtrue);
	}

	if(uiRank[FP_TELEPATHY].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_TELEPATHYA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_telepathya", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_telepathya", qtrue);
	}

	if(uiRank[FP_TEAM_HEAL].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_STASISA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_stasisa", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_stasisa", qtrue);
	}

	if(uiRank[FP_GRIP].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_GRIPA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_gripa", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_gripa", qtrue);
	}

	if(uiRank[FP_LIGHTNING].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_LIGHTNINGA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_lightninga", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_lightninga", qtrue);
	}

	if(uiRank[FP_DRAIN].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_DRAINA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_draina", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_draina", qtrue);
	}

	if(uiRank[FP_RAGE].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_RAGEA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_ragea", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_ragea", qtrue);
	}

	if(uiRank[FP_TEAM_FORCE].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_DESTRUCTIONA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_destructiona", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_destructiona", qtrue);
	}
	//[/ForceTypeVisibility]

	if(uiRank[NUM_FORCE_POWERS+SK_OLD].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_OLDA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_olda", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_olda", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_OLD].uiForcePowersRank < FORCE_LEVEL_1)
	{
		uiRank[NUM_FORCE_POWERS+SK_OLDB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_oldb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_oldb", qtrue);
	}	
	
	
	
	
	
	
	if(uiRank[NUM_FORCE_POWERS+SK_PISTOL].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_PISTOLA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_pistola", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_pistola", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_PISTOL].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_PISTOLB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_pistolb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_pistolb", qtrue);
	}







	if(uiRank[NUM_FORCE_POWERS+SK_BLASTER].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_BLASTERA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_blastera", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_blastera", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_BLASTER].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_BLASTERB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_blasterb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_blasterb", qtrue);
	}	
	
	
	
	
	
	
	
	
	
	if(uiRank[NUM_FORCE_POWERS+SK_BOWCASTER].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_BOWCASTERA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_bowcastera", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_bowcastera", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_BOWCASTER].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_BOWCASTERB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_bowcasterb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_bowcasterb", qtrue);
	}









	if(uiRank[NUM_FORCE_POWERS+SK_DEMP2].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_DEMP2A].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_demp2a", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_demp2a", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_DEMP2].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_DEMP2B].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_demp2b", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_demp2b", qtrue);
	}



















	if(uiRank[NUM_FORCE_POWERS+SK_DISRUPTOR].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_DISRUPTORA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_disruptora", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_disruptora", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_DISRUPTOR].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_DISRUPTORB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_disruptorb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_disruptorb", qtrue);
	}
	
	
	
	
	
	
	
	
	
	
	
	if(uiRank[NUM_FORCE_POWERS+SK_REPEATER].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_REPEATERA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_repeatera", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_repeatera", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_REPEATER].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_REPEATERB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_repeaterb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_repeaterb", qtrue);
	}	
	
	
	
	
	
	
	
	
	
	
	if(uiRank[NUM_FORCE_POWERS+SK_FLECHETTE].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_FLECHETTEA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_flechettea", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_flechettea", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_FLECHETTE].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_FLECHETTEB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_flechetteb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_flechetteb", qtrue);
	}	










	if(uiRank[NUM_FORCE_POWERS+SK_CONCUSSION].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_CONCUSSIONA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_concussiona", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_concussiona", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_CONCUSSION].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_CONCUSSIONB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_concussionb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_concussionb", qtrue);
	}	









	if(uiRank[NUM_FORCE_POWERS+SK_ROCKET].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_ROCKETA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_rocketa", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_rocketa", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_ROCKET].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_ROCKETB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_rocketb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_rocketb", qtrue);
	}	









	if(uiRank[NUM_FORCE_POWERS+SK_THERMAL].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_THERMALA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_thermala", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_thermala", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_THERMAL].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_THERMALB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_thermalb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_thermalb", qtrue);
	}	








	if(uiRank[NUM_FORCE_POWERS+SK_TRIPMINE].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_TRIPMINEA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_tripminea", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_tripminea", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_TRIPMINE].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_TRIPMINEB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_tripmineb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_tripmineb", qtrue);
	}	






	if(uiRank[NUM_FORCE_POWERS+SK_DETPACK].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_DETPACKA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_detpacka", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_detpacka", qtrue);
	}

	if(uiRank[NUM_FORCE_POWERS+SK_DETPACK].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_DETPACKB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_detpackb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_detpackb", qtrue);
	}	













	if(uiRank[NUM_FORCE_POWERS+SK_FLAMETHROWER].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_FLAMETHROWERA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_flamethrowera", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_flamethrowera", qtrue);
	}
	
		
		
		
		
		
		
		
	
	if(uiRank[NUM_FORCE_POWERS+SK_ELECTROSHOCKER].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_ELECTROSHOCKERA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_electroshockera", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_electroshockera", qtrue);
	}









	if(uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank < 1)
	{
		// The base Jetpack skill controls all six variant rows.
		// Clear the highlighted text before hiding the hovered row: hiding
		// the ownerdraw can suppress mouseexit and leave stale glow visible.
		menu = Menus_FindByName("ingame_playergadgets2");
		if (menu)
		{
			Menu_ShowItemByName(menu, "obp_word_8", qfalse);
			Menu_ShowItemByName(menu, "obp_word_10", qfalse);
			Menu_ShowItemByName(menu, "obp_word_12", qfalse);
			Menu_ShowItemByName(menu, "obp_word_48", qfalse);
			Menu_ShowItemByName(menu, "obp_word_50", qfalse);
			Menu_ShowItemByName(menu, "obp_word_52", qfalse);
		}
		uiRank[NUM_FORCE_POWERS+SK_JETPACKA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_jetpacka", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_jetpacka", qtrue);
	}
	
	if(uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_JETPACKB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_jetpackb", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_jetpackb", qtrue);
	}

	
	if(uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_JETPACKC].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_jetpackc", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_jetpackc", qtrue);
	}	
	
	if(uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_JETPACKD].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu) Menu_ShowItemByName(menu, "setsk_jetpackd", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu) Menu_ShowItemByName(menu, "setsk_jetpackd", qtrue);
	}
	if(uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_JETPACKE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu) Menu_ShowItemByName(menu, "setsk_jetpacke", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu) Menu_ShowItemByName(menu, "setsk_jetpacke", qtrue);
	}
	if(uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_JETPACKF].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu) Menu_ShowItemByName(menu, "setsk_jetpackf", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu) Menu_ShowItemByName(menu, "setsk_jetpackf", qtrue);
	}

	
	
	{
		static const int squadFactionSkills[] =
		{
			SK_SQUADTEAMA, SK_SQUADTEAMB, SK_SQUADTEAMC,
			SK_SQUADTEAMD, SK_SQUADTEAME, SK_SQUADTEAMF,
			SK_SQUADTEAMG, SK_SQUADTEAMH, SK_SQUADTEAMI,
			SK_SQUADTEAMJ, SK_SQUADTEAMK, SK_SQUADTEAML
		};
		static const char *squadFactionItems[] =
		{
			"setsk_squadteama", "setsk_squadteamb", "setsk_squadteamc",
			"setsk_squadteamd", "setsk_squadteame", "setsk_squadteamf",
			"setsk_squadteamg", "setsk_squadteamh", "setsk_squadteami",
			"setsk_squadteamj", "setsk_squadteamk", "setsk_squadteaml"
		};
		const qboolean showSquadFactions =
			(uiRank[NUM_FORCE_POWERS+SK_SQUADTEAM].uiForcePowersRank >= FORCE_LEVEL_1);
		int squadIndex;

		menu = Menus_FindByName("ingame_playergadgets2");
		for (squadIndex = 0; squadIndex < 12; squadIndex++)
		{
			if (!showSquadFactions)
			{
				uiRank[NUM_FORCE_POWERS+squadFactionSkills[squadIndex]].uiForcePowersRank = FORCE_LEVEL_0;
			}
			if (menu)
			{
				Menu_ShowItemByName(menu, squadFactionItems[squadIndex], showSquadFactions);
			}
		}
	}

	
	
	
	if(uiRank[NUM_FORCE_POWERS+SK_BACKPACKROCKET].uiForcePowersRank < 1)
	{
		uiRank[NUM_FORCE_POWERS+SK_BACKPACKROCKETA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_backpackrocketa", qfalse);
	}
	else
	{
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_backpackrocketa", qtrue);
	}
	
	
	
	
	
	
	
    /* A and B choose a single controlled character, independent of upgrade rank. */
    if (uiRank[NUM_FORCE_POWERS+SK_SPECIALCHARACTER].uiForcePowersRank < FORCE_LEVEL_1)
    {
        uiRank[NUM_FORCE_POWERS+SK_SPECIALCHARACTERA].uiForcePowersRank = FORCE_LEVEL_0;
        uiRank[NUM_FORCE_POWERS+SK_SPECIALCHARACTERB].uiForcePowersRank = FORCE_LEVEL_0;
    }
    else if (uiRank[NUM_FORCE_POWERS+SK_SPECIALCHARACTERA].uiForcePowersRank > FORCE_LEVEL_0 &&
             uiRank[NUM_FORCE_POWERS+SK_SPECIALCHARACTERB].uiForcePowersRank > FORCE_LEVEL_0)
    {
        /* Normalize edited profiles deterministically; UI clicks explicitly switch rows. */
        uiRank[NUM_FORCE_POWERS+SK_SPECIALCHARACTERB].uiForcePowersRank = FORCE_LEVEL_0;
    }

	/*
	 * Faction vehicle skills retain the original Vehicle Mount prerequisite.
	 * A/B are the recycled legacy rows; C-F are appended faction rows.
	 */
	if (uiRank[NUM_FORCE_POWERS+SK_VEHICLEMOUNT].uiForcePowersRank < FORCE_LEVEL_1)
	{
		for (i = SK_LIGHTVEHICLEA; i <= SK_TRANSPORTSHIPB; i++)
		{
			uiRank[NUM_FORCE_POWERS+i].uiForcePowersRank = FORCE_LEVEL_0;
		}
		for (i = SK_LIGHTVEHICLEC; i <= SK_TRANSPORTSHIPF; i++)
		{
			uiRank[NUM_FORCE_POWERS+i].uiForcePowersRank = FORCE_LEVEL_0;
		}

		menu = Menus_FindByName("ingame_playervehicles1");
		if (menu)
		{
			Menu_ShowItemByName(menu, "vehicleSkills", qfalse);
		}
		menu = Menus_FindByName("ingame_playervehicles2");
		if (menu)
		{
			Menu_ShowItemByName(menu, "vehicleSkills", qfalse);
		}
	}
	else
	{
		menu = Menus_FindByName("ingame_playervehicles1");
		if (menu)
		{
			Menu_ShowItemByName(menu, "vehicleSkills", qtrue);
		}
		menu = Menus_FindByName("ingame_playervehicles2");
		if (menu)
		{
			Menu_ShowItemByName(menu, "vehicleSkills", qtrue);
		}
	}


	if ( wDisable == WP_MELEESABERS || wDisable == WP_SABERSONLY || wDisable == WP_MELEEONLY  || wDisable == WP_ALLDISABLED)
	{
		uiRank[NUM_FORCE_POWERS+SK_OLD].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_old", qfalse);		

	
		uiRank[NUM_FORCE_POWERS+SK_PISTOL].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_pistol", qfalse);	
	
	
		uiRank[NUM_FORCE_POWERS+SK_BLASTER].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_blaster", qfalse);	


		uiRank[NUM_FORCE_POWERS+SK_BOWCASTER].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_bowcaster", qfalse);


		uiRank[NUM_FORCE_POWERS+SK_DEMP2].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_demp2", qfalse);	
	
	
		uiRank[NUM_FORCE_POWERS+SK_WRIST].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_wrist", qfalse);
	




		uiRank[NUM_FORCE_POWERS+SK_DISRUPTOR].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_disruptor", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_REPEATER].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_repeater", qfalse);


		uiRank[NUM_FORCE_POWERS+SK_FLECHETTE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_flechette", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_CONCUSSION].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_concussion", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_ROCKET].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_rocket", qfalse);
	
	
	
	
	
		uiRank[NUM_FORCE_POWERS+SK_THERMAL].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_thermal", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_TRIPMINE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_tripmine", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_DETPACK].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_detpack", qfalse);
	
	
	
	
	
		menu = Menus_FindByName("ingame_playergunnery1");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitle", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleA", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2A", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleB", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2B", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleC", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2C", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleD", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2D", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleE", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2E", qfalse);
		}

		menu = Menus_FindByName("ingame_playergunnery2");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitle", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleA", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2A", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleB", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2B", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleC", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2C", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleD", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2D", qfalse);
		}

		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitle", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleA", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2A", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleB", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2B", qfalse);
		}	
	}
	else if (wDisable == WP_NOEXPLOS)
	{
		uiRank[NUM_FORCE_POWERS+SK_THERMAL].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_thermal", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_TRIPMINE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_tripmine", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_DETPACK].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_detpack", qfalse);		




		menu = Menus_FindByName("ingame_playergunnery3");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitle", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleA", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2A", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleB", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2B", qfalse);
		}		
	}
	
	
	if (wDisable == WP_MELEEONLY || wDisable == WP_ALLDISABLED)	
	{
		uiRank[FP_SABER_OFFENSE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_saberattack", qfalse);			



		uiRank[NUM_FORCE_POWERS+SK_BLUESTYLE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_bluestyle", qfalse);		
	


		uiRank[NUM_FORCE_POWERS+SK_REDSTYLE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_redstyle", qfalse);	


		uiRank[NUM_FORCE_POWERS+SK_PURPLESTYLE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_purplestyle", qfalse);	

	

		uiRank[NUM_FORCE_POWERS+SK_GREENSTYLE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_greenstyle", qfalse);	
	
	
	
		uiRank[NUM_FORCE_POWERS+SK_DUALSTYLE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_dualstyle", qfalse);	




		uiRank[NUM_FORCE_POWERS+SK_STAFFSTYLE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_staffstyle", qfalse);	


	
		uiRank[FP_SABER_DEFENSE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "lightsaberpowers", qfalse);		



		uiRank[FP_SABERTHROW].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "lightsaberpowers", qfalse);	





		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitleB", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2B", qfalse);
		}	
	}
	
	

	int fDisable = 0;

	
	

	{
		fDisable = atoi(Info_ValueForKey(info, "g_forcePowerDisable"));
	}	

	if (fDisable == FP_NEUTRALSONLY || fDisable == FP_JUMPONLY  || fDisable == FP_ALLDISABLED)	
	{
		uiRank[FP_HEAL].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_healself", qfalse);		
	
	
		uiRank[FP_ABSORB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_absorb", qfalse);	
	
	
		uiRank[FP_PROTECT].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_protect", qfalse);	
	
	
		uiRank[FP_TELEPATHY].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_mindtrick", qfalse);

		uiRank[FP_TEAM_HEAL].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_team_heal", qfalse);	
	
		uiRank[FP_GRIP].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_grip", qfalse);	
	
		uiRank[FP_LIGHTNING].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_lightning", qfalse);	
	
		uiRank[FP_DRAIN].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_drain", qfalse);	
	
		uiRank[FP_RAGE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_rage", qfalse);	
	
		uiRank[FP_TEAM_FORCE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_team_force", qfalse);	
	
	
	
	
		menu = Menus_FindByName("ingame_playerforce2");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitle", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleA", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2A", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleB", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2B", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleC", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2C", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleD", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2D", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleE", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2E", qfalse);
		}


	}
 
 
	if(fDisable == FP_JUMPONLY  || fDisable == FP_ALLDISABLED)
	{
		uiRank[FP_SEE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if (menu)
			Menu_ShowItemByName(menu, "setfp_see", qfalse);

		uiRank[FP_SPEED].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_speed", qfalse);	

		uiRank[FP_PUSH].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_push", qfalse);		
	
	
		uiRank[FP_PULL].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		Menu_ShowItemByName(menu, "setfp_pull", qfalse);	
	
	
		menu = Menus_FindByName("ingame_playerforce1");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitle", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleA", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2A", qfalse);
		}


		
	}
	
	
	if(fDisable == FP_ALLDISABLED)
	{

		uiRank[FP_LEVITATION].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playerforce1");
		if (menu)
			Menu_ShowItemByName(menu, "setfp_levitation", qfalse);
	}





	int iDisable = 0;

	
	iDisable = atoi(Info_ValueForKey(info, "g_itemDisable"));
			
	if(iDisable == HI_GRAPPLEHOOKJETPACKSVEHICLES || iDisable == HI_GRAPPLEHOOKJETPACKS || iDisable == HI_ALLDISABLED)
	{
		uiRank[NUM_FORCE_POWERS+SK_BACTA].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_bacta", qfalse);	
	

		uiRank[NUM_FORCE_POWERS+SK_REPAIR].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_repair", qfalse);	


		uiRank[NUM_FORCE_POWERS+SK_BINOCULARS].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_binoculars", qfalse);		
	
	
		uiRank[NUM_FORCE_POWERS+SK_FORCEFIELD].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_forcefield", qfalse);	
	
	
		uiRank[NUM_FORCE_POWERS+SK_SEEKER].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_seeker", qfalse);	
	
	
		uiRank[NUM_FORCE_POWERS+SK_SENTRY].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_sentry", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_EWEB].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_eweb", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_FLAMETHROWER].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_flamethrower", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_ELECTROSHOCKER].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_electroshocker", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_CLOAK].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_cloak", qfalse);
	

		uiRank[NUM_FORCE_POWERS+SK_SPHERESHIELD].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_sphereshield", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_OVERLOAD].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_overload", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_SQUADTEAM].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_squadteam", qfalse);
	
	
		uiRank[NUM_FORCE_POWERS+SK_BACKPACKROCKET].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_backpackrocket", qfalse);



	
	
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitleA", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2A", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleB", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2B", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleC", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2C", qfalse);
		}
		
		
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitleA", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2A", qfalse);
		Menu_ShowItemByName(menu, "forceranktitleB", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2B", qfalse);
		}
	}
	else if (iDisable == HI_NOVEHICLES)
	{
		int vehicleSkill;

		uiRank[NUM_FORCE_POWERS+SK_VEHICLEMOUNT].uiForcePowersRank = 0;
		for (vehicleSkill = SK_LIGHTVEHICLEA; vehicleSkill <= SK_TRANSPORTSHIPB; vehicleSkill++)
		{
			uiRank[NUM_FORCE_POWERS+vehicleSkill].uiForcePowersRank = 0;
		}
		for (vehicleSkill = SK_LIGHTVEHICLEC; vehicleSkill <= SK_TRANSPORTSHIPF; vehicleSkill++)
		{
			uiRank[NUM_FORCE_POWERS+vehicleSkill].uiForcePowersRank = 0;
		}

		menu = Menus_FindByName("ingame_playervehicles1");
		if(menu)
		{
			Menu_ShowItemByName(menu, "setsk_vehiclemount", qfalse);
			Menu_ShowItemByName(menu, "vehicleSkills", qfalse);
		}
		menu = Menus_FindByName("ingame_playervehicles2");
		if(menu)
		{
			Menu_ShowItemByName(menu, "setsk_vehiclemount", qfalse);
			Menu_ShowItemByName(menu, "vehicleSkills", qfalse);
		}
	}
	
	if( iDisable == HI_GRAPPLEHOOKJETPACKS || iDisable == HI_ALLDISABLED)
	{
		int vehicleSkill;

		uiRank[NUM_FORCE_POWERS+SK_VEHICLEMOUNT].uiForcePowersRank = 0;
		for (vehicleSkill = SK_LIGHTVEHICLEA; vehicleSkill <= SK_TRANSPORTSHIPB; vehicleSkill++)
		{
			uiRank[NUM_FORCE_POWERS+vehicleSkill].uiForcePowersRank = 0;
		}
		for (vehicleSkill = SK_LIGHTVEHICLEC; vehicleSkill <= SK_TRANSPORTSHIPF; vehicleSkill++)
		{
			uiRank[NUM_FORCE_POWERS+vehicleSkill].uiForcePowersRank = 0;
		}

		menu = Menus_FindByName("ingame_playervehicles1");
		if(menu)
		{
			Menu_ShowItemByName(menu, "setsk_vehiclemount", qfalse);
			Menu_ShowItemByName(menu, "vehicleSkills", qfalse);
		}
		menu = Menus_FindByName("ingame_playervehicles2");
		if(menu)
		{
			Menu_ShowItemByName(menu, "setsk_vehiclemount", qfalse);
			Menu_ShowItemByName(menu, "vehicleSkills", qfalse);
		}
	}
	
	if(iDisable == HI_ALLDISABLED)
	{
		uiRank[NUM_FORCE_POWERS+SK_GRAPPLE].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_grapple", qfalse);			
		
		uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank = 0;
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		Menu_ShowItemByName(menu, "setsk_jetpack", qfalse);		



		menu = Menus_FindByName("ingame_playergadgets1");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitle", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2", qfalse);
		}
		
		
		menu = Menus_FindByName("ingame_playergadgets2");
		if(menu)
		{
		Menu_ShowItemByName(menu, "forceranktitle", qfalse);
		Menu_ShowItemByName(menu, "forceranktitle2", qfalse);
		}		
	}
	//menu = Menus_FindByName("ingame_playergunnery1");
	//Made Force Seeing Level 1 a pre-req to taking real Force powers; saber offense/styles are physical saber training.

	/*
	if(uiMaxRank <= 100 && uiRank[FP_SEE].uiForcePowersRank && (int)(trap_Cvar_VariableValue("obp_trueBalance")) == 1)
	{
		if(uiMaxRank <= 75)
		{
			menu = Menus_FindByName("ingame_playerforce");
			if(menu)
			{
				Menu_ShowItemByName(menu, "darkpowers", qfalse);
				Menu_ShowItemByName(menu, "setfp_mindtrick", qfalse);
			}
			menu = Menus_FindByName("ingame_playergunnery");
			if(menu)
			{
				Menu_ShowItemByName(menu, "setsk_seeker", qfalse);
				Menu_ShowItemByName(menu, "setsk_sentry", qfalse);
				Menu_ShowItemByName(menu, "setsk_flamethrower", qfalse);
				Menu_ShowItemByName(menu, "setsk_jetpack", qfalse);
				Menu_ShowItemByName(menu, "setsk_forcefield", qfalse);
			}
			uiRank[FP_GRIP].uiForcePowersRank = 0;
			uiRank[FP_LIGHTNING].uiForcePowersRank = 0;
			uiRank[FP_TELEPATHY].uiForcePowersRank = 0;
			uiRank[NUM_FORCE_POWERS+SK_SEEKER].uiForcePowersRank = 0;
			uiRank[NUM_FORCE_POWERS+SK_SENTRY].uiForcePowersRank = 0;
			uiRank[NUM_FORCE_POWERS+SK_FLAMETHROWER].uiForcePowersRank = 0;
			uiRank[NUM_FORCE_POWERS+SK_JETPACK].uiForcePowersRank = 0;
			uiRank[NUM_FORCE_POWERS+SK_FORCEFIELD].uiForcePowersRank = 0;
		}
		else
		{
			uiRank[NUM_FORCE_POWERS+SK_SEEKER].uiForcePowersRank = 0;
			uiRank[NUM_FORCE_POWERS+SK_SENTRY].uiForcePowersRank = 0;
			uiRank[NUM_FORCE_POWERS+SK_FLAMETHROWER].uiForcePowersRank = 0;

			menu = Menus_FindByName("ingame_playerforce");
			if(menu)
			{
				Menu_ShowItemByName(menu, "darkpowers", qtrue);
				Menu_ShowItemByName(menu, "setfp_mindtrick", qtrue);
			}
			menu = Menus_FindByName("ingame_playergunnery");
			{
				Menu_ShowItemByName(menu, "setsk_jetpack", qtrue);
				Menu_ShowItemByName(menu, "setsk_forcefield", qtrue);
			}
		}
	}
	else if ((int)(trap_Cvar_VariableValue("obp_trueBalance") == 1))
	{
			menu = Menus_FindByName("ingame_playerforce");
			if(menu && uiRank[FP_SEE].uiForcePowersRank)
			{
			Menu_ShowItemByName(menu, "darkpowers", qtrue);
			Menu_ShowItemByName(menu, "setfp_mindtrick", qtrue);
			}
			menu = Menus_FindByName("ingame_playergunnery");
			if(menu)
			{
			Menu_ShowItemByName(menu, "setsk_seeker", qtrue);
			Menu_ShowItemByName(menu, "setsk_sentry", qtrue);
			Menu_ShowItemByName(menu, "setsk_flamethrower", qtrue);
			Menu_ShowItemByName(menu, "setsk_jetpack", qtrue);
			Menu_ShowItemByName(menu, "setsk_forcefield", qtrue);
			}
	}
	*/

	// Make sure that we're still legal.
	for (curpower=0;curpower<NUM_TOTAL_SKILLS;curpower++)
	//for (curpower=0;curpower<NUM_FORCE_POWERS;curpower++)
	//[/ExpSys]
	{	// Make sure that our ranks are within legal limits.
		if (uiRank[curpower].uiForcePowersRank<0)
			uiRank[curpower].uiForcePowersRank=0;
		//[ExpSys]
		else if (uiRank[curpower].uiForcePowersRank>=NumberOfSkillRanks(curpower)+1)
			uiRank[curpower].uiForcePowersRank=NumberOfSkillRanks(curpower);
		//else if (uiRank[curpower].uiForcePowersRank>=NUM_FORCE_POWER_LEVELS)
		//	uiRank[curpower].uiForcePowersRank=(NUM_FORCE_POWER_LEVELS-1);
		//[/ExpSys]

		for (currank=FORCE_LEVEL_1;currank<=uiRank[curpower].uiForcePowersRank;currank++)
		{	// Check on this force power
			if (uiRank[curpower].uiForcePowersRank>0)
			{	// Do not charge the player for the one freebie in jump, or if there is one in saber.
				//[ExpSys]
				// don't automatically give Force jump
				if  (	//(curpower == FP_LEVITATION && currank == FORCE_LEVEL_1) ||
				//[/ExpSys]
						(curpower == FP_SABER_OFFENSE && currank == FORCE_LEVEL_1 && ui_freeSaber.integer) ||
						(curpower == FP_SABER_DEFENSE && currank == FORCE_LEVEL_1 && ui_freeSaber.integer) )
				{
					// Do nothing (written this way for clarity)
				}
				else
				{	// Check if we can accrue the cost of this power.
					if (bgForcePowerCost[curpower][currank] > uiForceAvailable)
					{	// We can't afford this power.  Break to the next one.
						// Remove this power from the player's roster.
						uiRank[curpower].uiForcePowersRank = currank-1;
						break;
					}
					else
					{	// Sure we can afford it.
						uiForceUsed += bgForcePowerCost[curpower][currank];
						uiForceAvailable -= bgForcePowerCost[curpower][currank];
					}
				}
			}
		}
	}
    /* A retains its legacy index, before the new upgrade skill. A rank-budget
     * reduction can therefore remove the parent after charging A. Refund and
     * clear any orphaned selection after the affordability pass as well. */
    if (uiRank[NUM_FORCE_POWERS+SK_SPECIALCHARACTER].uiForcePowersRank < FORCE_LEVEL_1)
    {
        static const int characterSkills[] = { SK_SPECIALCHARACTERA, SK_SPECIALCHARACTERB };
        int characterIndex;
        for (characterIndex = 0; characterIndex < 2; characterIndex++)
        {
            const int index = NUM_FORCE_POWERS + characterSkills[characterIndex];
            for (currank = FORCE_LEVEL_1; currank <= uiRank[index].uiForcePowersRank; currank++)
            {
                uiForceUsed -= bgForcePowerCost[index][currank];
                uiForceAvailable += bgForcePowerCost[index][currank];
            }
            uiRank[index].uiForcePowersRank = FORCE_LEVEL_0;
        }
    }
    UI_UpdateSpecialCharacterVisibility();

	for(i=0;i<NUM_TOTAL_SKILLS;i++)
	{
		prevRank[i]=uiRank[i];
	}
}

//Mostly parts of other functions merged into one another.
//Puts the current UI stuff into a string, legalizes it, and then reads it back out.
void UI_ReadLegalForce(void)
{
	char fcfString[MAX_FORCE_PROFILE_STRING];
	char forceStringValue[4];
	int strPlace = 0;
	int forcePlace = 0;
	int i = 0;
	char singleBuf[64];
	char info[MAX_INFO_VALUE];
	int c = 0;
	int iBuf = 0;
	int forcePowerRank = 0;
	int currank = 0;
	int forceTeam = 0;
	qboolean updateForceLater = qfalse;

	// First, stick them into a string.
	Com_sprintf(fcfString, sizeof(fcfString), "%i-%i-", uiForceRank, uiForceSide);
	strPlace = strlen(fcfString);

	// [ExpSys] Added sanity check to prevent overflow
	while (forcePlace < NUM_TOTAL_SKILLS && strPlace < sizeof(fcfString) - 1) // Ensure there's space for null terminator
	{
		Com_sprintf(forceStringValue, sizeof(forceStringValue), "%i", uiRank[forcePlace].uiForcePowersRank);

		// Ensure we don't exceed the buffer size of fcfString
		if (strPlace < sizeof(fcfString) - 1) {
			fcfString[strPlace] = forceStringValue[0];
			strPlace++;
		}

		forcePlace++;
	}

	// Add a newline and null terminator safely.
	if (strPlace < sizeof(fcfString) - 1) {
		fcfString[strPlace] = '\n';
		strPlace++;
	}
	fcfString[strPlace] = '\0';  // Make sure the string is null-terminated.

	info[0] = '\0';
	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));

	if (atoi(Info_ValueForKey(info, "g_forceBasedTeams")))
	{
		switch ((int)(trap_Cvar_VariableValue("ui_myteam")))
		{
		case TEAM_RED:
			forceTeam = FORCE_DARKSIDE;
			break;
		case TEAM_BLUE:
			forceTeam = FORCE_LIGHTSIDE;
			break;
		default:
			break;
		}
	}

	// Second, legalize them.
	if (!BG_LegalizedForcePowers(fcfString, uiMaxRank, ui_freeSaber.integer, forceTeam, atoi(Info_ValueForKey(info, "g_gametype")), 0))
	{ // if they were illegal, we should refresh them.
		updateForceLater = qtrue;
	}

	// Lastly, put them back into the UI storage from the legalized string
	i = 0;

	while (fcfString[i] && fcfString[i] != '-')
	{
		singleBuf[c] = fcfString[i];
		c++;
		i++;
	}
	singleBuf[c] = 0;
	c = 0;
	i++;

	iBuf = atoi(singleBuf);

	if (iBuf > uiMaxRank || iBuf < 0)
	{ // this force config uses a rank level higher than our currently restricted level.. so we can't use it
		// FIXME: Print a message indicating this to the user
		// return;
	}

	uiForceRank = iBuf;

	while (fcfString[i] && fcfString[i] != '-')
	{
		singleBuf[c] = fcfString[i];
		c++;
		i++;
	}
	singleBuf[c] = 0;
	c = 0;
	i++;

	uiForceSide = atoi(singleBuf);

	if (uiForceSide != FORCE_LIGHTSIDE &&
		uiForceSide != FORCE_DARKSIDE)
	{
		uiForceSide = FORCE_LIGHTSIDE;
		return;
	}

	/*
	 * A legalized profile is a replacement snapshot, not a delta.  The old R95
	 * code incremented the ranks already in uiRank[] every time an nfr rank
	 * update called UI_ReadLegalForce().  Repeated updates could therefore turn
	 * legal ranks 1..3 into 4, 6, ... and eventually corrupt/fallback the saved
	 * player profile.  Clear the complete extended skill array and rebuild it
	 * from the legalized string exactly once.
	 */
	for (c = 0; c < NUM_TOTAL_SKILLS; c++)
	{
		uiRank[c].uiForcePowersRank = FORCE_LEVEL_0;
	}
	uiForceUsed = 0;
	uiForceAvailable = uiMaxRank;

	//[ExpSys]
	for (c = 0; fcfString[i] && c < NUM_TOTAL_SKILLS; c++, i++)
	{
		singleBuf[0] = fcfString[i];
		singleBuf[1] = 0;
		iBuf = atoi(singleBuf);    // So, that means that Force Power "c" wants to be set to rank "iBuf".

		if (iBuf < 0)
		{
			iBuf = 0;
		}

		forcePowerRank = iBuf;

		if (forcePowerRank > FORCE_LEVEL_3 || forcePowerRank < 0)
		{ // err.. not correct
			continue;  // skip this power
		}

		// Accrue cost for each assigned rank for this power.
		for (currank = FORCE_LEVEL_1; currank <= forcePowerRank; currank++)
		{
			if (bgForcePowerCost[c][currank] > uiForceAvailable)
			{    // Break out, we can't afford any more power.
				break;
			}
			// Pay for this rank of this power.
			uiForceUsed += bgForcePowerCost[c][currank];
			uiForceAvailable -= bgForcePowerCost[c][currank];

			uiRank[c].uiForcePowersRank++;
		}
	}
	// [/ExpSys]

	int wDisable = 0;
	int gametype = 0;

	gametype = atoi(Info_ValueForKey(info, "g_gametype"));

	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));

	if (gametype == GT_DUEL || gametype == GT_POWERDUEL)
	{
		wDisable = atoi(Info_ValueForKey(info, "g_duelWeaponDisable"));
	}
	else
	{
		wDisable = atoi(Info_ValueForKey(info, "g_weaponDisable"));
	}
	if (wDisable == WP_SABERSONLY)
	{
		if (uiRank[FP_SABER_OFFENSE].uiForcePowersRank < 1 && ui_freeSaber.integer)
		{
			uiRank[FP_SABER_OFFENSE].uiForcePowersRank = 1;
		}
		if (uiRank[FP_SABER_DEFENSE].uiForcePowersRank < 1 && ui_freeSaber.integer)
		{
			uiRank[FP_SABER_DEFENSE].uiForcePowersRank = 1;
		}
	}

	UpdateForceUsed();

	if (updateForceLater)
	{
		gTouchedForce = qtrue;
		UI_UpdateClientForcePowers(NULL);
	}
}



void UI_UpdateForcePowers()
{
	const char *forcePowers = UI_Cvar_VariableString("forcepowers");
	char upgradedProfile[MAX_FORCE_PROFILE_STRING];
	char readBuf[64];
	int i = 0;
	int c = 0;
	int rankCount = 0;
	qboolean valid = qtrue;

    /* Upgrade the legacy Mark-1 / Droideka selection before reconstructing a
     * full-length profile, while the old serialized length is still known. */
    if (forcePowers && strlen(forcePowers) < sizeof(upgradedProfile))
    {
        Q_strncpyz(upgradedProfile, forcePowers, sizeof(upgradedProfile));
        if (BG_UpgradeSpecialCharacterProfile(upgradedProfile, sizeof(upgradedProfile)))
        {
            forcePowers = upgradedProfile;
            trap_Cvar_Set("forcepowers", upgradedProfile);
        }
    }

	/*
	 * R96: forcepowers is the authoritative archived player profile.  Reload the
	 * complete OBP profile (Force powers + extended skills) whenever the UI VM is
	 * initialized.  The old code stopped at NUM_FORCE_POWERS, so every map/UI
	 * reload left the extended skill rows at their fresh zero-initialized values.
	 * A later nfr legalize pass could then turn those zeros into the saved profile.
	 */
	for (c = 0; c < NUM_TOTAL_SKILLS; c++)
	{
		uiRank[c].uiForcePowersRank = FORCE_LEVEL_0;
	}

	uiForceSide = 0;

	if (!forcePowers || !forcePowers[0])
	{
		valid = qfalse;
	}
	else
	{
		/* rank */
		c = 0;
		while (forcePowers[i] && forcePowers[i] != '-' && c < (int)sizeof(readBuf) - 1)
		{
			if (forcePowers[i] < '0' || forcePowers[i] > '9')
			{
				valid = qfalse;
				break;
			}
			readBuf[c++] = forcePowers[i++];
		}
		readBuf[c] = '\0';
		if (!valid || !forcePowers[i] || forcePowers[i] != '-' || c == 0)
		{
			valid = qfalse;
		}
		else
		{
			uiForceRank = atoi(readBuf);
			if (uiForceRank > uiMaxRank)
			{
				uiForceRank = uiMaxRank;
			}
			i++;
		}

		/* side */
		if (valid)
		{
			c = 0;
			while (forcePowers[i] && forcePowers[i] != '-' && c < (int)sizeof(readBuf) - 1)
			{
				if (forcePowers[i] < '0' || forcePowers[i] > '9')
				{
					valid = qfalse;
					break;
				}
				readBuf[c++] = forcePowers[i++];
			}
			readBuf[c] = '\0';
			if (!valid || !forcePowers[i] || forcePowers[i] != '-' || c == 0)
			{
				valid = qfalse;
			}
			else
			{
				uiForceSide = atoi(readBuf);
				if (uiForceSide != FORCE_LIGHTSIDE && uiForceSide != FORCE_DARKSIDE)
				{
					valid = qfalse;
				}
				i++;
			}
		}

		/* one 0..3 digit per Force power / extended skill.  Legacy profiles with
		 * only the original Force-power portion remain valid; missing OBP skills
		 * are intentionally zero. */
		if (valid)
		{
			while (forcePowers[i] && forcePowers[i] != '\n' && forcePowers[i] != '\r')
			{
				if (forcePowers[i] < '0' || forcePowers[i] > '3' || rankCount >= NUM_TOTAL_SKILLS)
				{
					valid = qfalse;
					break;
				}
				uiRank[rankCount].uiForcePowersRank = forcePowers[i] - '0';
				rankCount++;
				i++;
			}

			if (rankCount < NUM_FORCE_POWERS)
			{
				valid = qfalse;
			}
		}
	}

	if (!valid)
	{
		/* Never synthesize the old Jedi Academy Jump/Speed/See preset here.
		 * A bad/missing profile becomes the neutral OBP profile and is not sent
		 * back unless the player actually edits/applies it. */
		uiForceSide = FORCE_LIGHTSIDE;
		uiForceRank = (uiMaxRank > 0) ? uiMaxRank : 1;
		for (c = 0; c < NUM_TOTAL_SKILLS; c++)
		{
			uiRank[c].uiForcePowersRank = FORCE_LEVEL_0;
		}
	}

	if (ui_freeSaber.integer)
	{
		if (uiRank[FP_SABER_OFFENSE].uiForcePowersRank < FORCE_LEVEL_1)
		{
			uiRank[FP_SABER_OFFENSE].uiForcePowersRank = FORCE_LEVEL_1;
		}
		if (uiRank[FP_SABER_DEFENSE].uiForcePowersRank < FORCE_LEVEL_1)
		{
			uiRank[FP_SABER_DEFENSE].uiForcePowersRank = FORCE_LEVEL_1;
		}
	}

	UpdateForceUsed();
}

extern int	uiSkinColor;
extern int	uiHoldSkinColor;

qboolean UI_SkinColor_HandleKey(int flags, float *special, int key, int num, int min, int max, int type) 
{
	if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) 
	{
		int i = num;

		if (key == A_MOUSE2) {
			i--;
		} else {
			i++;
		}

		if (i < min) {
			i = max;
		} else if (i > max) {
			i = min;
		}

		num = i;

		uiSkinColor = num;

		uiHoldSkinColor = uiSkinColor;

		UI_FeederSelection(FEEDER_Q3HEADS, uiInfo.q3SelectedHead, NULL);

		return qtrue;
	}
	return qfalse;
}

qboolean UI_ForceSide_HandleKey(int flags, float *special, int key, int num, int min, int max, int type) 
{
	char info[MAX_INFO_VALUE];

	info[0] = '\0';
	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));

	if (atoi( Info_ValueForKey( info, "g_forceBasedTeams" ) ))
	{
		switch((int)(trap_Cvar_VariableValue("ui_myteam")))
		{
		case TEAM_RED:
			return qfalse;
		case TEAM_BLUE:
			return qfalse;
		default:
			break;
		}
	}

	if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) 
	{
		int i = num;
		//[ForceSys]
		//int x = 0;
		//[/ForceSys]

		//update the feeder item selection, it might be different depending on side
		Menu_SetFeederSelection(NULL, FEEDER_FORCECFG, 0, NULL);

		if (key == A_MOUSE2)
		{
			i--;
		}
		else
		{
			i++;
		}

		if (i < min)
		{
			i = max;
		}
		else if (i > max)
		{
			i = min;
		}

		num = i;

		uiForceSide = num;

		// Resetting power ranks based on if light or dark side is chosen
		//[ForceSys]
		/*
		while (x < NUM_FORCE_POWERS)
		{
			if (uiForcePowerDarkLight[x] && uiForceSide != uiForcePowerDarkLight[x])
			{
				uiRank[x].uiForcePowersRank = 0;
			}
			x++;
		}
		*/
		//[/ForceSys]

		UpdateForceUsed();

		gTouchedForce = qtrue;
		return qtrue;
	}
	return qfalse;
}

qboolean UI_JediNonJedi_HandleKey(int flags, float *special, int key, int num, int min, int max, int type) 
{
	char info[MAX_INFO_VALUE];

	info[0] = '\0';
	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));

	if ( !UI_TrueJediEnabled() )
	{//true jedi mode is not set
		return qfalse;
	}

	if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) 
	{
		int i = num;
		int x = 0;

		if (key == A_MOUSE2)
		{
			i--;
		}
		else
		{
			i++;
		}

		if (i < min)
		{
			i = max;
		}
		else if (i > max)
		{
			i = min;
		}

		num = i;

		uiJediNonJedi = num;

		// Resetting power ranks based on if light or dark side is chosen
		if ( !num )
		{//not a jedi?
			int myTeam = (int)(trap_Cvar_VariableValue("ui_myteam"));
			while ( x < NUM_FORCE_POWERS )
			{//clear all force powers
				uiRank[x].uiForcePowersRank = 0;
				x++;
			}
			if ( myTeam != TEAM_SPECTATOR )
			{
				UI_UpdateClientForcePowers(UI_TeamName(myTeam));//will cause him to respawn, if it's been 5 seconds since last one
			}
			else
			{
				UI_UpdateClientForcePowers(NULL);//just update powers
			}
		}
		else if ( num )
		{//a jedi, set the minimums, hopefuly they know to set the rest!
			if ( uiRank[FP_LEVITATION].uiForcePowersRank < FORCE_LEVEL_1 )
			{//force jump 1 minimum
				uiRank[FP_LEVITATION].uiForcePowersRank = FORCE_LEVEL_1;
			}
			if ( uiRank[FP_SABER_OFFENSE].uiForcePowersRank < FORCE_LEVEL_1 )
			{//saber attack 1, minimum
				uiRank[FP_SABER_OFFENSE].uiForcePowersRank = FORCE_LEVEL_1;
			}
		}

		UpdateForceUsed();

		gTouchedForce = qtrue;
		return qtrue;
	}
	return qfalse;
}

qboolean UI_ForceMaxRank_HandleKey(int flags, float *special, int key, int num, int min, int max, int type) 
{//racc - handle key presses for the Force Master Rank menu item.
	if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) 
	{
		int i = num;

		if (key == A_MOUSE2) {
			i--;
		} else {
			i++;
		}

		if (i < min) {
			i = max;
		} else if (i > max){
			i = min;
		}

		num = i;

		uiMaxRank = num;

		trap_Cvar_Set( "g_maxForceRank", va("%i", num));

		// The update force used will remove overallocated powers automatically.
		UpdateForceUsed();

		gTouchedForce = qtrue;

		return qtrue;
	}
	return qfalse;
}

static qboolean UI_IsFactionVehicleSkillIndex(int forcepower)
{
	int skill;

	if (forcepower < NUM_FORCE_POWERS)
	{
		return qfalse;
	}

	skill = forcepower - NUM_FORCE_POWERS;
	if ((skill >= SK_LIGHTVEHICLEA && skill <= SK_TRANSPORTSHIPB)
		|| (skill >= SK_LIGHTVEHICLEC && skill <= SK_TRANSPORTSHIPF))
	{
		return qtrue;
	}

	return qfalse;
}

static void UI_ClearOtherFactionVehicleSkills(int keepForcepower)
{
	int skill;
	int index;

	for (skill = SK_LIGHTVEHICLEA; skill <= SK_TRANSPORTSHIPB; skill++)
	{
		index = NUM_FORCE_POWERS + skill;
		if (index != keepForcepower)
		{
			uiRank[index].uiForcePowersRank = FORCE_LEVEL_0;
		}
	}

	for (skill = SK_LIGHTVEHICLEC; skill <= SK_TRANSPORTSHIPF; skill++)
	{
		index = NUM_FORCE_POWERS + skill;
		if (index != keepForcepower)
		{
			uiRank[index].uiForcePowersRank = FORCE_LEVEL_0;
		}
	}
}

static qboolean UI_IsSquadTeamFactionSkillIndex(int forcepower)
{
	int skill;

	if (forcepower < NUM_FORCE_POWERS)
	{
		return qfalse;
	}

	skill = forcepower - NUM_FORCE_POWERS;
	if ((skill >= SK_SQUADTEAMA && skill <= SK_SQUADTEAMC)
		|| (skill >= SK_SQUADTEAMD && skill <= SK_SQUADTEAML))
	{
		return qtrue;
	}

	return qfalse;
}

static void UI_ClearOtherSquadTeamFactionSkills(int keepForcepower)
{
	static const int squadFactionSkills[] =
	{
		SK_SQUADTEAMA, SK_SQUADTEAMB, SK_SQUADTEAMC,
		SK_SQUADTEAMD, SK_SQUADTEAME, SK_SQUADTEAMF,
		SK_SQUADTEAMG, SK_SQUADTEAMH, SK_SQUADTEAMI,
		SK_SQUADTEAMJ, SK_SQUADTEAMK, SK_SQUADTEAML
	};
	int i;

	for (i = 0; i < 12; i++)
	{
		const int index = NUM_FORCE_POWERS + squadFactionSkills[i];
		if (index != keepForcepower)
		{
			uiRank[index].uiForcePowersRank = FORCE_LEVEL_0;
		}
	}
}


// Jetpack variants are mutually exclusive: selecting any A-F level chooses
// exactly one model/rocketboot slot.  Base SK_JETPACK is the separate ability.
static qboolean UI_IsJetpackVariantSkillIndex(int forcepower)
{
    const int skill = forcepower - NUM_FORCE_POWERS;
    return forcepower >= NUM_FORCE_POWERS &&
        ((skill >= SK_JETPACKA && skill <= SK_JETPACKC) ||
         (skill >= SK_JETPACKD && skill <= SK_JETPACKF));
}

static void UI_ClearOtherJetpackVariantSkills(int keepForcepower)
{
    static const int skills[] = {
        SK_JETPACKA, SK_JETPACKB, SK_JETPACKC,
        SK_JETPACKD, SK_JETPACKE, SK_JETPACKF
    };
    int i;
    for (i = 0; i < (int)(sizeof(skills) / sizeof(skills[0])); i++)
    {
        const int index = NUM_FORCE_POWERS + skills[i];
        if (index != keepForcepower)
            uiRank[index].uiForcePowersRank = FORCE_LEVEL_0;
    }
}

// This function will either raise or lower a power by one rank.
qboolean UI_ForcePowerRank_HandleKey(int flags, float *special, int key, int num, int min, int max, int type) 
{
	qboolean raising;

	if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER || key == A_BACKSPACE) 
	{
		int forcepower, rank;

		//[ExpSys]
		forcepower = UI_ForceRankIndexForOwnerDraw(type);
		if (forcepower < 0 || forcepower >= NUM_TOTAL_SKILLS)
		{
			return qfalse;
		}

		//we now have a really maximum because some skills have less than 3 levels to them.
		max = NumberOfSkillRanks(forcepower);
		//[ExpSys]

		//the power is disabled on the server
		if(uiRank[forcepower].disabled)
		{
			return qtrue;
		}

        if ((forcepower == NUM_FORCE_POWERS+SK_SPECIALCHARACTERA ||
             forcepower == NUM_FORCE_POWERS+SK_SPECIALCHARACTERB) &&
            uiRank[NUM_FORCE_POWERS+SK_SPECIALCHARACTER].uiForcePowersRank < FORCE_LEVEL_1)
        {
            return qtrue;
        }

		//[ExpSys]
		//Made Force Seeing Level 1 a pre-req to taking real Force powers.
		// Saber offense and saber styles are physical saber training, so they
		// can be bought without FP_SEE. Saber defense/throw still require it.
		if (forcepower != FP_SEE 
			&& forcepower != FP_SABER_OFFENSE
			&& !(forcepower >= NUM_FORCE_POWERS+SK_BLUESTYLE
				&& forcepower <= NUM_FORCE_POWERS+SK_STAFFSTYLE)
			&& forcepower < NUM_FORCE_POWERS)
		{//force powers can't be bought without being force sensitive
			if (uiRank[FP_SEE].uiForcePowersRank < 1)
			{
				return qtrue;
			}
		}
		//[/ExpSys]

		// If we are not on the same side as a power, or if we are not of any rank at all.
		//[ForceSys]
		//allow players to use powers from both sides of the Force.
		/*
		if (uiForcePowerDarkLight[forcepower] && uiForceSide != uiForcePowerDarkLight[forcepower])
		{
			return qtrue;
		}
		else if (forcepower == FP_SABER_DEFENSE || forcepower == FP_SABERTHROW)
		*/
		//[StanceSelection]
		if (forcepower == FP_SABER_DEFENSE 
			|| forcepower == FP_SABERTHROW
			|| forcepower == NUM_FORCE_POWERS+SK_BLUESTYLE
			|| forcepower == NUM_FORCE_POWERS+SK_REDSTYLE
			|| forcepower == NUM_FORCE_POWERS+SK_PURPLESTYLE
			|| forcepower == NUM_FORCE_POWERS+SK_GREENSTYLE
			|| forcepower == NUM_FORCE_POWERS+SK_DUALSTYLE
			|| forcepower == NUM_FORCE_POWERS+SK_STAFFSTYLE)
		//if (forcepower == FP_SABER_DEFENSE || forcepower == FP_SABERTHROW)
		//[/StanceSelection]
		//[/ForceSys]
		{	// Saberdefend and saberthrow can't be bought if there is no saberattack
			if (uiRank[FP_SABER_OFFENSE].uiForcePowersRank < 1)
			{
				return qtrue;
			}
		}

		//[ExpSys]
		//make it possible to set zero level for force jump
		/*
		if (type == UI_FORCE_RANK_LEVITATION)
		{
			min += 1;
		}
		*/
		//[/ExpSys]
		if (type == UI_FORCE_RANK_SABERATTACK && ui_freeSaber.integer)
		{
			min += 1;
		}
		if (type == UI_FORCE_RANK_SABERDEFEND && ui_freeSaber.integer)
		{
			min += 1;
		}

		if (key == A_MOUSE2 || key == A_BACKSPACE)
		{	// Lower a point.
			if (uiRank[forcepower].uiForcePowersRank<=min)
			{
				return qtrue;
			}
			raising = qfalse;
		}
		else
		{	// Raise a point.
			if (uiRank[forcepower].uiForcePowersRank>=max)
			{
				return qtrue;
			}
			raising = qtrue;
		}

		if (raising)
		{	// Check if we can accrue the cost of this power.
            if (forcepower == NUM_FORCE_POWERS+SK_SPECIALCHARACTERA ||
                forcepower == NUM_FORCE_POWERS+SK_SPECIALCHARACTERB)
            {
                const int otherIndex = (forcepower == NUM_FORCE_POWERS+SK_SPECIALCHARACTERA)
                    ? NUM_FORCE_POWERS+SK_SPECIALCHARACTERB
                    : NUM_FORCE_POWERS+SK_SPECIALCHARACTERA;
                int refundedCost = 0;
                int oldRank;

                for (oldRank = FORCE_LEVEL_1; oldRank <= uiRank[otherIndex].uiForcePowersRank; oldRank++)
                {
                    refundedCost += bgForcePowerCost[otherIndex][oldRank];
                }
                rank = uiRank[forcepower].uiForcePowersRank + 1;
                if (bgForcePowerCost[forcepower][rank] > uiForceAvailable + refundedCost)
                {
                    return qtrue;
                }
                uiRank[otherIndex].uiForcePowersRank = FORCE_LEVEL_0;
                UpdateForceUsed();
            }
            // Release the previous jetpack model choice before buying a new
            // one, just as the faction vehicle selector does.
            if (UI_IsJetpackVariantSkillIndex(forcepower))
            {
                UI_ClearOtherJetpackVariantSkills(forcepower);
                UpdateForceUsed();
            }

			/*
			 * A player can only have one faction vehicle selection active at a
			 * time.  The vehicle use code intentionally follows the original
			 * direct skillLevel[] style and therefore checks the vehicle skills in
			 * a fixed order.  Leaving an older vehicle row selected would make it
			 * win that lookup (for example T4-B could mask a newly selected OG-9).
			 * Clear only the other vehicle rows before applying the new rank.
			 */
			if (UI_IsFactionVehicleSkillIndex(forcepower))
			{
				UI_ClearOtherFactionVehicleSkills(forcepower);
				UpdateForceUsed();
			}

			/* One faction selector at a time; SK_SQUADTEAM itself remains the NPC-count skill. */
			if (UI_IsSquadTeamFactionSkillIndex(forcepower))
			{
				UI_ClearOtherSquadTeamFactionSkills(forcepower);
				UpdateForceUsed();
			}

			rank = uiRank[forcepower].uiForcePowersRank+1;
			if (bgForcePowerCost[forcepower][rank] > uiForceAvailable)
			{	// We can't afford this power.  Abandon ship.
				return qtrue;
			}
			else
			{	// Sure we can afford it.
				uiForceUsed += bgForcePowerCost[forcepower][rank];
				uiForceAvailable -= bgForcePowerCost[forcepower][rank];
				uiRank[forcepower].uiForcePowersRank=rank;
			}
		}
		else
		{	// Lower the point.
			rank = uiRank[forcepower].uiForcePowersRank;
			uiForceUsed -= bgForcePowerCost[forcepower][rank];
			uiForceAvailable += bgForcePowerCost[forcepower][rank];
			uiRank[forcepower].uiForcePowersRank--;
		}

		UpdateForceUsed();

		gTouchedForce = qtrue;

		return qtrue;
	}
	return qfalse;
}


int gCustRank = 0;
int gCustSide = 0;

int gCustPowersRank[NUM_FORCE_POWERS] = {
	0,//FP_HEAL = 0,//instant
	1,//FP_LEVITATION,//hold/duration, this one defaults to 1 (gives a free point)
	0,//FP_SPEED,//duration
	0,//FP_PUSH,//hold/duration
	0,//FP_PULL,//hold/duration
	0,//FP_TELEPATHY,//instant
	0,//FP_GRIP,//hold/duration
	0,//FP_LIGHTNING,//hold/duration
	0,//FP_RAGE,//duration
	0,//FP_PROTECT,
	0,//FP_ABSORB,
	0,//FP_TEAM_HEAL,
	0,//FP_TEAM_FORCE,
	0,//FP_DRAIN,
	0,//FP_SEE,
	0,//FP_SABER_OFFENSE,
	0,//FP_SABER_DEFENSE,
	0//FP_SABERTHROW,
};

/* Checkpoint saves restore the authoritative forcepowers and saber userinfo
 * before publishing the profile menu. Rebuild the editor from those values,
 * never from DEFAULT_FORCEPOWERS. Do not send a Join or change userinfo. */
void UI_ReloadCheckpointLoadout(void)
{
	int i;
	gTouchedForce = qfalse;
	uiJediNonJedi = -1;
	uiInfo.forceConfigSelected = 0;
	ui_freeSaber.integer = UI_HasSetSaberOnly();
	trap_Cvar_Set("ui_freeSaber", ui_freeSaber.integer ? "1" : "0");
	trap_Cvar_Set("ui_saber", UI_Cvar_VariableString("saber1"));
	trap_Cvar_Set("ui_saber2", UI_Cvar_VariableString("saber2"));
	UI_UpdateForcePowers();
	gTouchedForce = qfalse;
	gCustRank = uiForceRank;
	gCustSide = uiForceSide;
	for (i = 0; i < NUM_FORCE_POWERS; ++i)
		gCustPowersRank[i] = uiRank[i].uiForcePowersRank;
}

/* A new map starts a new manual profile. Clear both the userinfo cvars and the
 * UI's cached/template state so an old custom preset or Jedi role cannot put
 * selections back when the profile menu opens. Required saber-only rules are
 * derived from this server, not the archived event mirror from the last map. */
void UI_ResetMapLoadout(void)
{
	int i;

	gTouchedForce = qfalse;
	uiJediNonJedi = -1;
	uiInfo.forceConfigSelected = 0;
	ui_freeSaber.integer = UI_HasSetSaberOnly();
	trap_Cvar_Set("ui_freeSaber", ui_freeSaber.integer ? "1" : "0");
	trap_Cvar_Set("forcepowers", DEFAULT_FORCEPOWERS);
	trap_Cvar_Set("saber1", DEFAULT_SABER);
	trap_Cvar_Set("saber2", "none");
	trap_Cvar_Set("ui_saber_type", "single");
	trap_Cvar_Set("ui_saber", DEFAULT_SABER);
	trap_Cvar_Set("ui_saber2", "none");
	UI_UpdateForcePowers();
	gTouchedForce = qfalse;

	gCustRank = uiForceRank;
	gCustSide = uiForceSide;
	for (i = 0; i < NUM_FORCE_POWERS; ++i)
	{
		gCustPowersRank[i] = uiRank[i].uiForcePowersRank;
	}
}

/*
=================
UI_ForceConfigHandle
=================
*/
void UI_ForceConfigHandle( int oldindex, int newindex )
{
	fileHandle_t f;
	int len = 0;
	int i = 0;
	int c = 0;
	int iBuf = 0, forcePowerRank, currank;
	char fcfBuffer[8192];
	char singleBuf[64];
	char info[MAX_INFO_VALUE];
	int forceTeam = 0;

	if (oldindex == 0)
	{ //switching out from custom config, so first shove the current values into the custom storage
		i = 0;

		while (i < NUM_FORCE_POWERS)
		{
			gCustPowersRank[i] = uiRank[i].uiForcePowersRank;
			i++;
		}
		gCustRank = uiForceRank;
		gCustSide = uiForceSide;
	}

	if (newindex == 0)
	{ //switching back to custom, shove the values back in from the custom storage
		i = 0;
		uiForceUsed = 0;
		gTouchedForce = qtrue;

		while (i < NUM_FORCE_POWERS)
		{
			uiRank[i].uiForcePowersRank = gCustPowersRank[i];
			uiForceUsed += uiRank[i].uiForcePowersRank;
			i++;
		}
		uiForceRank = gCustRank;
		uiForceSide = gCustSide;

		UpdateForceUsed();
		return;
	}

	//If we made it here, we want to load in a new config
	if (uiForceSide == FORCE_LIGHTSIDE)
	{ //we should only be displaying lightside configs, so.. look in the light folder
		newindex += uiInfo.forceConfigLightIndexBegin;
		if (newindex >= uiInfo.forceConfigCount)
		{
			return;
		}
		len = trap_FS_FOpenFile(va("forcecfg/light/%s.fcf", uiInfo.forceConfigNames[newindex]), &f, FS_READ);
	}
	else
	{ //else dark
		newindex += uiInfo.forceConfigDarkIndexBegin;
		if (newindex >= uiInfo.forceConfigCount || newindex > uiInfo.forceConfigLightIndexBegin)
		{ //dark gets read in before light
			return;
		}
		len = trap_FS_FOpenFile(va("forcecfg/dark/%s.fcf", uiInfo.forceConfigNames[newindex]), &f, FS_READ);
	}

	if (len <= 0)
	{ //This should not have happened. But, before we quit out, attempt searching the other light/dark folder for the file.
		if (uiForceSide == FORCE_LIGHTSIDE)
		{
			len = trap_FS_FOpenFile(va("forcecfg/dark/%s.fcf", uiInfo.forceConfigNames[newindex]), &f, FS_READ);
		}
		else
		{
			len = trap_FS_FOpenFile(va("forcecfg/light/%s.fcf", uiInfo.forceConfigNames[newindex]), &f, FS_READ);
		}

		if (len <= 0)
		{ //still failure? Oh well.
			return;
		}
	}

	if (len >= 8192)
	{
		return;
	}

	trap_FS_Read(fcfBuffer, len, f);
	fcfBuffer[len] = 0;
	trap_FS_FCloseFile(f);

	i = 0;

	info[0] = '\0';
	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));

	if (atoi( Info_ValueForKey( info, "g_forceBasedTeams" ) ))
	{
		switch((int)(trap_Cvar_VariableValue("ui_myteam")))
		{
		case TEAM_RED:
			forceTeam = FORCE_DARKSIDE;
			break;
		case TEAM_BLUE:
			forceTeam = FORCE_LIGHTSIDE;
			break;
		default:
			break;
		}
	}

	BG_LegalizedForcePowers(fcfBuffer, uiMaxRank, ui_freeSaber.integer, forceTeam, atoi( Info_ValueForKey( info, "g_gametype" )), 0);
	//legalize the config based on the max rank

	//now that we're done with the handle, it's time to parse our force data out of the string
	//we store strings in rank-side-xxxxxxxxx format (where the x's are individual force power levels)
	while (fcfBuffer[i] && fcfBuffer[i] != '-')
	{
		singleBuf[c] = fcfBuffer[i];
		c++;
		i++;
	}
	singleBuf[c] = 0;
	c = 0;
	i++;

	iBuf = atoi(singleBuf);

	if (iBuf > uiMaxRank || iBuf < 0)
	{ //this force config uses a rank level higher than our currently restricted level.. so we can't use it
	  //FIXME: Print a message indicating this to the user
		return;
	}

	uiForceRank = iBuf;

	while (fcfBuffer[i] && fcfBuffer[i] != '-')
	{
		singleBuf[c] = fcfBuffer[i];
		c++;
		i++;
	}
	singleBuf[c] = 0;
	c = 0;
	i++;

	uiForceSide = atoi(singleBuf);

	if (uiForceSide != FORCE_LIGHTSIDE &&
		uiForceSide != FORCE_DARKSIDE)
	{
		uiForceSide = FORCE_LIGHTSIDE;
		return;
	}

	/* A selected .fcf replaces the Force-power portion of the current profile. */
	for (c = 0; c < NUM_FORCE_POWERS; c++)
	{
		uiRank[c].uiForcePowersRank = FORCE_LEVEL_0;
	}
	uiForceUsed = 0;
	uiForceAvailable = uiMaxRank;
	gTouchedForce = qtrue;

	for (c=0;fcfBuffer[i]&&c<NUM_FORCE_POWERS;c++,i++)
	{
		singleBuf[0] = fcfBuffer[i];
		singleBuf[1] = 0;
		iBuf = atoi(singleBuf);	// So, that means that Force Power "c" wants to be set to rank "iBuf".
		
		if (iBuf < 0)
		{
			iBuf = 0;
		}

		forcePowerRank = iBuf;

		if (forcePowerRank > FORCE_LEVEL_3 || forcePowerRank < 0)
		{ //err..  not correct
			continue;  // skip this power
		}

		//[ForceSys]
		/*
		if (uiForcePowerDarkLight[c] && uiForcePowerDarkLight[c] != uiForceSide)
		{ //Apparently the user has crafted a force config that has powers that don't fit with the config's side.
			continue;  // skip this power
		}
		*/
		//[/ForceSys]

		// Accrue cost for each assigned rank for this power.
		for (currank=FORCE_LEVEL_1;currank<=forcePowerRank;currank++)
		{	
			if (bgForcePowerCost[c][currank] > uiForceAvailable)
			{	// Break out, we can't afford any more power.
				break;
			}
			// Pay for this rank of this power.
			uiForceUsed += bgForcePowerCost[c][currank];
			uiForceAvailable -= bgForcePowerCost[c][currank];

			uiRank[c].uiForcePowersRank++;
		}
	}

	//[ExpSys]
	// don't automatically give Force jump
	/*
	if (uiRank[FP_LEVITATION].uiForcePowersRank < 1)
	{
		uiRank[FP_LEVITATION].uiForcePowersRank=1;
	}
	*/
	//[/ExpSys]

	int wDisable = 0;
	int	gametype = 0;
	
	gametype = atoi(Info_ValueForKey(info, "g_gametype"));	
	
	trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );

	if (gametype == GT_DUEL || gametype == GT_POWERDUEL)
	{
		wDisable = atoi(Info_ValueForKey(info, "g_duelWeaponDisable"));
	}
	else
	{
		wDisable = atoi(Info_ValueForKey(info, "g_weaponDisable"));
	}	
	if ( wDisable == WP_SABERSONLY )
	{
			
	if (uiRank[FP_SABER_OFFENSE].uiForcePowersRank < 1 && ui_freeSaber.integer)
	{
		uiRank[FP_SABER_OFFENSE].uiForcePowersRank=1;
	}
	if (uiRank[FP_SABER_DEFENSE].uiForcePowersRank < 1 && ui_freeSaber.integer)
	{
		uiRank[FP_SABER_DEFENSE].uiForcePowersRank=1;
	}
	}


	UpdateForceUsed();
}

int UI_ForceRankIndexForOwnerDraw(int rank)
{
	int i;

	for (i = 0; i < NUM_TOTAL_SKILLS; i++)
	{
		if (uiRank[i].uiForceRankID == rank)
		{
			return i;
		}
	}

	return -1;
}

qboolean IsForceRank(int rank)
{
	return (UI_ForceRankIndexForOwnerDraw(rank) >= 0) ? qtrue : qfalse;
}
