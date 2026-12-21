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

// Script Command Sequences
//
//	-- jweier

// this include must remain at the top of every Icarus CPP file
#include "icarus.h"
#include "savegame.h"

#include <assert.h>

CSequence::CSequence( void )
{
	m_numCommands	= 0;
	m_flags			= 0;
	m_iterations	= 1;

	m_parent		= NULL;
	m_return		= NULL;
}

CSequence::~CSequence( void )
{
	Delete();
}

/*
-------------------------
Create
-------------------------
*/

CSequence *CSequence::Create( void )
{
	CSequence *seq = new CSequence;

	//TODO: Emit warning
	assert(seq);
	if ( seq == NULL )
		return NULL;

	seq->SetFlag( SQ_COMMON );

	return seq;
}

/*
-------------------------
Delete
-------------------------
*/

void CSequence::Delete( void )
{
	block_l::iterator	bi;
	sequence_l::iterator si;

	//Notify the parent of the deletion
	if ( m_parent )
	{
		m_parent->RemoveChild( this );
	}

	//Clear all children
	if ( m_children.size() > 0 )
	{
		/*for ( iterSeq = m_childrenMap.begin(); iterSeq != m_childrenMap.end(); iterSeq++ )
		{
			(*iterSeq).second->SetParent( NULL );
		}*/

		for ( si = m_children.begin(); si != m_children.end(); ++si )
		{
			(*si)->SetParent( NULL );
		}
	}
	m_children.clear();

	//Clear all held commands
	for ( bi = m_commands.begin(); bi != m_commands.end(); ++bi )
	{
		delete (*bi);	//Free() handled internally
	}

	m_commands.clear();
}


/*
-------------------------
AddChild
-------------------------
*/

void CSequence::AddChild( CSequence *child )
{
	assert( child );
	if ( child == NULL )
		return;

	m_children.insert( m_children.end(), child );
}

/*
-------------------------
RemoveChild
-------------------------
*/

void CSequence::RemoveChild( CSequence *child )
{
	assert( child );
	if ( child == NULL )
		return;

	//Remove the child
	m_children.remove( child );
}

/*
-------------------------
HasChild
-------------------------
*/

bool CSequence::HasChild( CSequence *sequence )
{
	sequence_l::iterator	ci;

	for ( ci = m_children.begin(); ci != m_children.end(); ++ci )
	{
		if ( (*ci) == sequence )
			return true;

		if ( (*ci)->HasChild( sequence ) )
			return true;
	}

	return false;
}

/*
-------------------------
SetParent
-------------------------
*/

void CSequence::SetParent( CSequence *parent )
{
	m_parent = parent;

	if ( parent == NULL )
		return;

	//Inherit the parent's properties (this avoids messy tree walks later on)
	if ( parent->m_flags & SQ_RETAIN )
		m_flags |= SQ_RETAIN;

	if ( parent->m_flags & SQ_PENDING )
		m_flags |= SQ_PENDING;
}

/*
-------------------------
PopCommand
-------------------------
*/

CBlock *CSequence::PopCommand( int type )
{
	CBlock	*command = NULL;

	//Make sure everything is ok
	assert( (type == POP_FRONT) || (type == POP_BACK) );

	if ( m_commands.empty() )
		return NULL;

	switch ( type )
	{
	case POP_FRONT:

		command = m_commands.front();
		m_commands.pop_front();
		m_numCommands--;

		return command;
		break;

	case POP_BACK:

		command = m_commands.back();
		m_commands.pop_back();
		m_numCommands--;

		return command;
		break;
	}

	//Invalid flag
	return NULL;
}

/*
-------------------------
PushCommand
-------------------------
*/

int CSequence::PushCommand( CBlock *block, int type )
{
	//Make sure everything is ok
	assert( (type == PUSH_FRONT) || (type == PUSH_BACK) );
	assert( block );

	switch ( type )
	{
	case PUSH_FRONT:

		m_commands.push_front( block );
		m_numCommands++;

		return true;
		break;

	case PUSH_BACK:

		m_commands.push_back( block );
		m_numCommands++;

		return true;
		break;
	}

	//Invalid flag
	return false;
}

/*
-------------------------
SetFlag
-------------------------
*/

void CSequence::SetFlag( int flag )
{
	m_flags |= flag;
}

/*
-------------------------
RemoveFlag
-------------------------
*/

void CSequence::RemoveFlag( int flag, bool children )
{
	m_flags &= ~flag;

	if ( children )
	{
		sequence_l::iterator	si;

		for ( si = m_children.begin(); si != m_children.end(); ++si )
		{
			(*si)->RemoveFlag( flag, true );
		}
	}
}

/*
-------------------------
HasFlag
-------------------------
*/

int CSequence::HasFlag( int flag )
{
	return (m_flags & flag);
}

/*
-------------------------
SetReturn
-------------------------
*/

void CSequence::SetReturn ( CSequence *sequence )
{
	assert( sequence != this );
	m_return = sequence;
}

/*
-------------------------
GetChild
-------------------------
*/

CSequence *CSequence::GetChildByIndex( int iIndex )
{
	if ( iIndex < 0 || iIndex >= (int)m_children.size() )
		return NULL;

	sequence_l::iterator iterSeq = m_children.begin();
	for ( int i = 0; i < iIndex; i++  )
	{
		++iterSeq;
	}
	return (*iterSeq);
}

/*
-------------------------
SaveCommand
-------------------------
*/

int CSequence::SaveCommand( CBlock *block )
{
    return IcarusSave::BlockWrite(m_owner->GetInterface(), block);
}

/*
-------------------------
Save
-------------------------
*/

int CSequence::Save( void )
{
    interface_export_t *io = m_owner->GetInterface();
    int parent = m_parent ? m_parent->GetID() : -1, next = m_return ? m_return->GetID() : -1;
    int children = (int)m_children.size(), commands = (int)m_commands.size();
    if (!IcarusSave::Count(children) || !IcarusSave::Count(commands) || commands != m_numCommands) return false;
    if (!IcarusSave::Write(io, INT_ID('S','P','I','D'), &parent, sizeof(parent)) ||
        !IcarusSave::Write(io, INT_ID('S','R','I','D'), &next, sizeof(next)) ||
        !IcarusSave::Write(io, INT_ID('S','N','C','H'), &children, sizeof(children))) return false;
    for (sequence_l::iterator it = m_children.begin(); it != m_children.end(); ++it) {
        int id = (*it)->GetID();
        if (!IcarusSave::Write(io, INT_ID('S','C','H','D'), &id, sizeof(id))) return false;
    }
    if (!IcarusSave::Write(io, INT_ID('S','F','L','G'), &m_flags, sizeof(m_flags)) ||
        !IcarusSave::Write(io, INT_ID('S','I','T','R'), &m_iterations, sizeof(m_iterations)) ||
        !IcarusSave::Write(io, INT_ID('S','N','M','C'), &commands, sizeof(commands))) return false;
    for (block_l::iterator it = m_commands.begin(); it != m_commands.end(); ++it)
        if (!SaveCommand(*it)) return false;
    return true;
}

/*
-------------------------
Load
-------------------------
*/

int CSequence::Load( void )
{
    interface_export_t *io = m_owner->GetInterface();
    int parent, next, children, commands;
    if (!IcarusSave::Read(io, INT_ID('S','P','I','D'), &parent, sizeof(parent)) ||
        !IcarusSave::Read(io, INT_ID('S','R','I','D'), &next, sizeof(next))) return false;
    m_parent = parent == -1 ? NULL : m_owner->GetSequence(parent);
    m_return = next == -1 ? NULL : m_owner->GetSequence(next);
    if ((parent != -1 && (!m_parent || m_parent == this)) ||
        (next != -1 && (!m_return || m_return == this))) return false;
    if (!IcarusSave::Read(io, INT_ID('S','N','C','H'), &children, sizeof(children)) || !IcarusSave::Count(children)) return false;
    std::set<int> ids;
    for (int i = 0; i < children; ++i) {
        int id;
        if (!IcarusSave::Read(io, INT_ID('S','C','H','D'), &id, sizeof(id)) || !ids.insert(id).second) return false;
        CSequence *child = m_owner->GetSequence(id);
        if (!child || child == this) return false;
        m_children.push_back(child);
    }
    if (!IcarusSave::Read(io, INT_ID('S','F','L','G'), &m_flags, sizeof(m_flags)) || (m_flags & ~127) ||
        !IcarusSave::Read(io, INT_ID('S','I','T','R'), &m_iterations, sizeof(m_iterations)) ||
        !IcarusSave::Read(io, INT_ID('S','N','M','C'), &commands, sizeof(commands)) || !IcarusSave::Count(commands)) return false;
    for (int i = 0; i < commands; ++i) {
        CBlock *block = IcarusSave::BlockRead(io);
        if (!block) return false;
        PushCommand(block, PUSH_BACK);
    }
    return true;
}
