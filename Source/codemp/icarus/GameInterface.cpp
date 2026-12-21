/*
===========================================================================
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// ICARUS Utility functions
//rww - mangled to work in server exe setting.

#include "game/g_public.h"
#include "server/server.h"
#include "interface.h"
#include "GameInterface.h"
#include "qcommon/RoffSystem.h"
#include "Q3_Interface.h"
#include "Q3_Registers.h"
#include "server/sv_gameapi.h"
#include "obp_cinematic_scripts.h"

ICARUS_Instance		*iICARUS;
bufferlist_t		ICARUS_BufferList;
entlist_t			ICARUS_EntList;

extern uint32_t Com_BlockChecksum (const void *buffer, int length);
extern	void	Q3_DebugPrint( int level, const char *format, ... );

int			ICARUS_entFilter = -1;

/*
=============
ICARUS_GetScript

gets the named script from the cache or disk if not already loaded
=============
*/

int ICARUS_GetScript( const char *name, char **buf )
{
	bufferlist_t::iterator		ei;
	//Make sure the caller is valid

	//Attempt to retrieve a precached script
	ei = ICARUS_BufferList.find( (char *) name );

	//Not found, check the disk
	if ( ei == ICARUS_BufferList.end() )
	{
		if ( ICARUS_RegisterScript( name ) == false )
			return 0;

		//Script is now inserted, retrieve it and pass through
		ei = ICARUS_BufferList.find( (char *) name );

		if ( ei == ICARUS_BufferList.end() )
		{
			//NOTENOTE: This is an internal error in STL if this happens...
			assert(0);
			return 0;
		}
	}

	*buf = (*ei).second->buffer;
	return (*ei).second->length;
}

// Resolve these two stock scene dependencies only when the script is about to
// run. Precache/interrogation must retain the original bytes: the required NPCs
// normally do not exist yet while the map's resources are being cached.
// This does not change general affect semantics or create replacement actors.
struct narSceneContinuation_t {
 const char *name, *actor;
 int length;
 unsigned char digest[MD5_DIGEST_SIZE];
 int spans[6][2], spanCount;
};
static const narSceneContinuation_t narSceneContinuations[] = {
	{ "scripts/t2_rancor/hurry1c", "NPC_FAKEPLAYER1", 1596,
	  { 0x06, 0x28, 0x32, 0x59, 0xc2, 0x6b, 0x98, 0x1f, 0x65, 0x1f, 0x64, 0xf1, 0xf2, 0xfb, 0x3b, 0xf4 },
	  { {0, 812}, {1119, 1427}, {1490, 1596}, {1427, 1481} }, 4 },
	{ "scripts/t2_rancor/rancor_active", "NPC_RANCOR1", 3988,
	  { 0xc3, 0x8a, 0x6f, 0x37, 0x4e, 0xde, 0x44, 0xc3, 0xf4, 0x3f, 0xe8, 0x0f, 0x1b, 0x94, 0xb9, 0xa9 },
	  { {0, 1438}, {1580, 1844}, {1902, 1923}, {2122, 2988}, {3038, 3137}, {3241, 3979} }, 6 },
};
static std::vector<char> narSceneContinuationBytes[2];
static bool narSceneContinuationReported[2];

int ICARUS_GetScriptForRun(const char *name, char **buf)
{
 const int length = ICARUS_GetScript(name, buf);
 if (!length || !sv_gametype ||
     (sv_gametype->integer != GT_SINGLEPLAYER && sv_gametype->integer != GT_COOPERATIVE))
  return length;
 for (int i = 0; i < 2; ++i) {
  const narSceneContinuation_t &scene = narSceneContinuations[i];
  if (length != scene.length || Q_stricmp(name, scene.name)) continue;
  entlist_t::const_iterator actor = ICARUS_EntList.find(scene.actor);
  if (actor != ICARUS_EntList.end() && actor->second >= 0 && actor->second < MAX_GENTITIES &&
      gSequencers[actor->second] && gTaskManagers[actor->second])
   return length;
  MD5Context context;
  unsigned char digest[MD5_DIGEST_SIZE];
  MD5Init(&context);
  MD5Update(&context, reinterpret_cast<const unsigned char *>(*buf), (unsigned)length);
  MD5Final(&context, digest);
  if (memcmp(digest, scene.digest, sizeof(digest))) return length;
  std::vector<char> &continuation = narSceneContinuationBytes[i];
  if (continuation.empty()) {
   // Exact audited IBI record ranges. Actor-local commands are omitted only
   // because their recipient is absent. Original global waits, camera commands
   // and mission targets continue on the stable calling script entity.
   // hurry1c retains the turn signal and moves its recipient's turn before the
   // existing three-second reveal delay. rancor_active retains both nested
   // pillar effects and the selected prisoner's escape-button script.
   for (int span = 0; span < scene.spanCount; ++span)
    continuation.insert(continuation.end(), *buf + scene.spans[span][0], *buf + scene.spans[span][1]);
  }
  if (!narSceneContinuationReported[i]) {
   narSceneContinuationReported[i] = true;
   Com_Printf(S_COLOR_YELLOW "Campaign: '%s' at %d ms requires unassociated actor '%s'; continuing the original camera/mission commands without replacing the missing NPC.\n",
       scene.name, sv.time, scene.actor);
  }
  *buf = continuation.data();
  return (int)continuation.size();
 }
 return length;
}


// These stock Kor2 scenes run on a target_scriptrunner's activator. Their
// camera/fade continuation must survive a missing cinematic double without
// executing the double's animation, weapon, origin or other local mutations
// on a real player. Only the exact shipped bytecode is eligible.
static std::vector<char> korSceneContinuationBytes[5];
static bool korSceneContinuationReported[5];
static int ICARUS_AssociatedActorID(const char *name)
{
 entlist_t::const_iterator actor = ICARUS_EntList.find(name);
 if (actor == ICARUS_EntList.end() || actor->second < 0 || actor->second >= MAX_GENTITIES ||
     !gSequencers[actor->second] || !gTaskManagers[actor->second]) return -1;
 return actor->second;
}
// Both stock Tavion actors share this deathscript. FL_UNDYING can invoke it
// repeatedly, and a second AFFECT PLAYER FLUSH cancels the only cleanup track
// after MID_CINE_LS has consumed its one use. Claim before Run can parse AFFECT,
// including same-frame repeats before the authored 350 ms runner delay.
// An ordinary ICARUS variable uses the existing checkpoint serializer; it is
// cleared at instance initialization and restored with the saved variables.
static const char kor2PossessionEntryVariable[] = "__obp_kor2_midboss_ls_started";
enum kor2EntryClaim_t {
 KOR2_ENTRY_UNCHANGED,
 KOR2_ENTRY_NEW_VARIABLE,
 KOR2_ENTRY_EXISTING_VARIABLE,
 KOR2_ENTRY_DUPLICATE
};
static kor2EntryClaim_t ICARUS_ClaimKor2PossessionEntry(const char *name,
 const char *data, int length, int owner)
{
 if (length != 393 || Q_stricmp(name, "scripts/kor2/midboss_ls") ||
     !sv_gametype || (sv_gametype->integer != GT_SINGLEPLAYER &&
                     sv_gametype->integer != GT_COOPERATIVE) ||
     !sv_mapname || !sv_mapname->string || Q_stricmp(sv_mapname->string, "kor2"))
  return KOR2_ENTRY_UNCHANGED;
 if (ICARUS_AssociatedActorID("NPC_TAVION_FIRSTBOSS_LS") != owner &&
     ICARUS_AssociatedActorID("MID_TAVION_LS") != owner)
  return KOR2_ENTRY_UNCHANGED;
 static const unsigned char expected[MD5_DIGEST_SIZE] =
  {0x74,0x2f,0xc6,0x3a,0x4f,0x13,0x67,0xa3,0x43,0x78,0x80,0x88,0x7c,0x4e,0x90,0xf6};
 MD5Context context; unsigned char digest[MD5_DIGEST_SIZE];
 MD5Init(&context); MD5Update(&context, reinterpret_cast<const unsigned char *>(data), (unsigned)length);
 MD5Final(&context, digest);
 if (memcmp(digest, expected, sizeof(digest))) return KOR2_ENTRY_UNCHANGED;
 const int type = Q3_VariableDeclared(kor2PossessionEntryVariable);
 float started = 0.0f;
 if (type != VTYPE_NONE && (type != VTYPE_FLOAT ||
     !Q3_GetFloatVariable(kor2PossessionEntryVariable, &started))) {
  Com_Printf(S_COLOR_YELLOW "Campaign: cannot reserve stock Kor2 possession entry: '%s' has an incompatible type; running the original script.\n", kor2PossessionEntryVariable);
  return KOR2_ENTRY_UNCHANGED;
 }
 if (started != 0.0f) return KOR2_ENTRY_DUPLICATE;
 // A claimed scene stays protected after the one-use runner clears its
 // behavior or is removed. Only the first claim requires a ready owner/runner.
 const int runnerID = ICARUS_AssociatedActorID("MID_CINE_LS");
 const sharedEntity_t *runner = runnerID < 0 ? NULL : SV_GentityNum(runnerID);
 if (ICARUS_AssociatedActorID("PLAYER") < 0 || !runner ||
     !runner->classname || Q_stricmp(runner->classname, "target_scriptrunner") ||
     !runner->behaviorSet[BSET_USE] ||
     Q_stricmp(runner->behaviorSet[BSET_USE], "kor2/midboss_ls_2"))
  return KOR2_ENTRY_UNCHANGED;
 if (type == VTYPE_NONE) {
  Q3_DeclareVariable(TK_FLOAT, kor2PossessionEntryVariable);
  if (Q3_VariableDeclared(kor2PossessionEntryVariable) != VTYPE_FLOAT) {
   Com_Printf(S_COLOR_YELLOW "Campaign: cannot reserve stock Kor2 possession entry: script variable capacity is exhausted; running the original script.\n");
   return KOR2_ENTRY_UNCHANGED;
  }
 }
 Q3_SetFloatVariable(kor2PossessionEntryVariable, 1.0f);
 return type == VTYPE_NONE ? KOR2_ENTRY_NEW_VARIABLE : KOR2_ENTRY_EXISTING_VARIABLE;
}
static void ICARUS_ReleaseKor2PossessionEntry(kor2EntryClaim_t claim)
{
 if (claim == KOR2_ENTRY_NEW_VARIABLE) Q3_FreeVariable(kor2PossessionEntryVariable);
 else if (claim == KOR2_ENTRY_EXISTING_VARIABLE) Q3_SetFloatVariable(kor2PossessionEntryVariable, 0.0f);
}
static bool ICARUS_IdleSceneRunner(const char *name, int owner)
{
 const int id = ICARUS_AssociatedActorID(name);
 if (id < 0 || id == owner || gTaskManagers[id]->IsRunning()) return false;
 const sharedEntity_t *runner = SV_GentityNum(id);
 return runner && runner->classname && !Q_stricmp(runner->classname, "target_scriptrunner");
}
static void ICARUS_AppendSceneSpans(std::vector<char> &out, const char *data,
 const int spans[][2], int count)
{
 for (int i = 0; i < count; ++i) out.insert(out.end(), data + spans[i][0], data + spans[i][1]);
}
static void ICARUS_RetargetSceneAffect(std::vector<char> &out, int offset,
 const char *original, const char *runner)
{
 const int oldLength = (int)strlen(original) + 1, newLength = (int)strlen(runner) + 1;
 const int packedLength = LittleLong(newLength);
 // The complete input digest and audited retained ranges prove these offsets.
 out.erase(out.begin() + offset, out.begin() + offset + oldLength);
 out.insert(out.begin() + offset, runner, runner + newLength);
 memcpy(out.data() + offset - 4, &packedLength, sizeof(packedLength));
}
static int ICARUS_Kor2ScriptForActor(const char *name, char **buf, int length, int owner)
{
 if (!length || !sv_gametype ||
     (sv_gametype->integer != GT_SINGLEPLAYER && sv_gametype->integer != GT_COOPERATIVE)) return length;
 int scene = -1, key;
 const char *actor = NULL, *runner = NULL;
 static const unsigned char expected[3][MD5_DIGEST_SIZE] = {
  {0xbb,0xc9,0x33,0x97,0xa5,0xeb,0xda,0xa2,0x81,0x32,0x25,0xb6,0x97,0x45,0x53,0xa3},
  {0xb1,0xd6,0xc0,0xee,0xfa,0xae,0x44,0x95,0xee,0x57,0x1f,0xfb,0x6d,0xf2,0xdd,0xeb},
  {0xc4,0xc3,0x76,0x69,0x7a,0x0c,0x43,0x15,0xf2,0x6c,0xe0,0x1e,0x1f,0x56,0x50,0xb7}
 };
 if (length == 8710 && !Q_stricmp(name, "scripts/kor2/midboss_ls_2")) {
  scene = 0; key = 0;
  // A double can disappear after AFFECT has already been parsed. Keep the
  // authored parallel camera and cleanup clocks on owners this scene never
  // removes, even when every actor is present at entry. Never self-flush the
  // caller or steal an unrelated runner's active sequence.
  if (ICARUS_AssociatedActorID("PLAYER") != owner ||
      !ICARUS_IdleSceneRunner("MID_CINE_LS", owner)) return length;
 } else if (length == 8488 && !Q_stricmp(name, "scripts/kor2/endgame_ls_4")) {
  scene = 1; key = 3; actor = "END_JADEN4_LS"; runner = "END_CINE_LS_3";
 } else if (length == 3397 && !Q_stricmp(name, "scripts/kor2/endgame_ds_3")) {
  scene = 2; key = 4; actor = "END_JADEN4_DS"; runner = "END_CINE_DS_2";
 } else return length;
 if (scene && (ICARUS_AssociatedActorID(actor) >= 0 || !ICARUS_IdleSceneRunner(runner, owner))) return length;
 MD5Context context; unsigned char digest[MD5_DIGEST_SIZE];
 MD5Init(&context); MD5Update(&context, reinterpret_cast<const unsigned char *>(*buf), (unsigned)length);
 MD5Final(&context, digest);
 if (memcmp(digest, expected[scene], sizeof(digest))) return length;
 std::vector<char> &out = korSceneContinuationBytes[key];
 if (out.empty()) {
  if (!scene) {
   // Exact audited records from the hash-gated original. Each actor retains
   // its local commands and numeric waits. The stable parallel tracks retain
   // those same waits plus the original global commands, never actor setters
   // or speech. Only the cleanup track consumes the original final signal.
   static const int jaden_global[][2] = { {8,118}, {373,2522}, {2625,2947}, {3026,3950}, {4029,5741}, {5844,6490} };
   static const int jaden_local[][2] = { {8,50}, {118,373}, {806,827}, {1362,1383}, {1873,1894}, {2047,2068}, {2348,2369}, {2522,2646}, {2926,3047}, {3327,3348}, {3628,3649}, {3929,4050}, {4330,4351}, {4887,4908}, {5163,5184}, {5720,5865}, {6227,6248}, {6401,6422}, {6481,6490} };
   static const int ragnos_original[][2] = { {6490,7191} };
   static const int tavion_local[][2] = { {7191,7593}, {7618,7837}, {7868,8281}, {8306,8409}, {8701,8710} };
   static const int tavion_global[][2] = { {7432,7453}, {7528,7549}, {7593,7618}, {7720,7741}, {7816,7889}, {7967,7988}, {8069,8090}, {8281,8306}, {8409,8701} };
   out.insert(out.end(), *buf, *buf + 8); // original IBI header
   ICARUS_AppendSceneSpans(out, *buf, jaden_global, ARRAY_LEN(jaden_global));
   ICARUS_RetargetSceneAffect(out, 25, "mid_jaden_LS", "mid_cine_LS");
   ICARUS_AppendSceneSpans(out, *buf, jaden_local, ARRAY_LEN(jaden_local));
   ICARUS_AppendSceneSpans(out, *buf, ragnos_original, ARRAY_LEN(ragnos_original));
   ICARUS_AppendSceneSpans(out, *buf, tavion_local, ARRAY_LEN(tavion_local));
   ICARUS_AppendSceneSpans(out, *buf, tavion_global, ARRAY_LEN(tavion_global));
  } else if (scene == 1) {
   static const int spans[][2] = {{0,363},{663,3303},{3382,3763},{3866,5069},{5148,5481},{5560,8488}};
   ICARUS_AppendSceneSpans(out, *buf, spans, ARRAY_LEN(spans));
   ICARUS_RetargetSceneAffect(out, 25, "end_jaden4_LS", "end_cine_LS_3");
  } else {
   static const int spans[][2] = {{0,150},{729,3397}};
   ICARUS_AppendSceneSpans(out, *buf, spans, ARRAY_LEN(spans));
   ICARUS_RetargetSceneAffect(out, 98, "end_jaden4_DS", "end_cine_DS_2");
  }
 }
 if (!korSceneContinuationReported[key]) {
  korSceneContinuationReported[key] = true;
  if (!scene)
   Com_Printf(S_COLOR_YELLOW "Campaign: '%s' at %d ms keeps its original camera/cleanup sequence on verified scene owners so later cinematic actor loss cannot strand the fade.\n", name, sv.time);
  else
   Com_Printf(S_COLOR_YELLOW "Campaign: '%s' at %d ms has a missing cinematic owner; continuing its original global camera/mission commands on verified scene owners.\n", name, sv.time);
 }
 *buf = out.data();
 return (int)out.size();
}

// The stock Vjun2 drain nests its camera/pipe continuation under Waterbrush
// and Kyle. A genuinely missing association must not discard those global
// commands. Live Kyle navigation remains intact, including every authored
// task/wait; this does not time out or complete an obstructed movement task.
static std::vector<char> vjunDrainContinuationBytes[3];
static bool vjunDrainContinuationReported[3];
static int ICARUS_VjunDrainScriptForActor(const char *name, char **buf, int length, int owner)
{
 if (length != 3245 || Q_stricmp(name, "scripts/vjun2/water/water_remove_dan") ||
     !sv_gametype || (sv_gametype->integer != GT_SINGLEPLAYER &&
                     sv_gametype->integer != GT_COOPERATIVE)) return length;
 int missing = 0;
 if (ICARUS_AssociatedActorID("WATERBRUSH") < 0) missing |= 1;
 if (ICARUS_AssociatedActorID("NPC_TEMPKYLE") < 0) missing |= 2;
 if (!missing) return length;
 // The supplied runner has no run-on-activator flag. Its own live sequencer
 // owns this script and is never removed by it. Flattening only a missing
 // affect keeps the parent owner instead of self-affecting/flushing it.
 if (ICARUS_AssociatedActorID("WATER_REMOVE") != owner) return length;
 const sharedEntity_t *runner = SV_GentityNum(owner);
 if (!runner || !runner->classname || Q_stricmp(runner->classname, "target_scriptrunner")) return length;
 static const unsigned char expected[MD5_DIGEST_SIZE] =
  {0xad,0x3d,0x5c,0xff,0x5a,0xbd,0xf3,0x82,0xe0,0xa9,0x21,0x98,0x8e,0xca,0xcb,0x5e};
 MD5Context context; unsigned char digest[MD5_DIGEST_SIZE];
 MD5Init(&context); MD5Update(&context, reinterpret_cast<const unsigned char *>(*buf), (unsigned)length);
 MD5Final(&context, digest);
 if (memcmp(digest, expected, sizeof(digest))) return length;
 const int key = missing - 1;
 std::vector<char> &out = vjunDrainContinuationBytes[key];
 if (out.empty()) {
  // Audited original byte ranges, including balanced surviving affects.
  // The missing mover's local MOVE and missing Kyle's local mutations/nav
  // tasks are omitted; original global waits, camera and USEs are retained.
  static const int spans[3][8][2] = {
  { {0,956}, {1063,1563}, {1563,3236} },
  { {0,956}, {956,1063}, {1063,1563}, {2030,2116}, {2368,2716}, {2833,2854}, {3043,3071}, {3236,3245} },
  { {0,956}, {1063,1563}, {2030,2116}, {2368,2716}, {2833,2854}, {3043,3071} },
  };
  static const int counts[3] = {3, 8, 6};
  ICARUS_AppendSceneSpans(out, *buf, spans[key], counts[key]);
 }
 if (!vjunDrainContinuationReported[key]) {
  vjunDrainContinuationReported[key] = true;
  Com_Printf(S_COLOR_YELLOW "Campaign: '%s' at %d ms has missing drain-scene owner(s):%s%s; continuing original global commands without replacing the missing entities.\n",
   name, sv.time, (missing & 1) ? " Waterbrush" : "", (missing & 2) ? " npc_tempKyle" : "");
 }
 *buf = out.data();
 return (int)out.size();
}

/*
=============
ICARUS_RunScript

Runs the script by the given name
=============
*/
int ICARUS_RunScript( sharedEntity_t *ent, const char *name )
{
	char *buf;
	int len;

	//Make sure the caller is valid
	if ( gSequencers[ent->s.number] == NULL )
	{
		//Com_Printf( "%s : entity is not a valid script user\n", ent->classname );
		return false;
	}
#ifdef _HACK_FOR_TESTING_ONLY_1
	char namex[1024];
	char *blah = strstr(name, "stu/");
	int r = blah - name;
	if (blah)
	{
		int i = 0;
		while (i < r)
		{
			namex[i] = name[i];
			i++;
		}
		namex[i] = 0;
		strcat(namex, "ignorethisfolder/");
		i = strlen(namex);
		while (name[r] != '/')
		{
			r++;
		}
		r++;

		while (name[r])
		{
			namex[i] = name[r];
			r++;
			i++;
		}
		namex[i] = 0;
	}
	else
	{
		strcpy(namex, name);
	}

	len = ICARUS_GetScriptForRun (namex,  &buf);
	len = ICARUS_Kor2ScriptForActor(namex, &buf, len, ent->s.number);
	len = ICARUS_VjunDrainScriptForActor(namex, &buf, len, ent->s.number);
#else
	len = ICARUS_GetScriptForRun (name,  &buf);
	len = ICARUS_Kor2ScriptForActor(name, &buf, len, ent->s.number);
	len = ICARUS_VjunDrainScriptForActor(name, &buf, len, ent->s.number);
#endif
	if (len == 0)
	{
		return false;
	}

#ifdef _HACK_FOR_TESTING_ONLY_1
	const kor2EntryClaim_t entryClaim = ICARUS_ClaimKor2PossessionEntry(namex, buf, len, ent->s.number);
#else
	const kor2EntryClaim_t entryClaim = ICARUS_ClaimKor2PossessionEntry(name, buf, len, ent->s.number);
#endif
	if (entryClaim == KOR2_ENTRY_DUPLICATE) return true;

	//Attempt to run the script
	if S_FAILED(gSequencers[ent->s.number]->Run( buf, len )) {
		ICARUS_ReleaseKor2PossessionEntry(entryClaim);
		return false;
	}

	if ( ( ICARUS_entFilter == -1 ) || ( ICARUS_entFilter == ent->s.number ) )
	{
		Q3_DebugPrint( WL_VERBOSE, "%d Script %s executed by %s %s\n", svs.time, (char *) name, ent->classname, ent->targetname );
	}

	return true;
}

/*
=================
ICARUS_Init

Allocates a new ICARUS instance
=================
*/

void ICARUS_Init( void )
{
	// Fresh maps/restarts may reuse this engine process. Checkpoint loading
	// restores this claim later through the existing Q3_VariableLoad boundary.
	Q3_FreeVariable(kor2PossessionEntryVariable);

	//Link all interface functions
	Interface_Init( &interface_export );

	//Create the ICARUS instance for this session
	iICARUS = ICARUS_Instance::Create( &interface_export );

	if ( iICARUS == NULL )
	{
		Com_Error( ERR_DROP, "Unable to initialize ICARUS instance\n" );
		return;
	}
}

/*
=================
ICARUS_Shutdown

Frees up ICARUS resources from all entities
=================
*/

void ICARUS_Shutdown( void )
{
	bufferlist_t::iterator	ei;
	sharedEntity_t				*ent = SV_GentityNum(0);

	//Release all ICARUS resources from the entities
	for ( int i = 0; i < /*globals.num_entities*/MAX_GENTITIES; i++ )
	{
		ent = SV_GentityNum(i);

		if (gSequencers[i])
		{
			if (ent->s.number >= MAX_GENTITIES ||
				ent->s.number < 0)
			{
				ent->s.number = i;
				assert(0);
			}
			ICARUS_FreeEnt( ent );
		}
	}

	//Clear out all precached scripts
	for ( ei = ICARUS_BufferList.begin(); ei != ICARUS_BufferList.end(); ++ei )
	{
		//gi.Free( (*ei).second->buffer );
		ICARUS_Free((*ei).second->buffer);
		delete (*ei).second;
	}

	ICARUS_BufferList.clear();
	for (int i = 0; i < 2; ++i) {
		narSceneContinuationBytes[i].clear();
		narSceneContinuationReported[i] = false;
	}

	for (int i = 0; i < 5; ++i) {
		korSceneContinuationBytes[i].clear();
		korSceneContinuationReported[i] = false;
	}

	for (int i = 0; i < 3; ++i) {
		vjunDrainContinuationBytes[i].clear();
		vjunDrainContinuationReported[i] = false;
	}

	//Clear the name map
	ICARUS_EntList.clear();

	//Free this instance
	if ( iICARUS )
	{
		iICARUS->Delete();
		iICARUS = NULL;
	}
}

/*
==============
ICARUS_FreeEnt

Frees all ICARUS resources on an entity

WARNING!!! DO NOT DO THIS WHILE RUNNING A SCRIPT, ICARUS WILL CRASH!!!
FIXME: shouldn't ICARUS handle this internally?

==============
*/
void ICARUS_FreeEnt( sharedEntity_t *ent )
{
	assert( iICARUS );

	if (ent->s.number >= MAX_GENTITIES ||
		ent->s.number < 0)
	{
		assert(0);
		return;
	}

	//Make sure the ent is valid
	if ( gSequencers[ent->s.number] == NULL )
		return;

	//Remove them from the ICARUSE_EntList list so that when their g_entity index is reused, ICARUS doesn't try to affect the new (incorrect) ent.
	if VALIDSTRING( ent->script_targetname )
	{
		char	temp[1024];

		strncpy( (char *) temp, ent->script_targetname, 1023 );
		temp[ 1023 ] = 0;

		entlist_t::iterator it = ICARUS_EntList.find( Q_strupr(temp) );

		if (it != ICARUS_EntList.end())
		{
			ICARUS_EntList.erase(it);
		}
	}

	//Delete the sequencer and the task manager
	iICARUS->DeleteSequencer( gSequencers[ent->s.number] );

	//Clean up the pointers
	gSequencers[ent->s.number]		= NULL;
	gTaskManagers[ent->s.number]	= NULL;
}


/*
==============
ICARUS_ValidEnt

Determines whether or not an entity needs ICARUS information
==============
*/

bool ICARUS_ValidEnt( sharedEntity_t *ent )
{
	int i;

	//Targeted by a script
	if VALIDSTRING( ent->script_targetname )
		return true;

	//Potentially able to call a script
	for ( i = 0; i < NUM_BSETS; i++ )
	{
		if VALIDSTRING( ent->behaviorSet[i] )
		{
			//Com_Printf( "WARNING: Entity %d (%s) has behaviorSet but no script_targetname -- using targetname\n", ent->s.number, ent->targetname );

			//ent->script_targetname = ent->targetname;
			//rww - You CANNOT do things like this now. We're switching memory around to be able to read this memory from vm land,
			//and while this allows us to read it on our "fake" entity here, we can't modify pointers like this. We can however do
			//something completely hackish such as the following.
			assert(ent->s.number >= 0 && ent->s.number < MAX_GENTITIES);
			sharedEntity_t *trueEntity = SV_GentityNum(ent->s.number);
			//This works because we're modifying the actual shared game vm data and turning one pointer into another.
			//While these pointers both look like garbage to us in here, they are not.
			trueEntity->script_targetname = trueEntity->targetname;
			return true;
		}
	}

	return false;
}

/*
==============
ICARUS_AssociateEnt

Associate the entity's id and name so that it can be referenced later
==============
*/

void ICARUS_AssociateEnt( sharedEntity_t *ent )
{
	char	temp[1024];

	if ( VALIDSTRING( ent->script_targetname ) == false )
		return;

	strncpy( (char *) temp, ent->script_targetname, 1023 );
	temp[ 1023 ] = 0;

	ICARUS_EntList[ Q_strupr( (char *) temp ) ] = ent->s.number;
}

/*
==============
ICARUS_RegisterScript

Loads and caches a script
==============
*/

// The stock Nar Kreeta skip puts all mandatory cleanup inside an affect of
// npc_fakePlayerIntro. ICARUS discards that block if the double is gone, so
// the camera, ship, sound and objective setup can remain stranded. For this
// exact shipped bytecode only, close the affect immediately after removing
// the double. The player-owned sequencer then runs the original cleanup even
// without the double. No commands are invented, dropped or executed twice.
// This is an asset compatibility fix, not a change to general affect semantics.
static bool ICARUS_RepairNarKreetaSkip(const char *name, const char *data,
	long length, std::vector<char> &result)
{
	static const unsigned char expected[MD5_DIGEST_SIZE] = {
		0xd0, 0x90, 0xab, 0x62, 0x00, 0x34, 0x57, 0x94,
		0x65, 0x6f, 0x51, 0x7d, 0x1a, 0x88, 0x89, 0x89
	};
	if (!name || !data || length != 1371 ||
		Q_stricmp(name, "scripts/t2_rancor/intro_jarrod2_skip"))
		return false;
	MD5Context context;
	unsigned char digest[MD5_DIGEST_SIZE];
	MD5Init(&context);
	MD5Update(&context, reinterpret_cast<const unsigned char *>(data), (unsigned)length);
	MD5Final(&context, digest);
	if (memcmp(digest, expected, sizeof(expected))) return false;
	// Verified packed IBI offsets: remove(double) ends at 94, the matching
	// ID_BLOCK_END occupies [442,451). Move only that nine-byte record.
	result.assign(data, data + length);
	std::rotate(result.begin() + 94, result.begin() + 442, result.begin() + 451);
	return true;
}

bool ICARUS_RegisterScript( const char *name, qboolean bCalledDuringInterrogate /* = false */ )
{
	bufferlist_t::iterator	ei;
	pscript_t	*pscript;
	char		newname[MAX_FILENAME_LENGTH];
	char		*buffer = NULL;	// lose compiler warning about uninitialised vars
	long		length;

	//Make sure this isn't already cached
	ei = ICARUS_BufferList.find( (char *) name );

	// note special return condition here, if doing interrogate and we already have this file then we MUST return
	//	false (which stops the interrogator proceeding), this not only saves some time, but stops a potential
	//	script recursion bug which could lock the program in an infinite loop...   Return TRUE for normal though!
	//
	if ( ei != ICARUS_BufferList.end() )
		return (bCalledDuringInterrogate)?false:true;

	Com_sprintf( newname, sizeof(newname), "%s%s", name, IBI_EXT );


	// small update here, if called during interrogate, don't let gi.FS_ReadFile() complain because it can't
	//	find stuff like BS_RUN_AND_SHOOT as scriptname...   During FINALBUILD the message won't appear anyway, hence
	//	the ifndef, this just cuts down on internal error reports while testing release mode...
	//
	qboolean qbIgnoreFileRead = qfalse;
	//
	// NOTENOTE: For the moment I've taken this back out, to avoid doubling the number of fopen()'s per file.
#if 0//#ifndef FINAL_BUILD
	if (bCalledDuringInterrogate)
	{
		fileHandle_t file;

		gi.FS_Open( newname, &file, FS_READ );

		if ( file == NULL )
		{
			qbIgnoreFileRead = qtrue;	// warn disk code further down not to try FS_ReadFile()
		}
		else
		{
			gi.FS_Close( file );
		}
	}
#endif

	length = qbIgnoreFileRead ? -1 : FS_ReadFile( newname, (void **) &buffer );

	if ( length <= 0 )
	{
		// File not found, but keep quiet during interrogate stage, because of stuff like BS_RUN_AND_SHOOT as scriptname
		//
		if (!bCalledDuringInterrogate)
		{
			Com_Printf(S_COLOR_RED"Could not open file '%s'\n", newname );
		}
		return false;
	}

	pscript = new pscript_t;

	std::vector<char> cinematicScript;
	const bool remapped = ICARUS_RepairNarKreetaSkip( name, buffer, length, cinematicScript ) ||
		ICARUS_RemapOutcastScriptAnimations( name, buffer, length, cinematicScript );
	pscript->length = remapped ? (long)cinematicScript.size() : length;
	pscript->buffer = (char *) ICARUS_Malloc(pscript->length);//gi.Malloc(length, TAG_ICARUS, qfalse);
	memcpy (pscript->buffer, remapped ? &cinematicScript[0] : buffer, pscript->length);

	FS_FreeFile( buffer );

	ICARUS_BufferList[ name ] = pscript;

	return true;
}

void ICARUS_SoundPrecache(const char *filename)
{
	T_G_ICARUS_SOUNDINDEX *sharedMem = (T_G_ICARUS_SOUNDINDEX *)sv.mSharedMemory;

	strcpy( sharedMem->filename, filename );

	GVM_ICARUS_SoundIndex();
}

int ICARUS_GetIDForString( const char *string )
{
	T_G_ICARUS_GETSETIDFORSTRING *sharedMem = (T_G_ICARUS_GETSETIDFORSTRING *)sv.mSharedMemory;

	strcpy(sharedMem->string, string);

	return GVM_ICARUS_GetSetIDForString();
}

/*
-------------------------
ICARUS_InterrogateScript
-------------------------
*/

// at this point the filename should have had the "scripts" (Q3_SCRIPT_DIR) added to it (but not the IBI extension)
//
void ICARUS_InterrogateScript( const char *filename )
{
	CBlockStream	stream;
	CBlockMember	*blockMember;
	CBlock			block;

	if (!Q_stricmp(filename,"NULL") || !Q_stricmp(filename,"default"))
		return;

	//////////////////////////////////
	//
	// ensure "scripts" (Q3_SCRIPT_DIR), which will be missing if this was called recursively...
	//
	char sFilename[MAX_FILENAME_LENGTH];	// should really be MAX_QPATH (and 64 bytes instead of 1024), but this fits the rest of the code

	if (!Q_stricmpn(filename,Q3_SCRIPT_DIR,strlen(Q3_SCRIPT_DIR)))
	{
		Q_strncpyz(sFilename,filename,sizeof(sFilename));
	}
	else
	{
		Q_strncpyz(sFilename,va("%s/%s",Q3_SCRIPT_DIR,filename),sizeof(sFilename));
	}
	//
	//////////////////////////////////


	//Attempt to register this script
	if ( ICARUS_RegisterScript( sFilename, qtrue ) == false )	// true = bCalledDuringInterrogate
		return;

	char	*buf;
	long	len;

	//Attempt to retrieve the new script data
	if ( ( len = ICARUS_GetScript ( sFilename,  &buf ) ) == 0 )
		return;

	//Open the stream
	if ( stream.Open( buf, len ) == qfalse )
		return;

	const char	*sVal1, *sVal2;
	char		temp[1024];
	int			setID;

	//Now iterate through all blocks of the script, searching for keywords
	while ( stream.BlockAvailable() )
	{
		//Get a block
		if ( stream.ReadBlock( &block ) == qfalse )
			return;

		//Determine what type of block this is
		switch( block.GetBlockID() )
		{
		case ID_CAMERA:	// to cache ROFF files
			{
				float f = *(float *) block.GetMemberData( 0 );

				if (f == TYPE_PATH)
				{
					sVal1 = (const char *) block.GetMemberData( 1 );

					//we can do this I guess since the roff is loaded on the server.
					theROFFSystem.Cache((char *)sVal1, qfalse);
				}
			}
			break;

		case ID_PLAY:	// to cache ROFF files

			sVal1 = (const char *) block.GetMemberData( 0 );

			if (!Q_stricmp(sVal1,"PLAY_ROFF"))
			{
				sVal1 = (const char *) block.GetMemberData( 1 );

				//we can do this I guess since the roff is loaded on the server.
				theROFFSystem.Cache((char *)sVal1, qfalse);
			}
			break;

		//Run commands
		case ID_RUN:

			sVal1 = (const char *) block.GetMemberData( 0 );

			COM_StripExtension( sVal1, (char *) temp, sizeof( temp ) );
			ICARUS_InterrogateScript( (const char *) &temp );

			break;

		case ID_SOUND:
			//We can't just call over to S_RegisterSound or whatever because this is on the server.
			sVal1 = (const char *) block.GetMemberData( 1 );	//0 is channel, 1 is filename
			ICARUS_SoundPrecache(sVal1);
			break;

		case ID_SET:
			blockMember = block.GetMember( 0 );

			//NOTENOTE: This will not catch special case get() inlines! (There's not really a good way to do that)

			//Make sure we're testing against strings
			if ( blockMember->GetID() == TK_STRING )
			{
				sVal1 = (const char *) block.GetMemberData( 0 );
				sVal2 = (const char *) block.GetMemberData( 1 );

				//Get the id for this set identifier
				setID = ICARUS_GetIDForString( sVal1 );

				//Check against valid types
				switch ( setID )
				{
				case SET_SPAWNSCRIPT:
				case SET_USESCRIPT:
				case SET_AWAKESCRIPT:
				case SET_ANGERSCRIPT:
				case SET_ATTACKSCRIPT:
				case SET_VICTORYSCRIPT:
				case SET_LOSTENEMYSCRIPT:
				case SET_PAINSCRIPT:
				case SET_FLEESCRIPT:
				case SET_DEATHSCRIPT:
				case SET_DELAYEDSCRIPT:
				case SET_BLOCKEDSCRIPT:
				case SET_FFIRESCRIPT:
				case SET_FFDEATHSCRIPT:
				case SET_MINDTRICKSCRIPT:
				case SET_CINEMATIC_SKIPSCRIPT:
					//Recursively obtain all embedded scripts
					ICARUS_InterrogateScript( sVal2 );
					break;
				case SET_LOOPSOUND:		//like ID_SOUND, but set's looping
					ICARUS_SoundPrecache(sVal2);
					break;
				case SET_VIDEO_PLAY:	//in game cinematic
					//do nothing for MP.
					break;
				case SET_ADDRHANDBOLT_MODEL:
				case SET_ADDLHANDBOLT_MODEL:
					//do nothing for MP
					break;
				default:
					break;
				}
			}
			break;

		default:
			break;
		}

		//Clean out the block for the next pass
		block.Free();
	}

	//All done
	stream.Free();
}

stringID_table_t BSTable[] =
{
	ENUM2STRING(BS_DEFAULT),//# default behavior for that NPC
	ENUM2STRING(BS_ADVANCE_FIGHT),//# Advance to captureGoal and shoot enemies if you can
	ENUM2STRING(BS_SLEEP),//# Play awake script when startled by sound
	ENUM2STRING(BS_FOLLOW_LEADER),//# Follow your leader and shoot any enemies you come across
	ENUM2STRING(BS_JUMP),//# Face navgoal and jump to it.
	ENUM2STRING(BS_SEARCH),//# Using current waypoint as a base), search the immediate branches of waypoints for enemies
	ENUM2STRING(BS_WANDER),//# Wander down random waypoint paths
	ENUM2STRING(BS_NOCLIP),//# Moves through walls), etc.
	ENUM2STRING(BS_REMOVE),//# Waits for player to leave PVS then removes itself
	ENUM2STRING(BS_CINEMATIC),//# Does nothing but face it's angles and move to a goal if it has one
	//the rest are internal only
	{ "",				-1 }
};

/*
==============
ICARUS_PrecacheEnt

Precache all scripts being used by the entity
==============
*/

void ICARUS_PrecacheEnt( sharedEntity_t *ent )
{
	char	newname[MAX_FILENAME_LENGTH];
	int		i;

	for ( i = 0; i < NUM_BSETS; i++ )
	{
		if ( ent->behaviorSet[i] == NULL )
			continue;

		if ( GetIDForString( BSTable, ent->behaviorSet[i] ) == -1 )
		{//not a behavior set
			Com_sprintf( newname, sizeof(newname), "%s/%s", Q3_SCRIPT_DIR, ent->behaviorSet[i] );

			//Precache this, and all internally referenced scripts
			ICARUS_InterrogateScript( newname );
		}
	}
}

/*
==============
ICARUS_InitEnt

Allocates a sequencer and task manager only if an entity is a potential script user
==============
*/

void Q3_TaskIDClear( int *taskID );
void ICARUS_InitEnt( sharedEntity_t *ent )
{
	//Make sure this is a fresh ent
	assert( iICARUS );
	assert( gTaskManagers[ent->s.number] == NULL );
	assert( gSequencers[ent->s.number] == NULL );

	if ( gSequencers[ent->s.number] != NULL )
		return;

	if ( gTaskManagers[ent->s.number] != NULL )
		return;

	//Create the sequencer and setup the task manager
	gSequencers[ent->s.number]		= iICARUS->GetSequencer( ent->s.number );
	gTaskManagers[ent->s.number]	= gSequencers[ent->s.number]->GetTaskManager();

	//Initialize all taskIDs to -1
	memset( &ent->taskID, -1, sizeof( ent->taskID ) );

	//Add this entity to a map of valid associated ents for quick retrieval later
	ICARUS_AssociateEnt( ent );

	//Precache all the entity's scripts
	ICARUS_PrecacheEnt( ent );
}

/*
-------------------------
ICARUS_LinkEntity
-------------------------
*/

int ICARUS_LinkEntity( int entID, CSequencer *sequencer, CTaskManager *taskManager )
{
	sharedEntity_t	*ent = SV_GentityNum(entID);

	if ( ent == NULL )
		return false;

	gSequencers[ent->s.number] = sequencer;
	gTaskManagers[ent->s.number] = taskManager;

	ICARUS_AssociateEnt( ent );

	return true;
}

/*
-------------------------
Svcmd_ICARUS_f
-------------------------
*/

void Svcmd_ICARUS_f( void )
{
	//rwwFIXMEFIXME: Do something with this for debugging purposes at some point.
	/*
	char	*cmd = Cmd_Argv( 1 );

	if ( Q_stricmp( cmd, "log" ) == 0 )
	{
		//g_ICARUSDebug->integer = WL_DEBUG;
		if ( VALIDSTRING( Cmd_Argv( 2 ) ) )
		{
			sharedEntity_t	*ent = G_Find( NULL, FOFS( script_targetname ), gi.argv(2) );

			if ( ent == NULL )
			{
				Com_Printf( "Entity \"%s\" not found!\n", gi.argv(2) );
				return;
			}

			//Start logging
			Com_Printf("Logging ICARUS info for entity %s\n", gi.argv(2) );

			ICARUS_entFilter		= ( ent->s.number == ICARUS_entFilter ) ? -1 : ent->s.number;

			return;
		}

		Com_Printf("Logging ICARUS info for all entities\n");

		return;
	}
	*/
	return;
}
