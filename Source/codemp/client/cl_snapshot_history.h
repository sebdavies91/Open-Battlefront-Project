// Engine-private snapshot history. Include after client.h.
#pragma once

#include <cstdlib>
#include <cstring>

struct clParseEntityHistory_t {
	enum {
		PAGE_ENTITIES = 512,
		// A partially occupied oldest and newest page may coexist across a
		// logical ring wrap. The extra slot preserves both page generations.
		PAGE_COUNT = MAX_PARSE_ENTITIES / PAGE_ENTITIES + 1,
		SPARE_PAGES = (MAX_SNAPSHOT_ENTITIES + PAGE_ENTITIES - 1) / PAGE_ENTITIES
	};
	struct page_t {
		entityState_t *states;
		uint64_t number;
	} pages[PAGE_COUNT];
	entityState_t *spares[SPARE_PAGES];
	int spareCount, allocatedPages;
	uint64_t allocations, frees;

	entityState_t *read(uint64_t sequence) {
		const uint64_t number = sequence / PAGE_ENTITIES;
		page_t &page = pages[number % PAGE_COUNT];
		return page.states && page.number == number
			? page.states + sequence % PAGE_ENTITIES : NULL;
	}

	entityState_t *write(uint64_t sequence) {
		const uint64_t number = sequence / PAGE_ENTITIES;
		page_t &page = pages[number % PAGE_COUNT];
		if (!page.states) {
			if (spareCount) {
				page.states = spares[--spareCount];
				spares[spareCount] = NULL;
			} else {
				page.states = static_cast<entityState_t *>(
					std::malloc(PAGE_ENTITIES * sizeof(entityState_t)));
				if (!page.states) {
					Com_Error(ERR_FATAL, "Cannot allocate client snapshot history page");
					return NULL;
				}
				++allocatedPages;
				++allocations;
			}
		}
		// Any previous generation in this slot is more than the logical
		// ring capacity old, including its partially occupied tail.
		page.number = number;
		return page.states + sequence % PAGE_ENTITIES;
	}

	bool contains(uint64_t first, int count) {
		if (!count) return true;
		const uint64_t lastPage = (first + count - 1) / PAGE_ENTITIES;
		for (uint64_t number = first / PAGE_ENTITIES; number <= lastPage; ++number) {
			const page_t &page = pages[number % PAGE_COUNT];
			if (!page.states || page.number != number) return false;
		}
		return true;
	}

	void trim(uint64_t oldest) {
		const uint64_t oldestPage = oldest / PAGE_ENTITIES;
		for (page_t &page : pages) {
			if (!page.states || page.number >= oldestPage) continue;
			// Recycle at most one snapshot of pages. Stable workloads reuse
			// these next frame instead of allocating/freeing in the hot path.
			if (spareCount < SPARE_PAGES) spares[spareCount++] = page.states;
			else {
				std::free(page.states);
				--allocatedPages;
				++frees;
			}
			page.states = NULL;
		}
	}

	void clear() {
		for (page_t &page : pages) std::free(page.states);
		for (int i = 0; i < spareCount; ++i) std::free(spares[i]);
		std::memset(this, 0, sizeof(*this));
	}

	size_t memoryBytes() const {
		return size_t(allocatedPages) * PAGE_ENTITIES * sizeof(entityState_t);
	}
};

static_assert(MAX_PARSE_ENTITIES % clParseEntityHistory_t::PAGE_ENTITIES == 0,
	"Client snapshot history capacity must contain whole pages");
