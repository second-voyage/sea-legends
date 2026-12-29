// The mouse wheel in the lists of the menu pages (goods, crew, ships); the original knows none. The list under the pointer goes up or down while the pointer stays where it is. The next
// time the page waits for something to happen, the game itself draws the list as after its own key for a page (documented address 0x35ea0). As there, the chosen row stays the same one while
// it can be seen, and else it is the first or the last that can. Until then the place where the page waits (AT) is replaced by "int 0xf2", which calls hook().
#pragma once
#include <algorithm>
#include <cstring>

template <class M> class Wheel {
	using u8 = uint8_t; using u32 = uint32_t; using s16 = int16_t;
	static constexpr u32 S = 0x400000, AT = S + 0x364e3, DRAW = S + 0x35d86, BACK = S + 0x365d0; static constexpr u8 BEFORE[7] = { 0x5d, 0x5f, 0x5e, 0x59, 0xc3, 0xbb, 0x08 }; // DRAW: the list, what is chosen in it, and to the screen
	static constexpr u32 TOP = 0x1bc56a, WINDOWS = 0x1bc56e, PAGE = 0x364c0, COLUMN = 0xcc54c, COLUMN_SIZE = 0x2e, KIND = 0x1352ec; // see hover.h
	static constexpr int ROWS = 12; static constexpr double PATIENCE = 500; // ms, after which it is not wanted any more
	enum { A, C, D, B, SP, BP, SI, DI };
	M &m; bool hooked_ = false; int column_ = 0, rows_ = 0; double until_ = 0;

	int s(u32 at) const { return m.template rd<s16>(at); }
	// The one the pointer is over, as the original divides the screen (0x33ee0), or -1 if there is no page on top or all of its list can be seen.
	int column(int x) const {
		const int top = m.template rd<int32_t>(S + TOP); if (top < 0 || top > 31) return -1; const u32 w = m.template rd<u32>(S + WINDOWS + 4 * top); if (w < S || w >= M::HEAP_END - 0xee || !s(w) || m.template rd<u32>(w + 0xde) != S + PAGE) return -1;
		const int kind = s(S + KIND), c = x >= 320 && kind != 1 && kind != 6; return s(S + COLUMN + c * COLUMN_SIZE + 0x22) > ROWS ? c : -1;
	}

public:
	explicit Wheel(M &machine) : m(machine) {}
	// Down for more than 0 rows. Returns whether there is a list for it. Between two runs of the game only.
	bool turn(int x, int rows) {
		const int c = column(x); if (c < 0) return false; if (c != column_ || !hooked_ || m.ms() > until_) rows_ = 0; column_ = c; rows_ = std::clamp(rows_ + rows, -1000, 1000); until_ = m.ms() + PATIENCE;
		if (!hooked_ && !memcmp(&m.mem[AT - 5], BEFORE, 7)) m.mem[AT] = 0xcd, m.mem[AT + 1] = 0xf2, hooked_ = true; return hooked_; // only the known code
	}
	void remove() { if (hooked_) memcpy(&m.mem[AT], BEFORE + 5, 2), hooked_ = false; }
	void reset() { hooked_ = false; } // after the memory was replaced: it is never in a snapshot
	void hook() {
		remove(); m.eip = AT; if (m.ms() > until_ || column(column_ * 320) != column_) return;
		const u32 q = S + COLUMN + column_ * COLUMN_SIZE; const int count = s(q + 0x22), first = s(q + 0x20), now = std::clamp(first + rows_, 0, count - ROWS); if (now == first) return;
		m.template wr<s16>(q + 0x20, (s16)now); m.template wr<s16>(q + 0x24, (s16)std::clamp(s(q + 0x24), now, now + ROWS - 1));
		m.push(BACK); m.push(m.r[B]); m.push(m.r[C]); m.push(m.r[D]); m.r[A] = column_; m.eip = DRAW; // it takes these three back
	}
};
