/* Model-aware checks for native campaign Ghoul2 saves. The engine validates
 * byte ranges first; these checks run after registering the named model. */
#pragma once

#include "ghoul2/G2.h"
#include "ghoul2/g2_local.h"
#include <cmath>
#include <cstring>

struct G2SavedSurfaceLimits
{
	int triangles;
	int vertices;
};

struct G2SavedModelLimits
{
	int surfaces;
	int bones;
	int frames;
	int lods;
	G2SavedSurfaceLimits (*surface)(const void *, int, int);
	const void *model;
};

static inline bool G2_SaveFinite(const float *values, size_t count)
{
	for (size_t i = 0; i < count; ++i)
		if (!std::isfinite(values[i])) return false;
	return true;
}

static inline bool G2_SaveBool(const bool &value)
{
	// Check the object representation before ever evaluating a saved bool.
	unsigned char bytes[sizeof(bool)];
	memcpy(bytes, &value, sizeof(bytes));
	return sizeof(bool) == 1 && bytes[0] <= 1;
}

static inline void G2_ResetSavedModelResources(CGhoul2Info &model)
{
	// These numbers identify caches in the saving process, not assets. The
	// model is registered by filename below; client profiles/scripted skins
	// register their own rendering overrides. -20 denotes a server instance.
	if (model.mCustomShader != -20) model.mCustomShader = 0;
	model.mCustomSkin = 0;
	model.mModel = 0;
	model.mSkin = 0;
#ifdef _G2_GORE
	model.mGoreSetTag = 0;
#endif
	model.mSkelFrameNum = model.mMeshFrameNum = 0;
	model.mFlags &= ~GHOUL2_ZONETRANSALLOC;
}

static inline const char *G2_ValidateSavedModel(const CGhoul2Info &model,
	const G2SavedModelLimits &limits)
{
	if (model.mModelindex < -1 || model.mModelindex > MODEL_AND)
		return "model slot";
	if (!memchr(model.mFileName, 0, sizeof(model.mFileName)))
		return "model filename";
	if (model.mModelindex == -1)
		return model.mSlist.empty() && model.mBlist.empty() && model.mBltlist.empty()
			? nullptr : "removed model lists";
	if (!model.mFileName[0] || limits.surfaces <= 0 || limits.bones <= 0 ||
		limits.frames <= 0 || limits.lods <= 0 || !limits.surface)
		return "missing model";
	if (model.mSurfaceRoot < 0 || model.mSurfaceRoot >= limits.surfaces)
		return "root surface";
	if (model.mAnimFrameDefault < 0 || model.mAnimFrameDefault >= limits.frames)
		return "default animation frame";
	if (model.mLodBias < -65536 || model.mLodBias > 65536)
		return "LOD bias";
	if (model.mNewOrigin < -1 || ((model.mFlags & GHOUL2_NEWORIGIN) &&
		(model.mNewOrigin < 0 || (size_t)model.mNewOrigin >= model.mBltlist.size())))
		return "origin bolt";

	for (size_t i = 0; i < model.mSlist.size(); ++i)
	{
		const surfaceInfo_t &surface = model.mSlist[i];
		if (surface.surface == -1) continue;
		if (surface.offFlags & G2SURFACEFLAG_GENERATED)
		{
			const int original = surface.genPolySurfaceIndex & 0xffff;
			const int triangle = (unsigned)surface.genPolySurfaceIndex >> 16;
			if (surface.surface != 10000 || surface.offFlags != G2SURFACEFLAG_GENERATED ||
				original >= limits.surfaces || surface.genLod < 0 || surface.genLod >= limits.lods)
				return "generated surface";
			const G2SavedSurfaceLimits mesh = limits.surface(limits.model, original, surface.genLod);
			if (triangle >= mesh.triangles || mesh.vertices < 3)
				return "generated triangle";
			if (!std::isfinite(surface.genBarycentricI) || !std::isfinite(surface.genBarycentricJ) ||
				surface.genBarycentricI < -0.0001f || surface.genBarycentricJ < -0.0001f ||
				surface.genBarycentricI + surface.genBarycentricJ > 1.0001f)
				return "generated barycentric coordinates";
		}
		else if (surface.surface < 0 || surface.surface >= limits.surfaces)
			return "surface index";
	}

	int ragBones = 0;
	for (size_t i = 0; i < model.mBlist.size(); ++i)
	{
		const boneInfo_t &bone = model.mBlist[i];
		if (bone.boneNumber == -1) continue;
		if (bone.boneNumber < 0 || bone.boneNumber >= limits.bones)
			return "bone index";
		if (bone.flags & BONE_ANIM_TOTAL)
		{
			if (bone.startFrame < 0 || bone.startFrame >= limits.frames ||
				bone.endFrame < 0 || bone.endFrame > limits.frames ||
				!std::isfinite(bone.animSpeed) || fabs(bone.animSpeed) > 1000.0f)
				return "bone animation";
			if ((bone.flags & BONE_ANIM_BLEND) &&
				(!std::isfinite(bone.blendFrame) || bone.blendFrame < 0 ||
				bone.blendFrame >= limits.frames || bone.blendLerpFrame < 0 ||
				bone.blendLerpFrame >= limits.frames || bone.blendTime < 0))
				return "bone animation blend";
		}
		if ((bone.flags & BONE_ANGLES_TOTAL) &&
			(!G2_SaveFinite(&bone.matrix.matrix[0][0], 12) ||
			!G2_SaveFinite(&bone.newMatrix.matrix[0][0], 12)))
			return "bone matrix";
		if (bone.flags & (BONE_ANGLES_RAGDOLL | BONE_ANGLES_IK))
		{
			// The solver has fixed arrays for 256 skeletal indices. These are
			// model bone numbers, not positions in the sparse override list.
			if (++ragBones > 256 || bone.boneNumber >= 256 || bone.ragIndex < 0 || bone.ragIndex >= 256 ||
				bone.parentRawBoneIndex < -1 || bone.parentRawBoneIndex >= limits.bones ||
				bone.parentBoneIndex < -1 || (bone.parentBoneIndex >= 0 &&
				(size_t)bone.parentBoneIndex >= model.mBlist.size()))
				return "physics bone reference";
			if (!G2_SaveBool(bone.physicsSettled) || !G2_SaveBool(bone.snapped) || !G2_SaveBool(bone.hasOverGoal))
				return "physics boolean";
			if (!G2_SaveFinite(bone.lastPosition, 3) || !G2_SaveFinite(bone.velocityEffector, 3) ||
				!G2_SaveFinite(bone.lastAngles, 3) || !G2_SaveFinite(bone.minAngles, 3) ||
				!G2_SaveFinite(bone.maxAngles, 3) || !G2_SaveFinite(bone.currentAngles, 3) ||
				!G2_SaveFinite(bone.anglesOffset, 3) || !G2_SaveFinite(bone.positionOffset, 3) ||
				!G2_SaveFinite(bone.velocityRoot, 3) || !G2_SaveFinite(bone.epVelocity, 3) ||
				!G2_SaveFinite(bone.ikPosition, 3) || !G2_SaveFinite(bone.overGoalSpot, 3) ||
				!std::isfinite(bone.radius) || bone.radius < 0 || !std::isfinite(bone.weight) ||
				!std::isfinite(bone.ikSpeed) || !std::isfinite(bone.epGravFactor) ||
				!std::isfinite(bone.offsetRotation) || !std::isfinite(bone.overGradSpeed) ||
				!G2_SaveFinite(&bone.ragOverrideMatrix.matrix[0][0], 12))
				return "physics state";
			if (bone.parentBoneIndex >= 0)
			{
				const boneInfo_t &parent = model.mBlist[bone.parentBoneIndex];
				if (parent.boneNumber < 0 || parent.boneNumber >= limits.bones ||
					parent.ragIndex < 0 || parent.ragIndex >= 256)
					return "physics parent";
			}
		}
	}

	for (size_t i = 0; i < model.mBltlist.size(); ++i)
	{
		const boltInfo_t &bolt = model.mBltlist[i];
		if (bolt.boneNumber < -1 || bolt.boneNumber >= limits.bones ||
			bolt.surfaceNumber < -1 || bolt.boltUsed < 0 || bolt.boltUsed == 0x7fffffff)
			return "bolt reference";
		if (bolt.boneNumber >= 0 && bolt.surfaceNumber >= 0)
			return "ambiguous bolt";
		if (bolt.surfaceNumber < 0) continue;
		if (bolt.surfaceType == G2SURFACEFLAG_GENERATED)
		{
			if ((size_t)bolt.surfaceNumber >= model.mSlist.size() ||
				model.mSlist[bolt.surfaceNumber].surface != 10000 ||
				model.mSlist[bolt.surfaceNumber].offFlags != G2SURFACEFLAG_GENERATED)
				return "generated bolt";
		}
		else if (bolt.surfaceType != 0 || bolt.surfaceNumber >= limits.surfaces ||
			limits.surface(limits.model, bolt.surfaceNumber, 0).vertices < 3)
			return "surface bolt";
	}
	return nullptr;
}

template<class Models>
static inline const char *G2_ValidateSavedModelLinks(const Models &models)
{
	for (size_t i = 0; i < (size_t)models.size(); ++i)
	{
		if (models[i].mModelindex == -1) continue;
		int at = (int)i;
		for (size_t depth = 0; ; ++depth)
		{
			const int link = models[at].mModelBoltLink;
			if (link == -1) break;
			if (link < 0 || (unsigned)link >> ENTITY_SHIFT)
				return "model attachment encoding";
			const int parent = (link >> MODEL_SHIFT) & MODEL_AND;
			const int bolt = (link >> BOLT_SHIFT) & BOLT_AND;
			if (parent >= models.size() || models[parent].mModelindex == -1 ||
				(size_t)bolt >= models[parent].mBltlist.size())
				return "model attachment";
			if (models[parent].mBltlist[bolt].boneNumber == -1 &&
				models[parent].mBltlist[bolt].surfaceNumber == -1)
				return "removed attachment bolt";
			if (parent == (int)i || depth >= (size_t)models.size())
				return "model attachment cycle";
			at = parent;
		}
	}
	return nullptr;
}
