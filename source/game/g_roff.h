// ROFF campaign movement, derived from Raven/OpenJK (GPL-2.0-or-later).
#ifndef __G_ROFF_H__
#define __G_ROFF_H__
#include "q_shared.h"
#define ROFF_VERSION 1
#define ROFF_VERSION2 2
#define MAX_ROFFS 128
#define MAXNUMDATA 4096
#define MAXNOTETRACKS 256
#define NOTETRACKSSIZE 256
#define ROFF_INFO_SIZE (1024 * 1024)
typedef struct move_rotate2_s {
	vec3_t origin_delta, rotate_delta;
	int mStartNote, mNumNotes;
} move_rotate2_t;
typedef struct roff_list_s {
	int type;
	char *fileName;
	int frames;
	move_rotate2_t *data;
	int NumData, mFrameTime;
	float mLerp;
	int mNumNoteTracks;
	char **mNoteTrackIndexes;
} roff_list_t;
extern roff_list_t roffs[MAX_ROFFS];
extern int num_roffs;
extern qboolean g_bCollidableRoffs;
void G_RoffInit(void);
int G_LoadRoff(const char *fileName);
void G_Roff(gentity_t *ent);
void G_RoffStop(gentity_t *ent);
#endif
