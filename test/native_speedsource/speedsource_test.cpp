/*
 * Host test for src/SpeedSource.{h,cpp} -- no hardware, no PlatformIO. Build and run from the
 * repository root:
 *
 *   g++ -std=c++17 -O2 -Wall -Isrc src/SpeedSource.cpp test/native_speedsource/speedsource_test.cpp -o /tmp/ss_test && /tmp/ss_test
 *
 * Exit code 0 = all checks passed. The GPS frames are fed the way TrailBridge sends them: one
 * fix per second with a few hundred ms of age, and without a new fix the 5-s heartbeat
 * repeating the last one with a growing age.
 */

#include "SpeedSource.h"

#include <cmath>
#include <cstdio>
#include <initializer_list>

using namespace SpeedSource;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("  FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static Fix fixKmh(float kmh, uint32_t ageMs = 300) {
	Fix f;
	f.valid = true;
	f.hasSpeed = true;
	f.speedCms = static_cast<uint32_t>(kmh / 0.036f + 0.5f);
	f.fixAgeMs = ageMs;
	f.hasAccuracy = true;
	f.accuracyMX10 = 50;		// 5 m
	return f;
}

// Rides `seconds` at `kmh` with 1-Hz fixes from `t` on; the wheel sends every second if
// `wheel`. Returns the distance GPS added; t is advanced.
static float ride(Selector& s, uint32_t& t, int seconds, float kmh, bool wheel, Event* lastEvent = nullptr) {
	float dist = 0;
	for (int i = 0; i < seconds; i++) {
		t += 1000;
		if (wheel) {
			Update w = s.wheelSample(t);
			if (lastEvent && w.event != Event::NONE) *lastEvent = w.event;
		}
		Update u = s.gps(t + 100, fixKmh(kmh));
		if (lastEvent && u.event != Event::NONE) *lastEvent = u.event;
		dist += u.distM;
	}
	return dist;
}

static void testWheelOkStaysWheel() {
	printf("wheel sends: stays on the wheel\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(true);
	float d = ride(s, t, 60, 25, true);
	CHECK(s.source() == Source::WHEEL, "source switched to GPS");
	CHECK(d == 0, "GPS added %.1f m", d);
}

static void testDisconnectedSwitches() {
	printf("wheel disconnected, moving: GPS takes over and counts the distance\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(false);
	Event ev = Event::NONE;
	float d = ride(s, t, 61, 18, false, &ev);
	CHECK(s.source() == Source::GPS, "not on GPS");
	CHECK(ev == Event::TO_GPS, "no TO_GPS event");
	// 18 km/h = 5 m/s; 61 fixes, the first one starts the count -> 60 s = 300 m
	CHECK(std::fabs(d - 300.0f) < 3.0f, "distance %.1f m, expected 300", d);
}

static void testSilentWheel() {
	printf("wheel connected but silent: GPS only after wheelSilentMs\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(true);
	ride(s, t, 10, 20, true);
	ride(s, t, 4, 20, false);
	CHECK(s.source() == Source::WHEEL, "switched after 4 s silence");
	ride(s, t, 2, 20, false);
	CHECK(s.source() == Source::GPS, "not switched after 6 s silence");
}

static void testStandstillDoesNotSwitch() {
	printf("wheel out, bike stands (GPS noise): no switch; in GPS mode noise reads 0\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(false);
	ride(s, t, 30, 1.5f, false);
	CHECK(s.source() == Source::WHEEL, "switched at 1.5 km/h");
	ride(s, t, 5, 7.0f, false);
	CHECK(s.source() == Source::WHEEL, "switched below enterKmh");
	ride(s, t, 2, 20, false);
	CHECK(s.source() == Source::GPS, "not switched at 20 km/h");
	t += 1000;
	Update u = s.gps(t, fixKmh(1.6f));
	CHECK(u.apply && u.kmh == 0.0f, "standstill noise not cut to 0 (%.2f)", u.kmh);
	CHECK(s.source() == Source::GPS, "standing still left GPS mode");
}

static void testSimulatedNeverSwitches() {
	printf("TrailBridge test ride (SIM_POSITION): never\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(false);
	for (int i = 0; i < 30; i++) {
		t += 1000;
		Fix f = fixKmh(25);
		f.simulatedPosition = true;
		s.gps(t, f);
	}
	CHECK(s.source() == Source::WHEEL, "switched on a simulated fix");
}

static void testUnusableFixes() {
	printf("stale, inaccurate, implausible fixes: not used\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(false);
	Fix stale = fixKmh(25, 4000);
	Fix vague = fixKmh(25);
	vague.accuracyMX10 = 500;
	Fix fast = fixKmh(150);
	Fix noSpeed = fixKmh(25);
	noSpeed.hasSpeed = false;
	CHECK(!s.usable(stale), "stale fix usable");
	CHECK(!s.usable(vague), "50-m fix usable");
	CHECK(!s.usable(fast), "150 km/h usable");
	CHECK(!s.usable(noSpeed), "fix without speed usable");
	for (const Fix& f : {stale, vague, fast, noSpeed}) {
		t += 1000;
		s.gps(t, f);
	}
	CHECK(s.source() == Source::WHEEL, "switched on an unusable fix");
}

static void testHeartbeatRepeatCountsOnce() {
	printf("heartbeat repeats of the same fix: no extra distance, no extra sample\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(false);
	ride(s, t, 3, 18, false);
	CHECK(s.source() == Source::GPS, "not on GPS");
	// Same fix sent again 1 s later (age grew by the same second): fix time unchanged
	t += 1000;
	Update u = s.gps(t + 100, fixKmh(18, 1300));
	CHECK(!u.apply && u.distM == 0, "repeat counted (apply %d, %.1f m)", u.apply, u.distM);
}

static void testGapNotBridged() {
	printf("gap between fixes longer than maxStepMs: not counted as distance\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(false);
	ride(s, t, 3, 18, false);
	t += 8000;		// tunnel (still < gpsLostMs)
	Update u = s.gps(t, fixKmh(18));
	CHECK(u.apply && u.distM == 0, "gap of 8 s counted: %.1f m", u.distM);
	CHECK(s.source() == Source::GPS, "left GPS mode within gpsLostMs");
}

static void testWheelBack() {
	printf("wheel back: only after regular notifications\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(false);
	ride(s, t, 5, 20, false);
	CHECK(s.source() == Source::GPS, "not on GPS");
	// sporadic: one notification every 4 s
	for (int i = 0; i < 4; i++) {
		ride(s, t, 3, 20, false);
		t += 1000;
		s.wheelSample(t);
	}
	CHECK(s.source() == Source::GPS, "sporadic notifications brought the wheel back");
	ride(s, t, 3, 20, false);		// the series below starts fresh
	Event ev = Event::NONE;
	ride(s, t, 2, 20, true, &ev);
	CHECK(s.source() == Source::GPS, "back after 2 notifications");
	ride(s, t, 1, 20, true, &ev);
	CHECK(s.source() == Source::WHEEL && ev == Event::WHEEL_BACK, "not back after 3 notifications");
	float d = ride(s, t, 10, 20, true);
	CHECK(d == 0, "GPS still adds distance on the wheel: %.1f m", d);
}

static void testGpsLost() {
	printf("GPS lost in GPS mode: back to the wheel after gpsLostMs, or at once on disconnect\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(false);
	ride(s, t, 5, 20, false);
	Update u;
	for (int i = 0; i < 2; i++) {		// heartbeats repeating the last fix, ages 5 s, 10 s
		t += 5000;
		u = s.gps(t, fixKmh(20, 5000 * (i + 1)));
	}
	CHECK(s.source() == Source::GPS && u.event == Event::NONE, "lost after 10 s");
	t += 1000;
	u = s.gps(t, fixKmh(20, 11000));
	CHECK(s.source() == Source::WHEEL && u.event == Event::GPS_LOST, "not lost after 11 s");

	Selector s2;
	t = 0;
	s2.wheelConnected(false);
	ride(s2, t, 5, 20, false);
	u = s2.gpsGone();
	CHECK(s2.source() == Source::WHEEL && u.event == Event::GPS_LOST, "gpsGone() did not end GPS mode");
	u = s2.gpsGone();
	CHECK(u.event == Event::NONE, "second gpsGone() reported again");
}

static void testFirstSwitchCountsLastSecond() {
	printf("switch counts the distance from the last fix before it\n");
	Selector s;
	uint32_t t = 0;
	s.wheelConnected(false);
	ride(s, t, 1, 5.0f, false);		// below enterKmh: tracked, not counted
	t += 1000;
	Update u = s.gps(t + 100, fixKmh(18));
	CHECK(u.event == Event::TO_GPS, "no switch");
	// trapezoid between 5 and 18 km/h over 1 s: (5 + 18) / 2 / 3.6 = 3.19 m (5 km/h is cut to 0 -> 2.5 m)
	CHECK(std::fabs(u.distM - 2.5f) < 0.1f, "switch distance %.2f m", u.distM);
}

int main() {
	testWheelOkStaysWheel();
	testDisconnectedSwitches();
	testSilentWheel();
	testStandstillDoesNotSwitch();
	testSimulatedNeverSwitches();
	testUnusableFixes();
	testHeartbeatRepeatCountsOnce();
	testGapNotBridged();
	testWheelBack();
	testGpsLost();
	testFirstSwitchCountsLastSecond();
	printf(failures ? "%d check(s) FAILED\n" : "all checks passed\n", failures);
	return failures ? 1 : 0;
}
