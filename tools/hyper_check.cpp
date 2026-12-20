// Console self-test for the hyper-operation tower the game defines in main.cpp:
//
//	a ^ b     == a.pow(b)
//	a ^~ b    == a.dilate(b)      (the requested a^^b -- see main.cpp:1712 for why)
//	a ^~~ b   == a.tetrate(b)     (the requested a^^^b)
//
// It includes main.cpp instead of linking against it because the operators, the
// NumHyper tag and N2S are all file-local, and it renames main.cpp's entry point
// so this file can own main(). Build it headless (no PLF_SDL2 -> PLF_GUI=0), the
// same half of main.cpp the Android/Windows GUI builds never compile:
//
//	g++ -std=c++20 -O1 -Iinclude -I. tools/hyper_check.cpp \
//	    src/platform/backend_stub.cpp src/i18n/*.cpp -o hyper_check
//
// The three ladder levels are not decoration: Beta Decay applies them by
// magnitude at main.cpp:5580, 5587 and 5594.
#define main plf_game_main_unused
#include "../main.cpp"
#undef main

#include <cstdio>

static int failures = 0;

static void expect_same(const char* what, const Number& got, const Number& want) {
	const bool ok = (got == want);
	std::printf("%-26s got %-16s want %-16s %s\n", what,
	            N2S(got).c_str(), N2S(want).c_str(), ok ? "OK" : "MISMATCH");
	if (!ok) failures++;
}

static void expect_less(const char* what, const Number& lo, const Number& hi) {
	const bool ok = (lo < hi);
	std::printf("%-26s %s < %s  %s\n", what, N2S(lo).c_str(), N2S(hi).c_str(),
	            ok ? "OK" : "MISMATCH");
	if (!ok) failures++;
}

static Number num(long double v) { return Number(_to_Real(v)); }

int main() {
	std::printf("=== tower operator self-test ===\n");

	const Number a = num(3.0L), b = num(4.0L);
	expect_same("a ^ b   == a.pow(b)",    a ^ b,   a.pow(b));
	expect_same("a ^~ b  == a.dilate(b)", a ^~ b,  a.dilate(b));
	expect_same("a ^~~ b == a.tetrate(b)", a ^~~ b, a.tetrate(b));

	// The right operand also accepts a plain Real (operator^(Number, Real)). A
	// bare floating literal stays ambiguous between that and the Number overload
	// -- both need one user-defined conversion -- so hand it a Real.
	const Real four = _to_Real(4.0L);
	expect_same("a ^ 4.0 (Real rhs)",   a ^ four, a.pow(num(4.0L)));

	// Each rung must outrun the one below it -- but only above the thresholds the
	// implementations document (main.cpp:1083 and 1090 return the operand
	// unchanged while it is too small to have that many log layers), which is the
	// "Beta Decay does nothing below 10" behaviour the ladder relies on.
	const Number small = _TEN, h = num(3.0L);
	expect_same("dilate is identity at a<=10",   small ^~ h,  small);
	expect_same("tetrate is identity at a<=ee10", small ^~~ h, small);

	const Number big = _TEN.pow(num(100.0L));   // 1e100: past both thresholds
	expect_less("10^100 ^ 3 < ^~ 3",   big ^ h,   big ^~ h);
	expect_less("10^100 ^~ 3 < ^~~ 3", big ^~ h,  big ^~~ h);

	// The heights Beta Decay actually reaches: matter past 10^(10^10), where the
	// dilate and tetrate rungs of the ladder start doing something.
	const Number huge = _TEN.pow(_TEN.pow(_TEN));   // 10^(10^10)
	expect_same("ee10 ^~ b == dilate",   huge ^~ b, huge.dilate(b));
	expect_same("ee10 ^~~ b == tetrate", huge ^~~ b, huge.tetrate(b));

	// Self-test of the self-test: a deliberately wrong pairing must be reported,
	// otherwise every line above could pass while comparing a method with itself.
	{
		const int before = failures;
		expect_same("planted mismatch", _TEN ^ h, _TEN.dilate(h));
		if (failures != before + 1) {
			std::printf("FAIL: the planted mismatch was not detected -- "
			            "the comparison does not bite\n");
			return 1;
		}
		failures = before;   // the planted line is expected to fail
		std::printf("self-test: a planted mismatch is reported, as it must be\n");
	}

	if (failures) {
		std::printf("FAIL [hyper]: %d operator/as-method mismatch(es)\n", failures);
		return 1;
	}
	std::printf("PASS [hyper]: ^, ^~ and ^~~ match pow, dilate and tetrate\n");
	return 0;
}
