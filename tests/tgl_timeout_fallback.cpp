#include "kern_tgl_timeout_fallback.hpp"
#include <cassert>

using namespace TGLTimeoutFallback;

int main() {
	State s {};
	// First NULL for an index is only recorded; a returned channel resets the streak.
	assert(!observe(s, 7, 1000, false));
	assert(s.calls == 1 && s.nulls == 1 && s.eligible == 0 && s.expired == 0);
	assert(!observe(s, 7, 2000, true));
	assert(s.consecutive[7] == 0);
	assert(!observe(s, 7, 3000, false));
	assert(s.consecutive[7] == 1);

	// Second NULL within 20 s (6 s and 19 s apart) triggers fallback and tracks longestGapNs.
	constexpr uint64_t sixSec = 6000000000ULL;
	constexpr uint64_t nineteenSec = 19000000000ULL;
	assert(observe(s, 7, 3000 + sixSec, false));
	assert(s.consecutive[7] == 2 && s.eligible == 1 && s.longestGapNs == sixSec);
	assert(observe(s, 7, 3000 + sixSec + nineteenSec, false));
	assert(s.consecutive[7] == 3 && s.eligible == 2 && s.longestGapNs == nineteenSec);
	recordChannel(s);
	assert(s.channels == 1);

	// Repeat strictly past WindowNs increments expired and resets streak to 1.
	const uint64_t last7 = 3000 + sixSec + nineteenSec;
	assert(!observe(s, 7, last7 + WindowNs + 1, false));
	assert(s.consecutive[7] == 1 && s.expired == 1);

	// Per-index isolation.
	assert(!observe(s, 8, 5001, false));
	assert(s.consecutive[8] == 1);

	// Backwards timestamp restarts streak without incrementing expired.
	const auto expiredBefore = s.expired;
	assert(!observe(s, 8, 4000, false));
	assert(s.consecutive[8] == 1 && s.expired == expiredBefore);

	// Negative / out-of-range indexes are counted but never eligible.
	const auto callsBefore = s.calls;
	const auto nullsBefore = s.nulls;
	assert(!observe(s, -1, 100, false));
	assert(!observe(s, static_cast<int32_t>(Slots), 101, false));
	assert(s.calls == callsBefore + 2 && s.nulls == nullsBefore + 2);

	// Counters saturate instead of wrapping; publish() outputs 7-word Schema 2 layout.
	State full {};
	full.calls = full.nulls = full.eligible = full.channels = full.expired = UINT32_MAX;
	full.longestGapNs = nineteenSec;
	recordChannel(full);
	assert(full.channels == UINT32_MAX);
	uint64_t out[PublishedWords] {};
	publish(full, out);
	assert(out[0] == Schema && out[0] == 2 &&
	       out[1] == UINT32_MAX && out[2] == UINT32_MAX &&
	       out[3] == UINT32_MAX && out[4] == UINT32_MAX &&
	       out[5] == UINT32_MAX && out[6] == nineteenSec);
	return 0;
}
