#include "kern_tgl_timeout_watch.hpp"
#include <cassert>

using namespace TGLTimeoutWatch;

int main() {
	State s {};
	// Record more than Slots entries to verify ring wrap and (index, result) bit-packing.
	for (uint32_t i = 0; i < Slots + 3; ++i) {
		note(s, 1000ULL + i * 10ULL, static_cast<int32_t>(i), (i % 2) == 1);
	}
	uint64_t out[2 + Slots * 2] {};
	publish(s, out);
	assert(out[0] == Schema && out[0] == 1);
	assert(out[1] == Slots + 3);
	// Slot 0..2 were overwritten by entries 8, 9, 10.
	assert(out[2] == 1080ULL && (out[3] & 0xffffffffULL) == 8 && (out[3] >> 32) == 0);
	assert(out[4] == 1090ULL && (out[5] & 0xffffffffULL) == 9 && (out[5] >> 32) == 1);
	assert(out[6] == 1100ULL && (out[7] & 0xffffffffULL) == 10 && (out[7] >> 32) == 0);
	// Slot 3 still holds entry 3.
	assert(out[2 + 3 * 2] == 1030ULL && (out[3 + 3 * 2] & 0xffffffffULL) == 3 && (out[3 + 3 * 2] >> 32) == 1);

	// Negative index preserves 32-bit pattern in low half without clobbering result bit.
	note(s, 2000ULL, -1, false);
	publish(s, out);
	const uint32_t slot = (Slots + 3) % Slots;
	assert(out[2 + slot * 2] == 2000ULL &&
	       (out[3 + slot * 2] & 0xffffffffULL) == 0xffffffffULL &&
	       (out[3 + slot * 2] >> 32) == 0);

	// Count saturates at UINT32_MAX.
	s.count = UINT32_MAX;
	note(s, 3000ULL, 5, true);
	assert(s.count == UINT32_MAX);
	return 0;
}
