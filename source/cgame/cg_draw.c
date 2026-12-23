// Copyright (C) 1999-2000 Id Software, Inc.
//
// cg_draw.c -- draw all of the graphical elements during
// active (after loading) gameplay

#include "cg_local.h"
#include "../game/obp_localization.h"

#include "../game/bg_saga.h"

#include "../ui/ui_shared.h"
#include "../ui/ui_public.h"
#include "../qcommon/obp_hud_layout.h"
#include "../shared/obp_effect_visibility.h"

static float CG_OBPDrawBoundedText(float x, float y, float width, float maxHeight,
    const char *text, float scale, int font, const float *color, qboolean centered);
static qboolean cg_obpHudMenuOpen;
static qboolean CG_OBPCenterMessageActive(void);
static qboolean CG_OBPMidTrayHidden(void);
extern int cgSiegeRoundState;

extern float CG_RadiusForCent( centity_t *cent );
qboolean CG_WorldCoordToScreenCoordFloat(vec3_t worldCoord, float *x, float *y);
qboolean CG_CalcMuzzlePoint( int entityNum, vec3_t muzzle );
static void CG_DrawSiegeTimer(int timeRemaining, qboolean isMyTeam);
static void CG_DrawSiegeDeathTimer( int timeRemaining );
// nmckenzie: DUEL_HEALTH
void CG_DrawDuelistHealth ( float x, float y, float w, float h, int duelist );

// used for scoreboard
extern displayContextDef_t cgDC;
menuDef_t *menuScoreboard = NULL;
vec4_t	bluehudtint = {0.5, 0.5, 1.0, 1.0};
vec4_t	redhudtint = {1.0, 0.5, 0.5, 1.0};
float	*hudTintColor;

int sortedTeamPlayers[TEAM_MAXOVERLAY];
int	numSortedTeamPlayers;

int lastvalidlockdif;

extern float zoomFov; //this has to be global client-side

char systemChat[256];
char teamChat1[256];
char teamChat2[256];

// The time at which you died and the time it will take for you to rejoin game.
int cg_siegeDeathTime = 0;

//[NewHud]
#define MAX_OBPHUD_TICS 8
//#define MAX_HUD_TICS 4

const char *armorTicName[MAX_OBPHUD_TICS] = 
//const char *armorTicName[MAX_HUD_TICS] = 
//[/NewHud]
{
"armor_tic1", 
"armor_tic2", 
"armor_tic3", 
"armor_tic4",
//[NewHud]
"armor_tic5",
"armor_tic6",
"armor_tic7",
"armor_tic8",
//[/NewHud]
};

//[NewHud]
/* not used in new hud
const char *healthTicName[MAX_HUD_TICS] = 
{
"health_tic1", 
"health_tic2", 
"health_tic3", 
"health_tic4", 
};
*/
//[/NewHud]

//[NewHud]
const char *forceTicName[MAX_OBPHUD_TICS] = 
//const char *forceTicName[MAX_HUD_TICS] = 
//[/NewHud]
{
"force_tic1", 
"force_tic2", 
"force_tic3", 
"force_tic4",
//[NewHud]
"force_tic5",
"force_tic6",
"force_tic7",
"force_tic8",
//[/NewHud]
};


//[DodgeSys]
const char *dodgeTicName[MAX_OBPHUD_TICS] = 
{
"dodge_tic1", 
"dodge_tic2", 
"dodge_tic3", 
"dodge_tic4",
"dodge_tic5",
"dodge_tic6",
"dodge_tic7",
"dodge_tic8",
};
//[/DodgeSys]

//[NewHud]
const char *ammoTicName[MAX_OBPHUD_TICS] = 
//const char *ammoTicName[MAX_HUD_TICS] = 
{
"ammo_tic1", 
"ammo_tic2", 
"ammo_tic3", 
"ammo_tic4",
//[NewHud] 
"ammo_tic5",
"ammo_tic6",
"ammo_tic7",
"ammo_tic8",
};

const char *mishapTicName[] = 
{
"mishap_tic1", 
"mishap_tic2", 
"mishap_tic3", 
"mishap_tic4", 
"mishap_tic5",
"mishap_tic6",
"mishap_tic7",
"mishap_tic8",
"mishap_tic9",
"mishap_tic10",
"mishap_tic11",
"mishap_tic12",
"mishap_tic13",
"mishap_tic14",
"mishap_tic15",
//[/NewHud]
};

char *showPowersName[] = 
{
	"HEAL2",//FP_HEAL
	"JUMP2",//FP_LEVITATION
	"SPEED2",//FP_SPEED
	"PUSH2",//FP_PUSH
	"PULL2",//FP_PULL
	"MINDTRICK2",//FP_TELEPATHY
	"GRIP2",//FP_GRIP
	"LIGHTNING2",//FP_LIGHTNING
	"DARK_RAGE2",//FP_RAGE
	"PROTECT2",//FP_PROTECT
	"ABSORB2",//FP_ABSORB
	"TEAM_HEAL2",//FP_TEAM_HEAL
	"TEAM_REPLENISH2",//FP_TEAM_FORCE
	"DRAIN2",//FP_DRAIN
	"SEEING2",//FP_SEE
	"SABER_OFFENSE2",//FP_SABER_OFFENSE
	"SABER_DEFENSE2",//FP_SABER_DEFENSE
	"SABER_THROW2",//FP_SABERTHROW
	NULL
};

char *showPowersName2[] = 
{
	"HEAL3",//FP_HEAL
	"JUMP3",//FP_LEVITATION
	"SPEED3",//FP_SPEED
	"PUSH3",//FP_PUSH
	"PULL3",//FP_PULL
	"MINDTRICK3",//FP_TELEPATHY
	"GRIP3",//FP_GRIP
	"LIGHTNING3",//FP_LIGHTNING
	"DARK_RAGE3",//FP_RAGE
	"PROTECT3",//FP_PROTECT
	"ABSORB3",//FP_ABSORB
	"TEAM_HEAL3",//FP_TEAM_HEAL
	"TEAM_REPLENISH3",//FP_TEAM_FORCE
	"DRAIN3",//FP_DRAIN
	"SEEING3",//FP_SEE
	"SABER_OFFENSE3",//FP_SABER_OFFENSE
	"SABER_DEFENSE3",//FP_SABER_DEFENSE
	"SABER_THROW3",//FP_SABERTHROW
	NULL
};

char *showItemsName[] = 
{	
	"NONE2",//HI_NONE
	"SEEKER2",//HI_SEEKER
	"SHIELD2",//HI_SHIELD
	"MEDPAC2",//HI_MEDPAC
	"SHIELDBOOSTER2",//HI_SHIELDBOOSTER
	"BINOCULARS2",//HI_BINOCULARS
	"SENTRY_GUN2",//HI_SENTRY_GUN
	"JETPACK2",//HI_JETPACK
	"SQUADTEAM2",//HI_SQUADTEAM
	"VEHICLEMOUNT2",//HI_VEHICLEMOUNT
	"EWEB2",//HI_EWEB
	"CLOAK2",//HI_CLOAK
	"FLAMETHROWER2",//HI_FLAMETHROWER
	"ELECTROSHOCKER2",//HI_ELECTROSHOCKER
	"SPHERESHIELD2",//HI_SPHERESHIELD
	"OVERLOAD2",//HI_OVERLOAD
	"GRAPPLE2",//HI_GRAPPLE
	NULL
};

char *showItemsName2[] = 
{
	"NONE3",//HI_NONE
	"SEEKER3",//HI_SEEKER
	"SHIELD3",//HI_SHIELD
	"MEDPAC3",//HI_MEDPAC
	"SHIELDBOOSTER3",//HI_SHIELDBOOSTER
	"BINOCULARS3",//HI_BINOCULARS
	"SENTRY_GUN3",//HI_SENTRY_GUN
	"JETPACK3",//HI_JETPACK
	"SQUADTEAM3",//HI_SQUADTEAM
	"VEHICLEMOUNT3",//HI_VEHICLEMOUNT
	"EWEB3",//HI_EWEB
	"CLOAK3",//HI_CLOAK
	"FLAMETHROWER3",//HI_FLAMETHROWER
	"ELECTROSHOCKER3",//HI_ELECTROSHOCKER
	"SPHERESHIELD3",//HI_SPHERESHIELD
	"OVERLOAD3",//HI_OVERLOAD
	"GRAPPLE3",//HI_GRAPPLE
	NULL
};

char *showItemsName3[] = 
{
	"NONE4",//HI_NONE
	"SEEKER4",//HI_SEEKER
	"SHIELD4",//HI_SHIELD
	"MEDPAC4",//HI_MEDPAC
	"SHIELDBOOSTER4",//HI_SHIELDBOOSTER
	"BINOCULARS4",//HI_BINOCULARS
	"SENTRY_GUN4",//HI_SENTRY_GUN
	"JETPACK4",//HI_JETPACK
	"SQUADTEAM4",//HI_SQUADTEAM
	"VEHICLEMOUNT4",//HI_VEHICLEMOUNT
	"EWEB4",//HI_EWEB
	"CLOAK4",//HI_CLOAK
	"FLAMETHROWER4",//HI_FLAMETHROWER
	"ELECTROSHOCKER4",//HI_ELECTROSHOCKER
	"SPHERESHIELD4",//HI_SPHERESHIELD
	"OVERLOAD4",//HI_OVERLOAD
	"GRAPPLE4",//HI_GRAPPLE
	NULL
};

char *showItemsName4[] = 
{
	"NONE5",//HI_NONE
	"SEEKER5",//HI_SEEKER
	"SHIELD5",//HI_SHIELD
	"MEDPAC5",//HI_MEDPAC
	"SHIELDBOOSTER5",//HI_SHIELDBOOSTER
	"BINOCULARS5",//HI_BINOCULARS
	"SENTRY_GUN5",//HI_SENTRY_GUN
	"JETPACK5",//HI_JETPACK
	"SQUADTEAM5",//HI_SQUADTEAM
	"VEHICLEMOUNT5",//HI_VEHICLEMOUNT
	"EWEB5",//HI_EWEB
	"CLOAK5",//HI_CLOAK
	"FLAMETHROWER5",//HI_FLAMETHROWER
	"ELECTROSHOCKER5",//HI_ELECTROSHOCKER
	"SPHERESHIELD5",//HI_SPHERESHIELD
	"OVERLOAD5",//HI_OVERLOAD
	"GRAPPLE5",//HI_GRAPPLE
	NULL
};

char *showItemsName5[] = 
{
	"NONE6",//HI_NONE
	"SEEKER6",//HI_SEEKER
	"SHIELD6",//HI_SHIELD
	"MEDPAC6",//HI_MEDPAC
	"SHIELDBOOSTER6",//HI_SHIELDBOOSTER
	"BINOCULARS6",//HI_BINOCULARS
	"SENTRY_GUN6",//HI_SENTRY_GUN
	"JETPACK6",//HI_JETPACK
	"SQUADTEAM6",//HI_SQUADTEAM
	"VEHICLEMOUNT6",//HI_VEHICLEMOUNT
	"EWEB6",//HI_EWEB
	"CLOAK6",//HI_CLOAK
	"FLAMETHROWER6",//HI_FLAMETHROWER
	"ELECTROSHOCKER6",//HI_ELECTROSHOCKER
	"SPHERESHIELD6",//HI_SPHERESHIELD
	"OVERLOAD6",//HI_OVERLOAD
	"GRAPPLE6",//HI_GRAPPLE
	NULL
};

char *showItemsName6[] = 
{
	"NONE7",//HI_NONE
	"SEEKER7",//HI_SEEKER
	"SHIELD7",//HI_SHIELD
	"MEDPAC7",//HI_MEDPAC
	"SHIELDBOOSTER7",//HI_SHIELDBOOSTER
	"BINOCULARS7",//HI_BINOCULARS
	"SENTRY_GUN7",//HI_SENTRY_GUN
	"JETPACK7",//HI_JETPACK
	"SQUADTEAM7",//HI_SQUADTEAM
	"VEHICLEMOUNT7",//HI_VEHICLEMOUNT
	"EWEB7",//HI_EWEB
	"CLOAK7",//HI_CLOAK
	"FLAMETHROWER7",//HI_FLAMETHROWER
	"ELECTROSHOCKER7",//HI_ELECTROSHOCKER
	"SPHERESHIELD7",//HI_SPHERESHIELD
	"OVERLOAD7",//HI_OVERLOAD
	"GRAPPLE7",//HI_GRAPPLE
	NULL
};

char *showItemsName7[] = 
{
	"NONE8",//HI_NONE
	"SEEKER8",//HI_SEEKER
	"SHIELD8",//HI_SHIELD
	"MEDPAC8",//HI_MEDPAC
	"SHIELDBOOSTER8",//HI_SHIELDBOOSTER
	"BINOCULARS8",//HI_BINOCULARS
	"SENTRY_GUN8",//HI_SENTRY_GUN
	"JETPACK8",//HI_JETPACK
	"SQUADTEAM8",//HI_SQUADTEAM
	"VEHICLEMOUNT8",//HI_VEHICLEMOUNT
	"EWEB8",//HI_EWEB
	"CLOAK8",//HI_CLOAK
	"FLAMETHROWER8",//HI_FLAMETHROWER
	"ELECTROSHOCKER8",//HI_ELECTROSHOCKER
	"SPHERESHIELD8",//HI_SPHERESHIELD
	"OVERLOAD8",//HI_OVERLOAD
	"GRAPPLE8",//HI_GRAPPLE
	NULL
};

char *showItemsName8[] = 
{
	"NONE9",//HI_NONE
	"SEEKER9",//HI_SEEKER
	"SHIELD9",//HI_SHIELD
	"MEDPAC9",//HI_MEDPAC
	"SHIELDBOOSTER9",//HI_SHIELDBOOSTER
	"BINOCULARS9",//HI_BINOCULARS
	"SENTRY_GUN9",//HI_SENTRY_GUN
	"JETPACK9",//HI_JETPACK
	"SQUADTEAM9",//HI_SQUADTEAM
	"VEHICLEMOUNT9",//HI_VEHICLEMOUNT
	"EWEB9",//HI_EWEB
	"CLOAK9",//HI_CLOAK
	"FLAMETHROWER9",//HI_FLAMETHROWER
	"ELECTROSHOCKER9",//HI_ELECTROSHOCKER
	"SPHERESHIELD9",//HI_SPHERESHIELD
	"OVERLOAD9",//HI_OVERLOAD
	"GRAPPLE9",//HI_GRAPPLE
	NULL
};
char *showItemsName9[] = 
{
	"NONE10",//HI_NONE
	"SEEKER10",//HI_SEEKER
	"SHIELD10",//HI_SHIELD
	"MEDPAC10",//HI_MEDPAC
	"SHIELDBOOSTER10",//HI_SHIELDBOOSTER
	"BINOCULARS10",//HI_BINOCULARS
	"SENTRY_GUN10",//HI_SENTRY_GUN
	"JETPACK10",//HI_JETPACK
	"SQUADTEAM10",//HI_SQUADTEAM
	"VEHICLEMOUNT10",//HI_VEHICLEMOUNT
	"EWEB10",//HI_EWEB
	"CLOAK10",//HI_CLOAK
	"FLAMETHROWER10",//HI_FLAMETHROWER
	"ELECTROSHOCKER10",//HI_ELECTROSHOCKER
	"SPHERESHIELD10",//HI_SPHERESHIELD
	"OVERLOAD10",//HI_OVERLOAD
	"GRAPPLE10",//HI_GRAPPLE
	NULL
};

// New squad-team faction variants. Only HI_SQUADTEAM differs from option 9.
char *showItemsName10[] = 
{
	"NONE10",//HI_NONE
	"SEEKER10",//HI_SEEKER
	"SHIELD10",//HI_SHIELD
	"MEDPAC10",//HI_MEDPAC
	"SHIELDBOOSTER10",//HI_SHIELDBOOSTER
	"BINOCULARS10",//HI_BINOCULARS
	"SENTRY_GUN10",//HI_SENTRY_GUN
	"JETPACK10",//HI_JETPACK
	"SQUADTEAM11",//HI_SQUADTEAM - Bounty Hunters
	"VEHICLEMOUNT10",//HI_VEHICLEMOUNT
	"EWEB10",//HI_EWEB
	"CLOAK10",//HI_CLOAK
	"FLAMETHROWER10",//HI_FLAMETHROWER
	"ELECTROSHOCKER10",//HI_ELECTROSHOCKER
	"SPHERESHIELD10",//HI_SPHERESHIELD
	"OVERLOAD10",//HI_OVERLOAD
	"GRAPPLE10",//HI_GRAPPLE
	NULL
};

char *showItemsName11[] = 
{
	"NONE10",//HI_NONE
	"SEEKER10",//HI_SEEKER
	"SHIELD10",//HI_SHIELD
	"MEDPAC10",//HI_MEDPAC
	"SHIELDBOOSTER10",//HI_SHIELDBOOSTER
	"BINOCULARS10",//HI_BINOCULARS
	"SENTRY_GUN10",//HI_SENTRY_GUN
	"JETPACK10",//HI_JETPACK
	"SQUADTEAM12",//HI_SQUADTEAM - First Order
	"VEHICLEMOUNT10",//HI_VEHICLEMOUNT
	"EWEB10",//HI_EWEB
	"CLOAK10",//HI_CLOAK
	"FLAMETHROWER10",//HI_FLAMETHROWER
	"ELECTROSHOCKER10",//HI_ELECTROSHOCKER
	"SPHERESHIELD10",//HI_SPHERESHIELD
	"OVERLOAD10",//HI_OVERLOAD
	"GRAPPLE10",//HI_GRAPPLE
	NULL
};

char *showItemsName12[] = 
{
	"NONE10",//HI_NONE
	"SEEKER10",//HI_SEEKER
	"SHIELD10",//HI_SHIELD
	"MEDPAC10",//HI_MEDPAC
	"SHIELDBOOSTER10",//HI_SHIELDBOOSTER
	"BINOCULARS10",//HI_BINOCULARS
	"SENTRY_GUN10",//HI_SENTRY_GUN
	"JETPACK10",//HI_JETPACK
	"SQUADTEAM13",//HI_SQUADTEAM - Resistance
	"VEHICLEMOUNT10",//HI_VEHICLEMOUNT
	"EWEB10",//HI_EWEB
	"CLOAK10",//HI_CLOAK
	"FLAMETHROWER10",//HI_FLAMETHROWER
	"ELECTROSHOCKER10",//HI_ELECTROSHOCKER
	"SPHERESHIELD10",//HI_SPHERESHIELD
	"OVERLOAD10",//HI_OVERLOAD
	"GRAPPLE10",//HI_GRAPPLE
	NULL
};
//Called from UI shared code. For now we'll just redirect to the normal anim load function.

int UI_ParseAnimationFile(const char *filename, animation_t *animset, qboolean isHumanoid) 
{
	return BG_ParseAnimationFile(filename, animset, isHumanoid);
}

int MenuFontToHandle(int iMenuFont)
{
	switch (iMenuFont)
	{
		case FONT_SMALL:	return cgDC.Assets.qhSmallFont;
		case FONT_SMALL2:	return cgDC.Assets.qhSmall2Font;
		case FONT_MEDIUM:	return cgDC.Assets.qhMediumFont;
		case FONT_LARGE:	return cgDC.Assets.qhMediumFont;//cgDC.Assets.qhBigFont;
			//fixme? Big fonr isn't registered...?
	}

	return cgDC.Assets.qhMediumFont;
}

#define CG_TEXT_COLOR_BUFFER_SIZE 4096

int CG_Text_Width(const char *text, float scale, int iMenuFont) 
{
	int iFontIndex = MenuFontToHandle(iMenuFont);
	char cleanText[CG_TEXT_COLOR_BUFFER_SIZE];

	Q_StripColorStrings( text, cleanText, sizeof( cleanText ) );
	return trap_R_Font_StrLenPixels(cleanText, iFontIndex, scale);
}

int CG_Text_Height(const char *text, float scale, int iMenuFont) 
{
	int iFontIndex = MenuFontToHandle(iMenuFont);

	return trap_R_Font_HeightPixels(iFontIndex, scale);
}

/* Use the exact shared R6 data tier, rather than normalizing the font to
 * a different physical pixel height. Compact descriptive rows use 0.75. */
float CG_HudTextScale(void)
{
    return OBP_HUD_DATA_SCALE;
}

#include "../qcommon/qfiles.h"	// for STYLE_BLINK etc
void CG_Text_Paint(float x, float y, float scale, vec4_t color, const char *text, float adjust, int limit, int style, int iMenuFont) 
{
	int iStyleOR = 0;
	int iFontIndex = MenuFontToHandle(iMenuFont);
	int remainingChars = limit ? limit : -1;
	const char *segmentStart;
	const char *scan;
	float drawX = x;
	vec4_t currentColor;
	char segment[CG_TEXT_COLOR_BUFFER_SIZE];
	
	if ( !text ) {
		return;
	}

	/* HUD header text can opt into the renderer's capital-top origin without
	 * changing the legacy origin used by menus, chat and other text. */
	switch (style & ~STYLE_TOP_ALIGN)
	{
	case  ITEM_TEXTSTYLE_NORMAL:			iStyleOR = 0;break;					// JK2 normal text
	case  ITEM_TEXTSTYLE_BLINK:				iStyleOR = STYLE_BLINK;break;		// JK2 fast blinking
	case  ITEM_TEXTSTYLE_PULSE:				iStyleOR = STYLE_BLINK;break;		// JK2 slow pulsing
	case  ITEM_TEXTSTYLE_SHADOWED:			iStyleOR = (int)STYLE_DROPSHADOW;break;	// JK2 drop shadow ( need a color for this )
	case  ITEM_TEXTSTYLE_OUTLINED:			iStyleOR = (int)STYLE_DROPSHADOW;break;	// JK2 drop shadow ( need a color for this )
	case  ITEM_TEXTSTYLE_OUTLINESHADOWED:	iStyleOR = (int)STYLE_DROPSHADOW;break;	// JK2 drop shadow ( need a color for this )
	case  ITEM_TEXTSTYLE_SHADOWEDMORE:		iStyleOR = (int)STYLE_DROPSHADOW;break;	// JK2 drop shadow ( need a color for this )
	}

	if (style & STYLE_TOP_ALIGN)
		iStyleOR |= STYLE_TOP_ALIGN;

	memcpy( currentColor, color, sizeof( currentColor ) );
	segmentStart = text;
	scan = text;

	while ( 1 ) {
		int colorLength = *scan ? Q_ColorStringLength( scan ) : 0;

		if ( !*scan || colorLength ) {
			int segmentLength = (int)( scan - segmentStart );

			if ( segmentLength > 0 && remainingChars != 0 ) {
				int segmentChars;
				int drawLimit;

				if ( segmentLength >= (int)sizeof( segment ) ) {
					segmentLength = sizeof( segment ) - 1;
				}

				memcpy( segment, segmentStart, segmentLength );
				segment[segmentLength] = '\0';
				segmentChars = trap_R_Font_StrLenChars( segment );
				drawLimit = remainingChars < 0 ? -1 : remainingChars;

				trap_R_Font_DrawString( (int)drawX, (int)y, segment, currentColor,
					iStyleOR | iFontIndex, drawLimit, scale );

				if ( remainingChars >= 0 ) {
					if ( segmentChars >= remainingChars ) {
						break;
					}
					remainingChars -= segmentChars;
				}

				drawX += trap_R_Font_StrLenPixels( segment, iFontIndex, scale );
			}

			if ( !*scan || remainingChars == 0 ) {
				break;
			}

			Q_ColorStringColor( scan, currentColor );
			currentColor[3] = color[3];
			scan += colorLength;
			segmentStart = scan;
			continue;
		}

		scan++;
	}
}

/*
qboolean CG_WorldCoordToScreenCoord(vec3_t worldCoord, int *x, int *y)

  Take any world coord and convert it to a 2D virtual 640x480 screen coord
*/
/*
qboolean CG_WorldCoordToScreenCoordFloat(vec3_t worldCoord, float *x, float *y)
{
	int	xcenter, ycenter;
	vec3_t	local, transformed;

//	xcenter = cg.refdef.width / 2;//gives screen coords adjusted for resolution
//	ycenter = cg.refdef.height / 2;//gives screen coords adjusted for resolution
	
	//NOTE: did it this way because most draw functions expect virtual 640x480 coords
	//	and adjust them for current resolution
	xcenter = 640 / 2;//gives screen coords in virtual 640x480, to be adjusted when drawn
	ycenter = 480 / 2;//gives screen coords in virtual 640x480, to be adjusted when drawn

	VectorSubtract (worldCoord, cg.refdef.vieworg, local);

	transformed[0] = DotProduct(local,vright);
	transformed[1] = DotProduct(local,vup);
	transformed[2] = DotProduct(local,vfwd);		

	// Make sure Z is not negative.
	if(transformed[2] < 0.01)
	{
		return qfalse;
	}
	// Simple convert to screen coords.
	float xzi = xcenter / transformed[2] * (90.0/cg.refdef.fov_x);
	float yzi = ycenter / transformed[2] * (90.0/cg.refdef.fov_y);

	*x = xcenter + xzi * transformed[0];
	*y = ycenter - yzi * transformed[1];

	return qtrue;
}

qboolean CG_WorldCoordToScreenCoord( vec3_t worldCoord, int *x, int *y )
{
	float	xF, yF;
	qboolean retVal = CG_WorldCoordToScreenCoordFloat( worldCoord, &xF, &yF );
	*x = (int)xF;
	*y = (int)yF;
	return retVal;
}
*/


/*
================
Active effect option-state helpers

EF2_FP_OPTION_2 describes the currently selected force subtype. Some force
powers keep running after the player scrolls to another power, so resolve each
active icon from that power's state and the viewed player's variant profile.

Binoculars do not use EF2_HI_OPTION_2/3. Those bits belong to the selected
holdable icon subtype system. Binocular active mode is encoded by zoom state:
  zoomMode 2                 = normal binoculars
  zoomMode 3 + !zoomLocked   = thermal binoculars
  zoomMode 3 + zoomLocked    = x-ray binoculars
================
*/
static int cg_activeForceIconFlags[NUM_FORCE_POWERS];
static qboolean cg_activeForceIconWasActive[NUM_FORCE_POWERS];

static int CG_CurrentForceIconFlags( void )
{
	return (cg.snap->ps.eFlags2 & EF2_FP_OPTION_2);
}

//[ActiveForceDirectButtonIconFix4]
// Active force icons must not depend on the force-selection HUD state.  Direct
// keybinds such as +force_absorb/+force_protect can start a duration power
// without first cycling the HUD selection, so fd.forcePowerSelected and
// EF2_FP_OPTION_2 may still describe the previously selected power on the first
// active snapshot.  Prefer the actual active-state markers where they exist
// (userInt3 flags set by game code), then fall back to the local forcepowers
// config string used to choose the alternate power variant.
static qboolean CG_UserInt3FlagActiveForIcon( int flag )
{
	const playerState_t *ps;
	const centity_t *cent;

	if ( !cg.snap || flag < 0 || flag >= 32 )
	{
		return qfalse;
	}

	ps = &cg.snap->ps;
	if ( (unsigned int)ps->userInt3 & (1u << flag) )
	{
		return qtrue;
	}

	if ( ps->clientNum < 0 || ps->clientNum >= MAX_GENTITIES )
	{
		return qfalse;
	}
	cent = &cg_entities[ps->clientNum];
	if ( (unsigned int)cent->currentState.userInt3 & (1u << flag) )
	{
		return qtrue;
	}

	return qfalse;
}

static int CG_ActiveForceIconFlagsFromState( int forcePower )
{
	if ( !cg.snap || forcePower < 0 || forcePower >= NUM_FORCE_POWERS ||
		!(cg.snap->ps.fd.forcePowersActive & (1 << forcePower)) )
	{
		return 0;
	}

	switch ( forcePower )
	{
	case FP_ABSORB:
		return CG_UserInt3FlagActiveForIcon( FLAG_ABSORB2 ) ? EF2_FP_OPTION_2 : 0;
	case FP_PROTECT:
		return CG_UserInt3FlagActiveForIcon( FLAG_PROTECT2 ) ? EF2_FP_OPTION_2 : 0;
	case FP_RAGE:
		return CG_UserInt3FlagActiveForIcon( FLAG_RAGE2 ) ? EF2_FP_OPTION_2 : 0;
	case FP_DRAIN:
		return CG_UserInt3FlagActiveForIcon( FLAG_DRAIN2 ) ? EF2_FP_OPTION_2 : 0;
	case FP_LIGHTNING:
		return CG_UserInt3FlagActiveForIcon( FLAG_LIGHTNING2 ) ? EF2_FP_OPTION_2 : 0;
	case FP_TEAM_FORCE:
		return CG_UserInt3FlagActiveForIcon( FLAG_DESTRUCTION2 ) ? EF2_FP_OPTION_2 : 0;
	case FP_PUSH:
		return CG_UserInt3FlagActiveForIcon( FLAG_PUSH2 ) ? EF2_FP_OPTION_2 : 0;
	case FP_PULL:
		return CG_UserInt3FlagActiveForIcon( FLAG_PULL2 ) ? EF2_FP_OPTION_2 : 0;
	default:
		break;
	}

	return 0;
}

static int CG_SkillLevelFromForceInfoForIcon( const char *forceInfo, int skill )
{
	const char *levels;
	int levelIndex;
	char levelChar;

	if ( !forceInfo || skill < 0 || skill >= NUM_SKILLS )
	{
		return FORCE_LEVEL_0;
	}

	// forcePowers is formatted as "rank-side-levels".  Locate the second dash
	// rather than assuming a fixed 4-character header, because OBP rank values
	// can be larger than the original JKA single-digit ranks.
	levels = strchr( forceInfo, '-' );
	if ( !levels )
	{
		return FORCE_LEVEL_0;
	}
	levels++;

	levels = strchr( levels, '-' );
	if ( !levels )
	{
		return FORCE_LEVEL_0;
	}
	levels++;

	levelIndex = NUM_FORCE_POWERS + skill;
	if ( levelIndex < 0 || levelIndex >= (int)strlen( levels ) )
	{
		return FORCE_LEVEL_0;
	}

	levelChar = levels[levelIndex];
	if ( levelChar < '0' || levelChar > '3' )
	{
		return FORCE_LEVEL_0;
	}

	return levelChar - '0';
}

static int CG_LocalSkillLevelForForceIcon( int skill )
{
	char forcePowers[MAX_FORCE_PROFILE_STRING];
	clientInfo_t *ci;
	int level;

	if ( !cg.snap || skill < 0 || skill >= NUM_SKILLS ||
		cg.snap->ps.clientNum < 0 || cg.snap->ps.clientNum >= MAX_CLIENTS )
	{
		return FORCE_LEVEL_0;
	}

	// The local userinfo cvar is available immediately on map start, while the
	// clientinfo configstring can lag behind until other UI activity refreshes it.
	// This is the important part for direct force buttons pressed immediately
	// after entering a map.
	/* A followed/demo player's direct-bind variant belongs to that player,
	 * never to the spectator's local Force configuration. */
	if ( cg.snap->ps.clientNum == cg.clientNum &&
		!(cg.snap->ps.pm_flags & PMF_FOLLOW) && !cg.demoPlayback )
	{
		trap_Cvar_VariableStringBuffer( "forcepowers", forcePowers, sizeof( forcePowers ) );
		level = CG_SkillLevelFromForceInfoForIcon( forcePowers, skill );
		if ( level > FORCE_LEVEL_0 )
		{
			return level;
		}
	}

	ci = &cgs.clientinfo[cg.snap->ps.clientNum];
	if ( ci->infoValid )
	{
		return CG_SkillLevelFromForceInfoForIcon( ci->forcePowers, skill );
	}

	return FORCE_LEVEL_0;
}

static int CG_AltSkillForForcePowerIcon( int forcePower )
{
	switch ( forcePower )
	{
	case FP_PUSH:
		return SK_PUSHA;
	case FP_PULL:
		return SK_PULLA;
	case FP_HEAL:
		return SK_HEALA;
	case FP_PROTECT:
		return SK_PROTECTA;
	case FP_ABSORB:
		return SK_ABSORBA;
	case FP_TELEPATHY:
		return SK_TELEPATHYA;
	case FP_TEAM_HEAL:
		return SK_STASISA;
	case FP_GRIP:
		return SK_GRIPA;
	case FP_LIGHTNING:
		return SK_LIGHTNINGA;
	case FP_DRAIN:
		return SK_DRAINA;
	case FP_RAGE:
		return SK_RAGEA;
	case FP_TEAM_FORCE:
		return SK_DESTRUCTIONA;
	default:
		break;
	}

	return -1;
}

static int CG_ForcePowerIconFlagsForPower( int forcePower )
{
	int altSkill;
	int activeFlags;

	if ( !cg.snap || forcePower < 0 || forcePower >= NUM_FORCE_POWERS )
	{
		return 0;
	}

	activeFlags = CG_ActiveForceIconFlagsFromState( forcePower );
	if ( activeFlags )
	{
		return activeFlags;
	}

	// If the currently selected HUD power matches this icon, the server-selected
	// option bit is still the best source for the selection HUD and for powers
	// that do not have a persistent userInt3 active marker.
	if ( cg.snap->ps.fd.forcePowerSelected == forcePower && CG_CurrentForceIconFlags() )
	{
		return CG_CurrentForceIconFlags();
	}

	altSkill = CG_AltSkillForForcePowerIcon( forcePower );
	if ( altSkill < 0 || cg.snap->ps.fd.forcePowerLevel[forcePower] < FORCE_LEVEL_1 )
	{
		return 0;
	}

	if ( CG_LocalSkillLevelForForceIcon( altSkill ) == FORCE_LEVEL_2 )
	{
		return EF2_FP_OPTION_2;
	}

	return 0;
}
//[/ActiveForceDirectButtonIconFix4]

static int CG_ActiveForceIconFlags( int forcePower )
{
	if ( forcePower < 0 || forcePower >= NUM_FORCE_POWERS )
	{
		return 0;
	}

	return cg_activeForceIconFlags[forcePower];
}

static void CG_UpdateActiveForceIconFlags( void )
{
	int i;

	if ( !cg.snap )
	{
		for ( i = 0; i < NUM_FORCE_POWERS; i++ )
		{
			cg_activeForceIconWasActive[i] = qfalse;
			cg_activeForceIconFlags[i] = 0;
		}
		return;
	}

	for ( i = 0; i < NUM_FORCE_POWERS; i++ )
	{
		if ( cg.snap->ps.fd.forcePowersActive & (1 << i) )
		{
			//[ActiveForceDirectButtonIconFix4]
			// Re-evaluate from the active power itself every frame.  The variant is
			// tied to the power/skill that is actually running, not to whichever
			// power the selection HUD happens to be highlighting.
			cg_activeForceIconWasActive[i] = qtrue;
			cg_activeForceIconFlags[i] = CG_ForcePowerIconFlagsForPower( i );
			//[/ActiveForceDirectButtonIconFix4]
		}
		else
		{
			cg_activeForceIconWasActive[i] = qfalse;
			cg_activeForceIconFlags[i] = 0;
		}
	}
}

static qboolean CG_BinocularThermalActive( void )
{
	if ( cg.predictedPlayerState.zoomMode == 3 && !cg.predictedPlayerState.zoomLocked )
	{
		return qtrue;
	}

	if ( cg.snap && cg.snap->ps.zoomMode == 3 && !cg.snap->ps.zoomLocked )
	{
		return qtrue;
	}

	return qfalse;
}

static qboolean CG_BinocularXRayActive( void )
{
	if ( cg.predictedPlayerState.zoomMode == 3 && cg.predictedPlayerState.zoomLocked )
	{
		return qtrue;
	}

	if ( cg.snap && cg.snap->ps.zoomMode == 3 && cg.snap->ps.zoomLocked )
	{
		return qtrue;
	}

	return qfalse;
}

static void CG_DrawBinocularLensModeTint( void )
{
	vec4_t color;

	if ( CG_BinocularXRayActive() )
	{
		/* Level 3: strong purple x-ray lens tint, constrained to the binocular lens. */
		color[0] = 0.65f;
		color[1] = 0.08f;
		color[2] = 1.0f;
		color[3] = 0.34f;
		trap_R_SetColor( color );
		CG_DrawPic( 34, 48, 570, 362, cgs.media.whiteShader );

		/*
		 * Keep the level-3 contrast boost, but apply it uniformly across the
		 * complete binocular pane.  The old cropCircleGlow pass made the center
		 * brighter than the surrounding frame and exposed a large circular edge.
		 * Using the same color/alpha as a full-pane white pass preserves the
		 * x-ray contrast without adding a circular frame.
		 */
		color[0] = 0.78f;
		color[1] = 0.24f;
		color[2] = 1.0f;
		color[3] = 0.20f;
		trap_R_SetColor( color );
		CG_DrawPic( 34, 48, 570, 362, cgs.media.whiteShader );
	}
	else if ( CG_BinocularThermalActive() )
	{
		/* Level 2: strong red/orange thermal lens tint, constrained to the binocular lens. */
		color[0] = 1.0f;
		color[1] = 0.28f;
		color[2] = 0.03f;
		color[3] = 0.32f;
		trap_R_SetColor( color );
		CG_DrawPic( 34, 48, 570, 362, cgs.media.whiteShader );

		/*
		 * Keep the level-2 heat/contrast boost over the whole binocular pane.
		 * This replaces the old circular cropCircleGlow with the same tint and
		 * opacity applied uniformly, so the former frame area matches the circle.
		 */
		color[0] = 1.0f;
		color[1] = 0.45f;
		color[2] = 0.06f;
		color[3] = 0.18f;
		trap_R_SetColor( color );
		CG_DrawPic( 34, 48, 570, 362, cgs.media.whiteShader );
	}

	trap_R_SetColor( NULL );
}

static void CG_DrawBinocularModeHUD( void )
{
	vec4_t color;
	const char *modeName;
    if (cg.scoreBoardShowing) return;

	if ( CG_BinocularXRayActive() )
	{
		modeName = OBP_LocalText("OBP_RUNTIME_X_RAY_OPTICS_C3BD57E621", "X-RAY OPTICS");
		color[0] = 0.90f;
		color[1] = 0.35f;
		color[2] = 1.0f;
		color[3] = 0.95f;
	}
	else if ( CG_BinocularThermalActive() )
	{
		modeName = OBP_LocalText("OBP_RUNTIME_THERMAL_OPTICS_C5164F46BE", "THERMAL OPTICS");
		color[0] = 1.0f;
		color[1] = 0.58f;
		color[2] = 0.12f;
		color[3] = 0.95f;
	}
	else
	{
		modeName = OBP_LocalText("OBP_RUNTIME_NORMAL_OPTICS_5BBEDE502B", "NORMAL OPTICS");
		color[0] = 0.25f;
		color[1] = 1.0f;
		color[2] = 0.45f;
		color[3] = 0.90f;
	}

	/* Keep the mode caption below the map and above the resource panel. */
	CG_OBPDrawBoundedText(SCREEN_WIDTH - OBP_HUD_RIGHT_MARGIN - OBP_HUD_RIGHT_PANEL_WIDTH,
        OBP_HUD_BINOCULAR_TOP, OBP_HUD_RIGHT_PANEL_WIDTH, OBP_HUD_CAPTION_HEIGHT,
		modeName, OBP_HUD_CAPTION_SCALE, FONT_MEDIUM, color, qtrue);
	trap_R_SetColor( NULL );
}

static qboolean CG_OBPForceViewEffectsVisible( void )
{
	return cg.snap && cg.snap->ps.clientNum >= 0 &&
		cg.snap->ps.clientNum < MAX_CLIENTS && !cg.renderingThirdPerson &&
		cgs.clientinfo[cg.snap->ps.clientNum].team != TEAM_SPECTATOR &&
		!CG_CampaignRemoteView();
}


static qboolean CG_DeadlySightActive( void )
{
	const playerState_t *ps;
	const centity_t *cent;

	if ( !cg.snap )
	{
		return qfalse;
	}

	ps = &cg.snap->ps;

	/* Deadly Sight is carried by FP_ABSORB in game code. Do not draw this
	 * for normal Absorb: require the alternate-skill marker that game sets
	 * when ForceDeathsight starts. */
	if ( !(ps->fd.forcePowersActive & (1 << FP_ABSORB)) )
	{
		return qfalse;
	}

	if ( ps->userInt3 & (1 << FLAG_ABSORB2) )
	{
		return qtrue;
	}

	if ( ps->clientNum < 0 || ps->clientNum >= MAX_GENTITIES )
	{
		return qfalse;
	}
	cent = &cg_entities[ps->clientNum];
	if ( cent->currentState.userInt3 & (1 << FLAG_ABSORB2) )
	{
		return qtrue;
	}

	return qfalse;
}



static void CG_DrawForceSeeVanillaAura( void )
{
	static qhandle_t jsenseShader = 0;
	vec4_t color;

	if ( !cg.snap || !(cg.snap->ps.fd.forcePowersActive & (1 << FP_SEE)) ||
		cg.snap->ps.fd.forcePowerLevel[FP_SEE] < FORCE_LEVEL_1 )
	{
		return;
	}

	if ( !jsenseShader )
	{
		jsenseShader = trap_R_RegisterShader( "gfx/2d/jsense" );
	}

	/* Vanilla Force Sight overlay.  Light purple/transparent so it keeps the
	 * circular aura without turning into an opaque full-screen wash. */
	color[0] = 0.86f;
	color[1] = 0.42f;
	color[2] = 1.0f;
	color[3] = 0.55f;
	trap_R_SetColor( color );
	CG_DrawPic( 0, 0, 640, 480, jsenseShader );

	/* Very soft second pass for the lighter purple corona visible in vanilla. */
	color[0] = 1.0f;
	color[1] = 0.78f;
	color[2] = 1.0f;
	color[3] = 0.16f;
	trap_R_SetColor( color );
	CG_DrawPic( 0, 0, 640, 480, jsenseShader );

	trap_R_SetColor( NULL );
}

static void CG_DrawDeadlySightAura( void )
{
	static qhandle_t dsenseShader = 0;
	static qhandle_t dsenseShader2 = 0;
	vec4_t color;

	if ( !CG_DeadlySightActive() )
	{
		return;
	}

	if ( !dsenseShader )
	{
		dsenseShader = trap_R_RegisterShader( "gfx/2d/dsense" );
	}
	if ( !dsenseShader2 )
	{
		dsenseShader2 = trap_R_RegisterShader( "gfx/2d/dsense2" );
	}

	/* Match Force See: fullscreen shader passes. The shader uses additive
	 * blending, so black parts of the gfx are transparent and do not block
	 * the player's view. Do not rotate the screen quad here. */
	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
	color[3] = 0.55f;
	trap_R_SetColor( color );
	CG_DrawPic( 0, 0, 640, 480, dsenseShader );

	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
	color[3] = 0.16f;
	trap_R_SetColor( color );
	CG_DrawPic( 0, 0, 640, 480, dsenseShader2 );

	trap_R_SetColor( NULL );
}

/* Select with the same option priority as FireWeapon. These are weapon
 * options in the predicted player state, not the current projectile flags. */
static int CG_OBPSniperScopeVariant(int flags)
{
	if (flags & EF2_WP_OPTION_6) return 5;
	if (flags & EF2_WP_OPTION_5) return 4;
	if (flags & EF2_WP_OPTION_4) return 3;
	if (flags & EF2_WP_OPTION_3) return 2;
	if (flags & EF2_WP_OPTION_2) return 1;
	return 0;
}

static void CG_OBPScopeRect(float x, float y, float w, float h,
	float aspect, const float *color)
{
	CG_FillRect(320.0f + (x - 320.0f) * aspect, y, w * aspect, h, color);
}

/* A missing optional image must not make all six weapons look identical.
 * These simple, distinct sights also keep the aim point usable during a
 * source-only installation. The asset pack supplies the detailed artwork. */
static void CG_OBPDrawScopeFallback(int variant, float aspect, const float *color)
{
	int i;
	float arm = variant == 4 ? 150.0f : variant == 1 ? 105.0f : 62.0f;
	CG_OBPScopeRect(320.0f - arm, 239.5f, arm - 8.0f, 1.0f, aspect, color);
	CG_OBPScopeRect(328.0f, 239.5f, arm - 8.0f, 1.0f, aspect, color);
	CG_OBPScopeRect(319.5f, 240.0f - arm, 1.0f, arm - 8.0f, aspect, color);
	CG_OBPScopeRect(319.5f, 248.0f, 1.0f, arm - 8.0f, aspect, color);
	if (variant == 0)
	{
		for (i = -1; i <= 1; i += 2)
		{
			float x = i < 0 ? 240.0f : 384.0f;
			CG_OBPScopeRect(x, 160.0f, 16.0f, 1.5f, aspect, color);
			CG_OBPScopeRect(x, 318.5f, 16.0f, 1.5f, aspect, color);
			CG_OBPScopeRect(i < 0 ? 240.0f : 398.5f, 160.0f, 1.5f, 16.0f, aspect, color);
			CG_OBPScopeRect(i < 0 ? 240.0f : 398.5f, 304.0f, 1.5f, 16.0f, aspect, color);
		}
	}
	else if (variant == 1 || variant == 4)
	{
		for (i = -5; i <= 5; i++)
		{
			if (!i) continue;
			CG_OBPScopeRect(319.0f + i * 18.0f, variant == 1 ? 238.0f : 236.0f,
				2.0f, variant == 1 ? 4.0f : 8.0f, aspect, color);
			CG_OBPScopeRect(variant == 1 ? 318.0f : 316.0f, 239.0f + i * 18.0f,
				variant == 1 ? 4.0f : 8.0f, 2.0f, aspect, color);
		}
	}
	else if (variant == 2)
	{
		for (i = 1; i <= 5; i++)
			CG_OBPScopeRect(320.0f - i * 4.0f, 250.0f + i * 14.0f,
				i * 8.0f, 1.0f, aspect, color);
		CG_OBPScopeRect(300.0f, 220.0f, 40.0f, 1.0f, aspect, color);
		CG_OBPScopeRect(300.0f, 260.0f, 40.0f, 1.0f, aspect, color);
	}
	else if (variant == 3)
	{
		for (i = 0; i < 3; i++)
		{
			float offset = 42.0f + i * 22.0f;
			CG_OBPScopeRect(320.0f - offset, 230.0f, 1.5f, 20.0f, aspect, color);
			CG_OBPScopeRect(318.5f + offset, 230.0f, 1.5f, 20.0f, aspect, color);
		}
		CG_OBPScopeRect(319.0f, 239.0f, 2.0f, 2.0f, aspect, color);
	}
	else
	{
		for (i = 0; i < 3; i++)
		{
			CG_OBPScopeRect(267.0f, 315.0f + i * 12.0f, 26.0f, 1.0f, aspect, color);
			CG_OBPScopeRect(347.0f, 315.0f + i * 12.0f, 26.0f, 1.0f, aspect, color);
		}
		CG_OBPScopeRect(310.0f, 229.5f, 20.0f, 1.0f, aspect, color);
		CG_OBPScopeRect(310.0f, 249.5f, 20.0f, 1.0f, aspect, color);
		CG_OBPScopeRect(309.5f, 230.0f, 1.0f, 20.0f, aspect, color);
		CG_OBPScopeRect(329.5f, 230.0f, 1.0f, 20.0f, aspect, color);
	}
}

static void CG_OBPDrawScopeImagePatch(qhandle_t shader, float x, float y,
	float w, float h, float aspect)
{
	trap_R_DrawStretchPic(320.0f + (x - 320.0f) * aspect, y, w * aspect, h,
		x / 640.0f, y / 480.0f, (x + w) / 640.0f, (y + h) / 480.0f, shader);
}

static void CG_OBPDrawSniperScope(void)
{
	static const char *names[6] = { "DXR-6", "DLT-20A", "DC-15X", "E-5S", "CYCLER", "PSG" };
	static const vec4_t colors[6] = {
		{1.00f, 0.46f, 0.36f, 1.0f}, {0.51f, 0.91f, 0.56f, 1.0f},
		{0.45f, 0.84f, 1.00f, 1.0f}, {1.00f, 0.79f, 0.34f, 1.0f},
		{0.91f, 0.71f, 0.46f, 1.0f}, {0.67f, 0.76f, 1.00f, 1.0f}
	};
	const playerState_t *ps = &cg.predictedPlayerState;
	int variant = CG_OBPSniperScopeVariant(ps->eFlags2);
	qhandle_t shader = cgs.media.obpSniperScope[variant];
	float aspect = cgs.screenXScale > 0.0f ? cgs.screenYScale / cgs.screenXScale : 1.0f;
	float charge;

	/* Original OBP full-screen outer visor, with each rifle's own reticle. */
	trap_R_SetColor(NULL);
	CG_DrawPic(0, 0, 640, 480, cgs.media.disruptorMask);

	/* 2-D traps use 640x480 virtual coordinates. Correct horizontal scale so
	 * the reticle stays circular and centered on widescreen displays. */
	if (shader)
	{
		trap_R_SetColor(colorTable[CT_WHITE]);
		/* R212: display the complete selected reticle, with transparent
		 * edges, not three clipped strips that hide a rifle's distinctive UI. */
		CG_OBPDrawScopeImagePatch(shader, 0.0f, 0.0f, 640.0f, 480.0f, aspect);
		trap_R_SetColor(NULL);
	}
	else
	{
		CG_OBPDrawScopeFallback(variant, aspect, colors[variant]);
	}

	if (!shader) CG_OBPDrawBoundedText(220.0f, 44.0f, 200.0f, OBP_HUD_TEXT_HEIGHT,
		names[variant], CG_HudTextScale(), FONT_SMALL, colors[variant], qtrue);

	/* The display follows the actual trigger state. A direct-fire scoped
	 * weapon never shows a fictitious charge bar. */
	if (ps->weaponstate == WEAPON_CHARGING_ALT)
	{
		charge = (cg.time - ps->weaponChargeTime) / 1500.0f;
		if (charge < 0.0f) charge = 0.0f;
		if (charge > 1.0f) charge = 1.0f;
		CG_FillRect(254.0f, 444.0f, 132.0f, 4.0f, colorTable[CT_BLACK]);
		CG_FillRect(255.0f, 445.0f, 130.0f * charge, 2.0f, colors[variant]);
	}
	trap_R_SetColor(NULL);
}

/*
================
CG_DrawZoomMask

================
*/
static void CG_DrawZoomMask( void )
{
	vec4_t		color1;
	float		level;
	static qboolean	flip = qtrue;

//	int ammo = cg_entities[0].gent->client->ps.ammo[weaponData[cent->currentState.weapon].ammoIndex];
	float cx, cy;
//	int val[5];
	float max, fi;

	/* Shared original visor surrounds each dedicated rifle reticle. */
	if (cg.predictedPlayerState.zoomMode == 1 && cg.predictedPlayerState.weapon == WP_DISRUPTOR)
	{
		CG_OBPDrawSniperScope();
		return;
	}

	// Check for Binocular specific zooming since we'll want to render different bits in each case
	if ( cg.predictedPlayerState.zoomMode == 2 || cg.predictedPlayerState.zoomMode == 3 )
	{
		int val, i;
		float off;

		// zoom level
		level = (float)(80.0f - cg.predictedPlayerState.zoomFov) / 80.0f;

		// ...so we'll clamp it
		if ( level < 0.0f )
		{
			level = 0.0f;
		}
		else if ( level > 1.0f )
		{
			level = 1.0f;
		}

		// Using a magic number to convert the zoom level to scale amount
		level *= 162.0f;

		// draw blue tinted distortion mask, trying to make it as small as is necessary to fill in the viewable area
		trap_R_SetColor( colorTable[CT_WHITE] );
		CG_DrawPic( 34, 48, 570, 362, cgs.media.binocularStatic );
		CG_DrawBinocularLensModeTint();
	
        /* Compass values float inside the existing lens strip; no extra
         * dark HUD panel is added behind them. */

		// Numbers should be kind of greenish
		color1[0] = 0.2f;
		color1[1] = 0.4f;
		color1[2] = 0.2f;
		color1[3] = 0.3f;
		trap_R_SetColor( color1 );

		// Draw scrolling numbers, use intervals 10 units apart--sorry, this section of code is just kind of hacked
		//	up with a bunch of magic numbers.....
		val = ((int)((cg.refdef.viewangles[YAW] + 180) / 10)) * 10;
		off = (cg.refdef.viewangles[YAW] + 180) - val;

		for ( i = -10; i < 30; i += 10 )
		{
			val -= 10;

			if ( val < 0 )
			{
				val += 360;
			}

			// we only want to draw the very far left one some of the time, if it's too far to the left it will
			//	poke outside the mask.
			if (( off > 3.0f && i == -10 ) || i > -10 )
			{
				// draw the value, but add 200 just to bump the range up...arbitrary, so change it if you like
                float numberX = 155 + i * 10 + off * 10;
                float tickX = 245 + (i - 1) * 10 + off * 10;
                if (!cg.scoreBoardShowing && numberX >= 212.0f && numberX + 50.0f <= 412.0f)
                    CG_OBPDrawBoundedText(numberX, 374.0f, 50.0f, OBP_HUD_TEXT_HEIGHT,
                        va("%i", val + 200), CG_HudTextScale(), FONT_SMALL, color1, qtrue);
                if (!cg.scoreBoardShowing && tickX >= 212.0f && tickX + 6.0f <= 412.0f)
                    CG_DrawPic(tickX, 376, 6, 6, cgs.media.whiteShader);
			}
		}

		CG_DrawPic( 212, 367, 200, 28, cgs.media.binocularOverlay );

		color1[0] = sin( cg.time * 0.01f ) * 0.5f + 0.5f;
		color1[0] = color1[0] * color1[0];
		color1[1] = color1[0];
		color1[2] = color1[0];
		color1[3] = 1.0f;

		trap_R_SetColor( color1 );

		CG_DrawPic( 82, 94, 16, 16, cgs.media.binocularCircle );

		// Flickery color
		color1[0] = 0.7f + crandom() * 0.1f;
		color1[1] = 0.8f + crandom() * 0.1f;
		color1[2] = 0.7f + crandom() * 0.1f;
		color1[3] = 1.0f;
		trap_R_SetColor( color1 );
	
		CG_DrawPic( 0, 0, 640, 480, cgs.media.binocularMask );

		CG_DrawPic( 4, 282 - level, 16, 16, cgs.media.binocularArrow );

		// The top triangle bit randomly flips 
		if ( flip )
		{
			CG_DrawPic( 330, 60, -26, -30, cgs.media.binocularTri );
		}
		else
		{
			CG_DrawPic( 307, 40, 26, 30, cgs.media.binocularTri );
		}

		if ( random() > 0.98f && ( cg.time & 1024 ))
		{
			flip = !flip;
		}

		CG_DrawBinocularModeHUD();
	}
	else if ( cg.predictedPlayerState.zoomMode == 1 && cg.predictedPlayerState.weapon != WP_BOWCASTER)
	{
		// disruptor zoom mode
		level = (float)(50.0f - zoomFov) / 50.0f;//(float)(80.0f - zoomFov) / 80.0f;

		// ...so we'll clamp it
		if ( level < 0.0f )
		{
			level = 0.0f;
		}
		else if ( level > 1.0f )
		{
			level = 1.0f;
		}

		// Using a magic number to convert the zoom level to a rotation amount that correlates more or less with the zoom artwork. 
		level *= 103.0f;

		// Draw target mask
		trap_R_SetColor( colorTable[CT_WHITE] );
		CG_DrawPic( 0, 0, 640, 480, cgs.media.disruptorMask );

		// apparently 99.0f is the full zoom level
		if ( level >= 99)
		{
			// Fully zoomed, so make the rotating insert pulse
			color1[0] = 1.0f; 
			color1[1] = 1.0f;
			color1[2] = 1.0f;
			color1[3] = 0.7f + sin( cg.time * 0.01f ) * 0.3f;

			trap_R_SetColor( color1 );
		}

		// Draw rotating insert
		CG_DrawRotatePic2( 320, 240, 640, 480, -level, cgs.media.disruptorInsert );

		// Increase the light levels under the center of the target
//		CG_DrawPic( 198, 118, 246, 246, cgs.media.disruptorLight );

		// weirdness.....converting ammo to a base five number scale just to be geeky.
/*		val[0] = ammo % 5;
		val[1] = (ammo / 5) % 5;
		val[2] = (ammo / 25) % 5;
		val[3] = (ammo / 125) % 5;
		val[4] = (ammo / 625) % 5;
		
		color1[0] = 0.2f;
		color1[1] = 0.55f + crandom() * 0.1f;
		color1[2] = 0.5f + crandom() * 0.1f;
		color1[3] = 1.0f;
		trap_R_SetColor( color1 );

		for ( int t = 0; t < 5; t++ )
		{
			cx = 320 + sin( (t*10+45)/57.296f ) * 192;
			cy = 240 + cos( (t*10+45)/57.296f ) * 192;

			CG_DrawRotatePic2( cx, cy, 24, 38, 45 - t * 10, trap_R_RegisterShader( va("gfx/2d/char%d",val[4-t] )));
		}
*/
		//max = ( cg_entities[0].gent->health / 100.0f );

		
		//if ( (cg.snap->ps.eFlags & EF_DOUBLE_AMMO) )
		//{
		//	max = cg.snap->ps.ammo[weaponData[WP_DISRUPTOR].ammoIndex] / ((float)ammoData[weaponData[WP_DISRUPTOR].ammoIndex].max*2.0f);
		//}
		//else
		{
			max = cg.snap->ps.ammo[weaponData[WP_DISRUPTOR].ammoIndex] / (float)ammoData[weaponData[WP_DISRUPTOR].ammoIndex].max;
		}
		if ( max > 1.0f )
		{
			max = 1.0f;
		}

		color1[0] = (1.0f - max) * 2.0f; 
		color1[1] = max * 1.5f;
		color1[2] = 0.0f;
		color1[3] = 1.0f;

		// If we are low on health, make us flash
		if ( max < 0.15f && ( cg.time & 512 ))
		{
			VectorClear( color1 );
		}

		if ( color1[0] > 1.0f )
		{
			color1[0] = 1.0f;
		}

		if ( color1[1] > 1.0f )
		{
			color1[1] = 1.0f;
		}

		trap_R_SetColor( color1 );

		max *= 58.0f;

		for (fi = 18.5f; fi <= 18.5f + max; fi+= 3 ) // going from 15 to 45 degrees, with 5 degree increments
		{
			cx = 320 + sin( (fi+90.0f)/57.296f ) * 190;
			cy = 240 + cos( (fi+90.0f)/57.296f ) * 190;

			CG_DrawRotatePic2( cx, cy, 12, 24, 90 - fi, cgs.media.disruptorInsertTick );
		}

		if ( cg.predictedPlayerState.weaponstate == WEAPON_CHARGING_ALT )
		{
			trap_R_SetColor( colorTable[CT_WHITE] );

			// draw the charge level
			max = ( cg.time - cg.predictedPlayerState.weaponChargeTime ) / ( 50.0f * 30.0f ); // bad hardcodedness 50 is disruptor charge unit and 30 is max charge units allowed.

			if ( max > 1.0f )
			{
				max = 1.0f;
			}

			trap_R_DrawStretchPic(257, 435, 134*max, 34, 0, 0, max, 1, cgs.media.disruptorChargeShader);
		}
//		trap_R_SetColor( colorTable[CT_WHITE] );
//		CG_DrawPic( 0, 0, 640, 480, cgs.media.disruptorMask );

	}
}


/*
================
CG_Draw3DModel

================
*/
void CG_Draw3DModel( float x, float y, float w, float h, qhandle_t model, void *ghoul2, int g2radius, qhandle_t skin, vec3_t origin, vec3_t angles ) {
	refdef_t		refdef;
	refEntity_t		ent;

	if ( !cg_draw3dIcons.integer || !cg_drawIcons.integer ) {
		return;
	}

	memset( &refdef, 0, sizeof( refdef ) );

	memset( &ent, 0, sizeof( ent ) );
	AnglesToAxis( angles, ent.axis );
	VectorCopy( origin, ent.origin );
	ent.hModel = model;
	ent.ghoul2 = ghoul2;
	ent.radius = g2radius;
	ent.customSkin = skin;
	ent.renderfx = RF_NOSHADOW;		// no stencil shadows

	refdef.rdflags = RDF_NOWORLDMODEL;

	AxisClear( refdef.viewaxis );

	refdef.fov_x = 30;
	refdef.fov_y = 30;

	refdef.x = x;
	refdef.y = y;
	refdef.width = w;
	refdef.height = h;

	refdef.time = cg.time;

	trap_R_ClearScene();
	trap_R_AddRefEntityToScene( &ent );
	trap_R_RenderScene( &refdef );
}

/*
================
CG_DrawHead

Used for both the status bar and the scoreboard
================
*/
void CG_DrawHead( float x, float y, float w, float h, int clientNum, vec3_t headAngles ) 
{
	clientInfo_t	*ci;
	if (clientNum >= MAX_CLIENTS)
	{ //npc?
		return;
	}

	
	
		
	ci = &cgs.clientinfo[ clientNum ];

	CG_DrawPic( x, y, w, h, ci->modelIcon );
	

	// if they are deferred, draw a cross out
	if ( ci->deferred ) 
	{
		CG_DrawPic( x, y, w, h, cgs.media.deferShader );
	}
}

/*
================
CG_DrawFlagModel

Used for both the status bar and the scoreboard
================
*/
void CG_DrawFlagModel( float x, float y, float w, float h, int team, qboolean force2D ) {
	qhandle_t		cm;
	float			len;
	vec3_t			origin, angles;
	vec3_t			mins, maxs;
	qhandle_t		handle;

	if ( !force2D && cg_draw3dIcons.integer ) {
		//Raz: need to adjust the coords only for 3d models
		//		2d icons use virtual screen coords
		x *= cgs.screenXScale;
		y *= cgs.screenYScale;
		w *= cgs.screenXScale;
		h *= cgs.screenYScale;
		VectorClear( angles );

		cm = cgs.media.redFlagModel;

		// offset the origin y and z to center the flag
		trap_R_ModelBounds( cm, mins, maxs );

		origin[2] = -0.5 * ( mins[2] + maxs[2] );
		origin[1] = 0.5 * ( mins[1] + maxs[1] );

		// calculate distance so the flag nearly fills the box
		// assume heads are taller than wide
		len = 0.5 * ( maxs[2] - mins[2] );		
		origin[0] = len / 0.268;	// len / tan( fov/2 )

		angles[YAW] = 60 * sin( cg.time / 2000.0 );;

		if( team == TEAM_RED ) {
			handle = cgs.media.redFlagModel;
		} else if( team == TEAM_BLUE ) {
			handle = cgs.media.blueFlagModel;
		} else if( team == TEAM_FREE ) {
			handle = 0;//cgs.media.neutralFlagModel;
		} else {
			return;
		}
		CG_Draw3DModel( x, y, w, h, handle, NULL, 0, 0, origin, angles );
	} else if ( cg_drawIcons.integer ) {
		gitem_t *item;

		if( team == TEAM_RED ) {
			item = BG_FindItemForPowerup( PW_REDFLAG );
		} else if( team == TEAM_BLUE ) {
			item = BG_FindItemForPowerup( PW_BLUEFLAG );
		} else if( team == TEAM_FREE ) {
			item = BG_FindItemForPowerup( PW_NEUTRALFLAG );
		} else {
			return;
		}
		if (item) {
		  CG_DrawPic( x, y, w, h, cg_items[ ITEM_INDEX(item) ].icon );
		}
	}
}

/*
================
DrawAmmo
================
*/
void DrawAmmo()
{
	int x, y;

	x = SCREEN_WIDTH-80;
	y = SCREEN_HEIGHT-80;

}



/*
================
CG_DrawHealth
================
*/
void CG_DrawHealth( menuDef_t *menuHUD )
{
	vec4_t			calcColor;
	playerState_t	*ps;
	int				healthAmt;
	//[NewHud]
	//int			i,currValue,inc;
	//[/NewHud]
	itemDef_t		*focusItem;
	//[NewHud]
	//float percent;
	//[/NewHud]

	// Can we find the menu?
	if (!menuHUD)
	{
		return;
	}

	ps = &cg.snap->ps;

	// What's the health?
	healthAmt = ps->stats[STAT_HEALTH];
	if (healthAmt > ps->stats[STAT_MAX_HEALTH])
	{
		healthAmt = ps->stats[STAT_MAX_HEALTH];
	}

	//[NewHud]
	focusItem = Menu_FindItemByName(menuHUD, "health_tic1");

	if (focusItem)	// This is bad
	{
		if (healthAmt <= 0)	// don't show tic
		{
		}
		else
		{
			calcColor[0] = calcColor[1] = calcColor[2] = calcColor[3] = 1;

			if (healthAmt < ps->stats[STAT_MAX_HEALTH])
			{
				calcColor[1] = calcColor[2] = (float) healthAmt / (float) ps->stats[STAT_MAX_HEALTH];
			}

			trap_R_SetColor( calcColor );

			CG_DrawPic( 
				focusItem->window.rect.x,
				focusItem->window.rect.y,
				focusItem->window.rect.w, 
				focusItem->window.rect.h, 
				focusItem->window.background
				);
		}
	}


	/* NAUM
	inc = (float) ps->stats[STAT_MAX_HEALTH] / MAX_HUD_TICS;
	currValue = healthAmt;

	// Print the health tics, fading out the one which is partial health
	for (i=(MAX_HUD_TICS-1);i>=0;i--)
	{
		focusItem = Menu_FindItemByName(menuHUD, healthTicName[i]);

		if (!focusItem)	// This is bad
		{
			continue;
		}

		memcpy(calcColor, hudTintColor, sizeof(vec4_t));

		if (currValue <= 0)	// don't show tic
		{
			break;
		}
		else if (currValue < inc)	// partial tic (alpha it out)
		{
			percent = (float) currValue / inc;
			calcColor[3] *= percent;		// Fade it out
		}

		trap_R_SetColor( calcColor);

		CG_DrawPic( 
			focusItem->window.rect.x,
			focusItem->window.rect.y,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			focusItem->window.background
			);

		currValue -= inc;
	}
	*/
	//[/NewHud]

	// Print the mueric amount
	focusItem = Menu_FindItemByName(menuHUD, "healthamount");
	if (focusItem)
	{
		// Print health amount
		trap_R_SetColor( focusItem->window.foreColor );	

		CG_DrawNumField (
			focusItem->window.rect.x, 
			focusItem->window.rect.y, 
			3, 
			ps->stats[STAT_HEALTH], 
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			NUM_FONT_SMALL,
			qfalse);
	}

}

/*
================
CG_DrawArmor
================
*/
void CG_DrawArmor( menuDef_t *menuHUD )
{
	vec4_t			calcColor;
	playerState_t	*ps;
	int				armor, maxArmor;
	itemDef_t		*focusItem;
	float			percent,quarterArmor;
	int				i,currValue,inc;

	//ps = &cg.snap->ps;
	ps = &cg.predictedPlayerState;

	// Can we find the menu?
	if (!menuHUD)
	{
		return;
	}

	//[NewHud]
	//draw shield tic frame
	focusItem = Menu_FindItemByName(menuHUD, "armorshell");

	if (focusItem)
	{
		trap_R_SetColor(hudTintColor);

		CG_DrawPic( 
			focusItem->window.rect.x,
			focusItem->window.rect.y,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			focusItem->window.background
			);
	}
	//[/NewHud]

	armor = ps->stats[STAT_ARMOR];
	maxArmor = ps->stats[STAT_MAX_ARMOR];

	if (armor> maxArmor)
	{
		armor = maxArmor;
	}

	currValue = armor;
	//[NewHud]
	inc = (float) maxArmor / MAX_OBPHUD_TICS;
	//inc = (float) maxArmor / MAX_HUD_TICS;
	//[/NewHud]

	memcpy(calcColor, hudTintColor, sizeof(vec4_t));
	//[NewHud]
	for (i=(MAX_OBPHUD_TICS-1);i>=0;i--)
	//for (i=(MAX_HUD_TICS-1);i>=0;i--)
	//[/NewHud]
	{
		focusItem = Menu_FindItemByName(menuHUD, armorTicName[i]);

		if (!focusItem)	// This is bad
		{
			continue;
		}

		memcpy(calcColor, hudTintColor, sizeof(vec4_t));

		if (currValue <= 0)	// don't show tic
		{
			break;
		}
		else if (currValue < inc)	// partial tic (alpha it out)
		{
			percent = (float) currValue / inc;
			calcColor[3] *= percent;
		}

		trap_R_SetColor( calcColor);

		//[NewHud]
		if ((i==(MAX_OBPHUD_TICS-1)) && (currValue < inc))
		//if ((i==(MAX_HUD_TICS-1)) && (currValue < inc))
		//[/NewHud]
		{
			if (cg.HUDArmorFlag)
			{
				CG_DrawPic( 
					focusItem->window.rect.x,
					focusItem->window.rect.y,
					focusItem->window.rect.w, 
					focusItem->window.rect.h, 
					focusItem->window.background
					);
			}
		}
		else 
		{
				CG_DrawPic( 
					focusItem->window.rect.x,
					focusItem->window.rect.y,
					focusItem->window.rect.w, 
					focusItem->window.rect.h, 
					focusItem->window.background
					);
		}

		currValue -= inc;
	}

	focusItem = Menu_FindItemByName(menuHUD, "armoramount");

	if (focusItem)
	{
		// Print armor amount
		trap_R_SetColor( focusItem->window.foreColor );	

		CG_DrawNumField (
			focusItem->window.rect.x, 
			focusItem->window.rect.y, 
			3, 
			armor, 
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			NUM_FONT_SMALL,
			qfalse);
	}

	// If armor is low, flash a graphic to warn the player
	if (armor)	// Is there armor? Draw the HUD Armor TIC
	{
		quarterArmor = (float) (ps->stats[STAT_MAX_ARMOR] / 4.0f);

		// Make tic flash if armor is at 25% of full armor
		if (ps->stats[STAT_ARMOR] < quarterArmor)		// Do whatever the flash timer says
		{
			if (cg.HUDTickFlashTime < cg.time)			// Flip at the same time
			{
				cg.HUDTickFlashTime = cg.time + 400;
				if (cg.HUDArmorFlag)
				{
					cg.HUDArmorFlag = qfalse;
				}
				else
				{
					cg.HUDArmorFlag = qtrue;
				}
			}
		}
		else
		{
			cg.HUDArmorFlag=qtrue;
		}
	}
	else						// No armor? Don't show it.
	{
		cg.HUDArmorFlag=qfalse;
	}

}

/*
================
CG_DrawSaberStyle

If the weapon is a light saber (which needs no ammo) then draw a graphic showing
the saber style (fast, medium, strong)
================
*/
static void CG_DrawSaberStyle( centity_t *cent, menuDef_t *menuHUD)
{
	itemDef_t		*focusItem;

	if (!cent->currentState.weapon ) // We don't have a weapon right now
	{
		return;
	}

	if ( cent->currentState.weapon != WP_SABER )
	{
		return;
	}

	// Can we find the menu?
	if (!menuHUD)
	{
		return;
	}


	// draw the current saber style in this window
	switch ( cg.predictedPlayerState.fd.saberDrawAnimLevel )
	{
	case 1://FORCE_LEVEL_1:
	//[SaberSys]
	//Created new icon for desann's saber style.
	//case 5://FORCE_LEVEL_5://Tavion
	//[/SaberSys]

		focusItem = Menu_FindItemByName(menuHUD, "saberstyle_fast");

		if (focusItem)
		{
			trap_R_SetColor( hudTintColor );

			CG_DrawPic( 
				focusItem->window.rect.x,
				focusItem->window.rect.y,
				focusItem->window.rect.w, 
				focusItem->window.rect.h, 
				focusItem->window.background
				);
		}

		break;
	case 2://FORCE_LEVEL_2:
		focusItem = Menu_FindItemByName(menuHUD, "saberstyle_medium");

		if (focusItem)
		{
			trap_R_SetColor( hudTintColor );

			CG_DrawPic( 
				focusItem->window.rect.x,
				focusItem->window.rect.y,
				focusItem->window.rect.w, 
				focusItem->window.rect.h, 
				focusItem->window.background
				);
		}
		break;
	case 6://SS_DUAL
		focusItem = Menu_FindItemByName(menuHUD, "saberstyle_dual");

		if (focusItem)
		{
			trap_R_SetColor( hudTintColor );

			CG_DrawPic( 
				focusItem->window.rect.x,
				focusItem->window.rect.y,
				focusItem->window.rect.w, 
				focusItem->window.rect.h, 
				focusItem->window.background
				);
		}
		break;
	case 7://SS_STAFF
		focusItem = Menu_FindItemByName(menuHUD, "saberstyle_staff");

		if (focusItem)
		{
			trap_R_SetColor( hudTintColor );

			CG_DrawPic( 
				focusItem->window.rect.x,
				focusItem->window.rect.y,
				focusItem->window.rect.w, 
				focusItem->window.rect.h, 
				focusItem->window.background
				);
		}
		break;
	case 3://FORCE_LEVEL_3:
	//[SaberSys]
	//Created new icon for desann's saber style.
	//case 4://FORCE_LEVEL_4://Desann
	//[/SaberSys]
		focusItem = Menu_FindItemByName(menuHUD, "saberstyle_slow");

		if (focusItem)
		{
			trap_R_SetColor( hudTintColor );

			CG_DrawPic( 
				focusItem->window.rect.x,
				focusItem->window.rect.y,
				focusItem->window.rect.w, 
				focusItem->window.rect.h, 
				focusItem->window.background
				);
		}
		break;
	//[SaberSys]
	//Created new icon for desann's saber style.
	case 4://FORCE_LEVEL_4://Desann
		focusItem = Menu_FindItemByName(menuHUD, "saberstyle_desann");

		if (focusItem)
		{
			trap_R_SetColor( hudTintColor );

			CG_DrawPic( 
				focusItem->window.rect.x,
				focusItem->window.rect.y,
				focusItem->window.rect.w, 
				focusItem->window.rect.h, 
				focusItem->window.background
				);
		}
		break;

	//Created new icon for desann's saber style.
	case 5://FORCE_LEVEL_5://Tavion
		focusItem = Menu_FindItemByName(menuHUD, "saberstyle_tavion");

		if (focusItem)
		{
			trap_R_SetColor( hudTintColor );

			CG_DrawPic( 
				focusItem->window.rect.x,
				focusItem->window.rect.y,
				focusItem->window.rect.w, 
				focusItem->window.rect.h, 
				focusItem->window.background
				);
		}
		break;
	//[/SaberSys]
	}

}


//[SaberSys]
static void CG_DrawBalance( centity_t *cent, menuDef_t *menuHUD)
{//render the balance/mishap meter.
	return;

	/*
	itemDef_t		*focusItem;
	int				i;

	// Can we find the menu?
	if (!menuHUD)
	{
		return;
	}

	for (i = cg.snap->ps.saberAttackChainCount-1; i >= 0; i--)
	{
		focusItem = Menu_FindItemByName(menuHUD, mishapTicName[i]);

		if (focusItem)
		{
			CG_DrawPic( 
					focusItem->window.rect.x,
					focusItem->window.rect.y,
					focusItem->window.rect.w, 
					focusItem->window.rect.h, 
					focusItem->window.background
					);
		}


	}*/


	/* bar based system, not used in new hud
	//draw gauge
	focusItem = Menu_FindItemByName(menuHUD, "balance_guage");

	if (focusItem)
	{
		trap_R_SetColor( hudTintColor );

		CG_DrawPic( 
			focusItem->window.rect.x,
			focusItem->window.rect.y,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			focusItem->window.background
			);
	}

	//draw current balance level.
	focusItem = Menu_FindItemByName(menuHUD, "balance_bar");

	if (focusItem)
	{
		trap_R_SetColor( hudTintColor );

		CG_DrawPic( 
			focusItem->window.rect.x,
			focusItem->window.rect.y - cent->playerState->saberAttackChainCount * 5,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			focusItem->window.background
			);
	}
	*/
}
//[/SaberSys]


/*
================
CG_DrawAmmo
================
*/
static void CG_DrawAmmo( centity_t	*cent,menuDef_t *menuHUD)
{
	playerState_t	*ps;
	int				i;
	vec4_t			calcColor;
	float			value,inc = 0.0f,percent;
	itemDef_t		*focusItem;

	ps = &cg.snap->ps;

	// Can we find the menu?
	if (!menuHUD)
	{
		return;
	}

	if (!cent->currentState.weapon ) // We don't have a weapon right now
	{
		return;
	}

	value = ps->ammo[weaponData[cent->currentState.weapon].ammoIndex];
	if (value < 0)	// No ammo
	{
		return;
	}

	focusItem = Menu_FindItemByName(menuHUD, "ammoamount");
	trap_R_SetColor( hudTintColor );

	if (weaponData[cent->currentState.weapon].energyPerShot == 0 &&
		weaponData[cent->currentState.weapon].altEnergyPerShot == 0)
	{ //just draw "infinite"
		//[NewHud]
		inc = 8 / MAX_OBPHUD_TICS;
		//inc = 8 / MAX_HUD_TICS;
		//[/NewHud]
		value = 8;

		focusItem = Menu_FindItemByName(menuHUD, "ammoinfinite");
		trap_R_SetColor( hudTintColor );
		if (focusItem)
		{
			UI_DrawProportionalString(focusItem->window.rect.x, focusItem->window.rect.y, "--", NUM_FONT_SMALL, focusItem->window.foreColor);
		}
	}
	else
	{
		focusItem = Menu_FindItemByName(menuHUD, "ammoamount");
		trap_R_SetColor( hudTintColor );
		if (focusItem)
		{

			//if ( (cent->currentState.eFlags & EF_DOUBLE_AMMO) )
			//{
			//	//[NewHud]
			//	inc = (float) (ammoData[weaponData[cent->currentState.weapon].ammoIndex].max*2.0f) / MAX_OBPHUD_TICS;
			//	//inc = (float) (ammoData[weaponData[cent->currentState.weapon].ammoIndex].max*2.0f) / MAX_HUD_TICS;
			//	//[NewHud]
			//}
			//else
			{
				//[NewHud]
				inc = (float) ammoData[weaponData[cent->currentState.weapon].ammoIndex].max / MAX_OBPHUD_TICS;
				//inc = (float) ammoData[weaponData[cent->currentState.weapon].ammoIndex].max / MAX_HUD_TICS;
				//[/NewHud]
			}
			value =ps->ammo[weaponData[cent->currentState.weapon].ammoIndex];

			CG_DrawStringExt(
				focusItem->window.rect.x, 
				focusItem->window.rect.y,
				va("%i/%i",(int)value,cg.snap->ps.stats[STAT_AMMOPOOL]),
				0,
				qfalse,
				qfalse,
				focusItem->window.rect.w, 
				focusItem->window.rect.h,
				8);
		}
	}

	// Draw tics
	//[NewHud]
	for (i=MAX_OBPHUD_TICS-1;i>=0;i--)
	//for (i=MAX_HUD_TICS-1;i>=0;i--)
	//[/NewHud]
	{
		focusItem = Menu_FindItemByName(menuHUD, ammoTicName[i]);

		if (!focusItem)
		{
			continue;
		}

		memcpy(calcColor, hudTintColor, sizeof(vec4_t));

		if ( value <= 0 )	// done
		{
			break;
		}
		else if (value < inc)	// partial tic
		{
			percent = value / inc;
			calcColor[3] = percent;
		}

		trap_R_SetColor( calcColor);

		CG_DrawPic( 
			focusItem->window.rect.x,
			focusItem->window.rect.y,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			focusItem->window.background
			);

		value -= inc;
	}

}


//[DodgeSys]
/*
================
CG_DrawForcePower
================
*/
//[NewHud]
#define DPBAR_H			65.0f
#define DPBAR_W			13.0f
#define DPBAR_X			538.0f
#define DPBAR_Y			367.0f
//[/NewHud]
void CG_DrawDodge( menuDef_t *menuHUD )
{
	//[NewHud]
	vec4_t			aColor;
	itemDef_t		*focusItem;
	float			percent = ((float)cg.snap->ps.stats[STAT_DODGE]/250.0)*DPBAR_H;

	//color of the bar
	aColor[0] = 0.0f;
	aColor[1] = .613f;
	aColor[2] = .097f;
	aColor[3] = 0.8f;

	// Make the hud flash by setting forceHUDTotalFlashTime above cg.time
	if (cg.snap->ps.stats[STAT_MAX_DODGE] > DODGE_CRITICALLEVEL  //our maximum level is lower than the standard critical level.
		&& cg.snap->ps.stats[STAT_DODGE] < DODGE_CRITICALLEVEL)
	{
		//color of the bar
		aColor[0] = 1.0f;
		aColor[1] = 0.0f;
		aColor[2] = 0.0f;
		aColor[3] = 0.8f;
		if (cg.dodgeHUDNextFlashTime < cg.time)	
		{
			cg.dodgeHUDNextFlashTime = cg.time + 400;
			trap_S_StartSound (NULL, 0, CHAN_LOCAL, cgs.media.noforceSound );

		}
	}
	else	// turn HUD back on if it had just finished flashing time.
	{
		cg.dodgeHUDNextFlashTime = 0;
	}

	if (percent > DPBAR_H)
	{//clamp to MAX_DODGE
		percent = DPBAR_H;
	}

	if (percent < 0.1f)
	{
		percent = 0.1f;
	}

	if(cg.snap->ps.fd.forcePowerLevel[FP_SEE] < FORCE_LEVEL_1)
	{
		if(cg.snap->ps.stats[STAT_WEAPONS] & (1 << WP_SABER))
		{
			
		}
		else
		{
		percent = 0.0f;			
		}

	}		
	
	//now draw the part to show how much health there is in the color specified
	CG_FillRect(DPBAR_X, DPBAR_Y+(DPBAR_H-percent), DPBAR_W, DPBAR_H-(DPBAR_H-percent), aColor);

	/* old tic-based method
	int				i;
	vec4_t			calcColor;
	float			value,inc,percent;
	itemDef_t		*focusItem;
	qboolean		flash=qfalse;

	// Can we find the menu?
	if (!menuHUD)
	{
		return;
	}

	// Make the hud flash by setting forceHUDTotalFlashTime above cg.time
	if (cg.snap->ps.stats[STAT_DODGE] < DODGE_CRITICALLEVEL)
	{
		flash = qtrue;
		if (cg.dodgeHUDNextFlashTime < cg.time)	
		{
			cg.dodgeHUDNextFlashTime = cg.time + 400;
			trap_S_StartSound (NULL, 0, CHAN_LOCAL, cgs.media.noforceSound );

			if (cg.dodgeHUDActive)
			{
				cg.dodgeHUDActive = qfalse;
			}
			else
			{
				cg.dodgeHUDActive = qtrue;
			}

		}
	}
	else	// turn HUD back on if it had just finished flashing time.
	{
		cg.dodgeHUDNextFlashTime = 0;
		cg.dodgeHUDActive = qtrue;
	}

	if (!cg.dodgeHUDActive)
	{
		return;
	}

	//[NewHud]
	inc = (float)  DODGE_MAX / MAX_OBPHUD_TICS;
	//inc = (float)  DODGE_MAX / MAX_HUD_TICS;
	//[/NewHud]
	value = cg.snap->ps.stats[STAT_DODGE];

	//[NewHud]
	for (i=MAX_OBPHUD_TICS-1;i>=0;i--)
	//for (i=MAX_HUD_TICS-1;i>=0;i--)
	//[/NewHud]
	{
		focusItem = Menu_FindItemByName(menuHUD, dodgeTicName[i]);

		if (!focusItem)
		{
			continue;
		}

//		memcpy(calcColor, hudTintColor, sizeof(vec4_t));

		if ( value <= 0 )	// done
		{
			break;
		}
		else if (value < inc)	// partial tic
		{
			if (flash)
			{
				memcpy(calcColor,  colorTable[CT_RED], sizeof(vec4_t));
			}
			else 
			{
				memcpy(calcColor,  colorTable[CT_WHITE], sizeof(vec4_t));
			}

			percent = value / inc;
			calcColor[3] = percent;
		}
		else
		{
			if (flash)
			{
				memcpy(calcColor,  colorTable[CT_RED], sizeof(vec4_t));
			}
			else 
			{
				memcpy(calcColor,  colorTable[CT_WHITE], sizeof(vec4_t));
			}
		}

		trap_R_SetColor( calcColor);

		CG_DrawPic( 
			focusItem->window.rect.x,
			focusItem->window.rect.y,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			focusItem->window.background
			);

		value -= inc;
	}
	*/
	//[/NewHud]

	focusItem = Menu_FindItemByName(menuHUD, "dodgeamount");

	if (focusItem)
	{
	
		

	if(cg.snap->ps.fd.forcePowerLevel[FP_SEE] >= FORCE_LEVEL_1)
		{
			

		if ( cg.snap->ps.stats[STAT_DODGE] > 0)
			{
			trap_R_SetColor( focusItem->window.foreColor );	
			CG_DrawNumField (
			focusItem->window.rect.x, 
			focusItem->window.rect.y, 
			3, 
			cg.snap->ps.stats[STAT_DODGE],
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			NUM_FONT_SMALL,
			qfalse);
			}
	
		}
	else
		{
		if(cg.snap->ps.stats[STAT_WEAPONS] & (1 << WP_SABER))
		{
		if ( cg.snap->ps.stats[STAT_DODGE] > 0)
			{
			trap_R_SetColor( focusItem->window.foreColor );	
			CG_DrawNumField (
			focusItem->window.rect.x, 
			focusItem->window.rect.y, 
			3, 
			cg.snap->ps.stats[STAT_DODGE],
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			NUM_FONT_SMALL,
			qfalse);
			}			
		}
		else
		{
		if ( cg.snap->ps.stats[STAT_DODGE] > 0)
			{
			trap_R_SetColor( focusItem->window.foreColor );	
			CG_DrawNumField (
			focusItem->window.rect.x, 
			focusItem->window.rect.y, 
			3, 
			cg.snap->ps.stats[STAT_DODGE]*0,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			NUM_FONT_SMALL,
			qfalse);
			}		
		}

	
		}
	
	
	}
		
}
//[/DodgeSys]


/*
================
CG_DrawForcePower
================
*/
//[NewHud]
#define FPBAR_H			65.0f
#define FPBAR_W			13.0f
#define FPBAR_X			565.0f
#define FPBAR_Y			367.0f
//[/NewHud]
void CG_DrawForcePower( menuDef_t *menuHUD )
{
	//[NewHud]
	vec4_t			aColor;
	itemDef_t		*focusItem;
	float			percent = ((float)cg.snap->ps.fd.forcePower / 250.0f) * FPBAR_H;	



	

	//color of the bar
	aColor[0] = 0.503f;
	aColor[1] = 0.375f;
	aColor[2] = 0.996f;
	aColor[3] = 0.8f;

	if (cg.forceHUDTotalFlashTime > cg.time || (cg_entities[cg.snap->ps.clientNum].currentState.userInt3 &  ( 1 << FLAG_FATIGUED_HEAVY)))
	//if (cg.forceHUDTotalFlashTime > cg.time )
	//[/FatigueSys]
	{
		//color of the bar
		aColor[0] = 1.0f;
		aColor[1] = 0.0f;
		aColor[2] = 0.0f;
		aColor[3] = 0.8f;
		if (cg.forceHUDNextFlashTime < cg.time)	
		{
			cg.forceHUDNextFlashTime = cg.time + 400;
			trap_S_StartSound (NULL, 0, CHAN_LOCAL, cgs.media.noforceSound );
		}
	}
	else	// turn HUD back on if it had just finished flashing time.
	{
		cg.forceHUDNextFlashTime = 0;
	}


	if (percent > FPBAR_H)
	{
		return;
	}

	if (percent < 0.1f)
	{
		percent = 0.1f;
	}

	if(cg.snap->ps.fd.forcePowerLevel[FP_SEE] < FORCE_LEVEL_1)
	{
		if(cg.snap->ps.stats[STAT_WEAPONS] & (1 << WP_SABER))
		{
			
		}
		else
		{
		percent = 0.0f;			
		}
	}		
	//now draw the part to show how much health there is in the color specified
	CG_FillRect(FPBAR_X, FPBAR_Y+(FPBAR_H-percent), FPBAR_W, FPBAR_H-(FPBAR_H-percent), aColor);

	/* old tic-based method
	int				i;
	vec4_t			calcColor;
	float			value,inc,percent;
	itemDef_t		*focusItem;
	const int		maxForcePower = 100;
	qboolean	flash=qfalse;

	// Can we find the menu?
	if (!menuHUD)
	{
		return;
	}

	// Make the hud flash by setting forceHUDTotalFlashTime above cg.time
	//[FatigueSys]
	//make the hud flash when fatigued.
	if (cg.forceHUDTotalFlashTime > cg.time || (cg_entities[cg.snap->ps.clientNum].currentState.userInt3 &  ( 1 << FLAG_FATIGUED)))
	//if (cg.forceHUDTotalFlashTime > cg.time )
	//[/FatigueSys]
	{
		flash = qtrue;
		if (cg.forceHUDNextFlashTime < cg.time)	
		{
			cg.forceHUDNextFlashTime = cg.time + 400;
			trap_S_StartSound (NULL, 0, CHAN_LOCAL, cgs.media.noforceSound );

			if (cg.forceHUDActive)
			{
				cg.forceHUDActive = qfalse;
			}
			else
			{
				cg.forceHUDActive = qtrue;
			}

		}
	}
	else	// turn HUD back on if it had just finished flashing time.
	{
		cg.forceHUDNextFlashTime = 0;
		cg.forceHUDActive = qtrue;
	}

	if (!cg.forceHUDActive)
	{
		return;
	}

	//[NewHud]
	inc = (float)  maxForcePower / MAX_OBPHUD_TICS;
	//inc = (float)  maxForcePower / MAX_HUD_TICS;
	//[/NewHud]
	value = cg.snap->ps.fd.forcePower;

	//[NewHud]
	for (i=MAX_OBPHUD_TICS-1;i>=0;i--)
	//for (i=MAX_HUD_TICS-1;i>=0;i--)
	//[/NewHud]
	{
		focusItem = Menu_FindItemByName(menuHUD, forceTicName[i]);

		if (!focusItem)
		{
			continue;
		}

//		memcpy(calcColor, hudTintColor, sizeof(vec4_t));

		if ( value <= 0 )	// done
		{
			break;
		}
		else if (value < inc)	// partial tic
		{
			if (flash)
			{
				memcpy(calcColor,  colorTable[CT_RED], sizeof(vec4_t));
			}
			else 
			{
				memcpy(calcColor,  colorTable[CT_WHITE], sizeof(vec4_t));
			}

			percent = value / inc;
			calcColor[3] = percent;
		}
		else
		{
			if (flash)
			{
				memcpy(calcColor,  colorTable[CT_RED], sizeof(vec4_t));
			}
			else 
			{
				memcpy(calcColor,  colorTable[CT_WHITE], sizeof(vec4_t));
			}
		}

		trap_R_SetColor( calcColor);

		CG_DrawPic( 
			focusItem->window.rect.x,
			focusItem->window.rect.y,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			focusItem->window.background
			);

		value -= inc;
	}
	*/
	//[/NewHud]
	
	focusItem = Menu_FindItemByName(menuHUD, "forceamount");
	if (focusItem)
		{

	if(cg.snap->ps.fd.forcePowerLevel[FP_SEE] >= FORCE_LEVEL_1)
		{
		if ( cg.snap->ps.fd.forcePower > 0)
			{
			trap_R_SetColor( focusItem->window.foreColor );	
			CG_DrawNumField (
			focusItem->window.rect.x, 
			focusItem->window.rect.y, 
			3, 
			cg.snap->ps.fd.forcePower,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			NUM_FONT_SMALL,
			qfalse);
			}
	
		}
	else
		{
		if(cg.snap->ps.stats[STAT_WEAPONS] & (1 << WP_SABER))
		{
		if ( cg.snap->ps.fd.forcePower > 0)
			{
			trap_R_SetColor( focusItem->window.foreColor );	
			CG_DrawNumField (
			focusItem->window.rect.x, 
			focusItem->window.rect.y, 
			3, 
			cg.snap->ps.fd.forcePower,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			NUM_FONT_SMALL,
			qfalse);
			}			
		}
		else
		{
		if ( cg.snap->ps.fd.forcePower > 0)
			{
			trap_R_SetColor( focusItem->window.foreColor );	
			CG_DrawNumField (
			focusItem->window.rect.x, 
			focusItem->window.rect.y, 
			3, 
			cg.snap->ps.fd.forcePower*0,
			focusItem->window.rect.w, 
			focusItem->window.rect.h, 
			NUM_FONT_SMALL,
			qfalse);
			}		
		}			
	
		}
	
	
	}
	
}

/*
================
CG_DrawHUD
================
*/

/*
================
OBP Battlefront II-style HUD helpers - v5 Overheat

Stable code-drawn HUD layout:
 - lower-left: HEALTH + ARMOR
 - top-right:  ITEM + BATT + FUEL
 - lower-right: HEAT + DODGE + FORCE

Design goals:
 - clean DICE/Battlefront-inspired bracket panels
 - plain continuous fills, no inner bar lines
 - equal spacing between paired/triple vertical bars
 - keep center screen clear

Implementation note:
 The HEAT bar uses the existing STAT_HEAT player-state value.
 This presentation layer does not change weapon or resource mechanics.
================
*/

/* Radar artwork includes a transparent25-unit inset. The visible edge, not
 * the texture quad, is anchored to the shared score reservation. */
#define RADAR_RADIUS 100
#define RADAR_ART_INSET (RADAR_RADIUS / 4.0f)
#define RADAR_X (SCREEN_WIDTH - OBP_HUD_RIGHT_MARGIN - RADAR_RADIUS * 2 + RADAR_ART_INSET)
#define RADAR_VISIBLE_TOP OBP_HUD_MAP_TOP
#define RADAR_VISIBLE_BOTTOM (RADAR_VISIBLE_TOP + OBP_HUD_MAP_SIZE)
#define RADAR_Y (RADAR_VISIBLE_TOP - RADAR_ART_INSET)

/* Keep complete color codes and language characters when clipping HUD text.
 * Give the renderer a zero-padded lookahead so a truncated multibyte tail
 * cannot make its language reader inspect bytes past the caller's string. */
static int CG_OBPTextTokenLength(const char *text)
{
    char lookahead[8] = {0};
    int available = 0, length;
    while (available < sizeof(lookahead) - 1 && text[available]) {
        lookahead[available] = text[available]; ++available;
    }
    if (!available) return 0;
    length = Q_ColorStringLength(lookahead);
    if (!length)
        trap_AnyLanguage_ReadCharFromString(lookahead, &length, NULL);
    return length > 0 && length <= available ? length : 0;
}

static qboolean CG_OBPCopyText(char *out, int outSize, const char *text)
{
    int used = 0;
    if (outSize <= 0) return qfalse;
    while (*text) {
        int token = CG_OBPTextTokenLength(text);
        if (!token || used + token >= outSize) break;
        if (token == 1 && (*text == '\n' || *text == '\r' || *text == '\t')) out[used] = ' ';
        else memcpy(out + used, text, token);
        used += token; text += token;
    }
    out[used] = 0;
    return *text == 0;
}

/* CG_Text_Paint rounds each colored segment's advance separately. Match its
 * exact advances so a colored name ends on the same right edge as plain scores. */
int CG_OBPTextPaintWidth(const char *text, float scale, int font)
{
    char segment[CG_TEXT_COLOR_BUFFER_SIZE];
    int used = 0, width = 0;
    while (1) {
        int color = *text ? Q_ColorStringLength(text) : 0;
        if (!*text || color) {
            segment[used] = 0;
            width += CG_Text_Width(segment, scale, font);
            used = 0;
            if (!*text) break;
            text += color;
        } else {
            if (used < sizeof(segment) - 1) segment[used++] = *text;
            ++text;
        }
    }
    return width;
}

void CG_OBPFitText(char *out, int outSize, const char *text,
    float scale, int font, float width)
{
    int length = 0;
    qboolean complete = CG_OBPCopyText(out, outSize, text);
    if (complete && CG_OBPTextPaintWidth(out, scale, font) <= width) return;
    if (outSize < 4) { if (outSize > 0) out[0] = 0; return; }
    if (CG_OBPTextPaintWidth("...", scale, font) > width) { out[0] = 0; return; }
    out[0] = 0;
    while (*text)
    {
        int token = CG_OBPTextTokenLength(text);
        if (!token || length + token + 4 >= outSize) break;
        if (token == 1 && (*text == '\n' || *text == '\r' || *text == '\t')) out[length] = ' ';
        else memcpy(out + length, text, token);
        memcpy(out + length + token, "...", 4);
        if (CG_OBPTextPaintWidth(out, scale, font) > width) break;
        length += token;
        text += token;
    }
    memcpy(out + length, "...", 4);
}

static void CG_OBPDrawRightText(float right, float y, float width,
    const char *text, float scale, int font)
{
    char fitted[512];
    if (cg_obpHudMenuOpen) return;
    font = FONT_MEDIUM;
    CG_OBPFitText(fitted, sizeof(fitted), text, scale, font, width - OBP_HUD_TEXT_SHADOW);
    CG_Text_Paint(right - OBP_HUD_TEXT_SHADOW - CG_OBPTextPaintWidth(fitted, scale, font), y, scale, colorWhite,
        fitted, 0, 0, ITEM_TEXTSTYLE_SHADOWEDMORE | STYLE_TOP_ALIGN, font);
}

/* Use the visible capital top for scores and FPS. Renderer-side font
 * bearings and high-resolution variants determine the offset, not a guess. */
static void CG_OBPDrawTopAlignedRightText(float right, float y, float width,
    const char *text, float scale, int font)
{
    char fitted[512];
    if (cg_obpHudMenuOpen) return;
    font = FONT_MEDIUM;
    CG_OBPFitText(fitted, sizeof(fitted), text, scale, font, width - OBP_HUD_TEXT_SHADOW);
    CG_Text_Paint(right - OBP_HUD_TEXT_SHADOW - CG_OBPTextPaintWidth(fitted, scale, font), y, scale, colorWhite,
        fitted, 0, 0, ITEM_TEXTSTYLE_SHADOWEDMORE | STYLE_TOP_ALIGN, font);
}

/* Conditional text has a real rectangle, including its shadow. Use the same
 * measured colored advances and capital-top alignment as the fixed header. */
static float CG_OBPDrawBoundedText(float x, float y, float width, float maxHeight,
    const char *text, float scale, int font, const float *color, qboolean centered)
{
    char fitted[512];
    vec4_t paintColor;
    float height;
    if (cg_obpHudMenuOpen || !text || !*text || width <= 2.0f) return 0.0f;
    font = FONT_MEDIUM;
    height = CG_Text_Height(text, scale, font) + OBP_HUD_TEXT_SHADOW;
    /* Only genuinely constrained slots may use the common caption tier.
     * Never choose a different arbitrary scale for individual strings. */
    if (height > maxHeight && scale > OBP_HUD_CAPTION_SCALE) {
        scale = OBP_HUD_CAPTION_SCALE;
        height = CG_Text_Height(text, scale, font) + OBP_HUD_TEXT_SHADOW;
    }
    /* A replacement font may be taller than the shipped face. Preserve the
     * text in tightly bounded HUD slots rather than silently dropping it. */
    if (height > maxHeight && maxHeight > OBP_HUD_TEXT_SHADOW + 1.0f) {
        scale *= (maxHeight - OBP_HUD_TEXT_SHADOW - 0.5f) /
            (height - OBP_HUD_TEXT_SHADOW);
        height = CG_Text_Height(text, scale, font) + OBP_HUD_TEXT_SHADOW;
    }
    if (height > maxHeight) return 0.0f;
    CG_OBPFitText(fitted, sizeof(fitted), text, scale, font, width - OBP_HUD_TEXT_SHADOW);
    if (centered) x += (width - OBP_HUD_TEXT_SHADOW - CG_OBPTextPaintWidth(fitted, scale, font)) * 0.5f;
    Vector4Copy(color, paintColor);
    CG_Text_Paint(x, y, scale, paintColor, fitted, 0, 0,
        ITEM_TEXTSTYLE_SHADOWEDMORE | STYLE_TOP_ALIGN, font);
    return height;
}

/* Votes and match notices take rows before the optional teammate list. A
 * burst of notices can shorten that list, never push it into the chat strip. */
static float CG_OBPNoticeCursor = OBP_HUD_NOTICE_TOP;
static void CG_OBPDrawNotice(const char *text)
{
    if (cg.scoreBoardShowing || CG_OBPNoticeCursor + OBP_HUD_CAPTION_HEIGHT > OBP_HUD_NOTICE_BOTTOM) return;
    CG_OBPDrawBoundedText(OBP_HUD_NOTICE_LEFT, CG_OBPNoticeCursor,
        OBP_HUD_NOTICE_RIGHT - OBP_HUD_NOTICE_LEFT, OBP_HUD_CAPTION_HEIGHT,
        text, OBP_HUD_CAPTION_SCALE, FONT_SMALL, colorWhite, qfalse);
    CG_OBPNoticeCursor += OBP_HUD_NOTICE_PITCH;
}

#define OBP_SELECTION_MAX_LINES 32
#define OBP_SELECTION_LINE_BYTES 512
static qhandle_t cg_obpSelectionIcon;
static float cg_obpSelectionIconSize;
static qboolean cg_obpSelectionVisible;
static float cg_obpSelectionLabelTop;
static float cg_obpSelectionTop;

static void CG_OBPResetHudSelection(void)
{
    cg_obpSelectionIcon = 0;
    cg_obpSelectionVisible = qfalse;
    cg_obpSelectionLabelTop = OBP_HUD_PANEL_BOTTOM + OBP_HUD_MARGIN;
    cg_obpSelectionTop = OBP_HUD_PANEL_BOTTOM;
}

/* The selected artwork is placed only after measuring its complete name. */
void CG_SetHudSelectionIcon(qhandle_t shader, float size)
{
    cg_obpSelectionIcon = shader;
    cg_obpSelectionIconSize = size;
}

/* Keep whole words where possible, complete language/color tokens otherwise.
 * Names wrap between the status grids; no ellipsis or font shrinking. */
static int CG_OBPWrapSelectionText(const char *text, float scale,
    char lines[OBP_SELECTION_MAX_LINES][OBP_SELECTION_LINE_BYTES])
{
    char color[16] = "";
    int count = 0;
    const float width = OBP_HUD_SELECT_LABEL_RIGHT - OBP_HUD_SELECT_LABEL_LEFT - OBP_HUD_TEXT_SHADOW;
    if (!text) return 0;
    while (*text && count < OBP_SELECTION_MAX_LINES) {
        char *line = lines[count], breakColor[16];
        const char *breakPoint = NULL;
        int used, breakUsed = 0, visible = 0;
        while (*text == ' ' || *text == '\r') ++text;
        if (!*text) break;
        Q_strncpyz(line, color, OBP_SELECTION_LINE_BYTES);
        used = strlen(line);
        while (*text) {
            int token, colorLength;
            if (*text == '\n') { ++text; break; }
            colorLength = Q_ColorStringLength(text);
            token = CG_OBPTextTokenLength(text);
            if (!token) { text += strlen(text); break; }
            if (used + token >= OBP_SELECTION_LINE_BYTES) {
                if (visible) break;
                Q_strncpyz(line, color, OBP_SELECTION_LINE_BYTES);
                used = strlen(line);
            }
            if (colorLength) {
                memcpy(line + used, text, token);
                used += token; line[used] = 0;
                memcpy(color, text, token); color[token] = 0;
                text += token;
                continue;
            }
            if (*text == ' ' && visible) {
                breakPoint = text + 1; breakUsed = used;
                Q_strncpyz(breakColor, color, sizeof(breakColor));
            }
            memcpy(line + used, text, token); line[used + token] = 0;
            if (visible && CG_OBPTextPaintWidth(line, scale, FONT_SMALL) > width) {
                if (breakPoint) {
                    text = breakPoint; used = breakUsed;
                    Q_strncpyz(color, breakColor, sizeof(color));
                }
                line[used] = 0;
                break;
            }
            used += token; text += token; ++visible;
        }
        while (used > 0 && line[used - 1] == ' ') --used;
        line[used] = 0;
        ++count;
    }
    return count;
}

void CG_DrawHudSelectionLabel(const char *text, const float *color)
{
    char lines[OBP_SELECTION_MAX_LINES][OBP_SELECTION_LINE_BYTES];
    vec4_t paintColor;
    const float scale = CG_HudTextScale();
    const float bottom = cg.predictedPlayerState.m_iVehicleNum ?
        OBP_HUD_VEHICLE_SELECT_LABEL_BOTTOM : OBP_HUD_SELECT_LABEL_BOTTOM;
    const float width = OBP_HUD_SELECT_LABEL_RIGHT - OBP_HUD_SELECT_LABEL_LEFT;
    int count, first = 0, i;
    float height, top;
    if (cg_obpHudMenuOpen) return;
    count = CG_OBPWrapSelectionText(text, scale, lines);
    Vector4Copy(color, paintColor);

    /* Unusually long custom translations page whole lines; ordinary names
     * and multi-line translations are displayed completely together. */
    if (count > OBP_HUD_SELECT_MAX_LABEL_ROWS) {
        int pages = (count + OBP_HUD_SELECT_MAX_LABEL_ROWS - 1) / OBP_HUD_SELECT_MAX_LABEL_ROWS;
        int start = cg.weaponSelectTime, elapsed;
        if (cg.invenSelectTime > start) start = cg.invenSelectTime;
        if (cg.forceSelectTime > start) start = cg.forceSelectTime;
        elapsed = cg.time - start;
        if (elapsed < 0) elapsed = 0;
        if (elapsed >= WEAPON_SELECT_TIME) elapsed = WEAPON_SELECT_TIME - 1;
        /* Every page appears within the existing selector lifetime. */
        first = ((elapsed * pages) / WEAPON_SELECT_TIME) * OBP_HUD_SELECT_MAX_LABEL_ROWS;
        count -= first;
        if (count > OBP_HUD_SELECT_MAX_LABEL_ROWS) count = OBP_HUD_SELECT_MAX_LABEL_ROWS;
    }
    height = count ? (count - 1) * OBP_HUD_LINE_PITCH + OBP_HUD_TEXT_HEIGHT : 0.0f;
    top = bottom - height;
    if (!count && !cg_obpSelectionIcon) return;
    cg_obpSelectionVisible = qtrue;
    cg_obpSelectionLabelTop = top;
    cg_obpSelectionTop = top;
    if (cg_obpSelectionIcon) {
        float bounds[4] = {0, 0, 1, 1};
        float x, y, w, h;
        trap_R_GetShaderImageBounds(cg_obpSelectionIcon, bounds);
        if (!(bounds[0] >= 0 && bounds[1] >= 0 && bounds[2] <= 1 && bounds[3] <= 1 &&
            bounds[2] > bounds[0] && bounds[3] > bounds[1])) {
            bounds[0] = bounds[1] = 0; bounds[2] = bounds[3] = 1;
        }
        w = cg_obpSelectionIconSize * (bounds[2] - bounds[0]);
        h = cg_obpSelectionIconSize * (bounds[3] - bounds[1]);
        x = OBP_HUD_SELECT_CENTER - w * 0.5f;
        y = top - (count ? OBP_HUD_MARGIN : 0.0f) - h;
        cg_obpSelectionTop = y;
        /* Crop only the empty border, retaining the original artwork scale.
         * The visible lower edge, not the padded image quad, anchors the gap. */
        trap_R_SetColor(NULL);
        trap_R_DrawStretchPic(x, y, w, h, bounds[0], bounds[1], bounds[2], bounds[3], cg_obpSelectionIcon);
        cg_obpSelectionIcon = 0;
    }
    for (i = 0; i < count; ++i) {
        float x = OBP_HUD_SELECT_LABEL_LEFT +
            (width - OBP_HUD_TEXT_SHADOW - CG_OBPTextPaintWidth(lines[first + i], scale, FONT_SMALL)) * 0.5f;
        CG_Text_Paint(x, top + i * OBP_HUD_LINE_PITCH, scale, paintColor,
            lines[first + i], 0, 0, ITEM_TEXTSTYLE_SHADOWEDMORE | STYLE_TOP_ALIGN, FONT_SMALL);
    }
    trap_R_SetColor(NULL);
}


/* Engine telemetry uses the shared diagnostic reservation. Its runtime
 * switches do not affect the FPS header or the teammate/notification area. */
static qboolean CG_OBPEngineDiagnostics(void)
{
    static const char *names[] = {"obp_renderstats", "debuggraph", "timegraph", "debugMove"};
    char value[32];
    int i;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        trap_Cvar_VariableStringBuffer(names[i], value, sizeof(value));
        if (atoi(value)) return qtrue;
    }
    return qfalse;
}

/* Read by engine overlays, not a saved preference or a networked setting. */
static void CG_OBPPublishHudVisibility(int hidden)
{
    static int lastHidden = -1;
    if (lastHidden != (int)hidden) {
        trap_Cvar_Set("obp_hudHidden", hidden == 2 ? "2" : hidden ? "1" : "0");
        lastHidden = hidden;
    }
}

/* The connection warning owns the temporary message tray while disconnected.
 * Sample the command buffer once per HUD frame, not once per widget. */
static int cg_obpHudConnectionState;
static void CG_OBPUpdateConnectionState(void)
{
    usercmd_t cmd;
    int commandClock = cg.time;
    cg_obpHudConnectionState = 0;
    if (cg.mMapChange) {
        cg_obpHudConnectionState = 2;
        return;
    }
    if (cg.snap && BG_IsCooperativeGametype(cgs.gametype) &&
        cg.snap->ps.pm_type == PM_SPECTATOR &&
        cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR) {
        /* Free campaign spectators keep sending input while mission/render
         * time is stopped. Compare within that input clock so a genuine loss
         * of acknowledgements still produces the connection warning. */
        memset(&cmd, 0, sizeof(cmd));
        trap_GetUserCmd(trap_GetCurrentCmdNumber(), &cmd);
        commandClock = cmd.serverTime;
    }
    memset(&cmd, 0, sizeof(cmd));
    trap_GetUserCmd(trap_GetCurrentCmdNumber() - CMD_BACKUP + 1, &cmd);
    if (cg.snap && cmd.serverTime > cg.snap->ps.commandTime && cmd.serverTime <= commandClock)
        cg_obpHudConnectionState = 1;
}

static qboolean CG_OBPMidTrayHidden(void)
{
    return cg.scoreBoardShowing || cg_obpHudConnectionState || cgSiegeRoundState || CG_OBPCenterMessageActive();
}

/* Presentation bounds only: targeting and the projected reticle remain
 * untouched while transient text chooses a clear part of its own reservation. */
static qboolean cg_obpReticleBoundsValid;
static float cg_obpReticleLeft, cg_obpReticleRight;
static float cg_obpReticleTop, cg_obpReticleBottom;

static void CG_OBPReserveReticle(float x, float y, float width, float height)
{
    float right = x + width, bottom = y + height, swap;
    if (!(x >= -1000000.0f && x <= 1000000.0f &&
          y >= -1000000.0f && y <= 1000000.0f &&
          right >= -1000000.0f && right <= 1000000.0f &&
          bottom >= -1000000.0f && bottom <= 1000000.0f)) return;
    if (right < x) { swap = x; x = right; right = swap; }
    if (bottom < y) { swap = y; y = bottom; bottom = swap; }
    if (!cg_obpReticleBoundsValid) {
        cg_obpReticleLeft = x; cg_obpReticleRight = right;
        cg_obpReticleTop = y; cg_obpReticleBottom = bottom;
        cg_obpReticleBoundsValid = qtrue;
    } else {
        if (x < cg_obpReticleLeft) cg_obpReticleLeft = x;
        if (right > cg_obpReticleRight) cg_obpReticleRight = right;
        if (y < cg_obpReticleTop) cg_obpReticleTop = y;
        if (bottom > cg_obpReticleBottom) cg_obpReticleBottom = bottom;
    }
}

static qboolean CG_OBPMessageBounds(float *top, float *bottom)
{
    float above, below;
    *top = OBP_HUD_MESSAGE_TOP;
    *bottom = OBP_HUD_MESSAGE_BOTTOM;
    if (cg_obpSelectionVisible && cg_obpSelectionTop - OBP_HUD_MARGIN < *bottom)
        *bottom = cg_obpSelectionTop - OBP_HUD_MARGIN;
    if (*bottom - *top < OBP_HUD_TEXT_HEIGHT) return qfalse;
    if (!cg_obpReticleBoundsValid ||
        cg_obpReticleRight + OBP_HUD_MARGIN <= OBP_HUD_MESSAGE_LEFT ||
        cg_obpReticleLeft - OBP_HUD_MARGIN >= OBP_HUD_MESSAGE_RIGHT ||
        cg_obpReticleBottom + OBP_HUD_MARGIN <= *top ||
        cg_obpReticleTop - OBP_HUD_MARGIN >= *bottom) return qtrue;
    above = cg_obpReticleTop - OBP_HUD_MARGIN;
    below = cg_obpReticleBottom + OBP_HUD_MARGIN;
    if (above < *top) above = *top;
    if (above > *bottom) above = *bottom;
    if (below < *top) below = *top;
    if (below > *bottom) below = *bottom;
    if (*bottom - below >= above - *top) *top = below;
    else *bottom = above;
    return *bottom - *top >= OBP_HUD_TEXT_HEIGHT;
}

static float CG_OBPClamp01(float v)
{
	if (v < 0.0f)
	{
		return 0.0f;
	}
	if (v > 1.0f)
	{
		return 1.0f;
	}
	return v;
}

static float CG_OBPClampMax(float v, float max)
{
	if (v < 0.0f)
	{
		return 0.0f;
	}
	if (v > max)
	{
		return max;
	}
	return v;
}

static void CG_OBPDrawBracketPanel(float x, float y, float w, float h)
{
	vec4_t glass;
	vec4_t shadow;

	shadow[0] = 0.0f; shadow[1] = 0.0f; shadow[2] = 0.0f; shadow[3] = 0.14f;
	glass[0] = 0.008f; glass[1] = 0.010f; glass[2] = 0.012f; glass[3] = 0.17f;

	/*
	 * Menu-style gray transparent framing: the panel fill and panel borders all
	 * use the same subdued glass tone so nothing reads as a brighter separate
	 * outline.
	 */
	/* Keep the panel shading inside its layout bounds, including at the
	 * five-unit screen margins. */
	CG_FillRect(x + 3.0f, y + 3.0f, w - 3.0f, h - 3.0f, shadow);
	CG_FillRect(x, y, w, h, glass);
	CG_DrawRect(x, y, w, h, 1.0f, glass);
	CG_DrawRect(x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, 1.0f, glass);
}

static void CG_OBPDrawVerticalMeter(float x, float y, float w, float h, float frac, const float *fillColor, const char *label, int value)
{
	float filledH;
	const float cellWidth = 37.0f;
	const float cellLeft = x + (w - cellWidth) * 0.5f;
	vec4_t textColor;
	vec4_t inactiveColor;
	vec4_t wellColor;
	vec4_t edgeColor;
	char valueText[32];

	frac = CG_OBPClamp01(frac);
	filledH = h * frac;

	textColor[0] = 0.80f; textColor[1] = 0.82f; textColor[2] = 0.84f; textColor[3] = 0.82f;
	inactiveColor[0] = 0.012f; inactiveColor[1] = 0.016f; inactiveColor[2] = 0.020f; inactiveColor[3] = 0.42f;
	/* Bar frames/borders use the same gray transparent glass as the menu-style panels. */
	wellColor[0] = 0.008f; wellColor[1] = 0.010f; wellColor[2] = 0.012f; wellColor[3] = 0.17f;
	edgeColor[0] = 0.008f; edgeColor[1] = 0.010f; edgeColor[2] = 0.012f; edgeColor[3] = 0.17f;

	/* Each meter owns one 37-unit text cell; the 39-unit center pitch leaves
	 * a gutter between adjacent labels/values. Captions share the description
	 * tier; numbers use the full data tier. Neither enters the bar well. */
	CG_OBPDrawBoundedText(cellLeft, y - 20.0f, cellWidth, 16.0f,
		label, OBP_HUD_CAPTION_SCALE, FONT_MEDIUM, textColor, qtrue);

	CG_FillRect(x - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f, wellColor);
	CG_DrawRect(x - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f, 1.0f, edgeColor);

	CG_FillRect(x, y, w, h, inactiveColor);
	if (filledH > 0.0f)
	{
		CG_FillRect(x, y + h - filledH, w, filledH, fillColor);
	}

	Com_sprintf(valueText, sizeof(valueText), "%i", value);
	CG_OBPDrawBoundedText(cellLeft, y + h + 7.0f, cellWidth, 18.0f,
		valueText, OBP_HUD_DATA_SCALE, FONT_MEDIUM, textColor, qtrue);
}

static float CG_OBPGetFraction(int value, int maxValue)
{
	if (maxValue <= 0)
	{
		return 0.0f;
	}

	if (value < 0)
	{
		value = 0;
	}
	if (value > maxValue)
	{
		value = maxValue;
	}

	return CG_OBPClamp01((float)value / (float)maxValue);
}

static int CG_OBPClampIntToMax(int value, int maxValue)
{
	if (value < 0)
	{
		return 0;
	}
	if (maxValue > 0 && value > maxValue)
	{
		return maxValue;
	}
	return value;
}

static int CG_OBPGetResourceMaxFromValue(int value)
{
	/*
	 * These resource caps are assigned by the game code from the corresponding
	 * gadget skill levels: level 1/basic = 100, level 2 = 150, level 3 = 250.
	 * Cgame receives the current fuel values, not the gadget skill levels, so
	 * keep using these same level caps without changing playerState_t.
	 */
	if (value > 150)
	{
		return 250;
	}
	if (value > 100)
	{
		return 150;
	}
	if (value > 0)
	{
		return 100;
	}
	return 0;
}

static int CG_OBPGetForceMax(const playerState_t *ps)
{
	if (!ps)
	{
		return 0;
	}

	/*
	 * Do not depend on fd.forcePowerMax for the cgame HUD. In this codebase it
	 * is not always reliable client-side, which can make the FORCE bar divide by
	 * the current value and stay visually full while Force is being consumed.
	 *
	 * The game code assigns Force/Dodge caps from the same level source:
	 *   FP_SEE 3 = 250, FP_SEE 2 = 150, FP_SEE 1 = 100,
	 *   saber user without FP_SEE = 100, non-Force user = 0.
	 * These fields already exist in playerState_t, so this remains cgame-only.
	 */
	if (ps->fd.forcePowerLevel[FP_SEE] >= FORCE_LEVEL_3)
	{
		return 250;
	}
	if (ps->fd.forcePowerLevel[FP_SEE] == FORCE_LEVEL_2)
	{
		return 150;
	}
	if (ps->fd.forcePowerLevel[FP_SEE] == FORCE_LEVEL_1)
	{
		return 100;
	}
	if (ps->stats[STAT_WEAPONS] & (1 << WP_SABER))
	{
		return 100;
	}

	return 0;
}

static int CG_OBPGetTrackedFuelMax(int value, int fallbackMax, int clientNum, int holdableItems, int *cachedClientNum, int *cachedItems, int *cachedMax, int *lastValue)
{
	int inferredMax;

	if (value < 0)
	{
		value = 0;
	}

	inferredMax = CG_OBPGetResourceMaxFromValue(value);
	if (inferredMax <= 0)
	{
		inferredMax = fallbackMax;
	}

	/*
	 * Cgame does not receive the gadget skill levels directly. The game fills
	 * jetpack/cloak pools to the level cap (100/150/250), then sends only the
	 * current value. Track the highest observed cap, but reset it on clear
	 * client/item changes or large refill jumps so changing to a lower-level
	 * class/item does not leave the old larger cap stuck on the HUD.
	 */
	if (*cachedClientNum != clientNum || *cachedItems != holdableItems)
	{
		*cachedClientNum = clientNum;
		*cachedItems = holdableItems;
		*cachedMax = inferredMax;
	}
	else if (value > *lastValue + 25)
	{
		/* Respawn/class refill: treat the new filled value as the new level cap. */
		*cachedMax = inferredMax;
	}
	else if (inferredMax > *cachedMax)
	{
		/* Normal higher-level refill crossing 100/150 should raise the visible cap. */
		*cachedMax = inferredMax;
	}
	else if (*cachedMax <= 0)
	{
		*cachedMax = inferredMax;
	}

	*lastValue = value;
	return *cachedMax;
}

static int CG_OBPGetJetpackFuelMax(const playerState_t *ps, int value)
{
	static int cachedClientNum = -1;
	static int cachedItems = 0;
	static int cachedMax = 0;
	static int lastValue = 0;
	int fallbackMax;
	int holdableItems;

	if (!ps)
	{
		return 0;
	}

	holdableItems = ps->stats[STAT_HOLDABLE_ITEMS];
	fallbackMax = 0;
	if (holdableItems & ((1 << HI_JETPACK) | (1 << HI_FLAMETHROWER)))
	{
		fallbackMax = 100;
	}

	return CG_OBPGetTrackedFuelMax(value, fallbackMax, ps->clientNum, holdableItems, &cachedClientNum, &cachedItems, &cachedMax, &lastValue);
}

static int CG_OBPGetCloakFuelMax(const playerState_t *ps, int value)
{
	static int cachedClientNum = -1;
	static int cachedItems = 0;
	static int cachedMax = 0;
	static int lastValue = 0;
	int fallbackMax;
	int holdableItems;

	if (!ps)
	{
		return 0;
	}

	holdableItems = ps->stats[STAT_HOLDABLE_ITEMS];
	fallbackMax = 0;
	if (holdableItems & ((1 << HI_CLOAK) | (1 << HI_ELECTROSHOCKER) | (1 << HI_SPHERESHIELD) | (1 << HI_OVERLOAD)))
	{
		fallbackMax = 100;
	}

	return CG_OBPGetTrackedFuelMax(value, fallbackMax, ps->clientNum, holdableItems, &cachedClientNum, &cachedItems, &cachedMax, &lastValue);
}

static qboolean CG_OBPUsingSaber(const playerState_t *ps)
{
	if (!ps)
	{
		return qfalse;
	}

	if (ps->weapon != WP_SABER)
	{
		return qfalse;
	}

	/* 2 means fully holstered/off. 0 and 1 still mean an active saber is in use. */
	if (ps->saberHolstered == 2)
	{
		return qfalse;
	}

	return qtrue;
}

static qboolean CG_OBPGetSaberStyleColor(const playerState_t *ps, vec4_t bladeColor, int *style)
{
	int saberStyle;

	if (!CG_OBPUsingSaber(ps))
	{
		return qfalse;
	}

	saberStyle = ps->fd.saberDrawAnimLevel;
	if (style)
	{
		*style = saberStyle;
	}

	switch (saberStyle)
	{
	case SS_FAST:
		bladeColor[0] = 0.20f; bladeColor[1] = 0.48f; bladeColor[2] = 1.00f; bladeColor[3] = 0.90f;
		return qtrue;
	case SS_MEDIUM:
		bladeColor[0] = 1.00f; bladeColor[1] = 0.86f; bladeColor[2] = 0.18f; bladeColor[3] = 0.90f;
		return qtrue;
	case SS_STRONG:
		bladeColor[0] = 0.96f; bladeColor[1] = 0.16f; bladeColor[2] = 0.16f; bladeColor[3] = 0.90f;
		return qtrue;
	case SS_DESANN:
		bladeColor[0] = 0.20f; bladeColor[1] = 0.92f; bladeColor[2] = 0.24f; bladeColor[3] = 0.90f;
		return qtrue;
	case SS_TAVION:
		bladeColor[0] = 0.74f; bladeColor[1] = 0.30f; bladeColor[2] = 0.96f; bladeColor[3] = 0.90f;
		return qtrue;
	case SS_DUAL:
		bladeColor[0] = 0.98f; bladeColor[1] = 0.98f; bladeColor[2] = 1.00f; bladeColor[3] = 0.92f;
		return qtrue;
	case SS_STAFF:
		bladeColor[0] = 1.00f; bladeColor[1] = 0.56f; bladeColor[2] = 0.14f; bladeColor[3] = 0.92f;
		return qtrue;
	default:
		break;
	}

	return qfalse;
}

static void CG_OBPDrawSaberHilt(float x, float y, float w, float h)
{
	vec4_t hiltColor;
	vec4_t hiltEdge;

	hiltColor[0] = 0.36f; hiltColor[1] = 0.37f; hiltColor[2] = 0.40f; hiltColor[3] = 0.92f;
	hiltEdge[0] = 0.10f; hiltEdge[1] = 0.11f; hiltEdge[2] = 0.12f; hiltEdge[3] = 0.95f;

	CG_FillRect(x, y, w, h, hiltColor);
	CG_DrawRect(x, y, w, h, 1.0f, hiltEdge);
}

static void CG_OBPDrawSaberBlade(float x, float y, float w, const float *bladeColor)
{
	vec4_t glowColor;
	vec4_t coreColor;

	if (w <= 0.0f)
	{
		return;
	}

	glowColor[0] = bladeColor[0]; glowColor[1] = bladeColor[1]; glowColor[2] = bladeColor[2]; glowColor[3] = 0.32f;
	coreColor[0] = bladeColor[0]; coreColor[1] = bladeColor[1]; coreColor[2] = bladeColor[2]; coreColor[3] = bladeColor[3];

	CG_FillRect(x, y - 1.5f, w, 6.0f, glowColor);
	CG_FillRect(x, y, w, 3.0f, coreColor);
}

static void CG_OBPDrawSingleSaberIcon(float x, float y, float totalW, const float *bladeColor)
{
	const float hiltW = 10.0f;
	const float hiltH = 4.0f;
	float bladeW;

	bladeW = totalW - hiltW - 1.0f;
	if (bladeW < 0.0f)
	{
		bladeW = 0.0f;
	}

	CG_OBPDrawSaberHilt(x, y, hiltW, hiltH);
	CG_OBPDrawSaberBlade(x + hiltW + 1.0f, y + 1.0f, bladeW, bladeColor);
}

static void CG_OBPDrawStaffSaberIcon(float x, float y, float totalW, const float *bladeColor)
{
	const float hiltW = 10.0f;
	const float hiltH = 4.0f;
	float bladeW;
	float hiltX;

	bladeW = (totalW - hiltW - 2.0f) * 0.5f;
	if (bladeW < 0.0f)
	{
		bladeW = 0.0f;
	}

	hiltX = x + ((totalW - hiltW) * 0.5f);

	CG_OBPDrawSaberBlade(x, y + 1.0f, bladeW, bladeColor);
	CG_OBPDrawSaberHilt(hiltX, y, hiltW, hiltH);
	CG_OBPDrawSaberBlade(hiltX + hiltW + 1.0f, y + 1.0f, bladeW, bladeColor);
}

/* Small monochrome mode glyphs in the existing saber-style space.
 * No external shaders or new HUD slots are required. */
static void CG_OBPDrawGunModeGlyph(float x, float y, qboolean wrist)
{
	const vec4_t metal = {0.75f, 0.79f, 0.82f, 0.94f};
	const vec4_t dark = {0.36f, 0.39f, 0.43f, 0.94f};
	if (wrist)
	{
		CG_FillRect(x, y + 2, 15, 5, dark);
		CG_FillRect(x + 2, y + 1, 15, 2, metal);
		CG_FillRect(x + 15, y + 3, 5, 3, metal);
		CG_FillRect(x + 2, y + 6, 12, 2, metal);
	}
	else
	{
		CG_FillRect(x, y + 1, 16, 3, metal);
		CG_FillRect(x + 16, y + 2, 4, 1, metal);
		CG_FillRect(x + 1, y + 4, 6, 4, dark);
		CG_FillRect(x + 7, y + 4, 5, 1, dark);
	}
}

static void CG_OBPDrawScopeModeGlyph(float x, float y, qboolean bowcaster, qboolean scoped)
{
	const vec4_t metal = {0.75f, 0.79f, 0.82f, 0.94f};
	const vec4_t dim = {0.38f, 0.41f, 0.45f, 0.90f};
	const vec4_t lit = {0.35f, 0.86f, 1.00f, 0.96f};
	const float *scopeColor = scoped ? lit : dim;
	CG_FillRect(x, y + 4, 29, 2, metal);
	CG_FillRect(x + 1, y + 6, 5, 2, metal);
	if (bowcaster)
	{
		CG_FillRect(x + 24, y + 1, 2, 7, metal);
		CG_FillRect(x + 21, y + 1, 8, 1, metal);
		CG_FillRect(x + 21, y + 7, 8, 1, metal);
	}
	else
		CG_FillRect(x + 8, y + 2, 12, 2, metal);
	CG_DrawRect(x + 35, y, 8, 8, 1.0f, scopeColor);
	if (scoped)
	{
		CG_FillRect(x + 38, y + 1, 2, 6, scopeColor);
		CG_FillRect(x + 36, y + 3, 6, 2, scopeColor);
	}
}

static void CG_OBPDrawSaberStyleIndicator(float x, float y, float panelW, const playerState_t *ps)
{
	vec4_t bladeColor;
	int saberStyle;
	float iconX;

	if (!ps)
		return;
	if (ps->weapon == WP_BRYAR_PISTOL || ps->weapon == WP_BRYAR_OLD || ps->weapon == WP_STUN_BATON)
	{
		qboolean wrist = (ps->weapon == WP_STUN_BATON) ? qtrue : qfalse;
		qboolean dual = (ps->eFlags & EF_DUAL_WEAPONS) ? qtrue : qfalse;
		iconX = x + (panelW - (dual ? 44.0f : 20.0f)) * 0.5f;
		CG_OBPDrawGunModeGlyph(iconX, y, wrist);
		if (dual)
			CG_OBPDrawGunModeGlyph(iconX + 24.0f, y, wrist);
		return;
	}
	if ((ps->weapon == WP_DISRUPTOR && !(ps->eFlags2 & EF2_NOALTFIRE)) ||
		(ps->weapon == WP_BOWCASTER && (ps->eFlags2 & EF2_BOWCASTERSCOPE)))
	{
		qboolean bowcaster = ps->weapon == WP_BOWCASTER ? qtrue : qfalse;
		// Binocular zoom modes 2-4 are not weapon scopes.
		qboolean scoped = (ps->zoomMode == (bowcaster ? 5 : 1)) ? qtrue : qfalse;
		CG_OBPDrawScopeModeGlyph(x + (panelW - 43.0f) * 0.5f, y, bowcaster, scoped);
		return;
	}
	if (!CG_OBPGetSaberStyleColor(ps, bladeColor, &saberStyle))
	{
		return;
	}

	switch (saberStyle)
	{
	case SS_DUAL:
		iconX = x + ((panelW - 52.0f) * 0.5f);
		/* Lower the upper dual-saber icon slightly so it does not overlap the HUD numbers. */
		CG_OBPDrawSingleSaberIcon(iconX, y - 2.0f, 46.0f, bladeColor);
		CG_OBPDrawSingleSaberIcon(iconX + 6.0f, y + 4.0f, 46.0f, bladeColor);
		break;
	case SS_STAFF:
		iconX = x + ((panelW - 56.0f) * 0.5f);
		CG_OBPDrawStaffSaberIcon(iconX, y, 56.0f, bladeColor);
		break;
	default:
		iconX = x + ((panelW - 50.0f) * 0.5f);
		CG_OBPDrawSingleSaberIcon(iconX, y, 50.0f, bladeColor);
		break;
	}
}

static int CG_OBPGetHeatMax(const playerState_t *ps)
{
	(void)ps;
	return HEAT_MAX;
}

static int CG_OBPGetHeatValue(const playerState_t *ps)
{
	int heat;

	if (!ps)
	{
		return 0;
	}

	heat = ps->stats[STAT_HEAT];
	if (heat < 0)
	{
		heat = 0;
	}
	if (heat > HEAT_MAX)
	{
		heat = HEAT_MAX;
	}
	return heat;
}

static void CG_OBPDrawLeftVitals(void)
{
	playerState_t *ps;
	int health;
	int maxHealth;
	int armor;
	int maxArmor;
	vec4_t healthColor;
	vec4_t armorColor;
	float x;
	float y;
	float panelW;

	ps = &cg.predictedPlayerState;
	health = ps->stats[STAT_HEALTH];
	maxHealth = ps->stats[STAT_MAX_HEALTH];
	armor = ps->stats[STAT_ARMOR];
	maxArmor = ps->stats[STAT_MAX_ARMOR];

	if (maxHealth <= 0)
	{
		maxHealth = 100;
	}
	if (maxArmor <= 0)
	{
		maxArmor = 100;
	}

	health = (int)CG_OBPClampMax((float)health, (float)maxHealth);
	armor = (int)CG_OBPClampMax((float)armor, (float)maxArmor);

	/* Requested OBP HUD palette: health red, shields/armor blue. */
	healthColor[0] = 0.90f; healthColor[1] = 0.08f; healthColor[2] = 0.08f; healthColor[3] = 0.64f;
	armorColor[0] = 0.08f; armorColor[1] = 0.32f; armorColor[2] = 0.90f; armorColor[3] = 0.64f;

	x = OBP_HUD_LEFT_MARGIN;
	y = OBP_HUD_LOWER_TOP;
	panelW = 89.0f;

	/* Use the same bar-to-frame margin as the right-side panels. */
	CG_OBPDrawBracketPanel(x, y, panelW, OBP_HUD_PANEL_HEIGHT);
	CG_OBPDrawVerticalMeter(x + 18.5f, y + 28.0f, 13.0f, 56.0f, CG_OBPGetFraction(health, maxHealth), healthColor, "HEALTH", health);
	CG_OBPDrawVerticalMeter(x + 57.5f, y + 28.0f, 13.0f, 56.0f, CG_OBPGetFraction(armor, maxArmor), armorColor, "ARMOR", armor);
}

static qboolean CG_OBPGetEWebHealth(int *health, int *maxHealth)
{
	int emplacedIndex;
	centity_t *eweb;
	int currentHealth;
	int currentMaxHealth;

	if (health)
	{
		*health = 0;
	}
	if (maxHealth)
	{
		*maxHealth = 0;
	}

	/*
	 * Preserve the original E-Web distinction: deployable E-Web entities use
	 * WP_NONE, while map emplaced guns do not. Validate the network entity
	 * index/current snapshot before looking at its health so the HUD cannot
	 * read a stale entity slot during map transitions.
	 */
	emplacedIndex = cg.predictedPlayerState.emplacedIndex;
	if (emplacedIndex <= 0 || emplacedIndex >= MAX_GENTITIES)
	{
		return qfalse;
	}

	eweb = &cg_entities[emplacedIndex];
	if (!eweb->currentValid || eweb->currentState.weapon != WP_NONE)
	{
		return qfalse;
	}

	currentMaxHealth = eweb->currentState.maxhealth;
	if (currentMaxHealth <= 0)
	{
		return qfalse;
	}

	currentHealth = eweb->currentState.health;
	currentHealth = CG_OBPClampIntToMax(currentHealth, currentMaxHealth);

	if (health)
	{
		*health = currentHealth;
	}
	if (maxHealth)
	{
		*maxHealth = currentMaxHealth;
	}

	return qtrue;
}

static void CG_OBPDrawFuelBattery(void)
{
	playerState_t *ps;
	int itemHealth;
	int maxItemHealth;
	int fuel;
	int maxFuel;
	int battery;
	int maxBattery;
	vec4_t itemColor;
	vec4_t fuelColor;
	vec4_t batteryColor;
	float x;
	float y;
	float panelW;

	/*
	 * Use the snapshot values for gadget fuel. These values are maintained by
	 * game-side item/skill code and are not predicted like Force/Dodge movement.
	 */
	ps = &cg.snap->ps;
	fuel = ps->jetpackFuel;
	battery = ps->cloakFuel;
	maxFuel = CG_OBPGetJetpackFuelMax(ps, fuel);
	maxBattery = CG_OBPGetCloakFuelMax(ps, battery);

	fuel = CG_OBPClampIntToMax(fuel, maxFuel);
	battery = CG_OBPClampIntToMax(battery, maxBattery);

	/* ITEM is reserved for the deployed E-Web's health. */
	itemHealth = 0;
	maxItemHealth = 0;
	CG_OBPGetEWebHealth(&itemHealth, &maxItemHealth);

	/* Requested OBP HUD palette: ITEM white, battery cyan, fuel orange. */
	itemColor[0] = 0.92f; itemColor[1] = 0.92f; itemColor[2] = 0.92f; itemColor[3] = 0.72f;
	batteryColor[0] = 0.05f; batteryColor[1] = 0.76f; batteryColor[2] = 0.88f; batteryColor[3] = 0.64f;
	fuelColor[0] = 0.92f; fuelColor[1] = 0.42f; fuelColor[2] = 0.06f; fuelColor[3] = 0.64f;

	/*
	 * Three-column module aligned exactly with the lower-right resources:
	 * ITEM above HEAT, BATT above DODGE, FUEL above FORCE.
	 */
	panelW = 128.0f;
	x = SCREEN_WIDTH - OBP_HUD_RIGHT_MARGIN - OBP_HUD_RIGHT_PANEL_WIDTH;
	y = OBP_HUD_PORTRAIT_TOP;

	CG_OBPDrawBracketPanel(x, y, panelW, OBP_HUD_PANEL_HEIGHT);
	CG_OBPDrawVerticalMeter(x + 18.5f, y + 28.0f, 13.0f, 56.0f, CG_OBPGetFraction(itemHealth, maxItemHealth), itemColor, "ITEM", itemHealth);
	CG_OBPDrawVerticalMeter(x + 57.5f, y + 28.0f, 13.0f, 56.0f, CG_OBPGetFraction(battery, maxBattery), batteryColor, "BATT", battery);
	CG_OBPDrawVerticalMeter(x + 96.5f, y + 28.0f, 13.0f, 56.0f, CG_OBPGetFraction(fuel, maxFuel), fuelColor, "FUEL", fuel);
}

static void CG_OBPDrawLowerRightResources(void)
{
	playerState_t *ps;
	int dodge;
	int maxDodge;
	int force;
	int maxForce;
	int heat;
	int maxHeat;
	vec4_t dodgeColor;
	vec4_t forceColor;
	vec4_t heatColor;
	float x;
	float y;

	/* Use predicted values so Force/Dodge visibly move immediately when consumed. */
	ps = &cg.predictedPlayerState;
	dodge = ps->stats[STAT_DODGE];
	maxDodge = ps->stats[STAT_MAX_DODGE];
	force = ps->fd.forcePower;
	maxForce = CG_OBPGetForceMax(ps);
	heat = CG_OBPGetHeatValue(ps);
	maxHeat = CG_OBPGetHeatMax(ps);

	if (maxDodge < 0)
	{
		maxDodge = 0;
	}
	if (maxForce < 0)
	{
		maxForce = 0;
	}

	dodge = CG_OBPClampIntToMax(dodge, maxDodge);
	force = CG_OBPClampIntToMax(force, maxForce);
	heat = CG_OBPClampIntToMax(heat, maxHeat);

	dodgeColor[0] = 0.10f; dodgeColor[1] = 0.48f; dodgeColor[2] = 0.31f; dodgeColor[3] = 0.64f;
	forceColor[0] = 0.46f; forceColor[1] = 0.26f; forceColor[2] = 0.72f; forceColor[3] = 0.64f;
	heatColor[0] = 0.95f; heatColor[1] = 0.78f; heatColor[2] = 0.06f; heatColor[3] = 0.64f;

	x = SCREEN_WIDTH - OBP_HUD_RIGHT_MARGIN - OBP_HUD_RIGHT_PANEL_WIDTH;
	y = OBP_HUD_LOWER_TOP;

	/* Keep the right-side panels right-aligned and use uniform side margins. */
	CG_OBPDrawBracketPanel(x, y, OBP_HUD_RIGHT_PANEL_WIDTH, OBP_HUD_PANEL_HEIGHT);
	CG_OBPDrawVerticalMeter(x + 18.5f, y + 28.0f, 13.0f, 56.0f, CG_OBPGetFraction(heat, maxHeat), heatColor, "HEAT", heat);
	CG_OBPDrawVerticalMeter(x + 57.5f, y + 28.0f, 13.0f, 56.0f, CG_OBPGetFraction(dodge, maxDodge), dodgeColor, "DODGE", dodge);
	CG_OBPDrawVerticalMeter(x + 96.5f, y + 28.0f, 13.0f, 56.0f, CG_OBPGetFraction(force, maxForce), forceColor, "FORCE", force);
	/* Lower the saber style icon slightly so it does not touch the numbers. */
	CG_OBPDrawSaberStyleIndicator(x, y + OBP_HUD_PANEL_HEIGHT - 9.5f, OBP_HUD_RIGHT_PANEL_WIDTH, ps);
}

static void CG_DrawSkinPortrait(void);

static void CG_OBPDrawBattlefrontHUD(const centity_t *cent)
{
	(void)cent;

	if (!cg.snap)
	{
		return;
	}

	if (cg.predictedPlayerState.pm_type == PM_SPECTATOR)
	{
		return;
	}

	CG_DrawSkinPortrait();
	CG_OBPDrawLeftVitals();
	CG_OBPDrawFuelBattery();
	CG_OBPDrawLowerRightResources();
}

void CG_DrawHUD(centity_t	*cent)
{
	/*
	 * OBP Battlefront II-style HUD v5:
	 * HEALTH/ARMOR | ITEM/BATT/FUEL | HEAT/DODGE/FORCE
	 */
	if (cg_hudFiles.integer)
	{
		CG_OBPDrawBattlefrontHUD(cent);
		return;
	}

	hudTintColor = colorTable[CT_WHITE];

	CG_OBPDrawBattlefrontHUD(cent);
}

#define MAX_SHOWPOWERS NUM_FORCE_POWERS

qboolean ForcePower_Valid(int i)
{
	//[SaberSys]
	//Added Saber Throw to hud selection menu.
	if (i == FP_LEVITATION ||
		i == FP_SABER_OFFENSE ||
		i == FP_SABER_DEFENSE)
	//	i == FP_SABER_DEFENSE ||
	//	i == FP_SABERTHROW)
	//[/SaberSys]
	{
		return qfalse;
	}

	if (cg.snap->ps.fd.forcePowersKnown & (1 << i))
	{
		return qtrue;
	}
	
	return qfalse;
}

/*
===================
CG_DrawForceSelect
===================
*/
void CG_DrawForceSelect( void ) 
{
	int		i;
	int		count;
	int		smallIconSize,bigIconSize;
	int		holdX,x,y,x2,y2,pad,length;
	int		sideLeftIconCnt,sideRightIconCnt;
	int		sideMax,holdCount,iconCnt;
	int		yOffset = 0;


	CG_SetHudSelectionIcon(0, 0);

	x2 = 0;
	y2 = 0;

	// don't display if dead
	if ( cg.snap->ps.stats[STAT_HEALTH] <= 0 ) 
	{
		return;
	}

	if ((cg.forceSelectTime+WEAPON_SELECT_TIME)<cg.time)	// Time is up for the HUD to display
	{
		cg.forceSelect = cg.snap->ps.fd.forcePowerSelected;
		return;
	}

	if (!cg.snap->ps.fd.forcePowersKnown)
	{
		return;
	}

	//[IconFlagSync]
	// Do not draw a force icon for a client-side pending selection. Wait until
	// the server snapshot has applied fd.forcePowerSelected and its matching
	// EF_FP_* flags, otherwise the previous option flags can briefly draw the
	// wrong icon variant.
	if (cg.forceSelect != cg.snap->ps.fd.forcePowerSelected)
	{
		return;
	}
	//[/IconFlagSync]

	// count the number of powers owned
	count = 0;

	for (i=0;i < NUM_FORCE_POWERS;++i)
	{
		if (ForcePower_Valid(i))
		{
			count++;
		}
	}

	if (count == 0)	// If no force powers, don't display
	{
		return;
	}

	sideMax = 3;	// Max number of icons on the side

	// Calculate how many icons will appear to either side of the center one
	holdCount = count - 1;	// -1 for the center icon
	if (holdCount == 0)			// No icons to either side
	{
		sideLeftIconCnt = 0;
		sideRightIconCnt = 0;
	}
	else if (count > (2*sideMax))	// Go to the max on each side
	{
		sideLeftIconCnt = sideMax;
		sideRightIconCnt = sideMax;
	}
	else							// Less than max, so do the calc
	{
		sideLeftIconCnt = holdCount/2;
		sideRightIconCnt = holdCount - sideLeftIconCnt;
	}

	bigIconSize = cg.predictedPlayerState.m_iVehicleNum ? OBP_HUD_VEHICLE_SELECT_SIZE : 60;
	smallIconSize = bigIconSize / 2;
	pad = 12;

	x = OBP_HUD_SELECT_CENTER;
	y = (cg.predictedPlayerState.m_iVehicleNum ? OBP_HUD_VEHICLE_SELECT_TOP :
		OBP_HUD_SELECT_TOP + (OBP_HUD_SELECT_SIZE - bigIconSize) / 2)
		+ (bigIconSize - smallIconSize) / 2;

	// Background
	length = (sideLeftIconCnt * smallIconSize) + (sideLeftIconCnt*pad) +
			bigIconSize + (sideRightIconCnt * smallIconSize) + (sideRightIconCnt*pad) + 12;
	
	i = BG_ProperForceIndex(cg.forceSelect) - 1;
	if (i < 0)
	{
		i = MAX_SHOWPOWERS-1;
	}

	trap_R_SetColor(NULL);
	// Work backwards from current icon
	holdX = x - ((bigIconSize/2) + pad + smallIconSize);
	for (iconCnt=1;iconCnt<(sideLeftIconCnt+1);i--)
	{
		if (i < 0)
		{
			i = MAX_SHOWPOWERS-1;
		}

		if (!ForcePower_Valid(forcePowerSorted[i]))	// Does he have this power?
		{
			continue;
		}

		++iconCnt;					// Good icon

		if (cgs.media.forcePowerIcons[forcePowerSorted[i]] )
		{
//			CG_DrawPic( holdX, y + yOffset, smallIconSize, smallIconSize, cgs.media.forcePowerIcons[forcePowerSorted[i]] ); 
			holdX -= (smallIconSize+pad);
		}
	}

	if (ForcePower_Valid(cg.forceSelect))
	{
		// Current Center Icon

			if(cg.snap->ps.eFlags2 & EF2_FP_OPTION_2)
			{
			if(cgs.media.forcePowerIcons2[cg.forceSelect])
			{
			CG_SetHudSelectionIcon(cgs.media.forcePowerIcons2[cg.forceSelect], bigIconSize); //only cache the icon for display	
			}
			}
			else	
			{
			if(cgs.media.forcePowerIcons[cg.forceSelect])
			{
			CG_SetHudSelectionIcon(cgs.media.forcePowerIcons[cg.forceSelect], bigIconSize); //only cache the icon for display	
			}
			}
		
	}

	i = BG_ProperForceIndex(cg.forceSelect) + 1;
	if (i>MAX_SHOWPOWERS)
	{
		i = 0;
	}

	// Work forwards from current icon
	holdX = x + (bigIconSize/2) + pad;
	for (iconCnt=1;iconCnt<(sideRightIconCnt+1);i++)
	{
		if (i>=MAX_SHOWPOWERS)
		{
			i = 0;
		}

		if (!ForcePower_Valid(forcePowerSorted[i]))	// Does he have this power?
		{
			continue;
		}

		++iconCnt;					// Good icon

		if (cgs.media.forcePowerIcons[forcePowerSorted[i]] )
		{
//			CG_DrawPic( holdX, y + yOffset, smallIconSize, smallIconSize, cgs.media.forcePowerIcons[forcePowerSorted[i]] ); //only cache the icon for display
			holdX += (smallIconSize+pad);
		}
	}
		
	if(cg.snap->ps.eFlags2 & EF2_FP_OPTION_2)
	{
	if(showPowersName2[cg.forceSelect])
	{
		CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showPowersName2[cg.forceSelect]), colorTable[CT_ICON_BLUE]);
	}
	}
	else	
	{
	if(showPowersName[cg.forceSelect])
	{
		CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showPowersName[cg.forceSelect]), colorTable[CT_ICON_BLUE]);
	}
	}	
	

	CG_DrawHudSelectionLabel(NULL, colorTable[CT_ICON_BLUE]);

}

/*
===================
CG_DrawInventorySelect
===================
*/
void CG_DrawInvenSelect( void ) 
{
	int				i;
	int				sideMax,holdCount,iconCnt;
	int				smallIconSize,bigIconSize;
	int				sideLeftIconCnt,sideRightIconCnt;
	int				count;
	int				holdX,x,y,y2,pad;
	int				height;
	float			addX;
	CG_SetHudSelectionIcon(0, 0);

	// don't display if dead
	if ( cg.snap->ps.stats[STAT_HEALTH] <= 0 ) 
	{
		return;
	}

	if ((cg.invenSelectTime+WEAPON_SELECT_TIME)<cg.time)	// Time is up for the HUD to display
	{
		return;
	}

	if (!cg.snap->ps.stats[STAT_HOLDABLE_ITEM] || !cg.snap->ps.stats[STAT_HOLDABLE_ITEMS])
	{
		return;
	}

	if (cg.itemSelect == -1)
	{
		cg.itemSelect = bg_itemlist[cg.snap->ps.stats[STAT_HOLDABLE_ITEM]].giTag;
	}

	//[IconFlagSync]
	// Holdable alternate icons are selected from EF_HI_* flags. Wait until
	// STAT_HOLDABLE_ITEM matches the current local selection so the EF_HI_*
	// flags correspond to the item being drawn.
	if (cg.itemSelect != bg_itemlist[cg.snap->ps.stats[STAT_HOLDABLE_ITEM]].giTag)
	{
		return;
	}
	//[/IconFlagSync]

//const int bits = cg.snap->ps.stats[ STAT_ITEMS ];

	// count the number of items owned
	count = 0;
	for ( i = 0 ; i < HI_NUM_HOLDABLE ; i++ ) 
	{
		if (/*CG_InventorySelectable(i) && inv_icons[i]*/
			(cg.snap->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << i)) ) 
		{
			count++;
		}
	}

	if (!count)
	{
		y2 = 0; //err?
		CG_DrawHudSelectionLabel(OBP_LocalText("OBP_RUNTIME_EMPTY_INVENTORY_E3C0BAA0F3", "EMPTY INVENTORY"), colorTable[CT_ICON_BLUE]);
		return;
	}

	sideMax = 3;	// Max number of icons on the side

	// Calculate how many icons will appear to either side of the center one
	holdCount = count - 1;	// -1 for the center icon
	if (holdCount == 0)			// No icons to either side
	{
		sideLeftIconCnt = 0;
		sideRightIconCnt = 0;
	}
	else if (count > (2*sideMax))	// Go to the max on each side
	{
		sideLeftIconCnt = sideMax;
		sideRightIconCnt = sideMax;
	}
	else							// Less than max, so do the calc
	{
		sideLeftIconCnt = holdCount/2;
		sideRightIconCnt = holdCount - sideLeftIconCnt;
	}

	i = cg.itemSelect - 1;
	if (i<0)
	{
		i = HI_NUM_HOLDABLE-1;
	}

	bigIconSize = cg.predictedPlayerState.m_iVehicleNum ? OBP_HUD_VEHICLE_SELECT_SIZE : OBP_HUD_SELECT_SIZE;
	smallIconSize = bigIconSize / 2;
	pad = 16;

	x = OBP_HUD_SELECT_CENTER;
	y = (cg.predictedPlayerState.m_iVehicleNum ? OBP_HUD_VEHICLE_SELECT_TOP : OBP_HUD_SELECT_TOP)
		+ (bigIconSize - smallIconSize) / 2 - 10;

	// Left side ICONS
	// Work backwards from current icon
	holdX = x - ((bigIconSize/2) + pad + smallIconSize);
	height = smallIconSize * cg.iconHUDPercent;
	addX = (float) smallIconSize * .75;

	for (iconCnt=0;iconCnt<sideLeftIconCnt;i--)
	{
		if (i<0)
		{
			i = HI_NUM_HOLDABLE-1;
		}

		if ( !(cg.snap->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << i)) || i == cg.itemSelect )
		{
			continue;
		}

		++iconCnt;					// Good icon

		if (!BG_IsItemSelectable(&cg.predictedPlayerState, i))
		{
			continue;
		}

		if (cgs.media.invenIcons[i])
		{
			trap_R_SetColor(NULL);
//			CG_DrawPic( holdX, y+10, smallIconSize, smallIconSize, cgs.media.invenIcons[i] );

			trap_R_SetColor(colorTable[CT_ICON_BLUE]);
			/*CG_DrawNumField (holdX + addX, y + smallIconSize, 2, cg.snap->ps.inventory[i], 6, 12, 
				NUM_FONT_SMALL,qfalse);
				*/

			holdX -= (smallIconSize+pad);
		}
	}

	// Current Center Icon
	height = bigIconSize * cg.iconHUDPercent;


		trap_R_SetColor(NULL);
		if (cg.itemSelect == HI_SQUADTEAM)
		{
			qhandle_t squadIcon = cgs.media.invenIcons[cg.itemSelect];

			if      (cg.snap->ps.eFlags2 & EF2_SQUADTEAMA) squadIcon = cgs.media.invenIcons8[cg.itemSelect];  // Old Republic (old B)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMB) squadIcon = cgs.media.invenIcons7[cg.itemSelect];  // Sith Empire (old A)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMC) squadIcon = cgs.media.invenIcons6[cg.itemSelect];  // Mandalorians (old C)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMD) squadIcon = cgs.media.invenIcons5[cg.itemSelect];  // Republic (old E)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAME) squadIcon = cgs.media.invenIcons4[cg.itemSelect];  // Confederacy (old D)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMF) squadIcon = cgs.media.invenIcons10[cg.itemSelect]; // Bounty Hunters (old F)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMG) squadIcon = cgs.media.invenIcons2[cg.itemSelect];  // Rebellion (old H)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMH) squadIcon = cgs.media.invenIcons[cg.itemSelect];   // Empire (old G)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMI) squadIcon = cgs.media.invenIcons3[cg.itemSelect];  // Pirates (old J)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMJ) squadIcon = cgs.media.invenIcons12[cg.itemSelect]; // Resistance (old K)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMK) squadIcon = cgs.media.invenIcons11[cg.itemSelect]; // First Order (old I)
			else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAML) squadIcon = cgs.media.invenIcons9[cg.itemSelect];  // Civilians (old L)

			if (squadIcon)
			{
				CG_SetHudSelectionIcon(squadIcon, bigIconSize);
			}
		}
		else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_9)
		{
			if(cgs.media.invenIcons9[cg.itemSelect]) CG_SetHudSelectionIcon(cgs.media.invenIcons9[cg.itemSelect], bigIconSize);
		}
		else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_8)
		{
			if(cgs.media.invenIcons8[cg.itemSelect]) CG_SetHudSelectionIcon(cgs.media.invenIcons8[cg.itemSelect], bigIconSize);
		}
		else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_7)
		{
			if(cgs.media.invenIcons7[cg.itemSelect]) CG_SetHudSelectionIcon(cgs.media.invenIcons7[cg.itemSelect], bigIconSize);
		}
		else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_6)
		{
			if(cgs.media.invenIcons6[cg.itemSelect]) CG_SetHudSelectionIcon(cgs.media.invenIcons6[cg.itemSelect], bigIconSize);
		}
		else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_5)
		{
			if(cgs.media.invenIcons5[cg.itemSelect]) CG_SetHudSelectionIcon(cgs.media.invenIcons5[cg.itemSelect], bigIconSize);
		}
		else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_4)
		{
			if(cgs.media.invenIcons4[cg.itemSelect]) CG_SetHudSelectionIcon(cgs.media.invenIcons4[cg.itemSelect], bigIconSize);
		}
		else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_3)
		{
			if(cgs.media.invenIcons3[cg.itemSelect]) CG_SetHudSelectionIcon(cgs.media.invenIcons3[cg.itemSelect], bigIconSize);
		}
		else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_2)
		{
			if(cgs.media.invenIcons2[cg.itemSelect]) CG_SetHudSelectionIcon(cgs.media.invenIcons2[cg.itemSelect], bigIconSize);
		}
		else if(cgs.media.invenIcons[cg.itemSelect])
		{
			CG_SetHudSelectionIcon(cgs.media.invenIcons[cg.itemSelect], bigIconSize);
		}

		addX = (float) bigIconSize * .75;
		trap_R_SetColor(colorTable[CT_ICON_BLUE]);
		/*CG_DrawNumField ((x-(bigIconSize/2)) + addX, y, 2, cg.snap->ps.inventory[cg.inventorySelect], 6, 12, 
			NUM_FONT_SMALL,qfalse);*/

			
			//[Flamethrower]
	
	if (cg.itemSelect == HI_SQUADTEAM)
	{
		char **squadNames = showItemsName;

		if      (cg.snap->ps.eFlags2 & EF2_SQUADTEAMA) squadNames = showItemsName8; // Old Republic
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMB) squadNames = showItemsName7; // Sith Empire
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMC) squadNames = showItemsName6; // Mandalorians
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMD) squadNames = showItemsName5; // Republic
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAME) squadNames = showItemsName4; // Separatists
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMF) squadNames = showItemsName10; // Bounty Hunters
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMG) squadNames = showItemsName2; // Rebellion
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMH) squadNames = showItemsName; // Empire
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMI) squadNames = showItemsName3; // Pirates
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMJ) squadNames = showItemsName12; // Resistance
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAMK) squadNames = showItemsName11; // First Order
		else if (cg.snap->ps.eFlags2 & EF2_SQUADTEAML) squadNames = showItemsName9; // Civilians

		if (squadNames[cg.itemSelect])
		{
			CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", squadNames[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
		}
	}
	else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_9)
	{
		if(cgs.media.invenIcons9[cg.itemSelect] && showItemsName9[cg.itemSelect]) CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showItemsName9[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
	}
	else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_8)
	{
		if(cgs.media.invenIcons8[cg.itemSelect] && showItemsName8[cg.itemSelect]) CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showItemsName8[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
	}
	else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_7)
	{
		if(cgs.media.invenIcons7[cg.itemSelect] && showItemsName7[cg.itemSelect]) CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showItemsName7[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
	}
	else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_6)
	{
		if(cgs.media.invenIcons6[cg.itemSelect] && showItemsName6[cg.itemSelect]) CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showItemsName6[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
	}
	else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_5)
	{
		if(cgs.media.invenIcons5[cg.itemSelect] && showItemsName5[cg.itemSelect]) CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showItemsName5[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
	}
	else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_4)
	{
		if(cgs.media.invenIcons4[cg.itemSelect] && showItemsName4[cg.itemSelect]) CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showItemsName4[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
	}
	else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_3)
	{
		if(cgs.media.invenIcons3[cg.itemSelect] && showItemsName3[cg.itemSelect]) CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showItemsName3[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
	}
	else if(cg.snap->ps.eFlags2 & EF2_HI_OPTION_2)
	{
		if(cgs.media.invenIcons2[cg.itemSelect] && showItemsName2[cg.itemSelect]) CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showItemsName2[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
	}
	else if(cgs.media.invenIcons[cg.itemSelect] && showItemsName[cg.itemSelect])
	{
		CG_DrawHudSelectionLabel(CG_GetStringEdString("SP_INGAME", showItemsName[cg.itemSelect]), colorTable[CT_ICON_BLUE]);
	}

	/* Preserve the vanilla/OBP inventory traversal reset before drawing the right side. */
	i = cg.itemSelect + 1;
	if (i > HI_NUM_HOLDABLE-1)
	{
		i = 0;
	}

	// Right side ICONS
	// Work forwards from current icon
	holdX = x + (bigIconSize/2) + pad;
	height = smallIconSize * cg.iconHUDPercent;
	addX = (float) smallIconSize * .75;
	for (iconCnt=0;iconCnt<sideRightIconCnt;i++)
	{
		if (i> HI_NUM_HOLDABLE-1)
		{
			i = 0;
		}

		if ( !(cg.snap->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << i)) || i == cg.itemSelect )
		{
			continue;
		}

		++iconCnt;					// Good icon

		if (!BG_IsItemSelectable(&cg.predictedPlayerState, i))
		{
			continue;
		}

		if (cgs.media.invenIcons[i])
		{
			trap_R_SetColor(NULL);
//			CG_DrawPic( holdX, y+10, smallIconSize, smallIconSize, cgs.media.invenIcons[i] );

			trap_R_SetColor(colorTable[CT_ICON_BLUE]);
			/*CG_DrawNumField (holdX + addX, y + smallIconSize, 2, cg.snap->ps.inventory[i], 6, 12, 
				NUM_FONT_SMALL,qfalse);*/

			holdX += (smallIconSize+pad);
		}
	}
	CG_DrawHudSelectionLabel(NULL, colorTable[CT_ICON_BLUE]);

}

int cg_targVeh = ENTITYNUM_NONE;
int cg_targVehLastTime = 0;
qboolean CG_CheckTargetVehicle( centity_t **pTargetVeh, float *alpha )
{
	int targetNum = ENTITYNUM_NONE;
	centity_t	*targetVeh = NULL;
	
	if ( !pTargetVeh || !alpha )
	{//hey, where are my pointers?
		return qfalse;
	}

	*alpha = 1.0f;

	//FIXME: need to clear all of these when you die?
	if ( cg.predictedPlayerState.rocketLockIndex < ENTITYNUM_WORLD )
	{
		targetNum = cg.predictedPlayerState.rocketLockIndex;
	}
	else if ( cg.crosshairVehNum < ENTITYNUM_WORLD 
		&& cg.time - cg.crosshairVehTime < 3000 )
	{//crosshair was on a vehicle in the last 3 seconds
		targetNum = cg.crosshairVehNum;
	}
    else if ( cg.crosshairClientNum < ENTITYNUM_WORLD )
	{
		targetNum = cg.crosshairClientNum;
	}

	if ( targetNum < MAX_CLIENTS )
	{//real client
		if ( cg_entities[targetNum].currentState.m_iVehicleNum >= MAX_CLIENTS )
		{//in a vehicle
			targetNum = cg_entities[targetNum].currentState.m_iVehicleNum;
		}
	}
    if ( targetNum < ENTITYNUM_WORLD 
		&& targetNum >= MAX_CLIENTS )
	{
		centity_t *targetVeh = &cg_entities[targetNum];
		if ( targetVeh->currentState.NPC_class == CLASS_VEHICLE 
			&& targetVeh->m_pVehicle
			&& targetVeh->m_pVehicle->m_pVehicleInfo
			&& targetVeh->m_pVehicle->m_pVehicleInfo->type == VH_FIGHTER )
		{//it's a vehicle
			cg_targVeh = targetNum;
			cg_targVehLastTime = cg.time;
			*alpha = 1.0f;
		}
		else
		{
			targetVeh = NULL;
		}
	}
	if ( !targetVeh )
	{
		if ( cg_targVehLastTime && cg.time - cg_targVehLastTime < 3000 )
		{
			targetVeh = &cg_entities[cg_targVeh];;
			if ( cg.time-cg_targVehLastTime < 1000 )
			{//stay at full alpha for 1 sec after lose them from crosshair
				*alpha = 1.0f;
			}
			else
			{//fade out over 2 secs
				*alpha = 1.0f-((cg.time-cg_targVehLastTime-1000)/2000.0f);
			}
		}
	}
	if ( targetVeh )
	{
		*pTargetVeh = targetVeh;
		return qtrue;
	}
	return qfalse;
}

/* Fit each menu's actual art bounds into its reserved HUD slot. Keep signed
 * dimensions: the legacy vehicle art flips frames and fills with negative w/h.
 * Cache once per menu/frame, not once per gauge tick; menu assets stay intact. */
typedef struct {
    const menuDef_t *menu;
    int time;
    qboolean valid;
    float scale, x, y;
} obpVehicleHudTransform_t;

static obpVehicleHudTransform_t cg_obpVehicleHudTransforms[3];

static const obpVehicleHudTransform_t *CG_OBPVehicleHudTransform(const menuDef_t *menu)
{
    obpVehicleHudTransform_t *fit;
    float minX = 1000000.0f, minY = 1000000.0f;
    float maxX = -1000000.0f, maxY = -1000000.0f;
    float targetX = OBP_HUD_VEHICLE_LEFT, targetY = OBP_HUD_VEHICLE_TOP;
    float targetW = OBP_HUD_VEHICLE_WIDTH, targetH = OBP_HUD_VEHICLE_HEIGHT;
    int slot = 0, i;
    if (!menu) return NULL;
    if (!Q_stricmp(menu->window.name, "vehicledamagehud")) slot = 1;
    else if (!Q_stricmp(menu->window.name, "enemyvehicledamagehud")) slot = 2;
    fit = &cg_obpVehicleHudTransforms[slot];
    if (fit->menu == menu && fit->time == cg.time) return fit;
    fit->menu = menu; fit->time = cg.time; fit->valid = qfalse;
    if (slot) {
        targetW = targetH = slot == 1 ? 89.0f : 100.0f;
        targetX = slot == 1 ? OBP_HUD_MARGIN : SCREEN_WIDTH - OBP_HUD_MARGIN - targetW;
        targetY = SCREEN_HEIGHT - OBP_HUD_MARGIN - targetH;
    }
    for (i = 0; i < menu->itemCount; ++i) {
        const rectDef_t *r;
        float x2, y2;
        if (!menu->items[i]) continue;
        r = &menu->items[i]->window.rect;
        x2 = r->x + r->w; y2 = r->y + r->h;
        if (!(r->x > -1000000.0f && r->x < 1000000.0f &&
              r->y > -1000000.0f && r->y < 1000000.0f &&
              x2 > -1000000.0f && x2 < 1000000.0f &&
              y2 > -1000000.0f && y2 < 1000000.0f) || !r->w || !r->h) continue;
        if (r->x < minX) minX = r->x;
        if (x2 < minX) minX = x2;
        if (r->x > maxX) maxX = r->x;
        if (x2 > maxX) maxX = x2;
        if (r->y < minY) minY = r->y;
        if (y2 < minY) minY = y2;
        if (r->y > maxY) maxY = r->y;
        if (y2 > maxY) maxY = y2;
    }
    if (!(maxX > minX && maxY > minY)) return fit;
    fit->scale = targetW / (maxX - minX);
    if (fit->scale > targetH / (maxY - minY))
        fit->scale = targetH / (maxY - minY);
    fit->x = targetX + (targetW - (maxX - minX) * fit->scale) * 0.5f - minX * fit->scale;
    fit->y = targetY + (targetH - (maxY - minY) * fit->scale) * 0.5f - minY * fit->scale;
    fit->valid = qtrue;
    return fit;
}

static void CG_OBPDrawVehicleHudPic(const menuDef_t *menu,
    float x, float y, float w, float h, qhandle_t shader)
{
    const obpVehicleHudTransform_t *fit = CG_OBPVehicleHudTransform(menu);
    if (!fit || !fit->valid) return;
    CG_DrawPic(fit->x + x * fit->scale, fit->y + y * fit->scale,
        w * fit->scale, h * fit->scale, shader);
}

#define MAX_VHUD_SHIELD_TICS 12
#define MAX_VHUD_SPEED_TICS 5
#define MAX_VHUD_ARMOR_TICS 5
#define MAX_VHUD_AMMO_TICS 5

float CG_DrawVehicleShields( const menuDef_t	*menuHUD, const centity_t *veh )
{
	int				i;
	char			itemName[64];
	float			inc, currValue,maxShields;
	vec4_t			calcColor;
	itemDef_t		*item;
	float			percShields;

	item = Menu_FindItemByName((menuDef_t	*) menuHUD, "armorbackground");

	if (item)
	{
		trap_R_SetColor( item->window.foreColor );
		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );
	}

	maxShields = veh->m_pVehicle->m_pVehicleInfo->shields;
	// Special characters publish their per-instance upgrade cap in an existing stat.
	if (cg.predictedVehicleState.stats[STAT_MAX_ARMOR] > 0)
	{
		maxShields = cg.predictedVehicleState.stats[STAT_MAX_ARMOR];
	}
	currValue = cg.predictedVehicleState.stats[STAT_ARMOR];
	if (maxShields <= 0)
	{
		return 0.0f;
	}
	percShields = (float)currValue/(float)maxShields;
	if (percShields > 1.0f)
	{
		percShields = 1.0f;
	}
	// Print all the tics of the shield graphic
	// Look at the amount of health left and show only as much of the graphic as there is health.
	// Use alpha to fade out partial section of health
	inc = (float) maxShields / MAX_VHUD_ARMOR_TICS;
	for (i=1;i<=MAX_VHUD_ARMOR_TICS;i++)
	{
		Com_sprintf( itemName, sizeof(itemName), "armor_tic%d",	i );

		item = Menu_FindItemByName((menuDef_t *) menuHUD, itemName);

		if (!item)
		{
			continue;
		}

		memcpy(calcColor, item->window.foreColor, sizeof(vec4_t));

		if (currValue <= 0)	// don't show tic
		{
			break;
		}
		else if (currValue < inc)	// partial tic (alpha it out)
		{
			float percent = currValue / inc;
			calcColor[3] *= percent;		// Fade it out
		}

		trap_R_SetColor( calcColor);

		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );

		currValue -= inc;
	}

	return percShields;
}

int cg_vehicleAmmoWarning = 0;
int cg_vehicleAmmoWarningTime = 0;
void CG_DrawVehicleAmmo( const menuDef_t *menuHUD, const centity_t *veh )
{
	int i;
	char itemName[64];
	float inc, currValue,maxAmmo;
	vec4_t	calcColor;
	itemDef_t	*item;

	item = Menu_FindItemByName((menuDef_t *) menuHUD, "ammobackground");

	if (item)
	{
		trap_R_SetColor( item->window.foreColor );
		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );
	}

	maxAmmo = veh->m_pVehicle->m_pVehicleInfo->weapon[0].ammoMax;
	currValue = cg.predictedVehicleState.ammo[0];
	
	inc = (float) maxAmmo / MAX_VHUD_AMMO_TICS;
	for (i=1;i<=MAX_VHUD_AMMO_TICS;i++)
	{
		Com_sprintf( itemName, sizeof(itemName), "ammo_tic%d",	i );

		item = Menu_FindItemByName((menuDef_t *)menuHUD, itemName);

		if (!item)
		{
			continue;
		}

		if ( cg_vehicleAmmoWarningTime > cg.time 
			&& cg_vehicleAmmoWarning == 0 )
		{
			memcpy(calcColor, g_color_table[ColorIndex(COLOR_RED)], sizeof(vec4_t));
			calcColor[3] = sin(cg.time*0.005)*0.5f+0.5f;
		}
		else
		{
			memcpy(calcColor, item->window.foreColor, sizeof(vec4_t));

			if (currValue <= 0)	// don't show tic
			{
				break;
			}
			else if (currValue < inc)	// partial tic (alpha it out)
			{
				float percent = currValue / inc;
				calcColor[3] *= percent;		// Fade it out
			}
		}

		trap_R_SetColor( calcColor);

		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );

		currValue -= inc;
	}
}


void CG_DrawVehicleAmmoUpper( const menuDef_t *menuHUD, const centity_t *veh )
{
	int			i;
	char		itemName[64];
	float		inc, currValue,maxAmmo;
	vec4_t		calcColor;
	itemDef_t	*item;

	item = Menu_FindItemByName((menuDef_t *)menuHUD, "ammoupperbackground");

	if (item)
	{
		trap_R_SetColor( item->window.foreColor );
		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );
	}

	maxAmmo = veh->m_pVehicle->m_pVehicleInfo->weapon[0].ammoMax;
	currValue = cg.predictedVehicleState.ammo[0];

	inc = (float) maxAmmo / MAX_VHUD_AMMO_TICS;
	for (i=1;i<MAX_VHUD_AMMO_TICS;i++)
	{
		Com_sprintf( itemName, sizeof(itemName), "ammoupper_tic%d",	i );

		item = Menu_FindItemByName((menuDef_t *)menuHUD, itemName);

		if (!item)
		{
			continue;
		}

		if ( cg_vehicleAmmoWarningTime > cg.time 
			&& cg_vehicleAmmoWarning == 0 )
		{
			memcpy(calcColor, g_color_table[ColorIndex(COLOR_RED)], sizeof(vec4_t));
			calcColor[3] = sin(cg.time*0.005)*0.5f+0.5f;
		}
		else
		{
			memcpy(calcColor, item->window.foreColor, sizeof(vec4_t));

			if (currValue <= 0)	// don't show tic
			{
				break;
			}
			else if (currValue < inc)	// partial tic (alpha it out)
			{
				float percent = currValue / inc;
				calcColor[3] *= percent;		// Fade it out
			}
		}

		trap_R_SetColor( calcColor);

		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );

		currValue -= inc;
	}
}


void CG_DrawVehicleAmmoLower( const menuDef_t *menuHUD, const centity_t *veh )
{
	int				i;
	char			itemName[64];
	float			inc, currValue,maxAmmo;
	vec4_t			calcColor;
	itemDef_t		*item;


	item = Menu_FindItemByName((menuDef_t *)menuHUD, "ammolowerbackground");

	if (item)
	{
		trap_R_SetColor( item->window.foreColor );
		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );
	}

	maxAmmo = veh->m_pVehicle->m_pVehicleInfo->weapon[1].ammoMax;
	currValue = cg.predictedVehicleState.ammo[1];

	inc = (float) maxAmmo / MAX_VHUD_AMMO_TICS;
	for (i=1;i<MAX_VHUD_AMMO_TICS;i++)
	{
		Com_sprintf( itemName, sizeof(itemName), "ammolower_tic%d",	i );

		item = Menu_FindItemByName((menuDef_t *)menuHUD, itemName);

		if (!item)
		{
			continue;
		}

		if ( cg_vehicleAmmoWarningTime > cg.time 
			&& cg_vehicleAmmoWarning == 1 )
		{
			memcpy(calcColor, g_color_table[ColorIndex(COLOR_RED)], sizeof(vec4_t));
			calcColor[3] = sin(cg.time*0.005)*0.5f+0.5f;
		}
		else
		{
			memcpy(calcColor, item->window.foreColor, sizeof(vec4_t));

			if (currValue <= 0)	// don't show tic
			{
				break;
			}
			else if (currValue < inc)	// partial tic (alpha it out)
			{
				float percent = currValue / inc;
				calcColor[3] *= percent;		// Fade it out
			}
		}

		trap_R_SetColor( calcColor);

		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );

		currValue -= inc;
	}
}

// The HUD.menu file has the graphic print with a negative height, so it will print from the bottom up.
void CG_DrawVehicleTurboRecharge( const menuDef_t	*menuHUD, const centity_t *veh )
{
	itemDef_t	*item;
	int			height;

	item = Menu_FindItemByName( (menuDef_t	*) menuHUD, "turborecharge");

	if (item)
	{
		float percent=0.0f;
		int diff = ( cg.time - veh->m_pVehicle->m_iTurboTime );

		height = item->window.rect.h;

		if (diff > veh->m_pVehicle->m_pVehicleInfo->turboRecharge)
		{
			percent = 1.0f;
			trap_R_SetColor( colorTable[CT_GREEN] );
		}
		else 
		{
			percent = (float) diff / veh->m_pVehicle->m_pVehicleInfo->turboRecharge;
			if (percent < 0.0f)
			{
				percent = 0.0f;
			}
			trap_R_SetColor( colorTable[CT_RED] );
		}

		height *= percent;

		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			height, 
			cgs.media.whiteShader);	
	}
}

qboolean cg_drawLink = qfalse;
void CG_DrawVehicleWeaponsLinked( const menuDef_t	*menuHUD, const centity_t *veh )
{
	qboolean drawLink = qfalse;
	if ( veh->m_pVehicle
		&& veh->m_pVehicle->m_pVehicleInfo
		&& (veh->m_pVehicle->m_pVehicleInfo->weapon[0].linkable == 2|| veh->m_pVehicle->m_pVehicleInfo->weapon[1].linkable == 2) )
	{//weapon is always linked
		drawLink = qtrue;
	}
	else
	{
//MP way:
		//must get sent over network
		if ( cg.predictedVehicleState.vehWeaponsLinked )
		{
			drawLink = qtrue;
		}
//NOTE: below is SP way
/*
		//just cheat it
		if ( veh->gent->m_pVehicle->weaponStatus[0].linked
			|| veh->gent->m_pVehicle->weaponStatus[1].linked )
		{
			drawLink = qtrue;
		}
*/
	}

	if ( cg_drawLink != drawLink )
	{//state changed, play sound
		cg_drawLink = drawLink;
		trap_S_StartSound (NULL, cg.predictedPlayerState.clientNum, CHAN_LOCAL, trap_S_RegisterSound( "sound/vehicles/common/linkweaps.wav" ) );
	}

	if ( drawLink )
	{
		itemDef_t	*item;

		item = Menu_FindItemByName( (menuDef_t	*) menuHUD, "weaponslinked");

		if (item)
		{
			trap_R_SetColor( colorTable[CT_CYAN] );

				CG_OBPDrawVehicleHudPic(menuHUD, 
				item->window.rect.x, 
				item->window.rect.y, 
				item->window.rect.w, 
				item->window.rect.h, 
				cgs.media.whiteShader);	
		}
	}
}

void CG_DrawVehicleSpeed( const menuDef_t	*menuHUD, const centity_t *veh )
{
	int i;
	char itemName[64];
	float inc, currValue,maxSpeed;
	vec4_t		calcColor;
	itemDef_t	*item;

	item = Menu_FindItemByName((menuDef_t *) menuHUD, "speedbackground");

	if (item)
	{
		trap_R_SetColor( item->window.foreColor );
		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );
	}

	maxSpeed = veh->m_pVehicle->m_pVehicleInfo->speedMax;
	currValue = cg.predictedVehicleState.speed;


	// Print all the tics of the shield graphic
	// Look at the amount of health left and show only as much of the graphic as there is health.
	// Use alpha to fade out partial section of health
	inc = (float) maxSpeed / MAX_VHUD_SPEED_TICS;
	for (i=1;i<=MAX_VHUD_SPEED_TICS;i++)
	{
		Com_sprintf( itemName, sizeof(itemName), "speed_tic%d",	i );

		item = Menu_FindItemByName((menuDef_t *)menuHUD, itemName);

		if (!item)
		{
			continue;
		}

		if ( cg.time > veh->m_pVehicle->m_iTurboTime )
		{
			memcpy(calcColor, item->window.foreColor, sizeof(vec4_t));
		}
		else	// In turbo mode
		{
			if (cg.VHUDFlashTime < cg.time)	
			{
				cg.VHUDFlashTime = cg.time + 200;
				if (cg.VHUDTurboFlag)
				{
					cg.VHUDTurboFlag = qfalse;
				}
				else
				{
					cg.VHUDTurboFlag = qtrue;
				}
			}

			if (cg.VHUDTurboFlag)
			{
				memcpy(calcColor, colorTable[CT_LTRED1], sizeof(vec4_t));
			}
			else
			{
				memcpy(calcColor, item->window.foreColor, sizeof(vec4_t));
			}  
		}


		if (currValue <= 0)	// don't show tic
		{
			break;
		}
		else if (currValue < inc)	// partial tic (alpha it out)
		{
			float percent = currValue / inc;
			calcColor[3] *= percent;		// Fade it out
		}

		trap_R_SetColor( calcColor);

		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );

		currValue -= inc;
	}
}

void CG_DrawVehicleArmor( const menuDef_t *menuHUD, const centity_t *veh )
{
	int			i;
	vec4_t		calcColor;
	char		itemName[64];
	float		inc, currValue,maxArmor;
	itemDef_t	*item;

	maxArmor = veh->m_pVehicle->m_pVehicleInfo->armor;
	currValue = cg.predictedVehicleState.stats[STAT_HEALTH];

	item = Menu_FindItemByName( (menuDef_t	*) menuHUD, "shieldbackground");

	if (item)
	{
		trap_R_SetColor( item->window.foreColor );
		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );
	}


	// Print all the tics of the shield graphic
	// Look at the amount of health left and show only as much of the graphic as there is health.
	// Use alpha to fade out partial section of health
	inc = (float) maxArmor / MAX_VHUD_SHIELD_TICS;
	for (i=1;i <= MAX_VHUD_SHIELD_TICS;i++)
	{
		Com_sprintf( itemName, sizeof(itemName), "shield_tic%d",	i );

		item = Menu_FindItemByName((menuDef_t	*) menuHUD, itemName);

		if (!item)
		{
			continue;
		}


		memcpy(calcColor, item->window.foreColor, sizeof(vec4_t));

		if (currValue <= 0)	// don't show tic
		{
			break;
		}
		else if (currValue < inc)	// partial tic (alpha it out)
		{
			float percent = currValue / inc;
			calcColor[3] *= percent;		// Fade it out
		}

		trap_R_SetColor( calcColor);

		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );

		currValue -= inc;
	}
}

/* The damage panel is shared with our own vehicle instruments. Only the
 * tracked target panel uses the independent target-health/armor settings. */
static qboolean CG_OBPIsTargetVehicleHud(const menuDef_t *menuHUD)
{
    return menuHUD && menuHUD->window.name &&
        !Q_stricmp(menuHUD->window.name, "enemyvehicledamagehud");
}

enum
{
	VEH_DAMAGE_FRONT=0,
	VEH_DAMAGE_BACK,
	VEH_DAMAGE_LEFT,
	VEH_DAMAGE_RIGHT,
};

typedef struct 
{
	char	*itemName;
	short	heavyDamage;
	short	lightDamage;
} veh_damage_t;

veh_damage_t vehDamageData[4] = 
{
{"vehicle_front",SHIPSURF_DAMAGE_FRONT_HEAVY,SHIPSURF_DAMAGE_FRONT_LIGHT},
{"vehicle_back",SHIPSURF_DAMAGE_BACK_HEAVY,SHIPSURF_DAMAGE_BACK_LIGHT},
{"vehicle_left",SHIPSURF_DAMAGE_LEFT_HEAVY,SHIPSURF_DAMAGE_LEFT_LIGHT},
{"vehicle_right",SHIPSURF_DAMAGE_RIGHT_HEAVY,SHIPSURF_DAMAGE_RIGHT_LIGHT},
};

// Draw health graphic for given part of vehicle
void CG_DrawVehicleDamage(const centity_t *veh,int brokenLimbs,const menuDef_t	*menuHUD,float alpha,int index)
{
	if (CG_OBPIsTargetVehicleHud(menuHUD) && !cg_drawTargetHealth.integer) return;
	itemDef_t		*item;
	int				colorI;
	vec4_t			color;
	int				graphicHandle=0;

	item = Menu_FindItemByName((menuDef_t *)menuHUD, vehDamageData[index].itemName);
	if (item)
	{
		if (brokenLimbs & (1<<vehDamageData[index].heavyDamage))
		{
			colorI = CT_RED;
			if (brokenLimbs & (1<<vehDamageData[index].lightDamage))
			{
				colorI = CT_DKGREY;
			}
		}
		else if (brokenLimbs & (1<<vehDamageData[index].lightDamage))
		{
			colorI = CT_YELLOW;
		}
		else
		{
			colorI = CT_GREEN;
		}

		VectorCopy4 ( colorTable[colorI], color );
		color[3] = alpha;
		trap_R_SetColor( color );

		switch ( index )
		{
			case VEH_DAMAGE_FRONT :
				graphicHandle = veh->m_pVehicle->m_pVehicleInfo->iconFrontHandle;
				break;
			case VEH_DAMAGE_BACK :
				graphicHandle = veh->m_pVehicle->m_pVehicleInfo->iconBackHandle;
				break;
			case VEH_DAMAGE_LEFT :
				graphicHandle = veh->m_pVehicle->m_pVehicleInfo->iconLeftHandle;
				break;
			case VEH_DAMAGE_RIGHT :
				graphicHandle = veh->m_pVehicle->m_pVehicleInfo->iconRightHandle;
				break;
		}

		if (graphicHandle)
		{
			CG_OBPDrawVehicleHudPic(menuHUD, 
				item->window.rect.x, 
				item->window.rect.y, 
				item->window.rect.w, 
				item->window.rect.h, 
				graphicHandle );
		}
	}
}


// Used on both damage indicators :  player vehicle and the vehicle the player is locked on 
void CG_DrawVehicleDamageHUD(const centity_t *veh,int brokenLimbs,float percShields,char *menuName, float alpha)
{
	menuDef_t		*menuHUD;
	itemDef_t		*item;
	vec4_t			color;
	qboolean drawHealth, drawArmor;

	menuHUD = Menus_FindByName(menuName);

	if ( !menuHUD )
	{
		return;
	}

    drawHealth = !CG_OBPIsTargetVehicleHud(menuHUD) || cg_drawTargetHealth.integer;
    drawArmor = !CG_OBPIsTargetVehicleHud(menuHUD) || cg_drawTargetArmor.integer;
    if (!drawHealth && !drawArmor) return;

	item = Menu_FindItemByName(menuHUD, "background");
	if (item)
	{
		if (veh->m_pVehicle->m_pVehicleInfo->dmgIndicBackgroundHandle)
		{
			if ( drawArmor && veh->damageTime > cg.time )
			{//ship shields currently taking damage
				//NOTE: cent->damageAngle can be accessed to get the direction from the ship origin to the impact point (in 3-D space)
				float perc = 1.0f - ((veh->damageTime - cg.time) / 2000.0f/*MIN_SHIELD_TIME*/);
				if ( perc < 0.0f )
				{
					perc = 0.0f;
				}
				else if ( perc > 1.0f )
				{
					perc = 1.0f;
				}
				color[0] = item->window.foreColor[0];//flash red
				color[1] = item->window.foreColor[1]*perc;//fade other colors back in over time
				color[2] = item->window.foreColor[2]*perc;//fade other colors back in over time
				color[3] = item->window.foreColor[3];//always normal alpha
				trap_R_SetColor( color );
			}
			else
			{
				trap_R_SetColor( item->window.foreColor );
			}

			CG_OBPDrawVehicleHudPic(menuHUD, 
				item->window.rect.x, 
				item->window.rect.y, 
				item->window.rect.w, 
				item->window.rect.h, 
				veh->m_pVehicle->m_pVehicleInfo->dmgIndicBackgroundHandle );
		}
	}

	item = Menu_FindItemByName(menuHUD, "outer_frame");
	if (item)
	{
		if (veh->m_pVehicle->m_pVehicleInfo->dmgIndicFrameHandle)
		{
			trap_R_SetColor( item->window.foreColor );
			CG_OBPDrawVehicleHudPic(menuHUD, 
				item->window.rect.x, 
				item->window.rect.y, 
				item->window.rect.w, 
				item->window.rect.h, 
				veh->m_pVehicle->m_pVehicleInfo->dmgIndicFrameHandle );
		}
	}

	item = Menu_FindItemByName(menuHUD, "shields");
	if (item && drawArmor)
	{
		if (veh->m_pVehicle->m_pVehicleInfo->dmgIndicShieldHandle)
		{
			VectorCopy4 ( colorTable[CT_HUD_GREEN], color );
			color[3] = percShields;
			trap_R_SetColor( color );
			CG_OBPDrawVehicleHudPic(menuHUD, 
				item->window.rect.x, 
				item->window.rect.y, 
				item->window.rect.w, 
				item->window.rect.h, 
				veh->m_pVehicle->m_pVehicleInfo->dmgIndicShieldHandle );
		}
	}

	//TODO: if we check nextState.brokenLimbs & prevState.brokenLimbs, we can tell when a damage flag has been added and flash that part of the ship
	//FIXME: when ship explodes, either stop drawing ship or draw all parts black
	if (drawHealth)
	{
		CG_DrawVehicleDamage(veh,brokenLimbs,menuHUD,alpha,VEH_DAMAGE_FRONT);
		CG_DrawVehicleDamage(veh,brokenLimbs,menuHUD,alpha,VEH_DAMAGE_BACK);
		CG_DrawVehicleDamage(veh,brokenLimbs,menuHUD,alpha,VEH_DAMAGE_LEFT);
		CG_DrawVehicleDamage(veh,brokenLimbs,menuHUD,alpha,VEH_DAMAGE_RIGHT);
	}
}

qboolean CG_DrawVehicleHud( const centity_t *cent )
{
	itemDef_t		*item;
	menuDef_t		*menuHUD;
	playerState_t	*ps;
	centity_t		*veh;
	float			shieldPerc,alpha;
	
	menuHUD = Menus_FindByName("swoopvehiclehud");
	if (!menuHUD)
	{
		return qtrue;	// Draw player HUD
	}

	ps = &cg.predictedPlayerState;

	if (!ps || !(ps->m_iVehicleNum))
	{
		return qtrue;	// Draw player HUD
	}
	veh = &cg_entities[ps->m_iVehicleNum];

	if ( !veh )
	{
		return qtrue;	// Draw player HUD
	}

	CG_DrawVehicleTurboRecharge( menuHUD, veh );
	CG_DrawVehicleWeaponsLinked( menuHUD, veh );

	item = Menu_FindItemByName(menuHUD, "leftframe");

	// Draw frame
	if (item)
	{
		trap_R_SetColor( item->window.foreColor );
		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );
	}

	item = Menu_FindItemByName(menuHUD, "rightframe");

	if (item)
	{
		trap_R_SetColor( item->window.foreColor );
		CG_OBPDrawVehicleHudPic(menuHUD, 
			item->window.rect.x, 
			item->window.rect.y, 
			item->window.rect.w, 
			item->window.rect.h, 
			item->window.background );
	}


	CG_DrawVehicleArmor( menuHUD, veh );

	// Get animal hud for speed
//	if (veh->m_pVehicle->m_pVehicleInfo->type == VH_ANIMAL)
//	{
//		menuHUD = Menus_FindByName("tauntaunhud");
//	}
	

	CG_DrawVehicleSpeed( menuHUD, veh );

	// Revert to swoophud
//	if (veh->m_pVehicle->m_pVehicleInfo->type == VH_ANIMAL)
//	{
//		menuHUD = Menus_FindByName("swoopvehiclehud");
//	}

//	if (veh->m_pVehicle->m_pVehicleInfo->type == VH_ANIMAL)
//	{
		shieldPerc = CG_DrawVehicleShields( menuHUD, veh );
//	}

	if (veh->m_pVehicle->m_pVehicleInfo->weapon[0].ID && !veh->m_pVehicle->m_pVehicleInfo->weapon[1].ID)
	{
		CG_DrawVehicleAmmo( menuHUD, veh );
	}
	else if (veh->m_pVehicle->m_pVehicleInfo->weapon[0].ID && veh->m_pVehicle->m_pVehicleInfo->weapon[1].ID)
	{
		CG_DrawVehicleAmmoUpper( menuHUD, veh );
		CG_DrawVehicleAmmoLower( menuHUD, veh );
	}

	// If he's hidden, he must be in a vehicle
	if (veh->m_pVehicle->m_pVehicleInfo->hideRider)
	{
		CG_DrawVehicleDamageHUD(veh,cg.predictedVehicleState.brokenLimbs,shieldPerc,"vehicledamagehud",1.0f);

		// Has he targeted an enemy?
		if (CG_CheckTargetVehicle( &veh, &alpha ) &&
            (cg_drawTargetHealth.integer || cg_drawTargetArmor.integer))
		{
			CG_DrawVehicleDamageHUD(veh,veh->currentState.brokenLimbs,((float)veh->currentState.activeForcePass/10.0f),"enemyvehicledamagehud",alpha);
		}

		return qfalse;	// Don't draw player HUD
	}

	return qtrue;	// Draw player HUD

}

/*
================
CG_DrawStats

================
*/
static void CG_DrawStats( void ) 
{
	centity_t		*cent;
	playerState_t	*ps;
	qboolean		drawHUD = qtrue;
/*	playerState_t	*ps;
	vec3_t			angles;
//	vec3_t		origin;

	if ( cg_drawStatus.integer == 0 ) {
		return;
	}
*/
	cent = &cg_entities[cg.snap->ps.clientNum];
/*	ps = &cg.snap->ps;

	VectorClear( angles );

	// Do start
	if (!cg.interfaceStartupDone)
	{
		CG_InterfaceStartup();
	}

	cgi_UI_MenuPaintAll();*/

	if ( cent )
	{
		ps = &cg.predictedPlayerState;

		if ( (ps->m_iVehicleNum ) )	// In a vehicle???
		{
			drawHUD = CG_DrawVehicleHud( cent );
		}
	}

	if (drawHUD)
	{
		CG_DrawHUD(cent);
	}

	/*CG_DrawArmor(cent);
	CG_DrawHealth(cent);
	CG_DrawAmmo(cent);

	CG_DrawTalk(cent);*/
}

/*
===================
CG_DrawPickupItem
===================
*/
static void CG_DrawPickupItem( void ) {
	int		value;
	float	*fadeColor;

	if (CG_OBPMidTrayHidden()) return;
	value = cg.itemPickup;
	if ( value > 0 && value < bg_numItems && value < MAX_ITEMS && cg_items[value].icon != -1 ) 
	{
		fadeColor = CG_FadeColor( cg.itemPickupTime, 3000 );
		if ( fadeColor ) 
		{
			CG_RegisterItemVisuals( value );
			trap_R_SetColor( fadeColor );
			CG_DrawPic(OBP_HUD_PICKUP_X, OBP_HUD_PICKUP_Y, OBP_HUD_PICKUP_SIZE, OBP_HUD_PICKUP_SIZE, cg_items[value].icon);
			trap_R_SetColor( NULL );
		}
	}
}

/*
================
CG_DrawTeamBackground

================
*/
void CG_DrawTeamBackground( int x, int y, int w, int h, float alpha, int team )
{
	vec4_t		hcolor;

	hcolor[3] = alpha;
	if ( team == TEAM_RED ) {
		hcolor[0] = 1;
		hcolor[1] = .2f;
		hcolor[2] = .2f;
	} else if ( team == TEAM_BLUE ) {
		hcolor[0] = .2f;
		hcolor[1] = .2f;
		hcolor[2] = 1;
	} else {
		return;
	}
//	trap_R_SetColor( hcolor );

	CG_FillRect ( x, y, w, h, hcolor );
//	CG_DrawPic( x, y, w, h, cgs.media.teamStatusBar );
	trap_R_SetColor( NULL );
}


/*
===========================================================================================

  UPPER RIGHT CORNER

===========================================================================================
*/

/*
================
CG_DrawMiniScoreboard
================
*/
/* Shared R6 data tier and reserved row pitch, including the drop shadow
 * before the radar's fixed five-unit gap. */
static float CG_OBPScoreRowHeight(void)
{
    return OBP_HUD_LINE_PITCH;
}


static float CG_OBPScoreTextScale(const char *text)
{
    (void)text;
    return CG_HudTextScale();
}



/* One consistent score style, matching the original team-score text. */
static float CG_OBPDrawTopScoreRow(float y, const char *text, qboolean completeTotals)
{
    char compact[128];
    const char *displayText = text;
    const float scale = CG_HudTextScale();
    if (completeTotals && CG_OBPTextPaintWidth(text, scale, FONT_SMALL) > OBP_HUD_SCORE_WIDTH) {
        Com_sprintf(compact, sizeof(compact), "^1[%s]^7 / ^4[%s]^7",
            cgs.scores1 == SCORE_NOT_PRESENT ? "-" : va("%i", cgs.scores1),
            cgs.scores2 == SCORE_NOT_PRESENT ? "-" : va("%i", cgs.scores2));
        displayText = compact;
    }
    CG_OBPDrawTopAlignedRightText(SCREEN_WIDTH - OBP_HUD_RIGHT_MARGIN, y,
        OBP_HUD_SCORE_WIDTH, displayText, scale, FONT_SMALL);
    return y + OBP_HUD_TEXT_HEIGHT;
}


static float CG_DrawMiniScoreboard(void)
{
	char primary[512] = "";
	char secondary[512] = "";
	char leader[256];
	int opponent = -1;
	char rows[OBP_HUD_SCORE_MAX_ROWS][512];
	float rowHeight, bottom, y;
	qboolean firstRowIsTeamScore = qfalse;
	int count = 0, i;

	if (!cg.snap) return OBP_HUD_SCORE_TOP;

	if (cg_drawScores.integer && cgs.gametype != GT_SINGLEPLAYER &&
		BG_IsTeamGametype(cgs.gametype) && cgs.gametype != GT_SIEGE)
	{
		Com_sprintf(primary, sizeof(primary), "%s: %s  %s: %s",
			CG_GetStringEdString("MP_INGAME", "RED"),
			cgs.scores1 == SCORE_NOT_PRESENT ? "-" : va("%i", cgs.scores1),
			CG_GetStringEdString("MP_INGAME", "BLUE"),
			cgs.scores2 == SCORE_NOT_PRESENT ? "-" : va("%i", cgs.scores2));
		Q_strncpyz(rows[count++], primary, sizeof(rows[0]));
		firstRowIsTeamScore = qtrue;
	}

	/* Preserve the old personal-score HUD visibility. */
	if (cg_drawStatus.integer && cg.predictedPlayerState.pm_type != PM_SPECTATOR &&
		cg.snap->ps.stats[STAT_HEALTH] > 0)
	{
		Com_sprintf(secondary, sizeof(secondary), "%s: %i",
			CG_GetStringEdString("MP_INGAME", "SCORE"), cg.snap->ps.persistant[PERS_SCORE]);
		if (cgs.gametype == GT_DUEL)
			Q_strcat(secondary, sizeof(secondary), va("/%i", cgs.fraglimit));
	}

	if (cg_drawEnemyInfo.integer && cg.predictedPlayerState.stats[STAT_HEALTH] > 0 &&
		cgs.gametype != GT_SINGLEPLAYER && cgs.gametype != GT_POWERDUEL)
	{
		if (cgs.gametype != GT_JEDIMASTER && !cg.snap->ps.duelInProgress &&
			!(cgs.gametype == GT_DUEL && cgs.clientinfo[cg.snap->ps.clientNum].team != TEAM_SPECTATOR) &&
			cgs.duelWinner >= 0 && cgs.duelWinner < MAX_CLIENTS)
		{
            /* Keep the score before a possibly long name; all result rows
             * belong to the same top-right header above the radar. */
            Com_sprintf(leader, sizeof(leader), "%s: %s  %s^7",
                CG_GetStringEdString("MP_INGAME", "LEADER"),
                cgs.scores1 == SCORE_NOT_PRESENT ? "-" : va("%i", cgs.scores1),
                cgs.clientinfo[cgs.duelWinner].name);
			Q_strncpyz(rows[count++], leader, sizeof(rows[0]));
		}
		/* Opponent scores share the top-right score block. */
		if (cgs.gametype == GT_DUEL && cgs.clientinfo[cg.snap->ps.clientNum].team != TEAM_SPECTATOR)
		{
			if (cg.snap->ps.duelInProgress) opponent = cg.snap->ps.duelIndex;
			else if (cg.snap->ps.clientNum == cgs.duelist1) opponent = cgs.duelist2;
			else if (cg.snap->ps.clientNum == cgs.duelist2 || cg.snap->ps.clientNum == cgs.duelist3)
				opponent = cgs.duelist1;
			if (opponent >= 0 && opponent < MAX_CLIENTS)
			{
				Com_sprintf(primary, sizeof(primary), "%s^7: %i/%i",
					cgs.clientinfo[opponent].name, cgs.clientinfo[opponent].score, cgs.fraglimit);
				Q_strncpyz(rows[count++], primary, sizeof(rows[0]));
			}
		}
	}

	if (secondary[0])
	{
		Q_strncpyz(rows[count++], secondary, sizeof(rows[0]));
	}
	if (!count) return OBP_HUD_SCORE_TOP;
	rowHeight = CG_OBPScoreRowHeight();
	/* The full header reserves three data rows; the radar begins below it. Keep both anchors independent of the current row count. */
	y = bottom = OBP_HUD_SCORE_TOP;
	for (i = 0; i < count; ++i) {
		float rowBottom = CG_OBPDrawTopScoreRow(y + i * rowHeight, rows[i],
			i == 0 && firstRowIsTeamScore);
		if (rowBottom > bottom) bottom = rowBottom;
	}
	return bottom;
}

/*
================
CG_DrawEnemyInfo
================
*/
static float CG_DrawEnemyInfo(float y, float right)
{
    const char *title;
    int clientNum;
    float width = right - OBP_HUD_DIAG_LEFT;
    float bottom = cg_lagometer.integer && !cgs.localServer ?
        OBP_HUD_GRAPH_Y - OBP_HUD_MARGIN : OBP_HUD_DIAG_BOTTOM;
    if (!cg.snap || !cg_drawEnemyInfo.integer || cg.scoreBoardShowing ||
        cg.predictedPlayerState.stats[STAT_HEALTH] <= 0 || cgs.gametype == GT_POWERDUEL ||
        y + OBP_HUD_TEXT_HEIGHT > bottom) return y;
    if (cgs.gametype == GT_JEDIMASTER) {
        title = CG_GetStringEdString("MP_INGAME", "MASTERY7");
        clientNum = cgs.jediMaster;
        if (clientNum < 0) {
            if (y + OBP_HUD_STATUS_ICON_SIZE + OBP_HUD_MARGIN + OBP_HUD_TEXT_HEIGHT <= bottom) {
                CG_DrawPic(right - OBP_HUD_STATUS_ICON_SIZE, y,
                    OBP_HUD_STATUS_ICON_SIZE, OBP_HUD_STATUS_ICON_SIZE, cgs.media.weaponIcons[WP_SABER]);
                y += OBP_HUD_STATUS_ICON_SIZE + OBP_HUD_MARGIN;
            }
            CG_OBPDrawBoundedText(OBP_HUD_DIAG_LEFT, y, width, OBP_HUD_TEXT_HEIGHT,
                CG_GetStringEdString("MP_INGAME", "GET_SABER"), CG_HudTextScale(), FONT_SMALL, colorWhite, qfalse);
            return y + OBP_HUD_LINE_PITCH;
        }
    } else if (cg.snap->ps.duelInProgress) {
        title = CG_GetStringEdString("MP_INGAME", "DUELING");
        clientNum = cg.snap->ps.duelIndex;
    } else if (cgs.gametype == GT_DUEL && cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR) {
        title = CG_GetStringEdString("MP_INGAME", "DUELING");
        if (cg.snap->ps.clientNum == cgs.duelist1) clientNum = cgs.duelist2;
        else if (cg.snap->ps.clientNum == cgs.duelist2 || cg.snap->ps.clientNum == cgs.duelist3) clientNum = cgs.duelist1;
        else return y;
    } else return y;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS) return y;
    CG_OBPDrawBoundedText(OBP_HUD_DIAG_LEFT, y, width, OBP_HUD_TEXT_HEIGHT,
        va("%s: %s", title, cgs.clientinfo[clientNum].name), CG_HudTextScale(), FONT_SMALL, colorWhite, qfalse);
    y += OBP_HUD_LINE_PITCH;
    if (cg_drawTargetHealth.integer && cgs.showDuelHealths >= 2 && y + 8.0f <= bottom) {
        if (cgs.duelist1 == clientNum) CG_DrawDuelistHealth(right - 64, y, 64, 8, 1);
        else if (cgs.duelist2 == clientNum) CG_DrawDuelistHealth(right - 64, y, 64, 8, 2);
        y += 8.0f + OBP_HUD_MARGIN;
    }
    return y;
}


/*
==================
CG_DrawSnapshot
==================
*/
static float CG_DrawSnapshot(float y, float right)
{
    const char *labels[3] = {OBP_LocalText("OBP_RUNTIME_TIME_336074805F", "time"), OBP_LocalText("OBP_RUNTIME_SNAP_1C27324F01", "snap"), OBP_LocalText("OBP_RUNTIME_CMD_04DC5B2136", "cmd")};
    int values[3], i;
    float bottom = cg_lagometer.integer && !cgs.localServer ?
        OBP_HUD_GRAPH_Y - OBP_HUD_MARGIN : OBP_HUD_DIAG_BOTTOM;
    values[0] = cg.snap->serverTime;
    values[1] = cg.latestSnapshotNum;
    values[2] = cgs.serverCommandSequence;
    for (i = 0; i < 3 && y + OBP_HUD_TEXT_HEIGHT <= bottom; ++i) {
        CG_OBPDrawBoundedText(OBP_HUD_DIAG_LEFT, y, right - OBP_HUD_DIAG_LEFT,
            OBP_HUD_TEXT_HEIGHT, va("%s:%i", labels[i], values[i]), CG_HudTextScale(), FONT_SMALL, colorWhite, qfalse);
        y += OBP_HUD_LINE_PITCH;
    }
    return y;
}


/*
==================
CG_DrawFPS
==================
*/
#define	FPS_FRAMES	16
static float CG_DrawFPS( float y, float right ) {
	char		*s;
	static unsigned short previousTimes[FPS_FRAMES];
	static unsigned short index;
	static int	previous, lastupdate;
	int		t, i, fps, total;
	unsigned short frameTime;


	// don't use serverTime, because that will be drifting to
	// correct for internet lag changes, timescales, timedemos, etc
	t = trap_Milliseconds();
	frameTime = t - previous;
	previous = t;
	if (t - lastupdate > 50)	//don't sample faster than this
	{
		lastupdate = t;
		previousTimes[index % FPS_FRAMES] = frameTime;
		index++;
	}
	// average multiple frames together to smooth changes out a bit
	total = 0;
	for ( i = 0 ; i < FPS_FRAMES ; i++ ) {
		total += previousTimes[i];
	}
	if ( !total ) {
		total = 1;
	}
	fps = 1000 * FPS_FRAMES / total;

	s = va( "%ifps", fps );

	CG_OBPDrawTopAlignedRightText(right, y, OBP_HUD_FPS_WIDTH, s, CG_OBPScoreTextScale(s), FONT_MEDIUM);

	return y + CG_OBPScoreRowHeight();
}

// nmckenzie: DUEL_HEALTH
#define MAX_HEALTH_FOR_IFACE	100
void CG_DrawHealthBarRough (float x, float y, int width, int height, float ratio, const float *color1, const float *color2)
{
	if (!cg_drawTargetHealth.integer) return;
	float midpoint, remainder;
	float color3[4] = {1, 0, 0, .7f};

	midpoint = width * ratio - 1;
	remainder = width - midpoint;
	color3[0] = color1[0] * 0.5f;

	assert(!(height%4));//this won't line up otherwise.
	CG_DrawRect(x + 1,			y + height/2-1,  midpoint,	1,	   height/4+1,  color1);	// creme-y filling.
	CG_DrawRect(x + midpoint,	y + height/2-1,  remainder,	1,	   height/4+1,  color3);	// used-up-ness.
	CG_DrawRect(x,				y,				 width,		height, 1,			color2);	// hard crispy shell
}

void CG_DrawDuelistHealth ( float x, float y, float w, float h, int duelist )
{
	if (!cg_drawTargetHealth.integer) return;
	float	duelHealthColor[4] = {1, 0, 0, 0.7f};
	float	healthSrc = 0.0f;
	float	ratio;

	if ( duelist == 1 )
	{
		healthSrc = cgs.duelist1health;
	}
	else if (duelist == 2 )
	{
		healthSrc = cgs.duelist2health;
	}

	ratio = healthSrc / MAX_HEALTH_FOR_IFACE;
	if ( ratio > 1.0f )
	{
		ratio = 1.0f;
	}
	if ( ratio < 0.0f )
	{
		ratio = 0.0f;
	}
	duelHealthColor[0] = (ratio * 0.2f) + 0.5f;

	CG_DrawHealthBarRough (x, y, w, h, ratio, duelHealthColor, colorTable[CT_WHITE]);	// new art for this?  I'm not crazy about how this looks.
}

/*
=====================
CG_DrawRadar
=====================
*/
//#define RADAR_RANGE				2500
float	cg_radarRange = 2500.0f;

#define RADAR_CHAT_DURATION		6000
static int radarLockSoundDebounceTime = 0;
static int impactSoundDebounceTime = 0;
#define	RADAR_MISSILE_RANGE					3000.0f
#define	RADAR_ASTEROID_RANGE				10000.0f
#define	RADAR_MIN_ASTEROID_SURF_WARN_DIST	1200.0f

/* The button controls visibility, not ownership. Siege classes grant radar
 * through SK_RADAR, published by the server in STAT_RADAR_LEVEL. */
static qboolean CG_RadarAvailable(void)
{
 if (!cg.snap || !cg_drawRadar.integer) return qfalse;
 if (cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR &&
     !(cg.snap->ps.pm_flags & PMF_FOLLOW)) return qfalse;
 return cgs.gametype == GT_HOLOCRON ||
        cg.snap->ps.stats[STAT_RADAR_LEVEL] > 0;
}

static const float cg_radarSkillRange[4] = { 1, 256, 512, 1024 };

static int CG_RadarSkillLevel(void)
{
	return cgs.gametype == GT_HOLOCRON ? 2 :
		Com_Clampi(0, 3, cg.snap->ps.stats[STAT_RADAR_LEVEL]);
}

/* Called after CG_Player collects the character for this frame's radar. */
qboolean CG_RadarRevealsFaction(const centity_t *cent)
{
	int i;
	if (!CG_RadarAvailable() || CG_RadarSkillLevel() != 3 ||
		!cgs.clientinfo[cg.snap->ps.clientNum].infoValid ||
		DistanceSquared(cent->lerpOrigin, cg.snap->ps.origin) >
			cg_radarSkillRange[3] * cg_radarSkillRange[3])
		return qfalse;

	for (i = 0; i < cg.radarEntityCount; ++i) {
		if (cg.radarEntities[i] == cent->currentState.number)
			return qtrue;
	}
	return qfalse;
}

/* Keep contacts inside the visible radar artwork when the radar is against
 * the screen margin. This changes only their painted position at the rim. */
static void CG_OBPClampRadarPoint(float radarY, float halfWidth, float halfHeight,
    float *x, float *y)
{
    const float left = RADAR_X + RADAR_ART_INSET;
    const float right = RADAR_X + 2.0f * RADAR_RADIUS - RADAR_ART_INSET;
    const float top = radarY + RADAR_ART_INSET;
    const float bottom = radarY + 2.0f * RADAR_RADIUS - RADAR_ART_INSET;
    if (*x < left + halfWidth) *x = left + halfWidth;
    if (*x > right - halfWidth) *x = right - halfWidth;
    if (*y < top + halfHeight) *y = top + halfHeight;
    if (*y > bottom - halfHeight) *y = bottom - halfHeight;
}

static void CG_OBPDrawRadarPic(float radarY, float x, float y,
    float size, qhandle_t shader)
{
    float half = size * 0.5f;
    x += half; y += half;
    CG_OBPClampRadarPoint(radarY, half, half, &x, &y);
    CG_DrawPic(x - half, y - half, size, size, shader);
}

static void CG_OBPDrawRadarBox(float radarY, float x, float y,
    float size, float stroke, const float *color)
{
    float half = size * 0.5f;
    x += half; y += half;
    CG_OBPClampRadarPoint(radarY, half, half, &x, &y);
    if (stroke > 0.0f) {
        /* These bounds and strokes use virtual HUD units. The legacy generic
         * rectangle helper scales strokes again and can overrun small icons. */
        if (stroke > half) stroke = half;
        trap_R_SetColor(color);
        CG_DrawPic(x - half, y - half, size, stroke, cgs.media.whiteShader);
        CG_DrawPic(x - half, y + half - stroke, size, stroke, cgs.media.whiteShader);
        CG_DrawPic(x - half, y - half + stroke, stroke, size - 2.0f * stroke, cgs.media.whiteShader);
        CG_DrawPic(x + half - stroke, y - half + stroke, stroke, size - 2.0f * stroke, cgs.media.whiteShader);
        trap_R_SetColor(NULL);
    } else {
        CG_FillRect(x - half, y - half, size, size, color);
    }
}

static void CG_OBPDrawRadarArrow(float radarY, float x, float y,
    float width, float height, float angle, qhandle_t shader)
{
    /* Half the diagonal bounds the arrow at every rotation. */
    float half = 0.5f * sqrtf(width * width + height * height);
    CG_OBPClampRadarPoint(radarY, half, half, &x, &y);
    CG_DrawRotatePic2(x, y, width, height, angle, shader);
}

float CG_DrawRadar ( float y )
{
	vec4_t			color;
	vec4_t			teamColor;
	float			arrow_w;
	float			arrow_h;
	clientInfo_t	*cl;
	clientInfo_t	*local;
	int				i;
	float			arrowBaseScale;
	float			zScale;
	int				xOffset = 0;
	int radarLevel;
	float radarRange;

	if (CG_AutoMapHudActive() || !CG_RadarAvailable())
	{
		return y;
	}

	/* Availability and the user toggle are checked before drawing anything. */
	radarLevel = CG_RadarSkillLevel();
	radarRange = cg_radarSkillRange[radarLevel] / 0.8f;

	local = &cgs.clientinfo[ cg.snap->ps.clientNum ];
	if ( !local->infoValid )
	{
		return y;
	}

	// Draw the radar background image
	color[0] = color[1] = color[2] = 1.0f;
	color[3] = 0.6f;
	trap_R_SetColor ( color );
	CG_DrawPic( RADAR_X + xOffset, y, RADAR_RADIUS*2, RADAR_RADIUS*2, cgs.media.radarShader );


	//Always green for your own team.
	VectorCopy ( g_color_table[ColorIndex(COLOR_GREEN)], teamColor );
	teamColor[3] = 1.0f;

	// Draw all of the radar entities.  Draw them backwards so players are drawn last
	for ( i = cg.radarEntityCount -1 ; i >= 0 ; i-- ) 
	{	
		vec3_t		dirLook;	
		vec3_t		dirPlayer;
		float		angleLook;
		float		anglePlayer;
		float		angle;
		float		distance, actualDist;
		centity_t*	cent;
		qboolean missionMarker, vehicle, legacyWarning;

		cent = &cg_entities[cg.radarEntities[i]];

		missionMarker = (cent->currentState.eFlags & EF_RADAROBJECT) &&
			cent->currentState.eType != ET_PLAYER && cent->currentState.eType != ET_NPC &&
			cent->currentState.eType != ET_MISSILE && cent->currentState.eType != ET_MOVER;
		vehicle = cent->currentState.eType == ET_NPC && cent->currentState.NPC_class == CLASS_VEHICLE;
		legacyWarning = (cgs.gametype == GT_SIEGE && vehicle) ||
			(radarLevel == 3 && (vehicle ||
			(cent->currentState.eType == ET_MOVER && (cent->currentState.eFlags & EF_RADAROBJECT)) ||
			(cent->currentState.eType == ET_MISSILE && cent->currentState.owner >= MAX_CLIENTS &&
			 cent->currentState.owner < MAX_GENTITIES &&
			 cg_entities[cent->currentState.owner].currentState.NPC_class == CLASS_VEHICLE)));
		if (cent->currentState.eFlags & EF_NODRAW) continue;
		if (cent->currentState.eType == ET_NPC && radarLevel < 2 &&
			!(cgs.gametype == GT_SIEGE && vehicle)) continue;
		if ((cent->currentState.eType == ET_MISSILE || cent->currentState.eType == ET_MOVER) && radarLevel < 3) continue;
		if (cent->currentState.eType == ET_PLAYER || cent->currentState.eType == ET_NPC) {
			if (cent->currentState.eFlags & EF_DEAD) continue;
			if (cent->currentState.powerups & (1 << PW_CLOAKED)) continue;
		}
		/* Mission waypoints and full-level vehicle warnings retain Siege behaviour.
		 * Ordinary contacts obey 3D range and L1/L2 line of sight. */
		if (!missionMarker && !legacyWarning) {
			vec3_t scanDelta;
			VectorSubtract(cent->lerpOrigin, cg.snap->ps.origin, scanDelta);
			if (VectorLength(scanDelta) > cg_radarSkillRange[radarLevel]) continue;
			if (radarLevel < 3) {
				trace_t scan;
				vec3_t target;
				VectorCopy(cent->lerpOrigin, target);
				if (cent->currentState.eType == ET_PLAYER || cent->currentState.eType == ET_NPC) target[2] += 24;
				CG_Trace(&scan, cg.refdef.vieworg, NULL, NULL, target,
					cg.snap->ps.clientNum, CONTENTS_SOLID | CONTENTS_OPAQUE);
				if (scan.fraction < 1.0f && scan.entityNum != cent->currentState.number) continue;
			}
		}

		// Get the distances first
		VectorSubtract ( cg.predictedPlayerState.origin, cent->lerpOrigin, dirPlayer );		
		dirPlayer[2] = 0;
		actualDist = distance = VectorNormalize ( dirPlayer );

		if ( distance > radarRange * 0.8f) 
		{
			if ( (cent->currentState.eFlags & EF_RADAROBJECT)//still want to draw the direction
				|| ( cent->currentState.eType==ET_NPC//FIXME: draw last, with players...
					&& cent->currentState.NPC_class == CLASS_VEHICLE 
					&& (cent->currentState.speed > 0 || cgs.gametype == GT_SIEGE) ) )//always draw Siege vehicles
			{ 
				distance = radarRange*0.8f;
			}
			else
			{
				continue;
			}
		}

		distance  = distance / radarRange;
		distance *= RADAR_RADIUS;

		AngleVectors ( cg.predictedPlayerState.viewangles, dirLook, NULL, NULL );

		dirLook[2] = 0;
		anglePlayer = atan2(dirPlayer[0],dirPlayer[1]);		
		VectorNormalize ( dirLook );
		angleLook = atan2(dirLook[0],dirLook[1]);
		angle = angleLook - anglePlayer;

		if (!missionMarker && (cent->currentState.eType == ET_ITEM || cent->currentState.eType == ET_HOLOCRON)) {
			vec4_t pickupColor = { 0.2f, 0.85f, 1.0f, 1.0f };
			CG_OBPDrawRadarBox(y, RADAR_X + RADAR_RADIUS + sin(angle)*distance - 3,
				y + RADAR_RADIUS + cos(angle)*distance - 3, 6, 1, pickupColor);
			continue;
		}
		if (cent->currentState.eType == ET_MISSILE && !legacyWarning) {
			trap_R_SetColor(g_color_table[ColorIndex(COLOR_RED)]);
			CG_OBPDrawRadarPic(y, RADAR_X + RADAR_RADIUS + sin(angle)*distance - 4,
				y + RADAR_RADIUS + cos(angle)*distance - 4, 8, cgs.media.mAutomapRocketIcon);
			continue;
		}
		if (vehicle && (!cent->m_pVehicle || !cent->m_pVehicle->m_pVehicleInfo->radarIconHandle)) {
			vec4_t vehicleColor = { 1.0f, 0.65f, 0.15f, 1.0f };
			CG_OBPDrawRadarBox(y, RADAR_X + RADAR_RADIUS + sin(angle)*distance - 4,
				y + RADAR_RADIUS + cos(angle)*distance - 4, 8, 2, vehicleColor);
			continue;
		}
		if (cent->currentState.eType == ET_NPC && cent->currentState.NPC_class != CLASS_VEHICLE)
		{
			/* Neutral amber distinguishes NPC contacts without inventing a team. */
			vec4_t npcColor = { 1.0f, 0.65f, 0.15f, 1.0f };
			CG_OBPDrawRadarBox(y, RADAR_X + RADAR_RADIUS + sin(angle)*distance - 2,
				y + RADAR_RADIUS + cos(angle)*distance - 2, 4, 0, npcColor);
			continue;
		}

		switch ( cent->currentState.eType )
		{
			default:
				{
					float  x;
					float  ly;
					qhandle_t shader;
					vec4_t    color;

					x = (float)RADAR_X + (float)RADAR_RADIUS + (float)sin (angle) * distance;
					ly = y + (float)RADAR_RADIUS + (float)cos (angle) * distance;

					arrowBaseScale = 9.0f;
					shader = 0;
					zScale = 1.0f;

					//we want to scale the thing up/down based on the relative Z (up/down) positioning
					if (cent->lerpOrigin[2] > cg.predictedPlayerState.origin[2])
					{ //higher, scale up (between 16 and 24)
						float dif = (cent->lerpOrigin[2] - cg.predictedPlayerState.origin[2]);
						
						//max out to 1.5x scale at 512 units above local player's height
						dif /= 1024.0f;
						if (dif > 0.5f)
						{
							dif = 0.5f;
						}
						zScale += dif;
					}
					else if (cent->lerpOrigin[2] < cg.predictedPlayerState.origin[2])
					{ //lower, scale down (between 16 and 8)
						float dif = (cg.predictedPlayerState.origin[2] - cent->lerpOrigin[2]);

						//half scale at 512 units below local player's height
						dif /= 1024.0f;
						if (dif > 0.5f)
						{
							dif = 0.5f;
						}
						zScale -= dif;
					}

					arrowBaseScale *= zScale;

					if (cent->currentState.brokenLimbs)
					{ //slightly misleading to use this value, but don't want to add more to entstate.
						//any ent with brokenLimbs non-0 and on radar is an objective ent.
						//brokenLimbs is literal team value.
						char objState[1024];
						int complete;

						//we only want to draw it if the objective for it is not complete.
						//frame represents objective num.
						trap_Cvar_VariableStringBuffer(va("team%i_objective%i", cent->currentState.brokenLimbs, cent->currentState.frame), objState, 1024);

						complete = atoi(objState);

						if (!complete)
						{
						
							// generic enemy index specifies a shader to use for the radar entity.
							if ( cent->currentState.genericenemyindex > 0 && cent->currentState.genericenemyindex < MAX_ICONS )
							{
								color[0] = color[1] = color[2] = color[3] = 1.0f;
								shader = cgs.gameIcons[cent->currentState.genericenemyindex];
							}
							else
							{
								if (cg.snap &&
									cent->currentState.brokenLimbs == cg.snap->ps.persistant[PERS_TEAM])
								{
									VectorCopy ( g_color_table[ColorIndex(COLOR_RED)], color );
								}
								else
								{
									VectorCopy ( g_color_table[ColorIndex(COLOR_GREEN)], color );
								}

								shader = cgs.media.siegeItemShader;
							}
						}
					}
					else
					{
						color[0] = color[1] = color[2] = color[3] = 1.0f;
						
						// generic enemy index specifies a shader to use for the radar entity.
						if ( cent->currentState.genericenemyindex > 0 && cent->currentState.genericenemyindex < MAX_ICONS )
						{
							shader = cgs.gameIcons[cent->currentState.genericenemyindex];
						}
						else
						{
							shader = cgs.media.siegeItemShader;
						}
					
					}

					if ( shader )
					{
						// Pulse the alpha if time2 is set.  time2 gets set when the entity takes pain
						if ( (cent->currentState.time2 && cg.time - cent->currentState.time2 < 5000) ||
							(cent->currentState.time2 == 0xFFFFFFFF) )
						{								
							if ( (cg.time / 200) & 1 )
							{
								color[3] = 0.1f + 0.9f * (float) (cg.time % 200) / 200.0f;
							}
							else
							{
								color[3] = 1.0f - 0.9f * (float) (cg.time % 200) / 200.0f;
							}					
						}

						trap_R_SetColor ( color );
						CG_OBPDrawRadarPic ( y, x - 4 + xOffset, ly - 4, arrowBaseScale, shader );
					}
				}
				break;

			case ET_NPC://FIXME: draw last, with players...
				if ( cent->currentState.NPC_class == CLASS_VEHICLE )
				{
					if ( cent->m_pVehicle && cent->m_pVehicle->m_pVehicleInfo->radarIconHandle )
					{
						float  x;
						float  ly;
			
						x = (float)RADAR_X + (float)RADAR_RADIUS + (float)sin (angle) * distance;
						ly = y + (float)RADAR_RADIUS + (float)cos (angle) * distance;

						arrowBaseScale = 9.0f;
						zScale = 1.0f;

						//we want to scale the thing up/down based on the relative Z (up/down) positioning
						if (cent->lerpOrigin[2] > cg.predictedPlayerState.origin[2])
						{ //higher, scale up (between 16 and 24)
							float dif = (cent->lerpOrigin[2] - cg.predictedPlayerState.origin[2]);
							
							//max out to 1.5x scale at 512 units above local player's height
							dif /= 4096.0f;
							if (dif > 0.5f)
							{
								dif = 0.5f;
							}
							zScale += dif;
						}
						else if (cent->lerpOrigin[2] < cg.predictedPlayerState.origin[2])
						{ //lower, scale down (between 16 and 8)
							float dif = (cg.predictedPlayerState.origin[2] - cent->lerpOrigin[2]);

							//half scale at 512 units below local player's height
							dif /= 4096.0f;
							if (dif > 0.5f)
							{
								dif = 0.5f;
							}
							zScale -= dif;
						}

						arrowBaseScale *= zScale;

						if ( cent->currentState.m_iVehicleNum //vehicle has a driver
							&& cgs.clientinfo[ cent->currentState.m_iVehicleNum-1 ].infoValid )
						{
							if ( cgs.clientinfo[ cent->currentState.m_iVehicleNum-1 ].team == local->team )
							{
								trap_R_SetColor ( teamColor );
							}
							else
							{
								trap_R_SetColor ( g_color_table[ColorIndex(COLOR_RED)] );
							}
						}
						else
						{
							trap_R_SetColor ( NULL );
						}
						CG_OBPDrawRadarPic ( y, x - 4 + xOffset, ly - 4, arrowBaseScale, cent->m_pVehicle->m_pVehicleInfo->radarIconHandle );
					}
				}
				break; //maybe do something?

			case ET_MOVER:
				if ( cent->currentState.speed//the mover's size, actually
					&& actualDist < (cent->currentState.speed+RADAR_ASTEROID_RANGE)
					&& cg.predictedPlayerState.m_iVehicleNum )
				{//a mover that's close to me and I'm in a vehicle
					qboolean mayImpact = qfalse;
					float surfaceDist = (actualDist-cent->currentState.speed);
					if ( surfaceDist < 0.0f )
					{
						surfaceDist = 0.0f;
					}
					if ( surfaceDist < RADAR_MIN_ASTEROID_SURF_WARN_DIST )
					{//always warn!
						mayImpact = qtrue;
					}
					else
					{//not close enough to always warn, yet, so check its direction
						vec3_t	asteroidPos, myPos, moveDir;
						int		predictTime, timeStep = 500;
						float	newDist;
						for ( predictTime = timeStep; predictTime < 5000; predictTime+=timeStep )
						{
							//asteroid dir, speed, size, + my dir & speed...
							BG_EvaluateTrajectory( &cent->currentState.pos, cg.time+predictTime, asteroidPos );
							//FIXME: I don't think it's calcing "myPos" correctly
							AngleVectors( cg.predictedVehicleState.viewangles, moveDir, NULL, NULL );
							VectorMA( cg.predictedVehicleState.origin, cg.predictedVehicleState.speed*predictTime/1000.0f, moveDir, myPos );
							newDist = Distance( myPos, asteroidPos );
							if ( (newDist-cent->currentState.speed) <= RADAR_MIN_ASTEROID_SURF_WARN_DIST )//200.0f )
							{//heading for an impact within the next 5 seconds
								mayImpact = qtrue;
								break;
							}
						}
					}
					if ( mayImpact )
					{//possible collision
						vec4_t	asteroidColor = {0.5f,0.5f,0.5f,1.0f};
						float  x;
						float  ly;
						float asteroidScale = (cent->currentState.speed/2000.0f);//average asteroid radius?
						if ( actualDist > RADAR_ASTEROID_RANGE )
						{
							actualDist = RADAR_ASTEROID_RANGE;
						}
						distance = (actualDist/RADAR_ASTEROID_RANGE)*RADAR_RADIUS;

						x = (float)RADAR_X + (float)RADAR_RADIUS + (float)sin (angle) * distance;
						ly = y + (float)RADAR_RADIUS + (float)cos (angle) * distance;
						
						if ( asteroidScale > 3.0f )
						{
							asteroidScale = 3.0f;
						}
						else if ( asteroidScale < 0.2f )
						{
							asteroidScale = 0.2f;
						}
						arrowBaseScale = (9.0f*asteroidScale);
						if ( impactSoundDebounceTime < cg.time )
						{
							vec3_t	soundOrg;
							if ( surfaceDist > RADAR_ASTEROID_RANGE*0.66f )
							{
								impactSoundDebounceTime = cg.time + 1000;
							}
							else if ( surfaceDist > RADAR_ASTEROID_RANGE/3.0f )
							{
								impactSoundDebounceTime = cg.time + 400;
							}
							else 
							{
								impactSoundDebounceTime = cg.time + 100;
							}
							VectorMA( cg.refdef.vieworg, -500.0f*(surfaceDist/RADAR_ASTEROID_RANGE), dirPlayer, soundOrg );
							trap_S_StartSound( soundOrg, ENTITYNUM_WORLD, CHAN_AUTO, trap_S_RegisterSound( "sound/vehicles/common/impactalarm.wav" ) );
						}
						//brighten it the closer it is
						if ( surfaceDist > RADAR_ASTEROID_RANGE*0.66f )
						{
							asteroidColor[0] = asteroidColor[1] = asteroidColor[2] = 0.7f;
						}
						else if ( surfaceDist > RADAR_ASTEROID_RANGE/3.0f )
						{
							asteroidColor[0] = asteroidColor[1] = asteroidColor[2] = 0.85f;
						}
						else 
						{
							asteroidColor[0] = asteroidColor[1] = asteroidColor[2] = 1.0f;
						}
						//alpha out the longer it's been since it was considered dangerous
						if ( (cg.time-impactSoundDebounceTime) > 100 )
						{
							asteroidColor[3] = (float)((cg.time-impactSoundDebounceTime)-100)/900.0f;
						}

						trap_R_SetColor ( asteroidColor );
						CG_OBPDrawRadarPic ( y, x - 4 + xOffset, ly - 4, arrowBaseScale, trap_R_RegisterShaderNoMip( "gfx/menus/radar/asteroid" ) );
					}
				}
				break;

			case ET_MISSILE:
				if ( //cent->currentState.weapon == WP_ROCKET_LAUNCHER &&//a rocket
					cent->currentState.owner >= MAX_CLIENTS //belongs to an NPC
					&& cent->currentState.owner < MAX_GENTITIES
					&& cg_entities[cent->currentState.owner].currentState.NPC_class == CLASS_VEHICLE )
				{//a rocket belonging to an NPC, FIXME: only tracking rockets!
					float  x;
					float  ly;
		
					x = (float)RADAR_X + (float)RADAR_RADIUS + (float)sin (angle) * distance;
					ly = y + (float)RADAR_RADIUS + (float)cos (angle) * distance;

					arrowBaseScale = 3.0f;
					if ( cg.predictedPlayerState.m_iVehicleNum )
					{//I'm in a vehicle
						//if it's targetting me, then play an alarm sound if I'm in a vehicle
						if ( cent->currentState.otherEntityNum == cg.predictedPlayerState.clientNum || cent->currentState.otherEntityNum == cg.predictedPlayerState.m_iVehicleNum )
						{
							if ( radarLockSoundDebounceTime < cg.time )
							{
								vec3_t	soundOrg;
								int		alarmSound;
								if ( actualDist > RADAR_MISSILE_RANGE * 0.66f )
								{
									radarLockSoundDebounceTime = cg.time + 1000;
									arrowBaseScale = 3.0f;
									alarmSound = trap_S_RegisterSound( "sound/vehicles/common/lockalarm1.wav" );
								}
								else if ( actualDist > RADAR_MISSILE_RANGE/3.0f )
								{
									radarLockSoundDebounceTime = cg.time + 500;
									arrowBaseScale = 6.0f;
									alarmSound = trap_S_RegisterSound( "sound/vehicles/common/lockalarm2.wav" );
								}
								else
								{
									radarLockSoundDebounceTime = cg.time + 250;
									arrowBaseScale = 9.0f;
									alarmSound = trap_S_RegisterSound( "sound/vehicles/common/lockalarm3.wav" );
								}
								if ( actualDist > RADAR_MISSILE_RANGE )
								{
									actualDist = RADAR_MISSILE_RANGE;
								}
								VectorMA( cg.refdef.vieworg, -500.0f*(actualDist/RADAR_MISSILE_RANGE), dirPlayer, soundOrg );
								trap_S_StartSound( soundOrg, ENTITYNUM_WORLD, CHAN_AUTO, alarmSound );
							}
						}
					}
					zScale = 1.0f;

					//we want to scale the thing up/down based on the relative Z (up/down) positioning
					if (cent->lerpOrigin[2] > cg.predictedPlayerState.origin[2])
					{ //higher, scale up (between 16 and 24)
						float dif = (cent->lerpOrigin[2] - cg.predictedPlayerState.origin[2]);
						
						//max out to 1.5x scale at 512 units above local player's height
						dif /= 1024.0f;
						if (dif > 0.5f)
						{
							dif = 0.5f;
						}
						zScale += dif;
					}
					else if (cent->lerpOrigin[2] < cg.predictedPlayerState.origin[2])
					{ //lower, scale down (between 16 and 8)
						float dif = (cg.predictedPlayerState.origin[2] - cent->lerpOrigin[2]);

						//half scale at 512 units below local player's height
						dif /= 1024.0f;
						if (dif > 0.5f)
						{
							dif = 0.5f;
						}
						zScale -= dif;
					}

					arrowBaseScale *= zScale;

					if ( cent->currentState.owner >= MAX_CLIENTS//missile owned by an NPC
						&& cent->currentState.owner < MAX_GENTITIES
						&& cg_entities[cent->currentState.owner].currentState.NPC_class == CLASS_VEHICLE//NPC is a vehicle
						&& cg_entities[cent->currentState.owner].currentState.m_iVehicleNum > 0
						&& cg_entities[cent->currentState.owner].currentState.m_iVehicleNum <= MAX_CLIENTS//Vehicle has a player driver
						&& cgs.clientinfo[cg_entities[cent->currentState.owner].currentState.m_iVehicleNum-1].infoValid ) //player driver is valid
					{
						cl = &cgs.clientinfo[cg_entities[cent->currentState.owner].currentState.m_iVehicleNum-1];
						if ( cl->team == local->team )
						{
							trap_R_SetColor ( teamColor );
						}
						else
						{
							trap_R_SetColor ( g_color_table[ColorIndex(COLOR_RED)] );
						}
					}
					else
					{
						trap_R_SetColor ( NULL );
					}
					CG_OBPDrawRadarPic ( y, x - 4 + xOffset, ly - 4, arrowBaseScale, cgs.media.mAutomapRocketIcon );
				}
				break;

			case ET_PLAYER:
			{
				vec4_t color;

				cl = &cgs.clientinfo[ cent->currentState.number ];

				// not valid then dont draw it
				if ( !cl->infoValid ) 
				{	
					continue;
				}

				if (BG_IsTeamGametype(cgs.gametype) && cl->team == local->team)
					VectorCopy4(teamColor, color);
				else
					VectorCopy4(g_color_table[ColorIndex(COLOR_RED)], color);

				arrowBaseScale = 16.0f;
				zScale = 1.0f;

				// Pulse the radar icon after a voice message
				if ( cent->vChatTime + 2000 > cg.time )
				{
					float f = (cent->vChatTime + 2000 - cg.time) / 3000.0f;
					arrowBaseScale = 16.0f + 4.0f * f;
					color[0] = teamColor[0] + (1.0f - teamColor[0]) * f;
					color[1] = teamColor[1] + (1.0f - teamColor[1]) * f;
					color[2] = teamColor[2] + (1.0f - teamColor[2]) * f;
				}

				trap_R_SetColor ( color );

				//we want to scale the thing up/down based on the relative Z (up/down) positioning
				if (cent->lerpOrigin[2] > cg.predictedPlayerState.origin[2])
				{ //higher, scale up (between 16 and 32)
					float dif = (cent->lerpOrigin[2] - cg.predictedPlayerState.origin[2]);
					
					//max out to 2x scale at 1024 units above local player's height
					dif /= 1024.0f;
					if (dif > 1.0f)
					{
						dif = 1.0f;
					}
					zScale += dif;
				}
                else if (cent->lerpOrigin[2] < cg.predictedPlayerState.origin[2])
				{ //lower, scale down (between 16 and 8)
					float dif = (cg.predictedPlayerState.origin[2] - cent->lerpOrigin[2]);

					//half scale at 512 units below local player's height
					dif /= 1024.0f;
					if (dif > 0.5f)
					{
						dif = 0.5f;
					}
					zScale -= dif;
				}

				arrowBaseScale *= zScale;

				arrow_w = arrowBaseScale * RADAR_RADIUS / 128;
				arrow_h = arrowBaseScale * RADAR_RADIUS / 128;

				CG_OBPDrawRadarArrow( y, RADAR_X + RADAR_RADIUS + sin (angle) * distance + xOffset,
								   y + RADAR_RADIUS + cos (angle) * distance, 
								   arrow_w, arrow_h, 
								   (360 - cent->lerpAngles[YAW]) + cg.predictedPlayerState.viewangles[YAW], cgs.media.mAutomapPlayerIcon );
				break;
			}
		}
	}

	arrowBaseScale = 16.0f;

	arrow_w = arrowBaseScale * RADAR_RADIUS / 128;
	arrow_h = arrowBaseScale * RADAR_RADIUS / 128;

	trap_R_SetColor ( colorWhite );
	CG_OBPDrawRadarArrow( y, RADAR_X + RADAR_RADIUS + xOffset, y + RADAR_RADIUS, arrow_w, arrow_h, 
					   0, cgs.media.mAutomapPlayerIcon );

	trap_R_SetColor(NULL);
	return y+(RADAR_RADIUS*2);
}

/*
=================
CG_DrawTimer
=================
*/
static float CG_DrawTimer(float y, float right)
{
    int seconds = (cg.time - cgs.levelStartTime) / 1000;
    float bottom = cg_lagometer.integer && !cgs.localServer ?
        OBP_HUD_GRAPH_Y - OBP_HUD_MARGIN : OBP_HUD_DIAG_BOTTOM;
    if (seconds < 0) seconds = 0;
    if (y + OBP_HUD_TEXT_HEIGHT > bottom) return y;
    CG_OBPDrawBoundedText(OBP_HUD_DIAG_LEFT, y, right - OBP_HUD_DIAG_LEFT,
        OBP_HUD_TEXT_HEIGHT, va("%s %i:%02i", CG_GetStringEdString("MP_INGAME", "TIME"),
            seconds / 60, seconds % 60), CG_HudTextScale(), FONT_SMALL, colorWhite, qfalse);
    return y + OBP_HUD_LINE_PITCH;
}



/*
=================
CG_DrawTeamOverlay
=================
*/
extern const char *CG_GetLocationString(const char *loc); //cg_main.c
static float CG_DrawTeamOverlay(float y, qboolean right, qboolean upper)
{
    int clients[8], count = 0, i, j, rows, limit;
    const float x = OBP_HUD_NOTICE_LEFT;
    (void)right; (void)upper;
    if (cgs.gametype == GT_SINGLEPLAYER || !cg.snap ||
        !cg_drawTeamOverlay.integer || cg.scoreBoardShowing) return y;
    if (cg.snap->ps.persistant[PERS_TEAM] != TEAM_RED &&
        cg.snap->ps.persistant[PERS_TEAM] != TEAM_BLUE) return y;
    rows = (int)((OBP_HUD_NOTICE_BOTTOM - y + OBP_HUD_MARGIN) / OBP_HUD_LINE_PITCH);
    if (rows > 8) rows = 8;
    if (rows <= 0) return y;
    limit = numSortedTeamPlayers < TEAM_MAXOVERLAY ? numSortedTeamPlayers : TEAM_MAXOVERLAY;
    for (i = 0; i < limit && count < rows; ++i) {
        int client = sortedTeamPlayers[i];
        if (client >= 0 && client < MAX_CLIENTS && cgs.clientinfo[client].infoValid &&
            cgs.clientinfo[client].team == cg.snap->ps.persistant[PERS_TEAM])
            clients[count++] = client;
    }
    /* Text and badges float over the scene, with no fifth dark panel. */
    trap_R_SetColor(NULL);
    for (i = 0; i < count; ++i) {
        clientInfo_t *ci = &cgs.clientinfo[clients[i]];
        const char *location = NULL;
        qhandle_t badges[PW_NUM_POWERUPS];
        int badgeCount = 0;
        char values[48];
        vec4_t healthColor;
        float rowY = y + i * OBP_HUD_LINE_PITCH;
        if (ci->location >= 0 && ci->location < MAX_LOCATIONS)
            location = CG_GetLocationString(CG_ConfigString(CS_LOCATIONS + ci->location));
        if (!location || !*location) location = "?";
        CG_OBPDrawBoundedText(x, rowY, 115, OBP_HUD_TEXT_HEIGHT,
            ci->name, CG_HudTextScale(), FONT_SMALL, colorWhite, qfalse);
        CG_OBPDrawBoundedText(x + 120, rowY, 45, OBP_HUD_TEXT_HEIGHT,
            location, CG_HudTextScale(), FONT_SMALL, colorWhite, qfalse);
        CG_GetColorForHealth(Com_Clampi(0, 100, ci->health), Com_Clampi(0, 100, ci->armor), healthColor);
        Com_sprintf(values, sizeof(values), "%i/%i", ci->health, ci->armor);
        CG_OBPDrawBoundedText(x + 170, rowY, 73, OBP_HUD_TEXT_HEIGHT,
            values, CG_HudTextScale(), FONT_SMALL, healthColor, qfalse);
        CG_DrawPic(x + 248, rowY, 10, 10,
            ci->curWeapon > WP_NONE && ci->curWeapon < MAX_WEAPONS &&
            cg_weapons[ci->curWeapon].weaponIcon ?
            cg_weapons[ci->curWeapon].weaponIcon : cgs.media.deferShader);
        for (j = 0; j < PW_NUM_POWERUPS; ++j) {
            gitem_t *item;
            if (!(ci->powerups & (1u << j))) continue;
            item = BG_FindItemForPowerup(j);
            if (item && item->icon) badges[badgeCount++] = trap_R_RegisterShader(item->icon);
        }
        /* Four fixed-size badges at a time, keeping5-unit gaps and all text
         * at the common font size even for unusual servers/item tables. */
        if (badgeCount) {
            int page = ((unsigned int)cg.time / 3000u) % ((badgeCount + 3) / 4);
            for (j = 0; j < 4 && page * 4 + j < badgeCount; ++j)
                CG_DrawPic(x + 263 + j * 15, rowY, 10, 10, badges[page * 4 + j]);
        }
    }
    trap_R_SetColor(NULL);
    return y + count * OBP_HUD_LINE_PITCH;
}



static void CG_DrawPowerupIcons(int y, float right)
{
    int powers[PW_NUM_POWERUPS], count = 0, i, page, first;
    (void)y; (void)right;
    if (!cg.snap || CG_OBPMidTrayHidden() || cg.snap->ps.zoomMode ||
        cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR) return;
    for (i = 0; i < PW_NUM_POWERUPS; ++i) {
        /* Carried flags/ysalamiri objectives already occupy the portrait slot. */
        if (i == PW_REDFLAG || i == PW_BLUEFLAG || i == PW_NEUTRALFLAG) continue;
        if (cg.snap->ps.powerups[i] > cg.time && BG_FindItemForPowerup(i))
            powers[count++] = i;
    }
    if (!count) return;
    /* Keep fixed artwork/font dimensions. Unusual extra simultaneous powers
     * page inside the same three slots instead of crossing the holocrons. */
    page = ((unsigned int)cg.time / 3000u) % ((count + 2) / 3);
    first = page * 3;
    trap_R_SetColor(NULL);
    for (i = 0; i < 3 && first + i < count; ++i) {
        int power = powers[first + i];
        gitem_t *item = BG_FindItemForPowerup(power);
        float top = OBP_HUD_POWERUP_TOP + i * OBP_HUD_ICON_PITCH;
        int secondsleft = (cg.snap->ps.powerups[power] - cg.time) / 1000;
        char seconds[32];
        if (!item || !item->icon) continue;
        CG_DrawPic(OBP_HUD_ICON_X, top, OBP_HUD_ICON_SIZE, OBP_HUD_ICON_SIZE,
            trap_R_RegisterShader(item->icon));
        if (secondsleft < 999) {
            float textWidth, textX;
            Com_sprintf(seconds, sizeof(seconds), "%is", secondsleft);
            /* Follow the moved icon, but keep longer countdowns and their
             * shadow at least5 units from the health/armor panel. */
            textWidth = CG_OBPTextPaintWidth(seconds, OBP_HUD_CAPTION_SCALE, FONT_MEDIUM) +
                OBP_HUD_TEXT_SHADOW;
            textX = OBP_HUD_ICON_X + (OBP_HUD_ICON_SIZE - textWidth) * 0.5f;
            if (textX + textWidth > OBP_HUD_POWERUP_RIGHT)
                textX = OBP_HUD_POWERUP_RIGHT - textWidth;
            if (textX < OBP_HUD_POWERUP_LEFT) textX = OBP_HUD_POWERUP_LEFT;
            CG_OBPDrawBoundedText(textX,
                top + OBP_HUD_ICON_SIZE + 3.0f,
                OBP_HUD_POWERUP_RIGHT - textX, OBP_HUD_CAPTION_HEIGHT, seconds,
                OBP_HUD_CAPTION_SCALE, FONT_MEDIUM, colorWhite, qfalse);
        }
    }
    trap_R_SetColor(NULL);
}



/*
=====================
CG_DrawUpperRight

=====================
*/
/* Classic skin portrait, once only, for the player currently being viewed. */
static void CG_DrawSkinPortrait(void)
{
 int client;
 const clientInfo_t *ci;
 if (!cg.snap) return;
 client = cg.snap->ps.clientNum;
 if (client < 0 || client >= MAX_CLIENTS) return;
 ci = &cgs.clientinfo[client];
 if (!ci->infoValid || !ci->modelIcon) return;
 trap_R_SetColor(NULL);
 /* Match the health/armor frame, above it at the resource-panel height. */
 CG_OBPDrawBracketPanel(OBP_HUD_LEFT_MARGIN, OBP_HUD_PORTRAIT_TOP, 89.0f, OBP_HUD_PANEL_HEIGHT);
 trap_R_SetColor(NULL);
 CG_DrawPic(OBP_HUD_LEFT_MARGIN + (89.0f - 80.0f) * 0.5f,
            OBP_HUD_PORTRAIT_TOP + (OBP_HUD_PANEL_HEIGHT - 80.0f) * 0.5f, 80, 80, ci->modelIcon);
 trap_R_SetColor(NULL);
}

static void CG_DrawUpperRight(float y)
{
    trap_R_SetColor(colorWhite);
    if (cg_drawFPS.integer) CG_DrawFPS(OBP_HUD_TOP, OBP_HUD_FPS_RIGHT);
    if (BG_IsTeamGametype(cgs.gametype) && cg_drawTeamOverlay.integer == 1)
        CG_DrawTeamOverlay(CG_OBPNoticeCursor, qfalse, qtrue);
    if (!CG_OBPEngineDiagnostics()) {
        y = OBP_HUD_DIAG_TOP;
        if (cg_drawSnapshot.integer) y = CG_DrawSnapshot(y, OBP_HUD_DIAG_RIGHT);
        if (cg_drawTimer.integer) y = CG_DrawTimer(y, OBP_HUD_DIAG_RIGHT);
        CG_DrawEnemyInfo(y, OBP_HUD_DIAG_RIGHT);
    }
    CG_DrawPowerupIcons(OBP_HUD_POWERUP_TOP, OBP_HUD_POWERUP_RIGHT);
}

/*
===================
CG_DrawReward
===================
*/
#ifdef JK2AWARDS
static void CG_DrawReward( void ) { 
	float	*color;
	int		i, count;
	float	x, y;
	char	buf[32];

	if ( !cg_drawRewards.integer ) {
		return;
	}

	color = CG_FadeColor( cg.rewardTime, REWARD_TIME );
	if ( !color ) {
		if (cg.rewardStack > 0) {
			for(i = 0; i < cg.rewardStack; i++) {
				cg.rewardSound[i] = cg.rewardSound[i+1];
				cg.rewardShader[i] = cg.rewardShader[i+1];
				cg.rewardCount[i] = cg.rewardCount[i+1];
			}
			cg.rewardTime = cg.time;
			cg.rewardStack--;
			color = CG_FadeColor( cg.rewardTime, REWARD_TIME );
			trap_S_StartLocalSound(cg.rewardSound[0], CHAN_ANNOUNCER);
		} else {
			return;
		}
	}

	trap_R_SetColor( color );

	/*
	count = cg.rewardCount[0]/10;				// number of big rewards to draw

	if (count) {
		y = 4;
		x = 320 - count * ICON_SIZE;
		for ( i = 0 ; i < count ; i++ ) {
			CG_DrawPic( x, y, (ICON_SIZE*2)-4, (ICON_SIZE*2)-4, cg.rewardShader[0] );
			x += (ICON_SIZE*2);
		}
	}

	count = cg.rewardCount[0] - count*10;		// number of small rewards to draw
	*/

	if ( cg.rewardCount[0] >= 10 ) {
		y = 56;
		x = 320 - ICON_SIZE/2;
		CG_DrawPic( x, y, ICON_SIZE-4, ICON_SIZE-4, cg.rewardShader[0] );
		Com_sprintf(buf, sizeof(buf), "%d", cg.rewardCount[0]);
		CG_OBPDrawBoundedText(200, y + ICON_SIZE, 240, OBP_HUD_TEXT_HEIGHT,
			buf, OBP_HUD_DATA_SCALE, FONT_MEDIUM, color, qtrue);
	}
	else {

		count = cg.rewardCount[0];

		y = 56;
		x = 320 - count * ICON_SIZE/2;
		for ( i = 0 ; i < count ; i++ ) {
			CG_DrawPic( x, y, ICON_SIZE-4, ICON_SIZE-4, cg.rewardShader[0] );
			x += ICON_SIZE;
		}
	}
	trap_R_SetColor( NULL );
}
#endif


/*
===============================================================================

LAGOMETER

===============================================================================
*/

#define	LAG_SAMPLES		128


typedef struct {
	int		frameSamples[LAG_SAMPLES];
	int		frameCount;
	int		snapshotFlags[LAG_SAMPLES];
	int		snapshotSamples[LAG_SAMPLES];
	int		snapshotCount;
} lagometer_t;

lagometer_t		lagometer;

/*
==============
CG_AddLagometerFrameInfo

Adds the current interpolate / extrapolate bar for this frame
==============
*/
void CG_AddLagometerFrameInfo( void ) {
	int			offset;

	offset = cg.time - cg.latestSnapshotTime;
	lagometer.frameSamples[ lagometer.frameCount & ( LAG_SAMPLES - 1) ] = offset;
	lagometer.frameCount++;
}

/*
==============
CG_AddLagometerSnapshotInfo

Each time a snapshot is received, log its ping time and
the number of snapshots that were dropped before it.

Pass NULL for a dropped packet.
==============
*/
void CG_AddLagometerSnapshotInfo( snapshot_t *snap ) {
	// dropped packet
	if ( !snap ) {
		lagometer.snapshotSamples[ lagometer.snapshotCount & ( LAG_SAMPLES - 1) ] = -1;
		lagometer.snapshotCount++;
		return;
	}

	// add this snapshot's info
	lagometer.snapshotSamples[ lagometer.snapshotCount & ( LAG_SAMPLES - 1) ] = snap->ping;
	lagometer.snapshotFlags[ lagometer.snapshotCount & ( LAG_SAMPLES - 1) ] = snap->snapFlags;
	lagometer.snapshotCount++;
}

/*
==============
CG_DrawDisconnect

Should we draw something differnet for long lag vs no packets?
==============
*/
static void CG_DrawDisconnect(void)
{
    const char *message;
    float top, bottom;
    if (cg.scoreBoardShowing || !cg_obpHudConnectionState || !CG_OBPMessageBounds(&top, &bottom)) return;
    message = CG_GetStringEdString("MP_INGAME", cg_obpHudConnectionState == 2 ?
        "SERVER_CHANGING_MAPS" : "CONNECTION_INTERRUPTED");
    CG_OBPDrawBoundedText(OBP_HUD_MESSAGE_LEFT, top,
        OBP_HUD_MESSAGE_RIGHT - OBP_HUD_MESSAGE_LEFT, OBP_HUD_TEXT_HEIGHT,
        message, CG_HudTextScale(), FONT_SMALL, colorWhite, qtrue);
    top += OBP_HUD_LINE_PITCH;
    if (cg_obpHudConnectionState == 2) {
        if (top + OBP_HUD_TEXT_HEIGHT <= bottom)
            CG_OBPDrawBoundedText(OBP_HUD_MESSAGE_LEFT, top,
                OBP_HUD_MESSAGE_RIGHT - OBP_HUD_MESSAGE_LEFT, OBP_HUD_TEXT_HEIGHT,
                CG_GetStringEdString("MP_INGAME", "PLEASE_WAIT"), CG_HudTextScale(), FONT_SMALL, colorWhite, qtrue);
        return;
    }
    /* Keep the warning readable if a large reticle leaves only one row. */
    if (top + OBP_HUD_ICON_SIZE <= bottom && !((cg.time >> 9) & 1)) {
        trap_R_SetColor(NULL);
        CG_DrawPic(OBP_HUD_SELECT_CENTER - OBP_HUD_ICON_SIZE * 0.5f,
            top, OBP_HUD_ICON_SIZE, OBP_HUD_ICON_SIZE, trap_R_RegisterShader("gfx/2d/net.tga"));
    }
}



#define	MAX_LAGOMETER_PING	900
#define	MAX_LAGOMETER_RANGE	300

/*
==============
CG_DrawLagometer
==============
*/
static void CG_DrawLagometer( void ) {
	int		a, x, y, i;
	float	v;
	float	ax, ay, aw, ah, mid, range;
	int		color;
	float	vscale;

	if (CG_OBPMidTrayHidden() || !cg_lagometer.integer || cgs.localServer || CG_OBPEngineDiagnostics()) {
		CG_DrawDisconnect();
		return;
	}

	//
	// draw the graph
	//
	x = OBP_HUD_LAG_X;
	y = OBP_HUD_LAG_Y;

	trap_R_SetColor( NULL );
	/* Transparent graph traces: no conditional dark panel. */

	ax = x;
	ay = y;
	aw = OBP_HUD_LAG_SIZE;
	ah = OBP_HUD_LAG_SIZE;

	color = -1;
	range = ah / 3;
	mid = ay + range;

	vscale = range / MAX_LAGOMETER_RANGE;

	// draw the frame interpoalte / extrapolate graph
	for ( a = 0 ; a < aw ; a++ ) {
		i = ( lagometer.frameCount - 1 - a ) & (LAG_SAMPLES - 1);
		v = lagometer.frameSamples[i];
		v *= vscale;
		if ( v > 0 ) {
			if ( color != 1 ) {
				color = 1;
				trap_R_SetColor( g_color_table[ColorIndex(COLOR_YELLOW)] );
			}
			if ( v > range ) {
				v = range;
			}
			trap_R_DrawStretchPic ( ax + aw - 1 - a, mid - v, 1, v, 0, 0, 0, 0, cgs.media.whiteShader );
		} else if ( v < 0 ) {
			if ( color != 2 ) {
				color = 2;
				trap_R_SetColor( g_color_table[ColorIndex(COLOR_BLUE)] );
			}
			v = -v;
			if ( v > range ) {
				v = range;
			}
			trap_R_DrawStretchPic( ax + aw - 1 - a, mid, 1, v, 0, 0, 0, 0, cgs.media.whiteShader );
		}
	}

	// draw the snapshot latency / drop graph
	range = ah / 2;
	vscale = range / MAX_LAGOMETER_PING;

	for ( a = 0 ; a < aw ; a++ ) {
		i = ( lagometer.snapshotCount - 1 - a ) & (LAG_SAMPLES - 1);
		v = lagometer.snapshotSamples[i];
		if ( v > 0 ) {
			if ( lagometer.snapshotFlags[i] & SNAPFLAG_RATE_DELAYED ) {
				if ( color != 5 ) {
					color = 5;	// YELLOW for rate delay
					trap_R_SetColor( g_color_table[ColorIndex(COLOR_YELLOW)] );
				}
			} else {
				if ( color != 3 ) {
					color = 3;
					trap_R_SetColor( g_color_table[ColorIndex(COLOR_GREEN)] );
				}
			}
			v = v * vscale;
			if ( v > range ) {
				v = range;
			}
			trap_R_DrawStretchPic( ax + aw - 1 - a, ay + ah - v, 1, v, 0, 0, 0, 0, cgs.media.whiteShader );
		} else if ( v < 0 ) {
			if ( color != 4 ) {
				color = 4;		// RED for dropped snapshots
				trap_R_SetColor( g_color_table[ColorIndex(COLOR_RED)] );
			}
			trap_R_DrawStretchPic( ax + aw - 1 - a, ay + ah - range, 1, range, 0, 0, 0, 0, cgs.media.whiteShader );
		}
	}

	trap_R_SetColor( NULL );

	if ( cg_nopredict.integer || cg_synchronousClients.integer ) {
		CG_OBPDrawBoundedText(ax, ay, aw, 12, OBP_LocalText("OBP_RUNTIME_SNC_03233A2CDF", "snc"), OBP_HUD_CAPTION_SCALE, FONT_MEDIUM, colorWhite, qfalse);
	}

	CG_DrawDisconnect();
}

void CG_DrawSiegeMessage( const char *str, int objectiveScreen )
{
//	if (!( trap_Key_GetCatcher() & KEYCATCH_UI ))
	{
		trap_OpenUIMenu(UIMENU_CLOSEALL);
		trap_Cvar_Set("cg_siegeMessage", str);
		if (objectiveScreen)
		{
			trap_OpenUIMenu(UIMENU_SIEGEOBJECTIVES);
		}
		else
		{
			trap_OpenUIMenu(UIMENU_SIEGEMESSAGE);
		}
	}
}

void CG_DrawSiegeMessageNonMenu( const char *str )
{
	char	text[1024];
	if (str[0]=='@')
	{	
		trap_SP_GetStringTextString(str+1, text, sizeof(text));
		str = text;
	}
	//[Asteroids]	
	CG_CenterPrint(str, SCREEN_HEIGHT * 0.20, BIGCHAR_WIDTH);
	//	CG_CenterPrint(str, SCREEN_HEIGHT * 0.30, BIGCHAR_WIDTH);
	//[/Asteroids]
}

/*
===============================================================================

CENTER PRINTING

===============================================================================
*/


/*
==============
CG_CenterPrint

Called for important messages that should stay in the center of the screen
for a few moments
==============
*/
void CG_CenterPrint(const char *str, int y, int charWidth)
{
    /* Keep complete language/color tokens. Actual displayed line count is
     * computed from font width when the message is drawn. */
    if (!CG_OBPCopyText(cg.centerPrint, sizeof(cg.centerPrint) - 3, str ? str : ""))
        Q_strcat(cg.centerPrint, sizeof(cg.centerPrint), "...");
    cg.centerPrintTime = cg.time;
    cg.centerPrintY = y;
    cg.centerPrintCharWidth = charWidth;
    cg.centerPrintLines = 0;
}


/*
===================
CG_DrawCenterString
===================
*/
#define OBP_CENTER_MAX_LINES 16
#define OBP_CENTER_LINE_BYTES 512

static qboolean CG_OBPCenterMessageActive(void)
{
    return !cg.scoreBoardShowing && cg.centerPrintTime && cg.centerPrint[0] &&
        CG_FadeColor(cg.centerPrintTime, 1000 * cg_centertime.value) != NULL;
}

/* Wrap the actual colored advances, preserving explicit line breaks and the
 * active color across every continuation. All loops advance source tokens or
 * emit a bounded line, including malformed/incomplete language tails. */
static int CG_OBPWrapCenterText(const char *text, float scale,
    char lines[OBP_CENTER_MAX_LINES][OBP_CENTER_LINE_BYTES], int limit,
    qboolean *truncated)
{
    char color[16] = "^7";
    int count = 0;
    qboolean needLine = qtrue;
    const float width = OBP_HUD_MESSAGE_RIGHT - OBP_HUD_MESSAGE_LEFT - 1.0f;

    if (limit > OBP_CENTER_MAX_LINES) limit = OBP_CENTER_MAX_LINES;
    while (needLine && count < limit) {
        char *line = lines[count];
        char breakColor[16];
        const char *breakPoint = NULL;
        int used, breakUsed = 0, visible = 0;
        qboolean explicitBreak = qfalse;
        while (*text == ' ') ++text;
        Q_strncpyz(line, color, OBP_CENTER_LINE_BYTES);
        used = strlen(line);
        while (*text) {
            int colorLength, token;
            if (*text == '\n') { ++text; explicitBreak = qtrue; break; }
            colorLength = Q_ColorStringLength(text);
            token = CG_OBPTextTokenLength(text);
            if (!token) { text += strlen(text); break; }
            if (used + token >= OBP_CENTER_LINE_BYTES) {
                if (visible) break;
                /* A run containing only color changes has no width. */
                Q_strncpyz(line, color, OBP_CENTER_LINE_BYTES);
                used = strlen(line);
            }
            if (colorLength) {
                memcpy(line + used, text, token);
                used += token; line[used] = 0;
                memcpy(color, text, token); color[token] = 0;
                text += token;
                continue;
            }
            if (*text == ' ' && visible) {
                breakPoint = text + 1;
                breakUsed = used;
                Q_strncpyz(breakColor, color, sizeof(breakColor));
            }
            memcpy(line + used, text, token); line[used + token] = 0;
            if (CG_OBPTextPaintWidth(line, scale, FONT_SMALL) > width) {
                if (visible) {
                    if (breakPoint) {
                        text = breakPoint; used = breakUsed;
                        Q_strncpyz(color, breakColor, sizeof(color));
                    }
                    line[used] = 0;
                    break;
                }
                /* An unusually wide replacement glyph still cannot spill. */
                line[used] = 0;
                *truncated = qtrue;
                return count;
            }
            used += token; text += token; ++visible;
        }
        line[used] = 0;
        ++count;
        needLine = *text != 0 || explicitBreak;
    }
    *truncated = needLine;
    return count;
}

static void CG_DrawCenterString(void)
{
    char lines[OBP_CENTER_MAX_LINES][OBP_CENTER_LINE_BYTES];
    float *color;
    const float scale = CG_HudTextScale();
    const float lineHeight = OBP_HUD_LINE_PITCH;
    float totalHeight, y, top, bottom, available;
    int count, i, limit;
    qboolean truncated = qfalse;
    if (cg_obpHudMenuOpen || !CG_OBPCenterMessageActive() || !CG_OBPMessageBounds(&top, &bottom)) return;
    available = bottom - top;
    color = CG_FadeColor(cg.centerPrintTime, 1000 * cg_centertime.value);
    if (!color) return;
    limit = (int)((available + OBP_HUD_MARGIN) / lineHeight);
    count = CG_OBPWrapCenterText(cg.centerPrint, scale, lines, limit, &truncated);
    if (count <= 0) return;
    if (truncated) {
        char tail[OBP_CENTER_LINE_BYTES + 4];
        Com_sprintf(tail, sizeof(tail), "%s...", lines[count - 1]);
        CG_OBPFitText(lines[count - 1], sizeof(lines[0]), tail, scale, FONT_SMALL,
            OBP_HUD_MESSAGE_RIGHT - OBP_HUD_MESSAGE_LEFT - 1.0f);
    }
    cg.centerPrintLines = count;
    totalHeight = (count - 1) * lineHeight + OBP_HUD_TEXT_HEIGHT;
    y = cg.centerPrintY - totalHeight * 0.5f;
    if (y < top) y = top;
    if (y + totalHeight > bottom) y = bottom - totalHeight;
    for (i = 0; i < count; ++i) {
        CG_OBPDrawBoundedText(OBP_HUD_MESSAGE_LEFT, y,
            OBP_HUD_MESSAGE_RIGHT - OBP_HUD_MESSAGE_LEFT, OBP_HUD_TEXT_HEIGHT,
            lines[i], scale, FONT_SMALL, color, qtrue);
        y += lineHeight;
    }
    trap_R_SetColor(NULL);
}





/*
================================================================================

CROSSHAIR

================================================================================
*/

#define HEALTH_WIDTH		50.0f
#define HEALTH_HEIGHT		5.0f

/* Target decorations may follow a projected crosshair close to an edge, but
 * their rectangles must stay clear of the fixed HUD. Vehicle icon grids use
 * the side parts of this space, leaving the narrow central column available. */
static void CG_OBPClampTargetRect(float *x, float *y, float width, float height)
{
    float left = cg.predictedPlayerState.m_iVehicleNum ?
        OBP_HUD_VEHICLE_TARGET_LEFT : OBP_HUD_MESSAGE_LEFT;
    float right = cg.predictedPlayerState.m_iVehicleNum ?
        OBP_HUD_VEHICLE_TARGET_RIGHT : OBP_HUD_ACTIVE_ITEM_LEFT - OBP_HUD_MARGIN;
    float bottom = OBP_HUD_MESSAGE_BOTTOM;
    if (cg_obpSelectionVisible && cg_obpSelectionTop - OBP_HUD_MARGIN < bottom)
        bottom = cg_obpSelectionTop - OBP_HUD_MARGIN;
    if (!(*x >= -1000000.0f && *x <= 1000000.0f)) *x = (left + right - width) * 0.5f;
    if (!(*y >= -1000000.0f && *y <= 1000000.0f)) *y = OBP_HUD_MESSAGE_TOP;
    if (*x < left) *x = left;
    if (*x + width > right) *x = right - width;
    if (*y < OBP_HUD_MESSAGE_TOP) *y = OBP_HUD_MESSAGE_TOP;
    if (*y + height > bottom) *y = bottom - height;
}

//see if we can draw some extra info on this guy based on our class
int CG_DrawSiegeInfo(centity_t *cent, float chX, float chY, float chW, float chH)
{
	if (CG_OBPMidTrayHidden() || !cent || cent->currentState.number < 0 ||
        cent->currentState.number >= MAX_CLIENTS || cent->currentState.weapon < 0 ||
        cent->currentState.weapon >= MAX_WEAPONS) return 0;

	siegeExtended_t *se = &cg_siegeExtendedData[cent->currentState.number];
	clientInfo_t *ci;
	const char *configstring, *v;
	siegeClass_t *siegeClass;
	vec4_t aColor;
	vec4_t bColor;
	vec4_t cColor;
	float x;
	float y;
	float percent;
	int ammoMax;
	int rows = cg_drawTargetHealth.integer ? 2 : 1;

	assert(cent->currentState.number < MAX_CLIENTS);

	if (se->lastUpdated > cg.time)
	{ //strange, shouldn't happen
		return 0;
	}
	
	if ((cg.time - se->lastUpdated) > 10000)
	{ //if you haven't received a status update on this guy in 10 seconds, forget about it
		return 0;
	}

	if (cent->currentState.eFlags & EF_DEAD)
	{ //he's dead, don't display info on him
		return 0;
	}

	if (cent->currentState.weapon != se->weapon)
	{ //data is invalidated until it syncs back again
		return 0;
	}

	ci = &cgs.clientinfo[cent->currentState.number];
	if (ci->team != cg.predictedPlayerState.persistant[PERS_TEAM])
	{ //not on the same team
		return 0;
	}

	configstring = CG_ConfigString( cg.predictedPlayerState.clientNum + CS_PLAYERS );
	v = Info_ValueForKey( configstring, "siegeclass" );

	if (!v || !v[0])
	{ //don't have siege class in info?
		return 0;
	}

	siegeClass = BG_SiegeFindClassByName(v);

	if (!siegeClass)
	{ //invalid
		return 0;
	}

    if (!(siegeClass->classflags & (1<<CFL_STATVIEWER)))
	{ //doesn't really have the ability to see others' stats
		return 0;
	}

	x = chX+((chW/2)-(HEALTH_WIDTH/2));
	y = (chY+chH) + 8.0f;
	CG_OBPClampTargetRect(&x, &y, HEALTH_WIDTH,
        HEALTH_HEIGHT * rows + OBP_HUD_MARGIN * (rows - 1));
	if (cg_drawTargetHealth.integer)
	{
		percent = se->maxhealth > 0 ? CG_OBPClamp01((float)se->health / se->maxhealth) * HEALTH_WIDTH : 0.0f;

		//color of the bar
		aColor[0] = 0.0f;
		aColor[1] = 1.0f;
		aColor[2] = 0.0f;
		aColor[3] = 0.4f;

		//color of the border
		bColor[0] = 0.0f;
		bColor[1] = 0.0f;
		bColor[2] = 0.0f;
		bColor[3] = 0.3f;

		//color of greyed out "missing health"
		cColor[0] = 0.5f;
		cColor[1] = 0.5f;
		cColor[2] = 0.5f;
		cColor[3] = 0.4f;

		//draw the background (black)
		CG_DrawRect(x, y, HEALTH_WIDTH, HEALTH_HEIGHT, 1.0f, colorTable[CT_BLACK]);

		//now draw the part to show how much health there is in the color specified
		if (percent > 1.0f) CG_FillRect(x+1.0f, y+1.0f, percent-1.0f, HEALTH_HEIGHT-1.0f, aColor);

		//then draw the other part greyed out
		if (percent < HEALTH_WIDTH - 1.0f) CG_FillRect(x+percent, y+1.0f, HEALTH_WIDTH-percent-1.0f, HEALTH_HEIGHT-1.0f, cColor);
		y += HEALTH_HEIGHT + OBP_HUD_MARGIN;
	}


	//now draw his ammo
	ammoMax = ammoData[weaponData[cent->currentState.weapon].ammoIndex].max;
	//if ( (cent->currentState.eFlags & EF_DOUBLE_AMMO) )
	//{
	//	ammoMax *= 2;
	//}

	if (!weaponData[cent->currentState.weapon].energyPerShot &&
		!weaponData[cent->currentState.weapon].altEnergyPerShot)
	{ //a weapon that takes no ammo, so show full
		percent = HEALTH_WIDTH;
	}
	else
	{
		percent = ammoMax > 0 ? CG_OBPClamp01((float)se->ammo / ammoMax) * HEALTH_WIDTH : 0.0f;
	}

	//color of the bar
	aColor[0] = 1.0f;
	aColor[1] = 1.0f;
	aColor[2] = 0.0f;
	aColor[3] = 0.4f;

	//color of the border
	bColor[0] = 0.0f;
	bColor[1] = 0.0f;
	bColor[2] = 0.0f;
	bColor[3] = 0.3f;

	//color of greyed out "missing health"
	cColor[0] = 0.5f;
	cColor[1] = 0.5f;
	cColor[2] = 0.5f;
	cColor[3] = 0.4f;

	//draw the background (black)
	CG_DrawRect(x, y, HEALTH_WIDTH, HEALTH_HEIGHT, 1.0f, colorTable[CT_BLACK]);

	//now draw the part to show how much health there is in the color specified
	if (percent > 1.0f) CG_FillRect(x+1.0f, y+1.0f, percent-1.0f, HEALTH_HEIGHT-1.0f, aColor);

	//then draw the other part greyed out
	if (percent < HEALTH_WIDTH - 1.0f) CG_FillRect(x+percent, y+1.0f, HEALTH_WIDTH-percent-1.0f, HEALTH_HEIGHT-1.0f, cColor);
	return rows;
}

/* One local preference controls every target health bar. Server health data
 * remains eligibility information, never an instruction to force a bar on. */
static qboolean CG_OBPHealthBarEnabled(const centity_t *cent)
{
    return cg_drawTargetHealth.integer && cent &&
        cent->currentState.health > 0 && cent->currentState.maxhealth > 0;
}

//draw the health bar based on current "health" and maxhealth
void CG_DrawHealthBar(centity_t *cent, float chX, float chY, float chW, float chH)
{
	if (CG_OBPMidTrayHidden() || !CG_OBPHealthBarEnabled(cent)) return;

	vec4_t aColor;
	vec4_t bColor;
	vec4_t cColor;
	float x = chX+((chW/2)-(HEALTH_WIDTH/2));
	float y = (chY+chH) + 8.0f;
	float percent = cent->currentState.maxhealth > 0 ?
        CG_OBPClamp01((float)cent->currentState.health / cent->currentState.maxhealth) * HEALTH_WIDTH : 0.0f;
	CG_OBPClampTargetRect(&x, &y, HEALTH_WIDTH, HEALTH_HEIGHT);
	if (percent <= 0)
	{
		return;
	}

	//color of the bar
	if (!cent->currentState.teamowner || !BG_IsTeamGametype(cgs.gametype))
	{ //not owned by a team or teamplay
		aColor[0] = 1.0f;
		aColor[1] = 1.0f;
		aColor[2] = 0.0f;
		aColor[3] = 0.4f;
	}
	else if (cent->currentState.teamowner == (cgs.gametype == GT_SINGLEPLAYER ? TEAM_BLUE : cg.predictedPlayerState.persistant[PERS_TEAM]))
	{ //owned by my team
		aColor[0] = 0.0f;
		aColor[1] = 1.0f;
		aColor[2] = 0.0f;
		aColor[3] = 0.4f;
	}
	else
	{ //hostile
		aColor[0] = 1.0f;
		aColor[1] = 0.0f;
		aColor[2] = 0.0f;
		aColor[3] = 0.4f;
	}

	//color of the border
	bColor[0] = 0.0f;
	bColor[1] = 0.0f;
	bColor[2] = 0.0f;
	bColor[3] = 0.3f;

	//color of greyed out "missing health"
	cColor[0] = 0.5f;
	cColor[1] = 0.5f;
	cColor[2] = 0.5f;
	cColor[3] = 0.4f;

	//draw the background (black)
	CG_DrawRect(x, y, HEALTH_WIDTH, HEALTH_HEIGHT, 1.0f, colorTable[CT_BLACK]);

	//now draw the part to show how much health there is in the color specified
	if (percent > 1.0f) CG_FillRect(x+1.0f, y+1.0f, percent-1.0f, HEALTH_HEIGHT-1.0f, aColor);

	//then draw the other part greyed out
	if (percent < HEALTH_WIDTH - 1.0f) CG_FillRect(x+percent, y+1.0f, HEALTH_WIDTH-percent-1.0f, HEALTH_HEIGHT-1.0f, cColor);
}

//same routine (at least for now), draw progress of a "hack" or whatever
void CG_DrawHaqrBar(float chX, float chY, float chW, float chH)
{
	if (CG_OBPMidTrayHidden()) return;

	vec4_t aColor;
	vec4_t bColor;
	vec4_t cColor;
	float x = chX+((chW/2)-(HEALTH_WIDTH/2));
	float y = (chY+chH) + 8.0f;
	float percent;
	if (cg.predictedPlayerState.hackingBaseTime <= 0) return;
	percent = (((float)cg.predictedPlayerState.hackingTime-(float)cg.time)/(float)cg.predictedPlayerState.hackingBaseTime)*HEALTH_WIDTH;
	CG_OBPClampTargetRect(&x, &y, HEALTH_WIDTH + OBP_HUD_MARGIN + 16.0f, 16.0f);
	y += OBP_HUD_MARGIN;

	if (percent > HEALTH_WIDTH ||
		percent < 1.0f)
	{
		return;
	}

	//color of the bar
	aColor[0] = 1.0f;
	aColor[1] = 1.0f;
	aColor[2] = 0.0f;
	aColor[3] = 0.4f;

	//color of the border
	bColor[0] = 0.0f;
	bColor[1] = 0.0f;
	bColor[2] = 0.0f;
	bColor[3] = 0.3f;

	//color of greyed out done area
	cColor[0] = 0.5f;
	cColor[1] = 0.5f;
	cColor[2] = 0.5f;
	cColor[3] = 0.1f;

	//draw the background (black)
	CG_DrawRect(x, y, HEALTH_WIDTH, HEALTH_HEIGHT, 1.0f, colorTable[CT_BLACK]);

	//now draw the part to show how much health there is in the color specified
	if (percent > 1.0f) CG_FillRect(x+1.0f, y+1.0f, percent-1.0f, HEALTH_HEIGHT-1.0f, aColor);

	//then draw the other part greyed out
	if (percent < HEALTH_WIDTH - 1.0f) CG_FillRect(x+percent, y+1.0f, HEALTH_WIDTH-percent-1.0f, HEALTH_HEIGHT-1.0f, cColor);

	//draw the hacker icon
	CG_DrawPic(x + HEALTH_WIDTH + 5.0f, y - 5.0f, 16.0f, 16.0f, cgs.media.hackerIconShader);
}

//generic timing bar
int cg_genericTimerBar = 0;
int cg_genericTimerDur = 0;
vec4_t cg_genericTimerColor;
/*
=================
CG_DrawCrosshair
=================
*/

float cg_crosshairPrevPosX = 0;
float cg_crosshairPrevPosY = 0;
#define CRAZY_CROSSHAIR_MAX_ERROR_X	(100.0f*640.0f/480.0f)
#define CRAZY_CROSSHAIR_MAX_ERROR_Y	(100.0f)
void CG_LerpCrosshairPos( float *x, float *y )
{
	if ( cg_crosshairPrevPosX )
	{//blend from old pos
		float maxMove = 30.0f * ((float)cg.frametime/500.0f) * 640.0f/480.0f;
		float xDiff = (*x - cg_crosshairPrevPosX);
		if ( fabs(xDiff) > CRAZY_CROSSHAIR_MAX_ERROR_X )
		{
			maxMove = CRAZY_CROSSHAIR_MAX_ERROR_X;
		}
		if ( xDiff > maxMove )
		{
			*x = cg_crosshairPrevPosX + maxMove;
		}
		else if ( xDiff < -maxMove )
		{
			*x = cg_crosshairPrevPosX - maxMove;
		}
	}
	cg_crosshairPrevPosX = *x;

	if ( cg_crosshairPrevPosY )
	{//blend from old pos
		float maxMove = 30.0f * ((float)cg.frametime/500.0f);
		float yDiff = (*y - cg_crosshairPrevPosY);
		if ( fabs(yDiff) > CRAZY_CROSSHAIR_MAX_ERROR_Y )
		{
			maxMove = CRAZY_CROSSHAIR_MAX_ERROR_X;
		}
		if ( yDiff > maxMove )
		{
			*y = cg_crosshairPrevPosY + maxMove;
		}
		else if ( yDiff < -maxMove )
		{
			*y = cg_crosshairPrevPosY - maxMove;
		}
	}
	cg_crosshairPrevPosY = *y;
}

vec3_t cg_crosshairPos={0,0,0};
//[CoOp]
extern qboolean	in_camera;
//[/CoOp]
static void CG_DrawCrosshair( vec3_t worldPoint, int chEntValid ) {
	float		w, h;
	qhandle_t	hShader = 0;
	float		f;
	float		x, y;
	qboolean	corona = qfalse;
	vec4_t		ecolor = {0,0,0,0};
	centity_t	*crossEnt = NULL;
	float		chX, chY;

	//[CoOp]
	if(in_camera)
	{//no crosshair while in cutscenes
		return;
	}
	//[/CoOp]

	if ( worldPoint )
	{
		VectorCopy( worldPoint, cg_crosshairPos );
	}

	if ( !cg_drawCrosshair.integer ) 
	{
		return;
	}

	if (cg.snap->ps.fallingToDeath)
	{
		return;
	}

	if ( cg.predictedPlayerState.zoomMode != 0 && cg.predictedPlayerState.weapon != WP_BOWCASTER )
	{//not while scoped
		return;
	}

	if ( cg_crosshairHealth.integer )
	{
		vec4_t		hcolor;

		CG_ColorForHealth( hcolor );
		trap_R_SetColor( hcolor );
	}
	else
	{
		//[SaberLockSys]
		if(cg.snap->ps.saberLockTime > cg.time)
		{//while in a saberlock, show color based on attack/defend state
			if(cg.snap->ps.userInt3 & (1 << FLAG_SABERLOCK_ATTACKER))
			{//green while on offense
				ecolor[0] = 0.0;//R
				ecolor[1] = 1.0;//G
				ecolor[2] = 0.0;//B
			}
			else
			{
				ecolor[0] = 1.0;//R
				ecolor[1] = 0.0;//G
				ecolor[2] = 0.0;//B
			}
			ecolor[3] = 1.0;
			trap_R_SetColor( ecolor );
		}
		//set color based on what kind of ent is under crosshair
		else if ( cg.crosshairClientNum >= ENTITYNUM_WORLD )
		//if ( cg.crosshairClientNum >= ENTITYNUM_WORLD )
		//[//SaberLockSys]
		{
			trap_R_SetColor( NULL );
		}
		//rwwFIXMEFIXME: Write this a different way, it's getting a bit too sloppy looking
		else if (chEntValid &&
			(cg_entities[cg.crosshairClientNum].currentState.number < MAX_CLIENTS ||
			cg_entities[cg.crosshairClientNum].currentState.eType == ET_NPC ||
			cg_entities[cg.crosshairClientNum].currentState.shouldtarget ||
			cg_entities[cg.crosshairClientNum].currentState.health || //always show ents with health data under crosshair
			(cg_entities[cg.crosshairClientNum].currentState.eType == ET_MOVER && cg_entities[cg.crosshairClientNum].currentState.bolt1 && cg.predictedPlayerState.weapon == WP_SABER) ||
			(cg_entities[cg.crosshairClientNum].currentState.eType == ET_MOVER && cg_entities[cg.crosshairClientNum].currentState.teamowner)))
		{
			crossEnt = &cg_entities[cg.crosshairClientNum];

			if ( crossEnt->currentState.powerups & (1 <<PW_CLOAKED) )
			{ //don't show up for cloaked guys
				ecolor[0] = 1.0;//R
				ecolor[1] = 1.0;//G
				ecolor[2] = 1.0;//B
			}
			else if ( crossEnt->currentState.number < MAX_CLIENTS )
			{
				//[CoOp]
				//make other players show as allies in CoOp
				//if (cgs.gametype >= GT_TEAM &&
				if (BG_IsTeamGametype(cgs.gametype) &&
				//[/CoOp]
					cgs.clientinfo[crossEnt->currentState.number].team == cgs.clientinfo[cg.snap->ps.clientNum].team )
				{
					//Allies are green
					ecolor[0] = 0.0;//R
					ecolor[1] = 1.0;//G
					ecolor[2] = 0.0;//B
				}
				else
				{
					if (cgs.gametype == GT_POWERDUEL &&
						cgs.clientinfo[crossEnt->currentState.number].duelTeam == cgs.clientinfo[cg.snap->ps.clientNum].duelTeam)
					{ //on the same duel team in powerduel, so he's a friend
						ecolor[0] = 0.0;//R
						ecolor[1] = 1.0;//G
						ecolor[2] = 0.0;//B
					}
					else
					{ //Enemies are red
						ecolor[0] = 1.0;//R
						ecolor[1] = 0.0;//G
						ecolor[2] = 0.0;//B
					}
				}

				if (cg.snap->ps.duelInProgress)
				{
					if (crossEnt->currentState.number != cg.snap->ps.duelIndex)
					{ //grey out crosshair for everyone but your foe if you're in a duel
						ecolor[0] = 0.4;
						ecolor[1] = 0.4;
						ecolor[2] = 0.4;
					}
				}
				else if (crossEnt->currentState.bolt1)
				{ //this fellow is in a duel. We just checked if we were in a duel above, so
				  //this means we aren't and he is. Which of course means our crosshair greys out over him.
					ecolor[0] = 0.4;
					ecolor[1] = 0.4;
					ecolor[2] = 0.4;
				}
			}
			else if (crossEnt->currentState.shouldtarget || crossEnt->currentState.eType == ET_NPC)
			{
				//VectorCopy( crossEnt->startRGBA, ecolor );
				if ( !ecolor[0] && !ecolor[1] && !ecolor[2] )
				{
					// We really don't want black, so set it to yellow
					ecolor[0] = 1.0F;//R
					ecolor[1] = 0.8F;//G
					ecolor[2] = 0.3F;//B
				}

				if (crossEnt->currentState.eType == ET_NPC)
				{
					int plTeam;
					if (cgs.gametype == GT_SIEGE || cgs.gametype == GT_COOPERATIVE)
					{
						plTeam = cg.predictedPlayerState.persistant[PERS_TEAM];
					}
					else
					{
						plTeam = NPCTEAM_PLAYER;
					}

					if ( crossEnt->currentState.powerups & (1 <<PW_CLOAKED) )
					{
						ecolor[0] = 1.0;//R
						ecolor[1] = 1.0;//G
						ecolor[2] = 1.0;//B
					}
					else if ( !crossEnt->currentState.teamowner )
					{ //not on a team
						if (!crossEnt->currentState.teamowner ||
							crossEnt->currentState.NPC_class == CLASS_VEHICLE)
						{ //neutral
							if (crossEnt->currentState.owner < MAX_CLIENTS)
							{ //base color on who is pilotting this thing
								clientInfo_t *ci = &cgs.clientinfo[crossEnt->currentState.owner];

								if (BG_IsTeamGametype(cgs.gametype) && ci->team == cg.predictedPlayerState.persistant[PERS_TEAM])
								{ //friendly
									ecolor[0] = 0.0;//R
									ecolor[1] = 1.0;//G
									ecolor[2] = 0.0;//B
								}
								else
								{ //hostile
									ecolor[0] = 1.0;//R
									ecolor[1] = 0.0;//G
									ecolor[2] = 0.0;//B
								}
							}
							else
							{ //unmanned
								ecolor[0] = 1.0;//R
								ecolor[1] = 1.0;//G
								ecolor[2] = 0.0;//B
							}
						}
						else
						{
							ecolor[0] = 1.0;//R
							ecolor[1] = 0.0;//G
							ecolor[2] = 0.0;//B
						}
					}
					else if ( crossEnt->currentState.teamowner != plTeam )
					{// on enemy team
						ecolor[0] = 1.0;//R
						ecolor[1] = 0.0;//G
						ecolor[2] = 0.0;//B
					}
					else
					{ //a friend
						ecolor[0] = 0.0;//R
						ecolor[1] = 1.0;//G
						ecolor[2] = 0.0;//B
					}
				}
				else if ( crossEnt->currentState.teamowner == TEAM_RED
					|| crossEnt->currentState.teamowner == TEAM_BLUE )
				{
					if (!BG_IsTeamGametype(cgs.gametype))
					{ //not teamplay, just neutral then
						ecolor[0] = 1.0;//R
						ecolor[1] = 1.0;//G
						ecolor[2] = 0.0;//B
					}
					else if ( crossEnt->currentState.teamowner != (cgs.gametype == GT_SINGLEPLAYER ? TEAM_BLUE : cgs.clientinfo[cg.snap->ps.clientNum].team) )
					{ //on the enemy team
						ecolor[0] = 1.0;//R
						ecolor[1] = 0.0;//G
						ecolor[2] = 0.0;//B
					}
					else
					{ //on my team
						ecolor[0] = 0.0;//R
						ecolor[1] = 1.0;//G
						ecolor[2] = 0.0;//B
					}
				}
				else if (crossEnt->currentState.owner == cg.snap->ps.clientNum ||
					(BG_IsTeamGametype(cgs.gametype) && crossEnt->currentState.teamowner == (cgs.gametype == GT_SINGLEPLAYER ? TEAM_BLUE : cgs.clientinfo[cg.snap->ps.clientNum].team)))
				{
					ecolor[0] = 0.0;//R
					ecolor[1] = 1.0;//G
					ecolor[2] = 0.0;//B
				}
				else if (crossEnt->currentState.teamowner == 16 ||
					(BG_IsTeamGametype(cgs.gametype) && crossEnt->currentState.teamowner && crossEnt->currentState.teamowner != (cgs.gametype == GT_SINGLEPLAYER ? TEAM_BLUE : cgs.clientinfo[cg.snap->ps.clientNum].team)))
				{
					ecolor[0] = 1.0;//R
					ecolor[1] = 0.0;//G
					ecolor[2] = 0.0;//B
				}
			}
			else if (crossEnt->currentState.eType == ET_MOVER && crossEnt->currentState.bolt1 && cg.predictedPlayerState.weapon == WP_SABER)
			{ //can push/pull this mover. Only show it if we're using the saber.
				ecolor[0] = 0.2f;
				ecolor[1] = 0.5f;
				ecolor[2] = 1.0f;

				corona = qtrue;
			}
			else if (crossEnt->currentState.eType == ET_MOVER && crossEnt->currentState.teamowner)
			{ //a team owns this - if it's my team green, if not red, if not teamplay then yellow
				if (!BG_IsTeamGametype(cgs.gametype))
				{
					ecolor[0] = 1.0;//R
					ecolor[1] = 1.0;//G
					ecolor[2] = 0.0;//B
				}
                else if ((cgs.gametype == GT_SINGLEPLAYER ? TEAM_BLUE : cg.predictedPlayerState.persistant[PERS_TEAM]) != crossEnt->currentState.teamowner)
				{ //not my team
					ecolor[0] = 1.0;//R
					ecolor[1] = 0.0;//G
					ecolor[2] = 0.0;//B
				}
				else
				{ //my team
					ecolor[0] = 0.0;//R
					ecolor[1] = 1.0;//G
					ecolor[2] = 0.0;//B
				}
			}
			else if (crossEnt->currentState.health)
			{
				if (!crossEnt->currentState.teamowner || !BG_IsTeamGametype(cgs.gametype))
				{ //not owned by a team or teamplay
					ecolor[0] = 1.0f;
					ecolor[1] = 1.0f;
					ecolor[2] = 0.0f;
				}
				else if (crossEnt->currentState.teamowner == (cgs.gametype == GT_SINGLEPLAYER ? TEAM_BLUE : cg.predictedPlayerState.persistant[PERS_TEAM]))
				{ //owned by my team
					ecolor[0] = 0.0f;
					ecolor[1] = 1.0f;
					ecolor[2] = 0.0f;
				}
				else
				{ //hostile
					ecolor[0] = 1.0f;
					ecolor[1] = 0.0f;
					ecolor[2] = 0.0f;
				}
			}

			ecolor[3] = 1.0;

			trap_R_SetColor( ecolor );
		}
	}

	if ( cg.predictedPlayerState.m_iVehicleNum )
	{//I'm in a vehicle
		centity_t *vehCent = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];
	    if ( vehCent 
			&& vehCent->m_pVehicle 
			&& vehCent->m_pVehicle->m_pVehicleInfo 
			&& vehCent->m_pVehicle->m_pVehicleInfo->crosshairShaderHandle )
		{
			hShader = vehCent->m_pVehicle->m_pVehicleInfo->crosshairShaderHandle;
		}
		//bigger by default
		w = cg_crosshairSize.value*2.0f;
		h = w;
	}
	else
	{
		w = h = cg_crosshairSize.value;
	}

	// pulse the size of the crosshair when picking up items
	f = cg.time - cg.itemPickupBlendTime;
	if ( f > 0 && f < ITEM_BLOB_TIME ) {
		f /= ITEM_BLOB_TIME;
		w *= ( 1 + f );
		h *= ( 1 + f );
	}

	if ( worldPoint && VectorLength( worldPoint ) )
	{
		if ( !CG_WorldCoordToScreenCoordFloat( worldPoint, &x, &y ) )
		{//off screen, don't draw it
			return;
		}
		//CG_LerpCrosshairPos( &x, &y );
		x -= 320;
		y -= 240;
	}
	else
	{
		x = cg_crosshairX.integer;
		y = cg_crosshairY.integer;
	}

	if ( !hShader )
	{
		hShader = cgs.media.crosshairShader[ cg_drawCrosshair.integer % NUM_CROSSHAIRS ];
	}

	chX = x + cg.refdef.x + 0.5 * (640 - w);
	chY = y + cg.refdef.y + 0.5 * (480 - h);
	CG_OBPReserveReticle(chX, chY, w, h);
	trap_R_DrawStretchPic( chX, chY, w, h, 0, 0, 1, 1, hShader );

	//[SaberLockSys]
	if(cg.snap->ps.saberLockTime > cg.time)
	{//draw saberlock direction
		float dirW = 5.0f;
		float dirH = 5.0f;
		float dirX = chX + w * 0.5f - dirW * 0.5f;
		float dirY = chY + h * 0.5f - dirH * 0.5f;
		int color = CT_GREEN;
		qboolean drawDir = qfalse;

		if(cg.snap->ps.userInt3 & (1 << FLAG_SABERLOCK_OLD_DIR))
		{//invalid dir color tic
			color = CT_RED;
		}

		if(cg.snap->ps.userInt3 & (1 << FLAG_SABERLOCK_UP))
		{
			dirY -= h * 0.5f;
			drawDir = qtrue;
		}
		else if(cg.snap->ps.userInt3 & (1 << FLAG_SABERLOCK_DOWN))
		{
			dirY += h * 0.5f;
			drawDir = qtrue;
		}
		else if(cg.snap->ps.userInt3 & (1 << FLAG_SABERLOCK_LEFT))
		{
			dirX -= w * 0.5f;
			drawDir = qtrue;
		}
		else if(cg.snap->ps.userInt3 & (1 << FLAG_SABERLOCK_RIGHT))
		{
			dirX += w * 0.5f;
			drawDir = qtrue;
		}

		if(drawDir)
		{
			CG_OBPReserveReticle(dirX, dirY, dirW, dirH);
			CG_DrawRect(dirX, dirY, dirW, dirH, 1.0f, colorTable[color]);
		}
	}
	//[/SaberLockSys]

	/* Clamp the complete possible decoration stack once, before adding its
     * successive rows. Independent bottom clamps would put several bars on
     * top of each other when the reticle is near the bottom of the screen. */
    {
        float decorationX = chX + w * 0.5f - HEALTH_WIDTH * 0.5f;
        float decorationY = chY + h + 8.0f;
        CG_OBPClampTargetRect(&decorationX, &decorationY,
            HEALTH_WIDTH + OBP_HUD_MARGIN + 16.0f, 51.0f);
        chX = decorationX - w * 0.5f + HEALTH_WIDTH * 0.5f;
        chY = decorationY - h - 8.0f;
    }

	//draw a health bar directly under the crosshair if we're looking at something
	//that takes damage
	if (crossEnt && crossEnt->currentState.maxhealth)
	{
		if (CG_OBPHealthBarEnabled(crossEnt))
		{
			CG_DrawHealthBar(crossEnt, chX, chY, w, h);
			chY += HEALTH_HEIGHT + OBP_HUD_MARGIN;
		}
	}
	else if (crossEnt && crossEnt->currentState.number < MAX_CLIENTS)
	{
		if (cgs.gametype == GT_SIEGE)
		{
			chY += CG_DrawSiegeInfo(crossEnt, chX, chY, w, h) *
                (HEALTH_HEIGHT + OBP_HUD_MARGIN);
		}
		if (cg.crosshairVehNum && cg.time == cg.crosshairVehTime)
		{ //it was in the crosshair this frame
			centity_t *hisVeh = &cg_entities[cg.crosshairVehNum];

			if (hisVeh->currentState.eType == ET_NPC &&
				hisVeh->currentState.NPC_class == CLASS_VEHICLE &&
				hisVeh->currentState.maxhealth && CG_OBPHealthBarEnabled(hisVeh) &&
				hisVeh->m_pVehicle)
			{ //draw the health for this vehicle
				CG_DrawHealthBar(hisVeh, chX, chY, w, h);
				chY += HEALTH_HEIGHT + OBP_HUD_MARGIN;
			}
		}
	}

	if (cg.predictedPlayerState.hackingTime)
	{ //hacking something
		CG_DrawHaqrBar(chX, chY, w, h);
	}


	if ( corona ) // drawing extra bits
	{
		ecolor[3] = 0.5f;
		ecolor[0] = ecolor[1] = ecolor[2] = (1 - ecolor[3]) * ( sin( cg.time * 0.001f ) * 0.08f + 0.35f ); // don't draw full color
		ecolor[3] = 1.0f;

		trap_R_SetColor( ecolor );

		w *= 2.0f;
		h *= 2.0f;

        CG_OBPReserveReticle(x + cg.refdef.x + 0.5f * (640 - w),
            y + cg.refdef.y + 0.5f * (480 - h), w, h);
		trap_R_DrawStretchPic( x + cg.refdef.x + 0.5 * (640 - w), 
			y + cg.refdef.y + 0.5 * (480 - h), 
			w, h, 0, 0, 1, 1, cgs.media.forceCoronaShader );
	}
	//Raz: Was missing this
	trap_R_SetColor( NULL );
}

qboolean CG_WorldCoordToScreenCoordFloat(vec3_t worldCoord, float *x, float *y)
{
	float	xcenter, ycenter;
	vec3_t	local, transformed;
	vec3_t	vfwd;
	vec3_t	vright;
	vec3_t	vup;
	float xzi;
	float yzi;

//	xcenter = cg.refdef.width / 2;//gives screen coords adjusted for resolution
//	ycenter = cg.refdef.height / 2;//gives screen coords adjusted for resolution
	
	//NOTE: did it this way because most draw functions expect virtual 640x480 coords
	//	and adjust them for current resolution
	xcenter = 640.0f / 2.0f;//gives screen coords in virtual 640x480, to be adjusted when drawn
	ycenter = 480.0f / 2.0f;//gives screen coords in virtual 640x480, to be adjusted when drawn

	AngleVectors (cg.refdef.viewangles, vfwd, vright, vup);

	VectorSubtract (worldCoord, cg.refdef.vieworg, local);

	transformed[0] = DotProduct(local,vright);
	transformed[1] = DotProduct(local,vup);
	transformed[2] = DotProduct(local,vfwd);		

	// Make sure Z is not negative.
	if(transformed[2] < 0.01f)
	{
		return qfalse;
	}

	xzi = xcenter / transformed[2] * (96.0f/cg.refdef.fov_x);
	yzi = ycenter / transformed[2] * (102.0f/cg.refdef.fov_y);

	*x = xcenter + xzi * transformed[0];
	*y = ycenter - yzi * transformed[1];

	return qtrue;
}

qboolean CG_WorldCoordToScreenCoord( vec3_t worldCoord, int *x, int *y )
{
	float	xF, yF;
	qboolean retVal = CG_WorldCoordToScreenCoordFloat( worldCoord, &xF, &yF );
	*x = (int)xF;
	*y = (int)yF;
	return retVal;
}

/*
====================
CG_SaberClashFlare
====================
*/
int cg_saberFlashTime = 0;
vec3_t cg_saberFlashPos = {0, 0, 0};
void CG_SaberClashFlare( void ) 
{
	int				t, maxTime = 150;
	vec3_t dif;
	vec3_t color;
	int x,y;
	float v, len;
	trace_t tr;

	t = cg.time - cg_saberFlashTime;

	if ( t <= 0 || t >= maxTime ) 
	{
		return;
	}

	// Don't do clashes for things that are behind us
	VectorSubtract( cg_saberFlashPos, cg.refdef.vieworg, dif );

	if ( DotProduct( dif, cg.refdef.viewaxis[0] ) < 0.2 )
	{
		return;
	}

	CG_Trace( &tr, cg.refdef.vieworg, NULL, NULL, cg_saberFlashPos, -1, CONTENTS_SOLID );

	if ( tr.fraction < 1.0f )
	{
		return;
	}

	len = VectorNormalize( dif );

	// clamp to a known range
	/*
	if ( len > 800 )
	{
		len = 800;
	}
	*/
	if ( len > 1200 )
	{
		return;
	}

	v = ( 1.0f - ((float)t / maxTime )) * ((1.0f - ( len / 800.0f )) * 2.0f + 0.35f);
	if (v < 0.001f)
	{
		v = 0.001f;
	}

	CG_WorldCoordToScreenCoord( cg_saberFlashPos, &x, &y );

	VectorSet( color, 0.8f, 0.8f, 0.8f );
	trap_R_SetColor( color );

	CG_DrawPic( x - ( v * 300 ), y - ( v * 300 ),
				v * 600, v * 600,
				trap_R_RegisterShader( "gfx/effects/saberFlare" ));
}

void CG_DottedLine( float x1, float y1, float x2, float y2, float dotSize, int numDots, vec4_t color, float alpha )
{
	float x, y, xDiff, yDiff, xStep, yStep;
	vec4_t colorRGBA;
	int dotNum = 0;

	VectorCopy4( color, colorRGBA );
	colorRGBA[3] = alpha;

	trap_R_SetColor( colorRGBA );

	xDiff = x2-x1;
	yDiff = y2-y1;
	xStep = xDiff/(float)numDots;
	yStep = yDiff/(float)numDots;

	for ( dotNum = 0; dotNum < numDots; dotNum++ )
	{
		x = x1 + (xStep*dotNum) - (dotSize*0.5f);
		y = y1 + (yStep*dotNum) - (dotSize*0.5f);

		CG_DrawPic( x, y, dotSize, dotSize, cgs.media.whiteShader );
	}
}

void CG_BracketEntity( centity_t *cent, float radius )
{
	trace_t tr;
	vec3_t dif;
	float	len, size, lineLength, lineWidth;
	float	x,	y;
	clientInfo_t *local;
	qboolean isEnemy = qfalse;

	VectorSubtract( cent->lerpOrigin, cg.refdef.vieworg, dif );
	len = VectorNormalize( dif );

	if ( cg.crosshairClientNum != cent->currentState.clientNum
		&& (!cg.snap||cg.snap->ps.rocketLockIndex!= cent->currentState.clientNum) )
	{//if they're the entity you're locking onto or under your crosshair, always draw bracket
		//Hmm... for now, if they're closer than 2000, don't bracket?
		if ( len < 2000.0f )
		{
			return;
		}

		CG_Trace( &tr, cg.refdef.vieworg, NULL, NULL, cent->lerpOrigin, -1, CONTENTS_OPAQUE );

		//don't bracket if can't see them
		if ( tr.fraction < 1.0f )
		{
			return;
		}
	}

	if ( !CG_WorldCoordToScreenCoordFloat(cent->lerpOrigin, &x, &y) )
	{//off-screen, don't draw it
		return;
	}

	//just to see if it's centered
	//CG_DrawPic( x-2, y-2, 4, 4, cgs.media.whiteShader );

	local = &cgs.clientinfo[cg.snap->ps.clientNum];
	if ( cent->currentState.m_iVehicleNum //vehicle has a driver
		&& cgs.clientinfo[ cent->currentState.m_iVehicleNum-1 ].infoValid )
	{
		if ( !BG_IsTeamGametype(cgs.gametype) )
		{//ffa?
			isEnemy = qtrue;
			trap_R_SetColor ( g_color_table[ColorIndex(COLOR_RED)] );
		}
		else if ( cgs.clientinfo[ cent->currentState.m_iVehicleNum-1 ].team == local->team )
		{
			trap_R_SetColor ( g_color_table[ColorIndex(COLOR_GREEN)] );
		}
		else
		{
			isEnemy = qtrue;
			trap_R_SetColor ( g_color_table[ColorIndex(COLOR_RED)] );
		}
	}
	else if ( cent->currentState.teamowner )
	{
		if ( !BG_IsTeamGametype(cgs.gametype) )
		{//ffa?
			isEnemy = qtrue;
			trap_R_SetColor ( g_color_table[ColorIndex(COLOR_RED)] );
		}
		else if ( cent->currentState.teamowner != (cgs.gametype == GT_SINGLEPLAYER ? TEAM_BLUE : cg.predictedPlayerState.persistant[PERS_TEAM]) )
		{// on enemy team
			isEnemy = qtrue;
			trap_R_SetColor ( g_color_table[ColorIndex(COLOR_RED)] );
		}
		else
		{ //a friend
			trap_R_SetColor ( g_color_table[ColorIndex(COLOR_GREEN)] );
		}
	}
	else
	{//FIXME: if we want to ever bracket anything besides vehicles (like siege objectives we want to blow up), we should handle the coloring here
		trap_R_SetColor ( NULL );
	}
	
	if ( len <= 1.0f )
	{//super-close, max out at 400 times radius (which is HUGE)
		size = radius*400.0f;
	}
	else
	{//scale by dist
		size = radius*(400.0f/len);
	}

	if ( size < 1.0f )
	{
		size = 1.0f;
	}
	
	//length scales with dist
	lineLength = (size*0.1f);
	if ( lineLength < 0.5f )
	{//always visible
		lineLength = 0.5f;
	}
	//always visible width
	lineWidth = 1.0f;

	x -= (size*0.5f);
	y -= (size*0.5f);

	/*
	if ( x >= 0 && x <= 640
		&& y >= 0 && y <= 480 )
	*/
	{//brackets would be drawn on the screen, so draw them
	//upper left corner
		//horz
        CG_DrawPic( x, y, lineLength, lineWidth, cgs.media.whiteShader );
		//vert
        CG_DrawPic( x, y, lineWidth, lineLength, cgs.media.whiteShader );
	//upper right corner
		//horz
        CG_DrawPic( x+size-lineLength, y, lineLength, lineWidth, cgs.media.whiteShader );
		//vert
        CG_DrawPic( x+size-lineWidth, y, lineWidth, lineLength, cgs.media.whiteShader );
	//lower left corner
		//horz
        CG_DrawPic( x, y+size-lineWidth, lineLength, lineWidth, cgs.media.whiteShader );
		//vert
        CG_DrawPic( x, y+size-lineLength, lineWidth, lineLength, cgs.media.whiteShader );
	//lower right corner
		//horz
        CG_DrawPic( x+size-lineLength, y+size-lineWidth, lineLength, lineWidth, cgs.media.whiteShader );
		//vert
        CG_DrawPic( x+size-lineWidth, y+size-lineLength, lineWidth, lineLength, cgs.media.whiteShader );
	}
	//Lead Indicator...
	if ( cg_drawVehLeadIndicator.integer )
	{//draw the lead indicator
		if ( isEnemy )
		{//an enemy object
			if ( cent->currentState.NPC_class == CLASS_VEHICLE )
			{//enemy vehicle
				if ( !VectorCompare( cent->currentState.pos.trDelta, vec3_origin ) )
				{//enemy vehicle is moving
					if ( cg.predictedPlayerState.m_iVehicleNum )
					{//I'm in a vehicle
						centity_t		*veh = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];
						if ( veh //vehicle cent
							&& veh->m_pVehicle//vehicle
							&& veh->m_pVehicle->m_pVehicleInfo//vehicle stats
							&& veh->m_pVehicle->m_pVehicleInfo->weapon[0].ID > VEH_WEAPON_BASE )//valid vehicle weapon
						{
							vehWeaponInfo_t *vehWeapon = &g_vehWeaponInfo[veh->m_pVehicle->m_pVehicleInfo->weapon[0].ID];
							if ( vehWeapon 
								&& vehWeapon->bIsProjectile//primary weapon's shot is a projectile
								&& !vehWeapon->bHasGravity//primary weapon's shot is not affected by gravity
								&& !vehWeapon->fHoming//primary weapon's shot is not homing
								&& vehWeapon->fSpeed )//primary weapon's shot has speed
							{//our primary weapon's projectile has a speed
								vec3_t vehDiff, vehLeadPos;
								float vehDist, eta;
								float leadX, leadY;
								
								VectorSubtract( cent->lerpOrigin, cg.predictedVehicleState.origin, vehDiff );
								vehDist = VectorNormalize( vehDiff );
								eta = (vehDist/vehWeapon->fSpeed);//how many seconds it would take for my primary weapon's projectile to get from my ship to theirs
								//now extrapolate their position that number of seconds into the future based on their velocity
								VectorMA( cent->lerpOrigin, eta, cent->currentState.pos.trDelta, vehLeadPos );
								//now we have where we should be aiming at, project that onto the screen at a 2D co-ord
								if ( !CG_WorldCoordToScreenCoordFloat(cent->lerpOrigin, &x, &y) )
								{//off-screen, don't draw it
									return;
								}
								if ( !CG_WorldCoordToScreenCoordFloat(vehLeadPos, &leadX, &leadY) )
								{//off-screen, don't draw it
									//just draw the line
									CG_DottedLine( x, y, leadX, leadY, 1, 10, g_color_table[ColorIndex(COLOR_RED)], 0.5f );
									return;
								}
								//draw a line from the ship's cur pos to the lead pos
								CG_DottedLine( x, y, leadX, leadY, 1, 10, g_color_table[ColorIndex(COLOR_RED)], 0.5f );
								//now draw the lead indicator
								trap_R_SetColor ( g_color_table[ColorIndex(COLOR_RED)] );
								CG_DrawPic( leadX-8, leadY-8, 16, 16, trap_R_RegisterShader( "gfx/menus/radar/lead" ) );
							}
						}
					}
				}
			}
		}
	}
}

qboolean CG_InFighter( void )
{
	if ( cg.predictedPlayerState.m_iVehicleNum )
	{//I'm in a vehicle
		centity_t *vehCent = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];
	    if ( vehCent 
			&& vehCent->m_pVehicle 
			&& vehCent->m_pVehicle->m_pVehicleInfo
			&& vehCent->m_pVehicle->m_pVehicleInfo->type == VH_FIGHTER )
		{//I'm in a fighter
			return qtrue;
		}
	}
	return qfalse;
}

qboolean CG_InATST( void )
{
	if ( cg.predictedPlayerState.m_iVehicleNum )
	{//I'm in a vehicle
		centity_t *vehCent = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];
	    if ( vehCent 
			&& vehCent->m_pVehicle 
			&& vehCent->m_pVehicle->m_pVehicleInfo
			&& vehCent->m_pVehicle->m_pVehicleInfo->type == VH_WALKER )
		{//I'm in an atst
			return qtrue;
		}
	}
	return qfalse;
}

void CG_DrawBracketedEntities( void )
{
	int i;
	for ( i = 0; i < cg.bracketedEntityCount; i++ ) 
	{	
		centity_t *cent = &cg_entities[cg.bracketedEntities[i]];
		CG_BracketEntity( cent, CG_RadiusForCent( cent ) );
	}
}

/* All three grids share artwork size, pitch and a fixed nine-cell capacity.
 * Whole-icon pages preserve additional statuses without shrinking the art. */
static int CG_OBPStatusGridColumns(void)
{
    return OBP_HUD_STATUS_COLUMNS;
}

static float CG_OBPStatusGridWidth(int columns)
{
    return columns * OBP_HUD_STATUS_ICON_SIZE + (columns - 1) * OBP_HUD_STATUS_ICON_GAP;
}

static float CG_OBPStatusGridTop(int columns)
{
    if (cg.predictedPlayerState.m_iVehicleNum)
        return OBP_HUD_VEHICLE_STATUS_ICON_TOP;
    return OBP_HUD_STATUS_ICON_TOP;
}

static int CG_OBPStatusGridRows(void)
{
    /* Complete selection labels have their own horizontal reservation, so
     * even a four-line name cannot remove or displace the last icon row. */
    return OBP_HUD_STATUS_MAX_ROWS;
}

static void CG_OBPDrawIconGrid(const qhandle_t *icons, int count, float left, float top)
{
    const int columns = CG_OBPStatusGridColumns();
    const int capacity = columns * CG_OBPStatusGridRows();
    const float pitch = OBP_HUD_STATUS_ICON_SIZE + OBP_HUD_STATUS_ICON_GAP;
    int pages, first, i;
    if (capacity <= 0 || count <= 0) return;
    pages = (count + capacity - 1) / capacity;
    first = (((unsigned int)cg.time / OBP_HUD_STATUS_PAGE_MSEC) % pages) * capacity;
    trap_R_SetColor(NULL);
    for (i = 0; i < capacity && first + i < count; ++i)
        CG_DrawPic(left + (i % columns) * pitch, top + (i / columns) * pitch,
            OBP_HUD_STATUS_ICON_SIZE, OBP_HUD_STATUS_ICON_SIZE, icons[first + i]);
}

static void CG_OBPDrawStatusPage(const qhandle_t *icons, int count, float left)
{
    CG_OBPDrawIconGrid(icons, count, left,
        CG_OBPStatusGridTop(CG_OBPStatusGridColumns()));
}

static qboolean CG_OBPStatusIconsHidden(void)
{
    return !cg.snap || cg.scoreBoardShowing || cg.snap->ps.zoomMode ||
        cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR ||
        (cg.predictedPlayerState.m_iVehicleNum && CG_OBPMidTrayHidden());
}

static qboolean CG_OBPItemPowerupActive(int powerup)
{
    int until;
    if (!cg.snap || powerup < 0 || powerup >= PW_NUM_POWERUPS) return qfalse;
    until = cg.snap->ps.powerups[powerup];
    return until == Q3_INFINITE || until > cg.time;
}

/* This grid lists switched-on modes, not inventory or deployed devices.
 * Read each toggle's authoritative state, independently of item selection. */
static qboolean CG_OBPItemActive(int item)
{
    const playerState_t *ps;
    int entityNum;
    if (!cg.snap) return qfalse;
    ps = &cg.snap->ps;
    switch (item) {
    case HI_BINOCULARS:
        return ps->zoomMode == 2 || ps->zoomMode == 3;
    case HI_CLOAK:
        return CG_OBPItemPowerupActive(PW_CLOAKED);
    case HI_SPHERESHIELD:
        return CG_OBPItemPowerupActive(PW_SPHERESHIELDED);
    case HI_OVERLOAD:
        return CG_OBPItemPowerupActive(PW_OVERLOADED);
    case HI_EWEB:
        entityNum = ps->emplacedIndex;
        return entityNum > 0 && entityNum < MAX_GENTITIES &&
            cg_entities[entityNum].currentValid &&
            cg_entities[entityNum].currentState.weapon == WP_NONE &&
            cg_entities[entityNum].currentState.maxhealth > 0 &&
            cg_entities[entityNum].currentState.health > 0;
    default:
        return qfalse;
    }
}

static qhandle_t CG_OBPActiveItemIcon(int item)
{
    qhandle_t icon;
    if (!cg.snap || item <= HI_NONE || item >= HI_NUM_HOLDABLE) return 0;
    icon = cgs.media.invenIcons[item];
    /* Optics use zoom state, not the selected inventory item's option bits. */
    if (item == HI_BINOCULARS && cg.snap->ps.zoomMode == 3) {
        icon = cg.snap->ps.zoomLocked ? cgs.media.invenIcons3[item] : cgs.media.invenIcons2[item];
    }
    return icon ? icon : cgs.media.invenIcons[item];
}

static void CG_DrawActiveItems(void)
{
    qhandle_t icons[HI_NUM_HOLDABLE];
    int item, count = 0;
    if (!cg.snap || cg.scoreBoardShowing || !cg_drawStatus.integer || CG_OBPMidTrayHidden() ||
        cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR ||
        (cg.snap->ps.zoomMode && cg.snap->ps.zoomMode != 2 && cg.snap->ps.zoomMode != 3) ||
        cg.snap->ps.stats[STAT_HEALTH] <= 0 || cg.predictedPlayerState.m_iVehicleNum) return;
    for (item = HI_NONE + 1; item < HI_NUM_HOLDABLE; ++item) {
        qhandle_t icon;
        if (!CG_OBPItemActive(item)) continue;
        icon = CG_OBPActiveItemIcon(item);
        if (icon) icons[count++] = icon;
    }
    CG_OBPDrawIconGrid(icons, count, OBP_HUD_ACTIVE_ITEM_LEFT, OBP_HUD_ACTIVE_ITEM_TOP);
}

//--------------------------------------------------------------
static void CG_DrawHolocronIcons(void)
{
    qhandle_t icons[NUM_FORCE_POWERS];
    int i, count = 0;
    if (CG_OBPStatusIconsHidden()) return;
    for (i = 0; i < NUM_FORCE_POWERS; ++i) {
        int power = forcePowerSorted[i];
        qhandle_t shader;
        if (!(cg.snap->ps.holocronBits & (1u << power))) continue;
        shader = ((CG_ActiveForceIconFlags(power) & EF2_FP_OPTION_2) && cgs.media.forcePowerIcons2[power]) ?
            cgs.media.forcePowerIcons2[power] : cgs.media.forcePowerIcons[power];
        if (shader) icons[count++] = shader;
    }
    CG_OBPDrawStatusPage(icons, count, OBP_HUD_HOLOCRON_LEFT);
}


//--------------------------------------------------------------
static qboolean CG_OBPToggleForcePower(int power)
{
    /* HUD allowlist: See and the five paired toggle families.
     * Speed, Jump and other held motion abilities have no status icon.
     * Variants share these authoritative bits: Confusion/Corruption,
     * Stasis/Insanity, Rage/Valor, Protect/Dark Aura and Absorb/Deadly Sight. */
    switch (power) {
    case FP_TELEPATHY:
    case FP_TEAM_HEAL:
    case FP_RAGE:
    case FP_PROTECT:
    case FP_ABSORB:
    case FP_SEE:
        return qtrue;
    default:
        return qfalse;
    }
}

static void CG_DrawActivePowers(void)
{
    qhandle_t icons[NUM_FORCE_POWERS];
    int i, count = 0, columns = CG_OBPStatusGridColumns();
    float left = OBP_HUD_ACTIVE_RIGHT - CG_OBPStatusGridWidth(columns);
    if (CG_OBPStatusIconsHidden()) return;
    CG_UpdateActiveForceIconFlags();
    for (i = 0; i < NUM_FORCE_POWERS; ++i) {
        int power = forcePowerSorted[i];
        /* Selection/ownership and held channels do not populate this grid. */
        if (CG_OBPToggleForcePower(power) &&
            (cg.snap->ps.fd.forcePowersActive & (1u << power))) {
            qhandle_t shader = ((CG_ActiveForceIconFlags(power) & EF2_FP_OPTION_2) && cgs.media.forcePowerIcons2[power]) ?
                cgs.media.forcePowerIcons2[power] : cgs.media.forcePowerIcons[power];
            if (shader) icons[count++] = shader;
        }
    }
    CG_OBPDrawStatusPage(icons, count, left);
}


//--------------------------------------------------------------
static void CG_DrawRocketLocking( int lockEntNum, int lockTime )
//--------------------------------------------------------------
{
	int		cx, cy;
	vec3_t	org;
	static	int oldDif = 0;
	centity_t *cent = &cg_entities[lockEntNum];
	vec4_t color={0.0f,0.0f,0.0f,0.0f};
	float lockTimeInterval = ((cgs.gametype==GT_SIEGE)?2400.0f:1200.0f)/16.0f;
	//FIXME: if in a vehicle, use the vehicle's lockOnTime...
	int dif = (cg.time - cg.snap->ps.rocketLockTime)/lockTimeInterval;
	int i;

	if (!cg.snap->ps.rocketLockTime)
	{
		return;
	}

	if (cgs.clientinfo[cg.snap->ps.clientNum].team == TEAM_SPECTATOR)
	{
		return;
	}

	if ( cg.snap->ps.m_iVehicleNum )
	{//driving a vehicle
		centity_t *veh = &cg_entities[cg.snap->ps.m_iVehicleNum];
		if ( veh->m_pVehicle )
		{
			vehWeaponInfo_t *vehWeapon = NULL;
			if ( cg.predictedVehicleState.weaponstate == WEAPON_CHARGING_ALT )
			{
				if ( veh->m_pVehicle->m_pVehicleInfo->weapon[1].ID > VEH_WEAPON_BASE 
					&& veh->m_pVehicle->m_pVehicleInfo->weapon[1].ID < MAX_VEH_WEAPONS )
				{
					vehWeapon = &g_vehWeaponInfo[veh->m_pVehicle->m_pVehicleInfo->weapon[1].ID];
				}
			}
			else
			{
				if ( veh->m_pVehicle->m_pVehicleInfo->weapon[0].ID > VEH_WEAPON_BASE 
					&& veh->m_pVehicle->m_pVehicleInfo->weapon[0].ID < MAX_VEH_WEAPONS )
				{
					vehWeapon = &g_vehWeaponInfo[veh->m_pVehicle->m_pVehicleInfo->weapon[0].ID];
				}
			}
			if ( vehWeapon != NULL )
			{//we are trying to lock on with a valid vehicle weapon, so use *its* locktime, not the hard-coded one
				if ( !vehWeapon->iLockOnTime )
				{//instant lock-on
					dif = 10.0f;
				}
				else
				{//use the custom vehicle lockOnTime
					lockTimeInterval = (vehWeapon->iLockOnTime/16.0f);
					dif = (cg.time - cg.snap->ps.rocketLockTime)/lockTimeInterval;
				}
			}
		}
	}
	//We can't check to see in pmove if players are on the same team, so we resort
	//to just not drawing the lock if a teammate is the locked on ent
	if (cg.snap->ps.rocketLockIndex >= 0 &&
		cg.snap->ps.rocketLockIndex < ENTITYNUM_NONE)
	{
		clientInfo_t *ci = NULL;

		if (cg.snap->ps.rocketLockIndex < MAX_CLIENTS)
		{
			ci = &cgs.clientinfo[cg.snap->ps.rocketLockIndex];
		}
		else
		{
			ci = cg_entities[cg.snap->ps.rocketLockIndex].npcClient;
		}

		if (ci)
		{
			if (ci->team == cgs.clientinfo[cg.snap->ps.clientNum].team)
			{
				if (BG_IsTeamGametype(cgs.gametype))
				{
					return;
				}
			}
			else if (BG_IsTeamGametype(cgs.gametype))
			{
				centity_t *hitEnt = &cg_entities[cg.snap->ps.rocketLockIndex];
				if (hitEnt->currentState.eType == ET_NPC &&
					hitEnt->currentState.NPC_class == CLASS_VEHICLE &&
					hitEnt->currentState.owner < ENTITYNUM_WORLD)
				{ //this is a vehicle, if it has a pilot and that pilot is on my team, then...
					if (hitEnt->currentState.owner < MAX_CLIENTS)
					{
						ci = &cgs.clientinfo[hitEnt->currentState.owner];
					}
					else
					{
						ci = cg_entities[hitEnt->currentState.owner].npcClient;
					}
					if (ci && ci->team == cgs.clientinfo[cg.snap->ps.clientNum].team)
					{
						return;
					}
				}
			}
		}
	}

	if (cg.snap->ps.rocketLockTime != -1)
	{
		lastvalidlockdif = dif;
	}
	else
	{
		dif = lastvalidlockdif;
	}

	if ( !cent )
	{
		return;
	}

	VectorCopy( cent->lerpOrigin, org );

	if ( CG_WorldCoordToScreenCoord( org, &cx, &cy ))
	{
		// we care about distance from enemy to eye, so this is good enough
		float sz = Distance( cent->lerpOrigin, cg.refdef.vieworg ) / 1024.0f; 
		
		if ( sz > 1.0f )
		{
			sz = 1.0f;
		}
		else if ( sz < 0.0f )
		{
			sz = 0.0f;
		}

		sz = (1.0f - sz) * (1.0f - sz) * 32 + 6;

		//[Asteroids]
		if ( cg.snap->ps.m_iVehicleNum )
		{
			sz *= 2.0f;
		}
		//[/Asteroids]

		cy += sz * 0.5f;
		
		if ( dif < 0 )
		{
			oldDif = 0;
			return;
		}
		else if ( dif > 8 )
		{
			dif = 8;
		}

		// do sounds
		if ( oldDif != dif )
		{
			if ( dif == 8 )
			{
				if ( cg.snap->ps.m_iVehicleNum )
				{
					trap_S_StartSound( org, 0, CHAN_AUTO, trap_S_RegisterSound( "sound/vehicles/weapons/common/lock.wav" ));
				}
				else
				{
					trap_S_StartSound( org, 0, CHAN_AUTO, trap_S_RegisterSound( "sound/weapons/rocket/lock.wav" ));
				}
			}
			else
			{
				if ( cg.snap->ps.m_iVehicleNum )
				{
					trap_S_StartSound( org, 0, CHAN_AUTO, trap_S_RegisterSound( "sound/vehicles/weapons/common/tick.wav" ));
				}
				else
				{
					trap_S_StartSound( org, 0, CHAN_AUTO, trap_S_RegisterSound( "sound/weapons/rocket/tick.wav" ));
				}
			}
		}

		oldDif = dif;

		for ( i = 0; i < dif; i++ )
		{
			color[0] = 1.0f;
			color[1] = 0.0f;
			color[2] = 0.0f;
			color[3] = 0.1f * i + 0.2f;

			trap_R_SetColor( color );

			// our slices are offset by about 45 degrees.
			CG_DrawRotatePic( cx - sz, cy - sz, sz, sz, i * 45.0f, trap_R_RegisterShaderNoMip( "gfx/2d/wedge" ));
		}

		// we are locked and loaded baby
		if ( dif == 8 )
		{
			color[0] = color[1] = color[2] = sin( cg.time * 0.05f ) * 0.5f + 0.5f;
			color[3] = 1.0f; // this art is additive, so the alpha value does nothing

			trap_R_SetColor( color );

			CG_DrawPic( cx - sz, cy - sz * 2, sz * 2, sz * 2, trap_R_RegisterShaderNoMip( "gfx/2d/lock" ));
		}
	}
}

extern void CG_CalcVehMuzzle(Vehicle_t *pVeh, centity_t *ent, int muzzleNum);
qboolean CG_CalcVehicleMuzzlePoint( int entityNum, vec3_t start, vec3_t d_f, vec3_t d_rt, vec3_t d_up)
{
	centity_t *vehCent = &cg_entities[entityNum];
	if ( vehCent->m_pVehicle && vehCent->m_pVehicle->m_pVehicleInfo->type == VH_FLOATER
		&& !cg.predictedPlayerState.generic1 )
	{
		VectorCopy( cg.refdef.vieworg, start );
		VectorCopy( cg.refdef.viewaxis[0], d_f );
		VectorCopy( cg.refdef.viewaxis[1], d_rt );
		VectorCopy( cg.refdef.viewaxis[2], d_up );
		return qtrue;
	}

	/*
	 * Open Battlefront Project R109: a VH_WALKER may also use the same
	 * negative-passenger pilot-controlled articulated turret as the T1-B.
	 * Do not take the stock walker crosshair shortcut for that case: it traces
	 * from the hull/view angles and therefore becomes visibly detached from the
	 * independently rotated turret.  Let the existing pilot-turret path below
	 * calculate the crosshair from the actual rotated Ghoul2 muzzle matrices.
	 */
	if ( vehCent->m_pVehicle
		&& vehCent->m_pVehicle->m_pVehicleInfo->type == VH_WALKER
		&& !(vehCent->m_pVehicle->m_pVehicleInfo->turret[0].iAmmoMax
			&& vehCent->m_pVehicle->m_pVehicleInfo->turret[0].passengerNum < 0) )
	{//draw from barrels
		VectorCopy( vehCent->lerpOrigin, start );
		start[2] += vehCent->m_pVehicle->m_pVehicleInfo->height-DEFAULT_MINS_2-48;
		AngleVectors( vehCent->lerpAngles, d_f, d_rt, d_up );
		/*
		mdxaBone_t		boltMatrix;
		int				bolt;
		vec3_t			yawOnlyAngles;
		
		VectorSet( yawOnlyAngles, 0, vehCent->lerpAngles[YAW], 0 );

		bolt = trap_G2API_AddBolt( vehCent->ghoul2, 0, "*flash1");
		trap_G2API_GetBoltMatrix( vehCent->ghoul2, 0, bolt, &boltMatrix, 
									yawOnlyAngles, vehCent->lerpOrigin, cg.time, 
									NULL, vehCent->modelScale );

		// work the matrix axis stuff into the original axis and origins used.
		BG_GiveMeVectorFromMatrix( &boltMatrix, ORIGIN, start );
		BG_GiveMeVectorFromMatrix( &boltMatrix, POSITIVE_X, d_f );
		VectorClear( d_rt );//don't really need this, do we?
		VectorClear( d_up );//don't really need this, do we?
		*/
	}
	else
	{
		/*
		 * Open Battlefront Project: pilot-controlled articulated vehicle turret.
		 * A negative passengerNum is the game-side sentinel for a turret driven
		 * by the vehicle pilot.  The stock crosshair code only handled passenger
		 * gunners (generic1), so a T1-B pilot fell through to the hull angles.
		 * Trace from the actual rotated Ghoul2 muzzle matrices instead.
		 */
		if ( !cg.predictedPlayerState.generic1
			&& vehCent->m_pVehicle
			&& vehCent->m_pVehicle->m_pVehicleInfo )
		{
			int turretNum;

			for ( turretNum = 0; turretNum < MAX_VEHICLE_TURRETS; turretNum++ )
			{
				turretStats_t *turretStats = &vehCent->m_pVehicle->m_pVehicleInfo->turret[turretNum];

				if ( turretStats->iAmmoMax && turretStats->passengerNum < 0 )
				{
					if (vehCent->m_pVehicle->m_pVehicleInfo->stationary)
					{
						Vehicle_t *v = vehCent->m_pVehicle;
						vec3_t pos = {0,0,0}, dir = {0,0,0};
						int m, count = 0;
						for (m = 0; m < MAX_VEHICLE_MUZZLES; ++m)
						{
							if (v->m_pVehicleInfo->weapMuzzle[m] != turretStats->iWeapon ||
								v->m_iMuzzleTag[m] < 0) continue;
							v->m_iMuzzleTime[m] = 0;
							CG_CalcVehMuzzle(v, vehCent, m);
							VectorAdd(pos, v->m_vMuzzlePos[m], pos);
							VectorAdd(dir, v->m_vMuzzleDir[m], dir);
							++count;
						}
						if (count)
						{
							VectorScale(pos, 1.0f/count, start);
							VectorNormalize2(dir, d_f);
							VectorClear(d_rt); VectorClear(d_up);
							return qtrue;
						}
					}
					/*
					 * Khetanna V10 / generic pilot-turret crosshair correction:
					 * the visible reticle is the centre of the rendered camera, not
					 * a line projected forward from the distant physical muzzle.
					 * Trace crosshair queries from the exact rendered view.  The
					 * server converges the real muzzle projectile on this same
					 * camera-space target.
					 */
					VectorCopy( cg.refdef.vieworg, start );
					VectorCopy( cg.refdef.viewaxis[0], d_f );
					VectorClear( d_rt );
					VectorClear( d_up );
					return qtrue;
				}
			}
		}

		//check to see if we're a turret gunner on this vehicle
		if ( cg.predictedPlayerState.generic1 )//as a passenger
		{//passenger in a vehicle
			if ( vehCent->m_pVehicle
				&& vehCent->m_pVehicle->m_pVehicleInfo 
				&& vehCent->m_pVehicle->m_pVehicleInfo->maxPassengers )
			{//a vehicle capable of carrying passengers
				int turretNum;
				for ( turretNum = 0; turretNum < MAX_VEHICLE_TURRETS; turretNum++ )
				{
					if ( vehCent->m_pVehicle->m_pVehicleInfo->turret[turretNum].iAmmoMax )
					{// valid turret
						if ( vehCent->m_pVehicle->m_pVehicleInfo->turret[turretNum].passengerNum == cg.predictedPlayerState.generic1 )
						{//I control this turret
							//Go through all muzzles, average their positions and directions and use the result for crosshair trace
							int vehMuzzle, numMuzzles = 0;
							vec3_t	muzzlesAvgPos={0},muzzlesAvgDir={0};
							int	i;

							for ( i = 0; i < MAX_VEHICLE_TURRET_MUZZLES; i++ )
							{
								vehMuzzle = vehCent->m_pVehicle->m_pVehicleInfo->turret[turretNum].iMuzzle[i];
								if ( vehMuzzle )
								{
									vehMuzzle -= 1;
									CG_CalcVehMuzzle( vehCent->m_pVehicle, vehCent, vehMuzzle );
									VectorAdd( muzzlesAvgPos, vehCent->m_pVehicle->m_vMuzzlePos[vehMuzzle], muzzlesAvgPos );
									VectorAdd( muzzlesAvgDir, vehCent->m_pVehicle->m_vMuzzleDir[vehMuzzle], muzzlesAvgDir );
									numMuzzles++;
								}
								if ( numMuzzles )
								{
									VectorScale( muzzlesAvgPos, 1.0f/(float)numMuzzles, start );
									VectorScale( muzzlesAvgDir, 1.0f/(float)numMuzzles, d_f );
									VectorClear( d_rt );
									VectorClear( d_up );
									return qtrue;
								}
							}
						}
					}
				}
			}
		}
		VectorCopy( vehCent->lerpOrigin, start );
		AngleVectors( vehCent->lerpAngles, d_f, d_rt, d_up );
	}
	return qfalse;
}

//calc the muzzle point from the e-web itself
void CG_CalcEWebMuzzlePoint(centity_t *cent, vec3_t start, vec3_t d_f, vec3_t d_rt, vec3_t d_up)
{
	int bolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*cannonflash");

	assert(bolt != -1);

	if (bolt != -1)
	{
		mdxaBone_t boltMatrix;

		trap_G2API_GetBoltMatrix_NoRecNoRot(cent->ghoul2, 0, bolt, &boltMatrix, cent->lerpAngles, cent->lerpOrigin, cg.time, NULL, cent->modelScale);
		BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, start);
		BG_GiveMeVectorFromMatrix(&boltMatrix, NEGATIVE_X, d_f);

		//these things start the shot a little inside the bbox to assure not starting in something solid
		VectorMA(start, -16.0f, d_f, start);

		//I guess
		VectorClear( d_rt );//don't really need this, do we?
		VectorClear( d_up );//don't really need this, do we?
	}
}

/*
=================
CG_`Entity
=================
*/
#define MAX_XHAIR_DIST_ACCURACY	20000.0f
static void CG_ScanForCrosshairEntity(void) {
	trace_t trace;
	vec3_t start = { 0 }, end = { 0 };
	vec3_t d_f = { 0 }, d_rt = { 0 }, d_up = { 0 };  // Ensure these vectors are initialized to 0
	int content;
	int ignore;
	qboolean bVehCheckTraceFromCamPos = qfalse;

	ignore = cg.predictedPlayerState.clientNum;

	if (cg_dynamicCrosshair.integer) {
		// Initialize directional vectors for calculations (already done above)
		if (cg.predictedPlayerState.m_iVehicleNum && (cg.predictedPlayerState.eFlags & EF_NODRAW)) {
			// We're inside a vehicle, adjust crosshair accordingly
			centity_t* veh = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];
			qboolean gunner = qfalse;

			// Adjusting for the vehicle's muzzle point or other calculations
			ignore = cg.predictedPlayerState.m_iVehicleNum;
			gunner = CG_CalcVehicleMuzzlePoint(cg.predictedPlayerState.m_iVehicleNum, start, d_f, d_rt, d_up);

			if (veh->m_pVehicle && veh->m_pVehicle->m_pVehicleInfo &&
				veh->m_pVehicle->m_pVehicleInfo->type == VH_FIGHTER &&
				cg.distanceCull > MAX_XHAIR_DIST_ACCURACY && !gunner) {
				// Additional logic for checking the trace if we're in a vehicle
				bVehCheckTraceFromCamPos = qtrue;
			}
		}
		else if (cg.snap && cg.snap->ps.weapon == WP_EMPLACED_GUN && cg.snap->ps.emplacedIndex &&
			cg_entities[cg.snap->ps.emplacedIndex].ghoul2 && cg_entities[cg.snap->ps.emplacedIndex].currentState.weapon == WP_NONE) {
			// Locked into an emplaced gun, calculate the muzzle point
			CG_CalcEWebMuzzlePoint(&cg_entities[cg.snap->ps.emplacedIndex], start, d_f, d_rt, d_up);
		}
		else {
			if (cg.snap && cg.snap->ps.weapon == WP_EMPLACED_GUN && cg.snap->ps.emplacedIndex) {
				vec3_t pitchConstraint;

				ignore = cg.snap->ps.emplacedIndex;

				VectorCopy(cg.refdef.viewangles, pitchConstraint);
				if (cg.renderingThirdPerson) {
					VectorCopy(cg.predictedPlayerState.viewangles, pitchConstraint);
				}
				else {
					VectorCopy(cg.refdef.viewangles, pitchConstraint);
				}

				if (pitchConstraint[PITCH] > 40) {
					pitchConstraint[PITCH] = 40;
				}

				AngleVectors(pitchConstraint, d_f, d_rt, d_up);
			}
			else {
				if (cg.snap) {
					vec3_t pitchConstraint;

					if (cg.renderingThirdPerson) {
						VectorCopy(cg.predictedPlayerState.viewangles, pitchConstraint);
					}
					else {
						VectorCopy(cg.refdef.viewangles, pitchConstraint);
					}

					AngleVectors(pitchConstraint, d_f, d_rt, d_up);
				}
			}
			if (cg.snap) {
				CG_CalcMuzzlePoint(cg.snap->ps.clientNum, start);
			}
		}

		// Make sure start is calculated before we use it in the following line
		VectorMA(start, cg.distanceCull, d_f, end);
	}
	else {
		// If dynamic crosshair isn't enabled, use default logic
		VectorCopy(cg.refdef.vieworg, start);  // Ensure start is set here
		VectorMA(start, 131072, cg.refdef.viewaxis[0], end);
	}

	// Additional checks for dynamic crosshair precision
	if (cg_dynamicCrosshair.integer && cg_dynamicCrosshairPrecision.integer) {
		// Perform trace using ghoul2 models in mind
		CG_G2Trace(&trace, start, vec3_origin, vec3_origin, end, ignore, CONTENTS_SOLID | CONTENTS_BODY);

		if (bVehCheckTraceFromCamPos) {
			// Handle vehicle-specific trace logic
			centity_t* veh = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];
			trace_t extraTrace;
			vec3_t viewDir2End, extraEnd;
			float minAutoAimDist = Distance(veh->lerpOrigin, cg.refdef.vieworg) + (veh->m_pVehicle->m_pVehicleInfo->length / 2.0f) + 200.0f;

			VectorSubtract(end, cg.refdef.vieworg, viewDir2End);
			VectorNormalize(viewDir2End);
			VectorMA(cg.refdef.vieworg, MAX_XHAIR_DIST_ACCURACY, viewDir2End, extraEnd);
			CG_G2Trace(&extraTrace, cg.refdef.vieworg, vec3_origin, vec3_origin, extraEnd, ignore, CONTENTS_SOLID | CONTENTS_BODY);

			if (!extraTrace.allsolid && !extraTrace.startsolid) {
				if (extraTrace.fraction < 1.0f) {
					if ((extraTrace.fraction * MAX_XHAIR_DIST_ACCURACY) > minAutoAimDist) {
						if (((extraTrace.fraction * MAX_XHAIR_DIST_ACCURACY) - Distance(veh->lerpOrigin, cg.refdef.vieworg)) < (trace.fraction * cg.distanceCull)) {
							memcpy(&trace, &extraTrace, sizeof(trace_t));
						}
					}
				}
			}
		}
	}
	else {
		CG_Trace(&trace, start, vec3_origin, vec3_origin, end, ignore, CONTENTS_SOLID | CONTENTS_BODY);
	}

	// Handle entity interaction when trace hits
	if (trace.entityNum < MAX_CLIENTS) {
		if (cg.snap && CG_IsMindTricked(cg_entities[trace.entityNum].currentState.trickedentindex,
			cg.snap->ps.clientNum)) {
			if (cg.crosshairClientNum == trace.entityNum) {
				cg.crosshairClientNum = ENTITYNUM_NONE;
				cg.crosshairClientTime = 0;
			}

			CG_DrawCrosshair(trace.endpos, 0);
			return;
		}
	}

	// Handle crosshair and drawing based on team and other conditions
	if (cg.snap && cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR) {
		if (trace.entityNum < ENTITYNUM_WORLD) {
			cg.crosshairClientNum = trace.entityNum;
			cg.crosshairClientTime = cg.time;

			if (cg.crosshairClientNum < ENTITYNUM_WORLD) {
				centity_t* veh = &cg_entities[cg.crosshairClientNum];
				if (veh->currentState.eType == ET_NPC &&
					veh->currentState.NPC_class == CLASS_VEHICLE &&
					veh->currentState.owner < MAX_CLIENTS) {
					cg.crosshairClientNum = veh->currentState.owner;
					cg.crosshairVehNum = veh->currentState.number;
					cg.crosshairVehTime = cg.time;
				}
			}

			CG_DrawCrosshair(trace.endpos, 1);
		}
		else {
			CG_DrawCrosshair(trace.endpos, 0);
		}
	}

	// Handle fading in fog or invalid locations
	if (trace.entityNum >= MAX_CLIENTS) {
		return;
	}

	content = trap_CM_PointContents(trace.endpos, 0);
	if (content & CONTENTS_FOG) {
		return;
	}

	cg.crosshairClientNum = trace.entityNum;
	cg.crosshairClientTime = cg.time;
}

void CG_SanitizeString( char *in, char *out )
{
	int i = 0;
	int r = 0;

	while (in[i])
	{
		if (i >= 128-1)
		{ //the ui truncates the name here..
			break;
		}

		if ( in[i] == Q_COLOR_ESCAPE )
		{
			int colorLength = Q_ColorStringLength( &in[i] );

			if ( colorLength )
			{
				i += colorLength;
				continue;
			}

			i++;
			continue;
		}

		if (in[i] < 32)
		{
			i++;
			continue;
		}

		out[r] = in[i];
		r++;
		i++;
	}
	out[r] = 0;
}

/*
=====================
CG_DrawCrosshairNames
=====================
*/
static void CG_DrawCrosshairNames( void ) {
	float		*color;
	vec4_t		tcolor;
	char		*name;
	char		sanitized[1024];
	int			baseColor;
	qboolean	isVeh = qfalse;

	//[CoOp]
	if(in_camera)
	{//no crosshair while in cutscenes
		return;
	}
	//[/CoOp]

	if ( !cg_drawCrosshair.integer ) {
		return;
	}

	// scan the known entities to see if the crosshair is sighted on one
	CG_ScanForCrosshairEntity();

	if ( !cg_drawCrosshairNames.integer ) {
		return;
	}
	//rww - still do the trace, our dynamic crosshair depends on it

	if (cg.crosshairClientNum >= 0 && cg.crosshairClientNum < ENTITYNUM_WORLD)
	{
		centity_t *veh = &cg_entities[cg.crosshairClientNum];

		if (veh->currentState.eType == ET_NPC &&
			veh->currentState.NPC_class == CLASS_VEHICLE &&
			veh->currentState.owner >= 0 && veh->currentState.owner < MAX_CLIENTS)
		{ //draw the name of the pilot then
			cg.crosshairClientNum = veh->currentState.owner;
			cg.crosshairVehNum = veh->currentState.number;
			cg.crosshairVehTime = cg.time;
			isVeh = qtrue; //so we know we're drawing the pilot's name
		}
	}

	if (cg.crosshairClientNum < 0 || cg.crosshairClientNum >= MAX_CLIENTS)
	{
		return;
	}

	if (cg_entities[cg.crosshairClientNum].currentState.powerups & (1 << PW_CLOAKED))
	{
		return;
	}

	// draw the name of the player being looked at
	color = CG_FadeColor( cg.crosshairClientTime, 1000 );
	if ( !color ) {
		trap_R_SetColor( NULL );
		return;
	}

	name = cgs.clientinfo[ cg.crosshairClientNum ].name;

	//[CoOp]
	//make other players show as allies in CoOp
	//if (cgs.gametype >= GT_TEAM)
	if (BG_IsTeamGametype(cgs.gametype))
	//[/CoOp]
	{
		//if (cgs.gametype == GT_SIEGE)
		if (1)
		{ //instead of team-based we'll make it oriented based on which team we're on
			if (cgs.clientinfo[cg.crosshairClientNum].team == cg.predictedPlayerState.persistant[PERS_TEAM])
			{
				baseColor = CT_GREEN;
			}
			else
			{
				baseColor = CT_RED;
			}
		}
		else
		{
			if (cgs.clientinfo[cg.crosshairClientNum].team == TEAM_RED)
			{
				baseColor = CT_RED;
			}
			else
			{
				baseColor = CT_BLUE;
			}
		}
	}
	else
	{
		//baseColor = CT_WHITE;
		if (cgs.gametype == GT_POWERDUEL &&
			cgs.clientinfo[cg.snap->ps.clientNum].team != TEAM_SPECTATOR &&
			cgs.clientinfo[cg.crosshairClientNum].duelTeam == cgs.clientinfo[cg.predictedPlayerState.clientNum].duelTeam)
		{ //on the same duel team in powerduel, so he's a friend
			baseColor = CT_GREEN;
		}
		else
		{
			baseColor = CT_RED; //just make it red in nonteam modes since everyone is hostile and crosshair will be red on them too
		}
	}

	if (cg.snap->ps.duelInProgress)
	{
		if (cg.crosshairClientNum != cg.snap->ps.duelIndex)
		{ //grey out crosshair for everyone but your foe if you're in a duel
			baseColor = CT_BLACK;
		}
	}
	else if (cg_entities[cg.crosshairClientNum].currentState.bolt1)
	{ //this fellow is in a duel. We just checked if we were in a duel above, so
	  //this means we aren't and he is. Which of course means our crosshair greys out over him.
		baseColor = CT_BLACK;
	}

	tcolor[0] = colorTable[baseColor][0];
	tcolor[1] = colorTable[baseColor][1];
	tcolor[2] = colorTable[baseColor][2];
	tcolor[3] = color[3]*0.5f;

	CG_SanitizeString(name, sanitized);
	if (cg.scoreBoardShowing) return;

	if (isVeh)
	{
		char str[MAX_STRING_CHARS];
		Com_sprintf(str, MAX_STRING_CHARS, "%s (pilot)", sanitized);
		CG_OBPDrawBoundedText(OBP_HUD_TARGET_LEFT, OBP_HUD_TARGET_TOP, OBP_HUD_TARGET_RIGHT - OBP_HUD_TARGET_LEFT, OBP_HUD_TEXT_HEIGHT, str, 1.0f, FONT_MEDIUM, tcolor, qtrue);
	}
	else
	{
		CG_OBPDrawBoundedText(OBP_HUD_TARGET_LEFT, OBP_HUD_TARGET_TOP, OBP_HUD_TARGET_RIGHT - OBP_HUD_TARGET_LEFT, OBP_HUD_TEXT_HEIGHT, sanitized, 1.0f, FONT_MEDIUM, tcolor, qtrue);
	}

	trap_R_SetColor( NULL );
}


//==============================================================================

/*
=================
CG_DrawSpectator
=================
*/
static void CG_DrawSpectator(void)
{
    const char *s;
    const float centerLeft = OBP_HUD_MESSAGE_LEFT, centerWidth = OBP_HUD_MESSAGE_RIGHT - OBP_HUD_MESSAGE_LEFT;
    if (!cg.snap || cg.scoreBoardShowing) return;

    s = CG_GetStringEdString("MP_INGAME", "SPECTATOR");
    if ((cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL) &&
        cgs.duelist1 >= 0 && cgs.duelist1 < MAX_CLIENTS &&
        cgs.duelist2 >= 0 && cgs.duelist2 < MAX_CLIENTS) {
        char text[1024];
        if (cgs.gametype == GT_POWERDUEL && cgs.duelist3 >= 0 &&
            cgs.duelist3 < MAX_CLIENTS) {
            Com_sprintf(text, sizeof(text), "%s^7 %s %s^7 %s %s",
                cgs.clientinfo[cgs.duelist1].name,
                CG_GetStringEdString("MP_INGAME", "SPECHUD_VERSUS"),
                cgs.clientinfo[cgs.duelist2].name,
                CG_GetStringEdString("MP_INGAME", "AND"),
                cgs.clientinfo[cgs.duelist3].name);
        } else {
            Com_sprintf(text, sizeof(text), "%s^7 %s %s",
                cgs.clientinfo[cgs.duelist1].name,
                CG_GetStringEdString("MP_INGAME", "SPECHUD_VERSUS"),
                cgs.clientinfo[cgs.duelist2].name);
        }
        CG_OBPDrawBoundedText(centerLeft, OBP_HUD_SPECTATOR_TOP, centerWidth, OBP_HUD_TEXT_HEIGHT,
            text, 1.0f, FONT_MEDIUM, colorWhite, qtrue);
        trap_R_SetColor(colorTable[CT_WHITE]);
        if (cg_drawTargetHealth.integer && cgs.gametype == GT_DUEL && cgs.showDuelHealths >= 1) {
            CG_DrawDuelistHealth(5, 372, 64, 8, 1);
            CG_DrawDuelistHealth(SCREEN_WIDTH - 5 - 64, 372, 64, 8, 2);
        }
        if (cgs.gametype != GT_POWERDUEL) {
            Com_sprintf(text, sizeof(text), "%i/%i",
                cgs.clientinfo[cgs.duelist1].score, cgs.fraglimit);
            CG_OBPDrawBoundedText(5, 448, 89, OBP_HUD_TEXT_HEIGHT,
                text, 1.0f, FONT_MEDIUM, colorWhite, qtrue);
            Com_sprintf(text, sizeof(text), "%i/%i",
                cgs.clientinfo[cgs.duelist2].score, cgs.fraglimit);
            CG_OBPDrawBoundedText(507, 448, 128, OBP_HUD_TEXT_HEIGHT,
                text, 1.0f, FONT_MEDIUM, colorWhite, qtrue);
        }
    } else {
        CG_OBPDrawBoundedText(centerLeft, OBP_HUD_SPECTATOR_TOP, centerWidth, OBP_HUD_TEXT_HEIGHT,
            s, 1.0f, FONT_MEDIUM, colorWhite, qtrue);
    }
    s = CG_GetStringEdString("MP_INGAME",
        cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL ?
            "WAITING_TO_PLAY" : "SPEC_CHOOSEJOIN");
    CG_OBPDrawBoundedText(centerLeft, OBP_HUD_SPECTATOR_HINT_TOP, centerWidth, OBP_HUD_CAPTION_HEIGHT,
        s, OBP_HUD_CAPTION_SCALE, FONT_MEDIUM, colorWhite, qtrue);
}

/*
=================
CG_DrawVote
=================
*/
static void CG_DrawVote(void) {
	const char	*s;
	int		sec;
	char							sYes[20];
	char							sNo[20];
	char							sVote[20];
	char							sCmd[100];
	//[VoteSys]
	char							sParm[100];
	//const char*						sParm = 0;
	//[/VoteSys]

	if ( !cgs.voteTime ) {
		return;
	}

	// play a talk beep whenever it is modified
	if ( cgs.voteModified ) {
		cgs.voteModified = qfalse;
//		trap_S_StartLocalSound( cgs.media.talkSound, CHAN_LOCAL_SOUND );
	}

	sec = ( VOTE_TIME - ( cg.time - cgs.voteTime ) ) / 1000;
	if ( sec < 0 ) {
		sec = 0;
	}

	//[VoteSys]
	memset(sYes, 0, sizeof(sYes));
	memset(sNo, 0, sizeof(sNo));
	memset(sVote, 0, sizeof(sVote));
	memset(sCmd, 0, sizeof(sCmd));
	memset(sParm, 0, sizeof(sParm));
	//[/VoteSys]

	if (Q_stricmpn(cgs.voteString, "map_restart", 11)==0)
	{
		//[VoteSys]
		Q_strncpyz(sCmd, CG_GetStringEdString("MENUS", "RESTART_MAP"), sizeof(sCmd));
		//trap_SP_GetStringTextString("MENUS_RESTART_MAP", sCmd, sizeof(sCmd) );
		//[/VoteSys]
	}
	else if (Q_stricmpn(cgs.voteString, "vstr nextmap", 12)==0)
	{
		//[VoteSys]
		Q_strncpyz(sCmd, CG_GetStringEdString("MENUS", "NEXT_MAP"), sizeof(sCmd));
		//trap_SP_GetStringTextString("MENUS_NEXT_MAP", sCmd, sizeof(sCmd) );
		//[/VoteSys]
	}
	else if (Q_stricmpn(cgs.voteString, "g_doWarmup", 10)==0)
	{
		//[VoteSys]
		Q_strncpyz(sCmd, CG_GetStringEdString("MENUS", "WARMUP"), sizeof(sCmd));
		//trap_SP_GetStringTextString("MENUS_WARMUP", sCmd, sizeof(sCmd) );
		//[/VoteSys]
	}
	else if (Q_stricmpn(cgs.voteString, "g_gametype", 10)==0)
	{
		//[VoteSys]
		Q_strncpyz(sCmd, CG_GetStringEdString("MENUS", "GAME_TYPE"), sizeof(sCmd));
		//trap_SP_GetStringTextString("MENUS_GAME_TYPE", sCmd, sizeof(sCmd) );
		//[/VoteSys]
		if      ( Q_stricmp("Free For All", cgs.voteString+11)==0 )
		{
			//[VoteSys]
			Q_strncpyz(sParm, CG_GetStringEdString("MENUS", "FREE_FOR_ALL"), sizeof(sParm));
			//sParm = CG_GetStringEdString("MENUS", "FREE_FOR_ALL");
			//[/VoteSys]
		}
		else if ( Q_stricmp("Duel", cgs.voteString+11)==0 )
		{
			//[VoteSys]
			Q_strncpyz(sParm, CG_GetStringEdString("MENUS", "DUEL"), sizeof(sParm));
			//sParm = CG_GetStringEdString("MENUS", "DUEL");
			//[/VoteSys]
		}
		else if ( Q_stricmp("Jedi Master", cgs.voteString+11)==0 )
		{
			//[VoteSys]
			Q_strncpyz(sParm, CG_GetStringEdString("OBP_MENUS", "JEDIMASTER"), sizeof(sParm));
			//sParm = CG_GetStringEdString("OBP_MENUS", "JEDIMASTER");
			//[/VoteSys]
		}
		else if ( Q_stricmp("Holocron FFA", cgs.voteString+11)==0  )
		{
			//[VoteSys]
			Q_strncpyz(sParm, CG_GetStringEdString("MENUS", "HOLOCRON_FFA"), sizeof(sParm));
			//sParm = CG_GetStringEdString("MENUS", "HOLOCRON_FFA");
			//[/VoteSys]
		}
		else if ( Q_stricmp("Power Duel", cgs.voteString+11)==0  )
		{
			//[VoteSys]
			Q_strncpyz(sParm, CG_GetStringEdString("MENUS", "POWERDUEL"), sizeof(sParm));
			//sParm = CG_GetStringEdString("MENUS", "POWERDUEL");
			//[/VoteSys]
		}
		else if ( Q_stricmp("Team FFA", cgs.voteString+11)==0  )
		{
			//[VoteSys]
			Q_strncpyz(sParm, CG_GetStringEdString("MENUS", "TEAM_FFA"), sizeof(sParm));
			//sParm = CG_GetStringEdString("MENUS", "TEAM_FFA");
			//[/VoteSys]
		}
		else if ( Q_stricmp("Siege", cgs.voteString+11)==0  )
		{
			//[VoteSys]
			Q_strncpyz(sParm, CG_GetStringEdString("MENUS", "SIEGE"), sizeof(sParm));
			//sParm = CG_GetStringEdString("MENUS", "SIEGE");
			//[/VoteSys]
		}
		else if ( Q_stricmp("Capture the Flag", cgs.voteString+11)==0  )
		{
			//[VoteSys]
			Q_strncpyz(sParm, CG_GetStringEdString("MENUS", "CAPTURE_THE_FLAG"), sizeof(sParm));
			//sParm = CG_GetStringEdString("MENUS", "CAPTURE_THE_FLAG");
			//[/VoteSys]
		}
		else if ( Q_stricmp("Capture the Ysalamiri", cgs.voteString+11)==0  )
		{
			Q_strncpyz(sParm, CG_GetStringEdString("MENUS", "CAPTURE_THE_YSALIMARI"), sizeof(sParm));
			//sParm = CG_GetStringEdString("MENUS", "CAPTURE_THE_YSALIMARI");
		}
		//[CoOp]
		//[VoteSys]
		else if ( Q_stricmp("Cooperative", cgs.voteString+11)==0 ||
			Q_stricmp("Single Player", cgs.voteString+11)==0 )
		{
			
			Q_strncpyz(sParm, CG_GetStringEdString("OBP_MENUS", "COOP"), sizeof(sParm));
			//sParm = CG_GetStringEdString("OBP_MENUS", "COOP");
		}
		//[/VoteSys]
		//[/CoOp]
		//[VoteSys]
		else
		{
			Q_strncpyz(sParm, CG_GetStringEdString("MENUS", "SAGA"), sizeof(sParm));
			//sParm = CG_GetStringEdString("MENUS", "SAGA");
		}
		//[/VoteSys]
	}
	else if (Q_stricmpn(cgs.voteString, "map", 3)==0)
	{
		//[VoteSys]
		Q_strncpyz(sCmd, CG_GetStringEdString("MENUS", "NEW_MAP"), sizeof(sCmd));
		Q_strncpyz(sParm, cgs.voteString+4, sizeof(sParm));
		//trap_SP_GetStringTextString("MENUS_NEW_MAP", sCmd, sizeof(sCmd) );
		//sParm = cgs.voteString+4;
		//[/VoteSys]
	}

	else if (Q_stricmpn(cgs.voteString, "kick", 4)==0)
	{
		//[VoteSys]
		Q_strncpyz(sCmd, CG_GetStringEdString("MENUS", "KICK_PLAYER"), sizeof(sCmd));
		Q_strncpyz(sParm, cgs.voteString+5, sizeof(sParm));
		//trap_SP_GetStringTextString("MENUS_KICK_PLAYER", sCmd, sizeof(sCmd) );
		//sParm = cgs.voteString+5;
		//[/VoteSys]
	}
	//[VoteSys]
	else if (Q_stricmpn(cgs.voteString, "timelimit", 9)==0)
	{
		Q_strncpyz(sCmd, CG_GetStringEdString("MP_INGAME", "TIMELIMIT"), sizeof(sCmd));
		Q_strncpyz(sParm, cgs.voteString+10, sizeof(sParm));
	}
	else if (Q_stricmpn(cgs.voteString, "fraglimit", 9)==0)
	{
		Q_strncpyz(sCmd, CG_GetStringEdString("MP_INGAME", "FRAGLIMIT"), sizeof(sCmd));
		Q_strncpyz(sParm, cgs.voteString+10, sizeof(sParm));
	}
	else if (Q_stricmpn(cgs.voteString, "capturelimit", 12)==0)
	{
		Q_strncpyz(sCmd, CG_GetStringEdString("MP_INGAME", "CAPTURELIMIT"), sizeof(sCmd));
		Q_strncpyz(sParm, cgs.voteString+13, sizeof(sParm));
	}
	else
	{
		Q_strncpyz(sCmd, cgs.voteString, sizeof(sCmd));
	}

	Q_strncpyz(sVote, CG_GetStringEdString("MENUS", "VOTE"), sizeof(sVote));
	Q_strncpyz(sYes, CG_GetStringEdString("MENUS", "YES"), sizeof(sYes));
	Q_strncpyz(sNo, CG_GetStringEdString("MENUS", "NO"), sizeof(sNo));
	//trap_SP_GetStringTextString("MENUS_VOTE", sVote, sizeof(sVote) );
	//trap_SP_GetStringTextString("MENUS_YES", sYes, sizeof(sYes) );
	//trap_SP_GetStringTextString("MENUS_NO",  sNo,  sizeof(sNo) );

	if (sParm[0])
	//if (sParm[0])
	//[/VoteSys]
	{
		s = va("%s(%i):<%s %s>", sVote, sec, sCmd, sParm);
	}
	else
	{
		s = va("%s(%i):<%s>", sVote, sec, sCmd);
	}
	CG_OBPDrawNotice(s);
	s = CG_GetStringEdString("MP_INGAME", "OR_PRESS_ESC_THEN_CLICK_VOTE");	//	s = "or press ESC then click Vote";
	CG_OBPDrawNotice(va("%s:%i %s:%i  %s", sYes, cgs.voteYes, sNo, cgs.voteNo, s));
}

/*
=================
CG_DrawTeamVote
=================
*/
static void CG_DrawTeamVote(void)
{
    const char *s;
    int sec, cs_offset, clientNum;
    if (!cg.snap) return;
    clientNum = cg.snap->ps.clientNum;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS) return;
    if (cgs.clientinfo[clientNum].team == TEAM_RED) cs_offset = 0;
    else if (cgs.clientinfo[clientNum].team == TEAM_BLUE) cs_offset = 1;
    else return;
    if (!cgs.teamVoteTime[cs_offset]) return;

    /* The viewed client's team is authoritative, not client slot zero. */
    cgs.teamVoteModified[cs_offset] = qfalse;
    sec = (VOTE_TIME - (cg.time - cgs.teamVoteTime[cs_offset])) / 1000;
    if (sec < 0) sec = 0;
    s = va("TEAMVOTE(%i) yes:%i no:%i: %s", sec,
        cgs.teamVoteYes[cs_offset], cgs.teamVoteNo[cs_offset],
        cgs.teamVoteString[cs_offset]);
    if (!Q_stricmpn(cgs.teamVoteString[cs_offset], "leader ", 7)) {
        const char *argument = cgs.teamVoteString[cs_offset] + 7;
        char *end;
        long voteIndex = strtol(argument, &end, 10);
        qboolean parsed = end != argument;
        while (*end == ' ') ++end;
        if (parsed && !*end && voteIndex >= 0 && voteIndex < MAX_CLIENTS) {
            s = va("TEAMVOTE(%i) yes:%i no:%i: Make %s^7 the new team leader", sec,
                cgs.teamVoteYes[cs_offset], cgs.teamVoteNo[cs_offset],
                cgs.clientinfo[voteIndex].name);
        }
    }
    CG_OBPDrawNotice(s);
}

static qboolean CG_DrawScoreboard() {
	return CG_DrawOldScoreboard();
#if 0
	static qboolean firstTime = qtrue;
	float fade, *fadeColor;

	if (menuScoreboard) {
		menuScoreboard->window.flags &= ~WINDOW_FORCED;
	}
	if (cg_paused.integer) {
		cg.deferredPlayerLoading = 0;
		firstTime = qtrue;
		return qfalse;
	}

	// should never happen in Team Arena
	if (BG_IsCooperativeGametype(cgs.gametype) && cg.predictedPlayerState.pm_type == PM_INTERMISSION ) {
		cg.deferredPlayerLoading = 0;
		firstTime = qtrue;
		return qfalse;
	}

	// don't draw scoreboard during death while warmup up
	if ( cg.warmup && !cg.showScores ) {
		return qfalse;
	}

	if ( cg.showScores || cg.predictedPlayerState.pm_type == PM_DEAD || cg.predictedPlayerState.pm_type == PM_INTERMISSION ) {
		fade = 1.0;
		fadeColor = colorWhite;
	} else {
		fadeColor = CG_FadeColor( cg.scoreFadeTime, FADE_TIME );
		if ( !fadeColor ) {
			// next time scoreboard comes up, don't print killer
			cg.deferredPlayerLoading = 0;
			cg.killerName[0] = 0;
			firstTime = qtrue;
			return qfalse;
		}
		fade = *fadeColor;
	}																					  


	if (menuScoreboard == NULL) {
		if ( BG_IsTeamGametype(cgs.gametype) ) {
			menuScoreboard = Menus_FindByName("teamscore_menu");
		} else {
			menuScoreboard = Menus_FindByName("score_menu");
		}
	}

	if (menuScoreboard) {
		if (firstTime) {
			CG_SetScoreSelection(menuScoreboard);
			firstTime = qfalse;
		}
		Menu_Paint(menuScoreboard, qtrue);
	}

	// load any models that have been deferred
	if ( ++cg.deferredPlayerLoading > 10 ) {
		CG_LoadDeferredPlayers();
	}

	return qtrue;
#endif
}

/*
=================
CG_DrawIntermission
=================
*/
static void CG_DrawIntermission( void ) {
//	int key;
	//if (cg_singlePlayer.integer) {
	//	CG_DrawCenterString();
	//	return;
	//}
	cg.scoreFadeTime = cg.time;
	cg.scoreBoardShowing = CG_DrawScoreboard();
}

/*
=================
CG_DrawFollow
=================
*/
static qboolean CG_DrawFollow( void ) 
{
	const char	*s;

	if (!cg.snap || cg.snap->ps.clientNum < 0 || cg.snap->ps.clientNum >= MAX_CLIENTS ||
		!(cg.snap->ps.pm_flags & PMF_FOLLOW)) 
	{
		return qfalse;
	}

//	s = "following";
	if (cgs.gametype == GT_POWERDUEL)
	{
		clientInfo_t *ci = &cgs.clientinfo[ cg.snap->ps.clientNum ];

		if (ci->duelTeam == DUELTEAM_LONE)
		{
			s = CG_GetStringEdString("MP_INGAME", "FOLLOWINGLONE");
		}
		else if (ci->duelTeam == DUELTEAM_DOUBLE)
		{
			s = CG_GetStringEdString("MP_INGAME", "FOLLOWINGDOUBLE");
		}
		else
		{
			s = CG_GetStringEdString("MP_INGAME", "FOLLOWING");
		}
	}
	else
	{
		s = CG_GetStringEdString("MP_INGAME", "FOLLOWING");
	}

	CG_OBPDrawNotice(s);

	s = cgs.clientinfo[ cg.snap->ps.clientNum ].name;
	CG_OBPDrawNotice(s);

	return qtrue;
}

#if 0
static void CG_DrawTemporaryStats()
{ //placeholder for testing (draws ammo and force power)
	char s[512];

	if (!cg.snap)
	{
		return;
	}

	Com_sprintf(s, sizeof(s), "Force: %i", cg.snap->ps.fd.forcePower);

	CG_DrawBigString(SCREEN_WIDTH-164, SCREEN_HEIGHT-dmgIndicSize, s, 1.0f);

	Com_sprintf(s, sizeof(s), "Ammo: %i", cg.snap->ps.ammo[weaponData[cg.snap->ps.weapon].ammoIndex]);

	CG_DrawBigString(SCREEN_WIDTH-164, SCREEN_HEIGHT-112, s, 1.0f);

	Com_sprintf(s, sizeof(s), "Health: %i", cg.snap->ps.stats[STAT_HEALTH]);

	CG_DrawBigString(8, SCREEN_HEIGHT-dmgIndicSize, s, 1.0f);

	Com_sprintf(s, sizeof(s), "Armor: %i", cg.snap->ps.stats[STAT_ARMOR]);

	CG_DrawBigString(8, SCREEN_HEIGHT-112, s, 1.0f);
}
#endif

/*
=================
CG_DrawAmmoWarning
=================
*/
static void CG_DrawAmmoWarning( void ) {
#if 0
	const char	*s;
	int			w;

	if (!cg_drawStatus.integer)
	{
		return;
	}

	if ( cg_drawAmmoWarning.integer == 0 ) {
		return;
	}

	if ( !cg.lowAmmoWarning ) {
		return;
	}

	if ( cg.lowAmmoWarning == 2 ) {
		s = "OUT OF AMMO";
	} else {
		s = "LOW AMMO WARNING";
	}
	w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
	CG_DrawBigString(320 - w / 2, 64, s, 1.0F);
#endif
}



/*
=================
CG_DrawWarmup
=================
*/
static void CG_DrawWarmup( void ) {
	int			sec;
	int			i;
	const char	*s;

	sec = cg.warmup;
	if ( !sec ) {
		return;
	}

	if ( sec < 0 ) {
//		s = "Waiting for players";		
		s = CG_GetStringEdString("MP_INGAME", "WAITING_FOR_PLAYERS");
		CG_OBPDrawNotice(s);
		cg.warmupCount = 0;
		return;
	}

	if (cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL)
	{
		// find the two active players
		clientInfo_t	*ci1, *ci2, *ci3;

		ci1 = NULL;
		ci2 = NULL;
		ci3 = NULL;

		if (cgs.gametype == GT_POWERDUEL)
		{
			if (cgs.duelist1 >= 0 && cgs.duelist1 < MAX_CLIENTS)
			{
				ci1 = &cgs.clientinfo[cgs.duelist1];
			}
			if (cgs.duelist2 >= 0 && cgs.duelist2 < MAX_CLIENTS)
			{
				ci2 = &cgs.clientinfo[cgs.duelist2];
			}
			if (cgs.duelist3 >= 0 && cgs.duelist3 < MAX_CLIENTS)
			{
				ci3 = &cgs.clientinfo[cgs.duelist3];
			}
		}
		else
		{
			for ( i = 0 ; i < cgs.maxclients && i < MAX_CLIENTS ; i++ ) {
				if ( cgs.clientinfo[i].infoValid && cgs.clientinfo[i].team == TEAM_FREE ) {
					if ( !ci1 ) {
						ci1 = &cgs.clientinfo[i];
					} else {
						ci2 = &cgs.clientinfo[i];
					}
				}
			}
		}
		if ( ci1 && ci2 )
		{
			if (ci3)
			{
				s = va( "%s vs %s and %s", ci1->name, ci2->name, ci3->name );
			}
			else
			{
				s = va( "%s vs %s", ci1->name, ci2->name );
			}
			CG_OBPDrawNotice(s);
		}
	} else {
		if ( cgs.gametype == GT_FFA ) {
			s = CG_GetStringEdString("MENUS", "FREE_FOR_ALL");//"Free For All";
		} else if ( cgs.gametype == GT_HOLOCRON ) {
			s = CG_GetStringEdString("MENUS", "HOLOCRON_FFA");//"Holocron FFA";
		} else if ( cgs.gametype == GT_JEDIMASTER ) {
			//[OLDGAMETYPES]
			//s = CG_GetStringEdString("MENUS", "POWERDUEL");//"Jedi Master";??
			s = CG_GetStringEdString("OBP_MENUS", "JEDIMASTER");//"Jedi Master";??
			//[/OLDGAMETYPES]
		} else if ( cgs.gametype == GT_TEAM ) {
			s = CG_GetStringEdString("MENUS", "TEAM_FFA");//"Team FFA";
		} else if ( cgs.gametype == GT_SIEGE ) {
			s = CG_GetStringEdString("MENUS", "SIEGE");//"Siege";
		} else if ( cgs.gametype == GT_CTF ) {
			s = CG_GetStringEdString("MENUS", "CAPTURE_THE_FLAG");//"Capture the Flag";
		} else if ( cgs.gametype == GT_CTY ) {
			s = CG_GetStringEdString("MENUS", "CAPTURE_THE_YSALIMARI");//"Capture the Ysalamiri";
		//[CoOp]
		} else if ( cgs.gametype == GT_SINGLEPLAYER ) {
			s = CG_GetStringEdString("OBP_MENUS", "SINGLEPLAYER");
		} else if ( cgs.gametype == GT_COOPERATIVE ) {
			s = CG_GetStringEdString("OBP_MENUS", "COOP");//"Cooperative";
		//[/CoOp]
		} else {
			s = "";
		}
		CG_OBPDrawNotice(s);
	}

	sec = ( sec - cg.time ) / 1000;
	if ( sec < 0 ) {
		cg.warmup = 0;
		sec = 0;
	}
//	s = va( "Starts in: %i", sec + 1 );
	s = va( "%s: %i",CG_GetStringEdString("MP_INGAME", "STARTS_IN"), sec + 1 );
	if ( sec != cg.warmupCount ) {
		cg.warmupCount = sec;

		if (cgs.gametype != GT_SIEGE)
		{
			switch ( sec ) {
			case 0:
				trap_S_StartLocalSound( cgs.media.count1Sound, CHAN_ANNOUNCER );
				break;
			case 1:
				trap_S_StartLocalSound( cgs.media.count2Sound, CHAN_ANNOUNCER );
				break;
			case 2:
				trap_S_StartLocalSound( cgs.media.count3Sound, CHAN_ANNOUNCER );
				break;
			default:
				break;
			}
		}
	}

	CG_OBPDrawNotice(s);
}

//==================================================================================
/* 
=================
CG_DrawTimedMenus
=================
*/
void CG_DrawTimedMenus() {
	if (cg.voiceTime) {
		int t = cg.time - cg.voiceTime;
		if ( t > 2500 ) {
			Menus_CloseByName("voiceMenu");
			trap_Cvar_Set("cl_conXOffset", "0");
			cg.voiceTime = 0;
		}
	}
}

void CG_DrawFlagStatus(void)
{
    qhandle_t icons[2];
    int count = 0, team;
    const char *enemyFlag;
    if (!cg.snap || CG_OBPMidTrayHidden()) return;
    if (cgs.gametype != GT_CTF && cgs.gametype != GT_CTY) return;
    team = cg.snap->ps.persistant[PERS_TEAM];
    if (team != TEAM_RED && team != TEAM_BLUE) return;
    if (cgs.gametype == GT_CTY)
        enemyFlag = team == TEAM_RED ? "gfx/hud/mpi_bflag_ys" : "gfx/hud/mpi_rflag_ys";
    else enemyFlag = team == TEAM_RED ? "gfx/hud/mpi_bflag" : "gfx/hud/mpi_rflag";
    if (CG_YourTeamHasFlag()) icons[count++] = trap_R_RegisterShaderNoMip(enemyFlag);
    if (CG_OtherTeamHasFlag()) icons[count++] = trap_R_RegisterShaderNoMip(team == TEAM_RED ?
        "gfx/hud/mpi_rflag_x" : "gfx/hud/mpi_bflag_x");
    trap_R_SetColor(NULL);
    /* Two simultaneous flag states share the objective cell. Alternating
     * them preserves both indications without covering the held item. */
    if (count) CG_DrawPic(OBP_HUD_OBJECTIVE_X, OBP_HUD_OBJECTIVE_Y,
        OBP_HUD_OBJECTIVE_SIZE, OBP_HUD_OBJECTIVE_SIZE, icons[(cg.time / 1500) % count]);
}


//draw meter showing jetpack fuel when it's not full
#define JPFUELBAR_H			100.0f
#define JPFUELBAR_W			20.0f
#define JPFUELBAR_X			(SCREEN_WIDTH-JPFUELBAR_W-8.0f)
//[NewHud]
//moved the jetpack fuel bar a little since the new hud overlapped it.
#define JPFUELBAR_Y			240.0f
//#define JPFUELBAR_Y			260.0f
//[/NewHud]
void CG_DrawJetpackFuel(void)
{
	vec4_t aColor;
	vec4_t bColor;
	vec4_t cColor;
	float x = JPFUELBAR_X;
	float y = JPFUELBAR_Y;
	float percent = ((float)cg.snap->ps.jetpackFuel/250.0f)*JPFUELBAR_H;


	if (percent > JPFUELBAR_H)
	{
		return;
	}

	if (percent < 0.1f)
	{
		percent = 0.1f;
	}

	//color of the bar
	aColor[0] = 0.5f;
	aColor[1] = 0.0f;
	aColor[2] = 0.0f;
	aColor[3] = 0.8f;

	//color of the border
	bColor[0] = 0.0f;
	bColor[1] = 0.0f;
	bColor[2] = 0.0f;
	bColor[3] = 0.3f;

	//color of greyed out "missing fuel"
	cColor[0] = 0.5f;
	cColor[1] = 0.5f;
	cColor[2] = 0.5f;
	cColor[3] = 0.1f;

	//draw the background (black)
	CG_DrawRect(x, y, JPFUELBAR_W, JPFUELBAR_H, 1.0f, colorTable[CT_BLACK]);

	//now draw the part to show how much health there is in the color specified
	CG_FillRect(x+1.0f, y+1.0f+(JPFUELBAR_H-percent), JPFUELBAR_W-1.0f, JPFUELBAR_H-1.0f-(JPFUELBAR_H-percent), aColor);

	//then draw the other part greyed out
	CG_FillRect(x+1.0f, y+1.0f, JPFUELBAR_W-1.0f, JPFUELBAR_H-percent, cColor);
}

//draw meter showing e-web health when it is in use
#define EWEBHEALTH_H			100.0f
#define EWEBHEALTH_W			20.0f
#define EWEBHEALTH_X			(SCREEN_WIDTH-EWEBHEALTH_W-8.0f)
//[NewHud]
//moved to prevent overlap with new hud.
#define EWEBHEALTH_Y			240.0f
//#define EWEBHEALTH_Y			290.0f
//[/NewHud]
void CG_DrawEWebHealth(void)
{
	vec4_t aColor;
	vec4_t bColor;
	vec4_t cColor;
	float x = EWEBHEALTH_X;
	float y = EWEBHEALTH_Y;
	centity_t *eweb = &cg_entities[cg.predictedPlayerState.emplacedIndex];
	float percent = ((float)eweb->currentState.health/eweb->currentState.maxhealth)*EWEBHEALTH_H;

	if (percent > EWEBHEALTH_H)
	{
		return;
	}

	if (percent < 0.1f)
	{
		percent = 0.1f;
	}

	//kind of hacky, need to pass a coordinate in here
	if (cg.snap->ps.jetpackFuel <= 250)
	{
		x -= (JPFUELBAR_W+8.0f);
	}
	if (cg.snap->ps.cloakFuel <= 250)
	{
		x -= (JPFUELBAR_W+8.0f);
	}

	//color of the bar
	aColor[0] = 0.5f;
	aColor[1] = 0.0f;
	aColor[2] = 0.0f;
	aColor[3] = 0.8f;

	//color of the border
	bColor[0] = 0.0f;
	bColor[1] = 0.0f;
	bColor[2] = 0.0f;
	bColor[3] = 0.3f;

	//color of greyed out "missing fuel"
	cColor[0] = 0.5f;
	cColor[1] = 0.5f;
	cColor[2] = 0.5f;
	cColor[3] = 0.1f;

	//draw the background (black)
	CG_DrawRect(x, y, EWEBHEALTH_W, EWEBHEALTH_H, 1.0f, colorTable[CT_BLACK]);

	//now draw the part to show how much health there is in the color specified
	CG_FillRect(x+1.0f, y+1.0f+(EWEBHEALTH_H-percent), EWEBHEALTH_W-1.0f, EWEBHEALTH_H-1.0f-(EWEBHEALTH_H-percent), aColor);

	//then draw the other part greyed out
	CG_FillRect(x+1.0f, y+1.0f, EWEBHEALTH_W-1.0f, EWEBHEALTH_H-percent, cColor);
}

//draw meter showing cloak fuel when it's not full
#define CLFUELBAR_H			100.0f
#define CLFUELBAR_W			20.0f
#define CLFUELBAR_X			(SCREEN_WIDTH-CLFUELBAR_W-8.0f)
//[NewHud]
//moved to prevent overlap with new hud.
#define CLFUELBAR_Y			240.0f
//#define CLFUELBAR_Y			260.0f
//[/NewHud]
void CG_DrawCloakFuel(void)
{
	vec4_t aColor;
	vec4_t bColor;
	vec4_t cColor;
	float x = CLFUELBAR_X;
	float y = CLFUELBAR_Y;
	float percent = ((float)cg.snap->ps.cloakFuel/250.0f)*CLFUELBAR_H;

	if (percent > CLFUELBAR_H)
	{
		return;
	}

	if ( cg.snap->ps.jetpackFuel < 450 )
	{//if drawing jetpack fuel bar too, then move this over...?
		x -= (JPFUELBAR_W+8.0f);
	}

	if (percent < 0.1f)
	{
		percent = 0.1f;
	}

	//color of the bar
	aColor[0] = 0.0f;
	aColor[1] = 0.0f;
	aColor[2] = 0.6f;
	aColor[3] = 0.8f;

	//color of the border
	bColor[0] = 0.0f;
	bColor[1] = 0.0f;
	bColor[2] = 0.0f;
	bColor[3] = 0.3f;

	//color of greyed out "missing fuel"
	cColor[0] = 0.1f;
	cColor[1] = 0.1f;
	cColor[2] = 0.3f;
	cColor[3] = 0.1f;

	//draw the background (black)
	CG_DrawRect(x, y, CLFUELBAR_W, CLFUELBAR_H, 1.0f, colorTable[CT_BLACK]);

	//now draw the part to show how much fuel there is in the color specified
	CG_FillRect(x+1.0f, y+1.0f+(CLFUELBAR_H-percent), CLFUELBAR_W-1.0f, CLFUELBAR_H-1.0f-(CLFUELBAR_H-percent), aColor);

	//then draw the other part greyed out
	CG_FillRect(x+1.0f, y+1.0f, CLFUELBAR_W-1.0f, CLFUELBAR_H-percent, cColor);
}

int cgRageTime = 0;
int cgRageFadeTime = 0;
float cgRageFadeVal = 0;

int cgRageRecTime = 0;
int cgRageRecFadeTime = 0;
float cgRageRecFadeVal = 0;
qboolean cgRageWasAlt = qfalse;

int cgAbsorbTime = 0;
int cgAbsorbFadeTime = 0;
float cgAbsorbFadeVal = 0;
qboolean cgAbsorbWasDeadlySight = qfalse;

int cgProtectTime = 0;
int cgProtectFadeTime = 0;
float cgProtectFadeVal = 0;
qboolean cgProtectWasAlt = qfalse;

int cgYsalTime = 0;
int cgYsalFadeTime = 0;
float cgYsalFadeVal = 0;

int cgBlindingTime = 0;
int cgBlindingFadeTime = 0;
float cgBlindingFadeVal = 0;

qboolean gCGHasFallVector = qfalse;
vec3_t gCGFallVector;

/* Clear only transient presentation state when the simulation changes epoch.
 * Drawing, HUD placement and the viewing-power artwork are unaffected. */
void CG_ResetScreenEffects(void)
{
    cgRageTime = cgRageFadeTime = 0;
    cgRageFadeVal = 0;
    cgRageRecTime = cgRageRecFadeTime = 0;
    cgRageRecFadeVal = 0;
    cgRageWasAlt = qfalse;
    cgAbsorbTime = cgAbsorbFadeTime = 0;
    cgAbsorbFadeVal = 0;
    cgAbsorbWasDeadlySight = qfalse;
    cgProtectTime = cgProtectFadeTime = 0;
    cgProtectFadeVal = 0;
    cgProtectWasAlt = qfalse;
    cgYsalTime = cgYsalFadeTime = 0;
    cgYsalFadeVal = 0;
    cgBlindingTime = cgBlindingFadeTime = 0;
    cgBlindingFadeVal = 0;
    gCGHasFallVector = qfalse;
    VectorClear(gCGFallVector);
    radarLockSoundDebounceTime = impactSoundDebounceTime = 0;
}

/*
=================
CG_Draw2D
=================
*/
extern int cgSiegeRoundState;
extern int cgSiegeRoundTime;

extern int team1Timed;
extern int team2Timed;

int cg_beatingSiegeTime = 0;

int cgSiegeRoundBeganTime = 0;
int cgSiegeRoundCountTime = 0;

static void CG_DrawSiegeTimer(int timeRemaining, qboolean isMyTeam)
{
    const float *color = colorTable[isMyTeam ? CT_HUD_RED : CT_HUD_GREEN];
    char text[64];
    float width;
    if (cg.scoreBoardShowing) return;
    if (timeRemaining < 0) timeRemaining = 0;
    Com_sprintf(text, sizeof(text), "%i:%02i", timeRemaining / 60, timeRemaining % 60);
    width = CG_OBPTextPaintWidth(text, CG_HudTextScale(), FONT_SMALL) + OBP_HUD_TEXT_SHADOW;
    if (width > OBP_HUD_SIEGE_TIMER_RIGHT - OBP_HUD_SIEGE_TIMER_LEFT)
        width = OBP_HUD_SIEGE_TIMER_RIGHT - OBP_HUD_SIEGE_TIMER_LEFT;
    CG_OBPDrawBoundedText(OBP_HUD_SIEGE_TIMER_RIGHT - width, OBP_HUD_SIEGE_TIMER_TOP,
        width, OBP_HUD_TEXT_HEIGHT,
        text, CG_HudTextScale(), FONT_SMALL, color, qfalse);
}

static void CG_DrawSiegeDeathTimer(int timeRemaining)
{
    char text[64];
    float width;
    if (cg.scoreBoardShowing) return;
    if (timeRemaining < 0) timeRemaining = 0;
    Com_sprintf(text, sizeof(text), "RESP %i:%02i", timeRemaining / 60, timeRemaining % 60);
    width = CG_OBPTextPaintWidth(text, CG_HudTextScale(), FONT_SMALL) + OBP_HUD_TEXT_SHADOW;
    if (width > OBP_HUD_SIEGE_TIMER_RIGHT - OBP_HUD_SIEGE_TIMER_LEFT)
        width = OBP_HUD_SIEGE_TIMER_RIGHT - OBP_HUD_SIEGE_TIMER_LEFT;
    CG_OBPDrawBoundedText(OBP_HUD_SIEGE_TIMER_RIGHT - width,
        OBP_HUD_SIEGE_TIMER_TOP + OBP_HUD_SIEGE_TIMER_PITCH,
        width, OBP_HUD_TEXT_HEIGHT,
        text, CG_HudTextScale(), FONT_SMALL, colorWhite, qfalse);
}


int cgSiegeEntityRender = 0;

static void CG_DrawSiegeHUDItem(void)
{
	void *g2;
	qhandle_t handle;
	vec3_t origin, angles;
	vec3_t mins, maxs;
	float len;
	centity_t *cent;
    if (CG_OBPMidTrayHidden() ||
        cgSiegeEntityRender <= 0 || cgSiegeEntityRender >= MAX_GENTITIES) {
        cgSiegeEntityRender = 0;
        return;
    }
    cent = &cg_entities[cgSiegeEntityRender];

	if (cent->ghoul2)
	{
		g2 = cent->ghoul2;
		handle = 0;
	}
	else
	{
		handle = CG_GameModelForIndex(cent->currentState.modelindex);
		g2 = NULL;
	}

	if (handle)
	{
		trap_R_ModelBounds( handle, mins, maxs );
	}
	else
	{
		VectorSet(mins, -16, -16, -20);
		VectorSet(maxs, 16, 16, 32);
	}

	origin[2] = -0.5 * ( mins[2] + maxs[2] );
	origin[1] = 0.5 * ( mins[1] + maxs[1] );
	len = 0.5 * ( maxs[2] - mins[2] );		
	origin[0] = len / 0.268;

	VectorClear(angles);
	angles[YAW] = cg.autoAngles[YAW];

	CG_Draw3DModel(OBP_HUD_OBJECTIVE_X, OBP_HUD_OBJECTIVE_Y, OBP_HUD_OBJECTIVE_SIZE, OBP_HUD_OBJECTIVE_SIZE, handle, g2, cent->currentState.g2radius, 0, origin, angles );

	cgSiegeEntityRender = 0; //reset for next frame
}

/*====================================
chatbox functionality -rww
====================================*/
#define CHATBOX_FONT_HEIGHT 20.0f
#define CHATBOX_FONT_SCALE 0.65f
#define CHATBOX_DISPLAY_LINES 3
#define CHATBOX_GAME_WIDTH 280.0f
#define CHATBOX_LINE_BYTES (MAX_SAY_TEXT + 16)
#define CHATBOX_SCOREBOARD_TOP 466.0f

/* Store the original bounded message. Gameplay chat uses the two rows below
 * console notifications; the scoreboard keeps an independent footer row. */
void CG_ChatBox_AddString(char *chatStr)
{
    chatBoxItem_t *chat;
    if (cg_chatBox.integer <= 0) return;
    chat = &cg.chatItems[cg.chatItemActive];
    memset(chat, 0, sizeof(*chat));
    CG_OBPCopyText(chat->string, sizeof(chat->string), chatStr);
    chat->time = cg.time + cg_chatBox.integer;
    chat->lines = 1;
    cg.chatItemActive = (cg.chatItemActive + 1) % MAX_CHATBOX_ITEMS;
}

static void CG_OBPChatPushLine(char lines[CHATBOX_DISPLAY_LINES][CHATBOX_LINE_BYTES],
    int *count, int limit, const char *text)
{
    if (*count == limit) {
        memmove(lines[0], lines[1], (limit - 1) * sizeof(lines[0]));
        --*count;
    }
    Q_strncpyz(lines[(*count)++], text, CHATBOX_LINE_BYTES);
}

/* Word-wrap without splitting language characters or color escapes. Carry the
 * last color onto a continuation and retain only the newest visible lines. */
static void CG_OBPChatWrap(const char *text, float scale, float width,
    char lines[CHATBOX_DISPLAY_LINES][CHATBOX_LINE_BYTES], int *count, int limit)
{
    char color[16] = "^7";
    while (*text) {
        char line[CHATBOX_LINE_BYTES], breakColor[16];
        const char *breakPoint = NULL;
        int used, breakUsed = 0, visible = 0;
        while (*text == ' ') ++text;
        Q_strncpyz(line, color, sizeof(line));
        used = strlen(line);
        while (*text) {
            int colorLength = Q_ColorStringLength(text);
            int token = CG_OBPTextTokenLength(text);
            if (!token) { text += strlen(text); break; }
            if (*text == '\n') { ++text; break; }
            if (used + token + 1 >= sizeof(line)) break;
            if (colorLength) {
                memcpy(line + used, text, token);
                used += token; line[used] = 0;
                memcpy(color, text, token); color[token] = 0;
                text += token;
                continue;
            }
            if (*text == ' ') {
                breakPoint = text + 1; breakUsed = used;
                Q_strncpyz(breakColor, color, sizeof(breakColor));
            }
            memcpy(line + used, text, token); line[used + token] = 0;
            /* Measure the complete prefix: summing integer per-glyph widths
             * loses fractional advances and can let a long line overrun. */
            if (visible && CG_OBPTextPaintWidth(line, scale, FONT_SMALL) > width) {
                if (breakPoint) {
                    text = breakPoint; used = breakUsed;
                    Q_strncpyz(color, breakColor, sizeof(color));
                }
                line[used] = 0;
                break;
            }
            used += token;
            text += token; ++visible;
        }
        if (visible) CG_OBPChatPushLine(lines, count, limit, line);
    }
}

CGAME_INLINE void CG_ChatBox_DrawStrings(void)
{
    chatBoxItem_t *messages[MAX_CHATBOX_ITEMS];
    char lines[CHATBOX_DISPLAY_LINES][CHATBOX_LINE_BYTES];
    int i, count = 0, lineCount = 0;
    const int maxLines = cg.scoreBoardShowing ? 1 : 2;
    const float scale = OBP_HUD_CAPTION_SCALE;
    const float x = OBP_HUD_CHAT_LEFT;
    const float width = cg.scoreBoardShowing ? SCREEN_WIDTH - 2 * OBP_HUD_MARGIN :
        OBP_HUD_CHAT_RIGHT - OBP_HUD_CHAT_LEFT;
    float y = cg.scoreBoardShowing ? 464.0f : OBP_HUD_CHAT_TOP;
    if (cg_obpHudMenuOpen || !cg_chatBox.integer || (cg.scoreBoardShowing && (trap_Key_GetCatcher() & KEYCATCH_MESSAGE))) return;
    /* Traverse oldest to newest, preserving tied timestamps and complete
     * color/language tokens while retaining only the two reserved rows. */
    for (i = 0; i < MAX_CHATBOX_ITEMS; ++i) {
        chatBoxItem_t *chat = &cg.chatItems[(cg.chatItemActive + i) % MAX_CHATBOX_ITEMS];
        int insert = count;
        if (!chat->string[0] || chat->time < cg.time) continue;
        while (insert > 0 && messages[insert - 1]->time > chat->time) {
            messages[insert] = messages[insert - 1]; --insert;
        }
        messages[insert] = chat; ++count;
    }
    for (i = 0; i < count; ++i)
        CG_OBPChatWrap(messages[i]->string, scale, width - 1.0f, lines, &lineCount, maxLines);
    for (i = 0; i < lineCount; ++i) {
        CG_OBPDrawBoundedText(x, y, width, OBP_HUD_CAPTION_HEIGHT, lines[i],
            scale, FONT_SMALL, colorWhite, qfalse);
        y += OBP_HUD_CAPTION_PITCH;
    }
}



/* Preserve each authored tint's effective opacity: the old full-screen border
 * applied its color four times. Compose that result once, then make only the
 * non-vision overlays 15% lighter. Deadly Sight keeps its original strength. */
static void CG_OBPAccumulateForceTint( vec4_t accumulated, const vec4_t tint, float strength )
{
	float alpha = tint[3];
	float transmission;
	int i;
	if ( alpha <= 0.0f ) return;
	if ( alpha > 1.0f ) alpha = 1.0f;
	transmission = 1.0f - alpha;
	transmission *= transmission;
	alpha = (1.0f - transmission * transmission) * strength;
	for ( i = 0; i < 3; ++i )
	{
		accumulated[i] = tint[i] * alpha + accumulated[i] * (1.0f - alpha);
	}
	accumulated[3] = alpha + accumulated[3] * (1.0f - alpha);
}

static void CG_OBPDrawForceTint( const vec4_t accumulated )
{
	vec4_t color;
	int i;
	if ( !CG_OBPForceViewEffectsVisible() || accumulated[3] <= 0.0f ) return;
	for ( i = 0; i < 3; ++i )
	{
		color[i] = accumulated[i] / accumulated[3];
	}
	color[3] = accumulated[3];
	CG_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, color );
}

static void CG_Draw2DScreenTints( void )
{
	float			rageTime, rageRecTime, absorbTime, protectTime, blindingTime , ysalTime;
	vec4_t			hcolor;
	vec4_t			forceTint = { 0, 0, 0, 0 };

	if ( !cg.snap || cg.snap->ps.clientNum < 0 || cg.snap->ps.clientNum >= MAX_CLIENTS )
	{
		return;
	}

	//[CoOp]
	// Scripted fades are drawn once with the cinematic bars in CG_Draw2D.
	//[/CoOp]

	if (cgs.clientinfo[cg.snap->ps.clientNum].team != TEAM_SPECTATOR)
	{
		if (cg.snap->ps.fd.forcePowersActive & (1 << FP_RAGE))
		{
			cgRageWasAlt = ((cg.snap->ps.userInt3 & (1 << FLAG_RAGE2)) != 0);
			if(cgRageWasAlt)
			{
			if (!cgRageTime)
			{
				cgRageTime = cg.time;
			}
			
			rageTime = (float)(cg.time - cgRageTime);
			
			rageTime /= 9000;
			
			if (rageTime < 0)
			{
				rageTime = 0;
			}
			if (rageTime > 0.15)
			{
				rageTime = 0.15;
			}
			
			hcolor[3] = rageTime;
			hcolor[0] = 0;
			hcolor[1] = 0.7;
			hcolor[2] = 0.7;
			
			if (!cg.renderingThirdPerson)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			
			cgRageFadeTime = 0;
			cgRageFadeVal = 0;				
			}
			else
			{
			if (!cgRageTime)
			{
				cgRageTime = cg.time;
			}
			
			rageTime = (float)(cg.time - cgRageTime);
			
			rageTime /= 9000;
			
			if (rageTime < 0)
			{
				rageTime = 0;
			}
			if (rageTime > 0.15)
			{
				rageTime = 0.15;
			}
			
			hcolor[3] = rageTime;
			hcolor[0] = 0.7;
			hcolor[1] = 0;
			hcolor[2] = 0;
			
			if (!cg.renderingThirdPerson)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			
			cgRageFadeTime = 0;
			cgRageFadeVal = 0;				
			}
		}
		else if (cgRageTime)
		{
		if (cgRageWasAlt)
		{
			if (!cgRageFadeTime)
			{
				cgRageFadeTime = cg.time;
				cgRageFadeVal = 0.15;
			}
			
			rageTime = cgRageFadeVal;
			
			cgRageFadeVal -= (cg.time - cgRageFadeTime)*0.000005;
			
			if (rageTime < 0)
			{
				rageTime = 0;
			}
			if (rageTime > 0.15)
			{
				rageTime = 0.15;
			}
			
			if (cg.snap->ps.fd.forceRageRecoveryTime > cg.time)
			{
				float checkRageRecTime = rageTime;
				
				if (checkRageRecTime < 0.15)
				{
					checkRageRecTime = 0.15;
				}
				
				hcolor[3] = checkRageRecTime;
				hcolor[0] = 0.2;
				hcolor[1] = checkRageRecTime;
				hcolor[2] = checkRageRecTime;
				if (hcolor[1] < 0.2)
				{
					hcolor[1] = 0.2;
				}
				if (hcolor[2] < 0.2)
				{
					hcolor[2] = 0.2;
				}
			}
			else
			{
				hcolor[3] = rageTime;
				hcolor[0] = 0;
				hcolor[1] = 0.7;
				hcolor[2] = 0.7;
			}
			
			if (!cg.renderingThirdPerson && rageTime)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			else
			{
				if (cg.snap->ps.fd.forceRageRecoveryTime > cg.time)
				{
					hcolor[3] = 0.15;
					hcolor[0] = 0.2;
					hcolor[1] = 0.2;
					hcolor[2] = 0.2;
					CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
				}
				cgRageTime = 0;
				cgRageWasAlt = qfalse;
			}			
		}
		else
		{
			if (!cgRageFadeTime)
			{
				cgRageFadeTime = cg.time;
				cgRageFadeVal = 0.15;
			}
			
			rageTime = cgRageFadeVal;
			
			cgRageFadeVal -= (cg.time - cgRageFadeTime)*0.000005;
			
			if (rageTime < 0)
			{
				rageTime = 0;
			}
			if (rageTime > 0.15)
			{
				rageTime = 0.15;
			}
			
			if (cg.snap->ps.fd.forceRageRecoveryTime > cg.time)
			{
				float checkRageRecTime = rageTime;
				
				if (checkRageRecTime < 0.15)
				{
					checkRageRecTime = 0.15;
				}
				
				hcolor[3] = checkRageRecTime;
				hcolor[0] = rageTime*4;
				if (hcolor[0] < 0.2)
				{
					hcolor[0] = 0.2;
				}
				hcolor[1] = 0.2;
				hcolor[2] = 0.2;
			}
			else
			{
				hcolor[3] = rageTime;
				hcolor[0] = 0.7;
				hcolor[1] = 0;
				hcolor[2] = 0;
			}
			
			if (!cg.renderingThirdPerson && rageTime)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			else
			{
				if (cg.snap->ps.fd.forceRageRecoveryTime > cg.time)
				{
					hcolor[3] = 0.15;
					hcolor[0] = 0.2;
					hcolor[1] = 0.2;
					hcolor[2] = 0.2;
					CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
				}
				cgRageTime = 0;
				cgRageWasAlt = qfalse;
			}			
		}
		}
		else if (cg.snap->ps.fd.forceRageRecoveryTime > cg.time)
		{
		if (cgRageWasAlt)
		{
			if (!cgRageRecTime)
			{
				cgRageRecTime = cg.time;
			}
			
			rageRecTime = (float)(cg.time - cgRageRecTime);
			
			rageRecTime /= 9000;
			
			if (rageRecTime < 0.15)//0)
			{
				rageRecTime = 0.15;//0;
			}
			if (rageRecTime > 0.15)
			{
				rageRecTime = 0.15;
			}
			
			hcolor[3] = rageRecTime;
			hcolor[0] = 0.2;
			hcolor[1] = 0.2;
			hcolor[2] = 0.2;
			
			if (!cg.renderingThirdPerson)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			
			cgRageRecFadeTime = 0;
			cgRageRecFadeVal = 0;			
		}
		else
		{
			if (!cgRageRecTime)
			{
				cgRageRecTime = cg.time;
			}
			
			rageRecTime = (float)(cg.time - cgRageRecTime);
			
			rageRecTime /= 9000;
			
			if (rageRecTime < 0.15)//0)
			{
				rageRecTime = 0.15;//0;
			}
			if (rageRecTime > 0.15)
			{
				rageRecTime = 0.15;
			}
			
			hcolor[3] = rageRecTime;
			hcolor[0] = 0.2;
			hcolor[1] = 0.2;
			hcolor[2] = 0.2;
			
			if (!cg.renderingThirdPerson)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			
			cgRageRecFadeTime = 0;
			cgRageRecFadeVal = 0;			
		}
		}
		else if (cgRageRecTime)
		{
		if (cg.snap->ps.userInt3 & (1 << FLAG_RAGE2))
		{
			if (!cgRageRecFadeTime)
			{
				cgRageRecFadeTime = cg.time;
				cgRageRecFadeVal = 0.15;
			}
			
			rageRecTime = cgRageRecFadeVal;
			
			cgRageRecFadeVal -= (cg.time - cgRageRecFadeTime)*0.000005;
			
			if (rageRecTime < 0)
			{
				rageRecTime = 0;
			}
			if (rageRecTime > 0.15)
			{
				rageRecTime = 0.15;
			}
			
			hcolor[3] = rageRecTime;
			hcolor[0] = 0.2;
			hcolor[1] = 0.2;
			hcolor[2] = 0.2;
			
			if (!cg.renderingThirdPerson && rageRecTime)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			else
			{
				cgRageRecTime = 0;
				cgRageWasAlt = qfalse;
			}			
		}
		else
		{
			if (!cgRageRecFadeTime)
			{
				cgRageRecFadeTime = cg.time;
				cgRageRecFadeVal = 0.15;
			}
			
			rageRecTime = cgRageRecFadeVal;
			
			cgRageRecFadeVal -= (cg.time - cgRageRecFadeTime)*0.000005;
			
			if (rageRecTime < 0)
			{
				rageRecTime = 0;
			}
			if (rageRecTime > 0.15)
			{
				rageRecTime = 0.15;
			}
			
			hcolor[3] = rageRecTime;
			hcolor[0] = 0.2;
			hcolor[1] = 0.2;
			hcolor[2] = 0.2;
			
			if (!cg.renderingThirdPerson && rageRecTime)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			else
			{
				cgRageRecTime = 0;
				cgRageWasAlt = qfalse;
			}			
		}
		}
		
		if (cg.snap->ps.fd.forcePowersActive & (1 << FP_ABSORB))
		{
			cgAbsorbWasDeadlySight = CG_DeadlySightActive();
			if ( cgAbsorbWasDeadlySight )
			{
			if (!cgAbsorbTime)
			{
				cgAbsorbTime = cg.time;
			}
			
			absorbTime = (float)(cg.time - cgAbsorbTime);
			
			absorbTime /= 9000;
			
			if (absorbTime < 0)
			{
				absorbTime = 0;
			}
			if (absorbTime > 0.15)
			{
				absorbTime = 0.15;
			}
			
			hcolor[3] = absorbTime/2;
			hcolor[0] = 0.7;
			hcolor[1] = 0.35;
			hcolor[2] = 0;
			
			if (!cg.renderingThirdPerson)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, 1.0f );
			}
			
			cgAbsorbFadeTime = 0;
			cgAbsorbFadeVal = 0;				
			}
			else
			{
			if (!cgAbsorbTime)
			{
				cgAbsorbTime = cg.time;
			}
			
			absorbTime = (float)(cg.time - cgAbsorbTime);
			
			absorbTime /= 9000;
			
			if (absorbTime < 0)
			{
				absorbTime = 0;
			}
			if (absorbTime > 0.15)
			{
				absorbTime = 0.15;
			}
			
			hcolor[3] = absorbTime/2;
			hcolor[0] = 0;
			hcolor[1] = 0;
			hcolor[2] = 0.7;
			
			if (!cg.renderingThirdPerson)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			
			cgAbsorbFadeTime = 0;
			cgAbsorbFadeVal = 0;				
			}
		}
		else if (cgAbsorbTime)
		{
			if ( cgAbsorbWasDeadlySight )
			{
			if (!cgAbsorbFadeTime)
			{
				cgAbsorbFadeTime = cg.time;
				cgAbsorbFadeVal = 0.15;
			}
			
			absorbTime = cgAbsorbFadeVal;
			
			cgAbsorbFadeVal -= (cg.time - cgAbsorbFadeTime)*0.000005;
			
			if (absorbTime < 0)
			{
				absorbTime = 0;
			}
			if (absorbTime > 0.15)
			{
				absorbTime = 0.15;
			}
			
			hcolor[3] = absorbTime/2;
			hcolor[0] = 0.7;
			hcolor[1] = 0.35;
			hcolor[2] = 0;
			
			if (!cg.renderingThirdPerson && absorbTime)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, 1.0f );
			}
			else
			{
				cgAbsorbTime = 0;
				cgAbsorbWasDeadlySight = qfalse;
			}				
			}
			else
			{
			if (!cgAbsorbFadeTime)
			{
				cgAbsorbFadeTime = cg.time;
				cgAbsorbFadeVal = 0.15;
			}
			
			absorbTime = cgAbsorbFadeVal;
			
			cgAbsorbFadeVal -= (cg.time - cgAbsorbFadeTime)*0.000005;
			
			if (absorbTime < 0)
			{
				absorbTime = 0;
			}
			if (absorbTime > 0.15)
			{
				absorbTime = 0.15;
			}
			
			hcolor[3] = absorbTime/2;
			hcolor[0] = 0;
			hcolor[1] = 0;
			hcolor[2] = 0.7;
			
			if (!cg.renderingThirdPerson && absorbTime)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			else
			{
				cgAbsorbTime = 0;
				cgAbsorbWasDeadlySight = qfalse;
			}				
			}
		}
		
		if (cg.snap->ps.fd.forcePowersActive & (1 << FP_PROTECT))
		{
			cgProtectWasAlt = ((cg.snap->ps.userInt3 & (1 << FLAG_PROTECT2)) != 0);
			if(cgProtectWasAlt)
			{
			if (!cgProtectTime)
			{
				cgProtectTime = cg.time;
			}
			
			protectTime = (float)(cg.time - cgProtectTime);
			
			protectTime /= 9000;
			
			if (protectTime < 0)
			{
				protectTime = 0;
			}
			if (protectTime > 0.15)
			{
				protectTime = 0.15;
			}
			
			hcolor[3] = protectTime/2;
			hcolor[0] = 0.35;
			hcolor[1] = 0;
			hcolor[2] = 0.7;
			
			if (!cg.renderingThirdPerson)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			
			cgProtectFadeTime = 0;
			cgProtectFadeVal = 0;				
			}
			else
			{
			if (!cgProtectTime)
			{
				cgProtectTime = cg.time;
			}
			
			protectTime = (float)(cg.time - cgProtectTime);
			
			protectTime /= 9000;
			
			if (protectTime < 0)
			{
				protectTime = 0;
			}
			if (protectTime > 0.15)
			{
				protectTime = 0.15;
			}
			
			hcolor[3] = protectTime/2;
			hcolor[0] = 0;
			hcolor[1] = 0.7;
			hcolor[2] = 0;
			
			if (!cg.renderingThirdPerson)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			
			cgProtectFadeTime = 0;
			cgProtectFadeVal = 0;				
			}
		}
		else if (cgProtectTime)
		{
			if(cgProtectWasAlt)
			{
			if (!cgProtectFadeTime)
			{
				cgProtectFadeTime = cg.time;
				cgProtectFadeVal = 0.15;
			}
			
			protectTime = cgProtectFadeVal;
			
			cgProtectFadeVal -= (cg.time - cgProtectFadeTime)*0.000005;
			
			if (protectTime < 0)
			{
				protectTime = 0;
			}
			if (protectTime > 0.15)
			{
				protectTime = 0.15;
			}
			
			hcolor[3] = protectTime/2;
			hcolor[0] = 0.35;
			hcolor[1] = 0;
			hcolor[2] = 0.7;
			
			if (!cg.renderingThirdPerson && protectTime)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			else
			{
				cgProtectTime = 0;
				cgProtectWasAlt = qfalse;
			}				
			}
			else
			{
			if (!cgProtectFadeTime)
			{
				cgProtectFadeTime = cg.time;
				cgProtectFadeVal = 0.15;
			}
			
			protectTime = cgProtectFadeVal;
			
			cgProtectFadeVal -= (cg.time - cgProtectFadeTime)*0.000005;
			
			if (protectTime < 0)
			{
				protectTime = 0;
			}
			if (protectTime > 0.15)
			{
				protectTime = 0.15;
			}
			
			hcolor[3] = protectTime/2;
			hcolor[0] = 0;
			hcolor[1] = 0.7;
			hcolor[2] = 0;
			
			if (!cg.renderingThirdPerson && protectTime)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			else
			{
				cgProtectTime = 0;
				cgProtectWasAlt = qfalse;
			}						
			}
		}
		if (BG_HasYsalamiri(cgs.gametype, &cg.snap->ps))
		{
			if (!cgYsalTime)
			{
				cgYsalTime = cg.time;
			}
			
			ysalTime = (float)(cg.time - cgYsalTime);
			
			ysalTime /= 9000;
			
			if (ysalTime < 0)
			{
				ysalTime = 0;
			}
			if (ysalTime > 0.15)
			{
				ysalTime = 0.15;
			}
			
			hcolor[3] = ysalTime/2;
			hcolor[0] = 0.7;
			hcolor[1] = 0.7;
			hcolor[2] = 0;
			
			if (!cg.renderingThirdPerson)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			
			cgYsalFadeTime = 0;
			cgYsalFadeVal = 0;
		}
		else if (cgYsalTime)
		{
			if (!cgYsalFadeTime)
			{
				cgYsalFadeTime = cg.time;
				cgYsalFadeVal = 0.15;
			}
			
			ysalTime = cgYsalFadeVal;
			
			cgYsalFadeVal -= (cg.time - cgYsalFadeTime)*0.000005;
			
			if (ysalTime < 0)
			{
				ysalTime = 0;
			}
			if (ysalTime > 0.15)
			{
				ysalTime = 0.15;
			}
			
			hcolor[3] = ysalTime/2;
			hcolor[0] = 0.7;
			hcolor[1] = 0.7;
			hcolor[2] = 0;
			
			if (!cg.renderingThirdPerson && ysalTime)
			{
				CG_OBPAccumulateForceTint( forceTint, hcolor, OBP_SELF_POWER_OPACITY );
			}
			else
			{
				cgYsalTime = 0;
			}
		}

		CG_OBPDrawForceTint( forceTint );

		if( (cg_entities[cg.snap->ps.clientNum].teamPowerEffectTimes[8] > cg.time)
			|| (cg_entities[cg.snap->ps.clientNum].teamPowerEffectTime > cg.time && cg_entities[cg.snap->ps.clientNum].teamPowerType == 8) )
		{
			
			blindingTime = (float)(cg.time - cgBlindingTime);
			
			blindingTime /= 9000;
			
			if (blindingTime < 0)
			{
				blindingTime = 0;
			}
			if (blindingTime > 0.15)
			{
				blindingTime = 0.15;
			}
			
			hcolor[3] = 1.0;
			hcolor[0] = 1.0;
			hcolor[1] = 1.0;
			hcolor[2] = 1.0;
			

				CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, hcolor);

			
			cgBlindingFadeTime = 0;
			cgBlindingFadeVal = 0;				
			
			if (!cgBlindingTime)
			{
				cgBlindingTime = cg.time;
			}
			
			blindingTime = (float)(cg.time - cgBlindingTime);
			
			blindingTime /= 9000;
			
			if (blindingTime < 0)
			{
				blindingTime = 0;
			}
			if (blindingTime > 0.15)
			{
				blindingTime = 0.15;
			}
			
			hcolor[3] = 1.0;
			hcolor[0] = 1.0;
			hcolor[1] = 1.0;
			hcolor[2] = 1.0;
			

				CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, hcolor);

			
			cgBlindingFadeTime = 0;
			cgBlindingFadeVal = 0;				
			
		}
		else if((cg_entities[cg.snap->ps.clientNum].itemPowerEffectTimes[4] > cg.time) ||
			(cg_entities[cg.snap->ps.clientNum].itemPowerEffectTime > cg.time && cg_entities[cg.snap->ps.clientNum].itemPowerType == 4))
		{
			
			blindingTime = (float)(cg.time - cgBlindingTime);
			
			blindingTime /= 9000;
			
			if (blindingTime < 0)
			{
				blindingTime = 0;
			}
			if (blindingTime > 0.15)
			{
				blindingTime = 0.15;
			}
			
			hcolor[3] = 1.0;
			hcolor[0] = 1.0;
			hcolor[1] = 1.0;
			hcolor[2] = 1.0;
			

				CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, hcolor);

			
			cgBlindingFadeTime = 0;
			cgBlindingFadeVal = 0;				
			
			if (!cgBlindingTime)
			{
				cgBlindingTime = cg.time;
			}
			
			blindingTime = (float)(cg.time - cgBlindingTime);
			
			blindingTime /= 9000;
			
			if (blindingTime < 0)
			{
				blindingTime = 0;
			}
			if (blindingTime > 0.15)
			{
				blindingTime = 0.15;
			}
			
			hcolor[3] = 1.0;
			hcolor[0] = 1.0;
			hcolor[1] = 1.0;
			hcolor[2] = 1.0;
			

				CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, hcolor);

			
			cgBlindingFadeTime = 0;
			cgBlindingFadeVal = 0;				
			
		}
		else if (cgBlindingTime)
		{
			if (!cgBlindingFadeTime)
			{
				cgBlindingFadeTime = cg.time;
				cgBlindingFadeVal = 0.15;
			}
			
			blindingTime = cgBlindingFadeVal;
			
			cgBlindingFadeVal -= (cg.time - cgBlindingFadeTime)*0.000005;
			
			if (blindingTime < 0)
			{
				blindingTime = 0;
			}
			if (blindingTime > 0.15)
			{
				blindingTime = 0.15;
			}
			
			hcolor[3] = 1.0;
			hcolor[0] = 1.0;
			hcolor[1] = 1.0;
			hcolor[2] = 1.0;
			
			if ( blindingTime)
			{
				CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, hcolor);
			}
			else
			{
				cgBlindingTime = 0;
			}						
			
		}
		

	}

	if ( (cg.refdef.viewContents&CONTENTS_LAVA) )
	{//tint screen red
		float phase = cg.time / 1000.0 * WAVE_FREQUENCY * M_PI * 2;
		hcolor[3] = 0.5 + (0.15f*sin( phase ));
		hcolor[0] = 0.7f;
		hcolor[1] = 0;
		hcolor[2] = 0;
		
		CG_DrawRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, hcolor  );
	}
	else if ( (cg.refdef.viewContents&CONTENTS_SLIME) )
	{//tint screen green
		float phase = cg.time / 1000.0 * WAVE_FREQUENCY * M_PI * 2;
		hcolor[3] = 0.4 + (0.1f*sin( phase ));
		hcolor[0] = 0;
		hcolor[1] = 0.7f;
		hcolor[2] = 0;
		
		CG_DrawRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, hcolor  );
	}
	else if ( (cg.refdef.viewContents&CONTENTS_WATER) )
	{//tint screen light blue -- FIXME: don't do this if CONTENTS_FOG? (in case someone *does* make a water shader with fog in it?)
		float phase = cg.time / 1000.0 * WAVE_FREQUENCY * M_PI * 2;
		hcolor[3] = 0.3 + (0.05f*sin( phase ));
		hcolor[0] = 0;
		hcolor[1] = 0.2f;
		hcolor[2] = 0.8;
		
		CG_DrawRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, hcolor  );
	}
}

static void CG_Draw2D( void ) {
	float			inTime = cg.invenSelectTime+WEAPON_SELECT_TIME;
	float			wpTime = cg.weaponSelectTime+WEAPON_SELECT_TIME;
	float			fallTime; 
	float			bestTime;
	int				drawSelect = 0;

    cg_obpReticleBoundsValid = qfalse;
    cg_obpHudMenuOpen = (trap_Key_GetCatcher() & KEYCATCH_UI) ? qtrue : qfalse;
    CG_OBPResetHudSelection();

	// if we are taking a levelshot for the menu, don't draw anything
	if ( cg.levelShot ) {
        CG_OBPPublishHudVisibility(qtrue);
		return;
	}

	if (cgs.clientinfo[cg.snap->ps.clientNum].team == TEAM_SPECTATOR)
	{
		cgRageTime = 0;
		cgRageFadeTime = 0;
		cgRageFadeVal = 0;

		cgRageRecTime = 0;
		cgRageRecFadeTime = 0;
		cgRageRecFadeVal = 0;
		cgRageWasAlt = qfalse;

		cgAbsorbTime = 0;
		cgAbsorbFadeTime = 0;
		cgAbsorbFadeVal = 0;
		cgAbsorbWasDeadlySight = qfalse;

		cgProtectTime = 0;
		cgProtectFadeTime = 0;
		cgProtectFadeVal = 0;
		cgProtectWasAlt = qfalse;

		cgBlindingTime = 0;
		cgBlindingFadeTime = 0;
		cgBlindingFadeVal = 0;

		cgYsalTime = 0;
		cgYsalFadeTime = 0;
		cgYsalFadeVal = 0;
	}

	// Failure choices are a UI flow, independent of whether the HUD is enabled.
	CG_CampaignUpdateMissionMenu();
	if ( cg_draw2D.integer == 0 ) 
		{//Raz: If you fall to your death, then turn cg_draw2D off, your camera will not update
		//		Clear the fall vector to avoid that.
		gCGHasFallVector = qfalse;
		VectorClear( gCGFallVector );
        CG_OBPPublishHudVisibility(qtrue);
		return;
	}


    /* The draw path uses the same predicate; avoid a one-frame radar/HUD
     * flash when opening the scoreboard or while its fade is still visible. */
    cg.scoreBoardShowing = CG_ScoreboardVisible();
    CG_OBPPublishHudVisibility(cg_obpHudMenuOpen ? 1 : (cg.scoreBoardShowing || cg.snap->ps.pm_type == PM_INTERMISSION) ? 2 : in_camera ? 1 : 0);
    CG_OBPNoticeCursor = OBP_HUD_NOTICE_TOP;
    CG_OBPUpdateConnectionState();

	if (in_camera || CG_CampaignHideHUD()) {
		CGCam_DrawWideScreen();
		CG_CampaignDraw();
		CG_OBPPublishHudVisibility(1);
		if (in_camera) CG_SaberClashFlare();
		return;
	}

	if ( cg.snap->ps.pm_type == PM_INTERMISSION ) {
		CG_DrawIntermission();
		CG_ChatBox_DrawStrings();
		return;
	}

	CG_Draw2DScreenTints();
	CGCam_DrawWideScreen();

	if (!cg.scoreBoardShowing && cg.snap->ps.rocketLockIndex != ENTITYNUM_NONE && (cg.time - cg.snap->ps.rocketLockTime) > 0)
	{
		CG_DrawRocketLocking( cg.snap->ps.rocketLockIndex, cg.snap->ps.rocketLockTime );
	}

	/*
	 * OBP Battlefront HUD draws E-Web ITEM health, cloak battery and jetpack
	 * fuel together inside one framed right-side module. Do not draw the old
	 * loose resource/E-Web bars.
	 */
	if (0 && cg.snap->ps.jetpackFuel <= 250 && cgs.clientinfo[cg.snap->ps.clientNum].team != TEAM_SPECTATOR)
	{
        CG_DrawJetpackFuel();        
	}
	if (0 && cg.snap->ps.cloakFuel <= 250 && cgs.clientinfo[cg.snap->ps.clientNum].team != TEAM_SPECTATOR)
	{
		CG_DrawCloakFuel();
	}
	/* E-Web health is now the white ITEM column in CG_OBPDrawFuelBattery(). */

	CG_DrawForceSeeVanillaAura();
	CG_DrawDeadlySightAura();

	// Draw this before the text so that any text won't get clipped off
	CG_DrawZoomMask();

/*
	if (cg.cameraMode) {
		return;
	}
*/
	if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR ) {
        if (!cg.scoreBoardShowing) {
            CG_DrawSpectator();
            CG_DrawCrosshair(NULL, 0);
            CG_DrawCrosshairNames();
            CG_SaberClashFlare();
        }
	} else {
		// don't draw any status if dead or the scoreboard is being explicitly shown
		if ( !cg.scoreBoardShowing && cg.snap->ps.stats[STAT_HEALTH] > 0 ) {

			if ( /*cg_drawStatus.integer*/0 ) {
				//Reenable if stats are drawn with menu system again
				Menu_PaintAll();
				CG_DrawTimedMenus();
			}
      
			//CG_DrawTemporaryStats();

			CG_DrawAmmoWarning();

			if (cg_drawStatus.integer)
			{
				CG_DrawIconBackground();
			}

			if (inTime > wpTime)
			{
				drawSelect = 1;
				bestTime = cg.invenSelectTime;
			}
			else //only draw the most recent since they're drawn in the same place
			{
				drawSelect = 2;
				bestTime = cg.weaponSelectTime;
			}

			if (cg.forceSelectTime > bestTime)
			{
				drawSelect = 3;
			}
	if (cg.delaySelectTime < cg.time && !cg.snap->ps.zoomMode &&
        (!cg.predictedPlayerState.m_iVehicleNum || !CG_OBPMidTrayHidden()))	// Time is up for the HUD to display
	{
			switch(drawSelect)
			{
			case 1:
				CG_DrawInvenSelect();
				break;
			case 2:
				if (cg.snap->ps.weaponTime <=0)
				{
				CG_DrawWeaponSelect();
				}
				break;
			case 3:
				CG_DrawForceSelect();
				break;
			default:
				break;
			}
	}

			/* Wrapped selection labels establish their reservation first. */
			CG_DrawCrosshairNames();

			if (cg_drawStatus.integer)
			{
				//Powerups now done with upperright stuff
				//CG_DrawPowerupIcons();

				CG_DrawFlagStatus();
			}

			CG_SaberClashFlare();

			if (cg_drawStatus.integer)
			{
				CG_DrawStats();
			}

			CG_DrawActiveItems();
			CG_DrawPickupItem();
			//Do we want to use this system again at some point?
			//CG_DrawReward();
		}
    
	}

	/* Status pages use this frame's measured selection label, never a stale
	 * previous-frame height. Both sides retain identical reservations. */
	if (!cg.scoreBoardShowing && cg.snap->ps.holocronBits)
		CG_DrawHolocronIcons();
	if (!cg.scoreBoardShowing && cg.snap->ps.fd.forcePowersActive)
		CG_DrawActivePowers();

	if (cg.snap->ps.fallingToDeath)
	{
		vec4_t	hcolor;

		fallTime = (float)(cg.time - cg.snap->ps.fallingToDeath);

		fallTime /= (FALL_FADE_TIME/2);

		if (fallTime < 0)
		{
			fallTime = 0;
		}
		if (fallTime > 1)
		{
			fallTime = 1;
		}

		hcolor[3] = fallTime;
		hcolor[0] = 0;
		hcolor[1] = 0;
		hcolor[2] = 0;

		CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, hcolor);

		if (!gCGHasFallVector)
		{
			VectorCopy(cg.snap->ps.origin, gCGFallVector);
			gCGHasFallVector = qtrue;
		}
	}
	else
	{
		if (gCGHasFallVector)
		{
			gCGHasFallVector = qfalse;
			VectorClear(gCGFallVector);
		}
	}

    if (!cg.scoreBoardShowing) {
        CG_DrawMiniScoreboard();
        CG_DrawRadar(RADAR_Y);
    }

	if ( !CG_DrawFollow() ) {
		CG_DrawWarmup();
	}

	CG_DrawVote();
	CG_DrawTeamVote();

    /* The graph/disconnect icon can extend below the scoreboard backdrop
     * into its chat strip; keep that strip clear while the board is visible. */
    if (!cg.scoreBoardShowing)
        CG_DrawLagometer();
	

	if (!cg_paused.integer && !cg.scoreBoardShowing) {
		CG_DrawBracketedEntities();
		CG_DrawUpperRight(OBP_HUD_AUX_TOP);
	}



	if (cgSiegeRoundState)
	{
		char pStr[1024];
		int rTime = 0;

		//cgSiegeRoundBeganTime = 0;

		switch (cgSiegeRoundState)
		{
		case 1:
			CG_CenterPrint(CG_GetStringEdString("MP_INGAME", "WAITING_FOR_PLAYERS"), SCREEN_HEIGHT * 0.30, BIGCHAR_WIDTH);
			break;
		case 2:
			rTime = (SIEGE_ROUND_BEGIN_TIME - (cg.time - cgSiegeRoundTime));
		
			if (rTime < 0)
			{
				rTime = 0;
			}
			if (rTime > SIEGE_ROUND_BEGIN_TIME)
			{
				rTime = SIEGE_ROUND_BEGIN_TIME;
			}

			rTime /= 1000;

			rTime += 1;

			if (rTime < 1)
			{
				rTime = 1;
			}

			if (rTime <= 3 && rTime != cgSiegeRoundCountTime)
			{
				cgSiegeRoundCountTime = rTime;

				switch (rTime)
				{
				case 1:
					trap_S_StartLocalSound( cgs.media.count1Sound, CHAN_ANNOUNCER );
					break;
				case 2:
					trap_S_StartLocalSound( cgs.media.count2Sound, CHAN_ANNOUNCER );
					break;
				case 3:
					trap_S_StartLocalSound( cgs.media.count3Sound, CHAN_ANNOUNCER );
					break;
				default:
					break;
				}
			}

			Q_strncpyz( pStr, va("%s %i...", CG_GetStringEdString("MP_INGAME", "ROUNDBEGINSIN"), rTime), sizeof(pStr) );			CG_CenterPrint(pStr, SCREEN_HEIGHT * 0.30, BIGCHAR_WIDTH);
			//same
			break;
		default:
			break;
		}

		cgSiegeEntityRender = 0;
	}
	else if (cgSiegeRoundTime)
	{
		CG_CenterPrint("", SCREEN_HEIGHT * 0.30, BIGCHAR_WIDTH);
		cgSiegeRoundTime = 0;

		//cgSiegeRoundBeganTime = cg.time;
		cgSiegeEntityRender = 0;
	}
	else if (cgSiegeRoundBeganTime)
	{ //Draw how much time is left in the round based on local info.
		int timedTeam = TEAM_FREE;
		int timedValue = 0;

		if (cgSiegeEntityRender)
		{ //render the objective item model since this client has it
			CG_DrawSiegeHUDItem();
		}

		if (team1Timed)
		{
			timedTeam = TEAM_RED; //team 1
			if (cg_beatingSiegeTime)
			{
				timedValue = cg_beatingSiegeTime;
			}
			else
			{
				timedValue = team1Timed;
			}
		}
		else if (team2Timed)
		{
			timedTeam = TEAM_BLUE; //team 2
			if (cg_beatingSiegeTime)
			{
				timedValue = cg_beatingSiegeTime;
			}
			else
			{
				timedValue = team2Timed;
			}
		}

		if (timedTeam != TEAM_FREE)
		{ //one of the teams has a timer
			int timeRemaining;
			qboolean isMyTeam = qfalse;

			if (cgs.siegeTeamSwitch && !cg_beatingSiegeTime)
			{ //in switchy mode but not beating a time, so count up.
				timeRemaining = (cg.time-cgSiegeRoundBeganTime);
				if (timeRemaining < 0)
				{
					timeRemaining = 0;
				}
			}
			else
			{
				timeRemaining = (((cgSiegeRoundBeganTime)+timedValue) - cg.time);
			}

			if (timeRemaining > timedValue)
			{
				timeRemaining = timedValue;
			}
			else if (timeRemaining < 0)
			{
				timeRemaining = 0;
			}

			if (timeRemaining)
			{
				timeRemaining /= 1000;
			}

			if (cg.predictedPlayerState.persistant[PERS_TEAM] == timedTeam)
			{ //the team that's timed is the one this client is on
				isMyTeam = qtrue;
			}

			CG_DrawSiegeTimer(timeRemaining, isMyTeam);
		}
	}
	else
	{
		cgSiegeEntityRender = 0;
	}

	if ( cg_siegeDeathTime )
	{
		int timeRemaining = ( cg_siegeDeathTime - cg.time );

		if ( timeRemaining < 0 )
		{
			timeRemaining = 0;
			cg_siegeDeathTime = 0;
		}

		if ( timeRemaining )
		{
			timeRemaining /= 1000;
		}

		CG_DrawSiegeDeathTimer( timeRemaining );
	}

	// don't draw center string if scoreboard is up
	cg.scoreBoardShowing = CG_DrawScoreboard();
	if (!cg.scoreBoardShowing && !cg_obpHudConnectionState) {
		CG_DrawCenterString();
	}
	
	CG_CampaignDraw();
	// always draw chat
	CG_ChatBox_DrawStrings();
}


static void CG_DrawTourneyScoreboard() {
}

/*
=====================
CG_DrawActive

Perform all drawing needed to completely fill the screen
=====================
*/
void CG_DrawActive( stereoFrame_t stereoView ) {
	float		separation;
	vec3_t		baseOrg;

	// optionally draw the info screen instead
	if ( !cg.snap ) {
		CG_DrawInformation();
		return;
	}

	// optionally draw the tournement scoreboard instead
	if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR &&
		( cg.snap->ps.pm_flags & PMF_SCOREBOARD ) ) {
		CG_DrawTourneyScoreboard();
		return;
	}

	switch ( stereoView ) {
	case STEREO_CENTER:
		separation = 0;
		break;
	case STEREO_LEFT:
		separation = -cg_stereoSeparation.value / 2;
		break;
	case STEREO_RIGHT:
		separation = cg_stereoSeparation.value / 2;
		break;
	default:
		separation = 0;
		CG_Error( "CG_DrawActive: Undefined stereoView" );
	}


	// clear around the rendered view if sized down
	CG_TileClear();

	// offset vieworg appropriately if we're doing stereo separation
	VectorCopy( cg.refdef.vieworg, baseOrg );
	if ( separation != 0 ) {
		VectorMA( cg.refdef.vieworg, -separation, cg.refdef.viewaxis[1], cg.refdef.vieworg );
	}

	cg.refdef.rdflags |= RDF_DRAWSKYBOX;

	// draw 3D view
	trap_R_RenderScene( &cg.refdef );

	// restore original viewpoint if running stereo
	if ( separation != 0 ) {
		VectorCopy( baseOrg, cg.refdef.vieworg );
	}

	// draw status bar and other floating elements
 	CG_Draw2D();
}



