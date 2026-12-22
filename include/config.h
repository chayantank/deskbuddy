#pragma once
// ============================================================================
// DeskBuddy — Hardware & Software Configuration
// ============================================================================

// --- Hardware Pins ---
#define PIN_SDA         8       // OLED I2C Data
#define PIN_SCL         9       // OLED I2C Clock
#define PIN_TOUCH       7       // TTP223 Capacitive Touch Sensor (digital)

// --- Display ---
#define SCREEN_W        128
#define SCREEN_H        64
#define OLED_ADDR       0x3C
#define OLED_RESET      -1      // No reset pin
#define TARGET_FPS      30
#define FRAME_TIME_MS   (1000 / TARGET_FPS)

// --- Touch Timing (ms) ---
#define TOUCH_DEBOUNCE_MS       30
#define TOUCH_LONG_PRESS_MS     500     // let go after this = select (check icon)
#define TOUCH_HOLD_MS           1500    // let go after this = back (arrow icon)
#define TOUCH_CANCEL_MS         4000    // let go after this = nothing (cross icon)
#define IDLE_RETURN_MS          120000UL  // untouched this long: back to the face (not from Clock or a running game)

// --- WiFi AP (Captive Portal) ---
#define AP_SSID         "DeskBuddy-Setup"
#define AP_PASS         "buddy1234"
#define AP_CHANNEL      1

// --- NTP ---
#define NTP_SERVER_1    "pool.ntp.org"
#define NTP_SERVER_2    "time.nist.gov"
#define NTP_SYNC_INTERVAL_MS    3600000UL   // 1 hour

// --- APIs (all free, no key required) ---

// --- API Refresh Intervals (ms) ---
#define WEATHER_REFRESH_MS      900000UL    // 15 min
#define INFO_REFRESH_MS         120000UL    // 2 min (the Pi caches; this request is cheap)

// --- Face Animation ---
#define BLINK_MIN_INTERVAL_MS   2000
#define BLINK_MAX_INTERVAL_MS   6000
#define BLINK_CLOSE_MS          80
#define BLINK_OPEN_MS           150
#define EXPRESSION_TRANSITION_MS 300
#define IDLE_LOOK_INTERVAL_MS   3000
#define SLEEPY_TIMEOUT_MS       120000UL    // 2 min
#define SLEEP_TIMEOUT_MS        300000UL    // 5 min

#if __has_include("local_config.h")
#include "local_config.h"
#endif

// --- Pi Server Monitor (Local Network Companion) ---

#ifndef SERVER_DISPLAY_NAME
#define SERVER_DISPLAY_NAME     "PI SERVER"
#endif

// India info feed served by server/feed.py on the Pi (set the real URL in local_config.h)
// Weather cities, e.g. in local_config.h:
//   #define WEATHER_CITIES {"Mumbai", 19.0760f, 72.8777f}, {"Pune", 18.5204f, 73.8567f}
// Without it, Weather uses the one city saved in the Wi-Fi setup portal.

// Wi-Fi updates (ArduinoOTA) turn on only when local_config.h sets a password:
//   #define OTA_PASSWORD "..."

#ifndef FEED_BASE
#define FEED_BASE               "http://x.x.x.x:8450"
#endif

// --- Menu ---
#define MENU_ITEM_COUNT         7
#define MENU_ICON_SIZE          24
#define MENU_SCROLL_SPEED       3

// --- NVS Keys ---
#define NVS_NAMESPACE           "deskbuddy"
#define NVS_KEY_WIFI_SSID       "wifi_ssid"
#define NVS_KEY_WIFI_PASS       "wifi_pass"
#define NVS_KEY_TIMEZONE        "timezone"
#define NVS_KEY_LATITUDE        "latitude"
#define NVS_KEY_LONGITUDE       "longitude"
#define NVS_KEY_CITY_NAME       "city_name"
#define NVS_KEY_BRIGHTNESS      "brightness"
#define NVS_KEY_TIME_FMT        "time_fmt"
#define NVS_KEY_DISPLAY_FLIP    "disp_flip"
#define NVS_KEY_SLEEP_TIMEOUT   "sleep_to"
#define NVS_KEY_AUTO_CYCLE      "auto_cyc"
#define NVS_KEY_CLOCK_MODE      "clock_mode"
#define NVS_KEY_EYE_STYLE       "eye_style"
#define NVS_KEY_HAPPINESS       "happiness"
#define NVS_KEY_DINO_HISCORE    "dino_hi"
#define NVS_KEY_FLAPPY_HISCORE  "flappy_hi"
#define NVS_KEY_STACK_HISCORE   "stack_hi"
#define NVS_KEY_REACT_BEST      "react_best"
#define NVS_KEY_CONFIGURED      "configured"
#define NVS_KEY_MENU_SEEN       "menu_seen"  // hide the face's "hold for menu" hint once used
#define NVS_KEY_CITIES          "cities"     // "Name,lat,lon;Name,lat,lon" from the settings page
#define NVS_KEY_POMO            "pomo"       // focus/short/long minutes packed as f | s<<8 | l<<16

// --- Firmware Info ---
#define FW_NAME         "DeskBuddy"
#define FW_VERSION      "1.2.0"
#define FW_AUTHOR       "Open Source"
