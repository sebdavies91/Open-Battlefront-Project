/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
Copyright (C) 2013 - 2015, OpenJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// cl_scrn.c -- master for refresh, status bar, console, chat, notify, etc

#include "client.h"
#include "cl_uiapi.h"
#include "FxScheduler.h"
#include "qcommon/qfiles.h"
#include "../../qcommon/obp_hud_layout.h"
#include <cmath>

extern console_t con;
qboolean	scr_initialized;		// ready to draw

cvar_t		*cl_timegraph;
cvar_t		*cl_debuggraph;
cvar_t		*cl_graphheight;
cvar_t		*cl_graphscale;
cvar_t		*cl_graphshift;
cvar_t		*cl_obpRenderStats;

extern int activeFx;
extern int drawnFx;

/*
================
SCR_DrawNamedPic

Coordinates are 640*480 virtual values
=================
*/
void SCR_DrawNamedPic( float x, float y, float width, float height, const char *picname ) {
	qhandle_t	hShader;

	assert( width != 0 );

	hShader = re->RegisterShader( picname );
	re->DrawStretchPic( x, y, width, height, 0, 0, 1, 1, hShader );
}


/*
================
SCR_FillRect

Coordinates are 640*480 virtual values
=================
*/
void SCR_FillRect( float x, float y, float width, float height, const float *color ) {
	re->SetColor( color );

	re->DrawStretchPic( x, y, width, height, 0, 0, 0, 0, cls.whiteShader );

	re->SetColor( NULL );
}


/*
================
SCR_DrawPic

Coordinates are 640*480 virtual values
=================
*/
void SCR_DrawPic( float x, float y, float width, float height, qhandle_t hShader ) {
	re->DrawStretchPic( x, y, width, height, 0, 0, 1, 1, hShader );
}



/*
** SCR_DrawChar
** chars are drawn at 640*480 virtual screen size
*/
static void SCR_DrawChar( int x, int y, float size, int ch ) {
	int row, col;
	float frow, fcol;
	float	ax, ay, aw, ah;

	ch &= 255;

	if ( ch == ' ' ) {
		return;
	}

	if ( y < -size ) {
		return;
	}

	ax = x;
	ay = y;
	aw = size;
	ah = size;

	row = ch>>4;
	col = ch&15;

	float size2;

	frow = row*0.0625;
	fcol = col*0.0625;
	size = 0.03125;
	size2 = 0.0625;

	re->DrawStretchPic( ax, ay, aw, ah,
					   fcol, frow,
					   fcol + size, frow + size2,
					   cls.charSetShader );
}

/*
** SCR_DrawSmallChar
** small chars are drawn at native screen resolution
*/
void SCR_DrawSmallChar( int x, int y, int ch ) {
	int row, col;
	float frow, fcol;
	float size;

	ch &= 255;

	if ( ch == ' ' ) {
		return;
	}

	if ( y < -con.charHeight ) {
		return;
	}

	row = ch>>4;
	col = ch&15;

	float size2;

	frow = row*0.0625;
	fcol = col*0.0625;

	size = 0.03125;
//	size = 0.0625;

	size2 = 0.0625;

	re->DrawStretchPic( x * con.xadjust, y * con.yadjust,
					   con.charWidth * con.xadjust, con.charHeight * con.yadjust,
					   fcol, frow,
					   fcol + size, frow + size2,
					   cls.charSetShader );
}


/*
==================
SCR_DrawBigString[Color]

Draws a multi-colored string with a drop shadow, optionally forcing
to a fixed color.

Coordinates are at 640 by 480 virtual resolution
==================
*/
void SCR_DrawStringExt( int x, int y, float size, const char *string, float *setColor, qboolean forceColor, qboolean noColorEscape ) {
	vec4_t		color;
	const char	*s;
	int			xx;

	// draw the drop shadow
	color[0] = color[1] = color[2] = 0;
	color[3] = setColor[3];
	re->SetColor( color );
	s = string;
	xx = x;
	while ( *s ) {
		if ( !noColorEscape && Q_IsColorString( s ) ) {
			s += 2;
			continue;
		}
		SCR_DrawChar( xx+2, y+2, size, *s );
		xx += size;
		s++;
	}


	// draw the colored text
	s = string;
	xx = x;
	re->SetColor( setColor );
	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			if ( !forceColor ) {
				Com_Memcpy( color, g_color_table[ColorIndex(*(s+1))], sizeof( color ) );
				color[3] = setColor[3];
				re->SetColor( color );
			}
			if ( !noColorEscape ) {
				s += 2;
				continue;
			}
		}
		SCR_DrawChar( xx, y, size, *s );
		xx += size;
		s++;
	}
	re->SetColor( NULL );
}


void SCR_DrawBigString( int x, int y, const char *s, float alpha, qboolean noColorEscape ) {
	float	color[4];

	color[0] = color[1] = color[2] = 1.0;
	color[3] = alpha;
	SCR_DrawStringExt( x, y, BIGCHAR_WIDTH, s, color, qfalse, noColorEscape );
}

void SCR_DrawBigStringColor( int x, int y, const char *s, vec4_t color, qboolean noColorEscape ) {
	SCR_DrawStringExt( x, y, BIGCHAR_WIDTH, s, color, qtrue, noColorEscape );
}


/*
==================
SCR_DrawSmallString[Color]

Draws a multi-colored string with a drop shadow, optionally forcing
to a fixed color.

Coordinates are at 640 by 480 virtual resolution
==================
*/
void SCR_DrawSmallStringExt( int x, int y, const char *string, float *setColor, qboolean forceColor, qboolean noColorEscape ) {
	vec4_t		color;
	const char	*s;
	int			xx;

	// draw the colored text
	s = string;
	xx = x;
	re->SetColor( setColor );
	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			if ( !forceColor ) {
				Com_Memcpy( color, g_color_table[ColorIndex(*(s+1))], sizeof( color ) );
				color[3] = setColor[3];
				re->SetColor( color );
			}
			if ( !noColorEscape ) {
				s += 2;
				continue;
			}
		}
		SCR_DrawSmallChar( xx, y, *s );
		xx += con.charWidth;
		s++;
	}
	re->SetColor( NULL );
}



/*
** SCR_Strlen -- skips color escape codes
*/
static int SCR_Strlen( const char *str ) {
	const char *s = str;
	int count = 0;

	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			s += 2;
		} else {
			count++;
			s++;
		}
	}

	return count;
}

/*
** SCR_GetBigStringWidth
*/
int	SCR_GetBigStringWidth( const char *str ) {
	return SCR_Strlen( str ) * BIGCHAR_WIDTH;
}


//===============================================================================

/*
=================
SCR_DrawDemoRecording
=================
*/
/* These overlays share virtual 640x480 slots with cgame. Native console
 * font coordinates must not make them drift into other HUD elements at a
 * different resolution or con_scale. The renderer already projects 2D quads
 * in virtual coordinates. */
static qboolean SCR_OBPHudOverlayVisible(void)
{
    return cls.state == CA_ACTIVE &&
        !(Key_GetCatcher() & (KEYCATCH_UI | KEYCATCH_CGAME | KEYCATCH_CONSOLE)) &&
        cl.snap.ps.pm_type != PM_INTERMISSION &&
        Cvar_VariableIntegerValue("cg_draw2D") &&
        !Cvar_VariableIntegerValue("obp_hudHidden") ? qtrue : qfalse;
}

/* Read one complete language glyph. Edit fields deliberately show color
 * escapes literally, so ^1 remains editable instead of disappearing. Drawing
 * one glyph at a time also prevents a color escape crossing a clipped edge. */
static int SCR_OBPHudTextToken(const char *text, char glyph[8])
{
    char lookahead[8] = {0};
    int available = 0, advance = 0;
    while (available < 7 && text[available]) {
        lookahead[available] = text[available];
        ++available;
    }
    if (!available) { glyph[0] = 0; return 0; }
    re->AnyLanguage_ReadCharFromString(lookahead, &advance, NULL);
    if (advance <= 0 || advance > available) {
        glyph[0] = '?'; glyph[1] = 0;
        return available;
    }
    memcpy(glyph, lookahead, advance);
    glyph[advance] = 0;
    if (advance == 1 && (unsigned char)glyph[0] < 32) glyph[0] = ' ';
    return advance;
}

static float SCR_OBPHudTextScale(void)
{
    return OBP_HUD_CAPTION_SCALE;
}

static float SCR_OBPHudGlyphWidth(const char *glyph, float scale)
{
    const int width = re->Font_StrLenPixels(glyph, cls.menuFont, scale);
    return width > 0 ? (float)width : 6.0f;
}

static float SCR_OBPHudTextWidth(const char *text, float scale)
{
    float width = 0.0f;
    while (*text) {
        char glyph[8];
        int advance = SCR_OBPHudTextToken(text, glyph);
        if (!advance) break;
        width += SCR_OBPHudGlyphWidth(glyph, scale);
        text += advance;
    }
    return width;
}

static float SCR_OBPHudDrawText(float x, float y, float width, const char *text,
    float scale, qboolean ellipsis, const float *color = NULL)
{
    float used = 0.0f;
    /* The caller owns the entire visible extent, including the shadow. */
    width = Q_max(width - OBP_HUD_TEXT_SHADOW, 0.0f);
    const float dots = SCR_OBPHudTextWidth("...", scale);
    const qboolean truncated = ellipsis && SCR_OBPHudTextWidth(text, scale) > width ? qtrue : qfalse;
    const float available = truncated ? Q_max(width - dots, 0.0f) : width;
    while (*text) {
        char glyph[8];
        int advance = SCR_OBPHudTextToken(text, glyph);
        if (!advance) break;
        const float glyphWidth = SCR_OBPHudGlyphWidth(glyph, scale);
        if (used + glyphWidth > available) break;
        re->Font_DrawString((int)(x + used), (int)y, glyph, color ? color : g_color_table[7],
            cls.menuFont | STYLE_TOP_ALIGN | STYLE_DROPSHADOW, (int)glyphWidth, scale);
        used += glyphWidth;
        text += advance;
    }
    if (truncated && used + dots <= width)
        used += SCR_OBPHudDrawText(x + used, y, width - used + OBP_HUD_TEXT_SHADOW,
            "...", scale, qfalse, color);
    return used;
}

/* Rendering never mutates the edit buffer/cursor. The viewport follows the
 * current byte cursor at whole language-glyph boundaries, including after
 * Home/End, paste, and movement through literal color escapes. */
void SCR_DrawOBPHudChat(const char *label, const field_t *edit)
{
    const float scale = SCR_OBPHudTextScale();
    const qboolean footer = Cvar_VariableIntegerValue("obp_hudHidden") == 2 ? qtrue : qfalse;
    /* Scoreboard input is a separate full-width footer, not an extension of
     * the narrower recording/input strip next to the radar. */
    const float left = footer ? OBP_HUD_LEFT_MARGIN : OBP_HUD_ACTIVITY_LEFT;
    const float right = footer ? SCREEN_WIDTH - OBP_HUD_RIGHT_MARGIN : OBP_HUD_ACTIVITY_RIGHT;
    const float y = footer ? SCREEN_HEIGHT - OBP_HUD_BOTTOM_MARGIN - OBP_HUD_CAPTION_HEIGHT
        : OBP_HUD_ACTIVITY_TOP;
    const float cursorRoom = Q_max(SCR_OBPHudGlyphWidth("M", scale) + 1.0f, 2.0f);
    const float labelLimit = Q_max(Q_min(96.0f,
        right - left - OBP_HUD_MARGIN - OBP_HUD_TEXT_SHADOW - cursorRoom), 0.0f);
    const float labelWidth = SCR_OBPHudDrawText(left, y, labelLimit, label, scale, qtrue);
    const float x = left + labelWidth + OBP_HUD_TEXT_SHADOW + OBP_HUD_MARGIN;
    const float width = Q_max(right - x - 1.0f, 0.0f);
    const int length = (int)strlen(edit->buffer);
    const int cursor = Q_min(Q_max(edit->cursor, 0), length);
    int cursorBoundary = 0, start = 0;
    float cursorWidth = 0.0f;
    while (cursorBoundary < cursor) {
        char glyph[8];
        int advance = SCR_OBPHudTextToken(edit->buffer + cursorBoundary, glyph);
        if (!advance || cursorBoundary + advance > cursor) break;
        cursorBoundary += advance;
        cursorWidth += SCR_OBPHudGlyphWidth(glyph, scale);
    }
    while (start < cursorBoundary && cursorWidth > width) {
        char glyph[8];
        int advance = SCR_OBPHudTextToken(edit->buffer + start, glyph);
        if (!advance) break;
        start += advance;
        cursorWidth -= SCR_OBPHudGlyphWidth(glyph, scale);
    }
    SCR_OBPHudDrawText(x, y, width, edit->buffer + start, scale, qfalse);
    if (!((cls.realtime >> 8) & 1)) {
        const float height = re->Font_HeightPixels(cls.menuFont, scale);
        const float underline = Q_min(2.0f, height);
        const qboolean overstrike = Key_GetOverstrikeMode();
        const float cursorX = Q_min(x + cursorWidth, right - 1.0f);
        const float cursorW = overstrike ? Q_min(6.0f, right - cursorX) : 1.0f;
        re->SetColor(g_color_table[7]);
        re->DrawStretchPic(cursorX, overstrike ? y + height - underline : y,
            cursorW, overstrike ? underline : height, 0, 0, 0, 0, cls.whiteShader);
        re->SetColor(NULL);
    }
}

void SCR_DrawDemoRecording( void ) {
    if (!clc.demorecording || clc.spDemoRecording || !cl_drawRecording->integer ||
        !SCR_OBPHudOverlayVisible() || (Key_GetCatcher() & KEYCATCH_MESSAGE)) return;

    char sizeText[48];
    const int pos = FS_FTell(clc.demofile);
    const float scale = SCR_OBPHudTextScale();
    const float y = OBP_HUD_ACTIVITY_TOP;
    const float right = OBP_HUD_ACTIVITY_RIGHT;
    const float prefix = SCR_OBPHudDrawText(OBP_HUD_ACTIVITY_LEFT, y,
        right - OBP_HUD_ACTIVITY_LEFT, "REC ", scale, qfalse);
    Com_sprintf(sizeText, sizeof(sizeText), " [%ik]", pos / 1024);
    const float sizeWidth = SCR_OBPHudTextWidth(sizeText, scale) + OBP_HUD_TEXT_SHADOW;
    const float nameX = OBP_HUD_ACTIVITY_LEFT + prefix;
    SCR_OBPHudDrawText(nameX, y, Q_max(right - sizeWidth - nameX, 0.0f),
        clc.demoName, scale, qtrue);
    SCR_OBPHudDrawText(right - sizeWidth, y, sizeWidth, sizeText, scale, qfalse);
}


/*
===============================================================================

DEBUG GRAPH

===============================================================================
*/

typedef struct graphsamp_s {
	float	value;
	int		color;
} graphsamp_t;

static	int			current;
static	graphsamp_t	values[1024];

/*
==============
SCR_DebugGraph
==============
*/
void SCR_DebugGraph (float value, int color)
{
	values[current&1023].value = value;
	values[current&1023].color = color;
	current++;
}

/*
==============
SCR_DrawDebugGraph
==============
*/
void SCR_DrawDebugGraph (void)
{
    /* The nine telemetry rows own the same diagnostic slot. Give them
     * priority rather than painting samples through the last three rows. */
    if (!SCR_OBPHudOverlayVisible() || cl_graphheight->integer <= 0 ||
        (cl_obpRenderStats && cl_obpRenderStats->integer)) return;
    const int width = (int)OBP_HUD_GRAPH_W;
    const int height = Q_min(cl_graphheight->integer, (int)OBP_HUD_GRAPH_H);
    const float x = OBP_HUD_GRAPH_X;
    const float bottom = OBP_HUD_GRAPH_Y + OBP_HUD_GRAPH_H;
    re->SetColor(NULL);
    for (int a = 0; a < width; ++a) {
        const int i = (current - 1 - a + 1024) & 1023;
        const double value = (double)values[i].value * cl_graphscale->integer + cl_graphshift->integer;
        if (!std::isfinite(value)) continue;
        double wrapped = fmod(value, height);
        if (wrapped < 0.0) wrapped += height;
        const int h = (int)wrapped;
        if (h > 0)
            re->DrawStretchPic(x + width - 1 - a, bottom - h, 1, h, 0, 0, 0, 0, cls.whiteShader);
    }
}

//=============================================================================

/*
==================
SCR_DrawOBPRenderStats

R78 diagnostic overlay (extends the R76 telemetry with 256-dlight pressure). Renderer values describe the immediately preceding
completed frame; snapshot/FX values are current client values. This is a
read-only diagnostic path and deliberately does not require developer 1.
==================
*/
/* Counts stay readable at the same font size as the rest of the HUD. Keep
 * small counts exact and use at most four characters for large nonnegative
 * counts; invalid values are explicit instead of overflowing their column. */
static void SCR_OBPHudCount(char *text, int size, double value)
{
    if (!std::isfinite(value) || value < 0.0) {
        Q_strncpyz(text, "?", size);
        return;
    }
    if (value < 999.5) {
        Com_sprintf(text, size, "%.0f", value);
        return;
    }
    const char suffixes[] = " kMGTPE";
    unsigned int suffix = 0;
    while (value >= 999.5 && suffix + 1 < sizeof(suffixes) - 1) {
        value /= 1000.0;
        ++suffix;
    }
    if (value >= 999.5) {
        Q_strncpyz(text, ">99E", size);
    } else if (value < 9.95) {
        Com_sprintf(text, size, "%.1f%c", value, suffixes[suffix]);
    } else {
        Com_sprintf(text, size, "%.0f%c", value, suffixes[suffix]);
    }
}

static void SCR_OBPHudStatsLine(int row, const char *text, const float *color)
{
    const float width = OBP_HUD_DIAG_RIGHT - OBP_HUD_DIAG_LEFT;
    const float y = OBP_HUD_DIAG_TOP + row * OBP_HUD_LINE_PITCH;
    if (row < 0 || y + OBP_HUD_TEXT_HEIGHT > OBP_HUD_DIAG_BOTTOM) return;
    SCR_OBPHudDrawText(OBP_HUD_DIAG_LEFT, y, width, text,
        OBP_HUD_DATA_SCALE, qfalse, color);
    re->SetColor(NULL);
}

static void SCR_DrawOBPRenderStats( void ) {
    if (!cl_obpRenderStats || !cl_obpRenderStats->integer || !SCR_OBPHudOverlayVisible()) return;
    vec4_t white = {1.0f, 1.0f, 1.0f, 1.0f};
    const double snapshotAvg = cl_obpSnapshotStats.snapshotsReceived
        ? (double)cl_obpSnapshotStats.entitiesReceived / cl_obpSnapshotStats.snapshotsReceived : 0.0;
    /* D = dropped (drawn on the FX row), P = peak, A = average, Q = queued.
     * FX gets two rows so its five counters never need a smaller font. */
    const struct { const char *format; double values[4]; } rows[] = {
        {"Ref%s/%s D%s", {(double)Cvar_VariableIntegerValue("obp_rs_refentities"),
            MAX_REFENTITIES, (double)Cvar_VariableIntegerValue("obp_rs_refdrops"), 0}},
        {"Srf%s/%s D%s", {(double)Cvar_VariableIntegerValue("obp_rs_drawsurfs"),
            OBP_RENDER_MAX_DRAWSURFS, (double)Cvar_VariableIntegerValue("obp_rs_drawdrops"), 0}},
        {"Pol%s/%s D%s", {(double)Cvar_VariableIntegerValue("obp_rs_polys"),
            OBP_RENDER_MAX_POLYS, (double)Cvar_VariableIntegerValue("obp_rs_polydrops"), 0}},
        {"Vtx%s/%s", {(double)Cvar_VariableIntegerValue("obp_rs_polyverts"), OBP_RENDER_MAX_POLYVERTS, 0, 0}},
        {"DL%s/%s P%s D%s", {(double)Cvar_VariableIntegerValue("obp_rs_dlights"), MAX_DLIGHTS,
            (double)Cvar_VariableIntegerValue("obp_rs_dlighthigh"), (double)Cvar_VariableIntegerValue("obp_rs_dlightdrops")}},
        {"LE%s/%s P%s", {(double)Cvar_VariableIntegerValue("obp_rs_localentities"),
            OBP_CG_MAX_LOCAL_ENTITIES, (double)Cvar_VariableIntegerValue("obp_rs_localpeak"), 0}},
        {"SN%s/%s A%s P%s", {(double)cl.snap.numEntities, MAX_SNAPSHOT_ENTITIES,
            snapshotAvg, (double)cl_obpSnapshotStats.peakEntities}},
        {"FX%s/%s D%s", {(double)activeFx, OBP_FX_MAX_ACTIVE_EFFECTS, (double)drawnFx, 0}},
        {"FX Q%s P%s", {(double)theFxScheduler.NumScheduledFx(), (double)theFxScheduler.GetHighWatermark(), 0, 0}}
    };
    for (unsigned int row = 0; row < sizeof(rows) / sizeof(rows[0]); ++row) {
        char counts[4][8], line[96];
        for (unsigned int value = 0; value < 4; ++value)
            SCR_OBPHudCount(counts[value], sizeof(counts[value]), rows[row].values[value]);
        Com_sprintf(line, sizeof(line), rows[row].format, counts[0], counts[1], counts[2], counts[3]);
        SCR_OBPHudStatsLine(row, line, white);
    }
}

/*
==================
SCR_Init
==================
*/
void SCR_Init( void ) {
	cl_timegraph = Cvar_Get ("timegraph", "0", CVAR_CHEAT);
	cl_debuggraph = Cvar_Get ("debuggraph", "0", CVAR_CHEAT);
	cl_graphheight = Cvar_Get ("graphheight", "32", CVAR_CHEAT);
	cl_graphscale = Cvar_Get ("graphscale", "1", CVAR_CHEAT);
	cl_graphshift = Cvar_Get ("graphshift", "0", CVAR_CHEAT);
	cl_obpRenderStats = Cvar_Get ("obp_renderstats", "0", CVAR_TEMP);
	/* Internal visibility handshake: 0 normal, 1 hidden, 2 scoreboard.
	 * Not a saved user setting. */
	Cvar_Get("obp_hudHidden", "0", CVAR_ROM | CVAR_TEMP);

	scr_initialized = qtrue;
}


//=======================================================

/*
==================
SCR_DrawScreenField

This will be called twice if rendering in stereo mode
==================
*/
void SCR_DrawScreenField( stereoFrame_t stereoFrame ) {
	re->BeginFrame( stereoFrame );

	qboolean uiFullscreen = (qboolean)(cls.uiStarted && UIVM_IsFullscreen());

	if ( !cls.uiStarted ) {
		Com_DPrintf("draw screen without UI loaded\n");
		return;
	}

	// if the menu is going to cover the entire screen, we
	// don't need to render anything under it
	//actually, yes you do, unless you want clients to cycle out their reliable
	//commands from sitting in the menu. -rww
	if ( (cls.uiStarted && !uiFullscreen) || (!(cls.framecount&7) && cls.state == CA_ACTIVE) ) {
		switch( cls.state ) {
		default:
			Com_Error( ERR_FATAL, "SCR_DrawScreenField: bad cls.state" );
			break;
		case CA_CINEMATIC:
			SCR_DrawCinematic();
			break;
		case CA_DISCONNECTED:
			// force menu up
			S_StopAllSounds();
			UIVM_SetActiveMenu( UIMENU_MAIN );
			break;
		case CA_CONNECTING:
		case CA_CHALLENGING:
		case CA_CONNECTED:
			// connecting clients will only show the connection dialog
			// refresh to update the time
			UIVM_Refresh( cls.realtime );
			UIVM_DrawConnectScreen( qfalse );
			break;
		case CA_LOADING:
		case CA_PRIMED:
			// draw the game information screen and loading progress
			CL_CGameRendering( stereoFrame );

			// also draw the connection information, so it doesn't
			// flash away too briefly on local or lan games
			// refresh to update the time
			UIVM_Refresh( cls.realtime );
			UIVM_DrawConnectScreen( qtrue );
			break;
		case CA_ACTIVE:
			CL_CGameRendering( stereoFrame );
			SCR_DrawDemoRecording();
			break;
		}
	}

	// the menu draws next
	if ( Key_GetCatcher( ) & KEYCATCH_UI && cls.uiStarted ) {
		UIVM_Refresh( cls.realtime );
	}

	// Engine internal menu
	CL_DrawEngineMenus();

	// R76: dedicated capacity telemetry overlay. Unlike fx_debug it does not
	// depend on developer 1 and does not spam the console history.
	SCR_DrawOBPRenderStats();

	// console draws next
	Con_DrawConsole ();

	// debug graph can be drawn on top of anything
	if ( cl_debuggraph->integer || cl_timegraph->integer || cl_debugMove->integer ) {
		SCR_DrawDebugGraph ();
	}
}

/*
==================
SCR_UpdateScreen

This is called every frame, and can also be called explicitly to flush
text to the screen.
==================
*/
void SCR_UpdateScreen( void ) {
	static int	recursive;

	if ( !scr_initialized ) {
		return;				// not initialized yet
	}

	if ( ++recursive > 2 ) {
		Com_Error( ERR_FATAL, "SCR_UpdateScreen: recursively called" );
	}
	recursive = 1;

	const bool obpLoadingScreen = cls.state == CA_LOADING;
	if (obpLoadingScreen) FS_OBPBeginLoadingScreen();

	// If there is no VM, there are also no rendering commands issued. Stop the renderer in
	// that case.
	if( cls.uiStarted || com_dedicated->integer )
	{
		// if running in stereo, we need to draw the frame twice
		if ( cls.glconfig.stereoEnabled ) {
			SCR_DrawScreenField( STEREO_LEFT );
			SCR_DrawScreenField( STEREO_RIGHT );
		} else {
			SCR_DrawScreenField( STEREO_CENTER );
		}

		if ( com_speeds->integer ) {
			re->EndFrame( &time_frontend, &time_backend );
		} else {
			re->EndFrame( NULL, NULL );
		}
	}

	if (obpLoadingScreen) FS_OBPEndLoadingScreen();
	recursive = 0;
}
