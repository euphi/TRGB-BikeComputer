/*
 * UIFacade.cpp
 *
 *  Created on: 03.03.2023
 *      Author: ian
 */

#include <UIFacade.h>
#include "Singletons.h"
#include "BikeNavProtocol.h"


// Screens




#include "ui/ui.h"  // FL main and chart screen
#include "ui/ui_custFunc.h"

// EEZ Studio-generated "RimRidge" main screen (feature/rimridge-ui-design).
// Project lives at EEZStudio/TRGB-BikeComputer.eez-project, destinationFolder
// ../src/ui_eez (deliberately NOT ../src/ui, so an EEZ Studio re-export never
// overwrites the still-present SquareLine-generated screens below). RimRidge
// is now the permanent main screen, so this include is no longer optional -
// hand-written wiring lives in RimRidgeCustFunc.cpp/.h (kept outside
// src/ui_eez/ since that whole directory gets replaced on every EEZ export).
#include "ui_eez/screens.h"
#include "ui_eez/ui.h"
#include "ui_eez/images.h"
#include "ui/RimRidgeCustFunc.h"
#include "ui/RimRidgeNavCustFunc.h"
#include "ui/RimRidgeRQCustFunc.h"
#include "ui/RimRidgeSettingsCustFunc.h"
#include "ui/RimRidgeAltCustFunc.h"
#include "ui/RimRidgeDevCustFunc.h"
#include "ui/RimRidgeClimbCustFunc.h"
#include "ui/RimRidgeRouteCustFunc.h"
#include "ui/RimRidgeWifiCustFunc.h"
#include "UiDebug.h"

static_assert(UIFacade::WIFI_UI_OFF == RRSET_WIFI_OFF && UIFacade::WIFI_UI_CONNECTING == RRSET_WIFI_CONNECTING
		&& UIFacade::WIFI_UI_ONLINE == RRSET_WIFI_ONLINE && UIFacade::WIFI_UI_AP == RRSET_WIFI_AP, "WifiUiState and RRSET_WIFI_* must match");

#include <DateTime.h>

void startTaskUiUpdate(void*) {
	ui.updateHandler();
}

UIFacade::UIFacade() {
    xUpdateFast = xSemaphoreCreateBinary();
	xUpdateSlow = xSemaphoreCreateBinary();
	xUIDrawMutex = xSemaphoreCreateMutex();
}

bool UIFacade::isDrawTask() {
	if (!uiTaskHandle) return false;
	TaskHandle_t currentTaskHandle = xTaskGetCurrentTaskHandle();
//	uint32_t taskID = uxTaskGetTaskNumber(currentTaskHandle);
//	uint32_t drawTaskID = uxTaskGetTaskNumber(uiTaskHandle);
//	return taskID == drawTaskID;
	return currentTaskHandle == uiTaskHandle;
}

void UIFacade::initDisplay() {
	// Init LVGL

	// 1. Default theme/font etc.
    lv_disp_t * dispp = lv_disp_get_default();
    lv_theme_t * theme = lv_theme_default_init(dispp, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_RED), true, LV_FONT_DEFAULT);
    lv_disp_set_theme(dispp, theme);

    // 2. Init all screens


    // .. add init of new screens here

    create_screen_rim_ridge();
    ui_RimRidgeUpdateNav(nullptr, 0, NAV_MANEUVER_NONE, 0); // start on the "no nav" icon, not rr_ic_turn's EEZ-authored default placeholder
    ui_RimRidgeUpdateLanes(nullptr, 0); // rr_lane_row starts visible in the EEZ canvas - hide it and confirm rr_nav_pill is at rest
    ui_RimRidgeInitBattery(); // touch area of the battery/WLAN icons, and the icon's discharging state (canvas shows fill and bolt at once)
    create_screen_rim_ridge_nav();
    ui_RimRidgeNavUpdateNav(0, NAV_MANEUVER_NONE, 0, "", NAV_MANEUVER_NONE, 0); // same "no nav" boot fixup as rr_ic_turn above - otherwise this screen keeps showing its EEZ-authored example maneuver/street/distance until the first real update
    ui_RimRidgeNavUpdateLanes(nullptr, 0); // rrnav_lane_row starts visible in the EEZ canvas - hide it
    create_screen_rim_ridge_rq();
    ui_RimRidgeRQUpdateNav(0, NAV_MANEUVER_NONE, 0); // same "no nav" boot fixup as rr_ic_turn above
    ui_RimRidgeRQInitLabelControls();
    ui_RimRidgeRQUpdateLabel(0, 0, false); // nothing labeled/capturing yet - normalize away the JSON's static "Schotter/3 selected" example content
    ui_RimRidgeRQInitNavLink(); // rq_nav_pill tap -> showNavScreen(), same target as rr_nav_pill's GoToNav action, but wired in C (see RimRidgeRQCustFunc.cpp)
    create_screen_rim_ridge_settings();
    create_screen_rim_ridge_settings_wifi();
    create_screen_rim_ridge_settings_imu();
    create_screen_rim_ridge_settings_alt();
    create_screen_rim_ridge_settings_num();
    create_screen_rim_ridge_settings_dev();
    ui_RimRidgeDevInit(); // FL row only in the FL build
    ui_RimRidgeAltInit(); // number entry keyboard and handler, preset labels
    ui_RimRidgeSettingsInit(); // build string, calibration status, restart/deep-sleep timer
    create_screen_rim_ridge_climb();
    ui_RimRidgeClimbInit(); // profile draw callback, "no climb" instead of the canvas' example values
    create_screen_rim_ridge_wifi();
    create_screen_rim_ridge_wifi_pw();
    ui_RimRidgeWifiInit(); // keyboard layout, row styles, list refresh timer
    create_screen_rim_ridge_route();
    ui_RimRidgeRouteInit(); // "no route" instead of the canvas' example texts, refresh timer
    UiDebug::setup(); // /debug/ui/*: screenshot and synthetic touch for testing screens remotely

    // 3. set main screen
    // RimRidge is now the permanent main/boot screen (2026-09-18).
    // MainNoFL/SNavi/SOTA/SWLAN were disabled-not-deleted then, and fully
    // removed 2026-09-26 once nothing outside their own folders referenced
    // them any more (see memory ui-tooling-eez-studio-migration). The old
    // Settings and Chart screens followed 2026-09-27.
    ui_MainScreen = objects.rim_ridge;


    // init data model
#ifdef BC_FL_SUPPORT
    uifl.init();		// FL data model
#endif

    // 4. Load initial screen
    lv_disp_load_scr(ui_MainScreen);

    // WifiWebserver started before the UI - show what it reported so far.
    if (xSemaphoreTake(xUIDrawMutex, portMAX_DELAY) == pdTRUE) {
    	displayReady = true;
    	applyWifiState();
    	xSemaphoreGive(xUIDrawMutex);
    }

    // 5. Start fast update Thread
    xTaskCreate(startTaskUiUpdate, "UI Task", 4096, NULL, 20, &uiTaskHandle);	// High priority task for smooth display updates

    // 6. Start Update ticker
    dataTicker.attach_ms(1000, +[](UIFacade* thisInstance) {thisInstance->updateData();}, this);
}


// ---------------- Internal (private) ticker handlers (automatic update) ----------------

// data updater
void UIFacade::updateData() {
	xSemaphoreGive(xUpdateSlow);
}

// Internal task handler

/* updateHandler(): Update and Redraw Screens
 *
 * lvgl is not thread-safe, so semaphores and mutexes must be used here.
 *
 * There are 3 different update mechanism;
 *
 * "fast" - signaled by binary semaphore xUpdateFast
 * 		   - this redraws all quickly changing data like speed, cadence, heart rate
 *
 * "slow"  - signaled by binary semaphore xUpdateSlow.
 *         - it isn't that slow: a timer is used to give the semaphore every 250ms (4 Hz)
 *         - here, data that slowly changes is polled from data model. (`Statistics stats`)
 *
 * The mechanism for fast and slow is the same. The difference is that "slow" is allowed to take more time, because it is
 * handled AFTER the scheduled draw updated and the next scheduled draw is calculated accounting the time needed for slow update.
 *
 * The fast update mechanism is handled directly before the draw and thus delays drawing the UI.
 *
 * "direct" - data that is rarely updated may directly update lvgl objects. This MUST not be done during refresh, so a mutex (xUIDrawMutex) is used to protect refresh.
 *          - this may block refreshing and thus may lead to less smooth display animations or even some flickering. So use only for rarely updated labels (like IP adress).
 *
 * "unprotected direct" - if an update changes only values at a fixed adress, it is not necessary to protect it with a mutex. This is the case for array
 */
void UIFacade::updateHandler() {
	static unsigned long next_millis = 0;
	while (true) {
		int32_t next_ms = 20; // wait 20ms if Mutex can't be taken within 100ms (this should never happen)
		if (xSemaphoreTake(xUIDrawMutex, static_cast<TickType_t>(100 / portTICK_PERIOD_MS)) == pdTRUE) {
			// Fast update - use this only for data that should be shown with no (further) delay.
			// Under xUIDrawMutex like every other LVGL call: this block used to run before the
			// mutex was taken, and then raced with the tasks that draw under it (BLE: nav frames,
			// esp_timer: state icon). Two tasks adding an invalid area at the same moment leave a
			// mixed-up one behind (y2 < y1), on which LVGL's refresh loops for ever -- "lcd_panel:
			// start position must be smaller than end position" in an endless stream, then the
			// task watchdog (core dump 2026-10-02 00:22, TrailBridge test ride: nav frame and
			// simulated speed both once a second).
			if (xSemaphoreTake(xUpdateFast, static_cast<TickType_t>(0) ) == pdTRUE) {		// Semaphore is used for message "please update" only. So there is no reason to wait.
				if (speedGps != speedGpsShown) {
					speedGpsShown = speedGps;
					ui_RimRidgeSetSpeedFromGps(speedGpsShown);
				}
				ui_RimRidgeUpdateSpeed(speed);
				ui_RimRidgeUpdateCadence(cad);
				ui_RimRidgeUpdateHR(hr);
				ui_RimRidgeUpdateGrad(grad, height);
				// RimRidgeNav shows the same speed/gradient/HR as RimRidge -
				// fan out from the same data here rather than duplicating the
				// NaN/formatting logic in a second call site.
				ui_RimRidgeNavUpdateSpeed(speed);
				ui_RimRidgeNavUpdateGrad(grad);
				ui_RimRidgeNavUpdateHR(hr);
				// RimRidgeRQ shows the same speed/HR too (no gradient widget there).
				ui_RimRidgeRQUpdateSpeed(speed);
				ui_RimRidgeRQUpdateHR(hr);
				// ... and RimRidgeClimb speed, HR and the measured gradient.
				ui_RimRidgeClimbUpdateSpeed(speed);
				ui_RimRidgeClimbUpdateHR(hr);
				ui_RimRidgeClimbUpdateGrad(grad);
			}
			next_ms = lv_timer_handler();	// --> call lvgl main loop
			xSemaphoreGive(xUIDrawMutex);
		} else {
			//TaskHandle_t t = xSemaphoreGetMutexHolder(xUIDrawMutex);
			bclog.log(BCLogger::Log_Error, BCLogger::TAG_UI, "!!!!! UI draw task blocked !!!!!");
			printf("%d: !!!!! UI draw task blocked !!!!!", millis());
		}

		unsigned long mil_start = millis();
		// Slow update is used for more expensive updates
		if (xSemaphoreTake(xUpdateSlow, static_cast<TickType_t>(0) ) == pdTRUE) {		// Semaphore is used for message "please update" only. So there is no reason to wait.
			// LVGL calls: under the mutex, see the fast update above
			if (xSemaphoreTake(xUIDrawMutex, 50 / portTICK_PERIOD_MS) == pdTRUE) {
				updateStats();
				updateIntBatteryInt();
				xSemaphoreGive(xUIDrawMutex);
			} else {
				xSemaphoreGive(xUpdateSlow);	// next round
			}
		}
		if (millis() > next_millis) {
			timeval tv;
			gettimeofday(&tv, NULL);
			updateClock(tv.tv_sec);
			next_millis = millis() + (1005 - ( (tv.tv_usec / 1000) % 1000) ) ;		// Update clock only 5ms after full second
			//TRACE:printf("millis: %d\tclock:%d - %d -> %d\n", millis(), tv.tv_sec, tv.tv_usec, next_millis);
#ifdef BC_FL_SUPPORT
			uifl.redraw();	//Redraw FL screens
#endif

			// 1Hz fallback for evaluateNaviAutoSwitch()'s delayed switch-
			// back timer - updateNavi()/updateNaviDist() also call it, but
			// neither fires on its own (e.g. stopped at a light, no wheel
			// revs and no fresh BLE frame), so the pending 3s check could
			// otherwise sit armed indefinitely.
			//
			// Deliberately NOT the isDrawTask() bypass used elsewhere in
			// this file: that bypass is only correct for code running
			// SYNCHRONOUSLY NESTED inside lv_timer_handler() above, i.e.
			// while THIS function's own mutex block already holds
			// xUIDrawMutex. By this point in the loop that block has
			// already released it - isDrawTask() would still (correctly,
			// but misleadingly) say "yes this is the draw task", making
			// the bypass skip locking even though nothing is held here.
			// Found 2026-09-20: this was silently racing against the BLE
			// task's own properly-locked updateNavi()/updateNaviDist()
			// calls, a very plausible cause of the auto-switch state
			// machine being reported unreliable. A plain blocking take is
			// both correct and safe here (nothing to self-deadlock against).
			if (xSemaphoreTake(xUIDrawMutex, 50 / portTICK_PERIOD_MS) == pdTRUE) {
				evaluateNaviAutoSwitch();
				updateClimb();
				// Calibration progress/result, height - only while a settings screen is shown.
				ui_RimRidgeSettingsTick();
				xSemaphoreGive(xUIDrawMutex);
			}
		}
		next_ms -= (millis() - mil_start);
		// Never 0: vTaskDelay(0) only yields to tasks of equal or higher priority, so with
		// LVGL busy (lv_timer_handler() returning 0 while rendering can't keep up) this
		// priority-20 task starved IDLE0 until the task watchdog rebooted the device --
		// core dump 2026-09-27 13:46, right after a burst of BLE reconnect UI updates.
		if (next_ms < 2) next_ms = 2;
		if (next_ms > 100) next_ms = 100; // minimum refresh rate 10Hz
		vTaskDelay(next_ms / portTICK_PERIOD_MS);
	}
}


// ---------------- Internal (private) data updater ----------------
void UIFacade::updateClock(const time_t now) {
	// Once a second: stack buffers instead of two DateFormatter Strings (internal heap churn).
	// Same formats and the same localtime() conversion DateFormatter::format() uses.
	struct tm ltNow;
	localtime_r(&now, &ltNow);
	char strClock[12], strDate[16];
	if (strftime(strClock, sizeof(strClock), DateFormatter::TIME_ONLY, &ltNow) == 0) strClock[0] = '\0';
	if (strftime(strDate, sizeof(strDate), DateFormatter::DATE_ONLY, &ltNow) == 0) strDate[0] = '\0';
	// ui_ScrMainUpdateClock removed 2026-09-18 (old S1Main screen disabled).
#ifdef BC_FL_SUPPORT
	uifl.updateClock(strClock, strDate);
#endif

	// Ride time / clock widget (rr_ic_time + rr_time_val), added 2026-09-25
	// per doc/design/mainscreen.svg's timeGroup. Mode switch rule (this
	// firmware's own choice - the design doc explicitly leaves it open):
	// stopwatch showing elapsed ride time while a ride session is open
	// (Pause/Start button, doc/design/ride-state-machine.md §4 -- the
	// SUM_ESP_START time only runs then), clock-face showing time-of-day the
	// rest of the time (e.g. before a ride starts). elapsedS uses AVG_ALL
	// so it counts time since ride start including stops and cruise -
	// that's "Fahrzeit" here, not moving time.
	bool stopwatchMode = stats.isRideSessionOpen();
	uint32_t elapsedS = stats.getTime(Statistics::SUM_ESP_START, Statistics::AVG_ALL);
	char clockStr[6];
	snprintf(clockStr, sizeof(clockStr), "%02d:%02d", ltNow.tm_hour, ltNow.tm_min);

	// Not the isDrawTask() bypass: updateClock() runs from updateHandler()'s
	// loop AFTER that iteration's own lv_timer_handler() mutex block already
	// released xUIDrawMutex (same reasoning as evaluateNaviAutoSwitch()'s
	// 1Hz-fallback call just below in this file) - a plain blocking take is
	// correct and safe here.
	if (xSemaphoreTake(xUIDrawMutex, 50 / portTICK_PERIOD_MS) == pdTRUE) {
		ui_RimRidgeUpdateTime(stopwatchMode, elapsedS, clockStr);
		xSemaphoreGive(xUIDrawMutex);
	}
}

void UIFacade::updateStats() {
	Statistics::ESummaryType t = statMode;

	uint32_t timeTot = stats.getTime(t, statTimeMode);
	if (statMode == Statistics::SUM_ESP_TOTAL) {
		time_t now = time(nullptr);
		struct tm *lt = localtime(&now);
		timeTot = lt->tm_hour * 3600 + lt->tm_min * 60 + lt->tm_sec;
	}
	// ui_ScrMainUpdateStats removed 2026-09-18 (old S1Main screen disabled).

//TODO: Check if heigt is also updated in non-FL mode at standstill (no gradient calculation)
	ui_RimRidgeUpdateStats(Statistics::SUM_TYPE_STRING[t] + 3, Statistics::AVG_TYPE_STRING[statTimeMode] + 3,
			stats.getAvg(t, statTimeMode), stats.getSpeedMax(t), stats.getTemp(), stats.getDistance(t), timeTot);
	ui_RimRidgeRQUpdateDist(stats.getDistance(t));
}

void UIFacade::updateIntBatteryInt() {
	ui_RimRidgeUpdateIntBat(batIntPerc < 0 ? 0 : batIntPerc, batIntCharging);
	// Battery-voltage average for batCheck() in main.cpp: mean of the last 60 samples
	// (1/s), refreshed once a minute. Same result as the old Chart screen's
	// ui_ScrChartUpdateBat(), which read the samples back from its lv_chart.
	if (isnan(batIntVoltage)) return;
	batIntVoltageSum += batIntVoltage;
	if (++batIntSamples >= 60) {
		batIntVoltageAvg = batIntVoltageSum / batIntSamples;
		batIntVoltageSum = 0;
		batIntSamples = 0;
	}
}

// ---------------- external (public) data updater ----------------

void UIFacade::updateSpeed(float _speed) {
	speed=_speed;
	xSemaphoreGive(xUpdateFast);
}

void UIFacade::updateSpeedSource(bool gps) {
	speedGps = gps;
	xSemaphoreGive(xUpdateFast);
}

void UIFacade::updateCadence(uint16_t _cad) {
	cad=_cad;
	xSemaphoreGive(xUpdateFast);
}

void UIFacade::updateHR(uint16_t _hr) {
	hr=_hr;
	xSemaphoreGive(xUpdateFast);
}

void UIFacade::updateGrad(float _grad, float _height) {
	height = _height;
	grad   = _grad;
	xSemaphoreGive(xUpdateFast);
}

void UIFacade::updateHeight(float _height) { // height only update,
	height = _height;
	xSemaphoreGive(xUpdateFast);
}



void UIFacade::updateIP(const String& text, WifiUiState state, const String& caption) {
	// Called from WifiWebserver's check ticker (esp_timer task) and from its setup(),
	// which runs before initDisplay() - so the value is kept and only drawn once the
	// screens exist (displayReady, set in initDisplay()).
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 250 / portTICK_PERIOD_MS) == pdTRUE) {
		wifiText = text;
		wifiCaption = caption;
		wifiState = state;
		if (displayReady) applyWifiState();
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Update IP blocked by mutex");
	}
}

void UIFacade::applyWifiState() {
	ui_RimRidgeSettingsUpdateWifi(wifiText.c_str(), wifiState, wifiCaption.c_str());
	// The WLAN icon on RimRidge follows the connection (or the hotspot).
	ui_RimRidgeUpdateWiFiState(wifiState == WIFI_UI_ONLINE || wifiState == WIFI_UI_AP, wifiState == WIFI_UI_AP, false, 0);
}

void UIFacade::updateStateIcon(Statistics::EDrivingState state, UIColor col, bool rideMode) {
	// Restored 2026-09-19 for the RimRidge "Mainscreen-Studie" follow-up
	// (rr_ic_state) - mirrors the pre-RimRidge mapping (see git history of
	// this function) with 4 distinct icons instead of the old 2 shared
	// ones (stateCyclePower/stateStop). DS_NO_CONN (no speed sensor) got its
	// own "broken link" icon on 2026-09-28; before, it was hidden.
	// DS_FREE_RIDE added 2026-09-28 for the ride-state machine (see
	// doc/design/ride-state-machine.md) -- covers both "FreeRide" (before the first Start
	// tap) and "Cruise" (paused mid-ride, session still open), same icon for both.
	const lv_img_dsc_t *pCurStateIcon = NULL;
	switch (state) {
	case Statistics::DS_DRIVE_POWER:
		pCurStateIcon = &img_rr_icon_state_power;
		break;
	case Statistics::DS_DRIVE_COASTING:
		pCurStateIcon = &img_rr_icon_state_coasting;
		break;
	case Statistics::DS_FREE_RIDE:
		pCurStateIcon = &img_rr_icon_state_freeride;
		break;
	case Statistics::DS_BREAK:
		pCurStateIcon = &img_rr_icon_state_break;
		break;
	case Statistics::DS_STOP:
		pCurStateIcon = &img_rr_icon_state_stop;
		break;
	case Statistics::DS_NO_CONN:
		pCurStateIcon = &img_rr_icon_state_noconn;
		break;
	default:
		pCurStateIcon = NULL;
	}

	lv_color_t lvcol = lv_color_hex(0xCBA36B);	// RRBrass - matches the rest of the RimRidge icon set
	switch (col) {
	case UI_ColorWarn:
		lvcol = lv_palette_main(LV_PALETTE_AMBER);
		break;
	case UI_ColorCrit:
		lvcol = lv_palette_main(LV_PALETTE_RED);
		break;
	case UI_ColorOK:
		lvcol = lv_palette_main(LV_PALETTE_GREEN);
		break;
	default:
		break;
	}

	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		ui_RimRidgeUpdateStateIcon(pCurStateIcon, lvcol, rideMode);
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Update state icon blocked by mutex");
	}
}

void UIFacade::updateGpsFix(bool hasFix, UIColor col) {
	lv_color_t lvcol = lv_color_black();
	switch (col) {
	case UI_ColorWarn:
		lvcol = lv_palette_main(LV_PALETTE_AMBER);
		break;
	case UI_ColorCrit:
		lvcol = lv_palette_main(LV_PALETTE_RED);
		break;
	case UI_ColorOK:
		lvcol = lv_palette_main(LV_PALETTE_GREEN);
		break;
	}

	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		ui_RimRidgeUpdateGpsFix(hasFix, lvcol);
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Update GPS fix icon blocked by mutex");
	}
}

void UIFacade::updateRoadQuality(uint8_t roadClass, float roughness, uint32_t shockCount) {
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		ui_RimRidgeUpdateRoadQuality(roadClass, roughness, shockCount);
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Update road quality blocked by mutex");
	}
}

void UIFacade::updateRoadLabel(uint8_t surface, uint8_t quality, bool capturing) {
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		ui_RimRidgeRQUpdateLabel(surface, quality, capturing);
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Update road label blocked by mutex");
	}
}

// Distance thresholds for evaluateNaviAutoSwitch() (2026-09-20, exact
// values from the user): auto-show only once within this close to the
// maneuver...
static const uint32_t NAV_AUTO_SHOW_DIST_M = 300;
// ...and, once a NEW instruction arrives while already showing, only
// switch back to Main if that new instruction turns out to be at least
// this far away (a deliberate 50m gap above the show threshold, not the
// same number, so a maneuver sitting right around 300-350m doesn't flicker
// the screen open/closed every update as distance jitters slightly around
// one single boundary).
static const uint32_t NAV_AUTO_HIDE_DIST_M = 350;
// ...and only after this long, so there's time to actually see the "you
// just made that turn" confirmation instead of an instant jump back.
static const uint32_t NAV_AUTO_HIDE_DELAY_MS = 3000;

void UIFacade::evaluateNaviAutoSwitch() {
	bool hasActiveNav = (currentManeuver != NAV_MANEUVER_NONE);

	if (hadActiveNav && !hasActiveNav) {
		// Route just ended - force back to Main regardless of how the
		// screen got shown (auto or manual preview). Only fires on the
		// actual active->NONE edge, not on every subsequent call while
		// already inactive - otherwise this would kill a manual preview
		// opened via showNavScreen() with no active route at all (see its
		// own doc comment).
		if (navScreenActive) {
			navScreenActive = false;
			bclog.log(BCLogger::Log_Info, BCLogger::TAG_UI, "Nav auto-hide: route ended");
			lv_disp_load_scr(baseScreen());
		}
		autoDecidedForManeuver = NAV_MANEUVER_NONE;
		pendingHideAtMs = 0;
	}
	hadActiveNav = hasActiveNav;
	if (!hasActiveNav) return;

	bool maneuverChanged = (currentManeuver != lastManeuverSeen);
	lastManeuverSeen = currentManeuver;

	if (maneuverChanged) {
		if (navScreenActive) {
			// Already showing (mid the previous turn) and a new
			// instruction just arrived - don't snap back to Main
			// instantly, that's jarring and gives no time to register
			// "you just made that turn". Arm a delayed re-check instead;
			// see below. The fresh maneuver still gets its own
			// auto-show/suppress decision, just not before the delay
			// resolves (it's already showing, so there's nothing to
			// auto-show anyway).
			pendingHideAtMs = millis() + NAV_AUTO_HIDE_DELAY_MS;
			pendingHideForManeuver = currentManeuver;
			bclog.logf(BCLogger::Log_Info, BCLogger::TAG_UI,
					"Nav pending-hide armed: new maneuver=%s dist=%u, checking in %ums",
					navManeuverToString(currentManeuver), (unsigned) currentManeuverDist, NAV_AUTO_HIDE_DELAY_MS);
		} else {
			pendingHideAtMs = 0;
		}
		autoDecidedForManeuver = NAV_MANEUVER_NONE; // fresh instruction, no decision made for it yet
	}

	if (!navScreenActive && autoDecidedForManeuver != currentManeuver
			&& currentManeuverDist < NAV_AUTO_SHOW_DIST_M) {
		navScreenActive = true;
		autoDecidedForManeuver = currentManeuver;
		bclog.logf(BCLogger::Log_Info, BCLogger::TAG_UI, "Nav auto-show: maneuver=%s dist=%u",
				navManeuverToString(currentManeuver), (unsigned) currentManeuverDist);
		lv_disp_load_scr(objects.rim_ridge_nav);
	}

	if (pendingHideAtMs != 0 && pendingHideForManeuver == currentManeuver && millis() >= pendingHideAtMs) {
		pendingHideAtMs = 0;
		// Uses whatever the freshest known distance is right now, not the
		// distance from when the timer was armed - it keeps decreasing as
		// you ride, and a stale snapshot could hide a turn that's since
		// become imminent again.
		bool hide = currentManeuverDist > NAV_AUTO_HIDE_DIST_M;
		bclog.logf(BCLogger::Log_Info, BCLogger::TAG_UI, "Nav pending-hide check: maneuver=%s dist=%u -> %s",
				navManeuverToString(currentManeuver), (unsigned) currentManeuverDist, hide ? "HIDE" : "STAY");
		if (hide) {
			navScreenActive = false;
			lv_disp_load_scr(baseScreen());
		}
		// Deliberately NOT setting autoDecidedForManeuver here. This used
		// to say "autoDecidedForManeuver = currentManeuver; // decided
		// either way" - which permanently blocked the auto-show check
		// above from ever firing again for THIS SAME maneuver, since it
		// only fires when autoDecidedForManeuver != currentManeuver. Found
		// 2026-09-20 via a live serial log: a KEEP_LEFT instruction got
		// hidden here at 366m (correctly, >350), and then NEVER
		// auto-showed again even as distance fell to 202/51/12m - the
		// exact bug the user reported ("nicht gewechselt... wenn die
		// Distanz < 300m wird"). pendingHideAtMs is already reset to 0
		// above, which is all that's needed to stop this SAME timer from
		// re-firing - autoDecidedForManeuver should only ever be touched
		// by an explicit MANUAL dismiss (hideNavScreen()) or a fresh
		// instruction arriving (the maneuverChanged block above, which
		// resets it to NONE so the NEXT maneuver gets its own decision).
	}
}

void UIFacade::updateNavi(const String& navStr, uint32_t dist, uint8_t maneuver, uint8_t roundaboutExit,
		uint8_t nextManeuver, uint32_t nextManeuverDist, const String& nextStreet,
		uint32_t remainingDist, uint32_t remainingTime) {
	(void) remainingDist; (void) remainingTime; // no RimRidgeNav widget for these yet

	if (xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		currentManeuver = maneuver;
		currentManeuverDist = dist;
		evaluateNaviAutoSwitch();

		ui_RimRidgeUpdateNav(navStr.c_str(), dist, maneuver, roundaboutExit);
		// navStr (not nextStreet!) is the street for the CURRENT maneuver -
		// nextStreet belongs to the maneuver after that and isn't shown
		// anywhere on this screen (see ui_RimRidgeNavUpdateNav's doc comment).
		ui_RimRidgeNavUpdateNav(dist, maneuver, roundaboutExit, navStr.c_str(), nextManeuver, nextManeuverDist);
		ui_RimRidgeRQUpdateNav(dist, maneuver, roundaboutExit);
		xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Nav blocked by mutex");
	}
}

void UIFacade::showNavScreen() {
	// Manual open (rr_nav_pill tap on RimRidge) - works even with no
	// active route, e.g. to check the screen's look without real nav data.
	//
	// Called synchronously from LVGL's own event dispatch (the EEZ action
	// callback), which runs *inside* lv_timer_handler() - itself called
	// by updateHandler() while it already holds xUIDrawMutex. Re-taking a
	// non-recursive FreeRTOS mutex from the same task that already holds
	// it blocks (logged as "blocked by mutex" - not a contention issue,
	// a same-task re-entrancy issue), so this needs the same isDrawTask()
	// bypass every other direct-from-LVGL-callback path in this file uses.
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		navScreenActive = true;
		lv_disp_load_scr(objects.rim_ridge_nav);
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Show nav screen blocked by mutex");
	}
}

void UIFacade::showRQScreen() {
	// Manual open (tap on the state icon/RQ line group, from RimRidge,
	// RimRidgeNav or RimRidgeSettings) - no auto-popup logic on this screen
	// at all. Coming from RimRidgeNav it is a manual dismiss of the nav
	// screen, same as swiping it away. Same same-task mutex re-entrancy note
	// applies (see showNavScreen() above).
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		if (navScreenActive) dismissNavScreen();
		lv_disp_load_scr(objects.rim_ridge_rq);
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Show RQ screen blocked by mutex");
	}
}

void UIFacade::hideRQScreen() {
	// Manual close (swipe on RimRidgeRQ).
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		lv_disp_load_scr(baseScreen());
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Hide RQ screen blocked by mutex");
	}
}

void UIFacade::showSettingsScreen() {
	// Manual open (rr_btn_settings tap on RimRidge). Same same-task mutex
	// re-entrancy note as showNavScreen() above.
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		lv_disp_load_scr(objects.rim_ridge_settings);
		ui_RimRidgeSettingsTick();		// don't show a stale status for the first second
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Show settings screen blocked by mutex");
	}
}

void UIFacade::hideSettingsScreen() {
	// Manual close (swipe on RimRidgeSettings).
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		lv_disp_load_scr(baseScreen());
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Hide settings screen blocked by mutex");
	}
}

lv_obj_t* UIFacade::baseScreen() {
	return climbScreenActive ? objects.rim_ridge_climb : ui_MainScreen;
}

void UIFacade::updateClimb() {
	// static: this runs in the UI task, which has little stack left (doc/PITFALLS.md)
	static Climb::Status st;
	static Climb::Config cfg;
	uint32_t version;
	climb.poll(st, cfg, version);

	time_t now = time(nullptr);
	struct tm *lt = localtime(&now);
	char clockStr[6];
	snprintf(clockStr, sizeof(clockStr), "%02d:%02d", lt->tm_hour, lt->tm_min);
	const RimRidgeClimbInfo info = {clockStr, stats.getDistance(statMode), stats.getTemp(), cad, height};
	ui_RimRidgeClimbUpdate(st, cfg, version, info);

	const bool onClimb = st.hasProfile && st.positionValid && st.active;
	climbCurrentId = onClimb ? st.climbId : 0;
	const bool wanted = cfg.autoShow && onClimb && st.rank >= cfg.autoShowMinRank && st.toFootM <= cfg.showAheadM;
	if (wanted) {
		climbHideAtMs = 0;
		if (climbScreenActive) {
			climbScreenAuto = true;		// opened by hand before the climb: it still ends with it
		} else if (st.climbId != climbDismissedId) {
			climbScreenActive = true;
			climbScreenAuto = true;
			bclog.logf(BCLogger::Log_Info, BCLogger::TAG_UI, "Climb auto-show: climb %u, rank %u", st.climbId, st.rank);
			if (lv_scr_act() == ui_MainScreen) lv_disp_load_scr(objects.rim_ridge_climb);
		}
	} else if (climbScreenActive && climbScreenAuto && climbOverForScreen(st, onClimb)) {
		if (climbHideAtMs == 0) {
			climbHideAtMs = (millis() + cfg.hideDelayS * 1000UL) | 1;		// never 0 = "not pending"
		} else if (static_cast<int32_t>(millis() - climbHideAtMs) >= 0) {
			climbHideAtMs = 0;
			climbScreenActive = false;
			bclog.log(BCLogger::Log_Info, BCLogger::TAG_UI, "Climb auto-hide");
			if (lv_scr_act() == objects.rim_ridge_climb) lv_disp_load_scr(ui_MainScreen);
		}
	} else {
		climbHideAtMs = 0;				// not over (again): a pending switch back is off
	}
}

// When the climb screen that opened by itself may go away. A rolling TrailBridge announces the
// whole climb, so it is over when the rider is past its summit (Status::climbOver) -- not when
// data runs out for a moment (off the route, a frame in flight: test ride 2026-10-04, the screen
// went away before the top). If nothing at all is left to show for CLIMB_LOST_HIDE_MS (route
// ended, phone gone) it goes as well. An older TrailBridge cannot say: there the screen goes when
// the climb is no longer ahead, as before.
bool UIFacade::climbOverForScreen(const Climb::Status& st, bool onClimb) {
	static constexpr uint32_t CLIMB_LOST_HIDE_MS = 120UL * 1000UL;
	if (onClimb || st.climbOver) climbLostSinceMs = 0;
	if (st.climbOver) return true;
	if (!st.rolling) return true;
	if (onClimb) return false;
	if (climbLostSinceMs == 0) climbLostSinceMs = millis() | 1;
	return static_cast<int32_t>(millis() - climbLostSinceMs) >= static_cast<int32_t>(CLIMB_LOST_HIDE_MS);
}

void UIFacade::showClimbScreen() {
	// Manual open (tap on rr_grp_height/rr_grp_gradient on RimRidge, or "climb show") - works
	// without a climb, too. Same same-task mutex re-entrancy note as showNavScreen() above.
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		if (navScreenActive) dismissNavScreen();
		climbScreenActive = true;
		climbScreenAuto = false;
		climbHideAtMs = 0;
		lv_disp_load_scr(objects.rim_ridge_climb);
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Show climb screen blocked by mutex");
	}
}

void UIFacade::hideClimbScreen() {
	// Manual close (swipe on RimRidgeClimb, or "climb hide"). The climb under way counts as
	// dismissed: updateClimb() does not bring the screen back for it.
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		climbScreenActive = false;
		climbHideAtMs = 0;
		climbDismissedId = climbCurrentId;
		if (lv_scr_act() == objects.rim_ridge_climb) lv_disp_load_scr(ui_MainScreen);
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Hide climb screen blocked by mutex");
	}
}

void UIFacade::showRouteScreen() {
	// Swipe left on RimRidgeNav, or "route show". Same same-task mutex re-entrancy note as showNavScreen().
	// Coming from the nav screen is a manual dismiss of it (the pending auto-hide would otherwise pull the
	// display back to the main screen); the next maneuver brings the nav screen up again as usual.
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		if (navScreenActive) dismissNavScreen();
		lv_disp_load_scr(objects.rim_ridge_route);
		ui_RimRidgeRouteRefresh();		// not the figures of a second ago
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Show route screen blocked by mutex");
	}
}

void UIFacade::hideRouteScreen() {
	// Manual close (swipe on RimRidgeRoute, or "route hide").
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		if (lv_scr_act() == objects.rim_ridge_route) lv_disp_load_scr(baseScreen());
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Hide route screen blocked by mutex");
	}
}

void UIFacade::dismissNavScreen() {
	navScreenActive = false;
	autoDecidedForManeuver = currentManeuver;
	pendingHideAtMs = 0;
}

void UIFacade::hideNavScreen() {
	// Manual close (swipe right on RimRidgeNav). Marks the current
	// maneuver as already-decided so evaluateNaviAutoSwitch() won't
	// immediately auto-re-show it on the very next distance update (it
	// could easily still be under NAV_AUTO_SHOW_DIST_M) - a manual
	// dismiss should stick until the next real turn instruction. This
	// does NOT block manually reopening via showNavScreen() (unconditional,
	// doesn't consult this state at all), only the automatic re-trigger.
	//
	// Same same-task mutex re-entrancy note as showNavScreen() above.
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		dismissNavScreen();
		lv_disp_load_scr(baseScreen());
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Hide nav screen blocked by mutex");
	}
}

void UIFacade::updateNaviDist(uint32_t dist) {
	if (xSemaphoreTake(xUIDrawMutex, 250 / portTICK_PERIOD_MS) == pdTRUE) {
		// Wheel-interpolated estimate (see BLEDevices.cpp's DEV_CSC_1/2
		// handler) between full NAV_UPDATE frames - also feeds
		// evaluateNaviAutoSwitch() so the distance thresholds react as
		// fast as the speed sensor allows, not just on the ~1-5s BLE nav
		// cadence.
		// No route: the wheel keeps interpolating from the last maneuver's distance
		// (BLEDevices only resets it with the next frame) - don't overwrite the "--".
		if (currentManeuver == NAV_MANEUVER_NONE) {
			xSemaphoreGive(xUIDrawMutex);
			return;
		}
		currentManeuverDist = dist;
		evaluateNaviAutoSwitch();
		// ui_ScrNaviUpdateNavDist removed 2026-09-18 (SNavi popup disabled).
		ui_RimRidgeUpdateNavDist(dist);
		ui_RimRidgeRQUpdateNavDist(dist);
		xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Nav dist blocked by mutex");
	}
}

void UIFacade::updateLanes(const NavLane* _lanes, uint8_t _laneCount, uint32_t _laneDist, const NavLane* _nextLanes,
		uint8_t _nextLaneCount, uint32_t _nextLaneDist) {
	laneCount = (_laneCount > NAV_LANES_MAX) ? NAV_LANES_MAX : _laneCount;
	nextLaneCount = (_nextLaneCount > NAV_LANES_MAX) ? NAV_LANES_MAX : _nextLaneCount;
	for (uint8_t i = 0; i < laneCount; i++) lanes[i] = _lanes[i];
	for (uint8_t i = 0; i < nextLaneCount; i++) nextLanes[i] = _nextLanes[i];
	laneDist = _laneDist;
	nextLaneDist = _nextLaneDist;

	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 150 / portTICK_PERIOD_MS) == pdTRUE) {
		// Shown on BOTH screens whenever there's lane information at all -
		// no distance gating (LANE_DISTANCE_M is explicitly unused per the
		// user, "das Protokoll behauptet, sie ist eh nicht korrekt") and no
		// maneuver code needed (brightness comes entirely from each lane's
		// own ACTIVE flag/primary direction, see lane_icon.h).
		ui_RimRidgeUpdateLanes(laneCount ? lanes : nullptr, laneCount);
		ui_RimRidgeNavUpdateLanes(laneCount ? lanes : nullptr, laneCount);
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Lanes blocked by mutex");
	}
}

void UIFacade::updateBatInt(float voltage, uint8_t batPerc, bool charging, uint16_t remainMin) {
	batIntVoltage = voltage;
	batIntPerc = batPerc;
	batIntCharging = charging;
	batIntRemainMin = remainMin;
}


bool UIFacade::runLocked(const std::function<void()>& fn, uint32_t timeoutMs) {
	bool uiTask = isDrawTask();
	if (!uiTask && xSemaphoreTake(xUIDrawMutex, timeoutMs / portTICK_PERIOD_MS) != pdTRUE) return false;
	fn();
	if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	return true;
}

// Both are called from Statistics::cycle() (esp_timer task: auto-off countdown, "ride is not
// recorded"), so the LVGL calls need xUIDrawMutex like every other update from outside the UI
// task. Without it the box was created while the UI task laid out the screen: panic in
// lv_obj_update_layout() on freed memory (simulator build 2026-12-06, first "not recorded" box).
void UIFacade::showMsgBox(const String &msgText, const MsgBoxCallBack &cb) {
	if (msgCB != NULL) {
		msgCB(false);
	}
	msgCB = cb;
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 250 / portTICK_PERIOD_MS) == pdTRUE) {
		ui_MsgBox(msgText.c_str());
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "Message box blocked by mutex");
	}
}

void UIFacade::updateMsgBox(const String& msgText) {
	bool uiTask = isDrawTask();
	if (uiTask || xSemaphoreTake(xUIDrawMutex, 250 / portTICK_PERIOD_MS) == pdTRUE) {
		ui_MsgBoxUpdate(msgText.c_str());
		if (!uiTask) xSemaphoreGive(xUIDrawMutex);
	}
}

void UIFacade::msgCBFct(bool ok) {
	if (msgCB != NULL) {
		msgCB(ok);
		msgCB = NULL;
	}
}

// OTA progress: a fill level rising from the bottom of the screen, brass on anthracite.
//
// Deliberately made of full-width rows and without any text. While the flash is erased or
// written, the bus over which the panel reads its framebuffer from PSRAM stands still and the
// picture is shifted sideways, irregularly (doc/PITFALLS.md "PSRAM and display flicker"). A
// picture that is the same along every row cannot show a horizontal shift; a bar growing from
// the left or a percent number would wobble visibly. Built at run time on the top layer, so the
// screen below stays untouched and comes back when the update fails.
static lv_obj_t* otaOverlay = nullptr;
static lv_obj_t* otaFill = nullptr;
static const uint32_t OTA_COLOR_BACKGROUND = 0x161B1F;
static const uint32_t OTA_COLOR_BRASS = 0xCBA36B;

// Caller holds xUIDrawMutex.
static void otaCreateOverlay() {
	if (otaOverlay) return;
	otaOverlay = lv_obj_create(lv_layer_top());			// opaque and clickable: swallows touches
	lv_obj_remove_style_all(otaOverlay);
	lv_obj_set_size(otaOverlay, LV_PCT(100), LV_PCT(100));
	lv_obj_set_style_bg_color(otaOverlay, lv_color_hex(OTA_COLOR_BACKGROUND), LV_PART_MAIN | LV_STATE_DEFAULT);
	lv_obj_set_style_bg_opa(otaOverlay, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
	lv_obj_clear_flag(otaOverlay, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_add_flag(otaOverlay, LV_OBJ_FLAG_CLICKABLE);

	otaFill = lv_obj_create(otaOverlay);
	lv_obj_remove_style_all(otaFill);
	lv_obj_set_size(otaFill, LV_PCT(100), 0);
	lv_obj_set_style_bg_color(otaFill, lv_color_hex(OTA_COLOR_BRASS), LV_PART_MAIN | LV_STATE_DEFAULT);
	lv_obj_set_style_bg_opa(otaFill, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
	lv_obj_clear_flag(otaFill, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_align(otaFill, LV_ALIGN_BOTTOM_MID, 0, 0);
}

void UIFacade::otaStart() {
	// Called from the async_tcp task, never from the UI task.
	if (xSemaphoreTake(xUIDrawMutex, 250 / portTICK_PERIOD_MS) == pdTRUE) {
		otaCreateOverlay();
		xSemaphoreGive(xUIDrawMutex);
	} else {
		bclog.log(BCLogger::Log_Warn, BCLogger::TAG_UI, "OTA progress screen blocked by mutex");
	}
}

void UIFacade::otaProgress(uint8_t perc) {
	if (perc > 100) perc = 100;
	if (xSemaphoreTake(xUIDrawMutex, 250 / portTICK_PERIOD_MS) == pdTRUE) {
		otaCreateOverlay();										// if otaStart() missed the mutex
		lv_obj_set_height(otaFill, LV_PCT(perc));
		lv_obj_align(otaFill, LV_ALIGN_BOTTOM_MID, 0, 0);
		xSemaphoreGive(xUIDrawMutex);
	}
}

void UIFacade::otaAbort() {
	if (xSemaphoreTake(xUIDrawMutex, 250 / portTICK_PERIOD_MS) == pdTRUE) {
		if (otaOverlay) lv_obj_del(otaOverlay);				// takes the fill with it
		otaOverlay = nullptr;
		otaFill = nullptr;
		xSemaphoreGive(xUIDrawMutex);
	}
}
