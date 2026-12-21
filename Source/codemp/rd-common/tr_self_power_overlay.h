#ifndef TR_SELF_POWER_OVERLAY_H
#define TR_SELF_POWER_OVERLAY_H

#include "../../shared/obp_effect_visibility.h"

/* Preserve the shader's blend mode and authored color generators. Scale the
 * channel that actually controls opacity/brightness, once per output stage.
 * Never multiply both RGB and source alpha for a source-alpha blend. */
static inline void OBP_SelfPowerOverlayScales(unsigned int stateBits,
	float *rgbScale, float *alphaScale)
{
	const unsigned int blend = stateBits & (GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS);
	*rgbScale = *alphaScale = 1.0f;
	if (blend == (GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA) ||
		blend == (GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE) ||
		blend == (GLS_SRCBLEND_ZERO | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA))
	{
		*alphaScale = OBP_SELF_POWER_OPACITY;
	}
	else if (blend == (GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE))
	{
		*rgbScale = OBP_SELF_POWER_OPACITY;
	}
	else if (blend == (GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA))
	{
		/* Premultiplied alpha: RGB is already multiplied by alpha in the art,
		 * and the GPU's source factor is ONE, so this is one attenuation. */
		*rgbScale = *alphaScale = OBP_SELF_POWER_OPACITY;
	}
}

#endif
