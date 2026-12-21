// CPU-skinned Ghoul2 collision surfaces. Vertex storage belongs to the current
// miniheap trace. The trailing bounds describe this exact pose and scale.
#ifndef GHOUL2_COLLISION_SURFACE_H
#define GHOUL2_COLLISION_SURFACE_H

#include <climits>
#include <cfloat>

static void R_TransformEachSurface(const mdxmSurface_t *surface, vec3_t scale, IHeapAllocator *heap,
	size_t *surfaces, CBoneCache *boneCache)
{
	const int count = surface->numVerts;
	if (count < 0 || count > (INT_MAX - 64) / (5 * (int)sizeof(float))) {
		Com_Error(ERR_DROP, "Invalid Ghoul2 collision vertex count");
		return;
	}
	const size_t bytes = (static_cast<size_t>(count) * 5 + 6) * sizeof(float);
	const size_t aligned = (bytes + sizeof(size_t) - 1) & ~(sizeof(size_t) - 1);
	float *verts = reinterpret_cast<float *>(heap->MiniHeapAlloc(static_cast<int>(aligned)));
	if (!verts) {
		Com_Error(ERR_DROP, "Ran out of transform space for Ghoul2 models");
		return;
	}
	surfaces[surface->thisSurfaceIndex] = reinterpret_cast<size_t>(verts);
	float *bounds = verts + count * 5;
	for (int axis = 0; axis < 3; ++axis) {
		bounds[axis] = FLT_MAX;
		bounds[axis + 3] = -FLT_MAX;
	}
	const byte *base = reinterpret_cast<const byte *>(surface);
	const int *references = reinterpret_cast<const int *>(base + surface->ofsBoneReferences);
	const mdxmVertex_t *vertices = reinterpret_cast<const mdxmVertex_t *>(base + surface->ofsVerts);
	const mdxmVertexTexCoord_t *uv = reinterpret_cast<const mdxmVertexTexCoord_t *>(vertices + count);
	const mdxaBone_t *bones[iMAX_G2_BONEREFS_PER_SURFACE] = {};
	for (int j = 0; j < count; ++j) {
		const mdxmVertex_t *v = &vertices[j];
		const Ghoul2Trace::Vector point(v->vertCoords);
		float pos[3] = {};
		const int weights = G2_GetVertWeights(v);
		float totalWeight = 0;
		for (int k = 0; k < weights; ++k) {
			const int bone = G2_GetVertBoneIndex(v, k);
			if (bone >= surface->numBoneReferences) {
				Com_Error(ERR_DROP, "Invalid Ghoul2 collision bone reference");
				return;
			}
			if (!bones[bone])
				bones[bone] = &EvalBoneCache(references[bone], boneCache);
			const float weight = G2_GetVertBoneWeight(v, k, totalWeight, weights);
			for (int axis = 0; axis < 3; ++axis) {
				const float *row = bones[bone]->matrix[axis];
				pos[axis] += weight * (Ghoul2Trace::Vector(row).dot(point) + row[3]);
			}
		}
		float *out = verts + 5 * j;
		for (int axis = 0; axis < 3; ++axis) {
			out[axis] = pos[axis] * scale[axis];
			if (out[axis] < bounds[axis]) bounds[axis] = out[axis];
			if (out[axis] > bounds[axis + 3]) bounds[axis + 3] = out[axis];
		}
		out[3] = uv[j].texCoords[0];
		out[4] = uv[j].texCoords[1];
	}
}

// Conservative slab test in model space. A small margin admits grazing hits
// for the existing single-precision polygon intersection.
static bool G2_RayReachesSurface(const float *bounds, const float *start, const float *end)
{
	double enter = 0, leave = 1;
	for (int axis = 0; axis < 3; ++axis) {
		const double ray = static_cast<double>(end[axis]) - start[axis];
		const double pad = 0.01 + 8.0 * FLT_EPSILON *
			(std::fabs(bounds[axis]) + std::fabs(bounds[axis + 3]) + std::fabs(start[axis]) + std::fabs(end[axis]));
		const double lo = bounds[axis] - pad - start[axis];
		const double hi = bounds[axis + 3] + pad - start[axis];
		if (!ray) {
			if (lo > 0 || hi < 0) return false;
			continue;
		}
		const double a = (ray > 0 ? lo : hi) / ray;
		const double b = (ray > 0 ? hi : lo) / ray;
		if (a > enter) enter = a;
		if (b < leave) leave = b;
		if (enter > leave) return false;
	}
	return true;
}
#endif
