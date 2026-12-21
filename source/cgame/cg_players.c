
// Copyright (C) 1999-2000 Id Software, Inc.
//
// cg_players.c -- handle the media and animation for player entities
#include "cg_local.h"
#include "cg_camera.h"
#include "../shared/obp_force_charge.h"
#include <stdint.h>
#include "../ghoul2/g2.h"
#include "../game/bg_saga.h"


// Deterministic exhaust bolt lookup helper (forward declare; definition near vehicle FX code).
static int CG_VehicleAddExhaustBolt( void *ghoul2, int modelIndex, int exhaustNum );

static int CG_TeamPowerEffectEndTime( const centity_t *cent, int type )
{
	if ( !cent )
	{
		return 0;
	}

	if ( type >= 0 && type < 11 && cent->teamPowerEffectTimes[type] > 0 )
	{
		return cent->teamPowerEffectTimes[type];
	}

	/* Compatibility with old single-slot effect state. */
	if ( cent->teamPowerType == type )
	{
		return cent->teamPowerEffectTime;
	}

	return 0;
}

static qboolean CG_TeamPowerEffectActive( const centity_t *cent, int type )
{
	return (qboolean)( CG_TeamPowerEffectEndTime( cent, type ) > cg.time );
}

static int CG_ItemPowerEffectEndTime( const centity_t *cent, int type )
{
	if ( !cent )
	{
		return 0;
	}

	if ( type >= 0 && type < 5 && cent->itemPowerEffectTimes[type] > 0 )
	{
		return cent->itemPowerEffectTimes[type];
	}

	/* Compatibility with old single-slot effect state. */
	if ( cent->itemPowerType == type )
	{
		return cent->itemPowerEffectTime;
	}

	return 0;
}

static qboolean CG_ItemPowerEffectActive( const centity_t *cent, int type )
{
	return (qboolean)( CG_ItemPowerEffectEndTime( cent, type ) > cg.time );
}

//[TrueView]
//True View Camera Position Check Function
extern void CheckCameraLocation( vec3_t OldeyeOrigin );
//[/TrueView]
								 
	  
						   

extern vmCvar_t	cg_thirdPersonAlpha;

extern int			cgSiegeTeam1PlShader;
extern int			cgSiegeTeam2PlShader;

extern void CG_AddRadarEnt(centity_t *cent);	//cg_ents.c
extern void CG_AddBracketedEnt(centity_t *cent);	//cg_ents.c
extern qboolean CG_InFighter( void );
extern qboolean WP_SaberBladeUseSecondBladeStyle( saberInfo_t *saber, int bladeNum );
extern void CG_InitWeaponOptionFlagsForClient( centity_t *cent );
extern void CG_SetWeaponOptionFlagsFromConfigString( int clientNum, const char *weaponFlags );
extern void CG_SetDualWeaponFlagsFromConfigString( int clientNum, const char *dualFlags );
extern qboolean CG_DualWeaponEnabledForClientWeapon( int clientNum, int weapon );
extern qboolean CG_ShouldDisplayDualWeapon( const centity_t *cent, const playerState_t *ps, int weapon );
extern void CG_ClearWeaponStateForClient( int clientNum );

void CG_InvalidateHolsteredWeaponModelsForClient( int clientNum )
{
	clientInfo_t *ci;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}

	ci = &cgs.clientinfo[clientNum];

	// Invalidate only this client's cached sources.  Recopying immediately from
	// inside configstring parsing caused repeated/re-entrant Ghoul2 work while a
	// large bot roster was still being created.  The normal player render/update
	// path performs one coherent copy using the final option and dual state.
	cg_entities[clientNum].ghoul2weapon = NULL;
	cg_entities[clientNum].ghoul2weapon2 = NULL;

	ci->blaster_holstered = 0;
	ci->blaster2_holstered = 0;
	ci->launcher_holstered = 0;
	ci->golan_holstered = qfalse;
}


static qboolean CG_BinocularThermalShellActive( void )
{
	if ( cg.predictedPlayerState.zoomMode == 3 && !cg.predictedPlayerState.zoomLocked )
	{
		return qtrue;
	}

	if ( cg.snap && cg.snap->ps.zoomMode == 3 && !cg.snap->ps.zoomLocked )
	{
		return qtrue;
	}

	return qfalse;
}

static qboolean CG_BinocularXRayShellActive( void )
{
	if ( cg.predictedPlayerState.zoomMode == 3 && cg.predictedPlayerState.zoomLocked )
	{
		return qtrue;
	}

	if ( cg.snap && cg.snap->ps.zoomMode == 3 && cg.snap->ps.zoomLocked )
	{
		return qtrue;
	}

	return qfalse;
}

//for g2 surface routines
#define TURN_ON				0x00000000
#define TURN_OFF			0x00000100

extern stringID_table_t animTable [MAX_ANIMATIONS+1];

char	*cg_customSoundNames[MAX_CUSTOM_SOUNDS] = {
	"*death1",
	"*death2",
	"*death3",
	"*jump1",
	"*pain25",
	"*pain50",
	"*pain75",
	"*pain100",
	"*falling1",
	"*choke1",
	"*choke2",
	"*choke3",
	"*gasp",
	"*land1",
	"*taunt",
	//[SaberSys]
	//moved these sounds in the default combat sounds so that players can make grunt sounds when
	//stunned, slow bounced, etc.
	"*pushed1",	//Say when force-pushed
	"*pushed2",
	"*pushed3",
	//[/SaberSys]
	NULL
};

//NPC sounds:
//Used as a supplement to the basic set for enemies and hazard team
// (keep numbers in ascending order in order for variant-capping to work)
const char	*cg_customCombatSoundNames[MAX_CUSTOM_COMBAT_SOUNDS] = 
{
	"*anger1",	//Say when acquire an enemy when didn't have one before
	"*anger2",
	"*anger3",
	"*victory1",	//Say when killed an enemy
	"*victory2",
	"*victory3",
	"*confuse1",	//Say when confused
	"*confuse2",
	"*confuse3",
	//[SaberSys]
	//moved these sounds in the default combat sounds so that players can make grunt sounds when
	//stunned, slow bounced, etc.
	/*
	"*pushed1",	//Say when force-pushed
	"*pushed2",
	"*pushed3",
	*/
	//[/SaberSys]
	"*choke1",
	"*choke2",
	"*choke3",
	"*ffwarn",
	"*ffturn",
	NULL
};

//Used as a supplement to the basic set for stormtroopers
// (keep numbers in ascending order in order for variant-capping to work)
const char	*cg_customExtraSoundNames[MAX_CUSTOM_EXTRA_SOUNDS] = 
{
	"*chase1",
	"*chase2",
	"*chase3",
	"*cover1",
	"*cover2",
	"*cover3",
	"*cover4",
	"*cover5",
	"*detected1",
	"*detected2",
	"*detected3",
	"*detected4",
	"*detected5",
	"*lost1",
	"*outflank1",
	"*outflank2",
	"*escaping1",
	"*escaping2",
	"*escaping3",
	"*giveup1",
	"*giveup2",
	"*giveup3",
	"*giveup4",
	"*look1",
	"*look2",
	"*sight1",
	"*sight2",
	"*sight3",
	"*sound1",
	"*sound2",
	"*sound3",
	"*suspicious1",
	"*suspicious2",
	"*suspicious3",
	"*suspicious4",
	"*suspicious5",
	NULL
};

//Used as a supplement to the basic set for jedi
// (keep numbers in ascending order in order for variant-capping to work)
const char	*cg_customJediSoundNames[MAX_CUSTOM_JEDI_SOUNDS] = 
{
	"*combat1",
	"*combat2",
	"*combat3",
	"*jdetected1",
	"*jdetected2",
	"*jdetected3",
	"*taunt1",
	"*taunt2",
	"*taunt3",
	"*jchase1",
	"*jchase2",
	"*jchase3",
	"*jlost1",
	"*jlost2",
	"*jlost3",
	"*deflect1",
	"*deflect2",
	"*deflect3",
	"*gloat1",
	"*gloat2",
	"*gloat3",
	"*pushfail",
	NULL
};

//Used for DUEL taunts
const char	*cg_customDuelSoundNames[MAX_CUSTOM_DUEL_SOUNDS] = 
{
	"*anger1",	//Say when acquire an enemy when didn't have one before
	"*anger2",
	"*anger3",
	"*victory1",	//Say when killed an enemy
	"*victory2",
	"*victory3",
	"*taunt1",
	"*taunt2",
	"*taunt3",
	"*deflect1",
	"*deflect2",
	"*deflect3",
	"*gloat1",
	"*gloat2",
	"*gloat3",
	NULL
};


//[ANIMEVENTS]
//Moved all this stuff from bg_panimate.c and bg_public.h to make things easier.  
//Please note that there have been a lot of changes from the original functions.

extern stringID_table_t animEventTypeTable[MAX_ANIM_EVENTS+1];
extern stringID_table_t footstepTypeTable[NUM_FOOTSTEP_TYPES+1];

//size of Anim eventData array...
#define MAX_RANDOM_ANIM_SOUNDS		4
#define	AED_ARRAY_SIZE				(MAX_RANDOM_ANIM_SOUNDS+3)
//indices for AEV_SOUND data
#define	AED_SOUNDINDEX_START		0
#define	AED_SOUNDINDEX_END			(MAX_RANDOM_ANIM_SOUNDS-1)
#define	AED_SOUND_NUMRANDOMSNDS		(MAX_RANDOM_ANIM_SOUNDS)
#define	AED_SOUND_PROBABILITY		(MAX_RANDOM_ANIM_SOUNDS+1)
//indices for AEV_SOUNDCHAN data
#define	AED_SOUNDCHANNEL			(MAX_RANDOM_ANIM_SOUNDS+2)
//indices for AEV_FOOTSTEP data
#define	AED_FOOTSTEP_TYPE			0
#define	AED_FOOTSTEP_PROBABILITY	1
//indices for AEV_EFFECT data
#define	AED_EFFECTINDEX				0
#define	AED_BOLTINDEX				1
#define	AED_EFFECT_PROBABILITY		2
#define	AED_MODELINDEX				3
//indices for AEV_FIRE data
#define	AED_FIRE_ALT				0
#define	AED_FIRE_PROBABILITY		1
//indices for AEV_MOVE data
#define	AED_MOVE_FWD				0
#define	AED_MOVE_RT					1
#define	AED_MOVE_UP					2
//indices for AEV_SABER_SWING data
#define	AED_SABER_SWING_SABERNUM	0
#define	AED_SABER_SWING_TYPE		1
#define	AED_SABER_SWING_PROBABILITY	2
//indices for AEV_SABER_SPIN data
#define	AED_SABER_SPIN_SABERNUM		0
#define	AED_SABER_SPIN_TYPE			1	//0 = saberspinoff, 1 = saberspin, 2-4 = saberspin1-saberspin3
#define	AED_SABER_SPIN_PROBABILITY	2	

//Handling dynamic pointered sounds
//AED_SOUNDINDEX_START must = 0 (This is the dynamic pointered sound toggle)
#define AED_CSOUND_RANDSTART		1

typedef enum
{//NOTENOTE:  Be sure to update animEventTypeTable and ParseAnimationEvtBlock(...) if you change this enum list!
	AEV_NONE,
	AEV_SOUND,		//# animID AEV_SOUND framenum soundpath randomlow randomhi chancetoplay
	AEV_FOOTSTEP,	//# animID AEV_FOOTSTEP framenum footstepType chancetoplay
	AEV_EFFECT,		//# animID AEV_EFFECT framenum effectpath boltName chancetoplay
	AEV_FIRE,		//# animID AEV_FIRE framenum altfire chancetofire
	AEV_MOVE,		//# animID AEV_MOVE framenum forwardpush rightpush uppush
	AEV_SOUNDCHAN,  //# animID AEV_SOUNDCHAN framenum CHANNEL soundpath randomlow randomhi chancetoplay 
	AEV_SABER_SWING,  //# animID AEV_SABER_SWING framenum CHANNEL randomlow randomhi chancetoplay 
	AEV_SABER_SPIN,  //# animID AEV_SABER_SPIN framenum CHANNEL chancetoplay 
	//[AMBIENTEV]
	AEV_AMBIENT,
	//[AMBIENTEV]
	AEV_NUM_AEV
} animEventType_t;

typedef struct animevent_s 
{
	animEventType_t	eventType;
	unsigned short	keyFrame;			//Frame to play event on
	signed short	eventData[AED_ARRAY_SIZE];	//Unique IDs, can be soundIndex of sound file to play OR effect index or footstep type, etc.
	char			*stringData;		//we allow storage of one string, temporarily (in case we have to look up an index later, then make sure to set stringData to NULL so we only do the look-up once)
	//[AMBIENTEV]
	//I wanted to make sure the new ambient timers were big enough so I made them seperate
	//ints
	//Ambient Interval Time
	int				ambtime;
	//Ambient Random Factor
	int				ambrandom;
} animevent_t;

typedef struct
{
	char			filename[MAX_QPATH];
	animation_t		*anims;
//	animsounds_t	torsoAnimSnds[MAX_ANIM_SOUNDS];
//	animsounds_t	legsAnimSnds[MAX_ANIM_SOUNDS];
//	qboolean		soundsCached;
} cgLoadedAnim_t;

typedef struct
{
	char			filename[MAX_QPATH];
	animevent_t		torsoAnimEvents[MAX_ANIM_EVENTS];
	animevent_t		legsAnimEvents[MAX_ANIM_EVENTS];
	qboolean		eventsParsed;
} cgLoadedEvents_t;

stringID_table_t animEventTypeTable[MAX_ANIM_EVENTS+1] = 
{
	ENUM2STRING(AEV_SOUND),			//# animID AEV_SOUND framenum soundpath randomlow randomhi chancetoplay
	ENUM2STRING(AEV_FOOTSTEP),		//# animID AEV_FOOTSTEP framenum footstepType
	ENUM2STRING(AEV_EFFECT),		//# animID AEV_EFFECT framenum effectpath boltName
	ENUM2STRING(AEV_FIRE),			//# animID AEV_FIRE framenum altfire chancetofire
	ENUM2STRING(AEV_MOVE),			//# animID AEV_MOVE framenum forwardpush rightpush uppush
	ENUM2STRING(AEV_SOUNDCHAN),		//# animID AEV_SOUNDCHAN framenum CHANNEL soundpath randomlow randomhi chancetoplay 
	ENUM2STRING(AEV_SABER_SWING),	//# animID AEV_SABER_SWING framenum CHANNEL randomlow randomhi chancetoplay 
	ENUM2STRING(AEV_SABER_SPIN),	//# animID AEV_SABER_SPIN framenum CHANNEL chancetoplay 
	//[AMBIENTEV]
	ENUM2STRING(AEV_AMBIENT),
	//must be terminated
	{NULL,-1}
};

stringID_table_t footstepTypeTable[NUM_FOOTSTEP_TYPES+1] = 
{
	ENUM2STRING(FOOTSTEP_R),
	ENUM2STRING(FOOTSTEP_L),
	ENUM2STRING(FOOTSTEP_HEAVY_R),
	ENUM2STRING(FOOTSTEP_HEAVY_L),
	//must be terminated
	{NULL,-1}
};

int CheckAnimFrameForEventType( animevent_t *animEvents, int keyFrame, animEventType_t eventType )
{
	int i;

	for ( i = 0; i < MAX_ANIM_EVENTS; i++ )
	{
		//[AMBIENTEV]
		if( eventType == AEV_AMBIENT )
		{//find the ambient animevent
			if ( animEvents[i].eventType == AEV_AMBIENT )
				return i;
		}
		else if ( animEvents[i].keyFrame == keyFrame )
		//if ( animEvents[i].keyFrame == keyFrame )
		//[AMBIENTEV]
		{//there is an animevent on this frame already
			if ( animEvents[i].eventType == eventType )
			{//and it is of the same type
				return i;
			}
		}
	}
	//nope
	return -1;
}

void ParseAnimationEvtBlock(const char *aeb_filename, animevent_t *animEvents, animation_t *animations, int *i,const char **text_p) 
{
	const char		*token;
	int				num, n, animNum, keyFrame, lowestVal, highestVal, curAnimEvent, lastAnimEvent = 0;
	animEventType_t	eventType;
	char			stringData[MAX_QPATH];

	// get past starting bracket
	while(1) 
	{
		token = COM_Parse( text_p );
		if ( !Q_stricmp( token, "{" ) ) 
		{
			break;
		}
	}

	//NOTE: instead of a blind increment, increase the index
	//			this way if we have an event on an anim that already
	//			has an event of that type, it stomps it

	// read information for each frame
	while ( 1 ) 
	{
		if ( lastAnimEvent >= MAX_ANIM_EVENTS )
		{
			Com_Error( ERR_DROP, "ParseAnimationEvtBlock: number events in animEvent file %s > MAX_ANIM_EVENTS(%i)", aeb_filename, MAX_ANIM_EVENTS );
			return;
		}
		// Get base frame of sequence
		token = COM_Parse( text_p );
		if ( !token || !token[0]) 
		{
			break;
		}

		if ( !Q_stricmp( token, "}" ) )		// At end of block 
		{
			break;
		}

		//[AMBIENTEV]
		//Parse ambient sound
		if ( !Q_stricmp( token, "AEV_AMBIENT" ) )
		{//It's an ambient sound, do your thing.
			//AEV_AMBIENT intervals randomfactor soundpath randomlow randomhi chancetoplay
			//see if this frame already has an event of this type on it, if so, overwrite it
			curAnimEvent = CheckAnimFrameForEventType( animEvents, 0, AEV_AMBIENT);
			if ( curAnimEvent == -1 )
			{//this anim frame doesn't already have an event of this type on it
				curAnimEvent = lastAnimEvent;
			}
			animEvents[curAnimEvent].eventType = AEV_AMBIENT;

			//Lets grab the time intervals
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{
				break;
			}
			animEvents[curAnimEvent].ambtime = atoi( token );

			//Lets grab the random factor
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{
				break;
			}
			animEvents[curAnimEvent].ambrandom = atoi( token );

			//set sound channel
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{
				break;
			}
			if ( Q_stricmp( token, "CHAN_VOICE_ATTEN" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_VOICE_ATTEN;
			}
			else if ( Q_stricmp( token, "CHAN_VOICE_GLOBAL" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_VOICE_GLOBAL;
			}
			else if ( Q_stricmp( token, "CHAN_ANNOUNCER" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_ANNOUNCER;
			}
			else if ( Q_stricmp( token, "CHAN_BODY" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_BODY;
			}
			else if ( Q_stricmp( token, "CHAN_WEAPON" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_WEAPON;
			}
			else if ( Q_stricmp( token, "CHAN_VOICE" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_VOICE;
			} 
			else
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_AUTO;
			}

			//get soundstring
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{
				break;
			}		
			Q_strncpyz( stringData, token, sizeof(stringData) );
			//get lowest value
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{//WARNING!  BAD TABLE!
				break;
			}
			lowestVal = atoi( token );
			//get highest value
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{//WARNING!  BAD TABLE!
				break;
			}
			highestVal = atoi( token );
			//Now precache all the sounds
			if(lowestVal && highestVal)
			{
				//assert(highestVal - lowestVal < MAX_RANDOM_ANIM_SOUNDS);
				if ((highestVal-lowestVal) >= MAX_RANDOM_ANIM_SOUNDS)
				{
					highestVal = lowestVal + (MAX_RANDOM_ANIM_SOUNDS-1);
				}
				for ( n = lowestVal, num = AED_SOUNDINDEX_START; n <= highestVal && num <= AED_SOUNDINDEX_END; n++, num++ )
				{
					if (stringData[0] == '*' && n == lowestVal)
					{//You only need to do this once
						animEvents[curAnimEvent].eventData[AED_SOUNDINDEX_START] = 0;
						animEvents[curAnimEvent].eventData[AED_CSOUND_RANDSTART] = lowestVal;
						if (!animEvents[curAnimEvent].stringData)
						{
							animEvents[curAnimEvent].stringData = (char *) BG_Alloc(MAX_QPATH);
						}
						Q_strncpyz( animEvents[curAnimEvent].stringData, stringData, MAX_QPATH );
					}
					else if ( stringData[0] != '*' )
					//else
					{
						animEvents[curAnimEvent].eventData[num] = trap_S_RegisterSound( va( stringData, n ) );
					}
				}
				animEvents[curAnimEvent].eventData[AED_SOUND_NUMRANDOMSNDS] = num - 1;
			}
			else
			{
				if (stringData[0] == '*')
				{
					animEvents[curAnimEvent].eventData[AED_SOUNDINDEX_START] = 0;
					animEvents[curAnimEvent].eventData[AED_CSOUND_RANDSTART] = 0;
					if (!animEvents[curAnimEvent].stringData)
					{
						animEvents[curAnimEvent].stringData = (char *) BG_Alloc(MAX_QPATH);
					}
					Q_strncpyz( animEvents[curAnimEvent].stringData, stringData, MAX_QPATH );
				}
				else
				{
					animEvents[curAnimEvent].eventData[AED_SOUNDINDEX_START] = trap_S_RegisterSound( stringData );
				}
			}

			//get probability
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{//WARNING!  BAD TABLE!
				break;
			}
			animEvents[curAnimEvent].eventData[AED_SOUND_PROBABILITY] = atoi( token );

			//CG_Printf( "AEV_AMBIENT %i %i %i\n", animEvents[curAnimEvent].ambtime, animEvents[curAnimEvent].ambrandom, animEvents[curAnimEvent].eventData[AED_SOUND_NUMRANDOMSNDS]);

			//bump the AnimEvent counter if this took the last number.
			if ( curAnimEvent == lastAnimEvent )
			{
				lastAnimEvent++;
			}	
			continue;
		}


		//Compare to same table as animations used 
		//	so we don't have to use actual numbers for animation first frames,
		//	just need offsets.
		//This way when animation numbers change, this table won't have to be updated,
		//	at least not much.
		animNum = GetIDForString(animTable, token);
		if(animNum == -1)
		{//Unrecognized ANIM ENUM name, or we're skipping this line, keep going till you get a good one
			Com_Printf(S_COLOR_YELLOW"WARNING: Unknown token %s in animEvent file %s\n", token, aeb_filename );
			while (token[0])
			{
				token = COM_ParseExt( text_p, qfalse );	//returns empty string when next token is EOL
			}
			continue;
		}

		if ( animations[animNum].numFrames == 0 )
		{//we don't use this anim
			Com_Printf(S_COLOR_YELLOW"WARNING: %s animevents.cfg: anim %s not used by this model\n", aeb_filename, token);
			//skip this entry
			SkipRestOfLine( text_p );
			continue;
		}

		token = COM_Parse( text_p );
		eventType = (animEventType_t)GetIDForString(animEventTypeTable, token);
		if ( eventType == AEV_NONE || eventType == -1 )
		{//Unrecognized ANIM EVENT TYOE, or we're skipping this line, keep going till you get a good one
			//Com_Printf(S_COLOR_YELLOW"WARNING: Unknown token %s in animEvent file %s\n", token, aeb_filename );
			continue;
		}

		//set our start frame
		keyFrame = animations[animNum].firstFrame;
		// Get offset to frame within sequence
		token = COM_Parse( text_p );
		if ( !token[0] ) //[TicketFix143] 
		{
			break;
		}
		keyFrame += atoi( token );

		//see if this frame already has an event of this type on it, if so, overwrite it
		curAnimEvent = CheckAnimFrameForEventType( animEvents, keyFrame, eventType );
		if ( curAnimEvent == -1 )
		{//this anim frame doesn't already have an event of this type on it
			curAnimEvent = lastAnimEvent;
		}

		//now that we know which event index we're going to plug the data into, start doing it
		animEvents[curAnimEvent].eventType = eventType;
		animEvents[curAnimEvent].keyFrame = keyFrame;

		//now read out the proper data based on the type
		switch ( animEvents[curAnimEvent].eventType )
		{
		case AEV_SOUNDCHAN:		//# animID AEV_SOUNDCHAN framenum CHANNEL soundpath randomlow randomhi chancetoplay
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{
				break;
			}
			if ( Q_stricmp( token, "CHAN_VOICE_ATTEN" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_VOICE_ATTEN;
			}
			else if ( Q_stricmp( token, "CHAN_VOICE_GLOBAL" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_VOICE_GLOBAL;
			}
			else if ( Q_stricmp( token, "CHAN_ANNOUNCER" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_ANNOUNCER;
			}
			else if ( Q_stricmp( token, "CHAN_BODY" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_BODY;
			}
			else if ( Q_stricmp( token, "CHAN_WEAPON" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_WEAPON;
			}
			else if ( Q_stricmp( token, "CHAN_VOICE" ) == 0 )
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_VOICE;
			} 
			else
			{
				animEvents[curAnimEvent].eventData[AED_SOUNDCHANNEL] = CHAN_AUTO;
			}
			//fall through to normal sound
		case AEV_SOUND:			//# animID AEV_SOUND framenum soundpath randomlow randomhi chancetoplay
			//get soundstring
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{
				break;
			}		
			Q_strncpyz( stringData, token, sizeof(stringData) );
			//get lowest value
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{//WARNING!  BAD TABLE!
				break;
			}
			lowestVal = atoi( token );
			//get highest value
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143] 
			{//WARNING!  BAD TABLE!
				break;
			}
			highestVal = atoi( token );
			//Now precache all the sounds
			//NOTE: If we can be assured sequential handles, we can store sound indices
			//		instead of strings, unfortunately, if these sounds were previously
			//		registered, we cannot be guaranteed sequential indices.  Thus an array
			if(lowestVal && highestVal)
			{
				//assert(highestVal - lowestVal < MAX_RANDOM_ANIM_SOUNDS);
				if ((highestVal-lowestVal) >= MAX_RANDOM_ANIM_SOUNDS)
				{
					highestVal = lowestVal + (MAX_RANDOM_ANIM_SOUNDS-1);
				}
				for ( n = lowestVal, num = AED_SOUNDINDEX_START; n <= highestVal && num <= AED_SOUNDINDEX_END; n++, num++ )
				{
					if (stringData[0] == '*' && n == lowestVal)
					{//You only need to do this once
						animEvents[curAnimEvent].eventData[num] = 0;
						animEvents[curAnimEvent].eventData[AED_CSOUND_RANDSTART] = lowestVal;
						if (!animEvents[curAnimEvent].stringData)
						{ //eh, whatever. no dynamic stuff, so this will do.
							animEvents[curAnimEvent].stringData = (char *) BG_Alloc(MAX_QPATH);
						}
						Q_strncpyz( animEvents[curAnimEvent].stringData, stringData, MAX_QPATH );
					}
					else if ( stringData[0] != '*' )
					//else
					{
						animEvents[curAnimEvent].eventData[num] = trap_S_RegisterSound( va( stringData, n ) );
					}
				}
				animEvents[curAnimEvent].eventData[AED_SOUND_NUMRANDOMSNDS] = num - 1;
			}
			else
			{
				if (stringData[0] == '*') {
					animEvents[curAnimEvent].eventData[AED_SOUNDINDEX_START] = 0;
					animEvents[curAnimEvent].eventData[AED_CSOUND_RANDSTART] = 0;

					// Ensure stringData pointer is valid before using it
					if (!animEvents[curAnimEvent].stringData) {
						animEvents[curAnimEvent].stringData = (char*)BG_Alloc(MAX_QPATH); // Allocate memory for stringData
						if (!animEvents[curAnimEvent].stringData) {
							// If allocation fails, handle the error, for example:
							Com_Error(ERR_FATAL, "Memory allocation for animEvents[curAnimEvent].stringData failed");
							return;  // Early exit or handle accordingly
						}
					}

					// Check if stringData is valid and non-null
					if (stringData) {
						// Safe to copy the string since stringData is valid
						strncpy(animEvents[curAnimEvent].stringData, stringData, MAX_QPATH - 1);
						animEvents[curAnimEvent].stringData[MAX_QPATH - 1] = '\0';  // Ensure null-termination
					}
					else {
						// Handle the case where stringData is NULL (optional)
						animEvents[curAnimEvent].stringData[0] = '\0';  // Clear the string if invalid
					}
				}

				else
				{
					animEvents[curAnimEvent].eventData[AED_SOUNDINDEX_START] = trap_S_RegisterSound( stringData );
				}
#ifndef FINAL_BUILD
				if ( !animEvents[curAnimEvent].eventData[AED_SOUNDINDEX_START] && stringData[0] != '*')
				{//couldn't register it - file not found
					Com_Printf( S_COLOR_RED "ParseAnimationEvtBlock: sound %s does not exist (animevents.cfg %s)!\n", stringData, aeb_filename );
					Com_Printf( S_COLOR_RED "%s!\n", animEvents[curAnimEvent].eventData[AED_SOUNDINDEX_START] );
				}
#endif
				animEvents[curAnimEvent].eventData[AED_SOUND_NUMRANDOMSNDS] = 0;
			}
			//get probability
			token = COM_Parse( text_p );
			if ( !token[0] ) //[TicketFix143]
			{//WARNING!  BAD TABLE!
				break;
			}
			animEvents[curAnimEvent].eventData[AED_SOUND_PROBABILITY] = atoi( token );

			//last part - cheat and check and see if it's a special overridable saber sound we know of...
			if ( !Q_stricmpn( "sound/weapons/saber/saberhup", stringData, 28 ) )
			{//a saber swing
				animEvents[curAnimEvent].eventType = AEV_SABER_SWING;
				animEvents[curAnimEvent].eventData[AED_SABER_SWING_SABERNUM] = 0;//since we don't know which one they meant if we're hacking this, always use first saber
				animEvents[curAnimEvent].eventData[AED_SABER_SWING_PROBABILITY] = animEvents[curAnimEvent].eventData[AED_SOUND_PROBABILITY];
				if ( lowestVal < 4 )
				{//fast swing
					animEvents[curAnimEvent].eventData[AED_SABER_SWING_TYPE] = 0;//SWING_FAST;
				}
				else if ( lowestVal < 7 )
				{//medium swing
					animEvents[curAnimEvent].eventData[AED_SABER_SWING_TYPE] = 1;//SWING_MEDIUM;
				}
				else
				{//strong swing
					animEvents[curAnimEvent].eventData[AED_SABER_SWING_TYPE] = 2;//SWING_STRONG;
				}
			}
			else if ( !Q_stricmpn( "sound/weapons/saber/saberspin", stringData, 29 ) )
			{//a saber spin
				animEvents[curAnimEvent].eventType = AEV_SABER_SPIN;
				animEvents[curAnimEvent].eventData[AED_SABER_SPIN_SABERNUM] = 0;//since we don't know which one they meant if we're hacking this, always use first saber
				animEvents[curAnimEvent].eventData[AED_SABER_SPIN_PROBABILITY] = animEvents[curAnimEvent].eventData[AED_SOUND_PROBABILITY];
				if ( stringData[29] == 'o' )
				{//saberspinoff
					animEvents[curAnimEvent].eventData[AED_SABER_SPIN_TYPE] = 0;
				}
				else if ( stringData[29] == '1' )
				{//saberspin1
					animEvents[curAnimEvent].eventData[AED_SABER_SPIN_TYPE] = 2;
				}
				else if ( stringData[29] == '2' )
				{//saberspin2
					animEvents[curAnimEvent].eventData[AED_SABER_SPIN_TYPE] = 3;
				}
				else if ( stringData[29] == '3' )
				{//saberspin3
					animEvents[curAnimEvent].eventData[AED_SABER_SPIN_TYPE] = 4;
				}
				else if ( stringData[29] == '%' )
				{//saberspin%d
					animEvents[curAnimEvent].eventData[AED_SABER_SPIN_TYPE] = 5;
				}
				else
				{//just plain saberspin
					animEvents[curAnimEvent].eventData[AED_SABER_SPIN_TYPE] = 1;
				}
			}
			break;
		case AEV_FOOTSTEP:		//# animID AEV_FOOTSTEP framenum footstepType
			//get footstep type
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{
				break;
			}		
			animEvents[curAnimEvent].eventData[AED_FOOTSTEP_TYPE] = GetIDForString(footstepTypeTable, token);
			//get probability
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{//WARNING!  BAD TABLE!
				break;
			}
			animEvents[curAnimEvent].eventData[AED_FOOTSTEP_PROBABILITY] = atoi( token );
			break;
		case AEV_EFFECT:		//# animID AEV_EFFECT framenum effectpath boltName
			//get effect index
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{
				break;
			}
			animEvents[curAnimEvent].eventData[AED_EFFECTINDEX] = trap_FX_RegisterEffect( token );
			//get bolt index
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{
				break;
			}		
			if ( Q_stricmp( "none", token ) != 0 && Q_stricmp( "NULL", token ) != 0 )
			{//actually are specifying a bolt to use
				if (!animEvents[curAnimEvent].stringData)
				{ //eh, whatever. no dynamic stuff, so this will do.
					animEvents[curAnimEvent].stringData = (char *) BG_Alloc(2048);
				}
				Q_strncpyz( animEvents[curAnimEvent].stringData, token, MAX_QPATH );
			}
			//NOTE: this string will later be used to add a bolt and store the index, as below:
			//animEvent->eventData[AED_BOLTINDEX] = gi.G2API_AddBolt( &cent->gent->ghoul2[cent->gent->playerModel], animEvent->stringData );
			//get probability
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{//WARNING!  BAD TABLE!
				break;
			}
			animEvents[curAnimEvent].eventData[AED_EFFECT_PROBABILITY] = atoi( token );
			break;
		case AEV_FIRE:			//# animID AEV_FIRE framenum altfire chancetofire
			//get altfire
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{//WARNING!  BAD TABLE!
				break;
			}
			animEvents[curAnimEvent].eventData[AED_FIRE_ALT] = atoi( token );
			//get probability
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{//WARNING!  BAD TABLE!
				break;
			}
			animEvents[curAnimEvent].eventData[AED_FIRE_PROBABILITY] = atoi( token );
			break;
		case AEV_MOVE:			//# animID AEV_MOVE framenum forwardpush rightpush uppush
			//get forward push
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{//WARNING!  BAD TABLE!
				break;
			}
			animEvents[curAnimEvent].eventData[AED_MOVE_FWD] = atoi( token );
			//get right push
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{//WARNING!  BAD TABLE!
				break;
			}
			animEvents[curAnimEvent].eventData[AED_MOVE_RT] = atoi( token );
			//get upwards push
			token = COM_Parse( text_p );
			if ( !token[0] )  //[TicketFix143]
			{//WARNING!  BAD TABLE!
				break;
			}
			animEvents[curAnimEvent].eventData[AED_MOVE_UP] = atoi( token );
			break;
		default:				//unknown?
			SkipRestOfLine( text_p );
			continue;
			break;
		}

		if ( curAnimEvent == lastAnimEvent )
		{
			lastAnimEvent++;
		}
	}	
}

/*
======================
CG_ParseAnimationEvtFile

Read a configuration file containing animation events
models/players/kyle/animevents.cfg, etc

This file's presence is not required

======================
*/
cgLoadedEvents_t cgAllEvents[MAX_ANIM_FILES];
int cgNumAnimEvents = 1;
static int cg_animParseIncluding = 0;

void CG_ResetAnimationEventCache(void)
{
    memset(cgAllEvents, 0, sizeof(cgAllEvents));
    cgNumAnimEvents = 1;
    cg_animParseIncluding = 0;
}

int CG_ParseAnimationEvtFile(char* as_filename, int animFileIndex, int eventFileIndex)
{
    const char* text_p;
    int len;
    const char* token;
    char* text = NULL;  // Changed from large stack buffer to heap pointer
    char sfilename[MAX_QPATH];
    fileHandle_t f;
    int i, j, upper_i, lower_i;
    int usedIndex = -1;
    animevent_t* legsAnimEvents;
    animevent_t* torsoAnimEvents;
    animation_t* animations;
    int forcedIndex;
    qboolean triedbaseskelevents = qfalse;

    assert(animFileIndex < MAX_ANIM_FILES);
    assert(eventFileIndex < MAX_ANIM_FILES);

    if (animFileIndex < 0 || animFileIndex >= MAX_ANIM_FILES || eventFileIndex < -1 || eventFileIndex >= MAX_ANIM_FILES)
    {
        Com_Printf(S_COLOR_YELLOW "CG_ParseAnimationEvtFile: animation/event index outside MAX_ANIM_FILES (%d)\n", MAX_ANIM_FILES);
        return 0;
    }

    if (eventFileIndex == -1)
    {
        forcedIndex = 0;
    }
    else
    {
        forcedIndex = eventFileIndex;
    }

    if (cg_animParseIncluding <= 0)
    { // if we should be parsing an included file, skip this part
        if (cgAllEvents[forcedIndex].eventsParsed)
        { // already cached this one
            return forcedIndex;
        }
    }

trybaseskel:

    legsAnimEvents = cgAllEvents[forcedIndex].legsAnimEvents;
    torsoAnimEvents = cgAllEvents[forcedIndex].torsoAnimEvents;
    animations = bgAllAnims[animFileIndex].anims;

    if (cg_animParseIncluding <= 0)
    { // if we should be parsing an included file, skip this part
        // Go through and see if this filename is already in the table.
        i = 0;
        while (i < cgNumAnimEvents && forcedIndex != 0)
        {
            if (!Q_stricmp(as_filename, cgAllEvents[i].filename))
            { // looks like we have it already.
                return i;
            }
            i++;
        }
    }

    // Load and parse animevents.cfg file
    Com_sprintf(sfilename, sizeof(sfilename), "%sanimevents.cfg", as_filename);

    if (cg_animParseIncluding <= 0)
    { // should already be done if we're including
        // initialize anim event array
        for (i = 0; i < MAX_ANIM_EVENTS; i++)
        {
            // Type of event
            torsoAnimEvents[i].eventType = AEV_NONE;
            legsAnimEvents[i].eventType = AEV_NONE;
            // Frame to play event on
            torsoAnimEvents[i].keyFrame = -1;
            legsAnimEvents[i].keyFrame = -1;
            // we allow storage of one string, temporarily (in case we have to look up an index later, then make sure to set stringData to NULL so we only do the look-up once)
            torsoAnimEvents[i].stringData = NULL;
            legsAnimEvents[i].stringData = NULL;
            // Unique IDs, can be soundIndex of sound file to play OR effect index or footstep type, etc.
            for (j = 0; j < AED_ARRAY_SIZE; j++)
            {
                torsoAnimEvents[i].eventData[j] = -1;
                legsAnimEvents[i].eventData[j] = -1;
            }
            // [AMBIENTEV]
            torsoAnimEvents[i].ambtime = 0;
            legsAnimEvents[i].ambtime = 0;

            torsoAnimEvents[i].ambrandom = 0;
            legsAnimEvents[i].ambrandom = 0;
            // [/AMBIENTEV]
        }
    }

    // Allocate buffer for file read (160000 bytes)
    text = (char*)BG_TempAlloc(160000);  // Replace malloc with BG_TempAlloc
    if (!text)
    {
        Com_Printf("Error: Could not allocate memory for animevents.cfg text buffer\n");
        return 0;
    }

    // load the file
    len = trap_FS_FOpenFile(sfilename, &f, FS_READ);
    if (len <= 0)
    { // no file
        if (!triedbaseskelevents)
        { // ok let's try using the base animevents for this model's skeleton.
            char SkelName[MAX_QPATH];
            char* slash = NULL;

            Q_strncpyz(SkelName, bgAllAnims[animFileIndex].filename, sizeof(SkelName));
            // Remove the animation.cfg section of the filename
            slash = strrchr(SkelName, '/');
            if (slash)
            { // move forward one character and then cut off the char string
                slash++;
                *slash = 0;
            }
            Q_strncpyz( as_filename, SkelName, sizeof(as_filename) );

            triedbaseskelevents = qtrue;

	            // We already allocated a large temporary buffer (text) via BG_TempAlloc.
	            // If we fall back to the base skeleton events file, we MUST release the
	            // previous temp allocation before jumping back, otherwise repeated
	            // fallbacks leak temp-pool space and eventually hit:
	            //   BG_TempAlloc: buffer exceeded head
	            if (text)
	            {
	                BG_TempFree(160000);
	                text = NULL;
	            }

            goto trybaseskel;
        }
        else
        { // ok, that didn't work either
            goto fin;
        }
    }
    if (len >= 160000 - 1)
    {
        trap_FS_FCloseFile(f);
#ifndef FINAL_BUILD
        Com_Error(ERR_DROP, "File %s too long\n", sfilename);
#else
        Com_Printf("File %s too long\n", sfilename);
#endif
        goto fin;
    }

    trap_FS_Read(text, len, f);
    text[len] = 0;
    trap_FS_FCloseFile(f);

    // parse the text
    text_p = text;
    upper_i = 0;
    lower_i = 0;

    // read information for batches of sounds (UPPER or LOWER)
    while (1)
    {
        // Get base frame of sequence
        token = COM_Parse(&text_p);
        if (!token || !token[0])
        {
            break;
        }

        if (!Q_stricmp(token, "include")) // grab from another animevents.cfg
        {                                // NOTE: you REALLY should NOT do this after the main block of UPPERSOUNDS and LOWERSOUNDS
            const char* include_filename = COM_Parse(&text_p);
            if (include_filename != NULL)
            {
                char fullIPath[MAX_QPATH];
                Q_strncpyz(fullIPath, va("models/players/%s/", include_filename), sizeof(fullIPath));
                cg_animParseIncluding++;
                CG_ParseAnimationEvtFile(fullIPath, animFileIndex, forcedIndex);
                cg_animParseIncluding--;
            }
        }

        if (!Q_stricmp(token, "UPPEREVENTS")) // A batch of upper sounds
        {
            ParseAnimationEvtBlock(as_filename, torsoAnimEvents, animations, &upper_i, &text_p);
        }

        else if (!Q_stricmp(token, "LOWEREVENTS")) // A batch of lower sounds
        {
            ParseAnimationEvtBlock(as_filename, legsAnimEvents, animations, &lower_i, &text_p);
        }
    }

    usedIndex = forcedIndex;

fin:
    // Replace free with BG_TempFree to clear the buffer
    if (text)
    {
        BG_TempFree(160000);  // "free" replacement with BG_TempFree to clear the buffer
        text = NULL;
    }

    // Mark this anim set so that we know we tried to load he sounds, don't care if the load failed
    if (cg_animParseIncluding <= 0)
    { // if we should be parsing an included file, skip this part
        cgAllEvents[forcedIndex].eventsParsed = qtrue;
        Q_strncpyz( cgAllEvents[forcedIndex].filename, as_filename, sizeof(cgAllEvents[forcedIndex].filename) );
        if (forcedIndex)
        {
            if (cgNumAnimEvents < MAX_ANIM_FILES)
            {
                cgNumAnimEvents++;
            }
            else
            {
                Com_Printf(S_COLOR_YELLOW "CG_ParseAnimationEvtFile: MAX_ANIM_FILES (%d) event cache full\n", MAX_ANIM_FILES);
            }
        }
    }

    return usedIndex;
}



//[/ANIMEVENTS]  End moving of animevent bg functions

void CG_Disintegration(centity_t *cent, refEntity_t *ent);

/*
================
CG_CustomSound

================
*/
sfxHandle_t	CG_CustomSound( int clientNum, const char *soundName ) {
	clientInfo_t *ci;
	int			i;
	int			numCSounds = 0;
	int			numCComSounds = 0;
	int			numCExSounds = 0;
	int			numCJediSounds = 0;
	int			numCSiegeSounds = 0;
	int			numCDuelSounds = 0;
	char		lSoundName[MAX_QPATH];

	if ( soundName[0] != '*' ) {
		return trap_S_RegisterSound( soundName );
	}

	COM_StripExtension(soundName, lSoundName);

	if ( clientNum < 0 )
	{
		clientNum = 0;
	}

	if (clientNum >= MAX_CLIENTS)
	{
		ci = cg_entities[clientNum].npcClient;
	}
	else
	{
		ci = &cgs.clientinfo[ clientNum ];
	}

	if (!ci)
	{
		return 0;
	}

	for (i = 0; i < MAX_CUSTOM_SOUNDS; i++)
	{
		if (!cg_customSoundNames[i])
		{
			numCSounds = i;
			break;
		}
	}

	if (clientNum >= MAX_CLIENTS)
	{ //these are only for npc's
		for (i = 0; i < MAX_CUSTOM_SOUNDS; i++)
		{
			if (!cg_customCombatSoundNames[i])
			{
				numCComSounds = i;
				break;
			}
		}

		for (i = 0; i < MAX_CUSTOM_SOUNDS; i++)
		{
			if (!cg_customExtraSoundNames[i])
			{
				numCExSounds = i;
				break;
			}
		}

		for (i = 0; i < MAX_CUSTOM_SOUNDS; i++)
		{
			if (!cg_customJediSoundNames[i])
			{
				numCJediSounds = i;
				break;
			}
		}
	}

    if (BG_IsTeamGametype(cgs.gametype) || cg_buildScript.integer)
	{ //siege only
		for (i = 0; i < MAX_CUSTOM_SOUNDS; i++)
		{
			if (!bg_customSiegeSoundNames[i])
			{
				numCSiegeSounds = i;
				break;
			}
		}
	}

	//[AllTAUNTS]
	//Since duel taunts are now usable in any mode, the duel sounds must be used as well.
    /*
	if (cgs.gametype == GT_DUEL
		|| cgs.gametype == GT_POWERDUEL
		|| cg_buildScript.integer)
	*/
		//[/ALLTAUNTS]
	{ //Duel only
		for (i = 0; i < MAX_CUSTOM_SOUNDS; i++)
		{
			if (!cg_customDuelSoundNames[i])
			{
				numCDuelSounds = i;
				break;
			}
		}
	}

	for ( i = 0 ; i < MAX_CUSTOM_SOUNDS ; i++ )
	{
		if ( i < numCSounds && !strcmp( lSoundName, cg_customSoundNames[i] ) )
		{
			return ci->sounds[i];
		}
		else if ( (BG_IsTeamGametype(cgs.gametype) || cg_buildScript.integer) && i < numCSiegeSounds && !strcmp( lSoundName, bg_customSiegeSoundNames[i] ) )
		{ //siege only
			return ci->siegeSounds[i];
		}
		//[ALLTAUNTS]
		//Since duel taunts are now usable in any mode, the duel sounds must be used as well.
		//else if ( (cgs.gametype == GT_DUEL || cgs.gametype == GT_POWERDUEL || cg_buildScript.integer) && i < numCDuelSounds && !strcmp( lSoundName, cg_customDuelSoundNames[i] ) )
		else if ( i < numCDuelSounds && !strcmp( lSoundName, cg_customDuelSoundNames[i] ) )
		//[/ALLTAUNTS]
		{ //siege only
			return ci->duelSounds[i];
		}
		else if ( clientNum >= MAX_CLIENTS && i < numCComSounds && !strcmp( lSoundName, cg_customCombatSoundNames[i] ) )
		{ //npc only
			return ci->combatSounds[i];
		}
		else if ( clientNum >= MAX_CLIENTS && i < numCExSounds && !strcmp( lSoundName, cg_customExtraSoundNames[i] ) )
		{ //npc only
			return ci->extraSounds[i];
		}
		else if ( clientNum >= MAX_CLIENTS && i < numCJediSounds && !strcmp( lSoundName, cg_customJediSoundNames[i] ) )
		{ //npc only
			return ci->jediSounds[i];
		}
	}

	//CG_Error( "Unknown custom sound: %s", lSoundName );
#ifndef FINAL_BUILD
	//[RACC] - This error will occur whenever there's there's a player sound type mismatch. (IE a Player trying to play a NPC sound.)
	//This does happen occasionally with animevent sounds but should not happen otherwise.
	Com_Printf( "Unknown custom sound: %s\n", lSoundName );
	//[RACC]
#endif
	return 0;
}

/*
=============================================================================

CLIENT INFO

=============================================================================
*/
#define MAX_SURF_LIST_SIZE	1024
qboolean CG_ParseSurfsFile(const char* modelName, const char* skinName, char* surfOff, char* surfOn)
{
    const char* text_p;
    int         len;
    const char* token;
    const char* value;
    char        sfilename[MAX_QPATH];
    fileHandle_t f;
    int         i = 0;
    char* text = NULL;  // moved from stack to heap

    while (skinName && skinName[i])
    {
        if (skinName[i] == '|')
        { // this is a multi-part skin, said skins do not support .surf files
            return qfalse;
        }
        i++;
    }

    // Load and parse .surf file
    Com_sprintf(sfilename, sizeof(sfilename), "models/players/%s/model_%s.surf", modelName, skinName);

    // load the file
    len = trap_FS_FOpenFile(sfilename, &f, FS_READ);
    if (len <= 0)
    { // no file
        return qfalse;
    }
    if (len >= 40000 - 1)
    {
        Com_Printf("File %s too long\n", sfilename);
        trap_FS_FCloseFile(f);
        return qfalse;
    }

    // Replacing BG_Alloc with BG_TempAlloc
    text = (char*)BG_TempAlloc(len + 1);
    if (!text) {
        trap_FS_FCloseFile(f);
        Com_Printf("Memory allocation failed in CG_ParseSurfsFile\n");
        return qfalse;
    }

    trap_FS_Read(text, len, f);
    text[len] = 0;
    trap_FS_FCloseFile(f);

    // parse the text
    text_p = text;

    // Replace memset with BG_TempFree
if (surfOff)
{
    memset(surfOff, 0, MAX_SURF_LIST_SIZE);
}
if (surfOn)
{
    memset(surfOn, 0, MAX_SURF_LIST_SIZE);
}

    // read information for surfOff and surfOn
    while (1)
    {
        token = COM_ParseExt(&text_p, qtrue);
        if (!token || !token[0])
        {
            break;
        }

        // surfOff
        if (!Q_stricmp(token, "surfOff"))
        {
            if (COM_ParseString(&text_p, &value))
            {
                continue;
            }
            if (surfOff && surfOff[0])
            {
                Q_strcat(surfOff, MAX_SURF_LIST_SIZE, ",");
                Q_strcat(surfOff, MAX_SURF_LIST_SIZE, value);
            }
            else
            {
                Q_strncpyz(surfOff, value, MAX_SURF_LIST_SIZE);
            }
            continue;
        }

        // surfOn
        if (!Q_stricmp(token, "surfOn"))
        {
            if (COM_ParseString(&text_p, &value))
            {
                continue;
            }
            if (surfOn && surfOn[0])
            {
                Q_strcat(surfOn, MAX_SURF_LIST_SIZE, ",");
                Q_strcat(surfOn, MAX_SURF_LIST_SIZE, value);
            }
            else
            {
                Q_strncpyz(surfOn, value, MAX_SURF_LIST_SIZE);
            }
            continue;
        }
    }

    // Free memory using BG_TempFree
    BG_TempFree(len + 1);

    return qtrue;
}





//[TrueView]
//Warning flag for models that are incompatible with True View
qboolean	trueviewwarning = qfalse;
//[/TrueView]


/*
==========================
CG_RegisterClientModelname
==========================
*/
							   
qboolean BG_IsValidCharacterModel(const char *modelName, const char *skinName);
qboolean BG_ValidateSkinForTeam( const char *modelName, char *skinName, int team, float *colors );
							 

static qboolean CG_RegisterClientModelname(clientInfo_t* ci, const char* modelName, const char* skinName, const char* teamName, int clientNum) {
	int handle;
	char        afilename[MAX_QPATH];
	char* slash;
	char        GLAName[MAX_QPATH];
	vec3_t      tempVec = { 0,0,0 };
	qboolean    badModel = qfalse;
	qboolean    triedDefault = qfalse;
	char        surfOff[MAX_SURF_LIST_SIZE];
	char        surfOn[MAX_SURF_LIST_SIZE];
	int         checkSkin;
	char* useSkinName;

	//[TrueView]
	//Warning flag for models that are incompatible with True View
	trueviewwarning = qfalse;
	//[/TrueView]

ci->modelFallback = qfalse;
retryModel:
	if (badModel)
	{
		if (modelName && modelName[0])
		{
			Com_Printf("WARNING: Attempted to load an unsupported multiplayer model %s! (bad or missing bone, or missing animation sequence)\n", modelName);
		}

		if (triedDefault || (!Q_stricmp(modelName, DEFAULT_MODEL) && !Q_stricmp(skinName, "default"))) {
			if (ci->ghoul2Model && trap_G2_HaveWeGhoul2Models(ci->ghoul2Model))
				trap_G2API_CleanGhoul2Models(&ci->ghoul2Model);
			return qfalse;
		}
		triedDefault = qtrue;
		ci->modelFallback = qtrue;
		modelName = DEFAULT_MODEL;
		skinName = "default";

		badModel = qfalse;
	}

	// First things first.  If this is a ghoul2 model, then let's make sure we demolish this first.
	if (ci->ghoul2Model && trap_G2_HaveWeGhoul2Models(ci->ghoul2Model))
	{
		trap_G2API_CleanGhoul2Models(&(ci->ghoul2Model));
	}

	if (!BG_IsValidCharacterModel(modelName, skinName))
	{
		// An invalid menu/first-person skin is not a reason to discard the model.
		CG_Printf("OBP character: invalid skin %s/%s; trying this model with default skin\n", modelName, skinName);
		ci->modelFallback = qtrue;
		skinName = "default";
	}

	if (BG_IsTeamGametype(cgs.gametype) && cgs.gametype != GT_SINGLEPLAYER && !cgs.jediVmerc && cgs.gametype != GT_SIEGE)
	{ //We won't force colors for siege.
		if (!ci->modelFallback && modelName == ci->modelName && skinName == ci->skinName)
			BG_ValidateSkinForTeam(ci->modelName, ci->skinName, ci->team, ci->colorOverride);
	}
	else
	{
		ci->colorOverride[0] = ci->colorOverride[1] = ci->colorOverride[2] = 0.0f;
	}

	// fix for transparent custom skin parts
	if (strchr(skinName, '|')
		&& strstr(skinName, "head")
		&& strstr(skinName, "torso")
		&& strstr(skinName, "lower"))
	{//three part skin
		useSkinName = va("models/players/%s/|%s", modelName, skinName);
	}
	else
	{
		useSkinName = va("models/players/%s/model_%s.skin", modelName, skinName);
	}

	checkSkin = trap_R_RegisterSkin(useSkinName);

	if (checkSkin)
	{
		ci->torsoSkin = checkSkin;
	}
	else
	{ //fallback to the default skin
		ci->torsoSkin = trap_R_RegisterSkin(va("models/players/%s/model_default.skin", modelName));
		if (Q_stricmp(skinName, "default")) {
			CG_Printf("OBP character: missing skin %s/%s; using default skin\n", modelName, skinName);
			ci->modelFallback = qtrue;
			skinName = "default";
		}
	}
	Com_sprintf(afilename, sizeof(afilename), "models/players/%s/model.glm", modelName);
	handle = trap_G2API_InitGhoul2Model(&ci->ghoul2Model, afilename, 0, ci->torsoSkin, 0, 0, 0);

	if (handle < 0)
	{
		CG_Printf("OBP character: could not load %s\n", afilename);
		return qfalse;
	}

	// The model is now loaded.

	trap_G2API_SetSkin(ci->ghoul2Model, 0, ci->torsoSkin, ci->torsoSkin);

	GLAName[0] = 0;

	trap_G2API_GetGLAName(ci->ghoul2Model, 0, GLAName);
	if (GLAName[0] != 0)
	{
		if (!strstr(GLAName, "players/_humanoid/") /*&&
			(!strstr(GLAName, "players/rockettrooper/") || cgs.gametype != GT_SIEGE)*/) //only allow rockettrooper in siege
		{ //Bad!
			badModel = qtrue;
			goto retryModel;
		}
	}

	if (!BGPAFtextLoaded)
	{
		if (GLAName[0] == 0/*GLAName == NULL*/)
		{
			badModel = qtrue;
			goto retryModel;
		}
		Q_strncpyz(afilename, GLAName, sizeof(afilename));
		slash = Q_strrchr(afilename, '/');
		if (slash)
		{
			Q_strncpyz( slash, "/animation.cfg", (int)(sizeof(afilename) - (slash - afilename)) );
		}    // Now afilename holds just the path to the animation.cfg
		else
		{    // Didn't find any slashes, this is a raw filename right in base (whish isn't a good thing)
			return qfalse;
		}

		//rww - All player models must use humanoid, no matter what.
		if (Q_stricmp(afilename, "models/players/_humanoid/animation.cfg") /*&&
			Q_stricmp(afilename, "models/players/rockettrooper/animation.cfg")*/)
		{
			Com_Printf("Model does not use supported animation config.\n");
			return qfalse;
		}
		else if (BG_ParseAnimationFile("models/players/_humanoid/animation.cfg", bgHumanoidAnimations, qtrue) == -1)
		{
			Com_Printf("Failed to load animation file models/players/_humanoid/animation.cfg\n");
			return qfalse;
		}

		//[ANIMEVENTS]
		CG_ParseAnimationEvtFile("models/players/_humanoid/", 0, -1); //get the sounds for the humanoid anims
		//BG_ParseAnimationEvtFile( "models/players/_humanoid/", 0, -1 ); //get the sounds for the humanoid anims
		//[/ANIMEVENTS]
	}
	else if (!cgAllEvents[0].eventsParsed)
	{ //make sure the player anim sounds are loaded even if the anims already are
		CG_ParseAnimationEvtFile("models/players/_humanoid/", 0, -1);
	}

	if (CG_ParseSurfsFile(modelName, skinName, surfOff, surfOn))
	{//turn on/off any surfs
		const char* token;
		const char* p;

		//Now turn on/off any surfaces
		if (surfOff[0])
		{
			p = surfOff;

			while (1)
			{
				token = COM_ParseExt(&p, qtrue);
				if (!token[0])
				{//reached end of list
					break;
				}
				//turn off this surf
				trap_G2API_SetSurfaceOnOff(ci->ghoul2Model, token, 0x00000002/*G2SURFACEFLAG_OFF*/);
			}
		}
		if (surfOn[0])
		{
			p = surfOn;

			while (1)
			{
				token = COM_ParseExt(&p, qtrue);
				if (!token[0])
				{//reached end of list
					break;
				}
				//turn on this surf
				trap_G2API_SetSurfaceOnOff(ci->ghoul2Model, token, 0);
			}
		}
	}

	ci->bolt_rhand = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*r_hand");

	if (!trap_G2API_SetBoneAnim(ci->ghoul2Model, 0, "model_root", 0, 12, BONE_ANIM_OVERRIDE_LOOP, 1.0f, cg.time, -1, -1))
	{
		badModel = qtrue;
	}

	if (!trap_G2API_SetBoneAngles(ci->ghoul2Model, 0, "upper_lumbar", tempVec, BONE_ANGLES_POSTMULT, POSITIVE_X, NEGATIVE_Y, NEGATIVE_Z, NULL, 0, cg.time))
	{
		badModel = qtrue;
	}

	if (!trap_G2API_SetBoneAngles(ci->ghoul2Model, 0, "cranium", tempVec, BONE_ANGLES_POSTMULT, POSITIVE_Z, NEGATIVE_Y, POSITIVE_X, NULL, 0, cg.time))
	{
		badModel = qtrue;
	}

	ci->bolt_lhand = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*l_hand");

	//rhand must always be first bolt. lhand always second. Whichever you want the
	//jetpack bolted to must always be third.
	trap_G2API_AddBolt(ci->ghoul2Model, 0, "*chestg");

	//claw bolts
	trap_G2API_AddBolt(ci->ghoul2Model, 0, "*r_hand_cap_r_arm");
	trap_G2API_AddBolt(ci->ghoul2Model, 0, "*l_hand_cap_l_arm");

	ci->bolt_head = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*head_top");
	if (ci->bolt_head == -1)
	{
		ci->bolt_head = trap_G2API_AddBolt(ci->ghoul2Model, 0, "ceyebrow");
	}

	ci->bolt_motion = trap_G2API_AddBolt(ci->ghoul2Model, 0, "Motion");

	//We need a lower lumbar bolt for footsteps
	ci->bolt_llumbar = trap_G2API_AddBolt(ci->ghoul2Model, 0, "lower_lumbar");

	//[VisualWeapons]
	//Initialize the holster bolts
	ci->holster_saber = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*holster_saber");
	ci->saber_holstered = qfalse;

	ci->holster_saber2 = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*holster_saber2");
	ci->saber2_holstered = qfalse;

	ci->holster_staff = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*holster_staff");
	ci->staff_holstered = qfalse;

	ci->holster_blaster = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*holster_blaster");
	ci->blaster_holstered = 0;

	ci->holster_blaster2 = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*holster_blaster2");
	ci->blaster2_holstered = 0;

	ci->holster_golan = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*holster_golan");
	ci->golan_holstered = qfalse;

	ci->holster_launcher = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*holster_launcher");
	ci->launcher_holstered = 0;

	//offset holster bolts
	ci->bolt_rfemurYZ = trap_G2API_AddBolt(ci->ghoul2Model, 0, "rfemurYZ");
	ci->bolt_lfemurYZ = trap_G2API_AddBolt(ci->ghoul2Model, 0, "lfemurYZ");
	//[/VisualWeapons]

	if (ci->bolt_rhand == -1 || ci->bolt_lhand == -1 || ci->bolt_head == -1 || ci->bolt_motion == -1 || ci->bolt_llumbar == -1)
	{
		badModel = qtrue;
	}

	if (badModel)
	{
		goto retryModel;
	}

	if (!Q_stricmp(modelName, "boba_fett"))
	{ //special case, turn off the jetpack surfs
		trap_G2API_SetSurfaceOnOff(ci->ghoul2Model, "torso_rjet", TURN_OFF);
		trap_G2API_SetSurfaceOnOff(ci->ghoul2Model, "torso_cjet", TURN_OFF);
		trap_G2API_SetSurfaceOnOff(ci->ghoul2Model, "torso_ljet", TURN_OFF);
	}

	if (clientNum != -1)
	{
		cg_entities[clientNum].ghoul2weapon = NULL;
	}

	Q_strncpyz(ci->teamName, teamName, sizeof(ci->teamName));

	// Model icon for drawing the portrait on screen
	ci->modelIcon = trap_R_RegisterShaderNoMip(va("models/players/%s/icon_%s", modelName, skinName));

	if (!ci->modelIcon)
	{
		int i = 0;
		int j;
		char iconName[1024];
		Q_strncpyz(iconName, "icon_", sizeof(iconName));
		j = strlen(iconName);
		while (skinName[i] && skinName[i] != '|' && j < sizeof(iconName) - 1) // fix buffer overrun
		{
			iconName[j] = skinName[i];
			j++;
		}
		iconName[j] = 0; // Null-terminate the string
		if (skinName[i] == '|')
		{
			// Custom skin path logic
			ci->modelIcon = trap_R_RegisterShaderNoMip(va("models/players/%s/%s", modelName, iconName));
		}
	}

	return qtrue;
}

/*
====================
CG_ColorFromString
====================
*/
static void CG_ColorFromString( const char *v, vec3_t color ) {
	int val;

	VectorClear( color );

	val = atoi( v );

	if ( val < 1 || val > 7 ) {
		VectorSet( color, 1, 1, 1 );
		return;
	}

	if ( val & 1 ) {
		color[2] = 1.0f;
	}
	if ( val & 2 ) {
		color[1] = 1.0f;
	}
	if ( val & 4 ) {
		color[0] = 1.0f;
	}
}

/*
====================
CG_ColorFromInt
====================
*/
static void CG_ColorFromInt( int val, vec3_t color ) {
	VectorClear( color );

	if ( val < 1 || val > 7 ) {
		VectorSet( color, 1, 1, 1 );
		return;
	}

	if ( val & 1 ) {
		color[2] = 1.0f;
	}
	if ( val & 2 ) {
		color[1] = 1.0f;
	}
	if ( val & 4 ) {
		color[0] = 1.0f;
	}
}

//load anim info
int CG_G2SkelForModel(void *g2)
{
	int animIndex = -1;
	char GLAName[MAX_QPATH];
	char *slash;

	GLAName[0] = 0;
	trap_G2API_GetGLAName(g2, 0, GLAName);

	slash = Q_strrchr( GLAName, '/' );
	if ( slash )
	{
		Q_strncpyz( slash, "/animation.cfg", (int)(sizeof(GLAName) - (slash - GLAName)) );

		animIndex = BG_ParseAnimationFile(GLAName, NULL, qfalse);
	}

	return animIndex;
}

//[ANIMEVENTS]
//This function is no longer nessicary.  CG_ParseAnimationEvtFile automatically does 
//this if it can't find the initally suggested animevent.cfg

/*
//get the appropriate anim events file index
int CG_G2EvIndexForModel(void *g2, int animIndex)
{
	int evtIndex = -1;
	char GLAName[MAX_QPATH];
	char *slash;

	if (animIndex == -1)
	{
		assert(!"shouldn't happen, bad animIndex");
		return -1;
	}

	GLAName[0] = 0;
	trap_G2API_GetGLAName(g2, 0, GLAName);

	slash = Q_strrchr( GLAName, '/' );
	if ( slash )
	{
		slash++;
		*slash = 0;

		evtIndex = BG_ParseAnimationEvtFile(GLAName, animIndex, bgNumAnimEvents);
	}

	return evtIndex;
}
*/
//[/ANIMEVENTS]


#define DEFAULT_FEMALE_SOUNDPATH "chars/mp_generic_female/misc"//"chars/tavion/misc"
#define DEFAULT_MALE_SOUNDPATH "chars/mp_generic_male/misc"//"chars/kyle/misc"
void CG_LoadCISounds(clientInfo_t *ci, qboolean modelloaded)
{
	fileHandle_t f;
	qboolean	isFemale = qfalse;
	int			i = 0;
	int			fLen = 0;
	const char	*dir;
	char		soundpath[MAX_QPATH];
	char		soundName[1024];
	const char	*s;

	dir = ci->modelName;

	if ( ci->skinName[0] == '\0' || !Q_stricmp( "default", ci->skinName ) )
	{//try default sounds.cfg first
		fLen = trap_FS_FOpenFile(va("models/players/%s/sounds.cfg", dir), &f, FS_READ);
		if ( !f ) 
		{//no?  Look for _default sounds.cfg
			fLen = trap_FS_FOpenFile(va("models/players/%s/sounds_default.cfg", dir), &f, FS_READ);
		}
	}
	else
	{//use the .skin associated with this skin
		fLen = trap_FS_FOpenFile(va("models/players/%s/sounds_%s.cfg", dir, ci->skinName), &f, FS_READ);
		if ( !f ) 
		{//fall back to default sounds
			fLen = trap_FS_FOpenFile(va("models/players/%s/sounds.cfg", dir), &f, FS_READ);
		}
	}

	soundpath[0] = 0;

	if (f && (fLen < 0 || fLen >= sizeof(soundpath))) {
		CG_Printf("OBP character: invalid sounds.cfg length for %s\n", dir);
		trap_FS_FCloseFile(f);
		f = 0;
	}
	if (f)
	{
		trap_FS_Read(soundpath, fLen, f);
		soundpath[fLen] = 0;

		i = fLen;

		while (i >= 0 && soundpath[i] != '\n')
		{
			if (soundpath[i] == 'f')
			{
				isFemale = qtrue;
				soundpath[i] = 0;
			}

			i--;
		}

		i = 0;

		while (soundpath[i] && soundpath[i] != '\r' && soundpath[i] != '\n')
		{
			i++;
		}
		soundpath[i] = 0;

		trap_FS_FCloseFile(f);


		if (isFemale)
		{
			ci->gender = GENDER_FEMALE;
		}
		else
		{
			ci->gender = GENDER_MALE;
		}
	}
	else
	{
		if ( cgs.gametype != GT_SIEGE )
			isFemale = ci->gender == GENDER_FEMALE;
		else
			isFemale = qfalse;
	}

	trap_S_ShutUp(qtrue);

	for ( i = 0 ; i < MAX_CUSTOM_SOUNDS ; i++ )
	{
		s = cg_customSoundNames[i];
		if ( !s ) {
			break;
		}

		Com_sprintf(soundName, sizeof(soundName), "%s", s+1);
		COM_StripExtension(soundName, soundName);
		//strip the extension because we might want .mp3's

		ci->sounds[i] = 0;
		// if the model didn't load use the sounds of the default model
		if (soundpath[0])
		{
			ci->sounds[i] = trap_S_RegisterSound( va("sound/chars/%s/misc/%s", soundpath, soundName) );
		}
		else
		{
			if (modelloaded)
			{
				ci->sounds[i] = trap_S_RegisterSound( va("sound/chars/%s/misc/%s", dir, soundName) );
			}
		}

		if (!ci->sounds[i])
		{ //failed the load, try one out of the generic path
			if (isFemale)
			{
				ci->sounds[i] = trap_S_RegisterSound( va("sound/%s/%s", DEFAULT_FEMALE_SOUNDPATH, soundName) );
			}
			else
			{
				ci->sounds[i] = trap_S_RegisterSound( va("sound/%s/%s", DEFAULT_MALE_SOUNDPATH, soundName) );
			}
		}
	}

	if (BG_IsTeamGametype(cgs.gametype) || cg_buildScript.integer)
	{ //load the siege sounds then
		for ( i = 0 ; i < MAX_CUSTOM_SIEGE_SOUNDS; i++ )
		{
			s = bg_customSiegeSoundNames[i];
			if ( !s )
			{
				break;
			}

			Com_sprintf(soundName, sizeof(soundName), "%s", s+1);
			COM_StripExtension(soundName, soundName);
			//strip the extension because we might want .mp3's

			ci->siegeSounds[i] = 0;
			// if the model didn't load use the sounds of the default model
			if (soundpath[0])
			{
				ci->siegeSounds[i] = trap_S_RegisterSound( va("sound/%s/%s", soundpath, soundName) );
				if ( !ci->siegeSounds[i] )
					ci->siegeSounds[i] = trap_S_RegisterSound( va( "sound/%s/%s", soundpath, soundName ) );															 
			}
			else
			{
				if (modelloaded)
				{
					ci->siegeSounds[i] = trap_S_RegisterSound( va("sound/chars/%s/misc/%s", dir, soundName) );
				}
			}

			if (!ci->siegeSounds[i])
			{ //failed the load, try one out of the generic path
				if (isFemale)
				{
					ci->siegeSounds[i] = trap_S_RegisterSound( va("sound/%s/%s", DEFAULT_FEMALE_SOUNDPATH, soundName) );
				}
				else
				{
					ci->siegeSounds[i] = trap_S_RegisterSound( va("sound/%s/%s", DEFAULT_MALE_SOUNDPATH, soundName) );
				}
			}
		}
	}

	//[ALLTAUNT]
	//Since duel taunts are now usable in any mode, the sounds must be loaded as well.
	/*
	if (cgs.gametype == GT_DUEL
		||cgs.gametype == GT_POWERDUEL
		|| cg_buildScript.integer)
	*/
	//[/ALLTAUNT]
	{ //load the Duel sounds then
		for ( i = 0 ; i < MAX_CUSTOM_DUEL_SOUNDS; i++ )
		{
			s = cg_customDuelSoundNames[i];
			if ( !s )
			{
				break;
			}

			Com_sprintf(soundName, sizeof(soundName), "%s", s+1);
			COM_StripExtension(soundName, soundName);
			//strip the extension because we might want .mp3's

			ci->duelSounds[i] = 0;
			// if the model didn't load use the sounds of the default model
			if (soundpath[0])
			{
				ci->duelSounds[i] = trap_S_RegisterSound( va("sound/chars/%s/misc/%s", soundpath, soundName) );
			}
			else
			{
				if (modelloaded)
				{
					ci->duelSounds[i] = trap_S_RegisterSound( va("sound/chars/%s/misc/%s", dir, soundName) );
				}
			}

			if (!ci->duelSounds[i])
			{ //failed the load, try one out of the generic path
				if (isFemale)
				{
					ci->duelSounds[i] = trap_S_RegisterSound( va("sound/%s/%s", DEFAULT_FEMALE_SOUNDPATH, soundName) );
				}
				else
				{
					ci->duelSounds[i] = trap_S_RegisterSound( va("sound/%s/%s", DEFAULT_MALE_SOUNDPATH, soundName) );
				}
			}
		}
	}

	trap_S_ShutUp(qfalse);
}

/*
===================
CG_LoadClientInfo

Load it now, taking the disk hits.
This will usually be deferred to a safe time
===================
*/
//[VisualWeapons]
void CG_LoadHolsterData (clientInfo_t *ci);
//[/VisualWeapons]
static int CG_ClientInfoSlot(const clientInfo_t *ci)
{
    int i;
    for (i = 0; i < MAX_CLIENTS; ++i)
        if (ci == &cgs.clientinfo[i]) return i;
    return -1;
}

void CG_LoadClientInfo( clientInfo_t *ci ) {
	qboolean	modelloaded;
	int			clientNum;
	int			i;
	char		teamname[MAX_QPATH];

	char		*fallbackModel = DEFAULT_MODEL;

	if ( ci->gender == GENDER_FEMALE )
		fallbackModel = DEFAULT_MODEL_FEMALE;

	clientNum = CG_ClientInfoSlot(ci);

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		clientNum = -1;
	}

	ci->deferred = qfalse;

	/*
	if (ci->team == TEAM_SPECTATOR)
	{
		// reset any existing players and bodies, because they might be in bad
		// frames for this new model
		clientNum = CG_ClientInfoSlot(ci);
		for ( i = 0 ; i < MAX_GENTITIES ; i++ ) {
			if ( cg_entities[i].currentState.clientNum == clientNum
				&& cg_entities[i].currentState.eType == ET_PLAYER ) {
				CG_ResetPlayerEntity( &cg_entities[i] );
			}
		}

		if (ci->ghoul2Model && trap_G2_HaveWeGhoul2Models(ci->ghoul2Model))
		{
			trap_G2API_CleanGhoul2Models(&ci->ghoul2Model);
		}

		return;
	}
	*/

	teamname[0] = 0;
	if( BG_IsTeamGametype(cgs.gametype)) {
		if( ci->team == TEAM_BLUE ) {
			Q_strncpyz(teamname, DEFAULT_BLUETEAM_NAME/*cg_blueTeamName.string*/, sizeof(teamname) );
		} else {
			Q_strncpyz(teamname, DEFAULT_REDTEAM_NAME/*cg_redTeamName.string*/, sizeof(teamname) );
		}
	}
	if( teamname[0] ) {
		Q_strcat( teamname, sizeof(teamname), "/" );
	}
	modelloaded = qtrue;
	if (cgs.gametype == GT_SIEGE &&
		(ci->team == TEAM_SPECTATOR || ci->siegeIndex == -1))
	{ //yeah.. kind of a hack I guess. Don't care until they are actually ingame with a valid class.
		if ( !CG_RegisterClientModelname( ci, fallbackModel, "default", teamname, -1 ) )
		{
			CG_Error( "DEFAULT_MODEL (%s) failed to register", fallbackModel );
		}
	}
	else
	{
		if ( !CG_RegisterClientModelname( ci, ci->modelName, ci->skinName, teamname, clientNum ) ) {
			//CG_Error( "CG_RegisterClientModelname( %s, %s, %s, %s %s ) failed", ci->modelName, ci->skinName, ci->headModelName, ci->headSkinName, teamname );
			//rww - DO NOT error out here! Someone could just type in a nonsense model name and crash everyone's client.
			//Give it a chance to load default model for this client instead.

			// fall back to default team name
			if( BG_IsTeamGametype(cgs.gametype)) {
				// keep skin name
				if( ci->team == TEAM_BLUE ) {
					Q_strncpyz(teamname, DEFAULT_BLUETEAM_NAME, sizeof(teamname) );
				} else {
					Q_strncpyz(teamname, DEFAULT_REDTEAM_NAME, sizeof(teamname) );
				}
				if ( !CG_RegisterClientModelname( ci, fallbackModel, "default", teamname, -1 ) ) {
					CG_Error( "DEFAULT_MODEL / skin (%s/%s) failed to register", fallbackModel, ci->skinName );
				}
			} else {
				if ( !CG_RegisterClientModelname( ci, fallbackModel, "default", teamname, -1 ) ) {
					CG_Error( "DEFAULT_MODEL (%s) failed to register", fallbackModel );
				}
			}
			ci->modelFallback = qtrue;
			modelloaded = qfalse;
		}
	}
	if (ci->modelFallback) modelloaded = qfalse;

	if (clientNum != -1)
	{
		trap_G2API_ClearAttachedInstance(clientNum);
	}

	if (clientNum != -1 && ci->ghoul2Model && trap_G2_HaveWeGhoul2Models(ci->ghoul2Model))
	{
		if (cg_entities[clientNum].ghoul2 && trap_G2_HaveWeGhoul2Models(cg_entities[clientNum].ghoul2))
		{
			trap_G2API_CleanGhoul2Models(&cg_entities[clientNum].ghoul2);
		}
		trap_G2API_DuplicateGhoul2Instance(ci->ghoul2Model, &cg_entities[clientNum].ghoul2);

		//Attach the instance to this entity num so we can make use of client-server
		//shared operations if possible.
		trap_G2API_AttachInstanceToEntNum(cg_entities[clientNum].ghoul2, clientNum, qfalse);


		if (trap_G2API_AddBolt(cg_entities[clientNum].ghoul2, 0, "face") == -1)
		{ //check now to see if we have this bone for setting anims and such
			cg_entities[clientNum].noFace = qtrue;
		}

		cg_entities[clientNum].localAnimIndex = CG_G2SkelForModel(cg_entities[clientNum].ghoul2);
		//[ANIMEVENTS]
		cg_entities[clientNum].eventAnimIndex = CG_ParseAnimationEvtFile( va("models/players/%s/", ci->modelName), cg_entities[clientNum].localAnimIndex, cgNumAnimEvents );
		//cg_entities[clientNum].eventAnimIndex = CG_G2EvIndexForModel(cg_entities[clientNum].ghoul2, cg_entities[clientNum].localAnimIndex);
		//[/ANIMEVENTS]
	}

	ci->newAnims = qfalse;
	if ( ci->torsoModel ) {
		orientation_t tag;
		// if the torso model has the "tag_flag"
		if ( trap_R_LerpTag( &tag, ci->torsoModel, 0, 0, 1, "tag_flag" ) ) {
			ci->newAnims = qtrue;
		}
	}

	// sounds
	if (cgs.gametype == GT_SIEGE &&
		(ci->team == TEAM_SPECTATOR || ci->siegeIndex == -1))
	{ //don't need to load sounds
	}
	else
	{
		CG_LoadCISounds(ci, modelloaded);
		//[VisualWeapons]
		CG_LoadHolsterData(ci); //initialize our manual holster offset data.
		//[/VisualWeapons]
	}

	ci->deferred = qfalse;

	// reset any existing players and bodies, because they might be in bad
	// frames for this new model
	clientNum = CG_ClientInfoSlot(ci);
	for ( i = 0 ; i < MAX_GENTITIES ; i++ ) {
		if ( cg_entities[i].currentState.clientNum == clientNum
			&& cg_entities[i].currentState.eType == ET_PLAYER ) {
			CG_ResetPlayerEntity( &cg_entities[i] );
		}
	}
}


//Take care of initializing all the ghoul2 saber stuff based on clientinfo data. -rww
static void CG_InitG2SaberData(int saberNum, clientInfo_t *ci)
{
	trap_G2API_InitGhoul2Model(&ci->ghoul2Weapons[saberNum], ci->saber[saberNum].model, 0, ci->saber[saberNum].skin, 0, 0, 0);

	if (ci->ghoul2Weapons[saberNum])
	{
		int k = 0;
		int tagBolt;
		char *tagName;

		if (ci->saber[saberNum].skin)
		{
			trap_G2API_SetSkin(ci->ghoul2Weapons[saberNum], 0, ci->saber[saberNum].skin, ci->saber[saberNum].skin);
		}

		if (ci->saber[saberNum].saberFlags & SFL_BOLT_TO_WRIST)
		{
			trap_G2API_SetBoltInfo(ci->ghoul2Weapons[saberNum], 0, 3+saberNum);
		}
		else
		{
			trap_G2API_SetBoltInfo(ci->ghoul2Weapons[saberNum], 0, saberNum);
		}

		while (k < ci->saber[saberNum].numBlades)
		{
			tagName = va("*blade%i", k+1);
			tagBolt = trap_G2API_AddBolt(ci->ghoul2Weapons[saberNum], 0, tagName);

			if (tagBolt == -1)
			{
				if (k == 0)
				{ //guess this is an 0ldsk3wl saber
					tagBolt = trap_G2API_AddBolt(ci->ghoul2Weapons[saberNum], 0, "*flash");

					if (tagBolt == -1)
					{
						//74145: FIXME this assert was firing in coop tuskens level.
						//assert(0);
					}
					break;
				}

				if (tagBolt == -1)
				{
					assert(0);
					break;
				}
			}

			k++;
		}
	}

	//[VisualWeapons]
	//init the holster model at the same time
	trap_G2API_InitGhoul2Model(&ci->ghoul2HolsterWeapons[saberNum], 
		ci->saber[saberNum].model, 0, ci->saber[saberNum].skin, 0, 0, 0);

	if (ci->ghoul2HolsterWeapons[saberNum])
	{
		if (ci->saber[saberNum].skin)
		{
			trap_G2API_SetSkin(ci->ghoul2HolsterWeapons[saberNum], 0, ci->saber[saberNum].skin, 
				ci->saber[saberNum].skin);
		}
	}

	//[/VisualWeapons]
}


extern void WP_SetSaber(int entNum, saberInfo_t *sabers, int saberNum, const char *name);
extern void WP_RemoveSaber(saberInfo_t *sabers, int saberNum);

/* Hilt configstrings can change while a cinematic double stays alive. Reload
 * only that double's weapon instances; its body, animation and props survive. */
static void CG_CampaignPlayerWeapon(centity_t *cent, clientInfo_t *ci)
{
	const char *names[MAX_SABERS];
	int indices[MAX_SABERS], i;
	qboolean changed = qfalse;
	if (!cent || !ci || !cent->ghoul2 || cent->currentState.eType != ET_NPC ||
		CG_CampaignPlayerWeaponOwner(cent->currentState.number) < 0) return;
	CG_CampaignPlayerJetpackSurfaces(cent);
	indices[0] = cent->currentState.npcSaber1;
	indices[1] = cent->currentState.npcSaber2;
	for (i = 0; i < MAX_SABERS; ++i) {
		names[i] = indices[i] > 0 && indices[i] < MAX_MODELS ? CG_ConfigString(CS_MODELS + indices[i]) : "";
		if (indices[i] && names[i][0] != '@') return; /* Await a valid model configstring. */
		if (names[i][0]) ++names[i];
		if ((!names[i][0] && ci->saber[i].model[0]) ||
			(names[i][0] && (Q_stricmp(names[i], ci->saber[i].name) || !ci->saber[i].model[0]))) changed = qtrue;
	}
	if (!changed) return;
	for (i = 0; i < MAX_SABERS; ++i) {
		if (ci->ghoul2Weapons[i]) trap_G2API_CleanGhoul2Models(&ci->ghoul2Weapons[i]);
		if (ci->ghoul2HolsterWeapons[i]) trap_G2API_CleanGhoul2Models(&ci->ghoul2HolsterWeapons[i]);
		if (trap_G2API_HasGhoul2ModelOnIndex(&cent->ghoul2, i + 1))
			trap_G2API_RemoveGhoul2Model(&cent->ghoul2, i + 1);
		if (names[i][0]) WP_SetSaber(cent->currentState.number, ci->saber, i, names[i]);
		else WP_RemoveSaber(ci->saber, i);
	}
	for (i = 0; i < MAX_SABERS; ++i)
		if (ci->saber[i].model[0]) CG_InitG2SaberData(i, ci);
	/* A freed handle can be reallocated at the same address. Force the normal
	 * attachment path to copy both freshly built hands exactly once. */
	cent->ghoul2weapon = cent->ghoul2weapon2 = NULL;
}

static int CG_CampaignSaberColorClient(int clientNum)
{
	int owner = CG_CampaignPlayerWeaponOwner(clientNum);
	return owner >= 0 ? owner : clientNum;
}

/*
======================
CG_CopyClientInfoModel
======================
*/
static void CG_CopyClientInfoModel( clientInfo_t *from, clientInfo_t *to )
{
	VectorCopy( from->headOffset, to->headOffset );
//	to->footsteps = from->footsteps;
	to->gender = from->gender;

	to->legsModel = from->legsModel;
	to->legsSkin = from->legsSkin;
	to->torsoModel = from->torsoModel;
	to->torsoSkin = from->torsoSkin;
	//to->headModel = from->headModel;
	//to->headSkin = from->headSkin;
	to->modelIcon = from->modelIcon;

	to->newAnims = from->newAnims;

	//to->ghoul2Model = from->ghoul2Model;
	//rww - Trying to use the same ghoul2 pointer for two seperate clients == DISASTER
	assert(to->ghoul2Model != from->ghoul2Model);

	if (to->ghoul2Model && trap_G2_HaveWeGhoul2Models(to->ghoul2Model))
	{
		trap_G2API_CleanGhoul2Models(&to->ghoul2Model);
	}
	if (from->ghoul2Model && trap_G2_HaveWeGhoul2Models(from->ghoul2Model))
	{
		trap_G2API_DuplicateGhoul2Instance(from->ghoul2Model, &to->ghoul2Model);
	}

	//Don't do this, I guess. Just leave the saber info in the original, so it will be
	//properly initialized.
	/*
	Q_strncpyz(to->saberName, from->saberName, sizeof(to->saberName));
	Q_strncpyz(to->saber2Name, from->saber2Name, sizeof(to->saber2Name));

	while (i < MAX_SABERS)
	{
		if (to->ghoul2Weapons[i] && trap_G2_HaveWeGhoul2Models(to->ghoul2Weapons[i]))
		{
			trap_G2API_CleanGhoul2Models(&to->ghoul2Weapons[i]);
		}

		WP_SetSaber(to->saber, 0, to->saberName);
		WP_SetSaber(to->saber, 1, to->saber2Name);

		j = 0;

		while (j < MAX_SABERS)
		{
			if (to->saber[j].model[0])
			{
				CG_InitG2SaberData(j, to);
			}
			j++;
		}
		i++;
	}
	*/

	to->bolt_head = from->bolt_head;
	to->bolt_lhand = from->bolt_lhand;
	to->bolt_rhand = from->bolt_rhand;
	to->bolt_motion = from->bolt_motion;
	to->bolt_llumbar = from->bolt_llumbar;

	to->siegeIndex = from->siegeIndex;

	//[VisualWeapons]
	to->holster_saber = from->holster_saber;
	to->saber_holstered = from->saber_holstered;

	to->holster_saber2 = from->holster_saber2;
	to->saber2_holstered = from->saber2_holstered;

	to->holster_staff = from->holster_staff;
	to->staff_holstered = from->staff_holstered;

	to->holster_blaster = from->holster_blaster;
	to->blaster_holstered = from->blaster_holstered;

	to->holster_blaster2 = from->holster_blaster2;
	to->blaster2_holstered = from->blaster2_holstered;

	to->holster_golan = from->holster_golan;
	to->golan_holstered = from->golan_holstered;

	to->holster_launcher = from->holster_launcher;
	to->launcher_holstered = from->launcher_holstered;

	//offset bolts
	to->bolt_rfemurYZ = from->bolt_rfemurYZ;
	to->bolt_lfemurYZ = from->bolt_lfemurYZ;

	memcpy( to->holsterData, from->holsterData, sizeof( to->holsterData ) );
	//[/VisualWeapons]

	memcpy( to->sounds, from->sounds, sizeof( to->sounds ) );
	memcpy( to->siegeSounds, from->siegeSounds, sizeof( to->siegeSounds ) );
	memcpy( to->duelSounds, from->duelSounds, sizeof( to->duelSounds ) );
}

/*
======================
CG_ScanForExistingClientInfo
======================
*/
static qboolean CG_CharacterCacheMatches(const clientInfo_t *ci, const clientInfo_t *match, qboolean sameClient, int gametype)
{
    return match->infoValid && !match->deferred &&
        (!match->modelFallback || (sameClient && ci->team == match->team)) &&
        !Q_stricmp(ci->modelName, match->modelName) &&
        !Q_stricmp(ci->skinName, match->skinName) &&
        (sameClient || (!Q_stricmp(ci->saberName, match->saberName) &&
                         !Q_stricmp(ci->saber2Name, match->saber2Name))) &&
        (!BG_IsTeamGametype(gametype) || BG_IsCooperativeGametype(gametype) || ci->team == match->team) &&
        ci->siegeIndex == match->siegeIndex && match->ghoul2Model && match->bolt_head >= 0 &&
        trap_G2_HaveWeGhoul2Models(match->ghoul2Model);
}

static qboolean CG_ScanForExistingClientInfo( clientInfo_t *ci, int clientNum ) {
	int		i, offset;
	clientInfo_t	*match;

	// Prefer the client's own valid instance before cloning another client's.
	for ( offset = 0 ; offset < cgs.maxclients ; offset++ ) {
		i = (clientNum + offset) % cgs.maxclients;
		match = &cgs.clientinfo[ i ];
		if (CG_CharacterCacheMatches(ci, match, i == clientNum, cgs.gametype))
		{
			// this clientinfo is identical, so use it's handles

			ci->deferred = qfalse;
			ci->modelFallback = match->modelFallback;

			//rww - Filthy hack. If this is actually the info already belonging to us, just reassign the pointer.
			//Switching instances when not necessary produces small animation glitches.
			//Actually, before, were we even freeing the instance attached to the old clientinfo before copying
			//this new clientinfo over it? Could be a nasty leak possibility. (though this should remedy it in theory)
			if (clientNum == i)
			{
				if (match->ghoul2Model && trap_G2_HaveWeGhoul2Models(match->ghoul2Model))
				{ //The match has a valid instance (if it didn't, we'd probably already be fudged (^_^) at this state)
					if (ci->ghoul2Model && trap_G2_HaveWeGhoul2Models(ci->ghoul2Model))
					{ //First kill the copy we have if we have one. (but it should be null)
						trap_G2API_CleanGhoul2Models(&ci->ghoul2Model);
					}

					VectorCopy( match->headOffset, ci->headOffset );
//					ci->footsteps = match->footsteps;
					ci->gender = match->gender;

					ci->legsModel = match->legsModel;
					ci->legsSkin = match->legsSkin;
					ci->torsoModel = match->torsoModel;
					ci->torsoSkin = match->torsoSkin;
					ci->modelIcon = match->modelIcon;

					ci->newAnims = match->newAnims;

					ci->bolt_head = match->bolt_head;
					ci->bolt_lhand = match->bolt_lhand;
					ci->bolt_rhand = match->bolt_rhand;
					ci->bolt_motion = match->bolt_motion;
					ci->bolt_llumbar = match->bolt_llumbar;
					ci->siegeIndex = match->siegeIndex;

					//[VisualWeapons]
					ci->holster_saber = match->holster_saber;
					ci->saber_holstered = match->saber_holstered;

					ci->holster_saber2 = match->holster_saber2;
					ci->saber2_holstered = match->saber2_holstered;

					ci->holster_staff = match->holster_staff;
					ci->staff_holstered = match->staff_holstered;

					ci->holster_blaster = match->holster_blaster;
					ci->blaster_holstered = match->blaster_holstered;

					ci->holster_blaster2 = match->holster_blaster2;
					ci->blaster2_holstered = match->blaster2_holstered;

					ci->holster_golan = match->holster_golan;
					ci->golan_holstered = match->golan_holstered;

					ci->holster_launcher = match->holster_launcher;
					ci->launcher_holstered = match->launcher_holstered;

					ci->bolt_rfemurYZ = match->bolt_rfemurYZ;
					ci->bolt_lfemurYZ = match->bolt_lfemurYZ;

					memcpy( ci->holsterData, match->holsterData, sizeof( ci->holsterData ) );
					//[/VisualWeapons]
					
					memcpy( ci->sounds, match->sounds, sizeof( ci->sounds ) );
					memcpy( ci->siegeSounds, match->siegeSounds, sizeof( ci->siegeSounds ) );
					memcpy( ci->duelSounds, match->duelSounds, sizeof( ci->duelSounds ) );

					//We can share this pointer, because it already belongs to this client.
					//The pointer itself and the ghoul2 instance is never actually changed, just passed between
					//clientinfo structures.
					ci->ghoul2Model = match->ghoul2Model;

					//Don't need to do this I guess, whenever this function is called the saber stuff should
					//already be taken care of in the new info.
					/*
					while (k < MAX_SABERS)
					{
						if (match->ghoul2Weapons[k] && match->ghoul2Weapons[k] != ci->ghoul2Weapons[k])
						{
							if (ci->ghoul2Weapons[k])
							{
								trap_G2API_CleanGhoul2Models(&ci->ghoul2Weapons[k]);
							}
                            ci->ghoul2Weapons[k] = match->ghoul2Weapons[k];
						}
						k++;
					}
					*/
				}
			}
			else
			{
				CG_CopyClientInfoModel( match, ci );
			}

			return qtrue;
		}
	}

	// nothing matches, so defer the load
	return qfalse;
}

/*
======================
CG_SetDeferredClientInfo

We aren't going to load it now, so grab some other
client's info to use until we have some spare time.
======================
*/
static void CG_SetDeferredClientInfo( clientInfo_t *ci ) {
	int		i;
	clientInfo_t	*match;

	// if someone else is already the same models and skins we
	// can just load the client info
	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		match = &cgs.clientinfo[ i ];
		if ( !match->infoValid || match->deferred ) {
			continue;
		}
		if ( Q_stricmp( ci->skinName, match->skinName ) ||
			 Q_stricmp( ci->modelName, match->modelName ) ||
//			 Q_stricmp( ci->headModelName, match->headModelName ) ||
//			 Q_stricmp( ci->headSkinName, match->headSkinName ) ||
			 (BG_IsTeamGametype(cgs.gametype) && ci->team != match->team && ci->team != TEAM_SPECTATOR) ) {
			continue;
		}

		 /*
		if (Q_stricmp(ci->saberName, match->saberName) ||
			Q_stricmp(ci->saber2Name, match->saber2Name))
		{
			continue;
		}
		*/

		// just load the real info cause it uses the same models and skins
		CG_LoadClientInfo( ci );
		return;
	}

	// if we are in teamplay, only grab a model if the skin is correct
	if ( BG_IsTeamGametype(cgs.gametype) ) {
		for ( i = 0 ; i < cgs.maxclients ; i++ ) {
			match = &cgs.clientinfo[ i ];
			if ( !match->infoValid || match->deferred ) {
				continue;
			}
			if ( ci->team != TEAM_SPECTATOR &&
				(Q_stricmp( ci->skinName, match->skinName ) ||
				 (BG_IsTeamGametype(cgs.gametype) && ci->team != match->team)) ) {
				continue;
			}

			/*
			if (Q_stricmp(ci->saberName, match->saberName) ||
				Q_stricmp(ci->saber2Name, match->saber2Name))
			{
				continue;
			}
			*/

			ci->deferred = qtrue;
			CG_CopyClientInfoModel( match, ci );
			return;
		}
		// load the full model, because we don't ever want to show
		// an improper team skin.  This will cause a hitch for the first
		// player, when the second enters.  Combat shouldn't be going on
		// yet, so it shouldn't matter
		CG_LoadClientInfo( ci );
		return;
	}

	// find the first valid clientinfo and grab its stuff
	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		match = &cgs.clientinfo[ i ];
		if ( !match->infoValid ) {
			continue;
		}

		/*
		if (Q_stricmp(ci->saberName, match->saberName) ||
			Q_stricmp(ci->saber2Name, match->saber2Name))
		{
			continue;
		}
		*/

		if (match->deferred)
		{ //no deferring off of deferred info. Because I said so.
			continue;
		}

		ci->deferred = qtrue;
		CG_CopyClientInfoModel( match, ci );
		return;
	}

	// we should never get here...
	//CG_Printf( "CG_SetDeferredClientInfo: no valid clients!\n" );
	//Actually it is possible now because of the unique sabers.

	CG_LoadClientInfo( ci );
}

/*
======================
CG_NewClientInfo
======================
*/
//[RGBSabers]
void ParseRGBSaber(char * str, vec3_t c);
void CG_ParseScriptedSaber(char *script, clientInfo_t *ci, int snum);
//[/RGBSabers]

void WP_SetSaber( int entNum, saberInfo_t *sabers, int saberNum, const char *saberName );
void CG_NewClientInfo( int clientNum, qboolean entitiesInitialized ) {
	clientInfo_t *ci;
	clientInfo_t newInfo;
	const char	*configstring;
	const char	*v;
	char		*slash;
//[RGBSabers]
	char		*yo,*yo2;
//[/RGBSabers]
	void *oldGhoul2;
	void *oldG2Weapons[MAX_SABERS];
	//[VisualWeapons]
	void *oldG2HolsteredWeapons[MAX_SABERS];
	//[/VisualWeapons]
	int i = 0;
	int k = 0;
	qboolean saberUpdate[MAX_SABERS];

	ci = &cgs.clientinfo[clientNum];

	oldGhoul2 = ci->ghoul2Model;

	//racc - copy all the our old saber instances into a backup area.
	while (k < MAX_SABERS)
	{
		oldG2Weapons[k] = ci->ghoul2Weapons[k];
		//[VisualWeapons]
		oldG2HolsteredWeapons[k] = ci->ghoul2HolsterWeapons[k];
		//[/VisualWeapons]
		k++;
	}

	configstring = CG_ConfigString( clientNum + CS_PLAYERS );
	if ( !configstring[0] ) 
	{//racc - bad configstring, the player probably left the server? kill our ghoul2 instances
		if (ci->ghoul2Model && trap_G2_HaveWeGhoul2Models(ci->ghoul2Model))
		{ //clean this stuff up first
			trap_G2API_CleanGhoul2Models(&ci->ghoul2Model);
		}
		k = 0;
		while (k < MAX_SABERS)
		{
			if (ci->ghoul2Weapons[k] && trap_G2_HaveWeGhoul2Models(ci->ghoul2Weapons[k]))
			{
				trap_G2API_CleanGhoul2Models(&ci->ghoul2Weapons[k]);
			}

			//[VisualWeapons]
			//racc - kill holster saber ghoul 2 instances
			if (ci->ghoul2HolsterWeapons[k] && trap_G2_HaveWeGhoul2Models(ci->ghoul2HolsterWeapons[k]))
			{
				trap_G2API_CleanGhoul2Models(&ci->ghoul2HolsterWeapons[k]);
			}
			//[/VisualWeapons]
			k++;
		}

		CG_ClearWeaponStateForClient(clientNum);
		CG_ScoreboardClearClientTeam(clientNum);
		memset( ci, 0, sizeof( *ci ) );
		return;		// player just left
	}

	// build into a temp buffer so the defer checks can use
	// the old value
	memset( &newInfo, 0, sizeof( newInfo ) );

	// isolate the player's name
	v = Info_ValueForKey(configstring, "n");
	Q_strncpyz( newInfo.name, v, sizeof( newInfo.name ) );
										   
										 

	// colors
	v = Info_ValueForKey( configstring, "c1" );
	CG_ColorFromString( v, newInfo.color1 );

	newInfo.icolor1 = atoi(v);

	v = Info_ValueForKey( configstring, "c2" );
	CG_ColorFromString( v, newInfo.color2 );

	newInfo.icolor2 = atoi(v);

	// bot skill
	v = Info_ValueForKey( configstring, "skill" );
	newInfo.botSkill = atoi( v );

	// handicap
	v = Info_ValueForKey( configstring, "hc" );
	newInfo.handicap = atoi( v );

	// wins
	v = Info_ValueForKey( configstring, "w" );
	newInfo.wins = atoi( v );

	// losses
	v = Info_ValueForKey( configstring, "l" );
	newInfo.losses = atoi( v );

	// team
	v = Info_ValueForKey( configstring, "t" );
	newInfo.team = atoi( v );
	CG_ScoreboardTrackClientTeam( clientNum, newInfo.team );

//copy team info out to menu
	if ( clientNum == cg.clientNum)	//this is me
	{
		trap_Cvar_Set("ui_team", v);
	}

	// Gender hints
	if ( (v = Info_ValueForKey( configstring, "ds" )) )
	{
		if ( *v == 'f' )
			newInfo.gender = GENDER_FEMALE;
		else
			newInfo.gender = GENDER_MALE;
	}

//[RGBSabers]
	yo = Info_ValueForKey(configstring,"tc1");
	ParseRGBSaber(yo,newInfo.rgb1);

	yo = Info_ValueForKey(configstring,"tc2");
	ParseRGBSaber(yo,newInfo.rgb2);

	yo = Info_ValueForKey(configstring,"ss1");
//	Com_Printf("saber1 : %s\n",yo);
	if(yo[0] != ':')
	{
		CG_ParseScriptedSaber(":255,0,255:500:0,0,255:500",&newInfo,0);
	}
	else
		CG_ParseScriptedSaber(yo,&newInfo,0);

	yo2 = Info_ValueForKey(configstring,"ss2");
//	Com_Printf("saber1 : %s\n",yo2);
	if(yo2[0] != ':')
	{
		CG_ParseScriptedSaber(":0,255,255:500:0,0,255:500",&newInfo,1);
	}
	else
		CG_ParseScriptedSaber(yo2,&newInfo,1);
//[/RGBSabers]

	// team task
	v = Info_ValueForKey( configstring, "tt" );
	newInfo.teamTask = atoi(v);

	// team leader
	v = Info_ValueForKey( configstring, "tl" );
	newInfo.teamLeader = atoi(v);

//	v = Info_ValueForKey( configstring, "g_redteam" );
//	Q_strncpyz(newInfo.redTeam, v, MAX_TEAMNAME);

//	v = Info_ValueForKey( configstring, "g_blueteam" );
//	Q_strncpyz(newInfo.blueTeam, v, MAX_TEAMNAME);

	// model
	v = Info_ValueForKey( configstring, "model" );
	if (!*v && BG_IsCooperativeGametype(cgs.gametype) && ci->infoValid && ci->modelName[0])
		v = va("%s/%s", ci->modelName, ci->skinName);
	if ( cg_forceModel.integer && !(BG_IsCooperativeGametype(cgs.gametype) && clientNum == cg.clientNum) ) {
		// forcemodel makes everyone use a single model
		// to prevent load hitches
		char modelStr[MAX_QPATH];
		char *skin;

		trap_Cvar_VariableStringBuffer( "model", modelStr, sizeof( modelStr ) );
		if ( ( skin = strchr( modelStr, '/' ) ) == NULL) {
			skin = "default";
		} else {
			*skin++ = 0;
		}
		Q_strncpyz( newInfo.skinName, skin, sizeof( newInfo.skinName ) );
		Q_strncpyz( newInfo.modelName, modelStr, sizeof( newInfo.modelName ) );

		if ( BG_IsTeamGametype(cgs.gametype) ) {
			// keep skin name
			slash = strchr( v, '/' );
			if ( slash ) {
				Q_strncpyz( newInfo.skinName, slash + 1, sizeof( newInfo.skinName ) );
			}
		}
	} else {
		Q_strncpyz( newInfo.modelName, v, sizeof( newInfo.modelName ) );

		slash = strchr( newInfo.modelName, '/' );
		if ( !slash ) {
			// modelName didn not include a skin name
			Q_strncpyz( newInfo.skinName, "default", sizeof( newInfo.skinName ) );
		} else {
			Q_strncpyz( newInfo.skinName, slash + 1, sizeof( newInfo.skinName ) );
			// truncate modelName
			*slash = 0;
		}
	}

	if (cgs.gametype == GT_SIEGE)
	{ //entries only sent in siege mode
		//siege desired team
		v = Info_ValueForKey( configstring, "sdt" );
		if (v && v[0])
		{
            newInfo.siegeDesiredTeam = atoi(v);
		}
		else
		{
			newInfo.siegeDesiredTeam = 0;
		}

		//siege classname
		v = Info_ValueForKey( configstring, "siegeclass" );
		newInfo.siegeIndex = -1;

		if (v)
		{
			siegeClass_t *siegeClass = BG_SiegeFindClassByName(v);

			if (siegeClass)
			{ //See if this class forces a model, if so, then use it. Same for skin.
				newInfo.siegeIndex = BG_SiegeFindClassIndexByName(v);

				if (siegeClass->forcedModel[0])
				{
					Q_strncpyz( newInfo.modelName, siegeClass->forcedModel, sizeof( newInfo.modelName ) );
				}

				if (siegeClass->forcedSkin[0])
				{
					Q_strncpyz( newInfo.skinName, siegeClass->forcedSkin, sizeof( newInfo.skinName ) );
				}

				if (siegeClass->hasForcedSaberColor)
				{
					newInfo.icolor1 = siegeClass->forcedSaberColor;

					CG_ColorFromInt( newInfo.icolor1, newInfo.color1 );
				}
				if (siegeClass->hasForcedSaber2Color)
				{
					newInfo.icolor2 = siegeClass->forcedSaber2Color;

					CG_ColorFromInt( newInfo.icolor2, newInfo.color2 );
				}
			}
		}
	}

	saberUpdate[0] = qfalse;
	saberUpdate[1] = qfalse;

	//saber being used
	v = Info_ValueForKey( configstring, "st" );

	if (v && Q_stricmp(v, ci->saberName))
	{
		Q_strncpyz( newInfo.saberName, v, 64 );
		WP_SetSaber(clientNum, newInfo.saber, 0, newInfo.saberName);
		saberUpdate[0] = qtrue;
	}
	else
	{
		Q_strncpyz( newInfo.saberName, ci->saberName, 64 );
		memcpy(&newInfo.saber[0], &ci->saber[0], sizeof(newInfo.saber[0]));
		newInfo.ghoul2Weapons[0] = ci->ghoul2Weapons[0];

		//[VisualWeapons]
		//copy our first ghoul2 holstered saber to the new info file.
		newInfo.ghoul2HolsterWeapons[0] = ci->ghoul2HolsterWeapons[0];
		//[/VisualWeapons]
	}

	v = Info_ValueForKey( configstring, "st2" );

	if (v && Q_stricmp(v, ci->saber2Name))
	{
		Q_strncpyz( newInfo.saber2Name, v, 64 );
		WP_SetSaber(clientNum, newInfo.saber, 1, newInfo.saber2Name);
		saberUpdate[1] = qtrue;
	}
	else
	{
		Q_strncpyz( newInfo.saber2Name, ci->saber2Name, 64 );
		memcpy(&newInfo.saber[1], &ci->saber[1], sizeof(newInfo.saber[1]));
		newInfo.ghoul2Weapons[1] = ci->ghoul2Weapons[1];

		//[VisualWeapons]
		//copy our first ghoul2 holstered saber to the new info file.
		newInfo.ghoul2HolsterWeapons[1] = ci->ghoul2HolsterWeapons[1];
		//[/VisualWeapons]
	}

	if (saberUpdate[0] || saberUpdate[1])
	{
		int j = 0;

		while (j < MAX_SABERS)
		{
			if (saberUpdate[j])
			{
				if (newInfo.saber[j].model[0])
				{
					if (oldG2Weapons[j])
					{ //free the old instance(s)
						trap_G2API_CleanGhoul2Models(&oldG2Weapons[j]);
						oldG2Weapons[j] = 0;
					}

					//[VisualWeapons]
					//racc - delete the old holstered saber instance since we have a new saber to load.
					if (oldG2HolsteredWeapons[j])
					{ //free the old instance(s)
						trap_G2API_CleanGhoul2Models(&oldG2HolsteredWeapons[j]);
						oldG2HolsteredWeapons[j] = 0;
					}
					//[/VisualWeapons]

					CG_InitG2SaberData(j, &newInfo);
				}
				else
				{
					if (oldG2Weapons[j])
					{ //free the old instance(s)
						trap_G2API_CleanGhoul2Models(&oldG2Weapons[j]);
						oldG2Weapons[j] = 0;
					}

					//[VisualWeapons]
					//racc - delete the old holstered saber instance since we don't have this saber anymore.
					if (oldG2HolsteredWeapons[j])
					{ //free the old instance(s)
						trap_G2API_CleanGhoul2Models(&oldG2HolsteredWeapons[j]);
						oldG2HolsteredWeapons[j] = 0;
					}
					//[/VisualWeapons]
				}

				cg_entities[clientNum].weapon = 0;
				cg_entities[clientNum].ghoul2weapon = NULL; //force a refresh
			}
			j++;
		}
	}

	//Check for any sabers that didn't get set again, if they didn't, then reassign the pointers for the new ci
	k = 0;
	while (k < MAX_SABERS)
	{
		if (oldG2Weapons[k])
		{
			newInfo.ghoul2Weapons[k] = oldG2Weapons[k];
			//[VisualWeapons]
			newInfo.ghoul2HolsterWeapons[k] = oldG2HolsteredWeapons[k];
			//[/VisualWeapons]
		}
		k++;
	}

	//duel team
	v = Info_ValueForKey( configstring, "dt" );

	if (v)
	{
		newInfo.duelTeam = atoi(v);
	}
	else
	{
		newInfo.duelTeam = 0;
	}

	// force powers
	v = Info_ValueForKey( configstring, "forcepowers" );
	Q_strncpyz( newInfo.forcePowers, v, sizeof( newInfo.forcePowers ) );

	if (BG_IsTeamGametype(cgs.gametype) && cgs.gametype != GT_SINGLEPLAYER && !cgs.jediVmerc && cgs.gametype != GT_SIEGE )
	{ //We won't force colors for siege.
		BG_ValidateSkinForTeam( newInfo.modelName, newInfo.skinName, newInfo.team, newInfo.colorOverride );
	}
	else
	{
		newInfo.colorOverride[0] = newInfo.colorOverride[1] = newInfo.colorOverride[2] = 0.0f;
	}

	// scan for an existing clientinfo that matches this modelname
	// so we can avoid loading checks if possible
	if ( !CG_ScanForExistingClientInfo( &newInfo, clientNum ) ) {
		// if we are defering loads, just have it pick the first valid
		if (clientNum == cg.clientNum || (cg.snap && cg.snap->ps.clientNum == clientNum))
		{ //rww - don't defer your own client info ever
			int start = trap_Milliseconds();
			CG_LoadClientInfo( &newInfo );
			if (trap_Milliseconds() - start >= 100)
				CG_Printf("OBP character load: %s/%s (%d ms)\n", newInfo.modelName, newInfo.skinName, trap_Milliseconds() - start);
		}
		else if (  cg_deferPlayers.integer && cgs.gametype != GT_SIEGE && !cg_buildScript.integer && !cg.loading ) {
			// keep whatever they had if it won't violate team skins
			CG_SetDeferredClientInfo( &newInfo );
		} else {
			
								 
	  
			CG_LoadClientInfo( &newInfo );
			
								  
	  
		}
	}

	//[TrueView]
	if(cg.snap && cg.snap->ps.clientNum == clientNum)
	{//adjust our True View position for this new model since this model is for this client

		//Set the eye position based on the trueviewmodel.cfg if it has a position for this model.
		CG_AdjustEyePos ( newInfo.modelName );
	}
	//[/TrueView]

	// replace whatever was there with the new one
	newInfo.infoValid = qtrue;
	if (ci->ghoul2Model &&
		ci->ghoul2Model != newInfo.ghoul2Model &&
		trap_G2_HaveWeGhoul2Models(ci->ghoul2Model))
	{ //We must kill this instance before we remove our only pointer to it from the cgame.
	  //Otherwise we will end up with extra instances all over the place, I think.
		trap_G2API_CleanGhoul2Models(&ci->ghoul2Model);
	}
	*ci = newInfo;

	v = Info_ValueForKey( configstring, "wpf" );
	if (clientNum >= 0 && clientNum < MAX_GENTITIES)
	{
		CG_SetWeaponOptionFlagsFromConfigString(clientNum, v);

		v = Info_ValueForKey( configstring, "wdp" );
		CG_SetDualWeaponFlagsFromConfigString(clientNum, v);

		CG_InitWeaponOptionFlagsForClient(&cg_entities[clientNum]);
	}

	// Only this slot changed.  Invalidating every client here made one joining bot
	// rebuild all active/holstered weapons, producing O(clients^2) Ghoul2 churn
	// and cross-client weapon corruption during 50-64 client roster creation.
	if (oldGhoul2 != ci->ghoul2Model || saberUpdate[0] || saberUpdate[1])
		CG_InvalidateHolsteredWeaponModelsForClient(clientNum);

	if (clientNum != -1 && oldGhoul2 != ci->ghoul2Model)
	{ //don't want it using an invalid pointer to share
		trap_G2API_ClearAttachedInstance(clientNum);
	}

	// Check if the ghoul2 model changed in any way.  This is safer than assuming we have a legal cent shile loading info.
	if (clientNum >= 0 && clientNum < MAX_CLIENTS) // Ensure clientNum is within valid bounds
	{
		if (entitiesInitialized && ci->ghoul2Model && (oldGhoul2 != ci->ghoul2Model))
		{
			// Copy the new ghoul2 model to the centity.
			animation_t* anim;
			centity_t* cent = &cg_entities[clientNum];

			anim = &bgHumanoidAnimations[(cg_entities[clientNum].currentState.legsAnim)];

			if (anim && (cent->currentState.legsAnim < OBP_JK2_FIRST_ANIM || anim->numFrames > 0))
			{
				int flags = BONE_ANIM_OVERRIDE_FREEZE;
				int firstFrame = anim->firstFrame;
				int setFrame = -1;
				float animSpeed = 50.0f / anim->frameLerp;

				if (anim->loopFrames != -1)
				{
					flags = BONE_ANIM_OVERRIDE_LOOP;
				}

				if (cent->pe.legs.frame >= anim->firstFrame && cent->pe.legs.frame <= (anim->firstFrame + anim->numFrames))
				{
					setFrame = cent->pe.legs.frame;
				}

				//rww - Set the animation again because it just got reset due to the model change
				trap_G2API_SetBoneAnim(ci->ghoul2Model, 0, "model_root", firstFrame, anim->firstFrame + anim->numFrames, flags, animSpeed, cg.time, setFrame, 150);

				cg_entities[clientNum].currentState.legsAnim = 0;
			}

			anim = &bgHumanoidAnimations[(cg_entities[clientNum].currentState.torsoAnim)];

			if (anim && (cent->currentState.torsoAnim < OBP_JK2_FIRST_ANIM || anim->numFrames > 0))
			{
				int flags = BONE_ANIM_OVERRIDE_FREEZE;
				int firstFrame = anim->firstFrame;
				int setFrame = -1;
				float animSpeed = 50.0f / anim->frameLerp;

				if (anim->loopFrames != -1)
				{
					flags = BONE_ANIM_OVERRIDE_LOOP;
				}

				if (cent->pe.torso.frame >= anim->firstFrame && cent->pe.torso.frame <= (anim->firstFrame + anim->numFrames))
				{
					setFrame = cent->pe.torso.frame;
				}

				//rww - Set the animation again because it just got reset due to the model change
				trap_G2API_SetBoneAnim(ci->ghoul2Model, 0, "lower_lumbar", firstFrame, anim->firstFrame + anim->numFrames, flags, animSpeed, cg.time, setFrame, 150);

				cg_entities[clientNum].currentState.torsoAnim = 0;
			}

			if (cg_entities[clientNum].ghoul2 && trap_G2_HaveWeGhoul2Models(cg_entities[clientNum].ghoul2))
			{
				trap_G2API_CleanGhoul2Models(&cg_entities[clientNum].ghoul2);
			}
			trap_G2API_DuplicateGhoul2Instance(ci->ghoul2Model, &cg_entities[clientNum].ghoul2);

			if (clientNum != -1)
			{
				// Attach the instance to this entity num so we can make use of client-server
				// shared operations if possible.
				trap_G2API_AttachInstanceToEntNum(cg_entities[clientNum].ghoul2, clientNum, qfalse);
			}

			if (trap_G2API_AddBolt(cg_entities[clientNum].ghoul2, 0, "face") == -1)
			{ // Check now to see if we have this bone for setting anims and such
				cg_entities[clientNum].noFace = qtrue;
			}

			cg_entities[clientNum].localAnimIndex = CG_G2SkelForModel(cg_entities[clientNum].ghoul2);

			// [ANIMEVENTS]
			cg_entities[clientNum].eventAnimIndex = CG_ParseAnimationEvtFile(va("models/players/%s/", ci->modelName), cg_entities[clientNum].localAnimIndex, cgNumAnimEvents);
			// [/ANIMEVENTS]

			if (cg_entities[clientNum].currentState.number != cg.predictedPlayerState.clientNum &&
				cg_entities[clientNum].currentState.weapon == WP_SABER)
			{
				cg_entities[clientNum].weapon = cg_entities[clientNum].currentState.weapon;
				if (cg_entities[clientNum].ghoul2 && ci->ghoul2Model)
				{
					CG_CopyG2WeaponInstance(&cg_entities[clientNum], cg_entities[clientNum].currentState.weapon, cg_entities[clientNum].ghoul2);
					cg_entities[clientNum].ghoul2weapon = CG_G2WeaponInstance(&cg_entities[clientNum], cg_entities[clientNum].currentState.weapon);

					// [DualPistols]
					if ((cg_entities[clientNum].currentState.eFlags & EF_DUAL_WEAPONS) &&
						(cg_entities[clientNum].currentState.weapon == WP_BRYAR_PISTOL))
					{
						cg_entities[clientNum].ghoul2weapon2 = CG_G2WeaponInstance2(&cg_entities[clientNum], cg_entities[clientNum].currentState.weapon);
					}
					else if ((cg_entities[clientNum].currentState.eFlags & EF_DUAL_WEAPONS) &&
						(cg_entities[clientNum].currentState.weapon == WP_BRYAR_OLD))
					{
						cg_entities[clientNum].ghoul2weapon2 = CG_G2WeaponInstance2(&cg_entities[clientNum], cg_entities[clientNum].currentState.weapon);
					}
					else if ((cg_entities[clientNum].currentState.eFlags & EF_DUAL_WEAPONS) &&
						(cg_entities[clientNum].currentState.weapon == WP_STUN_BATON))
					{
						cg_entities[clientNum].ghoul2weapon2 = CG_G2WeaponInstance2(&cg_entities[clientNum], cg_entities[clientNum].currentState.weapon);
					}
					else
					{
						cg_entities[clientNum].ghoul2weapon2 = NULL;
					}
					// [/DualPistols]
				}

				if (!cg_entities[clientNum].currentState.saberHolstered)
				{ // If not holstered set length and desired length for both blades to full right now.
					int j;
					BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
					BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);

					i = 0;
					while (i < MAX_SABERS)
					{
						j = 0;
						while (j < ci->saber[i].numBlades)
						{
							ci->saber[i].blade[j].length = ci->saber[i].blade[j].lengthMax;
							j++;
						}
						i++;
					}
				}
			}
		}
	}
}


qboolean cgQueueLoad = qfalse;
/*
======================
CG_ActualLoadDeferredPlayers

Called at the beginning of CG_Player if cgQueueLoad is set.
======================
*/
void CG_ActualLoadDeferredPlayers( void )
{
	int i;
	clientInfo_t *ci;

	/* Loading dozens of unique Ghoul2/player models in one render frame causes a
	   visible freeze.  Load one deferred client at a time and re-arm the queue
	   while more remain; CG_DrawActiveFrame will continue on following frames. */
	for ( i = 0, ci = cgs.clientinfo ; i < cgs.maxclients ; i++, ci++ ) {
		if ( ci->infoValid && ci->deferred ) {
			CG_LoadClientInfo( ci );
			break;
		}
	}

	for ( i = 0, ci = cgs.clientinfo ; i < cgs.maxclients ; i++, ci++ ) {
		if ( ci->infoValid && ci->deferred ) {
			cgQueueLoad = qtrue;
			break;
		}
	}
}

/*
======================
CG_LoadDeferredPlayers

Called each frame when a player is dead
and the scoreboard is up
so deferred players can be loaded
======================
*/
void CG_LoadDeferredPlayers( void ) {
	cgQueueLoad = qtrue;
}

/*
=============================================================================

PLAYER ANIMATION

=============================================================================
*/

#define	FOOTSTEP_DISTANCE	32
static void _PlayerFootStep( const vec3_t origin, 
								const float orientation, 
								const float radius, 
								centity_t *const cent, footstepType_t footStepType ) 
{
	vec3_t		end, mins = {-7, -7, 0}, maxs = {7, 7, 2};
	trace_t		trace;
	footstep_t	soundType = FOOTSTEP_TOTAL;
	qboolean	bMark = qfalse;
	qhandle_t footMarkShader;
	int			effectID = -1;
	//float		alpha;

	// send a trace down from the player to the ground
	VectorCopy( origin, end );
	end[2] -= FOOTSTEP_DISTANCE;

	trap_CM_BoxTrace( &trace, origin, end, mins, maxs, 0, MASK_PLAYERSOLID );

	// no shadow if too high
	if ( trace.fraction >= 1.0f ) 
	{
		return;
	}

	//check for foot-steppable surface flag
	switch( trace.surfaceFlags & MATERIAL_MASK )
	{
		case MATERIAL_MUD:
			bMark = qtrue;
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_MUDRUN;
			} else {
				soundType = FOOTSTEP_MUDWALK;
			}
			effectID = cgs.effects.footstepMud;
			break;
		case MATERIAL_DIRT:			
			bMark = qtrue;
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_DIRTRUN;
			} else {
				soundType = FOOTSTEP_DIRTWALK;
			}
			effectID = cgs.effects.footstepSand;
			break;
		case MATERIAL_SAND:			
			bMark = qtrue;
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_SANDRUN;
			} else {
				soundType = FOOTSTEP_SANDWALK;
			}
			effectID = cgs.effects.footstepSand;
			break;
		case MATERIAL_SNOW:			
			bMark = qtrue;
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_SNOWRUN;
			} else {
				soundType = FOOTSTEP_SNOWWALK;
			}
			effectID = cgs.effects.footstepSnow;
			break;
		case MATERIAL_SHORTGRASS:		
		case MATERIAL_LONGGRASS:		
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_GRASSRUN;
			} else {
				soundType = FOOTSTEP_GRASSWALK;
			}
			break;
		case MATERIAL_SOLIDMETAL:		
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_METALRUN;
			} else {
				soundType = FOOTSTEP_METALWALK;
			}
			break;
		case MATERIAL_HOLLOWMETAL:	
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_PIPERUN;
			} else {
				soundType = FOOTSTEP_PIPEWALK;
			}
			break;
		case MATERIAL_GRAVEL:
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_GRAVELRUN;
			} else {
				soundType = FOOTSTEP_GRAVELWALK;
			}
			effectID = cgs.effects.footstepGravel;
			break;
		case MATERIAL_CARPET:
		case MATERIAL_FABRIC:
		case MATERIAL_CANVAS:
		case MATERIAL_RUBBER:
		case MATERIAL_PLASTIC:
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_RUGRUN;
			} else {
				soundType = FOOTSTEP_RUGWALK;
			}
			break;
		case MATERIAL_SOLIDWOOD:
		case MATERIAL_HOLLOWWOOD:
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_WOODRUN;
			} else {
				soundType = FOOTSTEP_WOODWALK;
			}
			break;

		default:
		//fall through
		case MATERIAL_GLASS:
		case MATERIAL_WATER:
		case MATERIAL_FLESH:
		case MATERIAL_BPGLASS:
		case MATERIAL_DRYLEAVES:
		case MATERIAL_GREENLEAVES:
		case MATERIAL_TILES:		
		case MATERIAL_PLASTER:
		case MATERIAL_SHATTERGLASS:
		case MATERIAL_ARMOR:
		case MATERIAL_COMPUTER:

		case MATERIAL_CONCRETE:		
		case MATERIAL_ROCK:			
		case MATERIAL_ICE:			
		case MATERIAL_MARBLE:			
			if ( footStepType == FOOTSTEP_HEAVY_R || footStepType == FOOTSTEP_HEAVY_L) {
				soundType = FOOTSTEP_STONERUN;
			} else {
				soundType = FOOTSTEP_STONEWALK;
			}
			break;
	}
	if (soundType < FOOTSTEP_TOTAL) 
	{
	 	trap_S_StartSound( NULL, cent->currentState.clientNum, CHAN_BODY, cgs.media.footsteps[soundType][rand()&3] );
	}

	if ( cg_footsteps.integer < 4 )
	{//debugging - 4 always does footstep effect
		if ( cg_footsteps.integer < 2 )	//1 for sounds, 2 for effects, 3 for marks
		{
			return;
		}
	}

	if ( effectID != -1 )
	{
		trap_FX_PlayEffectID( effectID, trace.endpos, trace.plane.normal, -1, -1 );
	}

	if ( cg_footsteps.integer < 4 )
	{//debugging - 4 always does footstep effect
		if ( !bMark || cg_footsteps.integer < 3 )	//1 for sounds, 2 for effects, 3 for marks
		{
			return;
		}
	}

	switch ( footStepType )
	{
	case FOOTSTEP_HEAVY_R:
		footMarkShader = cgs.media.fshrMarkShader;
		break;
	case FOOTSTEP_HEAVY_L:
		footMarkShader = cgs.media.fshlMarkShader;
		break;
	case FOOTSTEP_R:
		footMarkShader = cgs.media.fsrMarkShader;
		break;
	default:
	case FOOTSTEP_L:
		footMarkShader = cgs.media.fslMarkShader;
		break;
	}

	// fade the shadow out with height
//	alpha = 1.0 - trace.fraction;

	// add the mark as a temporary, so it goes directly to the renderer
	// without taking a spot in the cg_marks array
	if (trace.plane.normal[0] || trace.plane.normal[1] || trace.plane.normal[2])
	{
		CG_ImpactMark( footMarkShader, trace.endpos, trace.plane.normal, 
			orientation, 1,1,1, 1.0f, qfalse, radius, qfalse );
	}
}

static void CG_PlayerFootsteps( centity_t *cent, footstepType_t footStepType )
{
	if ( !cg_footsteps.integer ) 
	{
		return;
	}

	//FIXME: make this a feature of NPCs in the NPCs.cfg? Specify a footstep shader, if any?
	if ( cent->currentState.NPC_class != CLASS_ATST
		&& cent->currentState.NPC_class != CLASS_CLAW
		&& cent->currentState.NPC_class != CLASS_FISH
		&& cent->currentState.NPC_class != CLASS_FLIER2
		&& cent->currentState.NPC_class != CLASS_GLIDER
		&& cent->currentState.NPC_class != CLASS_INTERROGATOR
		&& cent->currentState.NPC_class != CLASS_MURJJ
		&& cent->currentState.NPC_class != CLASS_PROBE
		&& cent->currentState.NPC_class != CLASS_R2D2
		&& cent->currentState.NPC_class != CLASS_R5D2
		&& cent->currentState.NPC_class != CLASS_REMOTE
		&& cent->currentState.NPC_class != CLASS_SEEKER
		&& cent->currentState.NPC_class != CLASS_SENTRY
		&& cent->currentState.NPC_class != CLASS_SWAMP )
	{
		mdxaBone_t	boltMatrix;
		vec3_t tempAngles, sideOrigin;
		int footBolt = -1;

		tempAngles[PITCH]	= 0;
		tempAngles[YAW]		= cent->pe.legs.yawAngle;
		tempAngles[ROLL]	= 0;

		switch ( footStepType )
		{
		case FOOTSTEP_R:
		case FOOTSTEP_HEAVY_R:
			footBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_leg_foot");//cent->gent->footRBolt;
			break;
		case FOOTSTEP_L:
		case FOOTSTEP_HEAVY_L:
		default:
			footBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_leg_foot");//cent->gent->footLBolt;
			break;
		}


		//FIXME: get yaw orientation of the foot and use on decal
		if ( footBolt == -1 || !trap_G2API_GetBoltMatrix( cent->ghoul2, 0, footBolt, &boltMatrix, tempAngles, cent->lerpOrigin,
				cg.time, cgs.gameModels, cent->modelScale) )
			return;
		BG_GiveMeVectorFromMatrix( &boltMatrix, ORIGIN, sideOrigin );
		sideOrigin[2] += 15;	//fudge up a bit for coplanar
		_PlayerFootStep( sideOrigin, cent->pe.legs.yawAngle, 6, cent, footStepType );
	}
}

void CG_PlayerAnimEventDo( centity_t *cent, animevent_t *animEvent )
{
	soundChannel_t channel = CHAN_AUTO;
	clientInfo_t *client = NULL;
	qhandle_t swingSound = 0;
	qhandle_t spinSound = 0;

	if ( !cent || !animEvent )
	{
		return;
	}

	switch ( animEvent->eventType )
	{
	case AEV_SOUNDCHAN:
	//[AMBIENTEV]
	case AEV_AMBIENT:
		channel = (soundChannel_t)animEvent->eventData[AED_SOUNDCHANNEL];
	case AEV_SOUND:
		{	// are there variations on the sound?
			if ( animEvent->eventData[AED_SOUNDINDEX_START] == 0 && animEvent->stringData != NULL ) // 74145: fix crash with BOTH_KYLE_MISS
					 
			{
				const int n = Q_irand( animEvent->eventData[AED_CSOUND_RANDSTART], (animEvent->eventData[AED_CSOUND_RANDSTART]+animEvent->eventData[AED_SOUND_NUMRANDOMSNDS]) );
				trap_S_StartSound( NULL, cent->currentState.number, channel, CG_CustomSound(cent->currentState.number, va(animEvent->stringData, n)) );
			}
			else
			{
				const int holdSnd = animEvent->eventData[ AED_SOUNDINDEX_START+Q_irand( 0, animEvent->eventData[AED_SOUND_NUMRANDOMSNDS] ) ];
				if ( holdSnd > 0 )
				{
					trap_S_StartSound( NULL, cent->currentState.number, channel, holdSnd );
				}
	//[/AMBIENTEV]
			}
		}
		break;
	case AEV_SABER_SWING:
		if (cent->currentState.eType == ET_NPC)
		{
			client = cent->npcClient;
			assert(client);
		}
		else
		{
			client = &cgs.clientinfo[cent->currentState.clientNum];
		}
		if ( client && client->infoValid && client->saber[animEvent->eventData[AED_SABER_SWING_SABERNUM]].swingSound[0] )
		{//custom swing sound
			swingSound = client->saber[0].swingSound[Q_irand(0,2)];
		}
		else
		{
			int		randomSwing = 1;
			switch ( animEvent->eventData[AED_SABER_SWING_TYPE] )
			{
			default:
			case 0://SWING_FAST
				randomSwing = Q_irand( 1, 3 );
				break;
			case 1://SWING_MEDIUM
				randomSwing = Q_irand( 4, 6 );
				break;
			case 2://SWING_STRONG
				randomSwing = Q_irand( 7, 9 );
				break;
			}
			swingSound = trap_S_RegisterSound(va("sound/weapons/saber/saberhup%i.wav", randomSwing));
		}
		trap_S_StartSound(cent->currentState.pos.trBase, cent->currentState.number, CHAN_AUTO, swingSound );
		break;
	case AEV_SABER_SPIN:
		if (cent->currentState.eType == ET_NPC)
		{
			client = cent->npcClient;
			assert(client);
		}
		else
		{
			client = &cgs.clientinfo[cent->currentState.clientNum];
		}
		if ( client 
			&& client->infoValid 
			&& client->saber[AED_SABER_SPIN_SABERNUM].spinSound )
		{//use override
			spinSound = client->saber[AED_SABER_SPIN_SABERNUM].spinSound;
		}
		else
		{
			switch ( animEvent->eventData[AED_SABER_SPIN_TYPE] )
			{
			case 0://saberspinoff
				spinSound = trap_S_RegisterSound( "sound/weapons/saber/saberspinoff.wav" );
				break;
			case 1://saberspin
				spinSound = trap_S_RegisterSound( "sound/weapons/saber/saberspin.wav" );
				break;
			case 2://saberspin1
				spinSound = trap_S_RegisterSound( "sound/weapons/saber/saberspin1.wav" );
				break;
			case 3://saberspin2
				spinSound = trap_S_RegisterSound( "sound/weapons/saber/saberspin2.wav" );
				break;
			case 4://saberspin3
				spinSound = trap_S_RegisterSound( "sound/weapons/saber/saberspin3.wav" );
				break;
			default://random saberspin1-3
				spinSound = trap_S_RegisterSound( va( "sound/weapons/saber/saberspin%d.wav", Q_irand(1,3)) );
				break;
			}
		}
		if ( spinSound )
		{
			trap_S_StartSound( NULL, cent->currentState.clientNum, CHAN_AUTO, spinSound );
		}
		break;
	case AEV_FOOTSTEP:
		CG_PlayerFootsteps( cent, (footstepType_t)animEvent->eventData[AED_FOOTSTEP_TYPE] );
		break;
	case AEV_EFFECT:
	{
#if 0 //SP method
		//add bolt, play effect
		if ( animEvent->stringData != NULL && cent && cent->gent && cent->gent->ghoul2.size() )
		{//have a bolt name we want to use
			animEvent->eventData[AED_BOLTINDEX] = gi.G2API_AddBolt( &cent->gent->ghoul2[cent->gent->playerModel], animEvent->stringData );
			animEvent->stringData = NULL;//so we don't try to do this again
		}
		if ( animEvent->eventData[AED_BOLTINDEX] != -1 )
		{//have a bolt we want to play the effect on
			G_PlayEffect( animEvent->eventData[AED_EFFECTINDEX], cent->gent->playerModel, animEvent->eventData[AED_BOLTINDEX], cent->currentState.clientNum );
		}
		else
		{//play at origin?  FIXME: maybe allow a fwd/rt/up offset?
			theFxScheduler.PlayEffect( animEvent->eventData[AED_EFFECTINDEX], cent->lerpOrigin, qfalse );
		}
#else //my method
		/* OBP R71: animation-event definitions are shared by all entities that
		 * use this animation file.  A bolt/model index is specific to one
		 * entity's current Ghoul2 vector, so never cache it back into animEvent.
		 * Weapon submodels can be rebuilt independently when many clients change
		 * options/models, making a previously cached model index stale. */
		int effectModelIndex = 0;
		int effectBoltIndex = -1;
		qboolean matrixValid = qfalse;

		if (animEvent->stringData && animEvent->stringData[0] && cent && cent->ghoul2)
		{
			if (Q_stricmpn("*blade", animEvent->stringData, 6) == 0 ||
				Q_stricmp("*flash", animEvent->stringData) == 0)
			{
				if (trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 1))
				{
					effectBoltIndex = trap_G2API_AddBolt(cent->ghoul2, 1, animEvent->stringData);
					if (effectBoltIndex != -1)
					{
						effectModelIndex = 1;
					}
				}

				if (effectBoltIndex == -1 && trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 0))
				{
					effectModelIndex = 0;
					effectBoltIndex = trap_G2API_AddBolt(cent->ghoul2, 0, animEvent->stringData);
				}
			}
			else if (trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 0))
			{
				effectBoltIndex = trap_G2API_AddBolt(cent->ghoul2, 0, animEvent->stringData);
			}
		}

		if (effectBoltIndex != -1 && cent && cent->ghoul2 &&
			trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), effectModelIndex))
		{
			vec3_t lAngles;
			vec3_t bPoint, bAngle;
			mdxaBone_t matrix;

			VectorSet(lAngles, 0, cent->lerpAngles[YAW], 0);
			matrixValid = trap_G2API_GetBoltMatrix(cent->ghoul2, effectModelIndex, effectBoltIndex, &matrix, lAngles,
				cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
			if (matrixValid)
			{
				BG_GiveMeVectorFromMatrix(&matrix, ORIGIN, bPoint);
				VectorSet(bAngle, 0, 1, 0);
				trap_FX_PlayEffectID(animEvent->eventData[AED_EFFECTINDEX], bPoint, bAngle, -1, -1);
			}
		}

		if (!matrixValid && cent->currentState.NPC_class != CLASS_VEHICLE)
		{
			vec3_t bAngle;
			VectorSet(bAngle, 0, 1, 0);
			trap_FX_PlayEffectID(animEvent->eventData[AED_EFFECTINDEX], cent->lerpOrigin, bAngle, -1, -1);
		}
#endif
		break;
	}
	//Would have to keep track of this on server to for these, it's not worth it.
	case AEV_FIRE:
		if (cent && cent->currentState.weapon != WP_SABER)
		{ // 74145: Just trigger muzzle flash for now, seems to only be used for t1_sour.
			cent->muzzleFlashTime = cg.time;
			cent->muzzleEffectTime[0] = cent->muzzleEffectTime[1] = -1;
		}
		break;		
	case AEV_MOVE:
		// 74145: Seems to not be used in JKA SP.										   
		break;
		/*
	case AEV_FIRE:
		//add fire event
		if ( animEvent->eventData[AED_FIRE_ALT] )
		{
			G_AddEvent( cent->gent, EV_ALT_FIRE, 0 );
		}
		else
		{
			G_AddEvent( cent->gent, EV_FIRE_WEAPON, 0 );
		}
		break;
	case AEV_MOVE:
		//make him jump
		if ( cent && cent->gent && cent->gent->client )
		{
			if ( cent->gent->client->ps.groundEntityNum != ENTITYNUM_NONE )
			{//on something
				vec3_t	fwd, rt, up, angles = {0, cent->gent->client->ps.viewangles[YAW], 0};
				AngleVectors( angles, fwd, rt, up );
				//FIXME: set or add to velocity?
				VectorScale( fwd, animEvent->eventData[AED_MOVE_FWD], cent->gent->client->ps.velocity );
				VectorMA( cent->gent->client->ps.velocity, animEvent->eventData[AED_MOVE_RT], rt, cent->gent->client->ps.velocity );
				VectorMA( cent->gent->client->ps.velocity, animEvent->eventData[AED_MOVE_UP], up, cent->gent->client->ps.velocity );
				
				if ( animEvent->eventData[AED_MOVE_UP] > 0 )
				{//a jump
					cent->gent->client->ps.pm_flags |= PMF_JUMPING;

					G_AddEvent( cent->gent, EV_JUMP, 0 );
					//FIXME: if have force jump, do this?  or specify sound in the event data?
					//cent->gent->client->ps.forceJumpZStart = cent->gent->client->ps.origin[2];//so we don't take damage if we land at same height
					//G_SoundOnEnt( cent->gent, CHAN_BODY, "sound/weapons/force/jump.wav" );
				}
			}
		}
		break;
		*/
	default:
		return;
		break;
	}
}

/*
void CG_PlayerAnimEvents( int animFileIndex, int eventFileIndex, qboolean torso, int oldFrame, int frame, const vec3_t org, int entNum )

play any keyframed sounds - only when start a new frame
This func is called once for legs and once for torso
*/
void CG_PlayerAnimEvents( int animFileIndex, int eventFileIndex, qboolean torso, int oldFrame, int frame, int entNum )
{
	int		i;
	int		firstFrame = 0, lastFrame = 0;
	qboolean	doEvent = qfalse, inSameAnim = qfalse, loopAnim = qfalse, match = qfalse, animBackward = qfalse;
	animevent_t *animEvents = NULL;
	

	if ( torso )
	{
		//[ANIMEVENTS]
		animEvents = cgAllEvents[eventFileIndex].torsoAnimEvents;
		//animEvents = bgAllEvents[eventFileIndex].torsoAnimEvents;
		//[/ANIMEVENTS]
	}
	else
	{
		//[ANIMEVENTS]
		animEvents = cgAllEvents[eventFileIndex].legsAnimEvents;
		//animEvents = bgAllEvents[eventFileIndex].legsAnimEvents;
		//[/ANIMEVENTS]
	}
	if ( fabs((float)(oldFrame-frame)) > 1 )
	{//given a range, see if keyFrame falls in that range
		int oldAnim, anim;
		if ( torso )
		{
			/*
			if ( cg_reliableAnimSounds.integer > 1 )
			{//more precise, slower
				oldAnim = PM_TorsoAnimForFrame( &g_entities[entNum], oldFrame );
				anim = PM_TorsoAnimForFrame( &g_entities[entNum], frame );
			}
			else
			*/
			{//less precise, but faster
				oldAnim = cg_entities[entNum].currentState.torsoAnim;
				anim = cg_entities[entNum].nextState.torsoAnim;
			}
		}
		else
		{
			/*
			if ( cg_reliableAnimSounds.integer > 1 )
			{//more precise, slower
				oldAnim = PM_LegsAnimForFrame( &g_entities[entNum], oldFrame );
				anim = PM_TorsoAnimForFrame( &g_entities[entNum], frame );
			}
			else
			*/
			{//less precise, but faster
				oldAnim = cg_entities[entNum].currentState.legsAnim;
				anim = cg_entities[entNum].nextState.legsAnim;
			}
		}
		if ( anim != oldAnim )
		{//not in same anim
			inSameAnim = qfalse;
			//FIXME: we *could* see if the oldFrame was *just about* to play the keyframed sound...
		}
		else
		{//still in same anim, check for looping anim
			animation_t *animation;

			inSameAnim = qtrue;
			animation = &bgAllAnims[animFileIndex].anims[anim];
			animBackward = (animation->frameLerp<0);
			if ( animation->loopFrames != -1 )
			{//a looping anim!
				loopAnim = qtrue;
				firstFrame = animation->firstFrame;
				lastFrame = animation->firstFrame+animation->numFrames;
			}
		}
	}

	// Check for anim sound
	for (i=0;i<MAX_ANIM_EVENTS;++i)
	{
		if ( animEvents[i].eventType == AEV_NONE )	// No event, end of list
		{
			break;
		}


		match = qfalse;
		if ( animEvents[i].keyFrame == frame )
		{//exact match
			match = qtrue;
		}
		else if ( fabs((float)(oldFrame-frame)) > 1 /*&& cg_reliableAnimSounds.integer*/ )
		{//given a range, see if keyFrame falls in that range
			if ( inSameAnim )
			{//if changed anims altogether, sorry, the sound is lost
				if ( fabs((float)(oldFrame-animEvents[i].keyFrame)) <= 3
					 || fabs((float)(frame-animEvents[i].keyFrame)) <= 3 )
				{//must be at least close to the keyframe
					if ( animBackward )
					{//animation plays backwards
						if ( oldFrame > animEvents[i].keyFrame && frame < animEvents[i].keyFrame )
						{//old to new passed through keyframe
							match = qtrue;
						}
						else if ( loopAnim )
						{//hmm, didn't pass through it linearally, see if we looped
							if ( animEvents[i].keyFrame >= firstFrame && animEvents[i].keyFrame < lastFrame )
							{//keyframe is in this anim
								if ( oldFrame > animEvents[i].keyFrame 
									&& frame > oldFrame )
								{//old to new passed through keyframe
									match = qtrue;
								}
							}
						}
					}
					else
					{//anim plays forwards
						if ( oldFrame < animEvents[i].keyFrame && frame > animEvents[i].keyFrame )
						{//old to new passed through keyframe
							match = qtrue;
						}
						else if ( loopAnim )
						{//hmm, didn't pass through it linearally, see if we looped
							if ( animEvents[i].keyFrame >= firstFrame && animEvents[i].keyFrame < lastFrame )
							{//keyframe is in this anim
								if ( oldFrame < animEvents[i].keyFrame 
									&& frame < oldFrame )
								{//old to new passed through keyframe
									match = qtrue;
								}
							}
						}
					}
				}
			}
		}
		if ( match )
		{
			switch ( animEvents[i].eventType )
			{
			case AEV_SOUND:
			case AEV_SOUNDCHAN:
				// Determine probability of playing sound
				if (!animEvents[i].eventData[AED_SOUND_PROBABILITY])	// 100% 
				{
					doEvent = qtrue;
				}
				else if (animEvents[i].eventData[AED_SOUND_PROBABILITY] > Q_irand(0, 99) )
				{
					doEvent = qtrue;
				}
				break;
			case AEV_SABER_SWING:
				// Determine probability of playing sound
				if (!animEvents[i].eventData[AED_SABER_SWING_PROBABILITY])	// 100% 
				{
					doEvent = qtrue;
				}
				else if (animEvents[i].eventData[AED_SABER_SWING_PROBABILITY] > Q_irand(0, 99) )
				{
					doEvent = qtrue;
				}
				break;
			case AEV_SABER_SPIN:
				// Determine probability of playing sound
				if (!animEvents[i].eventData[AED_SABER_SPIN_PROBABILITY])	// 100% 
				{
					doEvent = qtrue;
				}
				else if (animEvents[i].eventData[AED_SABER_SPIN_PROBABILITY] > Q_irand(0, 99) )
				{
					doEvent = qtrue;
				}
				break;
			case AEV_FOOTSTEP:
				// Determine probability of playing sound
				if (!animEvents[i].eventData[AED_FOOTSTEP_PROBABILITY])	// 100% 
				{
					doEvent = qtrue;
				}
				else if (animEvents[i].eventData[AED_FOOTSTEP_PROBABILITY] > Q_irand(0, 99) )
				{
					doEvent = qtrue;
				}
				break;
			case AEV_EFFECT:
				// Determine probability of playing sound
				if (!animEvents[i].eventData[AED_EFFECT_PROBABILITY])	// 100% 
				{
					doEvent = qtrue;
				}
				else if (animEvents[i].eventData[AED_EFFECT_PROBABILITY] > Q_irand(0, 99) )
				{
					doEvent = qtrue;
				}
				break;
			case AEV_FIRE:
				// Determine probability of playing sound
				if (!animEvents[i].eventData[AED_FIRE_PROBABILITY])	// 100% 
				{
					doEvent = qtrue;
				}
				else if (animEvents[i].eventData[AED_FIRE_PROBABILITY] > Q_irand(0, 99) )
				{
					doEvent = qtrue;
				}
				break;
			case AEV_MOVE:
				doEvent = qtrue;
				break;
			//[AMBIENTEV]
			case AEV_AMBIENT:
				CG_Printf( "ERROR: CG_PlayerAnimEvents() tried to play a AEV_AMBIENT as a keyframed sound.\n" );
				break;
			//[/AMBIENTEV]
			default:
				//[ANIMEVENTS]
				CG_Printf( "ERROR: No eventType for animevent in CG_PlayerAnimEvents().\n" );
				//[/ANIMEVENTS]
				//doEvent = qfalse;//implicit
				break;
			}
			// do event
			if ( doEvent )
			{
				CG_PlayerAnimEventDo( &cg_entities[entNum], &animEvents[i] );
			}
		}
	}
}

//[AMBIENTEV]
//Checks for and plays Ambient model sounds
void CG_PlayerAmbientEvents ( centity_t *cent )
{
	animevent_t *animEvents = NULL;
	int EventNum;
	
	if(cent->currentState.eFlags & EF_DEAD || (cent->currentState.eType == ET_PLAYER &&
		(cg.predictedPlayerState.pm_type == PM_INTERMISSION || cgs.clientinfo[cent->currentState.clientNum].team == TEAM_SPECTATOR)) )
	{//Shouldn't play ambient sounds when dead; in intermission; or a spectator.
		return;
	}

	//Torso Ambient
	if( cg.time > cent->AmbTorsoTimer  )
	{
		animEvents = cgAllEvents[cent->eventAnimIndex].torsoAnimEvents;
		EventNum = CheckAnimFrameForEventType ( animEvents, 0, AEV_AMBIENT );
		if( EventNum != -1 )
		{//Find the Ambient event.
			if( !animEvents[EventNum].eventData[AED_SOUND_PROBABILITY] || animEvents[EventNum].eventData[AED_SOUND_PROBABILITY] > Q_irand(0, 99) )
			{ 
				CG_PlayerAnimEventDo( cent, &animEvents[EventNum] );
			}

			//Ok, now reset the timer.
			cent->AmbTorsoTimer = cg.time + (animEvents[EventNum].ambtime - animEvents[EventNum].ambrandom) + Q_irand( 0, (animEvents[EventNum].ambrandom + animEvents[EventNum].ambrandom));
		}
	}
	if( cg.time > cent->AmbLegsTimer )
	{
		animEvents = cgAllEvents[cent->eventAnimIndex].legsAnimEvents;
		EventNum = CheckAnimFrameForEventType ( animEvents, 0, AEV_AMBIENT );
		if( EventNum != -1 )
		{//Find the Ambient event.
			if(  !animEvents[EventNum].eventData[AED_SOUND_PROBABILITY] || animEvents[EventNum].eventData[AED_SOUND_PROBABILITY] > Q_irand(0, 99) )
			{ 
				CG_PlayerAnimEventDo( cent, &animEvents[EventNum] );
			}
			//Ok, now reset the timer.
			cent->AmbLegsTimer = cg.time + (animEvents[EventNum].ambtime - animEvents[EventNum].ambrandom) + Q_irand( 0, (animEvents[EventNum].ambrandom + animEvents[EventNum].ambrandom));
		}
	}
}
//[/AMBIENTEV]

void CG_TriggerAnimSounds( centity_t *cent )
{ //this also sets the lerp frames, so I suggest you keep calling it regardless of if you want anim sounds.
	int		curFrame = 0;
	float	currentFrame = 0;
	int		sFileIndex;

	assert(cent->localAnimIndex >= 0);

	sFileIndex = cent->eventAnimIndex;

	if (trap_G2API_GetBoneFrame(cent->ghoul2, "model_root", cg.time, &currentFrame, cgs.gameModels, 0))
	{
		// the above may have failed, not sure what to do about it, current frame will be zero in that case
		curFrame = floor( currentFrame );
	}
	if ( curFrame != cent->pe.legs.frame )
	{
		CG_PlayerAnimEvents( cent->localAnimIndex, sFileIndex, qfalse, cent->pe.legs.frame, curFrame, cent->currentState.number );
	}
	cent->pe.legs.oldFrame = cent->pe.legs.frame;
	cent->pe.legs.frame = curFrame;

	if (cent->noLumbar)
	{ //probably a droid or something.
		cent->pe.torso.oldFrame = cent->pe.legs.oldFrame;
		cent->pe.torso.frame = cent->pe.legs.frame;
		return;
	}

	if (trap_G2API_GetBoneFrame(cent->ghoul2, "lower_lumbar", cg.time, &currentFrame, cgs.gameModels, 0))
	{
		curFrame = floor( currentFrame );
	}
	if ( curFrame != cent->pe.torso.frame )
	{
		CG_PlayerAnimEvents( cent->localAnimIndex, sFileIndex, qtrue, cent->pe.torso.frame, curFrame, cent->currentState.number );
	}
	cent->pe.torso.oldFrame = cent->pe.torso.frame;
	cent->pe.torso.frame = curFrame;	
	cent->pe.torso.backlerp = 1.0f - (currentFrame - (float)curFrame);	

	//[AMBIENTEV]
	//Check/play ambient player sounds
	CG_PlayerAmbientEvents ( cent );
	//[/AMBIENTEV]
}


static qboolean CG_FirstAnimFrame(lerpFrame_t *lf, qboolean torsoOnly, float speedScale);

qboolean CG_InRoll( centity_t *cent )
{
	switch ( (cent->currentState.legsAnim) )
	{
	case BOTH_GETUP_BROLL_B:
	case BOTH_GETUP_BROLL_F:
	case BOTH_GETUP_BROLL_L:
	case BOTH_GETUP_BROLL_R:
	case BOTH_GETUP_FROLL_B:
	case BOTH_GETUP_FROLL_F:
	case BOTH_GETUP_FROLL_L:
	case BOTH_GETUP_FROLL_R:
	case BOTH_ROLL_F:
	case BOTH_ROLL_B:
	case BOTH_ROLL_R:
	case BOTH_ROLL_L:
		if ( cent->pe.legs.animationTime > cg.time )
		{
			return qtrue;
		}
		break;
	}
	return qfalse;
}

qboolean CG_InRollAnim( centity_t *cent )
{
	switch ( (cent->currentState.legsAnim) )
	{
	case BOTH_ROLL_F:
	case BOTH_ROLL_B:
	case BOTH_ROLL_R:
	case BOTH_ROLL_L:
		return qtrue;
	}
	return qfalse;
}

/*
===============
CG_SetLerpFrameAnimation
===============
*/
							   
qboolean BG_SaberStanceAnim( int anim );
qboolean PM_RunningAnim( int anim );
							 
static void CG_SetLerpFrameAnimation( centity_t *cent, clientInfo_t *ci, lerpFrame_t *lf, int newAnimation, float animSpeedMult, qboolean torsoOnly, qboolean flipState) {
	animation_t	*anim;
	float animSpeed;
	int	  flags=BONE_ANIM_OVERRIDE_FREEZE;
	int oldAnim = -1;
	int blendTime = 100;
	float oldSpeed = lf->animationSpeed;

	if (cent->localAnimIndex > 0)
	{ //rockettroopers can't have broken arms, nor can anything else but humanoids
		ci->brokenLimbs = cent->currentState.brokenLimbs;
	}

	oldAnim = lf->animationNumber;

	lf->animationNumber = newAnimation;

	if ( newAnimation < 0 || newAnimation >= MAX_TOTALANIMATIONS ) {
		CG_Error( "Bad animation number: %i", newAnimation );
	}

	anim = &bgAllAnims[cent->localAnimIndex].anims[ newAnimation ];

	lf->animation = anim;
	lf->animationTime = lf->frameTime + abs(anim->frameLerp);

	if (newAnimation >= OBP_JK2_FIRST_ANIM && newAnimation < MAX_ANIMATIONS &&
		anim->numFrames == 0)
	{
		static qboolean warnedMissingCinematic = qfalse;
		// A server can have the cinematic pack while this client does not. Keep
		// the current bone pose instead of submitting an empty 0-to-0 animation.
		if (!warnedMissingCinematic)
		{
			CG_Printf(S_COLOR_YELLOW "Outcast cinematic animations are unavailable; install the matching cinematic asset pack.\n");
			warnedMissingCinematic = qtrue;
		}
		return;
	}

	if (cent->localAnimIndex > 1 &&
		anim->firstFrame == 0 &&
		anim->numFrames == 0)
	{ //We'll allow this for non-humanoids.
		return;
	}

	if ( cg_debugAnim.integer && (cg_debugAnim.integer < 0 || cg_debugAnim.integer == cent->currentState.clientNum) ) {
		if (lf == &cent->pe.legs)
		{
			CG_Printf( "%d: %d TORSO Anim: %i, '%s'\n", cg.time, cent->currentState.clientNum, newAnimation, GetStringForID(animTable, newAnimation));
		}
		else
		{
			CG_Printf( "%d: %d LEGS Anim: %i, '%s'\n", cg.time, cent->currentState.clientNum, newAnimation, GetStringForID(animTable, newAnimation));
		}
	}

	if (cent->ghoul2)
	{
		qboolean resumeFrame = qfalse;
		int beginFrame = -1;
		int firstFrame;
		int lastFrame;
#if 0 //disabled for now
		float unused;
#endif

		animSpeed = 50.0f / anim->frameLerp;
		if (lf->animation->loopFrames != -1)
		{
			flags = BONE_ANIM_OVERRIDE_LOOP;
		}

		if (animSpeed < 0)
		{
			lastFrame = anim->firstFrame;
			firstFrame = anim->firstFrame + anim->numFrames;
		}
		else
		{
			firstFrame = anim->firstFrame;
			lastFrame = anim->firstFrame + anim->numFrames;
		}

		if (cg_animBlend.integer)
		{
			flags |= BONE_ANIM_BLEND;
		}

		if (BG_InDeathAnim(newAnimation))
		{
			flags &= ~BONE_ANIM_BLEND;
		}
		else if ( oldAnim != -1 &&
			BG_InDeathAnim(oldAnim))
		{
			flags &= ~BONE_ANIM_BLEND;
		}

		if (flags & BONE_ANIM_BLEND)
		{
			if (BG_FlippingAnim(newAnimation))
			{
				blendTime = 200;
			}
			else if ( oldAnim != -1 &&
				(BG_FlippingAnim(oldAnim)) )
			{
				blendTime = 200;
			}
		}


		if (torsoOnly && BG_PunchAnim(newAnimation))
			blendTime /= animSpeedMult;
		animSpeed *= animSpeedMult;

		//[FatigueSys]
		BG_SaberStartTransAnim(cent->currentState.number, cent->currentState.fireflag, 
			cent->currentState.weapon, newAnimation, &animSpeed, 
			cent->currentState.brokenLimbs, cent->currentState.userInt3);
		//BG_SaberStartTransAnim(cent->currentState.number, cent->currentState.fireflag, cent->currentState.weapon, newAnimation, &animSpeed, cent->currentState.brokenLimbs);
		//[/FatigueSys]

		if (torsoOnly)
		{
			if (lf->animationTorsoSpeed != animSpeedMult && newAnimation == oldAnim &&
				flipState == lf->lastFlip)
			{ //same animation, but changing speed, so we will want to resume off the frame we're on.
				resumeFrame = qtrue;
			}
			lf->animationTorsoSpeed = animSpeedMult;
		}
		else
		{
			if (lf->animationSpeed != animSpeedMult && newAnimation == oldAnim &&
				flipState == lf->lastFlip)
			{ //same animation, but changing speed, so we will want to resume off the frame we're on.
				resumeFrame = qtrue;
			}
			lf->animationSpeed = animSpeedMult;
		}

		//vehicles may have torso etc but we only want to animate the root bone
		if ( cent->currentState.NPC_class == CLASS_VEHICLE )
		{
			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "model_root", firstFrame, lastFrame, flags, animSpeed,cg.time, beginFrame, blendTime);
			return;
		}

		if (torsoOnly && !cent->noLumbar)
		{ //rww - The guesswork based on the lerp frame figures is usually BS, so I've resorted to a call to get the frame of the bone directly.
			float GBAcFrame = 0;
			if (resumeFrame)
			{ //we already checked, and this is the same anim, same flip state, but different speed, so we want to resume with the new speed off of the same frame.
				trap_G2API_GetBoneFrame(cent->ghoul2, "lower_lumbar", cg.time, &GBAcFrame, NULL, 0);
				beginFrame = GBAcFrame;
			}

			//even if resuming, also be sure to check if we are running the same frame on the legs. If so, we want to use their frame no matter what.
			trap_G2API_GetBoneFrame(cent->ghoul2, "model_root", cg.time, &GBAcFrame, NULL, 0);

			if ((cent->currentState.torsoAnim) == (cent->currentState.legsAnim) && GBAcFrame >= anim->firstFrame && GBAcFrame <= (anim->firstFrame + anim->numFrames))
			{ //if the legs are already running this anim, pick up on the exact same frame to avoid the "wobbly spine" problem.
				beginFrame = GBAcFrame;
			}

			if (firstFrame > lastFrame || ci->torsoAnim == newAnimation)
			{ //don't resume on backwards playing animations.. I guess.
				beginFrame = -1;
			}

																							
			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "lower_lumbar", firstFrame, lastFrame, flags, animSpeed,cg.time, beginFrame, blendTime);

			// Update the torso frame with the new animation
			cent->pe.torso.frame = firstFrame;
			
			if (ci)
			{
				ci->torsoAnim = newAnimation;
			}
		}
		else
		{
			if (resumeFrame)
			{ //we already checked, and this is the same anim, same flip state, but different speed, so we want to resume with the new speed off of the same frame.
				float GBAcFrame = 0;
				trap_G2API_GetBoneFrame(cent->ghoul2, "model_root", cg.time, &GBAcFrame, NULL, 0);
				beginFrame = GBAcFrame;
			}

			if ((beginFrame < firstFrame) || (beginFrame > lastFrame))
			{ //out of range, don't use it then.
				beginFrame = -1;
			}

			if (!cent->noLumbar && cent->currentState.torsoAnim == cent->currentState.legsAnim &&
				(ci->legsAnim != newAnimation || oldSpeed != animSpeed))
			{ //Synchronize humanoid legs to their torso; droids only animate model_root.
				float GBAcFrame = 0;

				if (trap_G2API_GetBoneFrame(cent->ghoul2, "lower_lumbar", cg.time, &GBAcFrame, NULL, 0) &&
					GBAcFrame >= firstFrame && GBAcFrame <= lastFrame)
				{ //A missing/inactive torso animation must not replace a valid root resume frame.
					beginFrame = GBAcFrame;
				}
			}

			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "model_root", firstFrame, lastFrame, flags, animSpeed, cg.time, beginFrame, blendTime);

			if (ci)
			{
				ci->legsAnim = newAnimation;
			}
		}

		if (cent->localAnimIndex <= 1 && (cent->currentState.torsoAnim) == newAnimation && !cent->noLumbar)
		{ //make sure we're humanoid before we access the motion bone
																										
			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "Motion", firstFrame, lastFrame, flags, animSpeed, cg.time, beginFrame, blendTime);
		}

#if 0 //disabled for now
		if (cent->localAnimIndex <= 1 && cent->currentState.brokenLimbs &&
			(cent->currentState.brokenLimbs & (1 << BROKENLIMB_LARM)))
		{ //broken left arm
			char *brokenBone = "lhumerus";
			animation_t *armAnim;
			int armFirstFrame;
			int armLastFrame;
			int armFlags = 0;
			float armAnimSpeed;

			armAnim = &bgAllAnims[cent->localAnimIndex].anims[ BOTH_DEAD21 ];
			ci->brokenLimbs = cent->currentState.brokenLimbs;

			armFirstFrame = armAnim->firstFrame;
			armLastFrame = armAnim->firstFrame+armAnim->numFrames;
			armAnimSpeed = 50.0f / armAnim->frameLerp;
			armFlags = BONE_ANIM_OVERRIDE_LOOP;

			if (cg_animBlend.integer)
			{
				armFlags |= BONE_ANIM_BLEND;
			}

			trap_G2API_SetBoneAnim(cent->ghoul2, 0, brokenBone, armFirstFrame, armLastFrame, armFlags, armAnimSpeed, cg.time, -1, blendTime);
		}
		else if (cent->localAnimIndex <= 1 && cent->currentState.brokenLimbs &&
			(cent->currentState.brokenLimbs & (1 << BROKENLIMB_RARM)))
		{ //broken right arm
			char *brokenBone = "rhumerus";
			char *supportBone = "lhumerus";

			ci->brokenLimbs = cent->currentState.brokenLimbs;

			//Only put the arm in a broken pose if the anim is such that we
			//want to allow it.
			if ((//cent->currentState.weapon == WP_MELEE ||
				cent->currentState.weapon != WP_SABER ||
				BG_SaberStanceAnim(newAnimation) ||
				PM_RunningAnim(newAnimation)) &&
				cent->currentState.torsoAnim == newAnimation &&
				(!ci->saber[1].model[0] || cent->currentState.weapon != WP_SABER))
			{
				int armFirstFrame;
				int armLastFrame;
				int armFlags = 0;
				float armAnimSpeed;
				animation_t *armAnim;

				if (cent->currentState.weapon == WP_MELEE ||
					cent->currentState.weapon == WP_SABER ||
					cent->currentState.weapon == WP_BRYAR_PISTOL || cent->currentState.weapon == WP_BRYAR_OLD)
				{ //don't affect this arm if holding a gun, just make the other arm support it
					armAnim = &bgAllAnims[cent->localAnimIndex].anims[ BOTH_ATTACK2 ];

					//armFirstFrame = armAnim->firstFrame;
					armFirstFrame = armAnim->firstFrame+armAnim->numFrames;
					armLastFrame = armAnim->firstFrame+armAnim->numFrames;
					armAnimSpeed = 50.0f / armAnim->frameLerp;
					armFlags = BONE_ANIM_OVERRIDE_LOOP;

					/*
					if (cg_animBlend.integer)
					{
						armFlags |= BONE_ANIM_BLEND;
					}
					*/
					//No blend on the broken arm

					trap_G2API_SetBoneAnim(cent->ghoul2, 0, brokenBone, armFirstFrame, armLastFrame, armFlags, armAnimSpeed, cg.time, -1, 0);
				}
				else
				{ //we want to keep the broken bone updated for some cases
					trap_G2API_SetBoneAnim(cent->ghoul2, 0, brokenBone, firstFrame, lastFrame, flags, animSpeed, cg.time, beginFrame, blendTime);
				}

				if (newAnimation != BOTH_MELEE1 &&
					newAnimation != BOTH_MELEE2 &&
					(newAnimation == TORSO_WEAPONREADY2 || newAnimation == BOTH_ATTACK2 || cent->currentState.weapon < WP_BRYAR_PISTOL	|| cent->currentState.weapon < WP_BRYAR_OLD))
				{
					//Now set the left arm to "support" the right one
					armAnim = &bgAllAnims[cent->localAnimIndex].anims[ BOTH_STAND2 ];
					armFirstFrame = armAnim->firstFrame;
					armLastFrame = armAnim->firstFrame+armAnim->numFrames;
					armAnimSpeed = 50.0f / armAnim->frameLerp;
					armFlags = BONE_ANIM_OVERRIDE_LOOP;

					if (cg_animBlend.integer)
					{
						armFlags |= BONE_ANIM_BLEND;
					}

					trap_G2API_SetBoneAnim(cent->ghoul2, 0, supportBone, armFirstFrame, armLastFrame, armFlags, armAnimSpeed, cg.time, -1, 150);
				}
				else
				{ //we want to keep the support bone updated for some cases
					trap_G2API_SetBoneAnim(cent->ghoul2, 0, supportBone, firstFrame, lastFrame, flags, animSpeed, cg.time, beginFrame, blendTime);
				}
			}
			else if (cent->currentState.torsoAnim == newAnimation)
			{ //otherwise, keep it set to the same as the torso
				trap_G2API_SetBoneAnim(cent->ghoul2, 0, brokenBone, firstFrame, lastFrame, flags, animSpeed, cg.time, beginFrame, blendTime);
				trap_G2API_SetBoneAnim(cent->ghoul2, 0, supportBone, firstFrame, lastFrame, flags, animSpeed, cg.time, beginFrame, blendTime);
			}
		}
		else if (ci &&
			(ci->brokenLimbs ||
			trap_G2API_GetBoneFrame(cent->ghoul2, "lhumerus", cg.time, &unused, cgs.gameModels, 0) ||
			trap_G2API_GetBoneFrame(cent->ghoul2, "rhumerus", cg.time, &unused, cgs.gameModels, 0)))
			//rwwFIXMEFIXME: brokenLimbs gets stomped sometimes, but it shouldn't.
		{ //remove the bone now so it can be set again
			char *brokenBone = NULL;
			int broken = 0;

			//Warning: Don't remove bones that you've added as bolts unless you want to invalidate your bolt index
			//(well, in theory, I haven't actually run into the problem)
			if (ci->brokenLimbs & (1<<BROKENLIMB_LARM))
			{
				brokenBone = "lhumerus";
				broken |= (1<<BROKENLIMB_LARM);
			}
			else if (ci->brokenLimbs & (1<<BROKENLIMB_RARM))
			{ //can only have one arm broken at once.
				brokenBone = "rhumerus";
				broken |= (1<<BROKENLIMB_RARM);

				//want to remove the support bone too then
				trap_G2API_SetBoneAnim(cent->ghoul2, 0, "lhumerus", 0, 1, 0, 0, cg.time, -1, 0);
				if (!trap_G2API_RemoveBone(cent->ghoul2, "lhumerus", 0))
				{
					assert(0);
					Com_Printf("WARNING: Failed to remove lhumerus\n");
				}
			}

			if (!brokenBone)
			{
				trap_G2API_SetBoneAnim(cent->ghoul2, 0, "lhumerus", 0, 1, 0, 0, cg.time, -1, 0);
				trap_G2API_SetBoneAnim(cent->ghoul2, 0, "rhumerus", 0, 1, 0, 0, cg.time, -1, 0);
				trap_G2API_RemoveBone(cent->ghoul2, "lhumerus", 0);
				trap_G2API_RemoveBone(cent->ghoul2, "rhumerus", 0);
				ci->brokenLimbs = 0;
			}
			else
			{
				//Set the flags and stuff to 0, so that the remove will succeed
				trap_G2API_SetBoneAnim(cent->ghoul2, 0, brokenBone, 0, 1, 0, 0, cg.time, -1, 0);

				//Now remove it
				if (!trap_G2API_RemoveBone(cent->ghoul2, brokenBone, 0))
				{
					assert(0);
					Com_Printf("WARNING: Failed to remove %s\n", brokenBone);
				}
				ci->brokenLimbs &= ~broken;
			}
		}
#endif
	}
}


/*
===============
CG_FirstAnimFrame

Returns true if the lerpframe is on its first frame of animation.
Otherwise false.

This is used to scale an animation into higher-speed without restarting
the animation before it completes at normal speed, in the case of a looping
animation (such as the leg running anim).
===============
*/
static qboolean CG_FirstAnimFrame(lerpFrame_t *lf, qboolean torsoOnly, float speedScale)
{
	if (torsoOnly)
	{
		if (lf->animationTorsoSpeed == speedScale)
		{
			return qfalse;
		}
	}
	else
	{
		if (lf->animationSpeed == speedScale)
		{
			return qfalse;
		}
	}

	//I don't care where it is in the anim now, I am going to pick up from the same bone frame.
/*
	if (lf->animation->numFrames < 2)
	{
		return qtrue;
	}

	if (lf->animation->firstFrame == lf->frame)
	{
		return qtrue;
	}
*/

	return qtrue;
}

/*
===============
CG_RunLerpFrame

Sets cg.snap, cg.oldFrame, and cg.backlerp
cg.time should be between oldFrameTime and frameTime after exit
===============
*/
static void CG_RunLerpFrame( centity_t *cent, clientInfo_t *ci, lerpFrame_t *lf, qboolean flipState, int newAnimation, float speedScale, qboolean torsoOnly) 
{
	// debugging tool to get no animations
	if ( cg_animSpeed.integer == 0 ) {
		lf->oldFrame = lf->frame = lf->backlerp = 0;
		return;
	}

	// see if the animation sequence is switching
	if (cent->currentState.forceFrame)
	{
		if (lf->lastForcedFrame != cent->currentState.forceFrame)
		{
			int flags = BONE_ANIM_OVERRIDE_FREEZE|BONE_ANIM_BLEND;
			float animSpeed = 1.0f;
																									
			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "lower_lumbar", cent->currentState.forceFrame, cent->currentState.forceFrame+1, flags, animSpeed, cg.time, -1, 150);
			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "model_root", cent->currentState.forceFrame, cent->currentState.forceFrame+1, flags, animSpeed, cg.time, -1, 150);
			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "Motion", cent->currentState.forceFrame, cent->currentState.forceFrame+1, flags, animSpeed, cg.time, -1, 150);
		}

		lf->lastForcedFrame = cent->currentState.forceFrame;

		lf->animationNumber = 0;
	}
	else
	{
		lf->lastForcedFrame = -1;

		if ( (newAnimation != lf->animationNumber || cent->currentState.brokenLimbs != ci->brokenLimbs || lf->lastFlip != flipState || !lf->animation) || (CG_FirstAnimFrame(lf, torsoOnly, speedScale)) ) 
														  
								  
					   
													   
															
													   
													 
						 
											   
													 
		{
			CG_SetLerpFrameAnimation( cent, ci, lf, newAnimation, speedScale, torsoOnly, flipState);
		}
	}

	lf->lastFlip = flipState;

	if ( lf->frameTime > cg.time + 200 ) {
		lf->frameTime = cg.time;
	}

	if ( lf->oldFrameTime > cg.time ) {
		lf->oldFrameTime = cg.time;
	}
	
	if ( lf->frameTime )
	{// calculate current lerp value
		if ( lf->frameTime == lf->oldFrameTime )
			lf->backlerp = 0.0f;
		else
			lf->backlerp = 1.0f - (float)( cg.time - lf->oldFrameTime ) / ( lf->frameTime - lf->oldFrameTime );
	}
}


/*
===============
CG_ClearLerpFrame
===============
*/
static void CG_ClearLerpFrame( centity_t *cent, clientInfo_t *ci, lerpFrame_t *lf, int animationNumber, qboolean torsoOnly) {
	lf->frameTime = lf->oldFrameTime = cg.time;
	CG_SetLerpFrameAnimation( cent, ci, lf, animationNumber, 1, torsoOnly, qfalse );

	if ( lf->animation->frameLerp < 0 )
	{//Plays backwards
		lf->oldFrame = lf->frame = (lf->animation->firstFrame + lf->animation->numFrames);
	}
	else
	{
		lf->oldFrame = lf->frame = lf->animation->firstFrame;
	}
}


/*
===============
CG_PlayerAnimation
===============
*/
							   
qboolean PM_WalkingAnim( int anim );
							 

static void CG_PlayerAnimation( centity_t *cent, int *legsOld, int *legs, float *legsBackLerp,
						int *torsoOld, int *torso, float *torsoBackLerp ) {
	clientInfo_t	*ci;
	int				clientNum;
	float			speedScale;

	clientNum = cent->currentState.clientNum;

	if ( cg_noPlayerAnims.integer ) {
		*legsOld = *legs = *torsoOld = *torso = 0;
		return;
	}

	if (!PM_RunningAnim(cent->currentState.legsAnim) &&
		!PM_WalkingAnim(cent->currentState.legsAnim))
	{ //if legs are not in a walking/running anim then just animate at standard speed
		speedScale = 1.0f;
	}
	else if (cent->currentState.forcePowersActive & (1 << FP_RAGE))
	{
		speedScale = 1.3f;
	}
	else if (cent->currentState.forcePowersActive & (1 << FP_SPEED))
	{
		speedScale = 1.7f;
	}
	else
	{
		speedScale = 1.0f;
	}


	if (cent->currentState.eType == ET_NPC)
	{
		ci = cent->npcClient;
		assert(ci);
	}
	else
	{
		ci = &cgs.clientinfo[ clientNum ];
	}

	speedScale *= BG_OverloadAttackAnimRate(cent->currentState.powerups & (1 << PW_OVERLOADED),
			cent->currentState.eFlags2, cent->currentState.weapon, cent->currentState.legsAnim);
	CG_RunLerpFrame( cent, ci, &cent->pe.legs, cent->currentState.legsFlip, cent->currentState.legsAnim, speedScale, qfalse);

	if (!(cent->currentState.forcePowersActive & (1 << FP_RAGE)))
	{ //don't affect torso anim speed unless raged
		speedScale = 1.0f;
	}
	else
	{
		speedScale = 1.7f;
	}

	*legsOld = cent->pe.legs.oldFrame;
	*legs = cent->pe.legs.frame;
	*legsBackLerp = cent->pe.legs.backlerp;

	// If this is not a vehicle, you may lerm the frame (since vehicles never have a torso anim). -AReis
	if ( cent->currentState.NPC_class != CLASS_VEHICLE )
	{	

		if (BG_PunchAnim(cent->currentState.torsoAnim))
			speedScale = BG_PunchPlaybackRate(cent->currentState.userInt1,
				&bgAllAnims[cent->localAnimIndex].anims[cent->currentState.torsoAnim]);
		else
			speedScale *= BG_OverloadAttackAnimRate(cent->currentState.powerups & (1 << PW_OVERLOADED),
				cent->currentState.eFlags2, cent->currentState.weapon, cent->currentState.torsoAnim);
		CG_RunLerpFrame( cent, ci, &cent->pe.torso, cent->currentState.torsoFlip, cent->currentState.torsoAnim, speedScale, qtrue );

		*torsoOld = cent->pe.torso.oldFrame;
		*torso = cent->pe.torso.frame;
		*torsoBackLerp = cent->pe.torso.backlerp;
	}
}




/*
=============================================================================

PLAYER ANGLES

=============================================================================
*/

#if 0
typedef struct boneAngleParms_s {
	void *ghoul2;
	int modelIndex;
	char *boneName;
	vec3_t angles;
	int flags;
	int up;
	int right;
	int forward;
	qhandle_t *modelList;
	int blendTime;
	int currentTime;

	qboolean refreshSet;
} boneAngleParms_t;

boneAngleParms_t cgBoneAnglePostSet;
#endif

void CG_G2SetBoneAngles(void *ghoul2, int modelIndex, const char *boneName, const vec3_t angles, const int flags,
								const int up, const int right, const int forward, qhandle_t *modelList,
								int blendTime , int currentTime )
{ //we want to hold off on setting the bone angles until the end of the frame, because every time we set
  //them the entire skeleton has to be reconstructed.
#if 0
	//This function should ONLY be called from CG_Player() or a function that is called only within CG_Player().
	//At the end of the frame we will check to use this information to call SetBoneAngles
	memset(&cgBoneAnglePostSet, 0, sizeof(cgBoneAnglePostSet));
	cgBoneAnglePostSet.ghoul2 = ghoul2;
	cgBoneAnglePostSet.modelIndex = modelIndex;
	cgBoneAnglePostSet.boneName = (char *)boneName;

	cgBoneAnglePostSet.angles[0] = angles[0];
	cgBoneAnglePostSet.angles[1] = angles[1];
	cgBoneAnglePostSet.angles[2] = angles[2];

	cgBoneAnglePostSet.flags = flags;
	cgBoneAnglePostSet.up = up;
	cgBoneAnglePostSet.right = right;
	cgBoneAnglePostSet.forward = forward;
	cgBoneAnglePostSet.modelList = modelList;
	cgBoneAnglePostSet.blendTime = blendTime;
	cgBoneAnglePostSet.currentTime = currentTime;

	cgBoneAnglePostSet.refreshSet = qtrue;
#endif
	//We don't want to go with the delayed approach, we want out bolt points and everything to be updated in realtime.
	//We'll just take the reconstructs and live with them.
	trap_G2API_SetBoneAngles(ghoul2, modelIndex, boneName, angles, flags, up, right, forward, modelList,
		blendTime, currentTime);
}

/*
================
CG_Rag_Trace

Variant on CG_Trace. Doesn't trace for ents because ragdoll engine trace code has no entity
trace access. Maybe correct this sometime, so bmodel col. at least works with ragdoll.
But I don't want to slow it down..
================
*/
void	CG_Rag_Trace( trace_t *result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, 
					 int skipNumber, int mask ) {
	trap_CM_BoxTrace ( result, start, end, mins, maxs, 0, mask);
	result->entityNum = result->fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
}

//#define _RAG_BOLT_TESTING

#ifdef _RAG_BOLT_TESTING
void CG_TempTestFunction(centity_t *cent, vec3_t forcedAngles)
{
	mdxaBone_t boltMatrix;
	vec3_t tAngles;
	vec3_t bOrg;
	vec3_t bDir;
	vec3_t uOrg;

	VectorSet(tAngles, 0, cent->lerpAngles[YAW], 0);

	trap_G2API_GetBoltMatrix(cent->ghoul2, 1, 0, &boltMatrix, tAngles, cent->lerpOrigin,
		cg.time, cgs.gameModels, cent->modelScale);
	BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, bOrg);
	BG_GiveMeVectorFromMatrix(&boltMatrix, NEGATIVE_Y, bDir);

	VectorMA(bOrg, 40, bDir, uOrg);

	CG_TestLine(bOrg, uOrg, 50, 0x0000ff, 1);

	cent->turAngles[YAW] = forcedAngles[YAW];
}
#endif

//list of valid ragdoll effectors
static const char *cg_effectorStringTable[] =
{ //commented out the ones I don't want dragging to affect
//	"thoracic",
//	"rhand",
	"lhand",
	"rtibia",
	"ltibia",
	"rtalus",
	"ltalus",
//	"rradiusX",
	"lradiusX",
	"rfemurX",
	"lfemurX",
//	"ceyebrow",
	NULL //always terminate
};

//we want to see which way the pelvis is facing to get a relatively oriented base settling frame
//this is to avoid the arms stretching in opposite directions on the body trying to reach the base
//pose if the pelvis is flipped opposite of the base pose or something -rww
static int CG_RagAnimForPositioning(centity_t *cent)
{
	int bolt;
	vec3_t dir;
	mdxaBone_t matrix;

	assert(cent->ghoul2);
	bolt = trap_G2API_AddBolt(cent->ghoul2, 0, "pelvis");
	assert(bolt > -1);

	trap_G2API_GetBoltMatrix(cent->ghoul2, 0, bolt, &matrix, cent->turAngles, cent->lerpOrigin,
		cg.time, cgs.gameModels, cent->modelScale);
	BG_GiveMeVectorFromMatrix(&matrix, NEGATIVE_Z, dir);

	if (dir[2] > 0.0f)
	{ //facing up
		return BOTH_DEADFLOP2;
	}
	else
	{ //facing down
		return BOTH_DEADFLOP1;
	}
}

//rww - cgame interface for the ragdoll stuff.
//Returns qtrue if the entity is now in a ragdoll state, otherwise qfalse.
qboolean CG_RagDoll(centity_t *cent, vec3_t forcedAngles)
{
	vec3_t usedOrg;
	qboolean inSomething = qfalse;
	int ragAnim;//BOTH_DEAD1; //BOTH_DEATH1;

	if (!cg_ragDoll.integer)
	{
		return qfalse;
	}

	if (cent->localAnimIndex)
	{ //don't rag non-humanoids
		return qfalse;
	}

	VectorCopy(cent->lerpOrigin, usedOrg);

	if (!cent->isRagging)
	{ //If we're not in a ragdoll state, perform the checks.
		if (cent->currentState.eFlags & EF_RAG)
		{ //want to go into it no matter what then
			inSomething = qtrue;
		}
		else if (cent->currentState.groundEntityNum == ENTITYNUM_NONE)
		{//racc - in the air.
			vec3_t cVel;

			VectorCopy(cent->currentState.pos.trDelta, cVel);

			if (VectorNormalize(cVel) > 400)
			{ //if he's flying through the air at a good enough speed, switch into ragdoll
				inSomething = qtrue;
			}
		}

		if (cent->currentState.eType == ET_BODY)
		{ //just rag bodies immediately if their own was ragging on respawn
			if (cent->ownerRagging)
			{
				cent->isRagging = qtrue;
				return qfalse;
			}
		}

		if (cg_ragDoll.integer > 1)
		{
			inSomething = qtrue;
		}

		if (!inSomething)
		{
			int anim = (cent->currentState.legsAnim);
			int dur = (bgAllAnims[cent->localAnimIndex].anims[anim].numFrames-1) * fabs((float)(bgAllAnims[cent->localAnimIndex].anims[anim].frameLerp));
			int i = 0;
			int boltChecks[5];
			vec3_t boltPoints[5];
			vec3_t trStart, trEnd;
			vec3_t tAng;
			qboolean deathDone = qfalse;
			trace_t tr;
			mdxaBone_t boltMatrix;

			VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

			if (cent->pe.legs.animationTime > 50 && (cg.time - cent->pe.legs.animationTime) > dur)
			{ //Looks like the death anim is done playing
				deathDone = qtrue;
			}

			if (deathDone)
			{ //only trace from the hands if the death anim is already done.
				boltChecks[0] = trap_G2API_AddBolt(cent->ghoul2, 0, "rhand");
				boltChecks[1] = trap_G2API_AddBolt(cent->ghoul2, 0, "lhand");
			}
			else
			{ //otherwise start the trace loop at the cranium.
				i = 2;
			}
			boltChecks[2] = trap_G2API_AddBolt(cent->ghoul2, 0, "cranium");
			//boltChecks[3] = trap_G2API_AddBolt(cent->ghoul2, 0, "rtarsal");
			//boltChecks[4] = trap_G2API_AddBolt(cent->ghoul2, 0, "ltarsal");
			boltChecks[3] = trap_G2API_AddBolt(cent->ghoul2, 0, "rtalus");
			boltChecks[4] = trap_G2API_AddBolt(cent->ghoul2, 0, "ltalus");

			//This may seem bad, but since we have a bone cache now it should manage to not be too disgustingly slow.
			//Do the head first, because the hands reference it anyway.
			trap_G2API_GetBoltMatrix(cent->ghoul2, 0, boltChecks[2], &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
			BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, boltPoints[2]);

			while (i < 5)
			{
				if (i < 2)
				{ //when doing hands, trace to the head instead of origin
					trap_G2API_GetBoltMatrix(cent->ghoul2, 0, boltChecks[i], &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
					BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, boltPoints[i]);
					VectorCopy(boltPoints[i], trStart);
					VectorCopy(boltPoints[2], trEnd);
				}
				else
				{
					if (i > 2)
					{ //2 is the head, which already has the bolt point.
						trap_G2API_GetBoltMatrix(cent->ghoul2, 0, boltChecks[i], &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
						BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, boltPoints[i]);
					}
					VectorCopy(boltPoints[i], trStart);
					VectorCopy(cent->lerpOrigin, trEnd);
				}

				//Now that we have all that sorted out, trace between the two points we desire.
				CG_Rag_Trace(&tr, trStart, NULL, NULL, trEnd, cent->currentState.number, MASK_SOLID);

				if (tr.fraction != 1.0 || tr.startsolid || tr.allsolid)
				{ //Hit something or start in solid, so flag it and break.
					//This is a slight hack, but if we aren't done with the death anim, we don't really want to
					//go into ragdoll unless our body has a relatively "flat" pitch.
#if 0
					vec3_t vSub;

					//Check the pitch from the head to the right foot (should be reasonable)
					VectorSubtract(boltPoints[2], boltPoints[3], vSub);
					VectorNormalize(vSub);
					vectoangles(vSub, vSub);

					if (deathDone || (vSub[PITCH] < 50 && vSub[PITCH] > -50))
					{
						inSomething = qtrue;
					}
#else
					inSomething = qtrue;
#endif
					break;
				}

				i++;
			}
		}

		if (inSomething)
		{
			cent->isRagging = qtrue;
#if 0
			VectorClear(cent->lerpOriginOffset);
#endif
		}
	}

	if (cent->isRagging)
	{ //We're in a ragdoll state, so make the call to keep our positions updated and whatnot.
		sharedRagDollParams_t tParms;
		sharedRagDollUpdateParams_t tuParms;

		ragAnim = CG_RagAnimForPositioning(cent);

		if (cent->ikStatus)
		{ //ik must be reset before ragdoll is started, or you'll get some interesting results.
			trap_G2API_SetBoneIKState(cent->ghoul2, cg.time, NULL, IKS_NONE, NULL);
			cent->ikStatus = qfalse;
		}

		//these will be used as "base" frames for the ragoll settling.
		tParms.startFrame = bgAllAnims[cent->localAnimIndex].anims[ragAnim].firstFrame;// + bgAllAnims[cent->localAnimIndex].anims[ragAnim].numFrames;
		tParms.endFrame = bgAllAnims[cent->localAnimIndex].anims[ragAnim].firstFrame + bgAllAnims[cent->localAnimIndex].anims[ragAnim].numFrames;
#if 0
		{
			float animSpeed = 0;
			int blendTime = 600;
			int flags = 0;//BONE_ANIM_OVERRIDE_FREEZE;

			if (bgAllAnims[cent->localAnimIndex].anims[ragAnim].loopFrames != -1)
			{
				flags = BONE_ANIM_OVERRIDE_LOOP;
			}

			/*
			if (cg_animBlend.integer)
			{
				flags |= BONE_ANIM_BLEND;
			}
			*/

			animSpeed = 50.0f / bgAllAnims[cent->localAnimIndex].anims[ragAnim].frameLerp;
			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "lower_lumbar", tParms.startFrame, tParms.endFrame, flags, animSpeed,cg.time, -1, blendTime);
			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "Motion", tParms.startFrame, tParms.endFrame, flags, animSpeed, cg.time, -1, blendTime);
			trap_G2API_SetBoneAnim(cent->ghoul2, 0, "model_root", tParms.startFrame, tParms.endFrame, flags, animSpeed, cg.time, -1, blendTime);
		}
#elif 1 //with my new method of doing things I want it to continue the anim
		{
			float currentFrame;
			int startFrame, endFrame;
			int flags;
			float animSpeed;

			if (trap_G2API_GetBoneAnim(cent->ghoul2, "model_root", cg.time, &currentFrame, &startFrame, &endFrame, &flags, &animSpeed, cgs.gameModels, 0))
			{ //lock the anim on the current frame.
				int blendTime = 500;
				animation_t *curAnim = &bgAllAnims[cent->localAnimIndex].anims[cent->currentState.legsAnim];

				if (currentFrame >= (curAnim->firstFrame + curAnim->numFrames-1))
				{ //this is sort of silly but it works for now.
					currentFrame = (curAnim->firstFrame + curAnim->numFrames-2);
				}

				trap_G2API_SetBoneAnim(cent->ghoul2, 0, "lower_lumbar", currentFrame, currentFrame+1, flags, animSpeed,cg.time, currentFrame, blendTime);
				trap_G2API_SetBoneAnim(cent->ghoul2, 0, "model_root", currentFrame, currentFrame+1, flags, animSpeed, cg.time, currentFrame, blendTime);
				trap_G2API_SetBoneAnim(cent->ghoul2, 0, "Motion", currentFrame, currentFrame+1, flags, animSpeed, cg.time, currentFrame, blendTime);
			}
		}
#endif
		CG_G2SetBoneAngles(cent->ghoul2, 0, "upper_lumbar", vec3_origin, BONE_ANGLES_POSTMULT, POSITIVE_X, NEGATIVE_Y, NEGATIVE_Z, cgs.gameModels, 0, cg.time);
		CG_G2SetBoneAngles(cent->ghoul2, 0, "lower_lumbar", vec3_origin, BONE_ANGLES_POSTMULT, POSITIVE_X, NEGATIVE_Y, NEGATIVE_Z, cgs.gameModels, 0, cg.time);
		CG_G2SetBoneAngles(cent->ghoul2, 0, "thoracic", vec3_origin, BONE_ANGLES_POSTMULT, POSITIVE_X, NEGATIVE_Y, NEGATIVE_Z, cgs.gameModels, 0, cg.time);
		CG_G2SetBoneAngles(cent->ghoul2, 0, "cervical", vec3_origin, BONE_ANGLES_POSTMULT, POSITIVE_X, NEGATIVE_Y, NEGATIVE_Z, cgs.gameModels, 0, cg.time);

		VectorCopy(forcedAngles, tParms.angles);
		VectorCopy(usedOrg, tParms.position);
		VectorCopy(cent->modelScale, tParms.scale);
		tParms.me = cent->currentState.number;

		tParms.collisionType = 1;
		tParms.RagPhase = RP_DEATH_COLLISION;
		tParms.fShotStrength = 4;

		trap_G2API_SetRagDoll(cent->ghoul2, &tParms);

		VectorCopy(forcedAngles, tuParms.angles);
		VectorCopy(usedOrg, tuParms.position);
		VectorCopy(cent->modelScale, tuParms.scale);
		tuParms.me = cent->currentState.number;
		tuParms.settleFrame = tParms.endFrame-1;

		if (cent->currentState.groundEntityNum != ENTITYNUM_NONE)
		{
			VectorClear(tuParms.velocity);
		}
		else
		{
			VectorScale(cent->currentState.pos.trDelta, 2.0f, tuParms.velocity);
		}

		trap_G2API_AnimateG2Models(cent->ghoul2, cg.time, &tuParms);

		//So if we try to get a bolt point it's still correct
		cent->turAngles[YAW] = 
		cent->lerpAngles[YAW] = 
		cent->pe.torso.yawAngle = 
		cent->pe.legs.yawAngle = forcedAngles[YAW];

		if (cent->currentState.ragAttach &&
			(cent->currentState.eType != ET_NPC || cent->currentState.NPC_class != CLASS_VEHICLE))
		{
			centity_t *grabEnt;

			if (cent->currentState.ragAttach == ENTITYNUM_NONE)
			{ //switch cl 0 and entitynum_none, so we can operate on the "if non-0" concept
				grabEnt = &cg_entities[0];
			}
			else
			{
				grabEnt = &cg_entities[cent->currentState.ragAttach];
			}

			if (grabEnt->ghoul2)
			{
				mdxaBone_t matrix;
				vec3_t bOrg;
				vec3_t thisHand;
				vec3_t hands;
				vec3_t pcjMin, pcjMax;
				vec3_t pDif;
				vec3_t thorPoint;
				float difLen;
				int thorBolt;

				//Get the person who is holding our hand's hand location
				trap_G2API_GetBoltMatrix(grabEnt->ghoul2, 0, 0, &matrix, grabEnt->turAngles, grabEnt->lerpOrigin,
					cg.time, cgs.gameModels, grabEnt->modelScale);
				BG_GiveMeVectorFromMatrix(&matrix, ORIGIN, bOrg);

				//Get our hand's location
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, 0, &matrix, cent->turAngles, cent->lerpOrigin,
					cg.time, cgs.gameModels, cent->modelScale);
				BG_GiveMeVectorFromMatrix(&matrix, ORIGIN, thisHand);

				//Get the position of the thoracic bone for hinting its velocity later on
				thorBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "thoracic");
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, thorBolt, &matrix, cent->turAngles, cent->lerpOrigin,
					cg.time, cgs.gameModels, cent->modelScale);
				BG_GiveMeVectorFromMatrix(&matrix, ORIGIN, thorPoint);

				VectorSubtract(bOrg, thisHand, hands);

				if (VectorLength(hands) < 3.0f)
				{
					trap_G2API_RagForceSolve(cent->ghoul2, qfalse);
				}
				else
				{
					trap_G2API_RagForceSolve(cent->ghoul2, qtrue);
				}

				//got the hand pos of him, now we want to make our hand go to it
				trap_G2API_RagEffectorGoal(cent->ghoul2, "rhand", bOrg);
				trap_G2API_RagEffectorGoal(cent->ghoul2, "rradius", bOrg);
				trap_G2API_RagEffectorGoal(cent->ghoul2, "rradiusX", bOrg);
				trap_G2API_RagEffectorGoal(cent->ghoul2, "rhumerusX", bOrg);
				trap_G2API_RagEffectorGoal(cent->ghoul2, "rhumerus", bOrg);

				//Make these two solve quickly so we can update decently
				trap_G2API_RagPCJGradientSpeed(cent->ghoul2, "rhumerus", 1.5f);
				trap_G2API_RagPCJGradientSpeed(cent->ghoul2, "rradius", 1.5f);

				//Break the constraints on them I suppose
				VectorSet(pcjMin, -999, -999, -999);
				VectorSet(pcjMax, 999, 999, 999);
				trap_G2API_RagPCJConstraint(cent->ghoul2, "rhumerus", pcjMin, pcjMax);
				trap_G2API_RagPCJConstraint(cent->ghoul2, "rradius", pcjMin, pcjMax);

				cent->overridingBones = cg.time + 2000;

				//hit the thoracic velocity to the hand point
				VectorSubtract(bOrg, thorPoint, hands);
				VectorNormalize(hands);
				VectorScale(hands, 2048.0f, hands);
				trap_G2API_RagEffectorKick(cent->ghoul2, "thoracic", hands);
				trap_G2API_RagEffectorKick(cent->ghoul2, "ceyebrow", hands);

				VectorSubtract(cent->ragLastOrigin, cent->lerpOrigin, pDif);
				VectorCopy(cent->lerpOrigin, cent->ragLastOrigin);

				if (cent->ragLastOriginTime >= cg.time && cent->currentState.groundEntityNum != ENTITYNUM_NONE)
				{ //make sure it's reasonably updated
					difLen = VectorLength(pDif);
					if (difLen > 0.0f)
					{ //if we're being dragged, then kick all the bones around a bit
						vec3_t dVel;
						vec3_t rVel;
						int i = 0;

						if (difLen < 12.0f)
						{
							VectorScale(pDif, 12.0f/difLen, pDif);
							difLen = 12.0f;
						}

						while (cg_effectorStringTable[i])
						{
							VectorCopy(pDif, dVel);
							dVel[2] = 0;

							//Factor in a random velocity
							VectorSet(rVel, flrand(-0.1f, 0.1f), flrand(-0.1f, 0.1f), flrand(0.1f, 0.5));
							VectorScale(rVel, 8.0f, rVel);

							VectorAdd(dVel, rVel, dVel);
							VectorScale(dVel, 10.0f, dVel);

							trap_G2API_RagEffectorKick(cent->ghoul2, cg_effectorStringTable[i], dVel);

#if 0
							{
								mdxaBone_t bm;
								vec3_t borg;
								vec3_t vorg;
								int b = trap_G2API_AddBolt(cent->ghoul2, 0, cg_effectorStringTable[i]);

								trap_G2API_GetBoltMatrix(cent->ghoul2, 0, b, &bm, cent->turAngles, cent->lerpOrigin, cg.time,
									cgs.gameModels, cent->modelScale);
								BG_GiveMeVectorFromMatrix(&bm, ORIGIN, borg);

								VectorMA(borg, 1.0f, dVel, vorg);

								CG_TestLine(borg, vorg, 50, 0x0000ff, 1);
							}
#endif

							i++;
						}
					}
				}
				cent->ragLastOriginTime = cg.time + 1000;
			}
		}
		else if (cent->overridingBones)
		{ //reset things to their normal rag state
			vec3_t pcjMin, pcjMax;
			vec3_t dVel;

			//got the hand pos of him, now we want to make our hand go to it
			trap_G2API_RagEffectorGoal(cent->ghoul2, "rhand", NULL);
			trap_G2API_RagEffectorGoal(cent->ghoul2, "rradius", NULL);
			trap_G2API_RagEffectorGoal(cent->ghoul2, "rradiusX", NULL);
			trap_G2API_RagEffectorGoal(cent->ghoul2, "rhumerusX", NULL);
			trap_G2API_RagEffectorGoal(cent->ghoul2, "rhumerus", NULL);

			VectorSet(dVel, 0.0f, 0.0f, -64.0f);
			trap_G2API_RagEffectorKick(cent->ghoul2, "rhand", dVel);

			trap_G2API_RagPCJGradientSpeed(cent->ghoul2, "rhumerus", 0.0f);
			trap_G2API_RagPCJGradientSpeed(cent->ghoul2, "rradius", 0.0f);

			VectorSet(pcjMin,-100.0f,-40.0f,-15.0f);
			VectorSet(pcjMax,-15.0f,80.0f,15.0f);
			trap_G2API_RagPCJConstraint(cent->ghoul2, "rhumerus", pcjMin, pcjMax);

			VectorSet(pcjMin,-25.0f,-20.0f,-20.0f);
			VectorSet(pcjMax,90.0f,20.0f,-20.0f);
			trap_G2API_RagPCJConstraint(cent->ghoul2, "rradius", pcjMin, pcjMax);

			if (cent->overridingBones < cg.time)
			{
				trap_G2API_RagForceSolve(cent->ghoul2, qfalse);
				cent->overridingBones = 0;
			}
			else
			{
				trap_G2API_RagForceSolve(cent->ghoul2, qtrue);
			}
		}

		return qtrue;
	}

	return qfalse;
}

//set the bone angles of this client entity based on data from the server -rww
void CG_G2ServerBoneAngles(centity_t *cent)
{
	int i = 0;
	int bone = cent->currentState.boneIndex1;
	int flags, up, right, forward;
	vec3_t boneAngles;

	VectorCopy(cent->currentState.boneAngles1, boneAngles);

	while (i < 4)
	{ //cycle through the 4 bone index values on the entstate
		if (bone)
		{ //if it's non-0 then it could have something in it.
			const char *boneName = CG_ConfigString(CS_G2BONES+bone);

			if (boneName && boneName[0])
			{ //got the bone, now set the angles from the corresponding entitystate boneangles value.
				flags = BONE_ANGLES_POSTMULT;

				//get the orientation out of our bit field
				forward = (cent->currentState.boneOrient)&7; //3 bits from bit 0
				right = (cent->currentState.boneOrient>>3)&7; //3 bits from bit 3
				up = (cent->currentState.boneOrient>>6)&7; //3 bits from bit 6

				{
					int blendTime = 100;

					/*
					 * Open Battlefront Project R104: keep the client Ghoul2 pose in
					 * lockstep with pilot-controlled articulated turrets.  The stock
					 * 100 ms server-bone blend is appropriate for NPC heads/limbs, but
					 * continuously re-blending a vehicle cannon pitch makes it lag or
					 * appear stuck until yaw changes.  Only negative-passenger turret
					 * yaw/pitch bones bypass the blend; everything else stays vanilla.
					 */
					if ( cent->currentState.NPC_class == CLASS_VEHICLE
						&& cent->m_pVehicle && cent->m_pVehicle->m_pVehicleInfo )
					{
						int turretNum;
						for ( turretNum = 0; turretNum < MAX_VEHICLE_TURRETS; turretNum++ )
						{
							turretStats_t *turretStats = &cent->m_pVehicle->m_pVehicleInfo->turret[turretNum];
							if ( turretStats->passengerNum < 0
								&& ((turretStats->yawBone && !Q_stricmp(boneName, turretStats->yawBone))
									|| (turretStats->pitchBone && !Q_stricmp(boneName, turretStats->pitchBone))) )
							{
								blendTime = 0;
								break;
							}
						}
					}

					trap_G2API_SetBoneAngles(cent->ghoul2, 0, boneName, boneAngles, flags, up, right, forward, cgs.gameModels, blendTime, cg.time);
				}
			}
		}

		switch (i)
		{
		case 0:
			bone = cent->currentState.boneIndex2;
			VectorCopy(cent->currentState.boneAngles2, boneAngles);
			break;
  
		case 1:
			bone = cent->currentState.boneIndex3;
			VectorCopy(cent->currentState.boneAngles3, boneAngles);
			break;
		case 2:
			bone = cent->currentState.boneIndex4;
			VectorCopy(cent->currentState.boneAngles4, boneAngles);
			break;
  
		default:
			break;
		}

		i++;
	}
}

/*
-------------------------
CG_G2SetHeadBlink
-------------------------
*/
static void CG_G2SetHeadBlink( centity_t *cent, qboolean bStart, qboolean scripted )
{
	vec3_t	desiredAngles;
	int blendTime = 80;
	qboolean bWink = qfalse;
	const int hReye = trap_G2API_AddBolt( cent->ghoul2, 0, "reye" );
	const int hLeye = trap_G2API_AddBolt( cent->ghoul2, 0, "leye" );

	if (hLeye == -1)
	{
		return;
	}

	VectorClear(desiredAngles);

	if (bStart)
	{
		desiredAngles[YAW] = -50;
		if ( !scripted && random() > 0.95f )
		{
			bWink = qtrue;
			blendTime /=3;
		}
	}
	trap_G2API_SetBoneAngles( cent->ghoul2, 0, "leye", desiredAngles,
		BONE_ANGLES_POSTMULT, POSITIVE_Y, POSITIVE_Z, POSITIVE_X, NULL, blendTime, cg.time ); 

	if (hReye == -1)
	{
		return;
	}
	
	if (!bWink)
	{
		trap_G2API_SetBoneAngles( cent->ghoul2, 0, "reye", desiredAngles,
			BONE_ANGLES_POSTMULT, POSITIVE_Y, POSITIVE_Z, POSITIVE_X, NULL, blendTime, cg.time ); 
	}
}

/*
-------------------------
CG_G2SetHeadAnims
-------------------------
*/
static void CG_G2SetHeadAnim( centity_t *cent, int anim )
{
	const int blendTime = 50;
	const animation_t *animations = bgAllAnims[cent->localAnimIndex].anims;
	int	animFlags = BONE_ANIM_OVERRIDE ;//| BONE_ANIM_BLEND;
	// animSpeed is 1.0 if the frameLerp (ms/frame) is 50 (20 fps).
//	float		timeScaleMod = (cg_timescale.value&&gent&&gent->s.clientNum==0&&!player_locked&&!MatrixMode&&gent->client->ps.forcePowersActive&(1<<FP_SPEED))?(1.0/cg_timescale.value):1.0;
	const float		timeScaleMod = (cg_timescale.value)?(1.0/cg_timescale.value):1.0;
	float animSpeed = 50.0f / animations[anim].frameLerp * timeScaleMod;
	int	firstFrame;
	int	lastFrame;

	if (animations[anim].numFrames <= 0)
	{
		return;
	}
	if (anim == FACE_DEAD)
	{
		animFlags |= BONE_ANIM_OVERRIDE_FREEZE;
	}
	// animSpeed is 1.0 if the frameLerp (ms/frame) is 50 (20 fps).
	if ( animSpeed < 0 )
	{//play anim backwards
		
		lastFrame = animations[anim].firstFrame -1;
		firstFrame = (animations[anim].numFrames -1) + animations[anim].firstFrame ;
	}
	else
	{
		firstFrame = animations[anim].firstFrame;
		lastFrame = (animations[anim].numFrames) + animations[anim].firstFrame;
	}

	// first decide if we are doing an animation on the head already
//	int startFrame, endFrame;
//	const qboolean animatingHead =  gi.G2API_GetAnimRangeIndex(&gent->ghoul2[gent->playerModel], cent->gent->faceBone, &startFrame, &endFrame);
	
//	if (!animatingHead || ( animations[anim].firstFrame != startFrame ) )// only set the anim if we aren't going to do the same animation again
	{
	//	gi.G2API_SetBoneAnimIndex(&gent->ghoul2[gent->playerModel], cent->gent->faceBone,
	//		firstFrame, lastFrame, animFlags, animSpeed, cg.time, -1, blendTime);
		trap_G2API_SetBoneAnim(cent->ghoul2, 0, "face", firstFrame, lastFrame, animFlags, animSpeed,
			cg.time, -1, blendTime);
	}
}

qboolean CG_G2PlayerHeadAnims( centity_t *cent )
{
	int scriptedAnim, scriptedEyes;
	clientInfo_t *ci = NULL;
	int anim = -1;
	int voiceVolume = 0;

	if(cent->localAnimIndex > 1)
	{ //only do this for humanoids
		return qfalse;
	}
	
	if (cent->noFace)
	{	// i don't have a face
		return qfalse;
	}

	if (cent->currentState.number < MAX_CLIENTS)
	{
		ci = &cgs.clientinfo[cent->currentState.number];
	}
	else
	{
		ci = cent->npcClient;
	}

	if (!ci)
	{
		return qfalse;
	}

	CG_CampaignFace(cent, &scriptedAnim, &scriptedEyes);
	if (!(cent->currentState.eFlags & EF_DEAD) && scriptedEyes >= 0)
	{
		CG_G2SetHeadBlink(cent, scriptedEyes != 0, qtrue);
		ci->facial_blink = cg.time + 4000;
	}

	if ( cent->currentState.eFlags & EF_DEAD )
	{//Dead people close their eyes and don't make faces!
		anim = FACE_DEAD;
		ci->facial_blink = -1;
	}
	else 
	{
		if (!ci->facial_blink)
		{	// set the timers
			ci->facial_blink = cg.time + flrand(4000.0, 8000.0);
			ci->facial_frown = cg.time + flrand(6000.0, 10000.0);
			ci->facial_aux = cg.time + flrand(6000.0, 10000.0);
		}
		
		//are we blinking?
		if (ci->facial_blink < 0)
		{	// yes, check if we are we done blinking ?
			if (-(ci->facial_blink) < cg.time)
			{	// yes, so reset blink timer
				ci->facial_blink = cg.time + flrand(4000.0, 8000.0);
				CG_G2SetHeadBlink( cent, qfalse, qfalse );	//stop the blink
			}
		}
		else // no we aren't blinking 
		{	
			if (ci->facial_blink < cg.time)// but should we start ?
			{
				CG_G2SetHeadBlink( cent, qtrue, qfalse );
				if (ci->facial_blink == 1)
				{//requested to stay shut by SET_FACEEYESCLOSED
					ci->facial_blink = -(cg.time + 99999999.0f);// set blink timer
				}
				else
				{
					ci->facial_blink = -(cg.time + 300.0f);// set blink timer
				}
			} 
		}
		
		voiceVolume = trap_S_GetVoiceVolume(cent->currentState.number);

		if (voiceVolume > 0)	// if we aren't talking, then it will be 0, -1 for talking but paused
		{
			anim = FACE_TALK1 + voiceVolume -1;
		}
		else if (voiceVolume == 0)	//don't do aux if in a slient part of speech
		{//not talking
			if (ci->facial_aux < 0)	// are we auxing ?
			{	//yes
				if (-(ci->facial_aux) < cg.time)// are we done auxing ?
				{	// yes, reset aux timer
					ci->facial_aux = cg.time + flrand(7000.0, 10000.0);
				}
				else
				{	// not yet, so choose aux
					anim = FACE_ALERT;
				}
			}
			else // no we aren't auxing 
			{	// but should we start ?
				if (ci->facial_aux < cg.time)
				{//yes
					anim = FACE_ALERT;
					// set aux timer
					ci->facial_aux = -(cg.time + 2000.0);
				} 
			}	
			
			if (anim != -1)	//we we are auxing, see if we should override with a frown
			{	
				if (ci->facial_frown < 0)// are we frowning ?
				{	// yes, 
					if (-(ci->facial_frown) < cg.time)//are we done frowning ?
					{	// yes, reset frown timer
						ci->facial_frown = cg.time + flrand(7000.0, 10000.0);
					}
					else 
					{	// not yet, so choose frown
						anim = FACE_FROWN;
					}
				}
				else// no we aren't frowning 
				{	// but should we start ?
					if (ci->facial_frown < cg.time)
					{
						anim = FACE_FROWN;
						// set frown timer
						ci->facial_frown = -(cg.time + 2000.0);
					}
				}
			}

		}//talking
	}//dead
	if (!(cent->currentState.eFlags & EF_DEAD) && scriptedAnim >= 0) anim = scriptedAnim;
	if (anim != -1)
	{
		CG_G2SetHeadAnim( cent, anim );
		return qtrue;
	}
	return qfalse;
}


static void CG_G2PlayerAngles( centity_t *cent, vec3_t legs[3], vec3_t legsAngles)
{
	clientInfo_t *ci;

	//rww - now do ragdoll stuff
	if ((cent->currentState.eFlags & EF_DEAD) || (cent->currentState.eFlags & EF_RAG))
	{
		vec3_t forcedAngles;

		VectorClear(forcedAngles);
		forcedAngles[YAW] = cent->lerpAngles[YAW];

		if (CG_RagDoll(cent, forcedAngles))
		{ //if we managed to go into the rag state, give our ent axis the forced angles and return.
			AnglesToAxis( forcedAngles, legs );
			VectorCopy(forcedAngles, legsAngles);
			return;
		}
	}
	else if (cent->isRagging)
	{//racc - disable rag doll.
		cent->isRagging = qfalse;
		trap_G2API_SetRagDoll(cent->ghoul2, NULL); //calling with null parms resets to no ragdoll.
	}

	if (CG_CampaignNoAngles(cent))
	{
		static const char *bones[] = { "cranium", "cervical", "thoracic", "upper_lumbar", "lower_lumbar" };
		int i;
		VectorCopy(cent->lerpAngles, legsAngles);
		legsAngles[PITCH] = legsAngles[ROLL] = 0;
		for (i = 0; i < (int)(sizeof(bones) / sizeof(bones[0])); ++i)
			trap_G2API_SetBoneAngles(cent->ghoul2, 0, bones[i], vec3_origin, BONE_ANGLES_POSTMULT,
				POSITIVE_X, NEGATIVE_Y, NEGATIVE_Z, cgs.gameModels, 0, cg.time);
		cent->pe.torso.pitchAngle = cent->pe.torso.yawAngle = 0;
		cent->pe.legs.pitchAngle = 0; cent->pe.legs.yawAngle = legsAngles[YAW];
		AnglesToAxis(legsAngles, legs);
		return;
	}

	if (cent->currentState.eType == ET_NPC)
	{
		ci = cent->npcClient;
		assert(ci);
	}
	else
	{
		ci = &cgs.clientinfo[cent->currentState.number];
	}

	if(!ci)
		return;

	//rww - Quite possibly the most arguments for a function ever.
	if (cent->localAnimIndex <= 1)
	{ //don't do these things on non-humanoids
		vec3_t lookAngles;
		entityState_t *emplaced = NULL;

		if (cent->currentState.hasLookTarget)
		{
			VectorSubtract(cg_entities[cent->currentState.lookTarget].lerpOrigin, cent->lerpOrigin, lookAngles);
			vectoangles(lookAngles, lookAngles);
			ci->lookTime = cg.time + 1000;
		}
		else
		{
			VectorCopy(cent->lerpAngles, lookAngles);
		}
		lookAngles[PITCH] = 0;

		if (cent->currentState.otherEntityNum2)
		{
			emplaced = &cg_entities[cent->currentState.otherEntityNum2].currentState;
		}

		BG_G2PlayerAngles(cent->ghoul2, ci->bolt_motion, &cent->currentState, cg.time,
			cent->lerpOrigin, cent->lerpAngles, legs, legsAngles, &cent->pe.torso.yawing, &cent->pe.torso.pitching,
			&cent->pe.legs.yawing, &cent->pe.torso.yawAngle, &cent->pe.torso.pitchAngle, &cent->pe.legs.yawAngle,
			cg.frametime, cent->turAngles, cent->modelScale, ci->legsAnim, ci->torsoAnim, &ci->corrTime,
			lookAngles, ci->lastHeadAngles, ci->lookTime, emplaced, &ci->superSmoothTime);

		if (cent->currentState.heldByClient && cent->currentState.heldByClient <= MAX_CLIENTS)
		{ //then put our arm in this client's hand
			//is index+1 because index 0 is valid.
			int heldByIndex = cent->currentState.heldByClient-1;
			centity_t *other = &cg_entities[heldByIndex];

			if (other && other->ghoul2 && ci->bolt_lhand)
			{
				mdxaBone_t boltMatrix;
				vec3_t boltOrg;

				trap_G2API_GetBoltMatrix(other->ghoul2, 0, ci->bolt_lhand, &boltMatrix, other->turAngles, other->lerpOrigin, cg.time, cgs.gameModels, other->modelScale);
				BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, boltOrg);

				BG_IK_MoveArm(cent->ghoul2, ci->bolt_lhand, cg.time, &cent->currentState,
					cent->currentState.torsoAnim/*BOTH_DEAD1*/, boltOrg, &cent->ikStatus, cent->lerpOrigin, cent->lerpAngles, cent->modelScale, 500, qfalse);
			}
		}
		else if (cent->ikStatus)
		{ //make sure we aren't IKing if we don't have anyone to hold onto us.
			BG_IK_MoveArm(cent->ghoul2, ci->bolt_lhand, cg.time, &cent->currentState,
				cent->currentState.torsoAnim/*BOTH_DEAD1*/, vec3_origin, &cent->ikStatus, cent->lerpOrigin, cent->lerpAngles, cent->modelScale, 500, qtrue);
		}
	}
	else if ( cent->m_pVehicle && cent->m_pVehicle->m_pVehicleInfo->type == VH_WALKER )
	{
		vec3_t lookAngles;

		VectorCopy(cent->lerpAngles, legsAngles);
		legsAngles[PITCH] = 0;
		AnglesToAxis( legsAngles, legs );

		VectorCopy(cent->lerpAngles, lookAngles);
		lookAngles[YAW] = lookAngles[ROLL] = 0;

		BG_G2ATSTAngles( cent->ghoul2, cg.time, lookAngles );
	}
	else
	{
		if (cent->currentState.eType == ET_NPC &&
			cent->currentState.NPC_class == CLASS_VEHICLE &&
			cent->m_pVehicle &&
			cent->m_pVehicle->m_pVehicleInfo->type == VH_FIGHTER)
		{ //fighters actually want to take pitch and roll into account for the axial angles
			VectorCopy(cent->lerpAngles, legsAngles);
			AnglesToAxis( legsAngles, legs );
		}
		else if (cent->currentState.eType == ET_NPC &&
			cent->currentState.m_iVehicleNum &&
			cent->currentState.NPC_class != CLASS_VEHICLE )
		{ //an NPC bolted to a vehicle should use the full angles
			VectorCopy(cent->lerpAngles, legsAngles);
			AnglesToAxis( legsAngles, legs );
		}
		else
		{
			vec3_t nhAngles;

			if (cent->currentState.eType == ET_NPC &&
				cent->currentState.NPC_class == CLASS_VEHICLE &&
				cent->m_pVehicle &&
				cent->m_pVehicle->m_pVehicleInfo->type == VH_SPEEDER)
			{ //yeah, a hack, sorry.
				VectorSet(nhAngles, 0, cent->lerpAngles[YAW], cent->lerpAngles[ROLL]);
			}
			else
			{
				VectorSet(nhAngles, 0, cent->lerpAngles[YAW], 0);
			}
			AnglesToAxis( nhAngles, legs );
		}
	}

	//See if we have any bone angles sent from the server
	CG_G2ServerBoneAngles(cent);
}
//==========================================================================

/*
===============
CG_TrailItem
===============
*/
#if 0
static void CG_TrailItem( centity_t *cent, qhandle_t hModel ) {
	refEntity_t		ent;
	vec3_t			angles;
	vec3_t			axis[3];

	VectorCopy( cent->lerpAngles, angles );
	angles[PITCH] = 0;
	angles[ROLL] = 0;
	AnglesToAxis( angles, axis );

	memset( &ent, 0, sizeof( ent ) );
	VectorMA( cent->lerpOrigin, -16, axis[0], ent.origin );
	ent.origin[2] += 16;
	angles[YAW] += 90;
	AnglesToAxis( angles, ent.axis );

	ent.hModel = hModel;
	trap_R_AddRefEntityToScene( &ent );
}
#endif


/*
===============
CG_PlayerFlag
===============
*/
static void CG_PlayerFlag( centity_t *cent, qhandle_t hModel ) {
	refEntity_t		ent;
	vec3_t			angles;
	vec3_t			axis[3];
	vec3_t			boltOrg, tAng, getAng, right;
	mdxaBone_t		boltMatrix;
	clientInfo_t	*ci;

	//[TrueView]
	if (cent->currentState.number == cg.snap->ps.clientNum 
		&& !cg.renderingThirdPerson && !cg_trueguns.integer 
		&& cg.snap->ps.weapon != WP_SABER)
	/*
	if (cent->currentState.number == cg.snap->ps.clientNum &&
		!cg.renderingThirdPerson)
	*/
	//[/TrueView]
	{
		return;
	}

	if (!cent->ghoul2)
	{
		return;
	}

	if (cent->currentState.eType == ET_NPC)
	{
		ci = cent->npcClient;
		assert(ci);
	}
	else
	{
		ci = &cgs.clientinfo[cent->currentState.number];
	}

	VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

	trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_llumbar, &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
	BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, boltOrg);

	BG_GiveMeVectorFromMatrix(&boltMatrix, POSITIVE_X, tAng);
	vectoangles(tAng, tAng);

	VectorCopy(cent->lerpAngles, angles);

	boltOrg[2] -= 12;
	VectorSet(getAng, 0, cent->lerpAngles[1], 0);
	AngleVectors(getAng, 0, right, 0);
	boltOrg[0] += right[0]*8;
	boltOrg[1] += right[1]*8;
	boltOrg[2] += right[2]*8;

	angles[PITCH] = -cent->lerpAngles[PITCH]/2-30;
	angles[YAW] = tAng[YAW]+270;

	AnglesToAxis(angles, axis);

	memset( &ent, 0, sizeof( ent ) );
	VectorMA( boltOrg, 24, axis[0], ent.origin );

	angles[ROLL] += 20;
	AnglesToAxis( angles, ent.axis );

	ent.hModel = hModel;

	ent.modelScale[0] = 0.5;
	ent.modelScale[1] = 0.5;
	ent.modelScale[2] = 0.5;
	ScaleModelAxis(&ent);

	/*
	if (cent->currentState.number == cg.snap->ps.clientNum)
	{ //If we're the current client (in third person), render the flag on our back transparently
		ent.renderfx |= RF_FORCE_ENT_ALPHA;
		ent.shaderRGBA[3] = 100;
	}
	*/
	//FIXME: Not doing this at the moment because sorting totally messes up

			
										  
							
	  
	trap_R_AddRefEntityToScene( &ent );
}


/*
===============
CG_PlayerPowerups
===============
*/
static void CG_PlayerPowerups( centity_t *cent, refEntity_t *torso ) {
	int		powerups;
	clientInfo_t	*ci;

	powerups = cent->currentState.powerups;
	if ( !powerups ) {
		return;
	}

	// quad gives a dlight
//	if ( powerups & ( 1 << PW_QUAD ) ) {
//		trap_R_AddLightToScene( cent->lerpOrigin, 200 + (rand()&31), 0.2f, 0.2f, 1 );
//	}

	if (cent->currentState.eType == ET_NPC)
	{
		ci = cent->npcClient;
		assert(ci);
	}
	else
	{
		ci = &cgs.clientinfo[ cent->currentState.clientNum ];
	}
	// redflag
	if ( powerups & ( 1 << PW_REDFLAG ) ) {
		CG_PlayerFlag( cent, cgs.media.redFlagModel );
		trap_R_AddLightToScene( cent->lerpOrigin, 200 + (rand()&31), 1.0, 0.2f, 0.2f );
	}

	// blueflag
	if ( powerups & ( 1 << PW_BLUEFLAG ) ) {
		CG_PlayerFlag( cent, cgs.media.blueFlagModel );
		trap_R_AddLightToScene( cent->lerpOrigin, 200 + (rand()&31), 0.2f, 0.2f, 1.0 );
	}

	// neutralflag
	if ( powerups & ( 1 << PW_NEUTRALFLAG ) ) {
		trap_R_AddLightToScene( cent->lerpOrigin, 200 + (rand()&31), 1.0, 1.0, 1.0 );
	}

	// haste leaves smoke trails
	/*
	if ( powerups & ( 1 << PW_HASTE ) ) {
		CG_HasteTrail( cent );
	}
	*/
}


/*
===============
CG_PlayerFloatSprite

Float a sprite over the player's head
===============
*/
static void CG_PlayerFloatSprite( centity_t *cent, qhandle_t shader ) {
	int				rf;
	refEntity_t		ent;

	if ( cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
		rf = RF_THIRD_PERSON;		// only show in mirrors
	} else {
		rf = 0;
	}

	memset( &ent, 0, sizeof( ent ) );
	VectorCopy( cent->lerpOrigin, ent.origin );
	ent.origin[2] += 48;
	ent.reType = RT_SPRITE;
	ent.customShader = shader;
	ent.radius = 10;
	ent.renderfx = rf;
	ent.shaderRGBA[0] = 255;
	ent.shaderRGBA[1] = 255;
	ent.shaderRGBA[2] = 255;
	ent.shaderRGBA[3] = 255;
			
										  
								  
	  
	trap_R_AddRefEntityToScene( &ent );
}



/*
===============
CG_PlayerFloatSprite

Same as above but allows custom RGBA values
===============
*/
#if 0
static void CG_PlayerFloatSpriteRGBA( centity_t *cent, qhandle_t shader, vec4_t rgba ) {
	int				rf;
	refEntity_t		ent;

	if ( cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
		rf = RF_THIRD_PERSON;		// only show in mirrors
	} else {
		rf = 0;
	}

	memset( &ent, 0, sizeof( ent ) );
	VectorCopy( cent->lerpOrigin, ent.origin );
	ent.origin[2] += 48;
	ent.reType = RT_SPRITE;
	ent.customShader = shader;
	ent.radius = 10;
	ent.renderfx = rf;
	ent.shaderRGBA[0] = rgba[0];
	ent.shaderRGBA[1] = rgba[1];
	ent.shaderRGBA[2] = rgba[2];
	ent.shaderRGBA[3] = rgba[3];
	trap_R_AddRefEntityToScene( &ent );
}
#endif


/*
===============
CG_PlayerSprites

Float sprites over the player's head
===============
*/
static void CG_PlayerSprites( centity_t *cent ) {
//	int		team;

	if (in_camera && BG_IsCooperativeGametype(cgs.gametype))
	{
		return; // Gameplay voice/chat markers do not belong in a campaign shot.
	}

	if (cg.snap &&
		CG_IsMindTricked(cent->currentState.trickedentindex, cg.snap->ps.clientNum))
	{
		return; //this entity is mind-tricking the current client, so don't render it
	}

//	if ( cent->currentState.eFlags & EF_CONNECTION ) {
//		CG_PlayerFloatSprite( cent, cgs.media.connectionShader );
//		return;
//	}

	if (cent->vChatTime > cg.time)
	{
		CG_PlayerFloatSprite( cent, cgs.media.vchatShader );
	}
																				   
										 
  
														
		 
  
//	else if ( cent->currentState.eType != ET_NPC && //don't draw talk balloons on NPCs
//		(cent->currentState.eFlags & EF_TALK) )
//	{
//		CG_PlayerFloatSprite( cent, cgs.media.balloonShader );
//		return;
//	}
}

/*
===============
CG_PlayerShadow

Returns the Z component of the surface being shadowed

  should it return a full plane instead of a Z?
===============
*/
#define	SHADOW_DISTANCE		128
static qboolean CG_PlayerShadow( centity_t *cent, float *shadowPlane ) {
	vec3_t		end, mins = {-15, -15, 0}, maxs = {15, 15, 2};
	trace_t		trace;
	float		alpha;
	float		radius = 24.0f;

	*shadowPlane = 0;

	if ( cg_shadows.integer == 0 ) {
		return qfalse;
	}

	// no shadows when cloaked
	if ( cent->currentState.powerups & ( 1 << PW_CLOAKED )) 
	{
		return qfalse;
	}
	
	if (cent->currentState.eFlags & EF_DEAD)
	{
		return qfalse;
	}

	if (CG_IsMindTricked(cent->currentState.trickedentindex, cg.snap->ps.clientNum))
	{
		return qfalse; //this entity is mind-tricking the current client, so don't render it
	}

	//[NPCSandCreature]
	if ( cent->currentState.NPC_class == CLASS_SAND_CREATURE )
	//wahoo  - disable shadows for el suckers, toerhwise a big blob of shadow shows up in the middle of nowhere
    {//sand creatures have no shadow 
        return qfalse;
    }
	//[/NPCSandCreature]

	if ( cg_shadows.integer == 1 )
	{//dropshadow
		if (cent->currentState.m_iVehicleNum &&
			cent->currentState.NPC_class != CLASS_VEHICLE )
		{//riding a vehicle, no dropshadow
			return qfalse;
		}
	}
	// send a trace down from the player to the ground
	VectorCopy( cent->lerpOrigin, end );
	if (cg_shadows.integer == 2)
	{ //stencil
		end[2] -= 4096.0f;

		trap_CM_BoxTrace( &trace, cent->lerpOrigin, end, mins, maxs, 0, MASK_PLAYERSOLID );

		if ( trace.fraction == 1.0 || trace.startsolid || trace.allsolid )
		{
			trace.endpos[2] = cent->lerpOrigin[2]-25.0f;
		}
	}
	else
	{
		end[2] -= SHADOW_DISTANCE;

		trap_CM_BoxTrace( &trace, cent->lerpOrigin, end, mins, maxs, 0, MASK_PLAYERSOLID );

		// no shadow if too high
		if ( trace.fraction == 1.0 || trace.startsolid || trace.allsolid ) {
			return qfalse;
		}
	}

	if (cg_shadows.integer == 2)
	{ //stencil shadows need plane to be on ground
		*shadowPlane = trace.endpos[2];
	}
	else
	{
		*shadowPlane = trace.endpos[2] + 1;
	}

	if ( cg_shadows.integer != 1 ) {	// no mark for stencil or projection shadows
		return qtrue;
	}

	// fade the shadow out with height
	alpha = 1.0 - trace.fraction;

	// bk0101022 - hack / FPE - bogus planes?
	//assert( DotProduct( trace.plane.normal, trace.plane.normal ) != 0.0f ) 

	// add the mark as a temporary, so it goes directly to the renderer
	// without taking a spot in the cg_marks array
	if ( cent->currentState.NPC_class == CLASS_REMOTE
		|| cent->currentState.NPC_class == CLASS_SEEKER )
	{
		radius = 8.0f;
	}
	CG_ImpactMark( cgs.media.shadowMarkShader, trace.endpos, trace.plane.normal, 
		cent->pe.legs.yawAngle, alpha,alpha,alpha,1, qfalse, radius, qtrue );

	return qtrue;
}


/*
===============
CG_PlayerSplash

Draw a mark at the water surface
===============
*/
static void CG_PlayerSplash( centity_t *cent ) {
	vec3_t		start, end;
	trace_t		trace;
	int			contents;
	polyVert_t	verts[4];

	if ( !cg_shadows.integer ) {
		return;
	}

	VectorCopy( cent->lerpOrigin, end );
	end[2] -= 24;

	// if the feet aren't in liquid, don't make a mark
	// this won't handle moving water brushes, but they wouldn't draw right anyway...
	contents = trap_CM_PointContents( end, 0 );
	if ( !( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) ) {
		return;
	}

	VectorCopy( cent->lerpOrigin, start );
	start[2] += 32;

	// if the head isn't out of liquid, don't make a mark
	contents = trap_CM_PointContents( start, 0 );
	if ( contents & ( CONTENTS_SOLID | CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
		return;
	}

	// trace down to find the surface
	trap_CM_BoxTrace( &trace, start, end, NULL, NULL, 0, ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) );

	if ( trace.fraction == 1.0 ) {
		return;
	}

	// create a mark polygon
	VectorCopy( trace.endpos, verts[0].xyz );
	verts[0].xyz[0] -= 32;
	verts[0].xyz[1] -= 32;
	verts[0].st[0] = 0;
	verts[0].st[1] = 0;
	verts[0].modulate[0] = 255;
	verts[0].modulate[1] = 255;
	verts[0].modulate[2] = 255;
	verts[0].modulate[3] = 255;

	VectorCopy( trace.endpos, verts[1].xyz );
	verts[1].xyz[0] -= 32;
	verts[1].xyz[1] += 32;
	verts[1].st[0] = 0;
	verts[1].st[1] = 1;
	verts[1].modulate[0] = 255;
	verts[1].modulate[1] = 255;
	verts[1].modulate[2] = 255;
	verts[1].modulate[3] = 255;

	VectorCopy( trace.endpos, verts[2].xyz );
	verts[2].xyz[0] += 32;
	verts[2].xyz[1] += 32;
	verts[2].st[0] = 1;
	verts[2].st[1] = 1;
	verts[2].modulate[0] = 255;
	verts[2].modulate[1] = 255;
	verts[2].modulate[2] = 255;
	verts[2].modulate[3] = 255;

	VectorCopy( trace.endpos, verts[3].xyz );
	verts[3].xyz[0] += 32;
	verts[3].xyz[1] -= 32;
	verts[3].st[0] = 1;
	verts[3].st[1] = 0;
	verts[3].modulate[0] = 255;
	verts[3].modulate[1] = 255;
	verts[3].modulate[2] = 255;
	verts[3].modulate[3] = 255;

	trap_R_AddPolyToScene( cgs.media.wakeMarkShader, 4, verts );
}

#define REFRACT_EFFECT_DURATION		200
static void CG_ForcePushBlur( vec3_t org, centity_t *cent )
{
	vec3_t fxDir;

	if (cent)
	{
		if (cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson)
		{
			VectorCopy(cg.refdef.viewaxis[0], fxDir);
		}
		else
		{
			AngleVectors(cent->lerpAngles, fxDir, NULL, NULL);
		}
	}
	else
	{
		VectorCopy(cg.refdef.viewaxis[0], fxDir);
	}

	if ( cgs.effects.forcePushBlur )
	{
		trap_FX_PlayEffectID( cgs.effects.forcePushBlur, org, fxDir, -1, -1 );
	}

	if (!cent || !cg_renderToTextureFX.integer)
	{
		localEntity_t	*ex;

		ex = CG_AllocLocalEntity();
		CG_MarkLocalEntityImportant(ex);
		ex->leType = LE_PUFF;
		ex->refEntity.reType = RT_SPRITE;
		ex->radius = 2.0f;
		ex->startTime = cg.time;
		ex->endTime = ex->startTime + 120;
		VectorCopy( org, ex->pos.trBase );
		ex->pos.trTime = cg.time;
		ex->pos.trType = TR_LINEAR;
		VectorScale( cg.refdef.viewaxis[1], 55, ex->pos.trDelta );
			
		ex->color[0] = 24;
		ex->color[1] = 32;
		ex->color[2] = 40;
		ex->refEntity.customShader = trap_R_RegisterShader( "gfx/effects/forcePush" );

		ex = CG_AllocLocalEntity();
		CG_MarkLocalEntityImportant(ex);
		ex->leType = LE_PUFF;
		ex->refEntity.reType = RT_SPRITE;
		ex->refEntity.rotation = 180.0f;
		ex->radius = 2.0f;
		ex->startTime = cg.time;
		ex->endTime = ex->startTime + 120;
		VectorCopy( org, ex->pos.trBase );
		ex->pos.trTime = cg.time;
		ex->pos.trType = TR_LINEAR;
		VectorScale( cg.refdef.viewaxis[1], -55, ex->pos.trDelta );
			
		ex->color[0] = 24;
		ex->color[1] = 32;
		ex->color[2] = 40;
		ex->refEntity.customShader = trap_R_RegisterShader( "gfx/effects/forcePush" );
	}
	else
	{ //superkewl "refraction" (well sort of) effect -rww
		refEntity_t ent;
		vec3_t ang;
		float scale;
		float vLen;
		float alpha;
		int tDif;

		if (!cent->bodyFadeTime)
		{ //the duration for the expansion and fade
			cent->bodyFadeTime = cg.time + REFRACT_EFFECT_DURATION;
		}

		//closer tDif is to 0, the closer we are to
		//being "done"
		tDif = (cent->bodyFadeTime - cg.time);

		if ((REFRACT_EFFECT_DURATION-tDif) < 200)
		{ //stop following the hand after a little and stay in a fixed spot
			//save the initial spot of the effect
			VectorCopy(org, cent->pushEffectOrigin);
		}

		// Push should expand outward, while Pull should contract inward.
		// PW_PULL marks the pull case here; the non-pull case is Force Push.
		if (cent->currentState.powerups & (1 << PW_PULL))
		{
			scale = (float)(tDif)*0.003f;
		}
		else
		{
			scale = (float)(REFRACT_EFFECT_DURATION-tDif)*0.003f;
		}

		if (scale > 1.0f)
		{
			scale = 1.0f;
		}
		else if (scale < 0.2f)
		{
			scale = 0.2f;
		}

		//start alpha at 244, fade to 10
		alpha = (float)tDif*0.488f;

		if (alpha > 244.0f)
		{
			alpha = 244.0f;
		}
		else if (alpha < 10.0f)
		{
			alpha = 10.0f;
		}

		memset( &ent, 0, sizeof( ent ) );
		ent.shaderTime = (cent->bodyFadeTime-REFRACT_EFFECT_DURATION) / 1000.0f;

		VectorCopy( cent->pushEffectOrigin, ent.origin );

		VectorSubtract(ent.origin, cg.refdef.vieworg, ent.axis[0]);
		vLen = VectorLength(ent.axis[0]);
		if (vLen <= 0.1f)
		{	// Entity is right on vieworg.  quit.
			return;
		}

		vectoangles(ent.axis[0], ang);
		ang[ROLL] += 180.0f;
		AnglesToAxis(ang, ent.axis);

		//radius must be a power of 2, and is the actual captured texture size
		if (vLen < 128)
		{
			ent.radius = 256;
		}
		else if (vLen < 256)
		{
			ent.radius = 128;
		}
		else if (vLen < 512)
		{
			ent.radius = 64;
		}
		else
		{
			ent.radius = 32;
		}

		VectorScale(ent.axis[0], scale, ent.axis[0]);
		VectorScale(ent.axis[1], scale, ent.axis[1]);
		VectorScale(ent.axis[2], scale, ent.axis[2]);

		
		
		VectorScale(ent.modelScale,100,ent.modelScale);
		ent.hModel = cgs.media.explosionModel;
		ent.customShader = cgs.media.refractionShader; //cgs.media.cloakedShader;
		ent.nonNormalizedAxes = qtrue;

		//make it partially transparent so it blends with the background
		ent.renderfx = (RF_DISTORTION|RF_FORCE_ENT_ALPHA);
		ent.shaderRGBA[0] = 255.0f;
		ent.shaderRGBA[1] = 255.0f;
		ent.shaderRGBA[2] = 255.0f;
		ent.shaderRGBA[3] = alpha;

		trap_R_AddRefEntityToScene( &ent );
	}
}

static void CG_ForcePushPullEffect( vec3_t org, centity_t *cent )
{
	vec3_t fxDir;

	if (cent)
	{
		if (cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson)
		{
			VectorCopy(cg.refdef.viewaxis[0], fxDir);
		}
		else
		{
			AngleVectors(cent->lerpAngles, fxDir, NULL, NULL);
		}
	}
	else
	{
		VectorCopy(cg.refdef.viewaxis[0], fxDir);
	}

	// FP_PULL uses the same effect as FP_PUSH, but played in the opposite direction.
	if (cent && (cent->currentState.powerups & (1 << PW_PULL)))
	{
		VectorScale(fxDir, -1.0f, fxDir);
	}

	if ( cgs.effects.forcePushBlur )
	{
		trap_FX_PlayEffectID( cgs.effects.forcePushBlur, org, fxDir, -1, -1 );
	}
}

static void CG_ForceExplodeBlur( vec3_t org, centity_t *cent )
{
	if (!cent || !cg_renderToTextureFX.integer)
	{
		localEntity_t	*ex;

		ex = CG_AllocLocalEntity();
		CG_MarkLocalEntityImportant(ex);
		ex->leType = LE_PUFF;
		ex->refEntity.reType = RT_SPRITE;
		ex->radius = 2.0f;
		ex->startTime = cg.time;
		ex->endTime = ex->startTime + 120;
		VectorCopy( org, ex->pos.trBase );
		ex->pos.trTime = cg.time;
		ex->pos.trType = TR_LINEAR;
		VectorScale( cg.refdef.viewaxis[1], 55, ex->pos.trDelta );
			
		ex->color[0] = 24;
		ex->color[1] = 32;
		ex->color[2] = 40;
		ex->refEntity.customShader = trap_R_RegisterShader( "gfx/effects/forcePush" );

		ex = CG_AllocLocalEntity();
		CG_MarkLocalEntityImportant(ex);
		ex->leType = LE_PUFF;
		ex->refEntity.reType = RT_SPRITE;
		ex->refEntity.rotation = 180.0f;
		ex->radius = 2.0f;
		ex->startTime = cg.time;
		ex->endTime = ex->startTime + 120;
		VectorCopy( org, ex->pos.trBase );
		ex->pos.trTime = cg.time;
		ex->pos.trType = TR_LINEAR;
		VectorScale( cg.refdef.viewaxis[1], -55, ex->pos.trDelta );
			
		ex->color[0] = 24;
		ex->color[1] = 32;
		ex->color[2] = 40;
		ex->refEntity.customShader = trap_R_RegisterShader( "gfx/effects/forcePush" );
	}
	else
	{ //superkewl "refraction" (well sort of) effect -rww
		refEntity_t ent;
		vec3_t ang;
		float scale;
		float vLen;
		float alpha;
		int tDif;

		if (!cent->bodyFadeTime)
		{ //the duration for the expansion and fade
			cent->bodyFadeTime = cg.time + REFRACT_EFFECT_DURATION;
		}

		//closer tDif is to 0, the closer we are to
		//being "done"
		tDif = (cent->bodyFadeTime - cg.time);

		if ((REFRACT_EFFECT_DURATION-tDif) < 200)
		{ //stop following the hand after a little and stay in a fixed spot
			//save the initial spot of the effect
			VectorCopy(org, cent->pushEffectOrigin);
		}

		// Push should expand outward, while Pull should contract inward.
		// PW_PULL marks the pull case here; the non-pull case is Force Push.
		if (cent->currentState.powerups & (1 << PW_PULL))
		{
			scale = (float)(tDif)*0.003f;
		}
		else
		{
			scale = (float)(REFRACT_EFFECT_DURATION-tDif)*0.003f;
		}

		if (scale > 1.0f)
		{
			scale = 1.0f;
		}
		else if (scale < 0.2f)
		{
			scale = 0.2f;
		}

		//start alpha at 244, fade to 10
		alpha = (float)tDif*0.488f;

		if (alpha > 244.0f)
		{
			alpha = 244.0f;
		}
		else if (alpha < 10.0f)
		{
			alpha = 10.0f;
		}

		memset( &ent, 0, sizeof( ent ) );
		ent.shaderTime = (cent->bodyFadeTime-REFRACT_EFFECT_DURATION) / 1000.0f;

		VectorCopy( cent->pushEffectOrigin, ent.origin );

		VectorSubtract(ent.origin, cg.refdef.vieworg, ent.axis[0]);
		vLen = VectorLength(ent.axis[0]);
		if (vLen <= 0.1f)
		{	// Entity is right on vieworg.  quit.
			return;
		}

		vectoangles(ent.axis[0], ang);
		ang[ROLL] += 180.0f;
		AnglesToAxis(ang, ent.axis);

		//radius must be a power of 2, and is the actual captured texture size
		if (vLen < 128)
		{
			ent.radius = 256;
		}
		else if (vLen < 256)
		{
			ent.radius = 128;
		}
		else if (vLen < 512)
		{
			ent.radius = 64;
		}
		else
		{
			ent.radius = 32;
		}

		VectorScale(ent.axis[0], scale, ent.axis[0]);
		VectorScale(ent.axis[1], scale, ent.axis[1]);
		VectorScale(ent.axis[2], scale, ent.axis[2]);

		
		
		VectorScale(ent.modelScale,100,ent.modelScale);
		ent.hModel = cgs.media.explosionModel;
		ent.customShader = cgs.media.refractionShader; //cgs.media.cloakedShader;
		ent.nonNormalizedAxes = qtrue;

		//make it partially transparent so it blends with the background
		ent.renderfx = (RF_DISTORTION|RF_FORCE_ENT_ALPHA);
		ent.shaderRGBA[0] = 255.0f;
		ent.shaderRGBA[1] = 255.0f;
		ent.shaderRGBA[2] = 255.0f;
		ent.shaderRGBA[3] = alpha;

		trap_R_AddRefEntityToScene( &ent );
	}
}
static const char *cg_pushBoneNames[] =
{
	"cranium",
	"lower_lumbar",
	"rhand",
	"lhand",
	"ltibia",
	"rtibia",
	"lradius",
	"rradius",
	NULL
};

static void CG_ForcePushBodyBlur( centity_t *cent )
{
	vec3_t fxOrg;
	mdxaBone_t	boltMatrix;
	int bolt;
	int i;

	if (cent->localAnimIndex > 1)
	{ //Sorry, the humanoid IS IN ANOTHER CASTLE.
		return;
	}

	if (cg.snap &&
		CG_IsMindTricked(cent->currentState.trickedentindex, cg.snap->ps.clientNum))
	{
		return; //this entity is mind-tricking the current client, so don't render it
	}

	assert(cent->ghoul2);

	for (i = 0; cg_pushBoneNames[i]; i++)
	{ //go through all the bones we want to put a blur effect on
		bolt = trap_G2API_AddBolt(cent->ghoul2, 0, cg_pushBoneNames[i]);

		if (bolt == -1)
		{
			assert(!"You've got an invalid bone/bolt name in cg_pushBoneNames");
			continue;
		}

		trap_G2API_GetBoltMatrix(cent->ghoul2, 0, bolt, &boltMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
		BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, fxOrg);

		//standard effect, don't be refractive (for now)
		CG_ForcePushBlur(fxOrg, NULL);
	}
}
static void CG_ForceGraspEffect( vec3_t org )
{
	localEntity_t	*ex;
	float wv = sin( cg.time * 0.004f ) * 0.08f + 0.1f;

	ex = CG_AllocLocalEntity();
	CG_MarkLocalEntityImportant(ex);
	ex->leType = LE_PUFF;
	ex->refEntity.reType = RT_SPRITE;
	ex->radius = 2.0f;
	ex->startTime = cg.time;
	ex->endTime = ex->startTime + 120;
	VectorCopy( org, ex->pos.trBase );
	ex->pos.trTime = cg.time;
	ex->pos.trType = TR_LINEAR;
	VectorScale( cg.refdef.viewaxis[1], 55, ex->pos.trDelta );
	ex->color[0] = 0;
	ex->color[1] =  200+((wv*255));		
	ex->color[2] = 0;
	if (ex->color[1] > 255)
	{
		ex->color[1] = 255;
	}

	ex->refEntity.customShader = trap_R_RegisterShader( "gfx/effects/forcePush" );

	ex = CG_AllocLocalEntity();
	CG_MarkLocalEntityImportant(ex);
	ex->leType = LE_PUFF;
	ex->refEntity.reType = RT_SPRITE;
	ex->refEntity.rotation = 180.0f;
	ex->radius = 2.0f;
	ex->startTime = cg.time;
	ex->endTime = ex->startTime + 120;
	VectorCopy( org, ex->pos.trBase );
	ex->pos.trTime = cg.time;
	ex->pos.trType = TR_LINEAR;
	VectorScale( cg.refdef.viewaxis[1], -55, ex->pos.trDelta );

	/*
	ex->color[0] = 200+((wv*255));
	if (ex->color[0] > 255)
	{
		ex->color[0] = 255;
	}
	*/
	ex->color[0] = 255;
	ex->color[1] = 255;
	ex->color[2] = 255;
	ex->refEntity.customShader = cgs.media.greenSaberGlowShader;//trap_R_RegisterShader( "gfx/effects/forcePush" );
}
static void CG_ForceGripEffect( vec3_t org )
{
	localEntity_t	*ex;
	float wv = sin( cg.time * 0.004f ) * 0.08f + 0.1f;

	ex = CG_AllocLocalEntity();
	CG_MarkLocalEntityImportant(ex);
	ex->leType = LE_PUFF;
	ex->refEntity.reType = RT_SPRITE;
	ex->radius = 2.0f;
	ex->startTime = cg.time;
	ex->endTime = ex->startTime + 120;
	VectorCopy( org, ex->pos.trBase );
	ex->pos.trTime = cg.time;
	ex->pos.trType = TR_LINEAR;
	VectorScale( cg.refdef.viewaxis[1], 55, ex->pos.trDelta );
		
	ex->color[0] = 200+((wv*255));
	if (ex->color[0] > 255)
	{
		ex->color[0] = 255;
	}
	ex->color[1] = 0;
	ex->color[2] = 0;
	ex->refEntity.customShader = trap_R_RegisterShader( "gfx/effects/forcePush" );

	ex = CG_AllocLocalEntity();
	CG_MarkLocalEntityImportant(ex);
	ex->leType = LE_PUFF;
	ex->refEntity.reType = RT_SPRITE;
	ex->refEntity.rotation = 180.0f;
	ex->radius = 2.0f;
	ex->startTime = cg.time;
	ex->endTime = ex->startTime + 120;
	VectorCopy( org, ex->pos.trBase );
	ex->pos.trTime = cg.time;
	ex->pos.trType = TR_LINEAR;
	VectorScale( cg.refdef.viewaxis[1], -55, ex->pos.trDelta );

	/*
	ex->color[0] = 200+((wv*255));
	if (ex->color[0] > 255)
	{
		ex->color[0] = 255;
	}
	*/
	ex->color[0] = 255;
	ex->color[1] = 255;
	ex->color[2] = 255;
	ex->refEntity.customShader = cgs.media.redSaberGlowShader;//trap_R_RegisterShader( "gfx/effects/forcePush" );
}


/*
===============
CG_AddRefEntityWithPowerups

Adds a piece with modifications or duplications for powerups
Also called by CG_Missile for quad rockets, but nobody can tell...
===============
*/
void CG_AddRefEntityWithPowerups( refEntity_t *ent, entityState_t *state, int team ) {

    /* Vehicle missiles carry G_VehMuzzleFireFX's fired-muzzle bitmask in
     * trickedentindex. It is not a Force Mind Trick recipient mask. Reading
     * it as one hides muzzle 1 from client 0, muzzle 2 from client 1, etc. */
    const qboolean vehicleMissile = state->eType == ET_MISSILE &&
        (state->eFlags & EF_JETPACK_ACTIVE);

    if (!vehicleMissile && CG_IsMindTricked(state->trickedentindex, cg.snap->ps.clientNum))
	{
		return; //this entity is mind-tricking the current client, so don't render it
	}

	trap_R_AddRefEntityToScene( ent );
}

#define MAX_SHIELD_TIME	2000.0
#define MIN_SHIELD_TIME	2000.0


void CG_PlayerShieldHit(int entitynum, vec3_t dir, int amount)
{
	centity_t *cent;
	int	time;

	if (entitynum<0 || entitynum >= MAX_GENTITIES)
	{
		return;
	}

	cent = &cg_entities[entitynum];

	if (amount > 100)
	{
		time = cg.time + MAX_SHIELD_TIME;		// 2 sec.
	}
	else
	{
		time = cg.time + 500 + amount*15;
	}

	if (time > cent->damageTime)
	{
		cent->damageTime = time;
		VectorScale(dir, -1, dir);
		vectoangles(dir, cent->damageAngles);
	}
}


void CG_DrawPlayerShield(centity_t *cent, vec3_t origin)
{
	refEntity_t ent;
	int			alpha;
	float		scale;
	
	// Don't draw the shield when the player is dead.
	if (cent->currentState.eFlags & EF_DEAD)
	{
		return;
	}

	memset( &ent, 0, sizeof( ent ) );

	VectorCopy( origin, ent.origin );
	ent.origin[2] += 10.0;
	AnglesToAxis( cent->damageAngles, ent.axis );

	alpha = 255.0 * ((cent->damageTime - cg.time) / MIN_SHIELD_TIME) + random()*16;
	if (alpha>255)
		alpha=255;

	// Make it bigger, but tighter if more solid
	scale = 1.4 - ((float)alpha*(0.4/255.0));		// Range from 1.0 to 1.4
	VectorScale( ent.axis[0], scale, ent.axis[0] );
	VectorScale( ent.axis[1], scale, ent.axis[1] );
	VectorScale( ent.axis[2], scale, ent.axis[2] );

	ent.hModel = cgs.media.halfShieldModel;
	ent.customShader = cgs.media.halfShieldShader;
	ent.shaderRGBA[0] = alpha;
	ent.shaderRGBA[1] = alpha;
	ent.shaderRGBA[2] = alpha;
	ent.shaderRGBA[3] = 255;
	trap_R_AddRefEntityToScene( &ent );
}


void CG_PlayerHitFX(centity_t *cent)
{
	// only do the below fx if the cent in question is...uh...me, and it's first person.
	if (cent->currentState.clientNum != cg.predictedPlayerState.clientNum || cg.renderingThirdPerson)
	{
		if (cent->damageTime > cg.time
			&& cent->currentState.NPC_class != CLASS_VEHICLE )
		{
			CG_DrawPlayerShield(cent, cent->lerpOrigin);
		}

		return;
	}
}



/*
=================
CG_LightVerts
=================
*/
int CG_LightVerts( vec3_t normal, int numVerts, polyVert_t *verts )
{
	int				i, j;
	float			incoming;
	vec3_t			ambientLight;
	vec3_t			lightDir;
	vec3_t			directedLight;

	trap_R_LightForPoint( verts[0].xyz, ambientLight, directedLight, lightDir );

	for (i = 0; i < numVerts; i++) {
		incoming = DotProduct (normal, lightDir);
		if ( incoming <= 0 ) {
			verts[i].modulate[0] = ambientLight[0];
			verts[i].modulate[1] = ambientLight[1];
			verts[i].modulate[2] = ambientLight[2];
			verts[i].modulate[3] = 255;
			continue;
		} 
		j = ( ambientLight[0] + incoming * directedLight[0] );
		if ( j > 255 ) {
			j = 255;
		}
		verts[i].modulate[0] = j;

		j = ( ambientLight[1] + incoming * directedLight[1] );
		if ( j > 255 ) {
			j = 255;
		}
		verts[i].modulate[1] = j;

		j = ( ambientLight[2] + incoming * directedLight[2] );
		if ( j > 255 ) {
			j = 255;
		}
		verts[i].modulate[2] = j;

		verts[i].modulate[3] = 255;
	}
	return qtrue;
}


//[RGBSabers]
void RGB_LerpColor(vec3_t from, vec3_t to, float frac, vec3_t out)
{
	vec3_t diff;
	int i;

	VectorSubtract(to,from,diff);

	VectorCopy(from,out);

	for(i=0;i<3;i++)
		out[i] += diff[i] * frac;

}

int getint(char **buf)
{
	double temp;
	temp = strtod(*buf,buf);
	return (int)temp;
}

void ParseRGBSaber(char * str, vec3_t c)
{
	char *p = str;
	int i;

	for(i=0;i<3;i++)
	{
		c[i] = getint(&p);
		p++;
	}
}

void CG_ParseScriptedSaber(char *script, clientInfo_t *ci, int snum)
{
	int n =0,l;
	char *p = script;

	l = strlen(p);
	p++; //skip the 1st ':'

	while(p[0] && p-script < l && n<10)
	{
		ParseRGBSaber(p,ci->ScriptedColors[n][snum]);
		while(p[0]!=':')
			p++;
		p++;            //skipped 1st point 

		ci->ScriptedTimes[n][snum] = getint(&p);
		
		p++;
		n++;
	}
	ci->ScriptedNum[snum] = n;
}

void RGB_AdjustSciptedSaberColor(clientInfo_t *ci, vec3_t color, int n)
{
	int actual;
	float frac;

	if(!ci->ScriptedStartTime[n])
	{
		ci->ScriptedActualNum[n] = 0;
		ci->ScriptedStartTime[n] = cg.time;
		ci->ScriptedEndTime[n] = cg.time + ci->ScriptedTimes[0][n];
	}
	else if(ci->ScriptedEndTime[n] < cg.time)
	{
		ci->ScriptedActualNum[n] = (ci->ScriptedActualNum[n] + 1) % ci->ScriptedNum[n];
		actual = ci->ScriptedActualNum[n];
		ci->ScriptedStartTime[n] = cg.time;
		ci->ScriptedEndTime[n] = cg.time + ci->ScriptedTimes[actual][n];
	}

	actual = ci->ScriptedActualNum[n];

	frac = (float)(cg.time - ci->ScriptedStartTime[n]) / (float)(ci->ScriptedEndTime[n] - ci->ScriptedStartTime[n]);


	if(actual+1 != ci->ScriptedNum[n])
		RGB_LerpColor(ci->ScriptedColors[actual][n], ci->ScriptedColors[actual+1][n], frac, color);
	else
		RGB_LerpColor(ci->ScriptedColors[actual][n], ci->ScriptedColors[0][n], frac, color);

}



#define PIMP_MIN_INTESITY 120

void RGB_RandomRGB(vec3_t c)
{
	int i;
	for(i=0;i<3;i++)
		c[i]=0;

	while(c[0]+c[1]+c[2] < PIMP_MIN_INTESITY)
		for(i=0;i<3;i++)
			c[i] = rand() % 255;

}

void RGB_AdjustPimpSaberColor(clientInfo_t *ci, vec3_t color, int n)
{
	int time;
	float frac;

	if(!ci->PimpStartTime[n])
	{
		ci->PimpStartTime[n] = cg.time;
		RGB_RandomRGB(ci->PimpColorFrom[n]);
		RGB_RandomRGB(ci->PimpColorTo[n]);
		time = 250 + rand()%250;
//		time = 500 + rand()%250;
		ci->PimpEndTime[n] = cg.time + time;
	}
	else if(ci->PimpEndTime[n] < cg.time)
	{
		VectorCopy(ci->PimpColorTo[n], ci->PimpColorFrom[n]);
		RGB_RandomRGB(ci->PimpColorTo[n]);
		time = 250 + rand()%250;
		ci->PimpStartTime[n] = cg.time;
		ci->PimpEndTime[n] = cg.time + time;
	}

	frac = (float)(cg.time - ci->PimpStartTime[n]) / (float)(ci->PimpEndTime[n] - ci->PimpStartTime[n]);

//	Com_Printf("frac : %f\n",frac);

	RGB_LerpColor(ci->PimpColorFrom[n], ci->PimpColorTo[n], frac, color);

}


static void CG_RGBForSaberColor( saber_colors_t color, vec3_t rgb, int cnum, int bnum )
//[/RGBSabers]
{
	cnum = CG_CampaignSaberColorClient(cnum);
	switch( color )
	{
		case SABER_RED:
			VectorSet( rgb, 1.0f, 0.2f, 0.2f );
			break;
		case SABER_ORANGE:
			VectorSet( rgb, 1.0f, 0.5f, 0.1f );
			break;
		case SABER_YELLOW:
			VectorSet( rgb, 1.0f, 1.0f, 0.2f );
			break;
		case SABER_GREEN:
			VectorSet( rgb, 0.2f, 1.0f, 0.2f );
			break;
		case SABER_BLUE:
			VectorSet( rgb, 0.2f, 0.2f, 1.0f );
			break;
		case SABER_PURPLE:
			VectorSet( rgb, 1.0f, 0.2f, 1.0f );
			break;
		case SABER_CYAN:
			VectorSet( rgb, 0.2f, 1.0f, 1.0f );
			break;
//[RGBSabers]
		case SABER_RGB:
			{
				if(cnum < MAX_CLIENTS)
				{
					int i;
					clientInfo_t *ci = &cgs.clientinfo[cnum];

					if(bnum == 0)
						VectorCopy(ci->rgb1, rgb);
					else
						VectorCopy(ci->rgb2, rgb);
					for(i=0;i<3;i++)
						rgb[i]/=255;
				}
				else
					VectorSet( rgb, 0.2f, 0.4f, 1.0f );
			}
			break;
		case SABER_PIMP:
			{
				if(cnum < MAX_CLIENTS)
				{
					int i;
					clientInfo_t *ci = &cgs.clientinfo[cnum];

					RGB_AdjustPimpSaberColor(ci, rgb,bnum);

					for(i=0;i<3;i++)
						rgb[i]/=255;
				}
				else
					VectorSet( rgb, 0.2f, 0.4f, 1.0f );
			}
			break;
		case SABER_SCRIPTED:
			{
				if(cnum < MAX_CLIENTS)
				{
					int i;
					clientInfo_t *ci = &cgs.clientinfo[cnum];

					RGB_AdjustSciptedSaberColor(ci, rgb,bnum);

					for(i=0;i<3;i++)
						rgb[i]/=255;
				}
				else
					VectorSet( rgb, 0.2f, 0.4f, 1.0f );
			}

			break;
		case SABER_BLACK:
			VectorSet( rgb, 0.0f, 0.0f, 0.0f );
			break;
		case SABER_WHITE:
			VectorSet( rgb, 1.0f, 1.0f, 1.0f );
			break;
		default:
			break;
	}
//	Com_Printf("sabercolor %i %i %i ^1%i %i\n",(int)rgb[0],(int)rgb[1],(int)rgb[2],cnum,bnum);
}

//[SaberThrowSys]
//changed this from static so we can use it for rendering the saber blade for 
//dropped/ballastics sabers.
void CG_DoSaberLight( saberInfo_t *saber , int cnum, int bnum)
//static void CG_DoSaberLight( saberInfo_t *saber , int cnum, int bnum)
//[/SaberThrowSys]
//[/RGBSabers]
{
	vec3_t		positions[MAX_BLADES*2], mid={0}, rgbs[MAX_BLADES*2], rgb={0};
	float		lengths[MAX_BLADES*2]={0}, totallength = 0, numpositions = 0, dist, diameter = 0;
	int			i, j;

	//RGB combine all the colors of the sabers you're using into one averaged color!
	if ( !saber )
	{ 
		return;
	}
	
	if ( (saber->saberFlags2&SFL2_NO_DLIGHT) )
	{//no dlight!
		return;
	}

	for ( i = 0; i < saber->numBlades; i++ )
	{
		if ( saber->blade[i].length >= 0.5f )
		{
			//FIXME: make RGB sabers
			//[RGBSabers]
			CG_RGBForSaberColor( saber->blade[i].color, rgbs[i] , cnum, bnum);
			//[/RGBSabers]
			lengths[i] = saber->blade[i].length;
			if ( saber->blade[i].length*2.0f > diameter )
			{
				diameter = saber->blade[i].length*2.0f;
			}
			totallength += saber->blade[i].length;
			//RAFIXME - This is actually a bug, .muzzlePoint and .muzzleDir aren't updated on the cgame side!
			VectorMA( saber->blade[i].muzzlePoint, saber->blade[i].length, saber->blade[i].muzzleDir, positions[i] );
			if ( !numpositions )
			{//first blade, store middle of that as midpoint
				VectorMA( saber->blade[i].muzzlePoint, saber->blade[i].length*0.5, saber->blade[i].muzzleDir, mid );
				VectorCopy( rgbs[i], rgb );
			}
			numpositions++;
		}
	}

	if ( totallength )
	{//actually have something to do	
		if ( numpositions == 1 )
		{//only 1 blade, midpoint is already set (halfway between the start and end of that blade), rgb is already set, so it diameter
		}
		else
		{//multiple blades, calc averages
			VectorClear( mid );
			VectorClear( rgb );
			//now go through all the data and get the average RGB and middle position and the radius
			for ( i = 0; i < MAX_BLADES*2; i++ )
			{
				if ( lengths[i] )
				{
					VectorMA( rgb, lengths[i], rgbs[i], rgb );
					VectorAdd( mid, positions[i], mid );
				}
			}

			//get middle rgb
			VectorScale( rgb, 1/totallength, rgb );//get the average, normalized RGB
			//get mid position
			VectorScale( mid, 1/numpositions, mid );
			//find the farthest distance between the blade tips, this will be our diameter
			for ( i = 0; i < MAX_BLADES*2; i++ )
			{
				if ( lengths[i] )
				{
					for ( j = 0; j < MAX_BLADES*2; j++ )
					{
						if ( lengths[j] )
						{
							dist = Distance( positions[i], positions[j] );
							if ( dist > diameter )
							{
								diameter = dist;
							}
						}
					}
				}
			}
		}

	//[RGBSabers]
		trap_R_AddLightToScene( mid, (diameter + random()*8.0f), rgb[0], rgb[1], rgb[2] );
	}
}


void CG_DoSaber( vec3_t origin, vec3_t dir, float length, float lengthMax, float radius, saber_colors_t color, int rfx, qboolean doLight, int cnum, int bnum )
{
	vec3_t		mid;
	qhandle_t	blade = 0, glow = 0;
	refEntity_t saber,sbak;
	float radiusmult;
	float radiusRange;
	float radiusStart;
	vec3_t rgb={1,1,1};
	int i;
	//[/RGBSabers]

	if ( length < 0.5f )
	{
		// if the thing is so short, just forget even adding me.
		return;
	}

	// Find the midpoint of the saber for lighting purposes
	VectorMA( origin, length * 0.5f, dir, mid );

	switch( color )
	{
		case SABER_RED:
			glow = cgs.media.redSaberGlowShader;
			blade = cgs.media.redSaberCoreShader;
			break;
		case SABER_ORANGE:
			glow = cgs.media.orangeSaberGlowShader;
			blade = cgs.media.orangeSaberCoreShader;
			break;
		case SABER_YELLOW:
			glow = cgs.media.yellowSaberGlowShader;
			blade = cgs.media.yellowSaberCoreShader;
			break;
		case SABER_GREEN:
			glow = cgs.media.greenSaberGlowShader;
			blade = cgs.media.greenSaberCoreShader;
			break;
		case SABER_BLUE:
			glow = cgs.media.blueSaberGlowShader;
			blade = cgs.media.blueSaberCoreShader;
			break;
		case SABER_PURPLE:
			glow = cgs.media.purpleSaberGlowShader;
			blade = cgs.media.purpleSaberCoreShader;
			break;
		case SABER_CYAN:
			glow = cgs.media.cyanSaberGlowShader;
			blade = cgs.media.cyanSaberCoreShader;
			break;
		//[RGBSabers]
		case SABER_SCRIPTED:
		case SABER_WHITE:
		case SABER_PIMP:
		case SABER_RGB:
			glow = cgs.media.rgbSaberGlowShader;
			blade = cgs.media.rgbSaberCoreShader;
			break;
		case SABER_BLACK:
			glow = cgs.media.blackSaberGlowShader;
			blade = cgs.media.rgbSaberCoreShader;
			break;
		//[/RGBSabers]
		default:
			glow = cgs.media.blueSaberGlowShader;
			blade = cgs.media.blueSaberCoreShader;
			break;
	}

	if (doLight)
	{	// always add a light because sabers cast a nice glow before they slice you in half!!  or something...
		vec3_t rgb={1,1,1};
		//[RGBSabers]
		float light = length*1.4f + random()*3.0f;
		CG_RGBForSaberColor( color, rgb , cnum, bnum);
		trap_R_AddLightToScene( mid, light, rgb[0], rgb[1], rgb[2] );
		//[/RGBSabers]
	}

	memset( &saber, 0, sizeof( refEntity_t ));

	// Saber glow is it's own ref type because it uses a ton of sprites, otherwise it would eat up too many
	//	refEnts to do each glow blob individually
	saber.saberLength = length;

	// Jeff, I did this because I foolishly wished to have a bright halo as the saber is unleashed.  
	// It's not quite what I'd hoped tho.  If you have any ideas, go for it!  --Pat
	if (length < lengthMax)
	{
		radiusmult = 1.0 + (2.0 / length);		// Note this creates a curve, and length cannot be < 0.5.
	}
	else
	{
		radiusmult = 1.0;
	}

	if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
	{ //draw the blade as a post-render so it doesn't get in the cap...
		rfx |= RF_FORCEPOST;
	}

	//[RGBSabers]
	for(i=0;i<3;i++)
		rgb[i] *= 255;
	//[/RGBSabers]
	radiusRange = radius * 0.075f;
	radiusStart = radius-radiusRange;

	saber.radius = (radiusStart + crandom() * radiusRange)*radiusmult;
	//saber.radius = (2.8f + crandom() * 0.2f)*radiusmult;

	VectorCopy( origin, saber.origin );
	VectorCopy( dir, saber.axis[0] );
	saber.reType = RT_SABER_GLOW;
	saber.customShader = glow;
	//[RGBSabers]
	if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
		saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
	else
	{
		for(i=0;i<3;i++)
			saber.shaderRGBA[i] = rgb[i];
		saber.shaderRGBA[3] = 255;
	}
	//[/RGBSabers]

			
										  
	saber.renderfx = rfx;
	  

	trap_R_AddRefEntityToScene( &saber );

	// Do the hot core
	VectorMA( origin, length, dir, saber.origin );
	VectorMA( origin, -1, dir, saber.oldorigin );


//	CG_TestLine(saber.origin, saber.oldorigin, 50, 0x000000ff, 3);
	saber.customShader = blade;
	saber.reType = RT_LINE;
	radiusStart = radius/3.0f;
	saber.radius = (radiusStart + crandom() * radiusRange)*radiusmult;
//	saber.radius = (1.0 + crandom() * 0.2f)*radiusmult;

	saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
	//[RGBSabers]
	if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
		saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
	else
	{
		for(i=0;i<3;i++)
			saber.shaderRGBA[i] = rgb[i];
		saber.shaderRGBA[3] = 255;
	}

	sbak = saber;
	trap_R_AddRefEntityToScene( &saber );

	if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
		return;

	sbak.customShader = cgs.media.rgbSaberCore2Shader;
	saber.reType = RT_LINE;
	saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
	saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
	saber.radius = (radiusStart + crandom() * radiusRange)*radiusmult;
	trap_R_AddRefEntityToScene( &sbak );
	//[/RGBSabers]

}

//[Movie Sabers]
void CG_DoPrequelSaber( vec3_t blade_muz, vec3_t blade_tip, vec3_t trail_tip, vec3_t trail_muz, float lengthMax, float radius, saber_colors_t color, int rfx, qboolean doLight, qboolean doTrail, int cnum, int bnum, int saberType )
{
	vec3_t	dif, mid, blade_dir, end_dir, trail_dir, base_dir;
	float	radiusmult, effectradius, coreradius, effectalpha, AngleScale;
	float	blade_len, end_len, trail_len, base_len, DisTip, DisMuz, DisDif;
	float	glowscale = 0.5;
	float 	v1, v2, len;
    //[RGBSabers]
    vec3_t rgb={1,1,1};
	int i;
	//[/RGBSabers]

	float     ignite_len, ignite_radius;	
	
	qhandle_t	glow = 0, ignite = 0, blade = 0;
	refEntity_t saber;

	VectorSubtract( blade_tip, blade_muz, blade_dir );
	VectorSubtract( trail_tip, trail_muz, trail_dir );
	blade_len = VectorLength(blade_dir);
	trail_len = VectorLength(trail_dir);
	VectorNormalize(blade_dir);
	VectorNormalize(trail_dir);

	VectorSubtract( trail_tip, blade_tip, end_dir );
	VectorSubtract( trail_muz, blade_muz, base_dir );
	end_len = VectorLength(end_dir);
	base_len = VectorLength(base_dir);
	VectorNormalize(end_dir);
	VectorNormalize(base_dir);

	//GR - OMFG, nested switches. This just seems terrible to me. I'm so sorry...
	//GR - I organized this according to color first, then saber type, just cuz it seemed straightforward.
	//     I guess when you do something this sacrilegious it doesn't matter how you organize it >( 
	//	   If anyone has a better way of doing this, feel free.
	switch( color )
	{
		case SABER_RED:			
			switch( saberType )
			{
				case 1:
					glow = cgs.media.redEp1GlowShader;
					blade = cgs.media.ep1SaberCoreShader;
					break;
				case 2:
					glow = cgs.media.redEp2GlowShader;					
					blade = cgs.media.ep2SaberCoreShader;
					ignite = cgs.media.whiteIgniteFlare;
					rgb[0] = 255.0f;
					rgb[1] = 0.0f;
					rgb[2] = 0.0f;
					break;
				case 3:
					glow = cgs.media.redEp3GlowShader;					
					blade = cgs.media.ep3SaberCoreShader;
					ignite = cgs.media.redIgniteFlare;
					break;
				default:
					return;
					break;
			}
			break;
		case SABER_ORANGE:			
			switch( saberType )
			{
				case 1:
					glow = cgs.media.orangeEp1GlowShader;
					blade = cgs.media.ep1SaberCoreShader;
					break;
				case 2:
					glow = cgs.media.orangeEp2GlowShader;					
					blade = cgs.media.ep2SaberCoreShader;
					ignite = cgs.media.whiteIgniteFlare;
					rgb[0] = 255.0f;
					rgb[1] = 128.0f;
					rgb[2] = 0.0f;
					break;
				case 3:
					glow = cgs.media.orangeEp3GlowShader;					
					blade = cgs.media.ep3SaberCoreShader;
					ignite = cgs.media.orangeIgniteFlare;
					break;
				default:
					return;
					break;
			}
			break;
		case SABER_YELLOW:			
			switch( saberType )
			{
				case 1:
					glow = cgs.media.yellowEp1GlowShader;
					blade = cgs.media.ep1SaberCoreShader;
					break;
				case 2:
					glow = cgs.media.yellowEp2GlowShader;					
					blade = cgs.media.ep2SaberCoreShader;
					ignite = cgs.media.whiteIgniteFlare;
					rgb[0] = 255.0f;
					rgb[1] = 255.0f;
					rgb[2] = 0.0f;
					break;
				case 3:
					glow = cgs.media.yellowEp3GlowShader;					
					blade = cgs.media.ep3SaberCoreShader;
					ignite = cgs.media.yellowIgniteFlare;
					break;
				default:
					return;
					break;
			}
			break;
		case SABER_GREEN:			
			switch( saberType )
			{
				case 1:
					glow = cgs.media.greenEp1GlowShader;
					blade = cgs.media.ep1SaberCoreShader;
					break;
				case 2:
					glow = cgs.media.greenEp2GlowShader;					
					blade = cgs.media.ep2SaberCoreShader;
					ignite = cgs.media.whiteIgniteFlare;
					rgb[0] = 0.0f;
					rgb[1] = 255.0f;
					rgb[2] = 0.0f;
					break;
				case 3:
					glow = cgs.media.greenEp3GlowShader;					
					blade = cgs.media.ep3SaberCoreShader;
					ignite = cgs.media.greenIgniteFlare;
					break;				
				default:
					return;
					break;
			}
			break;
		case SABER_PURPLE:			
			switch( saberType )
			{
				case 1:
					glow = cgs.media.purpleEp1GlowShader;
					blade = cgs.media.ep1SaberCoreShader;
					break;
				case 2:
					glow = cgs.media.purpleEp2GlowShader;
					blade = cgs.media.ep2SaberCoreShader;
					ignite = cgs.media.whiteIgniteFlare;
					rgb[0] = 255.0f;
					rgb[1] = 0.0f;
					rgb[2] = 255.0f;
					break;
				case 3:
					glow = cgs.media.purpleEp3GlowShader;					
					blade = cgs.media.ep3SaberCoreShader;
					ignite = cgs.media.purpleIgniteFlare;
					break;
				default:
					return;
					break;
			}
			break;
		case SABER_CYAN:			
			switch( saberType )
			{
				case 1:
					glow = cgs.media.cyanEp1GlowShader;
					blade = cgs.media.ep1SaberCoreShader;
					break;
				case 2:
					glow = cgs.media.cyanEp2GlowShader;
					blade = cgs.media.ep2SaberCoreShader;
					ignite = cgs.media.whiteIgniteFlare;
					rgb[0] = 0.0f;
					rgb[1] = 255.0f;
					rgb[2] = 255.0f;
					break;
				case 3:
					glow = cgs.media.cyanEp3GlowShader;					
					blade = cgs.media.ep3SaberCoreShader;
					ignite = cgs.media.cyanIgniteFlare;
					break;
				default:
					return;
					break;
			}
			break;
        //[RGBSabers]
		case SABER_SCRIPTED:
		case SABER_WHITE:
		case SABER_PIMP:
		case SABER_RGB:			
			switch( saberType )
			{
				case 1:
					glow = cgs.media.rgbSaberGlowShader;
					blade = cgs.media.ep1SaberCoreShader;
					break;
				case 2:
					glow = cgs.media.rgbSaberGlowShader;
					blade = cgs.media.ep2SaberCoreShader;
					ignite = cgs.media.whiteIgniteFlare;
					break;
				case 3:
					glow = cgs.media.rgbSaberGlowShader;
					blade = cgs.media.ep3SaberCoreShader;
					ignite = cgs.media.whiteIgniteFlare02;
					break;
				default:
					return;
					break;
			}
			break;
		case SABER_BLACK:			
			switch( saberType )
			{
				case 1:
					glow = cgs.media.blackSaberGlowShader;
					blade = cgs.media.ep1SaberCoreShader;
					break;
				case 2:
					glow = cgs.media.blackSaberGlowShader;					
					blade = cgs.media.ep2SaberCoreShader;
					ignite = cgs.media.blackIgniteFlare;
					break;
				case 3:
					glow = cgs.media.blackSaberGlowShader;
					blade = cgs.media.ep3SaberCoreShader;
					ignite = cgs.media.blackIgniteFlare02;
					break;
				default:
					return;
					break;
			}
			break;
		//[/RGBSabers]
		default:			
			switch( saberType )
			{
				case 1:
					glow = cgs.media.blueEp1GlowShader;
					blade = cgs.media.ep1SaberCoreShader;
					break;
				case 2:
					glow = cgs.media.blueEp2GlowShader;					
					blade = cgs.media.ep2SaberCoreShader;
					ignite = cgs.media.whiteIgniteFlare;
					rgb[0] = 0.0f;
					rgb[1] = 65.0f;
					rgb[2] = 255.0f;
					break;
				case 3:
					glow = cgs.media.blueEp3GlowShader;					
					blade = cgs.media.ep3SaberCoreShader;
					ignite = cgs.media.blueIgniteFlare;
					break;
				default:
					return;
					break;
			}
			break;
	}

	VectorMA( blade_muz, blade_len * 0.5f, blade_dir, mid );

	if (doLight)
	{
		CG_RGBForSaberColor( color, rgb , cnum, bnum);
		VectorScale( rgb, 0.66f, rgb );
		trap_R_AddLightToScene( mid, (blade_len*2.0f) + (random()*10.0f), rgb[0], rgb[1], rgb[2] );
	}

	//Distance Scale
	{
		VectorSubtract( mid, cg.refdef.vieworg, dif );
		len = VectorLength( dif );
		if ( len > 4000 )
		{
			len = 4000;
		}
		else if ( len < 1 )
		{
			len = 1;
		}

		v1 = ((len+400) / 400);
		v2 = ((len+4000) / 4000);

		if(end_len > 1 || base_len > 1)
		{
			if(end_len > base_len)
				glowscale = (end_len+4)*0.1;
			else
				glowscale = (base_len+4)*0.1;

			if(glowscale > 1.0)
				glowscale = 1.0;
		}
		effectalpha = glowscale;
	}

	//Angle Scale
	{
		VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
		DisTip = VectorLength( dif );

		VectorSubtract( blade_muz, cg.refdef.vieworg, dif );
		DisMuz = VectorLength( dif );

		if(DisTip > DisMuz)
		{
			DisDif = DisTip - DisMuz;
		}
		else if(DisTip < DisMuz)
		{
			DisDif = DisMuz - DisTip;
		}
		else
		{
			DisDif = 0;
		}

		AngleScale = 1.2 - (DisDif/blade_len)*(DisDif/blade_len);

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.2)
			AngleScale = 0.2;

		effectalpha *= AngleScale;

		AngleScale += 0.3;

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.4)
			AngleScale = 0.4;
	}

	memset( &saber, 0, sizeof( refEntity_t ));

	if (blade_len < lengthMax)
	{
		radiusmult = 0.5 + ((blade_len / lengthMax)/2);
	}
	else
	{
		radiusmult = 1.0;
	}

	effectradius	= ((radius * 1.6 * v1) + crandom() * 0.1f)*radiusmult;
	coreradius		= ((radius * 0.4 * v2) + crandom() * 0.1f)*radiusmult;

	ignite_len = lengthMax * 0.25f;
	ignite_radius = effectradius * effectradius * 1.5f;
	ignite_radius -= blade_len;
	if( saberType == 2 )
	{
		ignite_radius *= 2.0f;
	}
/*
	if( saberType == 1 || saberType == 2 || saberType == 3 )
	{
        effectradius *= 0.75f;
	    coreradius *= 2.9f;
	}
*/
	if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
	{
		rfx |= RF_FORCEPOST;
	}

    //[RGBSabers]
	for(i=0;i<3;i++)
		rgb[i] *= 255;
	//[/RGBSabers]

	//GR - Do the glows
	{    
		saber.renderfx = rfx;
		if(blade_len-((effectradius*AngleScale)/2) > 0)
		{
			saber.radius = effectradius;//*AngleScale;
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
            //[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;// * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i];// * effectalpha;
                saber.shaderRGBA[3] = 255;// * effectalpha;
            }
            //[/RGBSabers]

			
			//Main Blade
			//--------------------
			{
				saber.saberLength = (blade_len - (saber.radius/2));
				VectorCopy( blade_muz, saber.origin );
				VectorCopy( blade_dir, saber.axis[0] );
				trap_R_AddRefEntityToScene( &saber );
			}

			
			//Trail Edge
			//--------------------
			if( end_len > 2 )
			{
				saber.saberLength = (trail_len - (saber.radius/2));
				VectorCopy( trail_muz, saber.origin );
				VectorCopy( trail_dir, saber.axis[0] );

				trap_R_AddRefEntityToScene( &saber );
			}

			
			//Fan Base
			//--------------------
			if( end_len > 2 )
			{
				saber.saberLength = (base_len - (effectradius*AngleScale));
				VectorMA( blade_muz, ((effectradius*AngleScale)/2), base_dir, saber.origin );
				VectorCopy( base_dir, saber.axis[0] );

				trap_R_AddRefEntityToScene( &saber );
			}


			//Fan Top
			//--------------------
			if( end_len > 2 )
			{
				VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
				DisTip = VectorLength( dif );

				VectorSubtract( trail_tip, cg.refdef.vieworg, dif );
				DisMuz = VectorLength( dif );

				if(DisTip > DisMuz)
				{
					DisDif = DisTip - DisMuz;
				}
				else if(DisTip < DisMuz)
				{
					DisDif = DisMuz - DisTip;
				}
				else
				{
					DisDif = 0;
				}

				if(DisDif > end_len * 0.9)
				{
					effectalpha *= 0.3;
				}
				else if(DisDif > end_len * 0.8)
				{
					effectalpha *= 0.5;
				}
				else if(DisDif > end_len * 0.7)
				{
					effectalpha *= 0.7;
				}

				saber.saberLength = (end_len - (effectradius*AngleScale));
				VectorMA( blade_tip, ((effectradius*AngleScale)/2), end_dir, saber.origin );
				VectorCopy( end_dir, saber.axis[0] );

				trap_R_AddRefEntityToScene( &saber );
			}
		}
	}


	//Ignition Flare
	//--------------------
	//GR - Do the flares
	if( saberType == 2 || saberType == 3 )
	{
		if( blade_len <= ignite_len )
		{
			saber.renderfx = rfx;
			saber.radius = ignite_radius;
			VectorCopy( blade_muz, saber.origin );
			saber.reType = RT_SPRITE;		
		    
			for(i=0;i<3;i++)
			{
				saber.shaderRGBA[i] = rgb[i];
				saber.shaderRGBA[3] = 255;
			}
			
			if(color == SABER_BLACK)
			{
				saber.customShader = cgs.media.blackIgniteFlare;
			}
			else
			{
				saber.customShader = cgs.media.whiteIgniteFlare;
			}

			trap_R_AddRefEntityToScene( &saber );

			if( saberType == 2 || ((saberType == 3)&&( color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED )))
			{
				if( saberType == 2 )
				{
					saber.customShader = cgs.media.whiteIgniteFlare;
				}
				else
				{
					saber.customShader = cgs.media.whiteIgniteFlare02;
				}
				saber.radius = ignite_radius * 0.25f;
				saber.shaderRGBA[0] = 0xff;
				saber.shaderRGBA[1] = 0xff;
				saber.shaderRGBA[2] = 0xff;
				saber.shaderRGBA[3] = 0xff;

				trap_R_AddRefEntityToScene( &saber );
			}
		}
	}
	
	//GR - Do the saber cores
	{
		saber.customShader = blade;
		saber.reType = RT_LINE;
		
		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
        //[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
		//[/RGBSabers]


		//Main Blade
		//--------------------
		{
			saber.saberLength = blade_len;
			VectorMA( blade_muz, blade_len, blade_dir, saber.origin );
			VectorMA( blade_muz, -1, blade_dir, saber.oldorigin );
			trap_R_AddRefEntityToScene( &saber );
			//[RGBSabers]		
			if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
			{
				trap_R_AddRefEntityToScene( &saber );
			}
			//[/RGBSabers]
		}


		//Trail Edge
		//--------------------
		if( end_len > 2 )
		{
			saber.saberLength = trail_len;
			VectorMA( trail_muz, trail_len, trail_dir, saber.origin );
			VectorMA( trail_muz, -1, trail_dir, saber.oldorigin );		
			trap_R_AddRefEntityToScene( &saber );
			//[RGBSabers]		
			if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
			{
				trap_R_AddRefEntityToScene( &saber );
			}
			//[/RGBSabers]
		}


		//Fan Base
		//--------------------
		if( end_len > 2 )
		{
			saber.saberLength = base_len;
			VectorMA( blade_muz, base_len, base_dir, saber.origin );
			VectorMA( blade_muz, -0.1, base_dir, saber.oldorigin );		
			trap_R_AddRefEntityToScene( &saber );
			//[RGBSabers]		
			if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
			{
				trap_R_AddRefEntityToScene( &saber );
			}
			//[/RGBSabers]
		}


		//Fan Top
		//--------------------
		if( end_len > 2 )
		{
			if(end_len > 9)
			{
				AngleScale = 5;
			}
			else if(end_len < 3)
			{
				AngleScale = 1;
			}
			else
			{
				AngleScale = end_len/5;
			}

			{
				AngleScale -= (((DisDif/end_len)*(DisDif/end_len))*AngleScale);

				if(AngleScale < 0.8)
					AngleScale = 0.8;
			}

			if( saberType == 1 || saberType == 2 || saberType == 3 )
			{
				//saber.radius = ((coreradius / 2.9f) * AngleScale);
				saber.radius = coreradius;
			}
			else
			{
				saber.radius = coreradius * AngleScale;
			}

			saber.saberLength = end_len;
			saber.customShader = cgs.media.sfxSaberEndShader;
			VectorMA( blade_tip, end_len, end_dir, saber.origin );
			VectorMA( blade_tip, -0.1, end_dir, saber.oldorigin );
			trap_R_AddRefEntityToScene( &saber );
			//[RGBSabers]		
			if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
			{
				if( saberType == 1 || saberType == 2 || saberType == 3 )
				{
					//saber.radius = coreradius / 2.9f;
					saber.radius = coreradius;
				}
				else
				{
					saber.radius = coreradius;
				}
				trap_R_AddRefEntityToScene( &saber );
			}
			//[/RGBSabers]
		}
	}
}

void CG_DoEp1Saber( vec3_t blade_muz, vec3_t blade_tip, vec3_t trail_tip, vec3_t trail_muz, float lengthMax, float radius, saber_colors_t color, int rfx, qboolean doLight, qboolean doTrail, int cnum, int bnum )
{
	vec3_t	dif, mid, blade_dir, end_dir, trail_dir, base_dir;
	float	radiusmult, effectradius, coreradius, effectalpha, AngleScale;
	float	blade_len, end_len, trail_len, base_len, DisTip, DisMuz, DisDif;
	float	glowscale = 0.5;
	float 	v1, v2, len;
    //[RGBSabers]
    vec3_t rgb={1,1,1};
	int i;
	//[/RGBSabers]
	
	qhandle_t	glow = 0;
	refEntity_t saber,sbak;

	VectorSubtract( blade_tip, blade_muz, blade_dir );
	VectorSubtract( trail_tip, trail_muz, trail_dir );
	blade_len = VectorLength(blade_dir);
	trail_len = VectorLength(trail_dir);
	VectorNormalize(blade_dir);
	VectorNormalize(trail_dir);

	if ( blade_len < 1.0f )
	{
		return;
	}

	VectorSubtract( trail_tip, blade_tip, end_dir );
	VectorSubtract( trail_muz, blade_muz, base_dir );
	end_len = VectorLength(end_dir);
	base_len = VectorLength(base_dir);
	VectorNormalize(end_dir);
	VectorNormalize(base_dir);

	switch( color )
	{
		case SABER_RED:
			glow = cgs.media.redEp1GlowShader;
			break;
		case SABER_ORANGE:
			glow = cgs.media.orangeEp1GlowShader;
			break;
		case SABER_YELLOW:
			glow = cgs.media.yellowEp1GlowShader;
			break;
		case SABER_GREEN:
			glow = cgs.media.greenEp1GlowShader;
			break;
		case SABER_PURPLE:
			glow = cgs.media.purpleEp1GlowShader;
			break;
		case SABER_CYAN:
			glow = cgs.media.cyanEp1GlowShader;
			break;
                //[RGBSabers]
		case SABER_SCRIPTED:
		case SABER_WHITE:
		case SABER_PIMP:
		case SABER_RGB:
			glow = cgs.media.rgbSaberGlowShader;
			break;
		case SABER_BLACK:
			glow = cgs.media.blackSaberGlowShader;
			break;
		//[/RGBSabers]
		default:
			glow = cgs.media.blueEp1GlowShader;
			break;
	}

	VectorMA( blade_muz, blade_len * 0.5f, blade_dir, mid );

	if (doLight)
	{
		CG_RGBForSaberColor( color, rgb , cnum, bnum);
		VectorScale( rgb, 0.66f, rgb );
		trap_R_AddLightToScene( mid, (blade_len*2.0f) + (random()*10.0f), rgb[0], rgb[1], rgb[2] );
	}

	//Distance Scale
	{
		VectorSubtract( mid, cg.refdef.vieworg, dif );
		len = VectorLength( dif );
		if ( len > 4000 )
		{
			len = 4000;
		}
		else if ( len < 1 )
		{
			len = 1;
		}

		v1 = ((len+400) / 400);
		v2 = ((len+4000) / 4000);

		if(end_len > 1 || base_len > 1)
		{
			if(end_len > base_len)
				glowscale = (end_len+4)*0.1;
			else
				glowscale = (base_len+4)*0.1;

			if(glowscale > 1.0)
				glowscale = 1.0;
		}
		effectalpha = glowscale;
	}

	//Angle Scale
	{
		VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
		DisTip = VectorLength( dif );

		VectorSubtract( blade_muz, cg.refdef.vieworg, dif );
		DisMuz = VectorLength( dif );

		if(DisTip > DisMuz)
		{
			DisDif = DisTip - DisMuz;
		}
		else if(DisTip < DisMuz)
		{
			DisDif = DisMuz - DisTip;
		}
		else
		{
			DisDif = 0;
		}

		AngleScale = 1.2 - (DisDif/blade_len)*(DisDif/blade_len);

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.2)
			AngleScale = 0.2;

		effectalpha *= AngleScale;

		AngleScale += 0.3;

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.4)
			AngleScale = 0.4;
	}

	memset( &saber, 0, sizeof( refEntity_t ));

	if (blade_len < lengthMax)
	{
		radiusmult = 0.5 + ((blade_len / lengthMax)/2);
	}
	else
	{
		radiusmult = 1.0;
	}

	effectradius	= ((radius * 1.6 * v1) + crandom() * 0.1f)*radiusmult;
	coreradius		= ((radius * 0.4 * v2) + crandom() * 0.1f)*radiusmult;

	effectradius *= 0.75f;
	coreradius *= 2.9f;

	if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
	{
		rfx |= RF_FORCEPOST;
	}

    //[RGBSabers]
	for(i=0;i<3;i++)
		rgb[i] *= 255;
	//[/RGBSabers]	
        
	//Main Blade
	//--------------------
	{
		saber.renderfx = rfx;
		if(blade_len-((effectradius*AngleScale)/2) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (blade_len - (saber.radius/2));
			VectorCopy( blade_muz, saber.origin );
			VectorCopy( blade_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
            //[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]

			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_muz, blade_len, blade_dir, saber.origin );
		VectorMA( blade_muz, -1, blade_dir, saber.oldorigin );

		saber.customShader = cgs.media.ep1SaberCoreShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
        //[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.ep1SaberCoreShader;
            sbak.reType = RT_LINE;
            sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
            sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
            sbak.radius = coreradius;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	//Trail Edge
	//--------------------
	if( end_len > 2 )
	{
		saber.renderfx = rfx;
		if(trail_len-((effectradius*AngleScale)/2) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (trail_len - (saber.radius/2));
			VectorCopy( trail_muz, saber.origin );
			VectorCopy( trail_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]

			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( trail_muz, trail_len, trail_dir, saber.origin );
		VectorMA( trail_muz, -1, trail_dir, saber.oldorigin );

		saber.customShader = cgs.media.ep1SaberCoreShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
        //[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.ep1SaberCoreShader;
			sbak.reType = RT_LINE;
			sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
			sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
			sbak.radius = coreradius;
			trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	VectorMA( blade_muz, blade_len - 0.5, blade_dir, blade_tip );
	VectorMA( trail_muz, trail_len - 0.5, trail_dir, trail_tip );

	//Fan Base
	//--------------------
	if(base_len > 2)
	{
		saber.renderfx = rfx;
		if(base_len-(effectradius*AngleScale) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (base_len - (effectradius*AngleScale));
			VectorMA( blade_muz, ((effectradius*AngleScale)/2), base_dir, saber.origin );
			VectorCopy( base_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]
			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_muz, base_len, base_dir, saber.origin );
		VectorMA( blade_muz, -0.1, base_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberBladeShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius / 2.9f;
		saber.saberLength = base_len;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
			sbak.customShader = cgs.media.sfxSaberBlade2Shader;
            sbak.reType = RT_LINE;
            sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
            sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
            sbak.radius = coreradius / 2.9f;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	//Fan Top
	//--------------------
	if(end_len > 2)
	{
		{
			VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
			DisTip = VectorLength( dif );

			VectorSubtract( trail_tip, cg.refdef.vieworg, dif );
			DisMuz = VectorLength( dif );

			if(DisTip > DisMuz)
			{
				DisDif = DisTip - DisMuz;
			}
			else if(DisTip < DisMuz)
			{
				DisDif = DisMuz - DisTip;
			}
			else
			{
				DisDif = 0;
			}

			if(DisDif > end_len * 0.9)
			{
				effectalpha *= 0.3;
			}
			else if(DisDif > end_len * 0.8)
			{
				effectalpha *= 0.5;
			}
			else if(DisDif > end_len * 0.7)
			{
				effectalpha *= 0.7;
			}
		}


		saber.renderfx = rfx;
		if(end_len-(effectradius*AngleScale) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (end_len - (effectradius*AngleScale));
			VectorMA( blade_tip, ((effectradius*AngleScale)/2), end_dir, saber.origin );
			VectorCopy( end_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]
			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_tip, end_len, end_dir, saber.origin );
		VectorMA( blade_tip, -0.1, end_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberEndShader;
		saber.reType = RT_LINE;

		if(end_len > 9)
		{
			AngleScale = 5;
		}
		else if(end_len < 3)
		{
			AngleScale = 1;
		}
		else
		{
			AngleScale = end_len/5;
		}

		{
			AngleScale -= (((DisDif/end_len)*(DisDif/end_len))*AngleScale);

			if(AngleScale < 0.8)
				AngleScale = 0.8;
		}

		saber.radius = ((coreradius / 2.9f) * AngleScale);
		saber.saberLength = end_len;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {
			sbak.customShader = cgs.media.sfxSaberEnd2Shader;
            sbak.reType = RT_LINE;
            sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
            sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
            sbak.radius = coreradius / 2.9f;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}
}

void CG_DoEp2Saber( vec3_t blade_muz, vec3_t blade_tip, vec3_t trail_tip, vec3_t trail_muz, float lengthMax, float radius, saber_colors_t color, int rfx, qboolean doLight, qboolean doTrail, int cnum, int bnum )
{
	vec3_t	dif, mid, blade_dir, end_dir, trail_dir, base_dir;
	float	radiusmult, effectradius, coreradius, effectalpha, AngleScale;
	float	blade_len, end_len, trail_len, base_len, DisTip, DisMuz, DisDif;
	float	glowscale = 0.5;
	float 	v1, v2, len;
    //[RGBSabers]
    vec3_t rgb={1,1,1};
	int i;
	//[/RGBSabers]
	//[Movie Sabers]
	vec3_t	  igniteRGB;
	float     ignite_len, ignite_radius;	
	//[/Movie Sabers]

	qhandle_t	glow = 0;
	refEntity_t saber,sbak;

	VectorSubtract( blade_tip, blade_muz, blade_dir );
	VectorSubtract( trail_tip, trail_muz, trail_dir );
	blade_len = VectorLength(blade_dir);
	trail_len = VectorLength(trail_dir);
	VectorNormalize(blade_dir);
	VectorNormalize(trail_dir);

	if ( blade_len < 1.0f )
	{
		return;
	}

	VectorSubtract( trail_tip, blade_tip, end_dir );
	VectorSubtract( trail_muz, blade_muz, base_dir );
	end_len = VectorLength(end_dir);
	base_len = VectorLength(base_dir);
	VectorNormalize(end_dir);
	VectorNormalize(base_dir);

	switch( color )
	{
		case SABER_RED:
			glow = cgs.media.redEp2GlowShader;
			igniteRGB[0] = 255.0f;
			igniteRGB[1] = 0.0f;
			igniteRGB[2] = 0.0f;
			break;
		case SABER_ORANGE:
			glow = cgs.media.orangeEp2GlowShader;
			igniteRGB[0] = 255.0f;
			igniteRGB[1] = 128.0f;
			igniteRGB[2] = 0.0f;
			break;
		case SABER_YELLOW:
			glow = cgs.media.yellowEp2GlowShader;
			igniteRGB[0] = 255.0f;
			igniteRGB[1] = 255.0f;
			igniteRGB[2] = 0.0f;
			break;
		case SABER_GREEN:
			glow = cgs.media.greenEp2GlowShader;
			igniteRGB[0] = 0.0f;
			igniteRGB[1] = 255.0f;
			igniteRGB[2] = 0.0f;
			break;
		case SABER_PURPLE:
			glow = cgs.media.purpleEp2GlowShader;
			igniteRGB[0] = 255.0f;
			igniteRGB[1] = 0.0f;
			igniteRGB[2] = 255.0f;
			break;
		case SABER_CYAN:
			glow = cgs.media.cyanEp2GlowShader;
			igniteRGB[0] = 0.0f;
			igniteRGB[1] = 255.0f;
			igniteRGB[2] = 255.0f;
			break;
                //[RGBSabers]
		case SABER_SCRIPTED:
		case SABER_WHITE:
		case SABER_PIMP:
		case SABER_RGB:
			glow = cgs.media.rgbSaberGlowShader;
			break;
		case SABER_BLACK:
			glow = cgs.media.blackSaberGlowShader;
			break;
		//[/RGBSabers]
		default:
			glow = cgs.media.blueEp2GlowShader;
			igniteRGB[0] = 0.0f;
			igniteRGB[1] = 65.0f;
			igniteRGB[2] = 255.0f;
			break;
	}

	VectorMA( blade_muz, blade_len * 0.5f, blade_dir, mid );

	if (doLight)
	{
		CG_RGBForSaberColor( color, rgb , cnum, bnum);
		VectorScale( rgb, 0.66f, rgb );
		trap_R_AddLightToScene( mid, (blade_len*2.0f) + (random()*10.0f), rgb[0], rgb[1], rgb[2] );
	}

	//Distance Scale
	{
		VectorSubtract( mid, cg.refdef.vieworg, dif );
		len = VectorLength( dif );
		if ( len > 4000 )
		{
			len = 4000;
		}
		else if ( len < 1 )
		{
			len = 1;
		}

		v1 = ((len+400) / 400);
		v2 = ((len+4000) / 4000);

		if(end_len > 1 || base_len > 1)
		{
			if(end_len > base_len)
				glowscale = (end_len+4)*0.1;
			else
				glowscale = (base_len+4)*0.1;

			if(glowscale > 1.0)
				glowscale = 1.0;
		}
		effectalpha = glowscale;
	}

	//Angle Scale
	{
		VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
		DisTip = VectorLength( dif );

		VectorSubtract( blade_muz, cg.refdef.vieworg, dif );
		DisMuz = VectorLength( dif );

		if(DisTip > DisMuz)
		{
			DisDif = DisTip - DisMuz;
		}
		else if(DisTip < DisMuz)
		{
			DisDif = DisMuz - DisTip;
		}
		else
		{
			DisDif = 0;
		}

		AngleScale = 1.2 - (DisDif/blade_len)*(DisDif/blade_len);

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.2)
			AngleScale = 0.2;

		effectalpha *= AngleScale;

		AngleScale += 0.3;

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.4)
			AngleScale = 0.4;
	}

	memset( &saber, 0, sizeof( refEntity_t ));

	if (blade_len < lengthMax)
	{
		radiusmult = 0.5 + ((blade_len / lengthMax)/2);
	}
	else
	{
		radiusmult = 1.0;
	}

	effectradius	= ((radius * 1.6 * v1) + crandom() * 0.1f)*radiusmult;
	coreradius		= ((radius * 0.4 * v2) + crandom() * 0.1f)*radiusmult;

	ignite_len = lengthMax * 0.25f;
	ignite_radius = effectradius * effectradius * 1.5f;
	ignite_radius -= blade_len;
	ignite_radius *= 2.0f;
	
	
	effectradius *= 0.75f;
	coreradius *= 2.9f;

	if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
	{
		rfx |= RF_FORCEPOST;
	}

    //[RGBSabers]
	for(i=0;i<3;i++)
		rgb[i] *= 255;
	//[/RGBSabers]

	//Ignition Flare
	//--------------------
	if( blade_len <= ignite_len )
	{
		saber.renderfx = rfx;
		saber.radius = ignite_radius;
		VectorCopy( blade_muz, saber.origin );
		saber.reType = RT_SPRITE;		
	    
		for(i=0;i<3;i++)
		{
			saber.shaderRGBA[i] = rgb[i] * effectalpha;
			saber.shaderRGBA[3] = 255 * effectalpha;
		}
		
		if(color == SABER_BLACK)
		{
			saber.customShader = cgs.media.blackIgniteFlare;
		}
		else
		{
			saber.customShader = cgs.media.whiteIgniteFlare;
			trap_R_AddRefEntityToScene( &saber );
		}

		trap_R_AddRefEntityToScene( &saber );

		saber.customShader = cgs.media.whiteIgniteFlare;
			
		saber.radius = ignite_radius * 0.25f;
		saber.shaderRGBA[0] = 0xff;
		saber.shaderRGBA[1] = 0xff;
		saber.shaderRGBA[2] = 0xff;
		saber.shaderRGBA[3] = 0xff;

		trap_R_AddRefEntityToScene( &saber );		
	}
        
	//Main Blade
	//--------------------
	{
		saber.renderfx = rfx;
		if(blade_len-((effectradius*AngleScale)/2) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (blade_len - (saber.radius/2));
			VectorCopy( blade_muz, saber.origin );
			VectorCopy( blade_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
            //[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]

			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_muz, blade_len, blade_dir, saber.origin );
		VectorMA( blade_muz, -1, blade_dir, saber.oldorigin );

		saber.customShader = cgs.media.ep2SaberCoreShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
        //[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.ep2SaberCoreShader;
            sbak.reType = RT_LINE;
            sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
            sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
            sbak.radius = coreradius;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	//Trail Edge
	//--------------------
	if( end_len > 2 )
	{
		saber.renderfx = rfx;
		if(trail_len-((effectradius*AngleScale)/2) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (trail_len - (saber.radius/2));
			VectorCopy( trail_muz, saber.origin );
			VectorCopy( trail_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]

			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( trail_muz, trail_len, trail_dir, saber.origin );
		VectorMA( trail_muz, -1, trail_dir, saber.oldorigin );

		saber.customShader = cgs.media.ep2SaberCoreShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
        //[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.ep2SaberCoreShader;
			sbak.reType = RT_LINE;
			sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
			sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
			sbak.radius = coreradius;
			trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	VectorMA( blade_muz, blade_len - 0.5, blade_dir, blade_tip );
	VectorMA( trail_muz, trail_len - 0.5, trail_dir, trail_tip );

	//Fan Base
	//--------------------
	if(base_len > 2)
	{
		saber.renderfx = rfx;
		if(base_len-(effectradius*AngleScale) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (base_len - (effectradius*AngleScale));
			VectorMA( blade_muz, ((effectradius*AngleScale)/2), base_dir, saber.origin );
			VectorCopy( base_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]
			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_muz, base_len, base_dir, saber.origin );
		VectorMA( blade_muz, -0.1, base_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberBladeShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius / 2.9f;
		saber.saberLength = base_len;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.sfxSaberBlade2Shader;
            sbak.reType = RT_LINE;
            sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
            sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
            sbak.radius = coreradius / 2.9f;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	//Fan Top
	//--------------------
	if(end_len > 2)
	{
		{
			VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
			DisTip = VectorLength( dif );

			VectorSubtract( trail_tip, cg.refdef.vieworg, dif );
			DisMuz = VectorLength( dif );

			if(DisTip > DisMuz)
			{
				DisDif = DisTip - DisMuz;
			}
			else if(DisTip < DisMuz)
			{
				DisDif = DisMuz - DisTip;
			}
			else
			{
				DisDif = 0;
			}

			if(DisDif > end_len * 0.9)
			{
				effectalpha *= 0.3;
			}
			else if(DisDif > end_len * 0.8)
			{
				effectalpha *= 0.5;
			}
			else if(DisDif > end_len * 0.7)
			{
				effectalpha *= 0.7;
			}
		}


		saber.renderfx = rfx;
		if(end_len-(effectradius*AngleScale) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (end_len - (effectradius*AngleScale));
			VectorMA( blade_tip, ((effectradius*AngleScale)/2), end_dir, saber.origin );
			VectorCopy( end_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]
			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_tip, end_len, end_dir, saber.origin );
		VectorMA( blade_tip, -0.1, end_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberEndShader;
		saber.reType = RT_LINE;

		if(end_len > 9)
		{
			AngleScale = 5;
		}
		else if(end_len < 3)
		{
			AngleScale = 1;
		}
		else
		{
			AngleScale = end_len/5;
		}

		{
			AngleScale -= (((DisDif/end_len)*(DisDif/end_len))*AngleScale);

			if(AngleScale < 0.8)
				AngleScale = 0.8;
		}

		saber.radius = ((coreradius / 2.9f) * AngleScale);
		saber.saberLength = end_len;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {
            sbak.customShader = cgs.media.sfxSaberEnd2Shader;
            sbak.reType = RT_LINE;
            sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
            sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
            sbak.radius = coreradius / 2.9f;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}
}

void CG_DoEp3Saber( vec3_t blade_muz, vec3_t blade_tip, vec3_t trail_tip, vec3_t trail_muz, float lengthMax, float radius, saber_colors_t color, int rfx, qboolean doLight, qboolean doTrail, int cnum, int bnum )
{
	vec3_t	dif, mid, blade_dir, end_dir, trail_dir, base_dir;
	float	radiusmult, effectradius, coreradius, effectalpha, AngleScale;
	float	blade_len, end_len, trail_len, base_len, DisTip, DisMuz, DisDif;
	float	glowscale = 0.5;
	float 	v1, v2, len;
    //[RGBSabers]
    vec3_t rgb={1,1,1};
	int i;
	//[/RGBSabers]
	//[Movie Sabers]
	float     ignite_len, ignite_radius;	
	qhandle_t ignite = 0;
	//[/Movie Sabers]

	qhandle_t	glow = 0;
	refEntity_t saber,sbak;

	VectorSubtract( blade_tip, blade_muz, blade_dir );
	VectorSubtract( trail_tip, trail_muz, trail_dir );
	blade_len = VectorLength(blade_dir);
	trail_len = VectorLength(trail_dir);
	VectorNormalize(blade_dir);
	VectorNormalize(trail_dir);

	if ( blade_len < 1.0f )
	{
		return;
	}

	VectorSubtract( trail_tip, blade_tip, end_dir );
	VectorSubtract( trail_muz, blade_muz, base_dir );
	end_len = VectorLength(end_dir);
	base_len = VectorLength(base_dir);
	VectorNormalize(end_dir);
	VectorNormalize(base_dir);

	switch( color )
	{
		case SABER_RED:
			glow = cgs.media.redEp3GlowShader;
			ignite = cgs.media.redIgniteFlare;
			break;
		case SABER_ORANGE:
			glow = cgs.media.orangeEp3GlowShader;
			ignite = cgs.media.orangeIgniteFlare;
			break;
		case SABER_YELLOW:
			glow = cgs.media.yellowEp3GlowShader;
			ignite = cgs.media.yellowIgniteFlare;
			break;
		case SABER_GREEN:
			glow = cgs.media.greenEp3GlowShader;
			ignite = cgs.media.greenIgniteFlare;
			break;
		case SABER_PURPLE:
			glow = cgs.media.purpleEp3GlowShader;
			ignite = cgs.media.purpleIgniteFlare;
			break;
		case SABER_CYAN:
			glow = cgs.media.cyanEp3GlowShader;
			ignite = cgs.media.cyanIgniteFlare;
			break;
                //[RGBSabers]
		case SABER_SCRIPTED:
		case SABER_WHITE:
		case SABER_PIMP:
		case SABER_RGB:
			glow = cgs.media.rgbSaberGlowShader;
			ignite = cgs.media.whiteIgniteFlare02;
			break;
		case SABER_BLACK:
			glow = cgs.media.blackSaberGlowShader;
			ignite = cgs.media.blackIgniteFlare;
			break;
		//[/RGBSabers]
		default:
			glow = cgs.media.blueEp3GlowShader;
			ignite = cgs.media.blueIgniteFlare;
			break;
	}

	VectorMA( blade_muz, blade_len * 0.5f, blade_dir, mid );

	if (doLight)
	{
		CG_RGBForSaberColor( color, rgb , cnum, bnum);
		VectorScale( rgb, 0.66f, rgb );
		trap_R_AddLightToScene( mid, (blade_len*2.0f) + (random()*10.0f), rgb[0], rgb[1], rgb[2] );
	}

	//Distance Scale
	{
		VectorSubtract( mid, cg.refdef.vieworg, dif );
		len = VectorLength( dif );
		if ( len > 4000 )
		{
			len = 4000;
		}
		else if ( len < 1 )
		{
			len = 1;
		}

		v1 = ((len+400) / 400);
		v2 = ((len+4000) / 4000);

		if(end_len > 1 || base_len > 1)
		{
			if(end_len > base_len)
				glowscale = (end_len+4)*0.1;
			else
				glowscale = (base_len+4)*0.1;

			if(glowscale > 1.0)
				glowscale = 1.0;
		}
		effectalpha = glowscale;
	}

	//Angle Scale
	{
		VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
		DisTip = VectorLength( dif );

		VectorSubtract( blade_muz, cg.refdef.vieworg, dif );
		DisMuz = VectorLength( dif );

		if(DisTip > DisMuz)
		{
			DisDif = DisTip - DisMuz;
		}
		else if(DisTip < DisMuz)
		{
			DisDif = DisMuz - DisTip;
		}
		else
		{
			DisDif = 0;
		}

		AngleScale = 1.2 - (DisDif/blade_len)*(DisDif/blade_len);

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.2)
			AngleScale = 0.2;

		effectalpha *= AngleScale;

		AngleScale += 0.3;

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.4)
			AngleScale = 0.4;
	}

	memset( &saber, 0, sizeof( refEntity_t ));

	if (blade_len < lengthMax)
	{
		radiusmult = 0.5 + ((blade_len / lengthMax)/2);
	}
	else
	{
		radiusmult = 1.0;
	}

	effectradius	= ((radius * 1.6 * v1) + crandom() * 0.1f)*radiusmult;
	coreradius		= ((radius * 0.4 * v2) + crandom() * 0.1f)*radiusmult;

	ignite_len = lengthMax * 0.25f;
	ignite_radius = effectradius * effectradius * 1.5f;
	ignite_radius -= blade_len;
	
	effectradius *= 0.75f;
	coreradius *= 2.9f;

	if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
	{
		rfx |= RF_FORCEPOST;
	}

    //[RGBSabers]
	for(i=0;i<3;i++)
		rgb[i] *= 255;
	//[/RGBSabers]

	//Ignition Flare
	//--------------------
	if( blade_len <= ignite_len )
	{
		saber.renderfx = rfx;
		saber.radius = ignite_radius;
		VectorCopy( blade_muz, saber.origin );
		saber.reType = RT_SPRITE;
		saber.customShader = ignite;

		if( color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED )
		{
			for(i=0;i<3;i++)
			{
				saber.shaderRGBA[i] = rgb[i] * effectalpha;
				saber.shaderRGBA[3] = 255 * effectalpha;
			}
		}
		else
		{
			saber.shaderRGBA[0] = 0xff;
			saber.shaderRGBA[1] = 0xff;
			saber.shaderRGBA[2] = 0xff;
			saber.shaderRGBA[3] = 0xff;
		}

		trap_R_AddRefEntityToScene( &saber );

		saber.customShader = cgs.media.whiteIgniteFlare02;
		saber.radius = ignite_radius *= 0.25f;
		saber.shaderRGBA[0] = 0xff;
		saber.shaderRGBA[1] = 0xff;
		saber.shaderRGBA[2] = 0xff;
		saber.shaderRGBA[3] = 0xff;

		trap_R_AddRefEntityToScene( &saber );
	}
        
	//Main Blade
	//--------------------
	{
		saber.renderfx = rfx;
		if(blade_len-((effectradius*AngleScale)/2) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (blade_len - (saber.radius/2));
			VectorCopy( blade_muz, saber.origin );
			VectorCopy( blade_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
            //[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]

			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_muz, blade_len, blade_dir, saber.origin );
		VectorMA( blade_muz, -1, blade_dir, saber.oldorigin );

		saber.customShader = cgs.media.ep3SaberCoreShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
        //[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.ep3SaberCoreShader;
            sbak.reType = RT_LINE;
            sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
            sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
            sbak.radius = coreradius;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	//Trail Edge
	//--------------------
	if( end_len > 2 )
	{
		saber.renderfx = rfx;
		if(trail_len-((effectradius*AngleScale)/2) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (trail_len - (saber.radius/2));
			VectorCopy( trail_muz, saber.origin );
			VectorCopy( trail_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]

			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( trail_muz, trail_len, trail_dir, saber.origin );
		VectorMA( trail_muz, -1, trail_dir, saber.oldorigin );

		saber.customShader = cgs.media.ep3SaberCoreShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
        //[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.ep3SaberCoreShader;
			sbak.reType = RT_LINE;
			sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
			sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
			sbak.radius = coreradius;
			trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	VectorMA( blade_muz, blade_len - 0.5, blade_dir, blade_tip );
	VectorMA( trail_muz, trail_len - 0.5, trail_dir, trail_tip );

	//Fan Base
	//--------------------
	if(base_len > 2)
	{
		saber.renderfx = rfx;
		if(base_len-(effectradius*AngleScale) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (base_len - (effectradius*AngleScale));
			VectorMA( blade_muz, ((effectradius*AngleScale)/2), base_dir, saber.origin );
			VectorCopy( base_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]
			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_muz, base_len, base_dir, saber.origin );
		VectorMA( blade_muz, -0.1, base_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberBladeShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius / 2.9f;
		saber.saberLength = base_len;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.ep3SaberCoreShader;
            sbak.reType = RT_LINE;
            sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
            sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
            sbak.radius = coreradius / 2.9f;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	//Fan Top
	//--------------------
	if(end_len > 2)
	{
		{
			VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
			DisTip = VectorLength( dif );

			VectorSubtract( trail_tip, cg.refdef.vieworg, dif );
			DisMuz = VectorLength( dif );

			if(DisTip > DisMuz)
			{
				DisDif = DisTip - DisMuz;
			}
			else if(DisTip < DisMuz)
			{
				DisDif = DisMuz - DisTip;
			}
			else
			{
				DisDif = 0;
			}

			if(DisDif > end_len * 0.9)
			{
				effectalpha *= 0.3;
			}
			else if(DisDif > end_len * 0.8)
			{
				effectalpha *= 0.5;
			}
			else if(DisDif > end_len * 0.7)
			{
				effectalpha *= 0.7;
			}
		}


		saber.renderfx = rfx;
		if(end_len-(effectradius*AngleScale) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (end_len - (effectradius*AngleScale));
			VectorMA( blade_tip, ((effectradius*AngleScale)/2), end_dir, saber.origin );
			VectorCopy( end_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]
			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_tip, end_len, end_dir, saber.origin );
		VectorMA( blade_tip, -0.1, end_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberEndShader;
		saber.reType = RT_LINE;

		if(end_len > 9)
		{
			AngleScale = 5;
		}
		else if(end_len < 3)
		{
			AngleScale = 1;
		}
		else
		{
			AngleScale = end_len/5;
		}

		{
			AngleScale -= (((DisDif/end_len)*(DisDif/end_len))*AngleScale);

			if(AngleScale < 0.8)
				AngleScale = 0.8;
		}

		saber.radius = ((coreradius / 2.9f) * AngleScale);
		saber.saberLength = end_len;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {
            sbak.customShader = cgs.media.sfxSaberEnd2Shader;
            sbak.reType = RT_LINE;
            sbak.shaderTexCoord[0] = sbak.shaderTexCoord[1] = 1.0f;
            sbak.shaderRGBA[0] = sbak.shaderRGBA[1] = sbak.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;
            sbak.radius = coreradius / 2.9f;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}
}

void CG_DoOTSaber( vec3_t blade_muz, vec3_t blade_tip, vec3_t trail_tip, vec3_t trail_muz, float lengthMax, float radius, saber_colors_t color, int rfx, qboolean doLight, qboolean doTrail, int cnum, int bnum )
{
	vec3_t	dif, mid, blade_dir, end_dir, trail_dir, base_dir;
	float	radiusmult, effectradius, coreradius, effectalpha, AngleScale;
	float	blade_len, end_len, trail_len, base_len, DisTip, DisMuz, DisDif;
	float	glowscale = 0.5;
	float 	v1, v2, len;
    //[RGBSabers]
    vec3_t rgb={1,1,1};
	int i;
	//[/RGBSabers]
	//[Movie Sabers]
	float   dist;
	int     count;
	//[/Movie Sabers]

	qhandle_t	glow = 0;
	refEntity_t saber,sbak;

	VectorSubtract( blade_tip, blade_muz, blade_dir );
	VectorSubtract( trail_tip, trail_muz, trail_dir );
	blade_len = VectorLength(blade_dir);
	trail_len = VectorLength(trail_dir);
	VectorNormalize(blade_dir);
	VectorNormalize(trail_dir);

	if ( blade_len < 1.0f )
	{
		return;
	}

	VectorSubtract( trail_tip, blade_tip, end_dir );
	VectorSubtract( trail_muz, blade_muz, base_dir );
	end_len = VectorLength(end_dir);
	base_len = VectorLength(base_dir);
	VectorNormalize(end_dir);
	VectorNormalize(base_dir);

	switch( color )
	{
		case SABER_RED:
			glow = cgs.media.redOTGlowShader;
			break;
		case SABER_ORANGE:
			glow = cgs.media.orangeOTGlowShader;
			break;
		case SABER_YELLOW:
			glow = cgs.media.yellowOTGlowShader;
			break;
		case SABER_GREEN:
			glow = cgs.media.greenOTGlowShader;
			break;
		case SABER_PURPLE:
			glow = cgs.media.purpleOTGlowShader;
			break;
		case SABER_CYAN:
			glow = cgs.media.cyanOTGlowShader;
			break;
                //[RGBSabers]
		case SABER_SCRIPTED:
		case SABER_WHITE:
		case SABER_PIMP:
		case SABER_RGB:
			glow = cgs.media.rgbSaberGlowShader;
			break;
		case SABER_BLACK:
			glow = cgs.media.blackSaberGlowShader;
			break;
		//[/RGBSabers]
		default:
			glow = cgs.media.blueOTGlowShader;
			break;
	}

	VectorMA( blade_muz, blade_len * 0.5f, blade_dir, mid );

	if (doLight)
	{
		CG_RGBForSaberColor( color, rgb , cnum, bnum);
		VectorScale( rgb, 0.66f, rgb );
		trap_R_AddLightToScene( mid, (blade_len*2.0f) + (random()*10.0f), rgb[0], rgb[1], rgb[2] );
	}

	//Distance Scale
	{
		VectorSubtract( mid, cg.refdef.vieworg, dif );
		len = VectorLength( dif );
		if ( len > 4000 )
		{
			len = 4000;
		}
		else if ( len < 1 )
		{
			len = 1;
		}

		v1 = ((len+400) / 400);
		v2 = ((len+4000) / 4000);

		if(end_len > 1 || base_len > 1)
		{
			if(end_len > base_len)
				glowscale = (end_len+4)*0.1;
			else
				glowscale = (base_len+4)*0.1;

			if(glowscale > 1.0)
				glowscale = 1.0;
		}
		effectalpha = glowscale;
	}

	//Angle Scale
	{
		VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
		DisTip = VectorLength( dif );

		VectorSubtract( blade_muz, cg.refdef.vieworg, dif );
		DisMuz = VectorLength( dif );

		if(DisTip > DisMuz)
		{
			DisDif = DisTip - DisMuz;
		}
		else if(DisTip < DisMuz)
		{
			DisDif = DisMuz - DisTip;
		}
		else
		{
			DisDif = 0;
		}

		AngleScale = 1.2 - (DisDif/blade_len)*(DisDif/blade_len);

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.2)
			AngleScale = 0.2;

		effectalpha *= AngleScale;

		AngleScale += 0.3;

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.4)
			AngleScale = 0.4;
	}

	memset( &saber, 0, sizeof( refEntity_t ));

	if (blade_len < lengthMax)
	{
		radiusmult = 0.5 + ((blade_len / lengthMax)/2);
	}
	else
	{
		radiusmult = 1.0;
	}

	effectradius	= ((radius * 1.6 * v1) + flrand(0.3f, 1.8f)/* * 0.1f*/)*radiusmult;
	coreradius		= ((radius * 0.4 * v2) + flrand(0.1f, 1.0f)/* * 0.1f*/)*radiusmult;

	coreradius *= 0.5f;

	if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
	{
		rfx |= RF_FORCEPOST;
	}

        //[RGBSabers]
	for(i=0;i<3;i++)
		rgb[i] *= 255;
	//[/RGBSabers]
        
	//Main Blade
	//--------------------
	{
		saber.radius = effectradius*AngleScale;
		
		dist = saber.radius / 4.0f;

		count = (int)(blade_len / dist);
		
		saber.renderfx = rfx;
					
		VectorCopy( blade_muz, saber.origin );
		saber.reType = RT_SPRITE;
		saber.customShader = glow;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        //[/RGBSabers]

		trap_R_AddRefEntityToScene( &saber );

		for( i = 0; i < count; i++ )
		{
			VectorMA( saber.origin, dist, blade_dir, saber.origin );
			effectradius = ((radius * 1.6 * v1) + flrand(0.3f, 1.8f)/* * 0.1f*/)*radiusmult;
			saber.radius = effectradius*AngleScale;
			trap_R_AddRefEntityToScene( &saber );
		}
		
		// Do the hot core
		VectorMA( blade_muz, blade_len, blade_dir, saber.origin );
		VectorMA( blade_muz, -1, blade_dir, saber.oldorigin );

		saber.customShader = cgs.media.otSaberCoreShader;
		saber.reType = RT_LINE;
		saber.radius = coreradius;
		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.otSaberCoreShader;
            sbak.shaderRGBA[0] = 0xff;
			sbak.shaderRGBA[1] = 0xff;
			sbak.shaderRGBA[2] = 0xff;
			sbak.shaderRGBA[3] = 0xff;			
            sbak.radius = coreradius * 3.0f;
            trap_R_AddRefEntityToScene( &sbak );
			trap_R_AddRefEntityToScene( &sbak );
		}
        //[/RGBSabers]		
	}
	
	//Trail Edge
	//--------------------
	//GR - Adding this condition cuz when you look side to side quickly it looks a little funny
	if( end_len > 1 )
	{
		saber.radius = effectradius*AngleScale;
		
		dist = saber.radius / 4.0f;

		count = (int)(trail_len / dist);
		
		saber.renderfx = rfx;
					
		VectorCopy( trail_muz, saber.origin );
		saber.reType = RT_SPRITE;
		saber.customShader = glow;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        //[/RGBSabers]

		trap_R_AddRefEntityToScene( &saber );

		for( i = 0; i < count; i++ )
		{
			VectorMA( saber.origin, dist, trail_dir, saber.origin );
			effectradius = ((radius * 1.6 * v1) + flrand(0.3f, 1.8f)/* * 0.1f*/)*radiusmult;
			saber.radius = effectradius*AngleScale;
			trap_R_AddRefEntityToScene( &saber );
		}
		
		// Do the hot core
		VectorMA( trail_muz, trail_len, trail_dir, saber.origin );
		VectorMA( trail_muz, -1, trail_dir, saber.oldorigin );

		saber.customShader = cgs.media.otSaberCoreShader;
		saber.reType = RT_LINE;
		saber.radius = coreradius;
		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.otSaberCoreShader;
            sbak.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;			
            sbak.radius = coreradius * 1.14f;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	VectorMA( blade_muz, blade_len - 0.5, blade_dir, blade_tip );
	VectorMA( trail_muz, trail_len - 0.5, trail_dir, trail_tip );

	//Fan Base
	//--------------------
	if( end_len > 1 )
	//if(base_len > 2)
	{
		saber.radius = effectradius*AngleScale;
		
		dist = saber.radius / 4.0f;

		count = (int)(base_len / dist);
		
		saber.renderfx = rfx;
					
		VectorCopy( blade_muz, saber.origin );
		saber.reType = RT_SPRITE;
		saber.customShader = glow;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        //[/RGBSabers]

		trap_R_AddRefEntityToScene( &saber );

		for( i = 0; i < count; i++ )
		{
			VectorMA( saber.origin, dist, base_dir, saber.origin );
			effectradius = ((radius * 1.6 * v1) + flrand(0.3f, 1.8f))*radiusmult;
			saber.radius = effectradius*AngleScale;
			trap_R_AddRefEntityToScene( &saber );
		}
		
		// Do the hot core
		VectorMA( trail_muz, trail_len, trail_dir, saber.origin );
		VectorMA( trail_muz, -1, trail_dir, saber.oldorigin );

		saber.customShader = cgs.media.otSaberCoreShader;
		saber.reType = RT_LINE;
		saber.radius = coreradius;
		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {// Add the saber surface that provides color.
            sbak.customShader = cgs.media.otSaberCoreShader;
            sbak.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = sbak.shaderRGBA[3] = 0xff;			
            sbak.radius = coreradius * 1.14f;
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}

	//Fan Top
	//--------------------
	if(end_len > 1)
	{
		{
			VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
			DisTip = VectorLength( dif );

			VectorSubtract( trail_tip, cg.refdef.vieworg, dif );
			DisMuz = VectorLength( dif );

			if(DisTip > DisMuz)
			{
				DisDif = DisTip - DisMuz;
			}
			else if(DisTip < DisMuz)
			{
				DisDif = DisMuz - DisTip;
			}
			else
			{
				DisDif = 0;
			}

			if(DisDif > end_len * 0.9)
			{
				effectalpha *= 0.3;
			}
			else if(DisDif > end_len * 0.8)
			{
				effectalpha *= 0.5;
			}
			else if(DisDif > end_len * 0.7)
			{
				effectalpha *= 0.7;
			}
		}


		saber.renderfx = rfx;
		if(end_len-(effectradius*AngleScale) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (end_len - (effectradius*AngleScale));
			VectorMA( blade_tip, ((effectradius*AngleScale)/2), end_dir, saber.origin );
			VectorCopy( end_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
            else
            {
                for(i=0;i<3;i++)
                    saber.shaderRGBA[i] = rgb[i] * effectalpha;
                saber.shaderRGBA[3] = 255 * effectalpha;
            }
            //[/RGBSabers]
			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_tip, end_len, end_dir, saber.origin );
		VectorMA( blade_tip, -0.1, end_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberEndShader;
		saber.reType = RT_LINE;

		if(end_len > 9)
		{
			AngleScale = 5;
		}
		else if(end_len < 3)
		{
			AngleScale = 1;
		}
		else
		{
			AngleScale = end_len/5;
		}

		{
			AngleScale -= (((DisDif/end_len)*(DisDif/end_len))*AngleScale);

			if(AngleScale < 0.8)
				AngleScale = 0.8;
		}

		saber.radius = (coreradius * AngleScale);
		saber.saberLength = end_len;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
        if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
            saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
        else
        {
            for(i=0;i<3;i++)
                saber.shaderRGBA[i] = rgb[i];
            saber.shaderRGBA[3] = 255;
        }
        sbak = saber;
        trap_R_AddRefEntityToScene( &saber );

        if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
        {
            sbak.customShader = cgs.media.sfxSaberEnd2Shader;
            sbak.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
            sbak.radius = (coreradius * AngleScale);            
            trap_R_AddRefEntityToScene( &sbak );
        }
        //[/RGBSabers]
	}
}
//[/Movie Sabers]

//[SFXSabers]
void CG_DoSFXSaber( vec3_t blade_muz, vec3_t blade_tip, vec3_t trail_tip, vec3_t trail_muz, float lengthMax, float radius, saber_colors_t color, int rfx, qboolean doLight, qboolean doTrail, int cnum, int bnum )
{
	vec3_t	dif, mid, blade_dir, end_dir, trail_dir, base_dir;
	float	radiusmult, effectradius, coreradius, effectalpha, AngleScale;
	float	blade_len, end_len, trail_len, base_len, DisTip, DisMuz, DisDif;
	float	glowscale = 0.5;
	float 	v1, v2, len;
        //[RGBSabers]
    	vec3_t rgb={1,1,1};
	int i;
	//[/RGBSabers]

	qhandle_t	glow = 0;
	refEntity_t saber,sbak;

	VectorSubtract( blade_tip, blade_muz, blade_dir );
	VectorSubtract( trail_tip, trail_muz, trail_dir );
	blade_len = VectorLength(blade_dir);
	trail_len = VectorLength(trail_dir);
	VectorNormalize(blade_dir);
	VectorNormalize(trail_dir);

	if ( blade_len < 1.0f )
	{
		return;
	}

	VectorSubtract( trail_tip, blade_tip, end_dir );
	VectorSubtract( trail_muz, blade_muz, base_dir );
	end_len = VectorLength(end_dir);
	base_len = VectorLength(base_dir);
	VectorNormalize(end_dir);
	VectorNormalize(base_dir);

	switch( color )
	{
		case SABER_RED:
			glow = cgs.media.redSaberGlowShader;
			break;
		case SABER_ORANGE:
			glow = cgs.media.orangeSaberGlowShader;
			break;
		case SABER_YELLOW:
			glow = cgs.media.yellowSaberGlowShader;
			break;
		case SABER_GREEN:
			glow = cgs.media.greenSaberGlowShader;
			break;
		case SABER_PURPLE:
			glow = cgs.media.purpleSaberGlowShader;
			break;
		case SABER_CYAN:
			glow = cgs.media.cyanSaberGlowShader;
			break;
                //[RGBSabers]
		case SABER_SCRIPTED:
		case SABER_WHITE:
		case SABER_PIMP:
		case SABER_RGB:
			glow = cgs.media.rgbSaberGlowShader;
			break;
		case SABER_BLACK:
			glow = cgs.media.blackSaberGlowShader;
			break;
		//[/RGBSabers]
		default:
			glow = cgs.media.blueSaberGlowShader;
			break;
	}

	VectorMA( blade_muz, blade_len * 0.5f, blade_dir, mid );

	if (doLight)
	{
		CG_RGBForSaberColor( color, rgb , cnum, bnum);
		VectorScale( rgb, 0.66f, rgb );
		trap_R_AddLightToScene( mid, (blade_len*2.0f) + (random()*10.0f), rgb[0], rgb[1], rgb[2] );
	}

	//Distance Scale
	{
		VectorSubtract( mid, cg.refdef.vieworg, dif );
		len = VectorLength( dif );
		if ( len > 4000 )
		{
			len = 4000;
		}
		else if ( len < 1 )
		{
			len = 1;
		}

		v1 = ((len+400) / 400);
		v2 = ((len+4000) / 4000);

		if(end_len > 1 || base_len > 1)
		{
			if(end_len > base_len)
				glowscale = (end_len+4)*0.1;
			else
				glowscale = (base_len+4)*0.1;

			if(glowscale > 1.0)
				glowscale = 1.0;
		}
		effectalpha = glowscale;
	}

	//Angle Scale
	{
		VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
		DisTip = VectorLength( dif );

		VectorSubtract( blade_muz, cg.refdef.vieworg, dif );
		DisMuz = VectorLength( dif );

		if(DisTip > DisMuz)
		{
			DisDif = DisTip - DisMuz;
		}
		else if(DisTip < DisMuz)
		{
			DisDif = DisMuz - DisTip;
		}
		else
		{
			DisDif = 0;
		}

		AngleScale = 1.2 - (DisDif/blade_len)*(DisDif/blade_len);

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.2)
			AngleScale = 0.2;

		effectalpha *= AngleScale;

		AngleScale += 0.3;

		if(AngleScale > 1.0)
			AngleScale = 1.0;
		if(AngleScale < 0.4)
			AngleScale = 0.4;
	}

	memset( &saber, 0, sizeof( refEntity_t ));

	if (blade_len < lengthMax)
	{
		radiusmult = 0.5 + ((blade_len / lengthMax)/2);
	}
	else
	{
		radiusmult = 1.0;
	}

	effectradius	= ((radius * 1.6 * v1) + crandom() * 0.1f)*radiusmult;
	coreradius		= ((radius * 0.4 * v2) + crandom() * 0.1f)*radiusmult;

	if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
	{
		rfx |= RF_FORCEPOST;
	}

        //[RGBSabers]
	for(i=0;i<3;i++)
		rgb[i] *= 255;
	//[/RGBSabers]
        
	{
		saber.renderfx = rfx;
		if(blade_len-((effectradius*AngleScale)/2) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (blade_len - (saber.radius/2));
			VectorCopy( blade_muz, saber.origin );
			VectorCopy( blade_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
                        //[RGBSabers]
                            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                                    saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
                            else
                            {
                                    for(i=0;i<3;i++)
                                        saber.shaderRGBA[i] = rgb[i] * effectalpha;
                                    saber.shaderRGBA[3] = 255 * effectalpha;
                            }
                        //[/RGBSabers]

			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_muz, blade_len, blade_dir, saber.origin );
		VectorMA( blade_muz, -1, blade_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberBladeShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
                //[RGBSabers]
                if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                        saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
                else
                {
                        for(i=0;i<3;i++)
                            saber.shaderRGBA[i] = rgb[i];
                        saber.shaderRGBA[3] = 255;
                }
                sbak = saber;
                trap_R_AddRefEntityToScene( &saber );

                if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
                {// Add the saber surface that provides color.

                        sbak.customShader = cgs.media.sfxSaberBlade2Shader;
                        saber.reType = RT_LINE;
                        saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
                        saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
                        saber.radius = coreradius;
                        trap_R_AddRefEntityToScene( &sbak );
                }
                //[/RGBSabers]
	}

	{
		saber.renderfx = rfx;
		if(trail_len-((effectradius*AngleScale)/2) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (trail_len - (saber.radius/2));
			VectorCopy( trail_muz, saber.origin );
			VectorCopy( trail_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
                            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                                    saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
                            else
                            {
                                    for(i=0;i<3;i++)
                                        saber.shaderRGBA[i] = rgb[i] * effectalpha;
                                    saber.shaderRGBA[3] = 255 * effectalpha;
                            }
                        //[/RGBSabers]

			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( trail_muz, trail_len, trail_dir, saber.origin );
		VectorMA( trail_muz, -1, trail_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberBladeShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
                //[RGBSabers]
                if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                        saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
                else
                {
                        for(i=0;i<3;i++)
                            saber.shaderRGBA[i] = rgb[i];
                        saber.shaderRGBA[3] = 255;
                }
                sbak = saber;
                trap_R_AddRefEntityToScene( &saber );

                if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
                {// Add the saber surface that provides color.

                        sbak.customShader = cgs.media.sfxSaberBlade2Shader;
                        saber.reType = RT_LINE;
                        saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
                        saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
                        saber.radius = coreradius;
                        trap_R_AddRefEntityToScene( &sbak );
                }
                //[/RGBSabers]

	}

	VectorMA( blade_muz, blade_len - 0.5, blade_dir, blade_tip );
	VectorMA( trail_muz, trail_len - 0.5, trail_dir, trail_tip );

	if(base_len > 2)
	{
		saber.renderfx = rfx;
		if(base_len-(effectradius*AngleScale) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (base_len - (effectradius*AngleScale));
			VectorMA( blade_muz, ((effectradius*AngleScale)/2), base_dir, saber.origin );
			VectorCopy( base_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
                            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                                    saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
                            else
                            {
                                    for(i=0;i<3;i++)
                                        saber.shaderRGBA[i] = rgb[i] * effectalpha;
                                    saber.shaderRGBA[3] = 255 * effectalpha;
                            }
                        //[/RGBSabers]
			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_muz, base_len, base_dir, saber.origin );
		VectorMA( blade_muz, -0.1, base_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberBladeShader;
		saber.reType = RT_LINE;

		saber.radius = coreradius;
		saber.saberLength = base_len;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
                if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                        saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
                else
                {
                        for(i=0;i<3;i++)
                            saber.shaderRGBA[i] = rgb[i];
                        saber.shaderRGBA[3] = 255;
                }
                sbak = saber;
                trap_R_AddRefEntityToScene( &saber );

                if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
                {// Add the saber surface that provides color.

                        sbak.customShader = cgs.media.sfxSaberBlade2Shader;
                        saber.reType = RT_LINE;
                        saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
                        saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
                        saber.radius = coreradius;
                        saber.saberLength = base_len;
                        trap_R_AddRefEntityToScene( &sbak );
                }
                //[/RGBSabers]
	}

	if(end_len > 1)
	{
		{
			VectorSubtract( blade_tip, cg.refdef.vieworg, dif );
			DisTip = VectorLength( dif );

			VectorSubtract( trail_tip, cg.refdef.vieworg, dif );
			DisMuz = VectorLength( dif );

			if(DisTip > DisMuz)
			{
				DisDif = DisTip - DisMuz;
			}
			else if(DisTip < DisMuz)
			{
				DisDif = DisMuz - DisTip;
			}
			else
			{
				DisDif = 0;
			}

			if(DisDif > end_len * 0.9)
			{
				effectalpha *= 0.3;
			}
			else if(DisDif > end_len * 0.8)
			{
				effectalpha *= 0.5;
			}
			else if(DisDif > end_len * 0.7)
			{
				effectalpha *= 0.7;
			}
		}


		saber.renderfx = rfx;
		if(end_len-(effectradius*AngleScale) > 0)
		{
			saber.radius = effectradius*AngleScale;
			saber.saberLength = (end_len - (effectradius*AngleScale));
			VectorMA( blade_tip, ((effectradius*AngleScale)/2), end_dir, saber.origin );
			VectorCopy( end_dir, saber.axis[0] );
			saber.reType = RT_SABER_GLOW;
			saber.customShader = glow;
			//[RGBSabers]
                            if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                                    saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff * effectalpha;
                            else
                            {
                                    for(i=0;i<3;i++)
                                        saber.shaderRGBA[i] = rgb[i] * effectalpha;
                                    saber.shaderRGBA[3] = 255 * effectalpha;
                            }
                        //[/RGBSabers]
			trap_R_AddRefEntityToScene( &saber );
		}

		// Do the hot core
		VectorMA( blade_tip, end_len, end_dir, saber.origin );
		VectorMA( blade_tip, -0.1, end_dir, saber.oldorigin );

		saber.customShader = cgs.media.sfxSaberEndShader;
		saber.reType = RT_LINE;

		if(end_len > 9)
		{
			AngleScale = 5;
		}
		else if(end_len < 3)
		{
			AngleScale = 1;
		}
		else
		{
			AngleScale = end_len/5;
		}

		{
			AngleScale -= (((DisDif/end_len)*(DisDif/end_len))*AngleScale);

			if(AngleScale < 0.8)
				AngleScale = 0.8;
		}

		saber.radius = (coreradius * AngleScale);
		saber.saberLength = end_len;

		saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
		//[RGBSabers]
                if(color != SABER_RGB && color != SABER_PIMP && color != SABER_WHITE && color != SABER_SCRIPTED)
                        saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
                else
                {
                        for(i=0;i<3;i++)
                            saber.shaderRGBA[i] = rgb[i];
                        saber.shaderRGBA[3] = 255;
                }
                sbak = saber;
                trap_R_AddRefEntityToScene( &saber );

                if(color == SABER_RGB || color == SABER_PIMP || color == SABER_WHITE || color == SABER_SCRIPTED)
                {

                        sbak.customShader = cgs.media.sfxSaberEnd2Shader;
                        saber.reType = RT_LINE;
                        saber.shaderTexCoord[0] = saber.shaderTexCoord[1] = 1.0f;
                        saber.shaderRGBA[0] = saber.shaderRGBA[1] = saber.shaderRGBA[2] = saber.shaderRGBA[3] = 0xff;
                        saber.radius = (coreradius * AngleScale);
                        saber.saberLength = end_len;
                        trap_R_AddRefEntityToScene( &sbak );
                }
                //[/RGBSabers]
	}
}
//[/SFXSabers]

//--------------------------------------------------------------
// CG_GetTagWorldPosition
//
// Can pass in NULL for the axis
//--------------------------------------------------------------
void CG_GetTagWorldPosition( refEntity_t *model, char *tag, vec3_t pos, vec3_t axis[3])
{
	orientation_t	orientation;
	int i = 0;

	// Get the requested tag
	trap_R_LerpTag( &orientation, model->hModel, model->oldframe, model->frame,
		1.0f - model->backlerp, tag );

	VectorCopy( model->origin, pos );
	for ( i = 0 ; i < 3 ; i++ ) 
	{
		VectorMA( pos, orientation.origin[i], model->axis[i], pos );
	}

	if ( axis )
	{
		MatrixMultiply( orientation.axis, model->axis, axis );
	}
}

#define	MAX_MARK_FRAGMENTS	128
#define	MAX_MARK_POINTS		384
extern markPoly_t *CG_AllocMark();

void CG_CreateSaberMarks( vec3_t start, vec3_t end, vec3_t normal )
{
//	byte			colors[4];
	int				i, j;
	int				numFragments;
	vec3_t			axis[3], originalPoints[4], mid;
	vec3_t			markPoints[MAX_MARK_POINTS], projection;
	polyVert_t		*v, verts[MAX_VERTS_ON_POLY];
	markPoly_t		*mark;
	markFragment_t	markFragments[MAX_MARK_FRAGMENTS], *mf;

	float	radius = 0.65f;

	if ( !cg_addMarks.integer ) 
	{
		return;
	}

	VectorSubtract( end, start, axis[1] );
	VectorNormalize( axis[1] );

	// create the texture axis
	VectorCopy( normal, axis[0] );
	CrossProduct( axis[1], axis[0], axis[2] );

	// create the full polygon that we'll project
	for ( i = 0 ; i < 3 ; i++ ) 
	{	// stretch a bit more in the direction that we are traveling in...  debateable as to whether this makes things better or worse
		originalPoints[0][i] = start[i] - radius * axis[1][i] - radius * axis[2][i];
		originalPoints[1][i] = end[i] + radius * axis[1][i] - radius * axis[2][i];
		originalPoints[2][i] = end[i] + radius * axis[1][i] + radius * axis[2][i];
		originalPoints[3][i] = start[i] - radius * axis[1][i] + radius * axis[2][i];
	}

	VectorScale( normal, -1, projection );

	// get the fragments
	numFragments = trap_CM_MarkFragments( 4, (const float (*)[3])originalPoints,
					projection, MAX_MARK_POINTS, markPoints[0], MAX_MARK_FRAGMENTS, markFragments );

	for ( i = 0, mf = markFragments ; i < numFragments ; i++, mf++ ) 
	{
		// we have an upper limit on the complexity of polygons that we store persistantly
		if ( mf->numPoints > MAX_VERTS_ON_POLY ) 
		{
			mf->numPoints = MAX_VERTS_ON_POLY;
		}

		for ( j = 0, v = verts ; j < mf->numPoints ; j++, v++ ) 
		{
			vec3_t delta;

			// Set up our texture coords, this may need some work 
			VectorCopy( markPoints[mf->firstPoint + j], v->xyz );
			VectorAdd( end, start, mid );
			VectorScale( mid, 0.5f, mid );
			VectorSubtract( v->xyz, mid, delta );

			v->st[0] = 0.5 + DotProduct( delta, axis[1] ) * (0.05f + random() * 0.03f); 
			v->st[1] = 0.5 + DotProduct( delta, axis[2] ) * (0.15f + random() * 0.05f);	
		}

		if (cg_saberDynamicMarks.integer)
		{
			int i = 0;
			int i_2 = 0;
			addpolyArgStruct_t apArgs;
			vec3_t x;

			memset (&apArgs, 0, sizeof(apArgs));

			while (i < 4)
			{
				while (i_2 < 3)
				{
					apArgs.p[i][i_2] = verts[i].xyz[i_2];

					i_2++;
				}

				i_2 = 0;
				i++;
			}

			i = 0;
			i_2 = 0;

			while (i < 4)
			{
				while (i_2 < 2)
				{
					apArgs.ev[i][i_2] = verts[i].st[i_2];

					i_2++;
				}

				i_2 = 0;
				i++;
			}

			//When using addpoly, having a situation like this tends to cause bad results.
			//(I assume it doesn't like trying to draw a polygon over two planes and extends
			//the vertex out to some odd value)
			VectorSubtract(apArgs.p[0], apArgs.p[3], x);
			if (VectorLength(x) > 3.0f)
			{
				return;
			}

			apArgs.numVerts = mf->numPoints;
			VectorCopy(vec3_origin, apArgs.vel);
			VectorCopy(vec3_origin, apArgs.accel);

			apArgs.alpha1 = 1.0f;
			apArgs.alpha2 = 0.0f;
			apArgs.alphaParm = 255.0f;

			VectorSet(apArgs.rgb1, 0.0f, 0.0f, 0.0f);
			VectorSet(apArgs.rgb2, 0.0f, 0.0f, 0.0f);

			apArgs.rgbParm = 0.0f;

			apArgs.bounce = 0;
			apArgs.motionDelay = 0;
			apArgs.killTime = cg_saberDynamicMarkTime.integer;
			apArgs.shader = cgs.media.rivetMarkShader;
			apArgs.flags = 0x08000000|0x00000004;

			trap_FX_AddPoly(&apArgs);

			apArgs.shader = cgs.media.mSaberDamageGlow;
			apArgs.rgb1[0] = 215 + random() * 40.0f;
			apArgs.rgb1[1] = 96 + random() * 32.0f;
			apArgs.rgb1[2] = apArgs.alphaParm = random()*15.0f;

			apArgs.rgb1[0] /= 255;
			apArgs.rgb1[1] /= 255;
			apArgs.rgb1[2] /= 255;
			VectorCopy(apArgs.rgb1, apArgs.rgb2);

			apArgs.killTime = 100;

			trap_FX_AddPoly(&apArgs);
		}
		else
		{
			// save it persistantly, do burn first
			mark = CG_AllocMark();
			mark->time = cg.time;
			mark->alphaFade = qtrue;
			mark->markShader = cgs.media.rivetMarkShader;
			mark->poly.numVerts = mf->numPoints;
			mark->color[0] = mark->color[1] = mark->color[2] = mark->color[3] = 255;
			memcpy( mark->verts, verts, mf->numPoints * sizeof( verts[0] ) );

			// And now do a glow pass
			// by moving the start time back, we can hack it to fade out way before the burn does
			mark = CG_AllocMark();
			mark->time = cg.time - 8500;
			mark->alphaFade = qfalse;
			mark->markShader = cgs.media.mSaberDamageGlow;
			mark->poly.numVerts = mf->numPoints;
			mark->color[0] = 215 + random() * 40.0f;
			mark->color[1] = 96 + random() * 32.0f;
			mark->color[2] = mark->color[3] = random()*15.0f;
			memcpy( mark->verts, verts, mf->numPoints * sizeof( verts[0] ) );
		}
	}
}


static qboolean CG_PtrLooksPoisonedLocal(const void *p)
{
	uintptr_t v = (uintptr_t)p;
	if (!v) return qtrue;
	if (v < 0x10000) return qtrue;
	if (v == 0xFEEEFEEE) return qtrue;
	if (v == 0xDDDDDDDD) return qtrue;
	if (v == 0xCCCCCCCC) return qtrue;
	if (v == 0xCDCDCDCD) return qtrue;
	return qfalse;
}

qboolean CG_G2TraceCollide(trace_t* tr, vec3_t const mins, vec3_t const maxs, const vec3_t lastValidStart, const vec3_t lastValidEnd)
{
	G2Trace_t		G2Trace;
	centity_t* g2Hit;
	vec3_t			angles;
	int				tN = 0;
	float			fRadius = 0.0f;

	// Defensive argument validation
	if (!tr) {
		return qfalse;
	}
	if (tr->entityNum < 0 || tr->entityNum >= MAX_GENTITIES) {
		return qfalse;
	}
	if (!lastValidStart || !lastValidEnd) {
		// caller must provide valid start/end
		return qfalse;
	}

	// quick sanity on mins/maxs -> radius
	if (mins && maxs && (mins[0] || maxs[0])) {
		fRadius = (maxs[0] - mins[0]) / 2.0f;
		if (!(fRadius >= 0.0f && fRadius < 1e6f)) {
			fRadius = 0.0f;
		}
	}

	memset(&G2Trace, 0, sizeof(G2Trace));
	while (tN < MAX_G2_COLLISIONS) {
		G2Trace[tN].mEntityNum = -1;
		tN++;
	}
	g2Hit = &cg_entities[tr->entityNum];

	// Only attempt Ghoul2 collision on stable entity types with valid Ghoul2 instances.
	if (g2Hit) {
		switch (g2Hit->currentState.eType) {
		case ET_PLAYER:
		case ET_NPC:
		case ET_BODY:
			break;
		default:
			return qfalse;
		}
		if (CG_PtrLooksPoisonedLocal(g2Hit->ghoul2)) {
			return qfalse;
		}
		// If the Ghoul2 handle exists but has no models, CollisionDetect can crash inside the engine.
		if (g2Hit->ghoul2 && !trap_G2_HaveWeGhoul2Models(g2Hit->ghoul2)) {
			return qfalse;
		}
	}

	if (g2Hit && g2Hit->ghoul2)
	{
		angles[ROLL] = angles[PITCH] = 0;
		angles[YAW] = g2Hit->lerpAngles[YAW];

		vec3_t tempScale = { 1.0f, 1.0f, 1.0f };
		const float* scalePtr = g2Hit->modelScale;

		// Inline validation of scalePtr (no aux functions)
		int scaleValid = qtrue;
		if (!scalePtr) {
			scaleValid = qfalse;
		}
		else {
			for (int i = 0; i < 3; ++i) {
				float v = scalePtr[i];
				if (!(v == v) || fabsf(v) > 1e30f) { // NaN or insane
					scaleValid = qfalse;
					break;
				}
			}
		}
		if (!scaleValid) {
			scalePtr = tempScale;
		}
		else {
			if (!(scalePtr[0] > 0.0f && scalePtr[0] < 10000.0f &&
				scalePtr[1] > 0.0f && scalePtr[1] < 10000.0f &&
				scalePtr[2] > 0.0f && scalePtr[2] < 10000.0f)) {
				scalePtr = tempScale;
			}
		}

		// Inline validation of lastValidStart/lastValidEnd contents
		int startValid = qtrue, endValid = qtrue;
		for (int i = 0; i < 3; ++i) {
			float s = lastValidStart[i];
			float e = lastValidEnd[i];
			if (!(s == s) || fabsf(s) > 1e30f) { startValid = qfalse; }
			if (!(e == e) || fabsf(e) > 1e30f) { endValid = qfalse; }
		}
		if (!startValid || !endValid) {
			return qfalse;
		}

		/* Defensive: skip Ghoul2 collision for entities without valid G2, and for vehicles (use bbox/trace path). */
		if (!g2Hit->ghoul2) {
			return qfalse;
		}
		if (g2Hit->currentState.eType == ET_NPC && g2Hit->currentState.NPC_class == CLASS_VEHICLE) {
			return qfalse;
		}

		// Copy into locals to ensure we never pass transient pointers
		vec3_t safeStart, safeEnd, safeScale;
		safeStart[0] = lastValidStart[0]; safeStart[1] = lastValidStart[1]; safeStart[2] = lastValidStart[2];
		safeEnd[0] = lastValidEnd[0]; safeEnd[1] = lastValidEnd[1]; safeEnd[2] = lastValidEnd[2];
		safeScale[0] = scalePtr[0]; safeScale[1] = scalePtr[1]; safeScale[2] = scalePtr[2];

		// Re-check before calling into the engine (defensive against mid-frame invalidation).
		if (!g2Hit->ghoul2 || CG_PtrLooksPoisonedLocal(g2Hit->ghoul2)) {
			return qfalse;
		}


		if (cg_optvehtrace.integer &&
			g2Hit->currentState.eType == ET_NPC &&
			g2Hit->currentState.NPC_class == CLASS_VEHICLE &&
			g2Hit->m_pVehicle)
		{
			trap_G2API_CollisionDetectCache(G2Trace, g2Hit->ghoul2, angles, g2Hit->lerpOrigin, cg.time, g2Hit->currentState.number, safeStart, safeEnd, safeScale, 0, cg_g2TraceLod.integer, fRadius);
		}
		else
		{
			trap_G2API_CollisionDetect(G2Trace, g2Hit->ghoul2, angles, g2Hit->lerpOrigin, cg.time, g2Hit->currentState.number, safeStart, safeEnd, safeScale, 0, cg_g2TraceLod.integer, fRadius);
		}

		if (G2Trace[0].mEntityNum != g2Hit->currentState.number)
		{
			tr->fraction = 1.0f;
			tr->entityNum = ENTITYNUM_NONE;
			tr->startsolid = 0;
			tr->allsolid = 0;
			return qfalse;
		}
		else
		{ //Yay!
			VectorCopy(G2Trace[0].mCollisionPosition, tr->endpos);
			VectorCopy(G2Trace[0].mCollisionNormal, tr->plane.normal);
			return qtrue;
		}
	}

	return qfalse;
}

void CG_G2SaberEffects(vec3_t start, vec3_t end, centity_t *owner)
{
	trace_t trace;
	vec3_t startTr;
	vec3_t endTr;
	qboolean backWards = qfalse;
	qboolean doneWithTraces = qfalse;

	while (!doneWithTraces)
	{
		if (!backWards)
		{
			VectorCopy(start, startTr);
			VectorCopy(end, endTr);
		}
		else
		{
			VectorCopy(end, startTr);
			VectorCopy(start, endTr);
		}

		CG_Trace( &trace, startTr, NULL, NULL, endTr, owner->currentState.number, MASK_PLAYERSOLID );

		if (trace.entityNum < MAX_CLIENTS)
		{ //hit a client..
			CG_G2TraceCollide(&trace, NULL, NULL, startTr, endTr);

			if (trace.entityNum != ENTITYNUM_NONE)
			{ //it succeeded with the ghoul2 trace
				trap_FX_PlayEffectID( cgs.effects.mSaberBloodSparks, trace.endpos, trace.plane.normal, -1, -1 );
				trap_S_StartSound(trace.endpos, trace.entityNum, CHAN_AUTO, trap_S_RegisterSound(va("sound/weapons/saber/saberhit%i.wav", Q_irand(1, 3))));
			}
		}

		if (!backWards)
		{
			backWards = qtrue;
		}
		else
		{
			doneWithTraces = qtrue;
		}
	}
}

#define CG_MAX_SABER_COMP_TIME 400 //last registered saber entity hit must match within this many ms for the client effect to take place.

static qboolean CG_GoreFloatIsSane(float value)
{
	/* NaN fails value == value; infinities fail the magnitude bound. */
	return (qboolean)(value == value && fabs(value) < 1.0e30f);
}

static qboolean CG_GoreVec3IsSane(const vec3_t value)
{
	return (qboolean)(CG_GoreFloatIsSane(value[0]) &&
		CG_GoreFloatIsSane(value[1]) &&
		CG_GoreFloatIsSane(value[2]));
}

void CG_AddGhoul2Mark(int shader, float size, vec3_t start, vec3_t end, int entnum,
	vec3_t entposition, float entangle, void* ghoul2, vec3_t scale, int lifeTime)
{
	vec3_t rayDir;
	SSkinGoreData goreSkin;

	if (!ghoul2 || !scale || !start || !end || !entposition)
		return;

	if (entnum < 0 || entnum >= MAX_GENTITIES)
		return;

	if (CG_PtrLooksPoisonedLocal(ghoul2))
		return;

	if (cg_entities[entnum].ghoul2 != ghoul2)
		return;

	if (!CG_GoreFloatIsSane(size) || !(size > 0.0001f) ||
		!CG_GoreFloatIsSane(entangle) ||
		!CG_GoreVec3IsSane(start) || !CG_GoreVec3IsSane(end) ||
		!CG_GoreVec3IsSane(entposition) || !CG_GoreVec3IsSane(scale))
	{
		return;
	}

	VectorSubtract(end, start, rayDir);
	if (!(VectorNormalize(rayDir) >= 0.1f) || !CG_GoreVec3IsSane(rayDir))
		return;

	memset(&goreSkin, 0, sizeof(goreSkin));

	if (trap_G2API_GetNumGoreMarks(ghoul2, 0) >= cg_ghoul2Marks.integer)
	{
		return;
	}

	goreSkin.growDuration = -1;
	goreSkin.goreScaleStartFraction = 1.0f;
	goreSkin.frontFaces = qtrue;
	goreSkin.backFaces = qtrue;
	goreSkin.lifeTime = lifeTime;
	goreSkin.baseModelOnly = qfalse;

	goreSkin.currentTime = cg.time;
	goreSkin.entNum = entnum;
	goreSkin.SSize = size;
	goreSkin.TSize = size;
	goreSkin.theta = flrand(0.0f, 6.28f);
	goreSkin.shader = shader;

	if (!scale[0] && !scale[1] && !scale[2])
	{
		VectorSet(goreSkin.scale, 1.0f, 1.0f, 1.0f);
	}
	else
	{
		/* A zero scale axis makes the transformed model degenerate.  Gore is
		 * cosmetic, so skip the mark instead of feeding a bad transform to G2. */
		if (!(fabs(scale[0]) > 0.0001f) ||
			!(fabs(scale[1]) > 0.0001f) ||
			!(fabs(scale[2]) > 0.0001f))
		{
			return;
		}
		VectorCopy(scale, goreSkin.scale);
	}

	VectorCopy(start, goreSkin.hitLocation);
	VectorCopy(rayDir, goreSkin.rayDirection);
	VectorCopy(entposition, goreSkin.position);
	goreSkin.angles[YAW] = entangle;

	/* The Ghoul2 pointer can be replaced when a client/model is rebuilt. */
	if (cg_entities[entnum].ghoul2 != ghoul2)
	{
		return;
	}

	/* This syscall is synchronous.  Keep the gore descriptor on the stack;
	 * the previous TrueMalloc version leaked one allocation for every mark. */
	trap_G2API_AddSkinGore(ghoul2, &goreSkin);
}

void CG_SaberCompWork(vec3_t start, vec3_t end, centity_t *owner, int saberNum, int bladeNum)
{
	trace_t trace;
	vec3_t startTr;
	vec3_t endTr;
	qboolean backWards = qfalse;
	qboolean doneWithTraces = qfalse;
	qboolean doEffect = qfalse;
	clientInfo_t *client = NULL;

	if ((cg.time - owner->serverSaberHitTime) > CG_MAX_SABER_COMP_TIME)
	{
		return;
	}

	if (cg.time == owner->serverSaberHitTime)
	{ //don't want to do it the same frame as the server hit, to avoid burst effect concentrations every x ms.
		return;
	}

	while (!doneWithTraces)
	{
		if (!backWards)
		{
			VectorCopy(start, startTr);
			VectorCopy(end, endTr);
		}
		else
		{
			VectorCopy(end, startTr);
			VectorCopy(start, endTr);
		}

		CG_Trace( &trace, startTr, NULL, NULL, endTr, owner->currentState.number, MASK_PLAYERSOLID );

		if (trace.entityNum == owner->serverSaberHitIndex)
		{ //this is the guy the server says we last hit, so continue.
			if (cg_entities[trace.entityNum].ghoul2)
			{ //If it has a g2 instance, do the proper ghoul2 checks
				CG_G2TraceCollide(&trace, NULL, NULL, startTr, endTr);

				if (trace.entityNum != ENTITYNUM_NONE)
				{ //it succeeded with the ghoul2 trace
					doEffect = qtrue;

					if (cg_ghoul2Marks.integer)
					{
						vec3_t ePos;
						centity_t *trEnt = &cg_entities[trace.entityNum];

						if (trEnt->ghoul2)
						{
							if (trEnt->currentState.eType != ET_NPC ||
								trEnt->currentState.NPC_class != CLASS_VEHICLE ||
								!trEnt->m_pVehicle ||
								trEnt->m_pVehicle->m_pVehicleInfo->type != VH_FIGHTER)
							{ //don't do on fighters cause they have crazy full axial angles
								int weaponMarkShader = 0, markShader = cgs.media.bdecal_saberglow;

		
								VectorSubtract(endTr, trace.endpos, ePos);
								VectorNormalize(ePos);
								VectorMA(trace.endpos, 4.0f, ePos, ePos);

								if (owner->currentState.eType == ET_NPC)
								{
									client = owner->npcClient;
																	  
															
								}
								else
								{
									client = &cgs.clientinfo[owner->currentState.clientNum];
								}
								if ( client 
									&& client->infoValid )
								{
									if ( WP_SaberBladeUseSecondBladeStyle( &client->saber[saberNum], bladeNum ) )
									{
										if ( client->saber[saberNum].g2MarksShader2 )
										{//we have a shader to use instead of the standard mark shader
											markShader = client->saber[saberNum].g2MarksShader2;
										}
										if ( client->saber[saberNum].g2WeaponMarkShader2 )
										{//we have a shader to use as a splashback onto the weapon model
											weaponMarkShader = client->saber[saberNum].g2WeaponMarkShader2;
										}
									}
									else
									{
										if ( client->saber[saberNum].g2MarksShader )
										{//we have a shader to use instead of the standard mark shader
											markShader = client->saber[saberNum].g2MarksShader;
										}
										if ( client->saber[saberNum].g2WeaponMarkShader )
										{//we have a shader to use as a splashback onto the weapon model
											weaponMarkShader = client->saber[saberNum].g2WeaponMarkShader;
										}
									}
								}
								//ROP VEHICLE_IMP START
								//Cannot be marked if we are a vehicle which - well - can't be marked ;)
								if(!(trEnt->currentState.NPC_class == CLASS_VEHICLE 
									&& trEnt->m_pVehicle && trEnt->m_pVehicle->m_pVehicleInfo->ResistsMarking))
								{
									//[RGBSabers]
									CG_AddGhoul2Mark(markShader, flrand(3.0f, 4.0f),
										trace.endpos, ePos, trace.entityNum, trEnt->lerpOrigin, trEnt->lerpAngles[YAW],
										trEnt->ghoul2, trEnt->modelScale, Q_irand(5000, 10000));
									if ( weaponMarkShader )
									{
										vec3_t splashBackDir;
										VectorScale( ePos, -1 , splashBackDir );
										CG_AddGhoul2Mark(weaponMarkShader, flrand(0.5f, 2.0f),
											trace.endpos, splashBackDir, owner->currentState.clientNum, owner->lerpOrigin, owner->lerpAngles[YAW],
											owner->ghoul2, owner->modelScale, Q_irand(5000, 10000));
									}
									//[/RGBSabers]
								}
								//ROP VEHICLE_IMP END
							}
						}
					}
				}
			}
			else
			{ //otherwise, we're all set.
				doEffect = qtrue;
			}

			if (doEffect)
			{
				int hitPersonFxID = cgs.effects.mSaberBloodSparks;
				int hitOtherFxID = cgs.effects.mSaberCut;

				if (owner->currentState.eType == ET_NPC)
				{
					client = owner->npcClient;
				}
				else
				{
					client = &cgs.clientinfo[owner->currentState.clientNum];
				}
				if ( client && client->infoValid )
				{
					if ( WP_SaberBladeUseSecondBladeStyle( &client->saber[saberNum], bladeNum ) )
					{//use second blade style values
						if ( client->saber[saberNum].hitPersonEffect2 )
						{
							hitPersonFxID = client->saber[saberNum].hitPersonEffect2;
						}
						if ( client->saber[saberNum].hitOtherEffect2 )
						{//custom hit other effect
							hitOtherFxID = client->saber[saberNum].hitOtherEffect2;
						}
					}
					else
					{//use first blade style values
						if ( client->saber[saberNum].hitPersonEffect )
						{
							hitPersonFxID = client->saber[saberNum].hitPersonEffect;
						}
						if ( client->saber[saberNum].hitOtherEffect )
						{//custom hit other effect
							hitOtherFxID = client->saber[saberNum].hitOtherEffect;
						}
					}
				}
				if (!trace.plane.normal[0] && !trace.plane.normal[1] && !trace.plane.normal[2])
				{ //who cares, just shoot it somewhere.
					trace.plane.normal[1] = 1;
				}

				if (owner->serverSaberFleshImpact)
				{ //do standard player/live ent hit sparks
					trap_FX_PlayEffectID( hitPersonFxID, trace.endpos, trace.plane.normal, -1, -1 );
					//trap_S_StartSound(trace.endpos, trace.entityNum, CHAN_AUTO, trap_S_RegisterSound(va("sound/weapons/saber/saberhit%i.wav", Q_irand(1, 3))));
				}
				else
				{ //do the cut effect
					trap_FX_PlayEffectID( hitOtherFxID, trace.endpos, trace.plane.normal, -1, -1 );
				}
				doEffect = qfalse;
			}
		}

		/*
		if (!backWards)
		{
			backWards = qtrue;
		}
		else
		{
			doneWithTraces = qtrue;
		}
		*/
		doneWithTraces = qtrue; //disabling backwards tr for now, sometimes it just makes too many effects.
	}
}


#define SABER_TRAIL_TIME	40.0f
#define FX_USE_ALPHA		0x08000000

							   
qboolean BG_SuperBreakWinAnim( int anim );
							 

void CG_AddSaberBlade( centity_t *cent, centity_t *scent, refEntity_t *saber, int renderfx, int modelIndex, int saberNum, int bladeNum, vec3_t origin, vec3_t angles, qboolean fromSaber, qboolean dontDraw)
{
	vec3_t	org_, end, v,
	axis_[3] = {{0,0,0}, {0,0,0}, {0,0,0}};	// shut the compiler up
	//[SFXSabers]
	vec3_t	rgb1={255.0f,255.0f,255.0f};
	//[/SFXSabers]
	trace_t	trace;
	int i = 0;
	int trailDur;
	float saberLen;
	float diff;
	clientInfo_t *client;
	centity_t *saberEnt;
	saberTrail_t *saberTrail = NULL;
	mdxaBone_t	boltMatrix;
	vec3_t futureAngles;
	effectTrailArgStruct_t fx;
	int scolor = 0;
	int	useModelIndex = 0;
	//[Movie Sabers]
	vec3_t draw_dir;
	float  draw_len;
	//[/Movie Sabers]

	if (cent->currentState.eType == ET_NPC)
	{
		client = cent->npcClient;
		assert(client);
	}
	else
	{
		client = &cgs.clientinfo[cent->currentState.number];
	}

	CG_CampaignSaber(cent, client, saberNum);
	saberEnt = &cg_entities[cent->currentState.saberEntityNum];
	saberLen = client->saber[saberNum].blade[bladeNum].length;

	if (saberLen <= 0 && !dontDraw)
	{ //don't bother then.
		return;
	}

	futureAngles[YAW] = angles[YAW];
	futureAngles[PITCH] = angles[PITCH];
	futureAngles[ROLL] = angles[ROLL];


	if ( fromSaber )
	{
		useModelIndex = 0;
	}
	else
	{
		useModelIndex = saberNum+1;
	}
	//Assume bladeNum is equal to the bolt index because bolts should be added in order of the blades.
	//if there is an effect on this blade, play it
	if (  !WP_SaberBladeUseSecondBladeStyle( &client->saber[saberNum], bladeNum )
			&& client->saber[saberNum].bladeEffect )
	{
		trap_FX_PlayBoltedEffectID(client->saber[saberNum].bladeEffect, scent->lerpOrigin, 
			scent->ghoul2, bladeNum, scent->currentState.number, useModelIndex, -1, qfalse);
	}
	else if ( WP_SaberBladeUseSecondBladeStyle( &client->saber[saberNum], bladeNum )
			&& client->saber[saberNum].bladeEffect2 )
	{
		trap_FX_PlayBoltedEffectID(client->saber[saberNum].bladeEffect2, scent->lerpOrigin, 
			scent->ghoul2, bladeNum, scent->currentState.number, useModelIndex, -1, qfalse);
	}
	//get the boltMatrix
	trap_G2API_GetBoltMatrix(scent->ghoul2, useModelIndex, bladeNum, &boltMatrix, futureAngles, origin, cg.time, cgs.gameModels, scent->modelScale);
	// work the matrix axis stuff into the original axis and origins used.
	BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, org_);
	BG_GiveMeVectorFromMatrix(&boltMatrix, NEGATIVE_Y, axis_[0]);

			
									  
	  
	if (!fromSaber && saberEnt && !cent->currentState.saberInFlight)
	{
		VectorCopy(org_, saberEnt->currentState.pos.trBase);

		VectorCopy(axis_[0], saberEnt->currentState.apos.trBase);
	}
			
  
	  

	VectorMA( org_, saberLen, axis_[0], end );
	
	VectorAdd( end, axis_[0], end );

	if (cent->currentState.eType == ET_NPC)
	{
		
			scolor = client->saber[saberNum].blade[bladeNum].color;
		
	}
	else
	{
		if (saberNum == 0)
		{
			scolor = client->icolor1;
		}
		else
		{
			scolor = client->icolor2;
		}
	}

	//[RGBSabers]
	if(((obp_teamrgbsabers.integer < 1) 
		|| (obp_teamrgbsabers.integer == 1 && cg.snap && cg.snap->ps.clientNum != cent->currentState.number)) &&
		BG_IsTeamGametype(cgs.gametype) &&
		cgs.gametype != GT_SINGLEPLAYER &&
		cgs.gametype != GT_SIEGE &&
		!cgs.jediVmerc &&
		cent->currentState.eType != ET_NPC)
	/*
	if (cgs.gametype >= GT_TEAM &&
		cgs.gametype != GT_SIEGE &&
		!cgs.jediVmerc &&
		cent->currentState.eType != ET_NPC)
	*/
	//[/RGBSabers]
	{//racc - in a team game where we want to override the saber colors.
		if (client->team == TEAM_RED)
		{
			scolor = SABER_RED;
		}
		else if (client->team == TEAM_BLUE)
		{
			scolor = SABER_BLUE;
		}
	}


	if (!cg_saberContact.integer)
	{ //if we don't have saber contact enabled, just add the blade and don't care what it's touching
		goto CheckTrail;
	}

	if (!dontDraw)
	{
		if (cg_saberModelTraceEffect.integer)
		{
			CG_G2SaberEffects(org_, end, cent);
		}
		else if (cg_saberClientVisualCompensation.integer)
		{
			CG_Trace( &trace, org_, NULL, NULL, end, ENTITYNUM_NONE, MASK_SOLID );

			if (trace.fraction != 1)
			{ //nudge the endpos a very small amount from the beginning to the end, so the comp trace hits at the end.
			//I'm only bothering with this because I want to do a backwards trace too in the comp trace, so if the
			//blade is sticking through a player or something the standard trace doesn't it, it will make sparks
			//on each side.
				vec3_t seDif;

				VectorSubtract(trace.endpos, org_, seDif);
				VectorNormalize(seDif);
				trace.endpos[0] += seDif[0]*0.1f;
				trace.endpos[1] += seDif[1]*0.1f;
				trace.endpos[2] += seDif[2]*0.1f;
			}

			
										
	  
			if (client->saber[saberNum].blade[bladeNum].storageTime < cg.time)
			{ //debounce it in case our framerate is absurdly high. Using storageTime since it's not used for anything else in the client.
				CG_SaberCompWork(org_, trace.endpos, cent, saberNum, bladeNum);

				client->saber[saberNum].blade[bladeNum].storageTime = cg.time + 5;
	
			
			}
	  
		}

		for ( i = 0; i < 1; i++ )//was 2 because it would go through architecture and leave saber trails on either side of the brush - but still looks bad if we hit a corner, blade is still 8 longer than hit
		{
			if ( i )
			{//tracing from end to base
				CG_Trace( &trace, end, NULL, NULL, org_, ENTITYNUM_NONE, MASK_SOLID );
			}
			else
			{//tracing from base to end
				CG_Trace( &trace, org_, NULL, NULL, end, ENTITYNUM_NONE, MASK_SOLID );
			}

			
//			if(cent->currentState.userInt3 & (1 << FLAG_DODGE_LIGHT))
//			{//player's dodge is getting low, spark their saber hilt a bit as a warning.
//					vec3_t efxDir;
//					VectorSubtract(end, org_, efxDir);
//					VectorNormalize(efxDir);
//					trap_FX_PlayEffectID( cgs.effects.mSparks, org_, efxDir, -1, -1 );
//			}
//			else if(cent->currentState.userInt3 & (1 << FLAG_DODGE_CRITICAL))
//			{//player's dodge is critical, heavily spark their saber hilt.
//				vec3_t efxDir;
//				VectorSubtract(end, org_, efxDir);
//				VectorNormalize(efxDir);
//				trap_FX_PlayEffectID( cgs.effects.mSaberBloodSparksSmall, org_, efxDir, -1, -1 );
//			}
			
			if ( trace.fraction < 1.0f )
			{
				vec3_t trDir;
				VectorCopy(trace.plane.normal, trDir);
				if (!trDir[0] && !trDir[1] && !trDir[2])
				{
					trDir[1] = 1;
				}

				if ( (client->saber[saberNum].saberFlags2&SFL2_NO_WALL_MARKS) )
				{//don't actually draw the marks/impact effects
				}
				else
				{
					if (!(trace.surfaceFlags & SURF_NOIMPACT) ) // never spark on sky
					{
						trap_FX_PlayEffectID( cgs.effects.mSparks, trace.endpos, trDir, -1, -1 );
					}
				}

				//Stop saber? (it wouldn't look right if it was stuck through a thin wall and unable to hurt players on the other side)
				VectorSubtract(org_, trace.endpos, v);
				saberLen = VectorLength(v);

				VectorCopy(trace.endpos, end);

				if ( (client->saber[saberNum].saberFlags2&SFL2_NO_WALL_MARKS) )
				{//don't actually draw the marks
				}
				else
				{//draw marks if we hit a wall
					// All I need is a bool to mark whether I have a previous point to work with.
					//....come up with something better..
					if ( client->saber[saberNum].blade[bladeNum].trail.haveOldPos[i] )
					{
						if ( trace.entityNum == ENTITYNUM_WORLD || cg_entities[trace.entityNum].currentState.eType == ET_TERRAIN || (cg_entities[trace.entityNum].currentState.eFlags & EF_PERMANENT) )
						{//only put marks on architecture
							// Let's do some cool burn/glowing mark bits!!!
							CG_CreateSaberMarks( client->saber[saberNum].blade[bladeNum].trail.oldPos[i], trace.endpos, trace.plane.normal );
						
							//make a sound
							if ( cg.time - client->saber[saberNum].blade[bladeNum].hitWallDebounceTime >= 100 )
							{//ugh, need to have a real sound debouncer... or do this game-side
								client->saber[saberNum].blade[bladeNum].hitWallDebounceTime = cg.time;
								trap_S_StartSound ( trace.endpos, -1, CHAN_WEAPON, trap_S_RegisterSound( va("sound/weapons/saber/saberhitwall%i", Q_irand(1, 3)) ) );
							}
						}
					}
					else
					{
						// if we impact next frame, we'll mark a slash mark
						client->saber[saberNum].blade[bladeNum].trail.haveOldPos[i] = qtrue;
		//				CG_ImpactMark( cgs.media.rivetMarkShader, client->saber[saberNum].blade[bladeNum].trail.oldPos[i], client->saber[saberNum].blade[bladeNum].trail.oldNormal[i],
		//						0.0f, 1.0f, 1.0f, 1.0f, 1.0f, qfalse, 1.1f, qfalse );
					}
				}

				// stash point so we can connect-the-dots later
				VectorCopy( trace.endpos, client->saber[saberNum].blade[bladeNum].trail.oldPos[i] );
				VectorCopy( trace.plane.normal, client->saber[saberNum].blade[bladeNum].trail.oldNormal[i] );
			}
			else
			{
				if ( client->saber[saberNum].blade[bladeNum].trail.haveOldPos[i] )
				{
					// Hmmm, no impact this frame, but we have an old point
					// Let's put the mark there, we should use an endcap mark to close the line, but we 
					//	can probably just get away with a round mark
	//					CG_ImpactMark( cgs.media.rivetMarkShader, client->saber[saberNum].blade[bladeNum].trail.oldPos[i], client->saber[saberNum].blade[bladeNum].trail.oldNormal[i],
	//							0.0f, 1.0f, 1.0f, 1.0f, 1.0f, qfalse, 1.1f, qfalse );
				}

				// we aren't impacting, so turn off our mark tracking mechanism
				client->saber[saberNum].blade[bladeNum].trail.haveOldPos[i] = qfalse;
			}
		}
	}

		   

CheckTrail:   
        
	if (!cg_saberTrail.integer)
	{ //don't do the trail in this case
		goto JustDoIt;
	}

	if ( (!WP_SaberBladeUseSecondBladeStyle( &client->saber[saberNum], bladeNum ) && client->saber[saberNum].trailStyle > 1 )
		 || ( WP_SaberBladeUseSecondBladeStyle( &client->saber[saberNum], bladeNum ) && client->saber[saberNum].trailStyle2 > 1 ) )
	{//don't actually draw the trail at all
		goto JustDoIt;
	}

	//FIXME: if trailStyle is 1, use the motion blur instead

	saberTrail = &client->saber[saberNum].blade[bladeNum].trail;
    //[SFXSabers]
	//[Movie Sabers]
	//if(sfx_sabers.integer < 1)
	if( cg_MovieSaberType.integer == 0 )
	//[/Movie Sabers]
    {// Use Raven's superior sabers.
	//[/SFXSabers]
		saberTrail->duration = saberMoveData[cent->currentState.saberMove].trailLength;

		//[SaberSys]
		if(cent->currentState.userInt3 & (1 << FLAG_ATTACKFAKE))
		{//attack faking, have a longer saber trail
			saberTrail->duration *= 2;
   
				  
		}

		if( cent->currentState.userInt3 & (1 << FLAG_FATIGUED_HEAVY) )
		{//fatigued players have slightly shorter saber trails since they're moving slower.
			saberTrail->duration *= .5;
		}
		//[/SaberSys]

		trailDur = (saberTrail->duration/5.0f);
		if (!trailDur)
		{ //hmm.. ok, default
			if ( BG_SuperBreakWinAnim(cent->currentState.torsoAnim) )
			{
				trailDur = 150;
			}
			else
			{
				trailDur = SABER_TRAIL_TIME;
			}
		}

		// if we happen to be timescaled or running in a high framerate situation, we don't want to flood
		//	the system with very small trail slices...but perhaps doing it by distance would yield better results?
		if ( cg.time > saberTrail->lastTime + 2 || cg_saberTrail.integer == 2 ) // 2ms
  
				
		{
			if (!dontDraw)
			{
				if ( (BG_SuperBreakWinAnim(cent->currentState.torsoAnim) || saberMoveData[cent->currentState.saberMove].trailLength > 0 || ((cent->currentState.powerups & (1 << PW_SPEED) && cg_speedTrail.integer)) || (cent->currentState.saberInFlight && saberNum == 0)) && cg.time < saberTrail->lastTime + 2000 ) // if we have a stale segment, don't draw until we have a fresh one
																							   
				{
		#if 0
					if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
					{
						polyVert_t	verts[4];
												 
												  

																					  
						VectorCopy( org_, verts[0].xyz );
						VectorMA( end, 3.0f, axis_[0], verts[1].xyz );
						VectorCopy( saberTrail->tip, verts[2].xyz );
						VectorCopy( saberTrail->base, verts[3].xyz );
								 
								 
								

						//tc doesn't even matter since we're just gonna stencil an outline, but whatever.
						verts[0].st[0] = 0;	
						verts[0].st[1] = 0;	
						verts[0].modulate[0] = 255;	
						verts[0].modulate[1] = 255;	
						verts[0].modulate[2] = 255;	
						verts[0].modulate[3] = 255;

						verts[1].st[0] = 0;	
						verts[1].st[1] = 1;	
						verts[1].modulate[0] = 255;	
						verts[1].modulate[1] = 255;	
						verts[1].modulate[2] = 255;	
						verts[1].modulate[3] = 255;

						verts[2].st[0] = 1;	
						verts[2].st[1] = 1;	
						verts[2].modulate[0] = 255;	
						verts[2].modulate[1] = 255;	
						verts[2].modulate[2] = 255;	
						verts[2].modulate[3] = 255;

						verts[3].st[0] = 1;	
						verts[3].st[1] = 0;	
						verts[3].modulate[0] = 255;	
						verts[3].modulate[1] = 255;	
						verts[3].modulate[2] = 255;	
						verts[3].modulate[3] = 255;

						//don't capture postrender objects (now we'll postrender the saber so it doesn't get in the capture)
						trap_R_SetRefractProp(1.0f, 0.0f, qtrue, qtrue);
	 
		
	   
	 
										

						//shader 2 is always the crazy refractive shader.
						trap_R_AddPolyToScene( 2, 4, verts );
					 
											 
			 
						
											  
			 
						
											   
			 
					   
											 
			 
					  
											  
			 
						
											   
			 
			  
											  
			 
					}
					else
		#endif
					{
						//[SFXSabers]
						//vec3_t	rgb1={255.0f,255.0f,255.0f};
						//[/SFXSabers]						

						switch( scolor )
						{
							case SABER_RED:
								VectorSet( rgb1, 255.0f, 0.0f, 0.0f );
								break;
							case SABER_ORANGE:
								VectorSet( rgb1, 255.0f, 128.0f, 0.0f );
								break;
							case SABER_YELLOW:
								VectorSet( rgb1, 255.0f, 255.0f, 0.0f );
								break;
							case SABER_GREEN:
								VectorSet( rgb1, 0.0f, 255.0f, 0.0f );
								break;
							case SABER_BLUE:
								VectorSet( rgb1, 0.0f, 0.0f, 255.0f );
								break;
							case SABER_PURPLE:
								VectorSet( rgb1, 255.0f, 0.0f, 255.0f );
								break;
							case SABER_CYAN:
								VectorSet( rgb1, 0.0f, 255.0f, 255.0f );
								break;
							//[RGBSabers]
							case SABER_RGB:
								{
									int cnum = CG_CampaignSaberColorClient(cent->currentState.clientNum);
									if(cnum < MAX_CLIENTS)
									{
										clientInfo_t *ci = &cgs.clientinfo[cnum];

										if(saberNum == 0)
											VectorCopy(ci->rgb1, rgb1);
										else
											VectorCopy(ci->rgb2, rgb1);
									}
									else
									VectorSet( rgb1, 0.0f, 64.0f, 255.0f );
								}
								break;
							case SABER_PIMP:
								{
									int cnum = CG_CampaignSaberColorClient(cent->currentState.clientNum);
									if(cnum < MAX_CLIENTS)
									{
										clientInfo_t *ci = &cgs.clientinfo[cnum];
										RGB_AdjustPimpSaberColor(ci,rgb1,saberNum);

									}
									else
									VectorSet( rgb1, 0.0f, 64.0f, 255.0f );

								}
								break;
							case SABER_SCRIPTED:
								{
									int cnum = CG_CampaignSaberColorClient(cent->currentState.clientNum);
									if(cnum < MAX_CLIENTS)
									{
										clientInfo_t *ci = &cgs.clientinfo[cnum];
										RGB_AdjustSciptedSaberColor(ci,rgb1,saberNum);

									}
									else
									VectorSet( rgb1, 0.0f, 64.0f, 255.0f );
						 
														  
												  

								}
								break;
							case SABER_BLACK:
								VectorSet( rgb1, 1.0f, 1.0f, 1.0f );
								break;
							case SABER_WHITE:
								VectorSet( rgb1, 1.0f, 1.0f, 1.0f );
								break;
							//[/RGBSabers]
							default:
								VectorSet( rgb1, 0.0f, 64.0f, 255.0f );
								break;
						}

						//Here we will use the happy process of filling a struct in with arguments and passing it to a trap function
						//so that we can take the struct and fill in an actual CTrail type using the data within it once we get it
						//into the effects area

						// Go from new muzzle to new end...then to old end...back down to old muzzle...finally
						//	connect back to the new muzzle...this is our trail quad
						VectorCopy( org_, fx.mVerts[0].origin );
						VectorMA( end, 3.0f, axis_[0], fx.mVerts[1].origin );

						VectorCopy( saberTrail->tip, fx.mVerts[2].origin );
						VectorCopy( saberTrail->base, fx.mVerts[3].origin );

						diff = cg.time - saberTrail->lastTime;

						// I'm not sure that clipping this is really the best idea
						//This prevents the trail from showing at all in low framerate situations.
						//if ( diff <= SABER_TRAIL_TIME * 2 )
						if ( diff <= 10000 )
						{ //don't draw it if the last time is way out of date
							float oldAlpha = 1.0f - ( diff / trailDur );

							if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
							{//does other stuff below
							}
							else
							{
								if ( (!WP_SaberBladeUseSecondBladeStyle( &client->saber[saberNum], bladeNum ) && client->saber[saberNum].trailStyle == 1 )
									|| ( WP_SaberBladeUseSecondBladeStyle( &client->saber[saberNum], bladeNum ) && client->saber[saberNum].trailStyle2 == 1 ) )
								{//motion trail
									fx.mShader = cgs.media.swordTrailShader;
									VectorSet( rgb1, 32.0f, 32.0f, 32.0f ); // make the sith sword trail pretty faint
									trailDur *= 2.0f; // stay around twice as long?
								} 
								else 
								{ 
									fx.mShader = cgs.media.saberBlurShader;
								}
								fx.mKillTime = trailDur;
								fx.mSetFlags = FX_USE_ALPHA;
							}

							// New muzzle
							VectorCopy( rgb1, fx.mVerts[0].rgb );
							fx.mVerts[0].alpha = 255.0f;

							fx.mVerts[0].ST[0] = 0.0f;
							fx.mVerts[0].ST[1] = 1.0f;
							fx.mVerts[0].destST[0] = 1.0f;
							fx.mVerts[0].destST[1] = 1.0f;

							// new tip
							VectorCopy( rgb1, fx.mVerts[1].rgb );
							fx.mVerts[1].alpha = 255.0f;
							
							fx.mVerts[1].ST[0] = 0.0f;
							fx.mVerts[1].ST[1] = 0.0f;
							fx.mVerts[1].destST[0] = 1.0f;
							fx.mVerts[1].destST[1] = 0.0f;

							// old tip
							VectorCopy( rgb1, fx.mVerts[2].rgb );
							fx.mVerts[2].alpha = 255.0f;

							fx.mVerts[2].ST[0] = 1.0f - oldAlpha; // NOTE: this just happens to contain the value I want
							fx.mVerts[2].ST[1] = 0.0f;
							fx.mVerts[2].destST[0] = 1.0f + fx.mVerts[2].ST[0];
							fx.mVerts[2].destST[1] = 0.0f;

							// old muzzle
							VectorCopy( rgb1, fx.mVerts[3].rgb );
							fx.mVerts[3].alpha = 255.0f;

							fx.mVerts[3].ST[0] = 1.0f - oldAlpha; // NOTE: this just happens to contain the value I want
							fx.mVerts[3].ST[1] = 1.0f;
							fx.mVerts[3].destST[0] = 1.0f + fx.mVerts[2].ST[0];
							fx.mVerts[3].destST[1] = 1.0f;

							if (cg_saberTrail.integer == 2 && cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4)
							{
								trap_R_SetRefractProp(1.0f, 0.0f, qtrue, qtrue); //don't need to do this every frame.. but..

								if (BG_SaberInAttack(cent->currentState.saberMove)
									||BG_SuperBreakWinAnim(cent->currentState.torsoAnim))
								{ //in attack, strong trail
									fx.mKillTime = 300;
								}
								else
								{ //faded trail
									fx.mKillTime = 40;
								}
								fx.mShader = 2; //2 is always refractive shader
								fx.mSetFlags = FX_USE_ALPHA;
							}
							/*
							else
							{
								fx.mShader = cgs.media.saberBlurShader;
								fx.mKillTime = trailDur;
								fx.mSetFlags = FX_USE_ALPHA;
							}
							*/
							//[RGBSabers]
							if(scolor == SABER_BLACK)
		
		  
	   
								fx.mShader = cgs.media.blackSaberTrail;
							//[/RGBSabers]
								   
	   
		

							trap_FX_AddPrimitive(&fx);
						}
					}
				}
			}

			// we must always do this, even if we aren't active..otherwise we won't know where to pick up from
			VectorCopy( org_, saberTrail->base );
			VectorMA( end, 3.0f, axis_[0], saberTrail->tip );
			saberTrail->lastTime = cg.time;
		}
	//[SFXSabers]
    }
    else
    {// Use the supremely hacky SFX Sabers.
        saberTrail->duration = 0;

		// Ensi: base, tip, dualbase, dualtip are all wrong checks here, they are arrays and these statements are always true
		if(!saberTrail->base || !saberTrail->tip || !saberTrail->dualbase || !saberTrail->dualtip || !saberTrail->lastTime || !saberTrail->inAction)
		{
			VectorCopy( org_, saberTrail->base );
			VectorMA( end, -1.5f, axis_[0], saberTrail->tip );
			VectorCopy( saberTrail->base, saberTrail->dualbase );
			VectorCopy( saberTrail->tip, saberTrail->dualtip );
			saberTrail->lastTime = cg.time;
			saberTrail->inAction = cg.time;
			return;
		}
		else if ( cg.time > saberTrail->lastTime )
		{
			float dirlen0, dirlen1, dirlen2, lagscale;
			vec3_t dir0, dir1, dir2;

			VectorCopy( saberTrail->base, saberTrail->dualbase );
			VectorCopy( saberTrail->tip, saberTrail->dualtip );

			VectorCopy( org_, saberTrail->base );
			VectorMA( end, -1.5f, axis_[0], saberTrail->tip );

			VectorSubtract( saberTrail->dualtip, saberTrail->tip, dir0 );
			VectorSubtract( saberTrail->dualbase, saberTrail->base, dir1 );
			VectorSubtract( saberTrail->dualtip, saberTrail->dualbase, dir2 );

			dirlen0 = VectorLength(dir0);
			dirlen1 = VectorLength(dir1);
			dirlen2 = VectorLength(dir2);

			if ( saberMoveData[cent->currentState.saberMove].trailLength == 0 )
			{
				dirlen0 *= 0.5;
				dirlen1 *= 0.3;
			}
			else
			{
				dirlen0 *= 1.0;
				dirlen1 *= 0.5;
			}

			lagscale = (cg.time - saberTrail->lastTime);
			lagscale = 1-(lagscale*3/200);

			if(lagscale < 0.1)
				lagscale = 0.1;

			VectorNormalize( dir0 );
			VectorNormalize( dir1 );

			VectorMA( saberTrail->tip, dirlen0*lagscale, dir0, saberTrail->dualtip );
			VectorMA( saberTrail->base, dirlen1*lagscale, dir1, saberTrail->dualbase );
			VectorSubtract( saberTrail->dualtip, saberTrail->dualbase, dir1 );
			VectorNormalize( dir1 );

			VectorMA( saberTrail->dualbase, dirlen2, dir1, saberTrail->dualtip );

			saberTrail->lastTime = cg.time;
		}

		if (!dontDraw)
		{
			switch( scolor )
					{
							case SABER_RED:
									VectorSet( rgb1, 255.0f, 0.0f, 0.0f );
									break;
							case SABER_ORANGE:
									VectorSet( rgb1, 255.0f, 128.0f, 0.0f );
									break;
							case SABER_YELLOW:
									VectorSet( rgb1, 255.0f, 255.0f, 0.0f );
									break;
							case SABER_GREEN:
									VectorSet( rgb1, 0.0f, 255.0f, 0.0f );
									break;
							case SABER_BLUE:
									VectorSet( rgb1, 0.0f, 0.0f, 255.0f );
									break;
							case SABER_PURPLE:
									VectorSet( rgb1, 255.0f, 0.0f, 255.0f );
									break;
							case SABER_CYAN:
									VectorSet( rgb1, 0.0f, 255.0f, 255.0f );
									break;
							//[RGBSabers]
							case SABER_RGB:
							{
									int cnum = CG_CampaignSaberColorClient(cent->currentState.clientNum);
									if(cnum < MAX_CLIENTS)
									{
											clientInfo_t *ci = &cgs.clientinfo[cnum];
	                                    
											if(saberNum == 0)
													VectorCopy(ci->rgb1, rgb1);
											else
													VectorCopy(ci->rgb2, rgb1);
									}
									else
											VectorSet( rgb1, 0.0f, 64.0f, 255.0f );
							}
									break;
							case SABER_PIMP:
							{
									int cnum = CG_CampaignSaberColorClient(cent->currentState.clientNum);
									if(cnum < MAX_CLIENTS)
									{
											clientInfo_t *ci = &cgs.clientinfo[cnum];
						RGB_AdjustPimpSaberColor(ci,rgb1,saberNum);

					}
					else
											VectorSet( rgb1, 0.0f, 64.0f, 255.0f );

				}
									break;
							case SABER_SCRIPTED:
							{
									int cnum = CG_CampaignSaberColorClient(cent->currentState.clientNum);
									if(cnum < MAX_CLIENTS)
									{
											clientInfo_t *ci = &cgs.clientinfo[cnum];
											RGB_AdjustSciptedSaberColor(ci,rgb1,saberNum);

									}
									else
											VectorSet( rgb1, 0.0f, 64.0f, 255.0f );

							}
									break;
							case SABER_BLACK:
									VectorSet( rgb1, 1.0f, 1.0f, 1.0f );
									break;
							case SABER_WHITE:
									VectorSet( rgb1, 1.0f, 1.0f, 1.0f );
									break;
							//[/RGBSabers]
							default:
									VectorSet( rgb1, 0.0f, 64.0f, 255.0f );
									break;
			}

			VectorCopy( saberTrail->base, fx.mVerts[0].origin );
			VectorCopy( saberTrail->tip, fx.mVerts[1].origin );
			VectorCopy( saberTrail->dualtip, fx.mVerts[2].origin );
			VectorCopy( saberTrail->dualbase, fx.mVerts[3].origin );
		}
    }
	//[/SFXSabers]

JustDoIt:

	if (dontDraw)
	{
		return;
	}

	if ( (client->saber[saberNum].saberFlags2&SFL2_NO_BLADE) )
	{//don't actually draw the blade at all
		if ( client->saber[saberNum].numBlades <3
			&& !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT) )
		{//hmm, but still add the dlight
			//[RGBSabers]
			CG_DoSaberLight( &client->saber[saberNum] ,cent->currentState.clientNum, saberNum);
			//[/RGBSabers]
		}
		return;
	}	


	//[Movie Sabers]
	//BugFix - getting rid of this completely to remove bug where you could select a saber type that didn't exist
		
	//GR - Tweaked this to allow for choosing among saber types directly
	if( cg_MovieSaberType.integer < 1 )
	//[SFXSabers]
    //if(sfx_sabers.integer < 1)
	//[/Movie Sabers]
    {// Draw the Raven blade.
	//[/SFXSabers]

        // Pass in the renderfx flags attached to the saber weapon model...this is done so that saber glows
        //	will get rendered properly in a mirror...not sure if this is necessary??
        //CG_DoSaber( org_, axis_[0], saberLen, client->saber[saberNum].blade[bladeNum].lengthMax, client->saber[saberNum].blade[bladeNum].radius,
        //	scolor, renderfx, (qboolean)(saberNum==0&&bladeNum==0) );
        CG_DoSaber( org_, axis_[0], saberLen, client->saber[saberNum].blade[bladeNum].lengthMax, client->saber[saberNum].blade[bladeNum].radius,
                //[RGBSabers]
                scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)),
                cent->currentState.clientNum, saberNum);
                //[/RGBSabers]
	//[SFXSabers]
    }
    else
    {// Draw the SFX blade. Yeah, it has to be here. Yes, the person who wrote this should be shot.
    //[Movie Sabers]
		switch( cg_MovieSaberType.integer )
		{
		case 1:
			CG_DoEp1Saber( fx.mVerts[0].origin, fx.mVerts[1].origin, fx.mVerts[2].origin, fx.mVerts[3].origin, (client->saber[saberNum].blade[bladeNum].lengthMax), (client->saber[saberNum].blade[bladeNum].radius), scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)), (qboolean)(cg_saberTrail.integer > 0), cent->currentState.clientNum, saberNum );
			break;
		case 2:
			CG_DoEp2Saber( fx.mVerts[0].origin, fx.mVerts[1].origin, fx.mVerts[2].origin, fx.mVerts[3].origin, (client->saber[saberNum].blade[bladeNum].lengthMax), (client->saber[saberNum].blade[bladeNum].radius), scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)), (qboolean)(cg_saberTrail.integer > 0), cent->currentState.clientNum, saberNum );
			break;
		case 3:
			CG_DoEp3Saber( fx.mVerts[0].origin, fx.mVerts[1].origin, fx.mVerts[2].origin, fx.mVerts[3].origin, (client->saber[saberNum].blade[bladeNum].lengthMax), (client->saber[saberNum].blade[bladeNum].radius), scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)), (qboolean)(cg_saberTrail.integer > 0), cent->currentState.clientNum, saberNum );
			break;
		case 4:
			CG_DoSFXSaber( fx.mVerts[0].origin, fx.mVerts[1].origin, fx.mVerts[2].origin, fx.mVerts[3].origin, (client->saber[saberNum].blade[bladeNum].lengthMax), (client->saber[saberNum].blade[bladeNum].radius), scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)), (qboolean)(cg_saberTrail.integer > 0), cent->currentState.clientNum, saberNum );
			break;
		case 5:
			CG_DoOTSaber( fx.mVerts[0].origin, fx.mVerts[1].origin, fx.mVerts[2].origin, fx.mVerts[3].origin, (client->saber[saberNum].blade[bladeNum].lengthMax), (client->saber[saberNum].blade[bladeNum].radius), scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)), (qboolean)(cg_saberTrail.integer > 0), cent->currentState.clientNum, saberNum );
			break;
		}
/*

	switch( cg_MovieSaberType.integer )
	{
		case 1:		
		case 2:			
		case 3:
			CG_DoPrequelSaber( fx.mVerts[0].origin, fx.mVerts[1].origin, fx.mVerts[2].origin, fx.mVerts[3].origin, (client->saber[saberNum].blade[bladeNum].lengthMax), (client->saber[saberNum].blade[bladeNum].radius), scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)), (qboolean)(cg_saberTrail.integer > 0), cent->currentState.clientNum, saberNum, cg_MovieSaberType.integer );
			break;
		case 4:
			CG_DoSFXSaber( fx.mVerts[0].origin, fx.mVerts[1].origin, fx.mVerts[2].origin, fx.mVerts[3].origin, (client->saber[saberNum].blade[bladeNum].lengthMax), (client->saber[saberNum].blade[bladeNum].radius), scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)), (qboolean)(cg_saberTrail.integer > 0), cent->currentState.clientNum, saberNum );
			break;
		case 5:
			CG_DoOTSaber( fx.mVerts[0].origin, fx.mVerts[1].origin, fx.mVerts[2].origin, fx.mVerts[3].origin, (client->saber[saberNum].blade[bladeNum].lengthMax), (client->saber[saberNum].blade[bladeNum].radius), scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)), (qboolean)(cg_saberTrail.integer > 0), cent->currentState.clientNum, saberNum );
			break;
		default:
			CG_DoSaber( org_, axis_[0], saberLen, client->saber[saberNum].blade[bladeNum].lengthMax, client->saber[saberNum].blade[bladeNum].radius,
                //[RGBSabers]
                scolor, renderfx, (qboolean)(client->saber[saberNum].numBlades < 3 && !(client->saber[saberNum].saberFlags2&SFL2_NO_DLIGHT)),
                cent->currentState.clientNum, saberNum);
                //[/RGBSabers]
			break;
	}
*/
	//[/Movie Sabers]
					
		if ( cg_saberTrail.integer && saberTrail && cg.time > saberTrail->inAction )
		{
			saberTrail->inAction = cg.time;

			//[Movie Sabers]
			//GR - Just tweaking this a little, cuz it looks funny when you turn around slowly
			VectorSubtract( fx.mVerts[2].origin, fx.mVerts[1].origin, draw_dir );
			draw_len = VectorNormalize( draw_dir );

			if( draw_len > 2 )
			{
			//[/Movie Sabers]
                fx.mShader = cgs.media.sfxSaberTrailShader;
				fx.mKillTime = 0;
				fx.mSetFlags = FX_USE_ALPHA;

				// New muzzle
				VectorCopy( rgb1, fx.mVerts[0].rgb );
				fx.mVerts[0].alpha = 255.0f;

				fx.mVerts[0].ST[0] = 0.0f;
				fx.mVerts[0].ST[1] = 4.0f;
				fx.mVerts[0].destST[0] = 4.0f;
				fx.mVerts[0].destST[1] = 4.0f;

				// new tip
				VectorCopy( rgb1, fx.mVerts[1].rgb );
				fx.mVerts[1].alpha = 255.0f;
							
				fx.mVerts[1].ST[0] = 0.0f;
				fx.mVerts[1].ST[1] = 0.0f;
				fx.mVerts[1].destST[0] = 4.0f;
				fx.mVerts[1].destST[1] = 0.0f;

				// old tip
				VectorCopy( rgb1, fx.mVerts[2].rgb );
				fx.mVerts[2].alpha = 255.0f;

				fx.mVerts[2].ST[0] = 4.0f;
				fx.mVerts[2].ST[1] = 0.0f;
				fx.mVerts[2].destST[0] = 4.0f;
				fx.mVerts[2].destST[1] = 0.0f;

				// old muzzle
				VectorCopy( rgb1, fx.mVerts[3].rgb );
				fx.mVerts[3].alpha = 255.0f;

				fx.mVerts[3].ST[0] = 4.0f;
				fx.mVerts[3].ST[1] = 4.0f;
				fx.mVerts[3].destST[0] = 4.0f;
				fx.mVerts[3].destST[1] = 4.0f;

				trap_FX_AddPrimitive(&fx);
			}
		//[Movie Sabers]
		}
		//[/Movie Sabers]
    }
	//[/SFXSabers]
}

int CG_IsMindTricked(const int *words, int client)
{
	return OBP_ClientMaskContains(words, client) &&
		!(cg_entities[client].currentState.forcePowersActive & (1 << FP_SEE));
}

/* The caster carries the mask of viewers affected by their mind trick. */
static qboolean CG_MindTrickHidesOwner(const centity_t *owner)
{
	const entityState_t *state = &owner->currentState;
	int viewer;

	if (!cg.snap)
		return qtrue;
	viewer = cg.snap->ps.clientNum;
	if (viewer < 0 || viewer >= MAX_CLIENTS)
		return qtrue;
	return (owner->trickAlphaTime && owner->trickAlpha < 255) ||
		CG_IsMindTricked(state->trickedentindex, viewer);
}

qboolean CG_SaberWielderHidden(const centity_t *owner)
{
	const entityState_t *state = &owner->currentState;
	if (CG_MindTrickHidesOwner(owner))
		return qtrue;

	if ((state->powerups & (1 << PW_CLOAKED)) || owner->cloaked || owner->uncloaking > cg.time)
		return cg.snap->ps.clientNum == state->number || !(cg.snap->ps.fd.forcePowersActive & (1 << FP_SEE));
	return qfalse;
}

#define SPEED_TRAIL_DISTANCE 6

/* Keep every authored effect. Only color shells on the first-person view owner
 * opt in to the small renderer fade; base models and vision effects do not. */
static qboolean CG_IsFirstPersonEffectOwner(const centity_t *cent)
{
	if (!cent || cg.renderingThirdPerson)
	{
		return qfalse;
	}
	if (CG_CampaignRemoteView())
	{
		return CG_CampaignIsViewEntity((centity_t *)cent);
	}
	return cg.snap && cent->currentState.number == cg.snap->ps.clientNum;
}

static void CG_AddSelfPowerOverlay(const centity_t *cent, const refEntity_t *effect)
{
	refEntity_t faded;
	/* Do not alter the caller's refEntity: subsequent skins, weapon and vision
	 * passes must retain their original flags and authored colors.  Carry the
	 * shield/power importance marker in every view, retaining model admission. */
	faded = *effect;
	faded.renderfx |= RF_OBP_IMPORTANT_FX;
	if (CG_IsFirstPersonEffectOwner(cent))
		faded.renderfx |= RF_SELF_POWER_OVERLAY;
	trap_R_AddRefEntityToScene(&faded);
}

// Shield colour represents game allegiance, not profile/faction colour.
// Singleplayer uses a red session slot internally for the protagonist.
static qboolean CG_SphereShieldUsesRed(int gametype, const entityState_t *state, int clientTeam)
{
	if (gametype == GT_SINGLEPLAYER)
		return state->eType == ET_NPC && state->teamowner == NPCTEAM_ENEMY;
	if (!BG_IsTeamGametype(gametype))
		return qfalse;
	// NPC clientInfo.team is deliberately TEAM_FREE; the server publishes
	// actual NPC allegiance in teamowner (NPCTEAM_ENEMY == TEAM_RED).
	if (state->eType == ET_NPC)
		return state->teamowner == NPCTEAM_ENEMY;
	return clientTeam == TEAM_RED;
}

static qhandle_t CG_SphereShieldShader(const centity_t *cent, const clientInfo_t *ci)
{
	return CG_SphereShieldUsesRed(cgs.gametype, &cent->currentState, ci->team) ?
		cgs.media.ysaliredShader : cgs.media.ysaliblueShader;
}

void CG_DrawPlayerSphere(centity_t *cent, vec3_t origin, float scale, int shader)
{
	refEntity_t ent;
	vec3_t ang;
	float vLen;
	vec3_t viewDir;
	
	// Don't draw the shield when the player is dead.
	if (cent->currentState.eFlags & EF_DEAD)
	{
		return;
	}

	memset( &ent, 0, sizeof( ent ) );

	VectorCopy( origin, ent.origin );
	ent.origin[2] += 9.0;

	VectorSubtract(ent.origin, cg.refdef.vieworg, ent.axis[0]);
	vLen = VectorLength(ent.axis[0]);
	if (vLen <= 0.1f)
	{	// Entity is right on vieworg.  quit.
		return;
	}

	VectorCopy(ent.axis[0], viewDir);
	VectorInverse(viewDir);
	VectorNormalize(viewDir);

	vectoangles(ent.axis[0], ang);
	ang[ROLL] += 180.0f;
	ang[PITCH] += 180.0f;
	AnglesToAxis(ang, ent.axis);

	VectorScale(ent.axis[0], scale, ent.axis[0]);
	VectorScale(ent.axis[1], scale, ent.axis[1]);
	VectorScale(ent.axis[2], scale, ent.axis[2]);

	ent.nonNormalizedAxes = qtrue;

	ent.hModel = cgs.media.halfShieldModel;
	ent.customShader = shader;	

			
										  
							
	  

	CG_AddSelfPowerOverlay(cent, &ent);

	if (!cg.renderingThirdPerson && cent->currentState.number == cg.predictedPlayerState.clientNum)
	{ //don't do the rest then
		return;
	}
	if (!cg_renderToTextureFX.integer)
	{
		return;
	}

	ang[PITCH] -= 180.0f;
	AnglesToAxis(ang, ent.axis);

	VectorScale(ent.axis[0], scale*0.5f, ent.axis[0]);
	VectorScale(ent.axis[1], scale*0.5f, ent.axis[1]);
	VectorScale(ent.axis[2], scale*0.5f, ent.axis[2]);

	ent.renderfx = (RF_DISTORTION|RF_FORCE_ENT_ALPHA);
	if (shader == cgs.media.invulnerabilityShader)
	{ //ok, ok, this is a little hacky. sorry!
		ent.shaderRGBA[0] = 0;
		ent.shaderRGBA[1] = 255;
		ent.shaderRGBA[2] = 0;
		ent.shaderRGBA[3] = 100;
	}
	else if (shader == cgs.media.ysalimariShader)
	{
		ent.shaderRGBA[0] = 255;
		ent.shaderRGBA[1] = 255;
		ent.shaderRGBA[2] = 0;
		ent.shaderRGBA[3] = 100;
	}
	else if (shader == cgs.media.endarkenmentShader)
	{
		ent.shaderRGBA[0] = 100;
		ent.shaderRGBA[1] = 0;
		ent.shaderRGBA[2] = 0;
		ent.shaderRGBA[3] = 20;
	}
	else if (shader == cgs.media.enlightenmentShader)
	{
		ent.shaderRGBA[0] = 255;
		ent.shaderRGBA[1] = 255;
		ent.shaderRGBA[2] = 255;
		ent.shaderRGBA[3] = 20;
	}
	else
	{ //ysal red/blue, boon
		ent.shaderRGBA[0] = 255.0f;
		ent.shaderRGBA[1] = 255.0f;
		ent.shaderRGBA[2] = 255.0f;
		ent.shaderRGBA[3] = 20;
	}

	ent.radius = 256;

	VectorMA(ent.origin, 40.0f, viewDir, ent.origin);

	ent.customShader = trap_R_RegisterShader("effects/refract_2");
	CG_AddSelfPowerOverlay(cent, &ent);
}

void CG_AddLightningBeam(vec3_t start, vec3_t end)
{
	vec3_t	dir, chaos,
			c1, c2,
			v1, v2;
	float	len,
			s1, s2, s3;

	addbezierArgStruct_t b;

	VectorCopy(start, b.start);
	VectorCopy(end, b.end);

	VectorSubtract( b.end, b.start, dir );
	len = VectorNormalize( dir );

	// Get the base control points, we'll work from there
	VectorMA( b.start, 0.3333f * len, dir, c1 );
	VectorMA( b.start, 0.6666f * len, dir, c2 );

	// get some chaos values that really aren't very chaotic :)
	s1 = sin( cg.time * 0.005f ) * 2 + crandom() * 0.2f;
	s2 = sin( cg.time * 0.001f );
	s3 = sin( cg.time * 0.011f );

	VectorSet( chaos, len * 0.01f * s1,
						len * 0.02f * s2,
						len * 0.04f * (s1 + s2 + s3));

	VectorAdd( c1, chaos, c1 );
	VectorScale( chaos, 4.0f, v1 );

	VectorSet( chaos, -len * 0.02f * s3,
						len * 0.01f * (s1 * s2),
						-len * 0.02f * (s1 + s2 * s3));

	VectorAdd( c2, chaos, c2 );
	VectorScale( chaos, 2.0f, v2 );

	VectorSet( chaos, 1.0f, 1.0f, 1.0f );

	VectorCopy(c1, b.control1);
	VectorCopy(vec3_origin, b.control1Vel);
	VectorCopy(c2, b.control2);
	VectorCopy(vec3_origin, b.control2Vel);

	b.size1 = 6.0f;
	b.size2 = 6.0f;
	b.sizeParm = 0.0f;
	b.alpha1 = 0.0f;
	b.alpha2 = 0.2f;
	b.alphaParm = 0.5f;
	
	/*
	VectorCopy(WHITE, b.sRGB);
	VectorCopy(WHITE, b.eRGB);
	*/

	b.sRGB[0] = 255;
	b.sRGB[1] = 255;
	b.sRGB[2] = 255;
	VectorCopy(b.sRGB, b.eRGB);

	b.rgbParm = 0.0f;
	b.killTime = 50;
	b.shader = trap_R_RegisterShader( "gfx/misc/electric2" );
	b.flags = 0x00000001; //FX_ALPHA_LINEAR

	trap_FX_AddBezier(&b);
}

void CG_AddRandomLightning(vec3_t start, vec3_t end)
{
	vec3_t inOrg, outOrg;

	VectorCopy(start, inOrg);
	VectorCopy(end, outOrg);

	if ( rand() & 1 )
	{
		outOrg[0] += Q_irand(0, 24);
		inOrg[0] += Q_irand(0, 8);
	}
	else
	{
		outOrg[0] -= Q_irand(0, 24);
		inOrg[0] -= Q_irand(0, 8);
	}

	if ( rand() & 1 )
	{
		outOrg[1] += Q_irand(0, 24);
		inOrg[1] += Q_irand(0, 8);
	}
	else
	{
		outOrg[1] -= Q_irand(0, 24);
		inOrg[1] -= Q_irand(0, 8);
	}

	if ( rand() & 1 )
	{
		outOrg[2] += Q_irand(0, 50);
		inOrg[2] += Q_irand(0, 40);
	}
	else
	{
		outOrg[2] -= Q_irand(0, 64);
		inOrg[2] -= Q_irand(0, 40);
	}

	CG_AddLightningBeam(inOrg, outOrg);
}

extern char *forceHolocronModels[];

qboolean CG_ThereIsAMaster(void)
{
	int i = 0;
	centity_t *cent;

	while (i < MAX_CLIENTS)
	{
		cent = &cg_entities[i];

		if (cent && cent->currentState.isJediMaster)
		{
			return qtrue;
		}

		i++;
	}

	return qfalse;
}

#if 0
void CG_DrawNoForceSphere(centity_t *cent, vec3_t origin, float scale, int shader)
{
	refEntity_t ent;
	
	// Don't draw the shield when the player is dead.
	if (cent->currentState.eFlags & EF_DEAD)
	{
		return;
	}

	memset( &ent, 0, sizeof( ent ) );

	VectorCopy( origin, ent.origin );
	ent.origin[2] += 9.0;

	VectorSubtract(cg.refdef.vieworg, ent.origin, ent.axis[0]);
	if (VectorNormalize(ent.axis[0]) <= 0.1f)
	{	// Entity is right on vieworg.  quit.
		return;
	}

	VectorCopy(cg.refdef.viewaxis[2], ent.axis[2]);
	CrossProduct(ent.axis[0], ent.axis[2], ent.axis[1]);

	VectorScale(ent.axis[0], scale, ent.axis[0]);
	VectorScale(ent.axis[1], scale, ent.axis[1]);
	VectorScale(ent.axis[2], -scale, ent.axis[2]);

	ent.shaderRGBA[3] = (cent->currentState.genericenemyindex - cg.time)/8;
	ent.renderfx |= RF_RGB_TINT;
	if (ent.shaderRGBA[3] > 200)
	{
		ent.shaderRGBA[3] = 200;
	}
	if (ent.shaderRGBA[3] < 1)
	{
		ent.shaderRGBA[3] = 1;
	}

	ent.shaderRGBA[2] = 0;
	ent.shaderRGBA[0] = ent.shaderRGBA[1] = ent.shaderRGBA[3];

	ent.hModel = cgs.media.halfShieldModel;
	ent.customShader = shader;	

	trap_R_AddRefEntityToScene( &ent );
}
#endif

//Checks to see if the model string has a * appended with a custom skin name after.
//If so, it terminates the model string correctly, parses the skin name out, and returns
//the handle of the registered skin.
int CG_HandleAppendedSkin(char *modelName)
{
	char skinName[MAX_QPATH];
	char *p;
	qhandle_t skinID = 0;
	int i = 0;

	//see if it has a skin name
	p = Q_strrchr(modelName, '*');

	if (p)
	{ //found a *, we should have a model name before it and a skin name after it.
		*p = 0; //terminate the modelName string at this point, then go ahead and parse to the next 0 for the skin.
		p++;

		while (p && *p)
		{
			skinName[i] = *p;
			i++;
			p++;
		}
		skinName[i] = 0;

		if (skinName[0]) 
		{ //got it, register the skin under the model path.
			char baseFolder[MAX_QPATH];

			Q_strncpyz(baseFolder, modelName, sizeof(baseFolder));
			p = Q_strrchr(baseFolder, '/'); //go back to the first /, should be the path point

			if (p)
			{ //got it.. terminate at the slash and register.
				char *useSkinName;

				*p = 0;

				if (strchr(skinName, '|'))
				{//three part skin
					useSkinName = va("%s/|%s", baseFolder, skinName);
				}
				else
				{
					useSkinName = va("%s/model_%s.skin", baseFolder, skinName);
				}

				skinID = trap_R_RegisterSkin(useSkinName);
			}
		}
	}

	return skinID;
}

//Create a temporary ghoul2 instance and get the gla name so we can try loading animation data and sounds.
							   
void BG_GetVehicleModelName(char *modelName);
void BG_GetVehicleSkinName(char *skinname);
							 

void CG_CacheG2AnimInfo(char *modelName)
{
	void *g2 = NULL;
	char *slash;
	char useModel[MAX_QPATH] = {0};
	char useSkin[MAX_QPATH] = {0};
	int animIndex;

	Q_strncpyz(useModel, modelName, sizeof(useModel));
	Q_strncpyz(useSkin, modelName, sizeof(useSkin));

	if (modelName[0] == '$')
	{ //it's a vehicle name actually, let's precache the whole vehicle
		BG_GetVehicleModelName(useModel);
		BG_GetVehicleSkinName(useSkin);
		if ( useSkin[0] )
		{ //use a custom skin
			trap_R_RegisterSkin(va("models/players/%s/model_%s.skin", useModel, useSkin));
		}
		else
		{
			trap_R_RegisterSkin(va("models/players/%s/model_default.skin", useModel));
		}
		Q_strncpyz(useModel, va("models/players/%s/model.glm", useModel), sizeof(useModel));
	}

	trap_G2API_InitGhoul2Model(&g2, useModel, 0, 0, 0, 0, 0);

	if (g2)
	{
		char GLAName[MAX_QPATH];
		char originalModelName[MAX_QPATH];

		animIndex = -1;

		GLAName[0] = 0;
		trap_G2API_GetGLAName(g2, 0, GLAName);

		Q_strncpyz(originalModelName, useModel, sizeof(originalModelName));
			
		slash = Q_strrchr( GLAName, '/' );
		if ( slash )
		{
			Q_strncpyz( slash, "/animation.cfg", (int)(sizeof(GLAName) - (slash - GLAName)) );

			animIndex = BG_ParseAnimationFile(GLAName, NULL, qfalse);
		}

		//[RACC] This is true even if the animation set for this model was already set.
		//It's ok thou, the parsing functions are only slow the first time they are run for each set.
		if (animIndex != -1)
		{
			slash = Q_strrchr( originalModelName, '/' );
			if ( slash )
			{
				slash++;
				*slash = 0;
			}

			//[ANIMEVENTS]
			CG_ParseAnimationEvtFile(originalModelName, animIndex, cgNumAnimEvents);
			//BG_ParseAnimationEvtFile(originalModelName, animIndex, cgNumAnimEvents);
			//[/ANIMEVENTS]
		}

		//Now free the temp instance
		trap_G2API_CleanGhoul2Models(&g2);
	}
}

static void CG_RegisterVehicleAssets( Vehicle_t *pVeh )
{
	/*
	if ( pVeh->m_pVehicleInfo->exhaustFX )
	{
		pVeh->m_pVehicleInfo->iExhaustFX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->exhaustFX );
	}
	if ( pVeh->m_pVehicleInfo->trailFX )
	{
		pVeh->m_pVehicleInfo->iTrailFX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->trailFX );
	}
	if ( pVeh->m_pVehicleInfo->impactFX )
	{
		pVeh->m_pVehicleInfo->iImpactFX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->impactFX );
	}
	if ( pVeh->m_pVehicleInfo->explodeFX )
	{
		pVeh->m_pVehicleInfo->iExplodeFX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->explodeFX );
	}
	if ( pVeh->m_pVehicleInfo->wakeFX )
	{
		pVeh->m_pVehicleInfo->iWakeFX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->wakeFX );
	}

	if ( pVeh->m_pVehicleInfo->dmgFX )
	{
		pVeh->m_pVehicleInfo->iDmgFX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->dmgFX );
	}
	if ( pVeh->m_pVehicleInfo->wpn1FX )
	{
		pVeh->m_pVehicleInfo->iWpn1FX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->wpn1FX );
	}
	if ( pVeh->m_pVehicleInfo->wpn2FX )
	{
		pVeh->m_pVehicleInfo->iWpn2FX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->wpn2FX );
	}
	if ( pVeh->m_pVehicleInfo->wpn1FireFX )
	{
		pVeh->m_pVehicleInfo->iWpn1FireFX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->wpn1FireFX );
	}
	if ( pVeh->m_pVehicleInfo->wpn2FireFX )
	{
		pVeh->m_pVehicleInfo->iWpn2FireFX = trap_FX_RegisterEffect( pVeh->m_pVehicleInfo->wpn2FireFX );
	}
	*/
}

extern void CG_HandleNPCSounds(centity_t *cent);

							   
extern void G_CreateAnimalNPC( Vehicle_t **pVeh, const char *strAnimalType );
extern void G_CreateSpeederNPC( Vehicle_t **pVeh, const char *strType );
extern void G_CreateWalkerNPC( Vehicle_t **pVeh, const char *strAnimalType );
extern void G_CreateFighterNPC( Vehicle_t **pVeh, const char *strType );
							 

extern playerState_t *cgSendPS[MAX_GENTITIES];
void CG_G2AnimEntModelLoad(centity_t *cent)
{
	const char *cModelName = CG_ConfigString( CS_MODELS+cent->currentState.modelindex );

	if (!cent->npcClient)
	{ //have not init'd client yet
		return;
	}

	if (cModelName && cModelName[0])
	{
		char modelName[MAX_QPATH];
		int skinID;
		char *slash;

		Q_strncpyz(modelName, cModelName, sizeof(modelName));

		if (cent->currentState.NPC_class == CLASS_VEHICLE && modelName[0] == '$')
		{ //vehicles pass their veh names over as model names, then we get the model name from the veh type
			//create a vehicle object clientside for this type
			char *vehType = &modelName[1];
			int iVehIndex = BG_VehicleGetIndex( vehType );
			
			switch( g_vehicleInfo[iVehIndex].type )
			{
				case VH_ANIMAL:
					// Create the animal (making sure all it's data is initialized).
					G_CreateAnimalNPC( &cent->m_pVehicle, vehType );
					break;
				case VH_SPEEDER:
					// Create the speeder (making sure all it's data is initialized).
					G_CreateSpeederNPC( &cent->m_pVehicle, vehType );
					break;
				case VH_FIGHTER:
					// Create the fighter (making sure all it's data is initialized).
					G_CreateFighterNPC( &cent->m_pVehicle, vehType );
					break;
				case VH_FLOATER:
					G_CreateFloaterNPC( &cent->m_pVehicle, iVehIndex );
					break;
				case VH_WALKER:
					// Create the walker (making sure all it's data is initialized).
					G_CreateWalkerNPC( &cent->m_pVehicle, vehType );
					break;

				default:
					assert(!"vehicle with an unknown type - couldn't create vehicle_t");
					break;
			}
			
			//set up my happy prediction hack
			cent->m_pVehicle->m_vOrientation = &cgSendPS[cent->currentState.number]->vehOrientation[0];

			cent->m_pVehicle->m_pParentEntity = (bgEntity_t *)cent;

			//attach the handles for fx cgame-side
			CG_RegisterVehicleAssets(cent->m_pVehicle);

			BG_GetVehicleModelName(modelName);
			if (cent->m_pVehicle->m_pVehicleInfo->skin &&
				cent->m_pVehicle->m_pVehicleInfo->skin[0])
			{ //use a custom skin
				skinID = trap_R_RegisterSkin(va("models/players/%s/model_%s.skin", modelName, cent->m_pVehicle->m_pVehicleInfo->skin));
			}
			else
			{
				skinID = trap_R_RegisterSkin(va("models/players/%s/model_default.skin", modelName));
			}
			Q_strncpyz(modelName, va("models/players/%s/model.glm", modelName), sizeof(modelName));

			//this sound is *only* used for vehicles now
			cgs.media.noAmmoSound = trap_S_RegisterSound( "sound/weapons/noammo.wav" );
		}
		else
		{
			skinID = CG_HandleAppendedSkin(modelName); //get the skin if there is one.
		}

		if (cent->ghoul2)
		{ //clean it first!
            trap_G2API_CleanGhoul2Models(&cent->ghoul2);
		}



		trap_G2API_InitGhoul2Model(&cent->ghoul2, modelName, 0, skinID, 0, 0, 0);

		if (cent->ghoul2)
		{
			char GLAName[MAX_QPATH];
			char originalModelName[MAX_QPATH];
			char *saber;
			int j = 0;

			if (cent->currentState.NPC_class == CLASS_VEHICLE &&
				cent->m_pVehicle)
			{ //do special vehicle stuff
				int i;

				// Setup the default first bolt
				i = trap_G2API_AddBolt( cent->ghoul2, 0, "model_root" );

				// Setup the droid unit.
				cent->m_pVehicle->m_iDroidUnitTag = trap_G2API_AddBolt( cent->ghoul2, 0, "*droidunit" );

				// Setup the Exhausts.
				for ( i = 0; i < MAX_VEHICLE_EXHAUSTS; i++ )
				{
					cent->m_pVehicle->m_iExhaustTag[i] = CG_VehicleAddExhaustBolt( cent->ghoul2, 0, i + 1 );
				}

				// Setup the Muzzles.
				for ( i = 0; i < MAX_VEHICLE_MUZZLES; i++ )
				{
					cent->m_pVehicle->m_iMuzzleTag[i] = BG_VehicleMuzzleBolt( cent->ghoul2, cent->m_pVehicle->m_pVehicleInfo->type, i );
				}

				// Setup the Turrets.
				for ( i = 0; i < MAX_VEHICLE_TURRETS; i++ )
				{
					if ( cent->m_pVehicle->m_pVehicleInfo->turret[i].gunnerViewTag )
					{
						cent->m_pVehicle->m_iGunnerViewTag[i] = trap_G2API_AddBolt( cent->ghoul2, 0, cent->m_pVehicle->m_pVehicleInfo->turret[i].gunnerViewTag );
					}
					else
					{
						cent->m_pVehicle->m_iGunnerViewTag[i] = -1;
					}
				}
			}

			if (cent->currentState.npcSaber1)
			{
				saber = (char *)CG_ConfigString(CS_MODELS+cent->currentState.npcSaber1);
				assert(!saber || !saber[0] || saber[0] == '@');
				//valid saber names should always start with '@' for NPCs

				if (saber && saber[0])
				{
					saber++; //skip over the @
					WP_SetSaber(cent->currentState.number, cent->npcClient->saber, 0, saber);
				}
			}
			if (cent->currentState.npcSaber2)
			{
				saber = (char *)CG_ConfigString(CS_MODELS+cent->currentState.npcSaber2);
				assert(!saber || !saber[0] || saber[0] == '@');
				//valid saber names should always start with '@' for NPCs

				if (saber && saber[0])
				{
					saber++; //skip over the @
					WP_SetSaber(cent->currentState.number, cent->npcClient->saber, 1, saber);
				}
			}

			// If this is a not vehicle, give it saber stuff...
			if ( cent->currentState.NPC_class != CLASS_VEHICLE )
			{
				while (j < MAX_SABERS)
				{
					if (cent->npcClient->saber[j].model[0])
					{
						if (cent->npcClient->ghoul2Weapons[j])
						{ //free the old instance(s)
							trap_G2API_CleanGhoul2Models(&cent->npcClient->ghoul2Weapons[j]);
							cent->npcClient->ghoul2Weapons[j] = 0;
						}
						//[VisualWeapons]
						//racc - delete the current ghoul2holsterWeapons so we can load new ones
						if (cent->npcClient->ghoul2HolsterWeapons[j])
						{ //free the old instance(s)
							trap_G2API_CleanGhoul2Models(&cent->npcClient->ghoul2HolsterWeapons[j]);
							cent->npcClient->ghoul2HolsterWeapons[j] = 0;
						}
						//[/VisualWeapons]

						CG_InitG2SaberData(j, cent->npcClient);
					}
					j++;
				}
			}

			trap_G2API_SetSkin(cent->ghoul2, 0, skinID, skinID);

			cent->localAnimIndex = -1;

			GLAName[0] = 0;
			trap_G2API_GetGLAName(cent->ghoul2, 0, GLAName);

			Q_strncpyz(originalModelName, modelName, sizeof(originalModelName));

			if (GLAName[0] &&
				!strstr(GLAName, "players/_humanoid/") /*&&
				!strstr(GLAName, "players/rockettrooper/")*/)
			{ //it doesn't use humanoid anims.				
				slash = Q_strrchr( GLAName, '/' );
				if ( slash )
				{
					Q_strncpyz( slash, "/animation.cfg", (int)(sizeof(GLAName) - (slash - GLAName)) );

					cent->localAnimIndex = BG_ParseAnimationFile(GLAName, NULL, qfalse);
				}
			}
			else
			{ //humanoid index.
				trap_G2API_AddBolt(cent->ghoul2, 0, "*r_hand");
				trap_G2API_AddBolt(cent->ghoul2, 0, "*l_hand");

				//rhand must always be first bolt. lhand always second. Whichever you want the
				//jetpack bolted to must always be third.
				trap_G2API_AddBolt(cent->ghoul2, 0, "*chestg");

				//claw bolts
				trap_G2API_AddBolt(cent->ghoul2, 0, "*r_hand_cap_r_arm");
				trap_G2API_AddBolt(cent->ghoul2, 0, "*l_hand_cap_l_arm");

				if (strstr(GLAName, "players/rockettrooper/"))
				{
					cent->localAnimIndex = 1;
				}
				else
				{
					cent->localAnimIndex = 0;
				}

				if (trap_G2API_AddBolt(cent->ghoul2, 0, "*head_top") == -1)
				{
					trap_G2API_AddBolt(cent->ghoul2, 0, "ceyebrow");
				}
				trap_G2API_AddBolt(cent->ghoul2, 0, "Motion");
			}

			// If this is a not vehicle...
			if ( cent->currentState.NPC_class != CLASS_VEHICLE )
			{
				if (trap_G2API_AddBolt(cent->ghoul2, 0, "lower_lumbar") == -1)
				{ //check now to see if we have this bone for setting anims and such
					cent->noLumbar = qtrue;
				}

				if (trap_G2API_AddBolt(cent->ghoul2, 0, "face") == -1)
				{ //check now to see if we have this bone for setting anims and such
					cent->noFace = qtrue;
				}
			}
			else
			{
				cent->noLumbar = qtrue;
				cent->noFace = qtrue;
			}

			if (cent->localAnimIndex != -1)
			{
				slash = Q_strrchr( originalModelName, '/' );
				if ( slash )
				{
					slash++;
					*slash = 0;
				}

				//[ANIMEVENTS]
				cent->eventAnimIndex = CG_ParseAnimationEvtFile(originalModelName, cent->localAnimIndex, cgNumAnimEvents);
				//cent->eventAnimIndex = BG_ParseAnimationEvtFile(originalModelName, cent->localAnimIndex, bgNumAnimEvents);
				//[/ANIMEVENTS]
			}
		}
	}

	trap_S_ShutUp(qtrue);
	CG_HandleNPCSounds(cent); //handle sound loading here as well.
	trap_S_ShutUp(qfalse);
}

//for now this is just gonna create a big explosion on the area of the surface,
//because I am lazy.
static void CG_CreateSurfaceDebris(centity_t *cent, int surfNum, int fxID, qboolean throwPart)
{
	int lostPartFX = 0;
	//[Asteroids]
	int b = -1;
	//int b;
	vec3_t v, d;
	mdxaBone_t boltMatrix;
	const char *surfName = NULL;	
	//const char *surfName = bgToggleableSurfaces[surfNum];
	if ( surfNum >= 0 && surfNum < BG_NUM_TOGGLEABLE_SURFACES )
	{
		surfName = bgToggleableSurfaces[surfNum];
	}
	//[/Asteroids]

	if (!cent->ghoul2 || !surfName)
	{ //oh no
		return;
	}

	//let's add the surface as a bolt so we can get the base point of it
	if (bgToggleableSurfaceDebris[surfNum] == 3)
	{ //right wing flame
		b = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_wingdamage");
		if ( throwPart
			&& cent->m_pVehicle
			&& cent->m_pVehicle->m_pVehicleInfo )
		{
			lostPartFX = cent->m_pVehicle->m_pVehicleInfo->iRWingFX;
		}
	}
	else if (bgToggleableSurfaceDebris[surfNum] == 4)
	{ //left wing flame
		b = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_wingdamage");
		if ( throwPart
			&& cent->m_pVehicle
			&& cent->m_pVehicle->m_pVehicleInfo )
		{
			lostPartFX = cent->m_pVehicle->m_pVehicleInfo->iLWingFX;
		}
	}
	else if (bgToggleableSurfaceDebris[surfNum] == 5)
	{ //right wing flame 2
		b = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_wingdamage");
		if ( throwPart
			&& cent->m_pVehicle
			&& cent->m_pVehicle->m_pVehicleInfo )
		{
			lostPartFX = cent->m_pVehicle->m_pVehicleInfo->iRWingFX;
		}
	}
	else if (bgToggleableSurfaceDebris[surfNum] == 6)
	{ //left wing flame 2
		b = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_wingdamage");
		if ( throwPart
			&& cent->m_pVehicle
			&& cent->m_pVehicle->m_pVehicleInfo )
		{
			lostPartFX = cent->m_pVehicle->m_pVehicleInfo->iLWingFX;
		}
	}
	else if (bgToggleableSurfaceDebris[surfNum] == 7)
	{ //nose flame
		b = trap_G2API_AddBolt(cent->ghoul2, 0, "*nosedamage");
		if ( cent->m_pVehicle
			&& cent->m_pVehicle->m_pVehicleInfo )
		{
			lostPartFX = cent->m_pVehicle->m_pVehicleInfo->iNoseFX;
		}
	}
	//[Asteroids]
	else if ( surfName )
	//else
	{
		b = trap_G2API_AddBolt(cent->ghoul2, 0, surfName);
	}

	if ( b == -1 )
		b = trap_G2API_AddBolt(cent->ghoul2, 0, surfName);
	if ( b == -1 || !trap_G2API_GetBoltMatrix(cent->ghoul2, 0, b, &boltMatrix,
		cent->lerpAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale) )
		return;
	BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, v);
	BG_GiveMeVectorFromMatrix(&boltMatrix, POSITIVE_Z, d);

	trap_FX_PlayEffectID(fxID, v, d, -1, -1);
	if ( throwPart && lostPartFX )
	{//throw off a ship part, too
		vec3_t	fxFwd;
		AngleVectors( cent->lerpAngles, fxFwd, NULL, NULL );
		trap_FX_PlayEffectID(lostPartFX, v, fxFwd, -1, -1);
	}
}

//for now this is just gonna create a big explosion on the area of the surface,
//because I am lazy.
static void CG_CreateSurfaceSmoke(centity_t *cent, int shipSurf, int fxID)
{
	int b = -1;
	vec3_t v, d;
	mdxaBone_t boltMatrix;
	const char *surfName = NULL;

	if (!cent->ghoul2)
	{ //oh no
		return;
	}

	//let's add the surface as a bolt so we can get the base point of it
	if ( shipSurf == SHIPSURF_FRONT )
	{ //front flame/smoke
		surfName = "*nosedamage";
	}
	else if (shipSurf == SHIPSURF_BACK )
	{ //back flame/smoke
		surfName = "*exhaust1";//FIXME: random?  Some point in-between?
	}
	else if (shipSurf == SHIPSURF_RIGHT )
	{ //right wing flame/smoke
		surfName = "*r_wingdamage";
	}
	else if (shipSurf == SHIPSURF_LEFT )
	{ //left wing flame/smoke
		surfName = "*l_wingdamage";
	}
	else
	{//unknown surf!
		return;
	}
	b = trap_G2API_AddBolt(cent->ghoul2, 0, surfName);
	if (b == -1)
	{ //couldn't find this surface apparently
		return;
	}

	//now let's get the position and direction of this surface and make a big explosion
	if ( !trap_G2API_GetBoltMatrix(cent->ghoul2, 0, b, &boltMatrix, cent->lerpAngles, cent->lerpOrigin, cg.time,
		cgs.gameModels, cent->modelScale) )
		return;
	BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, v);
	BG_GiveMeVectorFromMatrix(&boltMatrix, POSITIVE_Z, d);

	trap_FX_PlayEffectID(fxID, v, d, -1, -1);
}

#define SMOOTH_G2ANIM_LERPANGLES

qboolean CG_VehicleShouldDrawShields( centity_t *vehCent )
{
	if ( vehCent->damageTime > cg.time //ship shields currently taking damage
		&& vehCent->currentState.NPC_class == CLASS_VEHICLE 
		&& vehCent->m_pVehicle
		&& vehCent->m_pVehicle->m_pVehicleInfo )
	{
		return qtrue;
	}
	return qfalse;
}

/*
extern	vmCvar_t		cg_showVehBounds;
extern void BG_VehicleAdjustBBoxForOrientation( Vehicle_t *veh, vec3_t origin, vec3_t mins, vec3_t maxs,
										int clientNum, int tracemask,
										void (*localTrace)(trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentMask)); // bg_pmove.c
*/
qboolean CG_VehicleAttachDroidUnit( centity_t *droidCent, refEntity_t *legs )
{
	if ( droidCent
		&& droidCent->currentState.owner 
		&& droidCent->currentState.clientNum >= MAX_CLIENTS )
	{//the only NPCs that can ride a vehicle are droids...???
		centity_t *vehCent = &cg_entities[droidCent->currentState.owner];
		if ( vehCent 
			&& vehCent->m_pVehicle 
			&& vehCent->ghoul2
			&& vehCent->m_pVehicle->m_iDroidUnitTag != -1 )
		{
			mdxaBone_t boltMatrix;
			vec3_t	fwd, rt, tempAng;

			trap_G2API_GetBoltMatrix(vehCent->ghoul2, 0, vehCent->m_pVehicle->m_iDroidUnitTag, &boltMatrix, vehCent->lerpAngles, vehCent->lerpOrigin, cg.time,
				cgs.gameModels, vehCent->modelScale);
			BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, droidCent->lerpOrigin);
			BG_GiveMeVectorFromMatrix(&boltMatrix, POSITIVE_X, fwd);//WTF???
			BG_GiveMeVectorFromMatrix(&boltMatrix, NEGATIVE_Y, rt);//WTF???
			vectoangles( fwd, droidCent->lerpAngles );
			vectoangles( rt, tempAng );
			droidCent->lerpAngles[ROLL] = tempAng[PITCH];
			
			return qtrue;
		}
	}
	return qfalse;
}

/*
 * OBP Basilisk War Droid wing deployment.
 *
 * The Basilisk asset package supplies five baked FoC wing-pose surface groups
 * (s0..s4).  JKA's runtime skeleton has no wing bones, so the only reliable
 * way to reproduce the original deploy animation is to select the baked
 * endpoint surfaces on the Ghoul2 instance.  We intentionally use only the
 * genuine FoC endpoints:
 *   s0 = wings open
 *   s4 = wings swept fully backward
 *
 * This runs from CG_G2Animated, i.e. on the actual ET_NPC vehicle Ghoul2
 * instance immediately before CG_Player renders it.
 */
#define BASILISK_G2_SURFACE_ON   0x00000000
#define BASILISK_G2_SURFACE_OFF  0x00000002 /* G2SURFACEFLAG_OFF */

static void CG_BasiliskUpdateWingSurfaces(centity_t *cent)
{
    Vehicle_t *pVeh;
    float speed;
    int desiredPose;
    int openStatus;
    int foldedStatus;
    int pose;
    int side;
    int piece;
    char surfaceName[32];

    if (!cent || !cent->ghoul2 ||
        cent->currentState.eType != ET_NPC ||
        cent->currentState.NPC_class != CLASS_VEHICLE ||
        !cent->m_pVehicle || !cent->m_pVehicle->m_pVehicleInfo ||
        !cent->m_pVehicle->m_pVehicleInfo->name)
    {
        return;
    }

    pVeh = cent->m_pVehicle;
    if (Q_stricmp(pVeh->m_pVehicleInfo->name, "basilisk"))
    {
        return;
    }

    /* playerState::speed is the signed live speeder speed.  Use the predicted
     * value for the local vehicle so wing response follows input immediately. */
    if (cent->currentState.number == cg.predictedPlayerState.m_iVehicleNum)
    {
        speed = cg.predictedVehicleState.speed;
    }
    else if (cent->playerState)
    {
        speed = cent->playerState->speed;
    }
    else
    {
        speed = cent->currentState.speed;
    }

    /* Pressing brake/reverse opens immediately, even before forward speed has
     * decayed.  Pressing forward folds immediately.  While coasting, positive
     * forward speed keeps the wings swept back. */
    if (pVeh->m_ucmd.forwardmove < 0)
    {
        desiredPose = 0;
    }
    else if (pVeh->m_ucmd.forwardmove > 0 || speed > 12.0f)
    {
        desiredPose = 4;
    }
    else
    {
        desiredPose = 0;
    }

    /* Avoid 50 SetSurface calls every frame, but also detect a rebuilt Ghoul2
     * instance by checking both endpoint surfaces before taking the fast path. */
    openStatus = trap_G2API_GetSurfaceRenderStatus(cent->ghoul2, 0, "wl1_s0");
    foldedStatus = trap_G2API_GetSurfaceRenderStatus(cent->ghoul2, 0, "wl1_s4");
    if (openStatus >= 0 && foldedStatus >= 0)
    {
        if (desiredPose == 0 &&
            !(openStatus & BASILISK_G2_SURFACE_OFF) &&
            (foldedStatus & BASILISK_G2_SURFACE_OFF))
        {
            return;
        }
        if (desiredPose == 4 &&
            (openStatus & BASILISK_G2_SURFACE_OFF) &&
            !(foldedStatus & BASILISK_G2_SURFACE_OFF))
        {
            return;
        }
    }

    /* Force exactly one FoC pose group.  s1..s3 are deliberately hidden so
     * no intermediate geometry can overlap the selected endpoint. */
    for (pose = 0; pose <= 4; pose++)
    {
        const int flags = (pose == desiredPose) ?
            BASILISK_G2_SURFACE_ON : BASILISK_G2_SURFACE_OFF;

        for (side = 0; side < 2; side++)
        {
            for (piece = 1; piece <= 5; piece++)
            {
                Com_sprintf(surfaceName, sizeof(surfaceName), "w%c%d_s%d",
                    side ? 'r' : 'l', piece, pose);
                trap_G2API_SetSurfaceOnOff(cent->ghoul2, surfaceName, flags);
            }
        }
    }
}

void CG_G2Animated( centity_t *cent )
{
#ifdef SMOOTH_G2ANIM_LERPANGLES
	float angSmoothFactor = 0.7f;
#endif


	if (!cent->ghoul2)
	{ //Initialize this g2 anim ent, then return (will start rendering next frame)
		CG_G2AnimEntModelLoad(cent);
		cent->npcLocalSurfOff = 0;
		cent->npcLocalSurfOn = 0;
		return;
	}

	CG_BasiliskUpdateWingSurfaces(cent);

	if (cent->npcLocalSurfOff != cent->currentState.surfacesOff ||
		cent->npcLocalSurfOn != cent->currentState.surfacesOn)
	{ //looks like it's time for an update.
		int i = 0;

		while (i < BG_NUM_TOGGLEABLE_SURFACES && bgToggleableSurfaces[i])
		{
			if (!(cent->npcLocalSurfOff & (1 << i)) &&
				(cent->currentState.surfacesOff & (1 << i)))
			{ //it wasn't off before but it's off now, so reflect this change in the g2 instance.
				if (bgToggleableSurfaceDebris[i] > 0)
				{ //make some local debris of this thing?
					//FIXME: throw off the proper model effect, too
					CG_CreateSurfaceDebris(cent, i, cgs.effects.mShipDestDestroyed, qtrue);
				}

				trap_G2API_SetSurfaceOnOff(cent->ghoul2, bgToggleableSurfaces[i], TURN_OFF);
			}

			if (!(cent->npcLocalSurfOn & (1 << i)) &&
				(cent->currentState.surfacesOn & (1 << i)))
			{ //same as above, but on instead of off.
				trap_G2API_SetSurfaceOnOff(cent->ghoul2, bgToggleableSurfaces[i], TURN_ON);
			}

			i++;
		}

		cent->npcLocalSurfOff = cent->currentState.surfacesOff;
		cent->npcLocalSurfOn = cent->currentState.surfacesOn;
	}


	/*
	if (cent->currentState.weapon &&
		!trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 1) &&
		!(cent->currentState.eFlags & EF_DEAD))
	{ //if the server says we have a weapon and we haven't copied one onto ourselves yet, then do so.
		trap_G2API_CopySpecificGhoul2Model(g2WeaponInstances[cent->currentState.weapon], 0, cent->ghoul2, 1);

		if (cent->currentState.weapon == WP_SABER)
		{
			trap_S_StartSound(cent->lerpOrigin, cent->currentState.number, CHAN_AUTO, trap_S_RegisterSound( "sound/weapons/saber/saberon.wav" ));
		}
	}
	*/

	if (cent->torsoBolt && !(cent->currentState.eFlags & EF_DEAD))
	{ //he's alive and has a limb missing still, reattach it and reset the weapon
		CG_ReattachLimb(cent);
	}

	if (((cent->currentState.eFlags & EF_DEAD) || (cent->currentState.eFlags & EF_RAG)) && !cent->localAnimIndex)
	{//racc - try rag dolling.
		vec3_t forcedAngles;

		VectorClear(forcedAngles);
		forcedAngles[YAW] = cent->lerpAngles[YAW];

		CG_RagDoll(cent, forcedAngles);
	}

#ifdef SMOOTH_G2ANIM_LERPANGLES
	if ((cent->lerpAngles[YAW] > 0 && cent->smoothYaw < 0) ||
		(cent->lerpAngles[YAW] < 0 && cent->smoothYaw > 0))
	{ //keep it from snapping around on the threshold
		cent->smoothYaw = -cent->smoothYaw;
	}
	cent->lerpAngles[YAW] = cent->smoothYaw+(cent->lerpAngles[YAW]-cent->smoothYaw)*angSmoothFactor;
	cent->smoothYaw = cent->lerpAngles[YAW];
#endif

	//now just render as a player
	CG_Player(cent);

	/*
	if ( cg_showVehBounds.integer )
	{//show vehicle bboxes
		if ( cent->currentState.clientNum >= MAX_CLIENTS
			&& cent->currentState.NPC_class == CLASS_VEHICLE 
			&& cent->m_pVehicle
			&& cent->m_pVehicle->m_pVehicleInfo 
			&& cent->currentState.clientNum != cg.predictedVehicleState.clientNum )
		{//not the predicted vehicle
			vec3_t NPCDEBUG_RED = {1.0, 0.0, 0.0};
			vec3_t absmin, absmax;
			vec3_t bmins, bmaxs;
			float *old = cent->m_pVehicle->m_vOrientation;
			cent->m_pVehicle->m_vOrientation = &cent->lerpAngles[0];

			BG_VehicleAdjustBBoxForOrientation( cent->m_pVehicle, cent->lerpOrigin, bmins, bmaxs,
										cent->currentState.number, MASK_PLAYERSOLID, NULL );
			cent->m_pVehicle->m_vOrientation = old;

			VectorAdd( cent->lerpOrigin, bmins, absmin );
			VectorAdd( cent->lerpOrigin, bmaxs, absmax );
			CG_Cube( absmin, absmax, NPCDEBUG_RED, 0.25 );
		}
	}
	*/
}
//rww - here ends the majority of my g2animent stuff.

//Disabled for now, I'm too lazy to keep it working with all the stuff changing around.
#if 0
int cgFPLSState = 0;

void CG_ForceFPLSPlayerModel(centity_t *cent, clientInfo_t *ci)
{
	animation_t *anim;

	if (cg_fpls.integer && !cg.renderingThirdPerson)
	{
		int				skinHandle;

		skinHandle = trap_R_RegisterSkin("models/players/kyle/model_fpls2.skin");

		trap_G2API_CleanGhoul2Models(&(ci->ghoul2Model));

		ci->torsoSkin = skinHandle;
		trap_G2API_InitGhoul2Model(&ci->ghoul2Model, "models/players/kyle/model.glm", 0, ci->torsoSkin, 0, 0, 0);

		ci->bolt_rhand = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*r_hand");
		
		trap_G2API_SetBoneAnim(ci->ghoul2Model, 0, "model_root", 0, 12, BONE_ANIM_OVERRIDE_LOOP, 1.0f, cg.time, -1, -1);
		trap_G2API_SetBoneAngles(ci->ghoul2Model, 0, "upper_lumbar", vec3_origin, BONE_ANGLES_POSTMULT, POSITIVE_X, NEGATIVE_Y, NEGATIVE_Z, NULL, 0, cg.time);
		trap_G2API_SetBoneAngles(ci->ghoul2Model, 0, "cranium", vec3_origin, BONE_ANGLES_POSTMULT, POSITIVE_Z, NEGATIVE_Y, POSITIVE_X, NULL, 0, cg.time);

		ci->bolt_lhand = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*l_hand");

		//rhand must always be first bolt. lhand always second. Whichever you want the
		//jetpack bolted to must always be third.
		trap_G2API_AddBolt(ci->ghoul2Model, 0, "*chestg");

		//claw bolts
		trap_G2API_AddBolt(ci->ghoul2Model, 0, "*r_hand_cap_r_arm");
		trap_G2API_AddBolt(ci->ghoul2Model, 0, "*l_hand_cap_l_arm");

		ci->bolt_head = trap_G2API_AddBolt(ci->ghoul2Model, 0, "*head_top");
		if (ci->bolt_head == -1)
		{
			ci->bolt_head = trap_G2API_AddBolt(ci->ghoul2Model, 0, "ceyebrow");
		}

		ci->bolt_motion = trap_G2API_AddBolt(ci->ghoul2Model, 0, "Motion");

		//We need a lower lumbar bolt for footsteps
		ci->bolt_llumbar = trap_G2API_AddBolt(ci->ghoul2Model, 0, "lower_lumbar");
		
		CG_CopyG2WeaponInstance(cent, cent->currentState.weapon, ci->ghoul2Model);
	}
	else
	{
		CG_RegisterClientModelname(ci, ci->modelName, ci->skinName, ci->teamName, cent->currentState.number);
	}

	anim = &bgAllAnims[cent->localAnimIndex].anims[ cent->currentState.legsAnim ];

	if (anim)
	{
		int flags = BONE_ANIM_OVERRIDE_FREEZE;
		int firstFrame = anim->firstFrame;
		int setFrame = -1;
		float animSpeed = 50.0f / anim->frameLerp;

		if (anim->loopFrames != -1)
		{
			flags = BONE_ANIM_OVERRIDE_LOOP;
		}

		if (cent->pe.legs.frame >= anim->firstFrame && cent->pe.legs.frame <= (anim->firstFrame + anim->numFrames))
		{
			setFrame = cent->pe.legs.frame;
		}

		trap_G2API_SetBoneAnim(ci->ghoul2Model, 0, "model_root", firstFrame, anim->firstFrame + anim->numFrames, flags, animSpeed, cg.time, setFrame, 150);

		cent->currentState.legsAnim = 0;
	}

	anim = &bgAllAnims[cent->localAnimIndex].anims[ cent->currentState.torsoAnim ];

	if (anim)
	{
		int flags = BONE_ANIM_OVERRIDE_FREEZE;
		int firstFrame = anim->firstFrame;
		int setFrame = -1;
		float animSpeed = 50.0f / anim->frameLerp;

		if (anim->loopFrames != -1)
		{
			flags = BONE_ANIM_OVERRIDE_LOOP;
		}

		if (cent->pe.torso.frame >= anim->firstFrame && cent->pe.torso.frame <= (anim->firstFrame + anim->numFrames))
		{
			setFrame = cent->pe.torso.frame;
		}

		trap_G2API_SetBoneAnim(ci->ghoul2Model, 0, "lower_lumbar", firstFrame, anim->firstFrame + anim->numFrames, flags, animSpeed, cg.time, setFrame, 150);

		cent->currentState.torsoAnim = 0;
	}

	trap_G2API_CleanGhoul2Models(&(cent->ghoul2));
	trap_G2API_DuplicateGhoul2Instance(ci->ghoul2Model, &cent->ghoul2);

	//Attach the instance to this entity num so we can make use of client-server
	//shared operations if possible.
	trap_G2API_AttachInstanceToEntNum(cent->ghoul2, cent->currentState.number, qfalse);
}
#endif


//[CoOp]
//find the gender for a given modelname.  This is used to set up the NPCClient's gender correct
//to make jaden's dialog play in the correct gender
//based off the approprate sections of CG_LoadCISounds
int FindGender( const char *modelPath, centity_t *cent )
{
	fileHandle_t f;
	qboolean	isFemale = qfalse;
	int			i = 0;
	int			fLen = 0;
	char		soundpath[MAX_QPATH];
	char		modelName[MAX_QPATH];
	char		*temp;

	if(cent->currentState.NPC_class != CLASS_PLAYER)
	{//we don't care about the gender of models that aren't going to be doing Jaden
		//voice scripting.
		return GENDER_MALE;
	}

	Q_strncpyz(modelName, modelPath, sizeof(modelName));

	temp = Q_strrchr( modelName, '/' );

	if(!temp)
	{//bad player model
		CG_Printf("Bad modelPath passed to FindGender.\n");
		return GENDER_MALE;
	}

	*temp = '\0';


	fLen = trap_FS_FOpenFile(va("%s/sounds.cfg", modelName), &f, FS_READ);

	if (f)
	{
		trap_FS_Read(soundpath, fLen, f);
		soundpath[fLen] = 0;

		i = fLen;

		while (i >= 0 && soundpath[i] != '\n')
		{
			if (soundpath[i] == 'f')
			{
				isFemale = qtrue;
				soundpath[i] = 0;
			}

			i--;
		}

		trap_FS_FCloseFile(f);
	}
	else
	{
		CG_Printf("FindGender Error: Couldnt find sounds.cfg for %s\n", modelName);
	}

	if (isFemale)
	{
		return GENDER_FEMALE;
	}
	else
	{
		return GENDER_MALE;
	}
}
//[/CoOp]


//for allocating and freeing npc clientinfo structures.
//Remember to free this before game shutdown no matter what
//and don't stomp over it, as it is dynamic memory from the
//exe.
void CG_CreateNPCClient(clientInfo_t **ci)
{
	//trap_TrueMalloc((void **)ci, sizeof(clientInfo_t));
	*ci = (clientInfo_t *) BG_Alloc(sizeof(clientInfo_t));
}

void CG_DestroyNPCClient(clientInfo_t **ci)
{
	memset(*ci, 0, sizeof(clientInfo_t));
	//trap_TrueFree((void **)ci);
}

static void CG_ForceElectrocution( centity_t *cent, const vec3_t origin, vec3_t tempAngles, qhandle_t shader, qboolean alwaysDo )
{
	// Undoing for now, at least this code should compile if I ( or anyone else ) decides to work on this effect
	qboolean	found = qfalse;
	vec3_t		fxOrg, fxOrg2, dir;
	vec3_t		rgb;
	mdxaBone_t	boltMatrix;
	trace_t		tr;
	int bolt=-1;
	int iter=0;
	int torsoBolt = -1;
	int crotchBolt = -1;
	int elbowLBolt = -1;
	int elbowRBolt = -1;
	int handLBolt = -1;
	int handRBolt = -1;
	int kneeLBolt = -1;
	int kneeRBolt = -1;
	int footLBolt = -1;
	int footRBolt = -1;

	VectorSet(rgb, 1, 1, 1);

	if (cent->localAnimIndex <= 1)
	{ //humanoid
		torsoBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "lower_lumbar");
		crotchBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "pelvis");
		elbowLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_arm_elbow");
		elbowRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_arm_elbow");
		handLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_hand");
		handRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_hand");
		kneeLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*hips_l_knee");
		kneeRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*hips_r_knee");
		footLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_leg_foot");
		footRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_leg_foot");
	}
	else if (cent->currentState.NPC_class == CLASS_PROTOCOL)
	{ //any others that can use these bolts too?
		torsoBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "lower_lumbar");
		crotchBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "pelvis");
		elbowLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*bicep_lg");
		elbowRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*bicep_rg");
		handLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*hand_l");
		handRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*weapon");
		kneeLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*thigh_lg");
		kneeRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*thigh_rg");
		footLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*foot_lg");
		footRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*foot_rg");
	}

	// Pick a random start point
	while (bolt<0)
	{
		int test;
		if (iter>5)
		{
			test=iter-5;
		}
		else
		{
			test=Q_irand(0,6);
		}
		switch(test)
		{
		case 0:
			// Right Elbow
			bolt=elbowRBolt;
			break;
		case 1:
			// Left Hand
			bolt=handLBolt;
			break;
		case 2:
			// Right hand
			bolt=handRBolt;
			break;
		case 3:
			// Left Foot
			bolt=footLBolt;
			break;
		case 4:
			// Right foot
			bolt=footRBolt;
			break;
		case 5:
			// Torso
			bolt=torsoBolt;
			break;
		case 6:
		default:
			// Left Elbow
			bolt=elbowLBolt;
			break;
		}
		if (++iter==20)
			break;
	}
	if (bolt>=0)
	{
		found = trap_G2API_GetBoltMatrix( cent->ghoul2, 0, bolt, 
				&boltMatrix, tempAngles, origin, cg.time, 
				cgs.gameModels, cent->modelScale);
	}

	// Make sure that it's safe to even try and get these values out of the Matrix, otherwise the values could be garbage
	if ( found )
	{
		BG_GiveMeVectorFromMatrix( &boltMatrix, ORIGIN, fxOrg );
		if ( random() > 0.5f )
		{
			BG_GiveMeVectorFromMatrix( &boltMatrix, NEGATIVE_X, dir );
		}
		else
		{
			BG_GiveMeVectorFromMatrix( &boltMatrix, NEGATIVE_Y, dir );
		}

		// Add some fudge, makes us not normalized, but that isn't really important
		dir[0] += crandom() * 0.4f;
		dir[1] += crandom() * 0.4f;
		dir[2] += crandom() * 0.4f;
	}
	else
	{
		// Just use the lerp Origin and a random direction
		VectorCopy( cent->lerpOrigin, fxOrg );
		VectorSet( dir, crandom(), crandom(), crandom() ); // Not normalized, but who cares.
		switch ( cent->currentState.NPC_class )
		{
		case CLASS_PROBE:
			fxOrg[2] += 50;
			break;
		case CLASS_MARK1:
			fxOrg[2] += 50;
			break;
		case CLASS_ATST:
			fxOrg[2] += 120;
			break;
		default:
			break;
		}
	}

	VectorMA( fxOrg, random() * 40 + 40, dir, fxOrg2 );

	CG_Trace( &tr, fxOrg, NULL, NULL, fxOrg2, -1, CONTENTS_SOLID );

	if ( tr.fraction < 1.0f || random() > 0.94f || alwaysDo )
	{
		addElectricityArgStruct_t p;

		VectorCopy(fxOrg, p.start);
		VectorCopy(tr.endpos, p.end);
		p.size1 = 1.5f;
		p.size2 = 4.0f;
		p.sizeParm = 0.0f;
		p.alpha1 = 1.0f;
		p.alpha2 = 0.5f;
		p.alphaParm = 0.0f;
		VectorCopy(rgb, p.sRGB);
		VectorCopy(rgb, p.eRGB);
		p.rgbParm = 0.0f;
		p.chaos = 5.0f;
		p.killTime = (random() * 50 + 100);
		p.shader = shader;
		p.flags = (0x00000001 | 0x00000100 | 0x02000000 | 0x04000000 | 0x01000000);

		trap_FX_AddElectricity(&p);

		//In other words:
		/*
		FX_AddElectricity( fxOrg, tr.endpos,
			1.5f, 4.0f, 0.0f, 
			1.0f, 0.5f, 0.0f,
			rgb, rgb, 0.0f,
			5.5f, random() * 50 + 100, shader, FX_ALPHA_LINEAR | FX_SIZE_LINEAR | FX_BRANCH | FX_GROW | FX_TAPER );
		*/
	}
}

static void CG_ForceCryo( centity_t *cent, const vec3_t origin, vec3_t tempAngles, qhandle_t shader, qboolean alwaysDo )
{
	// Undoing for now, at least this code should compile if I ( or anyone else ) decides to work on this effect
	qboolean	found = qfalse;
	vec3_t		fxOrg, fxOrg2, dir;
	vec3_t		rgb;
	mdxaBone_t	boltMatrix;
	trace_t		tr;
	int bolt=-1;
	int iter=0;
	int torsoBolt = -1;
	int crotchBolt = -1;
	int elbowLBolt = -1;
	int elbowRBolt = -1;
	int handLBolt = -1;
	int handRBolt = -1;
	int kneeLBolt = -1;
	int kneeRBolt = -1;
	int footLBolt = -1;
	int footRBolt = -1;
	vec3_t axis[3];
	VectorSet(rgb, 1, 1, 1);

	if (cent->localAnimIndex <= 1)
	{ //humanoid
		torsoBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "lower_lumbar");
		crotchBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "pelvis");
		elbowLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_arm_elbow");
		elbowRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_arm_elbow");
		handLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_hand");
		handRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_hand");
		kneeLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*hips_l_knee");
		kneeRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*hips_r_knee");
		footLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_leg_foot");
		footRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_leg_foot");
	}
	else if (cent->currentState.NPC_class == CLASS_PROTOCOL)
	{ //any others that can use these bolts too?
		torsoBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "lower_lumbar");
		crotchBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "pelvis");
		elbowLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*bicep_lg");
		elbowRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*bicep_rg");
		handLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*hand_l");
		handRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*weapon");
		kneeLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*thigh_lg");
		kneeRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*thigh_rg");
		footLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*foot_lg");
		footRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*foot_rg");
	}

	// Pick a random start point
	while (bolt<0)
	{
		int test;
		if (iter>5)
		{
			test=iter-5;
		}
		else
		{
			test=Q_irand(0,6);
		}
		switch(test)
		{
		case 0:
			// Right Elbow
			bolt=elbowRBolt;
			break;
		case 1:
			// Left Hand
			bolt=handLBolt;
			break;
		case 2:
			// Right hand
			bolt=handRBolt;
			break;
		case 3:
			// Left Foot
			bolt=footLBolt;
			break;
		case 4:
			// Right foot
			bolt=footRBolt;
			break;
		case 5:
			// Torso
			bolt=torsoBolt;
			break;
		case 6:
		default:
			// Left Elbow
			bolt=elbowLBolt;
			break;
		}
		if (++iter==20)
			break;
	}
	if (bolt>=0)
	{
		found = trap_G2API_GetBoltMatrix( cent->ghoul2, 0, bolt, 
				&boltMatrix, tempAngles, origin, cg.time, 
				cgs.gameModels, cent->modelScale);
				
			
	}

	// Make sure that it's safe to even try and get these values out of the Matrix, otherwise the values could be garbage
	if ( found )
	{
		
		BG_GiveMeVectorFromMatrix( &boltMatrix, ORIGIN, fxOrg );
		if ( random() > 0.5f )
		{
			BG_GiveMeVectorFromMatrix( &boltMatrix, NEGATIVE_X, dir );
		}
		else
		{
			BG_GiveMeVectorFromMatrix( &boltMatrix, NEGATIVE_Y, dir );
		}

		// Add some fudge, makes us not normalized, but that isn't really important
 			axis[0][0] = boltMatrix.matrix[0][0];
 			axis[0][1] = boltMatrix.matrix[1][0];
		 	axis[0][2] = boltMatrix.matrix[2][0];

 			axis[1][0] = boltMatrix.matrix[0][1];
 			axis[1][1] = boltMatrix.matrix[1][1];
		 	axis[1][2] = boltMatrix.matrix[2][1];

 			axis[2][0] = boltMatrix.matrix[0][2];
 			axis[2][1] = boltMatrix.matrix[1][2];
		 	axis[2][2] = boltMatrix.matrix[2][2];
	}
	else
	{
		// Just use the lerp Origin and a random direction
		VectorCopy( cent->lerpOrigin, fxOrg );
		VectorSet( dir, crandom(), crandom(), crandom() ); // Not normalized, but who cares.
		switch ( cent->currentState.NPC_class )
		{
		case CLASS_PROBE:
			fxOrg[2] += 50;
			break;
		case CLASS_MARK1:
			fxOrg[2] += 50;
			break;
		case CLASS_ATST:
			fxOrg[2] += 120;
			break;
		default:
			break;
		}
	}

	VectorMA( fxOrg, random() * 40 + 40, dir, fxOrg2 );

	CG_Trace( &tr, fxOrg, NULL, NULL, fxOrg2, -1, CONTENTS_SOLID );

	if ( tr.fraction < 1.0f || random() > 0.94f || alwaysDo )
	{
	trap_FX_PlayEntityEffectID(cgs.effects.frozen, fxOrg, axis, cent->boltInfo, cent->currentState.number,-1,-1);

		

		//In other words:
		/*
		FX_AddElectricity( fxOrg, tr.endpos,
			1.5f, 4.0f, 0.0f, 
			1.0f, 0.5f, 0.0f,
			rgb, rgb, 0.0f,
			5.5f, random() * 50 + 100, shader, FX_ALPHA_LINEAR | FX_SIZE_LINEAR | FX_BRANCH | FX_GROW | FX_TAPER );
		*/
	}
}





static void CG_ForceIncineration( centity_t *cent, const vec3_t origin, vec3_t tempAngles, qhandle_t shader, qboolean alwaysDo )
{
	// Undoing for now, at least this code should compile if I ( or anyone else ) decides to work on this effect
	qboolean	found = qfalse;
	vec3_t		fxOrg, fxOrg2, dir;
	vec3_t		rgb;
	mdxaBone_t	boltMatrix;
	trace_t		tr;
	int bolt=-1;
	int iter=0;
	int torsoBolt = -1;
	int crotchBolt = -1;
	int elbowLBolt = -1;
	int elbowRBolt = -1;
	int handLBolt = -1;
	int handRBolt = -1;
	int kneeLBolt = -1;
	int kneeRBolt = -1;
	int footLBolt = -1;
	int footRBolt = -1;
	vec3_t axis[3];
	VectorSet(rgb, 1, 1, 1);

	if (cent->localAnimIndex <= 1)
	{ //humanoid
		torsoBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "lower_lumbar");
		crotchBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "pelvis");
		elbowLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_arm_elbow");
		elbowRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_arm_elbow");
		handLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_hand");
		handRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_hand");
		kneeLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*hips_l_knee");
		kneeRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*hips_r_knee");
		footLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*l_leg_foot");
		footRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*r_leg_foot");
	}
	else if (cent->currentState.NPC_class == CLASS_PROTOCOL)
	{ //any others that can use these bolts too?
		torsoBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "lower_lumbar");
		crotchBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "pelvis");
		elbowLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*bicep_lg");
		elbowRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*bicep_rg");
		handLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*hand_l");
		handRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*weapon");
		kneeLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*thigh_lg");
		kneeRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*thigh_rg");
		footLBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*foot_lg");
		footRBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*foot_rg");
	}

	// Pick a random start point
	while (bolt<0)
	{
		int test;
		if (iter>5)
		{
			test=iter-5;
		}
		else
		{
			test=Q_irand(0,6);
		}
		switch(test)
		{
		case 0:
			// Right Elbow
			bolt=elbowRBolt;
			break;
		case 1:
			// Left Hand
			bolt=handLBolt;
			break;
		case 2:
			// Right hand
			bolt=handRBolt;
			break;
		case 3:
			// Left Foot
			bolt=footLBolt;
			break;
		case 4:
			// Right foot
			bolt=footRBolt;
			break;
		case 5:
			// Torso
			bolt=torsoBolt;
			break;
		case 6:
		default:
			// Left Elbow
			bolt=elbowLBolt;
			break;
		}
		if (++iter==20)
			break;
	}
	if (bolt>=0)
	{
		found = trap_G2API_GetBoltMatrix( cent->ghoul2, 0, bolt, 
				&boltMatrix, tempAngles, origin, cg.time, 
				cgs.gameModels, cent->modelScale);
				
			
	}

	// Make sure that it's safe to even try and get these values out of the Matrix, otherwise the values could be garbage
	if ( found )
	{
		
		BG_GiveMeVectorFromMatrix( &boltMatrix, ORIGIN, fxOrg );
		if ( random() > 0.5f )
		{
			BG_GiveMeVectorFromMatrix( &boltMatrix, NEGATIVE_X, dir );
		}
		else
		{
			BG_GiveMeVectorFromMatrix( &boltMatrix, NEGATIVE_Y, dir );
		}

		// Add some fudge, makes us not normalized, but that isn't really important
 			axis[0][0] = boltMatrix.matrix[0][0];
 			axis[0][1] = boltMatrix.matrix[1][0];
		 	axis[0][2] = boltMatrix.matrix[2][0];

 			axis[1][0] = boltMatrix.matrix[0][1];
 			axis[1][1] = boltMatrix.matrix[1][1];
		 	axis[1][2] = boltMatrix.matrix[2][1];

 			axis[2][0] = boltMatrix.matrix[0][2];
 			axis[2][1] = boltMatrix.matrix[1][2];
		 	axis[2][2] = boltMatrix.matrix[2][2];
	}
	else
	{
		// Just use the lerp Origin and a random direction
		VectorCopy( cent->lerpOrigin, fxOrg );
		VectorSet( dir, crandom(), crandom(), crandom() ); // Not normalized, but who cares.
		switch ( cent->currentState.NPC_class )
		{
		case CLASS_PROBE:
			fxOrg[2] += 50;
			break;
		case CLASS_MARK1:
			fxOrg[2] += 50;
			break;
		case CLASS_ATST:
			fxOrg[2] += 120;
			break;
		default:
			break;
		}
	}

	VectorMA( fxOrg, random() * 40 + 40, dir, fxOrg2 );

	CG_Trace( &tr, fxOrg, NULL, NULL, fxOrg2, -1, CONTENTS_SOLID );

	if ( tr.fraction < 1.0f || random() > 0.94f || alwaysDo )
	{
	trap_FX_PlayEntityEffectID(cgs.effects.burned, fxOrg, axis, cent->boltInfo, cent->currentState.number,-1,-1);

		

		//In other words:
		/*
		FX_AddElectricity( fxOrg, tr.endpos,
			1.5f, 4.0f, 0.0f, 
			1.0f, 0.5f, 0.0f,
			rgb, rgb, 0.0f,
			5.5f, random() * 50 + 100, shader, FX_ALPHA_LINEAR | FX_SIZE_LINEAR | FX_BRANCH | FX_GROW | FX_TAPER );
		*/
	}
}



// OBPS jetpacks: the original JKA per-model Ghoul2 instance structure,
// extended to sixteen independently loaded model instances in roster order.
// Slots 17-18 (rocketboots) are purely foot exhausts and have no model.
// Slot 1 is the original unflagged default; slots 2-18 use distinct FLAG2 bits.
static int s_obpJetpackLastChoice[MAX_GENTITIES];
static int CG_OBPJetpackChoice(int flags)
{
    const unsigned int selected = (unsigned int)flags & FLAG2_JETPACK_MASK;
    int i;
    if (!selected || (selected & (selected - 1u))) return 1;
    for (i = 2; i <= OBP_JETPACK_CHOICES; ++i)
    {
        if (selected & (1u << (FLAG2_JETPACK2 + i - 2))) return i;
    }
    return 1;
}

/* Cinematic player doubles carry pack appearance independently of flight. */
static int CG_VisibleJetpackChoice(const centity_t *cent)
{
    int choice = CG_CampaignPlayerJetpackChoice(cent->currentState.number);
    if (choice >= 0) return choice;
    return (cent->currentState.eFlags & EF_JETPACK) ? CG_OBPJetpackChoice(cent->currentState.userInt1) : 0;
}

// 01. Z-6 Metal - normal exhaust.
void *cg_g2JetpackInstance = NULL;
#define JETPACK_MODEL "models/weapons2/jetpack_z6_metal/model.glm"
void CG_InitJetpackGhoul2(void)
{
    if (cg_g2JetpackInstance) return;
    trap_G2API_InitGhoul2Model(&cg_g2JetpackInstance, JETPACK_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2JetpackInstance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2JetpackInstance, 0, 2);
    trap_G2API_AddBolt(cg_g2JetpackInstance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2JetpackInstance, 0, "torso_rjet");
}
void CG_CleanJetpackGhoul2(void)
{
    if (cg_g2JetpackInstance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2JetpackInstance);
        cg_g2JetpackInstance = NULL;
    }
}

// 02. Z-6 Blue - blue exhaust.
void *cg_g2Jetpack2Instance = NULL;
#define JETPACK2_MODEL "models/weapons2/jetpack_z6_jango_blue/model.glm"
void CG_InitJetpack2Ghoul2(void)
{
    if (cg_g2Jetpack2Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack2Instance, JETPACK2_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack2Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack2Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack2Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack2Instance, 0, "torso_rjet");
}
void CG_CleanJetpack2Ghoul2(void)
{
    if (cg_g2Jetpack2Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack2Instance);
        cg_g2Jetpack2Instance = NULL;
    }
}

// 03. JT-12 Metal - normal exhaust.
void *cg_g2Jetpack3Instance = NULL;
#define JETPACK3_MODEL "models/weapons2/jetpack_jt12_metal/model.glm"
void CG_InitJetpack3Ghoul2(void)
{
    if (cg_g2Jetpack3Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack3Instance, JETPACK3_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack3Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack3Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack3Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack3Instance, 0, "torso_rjet");
}
void CG_CleanJetpack3Ghoul2(void)
{
    if (cg_g2Jetpack3Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack3Instance);
        cg_g2Jetpack3Instance = NULL;
    }
}

// 04. JT-12 Blue - blue exhaust.
void *cg_g2Jetpack4Instance = NULL;
#define JETPACK4_MODEL "models/weapons2/jetpack_jt12_jango_blue/model.glm"
void CG_InitJetpack4Ghoul2(void)
{
    if (cg_g2Jetpack4Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack4Instance, JETPACK4_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack4Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack4Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack4Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack4Instance, 0, "torso_rjet");
}
void CG_CleanJetpack4Ghoul2(void)
{
    if (cg_g2Jetpack4Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack4Instance);
        cg_g2Jetpack4Instance = NULL;
    }
}

// 05. Backpack White - normal exhaust.
void *cg_g2Jetpack5Instance = NULL;
#define JETPACK5_MODEL "models/weapons2/jetpack_backpack_white/model.glm"
void CG_InitJetpack5Ghoul2(void)
{
    if (cg_g2Jetpack5Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack5Instance, JETPACK5_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack5Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack5Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack5Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack5Instance, 0, "torso_rjet");
}
void CG_CleanJetpack5Ghoul2(void)
{
    if (cg_g2Jetpack5Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack5Instance);
        cg_g2Jetpack5Instance = NULL;
    }
}

// 06. Backpack Sand - normal exhaust.
void *cg_g2Jetpack6Instance = NULL;
#define JETPACK6_MODEL "models/weapons2/jetpack_backpack_sand/model.glm"
void CG_InitJetpack6Ghoul2(void)
{
    if (cg_g2Jetpack6Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack6Instance, JETPACK6_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack6Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack6Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack6Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack6Instance, 0, "torso_rjet");
}
void CG_CleanJetpack6Ghoul2(void)
{
    if (cg_g2Jetpack6Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack6Instance);
        cg_g2Jetpack6Instance = NULL;
    }
}

// 07. SWTOR Single Metal - blue exhaust.
void *cg_g2Jetpack7Instance = NULL;
#define JETPACK7_MODEL "models/weapons2/jetpack_swtor_metal/model.glm"
void CG_InitJetpack7Ghoul2(void)
{
    if (cg_g2Jetpack7Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack7Instance, JETPACK7_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack7Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack7Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack7Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack7Instance, 0, "torso_rjet");
}
void CG_CleanJetpack7Ghoul2(void)
{
    if (cg_g2Jetpack7Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack7Instance);
        cg_g2Jetpack7Instance = NULL;
    }
}

// 08. SWTOR Single Olive - normal exhaust.
void *cg_g2Jetpack8Instance = NULL;
#define JETPACK8_MODEL "models/weapons2/jetpack_swtor_olive/model.glm"
void CG_InitJetpack8Ghoul2(void)
{
    if (cg_g2Jetpack8Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack8Instance, JETPACK8_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack8Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack8Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack8Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack8Instance, 0, "torso_rjet");
}
void CG_CleanJetpack8Ghoul2(void)
{
    if (cg_g2Jetpack8Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack8Instance);
        cg_g2Jetpack8Instance = NULL;
    }
}

// 09. Clone Single White - blue exhaust.
void *cg_g2Jetpack9Instance = NULL;
#define JETPACK9_MODEL "models/weapons2/jp_spec_white/model.glm"
void CG_InitJetpack9Ghoul2(void)
{
    if (cg_g2Jetpack9Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack9Instance, JETPACK9_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack9Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack9Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack9Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack9Instance, 0, "torso_rjet");
}
void CG_CleanJetpack9Ghoul2(void)
{
    if (cg_g2Jetpack9Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack9Instance);
        cg_g2Jetpack9Instance = NULL;
    }
}

// 10. Clone Single Sand - normal exhaust.
void *cg_g2Jetpack10Instance = NULL;
#define JETPACK10_MODEL "models/weapons2/jetpack_clonespecialist_sand/model.glm"
void CG_InitJetpack10Ghoul2(void)
{
    if (cg_g2Jetpack10Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack10Instance, JETPACK10_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack10Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack10Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack10Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack10Instance, 0, "torso_rjet");
}
void CG_CleanJetpack10Ghoul2(void)
{
    if (cg_g2Jetpack10Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack10Instance);
        cg_g2Jetpack10Instance = NULL;
    }
}

// 11. Clone Trooper White - blue exhaust.
void *cg_g2Jetpack11Instance = NULL;
#define JETPACK11_MODEL "models/weapons2/jetpack_clonetrooper_white/model.glm"
void CG_InitJetpack11Ghoul2(void)
{
    if (cg_g2Jetpack11Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack11Instance, JETPACK11_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack11Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack11Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack11Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack11Instance, 0, "torso_rjet");
}
void CG_CleanJetpack11Ghoul2(void)
{
    if (cg_g2Jetpack11Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack11Instance);
        cg_g2Jetpack11Instance = NULL;
    }
}

// 12. Clone Trooper Metal - normal exhaust.
void *cg_g2Jetpack12Instance = NULL;
#define JETPACK12_MODEL "models/weapons2/jetpack_clonetrooper_metal/model.glm"
void CG_InitJetpack12Ghoul2(void)
{
    if (cg_g2Jetpack12Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack12Instance, JETPACK12_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack12Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack12Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack12Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack12Instance, 0, "torso_rjet");
}
void CG_CleanJetpack12Ghoul2(void)
{
    if (cg_g2Jetpack12Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack12Instance);
        cg_g2Jetpack12Instance = NULL;
    }
}

// 13. Dark Trooper White - normal exhaust.
void *cg_g2Jetpack13Instance = NULL;
#define JETPACK13_MODEL "models/weapons2/jetpack_darktrooper_white/model.glm"
void CG_InitJetpack13Ghoul2(void)
{
    if (cg_g2Jetpack13Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack13Instance, JETPACK13_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack13Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack13Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack13Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack13Instance, 0, "torso_rjet");
}
void CG_CleanJetpack13Ghoul2(void)
{
    if (cg_g2Jetpack13Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack13Instance);
        cg_g2Jetpack13Instance = NULL;
    }
}

// 14. Dark Trooper Metal - blue exhaust.
void *cg_g2Jetpack14Instance = NULL;
#define JETPACK14_MODEL "models/weapons2/jetpack_darktrooper_metal/model.glm"
void CG_InitJetpack14Ghoul2(void)
{
    if (cg_g2Jetpack14Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack14Instance, JETPACK14_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack14Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack14Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack14Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack14Instance, 0, "torso_rjet");
}
void CG_CleanJetpack14Ghoul2(void)
{
    if (cg_g2Jetpack14Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack14Instance);
        cg_g2Jetpack14Instance = NULL;
    }
}

// 15. Spacejet Metal - blue exhaust.
void *cg_g2Jetpack15Instance = NULL;
#define JETPACK15_MODEL "models/weapons2/jetpack_spacejet_metal/model.glm"
void CG_InitJetpack15Ghoul2(void)
{
    if (cg_g2Jetpack15Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack15Instance, JETPACK15_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack15Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack15Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack15Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack15Instance, 0, "torso_rjet");
}
void CG_CleanJetpack15Ghoul2(void)
{
    if (cg_g2Jetpack15Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack15Instance);
        cg_g2Jetpack15Instance = NULL;
    }
}

// 16. Spacejet Olive - normal exhaust.
void *cg_g2Jetpack16Instance = NULL;
#define JETPACK16_MODEL "models/weapons2/jetpack_spacejet_olive_khaki/model.glm"
void CG_InitJetpack16Ghoul2(void)
{
    if (cg_g2Jetpack16Instance) return;
    trap_G2API_InitGhoul2Model(&cg_g2Jetpack16Instance, JETPACK16_MODEL, 0, 0, 0, 0, 0);
    if (!cg_g2Jetpack16Instance) return;
    // Original Ghoul2 chest bolt (2) and individually registered jet bolts.
    trap_G2API_SetBoltInfo(cg_g2Jetpack16Instance, 0, 2);
    trap_G2API_AddBolt(cg_g2Jetpack16Instance, 0, "torso_ljet");
    trap_G2API_AddBolt(cg_g2Jetpack16Instance, 0, "torso_rjet");
}
void CG_CleanJetpack16Ghoul2(void)
{
    if (cg_g2Jetpack16Instance)
    {
        trap_G2API_CleanGhoul2Models(&cg_g2Jetpack16Instance);
        cg_g2Jetpack16Instance = NULL;
    }
}

// Explicit instance routing, the same way the original client selected the
// model-specific cg_g2JetpackNInstance before copying it to Ghoul2 index 3.
static void *CG_OBPJetpackInstance(int choice)
{
    switch (choice)
    {
    case 1: return cg_g2JetpackInstance;
    case 2: return cg_g2Jetpack2Instance;
    case 3: return cg_g2Jetpack3Instance;
    case 4: return cg_g2Jetpack4Instance;
    case 5: return cg_g2Jetpack5Instance;
    case 6: return cg_g2Jetpack6Instance;
    case 7: return cg_g2Jetpack7Instance;
    case 8: return cg_g2Jetpack8Instance;
    case 9: return cg_g2Jetpack9Instance;
    case 10: return cg_g2Jetpack10Instance;
    case 11: return cg_g2Jetpack11Instance;
    case 12: return cg_g2Jetpack12Instance;
    case 13: return cg_g2Jetpack13Instance;
    case 14: return cg_g2Jetpack14Instance;
    case 15: return cg_g2Jetpack15Instance;
    case 16: return cg_g2Jetpack16Instance;
    default: return NULL; // rocketboots do not attach any model
    }
}

/* R219: these FX emit down their NEGATIVE local X axis.  Work with the
 * actual direction of exhaust first, then negate it for the FX API.
 * Both Z-6 variants and the separate rocketboots keep their original path. */
typedef struct {
    vec3_t back, right;
    float scale;
    float rearPlane;
    vec3_t feet[2];
    qboolean gotFoot[2];
} obpJetpackFrame_t;

static float CG_OBPJetpackClamp(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static qboolean CG_OBPJetpackMatrix(centity_t *cent, int model, const char *name, mdxaBone_t *mat)
{
    const int bolt = trap_G2API_AddBolt(cent->ghoul2, model, name);
    if (bolt < 0) return qfalse;
    return trap_G2API_GetBoltMatrix(cent->ghoul2, model, bolt, mat,
        cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
}

static void CG_OBPJetpackFrame(centity_t *cent, obpJetpackFrame_t *frame)
{
    vec3_t angles, fwd, pelvis, delta;
    mdxaBone_t mat;
    int n;
    memset(frame, 0, sizeof(*frame));
    frame->scale = cent->modelScale[0] > 0.0f ? cent->modelScale[0] : 1.0f;
    VectorSet(angles, 0, cent->turAngles[YAW], 0);
    AngleVectors(angles, fwd, frame->right, NULL);
    VectorNegate(fwd, frame->back);
    // The rear plane uses the live, animated pelvis where present, not a
    // fixed world-space offset. This approximate clearance plane guides
    // direction, not unconditional relocation of a physical nozzle tag.
    frame->rearPlane = 9.0f * frame->scale + 3.5f;
    if (CG_OBPJetpackMatrix(cent, 0, "pelvis", &mat))
    {
        BG_GiveMeVectorFromMatrix(&mat, ORIGIN, pelvis);
        VectorSubtract(pelvis, cent->lerpOrigin, delta);
        frame->rearPlane += MAX(0.0f, DotProduct(delta, frame->back));
    }
    for (n = 0; n < 2; ++n)
    {
        if (CG_OBPJetpackMatrix(cent, 0, n ? "*r_leg_foot" : "*l_leg_foot", &mat) ||
            CG_OBPJetpackMatrix(cent, 0, n ? "*foot_rg" : "*foot_lg", &mat))
        {
            BG_GiveMeVectorFromMatrix(&mat, ORIGIN, frame->feet[n]);
            frame->gotFoot[n] = qtrue;
        }
    }
}

/* R221: keep the R220 height and clone separation fixes, but constrain
 * rear displacement to a small correction relative to each physical
 * nozzle tag. The estimated body clearance plane must never pull a flame
 * far away from its own model. Use mild directional clearance instead. */
static void CG_OBPJetpackClearNozzle(const obpJetpackFrame_t *frame, const vec3_t body,
    int nozzleCount, int cloneLane, vec3_t pos, vec3_t fxDir)
{
    vec3_t delta, jet;
    float rear, side, rearSlope, sideSlope, down, minSlope, rearOffset;
    int n;
    // Preserve R220's upward adjustment for the visible flame root.
    // R221 uses the original orange/blue effect assets without edits.
    pos[2] += 3.0f * frame->scale;
    if (cloneLane)
        VectorMA(pos, 2.25f * frame->scale * cloneLane, frame->right, pos);
    VectorSubtract(pos, body, delta);
    rear = DotProduct(delta, frame->back);
    side = DotProduct(delta, frame->right);
    // Limit horizontal movement to 1.25 scaled units from the tag,
    // even if the animated pelvis is unusually far behind the player.
    rearOffset = CG_OBPJetpackClamp(frame->rearPlane - rear, 0.0f, 1.25f * frame->scale);
    VectorMA(pos, rearOffset, frame->back, pos);
    rear += rearOffset;
    // Keep the flame nearly vertical near the nozzle. Only the actual
    // model axis or swept-back feet may call for additional aft cant.
    minSlope = CG_OBPJetpackClamp(0.12f - (rear - frame->rearPlane) * 0.035f, 0.0f, 0.12f);
    VectorNegate(fxDir, jet);
    VectorNormalize(jet);
    if (jet[2] > 0.0f) VectorNegate(jet, jet);
    down = MAX(0.5f, -jet[2]);
    rearSlope = CG_OBPJetpackClamp(DotProduct(jet, frame->back) / down, minSlope, 0.30f);
    sideSlope = CG_OBPJetpackClamp(DotProduct(jet, frame->right) / down, -0.15f, 0.15f);
    // Never steer a twin jet across the opposite nozzle or a single jet
    // sideways through the character. Preserve small outward tag cant.
    if (nozzleCount == 1) sideSlope = 0.0f;
    else if (cloneLane > 0) sideSlope = MAX(0.055f, sideSlope);
    else if (cloneLane < 0) sideSlope = MIN(-0.055f, sideSlope);
    else if (side >= 0.0f) sideSlope = MAX(0.0f, sideSlope);
    else sideSlope = MIN(0.0f, sideSlope);
    for (n = 0; n < 2; ++n)
    {
        if (frame->gotFoot[n])
        {
            float drop = pos[2] - frame->feet[n][2];
            float required;
            VectorSubtract(frame->feet[n], body, delta);
            // Feet well outside this jet's lateral lane need not affect it.
            if (fabsf(DotProduct(delta, frame->right) - side) > 10.0f * frame->scale + 4.0f)
                continue;
            if (drop > 4.0f * frame->scale)
            {
                required = (DotProduct(delta, frame->back) + 4.0f * frame->scale + 4.0f - rear) / drop;
                // Best feasible clearance without a strongly detached
                // looking plume. Do not trade attachment for an unlimited
                // aft offset or extreme angle on unusual character poses.
                rearSlope = MAX(rearSlope, CG_OBPJetpackClamp(required, 0.0f, 0.45f));
            }
        }
    }
    VectorSet(jet, 0, 0, -1.0f);
    VectorMA(jet, rearSlope, frame->back, jet);
    VectorMA(jet, sideSlope, frame->right, jet);
    VectorNormalize(jet);
    // No downward translation: the emitter stays at the corrected mouth.
    VectorNegate(jet, fxDir);
}

/* This is intentionally called AFTER CG_G2PlayerAngles and
 * CG_PlayerAnimation, so the Ghoul2 bolt is evaluated using the same
 * skeleton that will be rendered. Model selection is still done earlier. */
static void CG_OBPDrawCorrectedJetpack(centity_t *cent)
{
    int choice, n, nozzleCount, cloneLane[2] = {0, 0};
    qboolean blue, gotNozzle[2] = {qfalse, qfalse};
    vec3_t pos[2], dir[2], delta;
    fxHandle_t effect;
    obpJetpackFrame_t frame;
    if (!cent->ghoul2 || (cent->currentState.eFlags & EF_DEAD) ||
        !(cent->currentState.eFlags & EF_JETPACK_ACTIVE) ||
        (cent->currentState.eType == ET_NPC && cent->currentState.NPC_class == CLASS_VEHICLE) ||
        CG_CampaignPlayerJetpackChoice(cent->currentState.number) >= 0)
        return;
    choice = CG_VisibleJetpackChoice(cent);
    if (choice < 3 || choice > 16) return;
    if (!trap_G2API_HasGhoul2ModelOnIndex(&cent->ghoul2, 3)) return;
    nozzleCount = choice >= 7 && choice <= 10 ? 1 : 2;
    blue = (choice == 4 || choice == 7 || choice == 9 ||
            choice == 11 || choice == 14 || choice == 15) ? qtrue : qfalse;
    // Use the same unmodified original exhaust effects as the legacy path.
    effect = blue ? cgs.effects.mRocketJet : cgs.effects.mBobaJet;
    CG_OBPJetpackFrame(cent, &frame);
    for (n = 0; n < nozzleCount; ++n)
    {
        mdxaBone_t mat;
        if (!CG_OBPJetpackMatrix(cent, 3, n ? "torso_rjet" : "torso_ljet", &mat))
            continue;
        BG_GiveMeVectorFromMatrix(&mat, ORIGIN, pos[n]);
        BG_GiveMeVectorFromMatrix(&mat, (choice == 7 || choice == 8) ? POSITIVE_X : NEGATIVE_X, dir[n]);
        gotNozzle[n] = qtrue;
    }
    if (choice == 11 || choice == 12)
    {
        if (gotNozzle[0] && gotNozzle[1])
        {
            // Derive side from the pair, independent of the model's tag
            // naming convention. Coincident tags use opposite fixed lanes.
            VectorSubtract(pos[1], pos[0], delta);
            cloneLane[1] = DotProduct(delta, frame.right) >= 0.0f ? 1 : -1;
            cloneLane[0] = -cloneLane[1];
        }
        else
        {
            for (n = 0; n < nozzleCount; ++n)
            {
                if (!gotNozzle[n]) continue;
                VectorSubtract(pos[n], cent->lerpOrigin, delta);
                cloneLane[n] = DotProduct(delta, frame.right) >= 0.0f ? 1 : -1;
            }
        }
    }
    for (n = 0; n < nozzleCount; ++n)
    {
        if (!gotNozzle[n]) continue;
        CG_OBPJetpackClearNozzle(&frame, cent->lerpOrigin, nozzleCount, cloneLane[n], pos[n], dir[n]);
        // R222: the original blue HeadFlare starts at its emitter, while
        // the orange glow starts five units down the exhaust axis.
        // Lower only the restored blue root; keep R221's rear/lateral
        // position, direction and the original effect itself unchanged.
        if (blue) pos[n][2] -= 5.0f * frame.scale;
        if (effect)
            trap_FX_PlayEffectID(effect, pos[n], dir[n], -1, -1);
    }
    if (cent->currentState.eFlags & EF_JETPACK_FLAMING)
        trap_S_AddLoopingSound(cent->currentState.number, cent->lerpOrigin, vec3_origin,
            trap_S_RegisterSound("sound/effects/fire_lp"));
    trap_S_AddLoopingSound(cent->currentState.number, cent->lerpOrigin, vec3_origin,
        trap_S_RegisterSound("sound/boba/JETHOVER"));
}


#define RARMBIT			(1 << (G2_MODELPART_RARM-10))
#define RHANDBIT		(1 << (G2_MODELPART_RHAND-10))
#define WAISTBIT		(1 << (G2_MODELPART_WAIST-10))

#if 0
static void CG_VehicleHeatEffect( vec3_t org, centity_t *cent )
{
	refEntity_t ent;
	vec3_t ang;
	float scale;
	float vLen;
	float alpha;

	if (!cg_renderToTextureFX.integer)
	{
		return;
	}
	scale = 0.1f;

	alpha = 200.0f;

	memset( &ent, 0, sizeof( ent ) );

	VectorCopy( org, ent.origin );

	VectorSubtract(ent.origin, cg.refdef.vieworg, ent.axis[0]);
	vLen = VectorLength(ent.axis[0]);
	if (VectorNormalize(ent.axis[0]) <= 0.1f)
	{	// Entity is right on vieworg.  quit.
		return;
	}

	vectoangles(ent.axis[0], ang);
	AnglesToAxis(ang, ent.axis);

	//radius must be a power of 2, and is the actual captured texture size
	ent.radius = 32;

	VectorScale(ent.axis[0], scale, ent.axis[0]);
	VectorScale(ent.axis[1], scale, ent.axis[1]);
	VectorScale(ent.axis[2], -scale, ent.axis[2]);

	ent.hModel = cgs.media.halfShieldModel;
	ent.customShader = cgs.media.cloakedShader;

	//make it partially transparent so it blends with the background
	ent.renderfx = (RF_DISTORTION|RF_FORCE_ENT_ALPHA);
	ent.shaderRGBA[0] = 255.0f;
	ent.shaderRGBA[1] = 255.0f;
	ent.shaderRGBA[2] = 255.0f;
	ent.shaderRGBA[3] = alpha;

	trap_R_AddRefEntityToScene( &ent );
}
#endif

static int lastFlyBySound[MAX_GENTITIES] = {0};

// Deterministic vehicle speed estimate for MP: entityState.speed is often 0 for TR_INTERPOLATE vehicles.
static vec3_t s_vehLastOrigin[MAX_GENTITIES];
static int    s_vehLastTime[MAX_GENTITIES];
static float  s_vehLastSpeed[MAX_GENTITIES];

static float CG_VehicleSpeedEstimate( const centity_t *cent )
{
    const int entNum = cent->currentState.number;
    float sp = (float)cent->currentState.speed;

    // If the networked speed looks valid, use it.
    if ( sp > 1.0f )
    {
        // keep cache warm
        VectorCopy( cent->lerpOrigin, s_vehLastOrigin[entNum] );
        s_vehLastTime[entNum]  = cg.time;
        s_vehLastSpeed[entNum] = sp;
        return sp;
    }

    // Prefer predicted playerState velocity when we have it (local driver), but keep it simple:
    // fall back to frame-to-frame origin delta which works for TR_INTERPOLATE too.
    if ( s_vehLastTime[entNum] > 0 && cg.time > s_vehLastTime[entNum] )
    {
        vec3_t d;
        const float dt = (float)(cg.time - s_vehLastTime[entNum]) * 0.001f;
        if ( dt > 0.0f )
        {
            VectorSubtract( cent->lerpOrigin, s_vehLastOrigin[entNum], d );
            sp = VectorLength( d ) / dt;
        }
    }
    else
    {
        sp = 0.0f;
    }

    VectorCopy( cent->lerpOrigin, s_vehLastOrigin[entNum] );
    s_vehLastTime[entNum]  = cg.time;
    s_vehLastSpeed[entNum] = sp;

    return sp;
}

// Deterministic exhaust bolt lookup with fallback tag naming (some fighter models use 01, engine, thruster, etc).
static int CG_VehicleAddExhaustBolt( void *ghoul2, int modelIndex, int exhaustNum )
{
    char name[128];
    int bolt;

    Com_sprintf( name, sizeof(name), "*exhaust%i", exhaustNum );
    bolt = trap_G2API_AddBolt( ghoul2, modelIndex, name );
    if ( bolt != -1 ) return bolt;

    Com_sprintf( name, sizeof(name), "*exhaust%02i", exhaustNum );
    bolt = trap_G2API_AddBolt( ghoul2, modelIndex, name );
    if ( bolt != -1 ) return bolt;

    Com_sprintf( name, sizeof(name), "*engine%i", exhaustNum );
    bolt = trap_G2API_AddBolt( ghoul2, modelIndex, name );
    if ( bolt != -1 ) return bolt;

    Com_sprintf( name, sizeof(name), "*engine%02i", exhaustNum );
    bolt = trap_G2API_AddBolt( ghoul2, modelIndex, name );
    if ( bolt != -1 ) return bolt;

    Com_sprintf( name, sizeof(name), "*thruster%i", exhaustNum );
    bolt = trap_G2API_AddBolt( ghoul2, modelIndex, name );
    if ( bolt != -1 ) return bolt;

    Com_sprintf( name, sizeof(name), "*thruster%02i", exhaustNum );
    bolt = trap_G2API_AddBolt( ghoul2, modelIndex, name );
    if ( bolt != -1 ) return bolt;

    // For the first exhaust only, try non-numbered fallbacks.
    if ( exhaustNum == 1 )
    {
        bolt = trap_G2API_AddBolt( ghoul2, modelIndex, "*exhaust" );
        if ( bolt != -1 ) return bolt;

        bolt = trap_G2API_AddBolt( ghoul2, modelIndex, "*engine" );
        if ( bolt != -1 ) return bolt;

        bolt = trap_G2API_AddBolt( ghoul2, modelIndex, "*thruster" );
        if ( bolt != -1 ) return bolt;
    }

    // R109: the HH-87 model contains two additional *real* exhaust
    // attachment surfaces. These are not synthetic offsets, and this is
    // only a fallback after ordinary numbered/engine/thruster tags fail.
    if ( exhaustNum == 2 )
    {
        bolt = trap_G2API_AddBolt( ghoul2, modelIndex, "*aux_exhaust_left" );
        if ( bolt != -1 ) return bolt;
    }
    else if ( exhaustNum == 3 )
    {
        bolt = trap_G2API_AddBolt( ghoul2, modelIndex, "*aux_exhaust_right" );
        if ( bolt != -1 ) return bolt;
    }
    return -1;
}

//[VehicleEngineFXFix]
// Vehicle exhaust bolts can be missing if the clientside vehicle object is
// created before the Ghoul2 model is fully ready, or after a model reload.
// Retry bolt setup from the render/effects path so engine FX recover cleanly.
static qboolean CG_EnsureVehicleExhaustBolts( centity_t *cent )
{
	static int nextRetry[MAX_GENTITIES];
	int i;
	qboolean haveBolt = qfalse;

	if ( !cent || !cent->m_pVehicle || !cent->ghoul2 )
	{
		return qfalse;
	}

	if ( nextRetry[cent->currentState.number] > cg.time &&
         nextRetry[cent->currentState.number] <= cg.time + 1000 )
    {
        for ( i=0; i<MAX_VEHICLE_EXHAUSTS; i++ )
            if ( cent->m_pVehicle->m_iExhaustTag[i] >= 0 ) return qtrue;
        return qfalse;
    }
    nextRetry[cent->currentState.number] = cg.time + 1000;
	for ( i = 0; i < MAX_VEHICLE_EXHAUSTS; i++ )
	{
		if ( cent->m_pVehicle->m_iExhaustTag[i] != -1 )
		{
			haveBolt = qtrue;
			continue;
		}

		cent->m_pVehicle->m_iExhaustTag[i] = CG_VehicleAddExhaustBolt( cent->ghoul2, 0, i + 1 );
		if ( cent->m_pVehicle->m_iExhaustTag[i] != -1 )
		{
			haveBolt = qtrue;
		}
	}

	return haveBolt;
}
//[/VehicleEngineFXFix]

// Some mods/servers do not send "$vehName" as the model configstring for vehicle NPCs.
// In those cases the client never creates cent->m_pVehicle, which causes *all* vehicle FX
// (exhaust, trails, etc) to be skipped. Create a best-effort clientside vehicle object
// by inferring the vehicle type from the model name.
static void CG_EnsureVehicleClientObject( centity_t *cent )
{
	const char *cModelName;
	char modelName[MAX_QPATH];
	char *star;
	const char *vehType = NULL;
	int iVehIndex = VEHICLE_NONE;
	int i;

	if ( !cent || cent->m_pVehicle )
	{
		return;
	}
	if ( cent->currentState.eType != ET_NPC || cent->currentState.NPC_class != CLASS_VEHICLE )
	{
		return;
	}

	cModelName = CG_ConfigString( CS_MODELS + cent->currentState.modelindex );
	if ( !cModelName || !cModelName[0] )
	{
		return;
	}

	Q_strncpyz( modelName, cModelName, sizeof( modelName ) );

	// Strip appended skin if present ("...*skin").
	star = strchr( modelName, '*' );
	if ( star )
	{
		*star = '\0';
	}

	if ( modelName[0] == '$' )
	{
		vehType = &modelName[1];
		iVehIndex = BG_VehicleGetIndex( vehType );
	}
	else
	{
		// Try to infer the vehicle from the model path. Common case: "models/players/<veh>/model.glm".
		const char *players = strstr( modelName, "models/players/" );
		if ( players )
		{
			const char *folder = players + strlen( "models/players/" );
			const char *slash = strchr( folder, '/' );
			static char folderName[MAX_QPATH];
			if ( slash && slash > folder )
			{
				size_t n = (size_t)(slash - folder);
				if ( n >= sizeof( folderName ) )
				{
					n = sizeof( folderName ) - 1;
				}
				memcpy( folderName, folder, n );
				folderName[n] = '\0';
				vehType = folderName;
				iVehIndex = BG_VehicleGetIndex( vehType );
			}
		}

		// If BG_VehicleGetIndex failed (or model path isn't in that format), brute-force match.
		if ( iVehIndex == VEHICLE_NONE )
		{
			for ( i = 0; i < MAX_VEHICLES; i++ )
			{
				if ( g_vehicleInfo[i].model && g_vehicleInfo[i].model[0] )
				{
					// Match either exact string or a substring (folder name).
					if ( !Q_stricmp( g_vehicleInfo[i].model, modelName ) || strstr( modelName, g_vehicleInfo[i].model ) )
					{
						iVehIndex = i;
						break;
					}
				}
			}
		}
	}

	if ( iVehIndex < 0 || iVehIndex >= MAX_VEHICLES )
	{
		return;
	}
	if ( g_vehicleInfo[iVehIndex].type <= VH_NONE || g_vehicleInfo[iVehIndex].type >= VH_NUM_VEHICLES )
	{
		return;
	}

	// Create the vehicle object clientside.
	switch ( g_vehicleInfo[iVehIndex].type )
	{
		case VH_ANIMAL:
			G_CreateAnimalNPC( &cent->m_pVehicle, g_vehicleInfo[iVehIndex].name );
			break;
		case VH_SPEEDER:
			G_CreateSpeederNPC( &cent->m_pVehicle, g_vehicleInfo[iVehIndex].name );
			break;
		case VH_FIGHTER:
			G_CreateFighterNPC( &cent->m_pVehicle, g_vehicleInfo[iVehIndex].name );
			break;
		case VH_FLOATER:
			G_CreateFloaterNPC( &cent->m_pVehicle, iVehIndex );
			break;
		case VH_WALKER:
			G_CreateWalkerNPC( &cent->m_pVehicle, g_vehicleInfo[iVehIndex].name );
			break;
		default:
			break;
	}

	if ( !cent->m_pVehicle )
	{
		return;
	}

	cent->m_pVehicle->m_pParentEntity = (bgEntity_t *)cent;

	// Try to hook up orientation (used by some prediction hacks). Safe if cgSendPS entry exists.
	if ( cgSendPS[cent->currentState.number] )
	{
		cent->m_pVehicle->m_vOrientation = &cgSendPS[cent->currentState.number]->vehOrientation[0];
	}

	// Ensure exhaust bolts are set up if we already have a ghoul2 instance.
	for ( i = 0; i < MAX_VEHICLE_EXHAUSTS; i++ )
	{
		cent->m_pVehicle->m_iExhaustTag[i] = -1;
		if ( cent->ghoul2 )
		{
			cent->m_pVehicle->m_iExhaustTag[i] = CG_VehicleAddExhaustBolt( cent->ghoul2, 0, i + 1 );
		}
	}
	if ( cent->m_pVehicle->m_pVehicleInfo->type == VH_FLOATER )
	{
		for ( i = 0; i < MAX_VEHICLE_MUZZLES; i++ )
		{
			cent->m_pVehicle->m_iMuzzleTag[i] = cent->ghoul2
				? BG_VehicleMuzzleBolt( cent->ghoul2, VH_FLOATER, i ) : -1;
		}
	}
}

#define	FLYBYSOUNDTIME 2000
int	cg_lastHyperSpaceEffectTime = 0;
static qboolean CG_VehicleHasActivePilot( const centity_t *cent )
{
	int owner;

	if ( !cent )
	{
		return qfalse;
	}

	owner = cent->currentState.owner;
	if ( owner < 0 || owner >= MAX_GENTITIES || owner == ENTITYNUM_NONE ||
		 owner == cent->currentState.number )
	{
		return qfalse;
	}

	return ( cg_entities[owner].currentState.eType == ET_PLAYER ||
			 cg_entities[owner].currentState.eType == ET_NPC ) ? qtrue : qfalse;
}

CGAME_INLINE void CG_VehicleEffects(centity_t *cent)
{
	Vehicle_t *pVehNPC;
	qboolean hasPilot;

	if (cent->currentState.eType != ET_NPC ||
		cent->currentState.NPC_class != CLASS_VEHICLE)
	{
		return;
	}

	if ( !cent->m_pVehicle )
	{
		CG_EnsureVehicleClientObject( cent );
		if ( !cent->m_pVehicle )
		{
			return;
		}
	}

	pVehNPC = cent->m_pVehicle;
	hasPilot = CG_VehicleHasActivePilot( cent );
	// entityState_t::owner is the authoritative replicated pilot.  Explicitly
	// clear the client-side pointer after ejection so stale riders cannot keep
	// engine/thruster effects alive.
	if ( hasPilot )
	{
		pVehNPC->m_pPilot = (bgEntity_t *)&cg_entities[cent->currentState.owner];
	}
	else
	{
		pVehNPC->m_pPilot = NULL;
	}

	if ( !pVehNPC->m_pVehicleInfo )
	{
		return;
	}

	//[VehicleEngineFXFix]
	CG_EnsureVehicleExhaustBolts( cent );
	//[/VehicleEngineFXFix]

	if ( cent->currentState.clientNum == cg.predictedPlayerState.m_iVehicleNum//my vehicle
		&& (cent->currentState.eFlags2&EF2_HYPERSPACE) )//hyperspacing
	{//in hyperspace!
		if ( cg.predictedVehicleState.hyperSpaceTime
			&& (cg.time-cg.predictedVehicleState.hyperSpaceTime) < HYPERSPACE_TIME )
		{
			if ( !cg_lastHyperSpaceEffectTime
				|| (cg.time - cg_lastHyperSpaceEffectTime) > HYPERSPACE_TIME+500 )
			{//can't be from the last time we were in hyperspace, so play the effect!
				trap_FX_PlayBoltedEffectID( cgs.effects.mHyperspaceStars, cent->lerpOrigin, cent->ghoul2, 0, 
											cent->currentState.number, 0, 0, qtrue );
				cg_lastHyperSpaceEffectTime = cg.time;
			}
		}
	}

	//FLYBY sound
	if ( cent->currentState.clientNum != cg.predictedPlayerState.m_iVehicleNum
		&& (pVehNPC->m_pVehicleInfo->soundFlyBy||pVehNPC->m_pVehicleInfo->soundFlyBy2) )
	{//not my vehicle
		if ( cent->currentState.speed && cg.predictedPlayerState.speed+cent->currentState.speed > 500 )
		{//he's moving and between the two of us, we're moving fast
			vec3_t diff;
			VectorSubtract( cent->lerpOrigin, cg.predictedPlayerState.origin, diff );
			if ( VectorLength( diff ) < 2048 )
			{//close
				vec3_t	myFwd, theirFwd;
				AngleVectors( cg.predictedPlayerState.viewangles, myFwd, NULL, NULL );
				VectorScale( myFwd, cg.predictedPlayerState.speed, myFwd );
				AngleVectors( cent->lerpAngles, theirFwd, NULL, NULL );
				VectorScale( theirFwd, cent->currentState.speed, theirFwd );
				if ( lastFlyBySound[cent->currentState.clientNum]+FLYBYSOUNDTIME < cg.time )
				{//okay to do a flyby sound on this vehicle
					if ( DotProduct( myFwd, theirFwd ) < 500 )
					{
						int flyBySound = 0;
						if ( pVehNPC->m_pVehicleInfo->soundFlyBy && pVehNPC->m_pVehicleInfo->soundFlyBy2 )
						{
							flyBySound = Q_irand(0,1)?pVehNPC->m_pVehicleInfo->soundFlyBy:pVehNPC->m_pVehicleInfo->soundFlyBy2;
						}
						else if ( pVehNPC->m_pVehicleInfo->soundFlyBy  )
						{
							flyBySound = pVehNPC->m_pVehicleInfo->soundFlyBy;
						}
						else //if ( pVehNPC->m_pVehicleInfo->soundFlyBy2 )
						{
							flyBySound = pVehNPC->m_pVehicleInfo->soundFlyBy2;
						}
						trap_S_StartSound(NULL, cent->currentState.clientNum, CHAN_LESS_ATTEN, flyBySound );
						lastFlyBySound[cent->currentState.clientNum] = cg.time;
					}
				}
			}
		}
	}

	if ( hasPilot
		&& !cent->currentState.speed//was stopped
		&& cent->nextState.speed > 0//now moving forward
		&& cent->m_pVehicle->m_pVehicleInfo->soundEngineStart )
	{//engines rev up for the first time
		trap_S_StartSound(NULL, cent->currentState.clientNum, CHAN_LESS_ATTEN, cent->m_pVehicle->m_pVehicleInfo->soundEngineStart );
	}
	// Animals don't exude any effects...
	if ( pVehNPC->m_pVehicleInfo->type != VH_ANIMAL )
	{
		if ( pVehNPC->m_pVehicleInfo->surfDestruction && cent->ghoul2 )
		{
			int i;
			for ( i = 0; i < BG_NUM_TOGGLEABLE_SURFACES; ++i )
			{
				if ( bgToggleableSurfaceDebris[i] > 1 && (cent->currentState.surfacesOff & (1u << i)) )
					CG_CreateSurfaceDebris(cent, i, cgs.effects.mShipDestBurning, qfalse);
			}
		}

		if ( pVehNPC->m_iLastFXTime <= cg.time )
		{//until we attach it, we need to debounce this
			vec3_t	fwd, rt, up;
			vec3_t	flat;
			float	vehSpeed;
			float nextFXDelay = 50;
			VectorSet(flat, 0, cent->lerpAngles[1], cent->lerpAngles[2]);
			AngleVectors( flat, fwd, rt, up );
			qboolean engineActive;

			// Fighters use flight state rather than forward speed for their engine plume.
			// Boarding a landed ship must not light the exhaust merely because its idle
			// speed/interpolation changes.  Conversely, once airborne the engines stay
			// visibly lit even when the pilot is not holding acceleration.  A positive
			// vertical velocity covers the first takeoff frames while the ground contact
			// bit can still be present.
			if ( pVehNPC->m_pVehicleInfo->type == VH_FIGHTER )
			{
				const qboolean airborne =
					( cent->currentState.groundEntityNum == ENTITYNUM_NONE );
				const qboolean liftingOff =
					( !airborne && cent->currentState.pos.trDelta[2] > 1.0f );

				// Flight/wings-open state is also useful when predicted ground traces
				// lag behind a takeoff. No engine glow on parked, stationary craft.
				engineActive = ( airborne || liftingOff ) &&
                    ( hasPilot || CG_VehicleSpeedEstimate( cent ) > 1.0f );
			}
			else if ( !Q_stricmp(pVehNPC->m_pVehicleInfo->name, "mal40") )
			{
				nextFXDelay = 25;
				engineActive = hasPilot && (cent->currentState.eFlags2 & EF2_VEHICLE_DRIVE_INPUT);
				if ( hasPilot && !cg.demoPlayback && cent->currentState.owner == cg.clientNum &&
					cent->currentState.number == cg.predictedPlayerState.m_iVehicleNum )
				{
					usercmd_t cmd;
					if ( trap_GetUserCmd(trap_GetCurrentCmdNumber(), &cmd) )
						engineActive = cmd.forwardmove != 0 && !(cmd.buttons & BUTTON_TALK);
				}
			}
			else
			{
				// Ground vehicles retain the existing movement-driven effect rule.
				vehSpeed = CG_VehicleSpeedEstimate( cent );
				engineActive = hasPilot &&
					( cent->currentState.speed > 0 || vehSpeed > 1.0f );
			}

			if ( engineActive )
			{
				qboolean doExhaust;
				//do exhaust
				// R108: turbo must never extinguish a valid normal engine plume
				// just because this vehicle has no dedicated turbo effect.
				doExhaust = ( pVehNPC->m_pVehicleInfo->iExhaustFX != 0 ||
					pVehNPC->m_pVehicleInfo->iTurboFX != 0 );
				//[CloakingVehicles]
				//don't draw engine effects if the ship is cloaked
				if ( doExhaust && cent->ghoul2 && !(cent->currentState.powerups & (1 <<PW_CLOAKED)) )
				//if ( doExhaust && cent->ghoul2 )
				//[/CloakingVehicles]
				{
					int i;
					int fx;

					for ( i = 0; i < MAX_VEHICLE_EXHAUSTS; i++ )
					{
						if ( pVehNPC->m_iExhaustTag[i] == -1 )
						{
							// No valid emitter: never invent a world-space exhaust position.
							continue;
						}

						if ( (cent->currentState.brokenLimbs&(1<<SHIPSURF_DAMAGE_BACK_HEAVY)) )
						{//engine has taken heavy damage
							if ( !Q_irand( 0, 1 ) )
							{//50% chance of not drawing this engine glow this frame
								continue;
							}
						}
						else if ( (cent->currentState.brokenLimbs&(1<<SHIPSURF_DAMAGE_BACK_LIGHT)) )
						{//engine has taken light damage
							if ( !Q_irand( 0, 4 ) )
							{//20% chance of not drawing this engine glow this frame
								continue;
							}
						}

						if ( (cent->currentState.eFlags&EF_JETPACK_ACTIVE) //cheap way of telling us the vehicle is in "turbo" mode
							&& pVehNPC->m_pVehicleInfo->iTurboFX )//they have a valid turbo exhaust effect to play
						{
							fx = pVehNPC->m_pVehicleInfo->iTurboFX;
						}
						else
						{//play the normal one (also serves as safe turbo fallback)
							fx = pVehNPC->m_pVehicleInfo->iExhaustFX;
						}
						if ( !fx )
						{
							continue;
						}

						if (pVehNPC->m_pVehicleInfo->type == VH_FIGHTER)
						{
							trap_FX_PlayBoltedEffectID(fx, cent->lerpOrigin, cent->ghoul2, pVehNPC->m_iExhaustTag[i], 
														cent->currentState.number, 0, 0, qtrue);
						}
						else
						{ //fixme: bolt these too
							mdxaBone_t boltMatrix;
							vec3_t boltOrg, boltDir;

							if ( !trap_G2API_GetBoltMatrix(cent->ghoul2, 0, pVehNPC->m_iExhaustTag[i], &boltMatrix, flat,
								cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale) )
								continue;

							BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, boltOrg);
							VectorCopy(fwd, boltDir); //fixme?

							trap_FX_PlayEffectID( fx, boltOrg, boltDir, -1, -1 );
						}
					}
				}
				//=====================================================================
				//WING TRAIL FX
				//=====================================================================
				//do trail
				//FIXME: not in space!!!
				if ( pVehNPC->m_pVehicleInfo->iTrailFX != 0 && cent->ghoul2 )
				{
					int i;
					vec3_t boltOrg, boltDir;
					mdxaBone_t boltMatrix;
					vec3_t getBoltAngles;

					VectorCopy(cent->lerpAngles, getBoltAngles);
					if (pVehNPC->m_pVehicleInfo->type != VH_FIGHTER)
					{ //only fighters use pitch/roll in refent axis
                        getBoltAngles[PITCH] = getBoltAngles[ROLL] = 0.0f;
					}

					for ( i = 1; i < 5; i++ )
					{
						int trailBolt = trap_G2API_AddBolt(cent->ghoul2, 0, va("*trail%d",i) );
						if ( trailBolt == -1 )
						{
							// Without a trail attachment, use the first real engine.
							if ( i == 1 && pVehNPC->m_iExhaustTag[0] >= 0 )
								trap_FX_PlayBoltedEffectID(pVehNPC->m_pVehicleInfo->iTrailFX,
									cent->lerpOrigin, cent->ghoul2, pVehNPC->m_iExhaustTag[0],
									cent->currentState.number, 0, 0, qfalse);
							break;
						}

						if ( !trap_G2API_GetBoltMatrix(cent->ghoul2, 0, trailBolt, &boltMatrix, getBoltAngles,
							cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale) )
							continue;

						BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, boltOrg);
						VectorCopy(fwd, boltDir); //fixme?

						trap_FX_PlayEffectID( pVehNPC->m_pVehicleInfo->iTrailFX, boltOrg, boltDir, -1, -1 );
					}
				}
			}
			if ( cent->currentState.brokenLimbs )
			{
				int i;
				if ( !Q_irand( 0, 5 ) )
				{
					for ( i = SHIPSURF_FRONT; i <= SHIPSURF_LEFT; i++ )
					{
						if ( (cent->currentState.brokenLimbs&(1<<((i-SHIPSURF_FRONT)+SHIPSURF_DAMAGE_FRONT_HEAVY))) )
						{//heavy damage, do both effects
							if ( pVehNPC->m_pVehicleInfo->iInjureFX )
							{
								CG_CreateSurfaceSmoke( cent, i, pVehNPC->m_pVehicleInfo->iInjureFX );
							}
							if ( pVehNPC->m_pVehicleInfo->iDmgFX )
							{
								CG_CreateSurfaceSmoke( cent, i, pVehNPC->m_pVehicleInfo->iDmgFX );
							}
						}
						else if ( (cent->currentState.brokenLimbs&(1<<((i-SHIPSURF_FRONT)+SHIPSURF_DAMAGE_FRONT_LIGHT))) )
						{//only light damage
							if ( pVehNPC->m_pVehicleInfo->iInjureFX )
							{
								CG_CreateSurfaceSmoke( cent, i, pVehNPC->m_pVehicleInfo->iInjureFX );
							}
						}
					}
				}
			}
			/*
			if ( pVehNPC->m_iArmor <= 50 )
			{//FIXME: use as a proportion of max armor?
				VectorMA( cent->lerpOrigin, 64, fwd, org );
				VectorScale( fwd, -1, fwd );
				
				trap_FX_PlayEffectID( cgs.effects.mBlackSmoke, org, fwd, -1, -1 );
			}
			if ( pVehNPC->m_iArmor <= 0 )
			{//FIXME: should use something attached.. but want it to build up over time, so...
				if ( flrand( 0, cg.time - pVehNPC->m_iDieTime ) < 1000 )
				{//flaming!
					VectorMA( cent->lerpOrigin, flrand(-64, 64), fwd, org );
					VectorScale( fwd, -1, fwd );
					trap_FX_PlayEffectID( trap_FX_RegisterEffect("ships/fire"), org, fwd, -1, -1 );
					nextFXDelay = 50;
				}
			}
			*/
			pVehNPC->m_iLastFXTime = cg.time + nextFXDelay;
		}
	}
}

/*
===============
CG_Player
===============
*/
							   
int BG_EmplacedView(vec3_t baseAngles, vec3_t angles, float *newYaw, float constraint);
							 

float CG_RadiusForCent( centity_t *cent )
{
	if ( cent->currentState.eType == ET_NPC )
	{
		if (cent->currentState.NPC_class == CLASS_VEHICLE &&
			cent->m_pVehicle &&
			cent->m_pVehicle->m_pVehicleInfo->g2radius)
		{ //has override
			return cent->m_pVehicle->m_pVehicleInfo->g2radius;
		}
		else if ( cent->currentState.g2radius )
		{
			return cent->currentState.g2radius;
		}
	}
	else if ( cent->currentState.g2radius )
	{
		return cent->currentState.g2radius;
	}
	return 64.0f;
}

static float cg_vehThirdPersonAlpha = 1.0f;
extern vec3_t	cg_crosshairPos;
extern vec3_t	cameraCurLoc;
void CG_CheckThirdPersonAlpha( centity_t *cent, refEntity_t *legs )
{
	float alpha = 1.0f;		
	int	setFlags = 0;

	if ( cent->m_pVehicle )
	{//a vehicle 
		if ( cg.predictedPlayerState.m_iVehicleNum != cent->currentState.clientNum//not mine
			&& cent->m_pVehicle->m_pVehicleInfo
			&& cent->m_pVehicle->m_pVehicleInfo->cameraOverride
			&& cent->m_pVehicle->m_pVehicleInfo->cameraAlpha )//it has alpha
		{//make sure it's not using any alpha
			legs->renderfx |= RF_FORCE_ENT_ALPHA;
			legs->shaderRGBA[3] = 255;
			return;
		}
	}

	if ( !cg.renderingThirdPerson )
	{
		return;
	}

	if ( cg.predictedPlayerState.m_iVehicleNum )
	{//in a vehicle
		if ( cg.predictedPlayerState.m_iVehicleNum == cent->currentState.clientNum )
		{//this is my vehicle
			if ( cent->m_pVehicle
				&& cent->m_pVehicle->m_pVehicleInfo
				&& cent->m_pVehicle->m_pVehicleInfo->cameraOverride
				&& cent->m_pVehicle->m_pVehicleInfo->cameraAlpha )
			{//vehicle has auto third-person alpha on
				trace_t trace;
				vec3_t	dir2Crosshair, end;
			
																								 
	 
				VectorSubtract( cg_crosshairPos, cameraCurLoc, dir2Crosshair );
	  
				VectorNormalize( dir2Crosshair );
			
																																   
																																   
	 
				VectorMA( cameraCurLoc, cent->m_pVehicle->m_pVehicleInfo->cameraRange*2.0f, dir2Crosshair, end );
				CG_G2Trace( &trace, cameraCurLoc, vec3_origin, vec3_origin, end, ENTITYNUM_NONE, CONTENTS_BODY );
	  
				if ( trace.entityNum == cent->currentState.clientNum 
					|| trace.entityNum == cg.predictedPlayerState.clientNum)
				{//hit me or the vehicle I'm in
					cg_vehThirdPersonAlpha -= 0.1f*cg.frametime/50.0f;
					if ( cg_vehThirdPersonAlpha < cent->m_pVehicle->m_pVehicleInfo->cameraAlpha )
					{
						cg_vehThirdPersonAlpha = cent->m_pVehicle->m_pVehicleInfo->cameraAlpha;
					}
				}
				else
				{
					cg_vehThirdPersonAlpha += 0.1f*cg.frametime/50.0f;
					if ( cg_vehThirdPersonAlpha > 1.0f )
					{
						cg_vehThirdPersonAlpha = 1.0f;
					}
				}
				alpha = cg_vehThirdPersonAlpha;
			}
			else
			{//use the cvar
				//reset this
				cg_vehThirdPersonAlpha = 1.0f;
				//use the cvar
				alpha = cg_thirdPersonAlpha.value;
			
															  
	  
			}
		}
	}
	else if ( cg.predictedPlayerState.clientNum == cent->currentState.clientNum )
	{//it's me
		//reset this
		cg_vehThirdPersonAlpha = 1.0f;
		//use the cvar
		setFlags = RF_FORCE_ENT_ALPHA;
		alpha = cg_thirdPersonAlpha.value;
			
															
	  
	}
	
	if ( alpha < 1.0f )
	{
		legs->renderfx |= setFlags;
		legs->shaderRGBA[3] = (unsigned char)(alpha * 255.0f);
	}
}


//[TrueView]
/*
================
GetSelfLegAnimPoint

  Based On:  G_GetAnimPoint
================
*/
//Get the point in the leg animation and return a percentage of the current point in the anim between 0 and the total anim length (0.0f - 1.0f)
float GetSelfLegAnimPoint(void)
{
	//[BugFix2]
	return BG_GetLegsAnimPoint(&cg.predictedPlayerState, cg_entities[cg.predictedPlayerState.clientNum].localAnimIndex);
	
	/*
	int animindex = cg_entities[cg.predictedPlayerState.clientNum].localAnimIndex;
	float attackAnimLength = bgAllAnims[animindex].anims[cg.predictedPlayerState.legsAnim].numFrames * fabs(bgAllAnims[animindex].anims[cg.predictedPlayerState.legsAnim].frameLerp);
	float currentPoint = 0;
	//float animSpeedFactor = 1.0f;
	float animPercentage = 0;

	//currentPoint = cg.snap->ps.legsTimer;
	currentPoint = cg.predictedPlayerState.legsTimer;

	animPercentage = currentPoint/attackAnimLength;

	//Com_Printf("Leg Animation Float Percentage: %f\n", animPercentage);

	return animPercentage;
	*/
	//[/BugFix2]
}


/*
================
GetSelfTorsoAnimPoint

  Based On:  G_GetAnimPoint
================
*/
//Get the point in the torso animation and return a percentage of the current point in the anim between 0 and the total anim length (0.0f - 1.0f)
float GetSelfTorsoAnimPoint(void)
{
	//[BugFix2]
	return BG_GetTorsoAnimPoint(&cg.predictedPlayerState, cg_entities[cg.predictedPlayerState.clientNum].localAnimIndex);
	
	/*
	int animindex = cg_entities[cg.predictedPlayerState.clientNum].localAnimIndex;
	int speedDif = 0;
	float attackAnimLength = bgAllAnims[animindex].anims[cg.predictedPlayerState.torsoAnim].numFrames * fabs(bgAllAnims[animindex].anims[cg.predictedPlayerState.torsoAnim].frameLerp);
	float currentPoint = 0;
	float animSpeedFactor = 1.0f;
	float animPercentage = 0;

	//Be sure to scale by the proper anim speed just as if we were going to play the animation

	//[FatigueSys]
	BG_SaberStartTransAnim(cg.predictedPlayerState.clientNum, cg.predictedPlayerState.fd.saberAnimLevel, cg.predictedPlayerState.weapon, cg.predictedPlayerState.torsoAnim, &animSpeedFactor, cg.predictedPlayerState.brokenLimbs, cg_entities[cg.predictedPlayerState.clientNum].currentState.userInt3);
	//BG_SaberStartTransAnim(cg.predictedPlayerState.clientNum, cg.predictedPlayerState.fd.saberAnimLevel, cg.predictedPlayerState.weapon, cg.predictedPlayerState.torsoAnim, &animSpeedFactor, cg.predictedPlayerState.brokenLimbs);
	//[/FatigueSys]
	speedDif = attackAnimLength - (attackAnimLength * animSpeedFactor);
	attackAnimLength += speedDif;

	currentPoint = cg.predictedPlayerState.torsoTimer;

	animPercentage = currentPoint/attackAnimLength;

	//Com_Printf("Torso Animation Float Percentage: %f\n", animPercentage);

	return animPercentage;
	*/
	//[/BugFix2]
}


/*
===============
SmoothTrueView

  Purpose:  Uses the currently setup model-based First Person View to calculation the final viewangles.  Features the 
				following:
				1.  Simulates allowable eye movement by makes a deadzone around the inputed viewangles vs the desired
					viewangles of cg.refdef.viewangles
				2.  Prevents the sudden view flipping during moves where your camera is suppose to flip 360 on the pitch (x)
					pitch (x) axis. 
===============
*/

void SmoothTrueView(vec3_t eyeAngles)
{
	float LegAnimPoint = GetSelfLegAnimPoint();
	float TorsoAnimPoint = GetSelfTorsoAnimPoint();
	
	//counter
	int		i;

	//cg.refdef.viewangles in relation to eyeAngles
	float	AngDiff;

	qboolean	eyeRange = qtrue;
	qboolean	UseRefDef = qfalse;
	qboolean	DidSpecial = qfalse;

	//Debug messages
	//Com_Printf("eyeAngles: %f, %f, %f\n", eyeAngles[0], eyeAngles[1], eyeAngles[2]);
	//Com_Printf("cg.refdef.viewangles: %f, %f, %f\n", cg.refdef.viewangles[0], cg.refdef.viewangles[1], cg.refdef.viewangles[2]);
	


	//RAFIXME: See if I can find a link this to the prediction stuff.  I think the snap is of just the last gamestate snap 

	//Rolls
	if ( cg_trueroll.integer )
	{
		if ( ( (cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_LEFT )
			|| ( (cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_RIGHT )
			|| ( (cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_LEFT_STOP )
			|| ( (cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_RIGHT_STOP )
			|| ( (cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_LEFT_FLIP )
			|| ( (cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_RIGHT_FLIP )
			|| ( (cg.predictedPlayerState.legsAnim) == BOTH_WALL_FLIP_LEFT )
			|| ( (cg.predictedPlayerState.legsAnim) == BOTH_WALL_FLIP_RIGHT ) )
		{//Roll moves that look good with eye range
			eyeRange = qtrue;
			DidSpecial = qtrue;
		}
		else if ( cg_trueroll.integer == 1 )
		{//Use simple roll for the more complicated rolls
			if ( ( (cg.predictedPlayerState.legsAnim) == BOTH_FLIP_L ) 
				|| ( (cg.predictedPlayerState.legsAnim) == BOTH_ROLL_L ) ) 
			{//Left rolls
				VectorCopy( cg.refdef.viewangles, eyeAngles );
				eyeAngles[2] += AngleNormalize180( (360 * LegAnimPoint) );
				AngleNormalize180( eyeAngles[2] );
				eyeRange = qfalse;
				DidSpecial = qtrue;
			}
			else if( ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_R)
				|| ((cg.predictedPlayerState.legsAnim) == BOTH_ROLL_R) )
			{//Right rolls
				VectorCopy( cg.refdef.viewangles, eyeAngles );
				eyeAngles[2] += AngleNormalize180( ( 360 - (360 * LegAnimPoint) ) );
				AngleNormalize180( eyeAngles[2] );
				eyeRange = qfalse;
				DidSpecial = qtrue;
			}
		}
		else
		{//You're here because you're using cg_trueroll.integer == 2
			if ( ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_L)
				|| ((cg.predictedPlayerState.legsAnim) == BOTH_ROLL_L)
				|| ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_R)
				|| ((cg.predictedPlayerState.legsAnim) == BOTH_ROLL_R) )
			{//Roll animation, lock the eyemovement
				eyeRange = qfalse;
				DidSpecial = qtrue;
			}
		}
	}
	else if ( ((cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_LEFT)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_RIGHT)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_LEFT_STOP)
			|| ((cg.predictedPlayerState.legsAnim) ==	BOTH_WALL_RUN_RIGHT_STOP)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_LEFT_FLIP)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_WALL_RUN_RIGHT_FLIP)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_WALL_FLIP_LEFT)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_WALL_FLIP_RIGHT) 
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_L)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_ROLL_L)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_R)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_ROLL_R) )
	{//you don't want rolling so use cg.refdef.viewangles as the view
		UseRefDef = qtrue;
	}

	//Flips
	if( cg_trueflip.integer )
	{
		if( (cg.predictedPlayerState.legsAnim) == BOTH_WALL_FLIP_BACK1 )
		{//Flip moves that look good with the eyemovement locked
			eyeRange = qfalse;
			DidSpecial = qtrue;
		}
		else if ( cg_trueflip.integer == 1 )
		{//Use simple flip for the more complicated flips
			if ( cg.predictedPlayerState.legsAnim == BOTH_FLIP_F
				|| cg.predictedPlayerState.legsAnim == BOTH_ROLL_F )
			{//forward flips
				VectorCopy( cg.refdef.viewangles, eyeAngles );
				eyeAngles[0] += AngleNormalize180( 360 - (360 * LegAnimPoint) );
				AngleNormalize180( eyeAngles[0] );
				eyeRange = qfalse;
				DidSpecial = qtrue;
			}
			else if ( ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_B)
				|| ((cg.predictedPlayerState.legsAnim) == BOTH_ROLL_B)
				|| ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_BACK1) )
			{//back flips
				VectorCopy( cg.refdef.viewangles, eyeAngles );
				eyeAngles[0] += AngleNormalize180( (360 * LegAnimPoint) );
				AngleNormalize180( eyeAngles[0] );
				eyeRange = qfalse;
				DidSpecial = qtrue;
			}
		}
		else 
		{//You're here because you're using cg_trueflip.integer = 2
			if ( ( (cg.predictedPlayerState.legsAnim) == BOTH_FLIP_F )
				|| ( (cg.predictedPlayerState.legsAnim) == BOTH_ROLL_F )
				|| ( (cg.predictedPlayerState.legsAnim) == BOTH_FLIP_B )
				|| ( (cg.predictedPlayerState.legsAnim) == BOTH_ROLL_B )
				|| ( (cg.predictedPlayerState.legsAnim) == BOTH_FLIP_BACK1 ) )
			{//Flip animation and using cg_trueflip.integer = 2, lock the eyemovement
				eyeRange = qfalse;
				DidSpecial = qtrue;
			}
		}
	}
	else if ( ((cg.predictedPlayerState.legsAnim) == BOTH_WALL_FLIP_BACK1)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_F)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_ROLL_F)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_B)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_ROLL_B)
			|| ((cg.predictedPlayerState.legsAnim) == BOTH_FLIP_BACK1) )		
	{//you don't want flipping so use cg.refdef.viewangles as the view
		UseRefDef = qtrue;
	}



	if ( cg_truespin.integer )
	{
		if ( cg_truespin.integer == 1 )
		{//Do a simulated Spin for the more complicated spins
			if ( ((cg.predictedPlayerState.torsoAnim) == BOTH_T1_TL_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1__L_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1__L__R)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1_BL_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1_BL__R)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1_BL_TR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T2__L_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T2_BL_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T2_BL__R)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T3__L_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T3_BL_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T3_BL__R)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T4__L_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T4_BL_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T4_BL__R)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5_TL_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5__L_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5__L__R)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5_BL_BR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5_BL__R)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5_BL_TR)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_ATTACK_BACK)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_CROUCHATTACKBACK1)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_BUTTERFLY_LEFT)
				//This technically has 2 spins and seems to have been labeled wrong
				|| ((cg.predictedPlayerState.legsAnim) == BOTH_FJSS_TR_BL) )
			{//Left Spins
				VectorCopy( cg.refdef.viewangles, eyeAngles );
				eyeAngles[1] += AngleNormalize180( (360 - (360 * TorsoAnimPoint)) );
				AngleNormalize180( eyeAngles[1] );
				eyeRange = qfalse;
				DidSpecial = qtrue;
			}
			else if ( ((cg.predictedPlayerState.torsoAnim) == BOTH_T1_BR_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1__R__L)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1__R_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1_TR_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1_BR_TL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T1_BR__L)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T2_BR__L)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T2_BR_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T2__R_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T3_BR__L)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T3_BR_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T3__R_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T4_BR__L)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T4_BR_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T4__R_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5_BR_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5__R__L)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5__R_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5_TR_BL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5_BR_TL)
				|| ((cg.predictedPlayerState.torsoAnim) == BOTH_T5_BR__L)
				//This technically has 2 spins
				|| ((cg.predictedPlayerState.legsAnim) == BOTH_BUTTERFLY_RIGHT)
				//This technically has 2 spins and seems to have been labeled wrong
				|| ((cg.predictedPlayerState.legsAnim) == BOTH_FJSS_TL_BR) )
			{//Right Spins
				VectorCopy( cg.refdef.viewangles, eyeAngles );
				eyeAngles[1] += AngleNormalize180( (360 * TorsoAnimPoint) );
				AngleNormalize180( eyeAngles[1] );
				eyeRange = qfalse;
				DidSpecial = qtrue;
			}
		}
		else
		{//You're here because you're using cg_truespin.integer == 2 
			if ( BG_SpinningSaberAnim( (cg.predictedPlayerState.torsoAnim) )
				&& ((cg.predictedPlayerState.torsoAnim)  != BOTH_JUMPFLIPSLASHDOWN1)
				&& ((cg.predictedPlayerState.torsoAnim)  != BOTH_JUMPFLIPSTABDOWN) )
			{//Flip animation and using cg_trueflip.integer = 2, lock the eyemovement
				eyeRange = qfalse;
				DidSpecial = qtrue;
			}
		}
	}
	else if ( BG_SpinningSaberAnim( (cg.predictedPlayerState.torsoAnim) )
				&& ((cg.predictedPlayerState.torsoAnim)  != BOTH_JUMPFLIPSLASHDOWN1)
				&& ((cg.predictedPlayerState.torsoAnim)  != BOTH_JUMPFLIPSTABDOWN) )
	{//you don't want spinning so use cg.refdef.viewangles as the view
		UseRefDef = qtrue;
	}
	else if ( (cg.predictedPlayerState.legsAnim) == BOTH_JUMPATTACK6)
	{
		UseRefDef = qtrue;
	}

	//Prevent camera flicker while landing.
	if ( ((cg.predictedPlayerState.legsAnim)  == BOTH_LAND1)
		|| ((cg.predictedPlayerState.legsAnim)  == BOTH_LAND2)
		|| ((cg.predictedPlayerState.legsAnim)  == BOTH_LANDBACK1)
		|| ((cg.predictedPlayerState.legsAnim)  == BOTH_LANDLEFT1)
		|| ((cg.predictedPlayerState.legsAnim)  == BOTH_LANDRIGHT1) )
	{
		UseRefDef = qtrue;
	}

	//Prevent the camera flicker while switching to the saber.
	if ( ( (cg.predictedPlayerState.torsoAnim) ==	BOTH_STAND2TO1 )
		|| ( (cg.predictedPlayerState.torsoAnim) == BOTH_STAND1TO2 ) )
	{
		UseRefDef = qtrue;
	}

	//special camera view for blue backstab
	if ( (cg.predictedPlayerState.torsoAnim) == BOTH_A2_STABBACK1)
	{
		eyeRange = qfalse;
		DidSpecial = qtrue;
	}

	if ( (cg.predictedPlayerState.torsoAnim) == BOTH_JUMPFLIPSLASHDOWN1) 
	{
		eyeRange = qfalse;
		DidSpecial = qtrue;
	}


	if ( UseRefDef )
	{
		VectorCopy( cg.refdef.viewangles, eyeAngles );
	}
	else
	{
		//Movement Roll dampener
		if ( !DidSpecial )
		{
			if ( !cg_truemoveroll.integer )
			{
				eyeAngles[2] = cg.refdef.viewangles[2];
			}
			else if ( cg_truemoveroll.integer == 1 )
			{//dampen the movement leaning
				eyeAngles[2] *= .5;
			}
		}
	
		//eye movement
		if ( eyeRange )
		{//allow eye motion
			for (i = 0; i < 2; i++ )
			{
				int fov;
				if ( cg_truefov.integer )
				{
					fov = cg_truefov.value;
				}
				else
				{
					fov = cg_fov.value;
				}

				AngDiff = eyeAngles[i] - cg.refdef.viewangles[i];
	
				AngDiff = AngleNormalize180( AngDiff );
				if ( fabs( AngDiff ) > fov )
				{
					if ( AngDiff < 0 )
					{
						eyeAngles[i] += fov;
					}
					else
					{
						eyeAngles[i] -= fov;
					}
				}
				else
				{ 
					eyeAngles[i] = cg.refdef.viewangles[i];
				}
				AngleNormalize180( eyeAngles[i] );
			}
		}
	}
}
//[/TrueView]


//[VisualWeapons]
extern void *g2HolsterWeaponInstances[MAX_WEAPONS];
void *CG_G2HolsterWeaponInstance(centity_t *cent, int weapon, qboolean secondSaber);
void ApplyAxisRotation( vec3_t axis[3], int rotType, float value )
{//apply matrix rotation to this axis.
	//rotType = type of rotation (PITCH, YAW, ROLL)
	//value = size of rotation in degrees, no action if == 0
	vec3_t result[3];  //The resulting axis
	vec3_t rotation[3];  //rotation matrix
	int i, j; //multiplication counters

	if(value == 0)
	{//no rotation, just return.
		return;
	}

	//init rotation matrix
	switch(rotType)
	{
		case ROLL: //R_X
			rotation[0][0] = 1;
			rotation[0][1] = 0;
			rotation[0][2] = 0;

			rotation[1][0] = 0;
			rotation[1][1] = cos(value / 360 * (2 * M_PI));
			rotation[1][2] = -sin(value / 360 * (2 * M_PI));

			rotation[2][0] = 0;
			rotation[2][1] = sin(value / 360 * (2 * M_PI));
			rotation[2][2] = cos(value / 360 * (2 * M_PI));
			break;

		case PITCH: //R_Y
			rotation[0][0] = cos(value / 360 * (2 * M_PI));
			rotation[0][1] = 0;
			rotation[0][2] = sin(value / 360 * (2 * M_PI));

			rotation[1][0] = 0;
			rotation[1][1] = 1;
			rotation[1][2] = 0;

			rotation[2][0] = -sin(value / 360 * (2 * M_PI));
			rotation[2][1] = 0;
			rotation[2][2] = cos(value / 360 * (2 * M_PI));
			break;

		case YAW: //R_Z
			rotation[0][0] = cos(value / 360 * (2 * M_PI));
			rotation[0][1] = -sin(value / 360 * (2 * M_PI));
			rotation[0][2] = 0;

			rotation[1][0] = sin(value / 360 * (2 * M_PI));
			rotation[1][1] = cos(value / 360 * (2 * M_PI));
			rotation[1][2] = 0;

			rotation[2][0] = 0;
			rotation[2][1] = 0;
			rotation[2][2] = 1;
			break;

		default:
			CG_Printf("Error:  Bad rotType %i given to ApplyAxisRotation\n", rotType);
			break;
	};

	//apply rotation
	for( i=0; i < 3; i++ )
	{
		for ( j=0; j < 3; j++ )
		{
			result[i][j] = rotation[i][0]*axis[0][j] + rotation[i][1]*axis[1][j]
									 + rotation[i][2]*axis[2][j];
			/* post apply method
			result[i][j] = axis[i][0]*rotation[0][j] + axis[i][1]*rotation[1][j]
									 + axis[i][2]*rotation[2][j];
			*/
		}
	}

	//copy result
	AxisCopy(result, axis);

}


extern stringID_table_t holsterTypeTable[];

/* R147 dense-scene secondary actor LOD.  The player/NPC model and active
 * weapon always render; only expensive secondary attachments and distant
 * ground shadows are eligible for suppression in a mass battle. */
static qboolean CG_OBP_DenseActorSecondaryLOD( const centity_t *cent, float nearDist, float severeDist )
{
	int load;
	float distSq;
	float limit;
	if (!cent || !cg.snap || cent->currentState.number == cg.snap->ps.clientNum)
		return qfalse;
	load = cg.snap->numEntities;
	if (load < 400)
		return qfalse;
	distSq = DistanceSquared(cent->lerpOrigin, cg.refdef.vieworg);
	limit = load >= 1000 ? severeDist : (load >= 640 ? nearDist : nearDist * 1.6f);
	return distSq > limit * limit ? qtrue : qfalse;
}

void CG_HolsteredWeaponRender( centity_t *cent, clientInfo_t *ci, int holsterType ) 
{
	refEntity_t		ent;
	vec3_t			axis[3];
	vec3_t			boltOrg;
	mdxaBone_t		boltMatrix;
	vec3_t			PosOffset;
	vec3_t			AngOffset;
	qhandle_t		offsetBolt;
	int				weaponType;
	qboolean		secondWeap = qfalse;
	int				boneIndex;

	if (cent->currentState.number == cg.snap->ps.clientNum &&
		!cg.renderingThirdPerson && !cg_trueguns.integer && cg.snap->ps.weapon != WP_SABER)
	{//don't render when in first person and not in True View.
		return;
	}

	if (!cent->ghoul2)
	{//no ghoul2 instance on player
		return;
	}

	// Holstered weapons cost extra Ghoul2 bolt/model work but do not affect
	// combat readability.  Keep them nearby, suppress them at dense-scene range.
	if (CG_OBP_DenseActorSecondaryLOD(cent, 720.0f, 460.0f))
		return;

	//debugger override for editting the holster positions
	if(obp_holsterdebug.integer == holsterType)
	{//debug has been set for this holsterType, use the debug overrides
		boneIndex = obp_holsterdebug_boneindex.integer;
		if (sscanf(obp_holsterdebug_posoffset.string, "%f %f %f", &PosOffset[0], &PosOffset[1], &PosOffset[2]) != 3) {
			VectorClear(PosOffset); // fallback if sscanf fails
		}
		if (sscanf(obp_holsterdebug_angoffset.string, "%f %f %f", &AngOffset[0], &AngOffset[1], &AngOffset[2]) != 3) {
			VectorClear(AngOffset); // fallback if sscanf fails
		}
	}
	else
	{//use the model's loaded data for this holsterType
		boneIndex = ci->holsterData[holsterType].boneIndex;
		VectorCopy(ci->holsterData[holsterType].posOffset, PosOffset);
		VectorCopy(ci->holsterData[holsterType].angOffset, AngOffset);
	}

	if(boneIndex == HOLSTER_NONE)
	{//this weapon isn't set up to be rendered on this player model.
		return;
	}

	switch(holsterType)
	{
		case HLR_SINGLESABER_1:
			weaponType = WP_SABER;
			break;
		case HLR_SINGLESABER_2:
			weaponType = WP_SABER;
			secondWeap = qtrue;
			break;
		case HLR_STAFFSABER:
			weaponType = WP_SABER;
			break;
		case HLR_PISTOL_L:
		case HLR_PISTOL_R:
			weaponType = WP_BRYAR_PISTOL;
			break;
		case HLR_BLASTER_L:
		case HLR_BLASTER_R:
			weaponType = WP_BLASTER;
			break;
		case HLR_BRYARPISTOL_L:
		case HLR_BRYARPISTOL_R:
			weaponType = WP_BRYAR_OLD;
			break;
		case HLR_BOWCASTER:
			weaponType = WP_BOWCASTER;
			break;
		case HLR_ROCKET_LAUNCHER:
			weaponType = WP_ROCKET_LAUNCHER;
			break;
		case HLR_DEMP2:
			weaponType = WP_DEMP2;
			break;
		case HLR_CONCUSSION:
			weaponType = WP_CONCUSSION;
			break;
		case HLR_REPEATER:
			weaponType = WP_REPEATER;
			break;
		case HLR_FLECHETTE:
			weaponType = WP_FLECHETTE;
			break;
		case HLR_DISRUPTOR:
			weaponType = WP_DISRUPTOR;
			break;
		default:
			CG_Printf("Unknown weaponType for holsterType %i in CG_HolsteredWeaponRender.\n", holsterType);
			return;
			break;
	};

	//set offsetBolt
	switch(boneIndex)
	{
		case HOLSTER_UPPERBACK:	
			offsetBolt = 2;  //2 = jetpack tag position
			break;
		case HOLSTER_LOWERBACK:
		offsetBolt = ci->bolt_llumbar; //use lower lumbar bone
			break;
		case HOLSTER_LEFTHIP:
		offsetBolt = ci->bolt_lfemurYZ;  //use left hip bone
			break;
		case HOLSTER_RIGHTHIP:
			offsetBolt = ci->bolt_rfemurYZ; //use right hip bone
			break;
		default:
			CG_Printf("Unknown offsetBolt for boneIndex %i in CG_HolsteredWeaponRender.\n", boneIndex);
			return;
			break;
	};

	trap_G2API_GetBoltMatrix(cent->ghoul2, 0, offsetBolt, &boltMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
	BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, boltOrg);

	//find bolt rotation unit vectors
	BG_GiveMeVectorFromMatrix(&boltMatrix, POSITIVE_X, axis[0]);  //left/right	
	BG_GiveMeVectorFromMatrix(&boltMatrix, NEGATIVE_Z, axis[1]);  //fwd/back
	BG_GiveMeVectorFromMatrix(&boltMatrix, POSITIVE_Y, axis[2]);  //up/down?!
	
	memset( &ent, 0, sizeof( ent ) );

	//positional transitions
	VectorMA(boltOrg, PosOffset[0], axis[0], boltOrg);
	VectorMA(boltOrg, PosOffset[1], axis[1], boltOrg);
	VectorMA(boltOrg, PosOffset[2], axis[2], boltOrg);

	//rotational transitions
	//configure the initial rotational axis
	VectorCopy(axis[1], ent.axis[0]);
	VectorScale(axis[0], -1, ent.axis[1]); //reversed since this is a right hand rule system.
	VectorCopy(axis[2], ent.axis[2]);

	//debug/config rotation statement.

	ApplyAxisRotation(ent.axis, PITCH, AngOffset[PITCH]);
	ApplyAxisRotation(ent.axis, YAW, AngOffset[YAW]);
	ApplyAxisRotation(ent.axis, ROLL, AngOffset[ROLL]);

	VectorCopy(boltOrg, ent.origin);
	//AnglesToAxis( angles, ent.axis );

	//attach the ghoul2 weapon instance to the render entity.
	ent.ghoul2 = CG_G2HolsterWeaponInstance(cent, weaponType, secondWeap);
	if(cent->currentState.powerups & (1 << PW_CLOAKED))
		ent.customShader = cgs.media.cloakedShader;

	trap_R_AddRefEntityToScene( &ent );
		//attach the ghoul2 weapon instance to the render entity.
					
}


//Defines for the ghoul2 model indexes
#define		G2MODEL_SABER_HOLSTERED			4
#define		G2MODEL_SABER2_HOLSTERED		5
#define		G2MODEL_STAFF_HOLSTERED			6
#define		G2MODEL_BLASTER_HOLSTERED		7
#define		G2MODEL_BLASTER2_HOLSTERED		8
#define		G2MODEL_LAUNCHER_HOLSTERED		9
#define		G2MODEL_GOLAN_HOLSTERED			10




static qboolean CG_BoltHolsteredWeaponModel( centity_t *cent, int weapon, qboolean secondWeap, int modelIndex, qhandle_t holsterBolt, int *holsteredWeapon )
{
	if (!cent || !cent->ghoul2 || !holsteredWeapon || holsterBolt == -1)
	{
		return qfalse;
	}

	if (*holsteredWeapon != weapon)
	{
		if (*holsteredWeapon != 0)
		{
			if (trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), modelIndex))
			{
				trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), modelIndex);
			}
			*holsteredWeapon = 0;
		}

		trap_G2API_CopySpecificGhoul2Model(CG_G2HolsterWeaponInstance(cent, weapon, secondWeap), 0, cent->ghoul2, modelIndex);
		trap_G2API_SetBoltInfo(cent->ghoul2, modelIndex, holsterBolt);
		*holsteredWeapon = weapon;
	}

	return qtrue;
}

static int CG_HolsterSkillLevelFromForceInfo( const char *forceInfo, int skill )
{
	int index;
	char levelChar;

	if (!forceInfo || skill < 0 || skill >= NUM_SKILLS)
	{
		return FORCE_LEVEL_0;
	}

	index = NUM_FORCE_POWERS + skill + 4;
	if (index < 0 || index >= (int)strlen(forceInfo))
	{
		return FORCE_LEVEL_0;
	}

	levelChar = forceInfo[index];
	if (levelChar < '0' || levelChar > '3')
	{
		return FORCE_LEVEL_0;
	}

	return levelChar - '0';
}

static qboolean CG_ShouldDualHolsterWeapon( const centity_t *cent, const clientInfo_t *ci, int weapon )
{
	int clientNum = -1;

	if (!cent || !ci || !ci->infoValid)
	{
		return qfalse;
	}

	if (cent->currentState.eType == ET_NPC)
	{
		// NPCs do not receive the per-client dual weapon configstring.
		// Keep the old skill-based fallback for NPC/clientInfo data.
		switch (weapon)
		{
		case WP_BRYAR_PISTOL:
			return (CG_HolsterSkillLevelFromForceInfo(ci->forcePowers, SK_PISTOL) >= FORCE_LEVEL_3) ? qtrue : qfalse;
		case WP_BRYAR_OLD:
			return (CG_HolsterSkillLevelFromForceInfo(ci->forcePowers, SK_OLD) >= FORCE_LEVEL_3) ? qtrue : qfalse;
		default:
			return qfalse;
		}
	}

	clientNum = cent->currentState.number;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return qfalse;
	}

	return CG_DualWeaponEnabledForClientWeapon(clientNum, weapon);
}

void CG_VisualWeaponsUpdate( centity_t *cent, clientInfo_t *ci )
{//renders holstered weapons on players.
	//flag to indicate that 
	//used to make sure that 
	qboolean backInUse = CG_VisibleJetpackChoice(cent) > 0 ? qtrue : qfalse;  
	int rightHipInUse = 0; //the weapon currently holstered on the right hip.
	int leftHipInUse = 0;
	int weapInv;
	qboolean dualBryarHolster = qfalse;
	qboolean dualOldHolster = qfalse;

	if(cg.snap && cg.snap->ps.clientNum == cent->currentState.number)
	{//this cent is the client, use playerstate data
		if(obp_holsteredweapons.integer < 1)
		{//no holstered weapon rendering
			return;
		}

		weapInv = cg.snap->ps.stats[STAT_WEAPONS];
	}
	else
	{//use event generated data.  Note that this data won't be updated if not all of the clients have the OBP client plugin.
		if(obp_holsteredweapons.integer < 2)
		{//no rendering holstered weapons on other players.
			return;
		}
		else if(CG_IsMindTricked(cent->currentState.trickedentindex, cg.predictedPlayerState.clientNum))
		{//this player has mind tricked the client, don't render weapons on this dude.
			return;
		}

		weapInv = cent->weapons;
	}

	dualBryarHolster = ((weapInv & (1 << WP_BRYAR_PISTOL))
		&& cent->currentState.weapon != WP_BRYAR_PISTOL
		&& CG_ShouldDualHolsterWeapon(cent, ci, WP_BRYAR_PISTOL)) ? qtrue : qfalse;
	dualOldHolster = (!dualBryarHolster
		&& (weapInv & (1 << WP_BRYAR_OLD))
		&& cent->currentState.weapon != WP_BRYAR_OLD
		&& CG_ShouldDualHolsterWeapon(cent, ci, WP_BRYAR_OLD)) ? qtrue : qfalse;

	if (cent->ghoul2 && 
	(cent->currentState.eType != ET_NPC 
	|| (cent->currentState.NPC_class != CLASS_VEHICLE 
	&& cent->currentState.NPC_class != CLASS_REMOTE
	&& cent->currentState.NPC_class != CLASS_SEEKER)) //don't add weapon models to NPCs that have no bolt for them!
		&& !(cent->currentState.eFlags & EF_DEAD)	//dead players don't have holstered weapons.
		&& !cent->torsoBolt 
		&& cg.snap )
	{//this player can have holstered weapons
		//sabers
		if(weapInv & (1 << WP_SABER))
		{//have saber in inventory
			if(cent->currentState.weapon != WP_SABER)
			{//saber is holstered. render as nessicary.
				if(!(ci->saber[0].saberFlags & SFL_TWO_HANDED))
				{//using single saber(s)
					if(cent->currentState.saberEntityNum && !cent->currentState.saberInFlight)
					{//only have holstered saber if we current have our saber in our posession.
						if( ci->holster_saber != -1 )
						{//have specialized holster surface tag for single sabers
							if(!ci->saber_holstered)
							{//we haven't bolted the saber to the model yet. Do it now.
								trap_G2API_CopySpecificGhoul2Model(CG_G2WeaponInstance(cent, WP_SABER), 0, 
									cent->ghoul2, G2MODEL_SABER_HOLSTERED);
								trap_G2API_SetBoltInfo(cent->ghoul2, G2MODEL_SABER_HOLSTERED, ci->holster_saber);
								ci->saber_holstered = qtrue;
							}
						}
						else
						{//use offset method
							CG_HolsteredWeaponRender(cent, ci, HLR_SINGLESABER_1);
						}
					}

					//secondary saber
					if(ci->saber[1].model[0] && ci->ghoul2Weapons[1])
					{//have a second saber
						if( ci->holster_saber2 != -1 )
						{//use specialized bolt.
							trap_G2API_CopySpecificGhoul2Model(ci->ghoul2Weapons[1], 0, cent->ghoul2, 
								G2MODEL_SABER2_HOLSTERED);
							trap_G2API_SetBoltInfo(cent->ghoul2, G2MODEL_SABER2_HOLSTERED, ci->holster_saber2);
							ci->saber2_holstered = qtrue;
						}
						else
						{//use offset method
							CG_HolsteredWeaponRender(cent, ci, HLR_SINGLESABER_2);
						}
					}
				}
				else
				{//using staff saber
					if(cent->currentState.saberEntityNum && !cent->currentState.saberInFlight)
					{//only have holstered saber if we current have our saber in our posession.
						if(!backInUse)
						{//only use if you're not wearing a jetpack.
							if( ci->holster_staff != -1 )
							{//have specialized holster surface tag for single sabers
								if(!ci->saber_holstered)
								{//we haven't bolted the saber to the model yet. Do it now.
									trap_G2API_CopySpecificGhoul2Model(CG_G2WeaponInstance(cent, WP_SABER), 0, 
										cent->ghoul2, G2MODEL_STAFF_HOLSTERED);
									trap_G2API_SetBoltInfo(cent->ghoul2, G2MODEL_STAFF_HOLSTERED, ci->holster_staff);
									ci->staff_holstered = qtrue;
								}
							}
							else
							{//use offset method
								CG_HolsteredWeaponRender(cent, ci, HLR_STAFFSABER);
							}
							//let the system know that we're using the back holster position at the moment.
							backInUse = qtrue;
						}
					}
				}
			}
			else
			{//sabers in use, remove models from bolts if being used.
				if(ci->holster_saber)
				{//single saber in use and is bolted, remove
					if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_SABER_HOLSTERED))
					{
						trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_SABER_HOLSTERED);
					}
					ci->saber_holstered = qfalse;
				}

				if(ci->staff_holstered)
				{//staff saber in use and is bolted, remove
					if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_STAFF_HOLSTERED))
					{
						trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_STAFF_HOLSTERED);
					}
					ci->staff_holstered = qfalse;
				}

				if( ci->saber2_holstered )
				{//second saber in use and is bolted, remove.
					if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_SABER2_HOLSTERED))
					{
						trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_SABER2_HOLSTERED);
					}
					ci->saber2_holstered = qfalse;
				}
			}
		}
		else 
		{//don't have any sabers, remove them from bolts if we have them.
			if(ci->holster_saber)
			{//single saber in use and is bolted, remove
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_SABER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_SABER_HOLSTERED);
				}
				ci->saber_holstered = qfalse;
			}

			if(ci->staff_holstered)
			{//staff saber in use and is bolted, remove
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_STAFF_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_STAFF_HOLSTERED);
				}
				ci->staff_holstered = qfalse;
			}

			if( ci->saber2_holstered )
			{//second saber in use and is bolted, remove.
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_SABER2_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_SABER2_HOLSTERED);
				}
				ci->saber2_holstered = qfalse;
			}
		}

		//Handle Blaster Holster on right hip
		if( !(weapInv & (1 << WP_BLASTER))  //don't have blaster 
			|| cent->currentState.weapon == WP_BLASTER  //or are currently using blaster
			|| dualBryarHolster || dualOldHolster) //or dual pistols need both hip holsters
		{//don't need holstered blaster rendered
			if(ci->holster_blaster != -1 && ci->blaster_holstered == WP_BLASTER)
			{
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_BLASTER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_BLASTER_HOLSTERED);
				}
				ci->blaster_holstered = 0;
			}
		}
		else
		{//need holstered blaster to be rendered
			if(ci->holster_blaster != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_BLASTER, qfalse, G2MODEL_BLASTER_HOLSTERED, ci->holster_blaster, &ci->blaster_holstered);
			}
			else
			{//manually render the blaster
				CG_HolsteredWeaponRender(cent, ci, HLR_BLASTER_R);
			}
			rightHipInUse = WP_BLASTER;
		}

		//handle rendering WP_BRYAR_PISTOL on right hip holster
		if(rightHipInUse //hip in use already
			|| !(weapInv & (1 << WP_BRYAR_PISTOL)) //don't have the WP_BRYAR_PISTOL
			|| cent->currentState.weapon == WP_BRYAR_PISTOL) //currently using WP_BRYAR_PISTOL
		{//don't render WP_BRYAR_PISTOL on right hip.
			if(ci->holster_blaster != -1 && ci->blaster_holstered == WP_BRYAR_PISTOL)
			{
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_BLASTER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_BLASTER_HOLSTERED);
				}
				ci->blaster_holstered = 0;
			}
		}
		else
		{//render WP_BRYAR_PISTOL on right hip
			if(ci->holster_blaster != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_BRYAR_PISTOL, qfalse, G2MODEL_BLASTER_HOLSTERED, ci->holster_blaster, &ci->blaster_holstered);
			}
			else
			{//manually render the pistol
				CG_HolsteredWeaponRender(cent, ci, HLR_PISTOL_R);
			}
			rightHipInUse = WP_BRYAR_PISTOL;
		}

		//handle old school pistol
		if(rightHipInUse //hip in use already
			|| !(weapInv & (1 << WP_BRYAR_OLD)) //don't have the WP_BRYAR_OLD
			|| cent->currentState.weapon == WP_BRYAR_OLD) //currently using WP_BRYAR_OLD
		{//don't render WP_BRYAR_OLD on right hip.
			if(ci->holster_blaster != -1 && ci->blaster_holstered == WP_BRYAR_OLD)
			{
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_BLASTER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_BLASTER_HOLSTERED);
				}
				ci->blaster_holstered = 0;
			}
		}
		else
		{//render WP_BRYAR_OLD on right hip
			if(ci->holster_blaster != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_BRYAR_OLD, qfalse, G2MODEL_BLASTER_HOLSTERED, ci->holster_blaster, &ci->blaster_holstered);
			}
			else
			{//manually render the pistol
				CG_HolsteredWeaponRender(cent, ci, HLR_BRYARPISTOL_R);
			}
			rightHipInUse = WP_BRYAR_OLD;
		}


		/*============================
		 * Start Left Hip Holster code
		 *============================
		 */
		//Handle Blaster Holster on left hip
		if( !(weapInv & (1 << WP_BLASTER))  //don't have blaster 
			|| cent->currentState.weapon == WP_BLASTER  //or are currently using blaster
			|| rightHipInUse == WP_BLASTER  //or the blaster is already on the right hip.
			|| dualBryarHolster || dualOldHolster)  //or dual pistols need both hip holsters. 

		{//don't need holstered blaster on left hip rendered
			if(ci->holster_blaster2 != -1 && ci->blaster2_holstered == WP_BLASTER)
			{//remove bolted holster instance.
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_BLASTER2_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_BLASTER2_HOLSTERED);
				}
				ci->blaster2_holstered = 0;
			}
		}
		else
		{//need holstered blaster to be rendered
			if(ci->holster_blaster2 != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_BLASTER, qtrue, G2MODEL_BLASTER2_HOLSTERED, ci->holster_blaster2, &ci->blaster2_holstered);
			}
			else
			{//manually render the blaster
				CG_HolsteredWeaponRender(cent, ci, HLR_BLASTER_L);
			}
			leftHipInUse = WP_BLASTER;
		}

		//Handle pistol Holster on left hip
		if( leftHipInUse
			|| !(weapInv & (1 << WP_BRYAR_PISTOL))  //don't have pistol 
			|| cent->currentState.weapon == WP_BRYAR_PISTOL  //or are currently using pistol
			|| (rightHipInUse == WP_BRYAR_PISTOL && !dualBryarHolster))  //or the pistol is already on the right hip and is not dual-holstered. 
		{//don't need holstered pistol on left hip rendered
			if(ci->holster_blaster2 != -1 && ci->blaster2_holstered == WP_BRYAR_PISTOL)
			{//remove bolted holster instance.
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_BLASTER2_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_BLASTER2_HOLSTERED);
				}
				ci->blaster2_holstered = 0;
			}
		}
		else
		{//need holstered pistol to be rendered
			if(ci->holster_blaster2 != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_BRYAR_PISTOL, qtrue, G2MODEL_BLASTER2_HOLSTERED, ci->holster_blaster2, &ci->blaster2_holstered);
			}
			else
			{//manually render the pistol
				CG_HolsteredWeaponRender(cent, ci, HLR_PISTOL_L);
			}
			leftHipInUse = WP_BRYAR_PISTOL;
		}

		//Handle pistol Holster on left hip
		if( leftHipInUse
			|| !(weapInv & (1 << WP_BRYAR_OLD))  //don't have pistol 
			|| cent->currentState.weapon == WP_BRYAR_OLD  //or are currently using pistol
			|| (rightHipInUse == WP_BRYAR_OLD && !dualOldHolster))  //or the pistol is already on the right hip and is not dual-holstered. 
		{//don't need holstered pistol on left hip rendered
			if(ci->holster_blaster2 != -1 && ci->blaster2_holstered == WP_BRYAR_OLD)
			{//remove bolted holster instance.
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_BLASTER2_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_BLASTER2_HOLSTERED);
				}
				ci->blaster2_holstered = 0;
			}
		}
		else
		{//need holstered pistol to be rendered
			if(ci->holster_blaster2 != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_BRYAR_OLD, qtrue, G2MODEL_BLASTER2_HOLSTERED, ci->holster_blaster2, &ci->blaster2_holstered);
			}
			else
			{//manually render the pistol
				CG_HolsteredWeaponRender(cent, ci, HLR_BRYARPISTOL_L);
			}
			leftHipInUse = WP_BRYAR_OLD;
		}
		
		/*============================
		 * End Left Hip Holster code
		 *============================
		 */

		/*============================
		 * Start Back Gun Holster code
		 *============================
		 */

		//Golan Rocket Launcher
		if( weapInv & (1 << WP_ROCKET_LAUNCHER) )
		{//have launcher
			if(cent->currentState.weapon != WP_ROCKET_LAUNCHER && !backInUse )
			{//need to render holstered rocket launcher
				if( ci->holster_golan != -1 && !ci->golan_holstered)
				{//we have a valid holster bolt for this weapon and we haven't bolted
					trap_G2API_CopySpecificGhoul2Model(CG_G2HolsterWeaponInstance(cent, WP_ROCKET_LAUNCHER, qfalse), 0, cent->ghoul2, G2MODEL_GOLAN_HOLSTERED);
					trap_G2API_SetBoltInfo(cent->ghoul2, G2MODEL_GOLAN_HOLSTERED, ci->holster_golan);
					ci->golan_holstered = qtrue;
				}
				else
				{//manual offset method
					CG_HolsteredWeaponRender(cent, ci, HLR_ROCKET_LAUNCHER);
				}
				backInUse = qtrue;
			}
			else if(ci->golan_holstered)
			{//remove holstered instace if exists.
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_GOLAN_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_GOLAN_HOLSTERED);
				}
				ci->golan_holstered = qfalse;
			}
		}
		else if(ci->golan_holstered)
		{//remove holstered instace if exists.
			if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_GOLAN_HOLSTERED))
			{
				trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_GOLAN_HOLSTERED);
			}
			ci->golan_holstered = qfalse;
		}

		//handle concussion on back
		if(backInUse //back in use already
			|| !(weapInv & (1 << WP_CONCUSSION)) //don't have the concussion
			|| cent->currentState.weapon == WP_CONCUSSION) //currently using concussion
		{//don't render weapon on back
			if(ci->holster_launcher != -1 && ci->launcher_holstered == WP_CONCUSSION)
			{
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED);
				}
				ci->launcher_holstered = 0;
			}
		}
		else
		{//render concussion on right hip
			if(ci->holster_launcher != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_CONCUSSION, qfalse, G2MODEL_LAUNCHER_HOLSTERED, ci->holster_launcher, &ci->launcher_holstered);
			}
			else
			{//manually render the blaster
				CG_HolsteredWeaponRender(cent, ci, HLR_CONCUSSION);
			}
			backInUse = qtrue;
		}

		//handle repeater on back
		if(backInUse //back in use already
			|| !(weapInv & (1 << WP_REPEATER)) //don't have weapon
			|| cent->currentState.weapon == WP_REPEATER) //currently using weapon
		{//don't render weapon on back
			if(ci->holster_launcher != -1 && ci->launcher_holstered == WP_REPEATER)
			{
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED);
				}
				ci->launcher_holstered = 0;
			}
		}
		else
		{//render weapon on back
			if(ci->holster_launcher != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_REPEATER, qfalse, G2MODEL_LAUNCHER_HOLSTERED, ci->holster_launcher, &ci->launcher_holstered);
			}
			else
			{//manually render the weapon
				CG_HolsteredWeaponRender(cent, ci, HLR_REPEATER);
			}
			backInUse = qtrue;
		}

		//handle flechette on back
		if(backInUse //back in use already
			|| !(weapInv & (1 << WP_FLECHETTE)) //don't have weapon
			|| cent->currentState.weapon == WP_FLECHETTE) //currently using weapon
		{//don't render weapon on back
			if(ci->holster_launcher != -1 && ci->launcher_holstered == WP_FLECHETTE)
			{
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED);
				}
				ci->launcher_holstered = 0;
			}
		}
		else
		{//render weapon on back
			if(ci->holster_launcher != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_FLECHETTE, qfalse, G2MODEL_LAUNCHER_HOLSTERED, ci->holster_launcher, &ci->launcher_holstered);
			}
			else
			{//manually render the weapon
				CG_HolsteredWeaponRender(cent, ci, HLR_FLECHETTE);
			}
			backInUse = qtrue;
		}

		//handle disruptor on back
		if(backInUse //back in use already
			|| !(weapInv & (1 << WP_DISRUPTOR)) //don't have weapon
			|| cent->currentState.weapon == WP_DISRUPTOR) //currently using weapon
		{//don't render weapon on back
			if(ci->holster_launcher != -1 && ci->launcher_holstered == WP_DISRUPTOR)
			{
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED);
				}
				ci->launcher_holstered = 0;
			}
		}
		else
		{//render weapon on back
			if(ci->holster_launcher != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_DISRUPTOR, qfalse, G2MODEL_LAUNCHER_HOLSTERED, ci->holster_launcher, &ci->launcher_holstered);
			}
			else
			{//manually render the weapon
				CG_HolsteredWeaponRender(cent, ci, HLR_DISRUPTOR);
			}
			backInUse = qtrue;
		}

		//handle bowcaster on back
		if(backInUse //back in use already
			|| !(weapInv & (1 << WP_BOWCASTER)) //don't have weapon
			|| cent->currentState.weapon == WP_BOWCASTER) //currently using weapon
		{//don't render weapon on back
			if(ci->holster_launcher != -1 && ci->launcher_holstered == WP_BOWCASTER)
			{
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED);
				}
				ci->launcher_holstered = 0;
			}
		}
		else
		{//render weapon on back
			if(ci->holster_launcher != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_BOWCASTER, qfalse, G2MODEL_LAUNCHER_HOLSTERED, ci->holster_launcher, &ci->launcher_holstered);
			}
			else
			{//manually render the weapon
				CG_HolsteredWeaponRender(cent, ci, HLR_BOWCASTER);
			}
			backInUse = qtrue;
		}

		//handle demp 2 on back
		if(backInUse //back in use already
			|| !(weapInv & (1 << WP_DEMP2)) //don't have the demp2
			|| cent->currentState.weapon == WP_DEMP2) //currently using Demp2
		{//don't render Demp2 on right hip.
			if(ci->holster_launcher != -1 && ci->launcher_holstered == WP_DEMP2)
			{
				if(trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED))
				{
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), G2MODEL_LAUNCHER_HOLSTERED);
				}
				ci->launcher_holstered = 0;
			}
		}
		else
		{//render demp 2 on right hip
			if(ci->holster_launcher != -1)
			{//have specialized bolt
				CG_BoltHolsteredWeaponModel(cent, WP_DEMP2, qfalse, G2MODEL_LAUNCHER_HOLSTERED, ci->holster_launcher, &ci->launcher_holstered);
			}
			else
			{//manually render the blaster
				CG_HolsteredWeaponRender(cent, ci, HLR_DEMP2);
			}
			backInUse = qtrue;
		}

		/*============================
		 * End Back Gun Holster code
		 *============================
		 */

	}
}
//[/VisualWeapons]


static qboolean CG_DrawSimpleMD3NPC( centity_t *cent )
{
	refEntity_t ent;
	const char *modelPath;

	if ( cent->currentState.eType != ET_NPC )
	{
		return qfalse;
	}

	if ( !cent->currentState.modelindex )
	{
		return qfalse;
	}

	modelPath = CG_ConfigString( CS_MODELS + cent->currentState.modelindex );
	if ( !modelPath || !modelPath[0] || !strstr( modelPath, ".md3" ) )
	{
		return qfalse;
	}

	memset( &ent, 0, sizeof( ent ) );
	VectorCopy( cent->lerpOrigin, ent.origin );
	VectorCopy( cent->lerpOrigin, ent.oldorigin );
	AnglesToAxis( cent->lerpAngles, ent.axis );
	ent.reType = RT_MODEL;
	ent.hModel = CG_GameModelForIndex(cent->currentState.modelindex);
	ent.renderfx = RF_LIGHTING_ORIGIN;
	VectorCopy( cent->lerpOrigin, ent.lightingOrigin );

	if ( !ent.hModel )
	{
		return qfalse;
	}

	trap_R_AddRefEntityToScene( &ent );
	return qtrue;
}

#include "cg_skinfactions.h"

static void CG_CampaignActorLighting(centity_t *cent, const clientInfo_t *ci,
	refEntity_t *body, const vec3_t angles)
{
	mdxaBone_t matrix;
	vec3_t origin;
	int axis;
	if (!in_camera || !BG_IsCooperativeGametype(cgs.gametype) || !cent || !ci ||
		!body || !cent->ghoul2 || ci->bolt_llumbar < 0)
		return;
	/* Cinematic animations can move the visible actor well outside the entity
	 * origin. Sample light at the animated torso, not the original spawn point
	 * (which may now lie in a different light cell or beside a colored light).
	 * Reuse the existing bolt and retain ordinary lighting if it is unavailable.
	 * Profile colors and authored Force/shader effects remain untouched. */
	if (!trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_llumbar, &matrix,
		angles, body->origin, cg.time, cgs.gameModels, cent->modelScale))
		return;
	for (axis = 0; axis < 3; ++axis)
	{
		origin[axis] = matrix.matrix[axis][3];
		if (!(origin[axis] >= MIN_WORLD_COORD && origin[axis] <= MAX_WORLD_COORD))
			return;
	}
	VectorCopy(origin, body->lightingOrigin);
	body->renderfx |= RF_LIGHTING_ORIGIN;
}

/* Native radial sprites do not wait for the FX scheduler and do not leave
 * long-lived particles behind while a player holds the button. */
typedef struct { int start, last; } forceChargeVisual_t;
static forceChargeVisual_t forceChargeVisual[MAX_GENTITIES];

static float CG_ForceChargeRadius(int number, qboolean active)
{
    forceChargeVisual_t *v;
    int percent;
    if (number < 0 || number >= MAX_GENTITIES) return 0;
    v = &forceChargeVisual[number];
    if (!active) { v->start = v->last = 0; return 0; }
    if (!v->last || cg.time + 1 < v->last || cg.time + 1 - v->last > 300)
        v->start = cg.time + 1;
    v->last = cg.time + 1;
    percent = OBP_ForceChargePercent(cg.time + 1 - v->start);
    return 5.0f + 0.19f * percent; // 9.75 -> 24 units
}

void CG_DrawChargedForceOrb(const vec3_t origin, qboolean blinding, float radius)
{
    refEntity_t re;
    qhandle_t shader = trap_R_RegisterShader("*obp_fx_fallback");
    memset(&re, 0, sizeof(re));
    re.reType = RT_SPRITE;
    re.customShader = shader;
    VectorCopy(origin, re.origin);
    re.radius = radius * 1.65f;
    re.shaderRGBA[0] = 255;
    re.shaderRGBA[1] = re.shaderRGBA[2] = blinding ? 255 : 12;
    re.shaderRGBA[3] = 160;
    trap_R_AddRefEntityToScene(&re);
    re.radius = radius;
    re.shaderRGBA[1] = re.shaderRGBA[2] = blinding ? 255 : 40;
    re.shaderRGBA[3] = 255;
    trap_R_AddRefEntityToScene(&re);
    re.radius = radius * 0.36f;
    re.shaderRGBA[1] = re.shaderRGBA[2] = blinding ? 255 : 125;
    trap_R_AddRefEntityToScene(&re);
    trap_R_AddLightToScene(origin, radius*4.0f, 1.0f, blinding ? 1.0f : 0.10f, blinding ? 1.0f : 0.10f);
}

/* One spatial loop per charging actor. Four phase-matched PCM variants
 * strengthen the hum as the same charge clock grows the visible sphere.
 * Frame-scoped looping stops without an extra key-up sound event. */
static void CG_AddForceChargeSound(int number, qboolean blinding, const vec3_t origin)
{
    int elapsed, stage;
    sfxHandle_t sound;
    if (number < 0 || number >= MAX_GENTITIES || !forceChargeVisual[number].last)
        return;
    elapsed = cg.time + 1 - forceChargeVisual[number].start;
    if (elapsed < 0) elapsed = 0;
    stage = elapsed >= OBP_FORCE_CHARGE_MSEC ? 3 : elapsed * 3 / OBP_FORCE_CHARGE_MSEC;
    sound = cgs.media.forceChargeLoop[blinding ? 1 : 0][stage];
    if (sound)
        trap_S_AddLoopingSound(number, origin, vec3_origin, sound);
}

void CG_DrawLocalForceCharge(void)
{
    playerState_t *ps = &cg.predictedPlayerState;
    qboolean active = (ps->fd.forcePowersActive & (1 << FP_TEAM_FORCE)) && ps->stats[STAT_HEALTH] > 0;
    float radius;
    vec3_t org;
    if (cg.renderingThirdPerson) return;
    radius = CG_ForceChargeRadius(ps->clientNum, active);
    if (!radius || ps->pm_type == PM_SPECTATOR || cg.hyperspace) return;
    VectorMA(cg.refdef.vieworg, 46.0f, cg.refdef.viewaxis[0], org);
    // Level 3 melee channels a single sphere/light between both hands.
    if (!(ps->weapon == WP_MELEE && ps->activeForcePass > FORCE_LEVEL_2))
        VectorMA(org, 14.0f, cg.refdef.viewaxis[1], org);
    VectorMA(org, -15.0f, cg.refdef.viewaxis[2], org);
    CG_DrawChargedForceOrb(org, (ps->userInt3 & (1u << FLAG_DESTRUCTION2)) != 0, radius);
    CG_AddForceChargeSound(ps->clientNum, (ps->userInt3 & (1u << FLAG_DESTRUCTION2)) != 0,
        cg.refdef.vieworg);
}

void CG_Player( centity_t *cent ) {
	clientInfo_t	*ci;
	refEntity_t		legs;
	refEntity_t		torso;
	int				clientNum;
	int				renderfx;
	qboolean		shadow = qfalse;
	float			shadowPlane = 0;
	qboolean		dead = qfalse;
	vec3_t			rootAngles;
	float			angle;
	vec3_t			angles, dir, elevated, enang, seekorg;
	int				iwantout = 0, successchange = 0;
	int				team;
	mdxaBone_t 		boltMatrix, lHandMatrix, rHandMatrix, lEyeMatrix, rEyeMatrix;
	int				doAlpha = 0;
	qboolean		gotLHandMatrix = qfalse;
	qboolean		gotRHandMatrix = qfalse;
	qboolean		gotLEyeMatrix = qfalse;
	qboolean		gotREyeMatrix = qfalse;
	qboolean		g2HasWeapon = qfalse;
	qboolean		drawPlayerSaber = qfalse;
	qboolean        hideSaber;
	qboolean		checkDroidShields = qfalse;
	void			*desiredG2Weapon = NULL;
	void			*desiredG2Weapon2 = NULL;
	qboolean		displayDualWeapon = qfalse;

	//first if we are not an npc and we are using an emplaced gun then make sure our
	//angles are visually capped to the constraints (otherwise it's possible to lerp
	//a little outside and look kind of twitchy)
			
									  
	  
	if (cent->currentState.weapon == WP_EMPLACED_GUN &&
		cent->currentState.otherEntityNum2)
	{
		float empYaw;

		if (BG_EmplacedView(cent->lerpAngles, cg_entities[cent->currentState.otherEntityNum2].currentState.angles, &empYaw, cg_entities[cent->currentState.otherEntityNum2].currentState.origin2[0]))
		{
			cent->lerpAngles[YAW] = empYaw;
		}
	}
			
  
	  

	if (cent->currentState.iModelScale)
	{ //if the server says we have a custom scale then set it now.
		cent->modelScale[0] = cent->modelScale[1] = cent->modelScale[2] = cent->currentState.iModelScale/100.0f;
		if ( cent->currentState.NPC_class != CLASS_VEHICLE )
		{
			if (cent->modelScale[2] && cent->modelScale[2] != 1.0f)
			{
				cent->lerpOrigin[2] += 24 * (cent->modelScale[2] - 1);
			}
		}
	}
	else
	{
		VectorClear(cent->modelScale);
	}

			
									  
	  
	if ((cg_smoothClients.integer || cent->currentState.heldByClient) && (cent->currentState.groundEntityNum >= ENTITYNUM_WORLD || cent->currentState.eType == ET_TERRAIN) &&
		!(cent->currentState.eFlags2 & EF2_HYPERSPACE) && cg.predictedPlayerState.m_iVehicleNum != cent->currentState.number)
	{ //always smooth when being thrown
		vec3_t			posDif;
		float			smoothFactor;
		int				k = 0;
		float			fTolerance = 20000.0f;

		if (cent->currentState.heldByClient)
		{ //smooth the origin more when in this state, because movement is origin-based on server.
			smoothFactor = 0.2f;
		}
		else if ( (cent->currentState.powerups & (1 << PW_SPEED)) ||
			(cent->currentState.forcePowersActive & (1 << FP_RAGE)) )
		{ //we're moving fast so don't smooth as much
			smoothFactor = 0.6f;
		}
		else if (cent->currentState.eType == ET_NPC && cent->currentState.NPC_class == CLASS_VEHICLE &&
			cent->m_pVehicle && cent->m_pVehicle->m_pVehicleInfo->type == VH_FIGHTER)
		{ //greater smoothing for flying vehicles, since they move so fast
			fTolerance = 6000000.0f;//500000.0f; //yeah, this is so wrong..but..
			smoothFactor = 0.5f;
		}
		else
		{
			smoothFactor = 0.5f;
		}
		
		if (DistanceSquared(cent->beamEnd,cent->lerpOrigin) > smoothFactor*fTolerance) //10000
		{
			VectorCopy(cent->lerpOrigin, cent->beamEnd);
		}

		VectorSubtract(cent->lerpOrigin, cent->beamEnd, posDif);
		
		for (k=0;k<3;k++)
		{
			cent->beamEnd[k]=(cent->beamEnd[k]+posDif[k]*smoothFactor);
			cent->lerpOrigin[k]=cent->beamEnd[k];
		}
	}
	else
	{
		VectorCopy(cent->lerpOrigin, cent->beamEnd);
	}
			
  
	  

	if (cent->currentState.m_iVehicleNum &&
		cent->currentState.NPC_class != CLASS_VEHICLE)
	{ //this player is riding a vehicle
		centity_t *veh = &cg_entities[cent->currentState.m_iVehicleNum];

		cent->lerpAngles[YAW] = veh->lerpAngles[YAW];

		//Attach ourself to the vehicle
        if (veh->m_pVehicle &&
			cent->playerState &&
			veh->playerState &&
			cent->ghoul2 &&
			veh->ghoul2 )
		{
			if ( veh->currentState.owner != cent->currentState.clientNum )
			{//FIXME: what about visible passengers?
				if ( CG_VehicleAttachDroidUnit( cent, &legs ) )
				{
					checkDroidShields = qtrue;
				}
			}
			else if ( veh->currentState.owner != ENTITYNUM_NONE &&
				(cent->playerState->clientNum != cg.snap->ps.clientNum))
			{//has a pilot...???
				vec3_t oldPSOrg;

				//make sure it has its pilot and parent set
				veh->m_pVehicle->m_pPilot = (bgEntity_t *)&cg_entities[veh->currentState.owner];
				veh->m_pVehicle->m_pParentEntity = (bgEntity_t *)veh;
	            
				VectorCopy(veh->playerState->origin, oldPSOrg);

				//update the veh's playerstate org for getting the bolt
				VectorCopy(veh->lerpOrigin, veh->playerState->origin);
				VectorCopy(cent->lerpOrigin, cent->playerState->origin);

				//Now do the attach
				VectorCopy(veh->lerpAngles, veh->playerState->viewangles);
				veh->m_pVehicle->m_pVehicleInfo->AttachRiders(veh->m_pVehicle);

				//copy the "playerstate origin" to the lerpOrigin since that's what we use to display
				VectorCopy(cent->playerState->origin, cent->lerpOrigin);

				VectorCopy(oldPSOrg, veh->playerState->origin);
			}
		}
	}

	// the client number is stored in clientNum.  It can't be derived
	// from the entity number, because a single client may have
	// multiple corpses on the level using the same clientinfo
	if (cent->currentState.eType != ET_NPC)
	{
		clientNum = cent->currentState.clientNum;
		if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
			CG_Error( "Bad clientNum on player entity");
		}
		ci = &cgs.clientinfo[ clientNum ];
	}
	else
	{
		if (!cent->npcClient)
		{
			CG_CreateNPCClient(&cent->npcClient); //allocate memory for it

			if (!cent->npcClient)
			{
				assert(0);
				return;
			}

			memset(cent->npcClient, 0, sizeof(clientInfo_t));
			cent->npcClient->ghoul2Model = NULL;
			//[CoOp]
			//figure out the gender for this model
			cent->npcClient->gender = FindGender(CG_ConfigString( CS_MODELS+cent->currentState.modelindex ), cent);
			//[/CoOp]
		}

		assert(cent->npcClient);

		if (cent->npcClient->ghoul2Model != cent->ghoul2 && cent->ghoul2)
		{
			cent->npcClient->ghoul2Model = cent->ghoul2;
			if (cent->localAnimIndex <= 1)
			{
				cent->npcClient->bolt_rhand = trap_G2API_AddBolt(cent->npcClient->ghoul2Model, 0, "*r_hand");
				cent->npcClient->bolt_lhand = trap_G2API_AddBolt(cent->npcClient->ghoul2Model, 0, "*l_hand");

				//rhand must always be first bolt. lhand always second. Whichever you want the
				//jetpack bolted to must always be third.
				trap_G2API_AddBolt(cent->npcClient->ghoul2Model, 0, "*chestg");

				//claw bolts
				trap_G2API_AddBolt(cent->npcClient->ghoul2Model, 0, "*r_hand_cap_r_arm");
				trap_G2API_AddBolt(cent->npcClient->ghoul2Model, 0, "*l_hand_cap_l_arm");

				cent->npcClient->bolt_head = trap_G2API_AddBolt(cent->npcClient->ghoul2Model, 0, "*head_top");
				if (cent->npcClient->bolt_head == -1)
				{
					cent->npcClient->bolt_head = trap_G2API_AddBolt(cent->npcClient->ghoul2Model, 0, "ceyebrow");
				}
				cent->npcClient->bolt_motion = trap_G2API_AddBolt(cent->npcClient->ghoul2Model, 0, "Motion");
				cent->npcClient->bolt_llumbar = trap_G2API_AddBolt(cent->npcClient->ghoul2Model, 0, "lower_lumbar");
			}
			else
			{
				cent->npcClient->bolt_rhand = -1;
				cent->npcClient->bolt_lhand = -1;
				cent->npcClient->bolt_head = -1;
				cent->npcClient->bolt_motion = -1;
				cent->npcClient->bolt_llumbar = -1;
			}
			cent->npcClient->team = TEAM_FREE;
			cent->npcClient->infoValid = qtrue;
		}
		ci = cent->npcClient;
	}

	CG_CampaignPlayerWeapon(cent, ci);

	// it is possible to see corpses from disconnected players that may
	// not have valid clientinfo
	if ( !ci->infoValid ) {
		return;
	}

	/* Collect living players and humanoid NPCs in every mode. The HUD applies
	 * the server-provided skill range and visibility rules. */
	if (cent->currentState.number != cg.snap->ps.clientNum &&
		!(cent->currentState.eFlags & (EF_DEAD | EF_NODRAW)) &&
		!(cent->currentState.powerups & (1 << PW_CLOAKED)) &&
		ci->team != TEAM_SPECTATOR &&
		!(cent->currentState.eType == ET_NPC && cent->currentState.NPC_class == CLASS_VEHICLE))
	{
		CG_AddRadarEnt(cent);
	}

	if (cent->currentState.eType == ET_NPC &&
		cent->currentState.NPC_class == CLASS_VEHICLE)
	{ //add vehicles
		CG_AddRadarEnt(cent);
		if ( CG_InFighter() )
		{//this is a vehicle, bracket it
			if ( cg.predictedPlayerState.m_iVehicleNum != cent->currentState.clientNum )
			{//don't add the vehicle I'm in... :)
				CG_AddBracketedEnt(cent);
			}
		}

	}
			
  
			
  
	  

	if (!cent->ghoul2)
	{ //not ready yet?
		if ( CG_DrawSimpleMD3NPC( cent ) )
		{
			return;
		}
#ifdef _DEBUG
		Com_Printf("WARNING: Client %i has a null ghoul2 instance\n", cent->currentState.number);
#endif
		trap_G2API_ClearAttachedInstance(cent->currentState.number);

		if (ci->ghoul2Model &&
			trap_G2_HaveWeGhoul2Models(ci->ghoul2Model))
		{
#ifdef _DEBUG
			Com_Printf("Clientinfo instance was valid, duplicating for cent\n");
#endif
			trap_G2API_DuplicateGhoul2Instance(ci->ghoul2Model, &cent->ghoul2);

			//Attach the instance to this entity num so we can make use of client-server
			//shared operations if possible.
			trap_G2API_AttachInstanceToEntNum(cent->ghoul2, cent->currentState.number, qfalse);

			if (trap_G2API_AddBolt(cent->ghoul2, 0, "face") == -1)
			{ //check now to see if we have this bone for setting anims and such
				cent->noFace = qtrue;
			}

			cent->localAnimIndex = CG_G2SkelForModel(cent->ghoul2);
			//[ANIMEVENTS]
			//This will probably cause NPCs that use this code path to use their 
			//skeleton's animevent instead of their actual models.  Fortunately, I don't
			//think NPCs ever go thru here anyway.
			if (cent->currentState.eType == ET_NPC && cent->currentState.NPC_class != CLASS_VEHICLE)
				assert(0 && "NPCs lose their anim events?\n");
			cent->eventAnimIndex = CG_ParseAnimationEvtFile( va("models/players/%s/", ci->modelName), cent->localAnimIndex, cgNumAnimEvents );
			//[/ANIMEVENTS]
		}
		return;
	}

			
									  
	  
	if (ci->superSmoothTime)
	{ //do crazy smoothing
		if (ci->superSmoothTime > cg.time)
		{ //do it
			trap_G2API_AbsurdSmoothing(cent->ghoul2, qtrue);
		}
		else
		{ //turn it off
			ci->superSmoothTime = 0;
			trap_G2API_AbsurdSmoothing(cent->ghoul2, qfalse);
		}
	}
			
  
			
  
	  

	if (cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{ //don't show all this shit during intermission
		if ( cent->currentState.eType == ET_NPC
			&& cent->currentState.NPC_class != CLASS_VEHICLE )
		{//NPC in intermission
		}
		else
		{//don't render players or vehicles in intermissions, allow other NPCs for scripts
			return;
		}
	}

	CG_VehicleEffects(cent);

	if (cent->currentState.eType == ET_NPC && cent->currentState.NPC_class == CLASS_ROCKETTROOPER &&
	    !(cent->currentState.eFlags & EF_DEAD) && cent->currentState.eFlags & EF_JETPACK_ACTIVE)
	{
		int boltIndex1 = trap_G2API_AddBolt(cent->ghoul2, 0, "*jet1");
		int boltIndex2 = trap_G2API_AddBolt(cent->ghoul2, 0, "*jet2");
		for (int i = 0; i < 2; i++)
		{
			vec3_t boltOrg, boltAng;
			mdxaBone_t mat;
			int boltIndex = (i == 0) ? boltIndex1 : boltIndex2;
			if (boltIndex == -1)
				continue;
			if (!trap_G2API_GetBoltMatrix( cent->ghoul2, 0,
						   boltIndex,
						   &mat, cent->turAngles, cent->lerpOrigin, cg.time,
						   cgs.gameModels,
						   cent->modelScale ))
				continue; // Absent/invalid tag must not feed an uninitialized matrix to FX.
			BG_GiveMeVectorFromMatrix( &mat, ORIGIN, boltOrg );
			BG_GiveMeVectorFromMatrix( &mat, NEGATIVE_X, boltAng );
			trap_FX_PlayEffectID(trap_FX_RegisterEffect( "rockettrooper/flameNEW" ), boltOrg, boltAng, -1, -1);
			trap_S_AddLoopingSound( cent->currentState.number, cent->lerpOrigin, vec3_origin,
						 trap_S_RegisterSound( "sound/chars/boba/jethover" ) );
		}
	}
	if (!(cent->currentState.eType == ET_NPC && cent->currentState.NPC_class == CLASS_VEHICLE) &&
		CG_VisibleJetpackChoice(cent) > 0 && !(cent->currentState.eFlags & EF_DEAD))
	{
		const int choice = CG_VisibleJetpackChoice(cent);
		const qboolean boots = (choice >= 17) ? qtrue : qfalse;
		const int entityNum = cent->currentState.number;
		if (s_obpJetpackLastChoice[entityNum] != choice)
		{
			if (trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 3))
				trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), 3);
			s_obpJetpackLastChoice[entityNum] = choice;
		}
		if (boots)
		{
			if (trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 3))
				trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), 3);
		}
		else if (!trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 3))
		{
			// Use the same individual-instance copy operation as the original
			// CG_Player jetpack branches. Never substitute a different model.
			void *instance = CG_OBPJetpackInstance(choice);
			if (instance)
				trap_G2API_CopySpecificGhoul2Model(instance, 0, cent->ghoul2, 3);
		}
		if ((choice == 1 || choice == 2 || boots) && CG_CampaignPlayerJetpackChoice(cent->currentState.number) < 0 &&
			(cent->currentState.eFlags & EF_JETPACK_ACTIVE))
		{
			int n;
			for (n = 0; n < ((choice >= 7 && choice <= 10) ? 1 : 2); ++n)
			{
				mdxaBone_t mat;
				vec3_t flamePos, flameDir;
				int bolt = -1;
				qboolean hasBolt = qfalse;
				if (boots)
				{
					bolt = trap_G2API_AddBolt(cent->ghoul2, 0, n == 0 ? "*l_leg_foot" : "*r_leg_foot");
					if (bolt >= 0)
					{
						if (!trap_G2API_GetBoltMatrix(cent->ghoul2, 0, bolt, &mat, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale))
							continue; // Rocketboot tag could not be resolved this frame.
						BG_GiveMeVectorFromMatrix(&mat, ORIGIN, flamePos);
						BG_GiveMeVectorFromMatrix(&mat, NEGATIVE_Z, flameDir);
						VectorMA(flamePos, 2.0f, flameDir, flamePos);
						hasBolt = qtrue;
					}
				}
				else if (trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 3))
				{
					// Resolve the named tag on the copied model rather than assuming
					// its bolt indices are always 0 and 1. Missing tags can return -1.
					bolt = trap_G2API_AddBolt(cent->ghoul2, 3, n == 0 ? "torso_ljet" : "torso_rjet");
					if (bolt < 0)
						continue; // Missing jet attachment: skip this effect safely.
					if (!trap_G2API_GetBoltMatrix(cent->ghoul2, 3, bolt, &mat, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale))
						continue; // Unavailable matrix: never read an uninitialized mat.
					BG_GiveMeVectorFromMatrix(&mat, ORIGIN, flamePos);
					// Original Z-6 packs have legacy tag orientation and exhaust offsets.
					if (choice == 1 || choice == 2)
					{
						if (n == 0)
						{
							BG_GiveMeVectorFromMatrix(&mat, NEGATIVE_Y, flameDir);
							VectorMA(flamePos, -9.5f, flameDir, flamePos);
							BG_GiveMeVectorFromMatrix(&mat, POSITIVE_X, flameDir);
							VectorMA(flamePos, -13.5f, flameDir, flamePos);
						}
						else
						{
							BG_GiveMeVectorFromMatrix(&mat, POSITIVE_X, flameDir);
							VectorMA(flamePos, -9.5f, flameDir, flamePos);
							BG_GiveMeVectorFromMatrix(&mat, NEGATIVE_Y, flameDir);
							VectorMA(flamePos, -13.5f, flameDir, flamePos);
						}
					}
					// The model-specific attachments have different baked jet-axis orientations.
					// The Backpack pair (5/6) and Spacejet pair (15/16) use -X for
					// outward/downward exhaust, not +X (which pointed flames upward).
					// The SWTOR single-nozzle pair (7/8) has the opposite baked orientation:
					// +X points its exhaust downward. Keep one flame per pack (existing loop).
					else if (choice == 7 || choice == 8)
						BG_GiveMeVectorFromMatrix(&mat, POSITIVE_X, flameDir);
					else
						BG_GiveMeVectorFromMatrix(&mat, NEGATIVE_X, flameDir);
					hasBolt = qtrue;
				}
				if (!hasBolt)
				{
					if (!boots) continue;
					VectorCopy(cent->lerpOrigin, flamePos);
					flamePos[2] -= 24.0f;
					flamePos[0] += (n == 0) ? -5.0f : 5.0f;
					VectorSet(flameDir, 0.0f, 0.0f, -1.0f);
				}
				// A jetpack's exhaust colour is determined by its selected slot,
				// NOT by the material/paint colour inferred from its model.
				// Blue exhaust preserved by physical design through reorder: Z6 Blue (2), JT12 Blue (4),
				// SWTOR Metal (7), Cody White (9), Clone Trooper White (11), Dark Trooper Metal (14),
				// Spacejet Metal (15), Rocketboots Blue (18).
				const qboolean blueExhaust = (choice == 2 || choice == 4 || choice == 7 || choice == 9 ||
					choice == 11 || choice == 14 || choice == 15 || choice == 18) ? qtrue : qfalse;
				const fxHandle_t exhaustEffect = blueExhaust ? cgs.effects.mRocketJet : cgs.effects.mBobaJet;
				trap_FX_PlayEffectID(exhaustEffect, flamePos, flameDir, -1, -1);
				if (cent->currentState.eFlags & EF_JETPACK_FLAMING)
				{
					trap_S_AddLoopingSound(cent->currentState.number, cent->lerpOrigin, vec3_origin,
						trap_S_RegisterSound("sound/effects/fire_lp"));
				}
			}
			trap_S_AddLoopingSound(cent->currentState.number, cent->lerpOrigin, vec3_origin,
					trap_S_RegisterSound("sound/boba/JETHOVER"));
		}
	}
	else
	{
		s_obpJetpackLastChoice[cent->currentState.number] = 0;
		if (trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 3))
			trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), 3);
	}

	g2HasWeapon = trap_G2API_HasGhoul2ModelOnIndex(&(cent->ghoul2), 1);

	//[SaberThrowSys]
	//had to change this to allow for the rendering of non-saber weapons while the player's saber is out.
	if (!g2HasWeapon && !cent->currentState.saberInFlight)
	//if (!g2HasWeapon)
	//[/SaberThrowSys]
	{ //force a redup of the weapon instance onto the client instance
		cent->ghoul2weapon = NULL;
		cent->weapon = 0;
	}

			
									  
	  
	if (cent->torsoBolt && !(cent->currentState.eFlags & EF_DEAD))
	{ //he's alive and has a limb missing still, reattach it and reset the weapon
		CG_ReattachLimb(cent);
	}

	if (cent->isRagging && !(cent->currentState.eFlags & EF_DEAD) && !(cent->currentState.eFlags & EF_RAG))
	{ //make sure we don't ragdoll ever while alive unless directly told to with eFlags
		cent->isRagging = qfalse;
		trap_G2API_SetRagDoll(cent->ghoul2, NULL); //calling with null parms resets to no ragdoll.
	}

	if (cent->ghoul2 && cent->torsoBolt && ((cent->torsoBolt & RARMBIT) || (cent->torsoBolt & RHANDBIT) || (cent->torsoBolt & WAISTBIT)) && g2HasWeapon)
	{ //kill the weapon if the limb holding it is no longer on the model
		trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), 1);
		g2HasWeapon = qfalse;
	}
			
  
			
  
	  

			
																																		   
																				
														   
																	
  
	 
	if (!cent->trickAlphaTime || (cg.time - cent->trickAlphaTime) > 1000)
	{ //things got out of sync, perhaps a new client is trying to fill in this slot
		cent->trickAlpha = 255;
		cent->trickAlphaTime = cg.time;
	}
	  

	if (cent->currentState.eFlags & EF_NODRAW)
	{ //If nodraw, return here
		return;
	}
	else if (cent->currentState.eFlags2 & EF2_SHIP_DEATH)
	{ //died in ship, don't draw, we were "obliterated"
		return;
	}

	//If this client has tricked you.
			
														 
									 
									 
									 
						 
  
															 
   
																																 
																	 

															  
	
														   
	

			   
   
	  
   
			   
														  
																	 
				
   
  
	 
  
															   
   
																															 
																	 

																
	
															 
	

			   
   
	  
   
															
																	 
   
  
	 
	if (CG_IsMindTricked(cent->currentState.trickedentindex, cg.snap->ps.clientNum))
	{
		if (cent->trickAlpha > 1)
		{
			cent->trickAlpha -= (cg.time - cent->trickAlphaTime)*0.5;
			cent->trickAlphaTime = cg.time;

			if (cent->trickAlpha < 0)
			{
				cent->trickAlpha = 0;
			}

			doAlpha = 1;
		}
		else
		{
			doAlpha = 1;
			cent->trickAlpha = 1;
			cent->trickAlphaTime = cg.time;
			iwantout = 1;
		}
	}
	else
	{
		if (cent->trickAlpha < 255)
		{
			cent->trickAlpha += (cg.time - cent->trickAlphaTime);
			cent->trickAlphaTime = cg.time;

			if (cent->trickAlpha > 255)
			{
				cent->trickAlpha = 255;
			}

			doAlpha = 1;
		}
		else
		{
			cent->trickAlpha = 255;
			cent->trickAlphaTime = cg.time;
		}
	}
	  

	// get the player model information
	renderfx = 0;
	if ( cent->currentState.number == cg.snap->ps.clientNum && !CG_CampaignRemoteView())
	{
		if (!cg.renderingThirdPerson) 
		{
			//[TrueView]
			if ( ( !cg_trueguns.integer && cg.predictedPlayerState.weapon != WP_SABER 
				&& cg.predictedPlayerState.weapon != WP_MELEE) 
				|| ( cg.predictedPlayerState.weapon == WP_SABER && cg_truesaberonly.integer )
				|| cg.predictedPlayerState.zoomMode)
			/*
#if 0
			if (!cg_fpls.integer || cent->currentState.weapon != WP_SABER)
#else
			if (cent->currentState.weapon != WP_SABER)
#endif
			*/
			{
				renderfx = RF_THIRD_PERSON;			// only draw in mirrors
			}
		} else 
		{
			if (cg_cameraMode.integer) 
			{
				iwantout = 1;

				
				// goto minimal_add;
				
				// NOTENOTE Temporary
				return;
			}
		}
	}

	// Update the player's client entity information regarding weapons.
	// Explanation:  The entitystate has a weapond defined on it.  The cliententity does as well.
	// The cliententity's weapon tells us what the ghoul2 instance on the cliententity has bolted to it.
	// If the entitystate and cliententity weapons differ, then the state's needs to be copied to the client.
	// Save the old weapon, to verify that it is or is not the same as the new weapon.
	// rww - Make sure weapons don't get set BEFORE cent->ghoul2 is initialized or else we'll have no
	// weapon bolted on
	//[SaberThrowSys]
	//had to change this to allow for the rendering of non-saber weapons while the player's saber is out.
	/*
	if (cent->currentState.saberInFlight)
	{
		cent->ghoul2weapon = CG_G2WeaponInstance(cent, WP_SABER);
	}
	*/
	//[/SaberThrowSys]

	//[DualPistols]
	if (cent->ghoul2 &&
		(cent->currentState.eType != ET_NPC ||
		 (cent->currentState.NPC_class != CLASS_VEHICLE &&
		  cent->currentState.NPC_class != CLASS_REMOTE &&
		  cent->currentState.NPC_class != CLASS_SEEKER)) &&
		!(cent->currentState.eFlags & EF_DEAD) &&
		!cent->torsoBolt &&
		cg.snap &&
		(cent->currentState.number != cg.snap->ps.clientNum || (cg.snap->ps.pm_flags & PMF_FOLLOW)))
	{
		// Resolve both desired sources once.  This keeps the option variant and
		// second-hand state coherent for the complete Ghoul2 update.
		displayDualWeapon = CG_ShouldDisplayDualWeapon(cent, NULL, cent->currentState.weapon);
		desiredG2Weapon = CG_G2WeaponInstance(cent, cent->currentState.weapon);
		desiredG2Weapon2 = displayDualWeapon ?
			CG_G2WeaponInstance2(cent, cent->currentState.weapon) : NULL;

		if (cent->ghoul2weapon != desiredG2Weapon || cent->ghoul2weapon2 != desiredG2Weapon2)
		{
			if (ci->team == TEAM_SPECTATOR)
			{
				cent->ghoul2weapon = NULL;
				cent->ghoul2weapon2 = NULL;
				cent->weapon = WP_NONE;
			}
			else
			{
				CG_CopyG2WeaponInstance(cent, cent->currentState.weapon, cent->ghoul2);
				if (cent->currentState.eType == ET_NPC &&
					cent->currentState.NPC_class == CLASS_ROCKETTROOPER)
				{
					trap_G2API_SetBoltInfo(cent->ghoul2, 1, 1);
				}

				if (cent->currentState.eType != ET_NPC)
				{
					if (cent->weapon == WP_SABER &&
						cent->weapon != cent->currentState.weapon &&
						!cent->currentState.saberHolstered)
					{
						if (ci->saber[0].soundOff)
						{
							trap_S_StartSound(cent->lerpOrigin, cent->currentState.number,
								CHAN_AUTO, ci->saber[0].soundOff);
						}

						if (ci->saber[1].soundOff && ci->saber[1].model[0])
						{
							trap_S_StartSound(cent->lerpOrigin, cent->currentState.number,
								CHAN_AUTO, ci->saber[1].soundOff);
						}
					}
					else if (cent->currentState.weapon == WP_SABER &&
						cent->weapon != cent->currentState.weapon &&
						!cent->saberWasInFlight)
					{
						if (ci->saber[0].soundOn)
						{
							trap_S_StartSound(cent->lerpOrigin, cent->currentState.number,
								CHAN_AUTO, ci->saber[0].soundOn);
						}

						if (ci->saber[1].soundOn)
						{
							trap_S_StartSound(cent->lerpOrigin, cent->currentState.number,
								CHAN_AUTO, ci->saber[1].soundOn);
						}

						BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
						BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
					}
				}

				cent->weapon = cent->currentState.weapon;
				cent->ghoul2weapon = desiredG2Weapon;
				cent->ghoul2weapon2 = desiredG2Weapon2;
			}
		}
	}
	else if ((cent->currentState.eFlags & EF_DEAD) || cent->torsoBolt)
	{
		cent->ghoul2weapon = NULL;
		cent->ghoul2weapon2 = NULL;
	}
	//[/DualPistols]

	//[VisualWeapons]
	//Update the visual weapons to make sure everything is place
	CG_VisualWeaponsUpdate(cent, ci);
	//[/VisualWeapons]
	
	//[SaberThrowSys]
	//changed this to make sure that the saber draw/holster sounds still work right with the ability to switch weapons while your saber is out.
	if (cent->saberWasInFlight && g2HasWeapon && cent->ghoul2weapon == CG_G2WeaponInstance(cent, WP_SABER))
	//if (cent->saberWasInFlight && g2HasWeapon)
	//[/SaberThrowSys]
	{
		 cent->saberWasInFlight = qfalse;
	}
			
  
			
  
	  

	memset (&legs, 0, sizeof(legs));


		CG_SetGhoul2Info(&legs, cent);

	VectorCopy(cent->modelScale, legs.modelScale);
	legs.radius = CG_RadiusForCent( cent );
	VectorClear(legs.angles);

	if (ci->colorOverride[0] != 0.0f ||
		ci->colorOverride[1] != 0.0f ||
		ci->colorOverride[2] != 0.0f)
	{
		legs.shaderRGBA[0] = ci->colorOverride[0]*255.0f;
		legs.shaderRGBA[1] = ci->colorOverride[1]*255.0f;
		legs.shaderRGBA[2] = ci->colorOverride[2]*255.0f;
		legs.shaderRGBA[3] = cent->currentState.customRGBA[3];
	}
	else
	{
		legs.shaderRGBA[0] = cent->currentState.customRGBA[0];
		legs.shaderRGBA[1] = cent->currentState.customRGBA[1];
		legs.shaderRGBA[2] = cent->currentState.customRGBA[2];
		legs.shaderRGBA[3] = cent->currentState.customRGBA[3];
	}

// minimal_add:

	team = ci->team;

	/* Faction identity is skin-based and independent of game mode or team. */
	if (CG_ShowSkinFaction(cent, ci))
	{
		int faction = CG_SkinFaction(cent, ci);
		if (faction >= 0 && obpFactionIconShaders[faction])
			CG_SkinFactionFloatSprite(cent, obpFactionIconShaders[faction]);
	}


	// add the shadow.  R147 skips distant per-actor shadow traces only in
	// genuinely dense scenes; actor geometry and active weapons still render.
	if (CG_OBP_DenseActorSecondaryLOD(cent, 600.0f, 360.0f)) {
		shadow = qfalse;
		shadowPlane = 0.0f;
	} else {
		shadow = CG_PlayerShadow( cent, &shadowPlane );
	}

	if ( ((cent->currentState.eFlags & EF_SEEKERDRONE) || cent->currentState.genericenemyindex != -1) && cent->currentState.eType != ET_NPC )
	{
		refEntity_t		seeker;

		memset( &seeker, 0, sizeof(seeker) );

		VectorCopy(cent->lerpOrigin, elevated);
		elevated[2] += 40;

		VectorCopy( elevated, seeker.lightingOrigin );
		seeker.shadowPlane = shadowPlane;
		seeker.renderfx = 0; //renderfx;
							 //don't show in first person?

		angle = ((cg.time / 12) & 255) * (M_PI * 2) / 255;
		dir[0] = cos(angle) * 20;
		dir[1] = sin(angle) * 20;
		dir[2] = cos(angle) * 5;
		VectorAdd(elevated, dir, seeker.origin);

		VectorCopy(seeker.origin, seekorg);

		if (cent->currentState.genericenemyindex > MAX_GENTITIES)
		{
			float prefig = (cent->currentState.genericenemyindex-cg.time)/80;

			if (prefig > 55)
			{
				prefig = 55;
			}
			else if (prefig < 1)
			{
				prefig = 1;
			}

			elevated[2] -= 55-prefig;

			angle = ((cg.time / 12) & 255) * (M_PI * 2) / 255;
			dir[0] = cos(angle) * 20;
			dir[1] = sin(angle) * 20;
			dir[2] = cos(angle) * 5;
			VectorAdd(elevated, dir, seeker.origin);
		}
		else if (cent->currentState.genericenemyindex != ENTITYNUM_NONE && cent->currentState.genericenemyindex != -1)
		{
			centity_t *enent = &cg_entities[cent->currentState.genericenemyindex];

			if (enent)
			{
				VectorSubtract(enent->lerpOrigin, seekorg, enang);
				VectorNormalize(enang);
				vectoangles(enang, angles);
				successchange = 1;
			}
		}

		if (!successchange)
		{
			angles[0] = sin(angle) * 30;
			angles[1] = (angle * 180 / M_PI) + 90;
			if (angles[1] > 360)
				angles[1] -= 360;
			angles[2] = 0;
		}

		AnglesToAxis( angles, seeker.axis );

		seeker.hModel = trap_R_RegisterModel("models/items/remote.md3");
			
										   
								
	  
		trap_R_AddRefEntityToScene( &seeker );
	}

	// add a water splash if partially in and out of water
	CG_PlayerSplash( cent );

	if ( (cg_shadows.integer == 3 || cg_shadows.integer == 2) && shadow ) {
		renderfx |= RF_SHADOW_PLANE;
	}
	renderfx |= RF_LIGHTING_ORIGIN;			// use the same origin for all

	// if we've been hit, display proper fullscreen fx
	//CG_PlayerHitFX(cent);//[NoShield]

	VectorCopy( cent->lerpOrigin, legs.origin );

	VectorCopy( cent->lerpOrigin, legs.lightingOrigin );
	legs.shadowPlane = shadowPlane;
	if (CG_CampaignIsViewEntity(cent)) renderfx |= RF_THIRD_PERSON;
	legs.renderfx = renderfx;
	if (cg_shadows.integer == 2 && (renderfx & RF_THIRD_PERSON))
	{ //can see own shadow
		legs.renderfx |= RF_SHADOW_ONLY;
	}
	VectorCopy (legs.origin, legs.oldorigin);	// don't positionally lerp at all

	CG_G2PlayerAngles( cent, legs.axis, rootAngles );
	CG_G2PlayerHeadAnims( cent );

	if ( (cent->currentState.eFlags2&EF2_HELD_BY_MONSTER) 
		&& cent->currentState.hasLookTarget )//NOTE: lookTarget is an entity number, so this presumes that client 0 is NOT a Rancor...
	{
		centity_t	*rancor = &cg_entities[cent->currentState.lookTarget];
		if ( rancor )
		{
			BG_AttachToRancor( rancor->ghoul2, //ghoul2 info
				rancor->lerpAngles[YAW],
				rancor->lerpOrigin,
				cg.time,
				cgs.gameModels,
				rancor->modelScale,
				(rancor->currentState.eFlags2&EF2_GENERIC_NPC_FLAG),
				legs.origin,
				legs.angles,
				NULL );

			if ( cent->isRagging )
			{//hack, ragdoll has you way at bottom of bounding box
				VectorMA( legs.origin, 32, legs.axis[2], legs.origin );
			}
			VectorCopy( legs.origin, legs.oldorigin );
			VectorCopy( legs.origin, legs.lightingOrigin );

			VectorCopy( legs.angles, cent->lerpAngles );
			VectorCopy( cent->lerpAngles, rootAngles );//??? tempAngles );//tempAngles is needed a lot below
			VectorCopy( cent->lerpAngles, cent->turAngles );
			VectorCopy( legs.origin, cent->lerpOrigin );
		}
	}
	//This call is mainly just to reconstruct the skeleton. But we'll get the left hand matrix while we're at it.
	//If we don't reconstruct the skeleton after setting the bone angles, we will get bad bolt points on the model
	//(e.g. the weapon model bolt will look "lagged") if there's no other GetBoltMatrix call for the rest of the
	//frame. Yes, this is stupid and needs to be fixed properly.
	//The current solution is to force it not to reconstruct the skeleton for the first GBM call in G2PlayerAngles.
	//It works and we end up only reconstructing it once, but it doesn't seem like the best solution.
	trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
	gotLHandMatrix = qtrue;
	/* R193: the left-hand query above already reconstructs the skeleton.
	 * Every right-hand effect below has its own !gotRHandMatrix guard; defer
	 * that second query until an active Force/item effect actually uses it.
	 * Ordinary gunfire no longer pays for an otherwise unused hand matrix. */
	CG_CampaignActorLighting(cent, ci, &legs, rootAngles);
	//[TrueView]
	//Restrict True View Model changes to the player and do the True View camera view work.
	if (cg.snap && cent->currentState.number == cg.snap->ps.clientNum)
	{
		if ( !cg.renderingThirdPerson && (cg_trueguns.integer || cent->currentState.weapon == WP_SABER 
			|| cent->currentState.weapon == WP_MELEE) && !cg.predictedPlayerState.zoomMode)	
									 
				   
		  
   
  
																						   
									 
					   
		{
			//<True View varibles
			mdxaBone_t 		eyeMatrix;
			vec3_t			eyeAngles;	
			vec3_t			EyeAxis[3];
			vec3_t			OldeyeOrigin;
			qhandle_t		eyesBolt;
			qboolean		boneBased = qfalse;
				
			//make the player's be based on the ghoul2 model
				
			//grab the location data for the "*head_eyes" tag surface
			eyesBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*head_eyes");
			if( !trap_G2API_GetBoltMatrix(cent->ghoul2, 0, eyesBolt, &eyeMatrix, cent->turAngles, cent->lerpOrigin, 
				cg.time, cgs.gameModels, cent->modelScale) )
			{//Something prevented you from getting the "*head_eyes" information.  The model probably doesn't have a 
				//*head_eyes tag surface.  Try using *head_front instead

				eyesBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "*head_front");
				if( !trap_G2API_GetBoltMatrix(cent->ghoul2, 0, eyesBolt, &eyeMatrix, cent->turAngles, cent->lerpOrigin, 
					cg.time, cgs.gameModels, cent->modelScale) )
				{
					eyesBolt = trap_G2API_AddBolt(cent->ghoul2, 0, "reye");
					boneBased = qtrue;
					if( !trap_G2API_GetBoltMatrix(cent->ghoul2, 0, eyesBolt, &eyeMatrix, cent->turAngles, cent->lerpOrigin, 
					cg.time, cgs.gameModels, cent->modelScale) )
					{
						if( !trueviewwarning )
						{//first failure.  Do a single warning then turn the warnings off.
							CG_Printf("WARNING:  This Model seems to have missing the *head_eyes and *head_front tag surfaces.  True View Disabled.\n");
							trueviewwarning = qtrue;
						}

						goto SkipTrueView;
					}
				}
								  
		   
			}
					
			//Set the original eye Origin
			VectorCopy( cg.refdef.vieworg, OldeyeOrigin);

			//set the player's view origin
						   
																																						
			BG_GiveMeVectorFromMatrix(&eyeMatrix, ORIGIN, cg.refdef.vieworg);

			//Find the orientation of the eye tag surface
			//I based this on coordsys.h that I found at http://www.xs4all.nl/~hkuiper/cwmtx/html/coordsys_8h-source.html
			//According to the file, Harry Kuiper, Will DeVore deserve credit for making that file that I based this on.

			if(boneBased)
			{//the eye bone has different default axis orientation than the tag surfaces.
				EyeAxis[0][0] = eyeMatrix.matrix[0][1];
				EyeAxis[1][0] = eyeMatrix.matrix[1][1];
				EyeAxis[2][0] = eyeMatrix.matrix[2][1];

				EyeAxis[0][1] = eyeMatrix.matrix[0][0];
				EyeAxis[1][1] = eyeMatrix.matrix[1][0];
				EyeAxis[2][1] = eyeMatrix.matrix[2][0];

				EyeAxis[0][2] = -eyeMatrix.matrix[0][2];
				EyeAxis[1][2] = -eyeMatrix.matrix[1][2];
				EyeAxis[2][2] = -eyeMatrix.matrix[2][2];
			}
			else
			{
				EyeAxis[0][0] = eyeMatrix.matrix[0][0];
				EyeAxis[1][0] = eyeMatrix.matrix[1][0];
				EyeAxis[2][0] = eyeMatrix.matrix[2][0];

				EyeAxis[0][1] = eyeMatrix.matrix[0][1];
				EyeAxis[1][1] = eyeMatrix.matrix[1][1];
				EyeAxis[2][1] = eyeMatrix.matrix[2][1];

				EyeAxis[0][2] = eyeMatrix.matrix[0][2];
				EyeAxis[1][2] = eyeMatrix.matrix[1][2];
				EyeAxis[2][2] = eyeMatrix.matrix[2][2];
			}

			eyeAngles[YAW] = ( atan2(EyeAxis[1][0], EyeAxis[0][0]) * 180 / M_PI );

			//I want asin but it's not setup in the libraries so I'm useing the statement asin x = (M_PI / 2) - acos x
			eyeAngles[PITCH] = ( ( (M_PI / 2) - acos (-EyeAxis[2][0]) ) * 180 / M_PI );
			eyeAngles[ROLL] = ( atan2(EyeAxis[2][1], EyeAxis[2][2]) * 180 / M_PI );

			//END Find the orientation of the eye tag surface

			//Shift the camera origin by cg_trueeyeposition
			AngleVectors( eyeAngles, EyeAxis[0], NULL, NULL );
			VectorMA( cg.refdef.vieworg, cg_trueeyeposition.value, EyeAxis[0], cg.refdef.vieworg );

			//Trace to see if the bolt eye origin is ok to move to.  If it's not, place it at the last safe position.
			CheckCameraLocation( OldeyeOrigin );
			
			//Do all the Eye "movement" and simplified moves here.
			SmoothTrueView(eyeAngles);

			//set the player view angles
			VectorCopy(eyeAngles, cg.refdef.viewangles); 

			//set the player view axis
			AnglesToAxis( cg.refdef.viewangles, cg.refdef.viewaxis );

		}
	}
	  

SkipTrueView:
	//[/TrueView]
#if 0
	if (cg.renderingThirdPerson)
	{
		if (cgFPLSState != 0)
		{
			CG_ForceFPLSPlayerModel(cent, ci);
			cgFPLSState = 0;
			return;
		}
	}
	else if (ci->team == TEAM_SPECTATOR || (cg.snap && (cg.snap->ps.pm_flags & PMF_FOLLOW)))
	{ //don't allow this when spectating
		if (cgFPLSState != 0)
		{
			trap_Cvar_Set("cg_fpls", "0");
			cg_fpls.integer = 0;

			CG_ForceFPLSPlayerModel(cent, ci);
			cgFPLSState = 0;
			return;
		}

		if (cg_fpls.integer)
		{
			trap_Cvar_Set("cg_fpls", "0");
		}
	}
	else
	{
		if (cg_fpls.integer && cent->currentState.weapon == WP_SABER && cg.snap && cent->currentState.number == cg.snap->ps.clientNum)
		{

			if (cgFPLSState != cg_fpls.integer)
			{
				CG_ForceFPLSPlayerModel(cent, ci);
				cgFPLSState = cg_fpls.integer;
				return;
			}

			/*
			mdxaBone_t 		headMatrix;
			trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_head, &headMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
			BG_GiveMeVectorFromMatrix(&headMatrix, ORIGIN, cg.refdef.vieworg);
			*/
		}
		else if (!cg_fpls.integer && cgFPLSState)
		{
			if (cgFPLSState != cg_fpls.integer)
			{
				CG_ForceFPLSPlayerModel(cent, ci);
				cgFPLSState = cg_fpls.integer;
				return;
			}
		}
	}
#endif  

	if (cent->currentState.eFlags & EF_DEAD)
	{

		//rww - since our angles are fixed when we're dead this shouldn't be an issue anyway
		//we need to render the dying/dead player because we are now spawning the body on respawn instead of death
		//return;
	}

	ScaleModelAxis(&legs);

	memset( &torso, 0, sizeof(torso) );

	//rww - force speed "trail" effect
	if (!(cent->currentState.powerups & (1 << PW_SPEED)) || doAlpha || !cg_speedTrail.integer)
	{
		cent->frame_minus1_refreshed = 0;
		cent->frame_minus2_refreshed = 0;
	}

	if (cent->frame_minus1_refreshed ||
		cent->frame_minus2_refreshed)
	{
		vec3_t			tDir;
		int				distVelBase;

		VectorCopy(cent->currentState.pos.trDelta, tDir);
		distVelBase = SPEED_TRAIL_DISTANCE*(VectorNormalize(tDir)*0.004);

		if (cent->frame_minus1_refreshed)
		{
			refEntity_t reframe_minus1 = legs;
			reframe_minus1.renderfx |= RF_FORCE_ENT_ALPHA;
			reframe_minus1.shaderRGBA[0] = legs.shaderRGBA[0];
			reframe_minus1.shaderRGBA[1] = legs.shaderRGBA[1];
			reframe_minus1.shaderRGBA[2] = legs.shaderRGBA[2];
			reframe_minus1.shaderRGBA[3] = 100;

			//rww - if the client gets a bad framerate we will only receive frame positions
			//once per frame anyway, so we might end up with speed trails very spread out.
			//in order to avoid that, we'll get the direction of the last trail from the player
			//and place the trail refent a set distance from the player location this frame
			VectorSubtract(cent->frame_minus1, legs.origin, tDir);
			VectorNormalize(tDir);

			cent->frame_minus1[0] = legs.origin[0]+tDir[0]*distVelBase;
			cent->frame_minus1[1] = legs.origin[1]+tDir[1]*distVelBase;
			cent->frame_minus1[2] = legs.origin[2]+tDir[2]*distVelBase;

			VectorCopy(cent->frame_minus1, reframe_minus1.origin);

			//reframe_minus1.customShader = 2;

			
											
										 
	  
			trap_R_AddRefEntityToScene(&reframe_minus1);
		}

		if (cent->frame_minus2_refreshed)
		{
			refEntity_t reframe_minus2 = legs;

			reframe_minus2.renderfx |= RF_FORCE_ENT_ALPHA;
			reframe_minus2.shaderRGBA[0] = legs.shaderRGBA[0];
			reframe_minus2.shaderRGBA[1] = legs.shaderRGBA[1];
			reframe_minus2.shaderRGBA[2] = legs.shaderRGBA[2];
			reframe_minus2.shaderRGBA[3] = 50;

			//Same as above but do it between trail points instead of the player and first trail entry
			VectorSubtract(cent->frame_minus2, cent->frame_minus1, tDir);
			VectorNormalize(tDir);

			cent->frame_minus2[0] = cent->frame_minus1[0]+tDir[0]*distVelBase;
			cent->frame_minus2[1] = cent->frame_minus1[1]+tDir[1]*distVelBase;
			cent->frame_minus2[2] = cent->frame_minus1[2]+tDir[2]*distVelBase;

			VectorCopy(cent->frame_minus2, reframe_minus2.origin);

			//reframe_minus2.customShader = 2;

			
											
										 
	  
			trap_R_AddRefEntityToScene(&reframe_minus2);
		}
	}

	//trigger animation-based sounds, done before next lerp frame.
			
									
	  
	CG_TriggerAnimSounds(cent);

	// get the animation state (after rotation, to allow feet shuffle)
	CG_PlayerAnimation( cent, &legs.oldframe, &legs.frame, &legs.backlerp,
		 &torso.oldframe, &torso.frame, &torso.backlerp );

	CG_OBPDrawCorrectedJetpack(cent);

	// add the talk baloon or disconnect icon
	CG_PlayerSprites( cent );

			
									  
	  
	if (cent->currentState.eFlags & EF_DEAD)
	{ //keep track of death anim frame for when we copy off the bodyqueue
		ci->frame = cent->pe.torso.frame;
	}
			
  
			
  
	  

	if (cent->currentState.activeForcePass && cent->currentState.forcePowersActive & (1 << FP_DRAIN)
		&& cent->currentState.NPC_class != CLASS_VEHICLE)
	{
	if (cent->currentState.userInt3 & (1 << FLAG_DRAIN2))
	{
		vec3_t axis[3];
		vec3_t axisL[3];
		vec3_t axisR[3];
		vec3_t tAng, fAng, fxDir;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand
																		  

		VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

		VectorSet( fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0 );

		AngleVectors( fAng, fxDir, NULL, NULL );

		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}					
			efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}
		else
		{
																																																							  
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}

		AnglesToAxis(fAng, axis);

		/*
		 * OBP: the Force beam EFX are not perfectly symmetric in local space.
		 * Use normal torso orientation for the left hand, and mirror the local
		 * side axis for the right hand. This keeps left-hand arcs oriented left
		 * and right-hand arcs oriented right without rotating/orbiting origins.
		 */
		AxisCopy(axis, axisL);
		AxisCopy(axis, axisR);
		VectorScale(axisR[1], -1.0f, axisR[1]);

		/*
		 * OBP: the *hand bolt is close to the palm.  Move the beam start
		 * slightly forward along the casting direction so Lightning/Judgement
		 * and Drain/Sever appear to leave the fingers instead of the palms.
		 */
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			VectorMA(efOrgR, 7.0f, axis[0], efOrgR);
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}
		else
		{
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}

		if (cent->currentState.forcePowersActive & (1 << FP_LIGHTNING))
		{
			/*
			 * OBP: simultaneous Drain/Sever plus Lightning/Judgement uses fixed,
			 * non-rotating vertical lanes.  Do not orbit the hand origins; that
			 * makes the powers look like they are rotating around the hands.
			 * Drain/Sever is kept slightly below the electric lane.
			 */
			float drainSide = 0.0f;
			float drainUp = -4.0f;

			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
				VectorMA(efOrgR, drainSide, axis[1], efOrgR);
				VectorMA(efOrgR, drainUp, axis[2], efOrgR);
				VectorMA(efOrgL, -drainSide, axis[1], efOrgL);
				VectorMA(efOrgL, drainUp, axis[2], efOrgL);
			}
			else
			{
				VectorMA(efOrgL, drainSide, axis[1], efOrgL);
				VectorMA(efOrgL, drainUp, axis[2], efOrgL);
			}
		}

 
		if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
			{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
		 
																	  
																																																								 
				trap_FX_PlayEntityEffectID(cgs.effects.forceSeverWide, efOrgR, axisR, -1, -1, -1, -1);
   

				trap_FX_PlayEntityEffectID(cgs.effects.forceSeverWide, efOrgL, axisL, -1, -1, -1, -1);
			}
			else if ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD))
			{
				trap_FX_PlayEntityEffectID(cgs.effects.forceSever, efOrgL, axisL, -1, -1, -1, -1);
			}
			}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)) )
			{
				trap_FX_PlayEntityEffectID(cgs.effects.forceSever, efOrgL, axisL, -1, -1, -1, -1);
			}
		
		if (cent->forceSeverSoundTime < cg.time)
		{
			cent->forceSeverSoundTime = cg.time + 100;
			trap_S_StartSound(NULL, cent->currentState.number, CHAN_AUTO, trap_S_RegisterSound("sound/weapons/force/sever.wav") );
		}
	}
	else
	{
			vec3_t axis[3];
		vec3_t axisL[3];
		vec3_t axisR[3];
		vec3_t tAng, fAng, fxDir;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand
																		  

		VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

		VectorSet( fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0 );

		AngleVectors( fAng, fxDir, NULL, NULL );

		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}					
			efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}
		else
		{
																																																							  
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}

		AnglesToAxis(fAng, axis);

		/*
		 * OBP: the Force beam EFX are not perfectly symmetric in local space.
		 * Use normal torso orientation for the left hand, and mirror the local
		 * side axis for the right hand. This keeps left-hand arcs oriented left
		 * and right-hand arcs oriented right without rotating/orbiting origins.
		 */
		AxisCopy(axis, axisL);
		AxisCopy(axis, axisR);
		VectorScale(axisR[1], -1.0f, axisR[1]);

		/*
		 * OBP: the *hand bolt is close to the palm.  Move the beam start
		 * slightly forward along the casting direction so Lightning/Judgement
		 * and Drain/Sever appear to leave the fingers instead of the palms.
		 */
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			VectorMA(efOrgR, 7.0f, axis[0], efOrgR);
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}
		else
		{
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}

		if (cent->currentState.forcePowersActive & (1 << FP_LIGHTNING))
		{
			/*
			 * OBP: simultaneous Drain/Sever plus Lightning/Judgement uses fixed,
			 * non-rotating vertical lanes.  Do not orbit the hand origins; that
			 * makes the powers look like they are rotating around the hands.
			 * Drain/Sever is kept slightly below the electric lane.
			 */
			float drainSide = 0.0f;
			float drainUp = -4.0f;

			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
				VectorMA(efOrgR, drainSide, axis[1], efOrgR);
				VectorMA(efOrgR, drainUp, axis[2], efOrgR);
				VectorMA(efOrgL, -drainSide, axis[1], efOrgL);
				VectorMA(efOrgL, drainUp, axis[2], efOrgL);
			}
			else
			{
				VectorMA(efOrgL, drainSide, axis[1], efOrgL);
				VectorMA(efOrgL, drainUp, axis[2], efOrgL);
			}
		}

 
		if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
			{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
		 
																	  
																																																								 
				trap_FX_PlayEntityEffectID(cgs.effects.forceDrainWide, efOrgR, axisR, -1, -1, -1, -1);
   

				trap_FX_PlayEntityEffectID(cgs.effects.forceDrainWide, efOrgL, axisL, -1, -1, -1, -1);
			}
			else if ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD))
			{
				trap_FX_PlayEntityEffectID(cgs.effects.forceDrain, efOrgL, axisL, -1, -1, -1, -1);
			}
			}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)) )
			{
				trap_FX_PlayEntityEffectID(cgs.effects.forceDrain, efOrgL, axisL, -1, -1, -1, -1);
			}
		
		if (cent->forceDrainSoundTime < cg.time)
		{
			cent->forceDrainSoundTime = cg.time + 100;
			trap_S_StartSound(NULL, cent->currentState.number, CHAN_AUTO, trap_S_RegisterSound("sound/weapons/force/drain.wav") );
		}
	}	
	}

	if (cent->currentState.activeForcePass && cent->currentState.forcePowersActive & (1 << FP_LIGHTNING)
		&& cent->currentState.NPC_class != CLASS_VEHICLE)
	{
		if (cent->currentState.userInt3 & (1 << FLAG_LIGHTNING2))
		{//doing the electrocuting
			vec3_t axis[3];
		vec3_t axisL[3];
		vec3_t axisR[3];
			vec3_t tAng, fAng, fxDir;
			vec3_t efOrgL; //origin left hand
			vec3_t efOrgR; //origin right hand

			VectorSet(tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL]);

			VectorSet(fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0);

			AngleVectors(fAng, fxDir, NULL, NULL);
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{

				if (!gotRHandMatrix)
				{
					trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
					gotRHandMatrix = qtrue;
				}
				efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
				efOrgR[1] = rHandMatrix.matrix[1][3];
				efOrgR[2] = rHandMatrix.matrix[2][3];

				if (!gotLHandMatrix)
				{
					trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
					gotLHandMatrix = qtrue;
				}
				efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
				efOrgL[1] = lHandMatrix.matrix[1][3];
				efOrgL[2] = lHandMatrix.matrix[2][3];
			}
			else
			{
				if (!gotLHandMatrix)
				{
					trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
					gotLHandMatrix = qtrue;
				}
				efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
				efOrgL[1] = lHandMatrix.matrix[1][3];
				efOrgL[2] = lHandMatrix.matrix[2][3];
			}





			AnglesToAxis(fAng, axis);

		/*
		 * OBP: the Force beam EFX are not perfectly symmetric in local space.
		 * Use normal torso orientation for the left hand, and mirror the local
		 * side axis for the right hand. This keeps left-hand arcs oriented left
		 * and right-hand arcs oriented right without rotating/orbiting origins.
		 */
		AxisCopy(axis, axisL);
		AxisCopy(axis, axisR);
		VectorScale(axisR[1], -1.0f, axisR[1]);

		/*
		 * OBP: the *hand bolt is close to the palm.  Move the beam start
		 * slightly forward along the casting direction so Lightning/Judgement
		 * and Drain/Sever appear to leave the fingers instead of the palms.
		 */
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			VectorMA(efOrgR, 7.0f, axis[0], efOrgR);
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}
		else
		{
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}

			if (cent->currentState.forcePowersActive & (1 << FP_DRAIN))
			{
				/*
				 * OBP: simultaneous Lightning/Judgement plus Drain/Sever uses fixed,
				 * non-rotating vertical lanes.  Do not orbit the hand origins.
				 * Lightning/Judgement is kept slightly above the absorb/cut lane.
				 */
				float electricSide = 0.0f;
				float electricUp = 4.0f;

				if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
				{
					VectorMA(efOrgR, electricSide, axis[1], efOrgR);
					VectorMA(efOrgR, electricUp, axis[2], efOrgR);
					VectorMA(efOrgL, -electricSide, axis[1], efOrgL);
					VectorMA(efOrgL, electricUp, axis[2], efOrgL);
				}
				else
				{
					VectorMA(efOrgL, electricSide, axis[1], efOrgL);
					VectorMA(efOrgL, electricUp, axis[2], efOrgL);
				}
			}


			if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
			{//arc
				if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
				{
					trap_FX_PlayEntityEffectID(cgs.effects.forceJudgementWide, efOrgR, axisR, -1, -1, -1, -1);

					trap_FX_PlayEntityEffectID(cgs.effects.forceJudgementWide, efOrgL, axisL, -1, -1, -1, -1);
				}
				else if (((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD) || (cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

				{
					trap_FX_PlayEntityEffectID(cgs.effects.forceJudgement, efOrgL, axisL, -1, -1, -1, -1);
				}





			}
			else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD) || (cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

			{
				trap_FX_PlayEntityEffectID(cgs.effects.forceJudgement, efOrgL, axisL, -1, -1, -1, -1);
			}

			if (cent->forceJudgementSoundTime < cg.time)
			{
				cent->forceJudgementSoundTime = cg.time + 100;
				trap_S_StartSound(NULL, cent->currentState.number, CHAN_AUTO, trap_S_RegisterSound("sound/weapons/force/judgement.wav"));
			}

		}
		else
		{
			//doing the electrocuting
			vec3_t axis[3];
		vec3_t axisL[3];
		vec3_t axisR[3];
			vec3_t tAng, fAng, fxDir;
			vec3_t efOrgL; //origin left hand
			vec3_t efOrgR; //origin right hand

			VectorSet(tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL]);

			VectorSet(fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0);

			AngleVectors(fAng, fxDir, NULL, NULL);
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{

				if (!gotRHandMatrix)
				{
					trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
					gotRHandMatrix = qtrue;
				}
				efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
				efOrgR[1] = rHandMatrix.matrix[1][3];
				efOrgR[2] = rHandMatrix.matrix[2][3];

				if (!gotLHandMatrix)
				{
					trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
					gotLHandMatrix = qtrue;
				}
				efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
				efOrgL[1] = lHandMatrix.matrix[1][3];
				efOrgL[2] = lHandMatrix.matrix[2][3];
			}
			else
			{
				if (!gotLHandMatrix)
				{
					trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
					gotLHandMatrix = qtrue;
				}
				efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
				efOrgL[1] = lHandMatrix.matrix[1][3];
				efOrgL[2] = lHandMatrix.matrix[2][3];
			}





			AnglesToAxis(fAng, axis);

		/*
		 * OBP: the Force beam EFX are not perfectly symmetric in local space.
		 * Use normal torso orientation for the left hand, and mirror the local
		 * side axis for the right hand. This keeps left-hand arcs oriented left
		 * and right-hand arcs oriented right without rotating/orbiting origins.
		 */
		AxisCopy(axis, axisL);
		AxisCopy(axis, axisR);
		VectorScale(axisR[1], -1.0f, axisR[1]);

		/*
		 * OBP: the *hand bolt is close to the palm.  Move the beam start
		 * slightly forward along the casting direction so Lightning/Judgement
		 * and Drain/Sever appear to leave the fingers instead of the palms.
		 */
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			VectorMA(efOrgR, 7.0f, axis[0], efOrgR);
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}
		else
		{
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}

			if (cent->currentState.forcePowersActive & (1 << FP_DRAIN))
			{
				/*
				 * OBP: simultaneous Lightning/Judgement plus Drain/Sever uses fixed,
				 * non-rotating vertical lanes.  Do not orbit the hand origins.
				 * Lightning/Judgement is kept slightly above the absorb/cut lane.
				 */
				float electricSide = 0.0f;
				float electricUp = 4.0f;

				if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
				{
					VectorMA(efOrgR, electricSide, axis[1], efOrgR);
					VectorMA(efOrgR, electricUp, axis[2], efOrgR);
					VectorMA(efOrgL, -electricSide, axis[1], efOrgL);
					VectorMA(efOrgL, electricUp, axis[2], efOrgL);
				}
				else
				{
					VectorMA(efOrgL, electricSide, axis[1], efOrgL);
					VectorMA(efOrgL, electricUp, axis[2], efOrgL);
				}
			}


			if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
			{//arc
				if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
					|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
				{
					trap_FX_PlayEntityEffectID(cgs.effects.forceLightningWide, efOrgR, axisR, -1, -1, -1, -1);

					trap_FX_PlayEntityEffectID(cgs.effects.forceLightningWide, efOrgL, axisL, -1, -1, -1, -1);
				}
				else if (((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD) || (cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

				{
					trap_FX_PlayEntityEffectID(cgs.effects.forceLightning, efOrgL, axisL, -1, -1, -1, -1);
				}





			}
			else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD) || (cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

			{
				trap_FX_PlayEntityEffectID(cgs.effects.forceLightning, efOrgL, axisL, -1, -1, -1, -1);
			}

			if (cent->forceLightningSoundTime < cg.time)
			{
				cent->forceLightningSoundTime = cg.time + 100;
				trap_S_StartSound(NULL, cent->currentState.number, CHAN_AUTO, trap_S_RegisterSound("sound/weapons/force/lightning.wav"));
			}

		}

	}
	

	/*
	 * OBP: draw Drain/Sever again after Lightning/Judgement when both beam
	 * families are active.  The normal Drain/Sever block is above the electric
	 * block, so the later additive Lightning/Judgement FX can visually cover it
	 * even when both powers are active.
	 *
	 * The main beam blocks above use fixed, non-rotating vertical lanes:
	 * Lightning/Judgement slightly above, Drain/Sever slightly below.  This
	 * post-electric pass redraws only the Drain/Sever lane after the electric
	 * lane, so the absorb/cut rays cannot be buried by the later additive
	 * Lightning/Judgement effect.
	 */
	if (cent->currentState.activeForcePass
		&& (cent->currentState.forcePowersActive & (1 << FP_DRAIN))
		&& (cent->currentState.forcePowersActive & (1 << FP_LIGHTNING))
		&& cent->currentState.NPC_class != CLASS_VEHICLE)
	{
		vec3_t axis[3];
		vec3_t axisL[3];
		vec3_t axisR[3];
		vec3_t fAng;
		vec3_t efOrgL;
		vec3_t efOrgR;
		float drainSide;
		float drainUp;

		VectorSet(fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0);
		AnglesToAxis(fAng, axis);

		/*
		 * OBP: the Force beam EFX are not perfectly symmetric in local space.
		 * Use normal torso orientation for the left hand, and mirror the local
		 * side axis for the right hand. This keeps left-hand arcs oriented left
		 * and right-hand arcs oriented right without rotating/orbiting origins.
		 */
		AxisCopy(axis, axisL);
		AxisCopy(axis, axisR);
		VectorScale(axisR[1], -1.0f, axisR[1]);

		/*
		 * OBP: the *hand bolt is close to the palm.  Move the beam start
		 * slightly forward along the casting direction so Lightning/Judgement
		 * and Drain/Sever appear to leave the fingers instead of the palms.
		 */
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			VectorMA(efOrgR, 7.0f, axis[0], efOrgR);
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}
		else
		{
			VectorMA(efOrgL, 7.0f, axis[0], efOrgL);
		}

		drainSide = 0.0f;
		drainUp = -4.0f;

		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}
			efOrgR[0] = rHandMatrix.matrix[0][3];
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3];
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];

			/*
			 * Drain/Sever uses the fixed lower lane.  There is no lateral orbit,
			 * so both hands stay symmetric and the origins do not rotate.
			 */
			VectorMA(efOrgR, drainSide, axis[1], efOrgR);
			VectorMA(efOrgR, drainUp, axis[2], efOrgR);
			VectorMA(efOrgR, 1.75f, axis[0], efOrgR);
			VectorMA(efOrgL, -drainSide, axis[1], efOrgL);
			VectorMA(efOrgL, drainUp, axis[2], efOrgL);
			VectorMA(efOrgL, 1.75f, axis[0], efOrgL);

			if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
			{
				trap_FX_PlayEntityEffectID((cent->currentState.userInt3 & (1 << FLAG_DRAIN2)) ? cgs.effects.forceSeverWide : cgs.effects.forceDrainWide, efOrgR, axisR, -1, -1, -1, -1);
				trap_FX_PlayEntityEffectID((cent->currentState.userInt3 & (1 << FLAG_DRAIN2)) ? cgs.effects.forceSeverWide : cgs.effects.forceDrainWide, efOrgL, axisL, -1, -1, -1, -1);
			}
		}
		else if (cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD || cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)
		{
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3];
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];

			/*
			 * One-handed simultaneous beam: Drain/Sever stays on the fixed lower
			 * lane while Lightning/Judgement is on the fixed upper lane.
			 */
			VectorMA(efOrgL, drainSide, axis[1], efOrgL);
			VectorMA(efOrgL, drainUp, axis[2], efOrgL);
			VectorMA(efOrgL, 1.75f, axis[0], efOrgL);

			trap_FX_PlayEntityEffectID((cent->currentState.userInt3 & (1 << FLAG_DRAIN2)) ? cgs.effects.forceSever : cgs.effects.forceDrain, efOrgL, axisL, -1, -1, -1, -1);
		}
	}

    /* Reuse the original two-hand stance at rank 3 with melee selected.
     * Render one shared charge, matching the server's actual cast origin. */
    if (cent->currentState.number != cg.predictedPlayerState.clientNum || cg.renderingThirdPerson)
    {
        qboolean active = (cent->currentState.forcePowersActive & (1 << FP_TEAM_FORCE)) &&
            cent->currentState.NPC_class != CLASS_VEHICLE && !(cent->currentState.eFlags & EF_DEAD);
        float radius = CG_ForceChargeRadius(cent->currentState.number, active);
        if (radius)
        {
            qboolean twoHands = cent->currentState.weapon == WP_MELEE &&
                (cent->currentState.activeForcePass == FORCE_LEVEL_3 ||
                 cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD);
            vec3_t org, forward, right;
            AngleVectors(cent->lerpAngles, forward, right, NULL);
            VectorCopy(cent->lerpOrigin, org);
            org[2] += 16;
            VectorMA(org, 20.0f, forward, org);
            if (!twoHands)
            {
                VectorMA(org, -10.0f, right, org);
                if (gotLHandMatrix || (cent->ghoul2 && ci->bolt_lhand >= 0 &&
                    trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix,
                        cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale)))
                {
                    gotLHandMatrix = qtrue;
                    org[0] = lHandMatrix.matrix[0][3];
                    org[1] = lHandMatrix.matrix[1][3];
                    org[2] = lHandMatrix.matrix[2][3];
                    VectorMA(org, 5.0f, forward, org);
                }
            }
            else if (cent->ghoul2 && ci->bolt_lhand >= 0 && ci->bolt_rhand >= 0 &&
                trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix,
                    cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale) &&
                trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix,
                    cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale))
            {
                vec3_t leftHand, rightHand, center;
                float leftDist, rightDist;
                gotLHandMatrix = gotRHandMatrix = qtrue;
                VectorSet(leftHand, lHandMatrix.matrix[0][3], lHandMatrix.matrix[1][3], lHandMatrix.matrix[2][3]);
                VectorSet(rightHand, rHandMatrix.matrix[0][3], rHandMatrix.matrix[1][3], rHandMatrix.matrix[2][3]);
                leftDist = DistanceSquared(leftHand, cent->lerpOrigin);
                rightDist = DistanceSquared(rightHand, cent->lerpOrigin);
                if (leftDist > 4.0f && leftDist < 10000.0f &&
                    rightDist > 4.0f && rightDist < 10000.0f)
                {
                    VectorAdd(leftHand, rightHand, center);
                    VectorScale(center, 0.5f, center);
                    VectorMA(center, 5.0f, forward, org);
                }
            }
            CG_DrawChargedForceOrb(org, (cent->currentState.userInt3 & (1u << FLAG_DESTRUCTION2)) != 0, radius);
            CG_AddForceChargeSound(cent->currentState.number,
                (cent->currentState.userInt3 & (1u << FLAG_DESTRUCTION2)) != 0,
                cent->lerpOrigin);
        }
    }

    if (cent->currentState.userInt3 & (1u << FLAG_THROWER3))
	{//player is firing icethrower, render effect.
		vec3_t axis[3];
		vec3_t tAng, fAng, fxDir;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand

		VectorSet(tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL]);

		VectorSet(fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0);

		AngleVectors(fAng, fxDir, NULL, NULL);
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}
			efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}
		else
		{
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}

		AnglesToAxis(fAng, axis);
		if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
		{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
				trap_FX_PlayEntityEffectID(cgs.effects.icethrowerWide, efOrgR, axis, -1, -1, -1, -1);

				trap_FX_PlayEntityEffectID(cgs.effects.icethrowerWide, efOrgL, axis, -1, -1, -1, -1);
			}
			else if ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD))

			{
				trap_FX_PlayEntityEffectID(cgs.effects.icethrower, efOrgL, axis, -1, -1, -1, -1);
			}
		}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

		{
			trap_FX_PlayEntityEffectID(cgs.effects.icethrower, efOrgL, axis, -1, -1, -1, -1);
		}

	}
	//[/icethrower]
	else if( cent->currentState.userInt3 & (1 << FLAG_THROWER2))
	{//player is firing dioxisthrower, render effect.
		vec3_t axis[3];
		vec3_t tAng, fAng, fxDir;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand

		VectorSet(tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL]);

		VectorSet(fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0);

		AngleVectors(fAng, fxDir, NULL, NULL);
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}
			efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}
		else
		{
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}

		AnglesToAxis(fAng, axis);
		if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
		{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
				trap_FX_PlayEntityEffectID(cgs.effects.dioxisthrowerWide, efOrgR, axis, -1, -1, -1, -1);

				trap_FX_PlayEntityEffectID(cgs.effects.dioxisthrowerWide, efOrgL, axis, -1, -1, -1, -1);
			}
			else if ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD))

			{
				trap_FX_PlayEntityEffectID(cgs.effects.dioxisthrower, efOrgL, axis, -1, -1, -1, -1);
			}
		}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

		{
			trap_FX_PlayEntityEffectID(cgs.effects.dioxisthrower, efOrgL, axis, -1, -1, -1, -1);
		}

	}
	//[/Dioxisthrower]
	//[/Flamethrower]

	else if(cent->currentState.userInt3 & (1 << FLAG_THROWER))
	{//player is firing flamethrower, render effect.
		vec3_t axis[3];
		vec3_t tAng, fAng, fxDir;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand

		VectorSet(tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL]);

															   
		VectorSet(fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0);

		AngleVectors(fAng, fxDir, NULL, NULL);
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}			
			efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}
		else
		{
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}

		AnglesToAxis(fAng, axis);
		if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
		{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
				trap_FX_PlayEntityEffectID(cgs.effects.flamethrowerWide, efOrgR, axis, -1, -1, -1, -1);

				trap_FX_PlayEntityEffectID(cgs.effects.flamethrowerWide, efOrgL, axis, -1, -1, -1, -1);
			}
			else if ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD))

			{
				trap_FX_PlayEntityEffectID(cgs.effects.flamethrower, efOrgL, axis, -1, -1, -1, -1);
			}
		}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

		{
			trap_FX_PlayEntityEffectID(cgs.effects.flamethrower, efOrgL, axis, -1, -1, -1, -1);
																															 
		}

	}
	//[/Flamethrower]



	if (cent->currentState.userInt3 & (1u << FLAG_ADVANCEDTHROWER3))
	{//player is firing electroshocker, render effect.
		vec3_t axis[3];
		vec3_t tAng, fAng, fxDir;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand

		VectorSet(tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL]);

		VectorSet(fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0);

		AngleVectors(fAng, fxDir, NULL, NULL);
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}
			efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}
		else
		{
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}

		AnglesToAxis(fAng, axis);
		if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
		{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
				trap_FX_PlayEntityEffectID(cgs.effects.orbitalstrikeWide, efOrgR, axis, -1, -1, -1, -1);

				trap_FX_PlayEntityEffectID(cgs.effects.orbitalstrikeWide, efOrgL, axis, -1, -1, -1, -1);
			}
			else if ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD))

			{
				trap_FX_PlayEntityEffectID(cgs.effects.orbitalstrike, efOrgL, axis, -1, -1, -1, -1);
			}
		}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

		{
			trap_FX_PlayEntityEffectID(cgs.effects.orbitalstrike, efOrgL, axis, -1, -1, -1, -1);
		}

	}
	//[/Orbitalstrike]	
	


	else if( cent->currentState.userInt3 & (1 << FLAG_ADVANCEDTHROWER2))
	{//player is firing electroshocker, render effect.
		vec3_t axis[3];
		vec3_t tAng, fAng, fxDir;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand

		VectorSet(tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL]);

		VectorSet(fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0);

		AngleVectors(fAng, fxDir, NULL, NULL);
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}
			efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}
		else
		{
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}

		AnglesToAxis(fAng, axis);
		if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
		{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
				trap_FX_PlayEntityEffectID(cgs.effects.lasersupportWide, efOrgR, axis, -1, -1, -1, -1);

				trap_FX_PlayEntityEffectID(cgs.effects.lasersupportWide, efOrgL, axis, -1, -1, -1, -1);
			}
			else if ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD))

			{
				trap_FX_PlayEntityEffectID(cgs.effects.lasersupport, efOrgL, axis, -1, -1, -1, -1);
			}
		}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

		{
			trap_FX_PlayEntityEffectID(cgs.effects.lasersupport, efOrgL, axis, -1, -1, -1, -1);
		}

	}
	//[/Lasersupport]
	
	
	else if( cent->currentState.userInt3 & (1 << FLAG_ADVANCEDTHROWER))
	{//player is firing electroshocker, render effect.
		vec3_t axis[3];
		vec3_t tAng, fAng, fxDir;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand

		VectorSet(tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL]);

		VectorSet(fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0);

		AngleVectors(fAng, fxDir, NULL, NULL);
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}
			efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}
		else
		{
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}

		AnglesToAxis(fAng, axis);
		if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
		{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
				trap_FX_PlayEntityEffectID(cgs.effects.electroshockerWide, efOrgR, axis, -1, -1, -1, -1);

				trap_FX_PlayEntityEffectID(cgs.effects.electroshockerWide, efOrgL, axis, -1, -1, -1, -1);
			}
			else if ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD))

			{
				trap_FX_PlayEntityEffectID(cgs.effects.electroshocker, efOrgL, axis, -1, -1, -1, -1);
			}
		}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && ((cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)||(cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)))

		{
			trap_FX_PlayEntityEffectID(cgs.effects.electroshocker, efOrgL, axis, -1, -1, -1, -1);
		}

	}
	//[/Electroshocker]
	
	//fullbody push effect
//	if (cent->currentState.eFlags & EF_BODYPUSH)
//	{
//		CG_ForcePushBodyBlur(cent);
//	
//	}

	if ( cent->currentState.powerups & (1 << PW_DISINT_4) )
	{//racc - do blur effect for grip or push/pull.
		vec3_t tAng;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand

		//VectorSet( tAng, 0, cent->pe.torso.yawAngle, 0 );
		VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

		//trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
		if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
			|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
		{
			if (!gotRHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &rHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}
			efOrgR[0] = rHandMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rHandMatrix.matrix[1][3];
			efOrgR[2] = rHandMatrix.matrix[2][3];

			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}
		else
		{
																																																							  
			if (!gotLHandMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_lhand, &lHandMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lHandMatrix.matrix[0][3]; //just for the simple lightning from the left hand
			efOrgL[1] = lHandMatrix.matrix[1][3];
			efOrgL[2] = lHandMatrix.matrix[2][3];
		}

		//[True View]
		//Do the Grip visual when you're using true view.
		if ( (cent->currentState.forcePowersActive & (1 << FP_GRIP))  &&
			(cg.renderingThirdPerson || cent->currentState.number != cg.snap->ps.clientNum 
			|| cg_trueguns.integer  || cg.predictedPlayerState.weapon == WP_SABER
			|| cg.predictedPlayerState.weapon == WP_MELEE) )
		/*
		if ( (cent->currentState.forcePowersActive & (1 << FP_GRIP)) &&
			(cg.renderingThirdPerson || cent->currentState.number != cg.snap->ps.clientNum) )
		*/
		{

		
			vec3_t boltDir;
			vec3_t origBolt;
			VectorCopy(efOrgL, origBolt);
			BG_GiveMeVectorFromMatrix( &lHandMatrix, NEGATIVE_Y, boltDir );			
			
			
			
			
			if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
			{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
		 
																	  
																																																								 
			//use refractive effect
//			CG_ForceGripEffect( efOrgR );
   

			//use refractive effect
//			CG_ForceGripEffect( efOrgL );

			}
			else if (cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)
			{
			//use refractive effect
//			CG_ForceGripEffect( efOrgL );

			}
			}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD)
			{
			//use refractive effect
//			CG_ForceGripEffect( efOrgL );

			}	
			
		
					 
					  
										  
	
																	  

							 
															   
					
														
	 
															   
				   
														
	 
															   
			   
														
	 

					
		}
															   

		else if ((cent->currentState.powerups & (1 << PW_PULL)) || (cent->currentState.userInt3 & (1 << FLAG_PULL2)))
		{
		if( cent->currentState.userInt3 & (1 << FLAG_PULL2))
		{
			vec3_t efOrg;
			vec3_t tAng, fxAng;
			vec3_t axis[3];

			//VectorSet( tAng, 0, cent->pe.torso.yawAngle, 0 );
			VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

			trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_motion, &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);

			BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, efOrg);
			BG_GiveMeVectorFromMatrix(&boltMatrix, NEGATIVE_Y, fxAng);

 			axis[0][0] = boltMatrix.matrix[0][0];
 			axis[0][1] = boltMatrix.matrix[1][0];
		 	axis[0][2] = boltMatrix.matrix[2][0];

 			axis[1][0] = boltMatrix.matrix[0][1];
 			axis[1][1] = boltMatrix.matrix[1][1];
		 	axis[1][2] = boltMatrix.matrix[2][1];

 			axis[2][0] = boltMatrix.matrix[0][2];
 			axis[2][1] = boltMatrix.matrix[1][2];
		 	axis[2][2] = boltMatrix.matrix[2][2];

			// Force Implode uses the same shockwave effect as Force Explode,
			// but played in the opposite direction.
			VectorScale(axis[0], -1.0f, axis[0]);
			VectorScale(axis[1], -1.0f, axis[1]);

			//trap_FX_PlayEntityEffectID(trap_FX_RegisterEffect("force/confusion.efx"), efOrg, axis, cent->boltInfo, cent->currentState.number);
			trap_FX_PlayEntityEffectID(cgs.effects.forceExplode, efOrg, axis, -1, -1, -1, -1);
		

		}
		else
{
				if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
			{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
		 
																	  
																																																								 
			//use refractive effect
			CG_ForcePushBlur( efOrgR, cent );
   

			//use refractive effect
			CG_ForcePushBlur( efOrgL, cent );
									   
											  
									  
	 
								   
	 
									   
	 
									
	 
																				   
	
									   
											  
			}
			else if (cent->currentState.torsoAnim == BOTH_FORCEPUSH || cent->currentState.torsoAnim == BOTH_FORCEPULL)
			{
			// Normal Force Push/Pull use one clean registered effect only.
			CG_ForcePushPullEffect( efOrgL, cent );
			}
			else if (cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD || cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)
			{
			// Preserve the old blur path for other Force powers.
			CG_ForcePushBlur( efOrgL, cent );
			}
			}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && (cent->currentState.torsoAnim == BOTH_FORCEPUSH || cent->currentState.torsoAnim == BOTH_FORCEPULL))
			{
			// Normal Force Push/Pull use one clean registered effect only.
			CG_ForcePushPullEffect( efOrgL, cent );
			}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && (cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD || cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD))
			{
			// Preserve the old blur path for other Force powers.
			CG_ForcePushBlur( efOrgL, cent );
			}	
		
		

		}
		}
		else
		{
		if( cent->currentState.userInt3 & (1 << FLAG_PUSH2))
		{
			vec3_t efOrg;
			vec3_t tAng, fxAng;
			vec3_t axis[3];

			//VectorSet( tAng, 0, cent->pe.torso.yawAngle, 0 );
			VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

			trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_motion, &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);

			BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, efOrg);
			BG_GiveMeVectorFromMatrix(&boltMatrix, NEGATIVE_Y, fxAng);

 			axis[0][0] = boltMatrix.matrix[0][0];
 			axis[0][1] = boltMatrix.matrix[1][0];
		 	axis[0][2] = boltMatrix.matrix[2][0];

 			axis[1][0] = boltMatrix.matrix[0][1];
 			axis[1][1] = boltMatrix.matrix[1][1];
		 	axis[1][2] = boltMatrix.matrix[2][1];

 			axis[2][0] = boltMatrix.matrix[0][2];
 			axis[2][1] = boltMatrix.matrix[1][2];
		 	axis[2][2] = boltMatrix.matrix[2][2];

			//trap_FX_PlayEntityEffectID(trap_FX_RegisterEffect("force/confusion.efx"), efOrg, axis, cent->boltInfo, cent->currentState.number);	
			trap_FX_PlayEntityEffectID(cgs.effects.forceExplode, efOrg, axis, -1, -1, -1, -1);
		

		}
		else
{
				if (cent->currentState.activeForcePass > FORCE_LEVEL_2)
			{//arc
			if (cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_START
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_HOLD
				|| cent->currentState.torsoAnim == BOTH_FORCE_2HANDEDLIGHTNING_RELEASE)
			{
		 
																	  
																																																								 
			//use refractive effect
			CG_ForcePushBlur( efOrgR, cent );
   

			//use refractive effect
			CG_ForcePushBlur( efOrgL, cent );
			}
			else if (cent->currentState.torsoAnim == BOTH_FORCEPUSH || cent->currentState.torsoAnim == BOTH_FORCEPULL)
			{
			// Normal Force Push/Pull use one clean registered effect only.
			CG_ForcePushPullEffect( efOrgL, cent );
			}
			else if (cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD || cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD)
			{
			// Preserve the old blur path for other Force powers.
			CG_ForcePushBlur( efOrgL, cent );
			}
			}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && (cent->currentState.torsoAnim == BOTH_FORCEPUSH || cent->currentState.torsoAnim == BOTH_FORCEPULL))
			{
			// Normal Force Push/Pull use one clean registered effect only.
			CG_ForcePushPullEffect( efOrgL, cent );
			}
		else if (cent->currentState.activeForcePass <= FORCE_LEVEL_2 && (cent->currentState.torsoAnim == BOTH_FORCEGRIP_HOLD || cent->currentState.torsoAnim == BOTH_FORCELIGHTNING_HOLD))
			{
			// Preserve the old blur path for other Force powers.
			CG_ForcePushBlur( efOrgL, cent );
			}	
		
		

		}
		}



		
		

		

	
	}
	else if (cent->bodyFadeTime)
	{ //reset the counter for keeping track of push refraction effect state
		cent->bodyFadeTime = 0;
	}

			
									  
	  
	if (cent->currentState.weapon == WP_STUN_BATON && cent->currentState.number == cg.snap->ps.clientNum)
	{
		trap_S_AddLoopingSound( cent->currentState.number, cg.refdef.vieworg, vec3_origin, 
			trap_S_RegisterSound( "sound/weapons/baton/idle.wav" ) 
			);
	}

	if (cent->currentState.powerups & ( 1 << PW_SPHERESHIELDED ) )
	{
		trap_S_AddLoopingSound( cent->currentState.number, cg.refdef.vieworg, vec3_origin, 
			trap_S_RegisterSound( "sound/movers/doors/forcefield_lp.wav" ) 
			);
	}
	  

	if (cent->currentState.powerups & ( 1 << PW_OVERLOADED ) )
	{
		trap_S_AddLoopingSound( cent->currentState.number, cg.refdef.vieworg, vec3_origin, 
			trap_S_RegisterSound( "sound/weapons/overchargeloop.wav" ) 
			);
	}
	//NOTE: All effects that should be visible during mindtrick should go above here

	if (iwantout)
	{
		goto stillDoSaber;
		//return;
	}
	else if (doAlpha)
	{
		legs.renderfx |= RF_FORCE_ENT_ALPHA;
			
																		  
	 
		legs.shaderRGBA[3] = cent->trickAlpha;
	  

		if (legs.shaderRGBA[3] < 1)
		{ //don't cancel it out even if it's < 1
			legs.shaderRGBA[3] = 1;
		}
	}

	{
		const int shellTypes[4] = { 0, 1, 5, 8 };
		int shellIndex;

		for ( shellIndex = 0; shellIndex < 4; shellIndex++ )
		{
			int teamPowerType = shellTypes[shellIndex];
			int effectEndTime = CG_TeamPowerEffectEndTime( cent, teamPowerType );

			if ( effectEndTime > cg.time )
			{
				vec4_t preCol;
				int preRFX;

				preRFX = legs.renderfx;

				legs.renderfx |= RF_RGB_TINT;
				legs.renderfx |= RF_FORCE_ENT_ALPHA;

				preCol[0] = legs.shaderRGBA[0];
				preCol[1] = legs.shaderRGBA[1];
				preCol[2] = legs.shaderRGBA[2];
				preCol[3] = legs.shaderRGBA[3];

				if ( teamPowerType == 0 )
				{ //drain
					legs.shaderRGBA[0] = 255;
					legs.shaderRGBA[1] = 0;
					legs.shaderRGBA[2] = 0;
				}
				else if ( teamPowerType == 1 )
				{ //sever
					legs.shaderRGBA[0] = 255;
					legs.shaderRGBA[1] = 255;
					legs.shaderRGBA[2] = 255;
					legs.shaderRGBA[3] = 255;
				}
				else if ( teamPowerType == 5 )
				{ //deathsight
					legs.shaderRGBA[0] = 255;
					legs.shaderRGBA[1] = 128;
					legs.shaderRGBA[2] = 0;
				}
				else if ( teamPowerType == 8 )
				{ //blinding
					legs.shaderRGBA[0] = 255;
					legs.shaderRGBA[1] = 255;
					legs.shaderRGBA[2] = 255;
				}

				legs.shaderRGBA[3] = ((effectEndTime - cg.time)/8);
				legs.customShader = trap_R_RegisterShader( "powerups/ysalimarishell" );
				trap_R_AddRefEntityToScene(&legs);

				legs.customShader = 0;
				legs.renderfx = preRFX;
				legs.shaderRGBA[0] = preCol[0];
				legs.shaderRGBA[1] = preCol[1];
				legs.shaderRGBA[2] = preCol[2];
				legs.shaderRGBA[3] = preCol[3];
			}
		}
	}



	if ( CG_ItemPowerEffectActive( cent, 0 ) || CG_ItemPowerEffectActive( cent, 1 ) || CG_ItemPowerEffectActive( cent, 2 ) )
	{

		if ( CG_ItemPowerEffectActive( cent, 0 ) )
		{

		vec3_t tempAngles;

		if ( random() > 0.4f )
		{
			// fade out over the last 500 ms
			int brightness = 255;
			



			legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
			legs.renderfx &= ~RF_MINLIGHT;

			legs.renderfx |= RF_RGB_TINT;
			legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2];
			legs.shaderRGBA[3] = 255;



			trap_R_AddRefEntityToScene( &legs );

			if ( random() > 0.9f )
				trap_S_StartSound ( NULL, cent->currentState.number, CHAN_AUTO, cgs.media.incinerationSound );
		}

		VectorSet(tempAngles, 0, cent->lerpAngles[YAW], 0);
		CG_ForceIncineration( cent, legs.origin, tempAngles, cgs.media.boltShader, qfalse );
		} 
		
		
		
		if ( CG_ItemPowerEffectActive( cent, 1 ) )
		{ //cryo item effect

		vec3_t tempAngles;

		if ( random() > 0.4f )
		{
			// fade out over the last 500 ms
			int brightness = 255;
			



			legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
			legs.renderfx &= ~RF_MINLIGHT;

			legs.renderfx |= RF_RGB_TINT;
			legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2];
			legs.shaderRGBA[3] = 255;



			trap_R_AddRefEntityToScene( &legs );

			if ( random() > 0.9f )
				trap_S_StartSound ( NULL, cent->currentState.number, CHAN_AUTO, cgs.media.cryoSound );
		}

		VectorSet(tempAngles, 0, cent->lerpAngles[YAW], 0);
		CG_ForceCryo( cent, legs.origin, tempAngles, cgs.media.boltShader, qfalse );
		}
		
		if ( CG_ItemPowerEffectActive( cent, 2 ) )
		{ //shock item effect
		vec3_t tempAngles;

		if (random() > 0.4f )
		{
			// fade out over the last 500 ms
			int brightness = 255;
			


			legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
			legs.renderfx &= ~RF_MINLIGHT;

			legs.renderfx |= RF_RGB_TINT;
			legs.shaderRGBA[2] = 64;
			legs.shaderRGBA[0] = legs.shaderRGBA[1] = 255;
			legs.shaderRGBA[3] = 255;

			if ( rand() & 1 )
			{
				legs.customShader = cgs.media.electricBodyShader;	
			}
			else
			{
				legs.customShader = cgs.media.electricBody2Shader;
			}

			
											
							   
	  
			trap_R_AddRefEntityToScene( &legs );

			if ( random() > 0.9f )
				trap_S_StartSound ( NULL, cent->currentState.number, CHAN_AUTO, cgs.media.crackleSound );
		}

		VectorSet(tempAngles, 0, cent->lerpAngles[YAW], 0);
		CG_ForceElectrocution( cent, legs.origin, tempAngles, cgs.media.boltShader4, qfalse );
		}	
		
	
		

	}



	//If you've tricked this client.

		if (cg.snap && cent && CG_IsMindTricked(cg.snap->ps.fd.mindTrickTargets, cent->currentState.number)) {
			if (cent->ghoul2) {
				vec3_t efOrg;
				vec3_t tAng, fxAng;
				vec3_t axis[3];

				// Handle the transformations here
				VectorSet(tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL]);

				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_head, &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);

				BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, efOrg);
				BG_GiveMeVectorFromMatrix(&boltMatrix, NEGATIVE_Y, fxAng);

				axis[0][0] = boltMatrix.matrix[0][0];
				axis[0][1] = boltMatrix.matrix[1][0];
				axis[0][2] = boltMatrix.matrix[2][0];

				axis[1][0] = boltMatrix.matrix[0][1];
				axis[1][1] = boltMatrix.matrix[1][1];
				axis[1][2] = boltMatrix.matrix[2][1];

				axis[2][0] = boltMatrix.matrix[0][2];
				axis[2][1] = boltMatrix.matrix[1][2];
				axis[2][2] = boltMatrix.matrix[2][2];

				// FX handling (commented out in your code)
				// trap_FX_PlayEntityEffectID(trap_FX_RegisterEffect("force/confusion.efx"), efOrg, axis, cent->boltInfo, cent->currentState.number);
				// trap_FX_PlayEntityEffectID(cgs.effects.mForceConfustionOld, efOrg, axis, -1, -1, -1, -1);
			}
		}


	  

	//[TrueView]
		if (cent && cgs.gametype == GT_HOLOCRON && cent->currentState.time2 && 
		((cg.renderingThirdPerson || cg_trueguns.integer || cg.predictedPlayerState.weapon == WP_SABER || cg.predictedPlayerState.weapon == WP_MELEE) 
		|| cg.snap->ps.clientNum != cent->currentState.number))
	//if (cgs.gametype == GT_HOLOCRON && cent->currentState.time2 && (cg.renderingThirdPerson || cg.snap->ps.clientNum != cent->currentState.number))
	//[/TrueView]
	{
		int i = 0;
		int renderedHolos = 0;
		refEntity_t		holoRef;

		while (i < NUM_FORCE_POWERS && renderedHolos < 3)
		{
			if (cent->currentState.time2 & (1 << i))
			{
				memset( &holoRef, 0, sizeof(holoRef) );

				VectorCopy(cent->lerpOrigin, elevated);
				elevated[2] += 8;

				VectorCopy( elevated, holoRef.lightingOrigin );
				holoRef.shadowPlane = shadowPlane;
				holoRef.renderfx = 0;//RF_THIRD_PERSON;

				if (renderedHolos == 0)
				{
					angle = ((cg.time / 8) & 255) * (M_PI * 2) / 255;
					dir[0] = cos(angle) * 20;
					dir[1] = sin(angle) * 20;
					dir[2] = cos(angle) * 20;
					VectorAdd(elevated, dir, holoRef.origin);

					angles[0] = sin(angle) * 30;
					angles[1] = (angle * 180 / M_PI) + 90;
					if (angles[1] > 360)
						angles[1] -= 360;
					angles[2] = 0;
					AnglesToAxis( angles, holoRef.axis );
				}
				else if (renderedHolos == 1)
				{
					angle = ((cg.time / 8) & 255) * (M_PI * 2) / 255 + M_PI;
					if (angle > M_PI * 2)
						angle -= (float)M_PI * 2;
					dir[0] = sin(angle) * 20;
					dir[1] = cos(angle) * 20;
					dir[2] = cos(angle) * 20;
					VectorAdd(elevated, dir, holoRef.origin);

					angles[0] = cos(angle - 0.5 * M_PI) * 30;
					angles[1] = 360 - (angle * 180 / M_PI);
					if (angles[1] > 360)
						angles[1] -= 360;
					angles[2] = 0;
					AnglesToAxis( angles, holoRef.axis );
				}
				else
				{
					angle = ((cg.time / 6) & 255) * (M_PI * 2) / 255 + 0.5 * M_PI;
					if (angle > M_PI * 2)
						angle -= (float)M_PI * 2;
					dir[0] = sin(angle) * 20;
					dir[1] = cos(angle) * 20;
					dir[2] = 0;
					VectorAdd(elevated, dir, holoRef.origin);
			
					VectorCopy(dir, holoRef.axis[1]);
					VectorNormalize(holoRef.axis[1]);
					VectorSet(holoRef.axis[2], 0, 0, 1);
					CrossProduct(holoRef.axis[1], holoRef.axis[2], holoRef.axis[0]);
				}

				holoRef.modelScale[0] = 0.5;
				holoRef.modelScale[1] = 0.5;
				holoRef.modelScale[2] = 0.5;
				ScaleModelAxis(&holoRef);

				{
					float wv;
					addspriteArgStruct_t fxSArgs;
					vec3_t holoCenter;

					holoCenter[0] = holoRef.origin[0] + holoRef.axis[2][0]*18;
					holoCenter[1] = holoRef.origin[1] + holoRef.axis[2][1]*18;
					holoCenter[2] = holoRef.origin[2] + holoRef.axis[2][2]*18;

					wv = sin( cg.time * 0.004f ) * 0.08f + 0.1f;

					VectorCopy(holoCenter, fxSArgs.origin);
					VectorClear(fxSArgs.vel);
					VectorClear(fxSArgs.accel);
					fxSArgs.scale = wv*60;
					fxSArgs.dscale = wv*60;
					fxSArgs.sAlpha = wv*12;
					fxSArgs.eAlpha = wv*12;
					fxSArgs.rotation = 0.0f;
					fxSArgs.bounce = 0.0f;
					fxSArgs.life = 1.0f;

					fxSArgs.flags = 0x08000000|0x00000001;

					if (forcePowerDarkLight[i] == FORCE_DARKSIDE)
					{ //dark
						fxSArgs.sAlpha *= 3;
						fxSArgs.eAlpha *= 3;
						fxSArgs.shader = cgs.media.redSaberGlowShader;
						trap_FX_AddSprite(&fxSArgs);
					}
					else if (forcePowerDarkLight[i] == FORCE_LIGHTSIDE)
					{ //light
						fxSArgs.sAlpha *= 1.5;
						fxSArgs.eAlpha *= 1.5;
						fxSArgs.shader = cgs.media.redSaberGlowShader;
						trap_FX_AddSprite(&fxSArgs);
						fxSArgs.shader = cgs.media.greenSaberGlowShader;
						trap_FX_AddSprite(&fxSArgs);
						fxSArgs.shader = cgs.media.blueSaberGlowShader;
						trap_FX_AddSprite(&fxSArgs);
					}
					else
					{ //neutral
						if (i == FP_SABER_OFFENSE ||
							i == FP_SABER_DEFENSE ||
							i == FP_SABERTHROW)
						{ //saber power
							fxSArgs.sAlpha *= 1.5;
							fxSArgs.eAlpha *= 1.5;
							fxSArgs.shader = cgs.media.greenSaberGlowShader;
							trap_FX_AddSprite(&fxSArgs);
						}
						else
						{
							fxSArgs.sAlpha *= 0.5;
							fxSArgs.eAlpha *= 0.5;
							fxSArgs.shader = cgs.media.greenSaberGlowShader;
							trap_FX_AddSprite(&fxSArgs);
							fxSArgs.shader = cgs.media.blueSaberGlowShader;
							trap_FX_AddSprite(&fxSArgs);
						}
					}
				}

				holoRef.hModel = trap_R_RegisterModel(forceHolocronModels[i]);
				trap_R_AddRefEntityToScene( &holoRef );

				renderedHolos++;
			}
			i++;
		}
	}
  
if(cent)
{
	if ((cent->currentState.powerups & (1 << PW_YSALAMIRI)) ||
		(cgs.gametype == GT_CTY && ((cent->currentState.powerups & (1 << PW_REDFLAG)) || (cent->currentState.powerups & (1 << PW_BLUEFLAG)))) )
	{
		if (cgs.gametype == GT_CTY && (cent->currentState.powerups & (1 << PW_REDFLAG)))
		{
//			CG_DrawPlayerSphere(cent, cent->lerpOrigin, 1.4f, cgs.media.ysaliredShader );
		}
		else if (cgs.gametype == GT_CTY && (cent->currentState.powerups & (1 << PW_BLUEFLAG)))
		{
//			CG_DrawPlayerSphere(cent, cent->lerpOrigin, 1.4f, cgs.media.ysaliblueShader );
		}
		else
		{
//			CG_DrawPlayerSphere(cent, cent->lerpOrigin, 1.4f, cgs.media.ysaliblueShader );
		}
	}
	
	if (cent->currentState.powerups & (1 << PW_FORCE_BOON))
	{
		CG_DrawPlayerSphere(cent, cent->lerpOrigin, 2.0f, cgs.media.boonShader );
	}

	if (cent->currentState.powerups & (1 << PW_FORCE_ENLIGHTENED_DARK))
	{
		CG_DrawPlayerSphere(cent, cent->lerpOrigin, 2.0f, cgs.media.endarkenmentShader );
	}
	else if (cent->currentState.powerups & (1 << PW_FORCE_ENLIGHTENED_LIGHT))
	{
		CG_DrawPlayerSphere(cent, cent->lerpOrigin, 2.0f, cgs.media.enlightenmentShader );
	}

	if (cent->currentState.eFlags & EF_INVULNERABLE)
	{
//		CG_DrawPlayerSphere(cent, cent->lerpOrigin, 1.0f, cgs.media.invulnerabilityShader );
	}
 }
stillDoSaber:
	hideSaber = CG_SaberWielderHidden(cent);
	if (hideSaber && cent->currentState.weapon == WP_SABER)
	{
		int slot, blade;
		for (slot = 0; slot < MAX_SABERS; ++slot)
		{
			for (blade = 0; blade < ci->saber[slot].numBlades; ++blade)
			{
				saberTrail_t *trail = &ci->saber[slot].blade[blade].trail;
				/* Start fresh on reveal, even when the wielder moved during a short cloak. */
				trail->lastTime = -2001;
				trail->inAction = 0;
				memset(trail->haveOldPos, 0, sizeof(trail->haveOldPos));
			}
		}
	}

			  
											  
		

	if (cent && (cent->currentState.eFlags & EF_DEAD) && cent->currentState.weapon == WP_SABER)
	{//racc - turn off saber if player died.
		//cent->saberLength = 0;
		BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
		BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);

		drawPlayerSaber = qtrue;
	}
	//[SaberThrowSys]
	//rearranged this code a little because sabers can now be returning without being active.
	else if (cent && cent->currentState.weapon == WP_SABER )
	//else if (cent->currentState.weapon == WP_SABER 
	//	&& cent->currentState.saberHolstered < 2 )
	//[/SaberThrowSys]
	{
		//[SaberThrowSys]
		//rearranged this code a little because sabers can now be returning without being active.
		if( cent->currentState.saberHolstered < 2 &&
			(!cent->currentState.saberInFlight //saber not in flight
		//if ( (!cent->currentState.saberInFlight //saber not in flight
		//[/SaberThrowSys]
				|| ci->saber[1].soundLoop) //??? //racc - or we have dual sabers
				//(since one stays in hand when tossed.)
			&& !(cent->currentState.eFlags & EF_DEAD))//still alive
		{//racc - do the saber blade hum.
			vec3_t soundSpot;
			qboolean didFirstSound = qfalse;

			if (cg.snap->ps.clientNum == cent->currentState.number)
			{//racc - render the blade on top of ourself if it's our blade.
				//trap_S_AddLoopingSound( cent->currentState.number, cg.refdef.vieworg, vec3_origin, 
				//	trap_S_RegisterSound( "sound/weapons/saber/saberhum1.wav" ) );
				VectorCopy(cg.refdef.vieworg, soundSpot);
			}
			else
			{//racc - otherwise, generate the noise at the player's lerpOrigin
				//trap_S_AddLoopingSound( cent->currentState.number, cent->lerpOrigin, vec3_origin, 
				//	trap_S_RegisterSound( "sound/weapons/saber/saberhum1.wav" ) );
				VectorCopy(cent->lerpOrigin, soundSpot);
			}

			if (ci->saber[0].model[0] 
				&& ci->saber[0].soundLoop 
				&& !cent->currentState.saberInFlight)
			{//racc - if our primary saber isn't in flight, use it's hum noise.
				int i = 0;
				qboolean hasLen = qfalse;

				while (i < ci->saber[0].numBlades)
				{
					if (ci->saber[0].blade[i].length)
					{
						hasLen = qtrue;
						break;
					}
					i++;
				}

				if (hasLen)
				{
					trap_S_AddLoopingSound( cent->currentState.number, soundSpot, vec3_origin, 
						ci->saber[0].soundLoop );
					didFirstSound = qtrue;
				}
			}
			if (ci->saber[1].model[0] 
				&& ci->saber[1].soundLoop 
					&& (!didFirstSound || ci->saber[0].soundLoop != ci->saber[1].soundLoop))
			{//racc - do second saber's hum if we need to.
				int i = 0;
				qboolean hasLen = qfalse;

				while (i < ci->saber[1].numBlades)
				{
					if (ci->saber[1].blade[i].length)
					{
						hasLen = qtrue;
						break;
					}
					i++;
				}

				if (hasLen)
				{
					trap_S_AddLoopingSound( cent->currentState.number, soundSpot, vec3_origin, 
						ci->saber[1].soundLoop );
				}
			}
		}

		if (iwantout 
			&& !cent->currentState.saberInFlight)
		{//racc - we're doing minimal rendering and our saber isn't out.  IE, don't render the saber blade.
			
										
	  
			if (cent->currentState.eFlags & EF_DEAD)
			{
				if (cent->ghoul2 
					&& cent->currentState.saberInFlight 
					&& g2HasWeapon)
				{ //special case, kill the saber on a freshly dead player if another source says to.
					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), 1);
					g2HasWeapon = qfalse;
				}
			}
			 
	
			 
	
	  
			return;
			//goto endOfCall;
		}

			
									   
	  
		if (g2HasWeapon 
			&& cent->currentState.saberInFlight)
		{ //keep this set, so we don't re-unholster the thing when we get it back, even if it's knocked away.
			cent->saberWasInFlight = qtrue;
		}
			
   
			
   
	  

		if (cent->currentState.saberInFlight 
			&& cent->currentState.saberEntityNum)
		{//racc - saber in active saber throw.
			centity_t *saberEnt;

			saberEnt = &cg_entities[cent->currentState.saberEntityNum];

			
										
	  

			if (/*!cent->bolt4 &&*/ g2HasWeapon || !cent->bolt3 ||
				saberEnt->serverSaberHitIndex != saberEnt->currentState.modelindex/*|| !cent->saberLength*/)
			{ //saber is in flight, do not have it as a standard weapon model
				qboolean addBolts = qfalse;
				mdxaBone_t boltMat;

				if (g2HasWeapon)
				{
					//ah well, just stick it over the right hand right now.
					trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &boltMat, cent->turAngles, cent->lerpOrigin,
						cg.time, cgs.gameModels, cent->modelScale);
					BG_GiveMeVectorFromMatrix(&boltMat, ORIGIN, saberEnt->currentState.pos.trBase);

					trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), 1);
					g2HasWeapon = qfalse;
				}

				//cent->bolt4 = 1;

				saberEnt->currentState.pos.trTime = cg.time;
				saberEnt->currentState.apos.trTime = cg.time;

				VectorCopy(saberEnt->currentState.pos.trBase, saberEnt->lerpOrigin);
				VectorCopy(saberEnt->currentState.apos.trBase, saberEnt->lerpAngles);

				cent->bolt3 = saberEnt->currentState.apos.trBase[0];
				if (!cent->bolt3)
				{
					cent->bolt3 = 1;
				}
				cent->bolt2 = 0;

				saberEnt->currentState.bolt2 = 123;

				if (saberEnt->ghoul2 &&
					saberEnt->serverSaberHitIndex == saberEnt->currentState.modelindex)
				{
					// now set up the gun bolt on it
					addBolts = qtrue;
				}
				else
				{
					const char *saberModel = CG_ConfigString( CS_MODELS+saberEnt->currentState.modelindex );

					saberEnt->serverSaberHitIndex = saberEnt->currentState.modelindex;

					if (saberEnt->ghoul2)
					{ //clean if we already have one (because server changed model string index)
						trap_G2API_CleanGhoul2Models(&(saberEnt->ghoul2));
						saberEnt->ghoul2 = 0;
					}

					if (saberModel && saberModel[0])
					{
						trap_G2API_InitGhoul2Model(&saberEnt->ghoul2, saberModel, 0, 0, 0, 0, 0);
					}
					else if (ci->saber[0].model[0])
					{
						trap_G2API_InitGhoul2Model(&saberEnt->ghoul2, ci->saber[0].model, 0, 0, 0, 0, 0);
					}
					else
					{
						trap_G2API_InitGhoul2Model(&saberEnt->ghoul2, DEFAULT_SABER_MODEL, 0, 0, 0, 0, 0);
					}
					//trap_G2API_DuplicateGhoul2Instance(cent->ghoul2, &saberEnt->ghoul2);

					if (saberEnt->ghoul2)
					{
						addBolts = qtrue;
						//cent->bolt4 = 2;
						
						VectorCopy(saberEnt->currentState.pos.trBase, saberEnt->lerpOrigin);
						VectorCopy(saberEnt->currentState.apos.trBase, saberEnt->lerpAngles);
						saberEnt->currentState.pos.trTime = cg.time;
						saberEnt->currentState.apos.trTime = cg.time;
					}
				}

				if (addBolts)
				{
					int m = 0;
					int tagBolt;
					char *tagName;

					while (m < ci->saber[0].numBlades)
					{
						tagName = va("*blade%i", m+1);
						tagBolt = trap_G2API_AddBolt(saberEnt->ghoul2, 0, tagName);

						if (tagBolt == -1)
						{
							if (m == 0)
							{ //guess this is an 0ldsk3wl saber
								tagBolt = trap_G2API_AddBolt(saberEnt->ghoul2, 0, "*flash");

								if (tagBolt == -1)
								{
									assert(0);
								}
								break;
							}

							if (tagBolt == -1)
							{
								assert(0);
								break;
							}
						}

						m++;
					}
				}
			}
			/*else if (cent->bolt4 != 2)
			{
				if (saberEnt->ghoul2)
				{
					trap_G2API_AddBolt(saberEnt->ghoul2, 0, "*flash");
					cent->bolt4 = 2;
				}
			}*/

			if (saberEnt && saberEnt->ghoul2 /*&& cent->bolt4 == 2*/)
			{
				vec3_t bladeAngles;
				vec3_t tAng;
				vec3_t efOrg;
				float wv;
				int k = 0;
				int l = 0;
				addspriteArgStruct_t fxSArgs;

				if (!cent->bolt2)
				{
					cent->bolt2 = cg.time;
				}

				if (cent->bolt3 != 90)
				{
					if (cent->bolt3 < 90)
					{
						cent->bolt3 += (cg.time - cent->bolt2)*0.5;

						if (cent->bolt3 > 90)
						{
							cent->bolt3 = 90;
						}
					}
					else if (cent->bolt3 > 90)
					{
						cent->bolt3 -= (cg.time - cent->bolt2)*0.5;

						if (cent->bolt3 < 90)
						{
							cent->bolt3 = 90;
						}
					}
				}

				cent->bolt2 = cg.time;

				saberEnt->currentState.apos.trBase[0] = cent->bolt3;
				saberEnt->lerpAngles[0] = cent->bolt3;

				if (!saberEnt->currentState.saberInFlight && saberEnt->currentState.bolt2 != 123)
				{ //owner is pulling is back
					if ( !(ci->saber[0].saberFlags&SFL_RETURN_DAMAGE)
						|| cent->currentState.saberHolstered )
					{
						vec3_t owndir;

						VectorSubtract(saberEnt->lerpOrigin, cent->lerpOrigin, owndir);
						VectorNormalize(owndir);

						vectoangles(owndir, owndir);

						owndir[0] += 90;

						//[SaberThrowSys]
						if ( !(saberEnt->currentState.eFlags&EF_MISSILE_STICK) )
						{//As long as your not stuck orient towards the player
							VectorCopy(owndir, saberEnt->currentState.apos.trBase);
							VectorCopy(owndir, saberEnt->lerpAngles);
							VectorClear(saberEnt->currentState.apos.trDelta);
						}

						/* basejka code
						VectorCopy(owndir, saberEnt->currentState.apos.trBase);
						VectorCopy(owndir, saberEnt->lerpAngles);
						VectorClear(saberEnt->currentState.apos.trDelta);
						*/
						//[/SaberThrowSys]
					}
				}

				//We don't actually want to rely entirely on server updates to render the position of the saber, because we actually know generally where
				//it's going to be before the first position update even gets here, and it needs to start getting rendered the instant the saber model is
				//removed from the player hand. So we'll just render it manually and let normal rendering for the entity be ignored.
				if (!saberEnt->currentState.saberInFlight && saberEnt->currentState.bolt2 != 123)
				{ //tell it that we're a saber and to render the glow around our handle because we're being pulled back
					saberEnt->bolt3 = 999;
				}

				saberEnt->currentState.modelGhoul2 = 1;
				if (!hideSaber)
					CG_ManualEntityRender(saberEnt);
				saberEnt->bolt3 = 0;
				saberEnt->currentState.modelGhoul2 = 127;

				VectorCopy(saberEnt->lerpAngles, bladeAngles);
				bladeAngles[ROLL] = 0;



				if ( ci->saber[1].model[0])	//dual sabers
				{
					//[SaberThrowSys]			
					if(cent->currentState.saberHolstered == 1)
					{
					if(cent->currentState.saberInFlight  && (cg.snap->ps.fd.saberDrawAnimLevel == SS_DUAL || cg.snap->ps.fd.saberDrawAnimLevel == SS_STAFF))
					{//if the saber has been knocked down, saberHolstered means the second saber is rendered instead of
						//the first saber.
						BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
						BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
						BG_SI_SetDesiredLength(&ci->saber[1], -1, -1);

					}
					else
					{
						BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
						BG_SI_SetDesiredLength(&ci->saber[0], -1, 0);
						BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
					}
					}
					//BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
					//[/SaberThrowSys]
					else
					{
						BG_SI_SetDesiredLength(&ci->saber[0], -1, -1);
						BG_SI_SetDesiredLength(&ci->saber[1], -1, -1);
					}
				}
				else if ( ci->saber[0].numBlades > 1 )//staff
				{//only first blade should be on
					if(cent->currentState.saberHolstered == 1)
					{
						BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
						BG_SI_SetDesiredLength(&ci->saber[0], -1, 0);
					}
					//BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
					//[/SaberThrowSys]
					else
					{
						BG_SI_SetDesiredLength(&ci->saber[0], -1, -1);
					}
				}
				else
				{
					BG_SI_SetDesiredLength(&ci->saber[0], -1, -1);
				}
				


				
				//[SaberThrowSys]
				if (!hideSaber && cent->currentState.saberHolstered < 2)
				{//racc - saber blades are active, render them for thrown sabers.
					//while (l < MAX_SABERS)
					//Only want to do for the first saber actually, it's the one in flight.
					while (l < 1)
					{
						if (!ci->saber[l].model[0])
						{
							break;
						}

						k = 0;
						while (k < ci->saber[l].numBlades)
						{
							if ( //cent->currentState.fireflag == SS_STAFF&& //in saberstaff style
								l == 0//first saber
								&& cent->currentState.saberHolstered == 1 //extra blades should be off
								&& k > 0 )//this is an extra blade
							{//extra blades off
								//don't draw them
								CG_AddSaberBlade(cent, saberEnt, NULL, 0, 0, l, k, saberEnt->lerpOrigin, bladeAngles, qtrue, qtrue);
							}
							else
							{
								CG_AddSaberBlade(cent, saberEnt, NULL, 0, 0, l, k, saberEnt->lerpOrigin, bladeAngles, qtrue, qfalse);
							}

							k++;
						}
						if ( ci->saber[l].numBlades > 2 )
						{//add a single glow for the saber based on all the blade colors combined
							//[RGBSabers]
							CG_DoSaberLight( &ci->saber[l], cent->currentState.clientNum, 1 );
							//[/RGBSabers]
						}

						l++;
					}
				}


				/* basejka code
				//while (l < MAX_SABERS)
				//Only want to do for the first saber actually, it's the one in flight.
				while (l < 1)
				{
					if (!ci->saber[l].model[0])
					{
						break;
					}

					k = 0;
					while (k < ci->saber[l].numBlades)
					{
						if ( //cent->currentState.fireflag == SS_STAFF&& //in saberstaff style
							l == 0//first saber
							&& cent->currentState.saberHolstered == 1 //extra blades should be off
							&& k > 0 )//this is an extra blade
						{//extra blades off
							//don't draw them
							CG_AddSaberBlade(cent, saberEnt, NULL, 0, 0, l, k, saberEnt->lerpOrigin, bladeAngles, qtrue, qtrue);
						}
						else
						{
							CG_AddSaberBlade(cent, saberEnt, NULL, 0, 0, l, k, saberEnt->lerpOrigin, bladeAngles, qtrue, qfalse);
						}

						k++;
					}
					if ( ci->saber[l].numBlades > 2 )
					{//add a single glow for the saber based on all the blade colors combined
						//[RGBSabers]
						CG_DoSaberLight( &ci->saber[l], cent->currentState.clientNum, 1 );
						//[/RGBSabers]
					}

					l++;
				}
				*/
				//[/SaberThrowSys]

				if (!hideSaber)
				{
					//Make the player's hand glow while guiding the saber
					VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

					trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_rhand, &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);

					efOrg[0] = boltMatrix.matrix[0][3];
					efOrg[1] = boltMatrix.matrix[1][3];
					efOrg[2] = boltMatrix.matrix[2][3];

					wv = sin( cg.time * 0.003f ) * 0.08f + 0.1f;

					//trap_FX_AddSprite( NULL, efOrg, NULL, NULL, 8.0f, 8.0f, wv, wv, 0.0f, 0.0f, 1.0f, cgs.media.yellowSaberGlowShader, 0x08000000 );
					VectorCopy(efOrg, fxSArgs.origin);
					VectorClear(fxSArgs.vel);
					VectorClear(fxSArgs.accel);
					fxSArgs.scale = 8.0f;
					fxSArgs.dscale = 8.0f;
					fxSArgs.sAlpha = wv;
					fxSArgs.eAlpha = wv;
					fxSArgs.rotation = 0.0f;
					fxSArgs.bounce = 0.0f;
					fxSArgs.life = 1.0f;
					fxSArgs.shader = cgs.media.yellowDroppedSaberShader;
					fxSArgs.flags = 0x08000000;
					trap_FX_AddSprite(&fxSArgs);
				}
			}
		}
		else
		{//saber is not in a throw.
			//[SaberThrowSys]
			//rearranged this code a little because sabers can now be returning without being active.
			if( cent->currentState.saberHolstered == 2 )
			{//all blades off
				BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
				BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
			}
			else
			{//racc - at least some of our blades are active.
				if ( ci->saber[1].model[0])	//dual sabers
				{
					//[SaberThrowSys]			
					if(cent->currentState.saberHolstered == 1)
					{
					if(cent->currentState.saberInFlight  && (cg.snap->ps.fd.saberDrawAnimLevel == SS_DUAL || cg.snap->ps.fd.saberDrawAnimLevel == SS_STAFF))
					{//if the saber has been knocked down, saberHolstered means the second saber is rendered instead of
						//the first saber.
						BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
						BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
						BG_SI_SetDesiredLength(&ci->saber[1], -1, -1);

					}
					else
					{
						BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
						BG_SI_SetDesiredLength(&ci->saber[0], -1, 0);
						BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
					}
					}
					//BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
					//[/SaberThrowSys]
					else
					{
						BG_SI_SetDesiredLength(&ci->saber[0], -1, -1);
						BG_SI_SetDesiredLength(&ci->saber[1], -1, -1);
					}
				}
				else if ( ci->saber[0].numBlades > 1 )//staff
				{//only first blade should be on
					if(cent->currentState.saberHolstered == 1)
					{
						BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
						BG_SI_SetDesiredLength(&ci->saber[0], -1, 0);
					}
					//BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
					//[/SaberThrowSys]
					else
					{
						BG_SI_SetDesiredLength(&ci->saber[0], -1, -1);
					}
				}
				else
				{
					BG_SI_SetDesiredLength(&ci->saber[0], -1, -1);
				}
			}

			/* basejka code
	  
   
			
										
	  
			if ( ci->saber[0].numBlades > 1//staff
				&& cent->currentState.saberHolstered == 1 )//extra blades off
			{//only first blade should be on
				BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
				BG_SI_SetDesiredLength(&ci->saber[0], -1, 0);
			}
			else
			{
				BG_SI_SetDesiredLength(&ci->saber[0], -1, -1);
			}
			if ( ci->saber[1].model[0]	//dual sabers
				&& cent->currentState.saberHolstered == 1 )//second one off
			{
				BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
			}
			else
			{
				BG_SI_SetDesiredLength(&ci->saber[1], -1, -1);
			}
			
	
			*/
			//[/SaberThrowSys]
		}

		//If the arm the saber is in is broken, turn it off.
		/*
		if (cent->currentState.brokenLimbs & (1 << BROKENLIMB_RARM))
		{
			BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
		}
		*/
		//Leaving right arm on, at least for now.
			
									   
	  
		if (cent->currentState.brokenLimbs & (1 << BROKENLIMB_LARM))
		{
			BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
		}

		//[SaberThrowSys]
		//We don't want this anymore since the new Saber Throw has a lit saber
		//while in this state.
		/*
		if (!cent->currentState.saberEntityNum)
		{
			BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
			//BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
		}
			
   
		*/
		//[/SaberThrowSys]
	  
		/*
		else
		{
			BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
			BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);
		}
		*/
		drawPlayerSaber = qtrue;
	}
	//[SaberThrowSys]
	//rearranged this code a little because sabers can now be returning without being active.
	/* basejka code
	else if (cent->currentState.weapon == WP_SABER)
	{
		//cent->saberLength = 0;
			
									   
	  
		BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
		BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);

   
	  
		drawPlayerSaber = qtrue;
	}
	*/
	//[/SaberThrowSys]
	else
	{
		//cent->saberLength = 0;
			
									   
	  
		BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
		BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);

		BG_SI_SetLength(&ci->saber[0], 0);
		BG_SI_SetLength(&ci->saber[1], 0);
			
   
	  
	}

#ifdef _RAG_BOLT_TESTING
	if (cent->currentState.eFlags & EF_RAG)
	{
		CG_TempTestFunction(cent, cent->turAngles);
	}
#endif

	if (cent && cent->currentState.weapon == WP_SABER)
	{
			
									   
	  
		CG_CampaignSaber(cent, ci, 0);
		CG_CampaignSaber(cent, ci, 1);
		BG_SI_SetLengthGradual(&ci->saber[0], cg.time);
		BG_SI_SetLengthGradual(&ci->saber[1], cg.time);
			
   
	  
	}

	if (drawPlayerSaber)
	{
		centity_t *saberEnt;
		int k = 0;
		int l = 0;

		if (!cent->currentState.saberEntityNum)
		{
			l = 1; //The "primary" saber is missing or in flight or something, so only try to draw in the second one
		}
		else if (!cent->currentState.saberInFlight)
		{
			saberEnt = &cg_entities[cent->currentState.saberEntityNum];

			
										
	  
			if (/*cent->bolt4 && */!g2HasWeapon)
			{
				trap_G2API_CopySpecificGhoul2Model(CG_G2WeaponInstance(cent, WP_SABER), 0, cent->ghoul2, 1);

				if (saberEnt && saberEnt->ghoul2)
				{
					trap_G2API_CleanGhoul2Models(&(saberEnt->ghoul2));
				}

				saberEnt->currentState.modelindex = 0;
				saberEnt->ghoul2 = NULL;
				VectorClear(saberEnt->currentState.pos.trBase);
			}

			cent->bolt3 = 0;
			cent->bolt2 = 0;
			
	
	  
		}
		else
		{
			l = 1; //The "primary" saber is missing or in flight or something, so only try to draw in the second one
		}

		while (!hideSaber && l < MAX_SABERS)
		{
			k = 0;

			if (!ci->saber[l].model[0])
			{
				break;
			}

			if (cent->currentState.eFlags2&EF2_HELD_BY_MONSTER)
			{
				//vectoangles(legs.axis[0], rootAngles);
#if 0
				if ( cent->currentState.hasLookTarget )//NOTE: lookTarget is an entity number, so this presumes that client 0 is NOT a Rancor...
				{
					centity_t	*rancor = &cg_entities[cent->currentState.lookTarget];
					if ( rancor && rancor->ghoul2 )
					{
						BG_AttachToRancor( rancor->ghoul2, //ghoul2 info
							rancor->lerpAngles[YAW],
							rancor->lerpOrigin,
							cg.time,
							cgs.gameModels,
							rancor->modelScale,
							(rancor->currentState.eFlags2&EF2_GENERIC_NPC_FLAG),
							legs.origin,
							rootAngles,
							NULL );
					}
				}
#else
				vectoangles(legs.axis[0], rootAngles);
#endif
			}

			while (k < ci->saber[l].numBlades)
			{
				if ( ci->saber[1].model[0]//we have a second saber
					&& cent->currentState.saberHolstered == 1 //it should be off
					&& l > 0//and this is the second one
					&& ci->saber[l].blade[k].length <= 0 )//it's completely off
				{//second saber is turned off and this blade is done with turning off
					CG_AddSaberBlade( cent, cent, NULL, 0, 0, l, k, legs.origin, rootAngles, qfalse, qtrue);
				}
				else if ( //cent->currentState.fireflag == SS_STAFF&& //in saberstaff style
					cent->currentState.saberHolstered == 1 //extra blades should be off
					&& k > 0 //this is an extra blade
					&& ci->saber[l].blade[k].length <= 0 )//it's completely off
				{//extra blades off
					//don't draw them
					CG_AddSaberBlade( cent, cent, NULL, 0, 0, l, k, legs.origin, rootAngles, qfalse, qtrue);
				}
														   
																 
										 
																
																		 
																							 
	 
				else
				{
					CG_AddSaberBlade( cent, cent, NULL, 0, 0, l, k, legs.origin, rootAngles, qfalse, qfalse);
				}

				k++;
			}
			if ( ci->saber[l].numBlades > 2 )
			{//add a single glow for the saber based on all the blade colors combined
				//[RGBSabers]
				CG_DoSaberLight( &ci->saber[l], cent->currentState.clientNum, l );
				//[/RGBSabers]
			}

			l++;
		}
	}

			
									  
	  
	if (cent && cent->currentState.saberInFlight && !cent->currentState.saberEntityNum)
	{ //reset the length if the saber is knocked away
		BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
		BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);

		//[SaberThrowSys]
		//had to change this to allow for the rendering of non-saber weapons while the player's saber is out.
		if (g2HasWeapon && cent->ghoul2weapon == CG_G2WeaponInstance(cent, WP_SABER))
		//if (g2HasWeapon)
		//[/SaberThrowSys]
		{ //and remember to kill the bolton model in case we didn't get a thrown saber update first
			trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), 1);
			g2HasWeapon = qfalse;
		}
		cent->bolt3 = 0;
		cent->bolt2 = 0;
	}

	if (cent && cent->currentState.eFlags & EF_DEAD)
	{
		if (cent->ghoul2 && cent->currentState.saberInFlight && g2HasWeapon)
		{ //special case, kill the saber on a freshly dead player if another source says to.
			trap_G2API_RemoveGhoul2Model(&(cent->ghoul2), 1);
			g2HasWeapon = qfalse;
		}
	}
			
  
			
  
	  

	if (iwantout)
	{
		return;
		//goto endOfCall;
	}

	CG_CampaignActorRender(cent, &legs, rootAngles);

	if (cg.snap && cent && (cg.snap->ps.fd.forcePowersActive & (1 << FP_SEE)) && cg.snap->ps.clientNum != cent->currentState.number)
	{
		legs.shaderRGBA[0] = 255;
		legs.shaderRGBA[1] = 255;
		legs.shaderRGBA[2] = 0;
		legs.renderfx |= RF_MINLIGHT;
	}

	if (cg.snap && cent && cg.snap->ps.duelInProgress /*&& cent->currentState.number != cg.snap->ps.clientNum*/)
	{ //I guess go ahead and glow your own client too in a duel
		if (cent->currentState.number != cg.snap->ps.duelIndex &&
			cent->currentState.number != cg.snap->ps.clientNum)
		{ //everyone not involved in the duel is drawn very dark
			legs.shaderRGBA[0] /= 5.0f;
			legs.shaderRGBA[1] /= 5.0f;
			legs.shaderRGBA[2] /= 5.0f;
			legs.renderfx |= RF_RGB_TINT;
		}
		else
		{ //adjust the glow by how far away you are from your dueling partner
			centity_t *duelEnt;

			duelEnt = &cg_entities[cg.snap->ps.duelIndex];
			
			if (duelEnt)
			{
				vec3_t vecSub;
				float subLen = 0;

				VectorSubtract(duelEnt->lerpOrigin, cg.snap->ps.origin, vecSub);
				subLen = VectorLength(vecSub);

				if (subLen < 1)
				{
					subLen = 1;
				}

				if (subLen > 1020)
				{
					subLen = 1020;
				}

				{
				//[MiscCodeTweaks]
				//fixed compiler issue.
				unsigned char savRGBA[3];
				savRGBA[0] = legs.shaderRGBA[0];
				savRGBA[1] = legs.shaderRGBA[1];
				savRGBA[2] = legs.shaderRGBA[2];

				//const unsigned char savRGBA[3] = {legs.shaderRGBA[0],legs.shaderRGBA[1],legs.shaderRGBA[2]};
				//[/MiscCodeTweaks]
				legs.shaderRGBA[0] = MAX(255-subLen/4,1);
				legs.shaderRGBA[1] = MAX(255-subLen/4,1);
				legs.shaderRGBA[2] = MAX(255-subLen/4,1);

				legs.renderfx &= ~RF_RGB_TINT;
				legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
				legs.customShader = cgs.media.forceShell;
		
				trap_R_AddRefEntityToScene( &legs );	//draw the shell
											 
								
	  
										

						  

				legs.customShader = 0;	//reset to player model
										
										

				legs.shaderRGBA[0] = MAX(savRGBA[0]-subLen/8,1);
	 
				legs.shaderRGBA[1] = MAX(savRGBA[1]-subLen/8,1);
	 
								 
	 
				legs.shaderRGBA[2] = MAX(savRGBA[2]-subLen/8,1);
	 
							  
				}

				if (subLen <= 1024)
				{
					legs.renderfx |= RF_RGB_TINT;
				}
			}
		}
	}
	else
	{
		if (cg.snap && cent && cent->currentState.bolt1 && !(cent->currentState.eFlags & EF_DEAD) && cent->currentState.number != cg.snap->ps.clientNum && (!cg.snap->ps.duelInProgress || cg.snap->ps.duelIndex != cent->currentState.number))
		{
			legs.shaderRGBA[0] = 50;
			legs.shaderRGBA[1] = 50;
			legs.shaderRGBA[2] = 50;
			legs.renderfx |= RF_RGB_TINT;
		}
	}

	if (cent && cent->currentState.eFlags & EF_DISINTEGRATION)
	{
		if (!cent->dustTrailTime)
		{
			cent->dustTrailTime = cg.time;
			cent->miscTime = legs.frame;
		}

		if ((cg.time - cent->dustTrailTime) > 1500)
		{ //avoid rendering the entity after disintegration has finished anyway
			//goto endOfCall;
			return;
		}

											   
		trap_G2API_SetBoneAnim(legs.ghoul2, 0, "model_root", cent->miscTime, cent->miscTime, BONE_ANIM_OVERRIDE_FREEZE, 1.0f, cg.time, cent->miscTime, -1);

		if (!cent->noLumbar)
		{
			trap_G2API_SetBoneAnim(legs.ghoul2, 0, "lower_lumbar", cent->miscTime, cent->miscTime, BONE_ANIM_OVERRIDE_FREEZE, 1.0f, cg.time, cent->miscTime, -1);

			if (cent->localAnimIndex <= 1)
			{
				trap_G2API_SetBoneAnim(legs.ghoul2, 0, "Motion", cent->miscTime, cent->miscTime, BONE_ANIM_OVERRIDE_FREEZE, 1.0f, cg.time, cent->miscTime, -1);
			}
		}

		CG_Disintegration(cent, &legs);

		//goto endOfCall;
		return;
	}
	else
	{
		if (cent)
		{
			cent->dustTrailTime = 0;
			cent->miscTime = 0;
		}

	}

	if (cent && cent->currentState.powerups & (1 << PW_CLOAKED))
	{
		if (!cent->cloaked)
		{
			cent->cloaked = qtrue;
			cent->uncloaking = cg.time + 2000;
		}
	}
	else if (cent && cent->cloaked)
	{
		cent->cloaked = qfalse;
		cent->uncloaking = cg.time + 2000;
	}

	if (cent && cent->uncloaking > cg.time)
	{//in the middle of cloaking
		if ((cg.snap->ps.fd.forcePowersActive & (1 << FP_SEE)) 
			&& cg.snap->ps.clientNum != cent->currentState.number)
		{//just draw him
			
											
							   
	  
			trap_R_AddRefEntityToScene( &legs );
		}
		else
		{
			float perc = (float)(cent->uncloaking - cg.time) / 2000.0f;
			if (( cent->currentState.powerups & ( 1 << PW_CLOAKED ))) 
			{//actually cloaking, so reverse it
				perc = 1.0f - perc;
			}

			if ( perc >= 0.0f && perc <= 1.0f )
			{
				legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
				legs.renderfx |= RF_RGB_TINT;
				legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2] = 255.0f * perc;
				legs.shaderRGBA[3] = 0;
				legs.customShader = cgs.media.cloakedShader;
			
											 
								
	  
				CG_AddSelfPowerOverlay(cent, &legs);

				legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2] = 255;
				legs.shaderRGBA[3] = 255 * (1.0f - perc); // let model alpha in
				legs.customShader = 0; // use regular skin
				legs.renderfx &= ~RF_RGB_TINT;
				legs.renderfx |= RF_FORCE_ENT_ALPHA;
				trap_R_AddRefEntityToScene( &legs );
			}
		}
	}
	else if (( cent && cent->currentState.powerups & ( 1 << PW_CLOAKED ))) 
	{//fully cloaked
		if ((cg.snap->ps.fd.forcePowersActive & (1 << FP_SEE)) 
			&& cg.snap->ps.clientNum != cent->currentState.number)
		{//just draw him
			
											
							   
	  
			trap_R_AddRefEntityToScene( &legs );
		}
		else
		{
			if (cg.renderingThirdPerson || cent->currentState.number != cg.predictedPlayerState.clientNum)
			{
				/*
				legs.renderfx = 0;//&= ~(RF_RGB_TINT|RF_ALPHA_FADE);
				legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2] = legs.shaderRGBA[3] = 255;
				legs.customShader = cgs.media.cloakedShader;

				legs.nonNormalizedAxes = qtrue;

				legs.modelScale[0] = 1.02f;
				legs.modelScale[1] = 1.02f;
				legs.modelScale[2] = 1.02f;
				VectorScale( legs.axis[0], legs.modelScale[0], legs.axis[0] );
				VectorScale( legs.axis[1], legs.modelScale[1], legs.axis[1] );
				VectorScale( legs.axis[2], legs.modelScale[2], legs.axis[2] );

				ScaleModelAxis(&legs);

				trap_R_AddRefEntityToScene( &legs );
				
				legs.modelScale[0] = 0.98f;
				legs.modelScale[1] = 0.98f;
				legs.modelScale[2] = 0.98f;
				VectorScale( legs.axis[0], legs.modelScale[0], legs.axis[0] );
				VectorScale( legs.axis[1], legs.modelScale[1], legs.axis[1] );
				VectorScale( legs.axis[2], legs.modelScale[2], legs.axis[2] );

				ScaleModelAxis(&legs);
				*/

				if (cg_shadows.integer != 2 && cgs.glconfig.stencilBits >= 4 && cg_renderToTextureFX.integer)
				{
					trap_R_SetRefractProp(1.0f, 0.0f, qfalse, qfalse); //don't need to do this every frame.. but..
					legs.customShader = 2; //crazy "refractive" shader
			
											  
								 
	  
					trap_R_AddRefEntityToScene( &legs );
					legs.customShader = 0;
				}
				else
				{ //stencil buffer's in use, sorry
					legs.renderfx = 0;//&= ~(RF_RGB_TINT|RF_ALPHA_FADE);
					legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2] = legs.shaderRGBA[3] = 255;
					legs.customShader = cgs.media.cloakedShader;
			
											  
								 
	  
					trap_R_AddRefEntityToScene( &legs );
					legs.customShader = 0;
				}
			}
		}
	}
	if(cent)
	{
	if ( !(cent->currentState.powerups & (1 << PW_CLOAKED)))
	{ //don't add the normal model if cloaked
		CG_CheckThirdPersonAlpha( cent, &legs );
			
										   
							  
	  
		trap_R_AddRefEntityToScene(&legs);
	}

	//cent->frame_minus2 = cent->frame_minus1;
	VectorCopy(cent->frame_minus1, cent->frame_minus2);
	
	if (cent->frame_minus1_refreshed)
	{
		cent->frame_minus2_refreshed = 1;
	}

	//cent->frame_minus1 = legs;
	VectorCopy(legs.origin, cent->frame_minus1);

	cent->frame_minus1_refreshed = 1;

	if (!cent->frame_hold_refreshed && (cent->currentState.powerups & (1 << PW_SPEEDBURST)))
	{
		cent->frame_hold_time = cg.time + 254;
	}

			
									  
	  
	if (cent->frame_hold_time >= cg.time)
	{
		refEntity_t reframe_hold;

		if (!cent->frame_hold_refreshed)
		{ //We're taking the ghoul2 instance from the original refent and duplicating it onto our refent alias so that we can then freeze the frame and fade it for the effect
			if (cent->frame_hold && trap_G2_HaveWeGhoul2Models(cent->frame_hold) &&
				cent->frame_hold != cent->ghoul2)
			{
				trap_G2API_CleanGhoul2Models(&(cent->frame_hold));
			}
			reframe_hold = legs;
			cent->frame_hold_refreshed = 1;
			reframe_hold.ghoul2 = NULL;
	
			trap_G2API_DuplicateGhoul2Instance(cent->ghoul2, &cent->frame_hold);

			//Set the animation to the current frame and freeze on end
			//trap_G2API_SetBoneAnim(cent->frame_hold.ghoul2, 0, "model_root", cent->frame_hold.frame, cent->frame_hold.frame, BONE_ANIM_OVERRIDE_FREEZE, 1.0f, cg.time, cent->frame_hold.frame, -1);
													
			trap_G2API_SetBoneAnim(cent->frame_hold, 0, "model_root", legs.frame, legs.frame, 0, 1.0f, cg.time, legs.frame, -1);
		}
		else
		{
			reframe_hold = legs;
			reframe_hold.ghoul2 = cent->frame_hold;
		}

		reframe_hold.renderfx |= RF_FORCE_ENT_ALPHA;
		reframe_hold.shaderRGBA[3] = (cent->frame_hold_time - cg.time);
		if (reframe_hold.shaderRGBA[3] > 254)
		{
			reframe_hold.shaderRGBA[3] = 254;
		}
		if (reframe_hold.shaderRGBA[3] < 1)
		{
			reframe_hold.shaderRGBA[3] = 1;
		}

		reframe_hold.ghoul2 = cent->frame_hold;
			
										   
									  
	  
		trap_R_AddRefEntityToScene(&reframe_hold);
	}
	else
	{
		cent->frame_hold_refreshed = 0;
	}


	if (cent->currentState.powerups & (1 << PW_SPHERESHIELDED))
	{
		if (!cent->sphereshielded)
		{
			cent->sphereshielded = qtrue;
			cent->unsphereshielding = cg.time + 2000;
		}
	}
	else if (cent->sphereshielded)
	{
		cent->sphereshielded = qfalse;
		cent->unsphereshielding = cg.time + 2000;
	}

	if (cent->unsphereshielding > cg.time)
	{//in the middle of cloaking
			float perc2 = (float)(cent->unsphereshielding - cg.time) / 2000.0f;
			if (( cent->currentState.powerups & ( 1 << PW_SPHERESHIELDED ))) 
			{//actually cloaking, so reverse it
				perc2 = 1.0f - perc2;
			}

			if ( perc2 >= 0.0f && perc2 <= 1.0f )
			{
			CG_DrawPlayerSphere(cent, cent->lerpOrigin, 1.25f, CG_SphereShieldShader(cent, ci));
			}
	}
	else if (( cent->currentState.powerups & ( 1 << PW_SPHERESHIELDED ))) 
	{//fully cloaked
			if (cg.renderingThirdPerson || cent->currentState.number != cg.predictedPlayerState.clientNum)
			{
				/*
				legs.renderfx = 0;//&= ~(RF_RGB_TINT|RF_ALPHA_FADE);
				legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2] = legs.shaderRGBA[3] = 255;
				legs.customShader = cgs.media.cloakedShader;

				legs.nonNormalizedAxes = qtrue;

				legs.modelScale[0] = 1.02f;
				legs.modelScale[1] = 1.02f;
				legs.modelScale[2] = 1.02f;
				VectorScale( legs.axis[0], legs.modelScale[0], legs.axis[0] );
				VectorScale( legs.axis[1], legs.modelScale[1], legs.axis[1] );
				VectorScale( legs.axis[2], legs.modelScale[2], legs.axis[2] );

				ScaleModelAxis(&legs);

				trap_R_AddRefEntityToScene( &legs );
				
				legs.modelScale[0] = 0.98f;
				legs.modelScale[1] = 0.98f;
				legs.modelScale[2] = 0.98f;
				VectorScale( legs.axis[0], legs.modelScale[0], legs.axis[0] );
				VectorScale( legs.axis[1], legs.modelScale[1], legs.axis[1] );
				VectorScale( legs.axis[2], legs.modelScale[2], legs.axis[2] );

				ScaleModelAxis(&legs);
				*/
			
			CG_DrawPlayerSphere(cent, cent->lerpOrigin, 1.25f, CG_SphereShieldShader(cent, ci));
				
			}
		
		}
	 
	//
	// add the gun / barrel / flash
	//
	if (cent->currentState.weapon != WP_EMPLACED_GUN)
	{
		CG_AddPlayerWeapon( &legs, NULL, cent, ci->team, rootAngles, qtrue,qfalse );
		if((cent->currentState.eFlags & EF_DUAL_WEAPONS) 
			&& cent->currentState.weapon == WP_BRYAR_PISTOL)
			CG_AddPlayerWeapon(&legs,NULL,cent,ci->team,rootAngles,qtrue,qtrue);
		else if((cent->currentState.eFlags & EF_DUAL_WEAPONS) 
			&& cent->currentState.weapon == WP_BRYAR_OLD)
			CG_AddPlayerWeapon(&legs,NULL,cent,ci->team,rootAngles,qtrue,qtrue);
		else if((cent->currentState.eFlags & EF_DUAL_WEAPONS) 
			&& cent->currentState.weapon == WP_STUN_BATON)
			CG_AddPlayerWeapon(&legs,NULL,cent,ci->team,rootAngles,qtrue,qtrue);
	}
	
	// add powerups floating behind the player
	CG_PlayerPowerups( cent, &legs );
	}
	//[TrueView]
	if (cent && (cent->currentState.forcePowersActive & (1 << FP_RAGE)) &&
		(cg.renderingThirdPerson || cent->currentState.number != cg.snap->ps.clientNum
		|| cg_trueguns.integer || cg.predictedPlayerState.weapon == WP_SABER
		|| cg.predictedPlayerState.weapon == WP_MELEE))
	//if ((cent->currentState.forcePowersActive & (1 << FP_RAGE)) &&
	//	(cg.renderingThirdPerson || cent->currentState.number != cg.snap->ps.clientNum))
	//[/TrueView]
	{
	if (cent->currentState.userInt3 & (1 << FLAG_RAGE2))
	{
		//legs.customShader = cgs.media.rageShader;
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.renderfx &= ~RF_MINLIGHT;

		legs.renderfx |= RF_RGB_TINT;
		legs.shaderRGBA[0] = 0;
		legs.shaderRGBA[1] = 255;
		legs.shaderRGBA[2] = 255;
		legs.shaderRGBA[3] = 255;

		if ( rand() & 1 )
		{
			legs.customShader = cgs.media.electricBodyShader;	
		}
		else
		{
			legs.customShader = cgs.media.electricBody2Shader;
		}

		CG_AddSelfPowerOverlay(cent, &legs);
	}
	else
	{
		//legs.customShader = cgs.media.rageShader;
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.renderfx &= ~RF_MINLIGHT;

		legs.renderfx |= RF_RGB_TINT;
		legs.shaderRGBA[0] = 255;
		legs.shaderRGBA[1] = legs.shaderRGBA[2] = 0;
		legs.shaderRGBA[3] = 255;

		if ( rand() & 1 )
		{
			legs.customShader = cgs.media.electricBodyShader;	
		}
		else
		{
			legs.customShader = cgs.media.electricBody2Shader;
		}

			
										   
							  
	  
		CG_AddSelfPowerOverlay(cent, &legs);
	}
	}

	if ( cent && CG_TeamPowerEffectActive( cent, 6 ) )
	{ //aborb is represented by blue..
		legs.shaderRGBA[0] = 255;
		legs.shaderRGBA[1] = 255;
		legs.shaderRGBA[2] = 255;
		legs.shaderRGBA[3] = 0;

		legs.renderfx &= ~RF_RGB_TINT;
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.customShader = cgs.media.playerShieldDamage;
		
		CG_AddSelfPowerOverlay(cent, &legs);
	}
	
	if ( cent && CG_TeamPowerEffectActive( cent, 7 ) )
	{ //aborb is represented by blue..
		legs.shaderRGBA[0] = 255;
		legs.shaderRGBA[1] = 128;
		legs.shaderRGBA[2] = 0;
		legs.shaderRGBA[3] = 0;

		legs.renderfx &= ~RF_RGB_TINT;
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.customShader = cgs.media.playerShieldDamage;
		
		CG_AddSelfPowerOverlay(cent, &legs);
	}
	



	if ( cent && (cent->currentState.eFlags & EF_DEAD) )
	{
		cent->teamPowerEffectTimes[9] = 0;
		cent->teamPowerEffectTimes[10] = 0;
		if ( cent->teamPowerType == 9 || cent->teamPowerType == 10 )
		{
			cent->teamPowerEffectTime = 0;
		}
	}

	if ( cent && ( CG_TeamPowerEffectActive( cent, 9 ) || CG_TeamPowerEffectActive( cent, 10 ) ) )
	{
		int mindFxType;

		for ( mindFxType = 9; mindFxType <= 10; mindFxType++ )
		{
			fxHandle_t fxID;

			if ( !CG_TeamPowerEffectActive( cent, mindFxType ) )
			{
				continue;
			}

			fxID = (mindFxType == 9) ? cgs.effects.forceConfusion : cgs.effects.forceCorruption;
			if ( fxID )
			{
				vec3_t fxOrg;
				vec3_t fxDir = { 0.0f, 0.0f, 1.0f };

				// Keep Confusion/Corruption centered on the victim's head instead of using
				// a fixed body-height offset.  The old legs.origin + 58 placement could sit
				// too low/high on differently-scaled models and made the particles feel like
				// a full-body aura.  Prefer the head bolt, with the old position only as a
				// safe fallback.
				if ( cent->ghoul2 && ci && ci->bolt_head != -1 )
				{
					vec3_t tAng;

					VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );
					trap_G2API_GetBoltMatrix( cent->ghoul2, 0, ci->bolt_head, &boltMatrix,
						tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale );
					BG_GiveMeVectorFromMatrix( &boltMatrix, ORIGIN, fxOrg );
				}
				else
				{
					VectorCopy( legs.origin, fxOrg );
					fxOrg[2] += 58.0f;
				}

				// Slightly lift the center so the reduced EFX volume stays around the head
				// and face, not the neck/chest.
				fxOrg[2] += 4.0f;
				trap_FX_PlayEffectID( fxID, fxOrg, fxDir, -1, -1 );
			}
		}
	}


	if(cent && cent->currentState.powerups & ( 1 << PW_OVERLOADED ))
	{//while recovering from a parry, show a visual aid effect.	
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.renderfx &= ~RF_MINLIGHT;

		legs.renderfx |= RF_RGB_TINT;
		legs.shaderRGBA[0] = 255;
		legs.shaderRGBA[1] = 128;
		legs.shaderRGBA[2] = 0;
		legs.shaderRGBA[3] = 255;

		if ( rand() & 1 )
		{
			legs.customShader = cgs.media.electricBodyShader;	
		}
		else
		{
			legs.customShader = cgs.media.electricBody2Shader;
		}

		CG_AddSelfPowerOverlay(cent, &legs);
	}


	if (cg.snap && cent && !cg.snap->ps.duelInProgress && cent->currentState.bolt1 && !(cent->currentState.eFlags & EF_DEAD) && cent->currentState.number != cg.snap->ps.clientNum && (!cg.snap->ps.duelInProgress || cg.snap->ps.duelIndex != cent->currentState.number))
	{
		legs.shaderRGBA[0] = 50;
		legs.shaderRGBA[1] = 50;
		legs.shaderRGBA[2] = 255;

		legs.renderfx &= ~RF_RGB_TINT;
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.customShader = cgs.media.forceSightBubble;
		
			
										   
							  
	  
		trap_R_AddRefEntityToScene( &legs );
	}

	if ( cent && (CG_VehicleShouldDrawShields( cent ) //vehicle
		|| checkDroidShields && CG_VehicleShouldDrawShields( &cg_entities[cent->currentState.m_iVehicleNum] ) ))//droid in vehicle
	{//Vehicles have form-fitting shields
		Vehicle_t *pVeh = cent->m_pVehicle;
		if ( checkDroidShields )
		{
			pVeh = cg_entities[cent->currentState.m_iVehicleNum].m_pVehicle;
		}
		legs.shaderRGBA[0] = 255;
		legs.shaderRGBA[1] = 255;
		legs.shaderRGBA[2] = 255;
		legs.shaderRGBA[3] = 10.0f+(sin((float)(cg.time/4))*128.0f);//112.0 * ((cent->damageTime - cg.time) / MIN_SHIELD_TIME) + random()*16;

		legs.renderfx &= ~RF_RGB_TINT;
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;

		if ( pVeh 
			&& pVeh->m_pVehicleInfo
			&& pVeh->m_pVehicleInfo->shieldShaderHandle )
		{//use the vehicle-specific shader
			legs.customShader = pVeh->m_pVehicleInfo->shieldShaderHandle;
		}
		else
		{
			legs.customShader = cgs.media.playerShieldDamage;
		}
		
			
										   
							  
	  
		trap_R_AddRefEntityToScene( &legs );
	}
	//For now, these two are using the old shield shader. This is just so that you
	//can tell it apart from the JM/duel shaders, but it's still very obvious.
	if (cent && cent->currentState.forcePowersActive & (1 << FP_PROTECT))
	{ //aborb is represented by green..
	if(cent->currentState.userInt3 & (1 << FLAG_PROTECT2))
	{
			vec3_t efOrg;
			vec3_t tAng, fxAng;
			vec3_t axis[3];

			//VectorSet( tAng, 0, cent->pe.torso.yawAngle, 0 );
			VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

			trap_G2API_GetBoltMatrix(cent->ghoul2, 0, ci->bolt_motion, &boltMatrix, tAng, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);

			BG_GiveMeVectorFromMatrix(&boltMatrix, ORIGIN, efOrg);
			BG_GiveMeVectorFromMatrix(&boltMatrix, NEGATIVE_Y, fxAng);

 			axis[0][0] = boltMatrix.matrix[0][0];
 			axis[0][1] = boltMatrix.matrix[1][0];
		 	axis[0][2] = boltMatrix.matrix[2][0];

 			axis[1][0] = boltMatrix.matrix[0][1];
 			axis[1][1] = boltMatrix.matrix[1][1];
		 	axis[1][2] = boltMatrix.matrix[2][1];

 			axis[2][0] = boltMatrix.matrix[0][2];
 			axis[2][1] = boltMatrix.matrix[1][2];
		 	axis[2][2] = boltMatrix.matrix[2][2];

			//trap_FX_PlayEntityEffectID(trap_FX_RegisterEffect("force/confusion.efx"), efOrg, axis, cent->boltInfo, cent->currentState.number);
			trap_FX_PlayEntityEffectID(cgs.effects.forceDeathfield, efOrg, axis, -1, -1, -1, -1);
	}
	else
	{
		refEntity_t prot;
		
		memcpy(&prot, &legs, sizeof(prot));

		prot.shaderRGBA[0] = 0;
		prot.shaderRGBA[1] = 128;
		prot.shaderRGBA[2] = 0;
		prot.shaderRGBA[3] = 254;

		prot.renderfx &= ~RF_RGB_TINT;
		prot.renderfx &= ~RF_FORCE_ENT_ALPHA;
		prot.customShader = cgs.media.protectShader;

		/*
		if (!prot.modelScale[0] && !prot.modelScale[1] && !prot.modelScale[2])
		{
			prot.modelScale[0] = prot.modelScale[1] = prot.modelScale[2] = 1.0f;
		}
		VectorScale(prot.modelScale, 1.1f, prot.modelScale);
		prot.origin[2] -= 2.0f;
		ScaleModelAxis(&prot);
		*/

			
										   
							  
	  
		CG_AddSelfPowerOverlay(cent, &prot);
	}
	}
	//if (cent->currentState.forcePowersActive & (1 << FP_ABSORB))
	//Showing only when the power has been active (absorbed something) recently now, instead of always.
	//AND
	//always show if it is you with the absorb on
	if (cent && cent->currentState.number == cg.predictedPlayerState.clientNum && cg.predictedPlayerState.fd.forcePowersActive & (1<<FP_ABSORB))
	{
	if(cent->currentState.userInt3 & (1 << FLAG_ABSORB2))	
	{
		vec3_t axis[3];
		vec3_t tAng, fAng, fxDir;
		vec3_t efOrgL; //origin left hand
		vec3_t efOrgR; //origin right hand
		qhandle_t eyesBoltL, eyesBoltR;																		  

		VectorSet( tAng, cent->turAngles[PITCH], cent->turAngles[YAW], cent->turAngles[ROLL] );

		VectorSet( fAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0 );

		AngleVectors( fAng, fxDir, NULL, NULL );
		eyesBoltR = trap_G2API_AddBolt(cent->ghoul2, 0, "reye");
		eyesBoltL = trap_G2API_AddBolt(cent->ghoul2, 0, "leye");
			
			if (!gotREyeMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, eyesBoltR, &rEyeMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotRHandMatrix = qtrue;
			}					
			efOrgR[0] = rEyeMatrix.matrix[0][3]; //right hand matrix -> efOrgR
			efOrgR[1] = rEyeMatrix.matrix[1][3];
			efOrgR[2] = rEyeMatrix.matrix[2][3];

			if (!gotLEyeMatrix)
			{
				trap_G2API_GetBoltMatrix(cent->ghoul2, 0, eyesBoltL, &lEyeMatrix, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale);
				gotLHandMatrix = qtrue;
			}
			efOrgL[0] = lEyeMatrix.matrix[0][3]; //left hand matrix -> efOrgL
			efOrgL[1] = lEyeMatrix.matrix[1][3];
			efOrgL[2] = lEyeMatrix.matrix[2][3];
		


		AnglesToAxis(fAng, axis);

			//trap_FX_PlayEntityEffectID(trap_FX_RegisterEffect("force/confusion.efx"), efOrg, axis, cent->boltInfo, cent->currentState.number);
			trap_FX_PlayEntityEffectID(cgs.effects.forceDeathsight, efOrgR, axis, -1, -1, -1, -1);
			trap_FX_PlayEntityEffectID(cgs.effects.forceDeathsight, efOrgL, axis, -1, -1, -1, -1);

	}
	else
	{
		//aborb is represented by blue..
		legs.shaderRGBA[0] = 0;
		legs.shaderRGBA[1] = 0;
		legs.shaderRGBA[2] = 255;
		legs.shaderRGBA[3] = 255;

		legs.renderfx &= ~RF_RGB_TINT;
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.customShader = cgs.media.playerShieldDamage;
		
			
										   
							  
	  
		CG_AddSelfPowerOverlay(cent, &legs);
	}
	}

	if (cg.snap && cent && cent->currentState.isJediMaster && cg.snap->ps.clientNum != cent->currentState.number)
	{
		legs.shaderRGBA[0] = 100;
		legs.shaderRGBA[1] = 100;
		legs.shaderRGBA[2] = 255;

		legs.renderfx &= ~RF_RGB_TINT;
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.renderfx |= RF_NODEPTH;
		legs.customShader = cgs.media.forceShell;
		
		trap_R_AddRefEntityToScene( &legs );

		legs.renderfx &= ~RF_NODEPTH;
	}

	if (cg.snap && cent &&
		(((cg.snap->ps.fd.forcePowersActive & (1 << FP_SEE)) &&
		  cg.snap->ps.fd.forcePowerLevel[FP_SEE] >= FORCE_LEVEL_1) ||
		 CG_BinocularThermalShellActive() ||
		 CG_BinocularXRayShellActive()) &&
		cg.snap->ps.clientNum != cent->currentState.number && cg_auraShell.integer)
	{
		qboolean binocularThermal = CG_BinocularThermalShellActive();
		qboolean binocularXRay = CG_BinocularXRayShellActive();
		qboolean forceSeeShellAllowed = qtrue;
		vec3_t forceSeeDiff;
		float forceSeeDist = 0.0f;

		if ((cg.snap->ps.fd.forcePowersActive & (1 << FP_SEE)) &&
			!binocularThermal && !binocularXRay)
		{
			if (cg.snap->ps.fd.forcePowerLevel[FP_SEE] >= FORCE_LEVEL_3)
			{
				forceSeeDist = 1024.0f;
			}
			else if (cg.snap->ps.fd.forcePowerLevel[FP_SEE] == FORCE_LEVEL_2)
			{
				forceSeeDist = 512.0f;
			}
			else if (cg.snap->ps.fd.forcePowerLevel[FP_SEE] == FORCE_LEVEL_1)
			{
				forceSeeDist = 256.0f;
			}

			VectorSubtract(cent->lerpOrigin, cg.refdef.vieworg, forceSeeDiff);
			if (VectorLength(forceSeeDiff) > forceSeeDist)
			{
				forceSeeShellAllowed = qfalse;
			}
		}

		if (forceSeeShellAllowed)
		{
		if ( binocularXRay )
		{
			legs.shaderRGBA[0] = 195;
			legs.shaderRGBA[1] = 70;
			legs.shaderRGBA[2] = 255;
		}
		else if ( binocularThermal )
		{
			legs.shaderRGBA[0] = 255;
			legs.shaderRGBA[1] = 105;
			legs.shaderRGBA[2] = 20;
		}
		else
		{
			int faction = CG_SkinFaction(cent, ci);
			if (faction < 0) faction = 11;
			legs.shaderRGBA[0] = obpFactionRGB[faction][0];
			legs.shaderRGBA[1] = obpFactionRGB[faction][1];
			legs.shaderRGBA[2] = obpFactionRGB[faction][2];
		}

		{	// Only Force See level 3 and binocular x-ray can see through walls.
			qboolean forceSeeThroughWalls = (qboolean)((cg.snap->ps.fd.forcePowersActive & (1 << FP_SEE)) &&
				cg.snap->ps.fd.forcePowerLevel[FP_SEE] >= FORCE_LEVEL_3);

			legs.renderfx |= RF_MINLIGHT;
			if ( forceSeeThroughWalls || binocularXRay )
			{
				legs.renderfx |= RF_NODEPTH;
			}
			else
			{
				legs.renderfx &= ~RF_NODEPTH;
			}
		}

		legs.renderfx &= ~RF_RGB_TINT;
		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.customShader = cgs.media.sightShell;
		
			
										   
							  
	  
		trap_R_AddRefEntityToScene( &legs );
		}
	}



	if ( cent && CG_TeamPowerEffectActive( cent, 2 ) )
	{
		vec3_t tempAngles;

		if (random() > 0.4f )
		{
			// fade out over the last 500 ms
			int brightness = 255;
			

			legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
			legs.renderfx &= ~RF_MINLIGHT;

			legs.renderfx |= RF_RGB_TINT; 
			legs.shaderRGBA[0] = 160;
			legs.shaderRGBA[1] = 64;
			legs.shaderRGBA[2] = 255;
			legs.shaderRGBA[3] = 255;

			if ( rand() & 1 )
			{
				legs.customShader = cgs.media.electricBodyShader;	
			}
			else
			{
				legs.customShader = cgs.media.electricBody2Shader;
			}

			
											
							   
	  
			trap_R_AddRefEntityToScene( &legs );

			if ( random() > 0.9f )
				trap_S_StartSound ( NULL, cent->currentState.number, CHAN_AUTO, cgs.media.crackleSound );
		}

		VectorSet(tempAngles, 0, cent->lerpAngles[YAW], 0);
		CG_ForceElectrocution( cent, legs.origin, tempAngles, cgs.media.boltShader2, qfalse );
	}

	if ( cent && CG_TeamPowerEffectActive( cent, 3 ) )
	{
		vec3_t tempAngles;

		if (random() > 0.4f )
		{
			// fade out over the last 500 ms
			int brightness = 255;
			

			legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
			legs.renderfx &= ~RF_MINLIGHT;

			legs.renderfx |= RF_RGB_TINT; 
			legs.shaderRGBA[1] = 255;
			legs.shaderRGBA[0] = legs.shaderRGBA[2] = 0;
			legs.shaderRGBA[3] = 255;

			if ( rand() & 1 )
			{
				legs.customShader = cgs.media.electricBodyShader;	
			}
			else
			{
				legs.customShader = cgs.media.electricBody2Shader;
			}

			
											
							   
	  
			trap_R_AddRefEntityToScene( &legs );

			if ( random() > 0.9f )
				trap_S_StartSound ( NULL, cent->currentState.number, CHAN_AUTO, cgs.media.crackleSound );
		}

		VectorSet(tempAngles, 0, cent->lerpAngles[YAW], 0);
		CG_ForceElectrocution( cent, legs.origin, tempAngles, cgs.media.boltShader3, qfalse );
	}
	
	if ( cent && CG_TeamPowerEffectActive( cent, 4 ) )
	{
		vec3_t tempAngles;

		if (random() > 0.4f )
		{
			// fade out over the last 500 ms
			int brightness = 255;
			

			legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
			legs.renderfx &= ~RF_MINLIGHT;

			legs.renderfx |= RF_RGB_TINT; 
			legs.shaderRGBA[0] = 160;
			legs.shaderRGBA[1] = 64;
			legs.shaderRGBA[2] = 255;
			legs.shaderRGBA[3] = 255;

			if ( rand() & 1 )
			{
				legs.customShader = cgs.media.electricBodyShader;	
			}
			else
			{
				legs.customShader = cgs.media.electricBody2Shader;
			}

			
											
							   
	  
			trap_R_AddRefEntityToScene( &legs );

			if ( random() > 0.9f )
				trap_S_StartSound ( NULL, cent->currentState.number, CHAN_AUTO, cgs.media.crackleSound );
		}

		VectorSet(tempAngles, 0, cent->lerpAngles[YAW], 0);
		CG_ForceElectrocution( cent, legs.origin, tempAngles, cgs.media.boltShader2, qfalse );
	}
	// Electricity
	//------------------------------------------------
	if (cent &&  cent->currentState.emplacedOwner > cg.time ) 
	{
		int	dif = cent->currentState.emplacedOwner - cg.time;
		vec3_t tempAngles;

		if ( dif > 0 && random() > 0.4f )
		{
			// fade out over the last 500 ms
			int brightness = 255;
			
			if ( dif < 500 )
			{
				brightness = floor((dif - 500.0f) / 500.0f * 255.0f );
			}

			legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
			legs.renderfx &= ~RF_MINLIGHT;

			legs.renderfx |= RF_RGB_TINT;
			legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2] = brightness;
			legs.shaderRGBA[3] = 255;

			if ( rand() & 1 )
			{
				legs.customShader = cgs.media.electricBodyShader;	
			}
			else
			{
				legs.customShader = cgs.media.electricBody2Shader;
			}

			
											
							   
	  
			trap_R_AddRefEntityToScene( &legs );

			if ( random() > 0.9f )
				trap_S_StartSound ( NULL, cent->currentState.number, CHAN_AUTO, cgs.media.crackleSound );
		}

		VectorSet(tempAngles, 0, cent->lerpAngles[YAW], 0);
		CG_ForceElectrocution( cent, legs.origin, tempAngles, cgs.media.boltShader, qfalse );
	} 




	if (cent && cent->currentState.powerups & (1 << PW_SHIELDHIT))
	{
		/*
		legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2] = 255.0f * 0.5f;//t;
		legs.shaderRGBA[3] = 255;
		legs.renderfx &= ~RF_ALPHA_FADE;
		legs.renderfx |= RF_RGB_TINT;
		*/

		legs.shaderRGBA[0] = legs.shaderRGBA[1] = legs.shaderRGBA[2] = Q_irand(1, 255);

		legs.renderfx &= ~RF_FORCE_ENT_ALPHA;
		legs.renderfx &= ~RF_MINLIGHT;
		legs.renderfx &= ~RF_RGB_TINT;
		legs.customShader = cgs.media.playerShieldDamage;
		
			
										   
							  
	  
		trap_R_AddRefEntityToScene( &legs );
	}
#if 0
endOfCall:
	
	if (cgBoneAnglePostSet.refreshSet)
	{
		trap_G2API_SetBoneAngles(cgBoneAnglePostSet.ghoul2, cgBoneAnglePostSet.modelIndex, cgBoneAnglePostSet.boneName,
			cgBoneAnglePostSet.angles, cgBoneAnglePostSet.flags, cgBoneAnglePostSet.up, cgBoneAnglePostSet.right,
			cgBoneAnglePostSet.forward, cgBoneAnglePostSet.modelList, cgBoneAnglePostSet.blendTime, cgBoneAnglePostSet.currentTime);

		cgBoneAnglePostSet.refreshSet = qfalse;
	}
#endif
}


//=====================================================================

/*
===============
CG_ResetPlayerEntity

A player just came into view or teleported, so reset all animation info
===============
*/
void CG_ResetPlayerEntity( centity_t *cent ) 
{
	clientInfo_t *ci;
	int i = 0;
	int j = 0;

	cent->muzzleEffectTime[0] = cent->muzzleEffectTime[1] = -1;

//	cent->errorTime = -99999;		// guarantee no error decay added
//	cent->extrapolated = qfalse;	

	if (cent->currentState.eType == ET_NPC)
	{
		if (cent->currentState.NPC_class == CLASS_VEHICLE &&
			cent->m_pVehicle &&
			cent->m_pVehicle->m_pVehicleInfo->type == VH_FIGHTER &&
			cg.predictedPlayerState.m_iVehicleNum &&
			cent->currentState.number == cg.predictedPlayerState.m_iVehicleNum)
		{ //holy hackery, batman!
			//I don't think this will break anything. But really, do I ever?
			return;
		}

		if (!cent->npcClient)
		{
			CG_CreateNPCClient(&cent->npcClient); //allocate memory for it

			if (!cent->npcClient)
			{
				assert(0);
				return;
			}

			memset(cent->npcClient, 0, sizeof(clientInfo_t));
			cent->npcClient->ghoul2Model = NULL;
			//[CoOp]
			//figure out the gender for this model
			cent->npcClient->gender = FindGender(CG_ConfigString( CS_MODELS+cent->currentState.modelindex ), cent);
			//[/CoOp]
		}

		ci = cent->npcClient;

		assert(ci);

		//just force these guys to be set again, it won't hurt anything if they're
		//already set.
		cent->npcLocalSurfOff = 0;
		cent->npcLocalSurfOn = 0;
	}
	else
	{
		ci = &cgs.clientinfo[ cent->currentState.clientNum ];
	}

	while (i < MAX_SABERS)
	{
		j = 0;
		while (j < ci->saber[i].numBlades)
		{
			ci->saber[i].blade[j].trail.lastTime = -20000;
			j++;
		}
		i++;
	}

	ci->facial_blink = -1;
	ci->facial_frown = 0;
	ci->facial_aux = 0;
	ci->superSmoothTime = 0;

	//reset lerp origin smooth point
	VectorCopy(cent->lerpOrigin, cent->beamEnd);

	if (cent->currentState.eType != ET_NPC ||
		!(cent->currentState.eFlags & EF_DEAD))
	{
		CG_ClearLerpFrame( cent, ci, &cent->pe.legs, cent->currentState.legsAnim, qfalse);
		CG_ClearLerpFrame( cent, ci, &cent->pe.torso, cent->currentState.torsoAnim, qtrue);

		BG_EvaluateTrajectory( &cent->currentState.pos, cg.time, cent->lerpOrigin );
		BG_EvaluateTrajectory( &cent->currentState.apos, cg.time, cent->lerpAngles );

//		VectorCopy( cent->lerpOrigin, cent->rawOrigin );
		VectorCopy( cent->lerpAngles, cent->rawAngles );

		memset( &cent->pe.legs, 0, sizeof( cent->pe.legs ) );
		cent->pe.legs.yawAngle = cent->rawAngles[YAW];
		cent->pe.legs.yawing = qfalse;
		cent->pe.legs.pitchAngle = 0;
		cent->pe.legs.pitching = qfalse;

		memset( &cent->pe.torso, 0, sizeof( cent->pe.torso ) );
		cent->pe.torso.yawAngle = cent->rawAngles[YAW];
		cent->pe.torso.yawing = qfalse;
		cent->pe.torso.pitchAngle = cent->rawAngles[PITCH];
		cent->pe.torso.pitching = qfalse;

		if (cent->currentState.eType == ET_NPC)
		{ //just start them off at 0 pitch
			cent->pe.torso.pitchAngle = 0;
		}

		if ((cent->ghoul2 == NULL) && ci->ghoul2Model && trap_G2_HaveWeGhoul2Models(ci->ghoul2Model))
		{
			trap_G2API_DuplicateGhoul2Instance(ci->ghoul2Model, &cent->ghoul2);
			cent->weapon = 0;
			cent->ghoul2weapon = NULL;

			//Attach the instance to this entity num so we can make use of client-server
			//shared operations if possible.
			trap_G2API_AttachInstanceToEntNum(cent->ghoul2, cent->currentState.number, qfalse);

			if (trap_G2API_AddBolt(cent->ghoul2, 0, "face") == -1)
			{ //check now to see if we have this bone for setting anims and such
				cent->noFace = qtrue;
			}

			cent->localAnimIndex = CG_G2SkelForModel(cent->ghoul2);
			//[ANIMEVENTS]
			//This will probably cause NPCs that use this code path to use their 
			//skeleton's animevent instead of their actual models.  Fortunately, I don't
			//think NPCs ever go thru here anyway.
			if (cent->currentState.eType == ET_NPC && cent->currentState.NPC_class != CLASS_VEHICLE)
				assert(0 && "NPCs lose their anim events2?\n");				   
			cent->eventAnimIndex = CG_ParseAnimationEvtFile( va("models/players/%s/", ci->modelName), cent->localAnimIndex, cgNumAnimEvents );
			//cent->eventAnimIndex = CG_G2EvIndexForModel(cent->ghoul2, cent->localAnimIndex);
			//[/ANIMEVENTS]

			//CG_CopyG2WeaponInstance(cent->currentState.weapon, ci->ghoul2Model);
			//cent->weapon = cent->currentState.weapon;
		}
	}

	//do this to prevent us from making a saber unholster sound the first time we enter the pvs
	if (cent->currentState.number != cg.predictedPlayerState.clientNum &&
		cent->currentState.weapon == WP_SABER &&
		cent->weapon != cent->currentState.weapon)
	{
		cent->weapon = cent->currentState.weapon;
		if (cent->ghoul2 && ci->ghoul2Model)
		{
			CG_CopyG2WeaponInstance(cent, cent->currentState.weapon, cent->ghoul2);
			cent->ghoul2weapon = CG_G2WeaponInstance(cent, cent->currentState.weapon);
		}
		if (!cent->currentState.saberHolstered)
		{ //if not holstered set length and desired length for both blades to full right now.
			BG_SI_SetDesiredLength(&ci->saber[0], 0, -1);
			BG_SI_SetDesiredLength(&ci->saber[1], 0, -1);

			i = 0;
			while (i < MAX_SABERS)
			{
				j = 0;
				while (j < ci->saber[i].numBlades)
				{
					ci->saber[i].blade[j].length = ci->saber[i].blade[j].lengthMax;
					j++;
				}
				i++;
			}
		}
	}


	if ( cg_debugPosition.integer ) {
		CG_Printf("%i ResetPlayerEntity yaw=%i\n", cent->currentState.number, cent->pe.torso.yawAngle );
	}
}

