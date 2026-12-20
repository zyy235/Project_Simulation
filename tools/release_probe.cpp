// Console self-test for the formulas this development period retuned. It is a bug HUNT, not a
// specification: every check below is an invariant a player would notice if it broke (a price
// that goes down when you buy more, an effect that reads nan, a cap that swallows the value it
// was supposed to soften).
//
// Like tools/hyper_check.cpp it includes main.cpp rather than linking against it, because the
// helpers are file-local or struct-local, and it renames main.cpp's entry point so this file
// can own main().
//
//	bash tools/release_probe.sh
//
// The shapes under test, with their source lines:
//   _cap_am_effect      -- 10*2^(ln(k)^0.75) softcap on the GIM/PIM reductions and Int. effect
//   _soften_drop_cost   -- the ^1.25 then dilate-1.25 empower of a new drop's price
//   _get_Bm_empower     -- 1 + log10(log10(Bm)+1)/10, designed to be exactly ^2 at Bm = e1.000e10
//   _ta/_ti/_tia/_tii    -- the four Time/Tickspeed cost ladders
//   _get_Am_effect      -- the four Am effects, three of them capped
//   the Beta Debris chain -- the (11/6) rebalance: bases 2/5/10, Power 1 ^0.4, the Power 2 cost
//                            divisor, the BM1 Beta multiplier, the Power 3 rate gate and the
//                            paired decay-step weights
//   the achievement ladder   -- the (11/6) requirement changes for Ach. 46/48/50/52, and the 12/1-12/4
//                            item 80 retirement of the Tiered/Elite track: the two legacy fields stay
//                            untouched in the runtime pass and in what a hand-written save can set
//   the (11/6) N5 prices     -- PU5-8 read from init_cost (PU8 is 10^(1e13), not 10^1013), the BU1
//                            -7 level-0 prices the cards show, AUP4's x1.125 per level, and BC3's
//                            10^(10^(y+3)) Matter gate with its no-AUP veto
//   the (11/6) N5 effects    -- the x1 floor on every beneficial multiplier, AU1 on the Base
//                            Amplifiers instead of the Aero ones, BU2's Value^sum(SL) SP feedback,
//                            the (log_inf Am)^2 * Beta^2 BP gain, and the shared Intensifier cap
//   the (11/6) N7 simulator  -- the x1..x3 Speed clock and its real-time drain, contact
//                            resolved at the first touch of a boosted step, and the Prestige Drop
//                            ladder (the SL gate, 1e(4*id) value, 1e(3x+x^2) cost, the wipe it buys)
//   the (11/6) N8 flux upgrades -- TFU1's doubling price and additive gain, TFU2's one-hour-per-level
//                            price, the Flux slider's clamp to what was paid for and its free fall to
//                            x1 the moment the pool is empty, and the exact-division purchase
//   the (11/6) N9 real clocks -- one real_time tracker per prestige structure, advanced by wall
//                            seconds rather than effective_s, zeroed by every reset that zeroes
//                            the game clock, and read by the BC1/BC7 five-minute window so Time
//                            Shards and Flux cannot stretch it
//   the (11/6) N10 save paths -- writes always land in plf::user_save_dir(), reads prefer it
//                            and fall back to the copy an older build left beside the program,
//                            absolute names pass through untouched, and save_game_state really
//                            writes the new slot (the .sh redirects LOCALAPPDATA into scratch)

#define main plf_game_main_unused
#include "../main.cpp"
#undef main

#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include <fstream>

static int failures = 0;
static int checks = 0;

static Number num(long double v) { return Number(_to_Real(v)); }

// TEN/ONE/ZERO are Real; _TEN/_ONE/_ZERO are Number. pow10 keeps the probe off that line.
static Number pow10(long double e) { return _TEN.pow(num(e)); }

// What the player actually sees is N2S(x), so a value that N2S cannot print cleanly is a bug
// even when the Number itself is "finite" in some internal sense.
static void expect_displayable(const char* what, const Number& x) {
	checks++;
	const bool ordered = !((x <=> x) == std::partial_ordering::unordered);
	const std::string t = N2S(x);
	const bool printable = !t.empty()
	    && t.find("nan") == std::string::npos && t.find("NaN") == std::string::npos
	    && t.find("inf") == std::string::npos && t.find("???") == std::string::npos;
	if (!ordered || !printable) {
		std::printf("  FAIL %-42s prints '%s' ordered=%d\n", what, t.c_str(), (int)ordered);
		failures++;
	}
}

static void expect_eq(const char* what, const Number& got, const Number& want) {
	checks++;
	if (!(got == want)) {
		std::printf("  FAIL %-42s got %s want %s\n", what, N2S(got).c_str(), N2S(want).c_str());
		failures++;
	}
}

// Two mathematically identical values reached by different paths are not bit-identical Number
// objects, so shape checks that recompute the closed form use a relative tolerance.
static void expect_close(const char* what, const Number& got, const Number& want) {
	checks++;
	const long double g = got._to_long_double(), w = want._to_long_double();
	const long double d = (g > w) ? (g - w) : (w - g);
	const long double rel = (w == 0.0L) ? d : (d / w);
	if (!(rel <= 1e-9L)) {
		std::printf("  FAIL %-42s got %s want %s (rel %.3e)\n",
		            what, N2S(got).c_str(), N2S(want).c_str(), (double)rel);
		failures++;
	}
}

// Prices this far up the Amplifier ladder are outside the long double range -- their
// _to_long_double() is INFINITY, so a ratio cannot be taken in floating point. log10 can: two
// values that differ by a factor of 100 (a doubled or a missing divisor) differ by 2 there, and
// two values that are the same number agree to well under 1e-9.
static void expect_close_log(const char* what, const Number& a, const Number& b) {
	checks++;
	const long double la = a.log(TEN)._to_long_double(), lb = b.log(TEN)._to_long_double();
	const long double d = (la > lb) ? (la - lb) : (lb - la);
	if (!(std::isfinite(d) && d <= 1e-9L)) {
		std::printf("  FAIL %-42s got %s want %s (log10 diff %.3e)\n",
		            what, N2S(a).c_str(), N2S(b).c_str(), (double)d);
		failures++;
	}
}

// A price of the form 10^(1e12) is a layer-2 Number: its log10 is 1e12, which long double can
// hold, but the Number itself is INFINITY there -- so expect_close_log's subtraction lands on
// inf - inf. One more logarithm is the shape that compares, and it is exactly the reading the
// item 11 bug got wrong: e1.000e12 is 10^(10^12), so its log10(log10()) is 12 and never 3.
static void expect_close_loglog(const char* what, const Number& x, const long double want) {
	checks++;
	const long double got = x.log(TEN).log(TEN)._to_long_double();
	const long double d = (got > want) ? (got - want) : (want - got);
	if (!(std::isfinite(d) && d <= 1e-6L)) {
		std::printf("  FAIL %-42s got %s log10(log10) %.9f want %.9f\n",
		            what, N2S(x).c_str(), (double)got, (double)want);
		failures++;
	}
}

static void expect_lt(const char* what, const Number& lo, const Number& hi) {
	checks++;
	if (!(lo < hi)) {
		std::printf("  FAIL %-42s %s is not < %s\n", what, N2S(lo).c_str(), N2S(hi).c_str());
		failures++;
	}
}

static void expect_ge(const char* what, const Number& got, const Number& floor) {
	checks++;
	if (!(got >= floor)) {
		std::printf("  FAIL %-42s %s is below %s\n", what, N2S(got).c_str(), N2S(floor).c_str());
		failures++;
	}
}

// The other half of a deliberately weakening factor: Power 4 softens Beta Decay, so x1 is its
// ceiling rather than its floor. Only _clamp_beneficial's subjects may be checked with expect_ge.
static void expect_le(const char* what, const Number& got, const Number& ceiling) {
	checks++;
	if (!(got <= ceiling)) {
		std::printf("  FAIL %-42s %s is above %s\n", what, N2S(got).c_str(), N2S(ceiling).c_str());
		failures++;
	}
}

// An unlock is a bool, and every helper above only takes Numbers.
static void expect_flag(const char* what, bool got, bool want) {
	checks++;
	if (got != want) {
		std::printf("  FAIL %-42s got %s want %s\n", what, got ? "true" : "false", want ? "true" : "false");
		failures++;
	}
}

// A ladder must never get cheaper as the level goes up, and must never price a level at zero.
static void expect_increasing(const char* what, const std::vector<Number>& ladder) {
	for (size_t i = 1; i < ladder.size(); i++) {
		expect_displayable(what, ladder[i]);
		expect_lt((std::string(what) + " step " + std::to_string(i)).c_str(), ladder[i - 1], ladder[i]);
	}
}

int main() {
	std::printf("=== release formula probe ===\n");
	// init_cost/scale live in these two tables; without them every price in sections [4]/[6] is 0.
	cost_init(player);
	player.alpha.simulator.cost_init();

	// ---- 1. the Am effect softcap ----
	std::printf("[1] _cap_am_effect\n");
	expect_eq("cap(0) passes through", player_::_cap_am_effect(Number(0)), Number(0));
	expect_eq("cap(1) passes through", player_::_cap_am_effect(_ONE), _ONE);
	expect_eq("cap(9.5) passes through", player_::_cap_am_effect(num(9.5L)), num(9.5L));
	// Continuous at the threshold: 10*k with k=1 gives ln(k)=0, so 2^0=1 and the answer is 10.
	expect_eq("cap(10) == 10 (no jump at the threshold)", player_::_cap_am_effect(_TEN), _TEN);
	{
		// 10 .. 1e20 in quarter-decades, then the deep range. The old 10*k^(k^-0.1) shape peaked
		// near raw 2.2e5 and fell back toward 10, which is exactly what this sweep is for.
		std::vector<Number> raw, capped;
		for (int i = 0; i <= 80; i++) raw.push_back(pow10((long double)i / 4.0L));
		raw.push_back(pow10(30));
		raw.push_back(pow10(100));
		raw.push_back(_TEN.pow(pow10(10)));           // 10^(10^10)
		for (const Number& e : raw) {
			const Number c = player_::_cap_am_effect(e);
			capped.push_back(c);
			// Below the threshold the cap is a pass-through, so 1, 2, 3... must stay below 10.
			if (e >= _TEN) expect_ge("cap >= 10 once raw >= 10", c, _TEN);
			expect_ge("cap never exceeds the raw effect", e, c);
		}
		expect_increasing("cap is strictly increasing", capped);
		expect_displayable("cap(10^(10^10))", capped.back());
	}

	// ---- 2. the new-drop price empower ----
	// DROP_COST_TUNE is 1.25 (main.cpp), so this branch RAISES a drop price: the ^0.8 dampener
	// this section was written against is gone. The steps are still sequential and both read
	// what the previous step left, so raw 10 is empowered to 10^1.25 = 17.78 before the >10
	// dilation test -- and dilation only engages above raw 10^0.8 = 6.31, where the empower lands
	// on exactly 10 and the strict `c > TEN` test skips the dilate step, so that one reads 10.
	std::printf("[2] _soften_drop_cost\n");
	expect_eq("soften(0) == 0", _soften_drop_cost(Number(0)), Number(0));
	expect_eq("soften(1) == 1 (no empower at the boundary)", _soften_drop_cost(_ONE), _ONE);
	expect_close("soften(10) == 10^(1.25^1.25)", _soften_drop_cost(_TEN),
	             _TEN.pow(num(1.25L).pow(num(1.25L))));
	expect_eq("soften(10^0.8) == 10 (the empower reaches the threshold, dilate stays off)",
	          _soften_drop_cost(_TEN.pow(num(0.8L))), _TEN);
	{
		std::vector<Number> raw, soft;
		for (int i = 0; i <= 60; i++) raw.push_back(pow10((long double)i / 6.0L));
		raw.push_back(pow10(40));
		raw.push_back(pow10(300));
		for (const Number& c : raw) {
			const Number s = _soften_drop_cost(c);
			soft.push_back(s);
			expect_ge("a raw price of 1 or more never shrinks", s, c);
		}
		expect_increasing("softened price is strictly increasing", soft);
	}

	// ---- 3. the Bm empower ----
	std::printf("[3] _get_Bm_empower\n");
	{
		const Number keep = player.beta.score;
		player.beta.score = Number(0);
		expect_eq("empower(Bm=0) == 1", player._get_Bm_empower(), _ONE);
		player.beta.score = ONE;
		expect_eq("empower(Bm=1) == 1", player._get_Bm_empower(), _ONE);
		player.beta.score = TEN;
		expect_eq("empower(Bm=10) == 1 (the gate is >10)", player._get_Bm_empower(), _ONE);
		// The design point in the comment at main.cpp:5547: exactly ^2 at Bm = 10^(1e10).
		player.beta.score = _TEN.pow(pow10(10));
		expect_displayable("empower(10^(1e10))", player._get_Bm_empower());
		std::printf("     empower at the design point reads %s (want 2)\n",
		            N2S(player._get_Bm_empower()).c_str());
		expect_eq("empower is exactly 2 at Bm = 10^(1e10)", player._get_Bm_empower(), num(2.0L));
		std::vector<Number> got;
		for (int i = 1; i <= 12; i++) {
			player.beta.score = _TEN.pow(pow10((long double)i));
			got.push_back(player._get_Bm_empower());
		}
		expect_increasing("empower is strictly increasing in Bm", got);
		player.beta.score = keep;
	}

	// ---- 4. the four Time/Tickspeed cost ladders ----
	std::printf("[4] TA/TI/TiA/TiI cost ladders\n");
	{
		const Number keep82 = player.upgrade[82].level;
		player.upgrade[82].level = _ONE;                    // BU7 bought: the getters stop returning inf
		expect_eq("TA slot 1 level 0 costs 1 TF", player._get_TA_cost(0), _ONE);
		for (int id = 0; id < 8; id++) {
			std::vector<Number> ta, ti, tia, tii;
			for (int x = 0; x <= 24; x++) {
				const Number lv = num((long double)x);
				player.time_ampint.upgrade[id].level = lv;
				player.time_ampint.upgrade[id + 8].level = lv;
				player.tickspeed.upgrade[id].level = lv;
				player.tickspeed.upgrade[id + 8].level = lv;
				ta.push_back(player._get_TA_cost(id));
				ti.push_back(player._get_TI_cost(id));
				// The TiA/TiI getters are hard-locked (_is_tickspeed_unlocked() returns false at
				// main.cpp:5014, intentional for this release), so they can only yield inf. Sweep
				// the shared ladders they would use and separately assert the lock still prints.
				tia.push_back(player_::_tia_cost_of((long double)(id + 1), lv));
				tii.push_back(player_::_tii_cost_of((long double)(id + 1), lv));
			}
			expect_increasing(("TA" + std::to_string(id + 1)).c_str(), ta);
			expect_increasing(("TI" + std::to_string(id + 1)).c_str(), ti);
			expect_increasing(("TiA" + std::to_string(id + 1)).c_str(), tia);
			expect_increasing(("TiI" + std::to_string(id + 1)).c_str(), tii);
			for (const Number& c : ta) expect_ge("TA price is positive", c, _ONE);
		}
		// Tickspeed is deliberately unbuyable this release (_is_tickspeed_unlocked() returns
		// false), which is why the getters above were swept as ladders instead of through them.
		// Assert the lock so opening it later is a conscious change, not a silent regression.
		expect_eq("TiA stays locked for this release", player._get_TiA_cost(0), Number(inf));
		expect_eq("TiI stays locked for this release", player._get_TiI_cost(0), Number(inf));
		expect_eq("no Tickspeed Matter flows while locked", player._get_TiM_rate(0), _ZERO);
		for (int id = 0; id < 8; id++) {
			player.time_ampint.upgrade[id].level = Number(0);
			player.time_ampint.upgrade[id + 8].level = Number(0);
			player.tickspeed.upgrade[id].level = Number(0);
			player.tickspeed.upgrade[id + 8].level = Number(0);
		}
		player.upgrade[82].level = keep82;
	}

	// ---- 5. the four Am effects, capped and uncapped ----
	std::printf("[5] _get_Am_effect\n");
	{
		const Number keep_am = player.alpha.am_best;
		const Number keep_bm = player.beta.score;
		player.beta.score = _TEN.pow(pow10(10));     // empower = 2
		player.alpha.am_best = _ONE;
		for (int id = 1; id <= 4; id++)
			expect_eq("Am effect is 1 while best Am is 1", player._get_Am_effect(id), _ONE);
		std::vector<Number> e1, e3;
		for (int i = 1; i <= 12; i++) {
			player.alpha.am_best = _TEN.pow(pow10((long double)i));
			for (int id = 1; id <= 4; id++) expect_displayable("Am effect prints", player._get_Am_effect(id));
			e1.push_back(player._get_Am_effect(1));
			e3.push_back(player._get_Am_effect(3));
		}
		expect_increasing("capped GIM reduction rises with Am", e1);
		expect_increasing("uncapped Amp. effect rises with Am", e3);
		expect_lt("the cap keeps the GIM term below the uncapped Amp. term", e1.back(), e3.back());
		player.alpha.am_best = keep_am;
		player.beta.score = keep_bm;
	}

	// ---- 6. the simulator price table, tier by tier ----
	std::printf("[6] simulator_::_get_cost(t, 3)\n");
	{
		simulator_& sim = player.alpha.simulator;   // the same alias the UI takes at main.cpp:10019
		std::vector<Number> first;
		for (int t = 1; t <= 100; t++) {
			const Number c = sim._get_cost(t, 3);
			expect_displayable("drop price prints", c);
			expect_ge("drop price is never negative", c, Number(0));
			first.push_back(c);
		}
		// Only Tier 1 gets an init_cost for id2==3 (simulator_::cost_init arms level_drops[1][3]
		// alone); every higher Tier reads 0, because those buttons merge in kind instead.
		std::printf("     tier 1 / 2 / 100 at zero drops: %s / %s / %s\n",
		            N2S(first[0]).c_str(), N2S(first[1]).c_str(), N2S(first[99]).c_str());
		std::vector<Number> ladder;
		for (int n = 0; n <= 40; n++) {
			sim.drops[1] = num((long double)n);   // id2==3 prices from the drop tally, not a level
			ladder.push_back(sim._get_cost(1, 3));
		}
		// The first Tier 1 drop is free (bootstrap rule at main.cpp:2178) and the ladder floors the
		// exponent at 0, so 0-owned and 1-owned are priced identically on purpose -- the 2nd drop
		// costs exactly init_cost. Everything above that step must still rise.
		expect_ge("drop price never falls as drops rise", ladder[1], ladder[0]);
		const std::vector<Number> tail(ladder.begin() + 1, ladder.end());
		expect_increasing("the Tier 1 drop ladder rises with drops owned", tail);

		// Every Tier card carries a "10 Tier t -> 1 Tier t+1" button whose action is
		// _try_synthesize on the Tier it CONSUMES: pure in kind, no SP and no milestone gate.
		// Buying a higher Tier directly is the separate id2 == 3 path, and that one does need SM10.
		{
			const Number keep_level = sim.level, keep_score = sim.score;
			const Number keep_d1 = sim.drops[1], keep_d2 = sim.drops[2];
			sim.level = Number(100);        // well past the SL gate: the gate is not the reason
			sim.score = pow10(1000);
			sim.drops[1] = _TEN;            // exactly the 10 the merge needs
			sim.drops[2] = Number(0);
			const bool merged = sim._try_synthesize(1);
			std::printf("     Tier 1 -> 2 merge: returns %d, drops[2] = %s, drops[1] = %s\n",
			            (int)merged, N2S(sim.drops[2]).c_str(), N2S(sim.drops[1]).c_str());
			expect_eq("the lower-tier drop button performs its merge", num((long double)(int)merged), _ONE);
			expect_eq("the merge moves 10 Tier 1 drops into one Tier 2 drop", sim.drops[2], _ONE);
			expect_eq("the merge leaves 0 Tier 1 drops", sim.drops[1], Number(0));
			expect_eq("the merge is in kind and spends no SP", sim.score, pow10(1000));
			sim.level = keep_level; sim.score = keep_score;
			sim.drops[1] = keep_d1; sim.drops[2] = keep_d2;
		}

		// The merge still refuses without 10 of the Tier below, and unlike the direct buy it is
		// never gated on the milestone.
		{
			const Number keep_level = sim.level, keep_d1 = sim.drops[1], keep_d2 = sim.drops[2];
			sim.level = Number(100);
			sim.drops[1] = Number(9);
			sim.drops[2] = Number(0);
			expect_eq("a merge without 10 of the Tier below is refused",
			          num((long double)(int)sim._try_synthesize(1)), Number(0));
			expect_eq("and it moves nothing", sim.drops[2], Number(0));
			sim.drops[1] = _TEN;
			sim.level = Number(0);          // before the milestone that opens higher tiers
			expect_eq("a merge needs no milestone at all",
			          num((long double)(int)sim._try_synthesize(1)), _ONE);
			sim.drops[1] = _TEN; sim.drops[2] = Number(0);
			sim.level = Number(0);
			expect_eq("while the direct higher-Tier buy is refused below it",
			          num((long double)(int)sim._try_upgrade(2, 3)), Number(0));
			sim.level = keep_level;
			sim.drops[1] = keep_d1; sim.drops[2] = keep_d2;
		}
		sim.drops[1] = Number(0);
	}

	// ---- 7. Amplifier / Intensifier single-buy paths ----
	// M5 reported that Beta Matter would not buy Beta Amplifiers / Beta Intensifiers. Drive the
	// real purchase path for every id in both families rather than reasoning about it: the price
	// must be a printable, reachable number, one click must add exactly one level, and it must
	// spend exactly that price. A price that silently went zero, nan or inf shows up here as a
	// free level or a permanent refusal, which is what the player would see.
	{
		const Number keep_am = player.alpha.score;
		const Number keep_bm = player.beta.score;
		Number keep_lvl[76];
		bool keep_srg[76];
		for (int id = 40; id < 76; id++) {
			keep_lvl[id] = player.upgrade[id].level;
			keep_srg[id] = player.upgrade[id].surged;
		}
		// tech_document.txt (12/1-12/4) item 60: an Alpha or Beta Amplifier/Intensifier whose predecessor is not
		// surged is not on screen, and _try_upgrade refuses a slot _is_base_revealed rejects
		// (item 14's "Requires: ???" row is that same rule drawn). Surge the range for the
		// sweep, or AA3-AA8 / AI3-AI8 and their Beta twins read as permanent refusals.
		for (int id = 40; id < 76; id++) player.upgrade[id].surged = true;

		for (int id = 40; id < 76; id++) {
			const bool is_beta = (id >= 58);
			Number& wallet = is_beta ? player.beta.score : player.alpha.score;
			char tag[48];
			std::snprintf(tag, sizeof tag, "%s buys upgrade[%d]", is_beta ? "Bm" : "Am", id);
			const std::string price_tag = std::string("price of upgrade[") + std::to_string(id) + "]";

			const Number price = player._level_cost(id, player.upgrade[id].level);
			expect_displayable(price_tag.c_str(), price);
			expect_lt(price_tag.c_str(), _ZERO, price);          // a free level is as broken as a refusal
			expect_lt(price_tag.c_str(), price, Number(inf));    // an unreachable price never sells

			wallet = price * _TEN;
			const Number wallet_before = wallet;
			player._try_upgrade(id);
			expect_eq(tag, player.upgrade[id].level, keep_lvl[id] + _ONE);
			expect_eq(tag, wallet, wallet_before - price);

			// The Buy Max branch is a separate code path with its own closed form, and it is the
			// one a player reaches for first. It must move the level up and leave the wallet on a
			// printable, non-negative number.
			player.upgrade[id].level = keep_lvl[id];
			wallet = player._level_cost(id, keep_lvl[id]) * 100;
			player._try_upgrade_bulk(id);
			expect_lt((std::string("bulk buy of ") + tag).c_str(), keep_lvl[id], player.upgrade[id].level);
			expect_displayable((std::string("wallet after bulk ") + tag).c_str(), wallet);
			expect_ge((std::string("wallet after bulk ") + tag).c_str(), wallet, _ZERO);
			player.upgrade[id].level = keep_lvl[id];
		}

		player.alpha.score = keep_am;
		player.beta.score  = keep_bm;
		for (int id = 40; id < 76; id++) {
			player.upgrade[id].level = keep_lvl[id];
			player.upgrade[id].surged = keep_srg[id];
		}
	}

	// ---- 8. the Beta Debris chain retuned this round ----
	// Items 9/15/20/24/25/27 of the (11/6) TODO all live in the Beta Decay tab, which cannot be
	// reached from a stable play position: every late save we have overflows to eeeeeeee1.000e10
	// within seconds once Power 3 is on, so the UI cannot show the same price twice. The price
	// arithmetic is therefore driven straight through the compiled helpers here -- `_get_scale()`
	// reads only alpha.highest, upgrade[25] and AU3, never Beta Debris, which is what makes an
	// A/B across two `debris_best` values an exact test of the divisor alone.
	{
		const bool keep_unlocked = player.unlocked_beta;
		const Number keep_debris = player.beta.debris, keep_best = player.beta.debris_best;
		const Number keep_bcount = player.beta.beta;
		const Number keep_weight[4] = { player.beta.weights[0], player.beta.weights[1],
		                                player.beta.weights[2], player.beta.weights[3] };
		const Number keep_pre = player.pre_alpha.score, keep_am = player.alpha.score,
		           keep_bm = player.beta.score;
		Number keep_lvl[76];
		for (int id = 40; id < 76; id++) keep_lvl[id] = player.upgrade[id].level;

		player.unlocked_beta = true;
		// BC2 and BC4 both override the sliders, so the weight checks below only mean anything
		// with no challenge running. The probe never starts one, but assert it instead of trusting.
		expect_eq("no Beta Challenge is active during the BD checks", num((long double)player._get_active_bc()), Number(0));
		for (int i = 0; i < 4; i++) player.beta.weights[i] = ZERO;

		// -- item 24: the three decay bases, at the two band edges where the closed form is exact.
		// At x = 10 (the top of a band) the gain is base^0 * 10^log10(base) = base, and one step
		// up it is base^1 * base. So these six numbers are the base table read back.
		std::printf("[8] Beta Debris chain\n");
		const Number band1_top = TEN.pow(TEN);                  // 1e10  -> step 1, x = 10
		const Number band2_top = TEN.pow(TEN.pow(TEN));         // 10^1e10 -> step 2, x = 10
		expect_close("Matter base is 2 (x=10)", player._get_BD_debris_gain_base(band1_top, player_::BD_BASE_MATTER), Number(2));
		expect_close("Amplifier base is 5 (x=10)", player._get_BD_debris_gain_base(band1_top, player_::BD_BASE_AM), Number(5));
		expect_close("Beta Matter base is 10 (x=10)", player._get_BD_debris_gain_base(band1_top, player_::BD_BASE_BM), _TEN);
		expect_close("Matter base squared at step 2", player._get_BD_debris_gain_base(band2_top, player_::BD_BASE_MATTER), Number(4));
		expect_close("Amplifier base squared at step 2", player._get_BD_debris_gain_base(band2_top, player_::BD_BASE_AM), Number(25));
		expect_close("Beta Matter base squared at step 2", player._get_BD_debris_gain_base(band2_top, player_::BD_BASE_BM), _TEN.pow(Number(2)));

		// -- item 9 plus tech_document.txt (12/1-12/4) item 81: Power 1 is one debris power per layer -- Bd^0.2 on the
		// base Amplifiers, Bd^0.1 on the Alpha pair, Bd^0.05 on the Beta pair -- still off below the
		// 1000 Bd threshold. The exponent is a call-site parameter now, so the sweep reads it as one.
		player.beta.debris_best = Number(999);
		expect_eq("Power 1 is off below 1000 Bd", player._get_BD_amp_mult(Number(0.2)), _ONE);
		player.beta.debris_best = Number(1000);
		expect_eq("the Power 1 threshold is 1000 Bd", player._get_Bd_need(1), Number(1000));
		expect_close("Power 1 at 1e3 Bd is 1000^0.2 = 10^0.6", player._get_BD_amp_mult(Number(0.2)), pow10(0.6L));
		expect_close("the Alpha layer reads the same debris at ^0.1", player._get_BD_amp_mult(Number(0.1)), pow10(0.3L));
		expect_lt("and the Beta layer is the weakest of the three", player._get_BD_amp_mult(Number(0.05)), pow10(0.2L));
		player.beta.debris_best = pow10(6);
		expect_close("Power 1 at 1e6 Bd is 10^1.2", player._get_BD_amp_mult(Number(0.2)), pow10(1.2L));

		// -- item 15: the same Power 2 factor divides the Amplifier/Intensifier prices.
		player.beta.debris_best = Number(3999);
		expect_eq("the divisor is 1 while Power 2 is locked", player._get_BD_cost_div(40), _ONE);
		expect_eq("and it is 1 for Beta Amplifiers too", player._get_BD_cost_div(58), _ONE);
		player.beta.debris_best = pow10(10);   // (10^10)^0.2 = 100, (10^10)^0.1 = 10
		expect_close("Alpha Amplifier/Intensifier divisor is best^0.2", player._get_BD_cost_div(40), pow10(2));
		expect_close("the last Alpha slot divides the same way", player._get_BD_cost_div(55), pow10(2));
		expect_close("Beta Amplifier/Intensifier divisor is best^0.1", player._get_BD_cost_div(58), _TEN);
		expect_close("the last Beta slot divides the same way", player._get_BD_cost_div(73), _TEN);
		for (const int id : { 56, 57, 74, 75, 39, 76, 93 })
			expect_eq("Aeromagnifiers and neighbours keep their price", player._get_BD_cost_div(id), _ONE);
		// The divisor must reach the price exactly once -- neither doubled nor applied elsewhere.
		{
			for (const int id : { 40, 41, 50, 55, 58, 65, 73 }) {
				const Number div = player._get_BD_cost_div(id);
				for (int lv = 0; lv <= 3; lv++) {
					const Number lvl = num((long double)lv);
					player.beta.debris_best = Number(3999);
					const Number off = player._level_cost(id, lvl);
					player.beta.debris_best = pow10(10);
					const Number on = player._level_cost(id, lvl);
					char tag[64];
					std::snprintf(tag, sizeof tag, "upgrade[%d] level %d price divided once", id, lv);
					expect_close_log(tag, off, on * div);
					expect_displayable(tag, on);
					expect_lt(tag, _ZERO, on);
				}
			}
			for (const int id : { 56, 57, 74, 75 }) {
				const Number lvl = Number(3);
				player.beta.debris_best = Number(3999);
				const Number off = player._level_cost(id, lvl);
				player.beta.debris_best = pow10(10);
				char tag[48];
				std::snprintf(tag, sizeof tag, "Aeromagnifier[%d] price is untouched", id);
				expect_eq(tag, player._level_cost(id, lvl), off);
			}
		}

		// -- item 25: Power 3 stays off while the unempowered rate is at or below 1/s, and reads
		// the debris held right now (1e99 gives (99+1)^0.5 = 10 exactly; debris_best is only 1e4,
		// so a helper that read the wrong field cannot produce 10).
		player.beta.debris_best = pow10(4);            // Power 3 unlocked
		player.beta.debris = pow10(99);
		player.pre_alpha.score = player.alpha.score = player.beta.score = TEN;   // nothing decaying
		expect_ge("an empty decay gives no rate", player._get_BD_rate_raw(), _ZERO);
		expect_lt("the rate is at or below 1/s", player._get_BD_rate_raw(), _ONE);
		expect_eq("Power 3 is off while the rate is under 1/s", player._get_BD_rate_power(), _ONE);
		player.pre_alpha.score = player.alpha.score = player.beta.score = band1_top;
		{
			const Number raw = player._get_BD_rate_raw();
			std::printf("     rate at the three x=10 edges: %s (sqrt(2)-1 + sqrt(5)-1 + sqrt(10)-1)\n", N2S(raw).c_str());
			expect_lt("that rate is above the gate", _ONE, raw);
			expect_close("Power 3 at Bd=1e99 is 10", player._get_BD_rate_power(), _TEN);
		}
		player.beta.debris_best = Number(9999);        // Power 3 locked again
		expect_eq("Power 3 is off below its own threshold", player._get_BD_rate_power(), _ONE);

		// -- item 20: Beta Milestone 1 = b*(1 + 0.01b), capped at 100 Beta.
		player.beta.beta = Number(0);
		expect_eq("BM1 pays nothing before the first Beta", player._get_BM1_bd_mult(), _ONE);
		player.beta.beta = _ONE;
		expect_close("BM1 at 1 Beta", player._get_BM1_bd_mult(), num(1.01L));
		player.beta.beta = Number(50);
		expect_close("BM1 at 50 Beta is 50*1.5", player._get_BM1_bd_mult(), Number(75));
		player.beta.beta = Number(100);
		expect_close("BM1 at the 100 Beta cap is 200", player._get_BM1_bd_mult(), Number(200));
		player.beta.beta = Number(150);
		expect_close("BM1 past the cap stays at 200", player._get_BM1_bd_mult(), Number(200));
		{
			Number prev = Number(0);
			for (int b = 1; b <= 100; b += 13) {
				player.beta.beta = Number((long double)b);
				const Number got = player._get_BM1_bd_mult();
				expect_lt("BM1 rises with the Beta count", prev, got);
				prev = got;
			}
			player.beta.beta = Number(150);
			expect_eq("and the helper stops rising past the cap", player._get_BM1_bd_mult(), Number(200));
		}

		// -- item 27: the decay steps are paired, S.1 | S.1+S.2 | S.2+S.3 | S.3+S.4.
		player.beta.weights[0] = num(0.5L);
		player.beta.weights[1] = _ONE;
		player.beta.weights[2] = Number(2);
		player.beta.weights[3] = Number(3);
		expect_close("step 1 reads only its own weight", player._get_BD_step_weight(1), num(0.5L));
		expect_close("step 2 adds step 1", player._get_BD_step_weight(2), num(1.5L));
		expect_close("step 3 adds step 2", player._get_BD_step_weight(3), Number(3));
		expect_close("step 4 adds step 3", player._get_BD_step_weight(4), Number(5));
		expect_close("a step above 4 clamps to step 4", player._get_BD_step_weight(5), Number(5));
		expect_close("a step below 1 clamps to step 1", player._get_BD_step_weight(0), num(0.5L));
		{
			const Number bdim = player._get_BDIM();
			for (int step = 1; step <= 4; step++) {
				char tag[48];
				std::snprintf(tag, sizeof tag, "step %d strength reads its paired weight", step);
				expect_close(tag, player._get_BD_strength(bdim, step),
				             player_::_get_BD_strength_raw(bdim, player._get_BD_step_weight(step)));
			}
			expect_close("step 1 is exactly its own penalty", player._get_BD_strength(bdim, 1),
			             player_::_get_BD_strength_raw(bdim, num(0.5L)));
			// The information page names the lower step's penalty on its own, so that number must
			// be the smaller one -- otherwise the sentence the player reads would be a lie.
			expect_lt("step 3 applies more than the step 2 penalty it names",
			          player_::_get_BD_strength_raw(bdim, Number(2)), player._get_BD_strength(bdim, 3));
			expect_lt("the paired steps get harsher going up",
			          player._get_BD_strength(bdim, 2), player._get_BD_strength(bdim, 3));
		}

		player.unlocked_beta = keep_unlocked;
		player.beta.debris = keep_debris; player.beta.debris_best = keep_best;
		player.beta.beta = keep_bcount;
		for (int i = 0; i < 4; i++) player.beta.weights[i] = keep_weight[i];
		player.pre_alpha.score = keep_pre; player.alpha.score = keep_am; player.beta.score = keep_bm;
		for (int id = 40; id < 76; id++) player.upgrade[id].level = keep_lvl[id];
	}

	// ---- 9. Batch N4: the retuned achievement requirements and the Elite ladder guard ----
	// The four requirements are plain `>=` lines in `_try_unlock`, so each is read back from the
	// unlock itself: locked one step below, unlocked one step above, and nothing else about the
	// condition (the GIM clause, the fact that AUP is a SUM) may be dropped on the way.
	{
		const Number keep_matter = player.pre_alpha.score, keep_highest = player.pre_alpha.highest;
		const Number keep_pf = player.PF, keep_gim_raw = player.GIM_raw;
		Number keep_lvl[8];
		const int lvl_ids[8] = { 0, 19, 20, 22, 23, 24, 25, 95 };
		for (int i = 0; i < 8; i++) keep_lvl[i] = player.upgrade[lvl_ids[i]].level;
		Number keep_drops[101];
		for (int t = 0; t < 101; t++) keep_drops[t] = player.alpha.simulator.drops[t];
		const int ach_ids[7] = { 8, 21, 24, 46, 48, 50, 52 };
		bool keep_done[7], keep_elite[7];
		Number keep_tiers[7];
		for (int i = 0; i < 7; i++) {
			keep_done[i] = player.ach[ach_ids[i]].completed;
			keep_elite[i] = player.ach[ach_ids[i]].elite;
			keep_tiers[i] = player.ach[ach_ids[i]].tiers;
		}
		const bool keep_tiers_unlocked = player.unlocked_tiers;

		std::printf("[9] achievement requirements and the Elite ladder\n");

		// The revamp of achievement.txt (tech_document.txt (12/1-12/4) item 80) re-pointed the Prestige section at the
		// content it actually opens, and tech_document.txt 4.3.7 keeps 25-52 shut until the first
		// Prestige. So each sub-block plants that unlock and drives the new quote.
		const bool keep_prestige = player.unlocked_prestige;
		const Number keep_pieces = player.blocks.pieces, keep_bcount = player.blocks.count;
		player.unlocked_prestige = true;

		// -- Ach. 46 "The First 10": ten Blocks generated. Matter plays no part in it any more.
		for (int i = 0; i < 7; i++) player.ach[ach_ids[i]].completed = false;
		player.pre_alpha.score = pow10(1e6);
		player.blocks.count = Number(9);
		player._try_unlock(46);
		expect_flag("Ach. 46 stays locked on nine Blocks", player._get_ach(46), false);
		player.blocks.count = Number(10);
		player._try_unlock(46);
		expect_flag("Ach. 46 unlocks at ten Blocks", player._get_ach(46), true);

		// -- Ach. 48 "Ripped in Pieces": 1000 unspent Pieces. The AUP sum it used to read is Ach. 49
		// territory now (2 Augmenters), so the purse alone is what the line is tested against.
		for (int id = 22; id <= 25; id++) player.upgrade[id].level = Number(0);
		expect_eq("and the four AU levels are out of it", player._get_AUP_bought(), Number(0));
		player.blocks.pieces = Number(999);
		player._try_unlock(48);
		expect_flag("Ach. 48 stays locked one Piece short", player._get_ach(48), false);
		player.blocks.pieces = Number(1000);
		player._try_unlock(48);
		expect_flag("Ach. 48 unlocks at 1000 Pieces", player._get_ach(48), true);
		// The section gate is part of the rule, not a courtesy: the same purse before the first
		// Prestige has to stay silent.
		player.ach[48].completed = false;
		player.unlocked_prestige = false;
		player.blocks.pieces = Number(5000);
		player._try_unlock(48);
		expect_flag("and no Piece count opens 25-52 before the first Prestige", player._get_ach(48), false);
		player.unlocked_prestige = true;

		// -- Ach. 50 "The Limit of Aeros I": the 99th Amplifier Aero, and nothing else.
		player.upgrade[95].level = Number(0);          // PU7 off, so GIM is passed through
		player.pre_alpha.highest = _ONE;               // never prestiged -> the GIM = 10 branch
		expect_eq("GIM reads 10 without a prestige history", player._get_GIM(), _TEN);
		player.upgrade[AMP_AERO].level = Number(98);
		player.pre_alpha.score = pow10(100001);        // the old quote, now worth nothing
		player._try_unlock(50);
		expect_flag("Ach. 50 stays locked on 98 Amp. Aeros", player._get_ach(50), false);
		player.upgrade[AMP_AERO].level = Number(99);
		player._try_unlock(50);
		expect_flag("Ach. 50 unlocks at the 99th Amp. Aero", player._get_ach(50), true);
		// A Prestige history pulls GIM below 10, which used to be the second clause of this line.
		// It is gone, so the quote has to hold identically in that state too.
		player.ach[50].completed = false;
		player.pre_alpha.highest = pow10(100);
		expect_flag("a real history moves GIM off 10", player._get_GIM() != _TEN, true);
		player._try_unlock(50);
		expect_flag("and the same 99 Aeros still pay it", player._get_ach(50), true);

		// -- Ach. 52 "The Limit of the World I": Matter at the double ceiling. The Tier 3 Drop
		// tally of the old table is retired with it.
		for (int t = 0; t < 101; t++) player.alpha.simulator.drops[t] = Number(0);
		player.alpha.simulator.drops[3] = Number(3);
		player.pre_alpha.score = pow10(300);
		player._try_unlock(52);
		expect_flag("3 Tier 3 Drops and 1e300 Matter both fall short", player._get_ach(52), false);
		player.pre_alpha.score = Number(1.7976931348623157e308L);
		player._try_unlock(52);
		expect_flag("Ach. 52 unlocks at the ceiling", player._get_ach(52), true);

		// -- tech_document.txt (12/1-12/4) item 80 retired the Tiered/Elite track along with the achievement revamp
		// (achievement.txt): ach_.tiers and ach_.elite are legacy save storage that no gameplay
		// path reads any more, so there is no ladder left to drive. What survives of the old check
		// is the negative half -- a met bar must not move either record on its own.
		for (const int id : { 8, 21, 24 }) {
			player.ach[id] = ach_();
			player.ach[id].completed = true;
			char tag[72];
			std::snprintf(tag, sizeof tag, "Ach. %d keeps no tier record, the track is retired", id);
			expect_eq(tag, player.ach[id].tiers, Number(0));
			std::snprintf(tag, sizeof tag, "Ach. %d keeps no Elite flag either", id);
			expect_flag(tag, player.ach[id].elite, false);
		}

		// -- the load path: ach_.tiers and ach_.elite are legacy save storage, and the loader
		// consumes their lines and discards them (tech_document.txt 4.3.7). A save that carried 100
		// tiers for an achievement nobody finished must not hand its Prestige Upgrade away for free.
		// The file is written through save_write_path and inside the envelope of tech_document.txt
		// 4.3.10, because a file that fails save_envelope_ok() is refused before a line is parsed.
		{
			const std::string phantom_path = save_write_path("probe_phantom_ach.txt");
			bool written;
			{
				std::ofstream out(phantom_path, std::ios::binary | std::ios::trunc);
				out << "{\nversion\n" << VER_STRING << "\n"
				    << "unlocked_tiers\n" << N2S_save(Number(true)) << "\n"
				    << "ach 21\n" << N2S_save(Number(false)) << "\n" << N2S_save(Number(100)) << "\n"
				    << "ach 24\n" << N2S_save(Number(true))  << "\n" << N2S_save(Number(100)) << "\n"
				    << "}\n";
				out.flush();
				written = (bool) out;
			}
			expect_flag("the phantom save was written", written, true);
			{
				std::ifstream probe(phantom_path);
				expect_flag("and it is really on disk", (bool) probe, true);
			}
			player_ fresh;
			load_game_state("probe_phantom_ach.txt", fresh);
			// Control first: the parse really happened, because Ach. 24's completed flag survived
			// it (a thrown parse would leave the whole player re-initialised).
			expect_flag("the completed flag still loads", fresh.ach[24].completed, true);
			// tech_document.txt (12/1-12/4) item 80: the tier line is consumed and discarded, so no legacy save can
			// bring an Elite flag in at all -- neither for a finished achievement nor an unfinished one.
			expect_flag("Ach. 24 loads without its Elite flag", fresh.ach[24].elite, false);
			expect_flag("Ach. 21 loads without its phantom Elite", fresh.ach[21].elite, false);
			expect_eq("and its phantom tiers are zeroed", fresh.ach[21].tiers, Number(0));
			// PU3 used to be kept active by Ach. 21's Elite. It is bought or it is not now, so a
			// save can neither hand it away nor take it back.
			fresh.upgrade[18].level = Number(0);       // PU3 not bought
			expect_flag("so PU3 is not handed out by a save", fresh._is_PU_active(18), false);
			fresh.ach[21].elite = true;
			expect_flag("and an Elite flag in memory does not activate it either", fresh._is_PU_active(18), false);
			fresh.upgrade[18].level = Number(1);
			expect_flag("the purchase is the only thing that does", fresh._is_PU_active(18), true);
			remove(phantom_path.c_str());
		}

		player.pre_alpha.score = keep_matter; player.pre_alpha.highest = keep_highest;
		player.PF = keep_pf; player.GIM_raw = keep_gim_raw;
		player.unlocked_prestige = keep_prestige;
		player.blocks.pieces = keep_pieces; player.blocks.count = keep_bcount;
		for (int i = 0; i < 8; i++) player.upgrade[lvl_ids[i]].level = keep_lvl[i];
		for (int t = 0; t < 101; t++) player.alpha.simulator.drops[t] = keep_drops[t];
		for (int i = 0; i < 7; i++) {
			player.ach[ach_ids[i]].completed = keep_done[i];
			player.ach[ach_ids[i]].elite = keep_elite[i];
			player.ach[ach_ids[i]].tiers = keep_tiers[i];
		}
		player.unlocked_tiers = keep_tiers_unlocked;
	}

	// ---- 10. Batch N5: upgrade costs, Beta Challenge 3, and the effect clamps ----
	{
		// Everything this section touches, so it can hand the player back as it found it.
		const bool keep_unlocked_beta = player.unlocked_beta;
		const Number keep_am = player.alpha.score, keep_ambest = player.alpha.am_best;
		const Number keep_bm = player.beta.score, keep_beta_count = player.beta.beta;
		const Number keep_debris = player.beta.debris, keep_best = player.beta.debris_best;
		const Number keep_cf = player.beta.cosmology.fragment, keep_ap = player.alpha.point;
		const Number keep_matter = player.pre_alpha.score, keep_highest = player.pre_alpha.highest;
		const Number keep_sp = player.alpha.simulator.score, keep_sl = player.alpha.simulator.level;
		const Number keep_value1 = player.alpha.simulator.level_drops[1][0].level;
		const Number keep_gl0 = player.alpha.simulator.level_global[0][0].level;
		const Number keep_gl1 = player.alpha.simulator.level_global[1][0].level;
		const int keep_bc3_tier = player.beta.challenge.tier_count[2];
		bool keep_bc3_unlocked[10], keep_bc3_done[10];
		for (int t = 0; t < 10; t++) {
			keep_bc3_unlocked[t] = player.beta.challenge.is_unlocked[2][t];
			keep_bc3_done[t]     = player.beta.challenge.is_done[2][t];
			player.beta.challenge.is_unlocked[2][t] = false;
			player.beta.challenge.is_done[2][t] = false;
		}
		static const int lvl_ids[31] = { 0, 8, 19, 20, 21, 22, 23, 26, 27, 28, 29, 38, 40, 48,
		                                 56, 57, 58, 66, 74, 75, 76, 77, 78, 79, 80, 81, 82,
		                                 93, 94, 95, 96 };
		Number keep_lvl[31];
		for (int q = 0; q < 31; q++) keep_lvl[q] = player.upgrade[lvl_ids[q]].level;
		bool keep_a[6];
		const int a_ids[6] = { 21, 33, 34, 35, 36, 47 };
		for (int q = 0; q < 6; q++) keep_a[q] = player.ach[a_ids[q]].completed;
		const bool keep_e21 = player.ach[21].elite;

		std::printf("[10] PU/BU/AUP4 prices, BC3, the clamps, AU1, BU2 and BP\n");

		// A known starting state: the sections below read ratios, so the amplifier sides need
		// levels above zero and the exponents need to stay small until item 62 asks for them.
		for (const int id : { 8, 48, 66, 76, 77, 78, 79, 80, 81, 82, 93, 94, 95, 96 })
			player.upgrade[id].level = Number(0);
		for (const int id : { 26, 27, 28, 29, 38, 19, 22, 23, 20, 21, 56, 57, 74, 75 })
			player.upgrade[id].level = Number(0);
		for (const int id : { 0, 40, 58 }) player.upgrade[id].level = Number(1000);
		for (const int id : { 33, 34, 35, 36, 47 }) player.ach[id].completed = false;
		player.ach[21].elite = false;
		player.alpha.simulator.level_global[0][0].level = Number(0);
		player.alpha.simulator.level_global[1][0].level = Number(0);

		// -- item 11: PU5-PU8 were priced by reading "e1.000e13" as 10^1013. log10(log10) is the
		// discriminator: 13 for the correct PU8 price, 3.006 for the one this batch replaced.
		{
			const Number pu5 = player._level_cost(93, Number(0));
			const Number pu6 = player._level_cost(94, Number(0));
			const Number pu7 = player._level_cost(95, Number(0));
			const Number pu8 = player._level_cost(96, Number(0));
			std::printf("     PU8 level-0 price reads %s (log10(log10) = %.4f, want 13.000)\n",
			            N2S(pu8).c_str(), (double)pu8.log(TEN).log(TEN)._to_long_double());
			expect_close_loglog("PU5 is 10^(1e12)", pu5, 12.0L);
			expect_close_loglog("PU6 starts at 10^(1e12)", pu6, 12.0L);
			expect_close_loglog("PU7 starts at 10^(5e12)", pu7, 12.698970004336019L);
			expect_close_loglog("PU8 is 10^(1e13), not 10^1013", pu8, 13.0L);
			for (const Number& c : { pu5, pu6, pu7, pu8 }) expect_displayable("PU5-8 price prints", c);
			// PU5 and PU8 are one-time, so the price cannot move; PU6/PU7 do carry a per-level
			// scale, but at 10^(1e12) an x10 step only touches the 13th digit of the exponent, so
			// "strictly rising" is the strongest statement the display supports. The magnitude is
			// what item 11 was about, and that is what the loglog lines above pin down.
			expect_eq("PU5 keeps its price at every level", player._level_cost(93, Number(7)), pu5);
			expect_eq("PU8 keeps its price at every level", player._level_cost(96, Number(7)), pu8);
			std::printf("     PU6 reads %s at level 0 and %s at level 8\n",
			            N2S(pu6).c_str(), N2S(player._level_cost(94, Number(8))).c_str());
			std::vector<Number> pu6_ladder, pu7_ladder;
			for (int k = 0; k <= 8; k++) {
				pu6_ladder.push_back(player._level_cost(94, Number(k)));
				pu7_ladder.push_back(player._level_cost(95, Number(k)));
			}
			expect_increasing("PU6 ladder rises with the level", pu6_ladder);
			expect_increasing("PU7 ladder rises with the level", pu7_ladder);
		}

		// -- items 54 and 59: the level-0 Beta Upgrade prices are the six numbers the TODO names.
		{
			std::vector<Number> bu_want;
			bu_want.push_back(_ONE);      // BU1: 1 BP, and it stays 1 (item 54)
			bu_want.push_back(TEN);       // BU2: 10 BP
			bu_want.push_back(pow10(3));  // BU3: 1e3 BP
			bu_want.push_back(pow10(4));  // BU4: 1e4 BP
			bu_want.push_back(pow10(5));  // BU5: 1e5 BP
			bu_want.push_back(pow10(7));  // BU6: 1e7 BP
			bu_want.push_back(pow10(10)); // BU7: 1e10 BP
			for (int i = 0; i < 7; i++) {
				char tag[64];
				std::snprintf(tag, sizeof tag, "BU%d costs %s BP at level 0", i + 1,
				              N2S(bu_want[i]).c_str());
				expect_close_log(tag, player._get_BU_cost(i), bu_want[i]);
				// The card and the formula must not be able to drift apart.
				std::snprintf(tag, sizeof tag, "BU%d card price == _get_BU_cost", i + 1);
				expect_close_log(tag, player._level_cost(76 + i, Number(0)), player._get_BU_cost(i));
			}
			for (int k = 1; k <= 5; k++) {
				player.upgrade[76].level = Number(k);
				expect_close_log("BU1 stays 1 BP whatever its level", player._get_BU_cost(0), _ONE);
			}
			player.upgrade[76].level = Number(0);
			std::vector<Number> bu5;
			for (int k = 0; k <= 6; k++) {
				player.upgrade[80].level = Number(k);
				bu5.push_back(player._get_BU_cost(4));
			}
			expect_increasing("BU5 (the only levelling BU) rises with its level", bu5);
			// BU6/BU7 are one-time: after the purchase they price as unaffordable.
			player.upgrade[81].level = Number(1);
			expect_ge("BU6 is unaffordable once bought", player._get_BU_cost(5), Number(inf));
			player.upgrade[82].level = Number(1);
			expect_ge("BU7 is unaffordable once bought", player._get_BU_cost(6), Number(inf));
			player.upgrade[81].level = Number(0);
			player.upgrade[82].level = Number(0);
			expect_ge("an out-of-range BU id is unaffordable", player._get_BU_cost(7), Number(inf));
		}

		// -- item 58: AUP4 is x1.125 per level. The curve it replaced was x2 per level, which is
		// why level 3 is the case to print: 1.42 AP now, 8 AP then.
		{
			std::vector<Number> ladder;
			for (int k = 0; k <= 15; k++) {
				player.upgrade[29].level = Number(k);
				ladder.push_back(player._get_AUP_cost(29));
				expect_displayable("AUP4 price prints", ladder.back());
			}
			expect_close_log("AUP4 level 0 costs 1 AP", ladder[0], _ONE);
			expect_increasing("AUP4 ladder rises with the level", ladder);
			for (int k = 1; k <= 10; k++)
				expect_close_log("AUP4 steps x1.125 per level", ladder[k], ladder[k - 1] * Number(1.125));
			std::printf("     AUP4 level 3 reads %s AP (x1.125^3, the old x2 curve gave 8)\n",
			            N2S(ladder[3]).c_str());
			expect_close_log("AUP4 level 3 is 1.125^3 and not 2^3", ladder[3],
			                 Number(1.125).pow(Number(3)));
			player.upgrade[29].level = Number(0);
		}

		// -- item 4: BC3 tier y asks for 10^(10^(y+3)) Matter and for no AUP at all.
		{
			player.unlocked_beta = true;
			player.beta.challenge.tier_count[2] = 10;
			player.pre_alpha.score = pow10(1e3);
			player.try_unlock_bc(3, 1);
			expect_flag("BC3 tier 1 ignores the old 10^(10^1) bar",
			            player.beta.challenge.is_unlocked[2][0], false);
			player.pre_alpha.score = pow10(1e4);
			player.try_unlock_bc(3, 1);
			expect_flag("BC3 tier 1 unlocks at 10^(10^4)",
			            player.beta.challenge.is_unlocked[2][0], true);
			// Tier 10 is the far end of the same rule, and needs tier 9 completed first.
			player.beta.challenge.is_done[2][8] = true;
			player.pre_alpha.score = pow10(1e12);
			player.try_unlock_bc(3, 10);
			expect_flag("BC3 tier 10 is still locked at 10^(10^12)",
			            player.beta.challenge.is_unlocked[2][9], false);
			player.pre_alpha.score = pow10(1e13);
			player.try_unlock_bc(3, 10);
			expect_flag("BC3 tier 10 unlocks at 10^(10^13)",
			            player.beta.challenge.is_unlocked[2][9], true);
			// The AUP veto: one purchase anywhere disqualifies the run, on any of the four types.
			for (int id = 26; id <= 29; id++) {
				player.beta.challenge.is_unlocked[2][0] = false;
				player.upgrade[id].level = Number(1);
				player.pre_alpha.score = pow10(1e4);
				player.try_unlock_bc(3, 1);
				char tag[64];
				std::snprintf(tag, sizeof tag, "AUP%d vetoes BC3 tier 1", id - 25);
				expect_flag(tag, player.beta.challenge.is_unlocked[2][0], false);
				player.upgrade[id].level = Number(0);
			}
			player.beta.challenge.is_unlocked[2][0] = false;
			player.try_unlock_bc(3, 1);
			expect_flag("and it opens again once every AUP is gone",
			            player.beta.challenge.is_unlocked[2][0], true);
			// bc3_cond is what the UI prints. It is a hand-written table, so tie it to the rule
			// tier by tier instead of trusting that the two were edited in the same breath.
			for (int t = 0; t < 10; t++) {
				const std::string want = "e(1e" + std::to_string(t + 4) + ")";
				expect_flag((std::string("bc3_cond tier ") + std::to_string(t + 1)
				             + " names " + want).c_str(),
				            bc3_cond[t].find(want) != std::string::npos, true);
			}
		}

		// -- item 52: a multiplier that is meant to help must never read below x1.
		{
			expect_eq("clamp(0) is x1", player_::_clamp_beneficial(Number(0)), _ONE);
			expect_eq("clamp(0.5) is x1", player_::_clamp_beneficial(num(0.5L)), _ONE);
			expect_eq("clamp(-3) is x1", player_::_clamp_beneficial(num(-3.0L)), _ONE);
			expect_eq("clamp(2) passes through", player_::_clamp_beneficial(num(2.0L)), num(2.0L));
			const Number am_cases[7] = { Number(0), _ONE, num(1.5L), TEN, pow10(10), pow10(100),
			                             pow10(1e6) };
			const Number bm_cases[5] = { Number(0), _ONE, TEN, pow10(10), pow10(100) };
			for (int ai = 0; ai < 7; ai++) {
				for (int bi = 0; bi < 5; bi++) {
					player.alpha.am_best = am_cases[ai];
					player.beta.score = bm_cases[bi];
					for (int id = 1; id <= 4; id++) {
						char tag[72];
						std::snprintf(tag, sizeof tag, "Am effect %d case %d/%d is never a debuff",
						              id, ai, bi);
						expect_ge(tag, player._get_Am_effect(id), _ONE);
						expect_displayable(tag, player._get_Am_effect(id));
					}
				}
			}
			const Number sp_cases[6] = { Number(0), _ONE, num(3.5L), TEN, pow10(50), pow10(1000) };
			for (int si = 0; si < 6; si++) {
				player.alpha.simulator.score = sp_cases[si];
				for (int id = 1; id <= 3; id++) {
					char tag[64];
					std::snprintf(tag, sizeof tag, "SP effect %d case %d is never a debuff", id, si);
					expect_ge(tag, player._get_SP_effect(id), _ONE);
					expect_displayable(tag, player._get_SP_effect(id));
				}
			}
			// The three "resource to a power" Beta Upgrades, at the resources that used to hand
			// back 0 or a fraction.
			const Number low[3] = { Number(0), num(0.5L), _ONE };
			for (int q = 0; q < 3; q++) {
				player.beta.debris = low[q];
				player.beta.cosmology.fragment = low[q];
				player.upgrade[78].level = Number(1);   // BU3
				player.upgrade[79].level = Number(1);   // BU4
				player.upgrade[80].level = Number(1);   // BU5
				char tag[72];
				std::snprintf(tag, sizeof tag, "BU3 with debris %s is x1", N2S(low[q]).c_str());
				expect_close_log(tag, player._get_BU_effect(2), _ONE);
				std::snprintf(tag, sizeof tag, "BU4 with debris %s is x1", N2S(low[q]).c_str());
				expect_close_log(tag, player._get_BU_effect(3), _ONE);
				std::snprintf(tag, sizeof tag, "BU5 with fragments %s is x1", N2S(low[q]).c_str());
				expect_close_log(tag, player._get_BU_effect(4), _ONE);
			}
			player.upgrade[78].level = Number(0);
			player.upgrade[79].level = Number(0);
			player.upgrade[80].level = Number(0);
			expect_close_log("BU3 unbought is x1", player._get_BU_effect(2), _ONE);
			expect_close_log("BU5 unbought is x1", player._get_BU_effect(4), _ONE);
			// The Beta Debris powers are the other shape that reads a resource, so sweep the same
			// floor over them. Power 4 is deliberately NOT in the list: it softens Beta Decay and
			// is meant to sit at or below x1.
			const Number best[5] = { Number(0), _ONE, TEN, pow10(6), pow10(50) };
			for (int q = 0; q < 5; q++) {
				player.beta.debris = best[q];
				player.beta.debris_best = best[q];
				player.alpha.point = pow10((long double)(q + 1) * 10.0L);
				char tag[72];
				std::snprintf(tag, sizeof tag, "BD amp. mult with best %s is x1 or better",
				              N2S(best[q]).c_str());
				expect_ge(tag, player._get_BD_amp_mult(Number(0.2)), _ONE);
				expect_displayable(tag, player._get_BD_amp_mult(Number(0.2)));
				std::snprintf(tag, sizeof tag, "BD gen mult with best %s is x1 or better",
				              N2S(best[q]).c_str());
				expect_ge(tag, player._get_BD_gen_mult(Number(0.2)), _ONE);
				expect_ge(tag, player._get_BD_amp_gen_mult(Number(0.1)), _ONE);
				std::snprintf(tag, sizeof tag, "BD Power 7 with best %s narrows toward 1, never past it",
				              N2S(best[q]).c_str());
				// 11/22 turned the narrowing from a division of the distance into an exponent, so
				// what the sweep checks is that the exponent sits in (0, 1] and that a value below
				// 1 climbs toward it while a value above 1 falls toward it, neither crossing over.
				expect_ge(tag, player._get_BD_narrow_exp(), Number(0));
				expect_le(tag, player._get_BD_narrow_exp(), _ONE);
				expect_ge(tag, player._get_BD_narrowed(Number(0.5)), Number(0));
				expect_le(tag, player._get_BD_narrowed(Number(0.5)), _ONE);
				expect_ge(tag, player._get_BD_narrowed(_TEN), _ONE);
				expect_le(tag, player._get_BD_narrowed(_TEN), _TEN);
				// Power 8 is gated on the Beta Dimension, not on a Debris figure, so the whole
				// sweep above runs with it off. It must never shrink the reductions.
				expect_ge(tag, player._get_BD_instab_mult(), _ONE);
				std::snprintf(tag, sizeof tag, "BD AP softening with best %s stays a weakening",
				              N2S(best[q]).c_str());
				expect_le(tag, player._get_BD_ap_soften(), _ONE);
				expect_displayable(tag, player._get_BD_ap_soften());
			}
		}

		// -- tech_document.txt (12/1-12/4) item 89: BU2 no longer feeds a series into the SP gain. It raises the two
		// Simulator multipliers it always gave -- to the 2nd on the AP side, to the 5th on the Am
		// side -- so what the probe checks is the pair of powers, at a peak of SP where neither
		// side is sitting on the x1 floor.
		{
			const Number keep_bu2 = player.upgrade[BU2].level;
			const Number keep_best = player.alpha.simulator.score_best;
			player.alpha.simulator.score_best = pow10(6);      // SP^0.2 = 10^1.2, clear of the clamp
			player.upgrade[BU2].level = _ZERO;
			const Number ap_off = player._get_SP_effect(1);
			const Number am_off = player._get_SP_effect(2);
			expect_close_log("the Simulator mult. to AP is SP^0.2 unbought", ap_off, pow10(1.2L));
			player.upgrade[BU2].level = Number(1);
			expect_close_log("BU2 squares the Simulator mult. to AP",
			                 player._get_SP_effect(1), ap_off.pow(num(2.0L)));
			expect_close_log("BU2 takes the Simulator mult. to Am to the fifth",
			                 player._get_SP_effect(2), am_off.pow(num(5.0L)));
			player.upgrade[BU2].level = _ZERO;
			player.alpha.simulator.score_best = keep_best;
			player.upgrade[BU2].level = keep_bu2;
		}

		// -- item 57: past the 1st Beta, BP = (log_inf(Am))^2 * (Beta)^2, floored at the old flat 1.
		{
			const long double log10_inf = inf.log(TEN)._to_long_double();
			std::printf("     inf = 2^1024 reads log10 = %.6f (1.798e308)\n", (double)log10_inf);
			expect_close("inf really is 2^1024, the TODO's 1.798e308", num(log10_inf),
			             num(1024.0L * 0.3010299956639812L));
			// Before Beta, and on the 1st Beta itself, the reward is still the flat +1.
			player.unlocked_beta = false;
			player.alpha.score = pow10(1e10);
			player.beta.beta = pow10(6);
			expect_close_log("no Beta yet: BP gain is the flat 1", player._get_BP(), _ONE);
			expect_close_log("no Beta yet: the Am factor is x1", player._get_BP_am_part(), _ONE);
			expect_close_log("no Beta yet: the Beta factor is x1", player._get_BP_beta_part(), _ONE);
			player.unlocked_beta = true;
			player.beta.beta = Number(0);
			expect_close_log("the 1st Beta still pays the flat 1", player._get_BP(), _ONE);
			// A worked case, computed here in long double from the definition.
			player.alpha.score = pow10(1e10);
			player.beta.beta = num(100.0L);
			const long double base = 1e10L / log10_inf;
			const long double lg_want = 2.0L * log10l(base) + 2.0L * log10l(100.0L);
			std::printf("     BP at Am = 10^(1e10), Beta = 100 reads %s (want 10^%.4f)\n",
			            N2S(player._get_BP()).c_str(), (double)lg_want);
			expect_close_log("BP = (log_inf Am)^2 * Beta^2", player._get_BP(), pow10(lg_want));
			// The two breakdown rows must be the two factors the total is made of.
			expect_close_log("the two factors multiply to the shown gain",
			                 player._get_BP_am_part() * player._get_BP_beta_part(), player._get_BP());
			// A small Am with one Beta pays no less than the old flat +1 ever did.
			player.alpha.score = TEN;
			player.beta.beta = _ONE;
			expect_close_log("a small Am and one Beta still pay the flat 1", player._get_BP(), _ONE);
			std::vector<Number> by_am, by_beta;
			// log10(Am) has to clear log10(inf) = 308 before the Am factor moves at all, so the
			// sweep is in 10^(1e10) steps rather than the 10^10 that still reads as "a small Am".
			for (int e = 1; e <= 8; e++) {
				player.alpha.score = pow10((long double)e * 1e10L);
				player.beta.beta = num(100.0L);
				by_am.push_back(player._get_BP());
			}
			for (int b = 1; b <= 8; b++) {
				player.alpha.score = pow10(1e10);
				player.beta.beta = Number(b);
				by_beta.push_back(player._get_BP());
			}
			expect_increasing("BP rises with Am", by_am);
			expect_increasing("BP rises with the Beta count", by_beta);
			player.alpha.score = pow10(1e10);
			expect_ge("and it is far above the old flat 1 by tier 8 of Am",
			          player._get_BP(), pow10(10));
		}

		// -- item 53: AU1 left the Aero Amplifier and now multiplies the Base Amplifiers.
		{
			player.upgrade[22].level = Number(0);
			player.upgrade[23].level = Number(0);
			expect_close_log("AU2 unbought is x1", player._get_AU_effect(1), _ONE);
			const Number pp4 = player._get_pf_aero_mult();
			player.upgrade[20].level = Number(2);
			player.upgrade[21].level = Number(8);
			expect_close_log("Aero Amp is (1 + 0.1*lv) * PP4", player._get_aero_effect_a(),
			                 num(1.0L + 0.1L * 2.0L) * pp4);
			expect_close_log("Aero Int is (1 + 0.05*lv_Int) * PP4", player._get_aero_effect_i(),
			                 num(1.0L + 0.05L * 8.0L) * pp4);
			// The substitution the TODO reported: lv_Amp in the Int branch, AU1 in the Amp branch.
			const Number int_before = player._get_aero_effect_i();
			player.upgrade[20].level = Number(100);
			expect_close_log("Amp. Aeros cannot move Aero Int", player._get_aero_effect_i(), int_before);
			const Number aero_a_before = player._get_aero_effect_a();
			player.upgrade[22].level = Number(40);
			expect_close_log("AU1 no longer feeds the Aero Amplifier",
			                 player._get_aero_effect_a(), aero_a_before);
			// ... but it does feed the Base Amplifiers, by exactly 1.1^lv.
			const AmpBreakdown with_au1 = _amp_breakdown(player, UPG_AMP, 0);
			player.upgrade[22].level = Number(0);
			const AmpBreakdown without = _amp_breakdown(player, UPG_AMP, 0);
			expect_close_log("the Base Amplifier base is lifted by 1.1^40", with_au1.base,
			                 without.base * Number(1.1).pow(Number(40)));
			bool found = false;
			for (const AmpPart& p : with_au1.base_parts) {
				if (p.name.find("AU1") == std::string::npos) continue;
				found = true;
				expect_close_log("the AU1 row reads 1.1^lv", p.value, Number(1.1).pow(Number(40)));
			}
			expect_flag("the Base Amplifier breakdown lists AU1", found, true);
			// The other two families must not have picked it up on the way.
			const int other_kinds[2] = { UPG_AAMP, UPG_BAMP };
			for (int q = 0; q < 2; q++) {
				const AmpBreakdown a = _amp_breakdown(player, other_kinds[q], 0);
				player.upgrade[22].level = Number(40);
				const AmpBreakdown b = _amp_breakdown(player, other_kinds[q], 0);
				char tag[72];
				std::snprintf(tag, sizeof tag, "AU1 leaves family %d's base alone", other_kinds[q]);
				expect_close_log(tag, b.base, a.base);
				player.upgrade[22].level = Number(0);
			}
			// PU3 is what swaps the two constants: 0.1/0.05 become 0.15/0.075. The revamp of
			// tech_document.txt 4.3.7 retired the Achievement route, so the upgrade itself is the
			// only way to have it on. PU4 has been the Purge base since the 11/9 renumber and no
			// longer touches Aeromagnifiers.
			player.upgrade[19].level = Number(0);
			player.upgrade[18].level = Number(1);
			expect_close_log("PU3 makes Aero Amp 1 + 0.15*lv", player._get_aero_effect_a(),
			                 num(1.0L + 0.15L * 100.0L) * pp4);
			expect_close_log("PU3 makes Aero Int 1 + 0.075*lv_Int", player._get_aero_effect_i(),
			                 num(1.0L + 0.075L * 8.0L) * pp4);
			player.upgrade[18].level = Number(0);
			expect_close_log("and with PU3 off the base constants return", player._get_aero_effect_a(),
			                 num(1.0L + 0.1L * 100.0L) * pp4);
		}

		// -- item 62: the Alpha and Beta Intensifiers answer to the same cap as the Base ones.
		{
			// Drive every family past 5e6: a prestige history plus a huge Am makes GIM negative
			// for the base pair, and BAU9 drives AIM (which BIM also reads) for the other two.
			player.pre_alpha.highest = pow10(1e6);
			player.alpha.am_best = pow10(1e10);
			player.upgrade[38].level = Number(1);
			player.alpha.point = pow10(2e10);   // BAU9 reads -log10(AP)/100 into AIM
			// _get_AIM_effect() refreshes AIM itself, so the BAU9 state above is enough to lift
			// the Alpha family's pow_sum exponent far past the cap.
			const Number cap = player._get_Int_effect_cap();
			const int kinds[3] = { UPG_AMP, UPG_AAMP, UPG_BAMP };
			const int islots[3] = { 8, 48, 66 };
			for (int q = 0; q < 3; q++) player.upgrade[islots[q]].level = pow10(6);
			// The Beta pair cannot reach the cap through BIM at all: _get_BIM_effect() returns
			// 0.1 the moment _update_BIM() has written the placeholder TEN, so its pow_sum
			// exponent is 1. Its shared rows still multiply into the same exponent, so a large
			// Beta Int. Aero (1 + 0.075*lv = 7.5e6) is the lever that makes the cap bind there.
			player.upgrade[75].level = Number(100000000);
			expect_flag("PU8 is unbought, so the cap is applied bare",
			            player._get_PU8_int_mult() == _ONE, true);
			for (int q = 0; q < 3; q++) {
				const AmpBreakdown bd = _amp_breakdown(player, kinds[q], 0);
				char tag[72];
				std::printf("     family %d exponent reads %s (cap %s, capped %d)\n",
				            q, N2S(bd.exponent_capped).c_str(), N2S(cap).c_str(), (int)bd.capped);
				// The item 59 split of tech_document.txt 4.3.6: the Block and Augmenter Intensifier
				// adds and PU8 are Base-layer effects, so the Base family is the one this block can
				// drive past the cap. The Alpha and Beta families keep their own (level + 1) pow_sum
				// and have to stay under the same number.
				if (q == 0) {
					expect_flag("family 0's exponent is over the cap", bd.capped, true);
					expect_close_log("family 0 is capped to the shared number", bd.exponent_capped, cap);
				} else {
					std::snprintf(tag, sizeof tag, "family %d pays no Base-layer adds", q);
					expect_lt(tag, bd.exponent_capped, cap);
				}
				std::snprintf(tag, sizeof tag, "family %d's applied exponent prints", q);
				expect_displayable(tag, bd.exponent);
				std::snprintf(tag, sizeof tag, "family %d never exceeds the cap", q);
				expect_le(tag, bd.exponent, cap);
				for (const AmpPart& p : bd.exp_parts) {
					// A row may be below x1: the base row is (lv+1)^(GIM-1), and this very block
					// drives GIM negative, which turns that row into a divisor. What must never
					// happen is a row that reaches zero or leaves the printed board.
					std::snprintf(tag, sizeof tag, "family %d exponent row is positive", q);
					expect_lt(tag, _ZERO, p.value);
					std::snprintf(tag, sizeof tag, "family %d exponent row prints", q);
					expect_displayable(tag, p.value);
				}
			}
			for (int q = 0; q < 3; q++) player.upgrade[islots[q]].level = Number(0);
			player.upgrade[38].level = Number(0);
		}

		// -- item 63: the three Beta groups are a partition of the mixed bar the other families
		// still use -- same rows, each row in exactly one group, same product.
		{
			const bool keep_ach29 = player.ach[29].completed;
			// The Aero group is content the Aeromagnifiers gate (Ach. 29 of the revamped ladder),
			// and a partition is only worth proving with all of its parts present.
			player.ach[29].completed = true;
			for (const int id : { 58, 66 }) player.upgrade[id].level = Number(1000);
			const std::vector<BdRow> mixed = _bd_amp_family_rows(player, UPG_BAMP);
			int total_split = 0;
			for (int part = 0; part < 3; part++)
				total_split += (int)_bd_amp_family_rows(player, UPG_BAMP, part).size();
			std::printf("     Beta mixed bar has %d rows; the three groups hold %d\n",
			            (int)mixed.size(), total_split);
			expect_flag("the mixed bar holds at least one row", !mixed.empty(), true);
			expect_eq("the three groups hold every row of the mixed bar",
			          num((long double)total_split), num((long double)mixed.size()));
			Number prod_mixed = _ONE, prod_split = _ONE;
			for (const BdRow& r : mixed) {
				expect_lt("no family row multiplies by 0", Number(0), r.value);
				prod_mixed = prod_mixed * r.value;
			}
			int aero_mixed = 0, aero_split = 0;
			for (int part = 0; part < 3; part++) {
				const std::vector<BdRow> rows = _bd_amp_family_rows(player, UPG_BAMP, part);
				// The Amplifier side and the Aeromagnifier side always have their rows; the
				// Intensifier side is the one the tech_document.txt (12/1-12/4) item 59 emptied for Alpha and Beta,
				// whose shared exponent factors are all Aeromagnifier rows now.
				if (part != 1) expect_flag("the shared groups hold at least one row", !rows.empty(), true);
				for (const BdRow& r : rows) {
					prod_split = prod_split * r.value;
					if (r.layer == BD_L_AERO) {
						aero_split++;
						if (part != 2) { std::printf("  FAIL an Aero row left the Aero group\n"); failures++; }
					} else if (part == 2) {
						std::printf("  FAIL a non-Aero row joined the Aero group\n"); failures++;
					}
					if (part == 1 && r.layer == BD_L_AERO) { std::printf("  FAIL duplicate Aero row\n"); failures++; }
				}
				checks += 2;
			}
			for (const BdRow& r : mixed) if (r.layer == BD_L_AERO) aero_mixed++;
			expect_close_log("the split multiplies to the mixed product", prod_split, prod_mixed);
			expect_eq("every Aero row lands in the Aero group",
			          num((long double)aero_split), num((long double)aero_mixed));
			expect_flag("the Aero group is not empty", aero_split > 0, true);
			player.ach[29].completed = keep_ach29;
		}

		player.unlocked_beta = keep_unlocked_beta;
		player.alpha.score = keep_am; player.alpha.am_best = keep_ambest;
		player.beta.score = keep_bm; player.beta.beta = keep_beta_count;
		player.beta.debris = keep_debris; player.beta.debris_best = keep_best;
		player.beta.cosmology.fragment = keep_cf; player.alpha.point = keep_ap;
		player.pre_alpha.score = keep_matter; player.pre_alpha.highest = keep_highest;
		player.alpha.simulator.score = keep_sp; player.alpha.simulator.level = keep_sl;
		player.alpha.simulator.level_drops[1][0].level = keep_value1;
		player.alpha.simulator.level_global[0][0].level = keep_gl0;
		player.alpha.simulator.level_global[1][0].level = keep_gl1;
		player.beta.challenge.tier_count[2] = keep_bc3_tier;
		for (int t = 0; t < 10; t++) {
			player.beta.challenge.is_unlocked[2][t] = keep_bc3_unlocked[t];
			player.beta.challenge.is_done[2][t] = keep_bc3_done[t];
		}
		for (int q = 0; q < 31; q++) player.upgrade[lvl_ids[q]].level = keep_lvl[q];
		for (int q = 0; q < 6; q++) player.ach[a_ids[q]].completed = keep_a[q];
		player.ach[21].elite = keep_e21;
	}

	// ---- 11. Purge (TODO 11/6 item 67) ----
	std::printf("[11] Purge: the pending multiplier, what it banks and what it clears\n");
	{
		std::vector<Number> keep;
		for (int i = 0; i < 22; i++) keep.push_back(player.upgrade[i].level);
		for (int i = 40; i < 56; i++) keep.push_back(player.upgrade[i].level);
		for (int i = 56; i < 58; i++) keep.push_back(player.upgrade[i].level);
		const Number keep_purge = player.pre_alpha.purge_mult;

		// An empty board pays exactly x1, and a Purge that pays x1 is refused -- that is what
		// keeps the banked multiplier from ever becoming a debuff or being walked backwards.
		auto clear_all = [&]() {
			for (int i = 0; i < 22; i++) player.upgrade[i].level = ZERO;
			for (int i = 40; i < 58; i++) player.upgrade[i].level = ZERO;
			player.pre_alpha.purge_mult = ONE;
		};
		clear_all();
		expect_eq("pending is x1 with no levels", player._get_purge_pending(), _ONE);
		expect_flag("a x1 pending cannot be purged", player._can_purge(), false);
		init_purge(player);
		expect_eq("a refused Purge changes nothing", player.pre_alpha.purge_mult, _ONE);

		// Each layer trades its own families, and the trade is position-weighted: slot i pays
		// (i mod 8) + 1 per level, so A8 counts eight times what A1 does. Eight levels of a full
		// Amp.+Int. board is (1+..+8)*20 = 720, and 1 + 0.05*720 = 37.
		auto set_levels = [&](int a, int inten, int aa, int ai) {
			clear_all();
			for (int i = 0; i < 8; i++) {
				player.upgrade[i].level = Number(a);
				player.upgrade[i + 8].level = Number(inten);
				player.upgrade[i + 40].level = Number(aa);
				player.upgrade[i + 48].level = Number(ai);
			}
		};
		set_levels(10, 0, 0, 0);
		expect_close("8 base Amp. at 10 -> 1 + 0.05*360", player._get_purge_pending(), num(19.0L));
		set_levels(10, 10, 0, 0);
		expect_close("Amp. and Int. -> 1 + 0.05*720", player._get_purge_pending(), num(37.0L));
		set_levels(10, 10, 5, 5);
		expect_close("the base Purge still reads only the base families",
		             player._get_purge_pending(), num(37.0L));
		expect_close("the Alpha Purge reads only the Alpha families",
		             player._get_alpha_purge_pending(), num(19.0L));
		set_levels(0, 0, 10, 10);
		expect_close("8 Alpha Amp. and Int. at 10 -> 1 + 0.05*720",
		             player._get_alpha_purge_pending(), num(37.0L));
		expect_close("and an Alpha-only board leaves the base Purge at x1",
		             player._get_purge_pending(), _ONE);
		// The two layers are one curve, stated as an equality: the same number of levels pays the
		// same multiplier whichever family it was bought in.
		set_levels(0, 0, 5, 5);
		{
			const Number alpha_only = player._get_alpha_purge_pending();
			set_levels(5, 5, 0, 0);
			expect_close("an Alpha level pays exactly what a base level pays",
			             alpha_only, player._get_purge_pending());
		}

		std::vector<Number> ladder;
		for (int k = 0; k <= 40; k++) {
			set_levels(k, k, k, k);
			ladder.push_back(player._get_purge_pending());
		}
		expect_increasing("pending rises with every level bought", ladder);
		for (const Number& v : ladder) expect_ge("pending is never below x1", v, _ONE);

		// A Purge banks the pending value and clears exactly the levels the formula read.
		// Without PU1 the Aeromagnifiers stay out of the trade, and the Alpha families always
		// stay, because an Alpha reset is what takes those away.
		set_levels(10, 10, 5, 5);
		player.upgrade[20].level = Number(3);
		player.upgrade[21].level = Number(3);
		const Number want = player._get_purge_pending();
		expect_flag("a bigger pending can be purged", player._can_purge(), true);
		init_purge(player);
		expect_close("the bank holds what was pending", player.pre_alpha.purge_mult, want);
		for (int i = 0; i < 16; i++)
			expect_eq("base Amp./Int. levels cleared", player.upgrade[i].level, Number(0));
		for (int i = 40; i < 56; i++)
			expect_eq("Alpha families survive a Purge", player.upgrade[i].level, Number(5));
		expect_eq("Aeros survive while PU1 is off", player.upgrade[20].level, Number(3));
		expect_eq("Aeros survive while PU1 is off (Int.)", player.upgrade[21].level, Number(3));
		// The trade reads and clears the base families, so afterwards the base pending is back to
		// x1 -- under the x9.00 just banked, which makes the button dead until they rebuild.
		expect_close("pending after the Purge", player._get_purge_pending(), _ONE);
		expect_flag("a smaller pending cannot be purged again", player._can_purge(), false);
		{
			const Number banked = player.pre_alpha.purge_mult;
			init_purge(player);
			expect_eq("a second Purge cannot lower the bank", player.pre_alpha.purge_mult, banked);
		}

		// Aeromagnifiers stay out of the trade even once PU1 is owned: they are one layer up, and
		// it is the Prestige that takes them, so a Purge can never spend what pays it.
		set_levels(10, 10, 5, 5);
		player.upgrade[20].level = Number(3);
		player.upgrade[21].level = Number(3);
		player.upgrade[16].level = Number(1);
		init_purge(player);
		expect_eq("Aeros survive once PU1 is active", player.upgrade[20].level, Number(3));
		expect_eq("Aeros survive once PU1 is active (Int.)", player.upgrade[21].level, Number(3));
		expect_displayable("the banked multiplier prints", player._get_purge_mult());

		// The banked value is a factor of the base Amplifier's own breakdown, which is the
		// channel the production loop uses, so the number on the card is the number in play.
		set_levels(20, 20, 0, 0);
		init_purge(player);
		{
			const AmpBreakdown bd = _amp_breakdown(player, UPG_AMP, 0);
			int found = 0;
			for (const AmpPart& p : bd.base_parts) {
				if (p.name != "Purge multiplier") continue;
				found++;
				expect_eq("the breakdown's Purge row is the banked multiplier", p.value,
				          player._get_purge_mult());
			}
			expect_eq("the base Amplifier breakdown has exactly one Purge row",
			          num((long double)found), _ONE);
			Number product = bd.base_3level;
			for (const AmpPart& p : bd.base_parts) product = product * p.value;
			expect_close_log("every base part is inside the breakdown's base",
			                 bd.base, product);
		}

		int q = 0;
		for (int i = 0; i < 22; i++) player.upgrade[i].level = keep[q++];
		for (int i = 40; i < 56; i++) player.upgrade[i].level = keep[q++];
		for (int i = 56; i < 58; i++) player.upgrade[i].level = keep[q++];
		player.pre_alpha.purge_mult = keep_purge;
	}
	// ---- 12. the Alpha Simulator rules added in this batch (items 39, 41 and 3) ----
	std::printf("[12] simulator: Speed clock, swept contact, Prestige Drop ladder\n");
	{
		simulator_& sim = player.alpha.simulator;
		const Number keep_sp = sim.score, keep_sl = sim.level;
		Number keep_drops[101];
		Number keep_pd[simulator_::MAX_PD + 1];
		for (int t = 0; t <= 100; t++) keep_drops[t] = sim.drops[t];
		for (int p = 0; p <= simulator_::MAX_PD; p++) { keep_pd[p] = sim.pd_level[p]; sim.pd_level[p] = _ZERO; }

		// [12a] item 39: a local x1..x3 clock that only the board reads.
		sim.sim_speed = simulator_::SIM_SPEED_BASE;
		for (int i = 0; i < 25; i++) sim._speed_add();
		expect_eq("25 Speed clicks land exactly on the cap",
		          num((long double)sim.sim_speed), num((long double)simulator_::SIM_SPEED_MAX));
		sim._speed_add();
		expect_eq("a 26th click cannot push past the cap",
		          num((long double)sim.sim_speed), num((long double)simulator_::SIM_SPEED_MAX));
		sim._speed_dim(5.0);
		expect_eq("the boost drains 0.1 per real second",
		          num((long double)sim.sim_speed), num((long double)simulator_::SIM_SPEED_MAX - 0.5));
		sim._speed_dim(1e6);
		expect_eq("and stops at x1 instead of going negative",
		          num((long double)sim.sim_speed), num((long double)simulator_::SIM_SPEED_BASE));

		// [12b] item 41: contact is resolved at the first touch of the step, so a fast drop must
		// never end up inside a ball it passed. Driven at the full x3 clock -- three sub-steps of
		// the same size the main tick gives it -- because a boosted step is what used to tunnel.
		{
			for (int t = 0; t <= 100; t++) sim.drops[t] = _ZERO;
			sim.drops[1] = _ONE;              // exactly one sprite on the board
			sim.level = _ONE;
			sim.score = pow10(30);
			sim.drop_pool_dirty = true;       // rebuild the pool around the new tally
			const double RR = 40.0;           // BALL_R + DROP_R, the contact distance
			const double BOARD = 800.0;       // the virtual board update() runs on
			int deep = 0, escaped = 0;
			for (int tick = 0; tick < 400; tick++) {
				for (int st = 0; st < 3; st++) sim.update(num(0.05L));
				for (int i = 0; i < simulator_::MAX_DROPS; i++) {
					if (sim.dtier[i] == 0) continue;
					if (sim.dx[i] < -RR || sim.dx[i] > BOARD + RR || sim.dy[i] < -RR || sim.dy[i] > BOARD + RR) escaped++;
					for (int j = 0; j < 50; j++) {
						if (!sim.ball[j].is_alive()) continue;
						const double ox = sim.dx[i] - (double)sim.ball[j].x._to_long_double();
						const double oy = sim.dy[i] - (double)sim.ball[j].y._to_long_double();
						if (ox * ox + oy * oy < 0.25 * RR * RR) deep++;
					}
				}
			}
			std::printf("     400 boosted ticks: %d deep overlap(s), %d sprite(s) off the board\n", deep, escaped);
			expect_eq("no drop ever finishes a step inside a ball", num((long double)deep), Number(0));
			expect_eq("and no drop ever escapes the walls", num((long double)escaped), Number(0));
		}

		// [12c] item 3: the Prestige Drop ladder.
		for (int id = 1; id <= simulator_::MAX_PD; id++) {
			const long double req = (long double)(simulator_::PD_REQ_SL + simulator_::PD_REQ_STEP * id);
			sim.level = num(req - 0.001L);
			expect_flag("a Prestige Drop stays shut just below its SL", sim._pd_open(id), false);
			sim.level = num(req);
			expect_flag("and opens exactly at it", sim._pd_open(id), true);
			// expect_close_log, not expect_close: from 1e10 up these are layer-2 Numbers whose
			// _to_long_double() is INFINITY on both sides, so a floating point ratio would be nan.
			sim.pd_level[id] = _ZERO;
			expect_close_log("Value at level 0 is 1e(4*id)", sim._get_pd_val(id), pow10((long double)(4 * id)));
			expect_close_log("Cost at level 0 is 1e(3x + x^2)", sim._get_pd_cost(id), pow10((long double)(3 * id + id * id)));
			sim.pd_level[id] = num(3.0L);
			expect_close_log("Value grows x1.1 per level",
			                 sim._get_pd_val(id), pow10((long double)(4 * id)) * num(1.1L).pow(num(3.0L)));
			expect_close_log("Cost grows x1.25 per level",
			                 sim._get_pd_cost(id), pow10((long double)(3 * id + id * id)) * num(1.25L).pow(num(3.0L)));
			// "Not affected by global upgrades": neither the Global lines nor the Drop-value
			// reward line may move the comet's value.
			const Number g0 = sim.level_global[0][0].level, g1 = sim.level_global[1][0].level;
			const Number gb = sim.global_level_bonus, dv = sim.level_drops[1][0].level;
			sim.level_global[0][0].level = num(50.0L);
			sim.level_global[1][0].level = num(50.0L);
			sim.global_level_bonus = num(20.0L);
			sim.level_drops[1][0].level = pow10(6);
			expect_close_log("and no Global line or Drop reward touches it",
			                 sim._get_pd_val(id), pow10((long double)(4 * id)) * num(1.1L).pow(num(3.0L)));
			sim.level_global[0][0].level = g0; sim.level_global[1][0].level = g1;
			sim.global_level_bonus = gb; sim.level_drops[1][0].level = dv;
			sim.pd_level[id] = _ZERO;
		}
		{
			// The unlock and the levels after it are two different purchases: the first is a
			// Prestige that asks for no SP at all, the rest are ordinary SP buys that wipe nothing.
			const bool was_open1 = sim.pd_unlocked[1];
			for (int t = 0; t <= 100; t++) sim.drops[t] = _ZERO;
			sim.pd_unlocked[1] = false;
			sim.pd_level[1] = _ZERO;
			sim.level = num(9.0L);            // the first comet opens at 10 SL
			sim.score = pow10(100);
			expect_flag("while it is shut, SP buys no Prestige Drop level", sim._buy_pd(1), false);
			expect_eq("and the refusal touches nothing", sim.score, pow10(100));
			expect_flag("below its SL the unlock is refused too", sim._pd_unlock(1), false);
			expect_eq("and that refusal wipes neither SP nor SL", sim.score, pow10(100));
			sim.level = num(10.0L);
			sim.drops[1] = num(5.0L);
			sim.drops[2] = num(3.0L);
			sim.pd_level[2] = num(7.0L);      // a different id, which must survive
			expect_flag("at its SL it unlocks, and no SP is asked for", sim._pd_unlock(1), true);
			expect_eq("the unlock banks one level", sim.pd_level[1], _ONE);
			expect_eq("the price is a wipe, not a payment: SP restarts at 1", sim.score, _ONE);
			expect_eq("Simulation Level is wiped", sim.level, _ZERO);
			expect_eq("every ordinary Drop is wiped", sim.drops[1], _ZERO);
			expect_eq("and so are the higher Tiers", sim.drops[2], _ZERO);
			expect_eq("the other Prestige Drops survive the wipe they caused", sim.pd_level[2], num(7.0L));
			expect_flag("and it never unlocks twice", sim._pd_unlock(1), false);
			expect_flag("short of its 1e4 x1.25 price the next level is refused", sim._buy_pd(1), false);
			sim.score = pow10(10);
			expect_flag("at the price it is bought", sim._buy_pd(1), true);
			expect_eq("the level is banked", sim.pd_level[1], num(2.0L));
			expect_close_log("and only the price leaves the purse",
			                 sim.score, pow10(10) - pow10(4) * num(1.25L));
			sim.pd_unlocked[1] = was_open1;
		}

		for (int t = 0; t <= 100; t++) sim.drops[t] = keep_drops[t];
		for (int p = 0; p <= simulator_::MAX_PD; p++) sim.pd_level[p] = keep_pd[p];
		sim.score = keep_sp; sim.level = keep_sl;
		sim.sim_speed = simulator_::SIM_SPEED_BASE;
		sim.drop_pool_dirty = true;
	}

	// ---- 13. the Time Flux upgrades (TODO 11/6 item 37) ----
	std::printf("[13] TFU1/TFU2: two price ladders, the additive gain, and the Flux clamp\n");
	{
		const Number keep_tfu0 = player.tfu_level[0], keep_tfu1 = player.tfu_level[1];
		const long double keep_setting = player.flux_setting;
		const long double keep_pool = player.time_flux;

		for (int i = 0; i < MAX_TFU; i++) player.tfu_level[i] = _ZERO;
		player.flux_setting = 0.0L;

		// [13a] TFU1 -- TODO 25 makes it a one-time unlock: one hour of Time Flux for the Time
		// Canister and nothing afterwards. That flat price is what makes "Buy Max" on it terminate.
		std::vector<Number> tfu1;
		for (int lv = 0; lv <= 4; lv++) {
			player.tfu_level[0] = num((long double)lv);
			tfu1.push_back(player._get_TFU_cost(0));
		}
		expect_close("TFU1 opens at exactly one hour of Time Flux", tfu1[0], num(3600.0L));
		expect_eq("and a bought TFU1 is not for sale again", tfu1[1], inf);
		expect_eq("nor at level 2", tfu1[2], inf);
		expect_eq("nor at level 4", tfu1[4], inf);
		player.tfu_level[0] = num(60.0L);
		expect_eq("a save carrying 60 levels is no cheaper", player._get_TFU_cost(0), inf);

		// [13b] TFU2 -- "Cost: 1:00:00 TF, +1:00:00 per level", i.e. arithmetic, not geometric.
		player.tfu_level[0] = _ZERO;
		std::vector<Number> tfu2;
		for (int lv = 0; lv <= 4; lv++) {
			player.tfu_level[1] = num((long double)lv);
			tfu2.push_back(player._get_TFU_cost(1));
		}
		expect_close("TFU2 also opens at one hour", tfu2[0], num(3600.0L));
		expect_close("and each further level costs one more hour", tfu2[1], num(7200.0L));
		expect_close("so level 3 is four hours, not eight", tfu2[3], num(14400.0L));
		expect_increasing("TFU2's price ladder", tfu2);
		for (int lv = 0; lv < 4; lv++)
			expect_close("two consecutive TFU2 prices differ by exactly one hour",
			             tfu2[lv + 1] - tfu2[lv], num(3600.0L));
		for (int id = 0; id < MAX_TFU; id++)
			expect_eq("an out-of-range upgrade id is not buyable",
			          player._get_TFU_cost(id + MAX_TFU), inf);

		// [13c] the price the panel prints stays a clock until a layer-2 number takes over.
		// A clock here is not a number: _to_time() answers with a string, so the check compares
		// the formatted text the Options card actually shows.
		player.tfu_level[0] = _ZERO;
		player.tfu_level[1] = _ZERO;
		{
			const std::string lvl0 = _to_flux_cost(player._get_TFU_cost(0));
			checks++;
			if (lvl0 != _to_time(3600.0L)) {
				failures++;
				std::printf("  FAIL %-42s TFU1 level 0 prints '%s', not the 1:00:00 clock\n",
				            "TFU1 price formatting", lvl0.c_str());
			}
			const std::string small = _to_flux_cost(num(90.0L));
			checks++;
			if (small != _to_time(90.0L)) {
				failures++;
				std::printf("  FAIL %-42s 90 s of TF prints '%s'\n",
				            "TFU price formatting", small.c_str());
			}
			// Past a century of seconds the hour count stops meaning anything, and a value with no
			// long double at all must still print, so both fall back to the ordinary notation.
			player.tfu_level[0] = num(60.0L);
			expect_displayable("a bought TFU1 price still prints", player._get_TFU_cost(0));
			checks++;
			if (_to_flux_cost(player._get_TFU_cost(0)).find(":") != std::string::npos) {
				failures++;
				std::printf("  FAIL %-42s %s\n", "an unbuyable TFU1 price leaves clock form",
				            _to_flux_cost(player._get_TFU_cost(0)).c_str());
			}
			checks++;
			if (_to_flux_cost(inf) != N2S(inf)) {
				failures++;
				std::printf("  FAIL %-42s %s\n", "an unbuyable TFU price is N2S'd",
				            _to_flux_cost(inf).c_str());
			}
			player.tfu_level[0] = _ZERO;
		}

		// [13d] TFU1's two effects belong to the Time Canister, not to its level: a flat 0.1 TF
		// per real second once it is unlocked, and a Time Flux gain of 1 + log2(hours inside):
		// tech_document.txt (12/1-12/4) item 5 is what replaced the log10 curve these checks were written against.
		{
			const Number keep_canister = player.canister;
			player.tfu_level[0] = _ZERO;
			player.canister = _ZERO;
			expect_eq("with TFU1 shut there is no trickle", player._get_TFU_online_rate(), _ZERO);
			expect_eq("and no gain bonus either", player._get_TFU_mult(), _ONE);
			player.tfu_level[0] = _ONE;
			expect_close("TFU1 pays 0.1 TF per real second, whatever its level",
			             player._get_TFU_online_rate(), num(CANISTER_ONLINE_PER));
			expect_close("and an empty canister is still x1", player._get_TFU_mult(), _ONE);
			// Below one hour the log is negative, so the bonus has to be clamped: the reservoir must
			// never turn the upgrade it belongs to into a debuff.
			player.canister = num(1800.0L);
			expect_close("half an hour in the canister stays at x1", player._get_TFU_mult(), _ONE);
			expect_close("and pays no trickle of its own", player._get_canister_rate(), _ZERO);
			player.canister = num(CANISTER_HOUR);
			expect_close("one hour is the breakpoint and pays x1", player._get_TFU_mult(), _ONE);
			player.canister = num(CANISTER_HOUR * 10.0L);
			expect_close("ten hours pay 1 + log2 10", player._get_TFU_mult(),
			             _ONE + num(10.0L).log(TWO));
			expect_close("the online rate logs the same hours", player._get_canister_rate(),
			             num(10.0L).log(TWO));
			player.canister = num(CANISTER_HOUR * 100.0L);
			expect_close("a hundred hours pay 1 + log2 100", player._get_TFU_mult(),
			             _ONE + num(100.0L).log(TWO));
			expect_close("and the offline rule adds its extra second",
			             player._get_canister_offline_rate(), _ONE + num(100.0L).log(TWO));
			player.tfu_level[0] = _ZERO;
			expect_eq("with TFU1 shut the canister pays nothing at all",
			          player._get_canister_rate(), _ZERO);
			expect_eq("and the gain bonus falls back to x1", player._get_TFU_mult(), _ONE);
			player.tfu_level[0] = _ONE;
			player.canister = keep_canister;
		}

		// [13e] buying: exact division of the pool, and a refusal when it is not enough.
		player.tfu_level[0] = _ZERO;
		player.time_flux = 3599.99L;
		expect_flag("a penny short of one hour buys nothing",
		            player._try_buy_TFU(0), false);
		expect_eq("the pool is untouched by the refusal", player.time_flux, num(3599.99L));
		expect_eq("and so is the level", player.tfu_level[0], _ZERO);
		player.time_flux = 3600.0L;
		expect_flag("exactly one hour buys the first TFU1", player._try_buy_TFU(0), true);
		expect_eq("the pool is drained to the second", player.time_flux, _ZERO);
		expect_eq("the level is one", player.tfu_level[0], _ONE);
		expect_flag("an empty pool cannot buy the next level", player._try_buy_TFU(0), false);
		player.tfu_level[0] = _ZERO;
		player.time_flux = 100000.0L;
		expect_flag("a paid-for purchase leaves an exact remainder",
		            player._try_buy_TFU(0), true);
		expect_eq("100000 - 3600 of Time Flux", player.time_flux, num(96400.0L));

		// [13f] Flux level k: the slider, its clamp to TFU2, and the empty-pool rule.
		player.tfu_level[1] = num(3.0L);
		player.flux_setting = 5.0L;
		player.time_flux = 1000.0L;
		expect_eq("a slider past what TFU2 unlocked is capped",
		          num(player._get_flux_level()), num(3.0L));
		expect_eq("which is a x(1+k) game speed", player._get_flux_speed(), num(4.0L));
		expect_eq("and costs exactly k seconds of Time Flux per real second",
		          num(player._get_flux_cost_rate()), num(3.0L));
		player.flux_setting = 2.0L;
		expect_eq("a slider inside the cap is honoured", num(player._get_flux_level()), num(2.0L));
		player.flux_setting = -1.0L;
		expect_eq("a negative slider is read as no Flux at all",
		          num(player._get_flux_level()), _ZERO);
		player.flux_setting = 3.0L;
		player.time_flux = 0.0L;
		expect_eq("with an empty pool Flux does not run", num(player._get_flux_level()), _ZERO);
		expect_eq("so the speed is x1 rather than x4", player._get_flux_speed(), _ONE);
		player.time_flux = 0.5L;
		expect_eq("one half second of Time Flux still buys the full level for that instant",
		          num(player._get_flux_level()), num(3.0L));
		player.tfu_level[1] = _ZERO;
		player.time_flux = 100000.0L;
		expect_eq("and with TFU2 never bought the slider cannot raise Flux",
		          num(player._get_flux_level()), _ZERO);

		player.tfu_level[0] = keep_tfu0; player.tfu_level[1] = keep_tfu1;
		player.flux_setting = keep_setting; player.time_flux = keep_pool;
	}

	// ---- 14. Batch N9: the real-time trackers and the wall-clock BC window ----
	std::printf("[14] real_time: the wall clock, the paired resets, and the BC 5-minute window\n");
	{
		const player_ backup = player;
		const Number keep_accel = _accel;

		// [14a] One constant decides the window, and it is the five minutes the TODO names.
		expect_eq("BC_TIME_LIMIT is five real minutes", num(BC_TIME_LIMIT), num(300.0L));

		// [14b] Every reset zeroes the real clock together with the game clock. A tracker that
		// survived a reset would let a fresh Beta inherit the previous run's five minutes.
		player.pre_alpha.time = num(1234.0L); player.pre_alpha.real_time = num(56.0L);
		player.alpha.time     = num(999.0L);  player.alpha.real_time     = num(77.0L);
		player.beta.time      = num(888.0L);  player.beta.real_time      = num(88.0L);
		init_prestige(player);
		expect_eq("init_prestige clears the game clock", player.pre_alpha.time, _ZERO);
		expect_eq("and the real clock with it", player.pre_alpha.real_time, _ZERO);
		player.alpha.time = num(999.0L); player.alpha.real_time = num(77.0L);
		init_alpha(player);
		expect_eq("init_alpha clears the game clock", player.alpha.time, _ZERO);
		expect_eq("and the real clock with it", player.alpha.real_time, _ZERO);
		player.pre_alpha.time = num(555.0L); player.pre_alpha.real_time = num(44.0L);
		init_aero(player);
		expect_eq("init_aero clears the game clock", player.pre_alpha.time, _ZERO);
		expect_eq("and the real clock with it", player.pre_alpha.real_time, _ZERO);
		player.pre_alpha.time = num(555.0L); player.pre_alpha.real_time = num(44.0L);
		player.alpha.time = num(666.0L); player.alpha.real_time = num(33.0L);
		respec_alpha(player);
		expect_eq("respec_alpha clears Alpha's game clock", player.alpha.time, _ZERO);
		expect_eq("and Alpha's real clock", player.alpha.real_time, _ZERO);
		expect_eq("respec_alpha clears Prestige's game clock", player.pre_alpha.time, _ZERO);
		expect_eq("and Prestige's real clock", player.pre_alpha.real_time, _ZERO);
		player.beta.time = num(888.0L); player.beta.real_time = num(88.0L);
		init_beta(player);
		expect_eq("init_beta clears the game clock", player.beta.time, _ZERO);
		expect_eq("and the real clock with it", player.beta.real_time, _ZERO);

		// Cosmic Beta resets all three layers in one call, so it must clear all six clocks.
		player.beta.unlocked_cosmology = true;
		player.alpha.score = num(1.797e308L);
		player.pre_alpha.time = num(11.0L); player.pre_alpha.real_time = num(12.0L);
		player.alpha.time = num(13.0L); player.alpha.real_time = num(14.0L);
		player.beta.time = num(15.0L); player.beta.real_time = num(16.0L);
		player.init_cosmic_beta();
		expect_eq("Cosmic Beta clears Prestige's game clock", player.pre_alpha.time, _ZERO);
		expect_eq("and Prestige's real clock", player.pre_alpha.real_time, _ZERO);
		expect_eq("Cosmic Beta clears Alpha's game clock", player.alpha.time, _ZERO);
		expect_eq("and Alpha's real clock", player.alpha.real_time, _ZERO);
		expect_eq("Cosmic Beta clears Beta's game clock", player.beta.time, _ZERO);
		expect_eq("and Beta's real clock", player.beta.real_time, _ZERO);

		// [14c] BC1: the window is the real clock, so Time Shards cannot stretch it. The two
		// clocks are set to opposite sides of the limit on purpose -- reading the wrong one
		// flips both answers, which is exactly the bug item 5 asks us to remove.
		player.unlocked_beta = true;
		player.beta.challenge.tier_count[0] = 10;
		player.beta.debris_this_beta = pow10(5.0L);          // BC1 tier 1 wants 10^(4+1)
		player.beta.challenge.is_unlocked[0][0] = false;
		player.beta.time = pow10(9.0L);                      // an hour of game time at x1e6 speed
		player.beta.real_time = num(60.0L);
		player.try_unlock_bc(1, 1);
		expect_flag("a game clock far past 5 minutes does not close the window",
		            player.beta.challenge.is_unlocked[0][0], true);
		player.beta.challenge.is_unlocked[0][0] = false;
		player.beta.time = num(1.0L);                        // one second of game time...
		player.beta.real_time = num(301.0L);                 // ...but 301 real seconds
		player.try_unlock_bc(1, 1);
		expect_flag("301 real seconds closes the window even at game time 1s",
		            player.beta.challenge.is_unlocked[0][0], false);
		player.beta.challenge.is_unlocked[0][0] = false;
		player.beta.real_time = num(BC_TIME_LIMIT);          // the boundary itself is inside
		player.try_unlock_bc(1, 1);
		expect_flag("exactly BC_TIME_LIMIT real seconds still counts",
		            player.beta.challenge.is_unlocked[0][0], true);

		// [14d] BC7 uses the same wall-clock window for Cosmic Fragments.
		player.beta.unlocked_cosmology = true;
		player.beta.challenge.tier_count[6] = 10;
		player.beta.cosmology.fragment = pow10(5.0L);        // BC7 tier 1 wants 10^(5*1)
		player.beta.challenge.is_unlocked[6][0] = false;
		player.beta.time = pow10(9.0L);
		player.beta.real_time = num(60.0L);
		player.try_unlock_bc(7, 1);
		expect_flag("BC7 also ignores a stretched game clock",
		            player.beta.challenge.is_unlocked[6][0], true);
		player.beta.challenge.is_unlocked[6][0] = false;
		player.beta.time = num(1.0L);
		player.beta.real_time = num(301.0L);
		player.try_unlock_bc(7, 1);
		expect_flag("and BC7 closes at 301 real seconds",
		            player.beta.challenge.is_unlocked[6][0], false);

		// [14e] The accumulation itself: real_time advances by s, time by effective_s. Nothing
		// may reset the clocks mid-frame, so every autobuyer is off for this one tick.
		for (size_t i = 0; i < player.upgrade.size(); i++)
			player.upgrade[i].autobuyer.enabled = false;
		player.alpha.autobuyer = false;
		player.beta.autobuyer = false;
		player.alpha.aup_autobuy = false;
		player.alpha.aup_autouse = false;
		player.alpha.unlocked_simulator = false;
		player.flux_setting = 0.0L;
		player.tfu_level[0] = _ZERO;
		player.tfu_level[1] = _ZERO;
		_accel = _ONE;
		player.upgrade[82].level = _ONE;                     // BU7: game speed is x(TF+1)^0.5
		player.time_ampint.fragment = num(8.0L);             // -> x3
		const Number speed = player._get_game_speed();
		expect_close("the test really is running at x3 game speed", speed, num(3.0L));
		player.pre_alpha.time = _ZERO; player.pre_alpha.real_time = _ZERO;
		player.alpha.time = _ZERO; player.alpha.real_time = _ZERO;
		player.beta.time = _ZERO; player.beta.real_time = _ZERO;
		update(player, num(0.5L));
		expect_close("half a real second advances Prestige's real clock by 0.5",
		             player.pre_alpha.real_time, num(0.5L));
		expect_close("while its game clock advances by speed x 0.5",
		             player.pre_alpha.time, speed * num(0.5L));
		expect_close("Alpha's real clock also advances by 0.5", player.alpha.real_time, num(0.5L));
		expect_close("and Alpha's game clock by speed x 0.5", player.alpha.time, speed * num(0.5L));
		expect_close("Beta's real clock also advances by 0.5", player.beta.real_time, num(0.5L));
		expect_close("and Beta's game clock by speed x 0.5", player.beta.time, speed * num(0.5L));
		expect_lt("the real clock stays strictly behind the sped-up game clock",
		          player.beta.real_time, player.beta.time);

		// The same tick with Flux running: effective_s triples again, and per the standing rule
		// ("in any context, count Time Flux as part of the real time") the real clock triples
		// with it (TODO 11/8-4/#155). update() also banks Time Fragments, which move the game
		// speed, so the fragment count is pinned again and the expectation is taken from the
		// speed read before the tick.
		player.tfu_level[1] = num(2.0L);
		player.flux_setting = 2.0L;
		player.time_flux = 1000.0L;
		player.time_ampint.fragment = num(8.0L);
		const Number speed2 = player._get_game_speed();
		const Number flux_k = num(player._get_flux_level());
		expect_close("Flux is on for this tick", flux_k, num(2.0L));
		player.pre_alpha.time = _ZERO; player.pre_alpha.real_time = _ZERO;
		player.alpha.time = _ZERO; player.alpha.real_time = _ZERO;
		player.beta.time = _ZERO; player.beta.real_time = _ZERO;
		update(player, num(0.5L));
		expect_close("Flux counts into Prestige's real clock: 0.5 x (1+2)",
		             player.pre_alpha.real_time, num(0.5L) * (_ONE + flux_k));
		expect_close("but its game clock reads speed x 0.5 x (1+2)",
		             player.pre_alpha.time, speed2 * num(0.5L) * (_ONE + flux_k));
		expect_close("Flux counts into Beta's real clock too",
		             player.beta.real_time, num(0.5L) * (_ONE + flux_k));
		expect_close("but Beta's game clock reads the same sped-up span",
		             player.beta.time, speed2 * num(0.5L) * (_ONE + flux_k));

		// [14f] What the tracker prints: a clock while a clock means something, N2S past that.
		expect_flag("zero real seconds prints as a clock", _to_elapsed(_ZERO) == "0:00:00.000", true);
		expect_flag("3661.5 real seconds prints as 1:01:01.500",
		            _to_elapsed(num(3661.5L)) == "1:01:01.500", true);
		expect_flag("past a century of seconds it falls back to the number notation",
		            _to_elapsed(pow10(20.0L)) == N2S(pow10(20.0L)), true);
		expect_flag("a negative tracker is clamped to zero, never printed as a negative clock",
		            _to_elapsed(num(-5.0L)) == "0:00:00.000", true);

		_accel = keep_accel;
		player = backup;
	}	// ---- 16. self-test of the self-test ----

	// ---- 15. Batch N10: where a save is written, and where it is read from ----
	std::printf("[15] save paths: per-user directory first, program folder as the migration fallback\n");
	{
		// [15a] One directory owns the saves, and it is not the folder the .exe sits in.
		const std::string dir = plf::user_save_dir();
		expect_flag("the save directory ends in a separator",
		            !dir.empty() && (dir.back() == '/' || dir.back() == '\\'), true);
		const std::string slot = "plf_probe_slot.txt";
		const std::string primary = save_write_path(slot);
		const std::string beside_exe = plf::asset_path(slot);
		expect_flag("a bare save name is written under the per-user directory", primary == dir + slot, true);
		expect_flag("that directory is not the program folder", primary != beside_exe, true);

		// [15b] An absolute name is a caller's decision (export/import build one), so both
		// resolvers have to hand it back untouched or those two features break.
		expect_flag("a drive path is left alone", save_write_path("C:/plf/x.txt") == "C:/plf/x.txt", true);
		expect_flag("a UNC path is left alone",
		            save_write_path("\\\\plf\\share\\x.txt") == "\\\\plf\\share\\x.txt", true);
		expect_flag("a POSIX root is left alone", save_write_path("/plf/x.txt") == "/plf/x.txt", true);
		expect_flag("reads apply the same rule", save_read_path("/plf/x.txt") == "/plf/x.txt", true);
		expect_flag("an empty name is left alone", save_write_path("").empty() && save_read_path("").empty(), true);

		// [15c] Read precedence, with real files in the scratch directory: nothing anywhere,
		// then only the old copy, then both, then the old copy again.
		std::remove(primary.c_str());
		std::remove(beside_exe.c_str());
		expect_flag("with no save anywhere the read resolves to the per-user slot",
		            save_read_path(slot) == primary, true);
		{ std::ofstream f(beside_exe, std::ios::binary); f << "legacy"; }
		expect_flag("a save left beside the program is found when the per-user slot is empty",
		            save_read_path(slot) == beside_exe, true);
		{ std::ofstream f(primary, std::ios::binary); f << "primary"; }
		expect_flag("the per-user save loads first, ahead of the older copy",
		            save_read_path(slot) == primary, true);
		std::remove(primary.c_str());
		expect_flag("removing the per-user save falls back to the older copy again",
		            save_read_path(slot) == beside_exe, true);
		std::remove(beside_exe.c_str());

		// [15d] End to end: the real writer puts the file in the new place and nowhere else.
		const std::string keep_name = player.options[3].val_s;
		player.options[3].val_s = slot;
		save_game_state(player);
		expect_flag("save_game_state wrote the per-user slot", file_exists(primary), true);
		expect_flag("and left no save beside the program", !file_exists(beside_exe), true);
		player.options[3].val_s = keep_name;
		std::remove(primary.c_str());
		std::remove((primary + ".tmp").c_str());
		std::remove((primary + ".backup").c_str());
	}
	// ---- 16. the Magnitude discount on Amplifier and Intensifier prices (item 17) ----
	std::printf("[16] M9/M17: a broken threshold discounts its own column, one layer at a time\n");
	{
		const player_ backup = player;
		// A column only has a Magnitude to pay it down once the Break that opens it has happened:
		// Dimension d owns the extended slots up to 8*(1+d), so M9 needs one Break and M17 two.
		player.dim.s[0].dimension = _ZERO;
		expect_eq("the first ladder slot count is eight", num((long double)player._dim_slot_count(0)), num(8.0L));
		expect_eq("with no threshold broken nothing is discounted",
		          player._dim_cost_divisor(0, 0), _ONE);
		player.dim.s[0].dimension = ONE;
		expect_eq("one Break opens M9, but an untouched M9 still divides by 1",
		          player._dim_cost_divisor(0, 0), _ONE);
		expect_eq("and an untouched M10 leaves column 2 alone",
		          player._dim_cost_divisor(0, 1), _ONE);
		player.pre_alpha.amount[8] = num(1000.0L);    // M9
		expect_close("M9 at 1e3 discounts A1 and I1 by 1e3",
		             player._dim_cost_divisor(0, 0), num(1000.0L));
		expect_eq("M9 does not reach column 2", player._dim_cost_divisor(0, 1), _ONE);
		expect_eq("or the other kinds", player._dim_cost_divisor(1, 0), _ONE);
		player.pre_alpha.amount[16] = num(100.0L);    // M17, outside the opened range
		expect_close("while only one threshold is broken M17 is not yet in the trade",
		             player._dim_cost_divisor(0, 0), num(1000.0L));
		// Two Breaks: the same column now also answers to M17, and column 2 to M10 and M18.
		player.dim.s[0].dimension = num(2.0L);
		expect_close("a second Break multiplies the same column by M17 too",
		             player._dim_cost_divisor(0, 0), num(100000.0L));
		player.pre_alpha.amount[9] = num(10.0L);      // M10
		player.pre_alpha.amount[17] = num(20.0L);     // M18
		expect_close("column 2 pays M10 times M18", player._dim_cost_divisor(0, 1), num(200.0L));
		expect_eq("and a column whose Magnitudes are untouched pays full price",
		          player._dim_cost_divisor(0, 3), _ONE);

		// The discount has to reach the printed price exactly once, for the Amplifier and for the
		// Intensifier of that column, and for nothing else.
		for (int p = 0; p < 2; p++) {
			const int amp = player._dim_amp_id(0, p), inten = player._dim_int_id(0, p);
			const Number div = player._dim_cost_divisor(0, p);
			for (int lv = 0; lv <= 2; lv++) {
				const Number lvl = num((long double)lv);
				player.dim.s[0].dimension = _ZERO;
				const Number off_a = player._level_cost(amp, lvl);
				const Number off_i = player._level_cost(inten, lvl);
				player.dim.s[0].dimension = num(2.0L);
				const Number on_a = player._level_cost(amp, lvl);
				const Number on_i = player._level_cost(inten, lvl);
				char tag[64];
				std::snprintf(tag, sizeof tag, "A%d level %d price divided once", p + 1, lv);
				expect_close_log(tag, off_a, on_a * div);
				expect_displayable(tag, on_a);
				expect_lt(tag, _ZERO, on_a);
				std::snprintf(tag, sizeof tag, "I%d level %d price divided once", p + 9, lv);
				expect_close_log(tag, off_i, on_i * div);
			}
		}
		// An extended slot inherits its column's discount, but its price is read off that column and
		// then pushed by one Dimensional-constant group, so the only shape the ladder has to keep is
		// the ordinary one: every further level costs more, and every price still prints. (A group
		// shift left folded into the discount instead makes the next group cost less than one, which
		// is the failure the branch in _level_cost_raw() guards against.)
		for (int ex = 8; ex < 12; ex++) {
			const int amp = player._dim_amp_id(0, ex);
			std::vector<Number> ladder;
			for (int lv = 0; lv <= 3; lv++) ladder.push_back(player._level_cost(amp, num((long double)lv)));
			char tag[56];
			std::snprintf(tag, sizeof tag, "A%d price rises with its level", ex + 1);
			expect_increasing(tag, ladder);
			std::snprintf(tag, sizeof tag, "A%d price stays above zero", ex + 1);
			expect_lt(tag, _ZERO, ladder[0]);
			expect_displayable(tag, ladder[3]);
		}
		player = backup;
	}
	std::printf("[18] 11/15: the block interval, the reaching Intensifiers and the per-kind cost empower\n");
	{
		player_ backup = player;

		// A relative comparison on a long double reading: the factors below are small
		// multipliers, so the log-space helpers used for prices are coarser than needed.
		auto near_ = [](const char* what, const Number& got, long double want) {
			checks++;
			const long double g = got._to_long_double();
			const long double rel = (want == 0.0L) ? g : (g > want ? g - want : want - g) / want;
			if (!(std::isfinite(g) && rel <= 1e-6L)) {
				std::printf("  FAIL %-42s got %s want %.9g\n", what, N2S(got).c_str(), (double)want);
				failures++;
			}
		};
		auto ld_near_ = [](const char* what, long double got, long double want) {
			checks++;
			const long double rel = (want == 0.0L) ? got : (got > want ? got - want : want - got) / want;
			if (!(std::isfinite(got) && rel <= 1e-6L)) {
				std::printf("  FAIL %-42s got %.9g want %.9g\n", what, (double)got, (double)want);
				failures++;
			}
		};

		// Item 3: Blocks Upgrade 2 is back to -2% per level, so the interval is exactly
		// 60 * 0.98^n. The -5% variant that briefly replaced it has the same shape and the
		// wrong coefficient, which is what this pins down.
		for (int lv = 0; lv <= 12; lv += 4) {
			player.upgrade[BPU2].level = num((long double)lv);
			char tag[56];
			std::snprintf(tag, sizeof tag, "block interval at Upgrade 2 level %d", lv);
			near_(tag, player._get_block_interval(), 60.0L * std::pow(0.98L, (long double)lv));
		}
		player.upgrade[BPU2].level = _ZERO;
		const Number i0 = player._get_block_interval();
		player.upgrade[BPU2].level = num(30.0L);
		expect_lt("a bought Upgrade 2 shortens the interval", player._get_block_interval(), i0);
		expect_displayable("the interval still prints at Upgrade 2 level 30", player._get_block_interval());
		player.upgrade[BPU2].level = _ZERO;

		// Item 9: an extended Intensifier lifts the Final product by ^(1+0.005*lv) and reaches
		// down into its own column and the ones below it at 0.025 per level for every eight of
		// distance -- so at level 64 I17 gives M17/s ^2.6 and M9/s ^4.2, and I25 ^2.6/^4.2/^5.8.
		const Number lv64 = num(64.0L);
		near_("one eight of reach at level 64", player_::_dim_int_factor(lv64, 1), 2.6L);
		near_("two eights of reach at level 64", player_::_dim_int_factor(lv64, 2), 4.2L);
		near_("three eights of reach at level 64", player_::_dim_int_factor(lv64, 3), 5.8L);
		expect_eq("the base eight is left to the base Intensifiers",
		          player._dim_int_empower(0, 3, 4), _ONE);
		expect_eq("no Intensifier yet means no final-product empower", player._dim_final_empower(0), _ONE);

		player.dim.s[0].dimension = num(4.0L);            // 40 Matter slots: I17 and I25 exist
		expect_eq("Dimension 4 opens forty Matter slots",
		          num((long double)player._dim_slot_count(0)), num(40.0L));
		for (int x = 8; x < 40; x++) {
			player.level(player._dim_int_id(0, x)) = _ZERO;
			player.level(player._dim_amp_id(0, x)) = _ZERO;
		}
		const int i17 = player._dim_int_id(0, 16), i25 = player._dim_int_id(0, 24);
		player.level(i17) = lv64;
		near_("I17 lifts its own M17 column by ^2.6", player_::_dim_int_factor(lv64, 1), 2.6L);
		near_("I17 lifts the M9 column by ^4.2", player._dim_int_empower(0, 8, 9), 4.2L);
		expect_eq("I17 does not reach down from its own position",
		          player._dim_int_empower(0, 16, 17), _ONE);
		player.level(i25) = lv64;
		near_("I17 and I25 together lift M9", player._dim_int_empower(0, 8, 9), 4.2L * 5.8L);
		near_("I25 lifts the M17 column by ^4.2", player._dim_int_empower(0, 16, 17), 4.2L);
		expect_eq("nothing above I25 reaches the M25 column", player._dim_int_empower(0, 24, 25), _ONE);
		// Both of them at 64 feed the Final product: (1+0.005*64)^2.
		near_("the extended Intensifiers lift the Final product",
		      player._dim_final_empower(0), 1.32L * 1.32L);
		player.level(i17) = _ZERO;
		player.level(i25) = _ZERO;
		expect_eq("a level of zero empowers nothing", player._dim_int_empower(0, 8, 9), _ONE);
		expect_eq("a level of zero lifts no Final product", player._dim_final_empower(0), _ONE);

		// Item 7: each ladder answers to its own kind's Dimensional constant, but only once that
		// constant passes 1. tech_document.txt (12/1-12/4) item 78 turned the whole constant into 2^(DC^2 - DC), and
		// the Prestige-layer Upgrades still feel only the fourth root of that figure.
		const Number v0 = _dim_value_ld(2.0L), v1 = _dim_value_ld(1.5L), v2 = _dim_value_ld(2.5L);
		player._dim_set_value(0, v0);
		player._dim_set_value(1, v1);
		player._dim_set_value(2, v2);
		auto emp_ = [](long double dc) { return std::pow(2.0L, dc * dc - dc); };
		ld_near_("the Matter constant drives the Matter ladder", player._dim_cost_empower(0), emp_(2.0L));
		ld_near_("the Alpha constant drives the Alpha ladder", player._dim_cost_empower(40), emp_(1.5L));
		ld_near_("the Beta constant drives the Beta ladder", player._dim_cost_empower(58), emp_(2.5L));
		ld_near_("an extended Matter slot answers to the Matter constant",
		         player._dim_cost_empower(player._dim_amp_id(0, 9)), emp_(2.0L));
		ld_near_("an extended Alpha slot answers to the Alpha constant",
		         player._dim_cost_empower(player._dim_int_id(1, 9)), emp_(1.5L));
		ld_near_("PU1 takes the fourth root", player._dim_cost_empower(16), std::pow(emp_(2.0L), 0.25L));
		ld_near_("PU5 takes the fourth root", player._dim_cost_empower(PU5), std::pow(emp_(2.0L), 0.25L));
		ld_near_("PU7 takes the fourth root", player._dim_cost_empower(93), std::pow(emp_(2.0L), 0.25L));
		ld_near_("BAU1 answers to the Alpha constant to the fourth root",
		         player._dim_cost_empower(BAU1), std::pow(emp_(1.5L), 0.25L));
		ld_near_("BU7 answers to the Beta constant to the fourth root",
		         player._dim_cost_empower(BU7), std::pow(emp_(2.5L), 0.25L));
		// Answer 7: a constant is read back exactly while the tower still fits, and past the
		// point where it does not the DC is the finite ceiling DIM_DC_MAX rather than inf, so
		// the empower stays arithmetic and the status line prints a number.
		for(long double dc : {0.5L, 1.0L, 2.0L, 3.0L}) {
			ld_near_("a constant up to the third threshold round-trips", _dim_const_ld(_dim_value_ld(dc)), dc);
		}
		for(long double dc : {4.0L, 8.0L, 99.0L}) {
			const long double back = _dim_const_ld(_dim_value_ld(dc));
			ld_near_("a constant past the reach of a tower reads the ceiling", back, DIM_DC_MAX);
			expect_flag("and never infinity", std::isfinite(back), true);
		}
		player._dim_set_value(0, _dim_value_ld(0.5L));
		ld_near_("a constant below 1 empowers nothing", player._dim_cost_empower(0), 1.0L);
		player._dim_set_value(0, v0);

		// The empower itself, and the two exemptions: a price at or below one is left alone
		// and the Block Piece ladder never pays a Dimensional constant.
		near_("the empower raises a price to its constant", player._dim_empower_cost(num(2.0L), 4.0L), 16.0L);
		near_("a constant of 1 leaves a price alone", player._dim_empower_cost(num(2.0L), 1.0L), 2.0L);
		near_("a price of 1 is never empowered", player._dim_empower_cost(_ONE, 4.0L), 1.0L);
		expect_eq("a Block Piece upgrade is not empowered",
		          player._level_cost(BPU2, num(1.0L)), player._level_cost_raw(BPU2, num(1.0L)));
		player.dim.s[0].dimension = _ZERO;
		player._dim_set_value(0, _ONE);
		const Number a1_lo = player._level_cost(0, num(1.0L));
		player._dim_set_value(0, v0);
		const Number a1_hi = player._level_cost(0, num(1.0L));
		expect_lt("a bigger Matter constant makes A1 dearer", a1_lo, a1_hi);
		expect_displayable("the empowered A1 price prints", a1_hi);

		// Disruptors are bought with Matter, so they follow the Matter constant as well.
		player._dim_set_value(0, _ONE);
		const Number d_lo = player._get_disruptor_cost(_ZERO);
		player._dim_set_value(0, v0);
		const Number d_hi = player._get_disruptor_cost(_ZERO);
		expect_close_log("the Disruptor price follows the Matter constant",
		                 d_hi, d_lo.pow(num(4.0L)));   // item 78: the Matter empower at DC 2 is 2^(4-2)
		expect_displayable("the empowered Disruptor price prints", d_hi);

		// Item 2: Buy Max walks the whole opened Alpha ladder, not just AA1-AI8.
		player = backup;
		player.upgrade[BAU5].level = _ONE;
		player.dim.s[1].dimension = num(1.0L);            // one Alpha Break: AA9-AI16 are open
		player.alpha.score = pow10(1000000.0L);
		const int aa9 = player._dim_amp_id(1, 8), ai16 = player._dim_int_id(1, 15);
		expect_flag("AA9 is open at one Alpha Break", player._dim_ext_open(aa9), true);
		expect_flag("AI16 is open at one Alpha Break", player._dim_ext_open(ai16), true);
		player._try_upgrade_bulk_all();
		expect_lt("Buy Max buys past AA8 into AA9", _ZERO, player.level(aa9));
		expect_lt("Buy Max buys past AI8 into AI16", _ZERO, player.level(ai16));
			// Answer 6: the same button walks the Beta ladder once Beta is open, so BA9-BI16
			// are bought with Bm by the same click that fills the Alpha columns.
			player = backup;
			player.unlocked_beta = true;
			player.dim.s[2].dimension = num(1.0L);           // one Beta Break: BA9-BI16 are open
			player.beta.score = pow10(1000000.0L);
			const int ba9 = player._dim_amp_id(2, 8), bi16 = player._dim_int_id(2, 15);
			expect_flag("BA9 is open at one Beta Break", player._dim_ext_open(ba9), true);
			expect_flag("BI16 is open at one Beta Break", player._dim_ext_open(bi16), true);
			player._try_upgrade_bulk_all();
			expect_lt("Buy Max buys past BA8 into BA9", _ZERO, player.level(ba9));
			expect_lt("Buy Max buys past BI8 into BI16", _ZERO, player.level(bi16));
		player = backup;
	}
	std::printf("[19] 11/15: a tenth costs the curve read at its own level, the Cost shown\n");
	{
		player_ backup = player;
		// The reveal chain belongs to a playthrough; this section is only about pricing.
		player.pre_alpha.amp_revealed = 0xFF;
		player.story[0] = true;
		// Two values that ought to be the same price. Products run through logarithms here, so a
		// recomputed price lands about 1e-12 off the original, and a price past the long double
		// range has to be compared in log10 space instead of directly.
		auto same_price = [](const char* what, const Number& got, const Number& want) {
			checks++;
			long double rel;
			const long double g = got._to_long_double(), w = want._to_long_double();
			if(std::isfinite(g) && std::isfinite(w) && w > 0.0L) {
				rel = (g > w) ? (g - w) / w : (w - g) / w;
			} else {
				const long double lg = got.log(TEN)._to_long_double(), lw = want.log(TEN)._to_long_double();
				rel = (lg > lw) ? (lg - lw) : (lw - lg);
				if(!(rel >= 0.0L)) rel = 1.0L;   // inf - inf is not a match
			}
			if(!(rel <= 1e-9L)) {
				std::printf("  FAIL %-42s got %s want %s (rel %.3e)\n", what,
				            N2S(got).c_str(), N2S(want).c_str(), (double)rel);
				failures++;
			}
		};
		const int ids[] = {0, 3, 7, 8, 11, 15};
		for (const int id : ids) {
			// The Surge gate of tech_document.txt 4.3.2.3 sits in front of every base slot past A1,
			// so Buy 1 needs the slot surged. The tenth-steps are priced the same either way.
			player.upgrade[id].surged = true;
			for (int whole = 0; whole <= 1; whole++) {
				const Number at = num((long double)whole);
				char tag[80];
				// The quote _dim_cost_line puts on the card is the curve read at the level itself,
				// so a level of 1.2 pays its own price, not the price of level 1.
				player.level(id) = at;
				const Number shown = player._ai_cost_at(id, at);
				expect_displayable("the shown Cost prints", shown);
				same_price("the Cost is the curve at its level", shown, player._level_cost(id, at));
				const Number pool = shown * num(1000000.0L);
				// Buy 0.1 pays the whole quote -- the quote is a tenth's price -- and takes a tenth.
				player.pre_alpha.score = pool;
				player._try_upgrade_step(id, Number(0.1));
				std::snprintf(tag, sizeof tag, "id %d lvl %d: a tenth spends the Cost", id, whole);
				same_price(tag, pool - player.pre_alpha.score, shown);
				std::snprintf(tag, sizeof tag, "id %d lvl %d: and buys one tenth", id, whole);
				same_price(tag, player.level(id), at + Number(0.1));
				// Buy 1 is the same money as the ten tenths it walks, step by step up the curve.
				player.level(id) = at;
				player.pre_alpha.score = pool;
				player._try_upgrade(id);
				std::snprintf(tag, sizeof tag, "id %d lvl %d: Buy 1 buys one whole level", id, whole);
				same_price(tag, player.level(id), at + ONE);
				Number walk = _ZERO, lvl = at;
				for (int t = 0; t < 10; t++) {
					walk = walk + player._ai_cost_at(id, lvl);
					lvl = player._snap_10(lvl + Number(0.1));
				}
				std::snprintf(tag, sizeof tag, "id %d lvl %d: Buy 1 costs its ten tenths", id, whole);
				same_price(tag, pool - player.pre_alpha.score, walk);
				// A pool of exactly one quote buys exactly one tenth, which is all the quote is.
				player.level(id) = at;
				player.pre_alpha.score = shown;
				player._try_upgrade_to_int(id);
				std::snprintf(tag, sizeof tag, "id %d lvl %d: one Cost buys one tenth", id, whole);
				same_price(tag, player.level(id), at + Number(0.1));
				std::snprintf(tag, sizeof tag, "id %d lvl %d: and spends all of it", id, whole);
				expect_lt(tag, player.pre_alpha.score, shown / Number(1000000));
			}
		}
		// The curve moves with the fractional level, so the tenth after a tenth is not the same
		// price, and a part-filled bar is bought for the sum of the steps that are left.
		{
			const int id = 3;
			player.level(id) = _ZERO;
			const Number p0 = player._ai_cost_at(id, _ZERO);
			player.pre_alpha.score = p0 * Number(1000);
			player._try_upgrade_step(id, Number(0.1));
			expect_lt("the next tenth is priced higher", p0, player._ai_cost_at(id, player.level(id)));
			Number want = _ZERO;
			Number l = num(0.3L);
			for (int t = 0; t < 7; t++) {
				want = want + player._ai_cost_at(id, l);
				l = player._snap_10(l + Number(0.1));
			}
			player.level(id) = num(0.3L);
			const Number pool = want * num(1000000.0L);
			player.pre_alpha.score = pool;
			player._try_upgrade_to_int(id);
			same_price("the fill from 0.3 pays its seven steps", pool - player.pre_alpha.score, want);
			same_price("and the bar reaches 1.00", player.level(id), _ONE);
		}
		// The revamp of tech_document.txt 4.3.7 moved both markers: Ach. 8 is the A4 Surge record,
		// and the Aeromagnifiers open with Ach. 29, the 1e10 Matter quote of the Prestige section.
		player = backup;
		player.pre_alpha.score = pow10(10);
		player._try_unlock(8);
		expect_flag("Ach. 8 stays locked while A4 is unsurged", player._get_ach(8), false);
		expect_flag("and the Aeromagnifiers stay hidden before the first Prestige",
		            player._aeros_unlocked(), false);
		player.unlocked_prestige = true;
		player.upgrade[A4].surged = true;
		player._try_unlock(8);
		expect_flag("Ach. 8 is the A4 Surge record now", player._get_ach(8), true);
		player._try_unlock(29);
		expect_flag("Ach. 29 unlocks at 1e10 after the first Prestige", player._get_ach(29), true);
		expect_flag("and that is what opens the Aeromagnifiers", player._aeros_unlocked(), true);
		player = backup;
	}
	// -- 11/20 item 6 answers (2) and (3): BAU13's depth over the AP purse, and the three-layer
	// Block roll that pays Beta's one percent out of the shares of the other two.
	std::printf("[20] 11/20 answers 2/3: BAU13 depth over the purse, and the Block roll shares\n");
	{
		const Number keep_ap = player.alpha.point;
		const Number keep13 = player.upgrade[BAU13].level;
		const Number keep12 = player.upgrade[BAU12].level;
		const Number keep_sl = player.alpha.simulator.level;
		const bool keep_s12 = player.story[12];
		player.upgrade[BAU12].level = _ONE;
		player.upgrade[BAU13].level = _ONE;
		// An empty purse is no reduction at all; the ceiling is the whole of it.
		player.alpha.point = _ONE;
		expect_close_log("BAU13 with AP 1 reduces AIM by nothing", player._get_BAU13_effect(), Number(0));
		player.alpha.point = pow10(100);
		expect_close_log("BAU13 at AP 1e100 is 100 of the log10(inf) rungs", player._get_BAU13_effect(),
		                 num(100.0L) / inf.log(TEN));
		player.alpha.point = inf;
		expect_close_log("BAU13 at the AP ceiling is exactly 1", player._get_BAU13_effect(), _ONE);
		// The depth climbs with the purse and never passes 1: past 1 the AIM subtraction would
		// run the other way, and a non-positive AIM is the state the Dimension IM gate reads.
		Number prev_depth = Number(0);
		bool monotone = true, bounded = true;
		for (int e = 0; e <= 308; e += 4) {
			player.alpha.point = pow10((long double)e);
			const Number d = player._get_BAU13_effect();
			if (d < prev_depth) monotone = false;
			if (d > _ONE) bounded = false;
			prev_depth = d;
		}
		expect_flag("BAU13's depth never falls as AP rises", monotone, true);
		expect_flag("BAU13's depth never exceeds 1", bounded, true);
		player.alpha.point = inf;
		std::printf("     AIM at the deepest BAU13 reads %s\n", N2S(player._get_AIM()).c_str());
		expect_lt("AIM stays positive at the deepest BAU13", Number(0), player._get_AIM());
		// Answer (3): Beta pays a flat 1%, Alpha climbs from that same 1% to its 50% ceiling with
		// Simulation Level, and Matter takes whatever the other two leave.
		player.alpha.simulator.level = Number(0);
		expect_close_log("Alpha Block chance starts at the 1% floor", player._get_alpha_block_chance(),
		                 num(0.01L));
		player.alpha.simulator.level = Number(1000000);
		expect_le("Alpha Block chance is capped at its 50% ceiling", player._get_alpha_block_chance(),
		          num(0.5L));
		const Number a_hi = player._get_alpha_block_chance();
		player.alpha.simulator.level = Number(100);
		expect_lt("and it rises with Simulation Level", player._get_alpha_block_chance(), a_hi);
		player.story[12] = false;
		expect_flag("no Beta Blocks before Story 12", player._get_beta_block_chance() == Number(0), true);
		player.story[12] = true;
		expect_close_log("Beta Block chance is the flat 1%", player._get_beta_block_chance(), num(0.01L));
		bool share_ok = true;
		for (int e = 0; e <= 6; e++) {
			player.alpha.simulator.level = pow10((long double)e);
			const Number s = player._get_alpha_block_chance() + player._get_beta_block_chance();
			if (!(s < _ONE)) share_ok = false;
		}
		expect_flag("Alpha plus Beta never eat the whole roll", share_ok, true);
		player.alpha.point = keep_ap;
		player.upgrade[BAU13].level = keep13;
		player.upgrade[BAU12].level = keep12;
		player.alpha.simulator.level = keep_sl;
		player.story[12] = keep_s12;
	}
	{
		// (11/14) item 7, read against the real Number layer after the answers batch.
		std::printf("[21] 11/14 item 7 plus 11/22: pow_sum over the GIM range, and its remapped exponent\n");
		// 11/22 remaps s before the sum sees it: a positive s halves, a negative s doubles, then
		// one comes off, so exp_one ends up s/2 from above and 2s from below. The exponent -1
		// that used to sit on the harmonic endpoint now sits on a negative divisor, which the
		// floor answers as the neutral 1, and the harmonic branch is only reached by a positive
		// s small enough to vanish against the 1 taken off it. ln(n) + gamma is still the series.
		Number harm = _ZERO;
		for (int k = 1; k <= 1700; k++) harm = harm + _ONE / num((long double)k);
		expect_close_log("a vanishingly small positive s still reads the sum 1 + 1/2 + ... + 1/1700",
		                 num(1700.0L).pow_sum(num(1e-20L)), harm);
		Number harm10 = _ZERO;
		for (int k = 1; k <= 10; k++) harm10 = harm10 + _ONE / num((long double)k);
		expect_close_log("and the same over ten terms", num(10.0L).pow_sum(num(1e-20L)), harm10);
		expect_close_log("while the old exponent -1 falls past the divisor and floors to 1",
		                 num(1700.0L).pow_sum(num(-1.0L)), _ONE);
		// Normal play sits in the band the two input softcaps were tuned for: s = 3 halves to the
		// 1.5 the closed form raises the softcapped n to and divides by.
		const Number sh = _TEN.pow(3) * num(1.7L).pow(num(0.2L));
		expect_close_log("s = 3 reads the softcapped curve at the halved exponent",
		                 num(1700.0L).pow_sum(num(3.0L)), sh.pow(num(1.5L)) / num(1.5L));
		// Past the pivot the exponent ran away: the unbounded closed form read 6.27e9 at GIM -1000,
		// over the 8e8 the item names as the bound, and the GIM effect itself went complex past 11.
		bool within = true, real_ok = true;
		static const double gs[] = { -1000.0, -100.0, -20.0, -5.0, 0.0, 5.0, 9.5, 10.0, 10.5, 10.99, 11.0, 12.0, 20.0 };
		for (const double g : gs) {
			const Number e = player_::_gim_effect_of(num((long double)g));
			const Number ps = num(1700.0L).pow_sum(e - ONE);
			if (ps > num(8.0e8L)) within = false;
			const std::string es = N2S(e.log(TEN));
			if (!(e > _ZERO) || es.find_first_of('i') != std::string::npos) real_ok = false;
			std::printf("     GIM %10.2f   effect %14s   pow_sum(1700, effect-1) %14s\n",
			              g, N2S(e).c_str(), N2S(ps).c_str());
		}
		// 11/22 halves the positive side, so the exponent that used to reach the ceiling at 79
		// needs 100 to reach it now; the bound itself is unchanged.
		expect_close_log("pow_sum is ceilinged at the 8e8 the item names", num(1700.0L).pow_sum(num(100.0L)),
		                 num(8.0e8L));
		expect_flag("pow_sum never reads past the 8e8 the item names", within, true);
		expect_flag("and the GIM effect stays a real number past its pivot", real_ok, true);
	}
	{
		// (11/14) item 8, re-read for the answers batch against the position that was reported:
		// an Alpha-stage save -- 860 levels of A1-A8, PF 7.83, PIM -9.39, AIM +7.49, SL 12.79,
		// 1.04e3 matter, 192 AP, no Aeromagnifier, no AUP, no Beta. Every achievement is marked
		// completed, which used to be the worst case because it armed the whole Tiered/Elite ladder.
		std::printf("[22] 11/14 item 8: no Elite reward is paid at an Alpha-stage position\n");
		player.ach.resize(1000);
		static const int wired[] = {1,2,3,4,5,6,7,8,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,
		                            28,29,30,31,32,33,34,35,36,37,38,39,40,42,43,44,45,46,47,48,49,50,
		                            51,52,53,54,55,56,57,58,59,60};
		struct Pos { Number lv[8], pf, pim, aim, sl, sp, matter, ap, am, bcu4, pfu2, pfbest, particle;
		           bool tiers, beta; } keep;
		for (int i = 0; i < 8; i++) keep.lv[i] = player.level(i);
		keep.bcu4 = player.beta.cosmology.upgrade[A4].level; keep.pfu2 = player.level(PFU2);
		keep.pfbest = player.pre_alpha.fragment_best; keep.particle = player.condense.particle;
		keep.pf = player.PF; keep.pim = player.PIM; keep.aim = player.alpha.AIM;
		keep.sl = player.alpha.simulator.level; keep.sp = player.alpha.simulator.score;
		keep.matter = player.pre_alpha.score; keep.ap = player.alpha.point; keep.am = player.alpha.score;
		keep.tiers = player.unlocked_tiers; keep.beta = player.unlocked_beta;
		player.unlocked_tiers = true;
		player.unlocked_beta = false;
		for (int i = 0; i < 8; i++) player.level(i) = num(860.83101483L);
		for (int s = 16; s <= 21; s++) player.level(s) = _ZERO;              // PU1-PU4, Amp/Int Aero
		for (int s = 26; s <= 29; s++) player.level(s) = _ZERO;              // AUP1-AUP4
		for (int s = 30; s <= 39; s++) player.level(s) = _ZERO;              // BAU1-BAU10
		player.level(AA8) = _ONE; player.level(AAI) = _ZERO;
		player.PF = num(7.8341481601L);
		player.PIM = _ZERO - num(9.3883036471L);
		player.alpha.AIM = num(7.4879933925L);
		player.alpha.simulator.level = num(12.787536010L);
		player.alpha.simulator.score = _ZERO;
		for (int t = 1; t <= 100; t++) player.alpha.simulator.drops[t] = _ZERO;
		player.pre_alpha.score = num(1040.7746154L);
		player.alpha.point = num(192.28995227L);
		player.alpha.score = num(211.27529762L);
		player.beta.score = _ZERO; player.beta.debris = _ZERO; player.beta.energy = _ZERO;
		player.beta.cosmic_fragments = _ZERO;
		// The four inputs of the Amplifier effectiveness, all zero in that save: BCU4 is not yet
		// bought, PFU2 and the Prestige Fragments (PP2) are unspent and Condense is locked.
		player.beta.cosmology.upgrade[A4].level = _ZERO; player.level(PFU2) = _ZERO;
		player.pre_alpha.fragment_best = _ZERO; player.condense.particle = _ZERO;
		bool any_elite = false, any_tier = false;
		for (const int id : wired) {
			player.ach[id] = ach_();
			player.ach[id].completed = true;
			for (int frame = 0; frame < 200; frame++) player._try_unlock(id);
			if (player.ach[id].elite) any_elite = true;
			if (player.ach[id].tiers > _ZERO) any_tier = true;
		}
		// tech_document.txt (12/1-12/4) item 80 retired the Tiered/Elite ladder with the achievement revamp, so the answer
		// to "does an Elite reward land at an Alpha-stage position" is a flat no for every position:
		// gameplay never writes ach_.tiers or ach_.elite, whatever the save looks like. The two fields
		// are read here only to prove they stay where the constructor put them; the per-tier ladders
		// this section used to walk (Ach. 16 against PF, Ach. 21 against the BCU4 effectiveness) are
		// gone with the track that defined them.
		expect_flag("no achievement earns a tier at that position", any_tier, false);
		expect_flag("so no Elite reward is unlocked either", any_elite, false);
		for (int i = 0; i < 8; i++) player.level(i) = keep.lv[i];
		player.PF = keep.pf; player.PIM = keep.pim; player.alpha.AIM = keep.aim;
		player.alpha.simulator.level = keep.sl; player.alpha.simulator.score = keep.sp;
		player.pre_alpha.score = keep.matter; player.alpha.point = keep.ap; player.alpha.score = keep.am;
		player.unlocked_tiers = keep.tiers; player.unlocked_beta = keep.beta;
		player.beta.cosmology.upgrade[A4].level = keep.bcu4; player.level(PFU2) = keep.pfu2;
		player.pre_alpha.fragment_best = keep.pfbest; player.condense.particle = keep.particle;
		for (const int id : wired) player.ach[id] = ach_();
	}
	{
		const int before = failures;
		expect_eq("planted mismatch", _TEN, _ONE);
		if (failures != before + 1) {
			std::printf("FAIL: the planted mismatch was not detected -- the checks do not bite\n");
			return 1;
		}
		failures = before;
		std::printf("[17] self-test: a planted mismatch is reported, as it must be\n");
	}

	if (failures) {
		std::printf("FAIL [release-probe]: %d failed check(s) of %d\n", failures, checks);
		return 1;
	}
	std::printf("PASS [release-probe]: %d check(s) on the retuned formulas hold\n", checks);
	return 0;
}
