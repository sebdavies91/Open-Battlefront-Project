/* OBP campaign saves. Shared by the native engine, game VM and menu VM. */
#ifndef OBP_SAVEGAME_H
#define OBP_SAVEGAME_H

#include <stdint.h>

/* Explicit extension numbers leave the legacy Raven syscall tables intact. */
#define G_OBP_SAVEGAME_IO 9500
#define GAME_OBP_SAVEGAME 9500
#define OBP_SAVE_FORMAT 1
#define OBP_SAVE_MAGIC "OBPSAVE"
#define OBP_SAVE_MAX_BYTES (128u * 1024u * 1024u)
#define OBP_SAVE_TAG(a,b,c,d) ((uint32_t)(a) | ((uint32_t)(b)<<8) | ((uint32_t)(c)<<16) | ((uint32_t)(d)<<24))

enum { OBP_SAVE_CAN_WRITE, OBP_SAVE_WRITE, OBP_SAVE_READ, OBP_SAVE_FINISH,
       OBP_SAVE_FINISH_CHECKPOINT };
enum { OBP_SAVE_IO_WRITE, OBP_SAVE_IO_READ, OBP_SAVE_IO_GHOUL2_WRITE,
       OBP_SAVE_IO_GHOUL2_READ, OBP_SAVE_IO_ERROR };

/* Ghoul2 I/O's tag identifies the owner, not an on-disk chunk. A standalone
 * weapon keeps a future hand/wrist attachment for CopySpecificG2Model; that
 * is not an attachment to its own model zero. Entity instances are complete
 * attachment graphs and always use the normal, strict graph validation. */
enum { OBP_SAVE_GHOUL2_ENTITY, OBP_SAVE_GHOUL2_WEAPON_TEMPLATE };

/* Fixed metadata prefix: the menu can list slots without loading world data. */
typedef struct {
    char magic[8];
    uint32_t version;
    uint32_t headerBytes;
    uint32_t payloadBytes;
    uint32_t payloadCRC;
    uint32_t pointerBytes;
    uint32_t endian;
    uint32_t mapChecksum;
    int32_t serverTime;
    char build[80];
    char map[64];
    char timestamp[32];
    char description[96];
} obpSaveHeader_t;

#endif
