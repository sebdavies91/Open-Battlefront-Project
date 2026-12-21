#ifndef OBP_FRAME_PACING_H
#define OBP_FRAME_PACING_H

#include <stdint.h>

/* Client-local frame deadlines in rate * milliseconds. Keeping the fractional
 * part avoids turning com_maxfps 60 into 62.5, or 144 into 166.7. The engine's
 * millisecond clock still determines the final 1 ms scheduling granularity.
 * A late frame rebases the deadline instead of creating a burst of catch-up
 * render frames. This never changes the elapsed time passed to simulation. */
struct obpFramePacer_t {
	uint32_t previousTime;
	int rate;
	int64_t remainingUnits;

	void reset() {
		previousTime = 0;
		rate = 0;
		remainingUnits = 0;
	}

	int minimumMsec(uint32_t frameTime, int requestedRate) {
		if (requestedRate <= 0) {
			reset();
			return 1;
		}
		const int nextRate = requestedRate > 1000 ? 1000 : requestedRate;
		if (rate != nextRate) {
			rate = nextRate;
			remainingUnits = 1000;
		} else {
			// Unsigned subtraction also handles the signed system-clock wrap.
			const uint32_t elapsed = frameTime - previousTime;
			remainingUnits += 1000 - int64_t(elapsed) * rate;
			if (remainingUnits <= 0 || remainingUnits > 1000)
				remainingUnits = 1000;
		}
		previousTime = frameTime;
		return int((remainingUnits + rate - 1) / rate);
	}
};

#endif
