/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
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

#include "server.h"
#include "../../shared/obp_projectile_visibility.h"
#include "sv_savegame.h"
#include "qcommon/cm_public.h"

obpSnapshotStats_t sv_obpSnapshotStats = { 0, 0, 0, 0, 0, 0 };

void SV_OBP_ResetSnapshotStats( void ) {
	Com_Memset( &sv_obpSnapshotStats, 0, sizeof( sv_obpSnapshotStats ) );
}

#include <algorithm>
#include <memory>
#include <new>

// All clients serviced in one send pass read the same world. Keep one immutable
// copy per visible entity and separate sorted visibility lists for each view.
struct snapshotStateBatch_s {
	static const int pageSize = 64;
	struct page_t {
		uint64_t present;
		entityState_t states[pageSize];
	};
	std::unique_ptr<page_t> pages[(MAX_GENTITIES + pageSize - 1) / pageSize];
	uint64_t serial;
	int capacity = 0;

	explicit snapshotStateBatch_s(uint64_t sequence) : serial(sequence) {}
	~snapshotStateBatch_s() { svs.snapshotEntityCapacity -= capacity; }

	void capture(int number) {
		auto &page = pages[number / pageSize];
		if (!page) {
			page.reset(new (std::nothrow) page_t);
			if (!page) Com_Error(ERR_FATAL, "Cannot allocate snapshot state page");
			page->present = 0;
			capacity += pageSize;
			svs.snapshotEntityCapacity += pageSize;
		}
		const uint64_t bit = uint64_t(1) << (number % pageSize);
		if (!(page->present & bit)) {
			page->states[number % pageSize] = SV_GentityNum(number)->s;
			page->present |= bit;
		}
	}

	entityState_t *get(int number) {
		return &pages[number / pageSize]->states[number % pageSize];
	}
};

namespace {
	using batchPtr = std::shared_ptr<snapshotStateBatch_s>;
	struct snapshotBuffer_t {
		batchPtr batch;
		std::unique_ptr<uint16_t[]> numbers;
		int capacity = 0;
	};
	snapshotBuffer_t snapshotHistory[MAX_CLIENTS][PACKET_BACKUP];
	uint16_t botSnapshotNumbers[MAX_CLIENTS][MAX_SNAPSHOT_ENTITIES];
	uint64_t nextBatchSerial;
}

static void SV_ClearSnapshotSlot(int slot, client_t *client)
{
	for (int packet = 0; packet < PACKET_BACKUP; ++packet) {
		if (client) {
			auto &frame = client->frames[packet];
			frame.num_entities = 0;
			frame.sequence = -1;
			frame.batch = NULL;
			frame.entityNumbers = NULL;
		}
		auto &buffer = snapshotHistory[slot][packet];
		svs.snapshotIndexCapacity -= buffer.capacity;
		buffer = snapshotBuffer_t();
	}
}

void SV_ReleaseClientSnapshots(client_t *client)
{
	SV_ClearSnapshotSlot((int)(client - svs.clients), client);
}

static void SV_ClearEncodedDeltaExtras();

void SV_ResetSnapshotHistory(int clientsToKeep)
{
	SV_ClearEncodedDeltaExtras();
	for (int slot = 0; slot < MAX_CLIENTS; ++slot)
		SV_ClearSnapshotSlot(slot, slot < clientsToKeep ? &svs.clients[slot] : NULL);
}

/*
=============================================================================

Delta encode a client frame onto the network channel

A normal server packet will look like:

4	sequence number (high bit set if an oversize fragment)
<optional reliable commands>
1	svc_snapshot
4	last client reliable command
4	serverTime
1	lastframe for delta compression
1	snapFlags
1	areaBytes
<areabytes>
<playerstate>
<packetentities>

=============================================================================
*/

// The protocol's static Huffman codes are independent of the destination bit
// offset. Reuse identical entity deltas across recipients of this world state.
namespace {
	struct encodedDelta_t {
		uint64_t oldSerial, newSerial;
		int bits;
		qboolean force;
		byte data[256];
	};
	encodedDelta_t encodedDeltas[MAX_GENTITIES];

	// R193: interleaved clients can acknowledge different old snapshots. The
	// single original slot repeatedly encoded the same delta for each latency
	// group. Keep that slot as the allocation-free local/single-client path;
	// create three additional ways only for entities that actually need them.
	// Pages avoid thousands of tiny allocations during the first large match.
	static const int encodedDeltaExtraWays = 3;
	static const int encodedDeltaPageSize = 64;
	struct encodedDeltaExtra_t {
		encodedDelta_t entries[encodedDeltaExtraWays];
		unsigned next;
	};
	std::unique_ptr<encodedDeltaExtra_t[]> encodedDeltaExtras[
		(MAX_GENTITIES + encodedDeltaPageSize - 1) / encodedDeltaPageSize];
	bool encodedDeltaAllocFailed[(MAX_GENTITIES + encodedDeltaPageSize - 1) / encodedDeltaPageSize];
}

static void SV_ClearEncodedDeltaExtras()
{
	for (auto &page : encodedDeltaExtras) page.reset();
	Com_Memset(encodedDeltaAllocFailed, 0, sizeof(encodedDeltaAllocFailed));
	Com_Memset(encodedDeltas, 0, sizeof(encodedDeltas));
}

static void SV_AppendDeltaBits(msg_t *msg, const encodedDelta_t &delta)
{
	if (!delta.bits || msg->overflowed) return;
	int end = msg->bit + delta.bits;
	if (end >= msg->maxsize * 8) {
		msg->overflowed = qtrue;
		return;
	}
	int shift = msg->bit & 7;
	byte *dst = msg->data + (msg->bit >> 3);
	int bytes = (delta.bits + 7) / 8;
	if (!shift) {
		memcpy(dst, delta.data, bytes);
	} else {
		unsigned carry = *dst & ((1u << shift) - 1);
		for (int i = 0; i < bytes; ++i) {
			unsigned value = carry | (unsigned(delta.data[i]) << shift);
			dst[i] = (byte)value;
			carry = value >> 8;
		}
		if (shift + delta.bits > bytes * 8) dst[bytes] = (byte)carry;
	}
	msg->bit = end;
	msg->cursize = (end >> 3) + 1;
}

static void SV_WriteEntityDelta(msg_t *msg, uint64_t oldSerial, uint64_t newSerial,
	entityState_t *oldState, entityState_t *newState, qboolean force)
{
	const int number = newState->number;
	encodedDelta_t *delta = &encodedDeltas[number];
	if (delta->oldSerial != oldSerial || delta->newSerial != newSerial || delta->force != force) {
		auto &page = encodedDeltaExtras[number / encodedDeltaPageSize];
		const int offset = number % encodedDeltaPageSize;
		if (delta->newSerial != newSerial) {
			// A new immutable world state starts with the primary slot. Expire
			// only this entity's tags; keep payload storage for the next burst.
			if (page) {
				for (auto &entry : page[offset].entries) entry.newSerial = 0;
				page[offset].next = 0;
			}
		} else {
			if (!page && !encodedDeltaAllocFailed[number / encodedDeltaPageSize]) {
				page.reset(new (std::nothrow) encodedDeltaExtra_t[encodedDeltaPageSize]());
				if (!page) encodedDeltaAllocFailed[number / encodedDeltaPageSize] = true;
			}
			// If optional cache storage is unavailable, the original one-slot
			// path remains correct. Cache capacity never drops a network state.
			if (page) {
				auto &extra = page[offset];
				encodedDelta_t *empty = NULL;
				for (auto &entry : extra.entries) {
					if (entry.newSerial == newSerial && entry.oldSerial == oldSerial && entry.force == force) {
						delta = &entry;
						break;
					}
					if (!empty && entry.newSerial != newSerial) empty = &entry;
				}
				if (delta->oldSerial != oldSerial || delta->newSerial != newSerial || delta->force != force) {
					delta = empty ? empty : &extra.entries[extra.next];
					if (!empty) extra.next = (extra.next + 1) % encodedDeltaExtraWays;
				}
			}
		}
		if (delta->oldSerial != oldSerial || delta->newSerial != newSerial || delta->force != force) {
			msg_t encoded;
			MSG_Init(&encoded, delta->data, sizeof(delta->data));
			MSG_WriteDeltaEntity(&encoded, oldState, newState, force);
			delta->oldSerial = oldSerial;
			delta->newSerial = newSerial;
			delta->force = force;
			delta->bits = encoded.overflowed ? -1 : encoded.bit;
		}
	}
	if (delta->bits >= 0) SV_AppendDeltaBits(msg, *delta);
	else MSG_WriteDeltaEntity(msg, oldState, newState, force);
}

/*
=============
SV_EmitPacketEntities

Writes a delta update of an entityState_t list to the message.
=============
*/
static void SV_EmitPacketEntities( clientSnapshot_t *from, clientSnapshot_t *to, msg_t *msg ) {
	entityState_t	*oldent, *newent;
	int		oldindex, newindex;
	int		oldnum, newnum;
	int		from_num_entities;

	// generate the delta update
	if ( !from ) {
		from_num_entities = 0;
	} else {
		from_num_entities = from->num_entities;
	}

	newent = NULL;
	oldent = NULL;
	newindex = 0;
	oldindex = 0;
	while ( newindex < to->num_entities || oldindex < from_num_entities ) {
		if ( newindex >= to->num_entities ) {
			newnum = 9999;
		} else {
			newnum = to->entityNumbers[newindex];
			newent = to->batch->get(newnum);
		}

		if ( oldindex >= from_num_entities ) {
			oldnum = 9999;
		} else {
			oldnum = from->entityNumbers[oldindex];
			oldent = from->batch->get(oldnum);
		}

		if ( newnum == oldnum ) {
			// delta update from old position
			// because the force parm is qfalse, this will not result
			// in any bytes being emited if the entity has not changed at all
			SV_WriteEntityDelta(msg, from->batch->serial, to->batch->serial, oldent, newent, qfalse);
			oldindex++;
			newindex++;
			continue;
		}

		if ( newnum < oldnum ) {
			// this is a new entity, send it from the baseline
			SV_WriteEntityDelta(msg, 0, to->batch->serial, &sv.svEntities[newnum].baseline, newent, qtrue);
			newindex++;
			continue;
		}

		if ( newnum > oldnum ) {
			// the old entity isn't present in the new message
			MSG_WriteDeltaEntity (msg, oldent, NULL, qtrue );
			oldindex++;
			continue;
		}
	}

	MSG_WriteBits( msg, (MAX_GENTITIES-1), GENTITYNUM_BITS );	// end of packetentities
}



/*
==================
SV_WriteSnapshotToClient
==================
*/
static void SV_WriteSnapshotToClient( client_t *client, msg_t *msg ) {
	clientSnapshot_t	*frame, *oldframe;
	int					lastframe;
	int					i;
	int					snapFlags;
	int					deltaMessage;

	// this is the snapshot we are creating
	frame = &client->frames[ client->netchan.outgoingSequence & PACKET_MASK ];

	// bots never acknowledge, but it doesn't matter since the only use case is for serverside demos
	// in which case we can delta against the very last message every time
	deltaMessage = client->deltaMessage;
	if ( client->demo.isBot ) {
		client->deltaMessage = client->netchan.outgoingSequence;
	}

	// try to use a previous frame as the source for delta compressing the snapshot
	if ( deltaMessage <= 0 || deltaMessage >= client->netchan.outgoingSequence || client->state != CS_ACTIVE ) {
		// client is asking for a retransmit
		oldframe = NULL;
		lastframe = 0;
	} else if ( client->netchan.outgoingSequence - deltaMessage
		>= (PACKET_BACKUP - 3) ) {
		// client hasn't gotten a good message through in a long time
		Com_DPrintf ("%s: Delta request from out of date packet.\n", client->name);
		oldframe = NULL;
		lastframe = 0;
	} else if ( client->demo.demorecording && client->demo.demowaiting ) {
		// demo is waiting for a non-delta-compressed frame for this client, so don't delta compress
		oldframe = NULL;
		lastframe = 0;
	} else if ( client->demo.minDeltaFrame > deltaMessage ) {
		// we saved a non-delta frame to the demo and sent it to the client, but the client didn't ack it
		// we can't delta against an old frame that's not in the demo without breaking the demo.  so send
		// non-delta frames until the client acks.
		oldframe = NULL;
		lastframe = 0;
	} else {
		// we have a valid snapshot to delta from
		oldframe = &client->frames[ deltaMessage & PACKET_MASK ];
		lastframe = client->netchan.outgoingSequence - deltaMessage;

		// Gamestates and other non-snapshot messages also consume sequence numbers.
		if ( oldframe->sequence != deltaMessage || !oldframe->batch ) {
			Com_DPrintf ("%s: Delta request from out of date entities.\n", client->name);
			oldframe = NULL;
			lastframe = 0;
		}
	}

	if ( oldframe == NULL ) {
		if ( client->demo.demowaiting ) {
			// this is a non-delta frame, so we can delta against it in the demo
			client->demo.minDeltaFrame = client->netchan.outgoingSequence;
		}
		client->demo.demowaiting = qfalse;
	}

	MSG_WriteByte (msg, svc_snapshot);

	// NOTE, MRE: now sent at the start of every message from server to client
	// let the client know which reliable clientCommands we have received
	//MSG_WriteLong( msg, client->lastClientCommand );

	// send over the current server time so the client can drift
	// its view of time to try to match
	if( client->oldServerTime &&
		!( client->demo.demorecording && client->demo.isBot ) ) {
		// The server has not yet got an acknowledgement of the
		// new gamestate from this client, so continue to send it
		// a time as if the server has not restarted. Note from
		// the client's perspective this time is strictly speaking
		// incorrect, but since it'll be busy loading a map at
		// the time it doesn't really matter.
		MSG_WriteLong (msg, sv.time + client->oldServerTime);
	} else {
		MSG_WriteLong (msg, sv.time);
	}

	// what we are delta'ing from
	MSG_WriteByte (msg, lastframe);

	snapFlags = svs.snapFlagServerBit;
	if ( client->rateDelayed ) {
		snapFlags |= SNAPFLAG_RATE_DELAYED;
	}
	if ( client->state != CS_ACTIVE ) {
		snapFlags |= SNAPFLAG_NOT_ACTIVE;
	}

	MSG_WriteByte (msg, snapFlags);

	// send over the areabits
	MSG_WriteByte (msg, frame->areabytes);
	MSG_WriteData (msg, frame->areabits, frame->areabytes);

	// delta encode the playerstate
	if ( oldframe ) {
#ifdef _ONEBIT_COMBO
		MSG_WriteDeltaPlayerstate( msg, &oldframe->ps, &frame->ps, frame->pDeltaOneBit, frame->pDeltaNumBit );
#else
		MSG_WriteDeltaPlayerstate( msg, &oldframe->ps, &frame->ps );
#endif
		if (frame->ps.m_iVehicleNum)
		{ //then write the vehicle's playerstate too
			if (!oldframe->ps.m_iVehicleNum)
			{ //if last frame didn't have vehicle, then the old vps isn't gonna delta
				//properly (because our vps on the client could be anything)
#ifdef _ONEBIT_COMBO
				MSG_WriteDeltaPlayerstate( msg, NULL, &frame->vps, NULL, NULL, qtrue );
#else
				MSG_WriteDeltaPlayerstate( msg, NULL, &frame->vps, qtrue );
#endif
			}
			else
			{
#ifdef _ONEBIT_COMBO
				MSG_WriteDeltaPlayerstate( msg, &oldframe->vps, &frame->vps, frame->pDeltaOneBitVeh, frame->pDeltaNumBitVeh, qtrue );
#else
				MSG_WriteDeltaPlayerstate( msg, &oldframe->vps, &frame->vps, qtrue );
#endif
			}
		}
	} else {
#ifdef _ONEBIT_COMBO
		MSG_WriteDeltaPlayerstate( msg, NULL, &frame->ps, NULL, NULL );
#else
		MSG_WriteDeltaPlayerstate( msg, NULL, &frame->ps );
#endif
		if (frame->ps.m_iVehicleNum)
		{ //then write the vehicle's playerstate too
#ifdef _ONEBIT_COMBO
			MSG_WriteDeltaPlayerstate( msg, NULL, &frame->vps, NULL, NULL, qtrue );
#else
			MSG_WriteDeltaPlayerstate( msg, NULL, &frame->vps, qtrue );
#endif
		}
	}

	// delta encode the entities
	SV_EmitPacketEntities (oldframe, frame, msg);

	// padding for rate debugging
	if ( sv_padPackets->integer ) {
		for ( i = 0 ; i < sv_padPackets->integer ; i++ ) {
			MSG_WriteByte (msg, svc_nop);
		}
	}
}


/*
==================
SV_UpdateServerCommandsToClient

(re)send all server commands the client hasn't acknowledged yet
==================
*/
void SV_UpdateServerCommandsToClient( client_t *client, msg_t *msg, int budget ) {
	int		i;
	int		reliableAcknowledge;

	if ( client->demo.isBot && client->demo.demorecording ) {
		reliableAcknowledge = client->demo.botReliableAcknowledge;
	} else {
		reliableAcknowledge = client->reliableAcknowledge;
	}

	// Ordinary snapshots carry an ordered prefix. Sign-on, map changes and demo
	// headers request the entire reliable history before their sequence marker.
	const int begin = msg->cursize;
	client->reliableSent = reliableAcknowledge;
	// write any unacknowledged serverCommands
	for ( i = reliableAcknowledge + 1 ; i <= client->reliableSequence ; i++ ) {
		if ( budget && msg->cursize - begin >= budget )
			break;
		MSG_WriteByte( msg, svc_serverCommand );
		MSG_WriteLong( msg, i );
		MSG_WriteString( msg, client->reliableCommands[ i & (MAX_RELIABLE_COMMANDS-1) ] );
		client->reliableSent = i;
	}
}

/*
=============================================================================

Build a client snapshot structure

=============================================================================
*/

typedef struct snapshotEntityNumbers_s {
	int		numSnapshotEntities;
	int		softEntityLimit;
	int		snapshotEntities[MAX_SNAPSHOT_ENTITIES];
	qboolean priorityHeapBuilt;
	qboolean visitedPortal;
	int		priorities[MAX_SNAPSHOT_ENTITIES];
	float	distancesSquared[MAX_SNAPSHOT_ENTITIES];
	int		priorityHeap[MAX_SNAPSHOT_ENTITIES];
} snapshotEntityNumbers_t;

/*
=======================
SV_QsortEntityNumbers
=======================
*/



/*
===============
SV_SnapshotEntityPriority

When a dense scene fills its snapshot budget, preserve the
entities whose loss is most visible or gameplay-relevant.  This does not
change snapshot size or wire format; it only decides which already-visible
entity occupies an existing slot when the fixed snapshot is saturated.
===============
*/
static int SV_SnapshotEntityPriority( const sharedEntity_t *gEnt ) {
	if ( (gEnt->r.svFlags & (SVF_BROADCAST | SVF_BROADCASTCLIENTS | SVF_PORTAL)) || gEnt->s.isPortalEnt ) {
		return 6;
	}

	if ( gEnt->s.eType == ET_PLAYER || gEnt->s.eType == ET_NPC || gEnt->s.eType == ET_PORTAL ) {
		return 6;
	}

	// Actors/portals get their own top tier and missiles keep the next tier.
	// Cosmetic events cannot evict authoritative actors or weapon projectiles;
	// these tiers compete only if the hard reserve is exhausted.
	if ( gEnt->s.eType == ET_MISSILE ) {
		return 5;
	}

	// An impact receipt can be the only visual record of a bolt whose whole
	// flight happened between snapshots. Keep it ahead of cosmetic events,
	// while live missiles and actors still win at the hard snapshot ceiling.
	if ( OBP_IsEnergyBoltImpactReceipt(&gEnt->s) ) {
		return 4;
	}

	// Scripted FX and freestanding events remain important, but may yield one
	// saturated slot to a gameplay projectile.
	if ( gEnt->s.eType == ET_FX || gEnt->s.eType >= ET_EVENTS ) {
		return 3;
	}

	// Preserve objectives / interactable gameplay entities ahead of ordinary
	// scenery when the snapshot is already full.
	if ( gEnt->s.eType == ET_ITEM || gEnt->s.eType == ET_TEAM || gEnt->s.eType == ET_HOLOCRON ||
		gEnt->s.eType == ET_SPECIAL || gEnt->s.eType == ET_MOVER || gEnt->s.eType == ET_BEAM ) {
		return 2;
	}

	return 1;
}

/*
===============
SV_AddEntToSnapshot
===============
*/
// Lowest priority, then greatest distance, is at the root. Construct this
// bounded heap only when the normal working budget is reached. Replacing a
// distant projectile costs O(log N), not a scan of every retained entity.
static bool SV_SnapshotHeapBefore( const snapshotEntityNumbers_t *eNums, int a, int b ) {
	if ( eNums->priorities[a] != eNums->priorities[b] )
		return eNums->priorities[a] < eNums->priorities[b];
	if ( eNums->distancesSquared[a] != eNums->distancesSquared[b] )
		return eNums->distancesSquared[a] > eNums->distancesSquared[b];
	return eNums->snapshotEntities[a] > eNums->snapshotEntities[b];
}

static void SV_SnapshotHeapDown( snapshotEntityNumbers_t *eNums, int position ) {
	for (;;) {
		int child = position * 2 + 1;
		if ( child >= eNums->numSnapshotEntities ) return;
		if ( child + 1 < eNums->numSnapshotEntities &&
			SV_SnapshotHeapBefore( eNums, eNums->priorityHeap[child + 1], eNums->priorityHeap[child] ) )
			++child;
		if ( !SV_SnapshotHeapBefore( eNums, eNums->priorityHeap[child], eNums->priorityHeap[position] ) )
			return;
		std::swap( eNums->priorityHeap[child], eNums->priorityHeap[position] );
		position = child;
	}
}

static void SV_BuildSnapshotPriorityHeap( snapshotEntityNumbers_t *eNums ) {
	if ( eNums->priorityHeapBuilt ) return;
	for ( int i = 0; i < eNums->numSnapshotEntities; ++i )
		eNums->priorityHeap[i] = i;
	for ( int i = eNums->numSnapshotEntities / 2 - 1; i >= 0; --i )
		SV_SnapshotHeapDown( eNums, i );
	eNums->priorityHeapBuilt = qtrue;
}

static int SV_FindSnapshotReplacement( snapshotEntityNumbers_t *eNums, int incomingPriority,
	float distanceSquared, int number ) {
	SV_BuildSnapshotPriorityHeap( eNums );
	const int index = eNums->priorityHeap[0];
	// Actors may arrive after live missiles in entity-slot order. Keep all
	// gameplay/terminal states while reserve space remains, rather than
	// replacing an earlier missile merely because an actor ranks higher.
	if (incomingPriority >= 4 && eNums->priorities[index] >= 4 &&
		eNums->numSnapshotEntities < MAX_SNAPSHOT_ENTITIES)
		return -1;
	if ( eNums->priorities[index] < incomingPriority ) return index;
	// Keep using the hard reserve for actors, missiles and receipts before choosing
	// between equal-priority entities. At the hard limit, nearby new missiles
	// must not lose merely because distant missiles have lower entity IDs.
	if ( eNums->priorities[index] == incomingPriority &&
		(incomingPriority <= 3 || eNums->numSnapshotEntities >= MAX_SNAPSHOT_ENTITIES) &&
		(distanceSquared < eNums->distancesSquared[index] ||
		 (distanceSquared == eNums->distancesSquared[index] && number < eNums->snapshotEntities[index])) )
		return index;
	return -1;
}

static void SV_AddEntToSnapshot( svEntity_t *svEnt, sharedEntity_t *gEnt,
	snapshotEntityNumbers_t *eNums, float distanceSquared ) {
	int incomingPriority;
	int replaceIndex = -1;

	// if we have already added this entity to this snapshot, don't add again
	if ( svEnt->snapshotCounter == sv.snapshotCounter ) {
		return;
	}
	svEnt->snapshotCounter = sv.snapshotCounter;
	incomingPriority = SV_SnapshotEntityPriority( gEnt );

	/* The hard ceiling covers the existing entity space, but do not make
	 * every dense scene transmit that many entities. At the
	 * soft working budget, replace lower-priority scenery/events first.  Only
	 * actors, live missiles and impact receipts may grow beyond the soft budget when
	 * there is nothing less important left to displace.  This keeps blaster
	 * bolts visible without enlarging ordinary snapshots. */
	if ( eNums->numSnapshotEntities >= eNums->softEntityLimit ) {
		replaceIndex = SV_FindSnapshotReplacement( eNums, incomingPriority, distanceSquared, gEnt->s.number );
		if ( replaceIndex >= 0 ) {
			eNums->snapshotEntities[replaceIndex] = gEnt->s.number;
			eNums->priorities[replaceIndex] = incomingPriority;
			eNums->distancesSquared[replaceIndex] = distanceSquared;
			SV_SnapshotHeapDown( eNums, 0 );
			sv_obpSnapshotStats.entitiesDiscarded++;
			return;
		}

		// Cosmetic/events/objective scenery may not inflate a dense snapshot
		// past the working budget. Priority 4/5/6 (receipts/missiles/actors) may use the
		// hard reserve when genuinely required.
		if ( incomingPriority <= 3 || eNums->numSnapshotEntities >= MAX_SNAPSHOT_ENTITIES ) {
			sv_obpSnapshotStats.entitiesDiscarded++;
			return;
		}
	}

	if ( eNums->numSnapshotEntities >= MAX_SNAPSHOT_ENTITIES ) {
		sv_obpSnapshotStats.entitiesDiscarded++;
		return;
	}

	{
		const int index = eNums->numSnapshotEntities;
		eNums->snapshotEntities[index] = gEnt->s.number;
		eNums->priorities[index] = incomingPriority;
		eNums->distancesSquared[index] = distanceSquared;
		eNums->numSnapshotEntities++;
		if ( eNums->priorityHeapBuilt ) {
			int position = index;
			eNums->priorityHeap[position] = index;
			while ( position > 0 ) {
				const int parent = (position - 1) / 2;
				if ( !SV_SnapshotHeapBefore( eNums, eNums->priorityHeap[position], eNums->priorityHeap[parent] ) )
					break;
				std::swap( eNums->priorityHeap[position], eNums->priorityHeap[parent] );
				position = parent;
			}
		}
	}
}

/*
===============
SV_AddEntitiesVisibleFromPoint
===============
*/
float g_svCullDist = -1.0f;
static bool SV_ClusterVisible(const svEntity_t &entity, int area, const byte *pvs)
{
	if (entity.numClusters <= 0 || (!CM_AreasConnected(area, entity.areanum) &&
		!CM_AreasConnected(area, entity.areanum2))) return false;
	for (int i = 0; i < entity.numClusters; ++i) {
		int cluster = entity.clusternums[i];
		if (pvs[cluster >> 3] & (1u << (cluster & 7))) return true;
	}
	for (int cluster = entity.clusternums[entity.numClusters - 1] + 1; cluster <= entity.lastCluster; ++cluster) {
		if (pvs[cluster >> 3] & (1u << (cluster & 7))) return true;
	}
	return false;
}

struct cachedVisibilityView_t {
	int area, cluster;
	byte states[MAX_GENTITIES]; // 0 = unchecked, 1 = hidden, 2 = visible
};
static cachedVisibilityView_t visibilityViews[MAX_CLIENTS];
static uint64_t visibilitySerial;
static int numVisibilityViews;

// The old one-view-per-entity cache thrashed when clients in different BSP
// clusters alternated. Keep a bounded working set for the immutable send pass.
// A portal viewpoint uses its own area/cluster key; per-client masks, distance
// checks and portal recursion remain outside this shared PVS-only cache.
static cachedVisibilityView_t *SV_SnapshotVisibilityView( uint64_t serial, int area, int cluster ) {
	if ( serial != visibilitySerial ) {
		visibilitySerial = serial;
		numVisibilityViews = 0;
	}
	for ( int i = 0; i < numVisibilityViews; ++i ) {
		if ( visibilityViews[i].area == area && visibilityViews[i].cluster == cluster )
			return &visibilityViews[i];
	}
	// More portal cameras than slots use the original direct test. Never evict
	// a view still in use by an enclosing recursive portal traversal.
	if ( numVisibilityViews == MAX_CLIENTS ) return NULL;
	cachedVisibilityView_t *view = &visibilityViews[numVisibilityViews++];
	view->area = area;
	view->cluster = cluster;
	Com_Memset( view->states, 0, sizeof(view->states) );
	return view;
}

static bool SV_CachedClusterVisible( cachedVisibilityView_t *view, int number,
	const svEntity_t &entity, int area, const byte *pvs ) {
	if ( !view ) return SV_ClusterVisible( entity, area, pvs );
	byte &state = view->states[number];
	if ( !state ) state = SV_ClusterVisible( entity, area, pvs ) ? 2 : 1;
	return state == 2;
}

// This working set is used only while sending one immutable world state.
struct snapshotCandidate_t {
	sharedEntity_t *entity;
	vec3_t center;
	float rangeSquared;
	int priority;
};
static snapshotCandidate_t candidates[MAX_GENTITIES];
static uint64_t candidateSerial;
static int numCandidates;

static void SV_CollectSnapshotCandidates(uint64_t serial)
{
	if (serial == candidateSerial) return;
	candidateSerial = serial;
	numCandidates = 0;
	for (int number = 0; number < sv.num_entities; ++number) {
		sharedEntity_t *ent = SV_GentityNum(number);
		if (!ent->r.linked || (ent->s.eFlags & EF_PERMANENT)) continue;
		if (ent->s.number != number) {
			Com_DPrintf("Fixing snapshot entity number %d to %d\n", ent->s.number, number);
			ent->s.number = number;
		}
		if (ent->r.svFlags & SVF_NOCLIENT) continue;
		auto &candidate = candidates[numCandidates++];
		candidate.entity = ent;
		candidate.priority = SV_SnapshotEntityPriority(ent);
		vec3_t size;
		VectorSubtract(ent->r.absmax, ent->r.absmin, size);
		VectorAdd(ent->r.absmin, ent->r.absmax, candidate.center);
		VectorScale(candidate.center, 0.5f, candidate.center);
		float range = (g_svCullDist != -1.0f) ? Q_max(0.0f, g_svCullDist + VectorLength(size)) : 0.0f;
		candidate.rangeSquared = range > 0.0f ? range * range : 0.0f;
	}
}

static float SV_OBPDenseSnapshotRangeSquared( const snapshotCandidate_t &candidate )
{
	float range = 0.0f;

	// Large-map interest management is intentionally conservative for actors.
	// Only dense worlds get these additional per-class limits; normal maps keep
	// their authored/PVS behaviour unchanged.
	if ( candidate.priority >= 6 ) {
		return candidate.rangeSquared; // players/NPCs/portals: map cull only
	}
	if ( candidate.priority == 5 || candidate.priority == 4 ) {
		range = 16384.0f;             // live projectiles and their short terminal-flight receipts
	} else if ( candidate.priority == 3 ) {
		range = 4096.0f;              // freestanding events/FX
	} else if ( candidate.priority == 2 ) {
		range = 8192.0f;              // movers/items/objectives
	} else {
		range = 5120.0f;              // ordinary scenery/temp entities
	}

	if ( candidate.rangeSquared > 0.0f && candidate.rangeSquared < range * range ) {
		return candidate.rangeSquared;
	}
	return range * range;
}

static void SV_AddEntitiesVisibleFromPoint( vec3_t origin, clientSnapshot_t *frame,
									snapshotEntityNumbers_t *eNums, qboolean portal, uint64_t batchSerial ) {
	int		e;
	sharedEntity_t *ent;
	svEntity_t	*svEnt;
	int		clientarea, clientcluster;
	int		leafnum;
	byte	*clientpvs;

	// during an error shutdown message we may need to transmit
	// the shutdown message after the server has shutdown, so
	// specfically check for it
	if ( !sv.state ) {
		return;
	}

	leafnum = CM_PointLeafnum (origin);
	clientarea = CM_LeafArea (leafnum);
	clientcluster = CM_LeafCluster (leafnum);

	// calculate the visible areas
	frame->areabytes = CM_WriteAreaBits( frame->areabits, clientarea );

	clientpvs = CM_ClusterPVS (clientcluster);

	SV_CollectSnapshotCandidates(batchSerial);
	cachedVisibilityView_t *visibilityView = SV_SnapshotVisibilityView( batchSerial, clientarea, clientcluster );
	for (int index = 0; index < numCandidates; ++index) {
		const auto &candidate = candidates[index];
		const float distanceSquared = DistanceSquared( origin, candidate.center );
		ent = candidate.entity;
		e = ent->s.number;
		// entities can be flagged to be sent to only one client
		if ( ent->r.svFlags & SVF_SINGLECLIENT ) {
			if ( ent->r.singleClient != frame->ps.clientNum ) {
				continue;
			}
		}
		// entities can be flagged to be sent to everyone but one client
		if ( ent->r.svFlags & SVF_NOTSINGLECLIENT ) {
			if ( ent->r.singleClient == frame->ps.clientNum ) {
				continue;
			}
		}

		svEnt = &sv.svEntities[e];

		// don't double add an entity through portals
		if ( svEnt->snapshotCounter == sv.snapshotCounter ) {
			continue;
		}

		// entities can request not to be sent to certain clients (NOTE: always send to ourselves)
		if ( e != frame->ps.clientNum && (ent->r.svFlags & SVF_BROADCASTCLIENTS)
			&& !((unsigned)frame->ps.clientNum < MAX_CLIENTS &&
			(ent->r.broadcastClients[frame->ps.clientNum / 32] & (1u << (frame->ps.clientNum % 32)))) )
		{
			continue;
		}
		// broadcast entities are always sent, and so is the main player so we don't see noclip weirdness
		if ( (ent->r.svFlags & SVF_BROADCAST) || e == frame->ps.clientNum
			|| ((unsigned)frame->ps.clientNum < MAX_CLIENTS &&
			(ent->r.broadcastClients[frame->ps.clientNum / 32] & (1u << (frame->ps.clientNum % 32)))) )
		{
			SV_AddEntToSnapshot( svEnt, ent, eNums, distanceSquared );
			continue;
		}

		if (ent->s.isPortalEnt)
		{ //rww - portal entities are always sent as well
			SV_AddEntToSnapshot( svEnt, ent, eNums, distanceSquared );
			continue;
		}

		// Distance is much cheaper than cluster/PVS work.  In very large/dense
		// worlds, reject distant low-value entities before touching visibility
		// caches; players/NPCs retain the map's normal visibility range.
		{
			float rangeSquared = candidate.rangeSquared;
			if ( numCandidates > eNums->softEntityLimit )
				rangeSquared = SV_OBPDenseSnapshotRangeSquared(candidate);
			if ( rangeSquared > 0.0f && distanceSquared >= rangeSquared ) continue;
		}

		// Only map-area and cluster visibility is shared. The preceding masks,
		// distance culling and portal recursion still use this client's view.
		if ( !SV_CachedClusterVisible( visibilityView, e, *svEnt, clientarea, clientpvs ) ) continue;

		// add it
		SV_AddEntToSnapshot( svEnt, ent, eNums, distanceSquared );

		// if its a portal entity, add everything visible from its camera position
		if ( ent->r.svFlags & SVF_PORTAL ) {
			if ( ent->s.generic1 ) {
				vec3_t dir;
				VectorSubtract(ent->s.origin, origin, dir);
				if ( VectorLengthSquared(dir) > (float) ent->s.generic1 * ent->s.generic1 ) {
					continue;
				}
			}
			eNums->visitedPortal = qtrue;
			SV_AddEntitiesVisibleFromPoint( ent->s.origin2, frame, eNums, qtrue, batchSerial );
		}
	}
}

/*
=============
SV_BuildClientSnapshot

Decides which entities are going to be visible to the client, and
copies off the playerstate and areabits.

This properly handles multiple recursive portals, but the render
currently doesn't.

For viewing through other player's eyes, client can be something other than client->gentity
=============
*/
static void SV_BuildClientSnapshot(client_t *client, batchPtr &batch) {
	vec3_t						org;
	clientSnapshot_t			*frame;
	// Snapshot construction and the bot visibility query run sequentially on
	// the server thread. Portal recursion shares this scratch; no callee enters
	// the game VM or starts another snapshot build. Avoid a 128 KiB stack array.
	static snapshotEntityNumbers_t entityNumbers;
	int							i;
	svEntity_t					*svEnt;
	sharedEntity_t				*clent;
	playerState_t				*ps;

	// bump the counter used to prevent double adding
	if (++sv.snapshotCounter == 0) {
		for (auto &entity : sv.svEntities) entity.snapshotCounter = 0;
		++sv.snapshotCounter;
	}

	// this is the frame we are creating
	frame = &client->frames[ client->netchan.outgoingSequence & PACKET_MASK ];

	// clear everything in this snapshot
	entityNumbers.numSnapshotEntities = 0;
	/* R156: modern local/LAN systems can afford a much larger working snapshot.
	 * Keep WAN conservative, but do not throw away useful projectile/event state
	 * on loopback, local bots or a LAN server just because the original engine
	 * was designed around dial-up-era packet budgets. */
	{
		const qboolean localHighRate = (client->netchan.remoteAddress.type == NA_LOOPBACK ||
			client->netchan.remoteAddress.type == NA_BOT ||
			(sv_lanForceRate->integer && Sys_IsLANAddress(&client->netchan.remoteAddress))) ? qtrue : qfalse;
		entityNumbers.softEntityLimit = localHighRate ? OBP_SNAPSHOT_LOCAL_SOFT_ENTITIES : OBP_SNAPSHOT_SOFT_ENTITIES;
	}
	entityNumbers.priorityHeapBuilt = qfalse;
	entityNumbers.visitedPortal = qfalse;
	Com_Memset( frame->areabits, 0, sizeof( frame->areabits ) );

	frame->num_entities = 0;
	frame->sequence = client->netchan.outgoingSequence;
	frame->batch = NULL;
	frame->entityNumbers = NULL;

	clent = client->gentity;
	if ( !clent || client->state == CS_ZOMBIE ) {
		return;
	}

	// grab the current playerState_t
	ps = SV_GameClientNum( client - svs.clients );
	frame->ps = *ps;
#ifdef _ONEBIT_COMBO
	frame->pDeltaOneBit = &ps->deltaOneBits;
	frame->pDeltaNumBit = &ps->deltaNumBits;
#endif

	if (ps->m_iVehicleNum)
	{ //get the vehicle's playerstate too then
		sharedEntity_t *veh = SV_GentityNum(ps->m_iVehicleNum);

		if (veh && veh->playerState)
		{ //Now VMA it and we've got ourselves a playerState
			playerState_t *vps = ((playerState_t *)VM_ArgPtr((intptr_t)veh->playerState));

            frame->vps = *vps;
#ifdef _ONEBIT_COMBO
			frame->pDeltaOneBitVeh = &vps->deltaOneBits;
			frame->pDeltaNumBitVeh = &vps->deltaNumBits;
#endif
		}
	}

	int							clientNum;
	// never send client's own entity, because it can
	// be regenerated from the playerstate
	clientNum = frame->ps.clientNum;
	if ( clientNum < 0 || clientNum >= MAX_GENTITIES ) {
		Com_Error( ERR_DROP, "SV_SvEntityForGentity: bad gEnt" );
	}
	svEnt = &sv.svEntities[ clientNum ];
	svEnt->snapshotCounter = sv.snapshotCounter;


	// find the client's viewpoint
	VectorCopy( ps->origin, org );
	org[2] += ps->viewheight;

	// add all the entities directly visible to the eye, which
	// may include portal entities that merge other viewpoints
	if (!batch) batch = std::make_shared<snapshotStateBatch_s>(++nextBatchSerial);
	SV_AddEntitiesVisibleFromPoint(org, frame, &entityNumbers, qfalse, batch->serial);

	sv_obpSnapshotStats.snapshotsBuilt++;
	sv_obpSnapshotStats.lastEntities = entityNumbers.numSnapshotEntities;
	sv_obpSnapshotStats.entitiesWritten += (unsigned long long)entityNumbers.numSnapshotEntities;
	if ( entityNumbers.numSnapshotEntities == MAX_SNAPSHOT_ENTITIES ) {
		sv_obpSnapshotStats.snapshotsAtCapacity++;
	}
	if ( entityNumbers.numSnapshotEntities > sv_obpSnapshotStats.peakEntities ) {
		sv_obpSnapshotStats.peakEntities = entityNumbers.numSnapshotEntities;
	}

	// Normal collection visits each entity once in ascending slot order.
	if (entityNumbers.visitedPortal || entityNumbers.priorityHeapBuilt) {
		std::sort(entityNumbers.snapshotEntities, entityNumbers.snapshotEntities + entityNumbers.numSnapshotEntities);
	}

	const int slot = (int)(client - svs.clients);
	frame->num_entities = entityNumbers.numSnapshotEntities;
	if (client->netchan.remoteAddress.type == NA_BOT && !client->demo.demorecording &&
		!(sv_autoDemo->integer && sv_autoDemoBots->integer)) {
		uint16_t *numbers = botSnapshotNumbers[slot];
		for (i = 0; i < frame->num_entities; ++i)
			numbers[i] = (uint16_t)entityNumbers.snapshotEntities[i];
		frame->entityNumbers = numbers;
		return;
	}

	// now that all viewpoint's areabits have been OR'd together, invert
	// all of them to make it a mask vector, which is what the renderer wants
	for ( i = 0 ; i < MAX_MAP_AREA_BYTES/4 ; i++ ) {
		((int *)frame->areabits)[i] = ((int *)frame->areabits)[i] ^ -1;
	}

	auto &buffer = snapshotHistory[slot][frame->sequence & PACKET_MASK];
	buffer.batch = batch;
	frame->batch = batch.get();
	if (frame->num_entities > buffer.capacity) {
		const int capacity = (frame->num_entities + 31) & ~31;
		buffer.numbers.reset(new (std::nothrow) uint16_t[capacity]);
		if (!buffer.numbers) Com_Error(ERR_FATAL, "Cannot allocate snapshot visibility list");
		svs.snapshotIndexCapacity += capacity - buffer.capacity;
		buffer.capacity = capacity;
	}
	for (i = 0; i < frame->num_entities; ++i) {
		int number = entityNumbers.snapshotEntities[i];
		buffer.numbers[i] = (uint16_t)number;
		batch->capture(number);
	}
	frame->entityNumbers = buffer.numbers.get();
}


// Game modules that use the botlib visibility interface get a snapshot on their
// first query and regular updates thereafter. OBP AI reads game entities directly.
void SV_EnableBotSnapshots(client_t *client) {
	client->botUsesSnapshots = qtrue;
	batchPtr batch;
	if (!client->demo.demorecording) SV_BuildClientSnapshot(client, batch);
}

// Pace datagrams in microseconds across each server tick.
#define	HEADER_RATE_BYTES	48		// include our header, IP header, and some overhead
static int SV_HostFrameMsec()
{
	return Q_max(1, 1000 / Q_max(1, sv_fps->integer));
}

static int SV_OBP_EffectiveClientRate(client_t *client)
{
	/* R156: loopback is memory transport, not a modem.  LAN force-rate likewise
	 * means the server administrator explicitly wants modern LAN throughput. */
	if (client->netchan.remoteAddress.type == NA_LOOPBACK)
		return 0; /* unlimited */
	if (sv_lanForceRate->integer && Sys_IsLANAddress(&client->netchan.remoteAddress))
		return OBP_MAX_CLIENT_RATE;
	return Q_max(1000, client->rate);
}

static bool SV_HasPacketBudget(client_t *client)
{
	if (SV_OBP_EffectiveClientRate(client) == 0)
		return true;
	return client->nextDatagramUsec < (int64_t(svs.time) + SV_HostFrameMsec()) * 1000;
}

static void SV_ChargeDatagram(client_t *client, int size)
{
	const int bytes = Q_min(size, NET_FRAGMENT_SIZE) + HEADER_RATE_BYTES;
	const int rate = SV_OBP_EffectiveClientRate(client);
	if (rate == 0) {
		client->nextDatagramUsec = int64_t(svs.time) * 1000;
		return;
	}
	client->nextDatagramUsec = (std::max)(client->nextDatagramUsec, int64_t(svs.time) * 1000)
		+ (int64_t(bytes) * 1000000 + rate - 1) / rate;
}

static void SV_SendFragmentWindow(client_t *client)
{
	while (client->netchan.unsentFragments && SV_HasPacketBudget(client)) {
		SV_ChargeDatagram(client, client->netchan.unsentLength - client->netchan.unsentFragmentStart);
		SV_Netchan_TransmitNextFragment(&client->netchan);
	}
}

qboolean SV_CanSendClientMessage(client_t *client)
{
	if (client->netchan.unsentFragments) SV_SendFragmentWindow(client);
	return !client->netchan.unsentFragments && svs.time >= client->nextSnapshotTime &&
		SV_HasPacketBudget(client) ? qtrue : qfalse;
}

extern void SV_WriteDemoMessage ( client_t *cl, msg_t *msg, int headerBytes );
/*
=======================
SV_SendMessageToClient

Called by SV_SendClientSnapshot and SV_SendClientGameState
=======================
*/
void SV_SendMessageToClient( msg_t *msg, client_t *client ) {

	// MW - my attempt to fix illegible server message errors caused by
	// packet fragmentation of initial snapshot.
	while(client->state&&client->netchan.unsentFragments)
	{
		// send additional message fragments if the last message
		// was too large to send at once
		Com_Printf ("[ISM]SV_SendClientGameState() [1] for %s, writing out old fragments\n", client->name);
		SV_Netchan_TransmitNextFragment(&client->netchan);
	}

	// record information about the message
	client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageSize = msg->cursize;
	client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageSent = svs.time;
	client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageAcked = -1;

	// save the message to demo.  this must happen before sending over network as that encodes the backing databuf
	if ( client->demo.demorecording && !client->demo.demowaiting ) {
		msg_t msgcopy = *msg;
		MSG_WriteByte( &msgcopy, svc_EOF );
		SV_WriteDemoMessage( client, &msgcopy, 0 );
	}

	// bots need to have their snapshots built, but
	// they query them directly without needing to be sent
	if ( client->demo.isBot ) {
		client->netchan.outgoingSequence++;
		client->demo.botReliableAcknowledge = client->reliableSent;
		return;
	}

	// send the datagram
	SV_Netchan_Transmit( client, msg );	//msg->cursize, msg->data );

	// Carry fractional datagram time across ticks. Snapshot cadence and
	// fragment delivery are independent; neither rounds a paid fragment
	// up to a whole additional host frame.
	SV_ChargeDatagram(client, msg->cursize);
	SV_SendFragmentWindow(client);
	const bool local = client->netchan.remoteAddress.type == NA_LOOPBACK ||
		(sv_lanForceRate->integer && Sys_IsLANAddress(&client->netchan.remoteAddress));
	const int interval = local ? SV_HostFrameMsec() : client->snapshotMsec;
	client->nextSnapshotTime = svs.time + interval;
	client->rateDelayed = (qboolean)(!local && (client->netchan.unsentFragments ||
		client->nextDatagramUsec > int64_t(client->nextSnapshotTime) * 1000));

	// don't pile up empty snapshots while connecting
	if ( client->state != CS_ACTIVE ) {
		// a gigantic connection message may have already put the nextSnapshotTime
		// more than a second away, so don't shorten it
		// do shorten if client is downloading
		if ( !*client->downloadName && client->nextSnapshotTime < svs.time + ((int) (1000.0 * com_timescale->value)) ) {
			client->nextSnapshotTime = svs.time + ((int) (1000 * com_timescale->value));
		}
	}
}


/*
=======================
SV_SendClientSnapshot

Also called by SV_FinalMessage

=======================
*/
extern cvar_t	*fs_gamedirvar;
static void SV_SendClientSnapshotImpl(client_t *client, batchPtr &batch) {
	static byte		msg_buf[MAX_MSGLEN];
	msg_t		msg;

	if (!client->sentGamedir)
	{ //rww - if this is the case then make sure there is an svc_setgame sent before this snap
		int i = 0;

		MSG_Init (&msg, msg_buf, sizeof(msg_buf));

		//have to include this for each message.
		MSG_WriteLong( &msg, client->lastClientCommand );

		MSG_WriteByte (&msg, svc_setgame);

		const char *gamedir = FS_GetCurrentGameDir(true);

		while (gamedir[i])
		{
			MSG_WriteByte(&msg, gamedir[i]);
			i++;
		}
		MSG_WriteByte(&msg, 0);

		// MW - my attempt to fix illegible server message errors caused by
		// packet fragmentation of initial snapshot.
		//rww - reusing this code here
		while(client->state&&client->netchan.unsentFragments)
		{
			// send additional message fragments if the last message
			// was too large to send at once
			Com_Printf ("[ISM]SV_SendClientGameState() [1] for %s, writing out old fragments\n", client->name);
			SV_Netchan_TransmitNextFragment(&client->netchan);
		}

		// record information about the message
		client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageSize = msg.cursize;
		client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageSent = svs.time;
		client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageAcked = -1;

		// send the datagram
		SV_Netchan_Transmit( client, &msg );	//msg->cursize, msg->data );

		client->sentGamedir = qtrue;
	}

	const bool localBot = client->netchan.remoteAddress.type == NA_BOT;
	if (!localBot || client->botUsesSnapshots || client->demo.demorecording ||
		(sv_autoDemo->integer && sv_autoDemoBots->integer)) {
		SV_BuildClientSnapshot(client, batch);
	}

	if ( sv_autoDemo->integer && !client->demo.demorecording ) {
		if ( client->netchan.remoteAddress.type != NA_BOT || sv_autoDemoBots->integer ) {
			SV_BeginAutoRecordDemos();
		}
	}

	if (localBot && !client->demo.demorecording) {
		client->nextSnapshotTime = svs.time + SV_BotSnapshotIntervalMsec();
		return;
	}

	MSG_Init (&msg, msg_buf, sizeof(msg_buf));
	msg.allowoverflow = qtrue;

	// NOTE, MRE: all server->client messages now acknowledge
	// let the client know which reliable clientCommands we have received
	MSG_WriteLong( &msg, client->lastClientCommand );

	// (re)send any reliable server commands
	SV_UpdateServerCommandsToClient( client, &msg,
		SV_CampaignCheckpointSnapshot(client) ? 0 : 65536 );

	// send over all the relevant entityState_t
	// and the playerState_t
	SV_WriteSnapshotToClient( client, &msg );

	// Add any download data if the client is downloading
	SV_WriteDownloadToClient( client, &msg );

	// check for overflow
	if ( msg.overflowed ) {
		Com_Printf ("WARNING: msg overflowed for %s\n", client->name);
		MSG_Clear (&msg);
	}

	SV_SendMessageToClient( &msg, client );
}


void SV_SendClientSnapshot(client_t *client) {
	batchPtr batch;
	SV_SendClientSnapshotImpl(client, batch);
}

/*
=======================
SV_SendClientMessages
=======================
*/
void SV_SendClientMessages( void ) {
	int			i;
	client_t	*c;

	batchPtr batch;
	// send a message to each connected client
	for (i=0, c = svs.clients ; i < sv_maxclients->integer ; i++, c++) {
		if (!c->state) {
			continue;		// not connected
		}

		if (!SV_CanSendClientMessage(c))
			continue;

		// generate and send a new message
		SV_SendClientSnapshotImpl(c, batch);
	}
}

