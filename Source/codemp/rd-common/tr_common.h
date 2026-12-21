/*
===========================================================================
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

#ifndef TR_COMMON_H
#define TR_COMMON_H

#include "../rd-common/tr_public.h"
#include "../rd-common/tr_font.h"

extern refimport_t ri;

// Reject invalid submitted geometry before transforms or lighting. Test the
// representation so renderer floating-point optimizations cannot erase it.
static inline bool R_IsFiniteGeometryValue(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return (bits & 0x7f800000u) != 0x7f800000u;
}

static inline bool R_IsFiniteGeometryVector(const vec3_t value)
{
    return R_IsFiniteGeometryValue(value[0]) &&
        R_IsFiniteGeometryValue(value[1]) && R_IsFiniteGeometryValue(value[2]);
}

// Return the first invalid field for a bounded diagnostic. Inspect only the
// fields used by this primitive; unused union/axis data is not a rejection.
static inline const char *R_InvalidRefEntityGeometry(const refEntity_t *ent)
{
    if (!ent) return "entity";
    if (!R_IsFiniteGeometryVector(ent->origin)) return "origin";
    if (!R_IsFiniteGeometryValue(ent->shaderTime)) return "shaderTime";
    if ((ent->renderfx & RF_LIGHTING_ORIGIN) &&
        !R_IsFiniteGeometryVector(ent->lightingOrigin)) return "lightingOrigin";
    if ((ent->renderfx & RF_SHADOW_PLANE) &&
        !R_IsFiniteGeometryValue(ent->shadowPlane)) return "shadowPlane";
    if (ent->renderfx & (RF_DISINTEGRATE1 | RF_DISINTEGRATE2)) {
        if (!R_IsFiniteGeometryVector(ent->oldorigin)) return "disintegration.origin";
        if (!R_IsFiniteGeometryValue(ent->endTime)) return "disintegration.time";
    }

    switch (ent->reType) {
    case RT_MODEL:
        if (!R_IsFiniteGeometryValue(ent->backlerp)) return "backlerp";
        if (!R_IsFiniteGeometryVector(ent->modelScale)) return "modelScale";
        if (ent->ghoul2 && !R_IsFiniteGeometryVector(ent->angles)) return "angles";
        break;
    case RT_BEAM: case RT_ELECTRICITY: case RT_PORTALSURFACE:
    case RT_LINE: case RT_ORIENTEDLINE: case RT_CYLINDER:
        if (!R_IsFiniteGeometryVector(ent->oldorigin)) return "oldorigin";
        break;
    default:
        break;
    }
    switch (ent->reType) {
    case RT_MODEL: case RT_PORTALSURFACE:
        if (!R_IsFiniteGeometryVector(ent->axis[0]) ||
            !R_IsFiniteGeometryVector(ent->axis[1]) ||
            !R_IsFiniteGeometryVector(ent->axis[2])) return "axis";
        break;
    case RT_ORIENTED_QUAD:
        if (!R_IsFiniteGeometryVector(ent->axis[1]) ||
            !R_IsFiniteGeometryVector(ent->axis[2])) return "axis";
        break;
    case RT_ORIENTEDLINE:
        if (!R_IsFiniteGeometryVector(ent->axis[1])) return "axis";
        break;
    case RT_CYLINDER: case RT_SABER_GLOW:
        if (!R_IsFiniteGeometryVector(ent->axis[0])) return "axis";
        break;
    case RT_ELECTRICITY:
        if (!R_IsFiniteGeometryValue(ent->axis[0][0])) return "electricity.chaos";
        if (ent->renderfx & RF_GROW) {
            if (!R_IsFiniteGeometryValue(ent->axis[0][1]) ||
                ent->axis[0][1] <= 0.0f) return "electricity.duration";
            if (!R_IsFiniteGeometryValue(ent->axis[0][2])) return "electricity.endTime";
        }
        break;
    default:
        break;
    }
    switch (ent->reType) {
    case RT_SPRITE: case RT_ORIENTED_QUAD: case RT_LINE:
    case RT_CYLINDER: case RT_SABER_GLOW: case RT_ELECTRICITY:
        if (!R_IsFiniteGeometryValue(ent->radius)) return "radius";
        break;
    default:
        break;
    }
    if ((ent->reType == RT_SPRITE || ent->reType == RT_ORIENTED_QUAD ||
        ent->reType == RT_CYLINDER) && !R_IsFiniteGeometryValue(ent->rotation))
        return "rotation";
    if ((ent->reType == RT_LINE || ent->reType == RT_ORIENTEDLINE) &&
        !R_IsFiniteGeometryValue(ent->data.line.stscale)) return "line.stscale";
    if (ent->reType == RT_ORIENTEDLINE &&
        !R_IsFiniteGeometryValue(ent->data.line.width)) return "line.width";
    if (ent->reType == RT_SABER_GLOW &&
        !R_IsFiniteGeometryValue(ent->saberLength)) return "saberLength";
    return NULL;
}

/*
================================================================================
 Noise Generation
================================================================================
*/
// Initialize the noise generator.
void R_NoiseInit( void );

// Get random 4-component vector.
float R_NoiseGet4f( float x, float y, float z, float t );

// Get the noise time.
float GetNoiseTime( int t );

/*
================================================================================
 Image Loading
================================================================================
*/
// Initialize the image loader.
void R_ImageLoader_Init();

typedef void (*ImageLoaderFn)( const char *filename, byte **pic, int *width, int *height );

// Adds a new image loader to handle a new image type. The extension should not
// begin with a period (a full stop).
qboolean R_ImageLoader_Add( const char *extension, ImageLoaderFn imageLoader );

// Load an image from file.
void R_LoadImage( const char *shortname, byte **pic, int *width, int *height );

// Load raw image data from TGA image.
void LoadTGA( const char *name, byte **pic, int *width, int *height );

// Load raw image data from JPEG image.
void LoadJPG( const char *filename, byte **pic, int *width, int *height );

// Load raw image data from PNG image.
void LoadPNG( const char *filename, byte **data, int *width, int *height );


/*
================================================================================
 Image saving
================================================================================
*/
// Convert raw image data to JPEG format and store in buffer.
size_t RE_SaveJPGToBuffer( byte *buffer, size_t bufSize, int quality, int image_width, int image_height, byte *image_buffer, int padding );

// Save raw image data as JPEG image file.
void RE_SaveJPG( const char * filename, int quality, int image_width, int image_height, byte *image_buffer, int padding );

// Save raw image data as PNG image file.
int RE_SavePNG( const char *filename, byte *buf, size_t width, size_t height, int byteDepth );

#endif
