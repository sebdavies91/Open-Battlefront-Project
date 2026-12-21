// Included after the renderer-specific tr_local.h.
#pragma once

// A simple, additive material reads each primitive's colour from the vertices.
// Exclude animated or entity-dependent stages and all model-space geometry.
static inline bool R_IsBatchableFxStage(const shaderStage_t &stage)
{
	const auto blend = stage.stateBits & (GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS);
	return (blend == (GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE) ||
		blend == (GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE)) &&
		!(stage.stateBits & GLS_DEPTHMASK_TRUE) &&
		(stage.rgbGen == CGEN_VERTEX || stage.rgbGen == CGEN_EXACT_VERTEX) &&
		(stage.alphaGen == AGEN_VERTEX || stage.alphaGen == AGEN_IDENTITY || stage.alphaGen == AGEN_SKIP) &&
		stage.bundle[0].tcGen == TCGEN_TEXTURE && !stage.bundle[0].numTexMods &&
		stage.bundle[0].numImageAnimations <= 1 && !stage.bundle[0].isVideoMap;
}

static inline bool RB_IsWorldFx(int number)
{
	if (number < 0 || number >= backEnd.refdef.num_entities || number == REFENTITYNUM_WORLD)
		return false;
	const refEntity_t &ent = backEnd.refdef.entities[number].e;
	return ent.renderfx == 0 && (ent.reType == RT_LINE || ent.reType == RT_SPRITE);
}

static inline bool RB_CanBatchFx(const shader_t *shader, int previous, int current)
{
	return shader->batchWorldFx && !shader->remappedShader &&
		RB_IsWorldFx(previous) && RB_IsWorldFx(current);
}
