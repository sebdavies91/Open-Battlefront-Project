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

#include "client.h"
#include "FxScheduler.h"

vec3_t	WHITE = {1.0f, 1.0f, 1.0f};
int fxPriorityFloor = 0;

struct SEffectList
{
	CEffect *mEffect;
	int		mKillTime;
	bool	mPortal;
	int older, newer;
	int priorityOlder, priorityNewer;
	unsigned char priority;
	unsigned char semanticPriority;
	unsigned int generation;
};

#define PI		3.14159f

SEffectList		effectList[MAX_EFFECTS];
// O(1) allocation/retirement at pool saturation. Class 0 is expendable
// muzzle/particle decoration; class 1 is ordinary authored effects; class 2
// protects electricity/lines, Force beams and first-person flashes.
enum { OBP_FX_DECORATION = 0, OBP_FX_AUTHORED = 1, OBP_FX_IMPORTANT = 2, OBP_FX_PRIORITY_CLASSES = 3 };
static int priorityOldest[OBP_FX_PRIORITY_CLASSES] = {-1, -1, -1};
static int priorityNewest[OBP_FX_PRIORITY_CLASSES] = {-1, -1, -1};
static int highWater, freeHead = -1, oldest = -1, newest = -1;
static int updating = -1;
static bool evicting;
static const int groupSize = 32;
static unsigned char liveInGroup[(MAX_EFFECTS + groupSize - 1) / groupSize];
SFxHelper		theFxHelper;

int				activeFx = 0;
int				drawnFx;
qboolean		fxInitialized = qfalse;


// A missing optional asset is data, not a fatal engine invariant. Keep the
// existing color/alpha/geometry and use neutral materials for important FX.
// Cache both success and failure: a busy room must not retry registration for
// every missing particle. The cache belongs to one renderer/FX lifetime.
enum EFxShaderFallback { FX_SHADER_GLOW, FX_SHADER_BEAM, FX_SHADER_FLASH, FX_SHADER_FALLBACK_COUNT };
static qhandle_t fxFallbackShaders[FX_SHADER_FALLBACK_COUNT];
static bool fxFallbackTried[FX_SHADER_FALLBACK_COUNT];

static void FX_ResetFallbackShaders()
{
	memset(fxFallbackShaders, 0, sizeof(fxFallbackShaders));
	memset(fxFallbackTried, 0, sizeof(fxFallbackTried));
}

static bool FX_EnsureShader(qhandle_t &shader, int priority, EFxShaderFallback fallback)
{
	if (!fxInitialized || !cls.rendererStarted || !re)
		return false;
	if (shader > 0)
		return true;
	// Some authored non-visual particles only carry physics/death effects.
	// Preserve those; this fallback is for visible, important primitives.
	if (Q_max(priority, fxPriorityFloor) < OBP_FX_IMPORTANT)
		return true;
	if (!re->RegisterShader)
		return false;

	if (!fxFallbackTried[fallback]) {
		static const char *names[FX_SHADER_FALLBACK_COUNT] = {
			"gfx/effects/sabers/rgb_glow", "gfx/misc/whiteline2", "gfx/effects/whiteFrontFlash"
		};
		fxFallbackTried[fallback] = true;
		qhandle_t replacement = re->RegisterShader(names[fallback]);
		// The built-in neutral radial material needs no PK3 assets. Unlike
		// a UI white shader, it preserves depth testing and alpha fades.
		if (replacement <= 0)
			replacement = re->RegisterShader("*obp_fx_fallback");
		fxFallbackShaders[fallback] = replacement > 0 ? replacement : 0;
		theFxHelper.Print("FX: missing important-effect shader; %s fallback %s.\n",
			names[fallback], fxFallbackShaders[fallback] ? "available" : "unavailable");
	}
	shader = fxFallbackShaders[fallback];
	return shader > 0;
}

//-------------------------
// FX_Free
//
// Frees all FX
//-------------------------
static void FX_ClearPrimitives()
{
	for (int i = 0; i < highWater; ++i) {
		delete effectList[i].mEffect;
		effectList[i].mEffect = NULL;
	}
	memset(liveInGroup, 0, sizeof(liveInGroup));
	highWater = activeFx = 0;
	oldest = newest = freeHead = updating = -1;
	for (int p = 0; p < OBP_FX_PRIORITY_CLASSES; ++p)
		priorityOldest[p] = priorityNewest[p] = -1;
	evicting = false;
}

bool FX_Free(bool templates)
{
	FX_ClearPrimitives();
	theFxScheduler.Clean(templates);
	if (templates) {
		fxInitialized = qfalse;
		FX_ResetFallbackShaders();
	}
	return true;
}

void FX_Stop()
{
	FX_ClearPrimitives();
	theFxScheduler.Clean(false);
}

//-------------------------
// FX_Init
//
// Preps system for use
//-------------------------
int	FX_Init( refdef_t* refdef )
{
//	FX_Free( true );
	FX_ResetFallbackShaders();
	fxInitialized = qtrue;

#ifdef _DEBUG
	fx_freeze = Cvar_Get("fx_freeze", "0", CVAR_CHEAT);
#endif
	fx_debug = Cvar_Get("fx_debug", "0", CVAR_TEMP);
	fx_countScale = Cvar_Get("fx_countScale", "1", CVAR_ARCHIVE_ND);
	fx_nearCull = Cvar_Get("fx_nearCull", "16", CVAR_ARCHIVE_ND);

	theFxHelper.ReInit(refdef);

	return true;
}

void FX_SetRefDef(refdef_t *refdef)
{
	theFxHelper.refdef = refdef;
}

//-------------------------
// FX_Retire
//-------------------------
static void FX_Retire(int slot, bool reserve)
{
	SEffectList &item = effectList[slot];
	if (item.older >= 0) effectList[item.older].newer = item.newer;
	else oldest = item.newer;
	if (item.newer >= 0) effectList[item.newer].older = item.older;
	else newest = item.older;
	// Remove from its priority FIFO before running Die(): death callbacks can
	// schedule more primitives and reuse this very slot.
	const int priority = item.priority;
	if (item.priorityOlder >= 0) effectList[item.priorityOlder].priorityNewer = item.priorityNewer;
	else priorityOldest[priority] = item.priorityNewer;
	if (item.priorityNewer >= 0) effectList[item.priorityNewer].priorityOlder = item.priorityOlder;
	else priorityNewest[priority] = item.priorityOlder;

	// A death effect can immediately create more primitives. Detach first.
	CEffect *dead = item.mEffect;
	item.mEffect = NULL;
	--liveInGroup[slot / groupSize];
	--activeFx;
	{
		FX_PriorityScope priorityScope(item.semanticPriority, false);
		dead->Die();
	}
	delete dead;
	if (!reserve) {
		item.newer = freeHead;
		freeHead = slot;
	}
}

static int FX_AllocateSlot(int incomingPriority)
{
	if (freeHead >= 0) {
		const int slot = freeHead;
		freeHead = effectList[slot].newer;
		return slot;
	}
	if (highWater < MAX_EFFECTS) return highWater++;
	if (evicting) return -1;

	// Never evict a protected lightning/beam for an expendable particle.
	// Both queues are maintained in constant time; no 32768-entry scan on a
	// frame that is already overloaded. Skip the slot currently in Update().
	int victim = -1;
	for (int p = OBP_FX_DECORATION; p <= incomingPriority; ++p) {
		victim = priorityOldest[p];
		if (victim == updating && victim >= 0)
			victim = effectList[victim].priorityNewer;
		if (victim >= 0) break;
	}
	if (victim < 0) return -1;
	evicting = true;
	FX_Retire(victim, true);
	evicting = false;
	return victim;
}

//-------------------------
// FX_Add
//
// Adds all fx to the view
//-------------------------
#define OBP_FX_FRESH_PRIORITY_MSEC 150

void FX_Add( bool portal )
{
	struct obpFxWorkItem_t
	{
		int slot;
		unsigned int generation;
	};
	/* Preserve fresh-first rendering and each class's insertion order without
	 * re-reading the entire 32K-item snapshot in a second pass. Delayed or
	 * recycled primitives still cannot run during this update. */
	static obpFxWorkItem_t freshWork[MAX_EFFECTS];
	static obpFxWorkItem_t olderWork[MAX_EFFECTS];
	int freshCount=0, olderCount=0;

	drawnFx = 0;

	/*
	 * OBP R144: R73 preserved fresh weapon FX by scanning every slot up to
	 * highWater twice.  In long, high-churn firefights highWater stays large even
	 * when many slots are free, so that becomes avoidable CPU work.  Snapshot the
	 * live intrusive list once, then process the captured live set fresh-first.
	 *
	 * Update()/Die() may free or recycle another FX slot.  Capture the slot's
	 * generation and age while its object is alive, then validate the generation
	 * BEFORE dereferencing it.  A pointer comparison alone is insufficient: the
	 * allocator can reuse the same address for a new effect in the same slot.
	 * Effects spawned during this call are deferred to the next pass.
	 */
	for (int slot = oldest; slot >= 0; slot = effectList[slot].newer)
	{
		if (effectList[slot].mEffect && portal == effectList[slot].mPortal)
		{
			const bool fresh =
				(theFxHelper.mTime - effectList[slot].mEffect->GetTimeStart()) <= OBP_FX_FRESH_PRIORITY_MSEC;
			obpFxWorkItem_t *work = fresh ? freshWork : olderWork;
			int *count = fresh ? &freshCount : &olderCount;
			if (*count >= MAX_EFFECTS) break;
			work[*count].slot = slot;
			work[(*count)++].generation = effectList[slot].generation;
		}
	}

	for (int pass = 0; pass < 2; ++pass)
	{
		const obpFxWorkItem_t *work = pass == 0 ? freshWork : olderWork;
		const int workCount = pass == 0 ? freshCount : olderCount;
		for (int i = 0; i < workCount; ++i)
		{
			const int slot = work[i].slot;
			SEffectList *ef = &effectList[slot];
			// Update()/Die() can recycle the object, but that is a NEW generation.
			if (!ef->mEffect || ef->generation != work[i].generation || portal != ef->mPortal)
				continue;
			if (theFxHelper.mTime > ef->mKillTime)
			{
				ef->mEffect->ClearFlags(FX_KILL_ON_IMPACT);
				FX_Retire(slot, false);
			}
			else
			{
				updating = slot;
				const FX_PriorityScope priorityScope(ef->semanticPriority, false);
				const bool alive = ef->mEffect->Update();
				updating = -1;
				if (!alive && ef->mEffect && ef->generation == work[i].generation)
					FX_Retire(slot, false);
			}
		}
	}

	if (fx_debug->integer && !portal)
	{
		theFxHelper.Print("Active    FX: %i / %i\n", activeFx, MAX_EFFECTS);
		theFxHelper.Print("Drawn     FX: %i\n", drawnFx);
		theFxHelper.Print("Scheduled FX: %i High: %i\n", theFxScheduler.NumScheduledFx(), theFxScheduler.GetHighWatermark());
	}
}


//-------------------------
// FX_AddPrimitive
//
// Note - in the editor, this function may change *pEffect to NULL, indicating that
// all effects are being stopped.
//-------------------------
extern bool gEffectsInPortal;	//from FXScheduler.cpp so i don't have to pass it in on EVERY FX_ADD*
bool FX_AddPrimitiveWithPriority(CEffect *pEffect, int killTime, int priority)
{
	if (priority < OBP_FX_DECORATION || priority >= OBP_FX_PRIORITY_CLASSES)
		priority = OBP_FX_AUTHORED;
	priority = Q_max(priority, fxPriorityFloor);
	int slot = FX_AllocateSlot(priority);
	if (slot < 0) {
		delete pEffect;
		return false;
	}
	SEffectList *item = &effectList[slot];
	item->older = newest;
	item->newer = -1;
	if (newest >= 0) effectList[newest].newer = slot;
	else oldest = slot;
	newest = slot;
	item->priority = (unsigned char)priority;
	item->semanticPriority = (unsigned char)fxPriorityFloor;
	// Direct lines, tails, electricity and view flashes bypass template
	// semantics but already have important shape priority. Protect them in
	// the renderer as well as in this active pool.
	if (priority >= OBP_FX_IMPORTANT)
		pEffect->GetRefEnt().renderfx |= RF_OBP_IMPORTANT_FX;
	item->priorityOlder = priorityNewest[priority];
	item->priorityNewer = -1;
	if (priorityNewest[priority] >= 0)
		effectList[priorityNewest[priority]].priorityNewer = slot;
	else priorityOldest[priority] = slot;
	priorityNewest[priority] = slot;
	++liveInGroup[slot / groupSize];

	item->mEffect = pEffect;
	++item->generation;
	item->mKillTime = theFxHelper.mTime + killTime;
	item->mPortal = gEffectsInPortal;	//global set in AddScheduledEffects

	activeFx++;

	// Stash these in the primitive so it has easy access to the vals
	pEffect->SetTimeStart( theFxHelper.mTime );
	pEffect->SetTimeEnd( theFxHelper.mTime + killTime );
	return true;
}

// Legacy callers (including external saber trails) keep authored priority.
bool FX_AddPrimitive(CEffect *pEffect, int killTime)
{
	return FX_AddPrimitiveWithPriority(pEffect, killTime, OBP_FX_AUTHORED);
}

//-------------------------
//  FX_AddParticle
//-------------------------
CParticle *FX_AddParticle( vec3_t org, vec3_t vel, vec3_t accel, float size1, float size2, float sizeParm,
							float alpha1, float alpha2, float alphaParm,
							vec3_t sRGB, vec3_t eRGB, float rgbParm,
							float rotation, float rotationDelta,
							vec3_t min, vec3_t max, float elasticity,
							int deathID, int impactID,
							int killTime, qhandle_t shader, int flags = 0,
							EMatImpactEffect matImpactFX /*MATIMPACTFX_NONE*/, int fxParm /*-1*/,
							CGhoul2Info_v *ghoul2/*0*/, int entNum/*-1*/, int modelNum/*-1*/, int boltNum/*-1*/ )
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding effects when the system is paused
		return 0;
	}

	if (!FX_EnsureShader(shader, ((flags & (FX_PLAYER_VIEW | FX_DEPTH_HACK)) ? OBP_FX_IMPORTANT : OBP_FX_DECORATION), FX_SHADER_GLOW))
		return NULL;

	CParticle *fx = new CParticle;

	if ( fx )
	{
		if (flags&FX_RELATIVE && ghoul2 != NULL)
		{
			fx->SetOrigin1( NULL );
			fx->SetOrgOffset( org );
			fx->SetBoltinfo( ghoul2, entNum, modelNum, boltNum );
		}
		else
		{
			fx->SetOrigin1( org );
		}
		fx->SetOrigin1( org );
		fx->SetMatImpactFX(matImpactFX);
		fx->SetMatImpactParm(fxParm);
		fx->SetVel( vel );
		fx->SetAccel( accel );

		// RGB----------------
		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size----------------
		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( sizeParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetFlags( flags );
		fx->SetShader( shader );
		fx->SetRotation( rotation );
		fx->SetRotationDelta( rotationDelta );
		fx->SetElasticity( elasticity );
		fx->SetMin( min );
		fx->SetMax( max );
		fx->SetDeathFxID( deathID );
		fx->SetImpactFxID( impactID );

		fx->Init();

		if (!FX_AddPrimitiveWithPriority(fx, killTime, ((flags & (FX_PLAYER_VIEW | FX_DEPTH_HACK)) ? OBP_FX_IMPORTANT : OBP_FX_DECORATION))) return NULL;
	}

	return fx;
}



//-------------------------
//  FX_AddLine
//-------------------------
CLine *FX_AddLine( vec3_t start, vec3_t end, float size1, float size2, float sizeParm,
									float alpha1, float alpha2, float alphaParm,
									vec3_t sRGB, vec3_t eRGB, float rgbParm,
									int killTime, qhandle_t shader, int flags = 0,
									EMatImpactEffect matImpactFX /*MATIMPACTFX_NONE*/, int fxParm /*-1*/,
									CGhoul2Info_v *ghoul2/*0*/, int entNum/*-1*/, int modelNum/*-1*/, int boltNum/*-1*/)
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding new effects when the system is paused
		return 0;
	}

	if (!FX_EnsureShader(shader, OBP_FX_IMPORTANT, FX_SHADER_BEAM))
		return NULL;

	CLine *fx = new CLine;

	if ( fx )
	{
		if (flags&FX_RELATIVE && ghoul2 != NULL)
		{
			fx->SetOrigin1( NULL );
			fx->SetOrgOffset( start ); //offset from bolt pos
			fx->SetVel( end );	//vel is the vector offset from bolt+orgOffset
			fx->SetBoltinfo( ghoul2, entNum, modelNum, boltNum );
		}
		else
		{
			fx->SetOrigin1( start );
			fx->SetOrigin2( end );
		}
		fx->SetMatImpactFX(matImpactFX);
		fx->SetMatImpactParm(fxParm);

		// RGB----------------
		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size----------------
		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( sizeParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetShader( shader );
		fx->SetFlags( flags );

		fx->SetSTScale( 1.0f, 1.0f );

		if (!FX_AddPrimitiveWithPriority(fx, killTime, OBP_FX_IMPORTANT)) return NULL;
	}

	return fx;
}


//-------------------------
//  FX_AddElectricity
//-------------------------
CElectricity *FX_AddElectricity( vec3_t start, vec3_t end, float size1, float size2, float sizeParm,
								float alpha1, float alpha2, float alphaParm,
								vec3_t sRGB, vec3_t eRGB, float rgbParm,
								float chaos, int killTime, qhandle_t shader, int flags = 0,
								EMatImpactEffect matImpactFX /*MATIMPACTFX_NONE*/, int fxParm /*-1*/,
								CGhoul2Info_v *ghoul2/*0*/, int entNum/*-1*/, int modelNum/*-1*/, int boltNum/*-1*/ )
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding new effects when the system is paused
		return 0;
	}

	if (!FX_EnsureShader(shader, OBP_FX_IMPORTANT, FX_SHADER_BEAM))
		return NULL;

	CElectricity *fx = new CElectricity;

	if ( fx )
	{
		if (flags&FX_RELATIVE && ghoul2 != NULL)
		{
			fx->SetOrigin1( NULL );
			fx->SetOrgOffset( start );//offset
			fx->SetVel( end );	//vel is the vector offset from bolt+orgOffset
			fx->SetBoltinfo( ghoul2, entNum, modelNum, boltNum );
		}
		else
		{
			fx->SetOrigin1( start );
			fx->SetOrigin2( end );
		}
		fx->SetMatImpactFX(matImpactFX);
		fx->SetMatImpactParm(fxParm);

		// RGB----------------
		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size----------------
		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( sizeParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetShader( shader );
		fx->SetFlags( flags );
		fx->SetChaos( chaos );

		fx->SetSTScale( 1.0f, 1.0f );

		if (!FX_AddPrimitiveWithPriority(fx, killTime, OBP_FX_IMPORTANT)) return NULL;
		// in the editor, fx may now be NULL?
		if ( fx )
		{
			fx->Initialize();
		}
	}

	return fx;
}


//-------------------------
//  FX_AddTail
//-------------------------
CTail *FX_AddTail( vec3_t org, vec3_t vel, vec3_t accel,
							float size1, float size2, float sizeParm,
							float length1, float length2, float lengthParm,
							float alpha1, float alpha2, float alphaParm,
							vec3_t sRGB, vec3_t eRGB, float rgbParm,
							vec3_t min, vec3_t max, float elasticity,
							int deathID, int impactID,
							int killTime, qhandle_t shader, int flags = 0,
							EMatImpactEffect matImpactFX /*MATIMPACTFX_NONE*/, int fxParm /*-1*/,
							CGhoul2Info_v *ghoul2/*0*/, int entNum/*-1*/, int modelNum/*-1*/, int boltNum/*-1*/ )
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding effects when the system is paused
		return 0;
	}

	if (!FX_EnsureShader(shader, OBP_FX_IMPORTANT, FX_SHADER_BEAM))
		return NULL;

	CTail *fx = new CTail;

	if ( fx )
	{
		if (flags&FX_RELATIVE && ghoul2 != NULL)
		{
			fx->SetOrigin1( NULL );
			fx->SetOrgOffset( org );
			fx->SetBoltinfo( ghoul2, entNum, modelNum, boltNum );
		}
		else
		{
			fx->SetOrigin1( org );
		}
		fx->SetMatImpactFX(matImpactFX);
		fx->SetMatImpactParm(fxParm);
		fx->SetVel( vel );
		fx->SetAccel( accel );

		// RGB----------------
		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size----------------
		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( sizeParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Length----------------
		fx->SetLengthStart( length1 );
		fx->SetLengthEnd( length2 );

		if (( flags & FX_LENGTH_PARM_MASK ) == FX_LENGTH_WAVE )
		{
			fx->SetLengthParm( lengthParm * PI * 0.001f );
		}
		else if ( flags & FX_LENGTH_PARM_MASK )
		{
			fx->SetLengthParm( lengthParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetFlags( flags );
		fx->SetShader( shader );
		fx->SetElasticity( elasticity );
		fx->SetMin( min );
		fx->SetMax( max );
		fx->SetSTScale( 1.0f, 1.0f );
		fx->SetDeathFxID( deathID );
		fx->SetImpactFxID( impactID );

		if (!FX_AddPrimitiveWithPriority(fx, killTime, OBP_FX_IMPORTANT)) return NULL;
	}

	return fx;
}


//-------------------------
//  FX_AddCylinder
//-------------------------
CCylinder *FX_AddCylinder( vec3_t start, vec3_t normal,
							float size1s, float size1e, float size1Parm,
							float size2s, float size2e, float size2Parm,
							float length1, float length2, float lengthParm,
							float alpha1, float alpha2, float alphaParm,
							vec3_t rgb1, vec3_t rgb2, float rgbParm,
							int killTime, qhandle_t shader, int flags,
							EMatImpactEffect matImpactFX /*MATIMPACTFX_NONE*/, int fxParm /*-1*/,
							CGhoul2Info_v *ghoul2/*0*/, int entNum/*-1*/, int modelNum/*-1*/, int boltNum/*-1*/,
							qboolean traceEnd)
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding new effects when the system is paused
		return 0;
	}

	if (!FX_EnsureShader(shader, OBP_FX_AUTHORED, FX_SHADER_BEAM))
		return NULL;

	CCylinder *fx = new CCylinder;

	if ( fx )
	{
		if (flags&FX_RELATIVE && ghoul2 != NULL)
		{
			fx->SetOrigin1( NULL );
			fx->SetOrgOffset( start );//offset
			fx->SetBoltinfo( ghoul2, entNum, modelNum, boltNum );
		}
		else
		{
			fx->SetOrigin1( start );
		}
		fx->SetTraceEnd(traceEnd);

		fx->SetMatImpactFX(matImpactFX);
		fx->SetMatImpactParm(fxParm);
		fx->SetOrigin1( start );
		fx->SetNormal( normal );

		// RGB----------------
		fx->SetRGBStart( rgb1 );
		fx->SetRGBEnd( rgb2 );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size1----------------
		fx->SetSizeStart( size1s );
		fx->SetSizeEnd( size1e );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( size1Parm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( size1Parm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size2----------------
		fx->SetSize2Start( size2s );
		fx->SetSize2End( size2e );

		if (( flags & FX_SIZE2_PARM_MASK ) == FX_SIZE2_WAVE )
		{
			fx->SetSize2Parm( size2Parm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE2_PARM_MASK )
		{
			fx->SetSize2Parm( size2Parm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Length1---------------
		fx->SetLengthStart( length1 );
		fx->SetLengthEnd( length2 );

		if (( flags & FX_LENGTH_PARM_MASK ) == FX_LENGTH_WAVE )
		{
			fx->SetLengthParm( lengthParm * PI * 0.001f );
		}
		else if ( flags & FX_LENGTH_PARM_MASK )
		{
			fx->SetLengthParm( lengthParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetShader( shader );
		fx->SetFlags( flags );

		if (!FX_AddPrimitiveWithPriority(fx, killTime, OBP_FX_AUTHORED)) return NULL;
	}

	return fx;
}

//-------------------------
//  FX_AddEmitter
//-------------------------
CEmitter *FX_AddEmitter( vec3_t org, vec3_t vel, vec3_t accel,
								float size1, float size2, float sizeParm,
								float alpha1, float alpha2, float alphaParm,
								vec3_t rgb1, vec3_t rgb2, float rgbParm,
								vec3_t angs, vec3_t deltaAngs,
								vec3_t min, vec3_t max, float elasticity,
								int deathID, int impactID, int emitterID,
								float density, float variance,
								int killTime, qhandle_t model, int flags = 0,
								EMatImpactEffect matImpactFX /*MATIMPACTFX_NONE*/, int fxParm /*-1*/,
								CGhoul2Info_v *ghoul2/*0*/, int entNum/*-1*/, int modelNum/*-1*/, int boltNum/*-1*/ )
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding effects when the system is paused
		return 0;
	}

	CEmitter *fx = new CEmitter;

	if ( fx )
	{
		if (flags&FX_RELATIVE && ghoul2 != NULL)
		{
			assert(0);//not done
//			fx->SetBoltinfo( ghoul2, entNum, modelNum, boltNum );
		}
		fx->SetMatImpactFX(matImpactFX);
		fx->SetMatImpactParm(fxParm);
		fx->SetOrigin1( org );
		fx->SetVel( vel );
		fx->SetAccel( accel );

		// RGB----------------
		fx->SetRGBStart( rgb1 );
		fx->SetRGBEnd( rgb2 );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size----------------
		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( sizeParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetAngles( angs );
		fx->SetAngleDelta( deltaAngs );
		fx->SetFlags( flags );
		fx->SetModel( model );
		fx->SetElasticity( elasticity );
		fx->SetMin( min );
		fx->SetMax( max );
		fx->SetDeathFxID( deathID );
		fx->SetImpactFxID( impactID );
		fx->SetEmitterFxID( emitterID );
		fx->SetDensity( density );
		fx->SetVariance( variance );
		fx->SetOldTime( theFxHelper.mTime );

		fx->SetLastOrg( org );
		fx->SetLastVel( vel );

		if (!FX_AddPrimitiveWithPriority(fx, killTime, OBP_FX_DECORATION)) return NULL;
	}

	return fx;
}

//-------------------------
//  FX_AddLight
//-------------------------
CLight *FX_AddLight( vec3_t org, float size1, float size2, float sizeParm,
							vec3_t rgb1, vec3_t rgb2, float rgbParm,
							int killTime, int flags = 0,
							EMatImpactEffect matImpactFX /*MATIMPACTFX_NONE*/, int fxParm /*-1*/,
							CGhoul2Info_v *ghoul2/*0*/, int entNum/*-1*/, int modelNum/*-1*/, int boltNum/*-1*/)
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding effects when the system is paused
		return 0;
	}

	CLight *fx = new CLight;

	if ( fx )
	{
		if (flags&FX_RELATIVE && ghoul2 != NULL)
		{
			fx->SetOrigin1( NULL );
			fx->SetOrgOffset( org );//offset
			fx->SetBoltinfo( ghoul2, entNum, modelNum, boltNum );
		}
		else
		{
			fx->SetOrigin1( org );
		}
		fx->SetMatImpactFX(matImpactFX);
		fx->SetMatImpactParm(fxParm);

		// RGB----------------
		fx->SetRGBStart( rgb1 );
		fx->SetRGBEnd( rgb2 );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size----------------
		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( sizeParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetFlags( flags );

		if (!FX_AddPrimitiveWithPriority(fx, killTime, OBP_FX_AUTHORED)) return NULL;
	}

	return fx;

}


//-------------------------
//  FX_AddOrientedParticle
//-------------------------
COrientedParticle *FX_AddOrientedParticle( vec3_t org, vec3_t norm, vec3_t vel, vec3_t accel,
						float size1, float size2, float sizeParm,
						float alpha1, float alpha2, float alphaParm,
						vec3_t rgb1, vec3_t rgb2, float rgbParm,
						float rotation, float rotationDelta,
						vec3_t min, vec3_t max, float bounce,
						int deathID, int impactID,
						int killTime, qhandle_t shader, int flags = 0,
						EMatImpactEffect matImpactFX /*MATIMPACTFX_NONE*/, int fxParm /*-1*/,
						CGhoul2Info_v *ghoul2/*0*/, int entNum/*-1*/, int modelNum/*-1*/, int boltNum/*-1*/ )
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding effects when the system is paused
		return 0;
	}

	if (!FX_EnsureShader(shader, ((flags & (FX_PLAYER_VIEW | FX_DEPTH_HACK)) ? OBP_FX_IMPORTANT : OBP_FX_AUTHORED), FX_SHADER_GLOW))
		return NULL;

	COrientedParticle *fx = new COrientedParticle;

	if ( fx )
	{
		if (flags&FX_RELATIVE && ghoul2 != NULL)
		{
			fx->SetOrigin1( NULL );
			fx->SetOrgOffset( org );//offset
			fx->SetBoltinfo( ghoul2, entNum, modelNum, boltNum );
		}
		else
		{
			fx->SetOrigin1( org );
		}
		fx->SetMatImpactFX(matImpactFX);
		fx->SetMatImpactParm(fxParm);
		fx->SetOrigin1( org );
		fx->SetNormal( norm );
		fx->SetVel( vel );
		fx->SetAccel( accel );

		// RGB----------------
		fx->SetRGBStart( rgb1 );
		fx->SetRGBEnd( rgb2 );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size----------------
		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( sizeParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetFlags( flags );
		fx->SetShader( shader );
		fx->SetRotation( rotation );
		fx->SetRotationDelta( rotationDelta );
		fx->SetElasticity( bounce );
		fx->SetMin( min );
		fx->SetMax( max );
		fx->SetDeathFxID( deathID );
		fx->SetImpactFxID( impactID );

		if (!FX_AddPrimitiveWithPriority(fx, killTime, ((flags & (FX_PLAYER_VIEW | FX_DEPTH_HACK)) ? OBP_FX_IMPORTANT : OBP_FX_AUTHORED))) return NULL;
	}

	return fx;
}


//-------------------------
//  FX_AddPoly
//-------------------------
CPoly *FX_AddPoly( vec3_t *verts, vec2_t *st, int numVerts,
							vec3_t vel, vec3_t accel,
							float alpha1, float alpha2, float alphaParm,
							vec3_t rgb1, vec3_t rgb2, float rgbParm,
							vec3_t rotationDelta, float bounce, int motionDelay,
							int killTime, qhandle_t shader, int flags )
{
	if ( theFxHelper.mFrameTime < 1 || !verts )
	{ // disallow adding effects when the system is paused or the user doesn't pass in a vert array
		return 0;
	}

	if (!FX_EnsureShader(shader, OBP_FX_AUTHORED, FX_SHADER_GLOW))
		return NULL;

	CPoly *fx = new CPoly;

	if ( fx )
	{
		// Do a cheesy copy of the verts and texture coords into our own structure
		for ( int i = 0; i < numVerts; i++ )
		{
			VectorCopy( verts[i], fx->mOrg[i] );
			VectorCopy2( st[i], fx->mST[i] );
		}

		fx->SetVel( vel );
		fx->SetAccel( accel );

		// RGB----------------
		fx->SetRGBStart( rgb1 );
		fx->SetRGBEnd( rgb2 );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetFlags( flags );
		fx->SetShader( shader );
		fx->SetRot( rotationDelta );
		fx->SetElasticity( bounce );
		fx->SetMotionTimeStamp( motionDelay );
		fx->SetNumVerts( numVerts );

		// Now that we've set our data up, let's process it into a useful format
		fx->PolyInit();

		if (!FX_AddPrimitiveWithPriority(fx, killTime, OBP_FX_AUTHORED)) return NULL;
	}

	return fx;
}


//-------------------------
//  FX_AddFlash
//-------------------------
CFlash *FX_AddFlash( vec3_t origin,
					float size1, float size2, float sizeParm,
					float alpha1, float alpha2, float alphaParm,
					vec3_t sRGB, vec3_t eRGB, float rgbParm,
					int killTime, qhandle_t shader, int flags,
					EMatImpactEffect matImpactFX /*MATIMPACTFX_NONE*/, int fxParm /*-1*/ )
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding new effects when the system is paused
		return 0;
	}

	// Init projects against the current camera, which is absent before FX
	// initialization and may be cleared while a renderer is restarting.
	if (!fxInitialized || !theFxHelper.refdef ||
		!FX_EnsureShader(shader, OBP_FX_IMPORTANT, FX_SHADER_FLASH))
		return NULL;

	CFlash *fx = new CFlash;

	if ( fx )
	{
		fx->SetMatImpactFX(matImpactFX);
		fx->SetMatImpactParm(fxParm);
		fx->SetOrigin1( origin );

		// RGB----------------
		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size----------------
		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( sizeParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetShader( shader );
		fx->SetFlags( flags );

//		fx->SetSTScale( 1.0f, 1.0f );

		fx->Init();

		if (!FX_AddPrimitiveWithPriority(fx, killTime, OBP_FX_IMPORTANT)) return NULL;
	}

	return fx;
}

//-------------------------
//  FX_AddBezier
//-------------------------
CBezier *FX_AddBezier( vec3_t start, vec3_t end,
								vec3_t control1, vec3_t control1Vel,
								vec3_t control2, vec3_t control2Vel,
								float size1, float size2, float sizeParm,
								float alpha1, float alpha2, float alphaParm,
								vec3_t sRGB, vec3_t eRGB, float rgbParm,
								int killTime, qhandle_t shader, int flags )
{
	if ( theFxHelper.mFrameTime < 1 )
	{ // disallow adding new effects when the system is paused
		return 0;
	}

	if (!FX_EnsureShader(shader, OBP_FX_IMPORTANT, FX_SHADER_BEAM))
		return NULL;

	CBezier *fx = new CBezier;

	if ( fx )
	{
		fx->SetOrigin1( start );
		fx->SetOrigin2( end );

		fx->SetControlPoints( control1, control2 );
		fx->SetControlVel( control1Vel, control2Vel );

		// RGB----------------
		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if (( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
		{
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		}
		else if ( flags & FX_RGB_PARM_MASK )
		{
			// rgbParm should be a value from 0-100..
			fx->SetRGBParm( rgbParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Alpha----------------
		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );

		if (( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
		{
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		}
		else if ( flags & FX_ALPHA_PARM_MASK )
		{
			fx->SetAlphaParm( alphaParm * 0.01f * killTime + theFxHelper.mTime );
		}

		// Size----------------
		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );

		if (( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			fx->SetSizeParm( sizeParm * 0.01f * killTime + theFxHelper.mTime );
		}

		fx->SetShader( shader );
		fx->SetFlags( flags );

		fx->SetSTScale( 1.0f, 1.0f );

		if (!FX_AddPrimitiveWithPriority(fx, killTime, OBP_FX_IMPORTANT)) return NULL;
	}

	return fx;
}
