// Included after the renderer-specific tr_local.h.
#pragma once

// Only these two world-space primitives have cheap, complete bounds here.
// Check the material for deforms before using the bounds to cull a draw.
static inline bool R_SimpleFxBounds(const refEntity_t &ent, vec3_t center, float &radius)
{
	if (ent.renderfx & (RF_NODEPTH | RF_DEPTHHACK))
		return false;

	if (ent.reType == RT_SPRITE)
	{
		VectorCopy(ent.origin, center);
		// A camera-facing quad's corners extend beyond its nominal radius.
		radius = fabsf(ent.radius) * 1.414214f;
		return true;
	}
	if (ent.reType == RT_LINE)
	{
		vec3_t delta;
		VectorAdd(ent.origin, ent.oldorigin, center);
		VectorScale(center, 0.5f, center);
		VectorSubtract(ent.oldorigin, ent.origin, delta);
		// Enclose the entire segment, its width and the head-on sprite fallback.
		radius = VectorLength(delta) * 0.5f + fabsf(ent.radius) * 1.414214f;
		return true;
	}
	return false;
}

// A ribbon viewed along its own axis projects to zero area.  Use one small
// camera-facing end cap when its projected length is shorter than its radius.
// Otherwise return the usual normalized side vector for the ribbon.
static inline bool R_FxLineNeedsEndCap(const vec3_t start, const vec3_t end,
	const vec3_t viewOrigin, float radius, vec3_t right)
{
	vec3_t line, toView;
	VectorSubtract(end, start, line);
	VectorSubtract(start, viewOrigin, toView);
	CrossProduct(toView, line, right);
	const float sideSquared = DotProduct(right, right);
	const float distanceSquared = DotProduct(toView, toView);
	if (sideSquared <= radius * radius * distanceSquared || sideSquared <= 0.000001f)
		return true;
	VectorScale(right, 1.0f / sqrtf(sideSquared), right);
	return false;
}
