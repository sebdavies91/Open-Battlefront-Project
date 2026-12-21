// Included after the renderer-specific tr_local.h.
#pragma once

// Core bolts have their own engine-created material, so they can be identified
// without expanding refEntity_t or assigning a network/API flag.
static inline bool R_IsProtectedProjectileCore(const refEntity_t &ent)
{
	if (ent.reType != RT_LINE) return false;
	const shader_t *material = R_GetShaderByHandle(ent.customShader);
	return material && !strcmp(material->name, "*obp_projectile_core");
}

struct R_RefEntityAdmission {
	int slot;
	bool core, important, cosmetic;
};

// This is renderer-private, bounded scratch state; it owns no rendered objects.
// A core for every entity slot (live flight or retained receipt) is reserved in the
// allocation. Actors/models share the ordinary budget with effects, but may
// replace an earlier cosmetic in the current, not-yet-rendered scene. Never
// overwrite an earlier scene: backend commands can still reference its slots.
class R_ProtectedCoreQueue {
	int coreCount, importantCount, cosmeticCount, importantSlotCount, sceneStart;
	int cosmeticSlots[MAX_REFENTITIES];
	int importantSlots[MAX_REFENTITIES];
public:
	R_ProtectedCoreQueue() { Reset(); }
	void Reset() { coreCount = importantCount = cosmeticCount = importantSlotCount = sceneStart = 0; }

	R_RefEntityAdmission Plan(const refEntity_t &ent, int count, int firstSceneEntity)
	{
		if (sceneStart != firstSceneEntity) {
			sceneStart = firstSceneEntity;
			cosmeticCount = importantSlotCount = 0;
		}
		R_RefEntityAdmission admission;
		admission.slot = -1;
		admission.core = R_IsProtectedProjectileCore(ent);
		admission.important = !admission.core && ent.reType != RT_MODEL &&
			ent.reType != RT_PORTALSURFACE && (ent.renderfx & RF_OBP_IMPORTANT_FX) != 0;
		admission.cosmetic = !admission.core && !admission.important && ent.reType != RT_MODEL && ent.reType != RT_PORTALSURFACE;
		const int coreReserve = OBP_MAX_GENTITIES < MAX_REFENTITIES ? OBP_MAX_GENTITIES : MAX_REFENTITIES;
        // R193: eight active Force/item visuals per 512 actors receive their
        // own minimum headroom. The existing per-entity bolt reserve stays
        // intact. Actors can displace decoration or excess important FX,
        // never the reserved 4096 important references or already drawn scenes.
        const int remaining = MAX_REFENTITIES - coreReserve;
        const int importantReserve = remaining < 4096 ? remaining : 4096;
        const int ordinaryLimit = remaining - importantReserve;
        const bool available = admission.core ||
            (admission.important ? count - coreCount < remaining :
             count - coreCount - importantCount < ordinaryLimit);
        if (count < MAX_REFENTITIES && available) {
            admission.slot = count;
        } else if (!admission.cosmetic && cosmeticCount > 0) {
            admission.slot = cosmeticSlots[cosmeticCount - 1];
        } else if (!admission.cosmetic && !admission.important &&
                   importantCount > importantReserve && importantSlotCount > 0) {
            admission.slot = importantSlots[importantSlotCount - 1];
        }
		return admission;
	}

	// Call only after all entity validation succeeded, including Ghoul2. A
	// rejected model must not consume a reserved slot or a replacement victim.
	void Commit(const R_RefEntityAdmission &admission, int count)
	{
        if (admission.slot < count) {
            if (cosmeticCount > 0 && cosmeticSlots[cosmeticCount - 1] == admission.slot) {
                --cosmeticCount;
            } else {
                assert(importantSlotCount > 0 && importantSlots[importantSlotCount - 1] == admission.slot);
                --importantSlotCount;
                --importantCount;
            }
        }
		if (admission.core) ++coreCount;
		if (admission.important) { ++importantCount; importantSlots[importantSlotCount++] = admission.slot; }
		if (admission.cosmetic) cosmeticSlots[cosmeticCount++] = admission.slot;
	}
};
