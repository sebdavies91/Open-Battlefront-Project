#pragma once
// Bounded tagged ICARUS save records. This is an OBP format, not a stock SP save.
#include <limits.h>
#include <memory>
#include <set>
#include <vector>

namespace IcarusSave {
const int FormatVersion = 1;
const int MaxRecords = 65536;
const int MaxMembers = 1024;
const int MaxString = 65536;

inline bool Write(interface_export_t *io, unsigned long tag, const void *data, int size)
{
    return size >= 0 && io && io->I_WriteSaveData && io->I_WriteSaveData(tag, data, size) != 0;
}
inline bool Read(interface_export_t *io, unsigned long tag, void *data, int size)
{
    return size >= 0 && io && io->I_ReadSaveData && io->I_ReadSaveData(tag, data, size) != 0;
}
inline bool Count(int value, int maximum = MaxRecords) { return value >= 0 && value <= maximum; }
inline bool ID(int value) { return value >= 0 && value < INT_MAX; }
inline bool StringWrite(interface_export_t *io, unsigned long lengthTag, unsigned long dataTag, const std::string &value)
{
    if (value.size() >= MaxString) return false;
    int size = (int)value.size() + 1;
    return Write(io, lengthTag, &size, sizeof(size)) && Write(io, dataTag, value.c_str(), size);
}
inline bool StringRead(interface_export_t *io, unsigned long lengthTag, unsigned long dataTag, std::string &value)
{
    int size;
    if (!Read(io, lengthTag, &size, sizeof(size)) || size <= 0 || size > MaxString) return false;
    std::vector<char> bytes(size);
    if (!Read(io, dataTag, &bytes[0], size) || bytes[size - 1] ||
        memchr(&bytes[0], 0, size - 1)) return false;
    value.assign(&bytes[0], size - 1);
    return true;
}
inline bool MemberValid(int type, int size, const void *data)
{
    if (size <= 0 || size > MaxString || !data) return false;
    if ((type == TK_FLOAT || type == ID_RANDOM || type == ID_GET || type == ID_TAG ||
        type == TK_VECTOR || type == TK_VECTOR_START) && size == sizeof(float)) {
        float value;
        memcpy(&value, data, sizeof(value));
        if (!(value >= -1000000000.0f && value <= 1000000000.0f)) return false;
    }
    switch (type) {
    case TK_STRING: case TK_IDENTIFIER: case TK_CHAR:
        return ((const char *)data)[size - 1] == 0 && !memchr(data, 0, size - 1);
    case TK_VECTOR: case TK_VECTOR_START:
        return size == sizeof(float) || size == sizeof(vector_t);
    case TK_INT: case TK_FLOAT: case ID_RANDOM: case ID_TAG: case ID_GET:
    case TK_EQUALS: case TK_GREATER_THAN: case TK_LESS_THAN: case TK_NOT:
        return size == sizeof(float);
    default: return false;
    }
}
inline bool Atom(CBlock *block, int &index, int depth = 0)
{
    if (depth > 32 || index >= block->GetNumMembers()) return false;
    CBlockMember *member = block->GetMember(index++);
    int type = member->GetID();
    int children = (type == TK_VECTOR || type == TK_VECTOR_START) && member->GetSize() == sizeof(float) ? 3 :
        (type == ID_GET || type == ID_RANDOM || type == ID_TAG) ? 2 : 0;
    for (int i = 0; i < children; ++i) if (!Atom(block, index, depth + 1)) return false;
    return true;
}
inline bool BlockShape(CBlock *block)
{
    int index = 0, atoms = 0, minimum = 0;
    while (index < block->GetNumMembers()) { if (!Atom(block, index)) return false; ++atoms; }
    switch (block->GetBlockID()) {
    case ID_SOUND: case ID_MOVE: case ID_ROTATE: case ID_SET: case ID_LOOP:
    case ID_DECLARE: case ID_PLAY: minimum = 2; break;
    case ID_AFFECT: minimum = 3; break; // Parsed sequences append their destination ID.
    case ID_IF: minimum = (block->GetFlags() & BF_ELSE) ? 5 : 4; break;
    case ID_WAIT: case ID_PRINT: case ID_USE: case ID_RUN: case ID_KILL: case ID_REMOVE:
    case ID_DO: case ID_DOWAIT: case ID_FREE: case ID_SIGNAL: case ID_WAITSIGNAL: minimum = 1; break;
    case ID_CAMERA:
        if (!block->GetNumMembers() || block->GetMember(0)->GetID() != TK_FLOAT) return false;
        switch ((int)*(float *)block->GetMemberData(0)) {
        case TYPE_ENABLE: case TYPE_DISABLE: minimum = 1; break;
        case TYPE_PATH: minimum = 2; break;
        case TYPE_ZOOM: case TYPE_MOVE: case TYPE_SHAKE: case TYPE_ROLL: case TYPE_DISTANCE: minimum = 3; break;
        case TYPE_PAN: case TYPE_TRACK: case TYPE_FOLLOW: minimum = 4; break;
        case TYPE_FADE: minimum = 6; break;
        default: return false;
        }
        break;
    default: break;
    }
    return atoms >= minimum;
}
inline bool BlockWrite(interface_export_t *io, CBlock *block)
{
    if (!block) return false;
    int id = block->GetBlockID(), count = block->GetNumMembers();
    unsigned char flags = block->GetFlags();
    if (id < ID_AFFECT || id >= NUM_IDS || !Count(count, MaxMembers)) return false;
    if (!Write(io, INT_ID('B','L','I','D'), &id, sizeof(id)) ||
        !Write(io, INT_ID('B','F','L','G'), &flags, sizeof(flags)) ||
        !Write(io, INT_ID('B','N','U','M'), &count, sizeof(count))) return false;
    for (int i = 0; i < count; ++i) {
        CBlockMember *member = block->GetMember(i);
        int type = member->GetID(), size = member->GetSize();
        if (!MemberValid(type, size, member->GetData()) ||
            !Write(io, INT_ID('B','M','I','D'), &type, sizeof(type)) ||
            !Write(io, INT_ID('B','S','I','Z'), &size, sizeof(size)) ||
            !Write(io, INT_ID('B','M','E','M'), member->GetData(), size)) return false;
    }
    return true;
}
inline CBlock *BlockRead(interface_export_t *io)
{
    int id, count;
    unsigned char flags;
    if (!Read(io, INT_ID('B','L','I','D'), &id, sizeof(id)) || id < ID_AFFECT || id >= NUM_IDS ||
        !Read(io, INT_ID('B','F','L','G'), &flags, sizeof(flags)) ||
        !Read(io, INT_ID('B','N','U','M'), &count, sizeof(count)) || !Count(count, MaxMembers)) return NULL;
    std::unique_ptr<CBlock> block(new CBlock);
    block->Create(id); block->SetFlags(flags);
    for (int i = 0; i < count; ++i) {
        int type, size;
        if (!Read(io, INT_ID('B','M','I','D'), &type, sizeof(type)) ||
            !Read(io, INT_ID('B','S','I','Z'), &size, sizeof(size)) || size <= 0 || size > MaxString) return NULL;
        std::vector<unsigned char> bytes(size);
        if (!Read(io, INT_ID('B','M','E','M'), &bytes[0], size) || !MemberValid(type, size, &bytes[0])) return NULL;
        std::unique_ptr<CBlockMember> member(new CBlockMember);
        member->SetID(type);
        member->SetData(&bytes[0], size); // Preserve exact token IDs and raw data, including cached random values.
        block->AddMember(member.release());
    }
    if (!BlockShape(block.get())) return NULL;
    return block.release();
}
}
