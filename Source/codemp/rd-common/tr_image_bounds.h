/* Cached visible image bounds for opt-in HUD layout. The texture and ordinary
 * drawing paths are unchanged. This header is shared by both renderers. */
#ifndef OBP_TR_IMAGE_BOUNDS_H
#define OBP_TR_IMAGE_BOUNDS_H

#include <stddef.h>

enum {
	OBP_IMAGE_BOUND_ALPHA = 0,
	OBP_IMAGE_BOUND_ADDITIVE = 1,
	OBP_IMAGE_BOUND_ALPHA_ADDITIVE = 2,
	OBP_IMAGE_BOUND_COUNT = 3,
	OBP_IMAGE_BOUNDS_SCANNED = 1 << OBP_IMAGE_BOUND_COUNT
};

typedef struct {
	/* Normalized pixel-edge rectangles: minimum S/T, maximum S/T. */
	float rect[OBP_IMAGE_BOUND_COUNT][4];
	unsigned int validMask;
} obpImageBounds_t;

static inline void OBP_FullImageBounds(float *bounds)
{
	if (!bounds) return;
	bounds[0] = bounds[1] = 0.0f;
	bounds[2] = bounds[3] = 1.0f;
}

static inline void OBP_ClearImageBounds(obpImageBounds_t *bounds)
{
	int mode, edge;
	bounds->validMask = 0;
	for (mode = 0; mode < OBP_IMAGE_BOUND_COUNT; ++mode)
		for (edge = 0; edge < 4; ++edge) bounds->rect[mode][edge] = 0.0f;
}

/* Called once while decoded, immutable RGBA8 pixels are already in memory.
 * All nonzero texels count, including faint antialiasing and glow. RGB is
 * independent of alpha for GL_ONE/GL_ONE; alpha-additive needs both. */
static inline void OBP_CacheImageBounds(obpImageBounds_t *bounds,
	const unsigned char *pixels, int width, int height)
{
	int minX[OBP_IMAGE_BOUND_COUNT], minY[OBP_IMAGE_BOUND_COUNT];
	int maxX[OBP_IMAGE_BOUND_COUNT], maxY[OBP_IMAGE_BOUND_COUNT];
	int x, y, mode;
	OBP_ClearImageBounds(bounds);
	if (!pixels || width <= 0 || height <= 0 ||
		(size_t)width > (size_t)-1 / 4 / (size_t)height) return;
	for (mode = 0; mode < OBP_IMAGE_BOUND_COUNT; ++mode) {
		minX[mode] = width; minY[mode] = height;
		maxX[mode] = maxY[mode] = -1;
	}
	for (y = 0; y < height; ++y) {
		const unsigned char *row = pixels + (size_t)y * (size_t)width * 4;
		for (x = 0; x < width; ++x) {
			const unsigned char *pixel = row + (size_t)x * 4;
			const int alpha = pixel[3] != 0;
			const int rgb = (pixel[0] | pixel[1] | pixel[2]) != 0;
			const int visible[OBP_IMAGE_BOUND_COUNT] = {alpha, rgb, alpha && rgb};
			for (mode = 0; mode < OBP_IMAGE_BOUND_COUNT; ++mode) {
				if (!visible[mode]) continue;
				if (x < minX[mode]) minX[mode] = x;
				if (y < minY[mode]) minY[mode] = y;
				if (x > maxX[mode]) maxX[mode] = x;
				if (y > maxY[mode]) maxY[mode] = y;
			}
		}
	}
	bounds->validMask = OBP_IMAGE_BOUNDS_SCANNED;
	for (mode = 0; mode < OBP_IMAGE_BOUND_COUNT; ++mode) {
		if (maxX[mode] < minX[mode]) continue;
		bounds->validMask |= 1u << mode;
		bounds->rect[mode][0] = (float)minX[mode] / width;
		bounds->rect[mode][1] = (float)minY[mode] / height;
		bounds->rect[mode][2] = (float)(maxX[mode] + 1) / width;
		bounds->rect[mode][3] = (float)(maxY[mode] + 1) / height;
	}
}

#endif
