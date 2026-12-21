// Copyright (C) 1999-2000 Id Software, Inc.
//
// cg_info.c -- display information while data is being loading

#include "cg_local.h"
#include "../game/obp_localization.h"
#include "../game/obp_loading_map.h"
#include "../ui/ui_shared.h"
#include "../ui/jamp/menudef.h"
#include "../qcommon/obp_ui_typography.h"

#define MAX_LOADING_PLAYER_ICONS	MAX_CLIENTS
#define MAX_LOADING_ITEM_ICONS		26

//[VARIOUSMENU]
//Force Disable Settings
#define FORCE_ALLOFF				262143  //All Force Powers Off
#define FORCE_ALLON					0
#define FORCE_JUMPONLY				262141
#define FORCE_NEUTRALSONLY			16353

//static int			loadingPlayerIconCount;
//static qhandle_t	loadingPlayerIcons[MAX_LOADING_PLAYER_ICONS];

void CG_LoadBar(void);

/*
======================
CG_LoadingString

======================
*/
static qboolean obpLoadingAssets = qfalse;
static qboolean obpLoadingDrawing = qfalse;
static int obpLoadingLastScreen = -1;

static void CG_LoadingRefresh(qboolean force)
{
    int now;
    if (obpLoadingDrawing) return;
    now = trap_Milliseconds();
    if (!force && obpLoadingLastScreen >= 0 && now >= obpLoadingLastScreen &&
        (unsigned int)(now - obpLoadingLastScreen) < 75u) return;
    obpLoadingLastScreen = now;
    obpLoadingDrawing = qtrue;
    trap_UpdateScreen();
    obpLoadingDrawing = qfalse;
}

void CG_ResetLoadingAssets(void)
{
    obpLoadingAssets = qfalse;
    obpLoadingDrawing = qfalse;
    obpLoadingLastScreen = -1;
}

void CG_BeginLoadingAssets(void)
{
    CG_ResetLoadingAssets();
    obpLoadingAssets = qtrue;
    // Keep the normal loading-only render path active until initialization ends.
    Q_strncpyz(cg.infoScreenText, cgs.mapname, sizeof(cg.infoScreenText));
    if (!cg.infoScreenText[0]) Q_strncpyz(cg.infoScreenText, " ", sizeof(cg.infoScreenText));
    CG_LoadingRefresh(qtrue);
}

void CG_LoadingAssetRefresh(void)
{
    if (obpLoadingAssets && !obpLoadingDrawing) CG_LoadingRefresh(qfalse);
}

void CG_EndLoadingAssets(void)
{
    obpLoadingAssets = qfalse;
    CG_LoadingString("");
}

void CG_LoadingString( const char *s ) {
    const char *psLoading = CG_GetStringEdString("MENUS", "LOADING_MAPNAME");
    if (!s) s = "";
    Q_strncpyz(cg.infoScreenText, s, sizeof(cg.infoScreenText));
    if (*s) {
        CG_Printf(va((char *)psLoading, (char *)s));
        CG_Printf("\n");
    }
    CG_LoadingRefresh(!*s ? qtrue : qfalse);
    if (!*s) obpLoadingLastScreen = -1;
}

/*
===================
CG_LoadingItem
===================
*/
void CG_LoadingItem( int itemNum ) {
	gitem_t		*item;
	char	upperKey[1024];

	item = &bg_itemlist[itemNum];

	if (!item->classname || !item->classname[0])
	{
	//	CG_LoadingString( "Unknown item" );
		return;
	}

	Q_strncpyz( upperKey, item->classname, sizeof(upperKey) );	CG_LoadingString( CG_GetStringEdString("SP_INGAME",Q_strupr(upperKey)) );
}

/*
===================
CG_LoadingClient
===================
*/
void CG_LoadingClient( int clientNum ) {
	const char		*info;
	char			personality[MAX_QPATH];

	info = CG_ConfigString( CS_PLAYERS + clientNum );

/*
	char			model[MAX_QPATH];
	char			iconName[MAX_QPATH];
	char			*skin;
	if ( loadingPlayerIconCount < MAX_LOADING_PLAYER_ICONS ) {
		Q_strncpyz( model, Info_ValueForKey( info, "model" ), sizeof( model ) );
		skin = Q_strrchr( model, '/' );
		if ( skin ) {
			*skin++ = '\0';
		} else {
			skin = "default";
		}

		Com_sprintf( iconName, MAX_QPATH, "models/players/%s/icon_%s.tga", model, skin );
		
		loadingPlayerIcons[loadingPlayerIconCount] = trap_R_RegisterShaderNoMip( iconName );
		if ( !loadingPlayerIcons[loadingPlayerIconCount] ) {
			Com_sprintf( iconName, MAX_QPATH, "models/players/characters/%s/icon_%s.tga", model, skin );
			loadingPlayerIcons[loadingPlayerIconCount] = trap_R_RegisterShaderNoMip( iconName );
		}
		if ( !loadingPlayerIcons[loadingPlayerIconCount] ) {
			Com_sprintf( iconName, MAX_QPATH, "models/players/%s/icon_%s.tga", DEFAULT_MODEL, "default" );
			loadingPlayerIcons[loadingPlayerIconCount] = trap_R_RegisterShaderNoMip( iconName );
		}
		if ( loadingPlayerIcons[loadingPlayerIconCount] ) {
			loadingPlayerIconCount++;
		}
	}
*/
	Q_strncpyz( personality, Info_ValueForKey( info, "n" ), sizeof(personality) );
	Q_CleanStr( personality );

	/*
	if( BG_IsCooperativeGametype(cgs.gametype) ) {
		trap_S_RegisterSound( va( "sound/player/announce/%s.wav", personality ));
	}
	*/

	CG_LoadingString( personality );
}


/*
====================
CG_DrawInformation

Draw all the status / pacifier stuff during level loading
====================
overlays UI_DrawConnectScreen
*/

#define OBP_LOADING_ROWS 32
#define OBP_LOADING_WIDTH 592
#define OBP_LOADING_FONT FONT_SMALL2
#define OBP_LOADING_STATUS_Y 64
#define OBP_LOADING_MOTD_Y 425
typedef struct {
	char text[1024];
	float scale;
	int gap;
} obpLoadingRow_t;
static obpLoadingRow_t loadingRows[OBP_LOADING_ROWS];
static int loadingRowCount;

static void CG_LoadingAddLine(const char *text, float scale)
{
	obpLoadingRow_t *row;
	if (!text || !*text || loadingRowCount >= OBP_LOADING_ROWS) return;
	row = &loadingRows[loadingRowCount++];
	Q_StripColorStrings(text, row->text, sizeof(row->text));
	row->scale = scale;
	row->gap = 0;
}
static void CG_LoadingGap(int gap)
{
	if (loadingRowCount) loadingRows[loadingRowCount - 1].gap += gap;
}

/* Fit at a common scale using the loaded renderer font, not character counts.
 * Advance by engine character boundaries so localized names cannot be cut mid-character. */
static void CG_LoadingFitLine(const char *text, char *out, int size, float scale, int maxWidth)
{
	char clean[1024];
	int used = 0;
	const char *scan;
	Q_StripColorStrings(text ? text : "", clean, sizeof(clean));
	for (scan = clean; *scan; ++scan)
		if (*scan == '\n' || *scan == '\r' || *scan == '\t') ((char *)scan)[0] = ' ';
	if (CG_Text_Width(clean, scale, OBP_LOADING_FONT) <= maxWidth) {
		Q_strncpyz(out, clean, size);
		return;
	}
	out[0] = 0;
	scan = clean;
	while (*scan) {
		int advance = 0;
		trap_AnyLanguage_ReadCharFromString(scan, &advance, NULL);
		if (advance < 1 || advance > 4 || advance > (int)strlen(scan)) advance = 1;
		if (used + advance + 4 >= size) break;
		memcpy(out + used, scan, advance);
		memcpy(out + used + advance, "...", 4);
		if (CG_Text_Width(out, scale, OBP_LOADING_FONT) > maxWidth) break;
		used += advance;
		scan += advance;
	}
	memcpy(out + used, "...", 4);
}

static void CG_LoadingPaintAt(int y, const char *text, float scale, int center, int maxWidth)
{
	char fitted[1024];
	CG_LoadingFitLine(text, fitted, sizeof(fitted), scale, maxWidth);
	CG_Text_Paint(center - CG_Text_Width(fitted, scale, OBP_LOADING_FONT) * 0.5f,
		y, scale, colorWhite, fitted, 0, 0, ITEM_TEXTSTYLE_SHADOWED, OBP_LOADING_FONT);
}

static void CG_LoadingPaintLine(int y, const char *text, float scale)
{
 CG_LoadingPaintAt(y, text, scale, SCREEN_WIDTH / 2, OBP_LOADING_WIDTH);
}

/* Show only the most recent successful asset read. The engine's history
 * and optional complete diagnostic log are intentionally left unchanged. */
static void CG_LoadingPaintAssetLine(int y)
{
    const char *label = OBP_LocalText("OBP_LOADING_ASSETS", "Loading assets");
    char path[1024], line[2048];

    trap_Cvar_VariableStringBuffer("cl_obpLoadAsset0", path, sizeof(path));
    if (!path[0]) {
        CG_LoadingPaintLine(y, label, OBP_UI_CONTROL_SCALE);
        return;
    }

    Com_sprintf(line, sizeof(line), "%s: %s", label, path);
    if (CG_Text_Width(line, OBP_UI_CONTROL_SCALE, OBP_LOADING_FONT) > OBP_LOADING_WIDTH) {
        const char *slash = strrchr(path, '/');
        if (slash && slash[1])
            Com_sprintf(line, sizeof(line), "%s: .../%s", label, slash + 1);
    }
    CG_LoadingPaintLine(y, line, OBP_UI_CONTROL_SCALE);
}

static void CG_LoadingAddRules(const char *text)
{
	char clean[1024], line[1024];
	const char *scan;
	Q_StripColorStrings(text ? text : "", clean, sizeof(clean));
	scan = clean;
	while (*scan && loadingRowCount < OBP_LOADING_ROWS) {
		const char *lastSpace = NULL;
		int used = 0, breakUsed = 0;
		while (*scan == ' ' || *scan == '\r' || *scan == '\n') ++scan;
		if (!*scan) break;
		while (*scan && *scan != '\n') {
			int advance = 0;
			trap_AnyLanguage_ReadCharFromString(scan, &advance, NULL);
			if (advance < 1 || advance > 4 || advance > (int)strlen(scan)) advance = 1;
			if (used + advance >= (int)sizeof(line)) break;
			memcpy(line + used, scan, advance);
			line[used + advance] = 0;
			if (CG_Text_Width(line, OBP_UI_DESCRIPTION_SCALE, OBP_LOADING_FONT) > OBP_LOADING_WIDTH && used) {
				if (lastSpace) { scan = lastSpace; used = breakUsed; }
				break;
			}
			used += advance;
			scan += advance;
			if (scan[-1] == ' ') { lastSpace = scan; breakUsed = used; }
		}
		line[used] = 0;
		CG_LoadingAddLine(line, OBP_UI_DESCRIPTION_SCALE);
	}
}

static int CG_LoadingRowPitch(float scale)
{
	int h = CG_Text_Height("Ag", scale, OBP_LOADING_FONT);
	return (h > 0 ? h : 14) + 3;
}
/* Keep all font tiers fixed. On unusually dense remote-server screens,
 * pair adjacent ordinary settings, retaining full-width rules and section gaps. */
static qboolean CG_LoadingCanPair(int i, qboolean columns)
{
 return columns && i + 1 < loadingRowCount &&
  loadingRows[i].scale == OBP_UI_CONTROL_SCALE &&
  loadingRows[i + 1].scale == OBP_UI_CONTROL_SCALE &&
  !loadingRows[i].gap;
}

static int CG_LoadingRowsHeight(qboolean columns)
{
 int i, total = 0;
 for (i = 0; i < loadingRowCount; i++) {
  int pitch = CG_LoadingRowPitch(loadingRows[i].scale);
  if (CG_LoadingCanPair(i, columns)) i++;
  total += pitch + loadingRows[i].gap;
 }
 return total;
}

static void CG_LoadingPaintRows(int top)
{
 int i, y = 125;
 const int bottom = OBP_LOADING_MOTD_Y - 5;
 qboolean columns = qfalse;
 if (top > y) y = top;
 if (CG_LoadingRowsHeight(qfalse) > bottom - y) y = top;
 if (CG_LoadingRowsHeight(qfalse) > bottom - y) columns = qtrue;
 for (i = 0; i < loadingRowCount; i++) {
  float scale = loadingRows[i].scale;
  int pitch = CG_LoadingRowPitch(scale);
  if (y + pitch > bottom) break;
  if (CG_LoadingCanPair(i, columns)) {
   const int halfWidth = OBP_LOADING_WIDTH / 2 - 8;
   CG_LoadingPaintAt(y, loadingRows[i].text, scale, SCREEN_WIDTH / 4, halfWidth);
   ++i;
   CG_LoadingPaintAt(y, loadingRows[i].text, scale, SCREEN_WIDTH * 3 / 4, halfWidth);
  } else {
   CG_LoadingPaintLine(y, loadingRows[i].text, scale);
  }
  y += pitch + loadingRows[i].gap;
 }
}

void CG_DrawInformation( void ) {
	const char	*s;
	const char	*info;
	const char	*sysInfo;
	int			value, valueNOFP;
	int contentTop;
	qhandle_t	levelshot;
	char		buf[1024];
	
	info = CG_ConfigString( CS_SERVERINFO );
	sysInfo = CG_ConfigString( CS_SYSTEMINFO );

	s = Info_ValueForKey( info, "mapname" );
	levelshot = trap_R_RegisterShaderNoMip( va( "levelshots/%s", s ) );
	if ( !levelshot ) {
		levelshot = trap_R_RegisterShaderNoMip( "menu/art/unknownmap_mp" );
	}
	trap_R_SetColor( NULL );
	CG_DrawPic( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, levelshot );

	CG_LoadBar();

	// draw the icons of things as they are loaded
//	CG_DrawLoadingIcons();

	// The map title remains constant while the file read feed changes.
	loadingRowCount = 0;
	CG_LoadingPaintLine(OBP_LOADING_STATUS_Y,
		OBP_LoadingMapName(Info_ValueForKey(info, "mapname"), CG_ConfigString(CS_MESSAGE)),
		OBP_UI_TITLE_SCALE);
	contentTop = OBP_LOADING_STATUS_Y + CG_LoadingRowPitch(OBP_UI_TITLE_SCALE) + 5;
	if (cg.infoScreenText[0]) {
        CG_LoadingPaintAssetLine(contentTop);
        contentTop += CG_LoadingRowPitch(OBP_UI_CONTROL_SCALE);
	} else {
		CG_LoadingPaintLine(contentTop, CG_GetStringEdString("MENUS", "AWAITING_SNAPSHOT"), OBP_UI_CONTROL_SCALE);
		contentTop += CG_LoadingRowPitch(OBP_UI_CONTROL_SCALE);
	}
	contentTop += 12;

	// draw info string information



	// don't print server lines if playing a local game
	trap_Cvar_VariableStringBuffer( "sv_running", buf, sizeof( buf ) );
	if ( !atoi( buf ) ) {
		// server hostname
		Q_strncpyz(buf, Info_ValueForKey( info, "sv_hostname" ), 1024);
		Q_CleanStr(buf);
		CG_LoadingAddLine(buf, OBP_UI_CONTROL_SCALE);

		// pure server
		s = Info_ValueForKey( sysInfo, "sv_pure" );
		if ( s[0] == '1' ) {
			const char *psPure = CG_GetStringEdString("MP_INGAME", "PURE_SERVER");
			CG_LoadingAddLine(psPure, OBP_UI_CONTROL_SCALE);
		}

		// server-specific message of the day
		s = CG_ConfigString( CS_MOTD );
		if ( s[0] ) {
			CG_LoadingAddLine(s, OBP_UI_CONTROL_SCALE);
		}

		{	// display global MOTD at bottom (mirrors ui_main UI_DrawConnectScreen
			char motdString[1024];
			trap_Cvar_VariableStringBuffer( "cl_motdString", motdString, sizeof( motdString ) );

			if (motdString[0])
			{
				CG_LoadingPaintLine(OBP_LOADING_MOTD_Y, motdString, OBP_UI_DESCRIPTION_SCALE);
			}
		}

		// some extra space after hostname and motd
		CG_LoadingGap(6);
	}


	// cheats warning
	s = Info_ValueForKey( sysInfo, "sv_cheats" );
	if ( s[0] == '1' ) {
		CG_LoadingAddLine(CG_GetStringEdString("MP_INGAME", "CHEATSAREENABLED"), OBP_UI_CONTROL_SCALE);
	}

	// game type
	switch ( cgs.gametype ) {
	case GT_FFA:
			s = CG_GetStringEdString("MENUS", "FREE_FOR_ALL");//"Free For All";
//		s = "Free For All";
		break;
	case GT_HOLOCRON:
			s = CG_GetStringEdString("MENUS", "HOLOCRON_FFA");//"Holocron FFA";
//		s = "Holocron FFA";
		break;
	case GT_JEDIMASTER:
			//[OLDGAMETYPES]
			//s = CG_GetStringEdString("MENUS", "SAGA");//"Jedi Master";??
			s = CG_GetStringEdString("OBP_MENUS", "JEDIMASTER");//"Jedi Master";??
			//[/OLDGAMETYPES]

//		s = "Jedi Master";
		break;
	case GT_SINGLEPLAYER:
			s = CG_GetStringEdString("OBP_MENUS", "SINGLEPLAYER");
		break;
	case GT_COOPERATIVE:
			//[CoOp]
			s = CG_GetStringEdString("OBP_MENUS", "COOP");//"Cooperative";
			//s = CG_GetStringEdString("MENUS", "SAGA");//"Team FFA";
			//[/CoOp]

		//s = "Single Player";
		break;
	case GT_DUEL:
			s = CG_GetStringEdString("MENUS", "DUEL");//"Team FFA";
		//s = "Duel";
		break;
	case GT_POWERDUEL:
			s = CG_GetStringEdString("MENUS", "POWERDUEL");//"Team FFA";
		//s = "Power Duel";
		break;
	case GT_TEAM:
			s = CG_GetStringEdString("MENUS", "TEAM_FFA");//"Team FFA";

		//s = "Team FFA";
		break;
	case GT_SIEGE:
			s = CG_GetStringEdString("MENUS", "SIEGE");//"Siege";

		//s = "Siege";
		break;
	case GT_CTF:
			s = CG_GetStringEdString("MENUS", "CAPTURE_THE_FLAG");//"Capture the Flag";

		//s = "Capture The Flag";
		break;
	case GT_CTY:
			s = CG_GetStringEdString("MENUS", "CAPTURE_THE_YSALIMARI");//"Capture the Ysalamiri";

		//s = "Capture The Ysalamiri";
		break;
	default:
			s = CG_GetStringEdString("MENUS", "SAGA");//"Team FFA";

		//s = "Unknown Gametype";
		break;
	}
	CG_LoadingAddLine(s, OBP_UI_CONTROL_SCALE);
		
	if (cgs.gametype != GT_SIEGE)
	{
		//[CoOp]
		if ( !BG_IsCooperativeGametype(cgs.gametype) ) {
			value = atoi( Info_ValueForKey( info, "timelimit" ) );
			if ( value ) {
				CG_LoadingAddLine(va( "%s %i", CG_GetStringEdString("MP_INGAME", "TIMELIMIT"), value ), OBP_UI_CONTROL_SCALE);
			}
		}
		/*value = atoi( Info_ValueForKey( info, "timelimit" ) );
		if ( value ) {
			CG_LoadingAddLine(va( "%s %i", CG_GetStringEdString("MP_INGAME", "TIMELIMIT"), value ), OBP_UI_CONTROL_SCALE);
		}*/
		//[/CoOp]

		//[CoOp]
		if ( cgs.gametype < GT_CTF && !BG_IsCooperativeGametype(cgs.gametype) ) {
		//if (cgs.gametype < GT_CTF ) {
		//[/CoOp]
			value = atoi( Info_ValueForKey( info, "fraglimit" ) );
			if ( value ) {
				CG_LoadingAddLine(va( "%s %i", CG_GetStringEdString("MP_INGAME", "FRAGLIMIT"), value ), OBP_UI_CONTROL_SCALE);
			}

			if (cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL)
			{
				value = atoi( Info_ValueForKey( info, "duel_fraglimit" ) );
				if ( value ) {
					CG_LoadingAddLine(va( "%s %i", CG_GetStringEdString("MP_INGAME", "WINLIMIT"), value ), OBP_UI_CONTROL_SCALE);
				}
			}
		}
	}

	if (cgs.gametype >= GT_CTF) {
		value = atoi( Info_ValueForKey( info, "capturelimit" ) );
		if ( value ) {
			CG_LoadingAddLine(va( "%s %i", CG_GetStringEdString("MP_INGAME", "CAPTURELIMIT"), value ), OBP_UI_CONTROL_SCALE);
		}
	}

	if (cgs.gametype != GT_SINGLEPLAYER && BG_IsTeamGametype(cgs.gametype))
	{
		value = atoi( Info_ValueForKey( info, "g_forceBasedTeams" ) );
		if ( value ) {
			CG_LoadingAddLine(CG_GetStringEdString("MP_INGAME", "FORCEBASEDTEAMS"), OBP_UI_CONTROL_SCALE);
		}
	}

    if (cgs.gametype != GT_SIEGE)
	{
		valueNOFP = atoi( Info_ValueForKey( info, "g_forcePowerDisable" ) );

		value = atoi( Info_ValueForKey( info, "g_maxForceRank" ) );
		//[VARIOUSMENU]
		//if ( value && !valueNOFP && (value < NUM_FORCE_MASTERY_LEVELS) ) {
		if ( value && valueNOFP != FORCE_ALLOFF && (value < NUM_FORCE_MASTERY_LEVELS) ) {
		//[/VARIOUSMENU]
			char fmStr[1024]; 

			trap_SP_GetStringTextString("MP_INGAME_MAXFORCERANK",fmStr, sizeof(fmStr));

			CG_LoadingAddLine(va( "%s %s", fmStr, CG_GetStringEdString("MP_INGAME", forceMasteryLevels[value]) ), OBP_UI_CONTROL_SCALE);
		}
		//[VARIOUSMENU]
		//else if (!valueNOFP)
		else if (valueNOFP != FORCE_ALLOFF)
		//[VARIOUSMENU]
		{
			char fmStr[1024];
			trap_SP_GetStringTextString("MP_INGAME_MAXFORCERANK",fmStr, sizeof(fmStr));

			CG_LoadingAddLine(va( "%s %s", fmStr, (char *)CG_GetStringEdString("MP_INGAME", forceMasteryLevels[7]) ), OBP_UI_CONTROL_SCALE);
		}

		//[VARIOUSMENU]
		//Modifed Force Status Display.  Used to be used below.  
		//I moved it here to keep things clean.
		if ( valueNOFP == FORCE_ALLOFF ) 
		{
			CG_LoadingAddLine(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "NOFPSET") ), OBP_UI_CONTROL_SCALE);
		}
		else if ( valueNOFP == FORCE_JUMPONLY )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_FORCE_JUMP_ONLY_8E18FED89E", "Force Jump Only"), OBP_UI_CONTROL_SCALE);
		}
		else if ( valueNOFP == FORCE_NEUTRALSONLY )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_NEUTRAL_FORCE_POWERS_ONLY_47841CA9D2", "Neutral Force Powers Only"), OBP_UI_CONTROL_SCALE);
		} 
		else if ( valueNOFP )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_CUSTOM_FORCE_SETUP_63FEC71386", "Custom Force Setup"), OBP_UI_CONTROL_SCALE);
		}


		if (cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL)
		{
			value = atoi( Info_ValueForKey( info, "g_duelWeaponDisable" ) );
		}
		else
		{
			value = atoi( Info_ValueForKey( info, "g_weaponDisable" ) );
		}
		//[MOREWEAPOPTIONS]
		if ( cgs.gametype != GT_JEDIMASTER && value == WP_SABERSONLY ) {
		//if ( cgs.gametype != GT_JEDIMASTER && value ) {
			CG_LoadingAddLine(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "SABERONLYSET") ), OBP_UI_CONTROL_SCALE);
		}
		else if ( value == WP_MELEEONLY )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_MELEE_ONLY_AEE8C0BB87", "Melee Only"), OBP_UI_CONTROL_SCALE);
		}
		else if ( value == WP_MELEESABERS )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_SABERS_MELEE_ONLY_E957D25135", "Sabers & Melee Only"), OBP_UI_CONTROL_SCALE);
		}
		else if ( value == WP_NOEXPLOS )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_NO_EXPLOSIVES_C1EE7F89E9", "No Explosives"), OBP_UI_CONTROL_SCALE);
		}
		else if ( value )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_CUSTOM_WEAPON_SETUP_14DD0ACC44", "Custom Weapon Setup"), OBP_UI_CONTROL_SCALE);
		}
		//[/MOREWEAPOPTIONS]

			value = atoi( Info_ValueForKey( info, "g_itemDisable" ) );

		if ( value == HI_ALLDISABLED )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_NO_ITEMS_9E2909C61C", "No Items"), OBP_UI_CONTROL_SCALE);
		}
		else if ( value == HI_GRAPPLEHOOKJETPACKS )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_GRAPPLE_JETPACKS_8A697D846F", "Grapple & Jetpacks"), OBP_UI_CONTROL_SCALE);
		}
		else if ( value == HI_GRAPPLEHOOKJETPACKSVEHICLES )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_GRAPPLE_JETPACK_VEHICLES_04FE523F86", "Grapple, Jetpack & Vehicles"), OBP_UI_CONTROL_SCALE);
		}
		else if ( value == HI_NOVEHICLES )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_NO_VEHICLES_23D89955C6", "No Vehicles"), OBP_UI_CONTROL_SCALE);
		}
		else if ( value )
		{
			CG_LoadingAddLine(OBP_LocalText("OBP_RUNTIME_CUSTOM_ITEM_SETUP_16EEB06342", "Custom Item Setup"), OBP_UI_CONTROL_SCALE);
		}
		//[VARIOUSMENU]
		//Moved this up to be under the Force Mastery Level.
		/*
		if ( valueNOFP ) {
			CG_LoadingAddLine(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "NOFPSET") ), OBP_UI_CONTROL_SCALE);
		}
		*/
		//[/VARIOUSMENU]
		
	}

	// Display the rules based on type
		CG_LoadingGap(7);
	switch ( cgs.gametype ) {
	case GT_FFA:					
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_FFA_1")));
		break;
	case GT_HOLOCRON:
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_HOLO_1")));
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_HOLO_2")));
		break;
	case GT_JEDIMASTER:
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_JEDI_1")));
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_JEDI_2")));
		break;
	case GT_SINGLEPLAYER:
	case GT_COOPERATIVE:
		break;
	case GT_DUEL:
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_DUEL_1")));
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_DUEL_2")));
		break;
	case GT_POWERDUEL:
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_POWERDUEL_1")));
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_POWERDUEL_2")));
		break;
	case GT_TEAM:
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_TEAM_1")));
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_TEAM_2")));
		break;
	case GT_SIEGE:
		break;
	case GT_CTF:
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_CTF_1")));
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_CTF_2")));
		break;
	case GT_CTY:
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_CTY_1")));
		CG_LoadingAddRules(va( "%s", (char *)CG_GetStringEdString("MP_INGAME", "RULES_CTY_2")));
		break;
	default:
		break;
	}
	CG_LoadingPaintRows(contentTop);
}

/*
===================
CG_LoadBar
===================
*/
void CG_LoadBar(void)
{
	const int numticks = 9, tickwidth = 40, tickheight = 8;
	const int tickpadx = 20, tickpady = 12;
	const int capwidth = 8;
	const int barwidth = numticks*tickwidth+tickpadx*2+capwidth*2, barleft = ((640-barwidth)/2);
	const int barheight = tickheight + tickpady*2, bartop = 480-barheight;
	const int capleft = barleft+tickpadx, tickleft = capleft+capwidth, ticktop = bartop+tickpady;

	trap_R_SetColor( colorWhite );
	// Draw background
	CG_DrawPic(barleft, bartop, barwidth, barheight, cgs.media.loadBarLEDSurround);

	// Draw left cap (backwards)
	CG_DrawPic(tickleft, ticktop, -capwidth, tickheight, cgs.media.loadBarLEDCap);

	// Draw bar
	CG_DrawPic(tickleft, ticktop, tickwidth*cg.loadLCARSStage, tickheight, cgs.media.loadBarLED);

	// Draw right cap
	CG_DrawPic(tickleft+tickwidth*cg.loadLCARSStage, ticktop, capwidth, tickheight, cgs.media.loadBarLEDCap);
}

