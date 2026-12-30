// Tells the port what the player has done, for its achievements: the events in game/data/achievements.json. The game itself is not changed.
// It only looks at the game's memory, a few times a second. Most of it is in the ship's log, which the original keeps for the whole game and writes into its saves, so what an
// older save has is found too; that is told as done earlier. Where a game begins or is loaded the first bytes of the original's function are replaced by "int 0xf3", which calls
// hook(). The end of a sword fight comes from duel.h, the end of the story from scripts.h. Addresses are the documented ones.
#pragma once
#include <cstring>
#include <set>
#include <string>
#include <vector>

struct Deed { std::string event; bool earlier; }; // earlier: a loaded game had it already

template <class M> class Deeds {
	using u8 = uint8_t; using u32 = uint32_t; using s16 = int16_t; using s32 = int32_t;
	static constexpr u32 S = 0x400000;
	enum : u32 { BEGINS = 0x3f7c0, LOADED = 0x3f8c0, LOG = 0x14d3c0, LOG_COUNT = 0x14d3c4, LOG_SIZE = 15, VISITED = 0x14d2a0, TOWNS = 20, LEVEL = 0x128f9c, GOODS = 0x14bd14, GOODS_SIZE = 0x34, GOODS_COUNT = 0x42, OWNED = 0x14ca68,
		SHIPS = 0x13c870, SHIP_SIZE = 208, SHIP_COUNT = 248, LEADERSHIP = 0x135e10 + 0x40 };
	static constexpr double AGAIN = 250; // ms of the game between two looks
	enum { A, C, D, B };
	// What a line of the log says when it is one of the story (its second byte). Any of the numbers will do.
	struct Entry { const char *event; std::vector<int> any; };
	inline static const Entry STORY[] = {
		{ "first_battle", { 51 } }, { "archibald", { 62 } }, { "letter_of_marque", { 66, 98 } }, { "valdes", { 69 } }, { "pablo", { 97 } }, { "de_fuente", { 70 } }, { "almagro", { 71 } }, { "john", { 83, 84 } },
		{ "village", { 90 } }, { "chiefs_son", { 91 } }, { "moon_stone", { 92 } }, { "port_royal", { 95 } }, { "dutchman", { 24 } }, { "false_map", { 23, 26, 34, 35, 36, 37 } } };
	static constexpr int TREASURES[] = { 2, 5, 8, 10, 12, 14, 16, 18, 20, 33 }; // the real ones, as they are found
	M &m; bool hooked_ = false, earlier_ = false, expert_ = false; int known_ = 0, ending_ = 0; double next_ = 0; std::set<std::string> done_; std::vector<Deed> told_;

	template <class T> T get(u32 at) const { return m.template rd<T>(S + at); }
	void tell(const std::string &event, bool earlier) { if (done_.insert(event).second) told_.push_back({ event, earlier }); }
	void other(bool loaded) { leaves(); done_.clear(); known_ = 0; earlier_ = loaded; next_ = m.ms() + AGAIN; } // another game from here on
	int money() const { for (u32 i = 0; i < GOODS_COUNT; i++) if (!memcmp(m.ptr(S + GOODS + GOODS_SIZE * i, 6), "money", 6)) return get<s32>(OWNED + 4 * i); return 0; }
	int ships() const { int n = 0; for (u32 at = SHIPS; at < SHIPS + SHIP_SIZE * SHIP_COUNT; at += SHIP_SIZE) n += get<s16>(at + 196) == 1 && get<s16>(at + 200) == 6; return n; }

public:
	explicit Deeds(M &machine) : m(machine) {}
	void insert() { // Leaves the code alone when it is not the known one: both begin with "push ebx; push edx".
		if (hooked_) return; for (u32 at : { BEGINS, LOADED }) if (memcmp(&m.mem[S + at], "\x53\x52", 2)) return;
		for (u32 at : { BEGINS, LOADED }) m.mem[S + at] = 0xcd, m.mem[S + at + 1] = 0xf3; hooked_ = true;
	}
	void remove() { if (!hooked_) return; for (u32 at : { BEGINS, LOADED }) memcpy(&m.mem[S + at], "\x53\x52", 2); hooked_ = false; }
	void reset() { hooked_ = false; insert(); other(true); told_.push_back({ "", true }); } // after the memory was replaced
	void hook() { const u32 at = m.eip - 2 - S; m.push(m.r[B]); m.push(m.r[D]); other(at == LOADED); if (at == LOADED) told_.push_back({ "", true }); }
	// What was done since the last call. An event without a name: a game was loaded.
	std::vector<Deed> take() { std::vector<Deed> t; t.swap(told_); return t; }

	void duel(bool won, int strength) { if (!won) return; tell("duel", false); if (strength >= 100) tell("duel_unhurt", false); }
	// The last scene of the story has begun. A film follows, then the credits, then the game quits. It is told when the credits begin, so that nobody hears of it before the film.
	void ends() { ending_ = 1; expert_ = get<u8>(LEVEL) == 2; } // 0 Novice, 1 Normal, 2 Expert
	void leaves() { if (!ending_) return; ending_ = 0; tell("ending", false); if (expert_) tell("ending_expert", false); } // call when the game is left, too
	void look() { // Call often, between two instructions.
		if (m.quit) leaves(); if (m.ms() < next_) return; next_ = m.ms() + AGAIN;
		if (ending_) { const auto film = m.film(); if (!film.name.empty()) ending_ = 2; else if (ending_ == 2) leaves(); } const u32 log = get<u32>(LOG); const int now = get<s16>(LOG_COUNT); if (!log || now <= 0) { known_ = 0; earlier_ = false; return; }
		const int n = std::min(known_, now); known_ = now; if (!n) return; // the newest line waits for the next look, it may not be complete
		std::set<int> story; int won = 0, treasures = 0, towns = 0; bool storm = false, seized = false; const u8 *line = m.ptr(log, LOG_SIZE * n);
		for (int i = 0; i < n; i++, line += LOG_SIZE) {
			if (line[1]) { story.insert(line[1]); continue; }
			const int weather = line[4] >> 2 & 3, result = line[4] >> 4 & 7; // 2 in storm, 3 in heavy storm; 1 to 3 are victories, from easy to dear
			if (line[0] == 1 && result >= 1 && result <= 3) won++, storm |= weather >= 2; else seized |= line[0] == 3;
		}
		for (int t : TREASURES) treasures += (int)story.count(t);
		for (u32 t = 0; t < TOWNS; t++) towns += get<s16>(VISITED + 2 * t) != 0;
		auto when = [&](const char *event, bool yes) { if (yes) tell(event, earlier_); };
		for (auto &e : STORY) for (int number : e.any) when(e.event, story.count(number));
		when("first_battle", won); when("battles_10", won >= 10); when("battles_25", won >= 25); when("storm", storm); when("town_seized", seized);
		when("treasure_1", treasures >= 1); when("treasure_5", treasures >= 5); when("treasure_all", treasures == 10); when("towns_10", towns >= 10); when("towns_all", towns == TOWNS);
		const int ship = m.own_ship(); when("battleship", ship == 6); when("fleet_5", ships() >= 5); when("money", money() >= 100000); when("leadership", get<s16>(LEADERSHIP) >= 500);
		earlier_ = false;
	}
};
