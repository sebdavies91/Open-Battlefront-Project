// These utilities are meant for strictly non-player, non-team NPCs.  
// These functions are in their own file because they are only intended
// for use with NPCs who's logic has been overriden from the original
// AI code, and who's code resides in files with the AI_ prefix.

#include "b_local.h"
#include "g_nav.h"

#define	MAX_RADIUS_ENTS		OBP_MAX_SPATIAL_QUERY_ENTITIES	// OBP R79: crowded 64-actor query headroom
#define	DEFAULT_RADIUS		45

/* OBP R82: squad/group maintenance is intentionally cheaper than combat think.
 * The per-frame processed flag is still reset every server frame, but expensive
 * membership validation/merge/morale work is staggered across groups. */
#define OBP_NPC_GROUP_REFRESH_BASE_MSEC 100
#define OBP_NPC_GROUP_REFRESH_JITTER_MSEC 63
static int obp_groupNextRefresh[MAX_FRAME_GROUPS];

extern vmCvar_t		d_noGroupAI;
extern qboolean G_ValidEnemy( gentity_t *self, gentity_t *enemy );
qboolean AI_ValidateGroupMember( AIGroupInfo_t *group, gentity_t *member );

extern void G_TestLine(vec3_t start, vec3_t end, int color, int time);

/*
-------------------------
AI_GetGroupSize
-------------------------
*/

int	AI_GetGroupSize( vec3_t origin, int radius, npcteam_t playerTeam, gentity_t *avoid )
{
	int			radiusEnts[ MAX_RADIUS_ENTS ];
	gentity_t	*check;
	vec3_t		mins, maxs;
	int			numEnts, realCount = 0;
	int			i;
	int			j;

	//Setup the bbox to search in
	for ( i = 0; i < 3; i++ )
	{
		mins[i] = origin[i] - radius;
		maxs[i] = origin[i] + radius;
	}

	//Get the number of entities in a given space
	numEnts = trap_EntitiesInBox( mins, maxs, radiusEnts, MAX_RADIUS_ENTS );

	//Cull this list
	for ( j = 0; j < numEnts; j++ )
	{
		check = &g_entities[radiusEnts[j]];

		//Validate clients
		if ( check->client == NULL )
			continue;

		//Skip the requested avoid ent if present
		if ( ( avoid != NULL ) && ( check == avoid ) )
			continue;

		//Must be on the same team
		if ( check->client->playerTeam != playerTeam )
			continue;

		//Must be alive
		if ( check->health <= 0 )
			continue;

		realCount++;
	}

	return realCount;
}

//Overload

int AI_GetGroupSize2( gentity_t *ent, int radius )
{
	if ( ( ent == NULL ) || ( ent->client == NULL ) )
		return -1;

	return AI_GetGroupSize( ent->r.currentOrigin, radius, ent->client->playerTeam, ent );
}

extern int NAV_FindClosestWaypointForPoint( gentity_t *ent, vec3_t point );
int AI_ClosestGroupEntityNumToPoint( AIGroupInfo_t *group, vec3_t point )
{
	int	markerWP = WAYPOINT_NONE;
	int	cost, bestCost = Q3_INFINITE;
	int	closest = ENTITYNUM_NONE;
	int i;
	
	if ( group == NULL || group->numGroup <= 0 )
	{
		return ENTITYNUM_NONE;
	}

	markerWP = NAV_FindClosestWaypointForPoint( &g_entities[group->member[0].number], point );

	if ( markerWP == WAYPOINT_NONE )
	{
		return ENTITYNUM_NONE;
	}

	for ( i = 0; i < group->numGroup; i++ )
	{
		cost = trap_Nav_GetPathCost( group->member[i].waypoint, markerWP );
		if ( cost < bestCost )
		{
			bestCost = cost;
			closest = group->member[i].number;
		}
	}

	return closest;
}

void AI_SetClosestBuddy( AIGroupInfo_t *group )
{
	int	i, j;
	int	dist, bestDist;

	for ( i = 0; i < group->numGroup; i++ )
	{
		group->member[i].closestBuddy = ENTITYNUM_NONE;

		bestDist = Q3_INFINITE;
		for ( j = 0; j < group->numGroup; j++ )
		{
			dist = DistanceSquared( g_entities[group->member[i].number].r.currentOrigin, g_entities[group->member[j].number].r.currentOrigin );
			if ( dist < bestDist )
			{
				bestDist = dist;
				group->member[i].closestBuddy = group->member[j].number;
			}
		}
	}
}

void AI_SortGroupByPathCostToEnemy( AIGroupInfo_t *group )
{
	AIGroupMember_t bestMembers[MAX_GROUP_MEMBERS];
	int				i, j, k;
	qboolean		sort = qfalse;

	if ( group->enemy != NULL )
	{//FIXME: just use enemy->waypoint?
		group->enemyWP = NAV_FindClosestWaypointForEnt( group->enemy, WAYPOINT_NONE );
	}
	else
	{
		group->enemyWP = WAYPOINT_NONE;
	}

	for ( i = 0; i < group->numGroup; i++ )
	{
		if ( group->enemyWP == WAYPOINT_NONE )
		{//FIXME: just use member->waypoint?
			group->member[i].waypoint = WAYPOINT_NONE;
			group->member[i].pathCostToEnemy = Q3_INFINITE;
		}
		else
		{//FIXME: just use member->waypoint?
			group->member[i].waypoint = NAV_FindClosestWaypointForEnt( group->enemy, WAYPOINT_NONE );
			if ( group->member[i].waypoint != WAYPOINT_NONE )
			{
				group->member[i].pathCostToEnemy = trap_Nav_GetPathCost( group->member[i].waypoint, group->enemyWP );
				//at least one of us has a path, so do sorting
				sort = qtrue;
			}
			else
			{
				group->member[i].pathCostToEnemy = Q3_INFINITE;
			}
		}
	}
	//Now sort
	if ( sort )
	{
		//initialize bestMembers data
		for ( j = 0; j < group->numGroup; j++ )
		{
			bestMembers[j].number = ENTITYNUM_NONE;
		}

		for ( i = 0; i < group->numGroup; i++ )
		{
			for ( j = 0; j < group->numGroup; j++ )
			{
				if (bestMembers[j].number != ENTITYNUM_NONE)
				{//slot occupied
					if (group->member[i].pathCostToEnemy < bestMembers[j].pathCostToEnemy)
					{//this guy has a shorter path than the one currently in this spot, bump him and put myself in here
						for (k = group->numGroup; k > j; k--)
						{
							memcpy(&bestMembers[k], &bestMembers[k - 1], sizeof(bestMembers[k]));
						}
						memcpy(&bestMembers[j], &group->member[i], sizeof(bestMembers[j]));
						break;
					}
				}
				else
				{//slot unoccupied, reached end of list, throw self in here
					memcpy(&bestMembers[j], &group->member[i], sizeof(bestMembers[j]));
					break;
				}
			}
		}

		//Okay, now bestMembers is a sorted list, just copy it into group->members
		for ( i = 0; i < group->numGroup; i++ )
		{
			memcpy( &group->member[i], &bestMembers[i], sizeof( group->member[i] ) );
		}
	}
}

qboolean AI_FindSelfInPreviousGroup( gentity_t *self )
{//go through other groups made this frame and see if any of those contain me already
	int	i, j;

	/* OBP R95 C6011 hotfix: the complete-search fallback below also dereferences self and
	 * self->NPC, so validate them once for the whole function.  Valid NPC
	 * grouping behaviour is unchanged; malformed/non-NPC callers simply fail. */
	if ( !self || !self->NPC )
	{
		return qfalse;
	}

	/* OBP R82: most grouped NPCs already carry the correct level.groups pointer.
	 * Validate that pointer first instead of re-walking every group's members.
	 * We still fall back to the original complete search if it is stale. */
	if ( self->NPC->group )
	{
		for ( i = 0; i < MAX_FRAME_GROUPS; i++ )
		{
			if ( self->NPC->group != &level.groups[i] )
			{
				continue;
			}
			if ( level.groups[i].numGroup > 0 )
			{
				for ( j = 0; j < level.groups[i].numGroup; j++ )
				{
					if ( level.groups[i].member[j].number == self->s.number )
					{
						obp_aiNpcGroupFastHits++;
						return qtrue;
					}
				}
			}
			self->NPC->group = NULL;
			break;
		}
	}

	obp_aiNpcGroupFullSearches++;
	for ( i = 0; i < MAX_FRAME_GROUPS; i++ )
	{
		if ( level.groups[i].numGroup )//&& level.groups[i].enemy != NULL )
		{//check this one
			for ( j = 0; j < level.groups[i].numGroup; j++ )
			{
				if ( level.groups[i].member[j].number == self->s.number )
				{
					self->NPC->group = &level.groups[i];
					return qtrue;
				}
			}
		}
	}
	return qfalse;
}

void AI_InsertGroupMember( AIGroupInfo_t *group, gentity_t *member )
{
	int i;

	/* OBP R95 C6011 hotfix: this helper updates member->NPC state in every successful path.
	 * Reject invalid input up front so the group array/state cannot be partially
	 * modified and so member->NPC is guaranteed valid for the code below. */
	if ( !group || !member || !member->NPC )
	{
		return;
	}

	//okay, you know what?  Check this damn group and make sure we're not already in here!
	for ( i = 0; i < group->numGroup; i++ )
	{
		if ( group->member[i].number == member->s.number )
		{//already in here
			break;
		}
	}
	if ( i < group->numGroup )
	{//found him in group already
	}
	else
	{//add him in
		if ( group->numGroup >= MAX_GROUP_MEMBERS )
		{
			return; // OBP R79: never write past the expanded 64-member group array
		}
		group->member[group->numGroup++].number = member->s.number;
		group->numState[member->NPC->squadState]++;
	}
	if ( !group->commander || !group->commander->NPC || (member->NPC->rank > group->commander->NPC->rank) )
	{//keep track of highest rank
		group->commander = member;
	}
	member->NPC->group = group;
}

qboolean AI_TryJoinPreviousGroup( gentity_t *self )
{//go through other groups made this frame and see if any of those have the same enemy as me... if so, add me in!
	int	i;
	for ( i = 0; i < MAX_FRAME_GROUPS; i++ )
	{
		if ( level.groups[i].numGroup 
			&& level.groups[i].numGroup < MAX_GROUP_MEMBERS 
			//&& level.groups[i].enemy != NULL 
			&& level.groups[i].enemy == self->enemy )
		{//has members, not full and has my enemy
			if ( AI_ValidateGroupMember( &level.groups[i], self ) )
			{//I am a valid member for this group
				AI_InsertGroupMember( &level.groups[i], self );
				return qtrue;
			}
		}
	}
	return qfalse;
}

qboolean AI_GetNextEmptyGroup( gentity_t *self )
{
	int i;

	if ( AI_FindSelfInPreviousGroup( self ) )
	{//already in one, no need to make a new one
		return qfalse;
	}

	if ( AI_TryJoinPreviousGroup( self ) )
	{//try to just put us in one that already exists
		return qfalse;
	}
	
	//okay, make a whole new one, then
	for ( i = 0; i < MAX_FRAME_GROUPS; i++ )
	{
		if ( !level.groups[i].numGroup )
		{//make a new one
			self->NPC->group = &level.groups[i];
			return qtrue;
		}
	}

	//if ( i >= MAX_FRAME_GROUPS )
	{//WTF?  Out of groups!
		self->NPC->group = NULL;
		return qfalse;
	}
}

qboolean AI_ValidateNoEnemyGroupMember( AIGroupInfo_t *group, gentity_t *member )
{
	vec3_t center;

	if ( !group )
	{
		return qfalse;
	}
	if ( group->commander )
	{
		VectorCopy( group->commander->r.currentOrigin, center );
	}
	else
	{//hmm, just pick the first member
		if ( group->member[0].number < 0 || group->member[0].number >= ENTITYNUM_WORLD )
		{
			return qfalse;
		}
		VectorCopy( g_entities[group->member[0].number].r.currentOrigin, center );
	}
	//FIXME: maybe it should be based on the center of the mass of the group, not the commander?
	if ( DistanceSquared( center, member->r.currentOrigin ) > 147456/*384*384*/ )
	{
		return qfalse;
	}
	if ( !trap_InPVS( member->r.currentOrigin, center ) )
	{//not within PVS of the group enemy
		return qfalse;
	}
	return qtrue;
}

qboolean AI_ValidateGroupMember( AIGroupInfo_t *group, gentity_t *member )
{
	//Validate ents
	if ( member == NULL )
		return qfalse;

	//Validate clients
	if ( member->client == NULL )
		return qfalse;

	//Validate NPCs
	if ( member->NPC == NULL )
		return qfalse;

	//must be aware
	if ( member->NPC->confusionTime > level.time )
		return qfalse;

	//must be allowed to join groups
	if ( member->NPC->scriptFlags&SCF_NO_GROUPS )
		return qfalse;

	//Must not be in another group
	if ( member->NPC->group != NULL && member->NPC->group != group )
	{//FIXME: if that group's enemy is mine, why not absorb that group into mine?
		return qfalse;
	}

	//Must be alive
	if ( member->health <= 0 )
		return qfalse;

	//can't be in an emplaced gun
//	if( member->s.eFlags & EF_LOCKED_TO_WEAPON )
//		return qfalse;
	//rwwFIXMEFIXME: support this flag

	//Must be on the same team
	if ( member->client->playerTeam != group->team )
		return qfalse;

	if ( member->client->ps.weapon == WP_SABER ||//!= self->s.weapon )
		member->client->ps.weapon == WP_THERMAL ||
		member->client->ps.weapon == WP_DISRUPTOR ||
		member->client->ps.weapon == WP_EMPLACED_GUN ||
//		member->client->ps.weapon == WP_BOT_LASER ||		// Probe droid	- Laser blast
		member->client->ps.weapon == WP_STUN_BATON ||
		member->client->ps.weapon == WP_TURRET /*||			// turret guns 
		member->client->ps.weapon == WP_ATST_MAIN ||
		member->client->ps.weapon == WP_ATST_SIDE ||
		member->client->ps.weapon == WP_TIE_FIGHTER*/ )
	{//not really a squad-type guy
		return qfalse;
	}

	if ( member->client->NPC_class == CLASS_ATST ||
		member->client->NPC_class == CLASS_PROBE ||
		member->client->NPC_class == CLASS_SEEKER  ||
		member->client->NPC_class == CLASS_REMOTE ||
		member->client->NPC_class == CLASS_SENTRY ||
		member->client->NPC_class == CLASS_INTERROGATOR ||
		member->client->NPC_class == CLASS_MINEMONSTER ||
		member->client->NPC_class == CLASS_HOWLER ||
		member->client->NPC_class == CLASS_MARK1 ||
		member->client->NPC_class == CLASS_MARK2 )
	{//these kinds of enemies don't actually use this group AI
		return qfalse;
	}

	//should have same enemy
	if ( member->enemy != group->enemy )
	{
		if ( member->enemy != NULL )
		{//he's fighting someone else, leave him out
			return qfalse;
		}
		if ( !trap_InPVS( member->r.currentOrigin, group->enemy->r.currentOrigin ) )
		{//not within PVS of the group enemy
			return qfalse;
		}
	}
	else if ( group->enemy == NULL )
	{//if the group is a patrol group, only take those within the room and radius
		if ( !AI_ValidateNoEnemyGroupMember( group, member ) )
		{
			return qfalse;
		}
	}
	//must be actually in combat mode
	if ( !TIMER_Done( member, "interrogating" ) )
		return qfalse;
	//FIXME: need to have a route to enemy and/or clear shot?
	return qtrue;
}

/*
-------------------------
AI_GetGroup
-------------------------
*/
//#define MAX_WAITERS	128
void AI_GetGroup( gentity_t *self )
{
	int	i;
	gentity_t	*member;//, *waiter;
	//int	waiters[MAX_WAITERS];

	if ( !self || !self->NPC )
	{
		return;
	}

	if ( d_noGroupAI.integer )
	{
		self->NPC->group = NULL;
		return;
	}

	if ( !self->client )
	{
		self->NPC->group = NULL;
		return;
	}

	if ( self->NPC->scriptFlags&SCF_NO_GROUPS )
	{
		self->NPC->group = NULL;
		return;
	}

	if ( self->enemy && (!self->enemy->client || (level.time - self->NPC->enemyLastSeenTime > 7000 )))
	{
		self->NPC->group = NULL;
		return;
	}

	if ( !AI_GetNextEmptyGroup( self ) )
	{//either no more groups left or we're already in a group built earlier
		return;
	}

	//create a new one
	memset( self->NPC->group, 0, sizeof( AIGroupInfo_t ) );

	self->NPC->group->enemy = self->enemy;
	self->NPC->group->team = self->client->playerTeam;
	self->NPC->group->processed = qfalse;
	self->NPC->group->commander = self;
	self->NPC->group->memberValidateTime = level.time + 2000;
	self->NPC->group->activeMemberNum = 0;

	if ( self->NPC->group->enemy )
	{
		self->NPC->group->lastSeenEnemyTime = level.time;
		self->NPC->group->lastClearShotTime = level.time;
		VectorCopy( self->NPC->group->enemy->r.currentOrigin, self->NPC->group->enemyLastSeenPos );
	}

//	for ( i = 0, member = &g_entities[0]; i < globals.num_entities ; i++, member++)
	for ( i = 0; i < level.num_entities ; i++)
	{
		member = &g_entities[i];

		if (!member->inuse)
		{
			continue;
		}

		if ( !AI_ValidateGroupMember( self->NPC->group, member ) )
		{//FIXME: keep track of those who aren't angry yet and see if we should wake them after we assemble the core group
			continue;
		}
		
		//store it
		AI_InsertGroupMember( self->NPC->group, member );

		if ( self->NPC->group->numGroup >= MAX_GROUP_MEMBERS )
		{//full
			break;
		}
	}

	/*
	//now go through waiters and see if any should join the group
	//NOTE:  Some should hang back and probably not attack, so we can ambush
	//NOTE: only do this if calling for reinforcements?
	for ( i = 0; i < numWaiters; i++ )
	{
		waiter = &g_entities[waiters[i]];
	
		for ( j = 0; j < self->NPC->group->numGroup; j++ )
		{
			member = &g_entities[self->NPC->group->member[j];

			if ( trap_InPVS( waiter->r.currentOrigin, member->r.currentOrigin ) )
			{//this waiter is within PVS of a current member
			}
		}
	}
	*/

	if ( self->NPC->group->numGroup <= 0 )
	{//none in group
		self->NPC->group = NULL;
		return;
	}

	AI_SortGroupByPathCostToEnemy( self->NPC->group );
	AI_SetClosestBuddy( self->NPC->group );
}

void AI_SetNewGroupCommander( AIGroupInfo_t *group )
{
	gentity_t *member = NULL;
	int i;

	group->commander = NULL;
	for ( i = 0; i < group->numGroup; i++ )
	{
		member = &g_entities[group->member[i].number];

		if ( !group->commander || (member && member->NPC && group->commander->NPC && member->NPC->rank > group->commander->NPC->rank) )
		{//keep track of highest rank
			group->commander = member;
		}
	}
}

void AI_DeleteGroupMember( AIGroupInfo_t *group, int memberNum )
{
	int i;

	//[CoOp]
	//added additional sanity checks to fix some crashing problems.
	if(memberNum >= MAX_GROUP_MEMBERS || memberNum >= group->numGroup)
	{//invalid group member number
		G_Printf("Invalid memberNum %i in AI_DeleteGroupMember\n", memberNum);
		return;
	}
	//[/CoOp]

	if ( group->commander && group->commander->s.number == group->member[memberNum].number )
	{
		group->commander = NULL;
	}
	if ( g_entities[group->member[memberNum].number].NPC )
	{
		g_entities[group->member[memberNum].number].NPC->group = NULL;
	}
	//[OverflowProtection]
	//adding overflow protection since something already appears to be screwing the level.groups code up.
	for ( i = memberNum; i < (group->numGroup-1) && i < (MAX_GROUP_MEMBERS-1); i++ )
	//for ( i = memberNum; i < (group->numGroup-1); i++ )
	//[/OverflowProtection]
	{
		memcpy( &group->member[i], &group->member[i+1], sizeof( group->member[i] ) );
	}
	if ( memberNum < group->activeMemberNum )
	{
		group->activeMemberNum--;
		if ( group->activeMemberNum < 0 )
		{
			group->activeMemberNum = 0;
		}
	}
	group->numGroup--;
	if ( group->numGroup < 0 )
	{
		group->numGroup = 0;
	}
	AI_SetNewGroupCommander( group );
}

void AI_DeleteSelfFromGroup( gentity_t *self )
{
	int i;

	//FIXME: if killed, keep track of how many in group killed?  To affect morale?
	for ( i = 0; i < self->NPC->group->numGroup; i++ )
	{
		if ( self->NPC->group->member[i].number == self->s.number )
		{
			AI_DeleteGroupMember( self->NPC->group, i );
			return;
		}
	}
}

extern void ST_AggressionAdjust( gentity_t *self, int change );
extern void ST_MarkToCover( gentity_t *self );
extern void ST_StartFlee( gentity_t *self, gentity_t *enemy, vec3_t dangerPoint, int dangerLevel, int minTime, int maxTime );
void AI_GroupMemberKilled( gentity_t *self )
{
	AIGroupInfo_t *group = self->NPC->group;
	gentity_t	*member;
	qboolean	noflee = qfalse;
	int			i;

	if ( !group )
	{//what group?
		return;
	}
	if ( !self || !self->NPC || self->NPC->rank < RANK_ENSIGN )
	{//I'm not an officer, let's not really care for now
		return;
	}
	//temporarily drop group morale for a few seconds
	group->moraleAdjust -= self->NPC->rank;
	//go through and drop aggression on my teammates (more cover, worse aim)
	for ( i = 0; i < group->numGroup; i++ )
	{
		member = &g_entities[group->member[i].number];
		if ( member == self )
		{
			continue;
		}
		if ( member->NPC->rank > RANK_ENSIGN )
		{//officers do not panic
			noflee = qtrue;
		}
		else
		{
			ST_AggressionAdjust( member, -1 );
			member->NPC->currentAim -= Q_irand( 0, 10 );//Q_irand( 0, 2);//drop their aim accuracy
		}
	}
	//okay, if I'm the group commander, make everyone else flee
	if ( group->commander != self )
	{//I'm not the commander... hmm, should maybe a couple flee... maybe those near me?
		return;
	}
	//now see if there is another of sufficient rank to keep them from fleeing
	if ( !noflee )
	{
		self->NPC->group->speechDebounceTime = 0;
		for ( i = 0; i < group->numGroup; i++ )
		{
			member = &g_entities[group->member[i].number];
			if ( member == self )
			{
				continue;
			}
			if ( member->NPC->rank < RANK_ENSIGN )
			{//grunt
				if ( group->enemy && DistanceSquared( member->r.currentOrigin, group->enemy->r.currentOrigin ) < 65536/*256*256*/ )
				{//those close to enemy run away!
					ST_StartFlee( member, group->enemy, member->r.currentOrigin, AEL_DANGER_GREAT, 3000, 5000 );
				}
				else if ( DistanceSquared( member->r.currentOrigin, self->r.currentOrigin ) < 65536/*256*256*/ )
				{//those close to me run away!
					ST_StartFlee( member, group->enemy, member->r.currentOrigin, AEL_DANGER_GREAT, 3000, 5000 );
				}
				else
				{//else, maybe just a random chance
					if ( Q_irand( 0, self->NPC->rank ) > member->NPC->rank )
					{//lower rank they are, higher rank I am, more likely they are to flee
						ST_StartFlee( member, group->enemy, member->r.currentOrigin, AEL_DANGER_GREAT, 3000, 5000 );
					}
					else
					{
						ST_MarkToCover( member );
					}
				}
				member->NPC->currentAim -= Q_irand( 1, 15 ); //Q_irand( 1, 3 );//drop their aim accuracy even more
			}
			member->NPC->currentAim -= Q_irand( 1, 15 ); //Q_irand( 1, 3 );//drop their aim accuracy even more
		}
	}
}

void AI_GroupUpdateEnemyLastSeen( AIGroupInfo_t *group, vec3_t spot )
{
	if ( !group )
	{
		return;
	}
	group->lastSeenEnemyTime = level.time;
	VectorCopy( spot, group->enemyLastSeenPos );
}

void AI_GroupUpdateClearShotTime( AIGroupInfo_t *group )
{
	if ( !group )
	{
		return;
	}
	group->lastClearShotTime = level.time;
}

void AI_GroupUpdateSquadstates( AIGroupInfo_t *group, gentity_t *member, int newSquadState )
{
	int i;

	if ( !group )
	{
		member->NPC->squadState = newSquadState;
		return;
	}

	for ( i = 0; i < group->numGroup; i++ )
	{
		if ( group->member[i].number == member->s.number )
		{
			group->numState[member->NPC->squadState]--;
			member->NPC->squadState = newSquadState;
			group->numState[member->NPC->squadState]++;
			return;
		}
	}
}

qboolean AI_RefreshGroup( AIGroupInfo_t *group )
{
	gentity_t	*member;
	int			i;//, j;

	//see if we should merge with another group
	for ( i = 0; i < MAX_FRAME_GROUPS; i++ ) 
	{
		if ( &level.groups[i] == group )
		{
			break;
		}
		else
		{
			if ( level.groups[i].enemy == group->enemy )
			{//2 groups with same enemy
				if ( level.groups[i].numGroup + group->numGroup <= MAX_GROUP_MEMBERS )
				{//combining the members would fit in one group
					qboolean deleteWhenDone = qtrue;
					int j;

					//combine the members of mine into theirs
					for ( j = 0; j < group->numGroup; j++ )
					{
						member = &g_entities[group->member[j].number];
						if ( level.groups[i].enemy == NULL )
						{//special case for groups without enemies, must be in range
							if ( !AI_ValidateNoEnemyGroupMember( &level.groups[i], member ) )
							{
								deleteWhenDone = qfalse;
								continue;
							}
						}
						//remove this member from this group
						AI_DeleteGroupMember( group, j );
						//keep marker at same place since we deleted this guy and shifted everyone up one
						j--;
						//add them to the earlier group
						AI_InsertGroupMember( &level.groups[i], member );
					}
					//return and delete this group
					if ( deleteWhenDone )
					{
						return qfalse;
					}
				}
			}
		}
	}
	//clear numStates
	for ( i = 0; i < NUM_SQUAD_STATES; i++ )
	{
		group->numState[i] = 0;
	}

	//go through group and validate each membership
	group->commander = NULL;
	for ( i = 0; i < group->numGroup; i++ )
	{
		/*
		//this checks for duplicate copies of one member in a group
		for ( j = 0; j < group->numGroup; j++ )
		{
			if ( i != j )
			{
				if ( group->member[i].number == group->member[j].number )
				{
					break;
				}
			}
		}
		if ( j < group->numGroup )
		{//found a dupe!
			gi.Printf( S_COLOR_RED"ERROR: member %s(%d) a duplicate group member!!!\n", g_entities[group->member[i].number].targetname, group->member[i].number );
			AI_DeleteGroupMember( group, i );
			i--;
			continue;
		}
		*/
		member = &g_entities[group->member[i].number];

		//Must be alive
		if ( member->health <= 0 )
		{
			AI_DeleteGroupMember( group, i );
			//keep marker at same place since we deleted this guy and shifted everyone up one
			i--;
		}
		else if ( group->memberValidateTime < level.time && !AI_ValidateGroupMember( group, member ) )
		{
			//remove this one from the group
			AI_DeleteGroupMember( group, i );
			//keep marker at same place since we deleted this guy and shifted everyone up one
			i--;
		}
		else
		{//membership is valid
			//keep track of squadStates
			group->numState[member->NPC->squadState]++;
			if ( !group->commander || member->NPC->rank > group->commander->NPC->rank )
			{//keep track of highest rank
				group->commander = member;
			}
		}
	}
	if ( group->memberValidateTime < level.time )
	{
		group->memberValidateTime = level.time + Q_irand( 500, 2500 );
	}
	//Now add any new guys as long as we're not full
	/*
	for ( i = 0, member = &g_entities[0]; i < globals.num_entities && group->numGroup < MAX_GROUP_MEMBERS; i++, member++)
	{
		if ( !AI_ValidateGroupMember( group, member ) )
		{//FIXME: keep track of those who aren't angry yet and see if we should wake them after we assemble the core group
			continue;
		}
		if ( member->NPC->group == group )
		{//DOH, already in our group
			continue;
		}

		//store it
		AI_InsertGroupMember( group, member );
	}
	*/

	//calc the morale of this group
	group->morale = group->moraleAdjust;
	for ( i = 0; i < group->numGroup; i++ )
	{
		member = &g_entities[group->member[i].number];
		if ( member->NPC->rank < RANK_ENSIGN )
		{//grunts
			group->morale++;
		}
		else
		{
			group->morale += member->NPC->rank;
		}
		if ( group->commander && debugNPCAI.integer )
		{
			//G_DebugLine( group->commander->r.currentOrigin, member->r.currentOrigin, FRAMETIME, 0x00ff00ff, qtrue );
			G_TestLine(group->commander->r.currentOrigin, member->r.currentOrigin, 0x00000ff, FRAMETIME);
		}
	}
	if ( group->enemy )
	{//modify morale based on enemy health and weapon
		if ( group->enemy->health < 10 )
		{
			group->morale += 10;
		}
		else if ( group->enemy->health < 25 )
		{
			group->morale += 5;
		}
		else if ( group->enemy->health < 50 )
		{
			group->morale += 2;
		}
		switch( group->enemy->s.weapon )
		{
		case WP_SABER:
			group->morale -= 5;
			break;
		case WP_BRYAR_PISTOL:
			group->morale += 3;
			break;
		case WP_DISRUPTOR:
			group->morale += 2;
			break;
		case WP_REPEATER:
			group->morale -= 1;
			break;
		case WP_FLECHETTE:
			group->morale -= 2;
			break;
		case WP_ROCKET_LAUNCHER:
			group->morale -= 10;
			break;
		case WP_THERMAL:
			group->morale -= 5;
			break;
		case WP_TRIP_MINE:
			group->morale -= 3;
			break;
		case WP_DET_PACK:
			group->morale -= 10;
			break;
		//[CoOp]
		case WP_MELEE:			// Any ol' melee attack
			group->morale += 20;
			break;
		//[/CoOp]
		case WP_STUN_BATON:
			group->morale += 10;
			break;
		case WP_EMPLACED_GUN:
			group->morale -= 8;
			break;
//		case WP_ATST_MAIN:
//			group->morale -= 8;
//			break;
//		case WP_ATST_SIDE:
//			group->morale -= 20;
//			break;
		}
	}
	if ( group->moraleDebounce < level.time )
	{//slowly degrade whatever moraleAdjusters we may have
		if ( group->moraleAdjust > 0 )
		{
			group->moraleAdjust--;
		}
		else if ( group->moraleAdjust < 0 )
		{
			group->moraleAdjust++;
		}
		group->moraleDebounce = level.time + 1000;//FIXME: define?
	}
	//mark this group as not having been run this frame
	group->processed = qfalse;

	return (group->numGroup>0);
}

void AI_UpdateGroups( void )
{
	int i;

	if ( d_noGroupAI.integer )
	{
		return;
	}

	/* OBP R82: keep the per-frame tactical processed flag semantics, but do
	 * expensive group merge/member validation/morale recomputation on a short
	 * staggered cadence. New/empty groups are always handled immediately. */
	for ( i = 0; i < MAX_FRAME_GROUPS; i++ )
	{
		AIGroupInfo_t *group = &level.groups[i];

		if ( !group->numGroup )
		{
			memset( group, 0, sizeof( *group ) );
			obp_groupNextRefresh[i] = 0;
			continue;
		}

		/* Stormtrooper group behavior uses this as a once-per-frame latch. */
		group->processed = qfalse;

		if ( obp_groupNextRefresh[i] > level.time )
		{
			obp_aiNpcGroupRefreshSkips++;
			continue;
		}

		obp_aiNpcGroupRefreshes++;
		if ( AI_RefreshGroup( group ) == qfalse )
		{
			memset( group, 0, sizeof( *group ) );
			obp_groupNextRefresh[i] = 0;
			continue;
		}

		obp_groupNextRefresh[i] = level.time + OBP_NPC_GROUP_REFRESH_BASE_MSEC
			+ ((i * 23) & OBP_NPC_GROUP_REFRESH_JITTER_MSEC);
	}
}

qboolean AI_GroupContainsEntNum( AIGroupInfo_t *group, int entNum )
{
	int i;

	if ( !group )
	{
		return qfalse;
	}
	for ( i = 0; i < group->numGroup; i++ )
	{
		if ( group->member[i].number == entNum )
		{
			return qtrue;
		}
	}
	return qfalse;
}
//Overload 

/*
void AI_GetGroup( AIGroupInfo_t &group, gentity_t *ent, int radius )
{
	if ( ent->client == NULL )
		return;

	vec3_t	temp, angles;

	//FIXME: This is specialized code.. move?
	if ( ent->enemy )
	{
		VectorSubtract( ent->enemy->r.currentOrigin, ent->r.currentOrigin, temp );
		VectorNormalize( temp );	//FIXME: Needed?
		vectoangles( temp, angles );
	}
	else
	{
		VectorCopy( ent->currentAngles, angles );
	}

	AI_GetGroup( group, ent->r.currentOrigin, ent->currentAngles, DEFAULT_RADIUS, radius, ent->client->playerTeam, ent, ent->enemy );
}
*/
/*
-------------------------
AI_CheckEnemyCollision
-------------------------
*/

qboolean AI_CheckEnemyCollision( gentity_t *ent, qboolean takeEnemy )
{
	navInfo_t	info;

	if ( ent == NULL )
		return qfalse;

//	if ( ent->svFlags & SVF_LOCKEDENEMY )
//		return qfalse;

	NAV_GetLastMove( &info );

	//See if we've hit something
	if ( ( info.blocker ) && ( info.blocker != ent->enemy ) )
	{
		if ( info.blocker->client && G_ValidEnemy( ent, info.blocker ) )
		{
			if ( takeEnemy )
				G_SetEnemy( ent, info.blocker );

			return qtrue;
		}
	}

	return qfalse;
}

/*
-------------------------
AI_DistributeAttack
-------------------------
*/

#define	MAX_RADIUS_ENTS		OBP_MAX_SPATIAL_QUERY_ENTITIES	// OBP R79: crowded 64-actor query headroom

gentity_t *AI_DistributeAttack( gentity_t *attacker, gentity_t *enemy, npcteam_t team, int threshold )
{
	int			radiusEnts[ MAX_RADIUS_ENTS ];
	gentity_t	*check;
	int			numEnts;
	int			numSurrounding;
	int			i;
	int			j;
	vec3_t		mins, maxs;

	if ( !attacker )
	{
		return enemy;
	}

	// Static analysis: protect against NULL/invalid enemy pointers.
	if ( !enemy )
	{
		return NULL;
	}
	if ( !enemy->client )
	{
		return enemy;
	}

	//Don't take new targets
//	if ( NPC->svFlags & SVF_LOCKEDENEMY )
//		return enemy;

	numSurrounding = AI_GetGroupSize( enemy->r.currentOrigin, 48, team, attacker );

	//First, see if we should look for a player.
	// In SP, this is always the single player (g_entities[0]).
	// In MP/co-op, pick any *active* player who isn't already overwhelmed.
	{
		qboolean currentEnemyIsPlayer = qfalse;

		if ( enemy && enemy->client &&
			 enemy->s.number >= 0 && enemy->s.number < level.maxclients &&
			 enemy->inuse &&
			 enemy->client->pers.connected == CON_CONNECTED &&
			 enemy->client->sess.sessionTeam != TEAM_SPECTATOR )
		{
			currentEnemyIsPlayer = qtrue;
		}

		if ( !currentEnemyIsPlayer )
		{
			gentity_t	*bestPlayer = NULL;
			int			bestAround = 9999;
			float		bestDistSqr = 0.0f;
			int			p;

			for ( p = 0; p < level.maxclients; p++ )
			{
				gentity_t *player = &g_entities[p];
				int around;
				float distSqr;
				vec3_t dif;

				if ( !player || !player->client || !player->inuse )
				{
					continue;
				}
				if ( player->client->pers.connected != CON_CONNECTED )
				{
					continue;
				}
				if ( player->client->sess.sessionTeam == TEAM_SPECTATOR )
				{
					continue;
				}
				if ( player->health <= 0 || (player->s.eFlags & EF_DEAD) )
				{
					continue;
				}

				around = AI_GetGroupSize( player->r.currentOrigin, 48, team, attacker );

				if ( around >= threshold )
				{
					continue;
				}

				VectorSubtract( player->r.currentOrigin, attacker->r.currentOrigin, dif );
				distSqr = VectorLengthSquared( dif );

				if ( !bestPlayer || around < bestAround || (around == bestAround && distSqr < bestDistSqr) )
				{
					bestPlayer = player;
					bestAround = around;
					bestDistSqr = distSqr;
				}
			}

			if ( bestPlayer )
			{
				return bestPlayer;
			}
		}
	}


	//See if our current enemy is still ok
	if ( numSurrounding < threshold )
		return enemy;

	//Otherwise we need to take a new enemy if possible

	//Setup the bbox to search in
	for ( i = 0; i < 3; i++ )
	{
		mins[i] = enemy->r.currentOrigin[i] - 512;
		maxs[i] = enemy->r.currentOrigin[i] + 512;
	}

	//Get the number of entities in a given space
	numEnts = trap_EntitiesInBox( mins, maxs, radiusEnts, MAX_RADIUS_ENTS );

	//Cull this list
	for ( j = 0; j < numEnts; j++ )
	{
		check = &g_entities[radiusEnts[j]];

		//Validate clients
		if ( check->client == NULL )
			continue;

		//Skip the requested avoid ent if present
		if ( check == enemy )
			continue;

		//Must be on the same team
		if ( check->client->playerTeam != enemy->client->playerTeam )
			continue;

		//Must be alive
		if ( check->health <= 0 )
			continue;

		//Must not be overwhelmed
		if ( AI_GetGroupSize( check->r.currentOrigin, 48, team, attacker ) > threshold )
			continue;

		return check;
	}

	return NULL;
}


//[CoOp]

static int NPC_CombatSideForEnt( gentity_t *ent )
{
	if ( !ent )
	{
		return -1;
	}

	if ( !ent->client && ent->m_pVehicle )
	{
		if ( ent->m_pVehicle->m_pPilot )
		{
			ent = (gentity_t *)ent->m_pVehicle->m_pPilot;
		}
		else
		{
			return -1;
		}
	}

	if ( ent->m_pVehicle )
	{
		if ( ent->m_pVehicle->m_pPilot )
		{
			ent = (gentity_t *)ent->m_pVehicle->m_pPilot;
		}
		else if ( ent->client && ent->client->NPC_class == CLASS_VEHICLE )
		{
			return -1;
		}
	}

	if ( !ent->client )
	{
		return -1;
	}

	if ( ( ent->client->NPC_class == CLASS_SEEKER || G_IsSquadTeamClass(ent->client->NPC_class) )
		&& ent->originalactivator && ent->originalactivator->client )
	{
		ent = ent->originalactivator;
	}

	if ( ent->client->sess.sessionTeam == TEAM_SPECTATOR || ent->client->playerTeam == NPCTEAM_NEUTRAL )
	{
		return -1;
	}
	if ( ent->client->sess.sessionTeam == TEAM_BLUE || ent->client->playerTeam == NPCTEAM_PLAYER )
	{
		return NPCTEAM_PLAYER;
	}
	if ( ent->client->sess.sessionTeam == TEAM_RED || ent->client->playerTeam == NPCTEAM_ENEMY )
	{
		return NPCTEAM_ENEMY;
	}
	if ( ent->NPC && ent->client->playerTeam == NPCTEAM_FREE )
	{
		return NPCTEAM_FREE;
	}
	if ( ent->client->sess.sessionTeam == TEAM_FREE )
	{
		if ( BG_IsCooperativeGametype(g_gametype.integer) )
		{
			return NPCTEAM_PLAYER;
		}
		return NPCTEAM_FREE;
	}
	return -1;
}

static qboolean NPC_MatchesRequestedEnemyTeam( gentity_t *player, int enemyTeam )
{
	int side;

	if ( enemyTeam == -1 )
	{
		return qtrue;
	}

	side = NPC_CombatSideForEnt( player );
	if ( side == -1 )
	{
		return qfalse;
	}

	if ( side == NPCTEAM_FREE )
	{
		return qtrue;
	}

	return ( side == enemyTeam );
}

gentity_t *FindClosestPlayer(vec3_t position, int enemyTeam)
{//Return the closest live player to position that is on this team.
	gentity_t *player;
	int i;
	float dist;
	float bestdist = 9999;
	gentity_t *closestplayer = NULL;
	for ( i = 0; i < level.maxclients; i++ )
	{
		player = &g_entities[i];
		if(!player || !player->client || !player->inuse
				|| player->client->pers.connected != CON_CONNECTED //not connected
				|| player->client->sess.sessionTeam == TEAM_SPECTATOR) //spectator
		{//player not active
			continue;
		}

		if ( !NPC_MatchesRequestedEnemyTeam( player, enemyTeam ) )
		{
			continue;
		}

		if(player->health <= 0 || player->s.eFlags & EF_DEAD)
		{//player is dead, dont use
			continue;
		}

		dist = Distance(player->client->ps.origin, position);
		if(dist < bestdist)
		{
			closestplayer = player;
			bestdist = dist;
		}
	}

	return closestplayer;
}


float DistancetoClosestPlayer(vec3_t position, int enemyTeam)
{//returns the distance to the closest human player on this team
	//if enemyTeam == -1, players on any team.
	gentity_t *player;
	int i;
	float dist;
	float bestdist = 9999;
	for ( i = 0; i < level.maxclients; i++ )
	{
		player = &g_entities[i];
		if(!player || !player->client || !player->inuse
				|| player->client->pers.connected != CON_CONNECTED //not connected
				|| player->client->sess.sessionTeam == TEAM_SPECTATOR) //spectator
		{//player not active
			continue;
		}

		if ( !NPC_MatchesRequestedEnemyTeam( player, enemyTeam ) )
		{
			continue;
		}

		if(player->health <= 0 || player->s.eFlags & EF_DEAD)
		{//player is dead, dont use
			continue;
		}

		dist = Distance(player->client->ps.origin, position);
		if(dist < bestdist)
		{
			bestdist = dist;
		}
	}

	return bestdist;
}

qboolean InPlayersFOV(vec3_t position, int enemyTeam, int hFOV, 
					  int vFOV, qboolean CheckClearLOS)
{//checks to see if this position is the FOV of a player on this team
	//if enemyTeam == -1, players on any team.
	//CheckClearLOS = toggle check a clear LOS
	gentity_t *player;
	int i;
	for ( i = 0; i < level.maxclients; i++ )
	{
		player = &g_entities[i];
		if(!player || !player->client || !player->inuse
				|| player->client->pers.connected != CON_CONNECTED //not connected
				|| player->client->sess.sessionTeam == TEAM_SPECTATOR) //spectator
		{//player not active
			continue;
		}

		if ( !NPC_MatchesRequestedEnemyTeam( player, enemyTeam ) )
		{
			continue;
		}

		if(player->health <= 0 || player->s.eFlags & EF_DEAD)
		{//player is dead, dont use
			continue;
		}

		if(!InFOV2(position, player, hFOV, vFOV))
		{//not in player's fov
			continue;
		}

		if ( CheckClearLOS )
		{
			/* OBP R80: never spend a LOS trace on a player outside the PVS. */
			if ( !trap_InPVS( player->r.currentOrigin, position ) )
				continue;
			if ( !G_ClearLOS5( player, position ) )
				continue;
		}

		return qtrue;
	}

	return qfalse;
}
//[/CoOp]


/*
================================================================================
SP-inspired MP helper: conservative group enemy sharing for non-saber NPCs.

SP trooper AIs feel "aware" largely because their state machine keeps pressure on
a known threat and doesn't let squadmates drift. MP already has group structures;
this helper just synchronizes enemy selection through that existing system.

Safety rules:
- Never runs for saber users.
- Does nothing if d_noGroupAI is enabled or no group exists.
- Does NOT change bStates, movement, or weapon logic.
================================================================================
*/
void NPC_NonSaber_GroupEnemyThink( int distributeThreshold )
{
	AIGroupInfo_t *group;
	gentity_t *newEnemy;

	if ( !NPC || !NPC->client || !NPC->NPC )
	{
		return;
	}

	// Safety: do not interfere with saber behavior at all.
	if ( NPC->client->ps.weapon == WP_SABER )
	{
		return;
	}

	if ( d_noGroupAI.integer )
	{
		return;
	}

	// Build/update a group for this NPC (MP feature). No-op if groups disabled for this NPC.
	AI_GetGroup( NPC );

	group = NPC->NPC->group;
	if ( !group )
	{
		return;
	}

	// If we have a valid enemy, publish it to the group.
	if ( NPC->enemy && NPC->enemy->inuse && NPC->enemy->health > 0 )
	{
		if ( !group->enemy || !group->enemy->inuse || group->enemy->health <= 0 )
		{
			group->enemy = NPC->enemy;
		}

		// Update last-seen info for search/coordination.
		group->lastSeenEnemyTime = level.time;
		VectorCopy( NPC->enemy->r.currentOrigin, group->enemyLastSeenPos );
	}
	// Otherwise, if the group has a valid enemy, inherit it.
	else if ( group->enemy && group->enemy->inuse && group->enemy->health > 0 )
	{
		G_SetEnemy( NPC, group->enemy );
	}

	// Optional: reduce extreme dogpiling. Disabled by default by passing 0.
	if ( distributeThreshold > 0 && NPC->enemy && NPC->enemy->client )
	{
		newEnemy = AI_DistributeAttack( NPC, NPC->enemy, NPC->client->playerTeam, distributeThreshold );
		if ( newEnemy && newEnemy != NPC->enemy )
		{
			G_SetEnemy( NPC, newEnemy );
		}
	}
}

/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */
#ifndef OBP_SAVE_REGISTRY_SCAN
#define OBP_SAVE_TU_NPC_AI_Utils
#include "g_savegame_functions.inc"
#undef OBP_SAVE_TU_NPC_AI_Utils
#endif
/* END GENERATED CAMPAIGN SAVE REGISTRATION */
