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

// snd_mix.c -- portable code to mix sounds for snd_dma.c

#include "client.h"
#include "snd_local.h"
#include "sdl/sdl_sound.h"
#include <algorithm>
#include <functional>

static portable_samplepair_t paintbuffer[PAINTBUFFER_SIZE];
// Hundreds of coincident, full-volume samples can exceed a signed 32-bit sum.
struct mixPair_t { int64_t left, right; };
static mixPair_t mixBuffer[PAINTBUFFER_SIZE];
int 	*snd_p, snd_linear_count, snd_vol;
short	*snd_out;



// FIXME: proper fix for that ?
#if !defined(_MSC_VER) || !id386
void S_WriteLinearBlastStereo16 (void)
{
	int		i;
	int		val;

	for (i=0 ; i<snd_linear_count ; i+=2)
	{
		val = snd_p[i]>>8;
		if (val > 0x7fff)
			snd_out[i] = 0x7fff;
		else if (val < (short)0x8000)
			snd_out[i] = (short)0x8000;
		else
			snd_out[i] = val;

		val = snd_p[i+1]>>8;
		if (val > 0x7fff)
			snd_out[i+1] = 0x7fff;
		else if (val < (short)0x8000)
			snd_out[i+1] = (short)0x8000;
		else
			snd_out[i+1] = val;
	}
}
#else
unsigned int uiMMXAvailable = 0;	// leave as 32 bit
__declspec( naked ) void S_WriteLinearBlastStereo16 (void)
{
	__asm {

 push edi
 push ebx

 mov ecx,ds:dword ptr[snd_linear_count]		// snd_linear_count is always even at this point, but not nec. mult of 4
 mov ebx,ds:dword ptr[snd_p]
 mov edi,ds:dword ptr[snd_out]

 cmp		[uiMMXAvailable], dword ptr 0
 je			NoMMX

// writes 8 items (128 bits) per loop pass...
//
 cmp		ecx,8
 jb			NoMMX

LWLBLoopTop_MMX:

 movq		mm1,[-8+ebx+ecx*4]
 movq		mm0,[-16+ebx+ecx*4]
 movq		mm3,[-24+ebx+ecx*4]
 movq		mm2,[-32+ebx+ecx*4]
 psrad		mm0,8
 psrad		mm1,8
 psrad		mm2,8
 psrad		mm3,8
 packssdw	mm0,mm1
 packssdw	mm2,mm3
 movq		[-8+edi+ecx*2],mm0
 movq		[-16+edi+ecx*2],mm2

 sub		ecx,8
 cmp		ecx,8
 jae		LWLBLoopTop_MMX

 emms

 // now deal with any remaining count...
 //
 jecxz		LExit

NoMMX:

// writes 2 items (32 bits) per loop pass...
//
LWLBLoopTop:
 mov eax,ds:dword ptr[-8+ebx+ecx*4]
 sar eax,8
 cmp eax,07FFFh
 jg LClampHigh
 cmp eax,0FFFF8000h
 jnl LClampDone
 mov eax,0FFFF8000h
 jmp LClampDone
LClampHigh:
 mov eax,07FFFh
LClampDone:
 mov edx,ds:dword ptr[-4+ebx+ecx*4]
 sar edx,8
 cmp edx,07FFFh
 jg LClampHigh2
 cmp edx,0FFFF8000h
 jnl LClampDone2
 mov edx,0FFFF8000h
 jmp LClampDone2
LClampHigh2:
 mov edx,07FFFh
LClampDone2:
 shl edx,16
 and eax,0FFFFh
 or edx,eax
 mov ds:dword ptr[-4+edi+ecx*2],edx

 sub ecx,2
 jnz LWLBLoopTop

LExit:
 pop ebx
 pop edi
 ret
	}
}

#endif


void S_TransferStereo16 (unsigned long *pbuf, int endtime)
{
	int		lpos;
	int		ls_paintedtime;

	snd_p = (int *) paintbuffer;
	ls_paintedtime = s_paintedtime;

	while (ls_paintedtime < endtime)
	{
	// handle recirculating buffer issues
		lpos = ls_paintedtime & ((dma.samples>>1)-1);

		snd_out = (short *) pbuf + (lpos<<1);

		snd_linear_count = (dma.samples>>1) - lpos;
		if (ls_paintedtime + snd_linear_count > endtime)
			snd_linear_count = endtime - ls_paintedtime;

		snd_linear_count <<= 1;

	// write a linear blast of samples
		S_WriteLinearBlastStereo16 ();

		snd_p += snd_linear_count;
		ls_paintedtime += (snd_linear_count>>1);

		if( CL_VideoRecording( ) )
		{
			if ( cls.state == CA_ACTIVE || cl_forceavidemo->integer) {
				CL_WriteAVIAudioFrame( (byte *)snd_out, snd_linear_count << 1 );
			}
		}
	}
}

/*
===================
S_TransferPaintBuffer

===================
*/
void S_TransferPaintBuffer(int endtime)
{
	int 	out_idx;
	int 	count;
	int 	out_mask;
	int 	*p;
	int 	step;
	int		val;
	unsigned long *pbuf;

	pbuf = (unsigned long *)dma.buffer;


	if ( s_testsound->integer ) {
		int		i;
		int		count;

		// write a fixed sine wave
		count = (endtime - s_paintedtime);
		for (i=0 ; i<count ; i++)
			paintbuffer[i].left = paintbuffer[i].right = (int)(sin((s_paintedtime+i)*0.1)*20000*256);
	}


	if (dma.samplebits == 16 && dma.channels == 2)
	{	// optimized case
		S_TransferStereo16 (pbuf, endtime);
	}
	else
	{	// general case
		p = (int *) paintbuffer;
		count = (endtime - s_paintedtime) * dma.channels;
		out_mask = dma.samples - 1;
		out_idx = s_paintedtime * dma.channels & out_mask;
		step = 3 - dma.channels;

		if (dma.samplebits == 16)
		{
			short *out = (short *) pbuf;
			while (count--)
			{
				val = *p >> 8;
				p+= step;
				if (val > 0x7fff)
					val = 0x7fff;
				else if (val < (short)0x8000)
					val = (short)0x8000;
				out[out_idx] = (short)val;
				out_idx = (out_idx + 1) & out_mask;
			}
		}
		else if (dma.samplebits == 8)
		{
			unsigned char *out = (unsigned char *) pbuf;
			while (count--)
			{
				val = *p >> 8;
				p+= step;
				if (val > 0x7fff)
					val = 0x7fff;
				else if (val < (short)0x8000)
					val = (short)0x8000;
				out[out_idx] = (short)((val>>8) + 128);
				out_idx = (out_idx + 1) & out_mask;
			}
		}
	}
}


/*
===============================================================================

CHANNEL MIXING

===============================================================================
*/
static void S_PaintChannelFrom16( channel_t *ch, const sfx_t *sfx, int count, int sampleOffset, int bufferOffset )
{
	mixPair_t *dest = mixBuffer + bufferOffset;
	const int left = ch->leftvol * snd_vol, right = ch->rightvol * snd_vol;
	if (!ch->doppler || ch->dopplerScale <= 1.0f) {
		const short *samples = sfx->pSoundData + sampleOffset;
		for (int i = 0; i < count; ++i) {
			dest[i].left += (samples[i] * left) >> 8;
			dest[i].right += (samples[i] * right) >> 8;
		}
	} else {
		float offset = sampleOffset;
		for (int i = 0; i < count; ++i, offset += ch->dopplerScale) {
			int sample = sfx->pSoundData[(int)offset];
			dest[i].left += (sample * left) >> 8;
			dest[i].right += (sample * right) >> 8;
		}
	}
}


void S_PaintChannelFromMP3( channel_t *ch, const sfx_t *sc, int count, int sampleOffset, int bufferOffset )
{
	int data;
	int leftvol, rightvol;
	signed short *sfx;
	int	i;
	mixPair_t *samp;
	static short tempMP3Buffer[PAINTBUFFER_SIZE];

	MP3Stream_GetSamples( ch, sampleOffset, count, tempMP3Buffer, qfalse );	// qfalse = not stereo

	leftvol = ch->leftvol*snd_vol;
	rightvol = ch->rightvol*snd_vol;
	sfx = tempMP3Buffer;

	samp = &mixBuffer[bufferOffset];


	while ( count & 3 ) {
		data = *sfx;
		samp->left += (data * leftvol)>>8;
		samp->right += (data * rightvol)>>8;

		sfx++;
		samp++;
		count--;
	}

	for ( i=0 ; i<count ; i += 4 ) {
		data = sfx[i];
		samp[i].left += (data * leftvol)>>8;
		samp[i].right += (data * rightvol)>>8;

		data = sfx[i+1];
		samp[i+1].left += (data * leftvol)>>8;
		samp[i+1].right += (data * rightvol)>>8;

		data = sfx[i+2];
		samp[i+2].left += (data * leftvol)>>8;
		samp[i+2].right += (data * rightvol)>>8;

		data = sfx[i+3];
		samp[i+3].left += (data * leftvol)>>8;
		samp[i+3].right += (data * rightvol)>>8;
	}
}


// subroutinised to save code dup (called twice)	-ste
//
void ChannelPaint(channel_t *ch, sfx_t *sc, int count, int sampleOffset, int bufferOffset)
{
	switch (sc->eSoundCompressionMethod)
	{
		case ct_16:

			S_PaintChannelFrom16		(ch, sc, count, sampleOffset, bufferOffset);
			break;

		case ct_MP3:

			S_PaintChannelFromMP3		(ch, sc, count, sampleOffset, bufferOffset);
			break;

		default:

			assert(0);	// debug aid, ignored in release. FIXME: Should we ERR_DROP here for badness-catch?
			break;
	}
}



// Identical PCM one-shots starting on the same sample share a waveform. Sum
// their stereo gains once while preserving the original per-voice rounding.
namespace {
	struct pcmGroup_t {
		const sfx_t *sound;
		int start;
		int64_t leftGain, rightGain;
		portable_samplepair_t remainder[256];
	};
	constexpr int minGroup = 4;
	pcmGroup_t pcmGroups[MAX_CHANNELS / minGroup];

	int S_GroupPcmVoices(int normalVolume, int voiceVolume, bool *grouped)
	{
		channel_t *voices[MAX_CHANNELS];
		int count = 0, groups = 0;
		for (auto &ch : s_channels) {
			if (ch.thesfx && ch.thesfx->eSoundCompressionMethod == ct_16 &&
				!ch.loopSound && !ch.doppler && (ch.leftvol || ch.rightvol))
				voices[count++] = &ch;
		}
		if (count < minGroup) return 0;
		std::sort(voices, voices + count, [](const channel_t *a, const channel_t *b) {
			if (a->thesfx != b->thesfx) return std::less<const sfx_t *>()(a->thesfx, b->thesfx);
			return a->startSample < b->startSample;
		});
		for (int first = 0; first < count; ) {
			int end = first + 1;
			while (end < count && voices[end]->thesfx == voices[first]->thesfx &&
				voices[end]->startSample == voices[first]->startSample) ++end;
			if (end - first >= minGroup) {
				auto &g = pcmGroups[groups++];
				g.sound = voices[first]->thesfx;
				g.start = (int)voices[first]->startSample;
				g.leftGain = g.rightGain = 0;
				memset(g.remainder, 0, sizeof(g.remainder));
				for (int i = first; i < end; ++i) {
					const channel_t &ch = *voices[i];
					grouped[voices[i] - s_channels] = true;
					const bool isVoice = ch.entchannel == CHAN_VOICE || ch.entchannel == CHAN_VOICE_ATTEN ||
						ch.entchannel == CHAN_VOICE_GLOBAL;
					const int volume = isVoice ? voiceVolume : normalVolume;
					int left = ch.leftvol * volume, right = ch.rightvol * volume;
					g.leftGain += left;
					g.rightGain += right;
					// (sample * gain) mod 256 depends only on the two low bytes.
					left &= 255;
					right &= 255;
					if (left || right) for (int n = 0; n < 256; ++n) {
						g.remainder[n].left += (n * left) & 255;
						g.remainder[n].right += (n * right) & 255;
					}
				}
			}
			first = end;
		}
		return groups;
	}

	void S_PaintPcmGroup(const pcmGroup_t &g, int begin, int end)
	{
		const int first = Q_max(begin, g.start);
		const int offset = first - g.start;
		const int count = Q_min(end - first, g.sound->iSoundLengthInSamples - offset);
		if (count <= 0) return;
		mixPair_t *dest = mixBuffer + (first - begin);
		const short *samples = g.sound->pSoundData + offset;
		for (int i = 0; i < count; ++i) {
			const int sample = samples[i];
			const auto &r = g.remainder[sample & 255];
			dest[i].left += (sample * g.leftGain - r.left) >> 8;
			dest[i].right += (sample * g.rightGain - r.right) >> 8;
		}
	}
}

void S_PaintChannels( int endtime ) {
	int 	i;
	int 	end;
	channel_t *ch;
	sfx_t	*sc;
	int		ltime, count;
	int		sampleOffset;
	int	normal_vol,voice_vol;
	const int firstSample = s_paintedtime;
	if (firstSample >= endtime) {
		S_DoLipSynchs(firstSample);
		return;
	}

	snd_vol = normal_vol = s_volume->value*256;
	voice_vol  = (int)(s_volumeVoice->value*256);
	bool grouped[MAX_CHANNELS] = {};
	const int groups = S_GroupPcmVoices(normal_vol, voice_vol, grouped);

//Com_Printf ("%i to %i\n", s_paintedtime, endtime);
	while ( s_paintedtime < endtime ) {
		// if paintbuffer is smaller than DMA buffer
		// we may need to fill it multiple times
		end = endtime;
		if ( endtime - s_paintedtime > PAINTBUFFER_SIZE ) {
			end = s_paintedtime + PAINTBUFFER_SIZE;
		}

		// clear the paint buffer to either music or zeros
		if ( s_rawend < s_paintedtime ) {
			if ( s_rawend ) {
				//Com_DPrintf ("background sound underrun\n");
			}
			memset(mixBuffer, 0, (end - s_paintedtime) * sizeof(mixBuffer[0]));
		} else {
			// copy from the streaming sound source
			int		s;
			int		stop;

			stop = (end < s_rawend) ? end : s_rawend;

			for ( i = s_paintedtime ; i < stop ; i++ ) {
				s = i&(MAX_RAW_SAMPLES-1);
				mixBuffer[i-s_paintedtime] = {s_rawsamples[s].left, s_rawsamples[s].right};
			}
//		if (i != end)
//			Com_Printf ("partial stream\n");
//		else
//			Com_Printf ("full stream\n");
			for ( ; i < end ; i++ ) {
				mixBuffer[i-s_paintedtime].left =
				mixBuffer[i-s_paintedtime].right = 0;
			}
		}

		for (int group = 0; group < groups; ++group)
			S_PaintPcmGroup(pcmGroups[group], s_paintedtime, end);

		// paint in the channels.
		ch = s_channels;
		for ( i = 0; i < MAX_CHANNELS ; i++, ch++ ) {
			if ( grouped[i] || !ch->thesfx || (ch->leftvol<0.25 && ch->rightvol<0.25 )) {
				continue;
			}

			if ( ch->entchannel == CHAN_VOICE || ch->entchannel == CHAN_VOICE_ATTEN || ch->entchannel == CHAN_VOICE_GLOBAL )
				snd_vol = voice_vol;
			else
				snd_vol = normal_vol;

			ltime = ch->loopSound ? s_paintedtime : Q_max(s_paintedtime, (int)ch->startSample);
			sc = ch->thesfx;

			// we might have to make 2 passes if it is
			//	a looping sound effect and the end of
			//	the sameple is hit...
			//
			do
			{
				if (ch->loopSound) {
					sampleOffset = ltime % sc->iSoundLengthInSamples;
				} else {
					sampleOffset = ltime - ch->startSample;
				}

				count = end - ltime;
				if ( ch->doppler && ch->dopplerScale > 1 ) {
					if ( sampleOffset + (count * ch->dopplerScale) > sc->iSoundLengthInSamples ) {
						count = (sc->iSoundLengthInSamples - sampleOffset) / ch->dopplerScale;

						// avoid infinite loop once length of remaining pSoundData (numerator)
						//	is smaller than dopplerScale (denominator), resulting in 0.
						if ( count == 0 ) {
							break;
						}
					}
				} else {
					if ( sampleOffset + count > sc->iSoundLengthInSamples ) {
						count = sc->iSoundLengthInSamples - sampleOffset;
					}
				}

				if ( count > 0 ) {
					ChannelPaint(ch, sc, count, sampleOffset, ltime - s_paintedtime);
					ltime += count;
				}
			} while ( ltime < end && ch->loopSound );
		}
/* temprem
		// paint in the looped channels.
		ch = loop_channels;
		for ( i = 0; i < numLoopChannels ; i++, ch++ ) {
			if ( !ch->thesfx || (!ch->leftvol && !ch->rightvol )) {
				continue;
			}

			{

				ltime = s_paintedtime;
				sc = ch->thesfx;

				if (sc->soundData==NULL || sc->soundLength==0) {
					continue;
				}
				// we might have to make two passes if it
				// is a looping sound effect and the end of
				// the sample is hit
				do {
					sampleOffset = (ltime % sc->soundLength);

					count = end - ltime;
					if ( sampleOffset + count > sc->soundLength ) {
						count = sc->soundLength - sampleOffset;
					}

					if ( count > 0 )
					{
						ChannelPaint(ch, sc, count, sampleOffset, ltime - s_paintedtime);
						ltime += count;
					}

				} while ( ltime < end);
			}
		}
*/
		// Clamp once after summing every source. Hold the device lock only
		// while committing the completed block to the callback's ring buffer.
		for (int n = 0; n < end - s_paintedtime; ++n) {
			paintbuffer[n].left = (int)std::max<int64_t>(-8388608, std::min<int64_t>(8388607, mixBuffer[n].left));
			paintbuffer[n].right = (int)std::max<int64_t>(-8388608, std::min<int64_t>(8388607, mixBuffer[n].right));
		}
		SNDDMA_BeginPainting();
		S_TransferPaintBuffer(end);
		SNDDMA_Submit();
		// Later blocks can move a streaming decoder past the samples for this frame.
		if (s_paintedtime == firstSample) S_DoLipSynchs(firstSample);
		s_paintedtime = end;
	}
}
