// The JOA Outcast conversion deliberately used some Academy/vehicle animation
// names for different motion clips. Only exact, verified campaign bytecode may
// opt in to those clips. Normal Academy scripts, vehicles, and modified scripts
// keep their existing meanings. This is source identification, not a signature
// or a permission boundary.
#pragma once

#include <algorithm>
#include <climits>
#include <vector>
#include "qcommon/md5.h"

namespace {

struct obpCinematicScript_t {
	const char *name;
	int length;
	const char *md5;
};

static const obpCinematicScript_t obpCinematicScripts[] = {
#define OBP_JK2_SCRIPT(name, length, md5) { name, length, md5 },
#include "obp_cinematic_script_manifest.inc"
#undef OBP_JK2_SCRIPT
};

static const char *const obpCinematicAnimationNames[] = {
#define OBP_JK2_ANIM(name) #name,
#include "../../game/obp_cinematic_anims.inc"
#undef OBP_JK2_ANIM
};

static bool ICARUS_IsOutcastAnimationName( const char *name )
{
	const char *const *end = obpCinematicAnimationNames +
		sizeof(obpCinematicAnimationNames) / sizeof(obpCinematicAnimationNames[0]);
	const char *const *found = std::lower_bound( obpCinematicAnimationNames, end, name,
		[]( const char *left, const char *right ) { return strcmp( left, right ) < 0; } );
	return found != end && !strcmp( *found, name );
}

static bool ICARUS_IsVerifiedOutcastScript( const char *name, const char *data, long length )
{
	if ( !name || !data || length < 8 || length > INT_MAX )
		return false;

	// The filesystem treats case and path separators alike. Do not collapse
	// directories or use a map-name heuristic: the exact script is the scope.
	std::string path( name );
	for ( size_t i = 0; i < path.size(); ++i )
	{
		if ( path[i] == '\\' ) path[i] = '/';
		if ( path[i] >= 'A' && path[i] <= 'Z' ) path[i] += 'a' - 'A';
	}
	if ( path.size() >= 4 && path.compare( path.size() - 4, 4, ".ibi" ) == 0 )
		path.resize( path.size() - 4 );

	const obpCinematicScript_t *entry = NULL;
	for ( size_t i = 0; i < sizeof(obpCinematicScripts) / sizeof(obpCinematicScripts[0]); ++i )
	{
		if ( path == obpCinematicScripts[i].name )
		{
			entry = &obpCinematicScripts[i];
			break;
		}
	}
	if ( !entry || length != entry->length )
		return false;

	MD5Context context;
	unsigned char digest[MD5_DIGEST_SIZE];
	char hex[MD5_DIGEST_SIZE * 2 + 1];
	static const char digits[] = "0123456789abcdef";
	MD5Init( &context );
	MD5Update( &context, reinterpret_cast<const unsigned char *>(data), (unsigned)length );
	MD5Final( &context, digest );
	for ( size_t i = 0; i < sizeof(digest); ++i )
	{
		hex[2 * i] = digits[digest[i] >> 4];
		hex[2 * i + 1] = digits[digest[i] & 15];
	}
	hex[sizeof(hex) - 1] = '\0';
	return !strcmp( hex, entry->md5 );
}

static int32_t ICARUS_ReadCinematicWord( const char *data )
{
	int32_t value;
	memcpy( &value, data, sizeof(value) );
	return LittleLong( value );
}

static bool ICARUS_CinematicStringType( int type )
{
	return type == TK_STRING || type == TK_IDENTIFIER || type == TK_CHAR;
}

static bool ICARUS_RemapOutcastScriptAnimations( const char *name, const char *data,
	long length, std::vector<char> &result )
{
	if ( !ICARUS_IsVerifiedOutcastScript( name, data, length ) )
		return false;
	if ( memcmp( data, IBI_HEADER_ID, IBI_HEADER_ID_LENGTH ) )
		return false;
	float version;
	memcpy( &version, data + IBI_HEADER_ID_LENGTH, sizeof(version) );
	if ( LittleFloat( version ) != IBI_VERSION )
		return false;

	struct edit_t { size_t lengthOffset, dataOffset; int length; };
	std::vector<edit_t> edits;
	const size_t size = (size_t)length;
	size_t cursor = IBI_HEADER_ID_LENGTH + sizeof(version);
	while ( cursor < size )
	{
		// IBI has packed, usually unaligned headers. Inspect raw payload offsets
		// instead of reserializing CBlock objects, which normalize random values.
		if ( size - cursor < 9 ) return false;
		const int blockID = ICARUS_ReadCinematicWord( data + cursor );
		const int members = ICARUS_ReadCinematicWord( data + cursor + 4 );
		cursor += 9;
		if ( blockID < ID_AFFECT || blockID >= NUM_IDS || members < 0 ||
			(size_t)members > (size - cursor) / 8 ) return false;
		const char *property = NULL;
		for ( int member = 0; member < members; ++member )
		{
			if ( size - cursor < 8 ) return false;
			const int type = ICARUS_ReadCinematicWord( data + cursor );
			const int bytes = ICARUS_ReadCinematicWord( data + cursor + 4 );
			const size_t lengthOffset = cursor + 4;
			cursor += 8;
			if ( bytes <= 0 || (size_t)bytes > size - cursor ) return false;
			const char *value = data + cursor;
			const bool stringType = ICARUS_CinematicStringType( type );
			if ( stringType )
			{
				if ( value[bytes - 1] || memchr( value, 0, bytes - 1 ) ) return false;
			}
			else switch ( type )
			{
			case TK_VECTOR: case TK_VECTOR_START:
				if ( bytes != sizeof(float) && bytes != sizeof(vector_t) ) return false;
				break;
			case TK_INT: case TK_FLOAT: case ID_RANDOM: case ID_GET: case ID_TAG:
			case TK_EQUALS: case TK_GREATER_THAN: case TK_LESS_THAN: case TK_NOT:
				if ( bytes != sizeof(float) ) return false;
				break;
			default: return false;
			}
			if ( blockID == ID_SET && members == 2 && stringType )
			{
				if ( member == 0 ) property = value;
				else if ( property && (!strcmp( property, "SET_ANIM_UPPER" ) ||
					!strcmp( property, "SET_ANIM_LOWER" ) || !strcmp( property, "SET_ANIM_BOTH" )) &&
					ICARUS_IsOutcastAnimationName( value ) )
				{
					edit_t edit = { lengthOffset, cursor, bytes };
					edits.push_back( edit );
				}
			}
			cursor += bytes;
		}
	}
	static const char prefix[] = "OBP_JK2_";
	const size_t prefixLength = sizeof(prefix) - 1;
	if ( edits.empty() || edits.size() > ((size_t)INT_MAX - size) / prefixLength )
		return false;

	// Validate the whole source before committing anything. Only animation
	// string bytes and their own length fields change; command order, flags,
	// waits, audio, and all other parameters remain byte-for-byte identical.
	std::vector<char> remapped;
	remapped.reserve( size + edits.size() * prefixLength );
	cursor = 0;
	for ( size_t i = 0; i < edits.size(); ++i )
	{
		const edit_t &edit = edits[i];
		remapped.insert( remapped.end(), data + cursor, data + edit.lengthOffset );
		const int32_t newLength = LittleLong( edit.length + (int)prefixLength );
		const char *lengthBytes = reinterpret_cast<const char *>(&newLength);
		remapped.insert( remapped.end(), lengthBytes, lengthBytes + sizeof(newLength) );
		remapped.insert( remapped.end(), prefix, prefix + prefixLength );
		remapped.insert( remapped.end(), data + edit.dataOffset, data + edit.dataOffset + edit.length );
		cursor = edit.dataOffset + edit.length;
	}
	remapped.insert( remapped.end(), data + cursor, data + size );
	result.swap( remapped );
	return true;
}

} // namespace
