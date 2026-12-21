/*
 * Campaign map entities, adapted from Raven/OpenJK single-player g_misc.cpp,
 * g_misc_model.cpp and g_fx.cpp (GNU GPL version 2 or later).
 * All entry points are restricted to the cooperative campaign family.
 */
#include "g_local.h"
#include "../ghoul2/g2.h"

extern void SP_NPC_Vehicle(gentity_t *ent);
extern void misc_model_breakable_die(gentity_t *, gentity_t *, gentity_t *, int, int);
extern void CacheChunkEffects(material_t material);
extern void G_PlayDoorSound(gentity_t *ent, int type);
extern void G_PlayDoorLoopSound(gentity_t *ent);

static qboolean CampaignLivingHuman(const gentity_t *ent)
{
	return ent && ent->inuse && ent->client && !ent->NPC &&
		ent->s.number >= 0 && ent->s.number < level.maxclients &&
		!(ent->r.svFlags & SVF_BOT) && ent->health > 0 &&
		ent->client->pers.connected == CON_CONNECTED &&
		ent->client->sess.sessionTeam != TEAM_SPECTATOR;
}

static void CampaignBounds(gentity_t *ent, const char *mins, const char *maxs)
{
	G_SpawnVector("mins", mins, ent->r.mins);
	G_SpawnVector("maxs", maxs, ent->r.maxs);
	G_SetOrigin(ent, ent->s.origin);
	G_SetAngles(ent, ent->s.angles);
}

static qboolean CampaignGhoulModel(gentity_t *ent, const char *model, int radius)
{
	float scale;
	if (!model || !*model) return qfalse;
	ent->s.modelindex = G_ModelIndex((char *)model);
	ent->s.modelGhoul2 = 1;
	ent->s.g2radius = radius;
	trap_G2API_InitGhoul2Model(&ent->ghoul2, model, 0, 0, 0, 0, 0);
	if (!ent->ghoul2) {
		G_Printf("Campaign: unavailable Ghoul2 model %s\n", model);
		return qfalse;
	}
	G_SpawnFloat("modelscale", "1", &scale);
	if (!isfinite(scale) || scale <= 0 || scale > 16) scale = 1;
	VectorSet(ent->modelScale, scale, scale, scale);
	ent->s.iModelScale = (int)(100 * scale);
	return qtrue;
}

static void CampaignJabbaUse(gentity_t *ent, gentity_t *other, gentity_t *activator)
{
	qboolean extending;
	if (ent->flags & FL_INACTIVE) return;
	G_ActivateBehavior(ent, BSET_USE);
	extending = !(ent->spawnflags & 1);
	ent->spawnflags ^= 1;
	ent->s.eFlags |= EF_G2ANIMATING;
	ent->s.torsoAnim = extending ? 0 : 15;
	ent->s.legsAnim = extending ? 15 : 0;
	ent->s.torsoFlip = !ent->s.torsoFlip;
	ent->s.speed = extending ? 1.5f : -1.5f;
	// Clients derive reverse playback from the descending frame range.
	trap_G2API_SetBoneAnim(ent->ghoul2, 0, "model_root", ent->s.torsoAnim,
		ent->s.legsAnim, BONE_ANIM_OVERRIDE_FREEZE, ent->s.speed,
		level.time, -1, 0);
}

static void CampaignWelderThink(gentity_t *ent)
{
	mdxaBone_t matrix;
	vec3_t point, direction, angles;
	ent->nextthink = level.time + 200;
	if ((ent->flags & FL_INACTIVE) || !ent->ghoul2 || ent->genericValue3 < 0) return;
	trap_G2API_GetBoltMatrix(ent->ghoul2, 0, ent->genericValue3, &matrix,
		ent->r.currentAngles, ent->r.currentOrigin, level.time, NULL, ent->modelScale);
	BG_GiveMeVectorFromMatrix(&matrix, ORIGIN, point);
	VectorSubtract(ent->r.currentOrigin, point, direction);
	vectoangles(direction, angles);
	G_Sound(ent, CHAN_AUTO, ent->noise_index);
	G_PlayEffectID(ent->genericValue1, point, angles);
	G_RadiusDamage(point, ent, 10, 45, ent, ent, MOD_UNKNOWN);
}

static void CampaignWelderUse(gentity_t *ent, gentity_t *other, gentity_t *activator)
{
	if (ent->flags & FL_INACTIVE) return;
	G_ActivateBehavior(ent, BSET_USE);
	ent->spawnflags ^= 1;
	ent->nextthink = (ent->spawnflags & 1) ? 0 : level.time + FRAMETIME;
}

static void CampaignCargoDie(gentity_t *ent, gentity_t *inflictor,
	gentity_t *attacker, int damage, int mod)
{
	// Retain OBP's map-item policy: destroying scenery must not change the
	// selected loadout by manufacturing SP equipment or inventory items.
	ent->spawnflags = 8; // native cargo has no damaged model and stops blocking
	misc_model_breakable_die(ent, inflictor ? inflictor : ent, attacker, damage, mod);
}

static void CampaignHolocronTouch(gentity_t *ent, gentity_t *other, trace_t *trace)
{
	if (!CampaignLivingHuman(other) || !ent->touch || (ent->flags & FL_INACTIVE)) return;
	// These are authored trial milestones. Force ranks remain owned by the
	// confirmed OBP profile, just as scripted weapon/Force grants do.
	ent->touch = NULL;
	ent->r.contents = 0;
	ent->s.eFlags |= EF_NODRAW;
	trap_LinkEntity(ent);
	G_Sound(other, CHAN_AUTO, G_SoundIndex("sound/weapons/force/holocron.wav"));
	G_ActivateBehavior(ent, BSET_USE);
	G_UseTargets(ent, other);
	ent->think = G_FreeEntity;
	ent->nextthink = level.time + FRAMETIME;
}

static int CampaignHolocronPower(const char *name)
{
	static const struct { const char *name; int power; } powers[] = {
		{"holocron_force_heal", FP_HEAL}, {"holocron_force_levitation", FP_LEVITATION},
		{"holocron_force_speed", FP_SPEED}, {"holocron_force_push", FP_PUSH},
		{"holocron_force_pull", FP_PULL}, {"holocron_force_telepathy", FP_TELEPATHY},
		{"holocron_force_grip", FP_GRIP}, {"holocron_force_lightning", FP_LIGHTNING},
		{"holocron_force_lightining", FP_LIGHTNING}, {"holocron_force_saberthrow", FP_SABERTHROW}
	};
	int i;
	for (i = 0; i < (int)(sizeof(powers)/sizeof(powers[0])); ++i)
		if (!strcmp(name, powers[i].name)) return powers[i].power;
	return -1;
}

static void CampaignBeamThink(gentity_t *ent)
{
	trace_t trace;
	vec3_t end, direction, angles;
	int delay;
	if (ent->flags & FL_INACTIVE) {
		ent->nextthink = level.time + FRAMETIME;
		ent->s.eFlags |= EF_NODRAW;
		return;
	}
	if (ent->enemy && ent->enemy->inuse && ent->enemy->targetname &&
		!Q_stricmp(ent->enemy->targetname, ent->target))
		VectorCopy(ent->enemy->r.currentOrigin, ent->pos1);
	VectorSubtract(ent->pos1, ent->r.currentOrigin, direction);
	VectorNormalize(direction);
	trap_Trace(&trace, ent->r.currentOrigin, NULL, NULL, ent->pos1,
		ent->s.number, MASK_SHOT);
	VectorCopy((ent->spawnflags & 2) ? ent->pos1 : trace.endpos, end);
	if (trace.fraction < 1 && trace.entityNum >= 0 && trace.entityNum < ENTITYNUM_WORLD &&
		g_entities[trace.entityNum].takedamage && ent->damage > 0)
		G_Damage(&g_entities[trace.entityNum], ent, ent->activator, direction,
			trace.endpos, ent->damage, (ent->spawnflags & 4) ? DAMAGE_NO_KNOCKBACK : 0, MOD_UNKNOWN);
	VectorCopy(end, ent->s.origin2);
	ent->s.eFlags &= ~EF_NODRAW;
	// An end time lets the client stop the beam between intermittent pulses.
	ent->s.time = level.time + FRAMETIME;
	if (!(ent->spawnflags & 16) && ent->genericValue2 > 0 && trace.fraction < 1) {
		vectoangles(trace.plane.normal, angles);
		G_PlayEffectID(ent->genericValue2, end, angles);
	}
	trap_LinkEntity(ent);
	if ((ent->spawnflags & 8) || ent->wait < 0) {
		ent->nextthink = 0;
		if (ent->wait < 0) ent->use = NULL;
		return;
	}
	delay = (int)ent->wait + Q_irand(-(int)ent->random, (int)ent->random);
	if (delay < FRAMETIME) delay = FRAMETIME;
	ent->nextthink = level.time + delay;
}

static void CampaignBeamUse(gentity_t *ent, gentity_t *other, gentity_t *activator)
{
	if (ent->flags & FL_INACTIVE) return;
	G_ActivateBehavior(ent, BSET_USE);
	ent->activator = activator ? activator : ent;
	if (ent->spawnflags & 8) CampaignBeamThink(ent);
	else if (ent->nextthink > 0) {
		ent->nextthink = 0;
		ent->s.eFlags |= EF_NODRAW;
		trap_LinkEntity(ent);
	} else {
		ent->think = CampaignBeamThink;
		ent->nextthink = level.time + FRAMETIME;
	}
}

static void CampaignBeamLink(gentity_t *ent)
{
	gentity_t *target = ent->target ? G_Find(NULL, FOFS(targetname), ent->target) : NULL;
	if (!target) {
		G_Printf("Campaign: fx_target_beam has missing target %s\n", ent->target ? ent->target : "");
		G_FreeEntity(ent);
		return;
	}
	VectorCopy(target->r.currentOrigin, ent->pos1);
	ent->enemy = target;
	ent->use = CampaignBeamUse;
	ent->think = CampaignBeamThink;
	if (!(ent->spawnflags & (1|8))) ent->nextthink = level.time + FRAMETIME;
	else ent->nextthink = 0;
}

static void CampaignTrailThink(gentity_t *ent)
{
	trace_t trace;
	vec3_t point, angles;
	BG_EvaluateTrajectory(&ent->s.pos, level.time, point);
	trap_Trace(&trace, ent->r.currentOrigin, NULL, NULL, point, ent->r.ownerNum, MASK_SHOT);
	if (trace.fraction < 1) {
		if (!(trace.surfaceFlags & SURF_NOIMPACT)) {
			if (ent->splashDamage > 0 && ent->splashRadius > 0)
				G_RadiusDamage(trace.endpos, ent->activator, ent->splashDamage,
					ent->splashRadius, ent, ent, MOD_UNKNOWN);
			if (ent->genericValue2 > 0) {
				vectoangles(trace.plane.normal, angles);
				G_PlayEffectID(ent->genericValue2, trace.endpos, angles);
			}
			G_PlayDoorSound(ent, 2);
		}
		// Retain the end-sound event until the next snapshot.
		ent->s.loopSound = 0;
		ent->s.eFlags |= EF_NODRAW;
		ent->s.pos.trType = TR_STATIONARY;
		VectorCopy(trace.endpos, ent->s.pos.trBase);
		VectorCopy(trace.endpos, ent->r.currentOrigin);
		ent->think = G_FreeEntity;
		ent->nextthink = level.time + FRAMETIME;
		trap_LinkEntity(ent);
		return;
	}
	if (ent->damage > 0 && ent->radius > 0)
		G_RadiusDamage(point, ent->activator, ent->damage, ent->radius, ent, ent, MOD_UNKNOWN);
	vectoangles(ent->s.pos.trDelta, angles);
	G_PlayEffectID(ent->genericValue1, point, angles);
	VectorCopy(point, ent->r.currentOrigin);
	ent->nextthink = level.time + 50;
	trap_LinkEntity(ent);
}

static void CampaignTrailUse(gentity_t *ent, gentity_t *other, gentity_t *activator)
{
	gentity_t *trail;
	if (ent->flags & FL_INACTIVE) return;
	G_ActivateBehavior(ent, BSET_USE);
	trail = G_Spawn();
	trail->classname = "campaign_explosion_trail";
	trail->think = CampaignTrailThink;
	trail->nextthink = level.time + 50;
	// General entities are advanced by this swept trace, never mover pushing.
	trail->s.eType = ET_GENERAL;
	trail->s.modelindex = ent->s.modelindex2;
	trail->r.ownerNum = ent->s.number;
	trail->activator = activator ? activator : ent;
	G_SetOrigin(trail, ent->r.currentOrigin);
	G_SetAngles(trail, ent->s.angles);
	trail->s.pos.trType = (ent->spawnflags & 1) ? TR_GRAVITY : TR_LINEAR;
	trail->s.pos.trTime = level.time;
	VectorScale(ent->movedir, ent->speed, trail->s.pos.trDelta);
	trail->radius = ent->radius;
	trail->damage = ent->damage;
	trail->splashDamage = ent->splashDamage;
	trail->splashRadius = ent->splashRadius;
	trail->genericValue1 = ent->genericValue1;
	trail->genericValue2 = ent->genericValue2;
	trail->soundSet = ent->soundSet;
	G_PlayDoorSound(trail, 0);
	G_PlayDoorLoopSound(trail);
	trap_LinkEntity(trail);
}

static void CampaignTrailLink(gentity_t *ent)
{
	gentity_t *target;
	if (ent->target) {
		target = G_Find(NULL, FOFS(targetname), ent->target);
		if (!target) { G_FreeEntity(ent); return; }
		VectorSubtract(target->r.currentOrigin, ent->r.currentOrigin, ent->movedir);
		VectorNormalize(ent->movedir);
	} else AngleVectors(ent->s.angles, ent->movedir, NULL, NULL);
	ent->use = CampaignTrailUse;
	ent->nextthink = 0;
}

qboolean G_CampaignEntitySpawn(gentity_t *ent)
{
	int power;
	char *effect;
	if (!BG_IsCooperativeGametype(g_gametype.integer) || !ent || !ent->classname) return qfalse;
	if (!strcmp(ent->classname, "misc_atst_drivable")) {
		// Use OBP's ordinary map vehicle implementation; the confirmed player
		// profile stays on the pilot and this is never an owned special character.
		ent->classname = "NPC_Vehicle";
		ent->NPC_type = "atst";
		SP_NPC_Vehicle(ent);
		return qtrue;
	}
	if (!strcmp(ent->classname, "misc_model_ghoul")) {
		CampaignBounds(ent, "-16 -16 -16", "16 16 16");
		if (!CampaignGhoulModel(ent, ent->model, 50)) { G_FreeEntity(ent); return qtrue; }
	} else if (!strcmp(ent->classname, "misc_model_jabba_cam")) {
		CampaignBounds(ent, "-60 -8 0", "60 8 16");
		if (!CampaignGhoulModel(ent, "models/map_objects/nar_shaddar/jabacam/jabacam.glm", 150))
			{ G_FreeEntity(ent); return qtrue; }
		ent->use = CampaignJabbaUse;
		if (ent->spawnflags & 1) {
			ent->s.eFlags |= EF_G2ANIMATING;
			ent->s.torsoAnim = 0;
			ent->s.legsAnim = 15;
			ent->s.torsoFlip = 1;
			ent->s.speed = 0.6f;
			trap_G2API_SetBoneAnim(ent->ghoul2, 0, "model_root", 0, 15,
				BONE_ANIM_OVERRIDE_FREEZE, 0.6f, level.time, -1, 0);
		}
	} else if (!strcmp(ent->classname, "misc_model_welder")) {
		CampaignBounds(ent, "336 -16 0", "368 16 32");
		if (!CampaignGhoulModel(ent, "models/map_objects/cairn/welder.glm", 400))
			{ G_FreeEntity(ent); return qtrue; }
		ent->genericValue3 = trap_G2API_AddBolt(ent->ghoul2, 0, "*flash");
		ent->genericValue1 = G_EffectIndex("sparks/blueWeldSparks");
		ent->noise_index = G_SoundIndex("sound/movers/objects/welding.wav");
		ent->use = CampaignWelderUse;
		ent->think = CampaignWelderThink;
		ent->nextthink = (ent->spawnflags & 1) ? 0 : level.time + 1000;
	} else if (!strcmp(ent->classname, "misc_model_cargo_small")) {
		CampaignBounds(ent, "-22 -21 0", "21 21 73");
		ent->s.modelindex = G_ModelIndex("models/map_objects/kejim/cargo_small.md3");
		ent->r.contents = CONTENTS_SOLID|CONTENTS_OPAQUE|CONTENTS_BODY|CONTENTS_MONSTERCLIP|CONTENTS_BOTCLIP;
		G_SpawnInt("health", "25", &ent->health);
		G_SpawnInt("splashRadius", "96", &ent->splashRadius);
		G_SpawnInt("splashDamage", "1", &ent->splashDamage);
		ent->takedamage = qtrue;
		ent->flags |= FL_DMG_BY_HEAVY_WEAP_ONLY;
		ent->material = MAT_CRATE1;
		ent->radius = 1.5f;
		ent->die = CampaignCargoDie;
		CacheChunkEffects(ent->material);
		G_SoundIndex("sound/weapons/explosions/cargoexplode.wav");
	} else if ((power = CampaignHolocronPower(ent->classname)) >= 0) {
		CampaignBounds(ent, "-8 -8 0", "8 8 16");
		ent->s.eType = ET_HOLOCRON;
		ent->s.modelindex = -128 + power;
		ent->s.trickedentindex[2] = 3;
		ent->r.contents = CONTENTS_TRIGGER;
		ent->touch = CampaignHolocronTouch;
		G_SoundIndex("sound/weapons/force/holocron.wav");
	} else if (!strcmp(ent->classname, "fx_target_beam")) {
		CampaignBounds(ent, "-8 -8 -8", "8 8 8");
		G_SpawnInt("damage", "0", &ent->damage);
		G_SpawnFloat("wait", "0.1", &ent->wait);
		G_SpawnFloat("random", "0", &ent->random);
		ent->wait *= 1000;
		ent->random = fminf(fabsf(ent->random * 1000), 60000);
		G_SpawnString("fxFile", "env/targ_beam", &effect);
		ent->genericValue1 = G_EffectIndex(effect);
		G_SpawnString("fxFile2", "env/targ_beam_impact", &effect);
		ent->genericValue2 = G_EffectIndex(effect);
		ent->s.eType = ET_BEAM;
		ent->s.eFlags |= EF_NODRAW;
		ent->s.time2 = ent->genericValue1;
		ent->activator = ent;
		ent->think = CampaignBeamLink;
		ent->nextthink = level.time + FRAMETIME;
	} else if (!strcmp(ent->classname, "fx_explosion_trail")) {
		if (!ent->targetname) { G_FreeEntity(ent); return qtrue; }
		CampaignBounds(ent, "-8 -8 -8", "8 8 8");
		G_SpawnString("fxFile", "env/exp_trail_comp", &effect);
		ent->genericValue1 = G_EffectIndex(effect);
		G_SpawnString("fxFile2", "", &effect);
		if (*effect) ent->genericValue2 = G_EffectIndex(effect);
		G_SpawnInt("damage", "128", &ent->damage);
		G_SpawnFloat("radius", "128", &ent->radius);
		G_SpawnFloat("speed", "350", &ent->speed);
		if (ent->model) ent->s.modelindex2 = G_ModelIndex(ent->model);
		ent->r.svFlags |= SVF_NOCLIENT;
		ent->think = CampaignTrailLink;
		ent->nextthink = level.time + FRAMETIME;
	} else if (!strcmp(ent->classname, "fx_cloudlayer")) {
		CampaignBounds(ent, "-200 -200 -200", "200 200 200");
		G_SpawnFloat("radius", "2048", &ent->s.angles2[0]);
		G_SpawnFloat("random", "128", &ent->s.angles2[1]);
		G_SpawnFloat("wait", "0", &ent->s.angles2[2]);
		if (!isfinite(ent->s.angles2[0]) || ent->s.angles2[0] < 1 || ent->s.angles2[0] > 65536)
			ent->s.angles2[0] = 2048;
		if (!isfinite(ent->s.angles2[1]) || ent->s.angles2[1] < 0 || ent->s.angles2[1] >= ent->s.angles2[0])
			ent->s.angles2[1] = fminf(128, ent->s.angles2[0] * 0.5f);
		if (!isfinite(ent->s.angles2[2]) || fabsf(ent->s.angles2[2]) > 64) ent->s.angles2[2] = 0;
		ent->s.generic1 = ent->spawnflags & 3;
		ent->s.eType = ET_CAMPAIGN_CLOUD;
		ent->r.svFlags |= SVF_BROADCAST;
		G_EffectIndex("world/haze_cache");
	} else if (!strcmp(ent->classname, "fx_wind")) {
		vec3_t wind;
		if (ent->spawnflags & 1) G_EffectIndex("*wind");
		if (ent->spawnflags & 2) {
			AngleVectors(ent->s.angles, wind, NULL, NULL);
			G_SpawnFloat("speed", "500", &ent->speed);
			VectorScale(wind, ent->speed, wind);
			G_EffectIndex(va("*constantwind ( %f %f %f )", wind[0], wind[1], wind[2]));
		}
		if (ent->spawnflags & 4) G_EffectIndex("*gustingwind");
		if (ent->spawnflags & 8) G_EffectIndex("*swirlingwind");
		if (ent->spawnflags & 32) G_EffectIndex("*fog");
		if (ent->spawnflags & 64) G_EffectIndex("*light_fog");
		G_FreeEntity(ent);
		return qtrue;
	} else return qfalse;
	trap_LinkEntity(ent);
	return qtrue;
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_campaign_entities
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_campaign_entities
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
