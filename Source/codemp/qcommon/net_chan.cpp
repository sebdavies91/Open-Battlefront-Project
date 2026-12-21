/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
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

/*

packet header
-------------
4	outgoing sequence.  high bit will be set if this is a fragmented message
[2	qport (only for client to server)]
[4	fragment start byte]
[2	fragment length. if < FRAGMENT_SIZE, this is the last fragment]

if the sequence number is -1, the packet should be handled as an out-of-band
message instead of as part of a netcon.

All fragments will have the same sequence numbers.

The qport field is a workaround for bad address translating routers that
sometimes remap the client's source port on a packet during gameplay.

If the base part of the net address matches and the qport matches, then the
channel matches even if the IP port differs.  The IP port should be updated
to the new value before sending out any replies.

*/

#include "qcommon/qcommon.h"
#include <vector>

#define	MAX_PACKETLEN			1400		// max size of a network packet
#define	FRAGMENT_SIZE			NET_FRAGMENT_SIZE
#define	PACKET_HEADER			10			// two ints and a short

#define	FRAGMENT_BIT	(1<<31)

cvar_t		*showpackets;
cvar_t		*showdrop;
cvar_t		*qport;

static char *netsrcString[2] = {
	"client",
	"server"
};

/*
===============
Netchan_Init

===============
*/
void Netchan_Init( int port ) {
	port &= 0xffff;
	showpackets = Cvar_Get ("showpackets", "0", CVAR_TEMP );
	showdrop = Cvar_Get ("showdrop", "0", CVAR_TEMP );
	qport = Cvar_Get ("net_qport", va("%i", port), CVAR_INIT );
}

/*
==============
Netchan_Setup

called to open a channel to a remote system
==============
*/
// These channels are PODs copied by the server during a client-table resize.
static void Netchan_Reserve( byte *&buffer, int &capacity, int needed, int used )
{
	if ( needed <= capacity )
		return;
	const int rounded = (needed + 4095) & ~4095;
	const int next = Q_min( MAX_MSGLEN, Q_max( rounded, capacity * 2 ) );
	byte *replacement = static_cast<byte *>( Z_Malloc( next, TAG_GENERAL, qfalse ) );
	if ( used )
		memcpy( replacement, buffer, used );
	if ( buffer )
		Z_Free( buffer );
	buffer = replacement;
	capacity = next;
}

// Dense snapshots routinely exceed 64 KiB. Releasing their buffers after
// every packet made both ends allocate/copy the same working set again on
// the next frame. Reuse it while large messages continue, and release the
// excess after 64 consecutive small messages. The MAX_MSGLEN ceiling and
// disconnect cleanup still bound the allocation for each real connection.
static void Netchan_TrimBuffer( byte *&buffer, int &capacity, int &smallMessages, int length )
{
	if ( capacity <= 65536 || length > 65536 ) {
		smallMessages = 0;
		return;
	}
	if ( ++smallMessages >= 64 ) {
		Z_Free( buffer );
		buffer = NULL;
		capacity = 0;
		smallMessages = 0;
	}
}

void Netchan_FreeBuffers( netchan_t *chan )
{
	if ( chan->fragmentBuffer )
		Z_Free( chan->fragmentBuffer );
	if ( chan->unsentBuffer )
		Z_Free( chan->unsentBuffer );
	chan->fragmentBuffer = chan->unsentBuffer = NULL;
	chan->fragmentCapacity = chan->unsentCapacity = 0;
	chan->fragmentSmallMessages = chan->unsentSmallMessages = 0;
	chan->fragmentLength = chan->unsentLength = chan->unsentFragmentStart = 0;
	chan->unsentFragments = qfalse;
}

void Netchan_Setup( netsrc_t sock, netchan_t *chan, const netadr_t *adr, int qport ) {
	Netchan_FreeBuffers( chan );
	Com_Memset (chan, 0, sizeof(*chan));

	chan->sock = sock;
	chan->remoteAddress = *adr;
	chan->qport = qport;
	chan->incomingSequence = 0;
	chan->outgoingSequence = 1;
}

/*
=================
Netchan_TransmitNextFragment

Send one fragment of the current message
=================
*/
void Netchan_TransmitNextFragment( netchan_t *chan ) {
	msg_t		send;
	byte		send_buf[MAX_PACKETLEN];
	int			fragmentLength;

	// write the packet header
	MSG_InitOOB (&send, send_buf, sizeof(send_buf));				// <-- only do the oob here

	MSG_WriteLong( &send, chan->outgoingSequence | FRAGMENT_BIT );

	// send the qport if we are a client
	if ( chan->sock == NS_CLIENT ) {
		MSG_WriteShort( &send, qport->integer );
	}

	// copy the reliable message to the packet first
	fragmentLength = FRAGMENT_SIZE;
	if ( chan->unsentFragmentStart  + fragmentLength > chan->unsentLength ) {
		fragmentLength = chan->unsentLength - chan->unsentFragmentStart;
	}

	MSG_WriteLong( &send, chan->unsentFragmentStart );
	MSG_WriteShort( &send, fragmentLength );
	MSG_WriteData( &send, chan->unsentBuffer + chan->unsentFragmentStart, fragmentLength );

	// send the datagram
	NET_SendPacket( chan->sock, send.cursize, send.data, &chan->remoteAddress );

	if ( showpackets->integer ) {
		Com_Printf ("%s send %4i : s=%i fragment=%i,%i\n"
			, netsrcString[ chan->sock ]
			, send.cursize
			, chan->outgoingSequence - 1
			, chan->unsentFragmentStart, fragmentLength);
	}

	chan->unsentFragmentStart += fragmentLength;

	// this exit condition is a little tricky, because a packet
	// that is exactly the fragment length still needs to send
	// a second packet of zero length so that the other side
	// can tell there aren't more to follow
	if ( chan->unsentFragmentStart == chan->unsentLength && fragmentLength != FRAGMENT_SIZE ) {
		chan->outgoingSequence++;
		chan->unsentFragments = qfalse;
		Netchan_TrimBuffer( chan->unsentBuffer, chan->unsentCapacity,
			chan->unsentSmallMessages, chan->unsentLength );
	}
}


/*
===============
Netchan_Transmit

Sends a message to a connection, fragmenting if necessary
A 0 length will still generate a packet.
================
*/
void Netchan_Transmit( netchan_t *chan, int length, const byte *data ) {
	msg_t		send;
	byte		send_buf[MAX_PACKETLEN];

	if ( length < 0 || length > MAX_MSGLEN ) {
		Com_Error( ERR_DROP, "Netchan_Transmit: length = %i", length );
	}
	chan->unsentFragmentStart = 0;

	if (chan->unsentFragments)
	{
		Com_Printf("[ISM] Stomping Unsent Fragments %s\n",netsrcString[ chan->sock ]);
	}
	// fragment large reliable messages
	if ( length >= FRAGMENT_SIZE )
	{
		chan->unsentFragments = qtrue;
		chan->unsentLength = length;
		Netchan_Reserve( chan->unsentBuffer, chan->unsentCapacity, length, 0 );
		Com_Memcpy( chan->unsentBuffer, data, length );

		// only send the first fragment now
		Netchan_TransmitNextFragment( chan );

		return;
	}

	// write the packet header
	MSG_InitOOB (&send, send_buf, sizeof(send_buf));

	MSG_WriteLong( &send, chan->outgoingSequence );
	chan->outgoingSequence++;

	// send the qport if we are a client
	if ( chan->sock == NS_CLIENT ) {
		MSG_WriteShort( &send, qport->integer );
	}

	MSG_WriteData( &send, data, length );

	// send the datagram
	NET_SendPacket( chan->sock, send.cursize, send.data, &chan->remoteAddress );
	Netchan_TrimBuffer( chan->unsentBuffer, chan->unsentCapacity,
		chan->unsentSmallMessages, length );

	if ( showpackets->integer ) {
		Com_Printf( "%s send %4i : s=%i ack=%i\n"
			, netsrcString[ chan->sock ]
			, send.cursize
			, chan->outgoingSequence - 1
			, chan->incomingSequence );
	}
}

/*
=================
Netchan_Process

Returns qfalse if the message should not be processed due to being
out of order or a fragment.

Msg must be large enough to hold MAX_MSGLEN, because if this is the
final fragment of a multi-part message, the entire thing will be
copied out.
=================
*/
qboolean Netchan_Process( netchan_t *chan, msg_t *msg ) {
	int			sequence;
	//int			qport;
	int			fragmentStart, fragmentLength;
	qboolean	fragmented;

	// get sequence numbers
	MSG_BeginReadingOOB( msg );
	sequence = MSG_ReadLong( msg );

	// check for fragment information
	if ( sequence & FRAGMENT_BIT ) {
		sequence &= ~FRAGMENT_BIT;
		fragmented = qtrue;
	} else {
		fragmented = qfalse;
	}

	// read the qport if we are a server
	if ( chan->sock == NS_SERVER ) {
		/*qport = */MSG_ReadShort( msg );
	}

	// read the fragment information
	if ( fragmented ) {
		fragmentStart  = MSG_ReadLong( msg );
		fragmentLength = (unsigned short)MSG_ReadShort( msg );
	} else {
		fragmentStart = 0;		// stop warning message
		fragmentLength = 0;
	}

	if ( showpackets->integer ) {
		if ( fragmented ) {
			Com_Printf( "%s recv %4i : s=%i fragment=%i,%i\n"
				, netsrcString[ chan->sock ]
				, msg->cursize
				, sequence
				, fragmentStart, fragmentLength );
		} else {
			Com_Printf( "%s recv %4i : s=%i\n"
				, netsrcString[ chan->sock ]
				, msg->cursize
				, sequence );
		}
	}

	//
	// discard out of order or duplicated packets
	//
	if ( sequence <= chan->incomingSequence ) {
		if ( showdrop->integer || showpackets->integer ) {
			Com_Printf( "%s:Out of order packet %i at %i\n"
				, NET_AdrToString( &chan->remoteAddress )
				,  sequence
				, chan->incomingSequence );
		}
		return qfalse;
	}

	//
	// dropped packets don't keep the message from being used
	//
	chan->dropped = sequence - (chan->incomingSequence+1);
	if ( chan->dropped > 0 ) {
		if ( showdrop->integer || showpackets->integer ) {
			Com_Printf( "%s:Dropped %i packets at %i\n"
			, NET_AdrToString( &chan->remoteAddress )
			, chan->dropped
			, sequence );
		}
	}


	//
	// if this is the final framgent of a reliable message,
	// bump incoming_reliable_sequence
	//
	if ( fragmented ) {
		// make sure we
		if ( sequence != chan->fragmentSequence ) {
			chan->fragmentSequence = sequence;
			chan->fragmentLength = 0;
		}

		// if we missed a fragment, dump the message
		if ( fragmentStart != chan->fragmentLength ) {
			if ( showdrop->integer || showpackets->integer ) {
				Com_Printf( "%s:Dropped a message fragment\n"
				, NET_AdrToString( &chan->remoteAddress )
				, sequence);
			}
			// we can still keep the part that we have so far,
			// so we don't need to clear chan->fragmentLength

			//rww - not clearing this will allow us to piece together fragments belonging to other packets
			//that happen to have the same sequence (or so it seems). I am just going to clear it and force
			//the packet to be dropped.

			// hell yeah we have to dump the whole thing -gil
			// but I am scared - mw
			/*
			chan->fragmentLength = 0;
			chan->incomingSequence = sequence;
			chan->fragmentSequence = 0;
			*/
			return qfalse;
		}

		// copy the fragment to the fragment buffer
		if ( fragmentLength > FRAGMENT_SIZE || msg->readcount + fragmentLength > msg->cursize ||
			chan->fragmentLength + fragmentLength > MAX_MSGLEN ) {
			if ( showdrop->integer || showpackets->integer ) {
				Com_Printf ("%s:illegal fragment length\n"
				, NET_AdrToString (&chan->remoteAddress ) );
			}
			return qfalse;
		}

		if ( fragmentLength ) {
			Netchan_Reserve( chan->fragmentBuffer, chan->fragmentCapacity, chan->fragmentLength + fragmentLength, chan->fragmentLength );
			Com_Memcpy( chan->fragmentBuffer + chan->fragmentLength,
			msg->data + msg->readcount, fragmentLength );
		}

		chan->fragmentLength += fragmentLength;

		// if this wasn't the last fragment, don't process anything
		if ( fragmentLength == FRAGMENT_SIZE ) {
			return qfalse;
		}

		if ( chan->fragmentLength+4 > msg->maxsize ) {
			Com_Printf( "%s:fragmentLength %i > msg->maxsize\n"
				, NET_AdrToString (&chan->remoteAddress ),
				chan->fragmentLength+4 );
			return qfalse;
		}

		// copy the full message over the partial fragment

		// make sure the sequence number is still there
		*(int *)msg->data = LittleLong( sequence );

		if ( chan->fragmentLength )
			Com_Memcpy( msg->data + 4, chan->fragmentBuffer, chan->fragmentLength );
		msg->cursize = chan->fragmentLength + 4;
		Netchan_TrimBuffer( chan->fragmentBuffer, chan->fragmentCapacity,
			chan->fragmentSmallMessages, chan->fragmentLength );
		chan->fragmentLength = 0;
		msg->readcount = 4;	// past the sequence number
		msg->bit = 32;	// past the sequence number

		chan->incomingSequence = sequence;
		return qtrue;
	}

	//
	// the message can now be read from the current message pointer
	//
	chan->incomingSequence = sequence;
	Netchan_TrimBuffer( chan->fragmentBuffer, chan->fragmentCapacity,
		chan->fragmentSmallMessages, msg->cursize - msg->readcount );

	return qtrue;
}


//==============================================================================

/*
===================
NET_CompareBaseAdrMask

Compare without port, and up to the bit number given in netmask.
===================
*/
qboolean NET_CompareBaseAdrMask( const netadr_t *a, const netadr_t *b, unsigned int netmask )
{
	byte cmpmask, *addra, *addrb;
	int curbyte;

	if ( a->type != b->type )
		return qfalse;

	if ( a->type == NA_LOOPBACK )
		return qtrue;

	if ( a->type == NA_IP )
	{
		addra = (byte *)&a->ip;
		addrb = (byte *)&b->ip;

		if ( netmask > 32 )
			netmask = 32;
	}
	else
	{
		Com_Printf( "%s: bad address type\n", __func__ );
		return qfalse;
	}

	curbyte = netmask >> 3;

	if ( curbyte && memcmp( addra, addrb, curbyte ) )
		return qfalse;

	netmask &= 0x07;
	if ( netmask )
	{
		cmpmask = (1 << netmask) - 1;
		cmpmask <<= 8 - netmask;

		if ( (addra[curbyte] & cmpmask) == (addrb[curbyte] & cmpmask) )
			return qtrue;
	}
	else
		return qtrue;

	return qfalse;
}

/*
===================
NET_CompareBaseAdr

Compares without the port
===================
*/
qboolean NET_CompareBaseAdr( const netadr_t *a, const netadr_t *b )
{
	return NET_CompareBaseAdrMask( a, b, ~0U );
}

const char	*NET_AdrToString (const netadr_t *a)
{
	static	char	s[NET_ADDRSTRMAXLEN];

	if (a->type == NA_LOOPBACK) {
		Com_sprintf (s, sizeof(s), "loopback");
	} else if (a->type == NA_BOT) {
		Com_sprintf (s, sizeof(s), "bot");
	} else if (a->type == NA_IP) {
		Com_sprintf (s, sizeof(s), "%i.%i.%i.%i:%hu",
			a->ip[0], a->ip[1], a->ip[2], a->ip[3], BigShort(a->port));
	} else if (a->type == NA_BAD) {
		Com_sprintf (s, sizeof(s), "BAD");
	}

	return s;
}


qboolean	NET_CompareAdr (const netadr_t *a, const netadr_t *b)
{
	if (!NET_CompareBaseAdr(a, b))
		return qfalse;

	if (a->type == NA_IP)
	{
		if (a->port == b->port)
			return qtrue;
	}
	else
		return qtrue;

	return qfalse;
}


qboolean	NET_IsLocalAddress( const netadr_t *adr ) {
	return adr->type == NA_LOOPBACK ? qtrue : qfalse;
}



/*
=============================================================================

LOOPBACK BUFFERS FOR LOCAL PLAYER

=============================================================================
*/

// there needs to be enough loopback messages to hold a complete
// gamestate of maximum size
constexpr unsigned MAX_LOOPBACK = 4096;
static_assert(MAX_LOOPBACK > MAX_MSGLEN / FRAGMENT_SIZE + 1, "Loopback must hold a full gamestate");
static_assert((MAX_LOOPBACK & (MAX_LOOPBACK - 1)) == 0, "Loopback ring must be a power of two");

struct loopback_t {
    std::vector<byte> messages[MAX_LOOPBACK];
    unsigned get = 0;
    unsigned send = 0;
};
static loopback_t loopbacks[2];

qboolean NET_GetLoopPacket(netsrc_t sock, netadr_t *from, msg_t *message)
{
    loopback_t &loop = loopbacks[sock];
    if (loop.send - loop.get > MAX_LOOPBACK)
        loop.get = loop.send - MAX_LOOPBACK;
    while (loop.get != loop.send) {
        const auto &packet = loop.messages[loop.get++ & (MAX_LOOPBACK - 1)];
        if (packet.size() > (size_t)message->maxsize)
            continue;
        memcpy(message->data, packet.data(), packet.size());
        message->cursize = (int)packet.size();
        memset(from, 0, sizeof(*from));
        from->type = NA_LOOPBACK;
        return qtrue;
    }
    return qfalse;
}

void NET_SendLoopPacket(netsrc_t sock, int length, const void *data)
{
    if (length <= 0 || length > MAX_MSGLEN)
        return;
    loopback_t &loop = loopbacks[sock ^ 1];
    const byte *bytes = static_cast<const byte *>(data);
    loop.messages[loop.send++ & (MAX_LOOPBACK - 1)].assign(bytes, bytes + length);
}

//=============================================================================


void NET_SendPacket( netsrc_t sock, int length, const void *data, const netadr_t *to ) {

	// sequenced packets are shown in netchan, so just show oob
	if ( showpackets->integer && *(int *)data == -1 )	{
		Com_Printf ("send packet %4i\n", length);
	}

	if ( to->type == NA_LOOPBACK ) {
		NET_SendLoopPacket (sock, length, data);
		return;
	}
	if ( to->type == NA_BOT ) {
		return;
	}
	if ( to->type == NA_BAD ) {
		return;
	}

	Sys_SendPacket( length, data, to );
}

/*
===============
NET_OutOfBandPrint

Sends a text message in an out-of-band datagram
================
*/
void QDECL NET_OutOfBandPrint( netsrc_t sock, const netadr_t *adr, const char *format, ... ) {
	va_list		argptr;
	char		string[65507];


	// set the header
	string[0] = -1;
	string[1] = -1;
	string[2] = -1;
	string[3] = -1;

	va_start( argptr, format );
	Q_vsnprintf( string+4, sizeof(string)-4, format, argptr );
	va_end( argptr );

	// send the datagram
	NET_SendPacket( sock, strlen( string ), string, adr );
}

/*
===============
NET_OutOfBandPrint

Sends a data message in an out-of-band datagram (only used for "connect")
================
*/
void QDECL NET_OutOfBandData( netsrc_t sock, const netadr_t *adr, byte *format, int len ) {
	// The only binary OOB payload is a connect command (one userinfo string).
	byte packet[2 * BIG_INFO_STRING];
	if ( len < 8 || len > BIG_INFO_STRING - 4 )
		return;
	msg_t msg;
	MSG_InitOOB( &msg, packet, sizeof(packet) );
	MSG_WriteLong( &msg, -1 );
	MSG_WriteData( &msg, format, len );
	Huff_Compress( &msg, 12 );
	if ( !msg.overflowed )
		NET_SendPacket( sock, msg.cursize, msg.data, adr );
}




/*
=============
NET_StringToAdr

Traps "localhost" for loopback, passes everything else to system
=============
*/
qboolean	NET_StringToAdr( const char *s, netadr_t *a ) {
	char	base[MAX_STRING_CHARS];
	char	*port = NULL;

	if (!strcmp (s, "localhost")) {
		Com_Memset (a, 0, sizeof(*a));
		a->type = NA_LOOPBACK;
		return qtrue;
	}

	// look for a port number
	Q_strncpyz( base, s, sizeof( base ) );
	port = strchr( base, ':' );
	if ( port ) {
		*port = '\0';
		port++;
	}

	if ( !Sys_StringToAdr( base, a ) ) {
		a->type = NA_BAD;
		return qfalse;
	}

	// inet_addr returns this if out of range
	if ( a->ip[0] == 255 && a->ip[1] == 255 && a->ip[2] == 255 && a->ip[3] == 255 ) {
		a->type = NA_BAD;
		return qfalse;
	}

	if ( port ) {
		a->port = BigShort( (short)atoi( port ) );
	} else {
		a->port = BigShort( PORT_SERVER );
	}

	return qtrue;
}

