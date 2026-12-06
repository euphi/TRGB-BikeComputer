/*
 * SpeedSource.cpp -- see SpeedSource.h.
 */
#include "SpeedSource.h"

namespace SpeedSource {

bool Selector::usable(const Fix& f) const {
	if (!f.valid || !f.hasSpeed || f.simulatedPosition) return false;
	if (f.fixAgeMs > cfg.maxFixAgeMs) return false;
	if (f.hasAccuracy && f.accuracyMX10 > cfg.maxAccuracyMX10) return false;
	return f.speedCms * 0.036f <= cfg.maxKmh;
}

float Selector::kmhOf(const Fix& f) const {
	const float kmh = f.speedCms * 0.036f;
	return kmh < cfg.minKmh ? 0.0f : kmh;
}

void Selector::wheelConnected(bool connected) {
	wheelConn = connected;
	if (!connected) wheelStreak = 0;
}

Update Selector::wheelSample(uint32_t nowMs) {
	Update u;
	wheelStreak = (wheelSeen && nowMs - lastWheelMs <= cfg.wheelBackGapMs && wheelStreak < 255) ? wheelStreak + 1 : 1;
	wheelSeen = true;
	wheelConn = true;		// a notification means connected, whatever the connect callback said
	lastWheelMs = nowMs;
	if (src == Source::GPS && wheelStreak >= cfg.wheelBackSamples) {
		src = Source::WHEEL;
		u.event = Event::WHEEL_BACK;
	}
	return u;
}

Update Selector::gps(uint32_t nowMs, const Fix& fix) {
	Update u;
	const bool ok = usable(fix);
	const uint32_t fixAt = nowMs - fix.fixAgeMs;
	const bool newFix = ok && (!havePrev || static_cast<int32_t>(fixAt - prevFixAtMs) > static_cast<int32_t>(cfg.sameFixMs));
	const float kmh = ok ? kmhOf(fix) : NAN;

	if (src == Source::WHEEL) {
		const bool wheelOut = !wheelConn || !wheelSeen || nowMs - lastWheelMs > cfg.wheelSilentMs;
		if (ok && wheelOut && kmh >= cfg.enterKmh) {
			src = Source::GPS;
			u.event = Event::TO_GPS;
			lastUsableMs = nowMs;
			// The distance from the previous fix on counts too -- the wheel did not count it.
			if (havePrev && newFix) {
				const uint32_t dt = fixAt - prevFixAtMs;
				if (dt <= cfg.maxStepMs) u.distM = (prevKmh + kmh) / 2.0f / 3.6f * dt / 1000.0f;
			}
			prevFixAtMs = fixAt;
			prevKmh = kmh;
			havePrev = true;
			u.apply = true;
			u.kmh = kmh;
		} else if (newFix) {
			prevFixAtMs = fixAt;		// kept up to date, so the switch can count from the last fix
			prevKmh = kmh;
			havePrev = true;
		}
		return u;
	}

	// GPS mode
	if (ok) {
		lastUsableMs = nowMs;
		if (newFix) {
			if (havePrev) {
				const uint32_t dt = fixAt - prevFixAtMs;
				if (dt <= cfg.maxStepMs) u.distM = (prevKmh + kmh) / 2.0f / 3.6f * dt / 1000.0f;
			}
			prevFixAtMs = fixAt;
			prevKmh = kmh;
			havePrev = true;
			u.apply = true;
			u.kmh = kmh;
		}
	} else if (nowMs - lastUsableMs > cfg.gpsLostMs) {
		src = Source::WHEEL;
		u.event = Event::GPS_LOST;
		havePrev = false;
	}
	return u;
}

Update Selector::gpsGone() {
	Update u;
	havePrev = false;
	if (src == Source::GPS) {
		src = Source::WHEEL;
		u.event = Event::GPS_LOST;
	}
	return u;
}

}  // namespace SpeedSource
