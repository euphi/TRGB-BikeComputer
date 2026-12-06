/*
 * SpeedSource.h -- which speed does the bike computer use: the wheel sensor's or the GPS speed
 * TrailBridge sends (GPS-Positions-Service, SPEED_CMS)? Pure logic, no Arduino: host test
 * test/native_speedsource/speedsource_test.cpp.
 *
 * The wheel sensor is the reference. GPS takes over only when the wheel sensor is out --
 * disconnected, or connected but silent (empty battery: ride 2026-12-06) -- while GPS says the
 * bike really moves. The display shows the GPS speed in orange then (UIFacade), the counters go
 * on with the distance integrated from the GPS speed, and the data log marks those records
 * (LogRec::LOG_SPEED_GPS).
 *
 * Back to the wheel only once it sends regularly again (a few notifications in a row), so a
 * sensor dying slowly does not flap between the two. While GPS carries the distance the wheel's
 * revolutions don't count (Distance rebases on them), so nothing is counted twice.
 *
 * Fix rate (TrailBridge): ~1 Hz while the phone gets fixes; without a new fix the 5-s heartbeat
 * repeats the last one with a growing FIX_AGE_MS. SPEED_CMS is the raw Doppler speed of the
 * chip, 0..0.5 m/s noise at a standstill. TrailBridge test rides (SIM_POSITION) carry no real
 * GPS speed and never switch.
 */
#pragma once

#include <cmath>
#include <cstdint>

namespace SpeedSource {

struct Config {
	uint32_t wheelSilentMs = 5000;		// wheel counts as out after this long without a notification ...
	float enterKmh = 8.0f;				// ... while GPS says at least this
	uint8_t wheelBackSamples = 3;		// notifications in a row that bring the wheel back ...
	uint32_t wheelBackGapMs = 2500;		// ... none further apart than this
	float minKmh = 5.4f;				// GPS speed below 1.5 m/s is standstill noise -> 0
	float maxKmh = 100.0f;				// above: implausible, the fix is not used
	uint32_t maxFixAgeMs = 3000;		// older fix: not usable
	uint16_t maxAccuracyMX10 = 300;		// fix less accurate than 30 m: not usable
	uint32_t maxStepMs = 3000;			// longest gap between two fixes that still counts as distance
	uint32_t gpsLostMs = 10000;			// in GPS mode: no usable fix for this long -> back, speed unknown
	uint32_t sameFixMs = 200;			// fix times closer than this are the same fix (heartbeat repeat)
};

// What the GPS frame says (SGpsFix, reduced to what matters here).
struct Fix {
	bool valid = false;
	bool hasSpeed = false;
	uint32_t speedCms = 0;
	uint32_t fixAgeMs = 0;
	bool hasAccuracy = false;
	uint16_t accuracyMX10 = 0;
	bool simulatedPosition = false;		// GPS_SIM_POSITION: a TrailBridge test ride
};

enum class Source : uint8_t {WHEEL, GPS};

enum class Event : uint8_t {
	NONE,
	TO_GPS,			// wheel is out, GPS takes over (kmh is valid)
	WHEEL_BACK,		// wheel sends again, its samples take over from here
	GPS_LOST,		// in GPS mode, but no usable fix for gpsLostMs: back to WHEEL, speed unknown
};

struct Update {
	Event event = Event::NONE;
	bool apply = false;		// GPS mode: feed kmh into the statistics (one per new fix)
	float kmh = NAN;
	float distM = 0;		// GPS mode: distance since the previous fix, add it to the counters
};

class Selector {
public:
	explicit Selector(const Config& c = Config()) : cfg(c) {}

	// Any notification of the speed sensor (also one with no new revolution).
	Update wheelSample(uint32_t nowMs);
	// Speed sensor (dis)connected.
	void wheelConnected(bool connected);
	// Every GPS frame (POSITION_UPDATE, POSITION_NONE, heartbeat repeats).
	Update gps(uint32_t nowMs, const Fix& fix);
	// TrailBridge disconnected.
	Update gpsGone();

	Source source() const {return src;}
	bool usable(const Fix& f) const;
	// km/h of a usable fix, standstill noise cut to 0
	float kmhOf(const Fix& f) const;
	const Config& config() const {return cfg;}

private:
	Config cfg;
	Source src = Source::WHEEL;
	bool wheelConn = false;
	bool wheelSeen = false;
	uint32_t lastWheelMs = 0;
	uint8_t wheelStreak = 0;
	uint32_t lastUsableMs = 0;
	bool havePrev = false;			// prevFixAtMs/prevKmh hold the last usable fix
	uint32_t prevFixAtMs = 0;		// when that fix was taken (receive time - its age)
	float prevKmh = 0;
};

}  // namespace SpeedSource
