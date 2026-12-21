#ifndef OBP_SOUND_LOOP_GROUPS_H
#define OBP_SOUND_LOOP_GROUPS_H

#include <stdint.h>
#include <string.h>

/* A stable index of identical looping samples. It preserves the first
 * occurrence of every sample and the contribution order within each group.
 * Epochs avoid clearing a maximum-sized table for small ordinary scenes. */
template<int MaxLoops>
struct obpLoopGroups_t {
	static_assert(MaxLoops > 0 && (MaxLoops & (MaxLoops - 1)) == 0,
		"Loop group capacity must be a power of two");
	enum { BUCKETS = 2 * MaxLoops };
	const void *keys[BUCKETS];
	uint32_t stamps[BUCKETS];
	int tails[BUCKETS];
	int first[MaxLoops], next[MaxLoops];
	uint32_t epoch;
	int count;

	void begin() {
		if (++epoch == 0) {
			memset(stamps, 0, sizeof(stamps));
			epoch = 1;
		}
		count = 0;
	}

	void add(const void *key, int index) {
		uintptr_t bits = reinterpret_cast<uintptr_t>(key);
		bits ^= bits >> 16;
		bits *= uintptr_t(0x9e3779b1U);
		unsigned bucket = unsigned(bits >> 4) & (BUCKETS - 1);
		while (stamps[bucket] == epoch && keys[bucket] != key)
			bucket = (bucket + 1) & (BUCKETS - 1);
		next[index] = -1;
		if (stamps[bucket] != epoch) {
			stamps[bucket] = epoch;
			keys[bucket] = key;
			first[count++] = index;
		} else {
			next[tails[bucket]] = index;
		}
		tails[bucket] = index;
	}
};

#endif
