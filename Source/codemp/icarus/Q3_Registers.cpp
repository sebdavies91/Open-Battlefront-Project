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

#include "icarus.h"
#include "savegame.h"
#include "Q3_Registers.h"

extern	void	Q3_DebugPrint( int level, const char *format, ... );

varString_m		varStrings;
varFloat_m		varFloats;
varString_m		varVectors;	//Work around for vector types

int				numVariables = 0;

/*
-------------------------
Q3_VariableDeclared
-------------------------
*/

int Q3_VariableDeclared( const char *name )
{
	//Check the strings
	varString_m::iterator	vsi = varStrings.find( name );

	if ( vsi != varStrings.end() )
		return VTYPE_STRING;

	//Check the floats
	varFloat_m::iterator	vfi = varFloats.find( name );

	if ( vfi != varFloats.end() )
		return VTYPE_FLOAT;

	//Check the vectors
	varString_m::iterator	vvi = varVectors.find( name );

	if ( vvi != varVectors.end() )
		return VTYPE_VECTOR;

	return VTYPE_NONE;
}

/*
-------------------------
Q3_DeclareVariable
-------------------------
*/

void Q3_DeclareVariable( int type, const char *name )
{
	//Cannot declare the same variable twice
	if ( Q3_VariableDeclared( name ) != VTYPE_NONE )
		return;

	if ( numVariables >= MAX_VARIABLES )
	{
		Q3_DebugPrint( WL_ERROR, "too many variables already declared, maximum is %d\n", MAX_VARIABLES );
		return;
	}

	switch( type )
	{
	case TK_FLOAT:
		varFloats[ name ] = 0.0f;
		break;

	case TK_STRING:
		varStrings[ name ] = "NULL";
		break;

	case TK_VECTOR:
		varVectors[ name ] = "0.0 0.0 0.0";
		break;

	default:
		Q3_DebugPrint( WL_ERROR, "unknown 'type' for declare() function!\n" );
		return;
		break;
	}

	numVariables++;
}

/*
-------------------------
Q3_FreeVariable
-------------------------
*/

void Q3_FreeVariable( const char *name )
{
	//Check the strings
	varString_m::iterator	vsi = varStrings.find( name );

	if ( vsi != varStrings.end() )
	{
		varStrings.erase( vsi );
		numVariables--;
		return;
	}

	//Check the floats
	varFloat_m::iterator	vfi = varFloats.find( name );

	if ( vfi != varFloats.end() )
	{
		varFloats.erase( vfi );
		numVariables--;
		return;
	}

	//Check the strings
	varString_m::iterator	vvi = varVectors.find( name );

	if ( vvi != varVectors.end() )
	{
		varVectors.erase( vvi );
		numVariables--;
		return;
	}
}

/*
-------------------------
Q3_GetFloatVariable
-------------------------
*/

int Q3_GetFloatVariable( const char *name, float *value )
{
	//Check the floats
	varFloat_m::iterator	vfi = varFloats.find( name );

	if ( vfi != varFloats.end() )
	{
		*value = (*vfi).second;
		return true;
	}

	return false;
}

/*
-------------------------
Q3_GetStringVariable
-------------------------
*/

int Q3_GetStringVariable( const char *name, const char **value )
{
	//Check the strings
	varString_m::iterator	vsi = varStrings.find( name );

	if ( vsi != varStrings.end() )
	{
		*value = (const char *) ((*vsi).second).c_str();
		return true;
	}

	return false;
}

/*
-------------------------
Q3_GetVectorVariable
-------------------------
*/

int Q3_GetVectorVariable( const char *name, vec3_t value )
{
	//Check the strings
	varString_m::iterator	vvi = varVectors.find( name );

	if ( vvi != varVectors.end() )
	{
		const char *str = ((*vvi).second).c_str();

		sscanf( str, "%f %f %f", &value[0], &value[1], &value[2] );
		return true;
	}

	return false;
}

/*
-------------------------
Q3_InitVariables
-------------------------
*/

void Q3_InitVariables( void )
{
	varStrings.clear();
	varFloats.clear();
	varVectors.clear();

	if ( numVariables > 0 )
		Q3_DebugPrint( WL_WARNING, "%d residual variables found!\n", numVariables );

	numVariables = 0;
}

/*
-------------------------
Q3_SetVariable_Float
-------------------------
*/

int Q3_SetFloatVariable( const char *name, float value )
{
	//Check the floats
	varFloat_m::iterator	vfi = varFloats.find( name );

	if ( vfi == varFloats.end() )
		return VTYPE_FLOAT;

	(*vfi).second = value;

	return true;
}

/*
-------------------------
Q3_SetVariable_String
-------------------------
*/

int Q3_SetStringVariable( const char *name, const char *value )
{
	//Check the strings
	varString_m::iterator	vsi = varStrings.find( name );

	if ( vsi == varStrings.end() )
		return false;

	(*vsi).second = value;

	return true;
}

/*
-------------------------
Q3_SetVariable_Vector
-------------------------
*/

int Q3_SetVectorVariable( const char *name, const char *value )
{
	//Check the strings
	varString_m::iterator	vvi = varVectors.find( name );

	if ( vvi == varVectors.end() )
		return false;

	(*vvi).second = value;

	return true;
}

/*
-------------------------
Q3_VariableSaveFloats
-------------------------
*/

extern int AppendToSaveGame(unsigned long tag, const void *data, int length);
extern int ReadFromSaveGame(unsigned long tag, void *data, int length);

static interface_export_t VariableSaveInterface(void)
{
    interface_export_t io = {};
    io.I_WriteSaveData = AppendToSaveGame;
    io.I_ReadSaveData = ReadFromSaveGame;
    return io;
}
static bool VariableSaveStrings(interface_export_t *io, const varString_m &values)
{
    int count = (int)values.size();
    if (!IcarusSave::Count(count, MAX_VARIABLES) || !IcarusSave::Write(io, INT_ID('S','V','A','R'), &count, sizeof(count))) return false;
    for (varString_m::const_iterator it = values.begin(); it != values.end(); ++it)
        if (it->first.empty() || it->first.size() >= MAX_VAR_NAME ||
            !IcarusSave::StringWrite(io, INT_ID('S','I','D','L'), INT_ID('S','I','D','S'), it->first) ||
            !IcarusSave::StringWrite(io, INT_ID('S','V','S','Z'), INT_ID('S','V','A','L'), it->second)) return false;
    return true;
}
int Q3_VariableSave(void)
{
    interface_export_t io = VariableSaveInterface();
    int count = (int)varFloats.size();
    if (varFloats.size() + varStrings.size() + varVectors.size() > MAX_VARIABLES ||
        !IcarusSave::Write(&io, INT_ID('F','V','A','R'), &count, sizeof(count))) return false;
    for (varFloat_m::const_iterator it = varFloats.begin(); it != varFloats.end(); ++it)
        if (it->first.empty() || it->first.size() >= MAX_VAR_NAME ||
            !IcarusSave::StringWrite(&io, INT_ID('F','I','D','L'), INT_ID('F','I','D','S'), it->first) ||
            !IcarusSave::Write(&io, INT_ID('F','V','A','L'), &it->second, sizeof(float))) return false;
    return VariableSaveStrings(&io, varStrings) && VariableSaveStrings(&io, varVectors);
}
static bool VariableLoadStrings(interface_export_t *io, varString_m &values, std::set<std::string> &names)
{
    int count;
    if (!IcarusSave::Read(io, INT_ID('S','V','A','R'), &count, sizeof(count)) ||
        !IcarusSave::Count(count, MAX_VARIABLES) || names.size() + count > MAX_VARIABLES) return false;
    for (int i = 0; i < count; ++i) {
        std::string name, value;
        if (!IcarusSave::StringRead(io, INT_ID('S','I','D','L'), INT_ID('S','I','D','S'), name) ||
            name.empty() || name.size() >= MAX_VAR_NAME || !names.insert(name).second ||
            !IcarusSave::StringRead(io, INT_ID('S','V','S','Z'), INT_ID('S','V','A','L'), value)) return false;
        values[name] = value;
    }
    return true;
}
int Q3_VariableLoad(void)
{
    interface_export_t io = VariableSaveInterface();
    varFloat_m floats;
    varString_m strings, vectors;
    std::set<std::string> names;
    int count;
    if (!IcarusSave::Read(&io, INT_ID('F','V','A','R'), &count, sizeof(count)) || !IcarusSave::Count(count, MAX_VARIABLES)) return false;
    for (int i = 0; i < count; ++i) {
        std::string name; float value;
        if (!IcarusSave::StringRead(&io, INT_ID('F','I','D','L'), INT_ID('F','I','D','S'), name) ||
            name.empty() || name.size() >= MAX_VAR_NAME || !names.insert(name).second ||
            !IcarusSave::Read(&io, INT_ID('F','V','A','L'), &value, sizeof(value))) return false;
        floats[name] = value;
    }
    if (!VariableLoadStrings(&io, strings, names) || !VariableLoadStrings(&io, vectors, names)) return false;
    varFloats.swap(floats); varStrings.swap(strings); varVectors.swap(vectors);
    numVariables = (int)names.size();
    return true;
}
