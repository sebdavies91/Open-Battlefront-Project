#ifndef OBP_PROJECTILE_VISIBILITY_H
#define OBP_PROJECTILE_VISIBILITY_H

/* Include after q_shared.h and bg_public.h in game, cgame and engine code.
 *
 * A linear energy bolt may be born and hit between two outgoing snapshots.
 * Its ordinary impact entity carries a bounded, already travelled segment so
 * a client that never drew that entity generation can show the missing shot.
 * This uses existing, fully networked fields; entityState_t and its wire layout
 * do not change:
 *   angles2  = start of the final collision segment (at most 256 units)
 *   pos.trBase = the authoritative impact endpoint, as before
 *   time     = server impact time
 *   time2    = the tag below
 *   userInt2 = existing campaign entity generation, left unchanged
 *
 * origin/origin2 remain available to Ghoul2 impact marks. userVec fields must
 * not carry coordinates: their existing network representation is one bit.
 * Damage, collision, event retention and projectile simulation are unchanged.
 */
/* Render-only launch ownership/hand in unused missile time2. The impact
 * receipt replaces this tag when the missile ceases to be a flying entity. */
#define OBP_MUZZLE_TAG 0x4f424000
#define OBP_MUZZLE_TAG_MASK 0xffffc000u
#define OBP_MUZZLE_OWNER_MASK 0x1fff
#define OBP_MUZZLE_LEFT 0x2000
#define OBP_BOLT_IMPACT_TRACE_TAG 0x4f425031
#define OBP_BOLT_IMPACT_MAX_LENGTH 256.0f
#define OBP_BOLT_IMPACT_LIFETIME_MSEC 50

static qboolean OBP_IsOrdinaryEnergyBolt(const entityState_t *es)
{
	if (!es || (es->eFlags & (EF_NODRAW | EF_JETPACK_ACTIVE | EF_MISSILE_STICK)))
		return qfalse;

	switch (es->weapon)
	{
	case WP_BRYAR_PISTOL:
	case WP_BLASTER:
	case WP_BOWCASTER:
	case WP_BRYAR_OLD:
	case WP_EMPLACED_GUN:
	case WP_TURRET:
		return qtrue;
	case WP_DISRUPTOR:
		/* R209: only PSG has a new travelling sniper bolt. */
		return (es->eFlags2 & EF2_WP_OPTION_6) ? qtrue : qfalse;
	case WP_REPEATER:
		return (es->eFlags & EF_ALT_FIRING) ? qfalse : qtrue;
	default:
		return qfalse;
	}
}

/* R193: keep readable cores for these effect-only projectiles as well.  This
 * is deliberately separate from ordinary gunfire: their authored ion/Force
 * trails, impacts and sounds must not enter the ordinary cosmetic budget.
 * Fire, gas and ice streams and DEMP2's expanding alternate pulse keep their
 * own presentation; they are not linear energy-bolt replacements. */
static qboolean OBP_HasProtectedProjectileCore(const entityState_t *es)
{
	if (OBP_IsOrdinaryEnergyBolt(es))
		return qtrue;
	if (!es || (es->eFlags & (EF_NODRAW | EF_JETPACK_ACTIVE | EF_MISSILE_STICK | EF_ALT_FIRING)))
		return qfalse;

	switch (es->weapon)
	{
	case WP_CONCUSSION:
	case WP_STUN_BATON: /* flying Force Destruction, not a melee swing */
		return qtrue;
	case WP_DEMP2:
		/* The highest option bit determines the registered trail. */
		return (es->eFlags2 & (EF2_WP_OPTION_4 | EF2_WP_OPTION_5 | EF2_WP_OPTION_6)) ? qfalse : qtrue;
	default:
		return qfalse;
	}
}

static qboolean OBP_IsEnergyBoltImpactReceipt(const entityState_t *es)
{
	int event;

	if (!es || es->eType != ET_GENERAL || es->pos.trType != TR_STATIONARY ||
		es->time2 != OBP_BOLT_IMPACT_TRACE_TAG || es->time < 0 ||
		es->userInt2 <= 0 || !OBP_HasProtectedProjectileCore(es))
		return qfalse;

	event = es->event & ~EV_EVENT_BITS;
	return (event == EV_MISSILE_HIT || event == EV_MISSILE_MISS ||
		event == EV_MISSILE_MISS_METAL) ? qtrue : qfalse;
}

#endif
