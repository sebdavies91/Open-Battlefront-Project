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

// ICARUS Instance
//
//	-- jweier

// this include must remain at the top of every Icarus CPP file
#include "icarus.h"
#include "savegame.h"

#include <assert.h>

class CSequencer;
class CTaskManager;

//We can't put these on entity fields since all that stuff is in C
//which can't be changed due to VMs. So we'll use a global array
//and access by the entity index given.
CSequencer		*gSequencers[MAX_GENTITIES];
CTaskManager	*gTaskManagers[MAX_GENTITIES];

// Instance

ICARUS_Instance::ICARUS_Instance( void )
{
	m_GUID = 0;

	//to be safe
	memset(gSequencers,0, sizeof(gSequencers));
	memset(gTaskManagers,0, sizeof(gTaskManagers));

#ifdef _DEBUG

	m_DEBUG_NumSequencerAlloc		= 0;
	m_DEBUG_NumSequencerFreed		= 0;
	m_DEBUG_NumSequencerResidual	= 0;

	m_DEBUG_NumSequenceAlloc	= 0;
	m_DEBUG_NumSequenceFreed	= 0;
	m_DEBUG_NumSequenceResidual	= 0;

#endif

}

ICARUS_Instance::~ICARUS_Instance( void )
{
}

/*
-------------------------
Create
-------------------------
*/

ICARUS_Instance *ICARUS_Instance::Create( interface_export_t *ie )
{
	ICARUS_Instance *instance = new ICARUS_Instance;
	instance->m_interface = ie;
	Com_OPrintf( "ICARUS Instance successfully created\n" );
	return instance;
}

/*
-------------------------
Free
-------------------------
*/

int ICARUS_Instance::Free( void )
{
    // Detach first so a partially read/corrupt relationship cannot leave a
    // destructor following an already deleted parent or child.
    for (sequence_l::iterator it = m_sequences.begin(); it != m_sequences.end(); ++it) (*it)->DetachLinks();
    for (sequencer_l::iterator it = m_sequencers.begin(); it != m_sequencers.end(); ++it) {
        CTaskManager *tasks = (*it)->GetTaskManager();
        delete tasks;
        delete *it;
    }
    m_sequencers.clear();
    memset(gSequencers, 0, sizeof(gSequencers));
    memset(gTaskManagers, 0, sizeof(gTaskManagers));
    for (sequence_l::iterator it = m_sequences.begin(); it != m_sequences.end(); ++it) delete *it;
    m_sequences.clear(); m_signals.clear(); m_GUID = 0;
    return true;
}

/*
-------------------------
Delete
-------------------------
*/

int ICARUS_Instance::Delete( void )
{

	Free();

#ifdef _DEBUG

	Com_OPrintf( "\nICARUS Instance Debug Info:\n---------------------------\n" );

	Com_OPrintf( "Sequencers Allocated:\t%d\n", m_DEBUG_NumSequencerAlloc );

	Com_OPrintf( "Sequencers Freed:\t\t%d\n", m_DEBUG_NumSequencerFreed );

	Com_OPrintf( "Sequencers Residual:\t%d\n\n", m_DEBUG_NumSequencerResidual );

	Com_OPrintf( "Sequences Allocated:\t%d\n", m_DEBUG_NumSequenceAlloc );

	Com_OPrintf( "Sequences Freed:\t\t%d\n", m_DEBUG_NumSequenceFreed );

	Com_OPrintf( "Sequences Residual:\t\t%d\n\n", m_DEBUG_NumSequenceResidual );

	Com_OPrintf( "\n" );

#endif

	delete this;

	return true;
}

/*
-------------------------
GetSequencer
-------------------------
*/

CSequencer *ICARUS_Instance::GetSequencer( int ownerID )
{
	CSequencer		*sequencer = CSequencer::Create();
	CTaskManager	*taskManager = CTaskManager::Create();

	sequencer->Init( ownerID, m_interface, taskManager, this );

	taskManager->Init( sequencer );

	STL_INSERT( m_sequencers, sequencer );

#ifdef _DEBUG

	m_DEBUG_NumSequencerAlloc++;

#endif

	return sequencer;
}

/*
-------------------------
DeleteSequencer
-------------------------
*/

void ICARUS_Instance::DeleteSequencer( CSequencer *sequencer )
{
	// added 2/12/2 to properly delete blocks that were passed to the task manager
	sequencer->Recall();

	CTaskManager	*taskManager = sequencer->GetTaskManager();

	if ( taskManager )
	{
		taskManager->Free();
		delete taskManager;
	}

	m_sequencers.remove( sequencer );

	sequencer->Free();
	delete sequencer;

#ifdef _DEBUG

	m_DEBUG_NumSequencerFreed++;

#endif

}

/*
-------------------------
GetSequence
-------------------------
*/

CSequence *ICARUS_Instance::GetSequence( void )
{
	CSequence	*sequence = CSequence::Create();

	//Assign the GUID
	sequence->SetID( m_GUID++ );
	sequence->SetOwner( this );

	STL_INSERT( m_sequences, sequence );

#ifdef _DEBUG

	m_DEBUG_NumSequenceAlloc++;

#endif

	return sequence;
}

/*
-------------------------
GetSequence
-------------------------
*/

CSequence *ICARUS_Instance::GetSequence( int id )
{
	sequence_l::iterator	si;
	STL_ITERATE( si, m_sequences )
	{
		if ( (*si)->GetID() == id )
			return (*si);
	}

	return NULL;
}

/*
-------------------------
DeleteSequence
-------------------------
*/

void ICARUS_Instance::DeleteSequence( CSequence *sequence )
{
	m_sequences.remove( sequence );

	delete sequence;

#ifdef _DEBUG

	m_DEBUG_NumSequenceFreed++;

#endif
}

/*
-------------------------
AllocateSequences
-------------------------
*/

int ICARUS_Instance::AllocateSequences( int numSequences, int *idTable )
{
    std::set<int> ids;
    if (!IcarusSave::Count(numSequences)) return false;
    for (int i = 0; i < numSequences; ++i)
        if (!IcarusSave::ID(idTable[i]) || !ids.insert(idTable[i]).second) return false;
    for (int i = 0; i < numSequences; ++i) {
        CSequence *sequence = CSequence::Create();
        if (!sequence) return false;
        sequence->SetOwner(this); sequence->SetID(idTable[i]); m_sequences.push_back(sequence);
        if (idTable[i] >= m_GUID) m_GUID = idTable[i] + 1;
    }
    return true;
}

/*
-------------------------
SaveSequenceIDTable
-------------------------
*/

int ICARUS_Instance::SaveSequenceIDTable( void )
{
    int count = (int)m_sequences.size();
    if (!IcarusSave::Count(count) || !IcarusSave::Write(m_interface, INT_ID('#','S','E','Q'), &count, sizeof(count))) return false;
    std::vector<int> ids;
    for (sequence_l::iterator it = m_sequences.begin(); it != m_sequences.end(); ++it) ids.push_back((*it)->GetID());
    return IcarusSave::Write(m_interface, INT_ID('S','Q','T','B'), count ? &ids[0] : NULL, count * sizeof(int));
}

/*
-------------------------
SaveSequences
-------------------------
*/

int ICARUS_Instance::SaveSequences( void )
{
    if (!SaveSequenceIDTable()) return false;
    for (sequence_l::iterator it = m_sequences.begin(); it != m_sequences.end(); ++it)
        if (!(*it)->Save()) return false;
    return true;
}

/*
-------------------------
SaveSequencers
-------------------------
*/

int ICARUS_Instance::SaveSequencers( void )
{
    int count = (int)m_sequencers.size();
    if (!IcarusSave::Count(count, MAX_GENTITIES) ||
        !IcarusSave::Write(m_interface, INT_ID('#','S','Q','R'), &count, sizeof(count))) return false;
    for (sequencer_l::iterator it = m_sequencers.begin(); it != m_sequencers.end(); ++it)
        if (!(*it)->Save()) return false;
    return true;
}

/*
-------------------------
SaveSignals
-------------------------
*/

int ICARUS_Instance::SaveSignals( void )
{
    int count = (int)m_signals.size();
    if (!IcarusSave::Count(count) || !IcarusSave::Write(m_interface, INT_ID('I','S','I','G'), &count, sizeof(count))) return false;
    for (signal_m::iterator it = m_signals.begin(); it != m_signals.end(); ++it)
        if (!IcarusSave::StringWrite(m_interface, INT_ID('S','I','G','#'), INT_ID('S','I','G','N'), it->first)) return false;
    return true;
}

/*
-------------------------
Save
-------------------------
*/

int ICARUS_Instance::Save( void )
{
    double version = ICARUS_VERSION;
    int format = IcarusSave::FormatVersion;
    return IcarusSave::Write(m_interface, INT_ID('I','C','A','R'), &version, sizeof(version)) &&
        IcarusSave::Write(m_interface, INT_ID('I','C','V','R'), &format, sizeof(format)) &&
        IcarusSave::Write(m_interface, INT_ID('I','G','I','D'), &m_GUID, sizeof(m_GUID)) &&
        SaveSignals() && SaveSequences() && SaveSequencers() &&
        IcarusSave::Write(m_interface, INT_ID('I','E','N','D'), &version, sizeof(version));
}

/*
-------------------------
LoadSignals
-------------------------
*/

int ICARUS_Instance::LoadSignals( void )
{
    int count;
    if (!IcarusSave::Read(m_interface, INT_ID('I','S','I','G'), &count, sizeof(count)) || !IcarusSave::Count(count)) return false;
    for (int i = 0; i < count; ++i) {
        std::string signal;
        if (!IcarusSave::StringRead(m_interface, INT_ID('S','I','G','#'), INT_ID('S','I','G','N'), signal) ||
            signal.empty() || m_signals.count(signal)) return false;
        Signal(signal.c_str());
    }
    return true;
}

/*
-------------------------
LoadSequence
-------------------------
*/

int ICARUS_Instance::LoadSequence( void )
{
	CSequence	*sequence = GetSequence();

	//Load the sequence back in
	sequence->Load();

	//If this sequence had a higher GUID than the current, save it
	if ( sequence->GetID() > m_GUID )
		m_GUID = sequence->GetID();

	return true;
}

/*
-------------------------
LoadSequence
-------------------------
*/

int ICARUS_Instance::LoadSequences( void )
{
    int count;
    if (!IcarusSave::Read(m_interface, INT_ID('#','S','E','Q'), &count, sizeof(count)) || !IcarusSave::Count(count)) return false;
    std::vector<int> ids(count);
    if (!IcarusSave::Read(m_interface, INT_ID('S','Q','T','B'), count ? &ids[0] : NULL, count * sizeof(int)) ||
        !AllocateSequences(count, count ? &ids[0] : NULL)) return false;
    for (int i = 0; i < count; ++i) if (!GetSequence(ids[i])->Load()) return false;
    for (sequence_l::iterator it = m_sequences.begin(); it != m_sequences.end(); ++it) {
        CSequence *sequence = *it;
        std::set<CSequence *> chain;
        for (CSequence *p = sequence; p; p = p->GetParent()) if (!chain.insert(p).second) return false;
        chain.clear();
        for (CSequence *p = sequence; p; p = p->GetReturn()) if (!chain.insert(p).second) return false;
        for (int child = 0; child < sequence->GetNumChildren(); ++child)
            if (sequence->GetChildByIndex(child)->GetParent() != sequence) return false;
        if (sequence->GetParent()) {
            bool listed = false;
            CSequence *parent = sequence->GetParent();
            for (int child = 0; child < parent->GetNumChildren(); ++child)
                if (parent->GetChildByIndex(child) == sequence) listed = true;
            if (!listed) return false;
        }
    }
    return true;
}

/*
-------------------------
LoadSequencers
-------------------------
*/

int ICARUS_Instance::LoadSequencers( void )
{
    int count;
    if (!IcarusSave::Read(m_interface, INT_ID('#','S','Q','R'), &count, sizeof(count)) || !IcarusSave::Count(count, MAX_GENTITIES)) return false;
    std::set<int> owners;
    for (int i = 0; i < count; ++i) {
        CSequencer *sequencer = GetSequencer(-1);
        if (!sequencer || !sequencer->Load() || !owners.insert(sequencer->GetOwnerID()).second) return false;
    }
    return true;
}

/*
-------------------------
Load
-------------------------
*/

int ICARUS_Instance::Load( void )
{
    Free();
    double version = 0, footer = 0;
    int format = 0, nextID = 0;
    bool loaded = IcarusSave::Read(m_interface, INT_ID('I','C','A','R'), &version, sizeof(version)) && version == ICARUS_VERSION &&
        IcarusSave::Read(m_interface, INT_ID('I','C','V','R'), &format, sizeof(format)) && format == IcarusSave::FormatVersion &&
        IcarusSave::Read(m_interface, INT_ID('I','G','I','D'), &nextID, sizeof(nextID)) && IcarusSave::ID(nextID) &&
        LoadSignals() && LoadSequences() && nextID >= m_GUID && LoadSequencers() &&
        IcarusSave::Read(m_interface, INT_ID('I','E','N','D'), &footer, sizeof(footer)) && footer == ICARUS_VERSION;
    if (!loaded) { Free(); return false; }
    m_GUID = nextID;
    // Publish entity ownership only after every object and reference is validated.
    for (sequencer_l::iterator it = m_sequencers.begin(); it != m_sequencers.end(); ++it)
        if (!m_interface->I_LinkEntity((*it)->GetOwnerID(), *it, (*it)->GetTaskManager())) {
            Free(); return false;
        }
    return true;
}

/*
-------------------------
Signal
-------------------------
*/

void ICARUS_Instance::Signal( const char *identifier )
{
	m_signals[ identifier ] = 1;
}

/*
-------------------------
CheckSignal
-------------------------
*/

bool ICARUS_Instance::CheckSignal( const char *identifier )
{
	signal_m::iterator	smi;

	smi = m_signals.find( identifier );

	if ( smi == m_signals.end() )
		return false;

	return true;
}

/*
-------------------------
ClearSignal
-------------------------
*/

void ICARUS_Instance::ClearSignal( const char *identifier )
{
	m_signals.erase( identifier );
}

bool ICARUS_Instance::SequenceIsOwned(CSequence *sequence) const
{
    for (sequencer_l::const_iterator it = m_sequencers.begin(); it != m_sequencers.end(); ++it)
        if ((*it)->OwnsSequence(sequence)) return true;
    return false;
}
