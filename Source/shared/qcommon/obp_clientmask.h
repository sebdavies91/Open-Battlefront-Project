#pragma once

#include "obp_limits.h"

#if defined(_MSC_VER) && !defined(__cplusplus)
#define OBP_MASK_INLINE static __inline
#else
#define OBP_MASK_INLINE static inline
#endif

/* Network fields are 32-bit ints. Shift an unsigned value, including bit 31. */
OBP_MASK_INLINE int OBP_ClientMaskContains(const int *words, int client)
{
	return (unsigned)client < OBP_MAX_CLIENTS &&
		((unsigned)words[client / 32] & (1u << (client % 32))) != 0;
}

OBP_MASK_INLINE void OBP_ClientMaskSet(int *words, int client)
{
	if ((unsigned)client < OBP_MAX_CLIENTS)
		words[client / 32] |= 1u << (client % 32);
}

OBP_MASK_INLINE void OBP_ClientMaskClear(int *words, int client)
{
	if ((unsigned)client < OBP_MAX_CLIENTS)
		words[client / 32] &= ~(1u << (client % 32));
}

#undef OBP_MASK_INLINE
