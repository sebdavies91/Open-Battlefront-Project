// Copyright (C) 1999-2000 Id Software, Inc.
//

#include "g_local.h"
#include "../game/obp_localization.h"
#include "g_ICARUScb.h"
#include "g_savegame.h"
#include "g_nav.h"
#include "bg_saga.h"
//[dynamicMusic]
//need DMS header to call the update function
#include "g_dynmusic.h"
//[/dynamicMusic]
//[ROFF]
#include "g_roff.h"
//[/ROFF]

//[Experimental]
#define SUN 0
#define DEADBODYSPHYSICS 0
//[/Experimental]

// SP parity: used as a global kill-switch to stop ICARUS script execution.
qboolean stop_icarus = qfalse;

level_locals_t	level;

int		eventClearTime = 0;
static int navCalcPathTime = 0;
extern int fatalErrors;

int killPlayerTimer = 0;

typedef struct {
	vmCvar_t	*vmCvar;
	char		*cvarName;
	char		*defaultString;
	int			cvarFlags;
	int			modificationCount;  // for tracking changes
	qboolean	trackChange;	    // track this variable, and announce if changed
  qboolean teamShader;        // track and if changed, update shader state
} cvarTable_t;

gentity_t		g_entities[MAX_GENTITIES];
gclient_t		g_clients[MAX_CLIENTS];

qboolean gDuelExit = qfalse;
vmCvar_t    g_gamemode;
vmCvar_t	g_trueJedi;

vmCvar_t	g_gametype;
vmCvar_t	g_MaxHolocronCarry;
vmCvar_t	g_ff_objectives;
vmCvar_t	g_autoMapCycle;
vmCvar_t	g_dmflags;
//[ExpSys]
vmCvar_t	g_minForceRank;
//[/ExpSys]
vmCvar_t	g_maxForceRank;
vmCvar_t	g_forceBasedTeams;
vmCvar_t	g_privateDuel;

vmCvar_t	g_allowNPC;
vmCvar_t	g_navPlayerWaypointMsec;
vmCvar_t	g_aiNpcIdleThinkMsec;
vmCvar_t	g_aiNpcSolidCheckMsec;
vmCvar_t	g_aiTelemetry;

unsigned int obp_aiNavWaypointQueries = 0;
unsigned int obp_aiNavWaypointSkips = 0;
unsigned int obp_aiNavWaypointForced = 0;
unsigned int obp_aiNavWaypointPeakPerFrame = 0;

static int obp_navScheduleStartTime = -1;
static int obp_navNextUpdate[MAX_CLIENTS];
static qboolean obp_navInitialized[MAX_CLIENTS];
static vec3_t obp_navLastOrigin[MAX_CLIENTS];
static int obp_navStatsFrameTime = -1;
static unsigned int obp_navQueriesThisFrame = 0;

//[ROQFILES]
vmCvar_t	g_allowROQ;
//[/ROQFILES]
//[LastManStanding]
vmCvar_t	obp_lms;
vmCvar_t	obp_lmslives;
//[Coop]
vmCvar_t	obp_liveExp;
vmCvar_t	obp_dodgemulti;
//[/Coop]
//[/LastManStanding]

vmCvar_t	g_armBreakage;

vmCvar_t	g_saberLocking;
vmCvar_t	g_saberLockFactor;
vmCvar_t	g_saberTraceSaberFirst;

vmCvar_t	d_saberKickTweak;

//[SaberSys]
vmCvar_t	d_saberBodyCheck;
//[/SaberSys]

vmCvar_t	d_powerDuelPrint;

vmCvar_t	d_saberGhoul2Collision;

vmCvar_t	g_saberBladeFaces;
vmCvar_t	d_saberAlwaysBoxTrace;
vmCvar_t	d_saberBoxTraceSize;

vmCvar_t	d_siegeSeekerNPC;

vmCvar_t	g_debugMelee;
vmCvar_t	g_stepSlideFix;

vmCvar_t	g_noSpecMove;

#ifdef _DEBUG
vmCvar_t	g_disableServerG2;
#endif

vmCvar_t	d_perPlayerGhoul2;

vmCvar_t	d_projectileGhoul2Collision;

vmCvar_t	g_g2TraceLod;

vmCvar_t	g_optvehtrace;

vmCvar_t	g_locationBasedDamage;

vmCvar_t	g_allowHighPingDuelist;

vmCvar_t	g_logClientInfo;

vmCvar_t	g_slowmoDuelEnd;

vmCvar_t	g_saberDamageScale;

//[/SaberSys]
vmCvar_t	g_saberanimspeed;
//[/SaberSys]

//[ForceSys]
//vmCvar_t	g_useWhileThrowing;
//[/ForceSys]

vmCvar_t	g_RMG;

vmCvar_t	g_svfps;

//[PrivatePasswordFix]
vmCvar_t	sv_privatepassword;
//[/PrivatePasswordFix]

vmCvar_t	g_forceRegenTime;

//[DodgeSys]
vmCvar_t	g_dodgeRegenTime;
//[/DodgeSys]

//[SaberSys]
vmCvar_t	g_mishapRegenTime;
//[/SaberSys]

vmCvar_t	g_spawnInvulnerability;
vmCvar_t	g_spawnProtectionTime;
vmCvar_t	g_forcePowerDisable;
vmCvar_t	g_weaponDisable;
vmCvar_t	g_itemDisable;
vmCvar_t	g_duelWeaponDisable;
vmCvar_t	g_allowDuelSuicide;
vmCvar_t	g_fraglimitVoteCorrection;
vmCvar_t	g_fraglimit;
vmCvar_t	g_duel_fraglimit;
vmCvar_t	g_timelimit;
vmCvar_t	g_capturelimit;
vmCvar_t	d_saberInterpolate;

//[test]
vmCvar_t	d_test;
//[/test]

vmCvar_t	g_friendlyFire;
vmCvar_t	g_friendlySaber;
vmCvar_t	g_password;
vmCvar_t	g_needpass;
vmCvar_t	g_maxclients;
vmCvar_t	g_maxGameClients;
vmCvar_t	g_dedicated;
vmCvar_t	g_developer;
vmCvar_t	g_speed;
vmCvar_t	g_gravity;
//[CoOp]
vmCvar_t	storyhead;	
vmCvar_t	tier_storyinfo;
vmCvar_t	tiers_complete;
//[/CoOp]
vmCvar_t	g_cheats;
vmCvar_t	g_knockback;
vmCvar_t	g_quadfactor;
vmCvar_t	g_forcerespawn;
vmCvar_t	g_siegeRespawn;
vmCvar_t	g_siegeRespawnWaveTime;
vmCvar_t	g_inactivity;
vmCvar_t	g_debugMove;
#ifndef FINAL_BUILD
vmCvar_t	g_debugDamage;
//[SaberSys]
//Debug cvar for viewlock
vmCvar_t	g_debugviewlock;
//[/SaberSys]
#endif
vmCvar_t	g_debugAlloc;
vmCvar_t	g_debugAutoJoin;
vmCvar_t	g_debugSiegeJoin;
vmCvar_t	g_siegeBotClassBalance;
vmCvar_t	g_siegeBotObjectiveAI;
vmCvar_t	g_siegeObjectiveHints;
vmCvar_t	g_siegeObjectiveHintInterval;
vmCvar_t	g_siegeClassObjectiveHints;
vmCvar_t	g_debugSiegeObjectives;
vmCvar_t	g_ctfBotRoles;
vmCvar_t	g_ctfBotCarrierAI;
vmCvar_t	g_ctfBotReturnFlagPriority;
vmCvar_t	g_ctfBotEscortAI;
vmCvar_t	g_ctfAssistScoring;
vmCvar_t	g_ctfEscortAssistRadius;
vmCvar_t	g_ctfSpawnObjectiveAware;
vmCvar_t	g_ctfStalemateTimer;
vmCvar_t	g_ctfStalemateHintInterval;
vmCvar_t	g_ctyBotRoles;
vmCvar_t	g_ctyBotCarrierAI;
vmCvar_t	g_ctyBotReturnPriority;
vmCvar_t	g_ctyBotEscortAI;
vmCvar_t	g_ctyAssistScoring;
vmCvar_t	g_ctyEscortAssistRadius;
vmCvar_t	g_ctySpawnObjectiveAware;
vmCvar_t	g_ctyYsalamiriFeedback;
vmCvar_t	g_debugCTYBotRoles;
vmCvar_t	g_debugCTFBotRoles;
vmCvar_t	g_teamBotRoles;
vmCvar_t	g_teamBalanceMoveBotsFirst;
vmCvar_t	g_teamSpawnFairness;
vmCvar_t	g_ffaSpawnFairness;
vmCvar_t	g_holocronSpawnFairness;
vmCvar_t	g_holocronBotPriority;
vmCvar_t	g_holocronMaxHeld;
vmCvar_t	g_holocronDropOnDamage;
vmCvar_t	g_holocronDropChance;
vmCvar_t	g_holocronHints;
vmCvar_t	g_holocronPlayerSpawnFairness;
vmCvar_t	g_jediMasterBotAI;
vmCvar_t	g_jediMasterAntiCamp;
vmCvar_t	g_jediMasterHints;
vmCvar_t	g_botTargetDiversity;
vmCvar_t	g_debugTeamBotRoles;
vmCvar_t	g_debugDuelQueue;
vmCvar_t	g_debugPowerDuelQueue;
vmCvar_t	g_duelQueueMode;
vmCvar_t	g_debugServerSkel;
vmCvar_t	g_weaponRespawn;
vmCvar_t	g_weaponTeamRespawn;
vmCvar_t	g_adaptRespawn;
vmCvar_t	g_motd;
vmCvar_t	g_synchronousClients;
vmCvar_t	g_warmup;
vmCvar_t	g_doWarmup;
vmCvar_t	g_restarted;
vmCvar_t	g_log;
vmCvar_t	g_logSync;
vmCvar_t	g_statLog;
vmCvar_t	g_statLogFile;
vmCvar_t	g_blood;
vmCvar_t	g_podiumDist;
vmCvar_t	g_podiumDrop;
vmCvar_t	g_allowVote;
//[AdminSys]
vmCvar_t	g_allowTeamVote;
vmCvar_t	g_allowGametypeVote;
vmCvar_t	g_AllowMapVote;
vmCvar_t	g_AllowKickVote;

//[ChatSpamProtection]
vmCvar_t	obp_chatProtectTime;
//[/ChatSpamProtection]
//[/AdminSys]
vmCvar_t	g_teamAutoJoin;
vmCvar_t	g_teamForceBalance;
vmCvar_t	g_banIPs;
vmCvar_t	g_filterBan;
vmCvar_t	g_debugForward;
vmCvar_t	g_debugRight;
vmCvar_t	g_debugUp;
vmCvar_t	g_smoothClients;

vmCvar_t	pmove_fixed;
vmCvar_t	pmove_msec;

vmCvar_t	g_listEntity;
//vmCvar_t	g_redteam;
//vmCvar_t	g_blueteam;
vmCvar_t	g_singlePlayer;
vmCvar_t	g_enableBreath;
vmCvar_t	g_dismember;
vmCvar_t	g_forceDodge;
vmCvar_t	g_timeouttospec;

vmCvar_t	g_saberDmgVelocityScale;
vmCvar_t	g_saberDmgDelay_Idle;
vmCvar_t	g_saberDmgDelay_Wound;

vmCvar_t	g_saberDebugPrint;

vmCvar_t	g_siegeTeamSwitch;

vmCvar_t	bg_fighterAltControl;
//[Asteroids]
vmCvar_t	g_vehAutoAimLead;
//[/Asteroids]

//[AdminCommands]
vmCvar_t	g_autoKickKillSpammers;
vmCvar_t	g_autoBanKillSpammers;
vmCvar_t	g_autoKickTKSpammers;
vmCvar_t	g_autoBanTKSpammers;
//[/AdminCommands]

#ifdef DEBUG_SABER_BOX
vmCvar_t	g_saberDebugBox;
#endif

//NPC nav debug
vmCvar_t	d_altRoutes;
vmCvar_t	d_patched;

vmCvar_t		g_saberRealisticCombat;
vmCvar_t		g_saberRestrictForce;
vmCvar_t		d_saberSPStyleDamage;
vmCvar_t		g_debugSaberLocks;

//[SaberSys]
#ifndef FINAL_BUILD
vmCvar_t		g_debugsabercombat;
#endif
//[/SaberSys]

//[DodgeSys]
vmCvar_t		g_debugdodge;
//[/DodgeSys]

vmCvar_t		g_saberLockRandomNess;
// nmckenzie: SABER_DAMAGE_WALLS
vmCvar_t		g_saberWallDamageScale;

vmCvar_t		d_saberStanceDebug;
// ai debug cvars
vmCvar_t		debugNPCAI;			// used to print out debug info about the bot AI
vmCvar_t		debugNPCFreeze;		// set to disable bot ai and temporarily freeze them in place
vmCvar_t		debugNPCAimingBeam;
vmCvar_t		debugBreak;
vmCvar_t		debugNoRoam;
vmCvar_t		d_saberCombat;
vmCvar_t		d_JediAI;
vmCvar_t		d_noGroupAI;
vmCvar_t		d_asynchronousGroupAI;
vmCvar_t		d_slowmodeath;
vmCvar_t		d_noIntermissionWait;

vmCvar_t		g_spskill;


vmCvar_t		g_siegeTeam1;
vmCvar_t		g_siegeTeam2;

vmCvar_t	g_austrian;

vmCvar_t	g_powerDuelStartHealth;
vmCvar_t	g_powerDuelEndHealth;

//[AotCAI]
vmCvar_t	bot_thinklevel;
//[/AotCAI]

// nmckenzie: temporary way to show player healths in duels - some iface gfx in game would be better, of course.
// DUEL_HEALTH
vmCvar_t		g_showDuelHealths;

//[CoOp]
vmCvar_t		obp_skipcutscenes;
vmCvar_t		obp_spmodel;
vmCvar_t		obp_spmodelrgb;
//[/CoOp]

//[AotCAI]
vmCvar_t		bot_cpu_usage;
//[/AotCAI]

//[NOBODYQUE]
vmCvar_t		g_corpseRemovalTime;
//[/NOBODYQUE]

//[ExpandedMOTD]
vmCvar_t		obp_clientMOTD;
vmCvar_t		obp_MOTD;
//[/ExpandedMOTD]

//[DodgeSys]
vmCvar_t		obp_allowBodyDodge;
//[/DodgeSys]

//[DuelSys]
// MJN
// Next Duel Timer (in sec.)
vmCvar_t	g_duelTimer;
// More than 1 Duel at a Time
vmCvar_t    g_multiDuel;
// Duel Stats
vmCvar_t	g_duelStats;
// Log Duel Stats
vmCvar_t	g_logDuelStats;
// Duel Shield
vmCvar_t	g_playerDuelShield;
//[/DuelSys]

//[BotTweaks]
vmCvar_t	g_minHumans;
	// Max Bots Allowed on server before removal of Bot and addition of Human:
vmCvar_t	g_maxBots;
	// Enable/Disable Allow Bot Limit:
vmCvar_t	g_allowBotLimit;
//[/BotTweaks]

//[MapURLs]
vmCvar_t	mapURL;
//[/MapURLs]

//[FFARespawnTimer]
vmCvar_t		obp_ffaRespawnTimer;
//[/FFARespawnTimer]

vmCvar_t		obp_truebalance;//[TrueBalance]

vmCvar_t	obp_modelscaleEnabled;//[ModelScale]

//SERENITY
vmCvar_t		m_nerf;
vmCvar_t		m_grapple;
vmCvar_t	m_grapple_shoot_speed; 
vmCvar_t	m_enable_grapple;
vmCvar_t	hookChangeProtectTime;				 
vmCvar_t		g_allowDropSaber;
// bk001129 - made static to avoid aliasing
static cvarTable_t		gameCvarTable[] = {
	// don't override the cheat state set by the system
	{ &g_cheats, "sv_cheats", "", 0, 0, qfalse },

	{ &g_debugMelee, "g_debugMelee", "0", CVAR_SERVERINFO, 0, qtrue  },
	{ &g_stepSlideFix, "g_stepSlideFix", "1", CVAR_SERVERINFO, 0, qtrue  },

	{ &g_noSpecMove, "g_noSpecMove", "0", CVAR_SERVERINFO, 0, qtrue },

	// noset vars
	{ NULL, "gamename", GAMEVERSION , CVAR_SERVERINFO | CVAR_ROM, 0, qfalse  },
	{ NULL, "gamedate", __DATE__ , CVAR_ROM, 0, qfalse  },
	{ &g_restarted, "g_restarted", "0", CVAR_ROM, 0, qfalse  },
	{ NULL, "sv_mapname", "", CVAR_SERVERINFO | CVAR_ROM, 0, qfalse  },

	// latched vars
	{ &g_gametype, "g_gametype", "1", CVAR_SERVERINFO | CVAR_LATCH, 0, qfalse  },
	{ &g_MaxHolocronCarry, "g_MaxHolocronCarry", "10", CVAR_SERVERINFO | CVAR_LATCH, 0, qfalse  },

	{ &g_maxclients, "sv_maxclients", OBP_MAX_CLIENTS_STRING, CVAR_SERVERINFO | CVAR_LATCH | CVAR_ARCHIVE, 0, qfalse  },
	{ &g_maxGameClients, "g_maxGameClients", "0", CVAR_SERVERINFO | CVAR_LATCH | CVAR_ARCHIVE, 0, qfalse  },

	{ &g_trueJedi, "g_jediVmerc", "0", CVAR_SERVERINFO | CVAR_LATCH | CVAR_ARCHIVE, 0, qtrue },

	// change anytime vars
	{ &g_ff_objectives, "g_ff_objectives", "0", /*CVAR_SERVERINFO |*/ CVAR_CHEAT | CVAR_NORESTART, 0, qtrue },

	{ &g_autoMapCycle, "g_autoMapCycle", "0", CVAR_ARCHIVE | CVAR_NORESTART, 0, qtrue },
	{ &g_dmflags, "dmflags", "0", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qtrue  },
	
	//[ExpSys]
	//sets the initial skill points that players get.
	{ &g_minForceRank, "g_minExpLevel", "400", CVAR_ARCHIVE, 0, qfalse  }, //Default was 16
	{ &g_maxForceRank, "g_maxExpLevel", "600", CVAR_ARCHIVE, 0, qfalse  },//Default was 250
	//{ &g_maxForceRank, "g_maxForceRank", "6", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse  },
	//[/ExpSys]
	{ &g_forceBasedTeams, "g_forceBasedTeams", "0", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse  },
	{ &g_privateDuel, "g_privateDuel", "1", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qtrue  },

	{ &g_allowNPC, "g_allowNPC", "1", CVAR_SERVERINFO | CVAR_CHEAT, 0, qtrue  },
	/* R213: opt-in inventory warmup; read at map initialization. */
	{ NULL, "g_inventoryPrecache", "0", CVAR_ARCHIVE, 0, qfalse },
	{ &g_navPlayerWaypointMsec, "g_navPlayerWaypointMsec", "100", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_aiNpcIdleThinkMsec, "g_aiNpcIdleThinkMsec", "150", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_aiNpcSolidCheckMsec, "g_aiNpcSolidCheckMsec", "250", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_aiTelemetry, "g_aiTelemetry", "1", CVAR_ARCHIVE, 0, qtrue  },
	
	//[ROQFILES]
	{ &g_allowROQ, "g_allowROQ", "1", 0, 0, qtrue  },
	//[/ROQFILES]

	//[LastManStanding]
	{ &obp_lms,"obp_lastmanstanding","0", CVAR_LATCH,0,qfalse},
	{ &obp_lmslives,"obp_lmslives","1", CVAR_LATCH,0,qfalse},
	//[Coop]
	{ &obp_liveExp, "obp_liveexp","5",CVAR_LATCH,0,qfalse},
	{ &obp_dodgemulti, "obp_dodgemulti","10.0",CVAR_LATCH,0,qfalse},
	//[/Coop]
	//[/LastManStanding]

	{ &g_armBreakage, "g_armBreakage", "0", 0, 0, qtrue  },

	{ &g_saberLocking, "g_saberLocking", "1", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qtrue  },
	//Changed g_saberlockFactor from 2 to 0 
	{ &g_saberLockFactor, "g_saberLockFactor", "0", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_saberTraceSaberFirst, "g_saberTraceSaberFirst", "0", CVAR_ARCHIVE, 0, qtrue  },

	{ &d_saberKickTweak, "d_saberKickTweak", "1", 0, 0, qtrue  },

	//[SaberSys]
	{ &d_saberBodyCheck, "d_saberBodyCheck", "1", 0, 0, qtrue  },
	//[/SaberSys]

	{ &d_powerDuelPrint, "d_powerDuelPrint", "0", 0, qtrue },

	{ &d_saberGhoul2Collision, "d_saberGhoul2Collision", "1", CVAR_CHEAT, 0, qtrue  },

	{ &g_saberBladeFaces, "g_saberBladeFaces", "1", 0, 0, qtrue  },

	{ &d_saberAlwaysBoxTrace, "d_saberAlwaysBoxTrace", "0", CVAR_CHEAT, 0, qtrue  },
	{ &d_saberBoxTraceSize, "d_saberBoxTraceSize", "0", CVAR_CHEAT, 0, qtrue  },

	{ &d_siegeSeekerNPC, "d_siegeSeekerNPC", "0", CVAR_CHEAT, 0, qtrue },

#ifdef _DEBUG
	{ &g_disableServerG2, "g_disableServerG2", "0", 0, 0, qtrue },
#endif

	{ &d_perPlayerGhoul2, "d_perPlayerGhoul2", "0", CVAR_CHEAT, 0, qtrue },

	{ &d_projectileGhoul2Collision, "d_projectileGhoul2Collision", "1", CVAR_CHEAT, 0, qtrue  },

	{ &g_g2TraceLod, "g_g2TraceLod", "3", 0, 0, qtrue  },

	{ &g_optvehtrace, "com_optvehtrace", "0", 0, 0, qtrue  },

	{ &g_locationBasedDamage, "g_locationBasedDamage", "1", 0, 0, qtrue },

	{ &g_allowHighPingDuelist, "g_allowHighPingDuelist", "1", 0, 0, qtrue },

	{ &g_logClientInfo, "g_logClientInfo", "0", CVAR_ARCHIVE, 0, qtrue  },

	{ &g_slowmoDuelEnd, "g_slowmoDuelEnd", "0", CVAR_ARCHIVE, 0, qtrue  },

	//[VARIOUSSERVERTWEAKS]
	{ &g_saberDamageScale, "g_saberDamageScale", "1", CVAR_ARCHIVE, 0, qtrue  },
	//{ &g_saberDamageScale, "g_saberDamageScale", "1", CVAR_ARCHIVE, 0, qtrue  },
	//[/VARIOUSSERVERTWEAKS]

	//[SaberSys]
	{ &g_saberanimspeed, "g_saberanimspeed", "1", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_SYSTEMINFO, 0, qtrue  },
	//[/SaberSys]

	//[ForceSys]
	//{ &g_useWhileThrowing, "g_useWhileThrowing", "1", 0, 0, qtrue  },
	//[/ForceSys]

	{ &g_RMG, "RMG", "0", 0, 0, qtrue  },

	//[SaberSys]
	//Made sv_fps a archive / serverinfo cvar.  Note:  This cvar's default is controlled by the game engine, not this code.
	//However, the archive flag does work after the cvar is set to something other than 20.
	{ &g_svfps, "sv_fps", "20", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qtrue },
	//{ &g_svfps, "sv_fps", "20", 0, 0, qtrue },
	//[/SaberSys]
	
	//[PrivatePasswordFix]
	{ &sv_privatepassword, "sv_privatePassword", "", CVAR_TEMP, 0, qfalse },
	//[/PrivatePasswordFix]


	//[FatigueSys]
	{ &g_forceRegenTime, "g_forceRegenTime", "100", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qtrue  },

	//[/FatigueSys]

	//[DodgeSys]
	{ &g_dodgeRegenTime, "g_dodgeRegenTime", "100", CVAR_ARCHIVE, 0, qtrue  },
	//[/DodgeSys]

	//[SaberSys]
	{ &g_mishapRegenTime, "g_mishapRegenTime", "100", CVAR_ARCHIVE, 0, qtrue  },
	//[/SaberSys]

	{ &g_spawnInvulnerability, "g_spawnInvulnerability", "0", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_spawnProtectionTime, "g_spawnProtectionTime", "0", CVAR_ARCHIVE, 0, qtrue  },

	{ &g_forcePowerDisable, "g_forcePowerDisable", "0", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_LATCH, 0, qtrue  },
	{ &g_weaponDisable, "g_weaponDisable", "0", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_LATCH, 0, qtrue  },
	{ &g_duelWeaponDisable, "g_duelWeaponDisable", "1", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_LATCH, 0, qtrue  },
	{ &g_itemDisable, "g_itemDisable", "0", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_LATCH, 0, qtrue  },
	
	{ &g_allowDuelSuicide, "g_allowDuelSuicide", "1", CVAR_ARCHIVE, 0, qtrue },

	{ &g_fraglimitVoteCorrection, "g_fraglimitVoteCorrection", "1", CVAR_ARCHIVE, 0, qtrue },

	{ &g_fraglimit, "fraglimit", "50", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_NORESTART, 0, qtrue },
	{ &g_duel_fraglimit, "duel_fraglimit", "10", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_NORESTART, 0, qtrue },
	{ &g_timelimit, "timelimit", "30", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_NORESTART, 0, qtrue },
	{ &g_capturelimit, "capturelimit", "10", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_NORESTART, 0, qtrue },

	{ &g_synchronousClients, "g_synchronousClients", "0", CVAR_SYSTEMINFO, 0, qfalse  },

	//[SaberSys]
	//turn on Super Duper Interpolation by default
	{ &d_saberInterpolate, "d_saberInterpolate", "2", 0, 0, qtrue },
	//{ &d_saberInterpolate, "d_saberInterpolate", "0", CVAR_CHEAT, 0, qtrue },
	//[/SaberSys]

	//[test]
	//testing cvar
	{ &d_test, "d_test", "-1", 0, 0, qtrue },
	//[/test]

	{ &g_friendlyFire, "g_friendlyFire", "0", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_friendlySaber, "g_friendlySaber", "0", CVAR_ARCHIVE, 0, qtrue  },

	{ &g_teamAutoJoin, "g_teamAutoJoin", "0", CVAR_ARCHIVE  },
	{ &g_teamForceBalance, "g_teamForceBalance", "0", CVAR_ARCHIVE  },
	{ &g_teamBalanceMoveBotsFirst, "g_teamBalanceMoveBotsFirst", "1", CVAR_ARCHIVE, 0, qtrue },

	{ &g_warmup, "g_warmup", "20", CVAR_ARCHIVE, 0, qtrue  },
	//[FIXWARMUP]
	{ &g_doWarmup, "g_doWarmup", "0", CVAR_ARCHIVE, 0, qtrue  },
	//{ &g_doWarmup, "g_doWarmup", "0", 0, 0, qtrue  },
	//[/FIXWARMUP]
	{ &g_log, "g_log", "games.log", CVAR_ARCHIVE, 0, qfalse  },
	{ &g_logSync, "g_logSync", "0", CVAR_ARCHIVE, 0, qfalse  },

	{ &g_statLog, "g_statLog", "0", CVAR_ARCHIVE, 0, qfalse },
	{ &g_statLogFile, "g_statLogFile", "stats.log", CVAR_ARCHIVE, 0, qfalse },

	{ &g_password, "g_password", "", CVAR_USERINFO, 0, qfalse  },

	{ &g_banIPs, "g_banIPs", "", CVAR_ARCHIVE, 0, qfalse  },
	{ &g_filterBan, "g_filterBan", "1", CVAR_ARCHIVE, 0, qfalse  },

	{ &g_needpass, "g_needpass", "0", CVAR_SERVERINFO | CVAR_ROM, 0, qfalse },

	{ &g_dedicated, "dedicated", "0", 0, 0, qfalse  },

	{ &g_developer, "developer", "0", 0, 0, qfalse },

	{ &g_speed, "g_speed", "220", 0, 0, qtrue  },//was 250, but the gameplay seems more solid and balance this way. 
	{ &g_gravity, "g_gravity", "800", 0, 0, qtrue  },
	//[CoOp]
	//Used by UI to set up SP menu stuff
	{ &storyhead, "storyhead", "", 0, 0, qfalse  },	
	//RAFIXME - these probably need to be saved simply from level to level instead of
	//in the archive system.
	{ &tier_storyinfo, "tier_storyinfo", "0", CVAR_ARCHIVE, 0, qfalse  },
	{ &tiers_complete, "tiers_complete", "", CVAR_ARCHIVE, 0, qfalse  },
	//[/CoOp]
	{ &g_knockback, "g_knockback", "175", 0, 0, qtrue  },
	{ &g_quadfactor, "g_quadfactor", "3", 0, 0, qtrue  },
	{ &g_weaponRespawn, "g_weaponrespawn", "5", 0, 0, qtrue  },
	{ &g_weaponTeamRespawn, "g_weaponTeamRespawn", "5", 0, 0, qtrue },
	{ &g_adaptRespawn, "g_adaptrespawn", "1", 0, 0, qtrue  },		// Make weapons respawn faster with a lot of players.
	{ &g_forcerespawn, "g_forcerespawn", "60", 0, 0, qtrue },		// One minute force respawn.  Give a player enough time to reallocate force.
	{ &g_siegeRespawn, "g_siegeRespawn", "20", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qtrue }, // legacy siege respawn wave time
	{ &g_siegeRespawnWaveTime, "g_siegeRespawnWaveTime", "0", CVAR_ARCHIVE, 0, qtrue }, // optional override; 0 uses g_siegeRespawn
	{ &g_inactivity, "g_inactivity", "0", 0, 0, qtrue },
	{ &g_debugMove, "g_debugMove", "0", 0, 0, qfalse },
#ifndef FINAL_BUILD
	{ &g_debugDamage, "g_debugDamage", "0", 0, 0, qfalse },
	//[SaberSys]
	{ &g_debugviewlock, "g_debugviewlock", "0", 0, 0, qfalse },
	//[/SaberSys]
#endif
	{ &g_debugAlloc, "g_debugAlloc", "0", 0, 0, qfalse },
	{ &g_debugAutoJoin, "g_debugAutoJoin", "0", 0, 0, qfalse },
	{ &g_debugSiegeJoin, "g_debugSiegeJoin", "0", 0, 0, qfalse },
	{ &g_siegeBotClassBalance, "g_siegeBotClassBalance", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_siegeBotObjectiveAI, "g_siegeBotObjectiveAI", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_siegeObjectiveHints, "g_siegeObjectiveHints", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_siegeObjectiveHintInterval, "g_siegeObjectiveHintInterval", "90", CVAR_ARCHIVE, 0, qtrue },
	{ &g_siegeClassObjectiveHints, "g_siegeClassObjectiveHints", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_debugSiegeObjectives, "g_debugSiegeObjectives", "0", 0, 0, qfalse },
	{ &g_ctfBotRoles, "g_ctfBotRoles", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctfBotCarrierAI, "g_ctfBotCarrierAI", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctfBotReturnFlagPriority, "g_ctfBotReturnFlagPriority", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctfBotEscortAI, "g_ctfBotEscortAI", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctfAssistScoring, "g_ctfAssistScoring", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctfEscortAssistRadius, "g_ctfEscortAssistRadius", "512", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctfSpawnObjectiveAware, "g_ctfSpawnObjectiveAware", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctfStalemateTimer, "g_ctfStalemateTimer", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctfStalemateHintInterval, "g_ctfStalemateHintInterval", "30", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctyBotRoles, "g_ctyBotRoles", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctyBotCarrierAI, "g_ctyBotCarrierAI", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctyBotReturnPriority, "g_ctyBotReturnPriority", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctyBotEscortAI, "g_ctyBotEscortAI", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctyAssistScoring, "g_ctyAssistScoring", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctyEscortAssistRadius, "g_ctyEscortAssistRadius", "512", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctySpawnObjectiveAware, "g_ctySpawnObjectiveAware", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ctyYsalamiriFeedback, "g_ctyYsalamiriFeedback", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_debugCTYBotRoles, "g_debugCTYBotRoles", "0", 0, 0, qfalse },
	{ &g_debugCTFBotRoles, "g_debugCTFBotRoles", "0", 0, 0, qfalse },
	{ &g_teamBotRoles, "g_teamBotRoles", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_teamSpawnFairness, "g_teamSpawnFairness", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ffaSpawnFairness, "g_ffaSpawnFairness", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_holocronSpawnFairness, "g_holocronSpawnFairness", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_holocronBotPriority, "g_holocronBotPriority", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_holocronMaxHeld, "g_holocronMaxHeld", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_holocronDropOnDamage, "g_holocronDropOnDamage", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_holocronDropChance, "g_holocronDropChance", "25", CVAR_ARCHIVE, 0, qtrue },
	{ &g_holocronHints, "g_holocronHints", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_holocronPlayerSpawnFairness, "g_holocronPlayerSpawnFairness", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_jediMasterBotAI, "g_jediMasterBotAI", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_jediMasterAntiCamp, "g_jediMasterAntiCamp", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_jediMasterHints, "g_jediMasterHints", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_botTargetDiversity, "g_botTargetDiversity", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_debugTeamBotRoles, "g_debugTeamBotRoles", "0", 0, 0, qfalse },
	{ &g_debugDuelQueue, "g_debugDuelQueue", "0", 0, 0, qfalse },
	{ &g_debugPowerDuelQueue, "g_debugPowerDuelQueue", "0", 0, 0, qfalse },
	{ &g_duelQueueMode, "g_duelQueueMode", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_debugServerSkel, "g_debugServerSkel", "0", CVAR_CHEAT, 0, qfalse },
	{ &g_motd, "g_motd", "", 0, 0, qfalse },
	{ &g_blood, "com_blood", "1", 0, 0, qfalse },

	{ &g_podiumDist, "g_podiumDist", "80", 0, 0, qfalse },
	{ &g_podiumDrop, "g_podiumDrop", "70", 0, 0, qfalse },

	{ &g_allowVote, "g_allowVote", "1", CVAR_ARCHIVE, 0, qfalse },

	//[AdminSys]
	{ &g_allowTeamVote, "g_allowTeamVote", "1", CVAR_ARCHIVE, 0, qfalse },
	{ &g_allowGametypeVote, "g_allowGametypeVote", "1", CVAR_ARCHIVE, 0, qfalse },
	{ &g_AllowMapVote, "g_AllowMapVote", "2", CVAR_ARCHIVE, 0, qfalse },
	{ &g_AllowKickVote, "g_AllowKickVote", "1", CVAR_ARCHIVE, 0, qfalse },

	//[ChatSpamProtection]
	{ &obp_chatProtectTime, "obp_chatProtectTime", "1000", CVAR_ARCHIVE, 0, qfalse },
	//[/ChatSpamProtection]
	//[/AdminSys]

	{ &g_listEntity, "g_listEntity", "0", 0, 0, qfalse },

#if 0
	{ &g_debugForward, "g_debugForward", "0", 0, 0, qfalse },
	{ &g_debugRight, "g_debugRight", "0", 0, 0, qfalse },
	{ &g_debugUp, "g_debugUp", "0", 0, 0, qfalse },
#endif

//	{ &g_redteam, "g_redteam", "Empire", CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_USERINFO , 0, qtrue, qtrue },
//	{ &g_blueteam, "g_blueteam", "Rebellion", CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_USERINFO , 0, qtrue, qtrue  },
	{ &g_singlePlayer, "ui_singlePlayerActive", "", 0, 0, qfalse, qfalse  },

	{ &g_enableBreath, "g_enableBreath", "0", 0, 0, qtrue, qfalse },
	{ &g_smoothClients, "g_smoothClients", "1", 0, 0, qfalse},
	{ &pmove_fixed, "pmove_fixed", "0", CVAR_SYSTEMINFO, 0, qfalse},
	{ &pmove_msec, "pmove_msec", "8", CVAR_SYSTEMINFO, 0, qfalse},

	// Multiplayer dismemberment (server-side):
	// 0 = off, 1-99 = percent chance, 100 = always.
	// This drives whether the server spawns G2_MODEL_PART limb entities.
	{ &g_dismember, "g_dismember", "100", CVAR_ARCHIVE },
	{ &g_forceDodge, "g_forceDodge", "1", 0, 0, qtrue  },

	{ &g_timeouttospec, "g_timeouttospec", "70", CVAR_ARCHIVE, 0, qfalse },

	{ &g_saberDmgVelocityScale, "g_saberDmgVelocityScale", "0", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_saberDmgDelay_Idle, "g_saberDmgDelay_Idle", "350", CVAR_ARCHIVE, 0, qtrue  },
	//[SaberSys]
	{ &g_saberDmgDelay_Wound, "g_saberDmgDelay_Wound", "100", CVAR_ARCHIVE, 0, qtrue  },
	//{ &g_saberDmgDelay_Wound, "g_saberDmgDelay_Wound", "0", CVAR_ARCHIVE, 0, qtrue  },
	//[/SaberSys]

#ifndef FINAL_BUILD
	{ &g_saberDebugPrint, "g_saberDebugPrint", "0", CVAR_CHEAT, 0, qfalse  },
#endif
	{ &g_debugSaberLocks, "g_debugSaberLocks", "0", CVAR_CHEAT, 0, qfalse },

	//[SaberSys]
#ifndef FINAL_BUILD
	{ &g_debugsabercombat, "g_debugsabercombat", "0", CVAR_CHEAT, 0, qtrue },
	//1 == the attacker always drops his saber when it collides with something. 
#endif
	//[/SaberSys]

	//[DodgeSys]
	{ &g_debugdodge, "g_debugdodge", "0", CVAR_CHEAT, 0, qtrue },
	//[/DodgeSys]

	{ &g_saberLockRandomNess, "g_saberLockRandomNess", "2", CVAR_CHEAT, 0, qfalse },
// nmckenzie: SABER_DAMAGE_WALLS
	{ &g_saberWallDamageScale, "g_saberWallDamageScale", "0.4", CVAR_SERVERINFO, 0, qfalse },

	{ &d_saberStanceDebug, "d_saberStanceDebug", "0", 0, 0, qfalse },

	{ &g_siegeTeamSwitch, "g_siegeTeamSwitch", "1", CVAR_SERVERINFO|CVAR_ARCHIVE, qfalse },

	{ &bg_fighterAltControl, "bg_fighterAltControl", "0", CVAR_SERVERINFO, 0, qtrue },
	
	//[Asteroids]
	{ &g_vehAutoAimLead, "g_vehAutoAimLead", "0", CVAR_ARCHIVE },
	//[/Asteroids]

	//[AdminCommands]
	{ &g_autoKickKillSpammers, "g_autoKickKillSpammers", "0", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_autoBanKillSpammers, "g_autoBanKillSpammers", "0", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_autoKickTKSpammers, "g_autoKickTKSpammers", "0", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_autoBanTKSpammers, "g_autoBanTKSpammers", "0", CVAR_ARCHIVE, 0, qtrue  },
	//[/AdminCommands]

#ifdef DEBUG_SABER_BOX
	{ &g_saberDebugBox, "g_saberDebugBox", "0", CVAR_CHEAT, 0, qfalse },
#endif

	{ &d_altRoutes, "d_altRoutes", "0", CVAR_CHEAT, 0, qfalse },
	{ &d_patched, "d_patched", "0", CVAR_CHEAT, 0, qfalse },

	{ &g_saberRealisticCombat, "g_saberRealisticCombat", "0", CVAR_CHEAT },
	//racc - prevents the use of offensive powers while hands are using two handed/dual sabers.
	{ &g_saberRestrictForce, "g_saberRestrictForce", "0", CVAR_CHEAT },
	//[SaberSys]
	//Yeah, this funks up my shit.  Turning it off for now.
	{ &d_saberSPStyleDamage, "d_saberSPStyleDamage", "0", CVAR_CHEAT },
	//{ &d_saberSPStyleDamage, "d_saberSPStyleDamage", "1", CVAR_CHEAT },
	//[/SaberSys]

	{ &debugNoRoam, "d_noroam", "0", CVAR_CHEAT },
	{ &debugNPCAimingBeam, "d_npcaiming", "0", CVAR_CHEAT },
	{ &debugBreak, "d_break", "0", CVAR_CHEAT },
	{ &debugNPCAI, "d_npcai", "0", CVAR_CHEAT },
	{ &debugNPCFreeze, "d_npcfreeze", "0", CVAR_CHEAT },
	{ &d_JediAI, "d_JediAI", "0", CVAR_CHEAT },
	{ &d_noGroupAI, "d_noGroupAI", "0", CVAR_CHEAT },
	//[CoOp]
	//adjusted to match SP default.
	{ &d_asynchronousGroupAI, "d_asynchronousGroupAI", "1", CVAR_CHEAT },
	//{ &d_asynchronousGroupAI, "d_asynchronousGroupAI", "0", CVAR_CHEAT },
	//[/CoOp]
	
	//0 = never (BORING)
	//1 = kyle only
	//2 = kyle and last enemy jedi
	//3 = kyle and any enemy jedi
	//4 = kyle and last enemy in a group
	//5 = kyle and any enemy
	//6 = also when kyle takes pain or enemy jedi dodges player saber swing or does an acrobatic evasion

	{ &d_slowmodeath, "d_slowmodeath", "0", CVAR_CHEAT },

	{ &d_saberCombat, "d_saberCombat", "0", CVAR_CHEAT },

	{ &g_spskill, "g_npcspskill", "5", CVAR_ARCHIVE | CVAR_INTERNAL },

	//for overriding the level defaults
	{ &g_siegeTeam1, "g_siegeTeam1", "none", CVAR_ARCHIVE|CVAR_SERVERINFO, 0, qfalse  },
	{ &g_siegeTeam2, "g_siegeTeam2", "none", CVAR_ARCHIVE|CVAR_SERVERINFO, 0, qfalse  },

	//mainly for debugging with bots while I'm not around (want the server to
	//cycle through levels naturally)
	{ &d_noIntermissionWait, "d_noIntermissionWait", "0", CVAR_CHEAT, 0, qfalse  },

	{ &g_austrian, "g_austrian", "0", CVAR_ARCHIVE, 0, qfalse  },
// nmckenzie:
// DUEL_HEALTH
	{ &g_showDuelHealths, "g_showDuelHealths", "0", CVAR_SERVERINFO },
	{ &g_powerDuelStartHealth, "g_powerDuelStartHealth", "150", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_powerDuelEndHealth, "g_powerDuelEndHealth", "90", CVAR_ARCHIVE, 0, qtrue  },

	//[AotCAI] - sets the level of think code for AotC Bots
	{ &bot_thinklevel, "bot_thinklevel", "5", CVAR_ARCHIVE, 0, qtrue  },
	//[/AotCAI]

	//[DuelSys]
	// MJN
	// Next Duel Timer (in sec.)
	{ &g_duelTimer, "g_duelTimer", "10", CVAR_ARCHIVE, 0, qtrue  },
	// Toggles weither or not we restrict private duels to one at a time.
	{ &g_multiDuel, "g_multiDuel", "1", CVAR_ARCHIVE, 0, qtrue },
	// Shield boost on duel start
	{ &g_playerDuelShield, "g_playerDuelShield", "100", CVAR_ARCHIVE, 0, qfalse },
	// Duel Stats
	{ &g_duelStats, "g_duelStats", "1", CVAR_ARCHIVE, 0, qtrue },
	// Log Duel Stats
	{ &g_logDuelStats, "g_logDuelStats", "0", CVAR_ARCHIVE, 0, qtrue },
	//[/DuelSys]

	//[BotTweaks]
	// MJN
	// Min Humans Allowed on server before removal of Bot:
	{ &g_minHumans, "g_minHumans", "2", CVAR_ARCHIVE, 0, qfalse },
	// Max Bots Allowed on server before removal of Bot and addition of Human:
	{ &g_maxBots, "g_maxBots", "1", CVAR_ARCHIVE, 0, qfalse },
	// Enable/Disable Allow Bot Limit:
	{ &g_allowBotLimit, "g_allowBotLimit", "0", CVAR_ARCHIVE, 0, qtrue },
	//[/BotTweaks]

	//[mapURLs]
	{ &mapURL, "mapURL", "", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qfalse },
	//[/mapURLs]

	//[CoOp]
	{ &obp_skipcutscenes, "obp_skipcutscenes", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &obp_spmodel, "obp_spmodel", "jan", CVAR_ARCHIVE, 0, qtrue },
	{ &obp_spmodelrgb, "obp_spmodelrgb", "255 255 255", CVAR_ARCHIVE, 0, qtrue },
	//[/CoOp]

	//[AotCAI]
	//controls the time between AotC Bot full thinks.
	{ &bot_cpu_usage, "bot_cpu_usage", "0", 0, 0, qtrue },
	//[/AotCAI]

	//[NOBODYQUE]
	//controls how long the corpses stay before disappearing.  Time in seconds.
	//set 0 to have corpses last
	//forever (at least until the game runs out of map entity space).
	{ &g_corpseRemovalTime, "g_corpseRemovalTime", "10", 0, 0, qtrue },
	//[/NOBODYQUE]

	//[ExpandedMOTD]
	//This message of the day is printed in the center of a player's screen when they first join a server if they 
	//have the appropriate version of OBP running.
	{ &obp_clientMOTD, "obp_clientMOTD", "", CVAR_ARCHIVE, 0, qfalse },
	//This message of the day is printed in the center of a player's screen when they first join a server if they AREN'T
	//running the right version of OBP.
	{ &obp_MOTD, "obp_MOTD", "Welcome to Open Battlefront Project!!!", CVAR_ARCHIVE, 0, qfalse },
	//[/ExpandedMOTD]	

	//[DodgeSys]
	//toggles the use of Body Dodges, which are matrix-like moves that make the players 
	//evade damage in exchange for DP.
	{ &obp_allowBodyDodge, "obp_allowBodyDodge", "1", CVAR_ARCHIVE, 0, qtrue },
	//[/DodgeSys]
	//[FFARespawnTimer]
	{ &obp_ffaRespawnTimer, "obp_ffaRespawnTimer","0",CVAR_ARCHIVE,0,qtrue},
	//[/FFARespawnTimer]
	{ &obp_truebalance, "obp_trueBalance","0",CVAR_ARCHIVE|CVAR_LATCH,0,qtrue},  //[TrueBalance]

	{ &obp_modelscaleEnabled, "obp_modelscaleenabled","1", CVAR_ARCHIVE ,0,qtrue},//[ModelScale]
	{ &m_nerf, "m_nerf", "0", CVAR_INTERNAL | CVAR_SERVERINFO, 0 , qtrue },
	{ &m_grapple, "m_grapple", "0", CVAR_INTERNAL | CVAR_SERVERINFO, 0 , qtrue },
	
	{ &m_grapple_shoot_speed, "grapple_shootspeed", "900", CVAR_ARCHIVE, 0 , qtrue }, //// grapple speed 
	{ &m_enable_grapple, "enable_grapple", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &hookChangeProtectTime, "hookFloodTime", "0", CVAR_ARCHIVE, 0 , qtrue },
	{ &g_allowDropSaber,		 "g_allowDropSaber",		"0", CVAR_INTERNAL, 0, qtrue },	
};

// bk001129 - made static to avoid aliasing
static int gameCvarTableSize = sizeof( gameCvarTable ) / sizeof( gameCvarTable[0] );


void G_InitGame					( int levelTime, int randomSeed, int restart );
void G_RunFrame					( int levelTime );
//Raz: Moved prototype to g_local.h for use by the crash handler
//void G_ShutdownGame				( int restart );
void CheckExitRules				( void );
void G_ROFF_NotetrackCallback	( gentity_t *cent, const char *notetrack);

extern stringID_table_t setTable[];

qboolean G_ParseSpawnVars( qboolean inSubBSP );
void G_SpawnGEntityFromSpawnVars( qboolean inSubBSP );


qboolean NAV_ClearPathToPoint( gentity_t *self, vec3_t pmins, vec3_t pmaxs, vec3_t point, int clipmask, int okToHitEntNum );
qboolean NPC_ClearLOS2( gentity_t *ent, const vec3_t end );
int NAVNEW_ClearPathBetweenPoints(vec3_t start, vec3_t end, vec3_t mins, vec3_t maxs, int ignore, int clipmask);
qboolean NAV_CheckNodeFailedForEnt( gentity_t *ent, int nodeNum );
qboolean G_EntIsUnlockedDoor( int entityNum );
qboolean G_EntIsDoor( int entityNum );
qboolean G_EntIsBreakable( int entityNum );
qboolean G_EntIsRemovableUsable( int entNum );
void CP_FindCombatPointWaypoints( void );

/*
================
vmMain

This is the only way control passes into the module.
This must be the very first function compiled into the .q3vm file
================
*/

/*
 * Native module ABI/capacity signature checked by the OBP engine before the
 * module is allowed to initialise. This prevents stale DLLs from an older
 * executable or OBPS_Engine.pk3 from corrupting shared state.
 */
Q_EXPORT const char *QDECL OBP_GetModuleCompatibility( void )
{
	return OBP_MODULE_COMPATIBILITY_SIGNATURE;
}

Q_EXPORT intptr_t vmMain( int command, intptr_t arg0, intptr_t arg1, intptr_t arg2, intptr_t arg3, intptr_t arg4, intptr_t arg5, intptr_t arg6, intptr_t arg7, intptr_t arg8, intptr_t arg9, intptr_t arg10, intptr_t arg11  ) {
	switch ( command ) {
	case GAME_OBP_SAVEGAME:
		return G_SaveGame((int)arg0);
	case GAME_INIT:
		//[CrashLog]
		//EnableStackTrace();
		//[/CrashLog]
		G_InitGame( arg0, arg1, arg2 );
		return 0;
	case GAME_SHUTDOWN:
		G_ShutdownGame( arg0 );
		//[CrashLog]
		//DisableStackTrace();
		//[/CrashLog]
		return 0;
	case GAME_CLIENT_CONNECT:
		return (intptr_t)ClientConnect( arg0, arg1, arg2 );
	case GAME_CLIENT_THINK:
		ClientThink( arg0, NULL );
		return 0;
	case GAME_CLIENT_USERINFO_CHANGED:
		ClientUserinfoChanged( arg0 );
		return 0;
	case GAME_CLIENT_DISCONNECT:
		ClientDisconnect( arg0 );
		return 0;
	case GAME_CLIENT_BEGIN:
		ClientBegin( arg0, qtrue );
		return 0;
	case GAME_CLIENT_COMMAND:
		ClientCommand( arg0 );
		return 0;
	case GAME_RUN_FRAME:
		G_RunFrame( arg0 );
		return 0;
	case GAME_CONSOLE_COMMAND:
		return ConsoleCommand();
	case BOTAI_START_FRAME:
		return BotAIStartFrame( arg0 );
	case GAME_ROFF_NOTETRACK_CALLBACK:
		G_ROFF_NotetrackCallback( &g_entities[arg0], (const char *)arg1 );
		return 0;
	case GAME_SPAWN_RMG_ENTITY:
		if (G_ParseSpawnVars(qfalse))
		{
			G_SpawnGEntityFromSpawnVars(qfalse);
		}
		return 0;

	//rww - begin icarus callbacks
	case GAME_ICARUS_PLAYSOUND:
		{
			T_G_ICARUS_PLAYSOUND *sharedMem = (T_G_ICARUS_PLAYSOUND *)gSharedBuffer;
			return Q3_PlaySound(sharedMem->taskID, sharedMem->entID, sharedMem->name, sharedMem->channel);
		}
	case GAME_ICARUS_SET:
		{
			T_G_ICARUS_SET *sharedMem = (T_G_ICARUS_SET *)gSharedBuffer;
			return Q3_Set(sharedMem->taskID, sharedMem->entID, sharedMem->type_name, sharedMem->data);
		}
	case GAME_ICARUS_LERP2POS:
		{
			T_G_ICARUS_LERP2POS *sharedMem = (T_G_ICARUS_LERP2POS *)gSharedBuffer;
			if (sharedMem->nullAngles)
			{
				Q3_Lerp2Pos(sharedMem->taskID, sharedMem->entID, sharedMem->origin, NULL, sharedMem->duration);
			}
			else
			{
				Q3_Lerp2Pos(sharedMem->taskID, sharedMem->entID, sharedMem->origin, sharedMem->angles, sharedMem->duration);
			}
		}
		return 0;
	case GAME_ICARUS_LERP2ORIGIN:
		{
			T_G_ICARUS_LERP2ORIGIN *sharedMem = (T_G_ICARUS_LERP2ORIGIN *)gSharedBuffer;
			Q3_Lerp2Origin(sharedMem->taskID, sharedMem->entID, sharedMem->origin, sharedMem->duration);
		}
		return 0;
	case GAME_ICARUS_LERP2ANGLES:
		{
			T_G_ICARUS_LERP2ANGLES *sharedMem = (T_G_ICARUS_LERP2ANGLES *)gSharedBuffer;
			Q3_Lerp2Angles(sharedMem->taskID, sharedMem->entID, sharedMem->angles, sharedMem->duration);
		}
		return 0;
	case GAME_ICARUS_GETTAG:
		{
			T_G_ICARUS_GETTAG *sharedMem = (T_G_ICARUS_GETTAG *)gSharedBuffer;
			return Q3_GetTag(sharedMem->entID, sharedMem->name, sharedMem->lookup, sharedMem->info);
		}
	case GAME_ICARUS_LERP2START:
		{
			T_G_ICARUS_LERP2START *sharedMem = (T_G_ICARUS_LERP2START *)gSharedBuffer;
			Q3_Lerp2Start(sharedMem->entID, sharedMem->taskID, sharedMem->duration);
		}
		return 0;
	case GAME_ICARUS_LERP2END:
		{
			T_G_ICARUS_LERP2END *sharedMem = (T_G_ICARUS_LERP2END *)gSharedBuffer;
			Q3_Lerp2End(sharedMem->entID, sharedMem->taskID, sharedMem->duration);
		}
		return 0;
	case GAME_ICARUS_USE:
		{
			T_G_ICARUS_USE *sharedMem = (T_G_ICARUS_USE *)gSharedBuffer;
			Q3_Use(sharedMem->entID, sharedMem->target);
		}
		return 0;
	case GAME_ICARUS_KILL:
		{
			T_G_ICARUS_KILL *sharedMem = (T_G_ICARUS_KILL *)gSharedBuffer;
			Q3_Kill(sharedMem->entID, sharedMem->name);
		}
		return 0;
	case GAME_ICARUS_REMOVE:
		{
			T_G_ICARUS_REMOVE *sharedMem = (T_G_ICARUS_REMOVE *)gSharedBuffer;
			Q3_Remove(sharedMem->entID, sharedMem->name);
		}
		return 0;
	case GAME_ICARUS_PLAY:
		{
			T_G_ICARUS_PLAY *sharedMem = (T_G_ICARUS_PLAY *)gSharedBuffer;
			Q3_Play(sharedMem->taskID, sharedMem->entID, sharedMem->type, sharedMem->name);
		}
		return 0;
	case GAME_ICARUS_GETFLOAT:
		{
			T_G_ICARUS_GETFLOAT *sharedMem = (T_G_ICARUS_GETFLOAT *)gSharedBuffer;
			return Q3_GetFloat(sharedMem->entID, sharedMem->type, sharedMem->name, &sharedMem->value);
		}
	case GAME_ICARUS_GETVECTOR:
		{
			T_G_ICARUS_GETVECTOR *sharedMem = (T_G_ICARUS_GETVECTOR *)gSharedBuffer;
			return Q3_GetVector(sharedMem->entID, sharedMem->type, sharedMem->name, sharedMem->value);
		}
	case GAME_ICARUS_GETSTRING:
		{
			T_G_ICARUS_GETSTRING *sharedMem = (T_G_ICARUS_GETSTRING *)gSharedBuffer;
			int r;
			char *crap = NULL; //I am sorry for this -rww
			char **morecrap = &crap; //and this
			r = Q3_GetString(sharedMem->entID, sharedMem->type, sharedMem->name, morecrap);

			if (crap)
			{ //success!
				Q_strncpyz(sharedMem->value, crap, sizeof(sharedMem->value));
			}


			return r;
		}
	case GAME_ICARUS_SOUNDINDEX:
		{
			T_G_ICARUS_SOUNDINDEX *sharedMem = (T_G_ICARUS_SOUNDINDEX *)gSharedBuffer;
			G_SoundIndex(sharedMem->filename);
		}
		return 0;
	case GAME_ICARUS_GETSETIDFORSTRING:
		{
			T_G_ICARUS_GETSETIDFORSTRING *sharedMem = (T_G_ICARUS_GETSETIDFORSTRING *)gSharedBuffer;
			return GetIDForString(setTable, sharedMem->string);
		}
	//rww - end icarus callbacks

	case GAME_NAV_CLEARPATHTOPOINT:
		return NAV_ClearPathToPoint(&g_entities[arg0], (float *)arg1, (float *)arg2, (float *)arg3, arg4, arg5);
	case GAME_NAV_CLEARLOS:
		return NPC_ClearLOS2(&g_entities[arg0], (const float *)arg1);
	case GAME_NAV_CLEARPATHBETWEENPOINTS:
		return NAVNEW_ClearPathBetweenPoints((float *)arg0, (float *)arg1, (float *)arg2, (float *)arg3, arg4, arg5);
	case GAME_NAV_CHECKNODEFAILEDFORENT:
		return NAV_CheckNodeFailedForEnt(&g_entities[arg0], arg1);
	case GAME_NAV_ENTISUNLOCKEDDOOR:
		return G_EntIsUnlockedDoor(arg0);
	case GAME_NAV_ENTISDOOR:
		return G_EntIsDoor(arg0);
	case GAME_NAV_ENTISBREAKABLE:
		return G_EntIsBreakable(arg0);
	case GAME_NAV_ENTISREMOVABLEUSABLE:
		return G_EntIsRemovableUsable(arg0);
	case GAME_NAV_FINDCOMBATPOINTWAYPOINTS:
		CP_FindCombatPointWaypoints();
		return 0;
	case GAME_GETITEMINDEXBYTAG:
		return BG_GetItemIndexByTag(arg0, arg1);
	}

	return -1;
}


void QDECL G_Printf( const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, fmt);
	Q_vsnprintf( text, sizeof( text ), fmt, argptr );
	va_end (argptr);

	trap_Printf( text );
}

void QDECL G_Error( const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, fmt);
	Q_vsnprintf( text, sizeof( text ), fmt, argptr );
	va_end (argptr);

	trap_Error( text );
}

/*
================
G_FindTeams

Chain together all entities with a matching team field.
Entity teams are used for item groups and multi-entity mover groups.

All but the first will have the FL_TEAMSLAVE flag set and teammaster field set
All but the last will have the teamchain field set to the next one
================
*/
void G_FindTeams( void ) {
	gentity_t	*e, *e2;
	int		i, j;
	int		c, c2;

	c = 0;
	c2 = 0;
	for ( i=1, e=g_entities+i ; i < level.num_entities ; i++,e++ ){
		if (!e->inuse)
			continue;
		if (!e->team)
			continue;
		if (e->flags & FL_TEAMSLAVE)
			continue;
		if (e->r.contents==CONTENTS_TRIGGER)
			continue;//triggers NEVER link up in teams!
		e->teammaster = e;
		c++;
		c2++;
		for (j=i+1, e2=e+1 ; j < level.num_entities ; j++,e2++)
		{
			if (!e2->inuse)
				continue;
			if (!e2->team)
				continue;
			if (e2->flags & FL_TEAMSLAVE)
				continue;
			if (!strcmp(e->team, e2->team))
			{
				c2++;
				e2->teamchain = e->teamchain;
				e->teamchain = e2;
				e2->teammaster = e;
				e2->flags |= FL_TEAMSLAVE;

				// make sure that targets only point at the master
				if ( e2->targetname ) {
					e->targetname = e2->targetname;
					e2->targetname = NULL;
				}
			}
		}
	}

//	G_Printf ("%i teams with %i entities\n", c, c2);
}

void G_RemapTeamShaders( void ) {
#if 0
	char string[1024];
	float f = level.time * 0.001;
	Com_sprintf( string, sizeof(string), "team_icon/%s_red", g_redteam.string );
	AddRemap("textures/ctf2/redteam01", string, f); 
	AddRemap("textures/ctf2/redteam02", string, f); 
	Com_sprintf( string, sizeof(string), "team_icon/%s_blue", g_blueteam.string );
	AddRemap("textures/ctf2/blueteam01", string, f); 
	AddRemap("textures/ctf2/blueteam02", string, f); 
	trap_SetConfigstring(CS_SHADERSTATE, BuildShaderStateConfig());
#endif
}


/*
=================
G_RegisterCvars
=================
*/
void G_RegisterCvars( void ) {
	int			i;
	cvarTable_t	*cv;
	qboolean remapped = qfalse;

	for ( i = 0, cv = gameCvarTable ; i < gameCvarTableSize ; i++, cv++ ) {
		trap_Cvar_Register( cv->vmCvar, cv->cvarName,
			cv->defaultString, cv->cvarFlags );
		if ( cv->vmCvar )
			cv->modificationCount = cv->vmCvar->modificationCount;

		if (cv->teamShader) {
			remapped = qtrue;
		}
	}

	if (remapped) {
		G_RemapTeamShaders();
	}

	// check some things
	if ( g_gametype.integer < 0 || g_gametype.integer >= GT_MAX_GAME_TYPE ) {
		G_Printf( "g_gametype %i is out of range, defaulting to FFA (%i)\n", g_gametype.integer, GT_FFA );
		trap_Cvar_Set( "g_gametype", va("%i", GT_FFA) );
	}

	level.warmupModificationCount = g_warmup.modificationCount;
}

/*
=================
G_UpdateCvars
=================
*/
void G_UpdateCvars( void ) {
	int			i;
	cvarTable_t	*cv;
	qboolean remapped = qfalse;

	for ( i = 0, cv = gameCvarTable ; i < gameCvarTableSize ; i++, cv++ ) {
		if ( cv->vmCvar ) {
			trap_Cvar_Update( cv->vmCvar );

			if ( cv->modificationCount != cv->vmCvar->modificationCount ) {
				cv->modificationCount = cv->vmCvar->modificationCount;

				if ( cv->trackChange ) {
					trap_SendServerCommand( -1, va((char *)OBP_ServerFormat("print", "OBP_EVENTS_SERVER_S_CHANGED_TO_S_5ABE1E02FD", "Server: %s changed to %s\n", "print \"Server: %s changed to %s\n\""), 
						cv->cvarName, cv->vmCvar->string ) );
				}

				if (cv->teamShader) {
					remapped = qtrue;
				}				
			}
		}
	}

	if (remapped) {
		G_RemapTeamShaders();
	}
}

char gSharedBuffer[MAX_G_SHARED_BUFFER_SIZE];

void WP_SaberLoadParms( void );
void BG_VehicleLoadParms( void );

/*
============
G_InitGame

============
*/
extern void RemoveAllWP(void);
extern void BG_ClearVehicleParseParms(void);

//[AdminCommands]
extern void G_LoadIPBans(void);
//[/AdminCommands]

//[CoOp]
extern void InitSpawnScriptValues(void);
//[/CoOp]

//[OLDGAMETYPES]
extern gentity_t *SelectRandomDeathmatchSpawnPoint( void );
extern void SP_info_jedimaster_start(gentity_t *ent);
//[/OLDGAMETYPES]

//[CoOpEditor]
extern void Load_Autosaves(void);
//[/CoOpEditor]

//[BugFix44]
extern void G_LoadArenas(void);
//[/BugFix44]

void SP_light( gentity_t *self );//[Experimental]


extern void BG_ResetAlloc(void);
extern void G_PrimeCampaignTrainOrigins(void);
void G_InitGame( int levelTime, int randomSeed, int restart ) {
	int					i;
	vmCvar_t	mapname;
	vmCvar_t	ckSum;
	//[RawMapName]
	char		cs[MAX_INFO_STRING];
	//[/RawMapName]
	gentity_t*light=NULL;//[Experimental]

	//Init RMG to 0, it will be autoset to 1 if there is terrain on the level.
	trap_Cvar_Set("RMG", "0");
	g_RMG.integer = 0;

	//Clean up any client-server ghoul2 instance attachments that may still exist exe-side
	trap_G2API_CleanEntAttachments();
	BG_ResetAlloc();   // REQUIRED
	G_ResetEntityPools();
	NPC_ResetPoolPointers();
	BG_InitAnimsets(); //clear it out

	B_InitAlloc(); //make sure everything is clean

	trap_SV_RegisterSharedMemory(gSharedBuffer);

	//Load external vehicle data
	BG_VehicleLoadParms();

	G_Printf ("------- Game Initialization -------\n");
	G_Printf ("gamename: %s\n", GAMEVERSION);
	G_Printf ("gamedate: %s\n", __DATE__);

	srand( randomSeed );

	G_RegisterCvars();

	//[AdminCommands]
	//G_ProcessIPBans();
	G_LoadIPBans();
	//[/AdminCommands]

	G_InitMemory();

	// set some level globals
	memset( &level, 0, sizeof( level ) );
	level.time = levelTime;
	level.startTime = levelTime;
	/* R95 map-cycle safety: raw .nav rebuild scratch is process-static. */
	navCalcPathTime = 0;
	NAV_ClearStoredWaypoints();
	OBP_ResetEntityLifecycleStats();
	OBP_ResetEntityAllocatorState();
	G_ResetConfigstringIndexCache();
	OBP_ResetAISchedulingStats();

	level.snd_fry = G_SoundIndex("sound/player/fry.wav");	// FIXME standing in lava / slime

	level.snd_hack = G_SoundIndex("sound/player/hacking.wav");
	level.snd_medHealed = G_SoundIndex("sound/player/supp_healed.wav");
	level.snd_medSupplied = G_SoundIndex("sound/player/supp_supplied.wav");

	//trap_SP_RegisterServer("mp_svgame");

	//[RawMapName]
	trap_GetServerinfo( cs, sizeof( cs ) );
	Q_strncpyz( level.rawmapname, Info_ValueForKey( cs, "mapname" ), sizeof(level.rawmapname) );
	//[/RawMapName]

	if ( g_log.string[0] ) {
		if ( g_logSync.integer ) {
			trap_FS_FOpenFile( g_log.string, &level.logFile, FS_APPEND_SYNC );
		} else {
			trap_FS_FOpenFile( g_log.string, &level.logFile, FS_APPEND );
		}
		if ( !level.logFile ) {
			G_Printf( "WARNING: Couldn't open logfile: %s\n", g_log.string );
		} else {
			char	serverinfo[MAX_INFO_STRING];

			trap_GetServerinfo( serverinfo, sizeof( serverinfo ) );

			G_LogPrintf("------------------------------------------------------------\n" );
			G_LogPrintf("InitGame: %s\n", serverinfo );
		}
	} else {
		G_Printf( "Not logging to disk.\n" );
	}

	G_LogWeaponInit();

	G_InitWorldSession();

	// initialize all entities for this game
	memset( g_entities, 0, MAX_GENTITIES * sizeof(g_entities[0]) );
	G_AIOrdnanceReset( NULL );
	level.gentities = g_entities;

	// initialize all clients for this game
	level.maxclients = g_maxclients.integer;
	memset( g_clients, 0, MAX_CLIENTS * sizeof(g_clients[0]) );
	level.clients = g_clients;

	// set client fields on player ents
	for ( i=0 ; i<level.maxclients ; i++ ) {
		g_entities[i].client = level.clients + i;
	}

	// always leave room for the max number of clients,
	// even if they aren't all used, so numbers inside that
	// range are NEVER anything but clients
	level.num_entities = MAX_CLIENTS;

	// let the server system know where the entites are
	trap_LocateGameData( level.gentities, level.num_entities, sizeof( gentity_t ), 
		&level.clients[0].ps, sizeof( level.clients[0] ) );

	//Load sabers.cfg data
	WP_SaberLoadParms();

	NPC_InitGame();
	
	TIMER_Clear();
	//
	//ICARUS INIT START

//	Com_Printf("------ ICARUS Initialization ------\n");

	trap_ICARUS_Init();

//	Com_Printf ("-----------------------------------\n");

	//ICARUS INIT END
	//

	//[NOBODYQUE]
	//we don't want to use a reserved body que system anymore.
	// reserve some spots for dead player bodies
	//InitBodyQue();
	//[/NOBODYQUE]

	//[CoOp]
	//initialize the spawn values used to override the defaults used by spawns
	//for ICARUS scripts
	InitSpawnScriptValues();
	G_CampaignInit();
	//[/CoOp]

	ClearRegisteredItems();

	//make sure saber data is loaded before this! (so we can precache the appropriate hilts)
	InitSiegeMode();

	trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );
	trap_Cvar_Register( &ckSum, "sv_mapChecksum", "", CVAR_ROM );

	//[RawMapName]
	navCalculatePaths	= ( trap_Nav_Load( level.rawmapname, ckSum.integer ) == qfalse );
	//navCalculatePaths	= ( trap_Nav_Load( mapname.string, ckSum.integer ) == qfalse );
	//[/RawMapName]

	// parse the key/value pairs and spawn gentities
	G_SpawnEntitiesFromString(qfalse);
	if (BG_IsCooperativeGametype(g_gametype.integer))
		G_PrimeCampaignTrainOrigins();

	// general initialization
	G_FindTeams();

	// make sure we have flags for CTF, etc
	if( BG_IsTeamGametype(g_gametype.integer) ) {
		G_CheckTeamItems();
	}
	else if ( g_gametype.integer == GT_JEDIMASTER )
	{
		trap_SetConfigstring ( CS_CLIENT_JEDIMASTER, "-1" );
	}

	if (g_gametype.integer == GT_POWERDUEL)
	{
		trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("-1|-1|-1") );
	}
	else
	{
		trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("-1|-1") );
	}
// nmckenzie: DUEL_HEALTH: Default.
	trap_SetConfigstring ( CS_CLIENT_DUELHEALTHS, va("-1|-1|!") );
	trap_SetConfigstring ( CS_CLIENT_DUELWINNER, va("-1") );

	SaveRegisteredItems();

	//G_Printf ("-----------------------------------\n");

	if( BG_IsCooperativeGametype(g_gametype.integer) || trap_Cvar_VariableIntegerValue( "com_buildScript" ) ) {
		G_ModelIndex( SP_PODIUM_MODEL );
		G_SoundIndex( "sound/player/gurp1.wav" );
		G_SoundIndex( "sound/player/gurp2.wav" );
	}

	if ( trap_Cvar_VariableIntegerValue( "bot_enable" ) ) {
		BotAISetup( restart );
		BotAILoadMap( restart );
		G_InitBots( restart );
	//[BugFix44]
	//}
	} else {
		// We still want to load arenas even if bot_enable is off so that 
		// g_autoMapCycle can work let alone any other code that relies on 
		// using arena information that normally wouldn't be loaded :Nervous
		G_LoadArenas();
	}
	//[/BugFix44]

	G_RemapTeamShaders();

	if ( g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL )
	{
		G_LogPrintf("Duel Tournament Begun: kill limit %d, win limit: %d\n", g_fraglimit.integer, g_duel_fraglimit.integer );
	}

	if ( navCalculatePaths )
	{//not loaded - need to calc paths
		navCalcPathTime = level.time + START_TIME_NAV_CALC;//make sure all ents are in and linked
	}
	else
	{//loaded
		//FIXME: if this is from a loadgame, it needs to be sure to write this 
		//out whenever you do a savegame since the edges and routes are dynamic...
		//OR: always do a navigator.CheckBlockedEdges() on map startup after nav-load/calc-paths
		//navigator.pathsCalculated = qtrue;//just to be safe?  Does this get saved out?  No... assumed
		trap_Nav_SetPathsCalculated(qtrue);
		//need to do this, because combatpoint waypoints aren't saved out...?
		CP_FindCombatPointWaypoints();
		navCalcPathTime = 0;

		/*
		if ( g_eSavedGameJustLoaded == eNO )
		{//clear all the failed edges unless we just loaded the game (which would include failed edges)
			trap_Nav_ClearAllFailedEdges();
		}
		*/
		//No loading games in MP.
	}

	if (g_gametype.integer == GT_SIEGE)
	{ //just get these configstrings registered now...
		int i = 0;
		while (i < MAX_CUSTOM_SIEGE_SOUNDS)
		{
			if (!bg_customSiegeSoundNames[i])
			{
				break;
			}
			G_SoundIndex((char *)bg_customSiegeSoundNames[i]);
			i++;
		}
	}

	//[HolocronFiles]
	// Create Holocrons from holocron file. - unique1 added.
	if (g_gametype.integer == GT_HOLOCRON)
		AOTCTC_Create_Holocrons();
	//[/HolocronFiles]

	//[CoOpEditor]
	if (BG_IsCooperativeGametype(g_gametype.integer))
	{//load in all the manually added savepoints
		Load_Autosaves();
	}
	//[/CoOpEditor]

	//[OLDGAMETYPES]
	if (g_gametype.integer == GT_JEDIMASTER)
	{//make sure that there's a jedimaster saber spawn point.
		gentity_t *jmsaber = NULL;
		int i = 0;
		for(i = 0; i < level.num_entities; i++)
		{//scan for jmsaber
			if(g_entities[i].isSaberEntity)
			{
				jmsaber = &g_entities[i];
				break;
			}
		}

		if(!jmsaber)
		{//no JM saber found.  Drop one at one of the player spawnpoints
			gentity_t *spawnpoint = SelectRandomDeathmatchSpawnPoint();

			if(!spawnpoint)
			{//this is bad.
				G_Error("Couldn't find an FFA spawnpoint to drop the jedimaster saber at!\n");
				return;
			}

			//create spawnpoint
			jmsaber = G_Spawn();

			G_SetOrigin(jmsaber, spawnpoint->s.origin); 
			SP_info_jedimaster_start(jmsaber);
		}
	}
	//[/OLDGAMETYPES]

	//[Experimental]
#ifdef SUN
	{
		gentity_t*sun;
		int i=0;
		for(i=0;i<level.num_entities;i++)
		{
			light=&g_entities[i];
			
			if(light)
			{
				if(Q_stricmp(light->classname,"light")==0)
				{
					sun=&g_entities[i];
					sun=light;
					G_FreeEntity(light);
				}
			}
		}
		sun=G_Spawn();
		//Q_strncpyz(sun->classname,"light",sizeof(sun->classname));
		sun->classname="light";
		sun->targetname="SUN";
		SP_light(sun);
	}
#endif
	//[/Experimental]
}



/*
=================
G_ShutdownGame
=================
*/
//[AdminCommands]
extern void G_SaveBanIP( void );
//[/AdminCommands]


//[DynamicMemory_Vehicles]
void BG_VehicleUnloadParms( void );
//[/DynamicMemory_Vehicles]
void G_ShutdownGame( int restart ) {
	int i = 0;
	gentity_t *ent;
	G_CampaignStopCinematicSkip();

//	G_Printf ("==== ShutdownGame ====\n");

	//[AdminCommands]
	G_SaveBanIP();
	//[/AdminCommands]

	G_FlushG2KillQueue();
	G_CleanAllFakeClients(); //get rid of dynamically allocated fake client structs.

	BG_ClearAnimsets(); //free all dynamic allocations made through the engine

//[DynamicMemory_Vehicles]
	BG_VehicleUnloadParms();
//[/DynamicMemory_Vehicles]

//	Com_Printf("... Gameside GHOUL2 Cleanup\n");
	while (i < MAX_GENTITIES)
	{ //clean up all the ghoul2 instances
		ent = &g_entities[i];

		if (ent->ghoul2)
		{
			// An empty Ghoul2 wrapper still owns heap memory and must be deleted.
			trap_G2API_CleanGhoul2Models(&ent->ghoul2);
			ent->ghoul2 = NULL;
		}
		if (ent->client)
		{
			int j = 0;

			while (j < MAX_SABERS)
			{
				if (ent->client->weaponGhoul2[j])
				{
					trap_G2API_CleanGhoul2Models(&ent->client->weaponGhoul2[j]);
				}
				j++;
			}
		}
		i++;
	}
	if (g2SaberInstance)
	{
		trap_G2API_CleanGhoul2Models(&g2SaberInstance);
		g2SaberInstance = NULL;
	}
	if (precachedKyle)
	{
		trap_G2API_CleanGhoul2Models(&precachedKyle);
		precachedKyle = NULL;
	}
	/* Release the R188 E-Web spawn template with all other Ghoul2 assets. */
	{
		extern void EWebClearPrecache(void);
		EWebClearPrecache();
	}

	G_ResetEntityPools();
	NPC_ResetPoolPointers();

//	Com_Printf ("... ICARUS_Shutdown\n");
	trap_ICARUS_Shutdown ();	//Shut ICARUS down

//	Com_Printf ("... Reference Tags Cleared\n");
	TAG_Init();	//Clear the reference tags

	G_LogWeaponOutput();

	if ( level.logFile ) {
		G_LogPrintf("ShutdownGame:\n" );
		G_LogPrintf("------------------------------------------------------------\n" );
		trap_FS_FCloseFile( level.logFile );
	}

	// write all the client session data so we can get it back
	G_WriteSessionData();

	trap_ROFF_Clean();

	if ( trap_Cvar_VariableIntegerValue( "bot_enable" ) ) {
		BotAIShutdown( restart );
	}

	/*
	 * Explicitly release navigation state while this map still owns it.
	 * The engine also frees navigator data when unbinding/restarting game,
	 * so NAV_Shutdown() is intentionally safe to call twice.
	 */
	navCalcPathTime = 0;
	NAV_ClearStoredWaypoints();
	NAV_Shutdown();

	B_CleanupAlloc(); //clean up all allocations made with B_Alloc
}



//===================================================================

#ifndef GAME_HARD_LINKED
// this is only here so the functions in q_shared.c and bg_*.c can link

void QDECL Com_Error ( int level, const char *error, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, error);
	Q_vsnprintf( text, sizeof( text ), error, argptr );
	va_end (argptr);

	G_Error( "%s", text);
}

void QDECL Com_Printf( const char *msg, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, msg);
	Q_vsnprintf( text, sizeof( text ), msg, argptr );
	va_end (argptr);

	G_Printf ("%s", text);
}

#endif

/*
========================================================================

PLAYER COUNTING / SCORE SORTING

========================================================================
*/


/*
=====================
G_ShouldAutoQueueClient

Auto-join disabled should only protect human players from being pulled out of
free spectator state just because they connected. Bots may still be used to
fill Duel/Power Duel slots, and humans who explicitly pressed Join Game are
queued by SetTeam() as TEAM_SPECTATOR + SPECTATOR_NOT.
=====================
*/
static qboolean G_ShouldAutoQueueClient( int clientNum, qboolean powerDuel )
{
	gclient_t *client = &level.clients[clientNum];
	qboolean isBot = (g_entities[clientNum].r.svFlags & SVF_BOT) ? qtrue : qfalse;

	if ( client->pers.connected != CON_CONNECTED ) {
		return qfalse;
	}
	if ( client->sess.sessionTeam != TEAM_SPECTATOR ) {
		return qfalse;
	}
	if ( client->sess.spectatorState == SPECTATOR_SCOREBOARD ||
		client->sess.spectatorClient < 0 ) {
		return qfalse;
	}

	if ( !g_teamAutoJoin.integer && !isBot &&
		client->sess.spectatorState != SPECTATOR_NOT ) {
		if ( (powerDuel && g_debugPowerDuelQueue.integer) ||
			(!powerDuel && g_debugDuelQueue.integer) ||
			g_debugAutoJoin.integer ) {
			G_Printf( "%s queue: keeping human %i as free spectator because g_teamAutoJoin is 0\n",
				powerDuel ? "PowerDuel" : "Duel", clientNum );
		}
		return qfalse;
	}

	return qtrue;
}

static int G_DuelRoundsPlayed( gclient_t *client )
{
	return client->sess.wins + client->sess.losses;
}

/*
=====================
G_DuelQueueCandidateIsBetter

g_duelQueueMode:
0 = classic spectatorTime queue
1 = fewest rounds fought, then spectatorTime (default)
2 = humans before bots, then fewest rounds, then spectatorTime
3 = random among equally least-used candidates
=====================
*/
static qboolean G_DuelQueueCandidateIsBetter( int candidateNum, gclient_t *bestClient )
{
	gclient_t *candidate = &level.clients[candidateNum];
	int mode = g_duelQueueMode.integer;

	if ( !bestClient ) {
		return qtrue;
	}

	if ( mode == 2 ) {
		qboolean candidateBot = (g_entities[candidateNum].r.svFlags & SVF_BOT) ? qtrue : qfalse;
		int bestNum = bestClient - level.clients;
		qboolean bestBot = (g_entities[bestNum].r.svFlags & SVF_BOT) ? qtrue : qfalse;

		if ( candidateBot != bestBot ) {
			return bestBot ? qtrue : qfalse;
		}
	}

	if ( mode >= 1 ) {
		int candidateRounds = G_DuelRoundsPlayed( candidate );
		int bestRounds = G_DuelRoundsPlayed( bestClient );

		if ( candidateRounds != bestRounds ) {
			return candidateRounds < bestRounds;
		}

		if ( mode == 3 ) {
			return Q_irand( 0, 1 ) ? qtrue : qfalse;
		}
	}

	return candidate->sess.spectatorTime < bestClient->sess.spectatorTime;
}

static void G_DebugDuelQueuePick( qboolean powerDuel, const char *reason, int clientNum, int duelTeam )
{
	if ( (powerDuel && !g_debugPowerDuelQueue.integer) ||
		(!powerDuel && !g_debugDuelQueue.integer) ) {
		return;
	}

	if ( clientNum < 0 ) {
		G_Printf( "%s queue: no candidate for %s\n", powerDuel ? "PowerDuel" : "Duel", reason );
		return;
	}

	G_Printf( "%s queue: selected client %i for %s%s%s, rounds=%i, spectatorTime=%i\n",
		powerDuel ? "PowerDuel" : "Duel",
		clientNum,
		reason,
		powerDuel ? " team=" : "",
		(powerDuel && duelTeam == DUELTEAM_LONE) ? "LONE" :
			((powerDuel && duelTeam == DUELTEAM_DOUBLE) ? "DOUBLE" : ""),
		G_DuelRoundsPlayed( &level.clients[clientNum] ),
		level.clients[clientNum].sess.spectatorTime );
}

/*
=============
AddTournamentPlayer

If there are less than two tournament players, put a
spectator in the game and restart
=============
*/
void AddTournamentPlayer( void ) {
	int			i;
	gclient_t	*client;
	gclient_t	*nextInLine;
	int			nextClientNum;

	if ( level.numPlayingClients >= 2 ) {
		return;
	}

	// never change during intermission
//	if ( level.intermissiontime ) {
//		return;
//	}

	nextInLine = NULL;
	nextClientNum = -1;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		client = &level.clients[i];

		if ( !G_ShouldAutoQueueClient( i, qfalse ) ) {
			continue;
		}
		if (!g_allowHighPingDuelist.integer && client->ps.ping >= 999)
		{ //don't add people who are lagging out if cvar is not set to allow it.
			continue;
		}

		// Fair Duel rotation is controlled by g_duelQueueMode, but still uses
		// spectatorTime as the final stable tie-breaker.  This keeps bots able
		// to start bot-only Duel rounds while humans with g_teamAutoJoin 0 only
		// enter after pressing Join Game.
		if ( G_DuelQueueCandidateIsBetter( i, nextInLine ) ) {
			nextInLine = client;
			nextClientNum = i;
		}
	}

	if ( !nextInLine ) {
		G_DebugDuelQueuePick( qfalse, "open Duel slot", -1, DUELTEAM_FREE );
		return;
	}

	level.warmupTime = -1;

	G_DebugDuelQueuePick( qfalse, "open Duel slot", nextClientNum, DUELTEAM_FREE );

	// Clear stale private-duel state before promoting a client into the public
	// Duel tournament slot.  Private duel flags can make bot AI reject the
	// current tournament opponent.
	nextInLine->ps.duelInProgress = qfalse;
	nextInLine->ps.duelIndex = ENTITYNUM_NONE;

	// set them to free-for-all team
	SetTeam( &g_entities[ nextClientNum ], "f" );
}

/*
=======================
RemoveTournamentLoser

Make the loser a spectator at the back of the line
=======================
*/
void RemoveTournamentLoser( void ) {
	int			clientNum;

	if ( level.numPlayingClients != 2 ) {
		return;
	}

	clientNum = level.sortedClients[1];

	if ( level.clients[ clientNum ].pers.connected != CON_CONNECTED ) {
		return;
	}

	// Clear stale private-duel state before moving the loser back to queue.
	level.clients[ clientNum ].ps.duelInProgress = qfalse;
	level.clients[ clientNum ].ps.duelIndex = ENTITYNUM_NONE;

	// make them a spectator
	SetTeam( &g_entities[ clientNum ], "s" );
}

void G_PowerDuelCount(int *loners, int *doubles, qboolean countSpec)
{
	int i = 0;
	gclient_t *cl;

	while (i < MAX_CLIENTS)
	{
		cl = g_entities[i].client;

		if (g_entities[i].inuse && cl && (countSpec || cl->sess.sessionTeam != TEAM_SPECTATOR))
		{
			if (cl->sess.duelTeam == DUELTEAM_LONE)
			{
				(*loners)++;
			}
			else if (cl->sess.duelTeam == DUELTEAM_DOUBLE)
			{
				(*doubles)++;
			}
		}
		i++;
	}
}

qboolean g_duelAssigning = qfalse;
void AddPowerDuelPlayers( void )
{
	int			i;
	int			loners = 0;
	int			doubles = 0;
	int			nonspecLoners = 0;
	int			nonspecDoubles = 0;
	gclient_t	*client;
	gclient_t	*nextInLine;
	int			nextClientNum;
	int			desiredDuelTeam;

	if ( level.numPlayingClients >= 3 )
	{
		return;
	}

	G_PowerDuelCount(&nonspecLoners, &nonspecDoubles, qfalse);
	if (nonspecLoners >= 1 && nonspecDoubles >= 2)
	{ //we have enough people, stop
		return;
	}

	// Fill only the currently missing active Power Duel slots.  Do not assign
	// DUELTEAM_LONE/DUELTEAM_DOUBLE to clients who are still merely waiting as
	// spectators; queued spectators should remain TEAM_SPECTATOR + DUELTEAM_FREE
	// until they are actually selected to enter an active slot.
	loners = nonspecLoners;
	doubles = nonspecDoubles;
	desiredDuelTeam = DUELTEAM_FREE;

	if ( loners < 1 )
	{
		desiredDuelTeam = DUELTEAM_LONE;
	}
	else if ( doubles < 2 )
	{
		desiredDuelTeam = DUELTEAM_DOUBLE;
	}
	else
	{
		return;
	}

	nextInLine = NULL;
	nextClientNum = -1;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		client = &level.clients[i];

		if ( !G_ShouldAutoQueueClient( i, qtrue ) ) {
			continue;
		}

		// A clean queued spectator has DUELTEAM_FREE and may be selected for
		// whichever side is currently missing.  If a client already has a
		// duelTeam from an explicit /duelteam command, only use them when that
		// matching side is the missing side.
		if ( client->sess.duelTeam != DUELTEAM_FREE &&
			client->sess.duelTeam != desiredDuelTeam ) {
			continue;
		}

		// Fair Power Duel rotation uses the same configurable rule as Duel, but
		// applies it to the currently missing side/team slot.
		if ( G_DuelQueueCandidateIsBetter( i, nextInLine ) ) {
			nextInLine = client;
			nextClientNum = i;
		}
	}

	if ( !nextInLine ) {
		G_DebugDuelQueuePick( qtrue,
			desiredDuelTeam == DUELTEAM_LONE ? "missing lone slot" : "missing double slot",
			-1, desiredDuelTeam );
		return;
	}

	level.warmupTime = -1;

	G_DebugDuelQueuePick( qtrue,
		desiredDuelTeam == DUELTEAM_LONE ? "missing lone slot" : "missing double slot",
		nextClientNum, desiredDuelTeam );

	// Assign the Power Duel side only now, when the client is actually being
	// promoted out of spectator into an active slot.  Everyone else remains a
	// normal queued spectator with DUELTEAM_FREE and no Power Duel overhead icon.
	nextInLine->sess.duelTeam = desiredDuelTeam;
	nextInLine->ps.duelInProgress = qfalse;
	nextInLine->ps.duelIndex = ENTITYNUM_NONE;

	// set them to free-for-all team
	SetTeam( &g_entities[ nextClientNum ], "f" );

	//Call recursively until everyone is in
	AddPowerDuelPlayers();
}

qboolean g_dontFrickinCheck = qfalse;

void RemovePowerDuelLosers(void)
{
	int remClients[3];
	int remNum = 0;
	int i = 0;
	gclient_t *cl;
	

	while (i < MAX_CLIENTS && remNum < 3)
	{
		//cl = &level.clients[level.sortedClients[i]];
		cl = &level.clients[i];

		if (cl->pers.connected == CON_CONNECTED)
		{
			if ((cl->ps.stats[STAT_HEALTH] <= 0 || cl->iAmALoser) &&
				(cl->sess.sessionTeam != TEAM_SPECTATOR || cl->iAmALoser))
			{ //he was dead or he was spectating as a loser
                remClients[remNum] = cl->ps.clientNum;
				remNum++;
			}
		}

		i++;
	}

	if (!remNum)
	{ //Time ran out or something? Oh well, just remove the main guy.
		remClients[remNum] = level.sortedClients[0];
		remNum++;
	}

	i = 0;
	while (i < remNum)
	{ //set them all to spectator
		SetTeam( &g_entities[ remClients[i] ], "s" );
		i++;
	}

	g_dontFrickinCheck = qfalse;

	//recalculate stuff now that we have reset teams.
	CalculateRanks();

}

void RemoveDuelDrawLoser(void)
{
	int clFirst = 0;
	int clSec = 0;
	int clFailure = 0;

	if ( level.clients[ level.sortedClients[0] ].pers.connected != CON_CONNECTED )
	{
		return;
	}
	if ( level.clients[ level.sortedClients[1] ].pers.connected != CON_CONNECTED )
	{
		return;
	}

	clFirst = level.clients[ level.sortedClients[0] ].ps.stats[STAT_HEALTH] + level.clients[ level.sortedClients[0] ].ps.stats[STAT_ARMOR];
	clSec = level.clients[ level.sortedClients[1] ].ps.stats[STAT_HEALTH] + level.clients[ level.sortedClients[1] ].ps.stats[STAT_ARMOR];

	if (clFirst > clSec)
	{
		clFailure = 1;
	}
	else if (clSec > clFirst)
	{
		clFailure = 0;
	}
	else
	{
		clFailure = 2;
	}

	if (clFailure != 2)
	{
		level.clients[ level.sortedClients[clFailure] ].ps.duelInProgress = qfalse;
		level.clients[ level.sortedClients[clFailure] ].ps.duelIndex = ENTITYNUM_NONE;
		SetTeam( &g_entities[ level.sortedClients[clFailure] ], "s" );
	}
	else
	{ //we could be more elegant about this, but oh well.
		level.clients[ level.sortedClients[1] ].ps.duelInProgress = qfalse;
		level.clients[ level.sortedClients[1] ].ps.duelIndex = ENTITYNUM_NONE;
		SetTeam( &g_entities[ level.sortedClients[1] ], "s" );
	}
}

/*
=======================
RemoveTournamentWinner
=======================
*/
void RemoveTournamentWinner( void ) {
	int			clientNum;

	if ( level.numPlayingClients != 2 ) {
		return;
	}

	clientNum = level.sortedClients[0];

	if ( level.clients[ clientNum ].pers.connected != CON_CONNECTED ) {
		return;
	}

	// make them a spectator
	SetTeam( &g_entities[ clientNum ], "s" );
}

/*
=======================
AdjustTournamentScores
=======================
*/
void AdjustTournamentScores( void ) {
	int			clientNum;

	if (level.clients[level.sortedClients[0]].ps.persistant[PERS_SCORE] ==
		level.clients[level.sortedClients[1]].ps.persistant[PERS_SCORE] &&
		level.clients[level.sortedClients[0]].pers.connected == CON_CONNECTED &&
		level.clients[level.sortedClients[1]].pers.connected == CON_CONNECTED)
	{
		int clFirst = level.clients[ level.sortedClients[0] ].ps.stats[STAT_HEALTH] + level.clients[ level.sortedClients[0] ].ps.stats[STAT_ARMOR];
		int clSec = level.clients[ level.sortedClients[1] ].ps.stats[STAT_HEALTH] + level.clients[ level.sortedClients[1] ].ps.stats[STAT_ARMOR];
		int clFailure = 0;
		int clSuccess = 0;

		if (clFirst > clSec)
		{
			clFailure = 1;
			clSuccess = 0;
		}
		else if (clSec > clFirst)
		{
			clFailure = 0;
			clSuccess = 1;
		}
		else
		{
			clFailure = 2;
			clSuccess = 2;
		}

		if (clFailure != 2)
		{
			clientNum = level.sortedClients[clSuccess];

			level.clients[ clientNum ].sess.wins++;
			ClientUserinfoChanged( clientNum );
			trap_SetConfigstring ( CS_CLIENT_DUELWINNER, va("%i", clientNum ) );

			clientNum = level.sortedClients[clFailure];

			level.clients[ clientNum ].sess.losses++;
			ClientUserinfoChanged( clientNum );
		}
		else
		{
			clSuccess = 0;
			clFailure = 1;

			clientNum = level.sortedClients[clSuccess];

			level.clients[ clientNum ].sess.wins++;
			ClientUserinfoChanged( clientNum );
			trap_SetConfigstring ( CS_CLIENT_DUELWINNER, va("%i", clientNum ) );

			clientNum = level.sortedClients[clFailure];

			level.clients[ clientNum ].sess.losses++;
			ClientUserinfoChanged( clientNum );
		}
	}
	else
	{
		clientNum = level.sortedClients[0];
		if ( level.clients[ clientNum ].pers.connected == CON_CONNECTED ) {
			level.clients[ clientNum ].sess.wins++;
			ClientUserinfoChanged( clientNum );

			trap_SetConfigstring ( CS_CLIENT_DUELWINNER, va("%i", clientNum ) );
		}

		clientNum = level.sortedClients[1];
		if ( level.clients[ clientNum ].pers.connected == CON_CONNECTED ) {
			level.clients[ clientNum ].sess.losses++;
			ClientUserinfoChanged( clientNum );
		}
	}
}

/*
=============
SortRanks

=============
*/
int QDECL SortRanks( const void *a, const void *b ) {
	gclient_t	*ca, *cb;

	ca = &level.clients[*(int *)a];
	cb = &level.clients[*(int *)b];

	if (g_gametype.integer == GT_POWERDUEL)
	{
		//sort single duelists first
		if (ca->sess.duelTeam == DUELTEAM_LONE && ca->sess.sessionTeam != TEAM_SPECTATOR)
		{
			return -1;
		}
		if (cb->sess.duelTeam == DUELTEAM_LONE && cb->sess.sessionTeam != TEAM_SPECTATOR)
		{
			return 1;
		}

		//others will be auto-sorted below but above spectators.
	}

	// sort special clients last
	if ( ca->sess.spectatorState == SPECTATOR_SCOREBOARD || ca->sess.spectatorClient < 0 ) {
		return 1;
	}
	if ( cb->sess.spectatorState == SPECTATOR_SCOREBOARD || cb->sess.spectatorClient < 0  ) {
		return -1;
	}

	// then connecting clients
	if ( ca->pers.connected == CON_CONNECTING ) {
		return 1;
	}
	if ( cb->pers.connected == CON_CONNECTING ) {
		return -1;
	}


	// then spectators
	if ( ca->sess.sessionTeam == TEAM_SPECTATOR && cb->sess.sessionTeam == TEAM_SPECTATOR ) {
		if ( ca->sess.spectatorTime < cb->sess.spectatorTime ) {
			return -1;
		}
		if ( ca->sess.spectatorTime > cb->sess.spectatorTime ) {
			return 1;
		}
		return 0;
	}
	if ( ca->sess.sessionTeam == TEAM_SPECTATOR ) {
		return 1;
	}
	if ( cb->sess.sessionTeam == TEAM_SPECTATOR ) {
		return -1;
	}

	// then sort by score
	if ( ca->ps.persistant[PERS_SCORE]
		> cb->ps.persistant[PERS_SCORE] ) {
		return -1;
	}
	if ( ca->ps.persistant[PERS_SCORE]
		< cb->ps.persistant[PERS_SCORE] ) {
		return 1;
	}
	return 0;
}

qboolean gQueueScoreMessage = qfalse;
int gQueueScoreMessageTime = 0;

//A new duel started so respawn everyone and make sure their stats are reset
qboolean G_CanResetDuelists(void)
{
	int i;
	gentity_t *ent;

	i = 0;
	while (i < 3)
	{ //precheck to make sure they are all respawnable
		ent = &g_entities[level.sortedClients[i]];

		if (!ent->inuse || !ent->client || ent->health <= 0 ||
			ent->client->sess.sessionTeam == TEAM_SPECTATOR ||
			ent->client->sess.duelTeam <= DUELTEAM_FREE)
		{
			return qfalse;
		}
		i++;
	}

	return qtrue;
}

qboolean g_noPDuelCheck = qfalse;
void G_ResetDuelists(void)
{
	int i;
	gentity_t *ent;
	gentity_t *tent;

	i = 0;
	while (i < 3)
	{
		ent = &g_entities[level.sortedClients[i]];

		g_noPDuelCheck = qtrue;
		player_die(ent, ent, ent, 999, MOD_SUICIDE);
		g_noPDuelCheck = qfalse;
		trap_UnlinkEntity (ent);
		ClientSpawn(ent);

		// add a teleportation effect
		tent = G_TempEntity( ent->client->ps.origin, EV_PLAYER_TELEPORT_IN );
		tent->s.clientNum = ent->s.clientNum;
		i++;
	}
}

/*
============
CalculateRanks

Recalculates the score ranks of all players
This will be called on every client connect, begin, disconnect, death,
and team change.
============
*/
void CalculateRanks( void ) {
	int		i;
	int		rank;
	int		score;
	int		newScore;
	int		preNumSpec = 0;
	//int		nonSpecIndex = -1;
	gclient_t	*cl;


	preNumSpec = level.numNonSpectatorClients;

	level.follow1 = -1;
	level.follow2 = -1;
	level.numConnectedClients = 0;
	level.numNonSpectatorClients = 0;
	level.numPlayingClients = 0;
	level.numVotingClients = 0;		// don't count bots
	//[BUGFIX8]
	//fixed a data overflow problem here.  Thanks to orion2486 for the heads up.
	for ( i = 0; i < 2; i++ ) {
	//for ( i = 0; i < TEAM_NUM_TEAMS; i++ ) {
	//[/BUGFIX8]

		level.numteamVotingClients[i] = 0;
	}
	
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( level.clients[i].pers.connected != CON_DISCONNECTED ) {
			level.sortedClients[level.numConnectedClients] = i;
			level.numConnectedClients++;

			if ( level.clients[i].sess.sessionTeam != TEAM_SPECTATOR || g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL )
			{
				if (level.clients[i].sess.sessionTeam != TEAM_SPECTATOR)
				{
					level.numNonSpectatorClients++;
					//nonSpecIndex = i;
				}
			
				// decide if this should be auto-followed
				if ( level.clients[i].pers.connected == CON_CONNECTED )
				{
					if (level.clients[i].sess.sessionTeam != TEAM_SPECTATOR || level.clients[i].iAmALoser)
					{
						level.numPlayingClients++;
					}
					if ( !(g_entities[i].r.svFlags & SVF_BOT) )
					{
						level.numVotingClients++;
						if ( level.clients[i].sess.sessionTeam == TEAM_RED )
							level.numteamVotingClients[0]++;
						else if ( level.clients[i].sess.sessionTeam == TEAM_BLUE )
							level.numteamVotingClients[1]++;
					}
					if ( level.follow1 == -1 ) {
						level.follow1 = i;
					} else if ( level.follow2 == -1 ) {
						level.follow2 = i;
					}
				}
			}
		}
	}

	//[FIXWARMUP]
	if (!g_warmup.integer)
	//if (1)
	//[/FIXWARMUP]
	{
		level.warmupTime = 0;
	}

	/*
	if (level.numNonSpectatorClients == 2 && preNumSpec < 2 && nonSpecIndex != -1 && g_gametype.integer == GT_DUEL && !level.warmupTime)
	{
		gentity_t *currentWinner = G_GetDuelWinner(&level.clients[nonSpecIndex]);

		if (currentWinner && currentWinner->client)
		{
			trap_SendServerCommand( -1, va("cp \"%s" S_COLOR_WHITE " %s %s\n\"",
			currentWinner->client->pers.netname, G_GetStringEdString("MP_SVGAME", "VERSUS"), level.clients[nonSpecIndex].pers.netname));
		}
	}
	*/
	//NOTE: for now not doing this either. May use later if appropriate.

	qsort( level.sortedClients, level.numConnectedClients, 
		sizeof(level.sortedClients[0]), SortRanks );

	// set the rank value for all clients that are connected and not spectators
	if ( BG_IsTeamGametype(g_gametype.integer) ) {
		// in team games, rank is just the order of the teams, 0=red, 1=blue, 2=tied
		for ( i = 0;  i < level.numConnectedClients; i++ ) {
			cl = &level.clients[ level.sortedClients[i] ];
			if ( level.teamScores[TEAM_RED] == level.teamScores[TEAM_BLUE] ) {
				cl->ps.persistant[PERS_RANK] = 2;
			} else if ( level.teamScores[TEAM_RED] > level.teamScores[TEAM_BLUE] ) {
				cl->ps.persistant[PERS_RANK] = 0;
			} else {
				cl->ps.persistant[PERS_RANK] = 1;
			}
		}
	} else {	
		rank = -1;
		score = 0;
		for ( i = 0;  i < level.numPlayingClients; i++ ) {
			cl = &level.clients[ level.sortedClients[i] ];
			newScore = cl->ps.persistant[PERS_SCORE];
			if ( i == 0 || newScore != score ) {
				rank = i;
				// assume we aren't tied until the next client is checked
				level.clients[ level.sortedClients[i] ].ps.persistant[PERS_RANK] = rank;
			} else {
				// we are tied with the previous client
				level.clients[ level.sortedClients[i-1] ].ps.persistant[PERS_RANK] = rank | RANK_TIED_FLAG;
				level.clients[ level.sortedClients[i] ].ps.persistant[PERS_RANK] = rank | RANK_TIED_FLAG;
			}
			score = newScore;
			if ( BG_IsCooperativeGametype(g_gametype.integer) && level.numPlayingClients == 1 ) {
				level.clients[ level.sortedClients[i] ].ps.persistant[PERS_RANK] = rank | RANK_TIED_FLAG;
			}
		}
	}

	// set the CS_SCORES1/2 configstrings, which will be visible to everyone
	if ( BG_IsTeamGametype(g_gametype.integer) ) {
		trap_SetConfigstring( CS_SCORES1, va("%i", level.teamScores[TEAM_RED] ) );
		trap_SetConfigstring( CS_SCORES2, va("%i", level.teamScores[TEAM_BLUE] ) );
	} else {
		if ( level.numConnectedClients == 0 ) {
			trap_SetConfigstring( CS_SCORES1, va("%i", SCORE_NOT_PRESENT) );
			trap_SetConfigstring( CS_SCORES2, va("%i", SCORE_NOT_PRESENT) );
		} else if ( level.numConnectedClients == 1 ) {
			trap_SetConfigstring( CS_SCORES1, va("%i", level.clients[ level.sortedClients[0] ].ps.persistant[PERS_SCORE] ) );
			trap_SetConfigstring( CS_SCORES2, va("%i", SCORE_NOT_PRESENT) );
		} else {
			trap_SetConfigstring( CS_SCORES1, va("%i", level.clients[ level.sortedClients[0] ].ps.persistant[PERS_SCORE] ) );
			trap_SetConfigstring( CS_SCORES2, va("%i", level.clients[ level.sortedClients[1] ].ps.persistant[PERS_SCORE] ) );
		}

		if (g_gametype.integer != GT_DUEL && g_gametype.integer != GT_POWERDUEL)
		{ //when not in duel, use this configstring to pass the index of the player currently in first place
			if ( level.numConnectedClients >= 1 )
			{
				trap_SetConfigstring ( CS_CLIENT_DUELWINNER, va("%i", level.sortedClients[0] ) );
			}
			else
			{
				trap_SetConfigstring ( CS_CLIENT_DUELWINNER, "-1" );
			}
		}
	}

	// see if it is time to end the level
	if (g_gametype.integer == GT_CTF)
	{
		G_CTFStalemateHintsThink();
	}
	else if (g_gametype.integer == GT_CTY)
	{
		G_CTYYsalamiriFeedbackThink();
	}

	CheckExitRules();

	// if we are at the intermission or in multi-frag Duel game mode, send the new info to everyone
	if ( level.intermissiontime || g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL ) {
		gQueueScoreMessage = qtrue;
		gQueueScoreMessageTime = level.time + 500;
		//SendScoreboardMessageToAllClients();
		//rww - Made this operate on a "queue" system because it was causing large overflows
	}
}



/*
========================================================================

MAP CHANGING

========================================================================
*/

/*
========================
SendScoreboardMessageToAllClients

Do this at BeginIntermission time and whenever ranks are recalculated
due to enters/exits/forced team changes
========================
*/
void SendScoreboardMessageToAllClients( void ) {
	int		i;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( level.clients[ i ].pers.connected == CON_CONNECTED ) {
			DeathmatchScoreboardMessage( g_entities + i );
		}
	}
}

/*
========================
MoveClientToIntermission

When the intermission starts, this will be called for all players.
If a new client connects, this will be called after the spawn function.
========================
*/
//[BugFix38]
extern void G_LeaveVehicle( gentity_t *ent, qboolean ConCheck );
//[/BugFix38]
void MoveClientToIntermission( gentity_t *ent ) {
	// take out of follow mode if needed
	if ( ent->client->sess.spectatorState == SPECTATOR_FOLLOW ) {
		StopFollowing( ent );
	}

	/* Intermission is the end of active combat. Remove seeker/squadteam, sentry
	 * and shield support before moving the owner so no deployable can keep
	 * firing during the map-end scoreboard/transition. */
	G_CleanupOwnedSupportEntities(ent);

	// move to the spot
	VectorCopy( level.intermission_origin, ent->s.origin );
	VectorCopy( level.intermission_origin, ent->client->ps.origin );
	VectorCopy (level.intermission_angle, ent->client->ps.viewangles);
	ent->client->ps.pm_type = PM_INTERMISSION;

	// clean up powerup info
	memset( ent->client->ps.powerups, 0, sizeof(ent->client->ps.powerups) );
	
	//[BugFix38]
	G_LeaveVehicle( ent, qfalse );
	
	ent->client->ps.rocketLockIndex = ENTITYNUM_NONE;
	ent->client->ps.rocketLockTime = 0;
	//[/BugFix38]

	ent->client->ps.eFlags = 0;
	//[BugFix38]
	ent->client->ps.eFlags2 = 0;
	//[/BugFix38]
	ent->s.eFlags = 0;
	//[BugFix38]
	ent->s.eFlags2 = 0;
	//[/BugFix38]
	ent->s.eType = ET_GENERAL;
	ent->s.modelindex = 0;
	ent->s.loopSound = 0;
	ent->s.loopIsSoundset = qfalse;
	ent->s.event = 0;
	ent->r.contents = 0;
}

/*
==================
FindIntermissionPoint

This is also used for spectator spawns
==================
*/
extern qboolean	gSiegeRoundBegun;
extern qboolean	gSiegeRoundEnded;
extern qboolean	gSiegeRoundWinningTeam;
void FindIntermissionPoint( void ) {
	gentity_t	*ent = NULL;
	gentity_t	*target;
	vec3_t		dir;

	// find the intermission spot
	if ( g_gametype.integer == GT_SIEGE
		&& level.intermissiontime
		&& level.intermissiontime <= level.time
		&& gSiegeRoundEnded )
	{
	   	if (gSiegeRoundWinningTeam == SIEGETEAM_TEAM1)
		{
			ent = G_Find (NULL, FOFS(classname), "info_player_intermission_red");
			if ( ent && ent->target2 ) 
			{
				G_UseTargets2( ent, ent, ent->target2 );
			}
		}
	   	else if (gSiegeRoundWinningTeam == SIEGETEAM_TEAM2)
		{
			ent = G_Find (NULL, FOFS(classname), "info_player_intermission_blue");
			if ( ent && ent->target2 ) 
			{
				G_UseTargets2( ent, ent, ent->target2 );
			}
		}
	}
	if ( !ent )
	{
		ent = G_Find (NULL, FOFS(classname), "info_player_intermission");
	}
	if ( !ent ) {	// the map creator forgot to put in an intermission point...
		SelectSpawnPoint ( vec3_origin, level.intermission_origin, level.intermission_angle, TEAM_SPECTATOR );
	} else {
		VectorCopy (ent->s.origin, level.intermission_origin);
		VectorCopy (ent->s.angles, level.intermission_angle);
		// if it has a target, look towards it
		if ( ent->target ) {
			target = G_PickTarget( ent->target );
			if ( target ) {
				VectorSubtract( target->s.origin, level.intermission_origin, dir );
				vectoangles( dir, level.intermission_angle );
			}
		}
	}

}

qboolean DuelLimitHit(void);

/*
==================
BeginIntermission
==================
*/
void BeginIntermission( void ) {
	int			i;
	gentity_t	*client;

	if ( level.intermissiontime ) {
		return;		// already active
	}

	// if in tournement mode, change the wins / losses
	if ( g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL ) {
		trap_SetConfigstring ( CS_CLIENT_DUELWINNER, "-1" );

		if (g_gametype.integer != GT_POWERDUEL)
		{
			AdjustTournamentScores();
		}
		if (DuelLimitHit())
		{
			gDuelExit = qtrue;
		}
		else
		{
			gDuelExit = qfalse;
		}
	}

	level.intermissiontime = level.time;
	FindIntermissionPoint();

	/*
	if (g_singlePlayer.integer) {
		trap_Cvar_Set("ui_singlePlayerActive", "0");
		UpdateTournamentInfo();
	}
	*/
	//what the? Well, I don't want this to happen.

	// move all clients to the intermission point
	for (i=0 ; i< level.maxclients ; i++) {
		client = g_entities + i;
		if (!client->inuse)
			continue;
		// respawn if dead
		if (client->health <= 0) {
			if (g_gametype.integer != GT_POWERDUEL ||
				!client->client ||
				client->client->sess.sessionTeam != TEAM_SPECTATOR)
			{ //don't respawn spectators in powerduel or it will mess the line order all up
				respawn(client);
			}
		}
		MoveClientToIntermission( client );
	}

	// send the current scoring to all clients
	SendScoreboardMessageToAllClients();

}

qboolean DuelLimitHit(void)
{
	int i;
	gclient_t *cl;

	for ( i=0 ; i< g_maxclients.integer ; i++ ) {
		cl = level.clients + i;
		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}

		if ( g_duel_fraglimit.integer && cl->sess.wins >= g_duel_fraglimit.integer )
		{
			return qtrue;
		}
	}

	return qfalse;
}

void DuelResetWinsLosses(void)
{
	int i;
	gclient_t *cl;

	for ( i=0 ; i< g_maxclients.integer ; i++ ) {
		cl = level.clients + i;
		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}

		cl->sess.wins = 0;
		cl->sess.losses = 0;
	}
}

/*
=============
ExitLevel


When the intermission has been exited, the server is either killed
or moved to a new level based on the "nextmap" cvar 

=============
*/
extern void SiegeDoTeamAssign(void); //g_saga.c
extern siegePers_t g_siegePersistant; //g_saga.c
void ExitLevel (void) {
	int		i;
	gclient_t *cl;

	if (G_CampaignExitIntermission()) return;

	// if we are running a tournement map, kick the loser to spectator status,
	// which will automatically grab the next spectator and restart
	if ( g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL ) {
		if (!DuelLimitHit())
		{
			if ( !level.restarted ) {
				trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
				level.restarted = qtrue;
				level.changemap = NULL;
				level.intermissiontime = 0;
			}
			return;	
		}

		DuelResetWinsLosses();
	}


	if (g_gametype.integer == GT_SIEGE &&
		g_siegeTeamSwitch.integer &&
		g_siegePersistant.beatingTime)
	{ //restart same map...
		trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
	}
	else
	{
		trap_SendConsoleCommand( EXEC_APPEND, "vstr nextmap\n" );
	}
	level.changemap = NULL;
	level.intermissiontime = 0;

	if (g_gametype.integer == GT_SIEGE &&
		g_siegeTeamSwitch.integer)
	{ //switch out now
		SiegeDoTeamAssign();
	}

	// reset all the scores so we don't enter the intermission again
	level.teamScores[TEAM_RED] = 0;
	level.teamScores[TEAM_BLUE] = 0;
	for ( i=0 ; i< g_maxclients.integer ; i++ ) {
		cl = level.clients + i;
		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}
		cl->ps.persistant[PERS_SCORE] = 0;
	}

	// we need to do this here before chaning to CON_CONNECTING
	G_WriteSessionData();

	// change all client states to connecting, so the early players into the
	// next level will know the others aren't done reconnecting
	for (i=0 ; i< g_maxclients.integer ; i++) {
		if ( level.clients[i].pers.connected == CON_CONNECTED ) {
			level.clients[i].pers.connected = CON_CONNECTING;
		}
	}

}

/*
=================
G_LogPrintf

Print to the logfile with a time stamp if it is open
=================
*/
void QDECL G_LogPrintf( const char *fmt, ... ) {
	va_list		argptr;
	char		string[1024];
	int			min, tens, sec;
	//[OverflowProtection]
	int			l;
	//[/OverflowProtection]

	sec = level.time / 1000;

	min = sec / 60;
	sec -= min * 60;
	tens = sec / 10;
	sec -= tens * 10;

	Com_sprintf( string, sizeof(string), "%3i:%i%i ", min, tens, sec );

	//[OverflowProtection]
	l = strlen(string);
	//[/OverflowProtection]

	va_start( argptr, fmt );
	//[OverflowProtection]
	Q_vsnprintf(string + l, sizeof( string ) - l, fmt, argptr );
	//vsprintf( string +7 , fmt,argptr );
	//[/OverflowProtection]
	va_end( argptr );

	if ( g_dedicated.integer ) {
		//[OverflowProtection]
		G_Printf( "%s", string + l );
		//G_Printf( "%s", string + 7 );
		//[/OverflowProtection]
	}

	if ( !level.logFile ) {
		return;
	}
	
	trap_FS_Write( string, strlen( string ), level.logFile );
}

/*
================
G_LogExit

Append information about this game to the log file
================
*/
void QDECL G_LogExit( const char *string ) {
	int				i, numSorted;
	gclient_t		*cl;
//	qboolean		won = qtrue;
	G_LogPrintf( "Exit: %s\n", string );

	level.intermissionQueued = level.time;

	// this will keep the clients from playing any voice sounds
	// that will get cut off when the queued intermission starts
	trap_SetConfigstring( CS_INTERMISSION, "1" );

	// Log every supported client slot.
	numSorted = level.numConnectedClients;
	if ( numSorted > MAX_CLIENTS ) {
		numSorted = MAX_CLIENTS;
	}

	if ( BG_IsTeamGametype(g_gametype.integer) ) {
		G_LogPrintf( "red:%i  blue:%i\n",
			level.teamScores[TEAM_RED], level.teamScores[TEAM_BLUE] );
	}

	for (i=0 ; i < numSorted ; i++) {
		int		ping;

		cl = &level.clients[level.sortedClients[i]];

		if ( cl->sess.sessionTeam == TEAM_SPECTATOR ) {
			continue;
		}
		if ( cl->pers.connected == CON_CONNECTING ) {
			continue;
		}

		ping = cl->ps.ping < 999 ? cl->ps.ping : 999;

		G_LogPrintf( "score: %i  ping: %i  client: %i %s\n", cl->ps.persistant[PERS_SCORE], ping, level.sortedClients[i],	cl->pers.netname );
//		if (g_singlePlayer.integer && (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL)) {
//			if (g_entities[cl - level.clients].r.svFlags & SVF_BOT && cl->ps.persistant[PERS_RANK] == 0) {
//				won = qfalse;
//			}
//		}
	}

	//yeah.. how about not.
	/*
	if (g_singlePlayer.integer) {
		if (g_gametype.integer >= GT_CTF) {
			won = level.teamScores[TEAM_RED] > level.teamScores[TEAM_BLUE];
		}
		trap_SendConsoleCommand( EXEC_APPEND, (won) ? "spWin\n" : "spLose\n" );
	}
	*/
}

qboolean gDidDuelStuff = qfalse; //gets reset on game reinit

/*
=================
CheckIntermissionExit

The level will stay at the intermission for a minimum of 5 seconds
If all players wish to continue, the level will then exit.
If one or more players have not acknowledged the continue, the game will
wait 10 seconds before going on.
=================
*/
void CheckIntermissionExit( void ) {
	int			ready, notReady;
	int			i;
	gclient_t	*cl;
	int readyMask[OBP_CLIENT_BITSET_WORDS] = { 0 };

	// see which players are ready
	ready = 0;
	notReady = 0;

	for (i=0 ; i< g_maxclients.integer ; i++) {
		cl = level.clients + i;
		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}
		//[TABBot]
		//let the bots count towards the intermission end time.
		/*
		if ( g_entities[cl->ps.clientNum].r.svFlags & SVF_BOT ) {
			continue;
		}
		*/
		//[/TABBot]

		if ( cl->readyToExit ) {
			ready++;
			OBP_ClientMaskSet(readyMask, i);
		} else {
			notReady++;
		}
	}

	if ( (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL) && !gDidDuelStuff &&
		(level.time > level.intermissiontime + 2000) )
	{
		gDidDuelStuff = qtrue;

		if ( g_austrian.integer && g_gametype.integer != GT_POWERDUEL )
		{
			G_LogPrintf("Duel Results:\n");
			//G_LogPrintf("Duel Time: %d\n", level.time );
			G_LogPrintf("winner: %s, score: %d, wins/losses: %d/%d\n", 
				level.clients[level.sortedClients[0]].pers.netname,
				level.clients[level.sortedClients[0]].ps.persistant[PERS_SCORE],
				level.clients[level.sortedClients[0]].sess.wins,
				level.clients[level.sortedClients[0]].sess.losses );
			G_LogPrintf("loser: %s, score: %d, wins/losses: %d/%d\n", 
				level.clients[level.sortedClients[1]].pers.netname,
				level.clients[level.sortedClients[1]].ps.persistant[PERS_SCORE],
				level.clients[level.sortedClients[1]].sess.wins,
				level.clients[level.sortedClients[1]].sess.losses );
		}
		// if we are running a tournement map, kick the loser to spectator status,
		// which will automatically grab the next spectator and restart
		if (!DuelLimitHit())
		{
			if (g_gametype.integer == GT_POWERDUEL)
			{
				RemovePowerDuelLosers();
				AddPowerDuelPlayers();
			}
			else
			{
				if (level.clients[level.sortedClients[0]].ps.persistant[PERS_SCORE] ==
					level.clients[level.sortedClients[1]].ps.persistant[PERS_SCORE] &&
					level.clients[level.sortedClients[0]].pers.connected == CON_CONNECTED &&
					level.clients[level.sortedClients[1]].pers.connected == CON_CONNECTED)
				{
					RemoveDuelDrawLoser();
				}
				else
				{
					RemoveTournamentLoser();
				}
				AddTournamentPlayer();
			}

			if ( g_austrian.integer )
			{
				if (g_gametype.integer == GT_POWERDUEL)
				{
					G_LogPrintf("Power Duel Initiated: %s %d/%d vs %s %d/%d and %s %d/%d, kill limit: %d\n", 
						level.clients[level.sortedClients[0]].pers.netname,
						level.clients[level.sortedClients[0]].sess.wins,
						level.clients[level.sortedClients[0]].sess.losses,
						level.clients[level.sortedClients[1]].pers.netname,
						level.clients[level.sortedClients[1]].sess.wins,
						level.clients[level.sortedClients[1]].sess.losses,
						level.clients[level.sortedClients[2]].pers.netname,
						level.clients[level.sortedClients[2]].sess.wins,
						level.clients[level.sortedClients[2]].sess.losses,
						g_fraglimit.integer );
				}
				else
				{
					G_LogPrintf("Duel Initiated: %s %d/%d vs %s %d/%d, kill limit: %d\n", 
						level.clients[level.sortedClients[0]].pers.netname,
						level.clients[level.sortedClients[0]].sess.wins,
						level.clients[level.sortedClients[0]].sess.losses,
						level.clients[level.sortedClients[1]].pers.netname,
						level.clients[level.sortedClients[1]].sess.wins,
						level.clients[level.sortedClients[1]].sess.losses,
						g_fraglimit.integer );
				}
			}
			
			if (g_gametype.integer == GT_POWERDUEL)
			{
				if (level.numPlayingClients >= 3 && level.numNonSpectatorClients >= 3)
				{
					trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("%i|%i|%i", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2] ) );
					trap_SetConfigstring ( CS_CLIENT_DUELWINNER, "-1" );
				}			
			}
			else
			{
				if (level.numPlayingClients >= 2)
				{
					trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("%i|%i", level.sortedClients[0], level.sortedClients[1] ) );
					trap_SetConfigstring ( CS_CLIENT_DUELWINNER, "-1" );
				}
			}

			return;	
		}

		if ( g_austrian.integer && g_gametype.integer != GT_POWERDUEL )
		{
			G_LogPrintf("Duel Tournament Winner: %s wins/losses: %d/%d\n", 
				level.clients[level.sortedClients[0]].pers.netname,
				level.clients[level.sortedClients[0]].sess.wins,
				level.clients[level.sortedClients[0]].sess.losses );
		}

		if (g_gametype.integer == GT_POWERDUEL)
		{
			RemovePowerDuelLosers();
			AddPowerDuelPlayers();

			if (level.numPlayingClients >= 3 && level.numNonSpectatorClients >= 3)
			{
				trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("%i|%i|%i", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2] ) );
				trap_SetConfigstring ( CS_CLIENT_DUELWINNER, "-1" );
			}
		}
		else
		{
			//this means we hit the duel limit so reset the wins/losses
			//but still push the loser to the back of the line, and retain the order for
			//the map change
			if (level.clients[level.sortedClients[0]].ps.persistant[PERS_SCORE] ==
				level.clients[level.sortedClients[1]].ps.persistant[PERS_SCORE] &&
				level.clients[level.sortedClients[0]].pers.connected == CON_CONNECTED &&
				level.clients[level.sortedClients[1]].pers.connected == CON_CONNECTED)
			{
				RemoveDuelDrawLoser();
			}
			else
			{
				RemoveTournamentLoser();
			}

			AddTournamentPlayer();

			if (level.numPlayingClients >= 2)
			{
				trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("%i|%i", level.sortedClients[0], level.sortedClients[1] ) );
				trap_SetConfigstring ( CS_CLIENT_DUELWINNER, "-1" );
			}
		}
	}



	if ((g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL) && !gDuelExit)
	{ //in duel, we have different behaviour for between-round intermissions
		if ( level.time > level.intermissiontime + 4000 )
		{ //automatically go to next after 4 seconds
			ExitLevel();
			return;
		}

		for (i=0 ; i< g_maxclients.integer ; i++)
		{ //being in a "ready" state is not necessary here, so clear it for everyone
		  //yes, I also thinking holding this in a ps value uniquely for each player
		  //is bad and wrong, but it wasn't my idea.
			cl = level.clients + i;
			if ( cl->pers.connected != CON_CONNECTED )
			{
				continue;
			}
			memset(cl->ps.readyClients, 0, sizeof(cl->ps.readyClients));
		}
		return;
	}

	// copy the readyMask to each player's stats so
	// it can be displayed on the scoreboard
	for (i=0 ; i< g_maxclients.integer ; i++) {
		cl = level.clients + i;
		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}
		memcpy(cl->ps.readyClients, readyMask, sizeof(readyMask));
	}

	// never exit in less than five seconds
	if ( level.time < level.intermissiontime + 5000 ) {
		return;
	}

	if (d_noIntermissionWait.integer)
	{ //don't care who wants to go, just go.
		ExitLevel();
		return;
	}

	// if nobody wants to go, clear timer
	if ( !ready ) {
		level.readyToExit = qfalse;
		return;
	}

	// if everyone wants to go, go now
	if ( !notReady ) {
		ExitLevel();
		return;
	}

	// the first person to ready starts the ten second timeout
	if ( !level.readyToExit ) {
		level.readyToExit = qtrue;
		level.exitTime = level.time;
	}

	// if we have waited ten seconds since at least one player
	// wanted to exit, go ahead
	if ( level.time < level.exitTime + 10000 ) {
		return;
	}

	ExitLevel();
}

/*
=============
ScoreIsTied
=============
*/
qboolean ScoreIsTied( void ) {
	int		a, b;

	if ( level.numPlayingClients < 2 ) {
		return qfalse;
	}
	
	if ( BG_IsTeamGametype(g_gametype.integer) ) {
		return level.teamScores[TEAM_RED] == level.teamScores[TEAM_BLUE];
	}

	a = level.clients[level.sortedClients[0]].ps.persistant[PERS_SCORE];
	b = level.clients[level.sortedClients[1]].ps.persistant[PERS_SCORE];

	return a == b;
}


//[LastManStanding]
#define LMSRESETTIME		5000		//amount of time LMS being found and the LMS round reset.
qboolean LMSReset = qfalse;
int	LMSResetTime = 0;
void CheckLMS()
{
	int i;
	if (!LMSReset //not already reseting
		&& obp_lms.integer > 0 && BG_IsLMSGametype(g_gametype.integer) 
		&& LMS_EnoughPlayers())
	{//check to see if there's only one LAST MAN STANDING!
		int		counts[TEAM_NUM_TEAMS];
		counts[TEAM_FREE] = 0;
		counts[TEAM_RED] = 0;
		counts[TEAM_BLUE] = 0;

		for ( i = 0; i < level.numNonSpectatorClients; i ++ )
		{
			gentity_t *ent = &g_entities[level.sortedClients[i]];
			if((ent->health > 0 && ent->client->tempSpectate < level.time) //actively alive ingame
				|| ent->lives >= 1)  //or still has lives left and can respawn
			{//this dude is alive and has lives
				counts[ent->client->sess.sessionTeam]++;
			}
		}

		if(BG_IsTeamGametype(g_gametype.integer))
		{//either team must have no players
			if(counts[TEAM_RED] <= 0 || counts[TEAM_BLUE] <= 0)
			{//only one side has players left
				LMSReset = qtrue;
				LMSResetTime = level.time + LMSRESETTIME;
			}
		}
		else
		{
			 if(counts[TEAM_FREE] <= 1)
			{//one or fewer left, LMS!
				LMSReset = qtrue;
				LMSResetTime = level.time + LMSRESETTIME;
			}
		}
	}
	else if(LMSReset && LMSResetTime < level.time)
	{//reset all the players if we've finished a LMS round.
		gentity_t* winner = NULL;
		for ( i = 0; i < level.numNonSpectatorClients; i ++ )
		{
			gentity_t *ent = &g_entities[level.sortedClients[i]];
			ent->lives = (obp_lmslives.integer >= 1) ? obp_lmslives.integer : 1;
			if(ent->health <= 0 || ent->client->tempSpectate > level.time)
			{
				respawn(ent);
				ent->client->tempSpectate = 0;
				if(!(ent->r.svFlags & SVF_BOT))
				{//let them know that they suck.
					trap_SendServerCommand(ent->s.number, va("LMSLose"));
				}
			}
			else
			{
				winner = ent;
				ent->lives--; //deduct survivor's initial life since they're already alive.
				if(!(ent->r.svFlags & SVF_BOT))
				{//let them know that they suck.
					trap_SendServerCommand(ent->s.number, va("LMSWin"));
				}
			}
		}

		if(winner)
		{
			if(!BG_IsTeamGametype(g_gametype.integer))
			{
				trap_SendServerCommand(-1, va("cp \"%s" S_COLOR_YELLOW " was the last man standing!\n\"", winner->client->pers.netname));
			}
			else
			{
				switch(winner->client->sess.sessionTeam)
				{
				case TEAM_BLUE:
					trap_SendServerCommand(-1, va("cp \"" S_COLOR_BLUE "Blue team" S_COLOR_YELLOW " was the last team standing!\n\""));
				break;
				case TEAM_RED:
					trap_SendServerCommand(-1, va("cp \"" S_COLOR_RED "Red team" S_COLOR_YELLOW " was the last team standing!\n\""));
				break;
				};
			}
		}

		LMSReset = qfalse;
		LMSResetTime = 0;
	}
}
//[/LastManStanding]


/*
=================
CheckExitRules

There will be a delay between the time the exit is qualified for
and the time everyone is moved to the intermission spot, so you
can see the last frag.
=================
*/
qboolean g_endPDuel = qfalse;
void CheckExitRules( void ) {
 	int			i;
	gclient_t	*cl;
	char *sKillLimit;
	qboolean printLimit = qtrue;
	// if at the intermission, wait for all non-bots to
	// signal ready, then go to next level
	if ( level.intermissiontime ) {
		CheckIntermissionExit ();
		return;
	}

	if (gDoSlowMoDuel)
	{ //don't go to intermission while in slow motion
		return;
	}

	if (gEscaping)
	{
		int i = 0;
		int numLiveClients = 0;

		while (i < MAX_CLIENTS)
		{
			if (g_entities[i].inuse && g_entities[i].client && g_entities[i].health > 0)
			{
				if (g_entities[i].client->sess.sessionTeam != TEAM_SPECTATOR &&
					!(g_entities[i].client->ps.pm_flags & PMF_FOLLOW))
				{
					numLiveClients++;
				}
			}

			i++;
		}
		if (gEscapeTime < level.time)
		{
			gEscaping = qfalse;
			if (BG_IsCooperativeGametype(g_gametype.integer)) G_CampaignMissionFailed();
			else G_LogExit( "Escape time ended." );
			return;
		}
		if (!numLiveClients)
		{
			gEscaping = qfalse;
			if (BG_IsCooperativeGametype(g_gametype.integer)) G_CampaignMissionFailed();
			else G_LogExit( "Everyone failed to escape." );
			return;
		}
	}

	if ( level.intermissionQueued ) {
		//int time = (g_singlePlayer.integer) ? SP_INTERMISSION_DELAY_TIME : INTERMISSION_DELAY_TIME;
		int time = INTERMISSION_DELAY_TIME;
		if ( level.time - level.intermissionQueued >= time ) {
			level.intermissionQueued = 0;
			BeginIntermission();
		}
		return;
	}

	// Singleplayer exits through mission scripts, escape failure or intermission,
	// never through multiplayer match limits. Keep saved multiplayer cvars intact.
	if (g_gametype.integer == GT_SINGLEPLAYER) {
		return;
	}

	/*
	if (g_gametype.integer == GT_POWERDUEL)
	{
		if (level.numPlayingClients < 3)
		{
			if (!level.intermissiontime)
			{
				if (d_powerDuelPrint.integer)
				{
					Com_Printf("POWERDUEL WIN CONDITION: Duel forfeit (1)\n");
				}
				G_LogExit("Duel forfeit.");
				return;
			}
		}
	}
	*/

	// check for sudden death
	if (g_gametype.integer != GT_SIEGE)
	{
		if ( ScoreIsTied() ) {
			// always wait for sudden death
			if ((g_gametype.integer != GT_DUEL) || !g_timelimit.integer)
			{
				if (g_gametype.integer != GT_POWERDUEL)
				{
					return;
				}
			}
		}
	}

	if (g_gametype.integer != GT_SIEGE)
	{
		if ( g_timelimit.integer && !level.warmupTime ) {
			if ( level.time - level.startTime >= g_timelimit.integer*60000 ) {
//				trap_SendServerCommand( -1, "print \"Timelimit hit.\n\"");
				trap_SendServerCommand( -1, va("print \"%s.\n\"",G_GetStringEdString("MP_SVGAME", "TIMELIMIT_HIT")));
				if (d_powerDuelPrint.integer)
				{
					Com_Printf("POWERDUEL WIN CONDITION: Timelimit hit (1)\n");
				}
				G_LogExit( "Timelimit hit." );
				return;
			}
		}
	}

	//[CoOp]
	//coop mode never exits unless level over trigger or timelimit hit.
	if(BG_IsCooperativeGametype(g_gametype.integer))
	{//don't check for fraglimit hit.
		return;
	}
	//[/CoOp]

	if (g_gametype.integer == GT_POWERDUEL && level.numPlayingClients >= 3)
	{
		if (g_endPDuel)
		{
			g_endPDuel = qfalse;
			G_LogExit("Powerduel ended.");
		}

		//yeah, this stuff was completely insane.
		/*
		int duelists[3];
		duelists[0] = level.sortedClients[0];
		duelists[1] = level.sortedClients[1];
		duelists[2] = level.sortedClients[2];

		if (duelists[0] != -1 &&
			duelists[1] != -1 &&
			duelists[2] != -1)
		{
			if (!g_entities[duelists[0]].inuse ||
				!g_entities[duelists[0]].client ||
				g_entities[duelists[0]].client->ps.stats[STAT_HEALTH] <= 0 ||
				g_entities[duelists[0]].client->sess.sessionTeam != TEAM_FREE)
			{ //The lone duelist lost, give the other two wins (if applicable) and him a loss
				if (g_entities[duelists[0]].inuse &&
					g_entities[duelists[0]].client)
				{
					g_entities[duelists[0]].client->sess.losses++;
					ClientUserinfoChanged(duelists[0]);
				}
				if (g_entities[duelists[1]].inuse &&
					g_entities[duelists[1]].client)
				{
					if (g_entities[duelists[1]].client->ps.stats[STAT_HEALTH] > 0 &&
						g_entities[duelists[1]].client->sess.sessionTeam == TEAM_FREE)
					{
						g_entities[duelists[1]].client->sess.wins++;
					}
					else
					{
						g_entities[duelists[1]].client->sess.losses++;
					}
					ClientUserinfoChanged(duelists[1]);
				}
				if (g_entities[duelists[2]].inuse &&
					g_entities[duelists[2]].client)
				{
					if (g_entities[duelists[2]].client->ps.stats[STAT_HEALTH] > 0 &&
						g_entities[duelists[2]].client->sess.sessionTeam == TEAM_FREE)
					{
						g_entities[duelists[2]].client->sess.wins++;
					}
					else
					{
						g_entities[duelists[2]].client->sess.losses++;
					}
					ClientUserinfoChanged(duelists[2]);
				}

				//Will want to parse indecies for two out at some point probably
				trap_SetConfigstring ( CS_CLIENT_DUELWINNER, va("%i", duelists[1] ) );

				if (d_powerDuelPrint.integer)
				{
					Com_Printf("POWERDUEL WIN CONDITION: Coupled duelists won (1)\n");
				}
				G_LogExit( "Coupled duelists won." );
				gDuelExit = qfalse;
			}
			else if ((!g_entities[duelists[1]].inuse ||
				!g_entities[duelists[1]].client ||
				g_entities[duelists[1]].client->sess.sessionTeam != TEAM_FREE ||
				g_entities[duelists[1]].client->ps.stats[STAT_HEALTH] <= 0) &&
				(!g_entities[duelists[2]].inuse ||
				!g_entities[duelists[2]].client ||
				g_entities[duelists[2]].client->sess.sessionTeam != TEAM_FREE ||
				g_entities[duelists[2]].client->ps.stats[STAT_HEALTH] <= 0))
			{ //the coupled duelists lost, give the lone duelist a win (if applicable) and the couple both losses
				if (g_entities[duelists[1]].inuse &&
					g_entities[duelists[1]].client)
				{
					g_entities[duelists[1]].client->sess.losses++;
					ClientUserinfoChanged(duelists[1]);
				}
				if (g_entities[duelists[2]].inuse &&
					g_entities[duelists[2]].client)
				{
					g_entities[duelists[2]].client->sess.losses++;
					ClientUserinfoChanged(duelists[2]);
				}

				if (g_entities[duelists[0]].inuse &&
					g_entities[duelists[0]].client &&
					g_entities[duelists[0]].client->ps.stats[STAT_HEALTH] > 0 &&
					g_entities[duelists[0]].client->sess.sessionTeam == TEAM_FREE)
				{
					g_entities[duelists[0]].client->sess.wins++;
					ClientUserinfoChanged(duelists[0]);
				}

				trap_SetConfigstring ( CS_CLIENT_DUELWINNER, va("%i", duelists[0] ) );

				if (d_powerDuelPrint.integer)
				{
					Com_Printf("POWERDUEL WIN CONDITION: Lone duelist won (1)\n");
				}
				G_LogExit( "Lone duelist won." );
				gDuelExit = qfalse;
			}
		}
		*/
		return;
	}

	if ( level.numPlayingClients < 2 ) {
		return;
	}

	if (g_gametype.integer == GT_DUEL ||
		g_gametype.integer == GT_POWERDUEL)
	{
		if (g_fraglimit.integer > 1)
		{
			sKillLimit = "Kill limit hit.";
		}
		else
		{
			sKillLimit = "";
			printLimit = qfalse;
		}
	}
	else
	{
		sKillLimit = "Kill limit hit.";
	}
	
	if ( g_gametype.integer < GT_SIEGE && g_fraglimit.integer ) 
	{//RACC - check for fraglimit.
		if ( level.teamScores[TEAM_RED] >= g_fraglimit.integer ) 
		{
			trap_SendServerCommand( -1, va((char *)OBP_ServerFormat("print", "OBP_EVENTS_RED_S_591CC2A2D4", "Red %s\n", "print \"Red %s\n\""), G_GetStringEdString("MP_SVGAME", "HIT_THE_KILL_LIMIT")) );
			if (d_powerDuelPrint.integer)
			{
				Com_Printf("POWERDUEL WIN CONDITION: Kill limit (1)\n");
			}
			G_LogExit( sKillLimit );
			return;
		}

		if ( level.teamScores[TEAM_BLUE] >= g_fraglimit.integer ) {
			trap_SendServerCommand( -1, va((char *)OBP_ServerFormat("print", "OBP_EVENTS_BLUE_S_B2A048D18A", "Blue %s\n", "print \"Blue %s\n\""), G_GetStringEdString("MP_SVGAME", "HIT_THE_KILL_LIMIT")) );
			if (d_powerDuelPrint.integer)
			{
				Com_Printf("POWERDUEL WIN CONDITION: Kill limit (2)\n");
			}
			G_LogExit( sKillLimit );
			return;
		}

		for ( i=0 ; i< g_maxclients.integer ; i++ ) {
			cl = level.clients + i;
			if ( cl->pers.connected != CON_CONNECTED ) {
				continue;
			}
			if ( cl->sess.sessionTeam != TEAM_FREE ) {
				continue;
			}

			if ( (g_gametype.integer == GT_DUEL || g_gametype.integer == GT_POWERDUEL) && g_duel_fraglimit.integer && cl->sess.wins >= g_duel_fraglimit.integer )
			{
				if (d_powerDuelPrint.integer)
				{
					Com_Printf("POWERDUEL WIN CONDITION: Duel limit hit (1)\n");
				}
				G_LogExit( "Duel limit hit." );
				gDuelExit = qtrue;
				trap_SendServerCommand( -1, va("print \"%s" S_COLOR_WHITE " hit the win limit.\n\"",
					cl->pers.netname ) );
				return;
			}

			if ( cl->ps.persistant[PERS_SCORE] >= g_fraglimit.integer ) {
				if (d_powerDuelPrint.integer)
				{
					Com_Printf("POWERDUEL WIN CONDITION: Kill limit (3)\n");
				}
				G_LogExit( sKillLimit );
				gDuelExit = qfalse;
				if (printLimit)
				{
					trap_SendServerCommand( -1, va("print \"%s" S_COLOR_WHITE " %s.\n\"",
													cl->pers.netname,
													G_GetStringEdString("MP_SVGAME", "HIT_THE_KILL_LIMIT")
													) 
											);
				}
				return;
			}
		}
	}

	if ( g_gametype.integer >= GT_CTF && g_capturelimit.integer ) {

		if ( level.teamScores[TEAM_RED] >= g_capturelimit.integer ) 
		{
			trap_SendServerCommand( -1,  va("print \"%s \"", G_GetStringEdString("MP_SVGAME", "PRINTREDTEAM")));
			trap_SendServerCommand( -1,  va("print \"%s.\n\"", G_GetStringEdString("MP_SVGAME", "HIT_CAPTURE_LIMIT")));
			G_LogExit( "Capturelimit hit." );
			return;
		}

		if ( level.teamScores[TEAM_BLUE] >= g_capturelimit.integer ) {
			trap_SendServerCommand( -1,  va("print \"%s \"", G_GetStringEdString("MP_SVGAME", "PRINTBLUETEAM")));
			trap_SendServerCommand( -1,  va("print \"%s.\n\"", G_GetStringEdString("MP_SVGAME", "HIT_CAPTURE_LIMIT")));
			G_LogExit( "Capturelimit hit." );
			return;
		}
	}
}



/*
========================================================================

FUNCTIONS CALLED EVERY FRAME

========================================================================
*/

void G_RemoveDuelist(int team)
{
	int i = 0;
	gentity_t *ent;
	while (i < MAX_CLIENTS)
	{
		ent = &g_entities[i];

		if (ent->inuse && ent->client && ent->client->sess.sessionTeam != TEAM_SPECTATOR &&
			ent->client->sess.duelTeam == team)
		{
			SetTeam(ent, "s");
		}
        i++;
	}
}

/*
=============
CheckTournament

Once a frame, check for changes in tournement player state
=============
*/
int g_duelPrintTimer = 0;
void CheckTournament( void ) {
	// Singleplayer has one participant and must not wait for another player.
	if (g_gametype.integer == GT_SINGLEPLAYER) {
		if (level.warmupTime) {
			level.warmupTime = 0;
			trap_SetConfigstring(CS_WARMUP, "0");
		}
		return;
	}

	// check because we run 3 game frames before calling Connect and/or ClientBegin
	// for clients on a map_restart
//	if ( level.numPlayingClients == 0 && (g_gametype.integer != GT_POWERDUEL) ) {
//		return;
//	}

	if (g_gametype.integer == GT_POWERDUEL)
	{
		if (level.numPlayingClients >= 3 && level.numNonSpectatorClients >= 3)
		{
			trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("%i|%i|%i", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2] ) );
		}
	}
	else
	{
		if (level.numPlayingClients >= 2)
		{
			trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("%i|%i", level.sortedClients[0], level.sortedClients[1] ) );
		}
	}

	if ( g_gametype.integer == GT_DUEL )
	{
		// Keep the normal Duel tournament queue running.  AddTournamentPlayer()
		// itself skips human spectators when g_teamAutoJoin is disabled, but
		// still allows bots to fill Duel slots.
		if ( level.numPlayingClients < 2 && !level.intermissiontime && !level.intermissionQueued ) {
			AddTournamentPlayer();

			if (level.numPlayingClients >= 2)
			{
				trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("%i|%i", level.sortedClients[0], level.sortedClients[1] ) );
			}
		}

		if (level.numPlayingClients >= 2)
		{
// nmckenzie: DUEL_HEALTH
			if ( g_showDuelHealths.integer >= 1 )
			{
				playerState_t *ps1, *ps2;
				ps1 = &level.clients[level.sortedClients[0]].ps;
				ps2 = &level.clients[level.sortedClients[1]].ps;
				trap_SetConfigstring ( CS_CLIENT_DUELHEALTHS, va("%i|%i|!", 
					ps1->stats[STAT_HEALTH], ps2->stats[STAT_HEALTH]));
			}
		}

		//rww - It seems we have decided there will be no warmup in duel.
		//if (!g_warmup.integer)
		{ //don't care about any of this stuff then, just add people and leave me alone
			level.warmupTime = 0;
			return;
		}
#if 0
		// if we don't have two players, go back to "waiting for players"
		if ( level.numPlayingClients != 2 ) {
			if ( level.warmupTime != -1 ) {
				level.warmupTime = -1;
				trap_SetConfigstring( CS_WARMUP, va("%i", level.warmupTime) );
				G_LogPrintf( "Warmup:\n" );
			}
			return;
		}

		if ( level.warmupTime == 0 ) {
			return;
		}

		// if the warmup is changed at the console, restart it
		if ( g_warmup.modificationCount != level.warmupModificationCount ) {
			level.warmupModificationCount = g_warmup.modificationCount;
			level.warmupTime = -1;
		}

		// if all players have arrived, start the countdown
		if ( level.warmupTime < 0 ) {
			if ( level.numPlayingClients == 2 ) {
				// fudge by -1 to account for extra delays
				level.warmupTime = level.time + ( g_warmup.integer - 1 ) * 1000;

				if (level.warmupTime < (level.time + 3000))
				{ //rww - this is an unpleasent hack to keep the level from resetting completely on the client (this happens when two map_restarts are issued rapidly)
					level.warmupTime = level.time + 3000;
				}
				trap_SetConfigstring( CS_WARMUP, va("%i", level.warmupTime) );
			}
			return;
		}

		// if the warmup time has counted down, restart
		if ( level.time > level.warmupTime ) {
			level.warmupTime += 10000;
			trap_Cvar_Set( "g_restarted", "1" );
			trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
			level.restarted = qtrue;
			return;
		}
#endif
	}
	else if (g_gametype.integer == GT_POWERDUEL)
	{
		if (level.numPlayingClients < 2)
		{ //hmm, ok, pull more in.
			g_dontFrickinCheck = qfalse;
		}

		if (level.numPlayingClients > 3)
		{ //umm..yes..lets take care of that then.
			int lone = 0, dbl = 0;

			G_PowerDuelCount(&lone, &dbl, qfalse);
			if (lone > 1)
			{
				G_RemoveDuelist(DUELTEAM_LONE);
			}
			else if (dbl > 2)
			{
				G_RemoveDuelist(DUELTEAM_DOUBLE);
			}
		}
		else if (level.numPlayingClients < 3)
		{ //hmm, someone disconnected or something and we need em
			int lone = 0, dbl = 0;

			G_PowerDuelCount(&lone, &dbl, qfalse);
			if (lone < 1)
			{
				g_dontFrickinCheck = qfalse;
			}
			else if (dbl < 1)
			{
				g_dontFrickinCheck = qfalse;
			}
		}

		// pull in a spectator if needed
		if (level.numPlayingClients < 3 && !g_dontFrickinCheck)
		{
			AddPowerDuelPlayers();

			if (level.numPlayingClients >= 3 &&
				G_CanResetDuelists())
			{
				gentity_t *te = G_TempEntity(vec3_origin, EV_GLOBAL_DUEL);
				te->r.svFlags |= SVF_BROADCAST;
				//this is really pretty nasty, but..
				te->s.otherEntityNum = level.sortedClients[0];
				te->s.otherEntityNum2 = level.sortedClients[1];
				te->s.groundEntityNum = level.sortedClients[2];

				trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("%i|%i|%i", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2] ) );
				G_ResetDuelists();

				g_dontFrickinCheck = qtrue;
			}
			else if (level.numPlayingClients > 0 ||
				level.numConnectedClients > 0)
			{
				if (g_duelPrintTimer < level.time)
				{ //print once every 10 seconds
					int lone = 0, dbl = 0;

					G_PowerDuelCount(&lone, &dbl, qtrue);
					if (lone < 1)
					{
						trap_SendServerCommand( -1, va("cp \"%s\n\"", G_GetStringEdString("MP_SVGAME", "DUELMORESINGLE")) );
					}
					else
					{
						trap_SendServerCommand( -1, va("cp \"%s\n\"", G_GetStringEdString("MP_SVGAME", "DUELMOREPAIRED")) );
					}
					g_duelPrintTimer = level.time + 10000;
				}
			}

			if (level.numPlayingClients >= 3 && level.numNonSpectatorClients >= 3)
			{ //pulled in a needed person
				if (G_CanResetDuelists())
				{
					gentity_t *te = G_TempEntity(vec3_origin, EV_GLOBAL_DUEL);
					te->r.svFlags |= SVF_BROADCAST;
					//this is really pretty nasty, but..
					te->s.otherEntityNum = level.sortedClients[0];
					te->s.otherEntityNum2 = level.sortedClients[1];
					te->s.groundEntityNum = level.sortedClients[2];

					trap_SetConfigstring ( CS_CLIENT_DUELISTS, va("%i|%i|%i", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2] ) );

					if ( g_austrian.integer )
					{
						G_LogPrintf("Duel Initiated: %s %d/%d vs %s %d/%d and %s %d/%d, kill limit: %d\n", 
							level.clients[level.sortedClients[0]].pers.netname,
							level.clients[level.sortedClients[0]].sess.wins,
							level.clients[level.sortedClients[0]].sess.losses,
							level.clients[level.sortedClients[1]].pers.netname,
							level.clients[level.sortedClients[1]].sess.wins,
							level.clients[level.sortedClients[1]].sess.losses,
							level.clients[level.sortedClients[2]].pers.netname,
							level.clients[level.sortedClients[2]].sess.wins,
							level.clients[level.sortedClients[2]].sess.losses,
							g_fraglimit.integer );
					}
					//trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
					//FIXME: This seems to cause problems. But we'd like to reset things whenever a new opponent is set.
				}
			}
		}
		else
		{ //if you have proper num of players then don't try to add again
			g_dontFrickinCheck = qtrue;
		}

		level.warmupTime = 0;
		return;
	}
	else if ( level.warmupTime != 0 ) {
		int		counts[TEAM_NUM_TEAMS];
		qboolean	notEnough = qfalse;

		if ( g_gametype.integer > GT_TEAM ) {
			counts[TEAM_BLUE] = TeamCount( -1, TEAM_BLUE );
			counts[TEAM_RED] = TeamCount( -1, TEAM_RED );

			if (g_gametype.integer == GT_SIEGE)
			{
				// Siege may be started/tested with only one occupied side.
				// Team balancing is still handled by g_teamForceBalance when
				// players actually choose teams.
				if (counts[TEAM_RED] < 1 && counts[TEAM_BLUE] < 1) {
					notEnough = qtrue;
				}
			}
			else if (counts[TEAM_RED] < 1 || counts[TEAM_BLUE] < 1) {
				notEnough = qtrue;
			}
		} else if ( level.numPlayingClients < 2 ) {
			notEnough = qtrue;
		}

		if ( notEnough ) {
			if ( level.warmupTime != -1 ) {
				level.warmupTime = -1;
				trap_SetConfigstring( CS_WARMUP, va("%i", level.warmupTime) );
				G_LogPrintf( "Warmup:\n" );
			}
			return; // still waiting for team members
		}

		if ( level.warmupTime == 0 ) {
			return;
		}

		// if the warmup is changed at the console, restart it
		/*
		if ( g_warmup.modificationCount != level.warmupModificationCount ) {
			level.warmupModificationCount = g_warmup.modificationCount;
			level.warmupTime = -1;
		}
		*/

		// if all players have arrived, start the countdown
		if ( level.warmupTime < 0 ) {
			// fudge by -1 to account for extra delays
			level.warmupTime = level.time + ( g_warmup.integer - 1 ) * 1000;
			trap_SetConfigstring( CS_WARMUP, va("%i", level.warmupTime) );
			return;
		}

		// if the warmup time has counted down, restart
		if ( level.time > level.warmupTime ) {
			level.warmupTime += 10000;
			trap_Cvar_Set( "g_restarted", "1" );
			trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
			level.restarted = qtrue;
			return;
		}
	}
}

void G_KickAllBots(void)
{
	int i;
	char netname[36];
	gclient_t	*cl;

	for ( i=0 ; i< g_maxclients.integer ; i++ )
	{
		cl = level.clients + i;
		if ( cl->pers.connected != CON_CONNECTED )
		{
			continue;
		}
		if ( !(g_entities[cl->ps.clientNum].r.svFlags & SVF_BOT) )
		{
			continue;
		}
		Q_strncpyz(netname, cl->pers.netname, sizeof(netname));
		Q_CleanStr(netname);
		trap_SendConsoleCommand( EXEC_INSERT, va("kick \"%s\"\n", netname) );
	}
}

/*
==================
CheckVote
==================
*/
void CheckVote( void ) {
	if ( level.voteExecuteTime && level.voteExecuteTime < level.time ) {
		level.voteExecuteTime = 0;
		trap_SendConsoleCommand( EXEC_APPEND, va("%s\n", level.voteString ) );

		if (level.votingGametype)
		{
			if (trap_Cvar_VariableIntegerValue("g_gametype") != level.votingGametypeTo)
			{ //If we're voting to a different game type, be sure to refresh all the map stuff
				const char *nextMap = G_RefreshNextMap(level.votingGametypeTo, qtrue);

				//[TABBots]
				//don't kick the bots anymore
				/*
				if (level.votingGametypeTo == GT_SIEGE)
				{ //ok, kick all the bots, cause the aren't supported!
                    G_KickAllBots();
					//just in case, set this to 0 too... I guess...maybe?
					//trap_Cvar_Set("bot_minplayers", "0");
				}
				*/
				//[/TABBots]

				if (nextMap && nextMap[0])
				{
					trap_SendConsoleCommand( EXEC_APPEND, va("map %s\n", nextMap ) );
				}
			}
			else
			{ //otherwise, just leave the map until a restart
				G_RefreshNextMap(level.votingGametypeTo, qfalse);
			}

			if (g_fraglimitVoteCorrection.integer)
			{ //This means to auto-correct fraglimit when voting to and from duel.
				const int currentGT = trap_Cvar_VariableIntegerValue("g_gametype");
				const int currentFL = trap_Cvar_VariableIntegerValue("fraglimit");
				const int currentTL = trap_Cvar_VariableIntegerValue("timelimit");

				if ((level.votingGametypeTo == GT_DUEL || level.votingGametypeTo == GT_POWERDUEL) && currentGT != GT_DUEL && currentGT != GT_POWERDUEL)
				{
					if (currentFL > 3 || !currentFL)
					{ //if voting to duel, and fraglimit is more than 3 (or unlimited), then set it down to 3
						trap_SendConsoleCommand(EXEC_APPEND, "fraglimit 3\n");
					}
					if (currentTL)
					{ //if voting to duel, and timelimit is set, make it unlimited
						trap_SendConsoleCommand(EXEC_APPEND, "timelimit 0\n");
					}
				}
				else if ((level.votingGametypeTo != GT_DUEL && level.votingGametypeTo != GT_POWERDUEL) &&
					(currentGT == GT_DUEL || currentGT == GT_POWERDUEL))
				{
					if (currentFL && currentFL < 20)
					{ //if voting from duel, an fraglimit is less than 20, then set it up to 20
						trap_SendConsoleCommand(EXEC_APPEND, "fraglimit 20\n");
					}
				}
			}

			level.votingGametype = qfalse;
			level.votingGametypeTo = 0;
		}
	}
	if ( !level.voteTime ) {
		return;
	}
	if ( level.time - level.voteTime >= VOTE_TIME ) {
		trap_SendServerCommand( -1, va("print \"%s\n\"", G_GetStringEdString("MP_SVGAME", "VOTEFAILED")) );
	} else {
		if ( level.voteYes > level.numVotingClients/2 ) {
			// execute the command, then remove the vote
			trap_SendServerCommand( -1, va("print \"%s\n\"", G_GetStringEdString("MP_SVGAME", "VOTEPASSED")) );
			level.voteExecuteTime = level.time + 3000;
		} else if ( level.voteNo >= level.numVotingClients/2 ) {
			// same behavior as a timeout
			trap_SendServerCommand( -1, va("print \"%s\n\"", G_GetStringEdString("MP_SVGAME", "VOTEFAILED")) );
		} else {
			// still waiting for a majority
			return;
		}
	}
	level.voteTime = 0;
	trap_SetConfigstring( CS_VOTE_TIME, "" );

}

/*
==================
PrintTeam
==================
*/
void PrintTeam(int team, char *message) {
	int i;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if (level.clients[i].sess.sessionTeam != team)
			continue;
		trap_SendServerCommand( i, message );
	}
}

/*
==================
SetLeader
==================
*/
void SetLeader(int team, int client) {
	int i;

	if ( level.clients[client].pers.connected == CON_DISCONNECTED ) {
		PrintTeam(team, va("print \"%s is not connected\n\"", level.clients[client].pers.netname) );
		return;
	}
	if (level.clients[client].sess.sessionTeam != team) {
		PrintTeam(team, va("print \"%s is not on the team anymore\n\"", level.clients[client].pers.netname) );
		return;
	}
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if (level.clients[i].sess.sessionTeam != team)
			continue;
		if (level.clients[i].sess.teamLeader) {
			level.clients[i].sess.teamLeader = qfalse;
			ClientUserinfoChanged(i);
		}
	}
	level.clients[client].sess.teamLeader = qtrue;
	ClientUserinfoChanged( client );
	PrintTeam(team, va("print \"%s %s\n\"", level.clients[client].pers.netname, G_GetStringEdString("MP_SVGAME", "NEWTEAMLEADER")) );
}

/*
==================
CheckTeamLeader
==================
*/
void CheckTeamLeader( int team ) {
int i;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if (level.clients[i].sess.sessionTeam != team)
			continue;
		if (level.clients[i].sess.teamLeader)
			break;
	}
	if (i >= level.maxclients) {
		for ( i = 0 ; i < level.maxclients ; i++ ) {
			if (level.clients[i].sess.sessionTeam != team)
				continue;
			if (!(g_entities[i].r.svFlags & SVF_BOT)) {
				level.clients[i].sess.teamLeader = qtrue;
				break;
			}
		}
		for ( i = 0 ; i < level.maxclients ; i++ ) {
			if (level.clients[i].sess.sessionTeam != team)
				continue;
			level.clients[i].sess.teamLeader = qtrue;
			break;
		}
	}
}

/*
==================
CheckTeamVote
==================
*/
void CheckTeamVote( int team ) {
	int cs_offset;

	if ( team == TEAM_RED )
		cs_offset = 0;
	else if ( team == TEAM_BLUE )
		cs_offset = 1;
	else
		return;

	if ( !level.teamVoteTime[cs_offset] ) {
		return;
	}
	if ( level.time - level.teamVoteTime[cs_offset] >= VOTE_TIME ) {
		trap_SendServerCommand( -1, va("print \"%s\n\"", G_GetStringEdString("MP_SVGAME", "TEAMVOTEFAILED")) );
	} else {
		if ( level.teamVoteYes[cs_offset] > level.numteamVotingClients[cs_offset]/2 ) {
			// execute the command, then remove the vote
			trap_SendServerCommand( -1, va("print \"%s\n\"", G_GetStringEdString("MP_SVGAME", "TEAMVOTEPASSED")) );
			//
			if ( !Q_strncmp( "leader", level.teamVoteString[cs_offset], 6) ) {
				//set the team leader
				//SetLeader(team, atoi(level.teamVoteString[cs_offset] + 7));
			}
			else {
				trap_SendConsoleCommand( EXEC_APPEND, va("%s\n", level.teamVoteString[cs_offset] ) );
			}
		} else if ( level.teamVoteNo[cs_offset] >= level.numteamVotingClients[cs_offset]/2 ) {
			// same behavior as a timeout
			trap_SendServerCommand( -1, va("print \"%s\n\"", G_GetStringEdString("MP_SVGAME", "TEAMVOTEFAILED")) );
		} else {
			// still waiting for a majority
			return;
		}
	}
	level.teamVoteTime[cs_offset] = 0;
	trap_SetConfigstring( CS_TEAMVOTE_TIME + cs_offset, "" );

}


/*
==================
CheckCvars
==================
*/
void CheckCvars( void ) {
	static int lastMod = -1;
	
	if ( g_password.modificationCount != lastMod ) {
		char password[MAX_INFO_STRING];
		char *c = password;
		lastMod = g_password.modificationCount;
		
		Q_strncpyz(password, g_password.string, sizeof(password));
		while( *c )
		{
			if ( *c == '%' )
			{
				*c = '.';
			}
			c++;
		}
		trap_Cvar_Set("g_password", password );

		if ( *g_password.string && Q_stricmp( g_password.string, "none" ) ) {
			trap_Cvar_Set( "g_needpass", "1" );
		} else {
			trap_Cvar_Set( "g_needpass", "0" );
		}
	}
}

//[CoOp]
//This checks for the end of a sound script being played on this entity
void ICARUS_SoundCheck(gentity_t *ent)
{
	if(trap_ICARUS_TaskIDPending(ent, TID_CHAN_VOICE) && ent->IcarusSoundTime < level.time)
	{
		trap_ICARUS_TaskIDComplete(ent, TID_CHAN_VOICE);
	}
}
//[/CoOp]

/*
=============================
OBP_ResetAISchedulingStats

Resets V24/V28 AI/navigation telemetry, optimization caches and the
per-client waypoint schedule.  Called at map initialization and by "obp_aistats reset".
=============================
*/
void OBP_ResetAISchedulingStats(void)
{
	obp_aiBotThinkCalls = 0;
	obp_aiBotThinkPeakPerFrame = 0;
	obp_aiNpcThinkCalls = 0;
	obp_aiNpcBStateCalls = 0;
	obp_aiNavWaypointQueries = 0;
	obp_aiNavWaypointSkips = 0;
	obp_aiNavWaypointForced = 0;
	obp_aiNavWaypointPeakPerFrame = 0;
	obp_aiNpcCombatPointSearches = 0;
	obp_aiNpcCombatPointCandidates = 0;
	obp_aiNpcCombatPointLOSChecks = 0;
	obp_aiNpcCombatPointRouteChecks = 0;
	obp_aiNpcCombatPointSolidChecks = 0;
	NPC_OBPResetCombatExecutionStats();
	NPC_OBPResetSpecializedCombatStats();

	BotAI_ResetOptimizationStats();
	NPC_OBPResetOptimizationStats();
	NAVNEW_OBPResetRouteCache();

	memset(obp_navNextUpdate, 0, sizeof(obp_navNextUpdate));
	memset(obp_navInitialized, 0, sizeof(obp_navInitialized));
	memset(obp_navLastOrigin, 0, sizeof(obp_navLastOrigin));
	obp_navScheduleStartTime = level.startTime;
	obp_navStatsFrameTime = -1;
	obp_navQueriesThisFrame = 0;
}

/*
=============================
OBP_UpdatePlayerWaypoint

The original MP code performed an AAS nearest-node query for every connected
client on every server frame whenever NPC support was enabled.  With 64
clients that can mean thousands of route queries per second.  V24 keeps the
waypoint current at a configurable cadence, staggers clients across the
interval and refreshes immediately after a teleport/large displacement.
=============================
*/
static void OBP_UpdatePlayerWaypoint(int clientNum)
{
	gentity_t *ent;
	int interval;
	int maxClients;
	int firstDelay;
	qboolean forced = qfalse;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}

	if (obp_navScheduleStartTime != level.startTime)
	{
		OBP_ResetAISchedulingStats();
	}

	ent = &g_entities[clientNum];
	if (!ent->inuse || !ent->client || ent->client->pers.connected != CON_CONNECTED ||
		ent->client->sess.sessionTeam == TEAM_SPECTATOR)
	{
		obp_navInitialized[clientNum] = qfalse;
		return;
	}

	if (obp_navStatsFrameTime != level.time)
	{
		obp_navStatsFrameTime = level.time;
		obp_navQueriesThisFrame = 0;
	}

	interval = g_navPlayerWaypointMsec.integer;
	if (interval < 0)
	{
		interval = 0;
	}
	else if (interval > 1000)
	{
		interval = 1000;
	}

	if (obp_navInitialized[clientNum])
	{
		vec3_t delta;
		VectorSubtract(ent->r.currentOrigin, obp_navLastOrigin[clientNum], delta);
		if (VectorLengthSquared(delta) > (128.0f * 128.0f))
		{
			forced = qtrue;
		}
	}

	if (interval > 0 && obp_navInitialized[clientNum] && !forced &&
		level.time < obp_navNextUpdate[clientNum])
	{
		obp_aiNavWaypointSkips++;
		return;
	}

	NAV_FindPlayerWaypoint(clientNum);
	VectorCopy(ent->r.currentOrigin, obp_navLastOrigin[clientNum]);
	obp_aiNavWaypointQueries++;
	obp_navQueriesThisFrame++;
	if (obp_navQueriesThisFrame > obp_aiNavWaypointPeakPerFrame)
	{
		obp_aiNavWaypointPeakPerFrame = obp_navQueriesThisFrame;
	}
	if (forced)
	{
		obp_aiNavWaypointForced++;
	}

	if (interval <= 0)
	{
		obp_navNextUpdate[clientNum] = level.time;
	}
	else if (!obp_navInitialized[clientNum])
	{
		maxClients = g_maxclients.integer;
		if (maxClients < 1 || maxClients > MAX_CLIENTS)
		{
			maxClients = MAX_CLIENTS;
		}
		firstDelay = ((clientNum + 1) * interval) / maxClients;
		if (firstDelay < 1)
		{
			firstDelay = 1;
		}
		obp_navNextUpdate[clientNum] = level.time + firstDelay;
	}
	else
	{
		obp_navNextUpdate[clientNum] = level.time + interval;
	}

	obp_navInitialized[clientNum] = qtrue;
}

/*
=============
G_RunThink

Runs thinking code for this frame if necessary
=============
*/
void G_RunThink (gentity_t *ent) {
	float	thinktime;
	// Only construction that needs the chosen player profile waits for Join.
	// Ordinary NPC decisions, world callbacks and existing scripts remain live.
	if (G_CampaignDeferPlayerSetupThink(ent)) return;

	thinktime = ent->nextthink;
	if (thinktime <= 0) {
		goto runicarus;
	}
	if (thinktime > level.time) {
		goto runicarus;
	}
	
	ent->nextthink = 0;
	if (!ent->think) {
		//G_Error ( "NULL ent->think");
		goto runicarus;
	}
	ent->think (ent);

runicarus:
	if ( ent->inuse )
	{
		//[CoOp]
		//total hack to let ICARUS know that dowaits on sound files have ended
		Q3_CheckTasksCompleted(ent);
		//[/CoOp]
		trap_ICARUS_MaintainTaskManager(ent->s.number);
	}
}


//[CoOp]
//animation function for map entities and stuff.
/*
-------------------------
G_Animate
-------------------------
*/

static void G_Animate ( gentity_t *self )
{
	if ( self->s.eFlags & EF_SHADER_ANIM )
	{
		return;
	}
	if ( self->s.frame == self->endFrame )
	{
		if ( self->r.svFlags & SVF_ANIMATING )
		{
			/* RACC - no ghoul2 support at the moment
			// ghoul2 requires some extra checks to see if the animation is done since it doesn't set the current frame directly
			if ( self->ghoul2 )
			{
				float frame, junk2;
				int junk;

				// I guess query ghoul2 to find out what the current frame is and see if we are done.
				trap_G2API_GetBoneAnimIndex( &self->ghoul2[self->playerModel], self->rootBone, 
									(cg.time?cg.time:level.time), &frame, &junk, &junk, &junk, &junk2, NULL );

				// It NEVER seems to get to what you'd think the last frame would be, so I'm doing this to try and catch when the animation has stopped
				if ( frame + 1 >= self->endFrame )
				{
					self->svFlags &= ~SVF_ANIMATING;
					Q3_TaskIDComplete( self, TID_ANIM_BOTH );
				}
			}
			else // not ghoul2 */
			{
				if ( self->loopAnim )
				{
					self->s.frame = self->startFrame;
				}
				else
				{
					self->r.svFlags &= ~SVF_ANIMATING;
				}

				//Finished sequence - FIXME: only do this once even on looping anims?
				trap_ICARUS_TaskIDComplete( self, TID_ANIM_BOTH );
			}
		}
		return;
	}

	self->r.svFlags |= SVF_ANIMATING;

	/* RAFIXME - add ghoul2 support.
	// With ghoul2, we'll just set the desired start and end frame and let it do it's thing.
	if ( self->ghoul2.size())
	{
		self->s.frame = self->endFrame;
		
		gi.G2API_SetBoneAnimIndex( &self->ghoul2[self->playerModel], self->rootBone, 
									self->startFrame, self->endFrame, BONE_ANIM_OVERRIDE_FREEZE, 1.0f, cg.time );
		return;
	}
	*/

	if ( self->startFrame < self->endFrame )
	{
		if ( self->s.frame < self->startFrame || self->s.frame > self->endFrame )
		{
			self->s.frame = self->startFrame;
		}
		else
		{
			self->s.frame++;
		}
	}
	else if ( self->startFrame > self->endFrame )
	{
		if ( self->s.frame > self->startFrame || self->s.frame < self->endFrame )
		{
			self->s.frame = self->startFrame;
		}
		else
		{
			self->s.frame--;
		}
	}
	else
	{
		self->s.frame = self->endFrame;
	}
}
//[/CoOp]

int g_LastFrameTime = 0;
int g_TimeSinceLastFrame = 0;

qboolean gDoSlowMoDuel = qfalse;
int gSlowMoDuelTime = 0;

//#define _G_FRAME_PERFANAL

void NAV_CheckCalcPaths( void )
{	
	if ( navCalcPathTime && navCalcPathTime < level.time )
	{//first time we've ever loaded this map...
		vmCvar_t	mapname;
		vmCvar_t	ckSum;

		trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );
		trap_Cvar_Register( &ckSum, "sv_mapChecksum", "", CVAR_ROM );

		//clear all the failed edges
		trap_Nav_ClearAllFailedEdges();

		//Calculate all paths
		//[RawMapName]
		G_Printf( "OBP NAV: rebuilding navigation for %s...\n", level.rawmapname );
		NAV_CalculatePaths( level.rawmapname, ckSum.integer );
		//NAV_CalculatePaths( mapname.string, ckSum.integer );
		//[/RawMapName]
		
		trap_Nav_CalculatePaths(qfalse);

#ifndef FINAL_BUILD
		if ( fatalErrors )
		{
			Com_Printf( S_COLOR_RED"Not saving .nav file due to fatal nav errors\n" );
		}
		else 
#endif
		//[RawMapName]
		if ( trap_Nav_Save( level.rawmapname, ckSum.integer ) == qfalse )
		//if ( trap_Nav_Save( mapname.string, ckSum.integer ) == qfalse )
		//[/RawMapName]
		{
			//[RawMapName]
			Com_Printf("Unable to save navigations data for map \"%s\" (checksum:%d)\n", level.rawmapname, ckSum.integer );
			//Com_Printf("Unable to save navigations data for map \"%s\" (checksum:%d)\n", mapname.string, ckSum.integer );
			//[/RawMapName]
		}
		/* The raw waypoint table is build scratch; never carry it to another map. */
		NAV_ClearStoredWaypoints();
		navCalcPathTime = 0;
		G_Printf( "OBP NAV: navigation rebuild finished for %s\n", level.rawmapname );
	}
}

//so shared code can get the local time depending on the side it's executed on
int BG_GetTime(void)
{
	return level.time;
}

/*
================
G_RunFrame

Advances the non-player objects in the world
================
*/
void ClearNPCGlobals( void );
void AI_UpdateGroups( void );
void ClearPlayerAlertEvents( void );
void SiegeCheckTimers(void);
//[ROQFILES]
extern qboolean inGameCinematic;
//[ROQFILES]
//[CoOp]
extern void UpdatePlayerScriptTarget(void);
extern void UpdatePlayerCameraPos(void);
extern void G_CheckSpecialPersistentEvents( gentity_t *ent );
//[/CoOp]
void WP_SaberStartMissileBlockCheck( gentity_t *self, usercmd_t *ucmd );
extern void Jedi_Decloak( gentity_t *self );

qboolean G_PointInBounds( vec3_t point, vec3_t mins, vec3_t maxs );

int g_siegeRespawnCheck = 0;
int obp_ffaRespawnTimerCheck =0;//[FFARespawnTimer]

int G_SiegeRespawnWaveInterval(void)
{
	int seconds;

	if (g_gametype.integer != GT_SIEGE)
	{
		return 0;
	}

	// New cvar is an override only. Keep g_siegeRespawn compatibility when it is 0.
	seconds = g_siegeRespawnWaveTime.integer;
	if (seconds <= 0)
	{
		seconds = g_siegeRespawn.integer;
	}

	if (seconds <= 0)
	{
		return 0;
	}

	if (seconds < 1)
	{
		seconds = 1;
	}
	else if (seconds > 120)
	{
		seconds = 120;
	}

	return seconds * 1000;
}

int G_SiegeRespawnWaveMarkerTime(void)
{
	int waveTime = G_SiegeRespawnWaveInterval();
	int markerTime;

	if (!waveTime)
	{
		return 0;
	}

	// Keep the temporary spectator marker alive for at least two waves.
	markerTime = waveTime * 2;
	if (markerTime < 20000)
	{
		markerTime = 20000;
	}

	return markerTime;
}

//[AREAPORTALFIX]
void SetMoverState( gentity_t *ent, moverState_t moverState, int time );
//[/AREAPORTALFIX]

extern void ShieldThink(gentity_t *self);
extern void ShieldGoSolid(gentity_t *self);
extern void pas_think(gentity_t *self);

/*
 * Describe live deployed equipment, including equipment outside its owner's
 * PVS. Inventory ownership and the old seeker/sentry gameplay flags cannot
 * provide this information: seekers are NPCs and multiple sentries are legal.
 * Rebuild once after world processing, before any spectator copies a player's
 * snapshot. One entity pass serves every client, and no gameplay state changes.
 */
static void G_UpdateDeployedItemHud(void)
{
	qboolean liveOwner[MAX_CLIENTS];
	int i, clientCount = level.maxclients, entityCount = level.num_entities;

	if (clientCount < 0) clientCount = 0;
	if (clientCount > MAX_CLIENTS) clientCount = MAX_CLIENTS;
	if (entityCount > MAX_GENTITIES) entityCount = MAX_GENTITIES;
	for (i = 0; i < MAX_CLIENTS; ++i)
	{
		gentity_t *owner = &g_entities[i];
		g_clients[i].ps.stats[STAT_HUD_DEPLOYED_ITEMS] = 0;
		if (owner->client) owner->client->ps.stats[STAT_HUD_DEPLOYED_ITEMS] = 0;
		liveOwner[i] = i < clientCount && owner->inuse && owner->client &&
			owner->client->pers.connected == CON_CONNECTED && owner->health > 0 &&
			owner->client->ps.stats[STAT_HEALTH] > 0 &&
			!(owner->client->ps.eFlags & EF_DEAD) && owner->client->ps.pm_type != PM_DEAD &&
			owner->client->sess.sessionTeam != TEAM_SPECTATOR &&
			owner->client->tempSpectate <= level.time;
	}
	if (level.intermissiontime) return;

	for (i = MAX_CLIENTS; i < entityCount; ++i)
	{
		gentity_t *device = &g_entities[i], *owner;
		int ownerNum, bit = 0;
		if (!device->inuse || device->health <= 0 || (device->s.eFlags & EF_DEAD)) continue;
		ownerNum = device->s.owner;
		if (ownerNum < 0 || ownerNum >= clientCount || !liveOwner[ownerNum]) continue;
		owner = &g_entities[ownerNum];

		if (device->s.eType == ET_NPC && device->client &&
			device->client->NPC_class == CLASS_SEEKER &&
			owner->client->remote == device && device->originalactivator == owner)
		{
			bit = OBP_HUD_DEPLOYED_SEEKER;
		}
		else if (device->s.eType == ET_SPECIAL && device->s.modelindex == HI_SHIELD &&
			device->classname && !strcmp(device->classname, "item_shield") &&
			device->parent == owner &&
			(device->think == ShieldThink || device->think == ShieldGoSolid))
		{
			/* The short friendly-pass opening is still a deployed shield.
			 * A shield waiting to deploy or scheduled for removal is not. */
			bit = OBP_HUD_DEPLOYED_SHIELD;
		}
		else if (device->s.eType == ET_GENERAL && device->classname &&
			!strcmp(device->classname, "sentryGun") && device->parent == owner &&
			device->genericValue3 == ownerNum &&
			device->genericValue2 == owner->client->sess.sessionTeam && device->think == pas_think)
		{
			bit = OBP_HUD_DEPLOYED_SENTRY;
		}
		owner->client->ps.stats[STAT_HUD_DEPLOYED_ITEMS] |= bit;
	}
}

void G_RunFrame( int levelTime ) {
	int			i;
	gentity_t	*ent;
	int			msec;
	qboolean	checkpointWorld;
#ifdef _G_FRAME_PERFANAL
	int			iTimer_ItemRun = 0;
	int			iTimer_ROFF = 0;
	int			iTimer_ClientEndframe = 0;
	int			iTimer_GameChecks = 0;
	int			iTimer_Queues = 0;
	void		*timer_ItemRun;
	void		*timer_ROFF;
	void		*timer_ClientEndframe;
	void		*timer_GameChecks;
	void		*timer_Queues;
#endif

	// A restore transaction must finish replacing the world before it runs.
	// Profile selection itself is a live spectator overlay, not a world pause.
	if (BG_IsCooperativeGametype(g_gametype.integer) &&
		trap_Cvar_VariableIntegerValue("g_campaignLoading")) {
		G_UpdateCvars();
		return;
	}
	if (G_CampaignVideoPaused(levelTime)) return;

	//[ROQFILES]
	if(inGameCinematic)
	{//don't update the game world if an ROQ files is running.
		return;
	}
	//[/ROQFILES]

	// Reclaim any leaked BG_TempAlloc scratch memory once per frame.
	// This prevents long-running MP sessions (many map loads/matches) from
	// eventually crashing due to temp allocator tail drift.

	if (g_gametype.integer == GT_SIEGE &&
		G_SiegeRespawnWaveInterval() &&
		g_siegeRespawnCheck < level.time)
	{ //check for a respawn wave
		int i = 0;
		gentity_t *clEnt;
		while (i < MAX_CLIENTS)
		{
			clEnt = &g_entities[i];

			if (clEnt->inuse && clEnt->client &&
				clEnt->client->tempSpectate > level.time &&
				clEnt->client->sess.sessionTeam != TEAM_SPECTATOR)
			{
				respawn(clEnt);
				clEnt->client->tempSpectate = 0;
			}
			i++;
		}

		g_siegeRespawnCheck = level.time + G_SiegeRespawnWaveInterval();
	}

	if (g_gametype.integer == GT_SIEGE)
	{
		G_SiegeObjectiveHintsThink();
	}

	//[FFARespawnTimer]
	if ((g_gametype.integer == GT_FFA || g_gametype.integer == GT_TEAM
		|| g_gametype.integer == GT_CTF) &&
		obp_ffaRespawnTimer.integer &&
		obp_ffaRespawnTimerCheck < level.time)
	{
		int i = 0;
		gentity_t *clEnt;
		while (i < MAX_CLIENTS)
		{
			clEnt = &g_entities[i];

			if (clEnt->inuse && clEnt->client &&
				clEnt->client->tempSpectate > level.time &&
				clEnt->client->sess.sessionTeam != TEAM_SPECTATOR)
			{
				respawn(clEnt);
				clEnt->client->tempSpectate = 0;
			}
			i++;
		}

		obp_ffaRespawnTimerCheck = level.time + 15000;
	}
	//[/FFARespawnTimer]

	if (gDoSlowMoDuel)
	{
		if (level.restarted)
		{
			char buf[128];
			float tFVal = 0;

			trap_Cvar_VariableStringBuffer("timescale", buf, sizeof(buf));

			tFVal = atof(buf);

			trap_Cvar_Set("timescale", "1");
			if (tFVal == 1.0f)
			{
				gDoSlowMoDuel = qfalse;
			}
		}
		else
		{
			float timeDif = (level.time - gSlowMoDuelTime); //difference in time between when the slow motion was initiated and now
			float useDif = 0; //the difference to use when actually setting the timescale

			if (timeDif < 150)
			{
				trap_Cvar_Set("timescale", "0.1f");
			}
			else if (timeDif < 1150)
			{
				useDif = (timeDif/1000); //scale from 0.1 up to 1
				if (useDif < 0.1)
				{
					useDif = 0.1;
				}
				if (useDif > 1.0)
				{
					useDif = 1.0;
				}
				trap_Cvar_Set("timescale", va("%f", useDif));
			}
			else
			{
				char buf[128];
				float tFVal = 0;

				trap_Cvar_VariableStringBuffer("timescale", buf, sizeof(buf));

				tFVal = atof(buf);

				trap_Cvar_Set("timescale", "1");
				if (timeDif > 1500 && tFVal == 1.0f)
				{
					gDoSlowMoDuel = qfalse;
				}
			}
		}
	}

	// if we are waiting for the level to restart, do nothing
	if ( level.restarted ) {
		return;
	}

	level.framenum++;
	level.previousTime = level.time;
	level.time = levelTime;
	msec = level.time - level.previousTime;

	// Preparation may defer the player's profile-dependent construction, but
	// every ordinary entity uses the normal world frame while the menu is open.
	G_UpdateCvars();
	checkpointWorld = G_CampaignBeginCheckpointWorld();
	if (G_CampaignWaitingForPlayer()) G_CampaignPrepareFrame();
	G_CampaignFrame();
	Rail_Update();

	if ((g_allowNPC.integer || BG_IsCooperativeGametype(g_gametype.integer)))
	{
		NAV_CheckCalcPaths();
	}

	AI_UpdateGroups();

	if ((g_allowNPC.integer || BG_IsCooperativeGametype(g_gametype.integer)))
	{
		if ( d_altRoutes.integer )
		{
			trap_Nav_CheckAllFailedEdges();
		}
		trap_Nav_ClearCheckedNodes();

		//remember last waypoint, clear current one
		for ( i = 0; i < level.num_entities ; i++) 
		{
			ent = &g_entities[i];

			if ( !ent->inuse )
				continue;

			if ( ent->waypoint != WAYPOINT_NONE 
				&& ent->noWaypointTime < level.time )
			{
				ent->lastWaypoint = ent->waypoint;
				ent->waypoint = WAYPOINT_NONE;
			}
			if ( d_altRoutes.integer )
			{
				trap_Nav_CheckFailedNodes( ent );
			}
		}

		//Look to clear out old events
		ClearPlayerAlertEvents();
	}

	g_TimeSinceLastFrame = (level.time - g_LastFrameTime);

#ifdef _G_FRAME_PERFANAL
	trap_PrecisionTimer_Start(&timer_ItemRun);
#endif
	//
	// go through all allocated objects
	//
	ent = &g_entities[0];
	for (i=0 ; i<level.num_entities ; i++, ent++) {
		// A script can start a movie while this loop is already running. Stop
		// other actors/triggers in this frame as well as subsequent frames.
		if (G_CampaignVideoActive()) break;
		if ( !ent->inuse ) {
			continue;
		}

		// clear events that are too old
		if ( level.time - ent->eventTime > EVENT_VALID_MSEC ) {
			if ( ent->s.event ) {
				ent->s.event = 0;	// &= EV_EVENT_BITS;
				if ( ent->client ) {
					ent->client->ps.externalEvent = 0;
					// predicted events should never be set to zero
					//ent->client->ps.events[0] = 0;
					//ent->client->ps.events[1] = 0;
				}
			}
			if ( ent->freeAfterEvent ) {
				// tempEntities or dropped items completely go away after their event.
				// Tracked sounds become persistent only while their owner still references them.
				if (ent->s.eFlags & EF_SOUNDTRACKER)
				{
					if (!G_FinishSoundTrackerEvent(ent))
					{
						continue;
					}
				}
				else
				{
					G_FreeEntity( ent );
					continue;
				}
			} else if ( ent->unlinkAfterEvent ) {
				// items that will respawn will hide themselves after their pickup event
				ent->unlinkAfterEvent = qfalse;
				trap_UnlinkEntity( ent );
			}
		}

		// temporary entities don't think
		if ( ent->freeAfterEvent ) {
			continue;
		}
		//[ROFF]
		G_Roff(ent);
		//[/ROFF]

		// Existing checkpoint scripts use the saved player transform while the
		// menu's free camera stays separate. Only scripted world tasks run for
		// this private actor; joining is still required for player gameplay.
		if (G_CampaignPrivateCheckpointPlayer(ent)) {
			Q3_CheckTasksCompleted(ent);
			trap_ICARUS_MaintainTaskManager(ent->s.number);
			continue;
		}

		//[CoOp]
		if( !ent->client )
		{//handle map entity animations
			//RAFIXME - no SVF_SELF_ANIMATING flag
			//if ( !(ent->svFlags & SVF_SELF_ANIMATING) )
			{//FIXME: make sure this is done only for models with frames?
				//Or just flag as animating?
				if ( ent->s.eFlags & EF_ANIM_ONCE )
				{
					ent->s.frame++;
				}
				else if ( !(ent->s.eFlags & EF_ANIM_ALLFAST) )
				{
					G_Animate( ent );
				}
			}
		}
		//[/CoOp]

		if ( !ent->r.linked && ent->neverFree ) {
			continue;
		}

		//[CoOp]
		//Check for special sound/sight events.
		G_CheckSpecialPersistentEvents( ent );
		//[/CoOp]

		if ( ent->s.eType == ET_MISSILE ) {
			G_RunMissile( ent );
			continue;
		}

		if ( ent->s.eType == ET_ITEM || ent->physicsObject ) {
#if 0 //use if body dragging enabled?
			if (ent->s.eType == ET_BODY)
			{ //special case for bodies
				float grav = 3.0f;
				float mass = 0.14f;
				float bounce = 1.15f;

				G_RunExPhys(ent, grav, mass, bounce, qfalse, NULL, 0);
			}
			else
			{
				G_RunItem( ent );
			}
#else
			G_RunItem( ent );
#endif
			continue;
		}

		if ( ent->s.eType == ET_MOVER ) {
			G_RunMover( ent );
			continue;
		}

		//[Test]
		//something is causing clients to be disconnected/not in use between the beginning 
		//and here.  Added this additional check so that we don't give weird problems downstream.
		if(!ent->inuse)
		{
			continue;
		}
		//[/Test]
		
		//[AREAPORTALFIX]
		//fix for self-deactivating areaportals in Siege
		if ( ent->s.eType == ET_MOVER && g_gametype.integer == GT_SIEGE && level.intermissiontime)
		{
			if ( !Q_stricmp("func_door", ent->classname) && ent->moverState != MOVER_POS1 )
			{
				SetMoverState( ent, MOVER_POS1, level.time );
				if ( ent->teammaster == ent || !ent->teammaster ) 
				{
					trap_AdjustAreaPortalState( ent, qfalse );
				}

				//stop the looping sound
				ent->s.loopSound = 0;
				ent->s.loopIsSoundset = qfalse;
			}
			continue;
		}
		//[/AREAPORTALFIX]

		if ( i < MAX_CLIENTS ) 
		{
			G_CheckClientTimeouts ( ent );
			
			if (ent->client->inSpaceIndex && ent->client->inSpaceIndex != ENTITYNUM_NONE)
			{ //we're in space, check for suffocating and for exiting
                gentity_t *spacetrigger = &g_entities[ent->client->inSpaceIndex];

				if (!spacetrigger->inuse ||
					!G_PointInBounds(ent->client->ps.origin, spacetrigger->r.absmin, spacetrigger->r.absmax))
				{ //no longer in space then I suppose
                    ent->client->inSpaceIndex = 0;					
				}
				else
				{ //check for suffocation
                    if (ent->client->inSpaceSuffocation < level.time)
					{ //suffocate!
						if (ent->health > 0 && ent->takedamage)
						{ //if they're still alive..
							G_Damage(ent, spacetrigger, spacetrigger, NULL, ent->client->ps.origin, Q_irand(50, 70), DAMAGE_NO_ARMOR, MOD_SUICIDE);

							if (ent->health > 0)
							{ //did that last one kill them?
								//play the choking sound
								G_EntitySound(ent, CHAN_VOICE, G_SoundIndex(va( "*choke%d.wav", Q_irand( 1, 3 ) )));

								//make them grasp their throat
								ent->client->ps.forceHandExtend = HANDEXTEND_CHOKE;
								ent->client->ps.forceHandExtendTime = level.time + 2000;
							}
						}

						ent->client->inSpaceSuffocation = level.time + Q_irand(100, 200);
					}
				}
			}
			//[SentryHack]
			if(ent->client->isHacking == -100)
			{//Sentry hack time, pretty much a copy and paste of the below
				//gentity_t *hacked = &g_entities[ent->client->isHacking];
				vec3_t angDif;

				VectorSubtract(ent->client->ps.viewangles, ent->client->hackingAngles, angDif);

				//keep him in the "use" anim
				if (ent->client->ps.torsoAnim != BOTH_CONSOLE1)
				{
					G_SetAnim( ent, NULL, SETANIM_TORSO, BOTH_CONSOLE1, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD, 0 );
				}
				else
				{
					ent->client->ps.torsoTimer = 500;
				}
				ent->client->ps.weaponTime = ent->client->ps.torsoTimer;

				if (!(ent->client->pers.cmd.buttons & BUTTON_USE_HOLDABLE))
				{ //have to keep holding use
					ent->client->isHacking = 0;
					ent->client->ps.hackingTime = 0;
					ent->client->ps.stats[STAT_HOLDABLE_ITEMS] |= (1 << HI_SENTRY_GUN);
				}
				/*
				else if (!G_PointInBounds( ent->client->ps.origin, hacked->r.absmin, hacked->r.absmax ))
				{ //they stepped outside the thing they're hacking, so reset hacking time
					ent->client->isHacking = 0;
					ent->client->ps.hackingTime = 0;
				}
				else if (VectorLength(angDif) > 10.0f)
				{ //must remain facing generally the same angle as when we start
					ent->client->isHacking = 0;
					ent->client->ps.hackingTime = 0;
				}
				*/
			}

			//[/SentryHack]
			else if (ent->client->isHacking)
			{ //hacking checks
				gentity_t *hacked = &g_entities[ent->client->isHacking];
				vec3_t angDif;

				VectorSubtract(ent->client->ps.viewangles, ent->client->hackingAngles, angDif);

				//keep him in the "use" anim
				if (ent->client->ps.torsoAnim != BOTH_CONSOLE1)
				{
					G_SetAnim( ent, NULL, SETANIM_TORSO, BOTH_CONSOLE1, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD, 0 );
				}
				else
				{
					ent->client->ps.torsoTimer = 500;
				}
				ent->client->ps.weaponTime = ent->client->ps.torsoTimer;

				if (!(ent->client->pers.cmd.buttons & BUTTON_USE))
				{ //have to keep holding use
					ent->client->isHacking = 0;
					ent->client->ps.hackingTime = 0;
				}
				else if (!hacked || !hacked->inuse)
				{ //shouldn't happen, but safety first
					ent->client->isHacking = 0;
					ent->client->ps.hackingTime = 0;
				}
				else if (!G_PointInBounds( ent->client->ps.origin, hacked->r.absmin, hacked->r.absmax ))
				{ //they stepped outside the thing they're hacking, so reset hacking time
					ent->client->isHacking = 0;
					ent->client->ps.hackingTime = 0;
				}
				else if (VectorLength(angDif) > 10.0f)
				{ //must remain facing generally the same angle as when we start
					ent->client->isHacking = 0;
					ent->client->ps.hackingTime = 0;
				}
			}

//[ExpSys]
#define JETPACK_DEFUEL_RATE		500 //approx. 20 seconds of idle use from a fully charged fuel amt
#define JETPACK_REFUEL_RATE		100 //seems fair
//#define JETPACK_DEFUEL_RATE		200 //approx. 20 seconds of idle use from a fully charged fuel amt
//#define JETPACK_REFUEL_RATE		150 //seems fair
//[/ExpSys]
			if (ent->client->jetPackOn)
			{ //using jetpack, drain fuel
				if (ent->client->jetPackDebReduce < level.time)
				{
					//[JetpackSys]
					if (ent->client->pers.cmd.forwardmove || ent->client->pers.cmd.upmove || ent->client->pers.cmd.rightmove)
					{ //only use fuel when actually boosting.
						ent->client->ps.jetpackFuel -= 5;
					}

					/*
					if (ent->client->pers.cmd.upmove > 0)
					{ //take more if they're thrusting
						ent->client->ps.jetpackFuel -= 2;
					}
					else
					{
						ent->client->ps.jetpackFuel--;
					}
					*/
					//[/JetpackSys]
					
					if (ent->client->ps.jetpackFuel <= 0)
					{ //turn it off
						ent->client->ps.jetpackFuel = 0;
						Jetpack_Off(ent);
					}
					ent->client->jetPackDebReduce = level.time + JETPACK_DEFUEL_RATE;
				}
			}
			else 	
			{
			if (ent->client->ps.jetpackFuel < 250 && ent->client->skillLevel[SK_JETPACK] == FORCE_LEVEL_3 && ent->client->skillLevel[SK_FLAMETHROWER] <= FORCE_LEVEL_3  || ent->client->ps.jetpackFuel < 250 && ent->client->skillLevel[SK_JETPACK] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_FLAMETHROWER] == FORCE_LEVEL_3  )
			{ //recharge jetpack
				if (ent->client->jetPackDebRecharge < level.time)
				{
					ent->client->ps.jetpackFuel++;
					ent->client->jetPackDebRecharge = level.time + JETPACK_REFUEL_RATE;
				}
			}
			else if (ent->client->ps.jetpackFuel < 150 && ent->client->skillLevel[SK_JETPACK] == FORCE_LEVEL_2 && ent->client->skillLevel[SK_FLAMETHROWER] <= FORCE_LEVEL_2  || ent->client->ps.jetpackFuel < 150 && ent->client->skillLevel[SK_JETPACK] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_FLAMETHROWER] == FORCE_LEVEL_2  )
			{ //recharge jetpack
				if (ent->client->jetPackDebRecharge < level.time)
				{
					ent->client->ps.jetpackFuel++;
					ent->client->jetPackDebRecharge = level.time + JETPACK_REFUEL_RATE;
				}
			}
			else if (ent->client->ps.jetpackFuel < 100 && ent->client->skillLevel[SK_JETPACK] == FORCE_LEVEL_1 && ent->client->skillLevel[SK_FLAMETHROWER] <= FORCE_LEVEL_1 || ent->client->ps.jetpackFuel < 100 && ent->client->skillLevel[SK_JETPACK] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_FLAMETHROWER] == FORCE_LEVEL_1 )
			{ //recharge jetpack
				if (ent->client->jetPackDebRecharge < level.time)
				{
					ent->client->ps.jetpackFuel++;
					ent->client->jetPackDebRecharge = level.time + JETPACK_REFUEL_RATE;
				}		
			
			}
			else if (ent->client->ps.jetpackFuel < 100 && (ent->client->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_JETPACK) || ent->client->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_FLAMETHROWER)))
			{	
				if (ent->client->jetPackDebRecharge < level.time)
				{
					ent->client->ps.jetpackFuel++;
					ent->client->jetPackDebRecharge = level.time + JETPACK_REFUEL_RATE;
				}	
			}
			}

#define CLOAK_DEFUEL_RATE		500 //approx. 20 seconds of idle use from a fully charged fuel amt
#define CLOAK_REFUEL_RATE		100 //seems fair
			if (ent->client->ps.powerups[PW_CLOAKED])
			{ //using cloak, drain battery
				if (ent->client->cloakDebReduce < level.time)
				{
					ent->client->ps.cloakFuel--;
					
					if (ent->client->ps.cloakFuel <= 0)
					{ //turn it off
						ent->client->ps.cloakFuel = 0;
						Jedi_Decloak(ent);
					}
					ent->client->cloakDebReduce = level.time + CLOAK_DEFUEL_RATE;
				}
			}
			else if (ent->client->ps.powerups[PW_SPHERESHIELDED])
			{ //using cloak, drain battery
				if (ent->client->cloakDebReduce < level.time)
				{
					ent->client->ps.cloakFuel--;
					
					if (ent->client->ps.cloakFuel <= 0)
					{ //turn it off
						ent->client->ps.cloakFuel = 0;
						Sphereshield_Off(ent);
					}
					ent->client->cloakDebReduce = level.time + CLOAK_DEFUEL_RATE;
				}
			}
			else if (ent->client->ps.powerups[PW_OVERLOADED])
			{ //using cloak, drain battery
				if (ent->client->cloakDebReduce < level.time)
				{
					ent->client->ps.cloakFuel--;
					
					if (ent->client->ps.cloakFuel <= 0)
					{ //turn it off
						ent->client->ps.cloakFuel = 0;
						Overload_Off(ent);
					}
					ent->client->cloakDebReduce = level.time + CLOAK_DEFUEL_RATE;
				}
			}
			else
			{
			if (ent->client->ps.cloakFuel < 250 && ent->client->skillLevel[SK_CLOAK] == FORCE_LEVEL_3 && ent->client->skillLevel[SK_ELECTROSHOCKER] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_SPHERESHIELD] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_OVERLOAD] <= FORCE_LEVEL_3|| 
			ent->client->ps.cloakFuel < 250 && ent->client->skillLevel[SK_CLOAK] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_ELECTROSHOCKER] == FORCE_LEVEL_3 && ent->client->skillLevel[SK_SPHERESHIELD] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_OVERLOAD] <= FORCE_LEVEL_3|| 
			ent->client->ps.cloakFuel < 250 && ent->client->skillLevel[SK_CLOAK] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_ELECTROSHOCKER] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_SPHERESHIELD] == FORCE_LEVEL_3 && ent->client->skillLevel[SK_OVERLOAD] <= FORCE_LEVEL_3 ||
			ent->client->ps.cloakFuel < 250 && ent->client->skillLevel[SK_CLOAK] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_ELECTROSHOCKER] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_SPHERESHIELD] <= FORCE_LEVEL_3 && ent->client->skillLevel[SK_OVERLOAD] == FORCE_LEVEL_3)
			{ //recharge cloak
				if (ent->client->cloakDebRecharge < level.time)
				{
					ent->client->ps.cloakFuel++;
					ent->client->cloakDebRecharge = level.time + CLOAK_REFUEL_RATE;
				}
			}
			else if (ent->client->ps.cloakFuel < 150 && ent->client->skillLevel[SK_CLOAK] == FORCE_LEVEL_2 && ent->client->skillLevel[SK_ELECTROSHOCKER] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_SPHERESHIELD] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_OVERLOAD] <= FORCE_LEVEL_2 || 
			ent->client->ps.cloakFuel < 150 && ent->client->skillLevel[SK_CLOAK] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_ELECTROSHOCKER] == FORCE_LEVEL_2 && ent->client->skillLevel[SK_SPHERESHIELD] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_OVERLOAD] <= FORCE_LEVEL_2 || 
			ent->client->ps.cloakFuel < 150 && ent->client->skillLevel[SK_CLOAK] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_ELECTROSHOCKER] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_SPHERESHIELD] == FORCE_LEVEL_2 && ent->client->skillLevel[SK_OVERLOAD] <= FORCE_LEVEL_2 ||
			ent->client->ps.cloakFuel < 150 && ent->client->skillLevel[SK_CLOAK] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_ELECTROSHOCKER] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_SPHERESHIELD] <= FORCE_LEVEL_2 && ent->client->skillLevel[SK_OVERLOAD] == FORCE_LEVEL_2)
			{ //recharge cloak
				if (ent->client->cloakDebRecharge < level.time)
				{
					ent->client->ps.cloakFuel++;
					ent->client->cloakDebRecharge = level.time + CLOAK_REFUEL_RATE;
				}
			}		
			else if (ent->client->ps.cloakFuel < 100 && ent->client->skillLevel[SK_CLOAK] == FORCE_LEVEL_1 && ent->client->skillLevel[SK_ELECTROSHOCKER] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_SPHERESHIELD] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_OVERLOAD] <= FORCE_LEVEL_1 || 
			ent->client->ps.cloakFuel < 100 && ent->client->skillLevel[SK_CLOAK] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_ELECTROSHOCKER] == FORCE_LEVEL_1 && ent->client->skillLevel[SK_SPHERESHIELD] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_OVERLOAD] <= FORCE_LEVEL_1 || 
			ent->client->ps.cloakFuel < 100 && ent->client->skillLevel[SK_CLOAK] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_ELECTROSHOCKER] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_SPHERESHIELD] == FORCE_LEVEL_1 && ent->client->skillLevel[SK_OVERLOAD] <= FORCE_LEVEL_1 ||
			ent->client->ps.cloakFuel < 100 && ent->client->skillLevel[SK_CLOAK] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_ELECTROSHOCKER] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_SPHERESHIELD] <= FORCE_LEVEL_1 && ent->client->skillLevel[SK_OVERLOAD] == FORCE_LEVEL_1)
			{ //recharge cloak
				if (ent->client->cloakDebRecharge < level.time)
				{
					ent->client->ps.cloakFuel++;
					ent->client->cloakDebRecharge = level.time + CLOAK_REFUEL_RATE;
				}
			}
			else if (ent->client->ps.cloakFuel < 100 && (ent->client->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_CLOAK) || ent->client->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_ELECTROSHOCKER) || ent->client->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_SPHERESHIELD) || ent->client->ps.stats[STAT_HOLDABLE_ITEMS] & (1 << HI_OVERLOAD)))
			{	
				if (ent->client->cloakDebRecharge < level.time)
				{
					ent->client->ps.cloakFuel++;
					ent->client->cloakDebRecharge = level.time + CLOAK_REFUEL_RATE;
				}		
			}
			}

			if (g_gametype.integer == GT_SIEGE &&
				ent->client->siegeClass != -1 &&
				(bgSiegeClasses[ent->client->siegeClass].classflags & (1<<CFL_STATVIEWER)))
			{ //see if it's time to send this guy an update of extended info
				if (ent->client->siegeEDataSend < level.time)
				{
                    G_SiegeClientExData(ent);
					ent->client->siegeEDataSend = level.time + 1000; //once every sec seems ok
				}
			}

			if((!level.intermissiontime)&&!(ent->client->ps.pm_flags&PMF_FOLLOW) && ent->client->sess.sessionTeam != TEAM_SPECTATOR)
			{
				WP_ForcePowersUpdate(ent, &ent->client->pers.cmd );
				WP_SaberPositionUpdate(ent, &ent->client->pers.cmd);
				WP_SaberStartMissileBlockCheck(ent, &ent->client->pers.cmd);
			}

			if ((g_allowNPC.integer || BG_IsCooperativeGametype(g_gametype.integer)))
			{
				OBP_UpdatePlayerWaypoint(i);
			}

			//[CoOp]
			//total hack to let ICARUS know that dowaits on sound files have ended
			Q3_CheckTasksCompleted(ent);
			//[/CoOp]
			trap_ICARUS_MaintainTaskManager(ent->s.number);

			G_RunClient( ent );
			continue;
		}
		else if (ent->s.eType == ET_NPC)
		{
			int j;
			// turn off any expired powerups
			for ( j = 0 ; j < MAX_POWERUPS ; j++ ) {
				if ( ent->client->ps.powerups[ j ] < level.time ) {
					ent->client->ps.powerups[ j ] = 0;
				}
			}

			WP_ForcePowersUpdate(ent, &ent->client->pers.cmd );
			WP_SaberPositionUpdate(ent, &ent->client->pers.cmd);
			WP_SaberStartMissileBlockCheck(ent, &ent->client->pers.cmd);
		}

		G_RunThink( ent );

		if ((g_allowNPC.integer || BG_IsCooperativeGametype(g_gametype.integer)))
		{
			ClearNPCGlobals();
		}
	}
#ifdef _G_FRAME_PERFANAL
	iTimer_ItemRun = trap_PrecisionTimer_End(timer_ItemRun);
#endif
	if (G_CampaignVideoActive())
	{
		if (checkpointWorld) G_CampaignEndCheckpointWorld();
		G_LinkPendingMissiles();
		return;
	}

	SiegeCheckTimers();
	//[CoOp]
	UpdatePlayerScriptTarget();
	UpdatePlayerCameraPos();
	//[/CoOp]

	//[dynamicMusic]
	if( DMSData.valid )
	{//if we're using DMS so we need to update the system.
		G_DynamicMusicUpdate();
	}
	//[/dynamicMusic]

	//[ROFF]
	//the ROFF syscalls are broken, removed them.
	/*
#ifdef _G_FRAME_PERFANAL
	trap_PrecisionTimer_Start(&timer_ROFF);
#endif
	trap_ROFF_UpdateEntities();
#ifdef _G_FRAME_PERFANAL
	iTimer_ROFF = trap_PrecisionTimer_End(timer_ROFF);
#endif
	*/
	//[/ROFF]



#ifdef _G_FRAME_PERFANAL
	trap_PrecisionTimer_Start(&timer_ClientEndframe);
#endif
	if (checkpointWorld) G_CampaignEndCheckpointWorld();
	// perform final fixups on the players
	G_UpdateDeployedItemHud();
	ent = &g_entities[0];
	for (i=0 ; i < level.maxclients ; i++, ent++ ) {
		if ( ent->inuse ) {
			ClientEndFrame( ent );
		}
	}
#ifdef _G_FRAME_PERFANAL
	iTimer_ClientEndframe = trap_PrecisionTimer_End(timer_ClientEndframe);
#endif



#ifdef _G_FRAME_PERFANAL
	trap_PrecisionTimer_Start(&timer_GameChecks);
#endif
	// see if it is time to do a tournement restart
	CheckTournament();

	// see if it is time to end the level
	CheckExitRules();

	//[LastManStanding]
	CheckLMS();
	//[/LastManStanding]

	// update to team status?
	CheckTeamStatus();

	// cancel vote if timed out
	CheckVote();

	// check team votes
	CheckTeamVote( TEAM_RED );
	CheckTeamVote( TEAM_BLUE );

	//[AdminSys]
	//analyze teams to make sure the teams are balanced if g_teamForceBalance is set to 2 or better.
	if(g_teamForceBalance.integer > 1)
	{
		CheckTeamBalance();
	}
	//[/AdminSys]

	// for tracking changes
	CheckCvars();

	if (g_listEntity.integer) {
		for (i = 0; i < MAX_GENTITIES; i++) {
			G_Printf("%4i: %s\n", i, g_entities[i].classname);
		}
		trap_Cvar_Set("g_listEntity", "0");
	}
#ifdef _G_FRAME_PERFANAL
	iTimer_GameChecks = trap_PrecisionTimer_End(timer_GameChecks);
#endif



#ifdef _G_FRAME_PERFANAL
	trap_PrecisionTimer_Start(&timer_Queues);
#endif
	//At the end of the frame, send out the ghoul2 kill queue, if there is one
	G_SendG2KillQueue();

	if (gQueueScoreMessage)
	{
		if (gQueueScoreMessageTime < level.time)
		{
			SendScoreboardMessageToAllClients();

			gQueueScoreMessageTime = 0;
			gQueueScoreMessage = 0;
		}
	}
#ifdef _G_FRAME_PERFANAL
	iTimer_Queues = trap_PrecisionTimer_End(timer_Queues);
#endif



#ifdef _G_FRAME_PERFANAL
	Com_Printf("---------------\nItemRun: %i\nROFF: %i\nClientEndframe: %i\nGameChecks: %i\nQueues: %i\n---------------\n",
		iTimer_ItemRun,
		iTimer_ROFF,
		iTimer_ClientEndframe,
		iTimer_GameChecks,
		iTimer_Queues);
#endif

	/* Finish birth visibility after weapon setup, without another physics tick.
	 * Save the same linked state that the outgoing snapshot will observe. */
	G_LinkPendingMissiles();
	G_CampaignAutosaveFrame();
	g_LastFrameTime = level.time;
}

const char *G_GetStringEdString(char *refSection, char *refName)
{
	/*
	static char text[1024]={0};
	trap_SP_GetStringTextString(va("%s_%s", refSection, refName), text, sizeof(text));
	return text;
	*/
	
	//Well, it would've been lovely doing it the above way, but it would mean mixing
	//languages for the client depending on what the server is. So we'll mark this as
	//a stringed reference with @@@ and send the refname to the client, and when it goes
	//to print it will get scanned for the stringed reference indication and dealt with
	//properly.
	static char text[1024]={0};
	Com_sprintf(text, sizeof(text), "@@@%s", refName);
	return text;
}

qboolean G_UsingSPMapProgression( void )
{
	return level.spMapProgression;
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_g_main
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_g_main
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
