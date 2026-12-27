/* Runs the real af.cpp against focus curves recorded on the phone. Build and run: see af-sim.sh */
#include <cstdio>
#include <random>
#include <sstream>
#include <vector>
#include <libcamera/control_ids.h>
#include "../libcamera/src/ipa/softisp/algorithms/algorithm.h"
#define private public
#include "../libcamera/src/ipa/softisp/algorithms/af.h"
#undef private
using namespace libcamera; using namespace libcamera::ipa::softisp;
/* fine value at 0, 93, 186 ... 1023, from af-app.log */
struct Scene { const char *name; double truth, light, noise; double v[12]; };
static const Scene scenes[] = {
 { "far (955)", 0, 2.4, .05, { .1215,.0791,.0721,.0624,.0570,.0526,.0481,.0399,.0342,.0288,.0247,.0213 } },
 { "far (121)", 0, 2.0, .05, { .1380,.1115,.0857,.0798,.0730,.0607,.0564,.0465,.0407,.0368,.0319,.0276 } },
 { "far-ish (1147)", 70, 1.0, .05, { .2207,.2323,.1875,.1718,.1536,.1413,.1185,.1083,.0945,.0855,.0744,.0703 } },
 { "middle (1632)", 360, 1.4, .05, { .0047,.0117,.0208,.0321,.0416,.0219,.0124,.0081,.0060,.0048,.0042,.0038 } },
 { "near (1253)", 770, .36, .05, { .0472,.0666,.0853,.1015,.1231,.1576,.2231,.2589,.3790,.3110,.2666,.1971 } },
 { "near (640)", 830, .4, .05, { .0405,.0558,.0652,.0869,.0978,.1299,.1794,.2092,.3152,.4146,.3256,.2715 } },
 { "closest (261)", 1023, .3, .05, { .0175,.0178,.0299,.0282,.0879,.1048,.1380,.1648,.2256,.2943,.3627,.4159 } },
 { "dark", 30, .001, .015, { 4.2,4.2,4.2,4.2,4.2,4.2,4.2,4.2,4.2,4.2,4.2,4.2 } },
};
static double at(const Scene &s, double p) { double x = p / 93; int i = std::min(int(x), 10); x -= i; return std::exp(std::log(s.v[i]) * (1 - x) + std::log(s.v[i + 1]) * x); }
int main()
{
	std::mt19937 rng(1); int bad = 0;
	auto run = [&](algorithms::Af &af, IPAContext &ctx, const Scene &s, double &lens, double &target, uint32_t &frame, int frames, double &locked, int &searches, double shake) {
		std::normal_distribution<double> n(0, s.noise * shake); int f0 = -1; locked = -1;
		for (int i = 0; i < frames; i++, frame++) {
			lens = lens + .94 * (target - lens) * (i || 1);
			SwIspStats st{}; double green = 40, f = at(s, lens) * std::exp(-std::abs(n(rng)));
			st.focusValid = true; st.focusCount = 40000; ctx.activeState.blc.level = 16;
			st.focusGreen = uint64_t((green + 16) * 2 * st.focusCount); st.focusFine = uint64_t(f * st.focusCount * green * green);
			st.focusCoarse = uint64_t(20 * std::sqrt(f) * .1 * st.focusCount * green * green);
			IPAFrameContext &fc = ctx.frameContexts.alloc(frame); fc.sensor.exposure = uint32_t(1e6 * green / s.light / 1000); fc.sensor.gain = 1;
			ControlList md(controls::controls); auto before = af.state_; af.process(ctx, frame, fc, &st, md);
			if (af.state_ == algorithms::Af::State::Coarse && before != af.state_) searches++;
			if (af.state_ == algorithms::Af::State::Settle && before != af.state_) f0 = i;
			if (af.state_ == algorithms::Af::State::Hold && locked < 0 && f0 >= 0) locked = f0;
			/* the command reaches the lens during the next frame: seen 25% there, 94% in the one after */
			static double pend = -1; if (pend >= 0) { target = pend; pend = -1; }
			if (ctx.activeState.lensPosition) { pend = *ctx.activeState.lensPosition; ctx.activeState.lensPosition.reset(); }
		}
	};
	for (double shake : { 0.3, 1.0, 2.5 }) for (const Scene &s : scenes) {
		double sumErr = 0, worst = 0, t = 0; int searches = 0; const int runs = 40; double loss = 0;
		for (int r = 0; r < runs; r++) {
			IPAContext ctx(16); algorithms::Af af; af.min_ = 0; af.max_ = 1023; af.rest_ = 30; ctx.activeState = {}; IPAConfigInfo ci; af.configure(ctx, ci);
			double lens = 30, target = 30, locked; uint32_t frame = 0; run(af, ctx, s, lens, target, frame, 200, locked, searches, shake);
			double e = std::abs(lens - s.truth); sumErr += e; worst = std::max(worst, e); t += locked; loss = std::max(loss, 1 - at(s, lens) / at(s, s.truth));
		}
		printf("shake %.1f %-16s wanted %4.0f: off by %3.0f on average, %3.0f at worst (sharpness lost %2.0f%%), found after %.2f s, %.2f searches in 6.6 s\n", shake, s.name, s.truth, sumErr / runs, worst, loss * 100, t / runs / 30, searches / double(runs));
		if (loss > .3) bad++;
	}
	/* turn from far to near to middle to far without restarting */
	IPAContext ctx(16); algorithms::Af af; af.min_ = 0; af.max_ = 1023; af.rest_ = 30; ctx.activeState = {}; IPAConfigInfo ci; af.configure(ctx, ci); double lens = 30, target = 30, locked; uint32_t frame = 0; int searches = 0;
	for (int i : { 0, 5, 3, 1, 6, 7, 4 }) { int before = searches; run(af, ctx, scenes[i], lens, target, frame, 150, locked, searches, 1); printf("turned to %-16s lens %4.0f, wanted %4.0f, after %.1f s, %d searches\n", scenes[i].name, lens, scenes[i].truth, locked / 30, searches - before); if (std::abs(lens - scenes[i].truth) > 150) bad++; }
	printf("%d problems\n", bad); return bad;
}
