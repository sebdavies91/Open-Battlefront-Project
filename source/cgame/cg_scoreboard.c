// Copyright (C) 1999-2000 Id Software, Inc.
//
// cg_scoreboard -- draw the scoreboard on top of the game screen
#include "cg_local.h"
#include "../game/obp_localization.h"
#include "../qcommon/obp_ui_typography.h"
#include "../qcommon/qfiles.h"
#include "../ui/ui_shared.h"
#include "../game/bg_saga.h"

#define	SCOREBOARD_X		(0)

#define SB_HEADER			86
#define SB_TOP				(SB_HEADER+32)

// Where the status bar starts, so we don't overwrite it
#define SB_STATUSBAR		420

#define SB_NORMAL_HEIGHT	25
#define SB_INTER_HEIGHT		15 // interleaved height

#define SB_MAXCLIENTS_NORMAL  ((SB_STATUSBAR - SB_TOP) / SB_NORMAL_HEIGHT)
#define SB_MAXCLIENTS_INTER   ((SB_STATUSBAR - SB_TOP) / SB_INTER_HEIGHT - 1)

/*
 * Keep one readable menu font and row height at every population. Additional
 * entries use pages; a full server never makes the text or rows smaller.
 * - non-team modes use a second column when one page column is full;
 * - team modes always use two columns, with BLUE on the left and RED on the
 *   right.  Both columns use the same neutral gray as the in-game menus.
 *   Spectators and unusual transitional entries use the remaining
 *   capacity without dropping any transmitted score.
 */
#define SB_COMPACT_MARGIN                12
#define SB_COMPACT_COLUMN_GAP            12
#define SB_COMPACT_TITLE_Y               32
#define SB_COMPACT_HEADER_Y             CG_ScoreboardHeaderY()
#define SB_COMPACT_TOP                  CG_ScoreboardTop()
#define SB_COMPACT_BOTTOM               (CG_ScoreboardFooterY() - 6)
#define SB_COMPACT_MAX_ROWS      MAX_CLIENTS
#define SB_COMPACT_ROWS_PER_PAGE         16
#define SB_COMPACT_LINE_HEIGHT           20
#define SB_COMPACT_TEXT_HEIGHT           14
#define SB_COMPACT_TEXT_SCALE s_scoreboardTextScale
#define SB_COMPACT_TITLE_SCALE OBP_UI_TITLE_SCALE
#define SB_COMPACT_TEXT_STYLE (ITEM_TEXTSTYLE_OUTLINED | STYLE_TOP_ALIGN)
#define SB_COMPACT_HINT_SCALE OBP_UI_DESCRIPTION_SCALE
#define SB_COMPACT_TEXT_FONT          FONT_MEDIUM

/* Match the neutral grays used by the in-game menu assets. */
#define SB_INGAME_MENU_TEXT_GRAY       0.8f
#define SB_INGAME_MENU_PANEL_GRAY      0.1f
#define SB_INGAME_MENU_PANEL_ALPHA     0.82f

// Used when interleaved



#define SB_LEFT_BOTICON_X	(SCOREBOARD_X+0)
#define SB_LEFT_HEAD_X		(SCOREBOARD_X+32)
#define SB_RIGHT_BOTICON_X	(SCOREBOARD_X+64)
#define SB_RIGHT_HEAD_X		(SCOREBOARD_X+96)
// Normal
#define SB_BOTICON_X		(SCOREBOARD_X+32)
#define SB_HEAD_X			(SCOREBOARD_X+64)

#define SB_SCORELINE_X		100
#define SB_SCORELINE_WIDTH	(640 - SB_SCORELINE_X * 2)

#define SB_RATING_WIDTH	    0 // (6 * BIGCHAR_WIDTH)
#define SB_NAME_X			(SB_SCORELINE_X)
//[ExpSys]
#define SB_SCORE_X			(SB_SCORELINE_X + .45 * SB_SCORELINE_WIDTH)
#define SB_PING_X			(SB_SCORELINE_X + .60 * SB_SCORELINE_WIDTH)
#define SB_TIME_X			(SB_SCORELINE_X + .75 * SB_SCORELINE_WIDTH)
#define SB_SKILL_X			(SB_SCORELINE_X + .90 * SB_SCORELINE_WIDTH)

/* basejka values
#define SB_SCORE_X			(SB_SCORELINE_X + .55 * SB_SCORELINE_WIDTH)
#define SB_PING_X			(SB_SCORELINE_X + .70 * SB_SCORELINE_WIDTH)
#define SB_TIME_X			(SB_SCORELINE_X + .85 * SB_SCORELINE_WIDTH)
*/
//[/ExpSys]

// The new and improved score board
//
// In cases where the number of clients is high, the score board heads are interleaved
// here's the layout

//
//	0   32   80  112  144   240  320  400   <-- pixel position
//  bot head bot head score ping time name
//  
//  wins/losses are drawn on bot icon now

static qboolean localClient; // true if local client has been displayed
static float s_scoreboardTextScale = OBP_UI_DATA_SCALE;
static qboolean s_scoreboardHasPrimaryTitle;

static void CG_UpdateScoreboardFontScale( void )
{
	/* A single data tier, with row height/pagination computed from the actual font. */
	s_scoreboardTextScale = OBP_UI_DATA_SCALE;
}

/*
 * Scoreboard-only team memory.  A player who becomes a spectator remains in
 * the column of the last Red/Blue team observed for that same client identity.
 * This never writes session data or changes the server-side team.
 */
static team_t s_scoreboardPreviousTeam[MAX_CLIENTS];
static qboolean s_scoreboardPreviousTeamValid[MAX_CLIENTS];

void CG_ScoreboardClearClientTeam( int clientNum )
{
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS )
	{
		return;
	}

	s_scoreboardPreviousTeam[clientNum] = TEAM_FREE;
	s_scoreboardPreviousTeamValid[clientNum] = qfalse;
}

void CG_ScoreboardTrackClientTeam( int clientNum, team_t team )
{
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS )
	{
		return;
	}

	if ( team == TEAM_BLUE || team == TEAM_RED )
	{
		s_scoreboardPreviousTeam[clientNum] = team;
		s_scoreboardPreviousTeamValid[clientNum] = qtrue;
	}
}

static team_t CG_ScoreboardDisplayTeam( const score_t *score )
{
	clientInfo_t *ci;

	if ( !score || score->client < 0 || score->client >= cgs.maxclients || score->client >= MAX_CLIENTS )
	{
		return TEAM_SPECTATOR;
	}

	ci = &cgs.clientinfo[score->client];
	CG_ScoreboardTrackClientTeam( score->client, ci->team );

	if ( ci->team == TEAM_SPECTATOR &&
		s_scoreboardPreviousTeamValid[score->client] )
	{
		return s_scoreboardPreviousTeam[score->client];
	}

	return ci->team;
}

/*
=========================
CG_ScoreboardUsesTeamOrder

Cooperative retains team columns. Singleplayer displays individual scores even
though campaign actors still use team relationships internally.
=========================
*/
static qboolean CG_ScoreboardUsesTeamOrder( void )
{
	return cgs.gametype != GT_SINGLEPLAYER && BG_IsTeamGametype(cgs.gametype);
}

/* Shared with CG_Draw2D so gameplay HUD elements disappear on the first
 * scoreboard frame as well as during the scoreboard's fade. No draw calls. */
qboolean CG_ScoreboardVisible( void )
{
	if ( !cg.snap || cg_paused.integer || (trap_Key_GetCatcher() & KEYCATCH_UI) || (cg.warmup && !cg.showScores) )
	{
		return qfalse;
	}
	if ( cg.showScores || cg.predictedPlayerState.pm_type == PM_DEAD ||
		cg.predictedPlayerState.pm_type == PM_INTERMISSION )
	{
		return qtrue;
	}
	return CG_FadeColor(cg.scoreFadeTime, FADE_TIME) != NULL;
}

typedef struct scoreboardCompactLayout_s
{
	int columns;
	int rowsPerColumn;
	int rowsPerPage;
	int columnWidth;
	int lineHeight;
	int textHeight;
	int nameOffset;
	int scoreOffset;
	int pingOffset;
	int timeOffset;
	int skillOffset;
	int scoreWidth;
	int pingWidth;
	int timeWidth;
	int skillWidth;
	int nameMaxWidth;
} scoreboardCompactLayout_t;

static int CG_ScoreboardTextHeight(float scale)
{
 int h = CG_Text_Height("Ag", scale, SB_COMPACT_TEXT_FONT);
 return (h > 0 ? h : 14) + 2;
}
static int CG_ScoreboardSecondTitleY(void)
{
 return SB_COMPACT_TITLE_Y + (s_scoreboardHasPrimaryTitle ? CG_ScoreboardTextHeight(SB_COMPACT_TITLE_SCALE) + 5 : 0);
}
static int CG_ScoreboardTeamY(void)
{
 return CG_ScoreboardSecondTitleY() + CG_ScoreboardTextHeight(SB_COMPACT_TITLE_SCALE) + 7;
}
static int CG_ScoreboardHeaderY(void)
{
 return CG_ScoreboardTeamY() + CG_ScoreboardTextHeight(SB_COMPACT_TEXT_SCALE) + 6;
}
static int CG_ScoreboardTop(void)
{
 return CG_ScoreboardHeaderY() + CG_ScoreboardTextHeight(SB_COMPACT_TEXT_SCALE) + 8;
}
static int CG_ScoreboardFooterY(void)
{
 /* Leave a separate bottom strip for the chat and editable chat footer. */
 return 459 - CG_ScoreboardTextHeight(SB_COMPACT_HINT_SCALE);
}

static int CG_ScoreboardFieldWidth( const char *heading, const char *example,
	int columns )
{
	int width = CG_Text_Width(heading, SB_COMPACT_TEXT_SCALE, SB_COMPACT_TEXT_FONT);
	int sampleWidth = CG_Text_Width(example, SB_COMPACT_TEXT_SCALE, SB_COMPACT_TEXT_FONT);
	int maximum = columns == 2 ? 48 : 96;
	if ( width < sampleWidth ) width = sampleWidth;
	width += 2; /* Include the same shadow margin used by the fitting routine. */
	return width > maximum ? maximum : width;
}

/*
===================================
CG_CalculateCompactScoreboardLayout

Measure the font once, reserve real numeric/header widths and keep rows tall
enough for the measured font. Population never reduces text size or row height.
===================================
*/
static void CG_CalculateCompactScoreboardLayout( int columns, int rows,
	scoreboardCompactLayout_t *layout )
{
	int availableHeight;
	int right;
	const char *scoreHeading;

	CG_UpdateScoreboardFontScale();
	memset( layout, 0, sizeof(*layout) );

	layout->columns = columns;
	if ( layout->columns < 1 )
	{
		layout->columns = 1;
	}
	else if ( layout->columns > 2 )
	{
		layout->columns = 2;
	}

	layout->columnWidth = (SCREEN_WIDTH - (SB_COMPACT_MARGIN * 2) -
		(SB_COMPACT_COLUMN_GAP * (layout->columns - 1))) / layout->columns;

	availableHeight = SB_COMPACT_BOTTOM - SB_COMPACT_TOP;
	layout->textHeight = CG_ScoreboardTextHeight(SB_COMPACT_TEXT_SCALE);
	layout->lineHeight = layout->textHeight + 4;
	if ( layout->lineHeight < SB_COMPACT_LINE_HEIGHT )
		layout->lineHeight = SB_COMPACT_LINE_HEIGHT;
	layout->rowsPerPage = availableHeight / layout->lineHeight;
	if ( layout->rowsPerPage > SB_COMPACT_ROWS_PER_PAGE )
		layout->rowsPerPage = SB_COMPACT_ROWS_PER_PAGE;
	if ( layout->rowsPerPage < 1 ) layout->rowsPerPage = 1;
	layout->rowsPerColumn = rows < layout->rowsPerPage ? rows : layout->rowsPerPage;
	if ( layout->rowsPerColumn < 1 ) layout->rowsPerColumn = 1;

	scoreHeading = (cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL)
		? CG_GetStringEdString("MP_INGAME", "W_L")
		: CG_GetStringEdString("MP_INGAME", "SCORE");
	layout->scoreWidth = CG_ScoreboardFieldWidth(scoreHeading, "-9999", layout->columns);
	layout->pingWidth = CG_ScoreboardFieldWidth(CG_GetStringEdString("MP_INGAME", "PING"), "999", layout->columns);
	layout->timeWidth = CG_ScoreboardFieldWidth(CG_GetStringEdString("MP_INGAME", "TIME"), "999", layout->columns);
	layout->skillWidth = cgs.gametype == GT_SIEGE ? 0 :
		CG_ScoreboardFieldWidth(CG_GetStringEdString("OBP_MENUS", "SKILL"), "9999", layout->columns);

	/* Numeric offsets are right edges. A fixed gutter separates every field;
	 * wide translated labels/exceptional numbers are clipped, never shrunk. */
	right = layout->columnWidth - 8;
	layout->skillOffset = right;
	if ( layout->skillWidth ) right -= layout->skillWidth + 8;
	layout->timeOffset = right;
	right -= layout->timeWidth + 8;
	layout->pingOffset = right;
	right -= layout->pingWidth + 8;
	layout->scoreOffset = right;
	layout->nameOffset = 8 + CG_Text_Width("R", SB_COMPACT_TEXT_SCALE, SB_COMPACT_TEXT_FONT) + 4;
	layout->nameMaxWidth = right - layout->scoreWidth - layout->nameOffset - 8;
}

/*
=============================
CG_CopyScoreboardNameForWidth

Fit complete color escapes and language characters, reserving an ellipsis when
clipping. This also handles extended ^10..^13 colors and small output buffers.
=============================
*/
static void CG_CopyScoreboardTextForWidth( const char *name, char *out,
    int outSize, int maxWidth, float textScale )
{
    if (!out || outSize < 1) return;
    if (!name || maxWidth <= 2) { out[0] = 0; return; }
    CG_OBPFitText(out, outSize, name, textScale, SB_COMPACT_TEXT_FONT, maxWidth - 2);
}

static void CG_CopyScoreboardNameForWidth( const char *name, char *out,
	int outSize, int maxWidth )
{
	CG_CopyScoreboardTextForWidth(name, out, outSize, maxWidth, SB_COMPACT_TEXT_SCALE);
}

/*
==============================
CG_AppendCompactScoreboardTeam
==============================
*/
static void CG_AppendCompactScoreboardTeam( score_t **ordered, qboolean *added,
	int *count, team_t team )
{
	int i;

	for ( i = 0; i < cg.numScores && i < MAX_CLIENTS && *count < MAX_CLIENTS; i++ )
	{
		score_t *score;
		clientInfo_t *ci;

		if ( added[i] )
		{
			continue;
		}

		score = &cg.scores[i];
		if ( score->client < 0 || score->client >= cgs.maxclients || score->client >= MAX_CLIENTS )
		{
			continue;
		}

		ci = &cgs.clientinfo[score->client];
		if ( ci->team != team )
		{
			continue;
		}

		ordered[*count] = score;
		(*count)++;
		added[i] = qtrue;
	}
}

/*
====================================
CG_BuildNonTeamCompactScoreboardOrder
====================================
*/
static int CG_BuildNonTeamCompactScoreboardOrder( score_t **ordered )
{
	qboolean added[MAX_CLIENTS];
	int count;
	int i;

	memset( added, 0, sizeof(added) );
	count = 0;

	CG_AppendCompactScoreboardTeam( ordered, added, &count, TEAM_FREE );
	CG_AppendCompactScoreboardTeam( ordered, added, &count, TEAM_SPECTATOR );
	CG_AppendCompactScoreboardTeam( ordered, added, &count, TEAM_RED );
	CG_AppendCompactScoreboardTeam( ordered, added, &count, TEAM_BLUE );

	for ( i = 0; i < cg.numScores && i < MAX_CLIENTS && count < MAX_CLIENTS; i++ )
	{
		if ( !added[i] && cg.scores[i].client >= 0 &&
			cg.scores[i].client < cgs.maxclients && cg.scores[i].client < MAX_CLIENTS )
		{
			ordered[count++] = &cg.scores[i];
		}
	}

	return count;
}

/*
=================================
CG_BuildTeamCompactScoreboardLists

BLUE is anchored to the left column and RED to the right.  A team overflow,
spectators and transitional entries remain accessible through paging, even
when all 128 transmitted clients occupy the same column.
=================================
*/
static void CG_BuildTeamCompactScoreboardLists( score_t **left, int *leftCount,
	score_t **right, int *rightCount )
{
	score_t *other[MAX_CLIENTS];
	int otherCount;
	int i;

	*leftCount = 0;
	*rightCount = 0;
	otherCount = 0;

	for ( i = 0; i < cg.numScores && i < MAX_CLIENTS; i++ )
	{
		score_t *score = &cg.scores[i];
		team_t displayTeam;

		if ( score->client < 0 || score->client >= cgs.maxclients || score->client >= MAX_CLIENTS )
		{
			continue;
		}

		displayTeam = CG_ScoreboardDisplayTeam( score );
		if ( displayTeam == TEAM_BLUE )
		{
			left[(*leftCount)++] = score;
		}
		else if ( displayTeam == TEAM_RED )
		{
			right[(*rightCount)++] = score;
		}
		else
		{
			other[otherCount++] = score;
		}
	}

	/* Spectators with no recorded previous team use the emptier column. */
	for ( i = 0; i < otherCount; i++ )
	{
		if ( *leftCount <= *rightCount )
		{
			left[(*leftCount)++] = other[i];
		}
		else
		{
			right[(*rightCount)++] = other[i];
		}
	}
}

static void CG_DrawScoreboardRightText( int right, int y, int width,
	const char *text, vec4_t color )
{
	char fitted[MAX_STRING_CHARS];
	CG_CopyScoreboardNameForWidth(text, fitted, sizeof(fitted), width);
	CG_Text_Paint(right - 2 - CG_OBPTextPaintWidth(fitted, SB_COMPACT_TEXT_SCALE, SB_COMPACT_TEXT_FONT),
		y, SB_COMPACT_TEXT_SCALE, color, fitted, 0, 0,
		SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT);
}

static void CG_DrawCompactScoreboardHeader( int x,
	const scoreboardCompactLayout_t *layout, team_t team, int count, float fade )
{
	char scoreHeading[100], fitted[MAX_STRING_CHARS];
	vec4_t textColor = {1, 1, 1, fade};
	vec4_t panelColor = {0.18f, 0.18f, 0.18f, fade * 0.95f};
	const char *caption = team == TEAM_BLUE ? OBP_LocalText("OBP_RUNTIME_TEAM_BLUE", DEFAULT_BLUETEAM_NAME) :
		team == TEAM_RED ? OBP_LocalText("OBP_RUNTIME_TEAM_RED", DEFAULT_REDTEAM_NAME) : OBP_LocalText("OBP_RUNTIME_PLAYERS_84E12AC655", "Players");

	CG_CopyScoreboardNameForWidth(va("%s (%d)", caption, count), fitted,
		sizeof(fitted), layout->columnWidth - 16);
	CG_Text_Paint(x + 8, CG_ScoreboardTeamY(), SB_COMPACT_TEXT_SCALE, textColor, fitted, 0, 0,
		SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT);
	CG_FillRect(x, SB_COMPACT_HEADER_Y - 4, layout->columnWidth, layout->textHeight + 8, panelColor);

	if ( cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL )
		trap_SP_GetStringTextString("MP_INGAME_W_L", scoreHeading, sizeof(scoreHeading));
	else
		Q_strncpyz(scoreHeading, CG_GetStringEdString("MP_INGAME", "SCORE"), sizeof(scoreHeading));

	CG_CopyScoreboardNameForWidth(CG_GetStringEdString("MP_INGAME", "NAME"),
		fitted, sizeof(fitted), layout->nameMaxWidth);
	CG_Text_Paint(x + layout->nameOffset, SB_COMPACT_HEADER_Y,
		SB_COMPACT_TEXT_SCALE, textColor, fitted, 0, 0,
		SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT);
	CG_DrawScoreboardRightText(x + layout->scoreOffset, SB_COMPACT_HEADER_Y,
		layout->scoreWidth, scoreHeading, textColor);
	CG_DrawScoreboardRightText(x + layout->pingOffset, SB_COMPACT_HEADER_Y,
		layout->pingWidth, CG_GetStringEdString("MP_INGAME", "PING"), textColor);
	CG_DrawScoreboardRightText(x + layout->timeOffset, SB_COMPACT_HEADER_Y,
		layout->timeWidth, CG_GetStringEdString("MP_INGAME", "TIME"), textColor);
	if ( layout->skillWidth )
		CG_DrawScoreboardRightText(x + layout->skillOffset, SB_COMPACT_HEADER_Y,
			layout->skillWidth, CG_GetStringEdString("OBP_MENUS", "SKILL"), textColor);
}

static void CG_DrawCompactScoreboardEntry( int x, int rowTop,
	const scoreboardCompactLayout_t *layout, score_t *score, float fade )
{
	clientInfo_t *ci;
	vec4_t rowColor = {SB_INGAME_MENU_PANEL_GRAY, SB_INGAME_MENU_PANEL_GRAY,
		SB_INGAME_MENU_PANEL_GRAY, fade * SB_INGAME_MENU_PANEL_ALPHA};
	vec4_t textColor = {1, 1, 1, fade};
	const char *scoreText;
	int textY;
	char fittedName[MAX_NAME_LENGTH * 2];

	if ( !score || score->client < 0 || score->client >= cgs.maxclients ||
		score->client >= MAX_CLIENTS )
		return;
	ci = &cgs.clientinfo[score->client];

	if ( ((rowTop - SB_COMPACT_TOP) / layout->lineHeight) & 1 )
		rowColor[0] = rowColor[1] = rowColor[2] = 0.14f;
	if ( score->client == cg.snap->ps.clientNum )
	{
		rowColor[0] = rowColor[1] = 0.45f;
		rowColor[2] = 0.14f;
		rowColor[3] = fade * 0.92f;
		localClient = qtrue;
	}
	CG_FillRect(x, rowTop, layout->columnWidth, layout->lineHeight - 1, rowColor);

	/* CG_Text_Paint uses a top origin, not a baseline. Center the text within
	 * its own row so the local-player highlight aligns with the right name. */
	textY = rowTop + (layout->lineHeight - layout->textHeight) / 2;
	if ( OBP_ClientMaskContains(cg.snap->ps.readyClients, score->client) )
		CG_Text_Paint(x + 4, textY, SB_COMPACT_TEXT_SCALE, textColor, "R", 0, 1,
			SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT);

	CG_CopyScoreboardNameForWidth(ci->name, fittedName, sizeof(fittedName), layout->nameMaxWidth);
	CG_Text_Paint(x + layout->nameOffset, textY, SB_COMPACT_TEXT_SCALE,
		textColor, fittedName, 0, 0, SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT);

	if ( score->ping == -1 ) scoreText = "-";
	else if ( cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL )
		scoreText = va("%i/%i", ci->wins, ci->losses);
	else if ( ci->team == TEAM_SPECTATOR ) scoreText = "-";
	else scoreText = va("%i", score->score);
	CG_DrawScoreboardRightText(x + layout->scoreOffset, textY, layout->scoreWidth, scoreText, textColor);
	CG_DrawScoreboardRightText(x + layout->pingOffset, textY, layout->pingWidth,
		score->ping == -1 ? "-" : va("%i", score->ping), textColor);
	CG_DrawScoreboardRightText(x + layout->timeOffset, textY, layout->timeWidth,
		score->ping == -1 ? "-" : va("%i", score->time), textColor);
	if ( layout->skillWidth )
		CG_DrawScoreboardRightText(x + layout->skillOffset, textY, layout->skillWidth,
			score->ping == -1 ? "-" : va("%i", score->skill), textColor);
}

static int CG_CompactScoreboardPageStart( int count, int capacity, int *pages )
{
	*pages = (count + capacity - 1) / capacity;
	if ( *pages < 1 ) *pages = 1;
	if ( cg.scoreboardPage >= *pages ) cg.scoreboardPage = *pages - 1;
	if ( cg.scoreboardPage < 0 ) cg.scoreboardPage = 0;
	return cg.scoreboardPage * capacity;
}

static void CG_ScoreboardPageKeyName( const char *command, char *out, int size )
{
	const int key = trap_Key_GetKey(command);
	const char *name = NULL;
	switch ( key )
	{
	case A_INSERT: name = "Insert"; break;
	case A_DELETE: name = "Delete"; break;
	case A_PAGE_UP: name = "Page Up"; break;
	case A_PAGE_DOWN: name = "Page Down"; break;
	case A_MWHEELUP: name = "Wheel Up"; break;
	case A_MWHEELDOWN: name = "Wheel Down"; break;
	case A_SPACE: name = "Space"; break;
	case A_TAB: name = "Tab"; break;
	case A_ENTER: name = "Enter"; break;
	default: break;
	}
	if ( name ) Q_strncpyz(out, name, size);
	else if ( key > A_SPACE && key < A_DELETE )
		Com_sprintf(out, size, "%c", key);
	else Q_strncpyz(out, key < 1 ? "Unbound" : "Bound key", size);
}

static void CG_DrawScoreboardFooter( int pages, int count, float fade )
{
    vec4_t color = {1, 1, 1, fade};
    char summary[256], previous[32], next[32], hint[256], fitted[256];
    const int width = SCREEN_WIDTH / 2 - SB_COMPACT_MARGIN - 8;
    Com_sprintf(summary, sizeof(summary), OBP_LocalText("OBP_RUNTIME_PAGE_D_D_D_PLAYERS_5B9898F5A2", "Page %d / %d   |   %d players"),
        cg.scoreboardPage + 1, pages, count);
    CG_CopyScoreboardTextForWidth(summary, fitted, sizeof(fitted), width, SB_COMPACT_HINT_SCALE);
    CG_Text_Paint(SB_COMPACT_MARGIN, CG_ScoreboardFooterY(), SB_COMPACT_HINT_SCALE,
        color, fitted, 0, 0, SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT);
    if (pages <= 1) return;
    CG_ScoreboardPageKeyName("scoresUp", previous, sizeof(previous));
    CG_ScoreboardPageKeyName("scoresDown", next, sizeof(next));
    Com_sprintf(hint, sizeof(hint), OBP_LocalText("OBP_RUNTIME_S_S_PAGES_116EC8F757", "%s / %s: pages"), previous, next);
    CG_CopyScoreboardTextForWidth(hint, fitted, sizeof(fitted), width, SB_COMPACT_HINT_SCALE);
    CG_Text_Paint(SCREEN_WIDTH - SB_COMPACT_MARGIN - 2 -
        CG_OBPTextPaintWidth(fitted, SB_COMPACT_HINT_SCALE, SB_COMPACT_TEXT_FONT),
        CG_ScoreboardFooterY(), SB_COMPACT_HINT_SCALE, color, fitted, 0, 0,
        SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT);
}

static void CG_DrawScoreboardTitle( const char *text, int y, float fade )
{
	char fitted[MAX_STRING_CHARS];
	vec4_t color = {1, 1, 1, fade};
	CG_CopyScoreboardTextForWidth(text, fitted, sizeof(fitted),
		SCREEN_WIDTH - SB_COMPACT_MARGIN * 2, SB_COMPACT_TITLE_SCALE);
	CG_Text_Paint((SCREEN_WIDTH - CG_OBPTextPaintWidth(fitted, SB_COMPACT_TITLE_SCALE,
		SB_COMPACT_TEXT_FONT)) / 2, y, SB_COMPACT_TITLE_SCALE, color, fitted,
		0, 0, SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT);
}

static void CG_DrawCompactScoreboard( float fade )
{
	scoreboardCompactLayout_t layout;
	int i, pageStart, pages;
	vec4_t textColor = {0.8f, 0.8f, 0.8f, fade};
	localClient = qfalse;

	if ( CG_ScoreboardUsesTeamOrder() )
	{
		score_t *left[SB_COMPACT_MAX_ROWS], *right[SB_COMPACT_MAX_ROWS];
		int leftCount, rightCount, rows, leftX, rightX;
		CG_BuildTeamCompactScoreboardLists(left, &leftCount, right, &rightCount);
		rows = leftCount > rightCount ? leftCount : rightCount;
		CG_CalculateCompactScoreboardLayout(2, rows, &layout);
		pageStart = CG_CompactScoreboardPageStart(rows, layout.rowsPerPage, &pages);
		leftX = SB_COMPACT_MARGIN;
		rightX = leftX + layout.columnWidth + SB_COMPACT_COLUMN_GAP;
		CG_DrawCompactScoreboardHeader(leftX, &layout, TEAM_BLUE, leftCount, fade);
		CG_DrawCompactScoreboardHeader(rightX, &layout, TEAM_RED, rightCount, fade);
		for ( i = pageStart; i < leftCount && i < pageStart + layout.rowsPerColumn; ++i )
			CG_DrawCompactScoreboardEntry(leftX, SB_COMPACT_TOP + (i - pageStart) * layout.lineHeight,
				&layout, left[i], fade);
		for ( i = pageStart; i < rightCount && i < pageStart + layout.rowsPerColumn; ++i )
			CG_DrawCompactScoreboardEntry(rightX, SB_COMPACT_TOP + (i - pageStart) * layout.lineHeight,
				&layout, right[i], fade);
		if ( leftCount <= pageStart )
			{ char fitted[256];
            CG_CopyScoreboardTextForWidth(OBP_LocalText("OBP_RUNTIME_NO_PLAYERS_ON_THIS_PAGE_7B2BB59B6F", "No players on this page"),
                fitted, sizeof(fitted), layout.columnWidth - 16, SB_COMPACT_HINT_SCALE);
            CG_Text_Paint(leftX + 8, SB_COMPACT_TOP + 3, SB_COMPACT_HINT_SCALE,
                textColor, fitted, 0, 0, SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT); }
		if ( rightCount <= pageStart )
			{ char fitted[256];
            CG_CopyScoreboardTextForWidth(OBP_LocalText("OBP_RUNTIME_NO_PLAYERS_ON_THIS_PAGE_7B2BB59B6F", "No players on this page"),
                fitted, sizeof(fitted), layout.columnWidth - 16, SB_COMPACT_HINT_SCALE);
            CG_Text_Paint(rightX + 8, SB_COMPACT_TOP + 3, SB_COMPACT_HINT_SCALE,
                textColor, fitted, 0, 0, SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT); }
		CG_DrawScoreboardFooter(pages, leftCount + rightCount, fade);
	}
	else
	{
		score_t *ordered[MAX_CLIENTS];
		int count = CG_BuildNonTeamCompactScoreboardOrder(ordered);
		int columns, capacity;
		CG_CalculateCompactScoreboardLayout(1, count, &layout);
		columns = count > layout.rowsPerPage ? 2 : 1;
		if ( columns == 2 ) CG_CalculateCompactScoreboardLayout(2, count, &layout);
		capacity = layout.rowsPerPage * columns;
		pageStart = CG_CompactScoreboardPageStart(count, capacity, &pages);
		for ( i = 0; i < columns; ++i )
			CG_DrawCompactScoreboardHeader(SB_COMPACT_MARGIN + i *
				(layout.columnWidth + SB_COMPACT_COLUMN_GAP), &layout, TEAM_FREE, count, fade);
		/* Consecutive ranks stay on the same page: 1..32, then 33..64, etc. */
		for ( i = pageStart; i < count && i < pageStart + capacity; ++i )
		{
			int column = (i - pageStart) / layout.rowsPerPage;
			int row = (i - pageStart) % layout.rowsPerPage;
			int x = SB_COMPACT_MARGIN + column * (layout.columnWidth + SB_COMPACT_COLUMN_GAP);
			CG_DrawCompactScoreboardEntry(x, SB_COMPACT_TOP + row * layout.lineHeight,
				&layout, ordered[i], fade);
		}
		if ( !count )
			{ char fitted[256];
            CG_CopyScoreboardTextForWidth(OBP_LocalText("OBP_RUNTIME_WAITING_FOR_SCORES_A6323623D0", "Waiting for scores"),
                fitted, sizeof(fitted), layout.columnWidth - 16, SB_COMPACT_HINT_SCALE);
            CG_Text_Paint(SB_COMPACT_MARGIN + 8, SB_COMPACT_TOP + 3, SB_COMPACT_HINT_SCALE,
                textColor, fitted, 0, 0, SB_COMPACT_TEXT_STYLE, SB_COMPACT_TEXT_FONT); }
		CG_DrawScoreboardFooter(pages, count, fade);
	}
}



/*
=================
CG_DrawScoreboard
=================
*/
static void CG_DrawClientScore( int y, score_t *score, float *color, float fade, qboolean largeFormat ) 
{
	//vec3_t	headAngles;
	clientInfo_t	*ci;
	int iconx, headx;
	float		scale;

	if ( largeFormat )
	{
		scale = 1.0f;
	}
	else
	{
		scale = 0.75f;
	}

	if ( score->client < 0 || score->client >= cgs.maxclients || score->client >= MAX_CLIENTS ) {
		Com_Printf( "Bad score->client: %i\n", score->client );
		return;
	}
	
	ci = &cgs.clientinfo[score->client];

	iconx = SB_BOTICON_X + (SB_RATING_WIDTH / 2);
	headx = SB_HEAD_X + (SB_RATING_WIDTH / 2);

	// draw the handicap or bot skill marker (unless player has flag)
	if ( ci->powerups & ( 1 << PW_NEUTRALFLAG ) )
	{
		if( largeFormat )
		{
			CG_DrawFlagModel( iconx, y - ( 32 - BIGCHAR_HEIGHT ) / 2, 32, 32, TEAM_FREE, qfalse );
		}
		else
		{
			CG_DrawFlagModel( iconx, y, 16, 16, TEAM_FREE, qfalse );
		}
	}
	else if ( ci->powerups & ( 1 << PW_REDFLAG ) )
	{
		if( largeFormat )
		{
			CG_DrawFlagModel( iconx*cgs.screenXScale, y*cgs.screenYScale, 32*cgs.screenXScale, 32*cgs.screenYScale, TEAM_RED, qfalse );
		}
		else
		{
			CG_DrawFlagModel( iconx*cgs.screenXScale, y*cgs.screenYScale, 32*cgs.screenXScale, 32*cgs.screenYScale, TEAM_RED, qfalse );
		}
	}
	else if ( ci->powerups & ( 1 << PW_BLUEFLAG ) )
	{
		if( largeFormat )
		{
			CG_DrawFlagModel( iconx*cgs.screenXScale, y*cgs.screenYScale, 32*cgs.screenXScale, 32*cgs.screenYScale, TEAM_BLUE, qfalse );
		}
		else
		{
			CG_DrawFlagModel( iconx*cgs.screenXScale, y*cgs.screenYScale, 32*cgs.screenXScale, 32*cgs.screenYScale, TEAM_BLUE, qfalse );
		}
	}
	else if (cgs.gametype == GT_POWERDUEL &&
		(ci->duelTeam == DUELTEAM_LONE || ci->duelTeam == DUELTEAM_DOUBLE))
	{
		if (ci->duelTeam == DUELTEAM_LONE)
		{
			CG_DrawPic ( iconx, y, 32, 32, trap_R_RegisterShaderNoMip ( "gfx/mp/pduel_icon_lone" ) );
		}
		else
		{
			CG_DrawPic ( iconx, y, 32, 32, trap_R_RegisterShaderNoMip ( "gfx/mp/pduel_icon_double" ) );
		}
	}
	else if (cgs.gametype == GT_SIEGE)
	{ //try to draw the shader for this class on the scoreboard
		if (ci->siegeIndex != -1)
		{
			siegeClass_t *scl = &bgSiegeClasses[ci->siegeIndex];

			if (scl->classShader)
			{
				CG_DrawPic (iconx, y, largeFormat?24:12, largeFormat?24:12, scl->classShader);
			}
		}
	}
	else
	{
		// draw the wins / losses
		/*
		if ( cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL ) 
		{
			CG_DrawSmallStringColor( iconx, y + SMALLCHAR_HEIGHT/2, va("%i/%i", ci->wins, ci->losses ), color );
		}
		*/
		//rww - in duel, we now show wins/losses in place of "frags". This is because duel now defaults to 1 kill per round.
	}

	// highlight your position
	if ( score->client == cg.snap->ps.clientNum ) 
	{
		float	hcolor[4];
		int		rank;

		localClient = qtrue;

		if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR 
			|| BG_IsTeamGametype(cgs.gametype) ) {
			rank = -1;
		} else {
			rank = cg.snap->ps.persistant[PERS_RANK] & ~RANK_TIED_FLAG;
		}
		if ( rank == 0 ) {
			hcolor[0] = 0;
			hcolor[1] = 0;
			hcolor[2] = 0.7f;
		} else if ( rank == 1 ) {
			hcolor[0] = 0.7f;
			hcolor[1] = 0;
			hcolor[2] = 0;
		} else if ( rank == 2 ) {
			hcolor[0] = 0.7f;
			hcolor[1] = 0.7f;
			hcolor[2] = 0;
		} else {
			hcolor[0] = 0.7f;
			hcolor[1] = 0.7f;
			hcolor[2] = 0.7f;
		}

		hcolor[3] = fade * 0.7;
		CG_FillRect( SB_SCORELINE_X - 5, y + 2, 640 - SB_SCORELINE_X * 2 + 10, largeFormat?SB_NORMAL_HEIGHT:SB_INTER_HEIGHT, hcolor );
	}

	CG_Text_Paint (SB_NAME_X, y, 0.9f * scale, colorWhite, ci->name,0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_MEDIUM );

	if ( score->ping != -1 )
	{
		if ( ci->team != TEAM_SPECTATOR || cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL )
		{
			if (cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL)
			{
				CG_Text_Paint (SB_SCORE_X, y, 1.0f * scale, colorWhite, va("%i/%i", ci->wins, ci->losses),0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_SMALL );
			}
			else
			{
				CG_Text_Paint (SB_SCORE_X, y, 1.0f * scale, colorWhite, va("%i", score->score),0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_SMALL );
			}
		}

		CG_Text_Paint (SB_PING_X, y, 1.0f * scale, colorWhite, va("%i", score->ping),0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_SMALL );	
		CG_Text_Paint (SB_TIME_X, y, 1.0f * scale, colorWhite, va("%i", score->time),0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_SMALL );		
		//[ExpSys]
		if(cgs.gametype != GT_SIEGE)
		{
			CG_Text_Paint (SB_SKILL_X, y, 1.0f * scale, colorWhite, va("%i", score->skill),0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_SMALL );	
		}
		//[/ExpSys]

	}
	else
	{
		CG_Text_Paint (SB_SCORE_X, y, 1.0f * scale, colorWhite, "-",0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_SMALL );
		CG_Text_Paint (SB_PING_X, y, 1.0f * scale, colorWhite, "-",0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_SMALL );	
		CG_Text_Paint (SB_TIME_X, y, 1.0f * scale, colorWhite, "-",0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_SMALL );
		//[ExpSys]
		if(cgs.gametype != GT_SIEGE)
		{
			CG_Text_Paint (SB_SKILL_X, y, 1.0f * scale, colorWhite, "-",0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_SMALL );
		}
		//[/ExpSys]
	}

	// add the "ready" marker for intermission exiting
	if ( OBP_ClientMaskContains(cg.snap->ps.readyClients, score->client) ) 
	{
		CG_Text_Paint (SB_NAME_X - 64, y + 2, 0.7f * scale, colorWhite, CG_GetStringEdString("MP_INGAME", "READY"),0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_MEDIUM );
	}
}

/*
=================
CG_TeamScoreboard
=================
*/
static int CG_TeamScoreboard( int y, team_t team, float fade, int maxClients, int lineHeight, qboolean countOnly ) 
{
	int		i;
	score_t	*score;
	float	color[4];
	int		count;
	clientInfo_t	*ci;

	color[0] = color[1] = color[2] = 1.0;
	color[3] = fade;

	count = 0;
	for ( i = 0 ; i < cg.numScores && count < maxClients ; i++ ) {
		score = &cg.scores[i];
		ci = &cgs.clientinfo[ score->client ];

		if ( team != ci->team ) {
			continue;
		}

		if ( !countOnly )
		{
			CG_DrawClientScore( y + lineHeight * count, score, color, fade, lineHeight == SB_NORMAL_HEIGHT );
		}

		count++;
	}

	return count;
}

int	CG_GetClassCount(team_t team,int siegeClass )
{
	int i = 0;
	int count = 0;
	clientInfo_t	*ci;
	siegeClass_t *scl;

	for ( i = 0 ; i < cgs.maxclients ; i++ )
	{
		ci = &cgs.clientinfo[ i ];

		if ((!ci->infoValid) || ( team != ci->team ))
		{
			continue;
		}

		scl = &bgSiegeClasses[ci->siegeIndex];

		// Correct class?
		if ( siegeClass != scl->classShader )
		{
			continue;
		}

		count++;
	}

 	return count;

}

int CG_GetTeamNonScoreCount(team_t team)
{
	int i = 0,count=0;
	clientInfo_t	*ci;

	for ( i = 0 ; i < cgs.maxclients ; i++ )
	{
		ci = &cgs.clientinfo[ i ];

		if ( (!ci->infoValid) || (team != ci->team && team != ci->siegeDesiredTeam) )
		{
			continue;
		}

		count++;
	}

 	return count;
}

int CG_GetTeamCount(team_t team, int maxClients)
{
	int i = 0;
	int count = 0;
	clientInfo_t	*ci;
	score_t	*score;

	for ( i = 0 ; i < cg.numScores && count < maxClients ; i++ )
	{
		score = &cg.scores[i];
		ci = &cgs.clientinfo[ score->client ];

		if ( team != ci->team )
		{
			continue;
		}

		count++;
	}

	return count;

}
/*
=================
CG_DrawScoreboard

Draw the normal in-game scoreboard
=================
*/
int cg_siegeWinTeam = 0;
qboolean CG_DrawOldScoreboard( void ) {
	int		x, y, w, i, n1, n2;
	float	fade;
	float	*fadeColor;
	char	*s;
	int maxClients, realMaxClients;
	int lineHeight;
	int topBorderSize, bottomBorderSize;

	// don't draw amuthing if the menu or console is up
	if ( !cg.snap || cg_paused.integer || (trap_Key_GetCatcher() & KEYCATCH_UI) ) {
		cg.deferredPlayerLoading = 0;
		return qfalse;
	}

	// Keep campaign death overlays voluntary. Cooperative completion uses
	// the normal multiplayer intermission scoreboard while the server advances.
	if (BG_IsCooperativeGametype(cgs.gametype) && !cg.showScores &&
		(cgs.gametype != GT_COOPERATIVE || cg.predictedPlayerState.pm_type != PM_INTERMISSION)) {
		cg.deferredPlayerLoading = 0;
		return qfalse;
	}

	// don't draw scoreboard during death while warmup up
	if ( cg.warmup && !cg.showScores ) {
		return qfalse;
	}

	if ( cg.showScores || cg.predictedPlayerState.pm_type == PM_DEAD ||
		 cg.predictedPlayerState.pm_type == PM_INTERMISSION ) {
		fade = 1.0;
		fadeColor = colorWhite;
	} else {
		fadeColor = CG_FadeColor( cg.scoreFadeTime, FADE_TIME );
		
		if ( !fadeColor ) {
			// next time scoreboard comes up, don't print killer
			cg.deferredPlayerLoading = 0;
			cg.killerName[0] = 0;
			return qfalse;
		}
		fade = fadeColor[3];
	}

	CG_UpdateScoreboardFontScale();
	{
		vec4_t backdrop = {0.055f, 0.055f, 0.055f, fade * 0.92f};
		CG_FillRect(8, 28, SCREEN_WIDTH - 16, 434, backdrop);
	}

	s_scoreboardHasPrimaryTitle = qfalse;
	// fragged by ... line
	// or if in intermission and duel, prints the winner of the duel round
	if ((cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL) && cgs.duelWinner != -1 &&
		cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		s = va("%s^7 %s", cgs.clientinfo[cgs.duelWinner].name, CG_GetStringEdString("MP_INGAME", "DUEL_WINS") );
		/*w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
		x = ( SCREEN_WIDTH - w ) / 2;
		y = SB_COMPACT_TITLE_Y;
		CG_DrawBigString( x, y, s, fade );
		*/
		x = ( SCREEN_WIDTH ) / 2;
		y = SB_COMPACT_TITLE_Y;
		CG_DrawScoreboardTitle(s, y, fade);
		s_scoreboardHasPrimaryTitle = qtrue;
	}
	else if ((cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL) && cgs.duelist1 != -1 && cgs.duelist2 != -1 &&
		cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		if (cgs.gametype == GT_POWERDUEL && cgs.duelist3 != -1)
		{
			s = va("%s^7 %s %s^7 %s %s", cgs.clientinfo[cgs.duelist1].name, CG_GetStringEdString("MP_INGAME", "SPECHUD_VERSUS"), cgs.clientinfo[cgs.duelist2].name, CG_GetStringEdString("MP_INGAME", "AND"), cgs.clientinfo[cgs.duelist3].name );
		}
		else
		{
			s = va("%s^7 %s %s", cgs.clientinfo[cgs.duelist1].name, CG_GetStringEdString("MP_INGAME", "SPECHUD_VERSUS"), cgs.clientinfo[cgs.duelist2].name );
		}
		/*w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
		x = ( SCREEN_WIDTH - w ) / 2;
		y = SB_COMPACT_TITLE_Y;
		CG_DrawBigString( x, y, s, fade );
		*/
		x = ( SCREEN_WIDTH ) / 2;
		y = SB_COMPACT_TITLE_Y;
		CG_DrawScoreboardTitle(s, y, fade);
		s_scoreboardHasPrimaryTitle = qtrue;
	}
	else if ( cg.killerName[0] ) {
		s = va("%s %s", CG_GetStringEdString("MP_INGAME", "KILLEDBY"), cg.killerName );
		/*w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
		x = ( SCREEN_WIDTH - w ) / 2;
		y = SB_COMPACT_TITLE_Y;
		CG_DrawBigString( x, y, s, fade );
		*/
		x = ( SCREEN_WIDTH ) / 2;
		y = SB_COMPACT_TITLE_Y;
		CG_DrawScoreboardTitle(s, y, fade);
		s_scoreboardHasPrimaryTitle = qtrue;
	}

	// current rank
	if (cgs.gametype == GT_SINGLEPLAYER)
	{
		s = va("%s: %i", CG_GetStringEdString("MP_INGAME", "SCORE"),
			cg.snap->ps.persistant[PERS_SCORE]);
		CG_DrawScoreboardTitle(s, CG_ScoreboardSecondTitleY(), fade);
	}
	else if (cgs.gametype == GT_POWERDUEL)
	{ //do nothing?
	}
	else if ( !CG_ScoreboardUsesTeamOrder() ) {
		if (cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR ) 
		{
			char sPlace[256];
			char sOf[256];
			char sWith[256];

			trap_SP_GetStringTextString("MP_INGAME_PLACE",	sPlace,	sizeof(sPlace));
			trap_SP_GetStringTextString("MP_INGAME_OF",		sOf,	sizeof(sOf));
			trap_SP_GetStringTextString("MP_INGAME_WITH",	sWith,	sizeof(sWith));

			s = va("%s %s (%s %i) %s %i",
				CG_PlaceString( cg.snap->ps.persistant[PERS_RANK] + 1 ),
				sPlace,
				sOf,
				cg.numScores,
				sWith,
				cg.snap->ps.persistant[PERS_SCORE] );
			w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
			x = ( SCREEN_WIDTH ) / 2;
			y = CG_ScoreboardSecondTitleY();
			//CG_DrawBigString( x, y, s, fade );
			CG_DrawScoreboardTitle(s, y, fade);
		}
	}
	else if (cgs.gametype != GT_SIEGE)
	{
		if ( cg.teamScores[0] == cg.teamScores[1] ) {
			s = va("%s %i", CG_GetStringEdString("MP_INGAME", "TIEDAT"), cg.teamScores[0] );
		} else if ( cg.teamScores[0] >= cg.teamScores[1] ) {
			s = va("%s, %i / %i", CG_GetStringEdString("MP_INGAME", "RED_LEADS"), cg.teamScores[0], cg.teamScores[1] );
		} else {
			s = va("%s, %i / %i", CG_GetStringEdString("MP_INGAME", "BLUE_LEADS"), cg.teamScores[1], cg.teamScores[0] );
		}

		x = ( SCREEN_WIDTH ) / 2;
		y = CG_ScoreboardSecondTitleY();
		
		CG_DrawScoreboardTitle(s, y, fade);
	}
	else if (cgs.gametype == GT_SIEGE && (cg_siegeWinTeam == 1 || cg_siegeWinTeam == 2))
	{
		if (cg_siegeWinTeam == 1)
		{
			s = va("%s", CG_GetStringEdString("MP_INGAME", "SIEGETEAM1WIN") );
		}
		else
		{
			s = va("%s", CG_GetStringEdString("MP_INGAME", "SIEGETEAM2WIN") );
		}

		x = ( SCREEN_WIDTH ) / 2;
		y = CG_ScoreboardSecondTitleY();
		
		CG_DrawScoreboardTitle(s, y, fade);
	}

	/*
	 * Use the same font, scale and text style for every population.  Team
	 * gametypes always receive one column per team; non-team modes add a second
	 * column when one page column is full. Additional players use pages.
	 */
	CG_DrawCompactScoreboard( fade );

	if ( ++cg.deferredPlayerLoading > 10 )
	{
		CG_LoadDeferredPlayers();
	}

	return qtrue;

	// scoreboard
	y = SB_HEADER;

	CG_DrawPic ( SB_SCORELINE_X - 40, y - 5, SB_SCORELINE_WIDTH + 80, 40, trap_R_RegisterShaderNoMip ( "gfx/menus/menu_buttonback.tga" ) );

	CG_Text_Paint ( SB_NAME_X, y, 1.0f, colorWhite, CG_GetStringEdString("MP_INGAME", "NAME"),0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_MEDIUM );
	if (cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL)
	{
		char sWL[100];
		trap_SP_GetStringTextString("MP_INGAME_W_L", sWL,	sizeof(sWL));

		CG_Text_Paint ( SB_SCORE_X, y, 1.0f, colorWhite, sWL, 0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_MEDIUM );
	}
	else
	{
		CG_Text_Paint ( SB_SCORE_X, y, 1.0f, colorWhite, CG_GetStringEdString("MP_INGAME", "SCORE"), 0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_MEDIUM );
	}
	CG_Text_Paint ( SB_PING_X, y, 1.0f, colorWhite, CG_GetStringEdString("MP_INGAME", "PING"), 0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_MEDIUM );
	CG_Text_Paint ( SB_TIME_X, y, 1.0f, colorWhite, CG_GetStringEdString("MP_INGAME", "TIME"), 0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_MEDIUM );
	//[ExpSys]
	if(cgs.gametype != GT_SIEGE)
	{
		CG_Text_Paint ( SB_SKILL_X, y, 1.0f, colorWhite, CG_GetStringEdString("OBP_MENUS", "SKILL"), 0, 0, ITEM_TEXTSTYLE_OUTLINED, FONT_MEDIUM );
	}
	//[/ExpSys]

	y = SB_TOP;

	// If there are more than SB_MAXCLIENTS_NORMAL, use the interleaved scores
	if ( cg.numScores > SB_MAXCLIENTS_NORMAL ) {
		maxClients = SB_MAXCLIENTS_INTER;
		lineHeight = SB_INTER_HEIGHT;
		topBorderSize = 8;
		bottomBorderSize = 16;
	} else {
		maxClients = SB_MAXCLIENTS_NORMAL;
		lineHeight = SB_NORMAL_HEIGHT;
		topBorderSize = 8;
		bottomBorderSize = 8;
	}
	realMaxClients = maxClients;

	localClient = qfalse;


	//I guess this should end up being able to display 19 clients at once.
	//In a team game, if there are 9 or more clients on the team not in the lead,
	//we only want to show 10 of the clients on the team in the lead, so that we
	//have room to display the clients in the lead on the losing team.

	//I guess this can be accomplished simply by printing the first teams score with a maxClients
	//value passed in related to how many players are on both teams.
	//[CoOp]
	//treat CoOp as a team game for the scoreboard
	if ( BG_IsTeamGametype(cgs.gametype) ) {
	//if ( BG_IsTeamGametype(cgs.gametype) ) {
	//[/CoOp]
		//
		// teamplay scoreboard
		//
		y += lineHeight/2;

		if ( cg.teamScores[0] >= cg.teamScores[1] ) {
			int team1MaxCl = CG_GetTeamCount(TEAM_RED, maxClients);
			int team2MaxCl = CG_GetTeamCount(TEAM_BLUE, maxClients);

			if (team1MaxCl > 10 && (team1MaxCl+team2MaxCl) > maxClients)
			{
				team1MaxCl -= team2MaxCl;
				//subtract as many as you have to down to 10, once we get there
				//we just set it to 10

				if (team1MaxCl < 10)
				{
					team1MaxCl = 10;
				}
			}

			team2MaxCl = (maxClients-team1MaxCl); //team2 can display however many is left over after team1's display

			n1 = CG_TeamScoreboard( y, TEAM_RED, fade, team1MaxCl, lineHeight, qtrue );
			CG_DrawTeamBackground( SB_SCORELINE_X - 5, y - topBorderSize, 640 - SB_SCORELINE_X * 2 + 10, n1 * lineHeight + bottomBorderSize, 0.33f, TEAM_RED );
			CG_TeamScoreboard( y, TEAM_RED, fade, team1MaxCl, lineHeight, qfalse );
			y += (n1 * lineHeight) + BIGCHAR_HEIGHT;

			//maxClients -= n1;

			n2 = CG_TeamScoreboard( y, TEAM_BLUE, fade, team2MaxCl, lineHeight, qtrue );
			CG_DrawTeamBackground( SB_SCORELINE_X - 5, y - topBorderSize, 640 - SB_SCORELINE_X * 2 + 10, n2 * lineHeight + bottomBorderSize, 0.33f, TEAM_BLUE );
			CG_TeamScoreboard( y, TEAM_BLUE, fade, team2MaxCl, lineHeight, qfalse );
			y += (n2 * lineHeight) + BIGCHAR_HEIGHT;

			//maxClients -= n2;

			maxClients -= (team1MaxCl+team2MaxCl);
		} else {
			int team1MaxCl = CG_GetTeamCount(TEAM_BLUE, maxClients);
			int team2MaxCl = CG_GetTeamCount(TEAM_RED, maxClients);

			if (team1MaxCl > 10 && (team1MaxCl+team2MaxCl) > maxClients)
			{
				team1MaxCl -= team2MaxCl;
				//subtract as many as you have to down to 10, once we get there
				//we just set it to 10

				if (team1MaxCl < 10)
				{
					team1MaxCl = 10;
				}
			}

			team2MaxCl = (maxClients-team1MaxCl); //team2 can display however many is left over after team1's display

			n1 = CG_TeamScoreboard( y, TEAM_BLUE, fade, team1MaxCl, lineHeight, qtrue );
			CG_DrawTeamBackground( SB_SCORELINE_X - 5, y - topBorderSize, 640 - SB_SCORELINE_X * 2 + 10, n1 * lineHeight + bottomBorderSize, 0.33f, TEAM_BLUE );
			CG_TeamScoreboard( y, TEAM_BLUE, fade, team1MaxCl, lineHeight, qfalse );
			y += (n1 * lineHeight) + BIGCHAR_HEIGHT;

			//maxClients -= n1;

			n2 = CG_TeamScoreboard( y, TEAM_RED, fade, team2MaxCl, lineHeight, qtrue );
			CG_DrawTeamBackground( SB_SCORELINE_X - 5, y - topBorderSize, 640 - SB_SCORELINE_X * 2 + 10, n2 * lineHeight + bottomBorderSize, 0.33f, TEAM_RED );
			CG_TeamScoreboard( y, TEAM_RED, fade, team2MaxCl, lineHeight, qfalse );
			y += (n2 * lineHeight) + BIGCHAR_HEIGHT;

			//maxClients -= n2;

			maxClients -= (team1MaxCl+team2MaxCl);
		}
		//Raz: Fix spectators not being shown on team scoreboard by preserving maxClients
		maxClients = realMaxClients;
		n1 = CG_TeamScoreboard( y, TEAM_SPECTATOR, fade, maxClients, lineHeight, qfalse );
		y += (n1 * lineHeight) + BIGCHAR_HEIGHT;

	} else {
		//
		// free for all scoreboard
		//
		n1 = CG_TeamScoreboard( y, TEAM_FREE, fade, maxClients, lineHeight, qfalse );
		y += (n1 * lineHeight) + BIGCHAR_HEIGHT;
		n2 = CG_TeamScoreboard( y, TEAM_SPECTATOR, fade, maxClients - n1, lineHeight, qfalse );
		y += (n2 * lineHeight) + BIGCHAR_HEIGHT;
	}

	if (!localClient) {
		// draw local client at the bottom
		for ( i = 0 ; i < cg.numScores ; i++ ) {
			if ( cg.scores[i].client == cg.snap->ps.clientNum ) {
				CG_DrawClientScore( y, &cg.scores[i], fadeColor, fade, lineHeight == SB_NORMAL_HEIGHT );
				break;
			}
		}
	}

	// load any models that have been deferred
	if ( ++cg.deferredPlayerLoading > 10 ) {
		CG_LoadDeferredPlayers();
	}

	return qtrue;
}

//================================================================================

