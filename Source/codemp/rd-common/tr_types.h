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

#pragma once

#include "../qcommon/q_shared.h"

#define MAX_DLIGHTS OBP_RENDER_MAX_LIGHTS
#define MAX_SHADOWED_DLIGHTS 64
#define DLIGHT_MASK_WORD_BITS 64
#define DLIGHT_MASK_WORDS ((MAX_DLIGHTS + DLIGHT_MASK_WORD_BITS - 1) / DLIGHT_MASK_WORD_BITS)

/*
 * OBP R78: MAX_DLIGHTS uses a generic multiword surface mask. At 256 lights
 * this is four 64-bit CPU words. Raising the process-local light capacity no
 * longer requires changes to the world/surface mask algorithm.
 */
typedef struct dlightMask_s {
	uint64_t bits[DLIGHT_MASK_WORDS];
#ifdef __cplusplus
	operator bool() const {
		for (int i = 0; i < DLIGHT_MASK_WORDS; ++i) {
			if (bits[i] != 0) {
				return true;
			}
		}
		return false;
	}
#endif
} dlightMask_t;

static inline dlightMask_t DLightMaskZero(void) {
	dlightMask_t result;
	for (int word = 0; word < DLIGHT_MASK_WORDS; ++word) {
		result.bits[word] = 0;
	}
	return result;
}

static inline dlightMask_t DLightMaskBit(int index) {
	dlightMask_t result = DLightMaskZero();
	if (index >= 0 && index < MAX_DLIGHTS) {
		result.bits[(unsigned)index >> 6] = UINT64_C(1) << ((unsigned)index & 63u);
	}
	return result;
}

static inline dlightMask_t DLightMaskAll(int count) {
	dlightMask_t result = DLightMaskZero();
	if (count <= 0) {
		return result;
	}
	if (count > MAX_DLIGHTS) {
		count = MAX_DLIGHTS;
	}
	for (int word = 0; word < DLIGHT_MASK_WORDS; ++word) {
		const int remaining = count - word * DLIGHT_MASK_WORD_BITS;
		if (remaining >= DLIGHT_MASK_WORD_BITS) {
			result.bits[word] = UINT64_MAX;
		} else if (remaining > 0) {
			result.bits[word] = (UINT64_C(1) << remaining) - UINT64_C(1);
		}
	}
	return result;
}

static inline uint32_t DLightMaskWord32(const dlightMask_t *mask, int word32) {
	if (!mask || word32 < 0 || word32 >= DLIGHT_MASK_WORDS * 2) {
		return 0;
	}
	const uint64_t word64 = mask->bits[(unsigned)word32 >> 1];
	return (uint32_t)(word64 >> (((unsigned)word32 & 1u) * 32u));
}

#define DLIGHT_BIT(i) DLightMaskBit(i)
#define DLIGHT_MASK_ALL(count) DLightMaskAll(count)

#ifdef __cplusplus
static inline dlightMask_t operator|(const dlightMask_t &a, const dlightMask_t &b) {
	dlightMask_t r;
	for (int i = 0; i < DLIGHT_MASK_WORDS; ++i) r.bits[i] = a.bits[i] | b.bits[i];
	return r;
}
static inline dlightMask_t operator&(const dlightMask_t &a, const dlightMask_t &b) {
	dlightMask_t r;
	for (int i = 0; i < DLIGHT_MASK_WORDS; ++i) r.bits[i] = a.bits[i] & b.bits[i];
	return r;
}
static inline dlightMask_t operator~(const dlightMask_t &a) {
	dlightMask_t r;
	for (int i = 0; i < DLIGHT_MASK_WORDS; ++i) r.bits[i] = ~a.bits[i];
	return r;
}
static inline dlightMask_t &operator|=(dlightMask_t &a, const dlightMask_t &b) {
	for (int i = 0; i < DLIGHT_MASK_WORDS; ++i) a.bits[i] |= b.bits[i];
	return a;
}
static inline dlightMask_t &operator&=(dlightMask_t &a, const dlightMask_t &b) {
	for (int i = 0; i < DLIGHT_MASK_WORDS; ++i) a.bits[i] &= b.bits[i];
	return a;
}
static inline bool operator==(const dlightMask_t &a, const dlightMask_t &b) {
	for (int i = 0; i < DLIGHT_MASK_WORDS; ++i) {
		if (a.bits[i] != b.bits[i]) return false;
	}
	return true;
}
static inline bool operator!=(const dlightMask_t &a, const dlightMask_t &b) { return !(a == b); }
#endif
/*
 * OBP R75: 16384 real scene refEntities. Indices 0..16383 consume all 14-bit
 * values, so a 15th bit is required to retain a distinct world sentinel.
 * R74 already widened renderer draw-surface sort keys to 64 bits, leaving ample
 * room for the larger process-local entity field without stealing other fields.
 */
typedef uint64_t drawSort_t;
#define	REFENTITYNUM_BITS	16
#define	REFENTITYNUM_MASK	((1u<<REFENTITYNUM_BITS) - 1u)
#define	MAX_REFENTITIES OBP_RENDER_MAX_REFENTITIES
/* One-past-the-last real refEntity; 15 bits are required to encode 16384. */
#define	REFENTITYNUM_WORLD	MAX_REFENTITIES
#if REFENTITYNUM_WORLD >= (1u << REFENTITYNUM_BITS)
	#error "REFENTITYNUM_BITS is too small for MAX_REFENTITIES plus the world sentinel"
#endif

#define	MAX_MINI_ENTITIES OBP_RENDER_MAX_MINI_ENTITIES

// renderfx flags
#define	RF_MINLIGHT			0x00001	// allways have some light (viewmodel, some items)
#define	RF_THIRD_PERSON		0x00002	// don't draw through eyes, only mirrors (player bodies, chat sprites)
#define	RF_FIRST_PERSON		0x00004	// only draw through eyes (view weapon, damage blood blob)
#define	RF_DEPTHHACK		0x00008	// for view weapon Z crunching
#define RF_NODEPTH			0x00010	// No depth at all (seeing through walls)

#define RF_VOLUMETRIC		0x00020	// fake volumetric shading

#define	RF_NOSHADOW			0x00040	// don't add stencil shadows

#define RF_LIGHTING_ORIGIN	0x00080	// use refEntity->lightingOrigin instead of refEntity->origin
									// for lighting.  This allows entities to sink into the floor
									// with their origin going solid, and allows all parts of a
									// player to get the same lighting
#define	RF_SHADOW_PLANE		0x00100	// use refEntity->shadowPlane
#define	RF_WRAP_FRAMES		0x00200	// mod the model frames by the maxframes to allow continuous
										// animation without needing to know the frame count

#define RF_FORCE_ENT_ALPHA	0x00400 // override shader alpha settings
#define RF_RGB_TINT			0x00800 // override shader rgb settings

#define	RF_SHADOW_ONLY		0x01000	//add surfs for shadowing but don't draw them -rww

#define	RF_DISTORTION		0x02000	//area distortion effect -rww

#define RF_FORKED			0x04000	// override lightning to have forks
#define RF_TAPERED			0x08000	// lightning tapers
#define RF_GROW				0x10000	// lightning grows from start to end during its life

#define RF_DISINTEGRATE1	0x20000	// does a procedural hole-ripping thing.
#define RF_DISINTEGRATE2	0x40000	// does a procedural hole-ripping thing with scaling at the ripping point

#define RF_SETANIMINDEX		0x80000	//use backEnd.currentEntity->e.skinNum for R_BindAnimatedImage

#define RF_ALPHA_DEPTH		0x100000 //depth write on alpha model

#define RF_FORCEPOST		0x200000 //force it to post-render -rww

#define RF_MORELIGHT		0x400000 // neutral extra actor lighting for campaign scripts

#define RF_SELF_POWER_OVERLAY 0x800000 // modest first-person non-vision effect fade
#define RF_OBP_IMPORTANT_FX 0x1000000 // client-local Force/item scene admission priority

// refdef flags
#define RDF_NOWORLDMODEL	1		// used for player configuration screen
#define RDF_HYPERSPACE		4		// teleportation effect

#define RDF_SKYBOXPORTAL	8
#define RDF_DRAWSKYBOX		16		// the above marks a scene as being a 'portal sky'.  this flag says to draw it or not

#define RDF_AUTOMAP			32		//means this scene is to draw the automap -rww
#define	RDF_NOFOG			64		//no global fog in this scene (but still brush fog) -rww
#define RDF_ForceSightOn	128		//using force sight

extern int	skyboxportal;
extern int	drawskyboxportal;

typedef byte color4ub_t[4];

typedef struct polyVert_s {
	vec3_t		xyz;
	float		st[2];
	byte		modulate[4];
} polyVert_t;

typedef struct poly_s {
	qhandle_t			hShader;
	int					numVerts;
	polyVert_t			*verts;
} poly_t;

typedef enum {
	RT_MODEL,
	RT_POLY,
	RT_SPRITE,
	RT_ORIENTED_QUAD,
	RT_BEAM,
	RT_SABER_GLOW,
	RT_ELECTRICITY,
	RT_PORTALSURFACE,		// doesn't draw anything, just info for portals
	RT_LINE,
	RT_ORIENTEDLINE,
	RT_CYLINDER,
	RT_ENT_CHAIN,

	RT_MAX_REF_ENTITY_TYPE
} refEntityType_t;

typedef struct miniRefEntity_s
{
	refEntityType_t		reType;
	int					renderfx;

	qhandle_t			hModel;				// opaque type outside refresh

	// most recent data
	matrix3_t			axis;			// rotation vectors
	qboolean			nonNormalizedAxes;	// axis are not normalized, i.e. they have scale
	vec3_t				origin;				// also used as MODEL_BEAM's "from"

	// previous data for frame interpolation
	vec3_t				oldorigin;			// also used as MODEL_BEAM's "to"

	// texturing
	qhandle_t			customShader;		// use one image for the entire thing

	// misc
	byte				shaderRGBA[4];		// colors used by rgbgen entity shaders
	vec2_t				shaderTexCoord;		// texture coordinates used by tcMod entity modifiers

	// extra sprite information
	float				radius;
	float				rotation;			// size 2 for RT_CYLINDER or number of verts in RT_ELECTRICITY

	// misc
	float		shaderTime;			// subtracted from refdef time to control effect start times
	int			frame;				// also used as MODEL_BEAM's diameter

} miniRefEntity_t;

typedef struct refEntity_s {
	// this stucture must remain identical as the miniRefEntity_t
	//
	//
	refEntityType_t		reType;
	int					renderfx;

	qhandle_t			hModel;				// opaque type outside refresh

	// most recent data
	matrix3_t			axis;			// rotation vectors
	qboolean			nonNormalizedAxes;	// axis are not normalized, i.e. they have scale
	vec3_t				origin;				// also used as MODEL_BEAM's "from"

	// previous data for frame interpolation
	vec3_t				oldorigin;			// also used as MODEL_BEAM's "to"

	// texturing
	qhandle_t			customShader;		// use one image for the entire thing

	// misc
	byte				shaderRGBA[4];		// colors used by rgbgen entity shaders
	vec2_t				shaderTexCoord;		// texture coordinates used by tcMod entity modifiers

	// extra sprite information
	float				radius;
	float				rotation;

	// misc
	float		shaderTime;			// subtracted from refdef time to control effect start times
	int			frame;				// also used as MODEL_BEAM's diameter
	//
	//
	// end miniRefEntity_t

	//
	//
	// specific full refEntity_t data
	//
	//

	// most recent data
	vec3_t		lightingOrigin;		// so multi-part models can be lit identically (RF_LIGHTING_ORIGIN)
	float		shadowPlane;		// projection shadows go here, stencils go slightly lower

	// previous data for frame interpolation
	int			oldframe;
	float		backlerp;			// 0.0 = current, 1.0 = old

	// texturing
	int			skinNum;			// inline skin index
	qhandle_t	customSkin;			// NULL for default skin

	// texturing
	union
	{
//		int			skinNum;		// inline skin index
//		ivec3_t		terxelCoords;	// coords of patch for RT_TERXELS
		struct
		{
			int		miniStart;
			int		miniCount;
		} uMini;
	} uRefEnt;

	// extra sprite information
	union {
		struct
		{
			float rotation;
			float radius;
			byte  vertRGBA[4][4];
		} sprite;
		struct
		{
			float width;
			float width2;
			float stscale;
		} line;
		struct	// that whole put-the-opening-brace-on-the-same-line-as-the-beginning-of-the-definition coding style is fecal
		{
			float	width;
			vec3_t	control1;
			vec3_t	control2;
		} bezier;
		struct
		{
			float width;
			float width2;
			float stscale;
			float height;
			float bias;
			qboolean wrap;
		} cylinder;
		struct
		{
			float width;
			float deviation;
			float stscale;
			qboolean wrap;
			qboolean taper;
		} electricity;
	} data;

	float		endTime;
	float		saberLength;

/*
Ghoul2 Insert Start
*/
	vec3_t		angles;				// rotation angles - used for Ghoul2

	vec3_t		modelScale;			// axis scale for models
//	CGhoul2Info_v	*ghoul2;  		// has to be at the end of the ref-ent in order for it to be created properly
	void		*ghoul2;  		// has to be at the end of the ref-ent in order for it to be created properly
/*
Ghoul2 Insert End
*/
} refEntity_t;

/*
Ghoul2 Insert Start
*/
#define MDXABONEDEF
#include "rd-common/mdx_format.h"
#include "qcommon/qfiles.h"

// skins allow models to be retextured without modifying the model file
//this is a mock copy, renderers may have their own implementation.
// try not to break the ghoul2 code which is very implicit :/
typedef struct _skinSurface_s {
	char		name[MAX_QPATH];
	void	*shader;
} _skinSurface_t;

typedef struct skin_s {
	char		name[MAX_QPATH];		// game path, including extension
	int			numSurfaces;
	_skinSurface_t	*surfaces[128];
} skin_t;

/*
Ghoul2 Insert End
*/

#define	MAX_RENDER_STRINGS			8
#define	MAX_RENDER_STRING_LENGTH	32

typedef struct refdef_s {
	int			x, y, width, height;
	float		fov_x, fov_y;
	vec3_t		vieworg;
	vec3_t		viewangles;
	matrix3_t	viewaxis;		// transformation matrix
	int			viewContents;		// world contents at vieworg

	// time in milliseconds for shader effects and other time dependent rendering issues
	int			time;

	int			rdflags;			// RDF_NOWORLDMODEL, etc

	// 1 bits will prevent the associated area from rendering at all
	byte		areamask[MAX_MAP_AREA_BYTES];

	// text messages for deform text shaders
	char		text[MAX_RENDER_STRINGS][MAX_RENDER_STRING_LENGTH];
} refdef_t;


enum {
	STEREO_CENTER,
	STEREO_LEFT,
	STEREO_RIGHT
};
typedef int stereoFrame_t;


/*
** glconfig_t
**
** Contains variables specific to the OpenGL configuration
** being run right now.  These are constant once the OpenGL
** subsystem is initialized.
*/
typedef enum { // r_ext_preferred_tc_method
	TC_NONE,
	TC_S3TC,
	TC_S3TC_DXT,
	TC_S3TC_ARB
} textureCompression_t;

typedef struct glconfig_s {
	const char				*renderer_string;
	const char				*vendor_string;
	const char				*version_string;
	const char				*extensions_string;

	int						maxTextureSize;			// queried from GL
	int						maxActiveTextures;		// multitexture ability
	float					maxTextureFilterAnisotropy;

	int						colorBits, depthBits, stencilBits;

	qboolean				deviceSupportsGamma;
	textureCompression_t	textureCompression;
	qboolean				textureEnvAddAvailable;
	qboolean				clampToEdgeAvailable;

	int						vidWidth, vidHeight;

	int						displayFrequency;

	// synonymous with "does rendering consume the entire screen?", therefore
	// a Voodoo or Voodoo2 will have this set to TRUE, as will a Win32 ICD that
	// used CDS.
	qboolean				isFullscreen;
	qboolean				stereoEnabled;
} glconfig_t;
