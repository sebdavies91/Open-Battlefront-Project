#pragma once

/*
 * Open Battlefront Project network-facing capacity settings.
 * Keep these values shared by the engine and all multiplayer modules.
 */
#define OBP_PROTOCOL_VERSION 47

/* P47/R166 expands the snapshot_t entity array to cover the existing 8192
 * server entity slots for 128 bots and 384 squad NPCs. The entity delta fields
 * and 13-bit IDs are unchanged, but older clients truncate large snapshots
 * and older cgame modules have a smaller snapshot_t ABI. Reject both at their
 * existing compatibility gates; rebuild the engine and every module together.
 *
 * P46/R165 add isolated Outcast cinematic animation IDs to the shared tables.
 * Their wire width is unchanged, but older clients cannot interpret the new
 * IDs. Bump the protocol as well as the local module revision so incompatible
 * remote clients are rejected before receiving actor animation snapshots.
 * P45 added a full-width entity lifetime field for campaign actor presentation. */
/* R167 binds the authoritative saved-profile command and live pre-Join flow
 * across the native server, game, cgame and UI. Reject older local modules
 * that silently ignore the revised checkpoint notification or pause the world.
 * This local Single Player contract does not alter the network protocol. */
/* R168 binds explicit failed/completed mission menus and their authoritative
 * choices across game, cgame and UI. Reject older local modules that cannot
 * present or validate the result menu. Snapshot/entity wire layouts stay P47. */
/* R169 pairs the engine's saved Korriban possession-entry guard with the
 * game's damage-free scripted removal. Rebuild the engine and local modules
 * together so installing only a game DLL cannot leave the old scene entry
 * in use. Network layouts and the native-save schema are unchanged. */
/* R170 pairs monster attachment/attack repair and campaign script lifecycle
 * fixes with the client's mouth-bolted acid effect. Rebuild the engine and
 * local game/cgame/UI modules together; the P47 wire layout is unchanged. */
/* R171 binds restored campaign trigger semantics and the creature movement
 * contact/pursuit update to one rebuilt set of engine/game/cgame/UI modules.
 * Network snapshots and protocol P47 are unchanged. */
/* R172 pairs skill-gated bot/NPC ordnance and Force Destruction corrections
 * in the matching engine/game/cgame/UI set. Wire layout remains P47. */
/* R173 pairs Boba's ledge pursuit and restored SP mission interactions with
 * client-controlled turret views. Rebuild matching engine/game/cgame/UI;
 * network snapshots remain P47 and campaign team/menu choices are unchanged. */
/* R174 pairs campaign actor readiness and script-path repairs with SP result
 * choices, automatic Cooperative completion and escape respawn preservation.
 * Rebuild matching engine/game/cgame/UI; snapshots remain P47 and campaign
 * team choices and runtime menu assets are unchanged. */
/* R175 pairs lift-approach clearance, squad navigation and supported NPC
 * avoidance with the reviewed mission-menu descriptions. Rebuild matching
 * engine/game/cgame/UI; the P47 wire layout and save structures are unchanged. */
/* R176 pairs supported bot-route reacquisition and owned squad fallback
 * with the existing campaign, crowd and bot-retention fixes. Rebuild matching
 * engine/game/cgame/UI; the P47 wire layout and save structures are unchanged. */
/* R177 pairs timed, goal-preserving alternate routes for stalled client bots
 * and owned squad followers with the retained campaign and crowd fixes.
 * Rebuild matching engine/game/cgame/UI; P47 and save layouts are unchanged. */
/* R178 pairs conservative firing traces, identical fixed-code packet writes
 * and repeated muzzle-work elimination. Rebuild
 * matching engine/game/cgame/UI; P47 and save layouts are unchanged. */
/* R193 pairs expanded projectile/Force/item protection, local renderer
 * admission, missing-material recovery, scheduler/audio scalability, precise
 * client frame pacing and occupied-enemy-vehicle targeting. Wire stays P47. */
/* R194 adds stationary vehicle definitions and matching game/cgame aim and movement.
 * Rebuild engine and all modules; the P47 network field layout is unchanged. */
#define OBP_MODULE_COMPATIBILITY_REVISION 194

/*
 * V38 raises the gameplay entity-number space from 2048 to 4096 after real
 * 64-client battles reached the previous 2046-normal-entity ceiling. The
 * allocator continues to preserve live missiles/deployables; the fix is real
 * headroom rather than destructive emergency recycling. Ghoul2 instance
 * capacity is raised in step with the entity table. Protocol 39 retains the
 * 12-bit entity references and full-width eFlags2 representation while widening
 * the isolated network sound-index family.
 * Package fingerprints are 64-bit FNV-1a values over canonical ZIP entry
 * metadata, excluding the two manifest files.
 */
#define OBP_PACKAGE_RELEASE 38
#define OBP_PACKAGE_MANIFEST_SCHEMA 1
#define OBP_ENGINE_PACKAGE_BASENAME "OBPS_Engine"
#define OBP_ASSETS_PACKAGE_BASENAME "OBPS_Assets"
#define OBP_ENGINE_PACKAGE_MANIFEST "obp_engine_package.manifest"
#define OBP_ASSETS_PACKAGE_MANIFEST "obp_assets_package.manifest"
#define OBP_PACKAGE_FINGERPRINT_HEX_CHARS 16
#define OBP_MAX_DOWNLOAD_LIST 32768

#define OBP_STRINGIFY_INNER(x) #x
#define OBP_STRINGIFY(x) OBP_STRINGIFY_INNER(x)

#define OBP_MODULE_COMPATIBILITY_SYMBOL "OBP_GetModuleCompatibility"
#define OBP_MODULE_COMPATIBILITY_SIGNATURE \
    "OBP/R" OBP_STRINGIFY(OBP_MODULE_COMPATIBILITY_REVISION) \
    "/P" OBP_STRINGIFY(OBP_PROTOCOL_VERSION) \
    "/C" OBP_STRINGIFY(OBP_MAX_CLIENTS) \
    "/E" OBP_STRINGIFY(OBP_MAX_GENTITIES) \
    "/EB" OBP_STRINGIFY(OBP_GENTITYNUM_BITS) \
    "/MD" OBP_STRINGIFY(OBP_MAX_MODELS) \
    "/M2B" OBP_STRINGIFY(OBP_MODELINDEX2_BITS) \
    "/SN" OBP_STRINGIFY(OBP_MAX_SOUNDS) \
    "/SB" OBP_STRINGIFY(OBP_SOUND_INDEX_BITS) \
    "/EV" OBP_STRINGIFY(OBP_EVENTPARM_BITS) \
    "/FX" OBP_STRINGIFY(OBP_MAX_FX) \
    "/CS" OBP_STRINGIFY(OBP_MAX_CONFIGSTRINGS) \
    "/GS" OBP_STRINGIFY(OBP_MAX_GAMESTATE_CHARS) \
    "/ML" OBP_STRINGIFY(OBP_MAX_MSGLEN) \
    "/SS" OBP_STRINGIFY(OBP_MAX_ENTITIES_IN_SNAPSHOT) \
    "/RC" OBP_STRINGIFY(OBP_MAX_RELIABLE_COMMANDS)

#define OBP_MAX_CLIENTS 128
#define OBP_DEFAULT_CLIENT_RATE 1500000
#define OBP_MAX_CLIENT_RATE 8000000

/* clientNum + 1 values need to represent 0..128. */
#define OBP_CLIENT_REFERENCE_BITS 8

/* Number of 32-bit words required to address every client slot. */
#define OBP_CLIENT_BITSET_WORDS ((OBP_MAX_CLIENTS + 31) / 32)

/* P43 network capacities. The two highest entity numbers are world and none. */
#define OBP_GENTITYNUM_BITS 13
#define OBP_MAX_GENTITIES 8192
#define OBP_MAX_CLIENTS_STRING OBP_STRINGIFY(OBP_MAX_CLIENTS)
#define OBP_MAX_GENTITIES_STRING OBP_STRINGIFY(OBP_MAX_GENTITIES)

#define OBP_MAX_MODELS 4096
#define OBP_MODEL_INDEX_BITS 12
/* modelindex2 also carries -1. */
#define OBP_MODELINDEX2_BITS 13
#define OBP_MAX_SOUNDS 2048
#define OBP_SOUND_INDEX_BITS 11
#define OBP_MAX_FX 2048
#define OBP_MAX_ICONS 128
#define OBP_MAX_G2BONES 128
#define OBP_BONE_INDEX_BITS 7
#define OBP_EVENTPARM_BITS OBP_GENTITYNUM_BITS

#define OBP_MAX_CONFIGSTRINGS 10240
#define OBP_MAX_GAMESTATE_CHARS 1048576
#define OBP_MAX_MSGLEN 4194304
/* Emergency capacity must cover all existing server entity slots. Soft
 * budgets below still keep scenery/FX out of ordinary dense snapshots. */
#define OBP_MAX_ENTITIES_IN_SNAPSHOT 8192
#define OBP_SNAPSHOT_SOFT_ENTITIES 2048
#define OBP_SNAPSHOT_LOCAL_SOFT_ENTITIES 3072
#define OBP_MAX_RELIABLE_COMMANDS 1024
/* R171: client-only history of received server commands.  This is deliberately
 * deeper than the wire/retransmit ring so cgame can survive long render/load
 * stalls without losing already-received reliable commands.  It is local
 * client state and does not change the network protocol or server per-client
 * memory. */
#define OBP_CLIENT_SERVER_COMMAND_HISTORY 32768

/* Local FX handles, simultaneous primitives, and renderer scene budgets. */
#define OBP_FX_MAX_EFFECT_TEMPLATES 4096
#define OBP_FX_MAX_ACTIVE_EFFECTS 32768
#define OBP_CG_MAX_LOCAL_ENTITIES 32768
#define OBP_CG_MAX_MARK_POLYS 4096
#define OBP_RENDER_MAX_LIGHTS 512
#define OBP_RENDER_MAX_REFENTITIES 32768
#define OBP_RENDER_MAX_MINI_ENTITIES 2048
#define OBP_RENDER_MAX_DECALS 1000
#define OBP_RENDER_MAX_POLYS 32768
#define OBP_RENDER_MAX_POLYVERTS 262144
#define OBP_RENDER_MAX_DRAWSURFS 262144

#define OBP_SOUND_MAX_CHANNELS 512
/* Four loop submissions per 512 actors, before identical samples are merged.
 * Physical mixer voices remain bounded separately; no network field changes. */
#define OBP_SOUND_MAX_LOOP_SOUNDS 2048
#define OBP_SOUND_MAX_SFX 20000
#define OBP_SOUND_LOOP_HASH 1024

/* R144: 128-actor simultaneous-gunfire scalability budgets.
 * These are process-local QoS limits, not wire-format fields.  They preserve
 * weapon simulation while preventing remote cosmetic work from monopolising a
 * client frame during pathological all-fire-at-once battles. */
#define OBP_GUNFIRE_MAX_WEAPON_VOICES_PER_ENTITY 1
#define OBP_GUNFIRE_STORM_EVENTS_PER_FRAME 48
#define OBP_GUNFIRE_SEVERE_EVENTS_PER_FRAME 80
#define OBP_GUNFIRE_EXTREME_EVENTS_PER_FRAME 112
#define OBP_GUNFIRE_MUZZLE_NEAR_DIST 1280.0f
#define OBP_GUNFIRE_MUZZLE_FAR_DIST 2560.0f
#define OBP_GUNFIRE_DLIGHT_DIST 1280.0f
#define OBP_GUNFIRE_SOUND_NEAR_DIST 1152.0f
#define OBP_GUNFIRE_SOUND_FAR_DIST 2800.0f
#define OBP_FX_SOFT_ACTIVE_EFFECTS 4096
#define OBP_FX_HARD_ACTIVE_EFFECTS 8192
#define OBP_FX_SOFT_CULL_DIST 2304.0f
#define OBP_FX_HARD_CULL_DIST 3200.0f
#define OBP_MARK_SOFT_ACTIVE 1024
#define OBP_MARK_HARD_ACTIVE 1792
#define OBP_MARK_SOFT_CULL_DIST 1536.0f
#define OBP_MARK_HARD_CULL_DIST 768.0f

#define OBP_RENDER_MAX_MODELS 32768
#define OBP_RENDER_MAX_SKINS 32768
#define OBP_GHOUL2_MAX_INSTANCES 16384
#define OBP_GHOUL2_INSTANCE_BITS 14
#define OBP_MAX_ANIM_FILES 512
#define OBP_MAX_ANIM_EVENTS 2048
#define OBP_RENDER_MAX_IMAGES 32768
#define OBP_RENDER_MAX_SHADER_FILES 16384
#define OBP_GHOUL2_MAX_RENDER_SURFACES 16384

#if OBP_MAX_G2BONES != (1 << OBP_BONE_INDEX_BITS)
#error Ghoul2 bone configstrings must fit their network index
#endif

#if OBP_RENDER_MAX_MODELS < 1 || OBP_RENDER_MAX_SKINS < 1
#error OBP renderer asset registration capacities must be positive
#endif
#if OBP_GHOUL2_MAX_INSTANCES < 2 || \
    (OBP_GHOUL2_MAX_INSTANCES & (OBP_GHOUL2_MAX_INSTANCES - 1)) != 0
#error OBP_GHOUL2_MAX_INSTANCES must be a power of two
#endif
#if (1 << OBP_GHOUL2_INSTANCE_BITS) != OBP_GHOUL2_MAX_INSTANCES
#error OBP_GHOUL2_INSTANCE_BITS does not match OBP_GHOUL2_MAX_INSTANCES
#endif

#if OBP_SOUND_MAX_CHANNELS < 8
#error OBP_SOUND_MAX_CHANNELS is too small for normal gameplay audio
#endif
#if OBP_SOUND_MAX_LOOP_SOUNDS < OBP_MAX_CLIENTS
#error OBP_SOUND_MAX_LOOP_SOUNDS must cover at least one loop per client
#endif
#if OBP_SOUND_MAX_SFX < OBP_MAX_SOUNDS
#error OBP_SOUND_MAX_SFX must be at least as large as OBP_MAX_SOUNDS
#endif
#if OBP_SOUND_LOOP_HASH < 1 || (OBP_SOUND_LOOP_HASH & (OBP_SOUND_LOOP_HASH - 1)) != 0
#error OBP_SOUND_LOOP_HASH must be a positive power of two
#endif

#if OBP_CG_MAX_LOCAL_ENTITIES < 1
#error OBP_CG_MAX_LOCAL_ENTITIES must be positive
#endif
#if OBP_CG_MAX_MARK_POLYS < 1
#error OBP_CG_MAX_MARK_POLYS must be positive
#endif
#if OBP_RENDER_MAX_POLYS < 1 || OBP_RENDER_MAX_POLYVERTS < 3
#error OBP renderer polygon capacities are invalid
#endif
#if OBP_RENDER_MAX_POLYVERTS < (OBP_RENDER_MAX_POLYS * 4)
#error OBP_RENDER_MAX_POLYVERTS must permit at least four vertices per polygon
#endif
#if OBP_RENDER_MAX_DRAWSURFS < 2 || \
    (OBP_RENDER_MAX_DRAWSURFS & (OBP_RENDER_MAX_DRAWSURFS - 1)) != 0
#error OBP_RENDER_MAX_DRAWSURFS must be a positive power of two
#endif

#if OBP_MAX_GENTITIES != (1 << OBP_GENTITYNUM_BITS)
#error OBP_MAX_GENTITIES must use the complete entity-number range
#endif
#if OBP_MAX_GENTITIES > (1 << OBP_GENTITYNUM_BITS)
#error OBP_MAX_GENTITIES does not fit in OBP_GENTITYNUM_BITS
#endif

#if OBP_MAX_CLIENTS >= (1 << OBP_CLIENT_REFERENCE_BITS)
#error The wire format must represent the last client slot plus one
#endif
#if OBP_CLIENT_BITSET_WORDS != 4
#error Update the four 32-bit client-mask lanes in the P43 delta tables
#endif

#if OBP_MAX_CLIENTS > OBP_MAX_GENTITIES - 2
#error OBP_MAX_CLIENTS leaves no room for normal entities
#endif

#if OBP_FX_MAX_ACTIVE_EFFECTS < 1
#error OBP_FX_MAX_ACTIVE_EFFECTS must be positive
#endif

#if OBP_MAX_RELIABLE_COMMANDS < 2 || \
    (OBP_MAX_RELIABLE_COMMANDS & (OBP_MAX_RELIABLE_COMMANDS - 1)) != 0
#error OBP_MAX_RELIABLE_COMMANDS must be a power of two
#endif
#if OBP_CLIENT_SERVER_COMMAND_HISTORY < OBP_MAX_RELIABLE_COMMANDS || \
    (OBP_CLIENT_SERVER_COMMAND_HISTORY & (OBP_CLIENT_SERVER_COMMAND_HISTORY - 1)) != 0
#error OBP_CLIENT_SERVER_COMMAND_HISTORY must be a power of two and at least OBP_MAX_RELIABLE_COMMANDS
#endif

#if OBP_MAX_FX < 2 || (OBP_MAX_FX & (OBP_MAX_FX - 1)) != 0
#error OBP_MAX_FX must be a power of two and include the null effect
#endif
#if OBP_MAX_FX > (1 << OBP_EVENTPARM_BITS)
#error OBP_MAX_FX does not fit in the shared event-parameter wire field
#endif

#if OBP_MAX_MODELS < 2 || \
    (OBP_MAX_MODELS & (OBP_MAX_MODELS - 1)) != 0
#error OBP_MAX_MODELS must be a power of two and include the null model
#endif
#if (1 << OBP_MODEL_INDEX_BITS) != OBP_MAX_MODELS
#error OBP_MODEL_INDEX_BITS does not match OBP_MAX_MODELS
#endif
#if OBP_MODELINDEX2_BITS != (OBP_MODEL_INDEX_BITS + 1) || \
    OBP_MAX_MODELS > (1 << (OBP_MODELINDEX2_BITS - 1))
#error OBP_MODELINDEX2_BITS cannot represent -1 and every model ID
#endif

#if OBP_MAX_SOUNDS < 2 || \
    (OBP_MAX_SOUNDS & (OBP_MAX_SOUNDS - 1)) != 0
#error OBP_MAX_SOUNDS must be a power of two and include the null sound
#endif
#if (1 << OBP_SOUND_INDEX_BITS) != OBP_MAX_SOUNDS
#error OBP_SOUND_INDEX_BITS does not match OBP_MAX_SOUNDS
#endif
#if OBP_EVENTPARM_BITS < OBP_SOUND_INDEX_BITS || OBP_EVENTPARM_BITS < OBP_GENTITYNUM_BITS
#error OBP_EVENTPARM_BITS cannot represent all sound IDs and entity references
#endif
#if OBP_MAX_ENTITIES_IN_SNAPSHOT < 1 || \
    (OBP_MAX_ENTITIES_IN_SNAPSHOT & (OBP_MAX_ENTITIES_IN_SNAPSHOT - 1)) != 0
#error OBP_MAX_ENTITIES_IN_SNAPSHOT must be a positive power of two
#endif
#if OBP_MAX_ENTITIES_IN_SNAPSHOT > OBP_MAX_GENTITIES
#error OBP_MAX_ENTITIES_IN_SNAPSHOT cannot exceed OBP_MAX_GENTITIES
#endif
#if OBP_SNAPSHOT_SOFT_ENTITIES < OBP_MAX_CLIENTS || OBP_SNAPSHOT_SOFT_ENTITIES > OBP_MAX_ENTITIES_IN_SNAPSHOT
#error OBP_SNAPSHOT_SOFT_ENTITIES must cover clients and fit the hard snapshot capacity
#endif

#if OBP_MAX_GAMESTATE_CHARS < 65536
#error OBP_MAX_GAMESTATE_CHARS is too small for the expanded OBP asset tables
#endif
#if OBP_MAX_MSGLEN < OBP_MAX_GAMESTATE_CHARS
#error OBP_MAX_MSGLEN must be at least as large as OBP_MAX_GAMESTATE_CHARS
#endif

#if OBP_MAX_CONFIGSTRINGS > 32768
#error OBP_MAX_CONFIGSTRINGS exceeds the signed 16-bit configstring index wire format
#endif
