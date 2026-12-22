// ============================================================================
// DeskBuddy — Main Application Entry
// ============================================================================
#include <Arduino.h>
#include <ArduinoOTA.h>
#include "config.h"
#include "display_manager.h"
#include "touch_input.h"
#include "storage.h"
#include "face_renderer.h"
#include "menu_system.h"
#include "wifi_manager.h"
#include "time_service.h"
#include "net_fetch.h"
#include "web_settings.h"

// Apps
#include "app_clock.h"
#include "app_weather.h"
#include "app_world_info.h"
#include "app_server.h"
#include "app_games.h"
#include "app_settings.h"

// Core subsystems
DisplayManager  g_display;
TouchInput      g_touch;
Storage         g_storage;
FaceRenderer    g_face;
MenuSystem      g_menu;
WifiManager     g_wifi;
TimeService     g_time;

// Apps
AppClock        appClock;
AppWeather      appWeather;
AppWorldInfo    appWorldInfo;
AppServer       appServer;
AppGames        appGames;
AppSettings     appSettings;

// Current state
AppID g_currentApp = AppID::FACE;

#ifdef OTA_PASSWORD
// Updates over Wi-Fi. handle() blocks while a transfer runs, so the callbacks draw directly.
static void otaScreen(const char* msg, int pct) {
    g_display.clear();
    g_display.drawCenteredText(msg, 18, 1);
    if (pct >= 0) g_display.drawProgressBar(14, 34, 100, 8, pct);
    g_display.show();
}

static void otaBegin() {
    ArduinoOTA.setHostname("deskbuddy");
    ArduinoOTA.setMdnsEnabled(false);   // WebSettings already runs mDNS as deskbuddy.local
    ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.onStart([]() { otaScreen("UPDATING", 0); });
    ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
        otaScreen("UPDATING", total ? done * 100 / total : 0);
    });
    ArduinoOTA.onEnd([]() { otaScreen("RESTARTING", 100); });
    ArduinoOTA.onError([](ota_error_t) { otaScreen("UPDATE FAILED", -1); delay(1500); });
    ArduinoOTA.begin();
}
#endif

void setup() {
    Serial.begin(115200);
    delay(500); // Give serial time to attach
    
    Serial.println("DeskBuddy Starting...");
    
    // Init subsystems
    g_storage.begin();
    
    if (!g_display.begin()) {
        Serial.println("OLED init failed!");
        while (1) delay(100);
    }
    
    // Apply initial settings
    g_display.setBrightness(g_storage.getBrightness());
    g_display.setFlip(g_storage.getDisplayFlip());

    // Boot logo: eyes open, the name drops in (1.7 s)
    for (unsigned long t0 = millis(), t = 0; t <= DisplayManager::BOOT_LOGO_MS; t = millis() - t0) {
        g_display.clear();
        g_display.drawBootLogo(t);
        g_display.show();
        delay(FRAME_TIME_MS);
    }
    
    g_touch.begin();
    NetFetch::begin();
    g_face.begin(&g_display, &g_storage);
    g_face.setEyeStyle((EyeStyle)g_storage.getEyeStyle());
    
    g_menu.begin(&g_display);
    g_wifi.begin(&g_display, &g_storage);
    g_time.begin(&g_storage);
    
    // Init apps
    appClock.begin(&g_display, &g_time, &g_storage);
    appWeather.begin(&g_display, &g_storage, &g_face);
    appWorldInfo.begin(&g_display, &g_storage);
    appServer.begin(&g_display, &g_storage);
    appGames.begin(&g_display, &g_storage, &g_face);
    appSettings.begin(&g_display, &g_storage, &g_wifi, &g_face);
    
    // Check if configured
    if (!g_storage.isConfigured()) {
        g_wifi.startPortal();
        return; // Stay in portal until restarted
    }
    
    g_wifi.autoConnect();
}

// Corner icon at (119, 8) showing what letting go will do. Phases by hold time:
//   ring filling -> check (select) -> arrow (back) -> cross (cancel). Face: heart instead of arrow.
static void drawHoldIcon(HoldIcon icon, float p) { g_display.drawHoldIcon(icon, p); }

// Does "hold to the check, let go" do anything on the current screen?
static bool screenHasSelect() {
    if (g_menu.isActive()) return true;
    switch (g_currentApp) {
        case AppID::CLOCK:  return appClock.hasSelect();
        case AppID::SERVER: return false;            // tap already refreshes
        case AppID::GAMES:  return !appGames.inGame();
        default:            return true;             // face (menu), weather, info, settings
    }
}

unsigned long g_alarmUntil = 0;   // timer alarm flashing until this time (0 = off)

void drawHoldRing() {
    if (!g_touch.isTouching()) return;
    unsigned long held = g_touch.touchDuration();
    bool onFace = g_currentApp == AppID::FACE && !g_menu.isActive();
    bool playing = g_currentApp == AppID::GAMES && appGames.isPlaying() && !g_menu.isActive();
    unsigned long start = playing ? 700 : 150;   // in a game, ordinary flaps never show it
    if (held < start) return;
    if (held >= TOUCH_CANCEL_MS) { if (!onFace) drawHoldIcon(HoldIcon::CANCEL, 0); return; }
    if (held >= TOUCH_HOLD_MS) { drawHoldIcon(onFace ? HoldIcon::HEART : HoldIcon::BACK, 0); return; }
    bool sel = screenHasSelect();
    if (sel && held >= TOUCH_LONG_PRESS_MS) { drawHoldIcon(HoldIcon::CHECK, 0); return; }
    unsigned long end = sel ? TOUCH_LONG_PRESS_MS : TOUCH_HOLD_MS;
    drawHoldIcon(HoldIcon::RING, (float)(held - start) / (end - start));
}

void switchApp(AppID newApp) {
    if (g_currentApp == newApp) return;
    
    // Exit current
    switch (g_currentApp) {
        case AppID::CLOCK: appClock.onExit(); break;
        case AppID::WEATHER: appWeather.onExit(); break;
        case AppID::WORLD_INFO: appWorldInfo.onExit(); break;
        case AppID::SERVER: appServer.onExit(); break;
        case AppID::GAMES: appGames.onExit(); break;
        case AppID::SETTINGS: appSettings.onExit(); break;
        default: break;
    }
    
    g_currentApp = newApp;
    g_display.startTransition(Transition::FADE, 300);
    
    // Enter new
    switch (g_currentApp) {
        case AppID::FACE: g_face.resetIdleTimer(); break;
        case AppID::CLOCK: appClock.onEnter(); break;
        case AppID::WEATHER: appWeather.onEnter(); break;
        case AppID::WORLD_INFO: appWorldInfo.onEnter(); break;
        case AppID::SERVER: appServer.onEnter(); break;
        case AppID::GAMES: appGames.onEnter(); break;
        case AppID::SETTINGS: appSettings.onEnter(); break;
        default: break;
    }
}

void loop() {
    // 1. Update core services
    g_wifi.update();
    g_time.update();
    
    if (g_wifi.getState() == WifiState::PORTAL_ACTIVE) {
        // Portal takes over the loop entirely
        return;
    }
    
    // 2. Periodic background tasks
    appWeather.backgroundUpdate();   // cheap: collects/starts background fetches
    
    // Auto-cycle tabs every 2 minutes (Clock -> Weather -> Info -> Server -> Face)
    static unsigned long lastAutoCycle = millis();
    static unsigned long lastTouch = millis();
    // Opt-in (Settings > Auto Tabs); never leaves a running stopwatch or timer
    if (millis() - lastAutoCycle > 120000UL) {
        lastAutoCycle = millis();
        if (g_storage.getAutoCycle() && !g_menu.isActive() && g_currentApp != AppID::GAMES &&
            g_currentApp != AppID::SETTINGS && !(g_currentApp == AppID::CLOCK && appClock.isBusy())) {
            AppID nextTab;
            switch (g_currentApp) {
                case AppID::FACE:       nextTab = AppID::CLOCK; break;
                case AppID::CLOCK:      nextTab = AppID::WEATHER; break;
                case AppID::WEATHER:    nextTab = AppID::WORLD_INFO; break;
                case AppID::WORLD_INFO: nextTab = AppID::SERVER; break;
                case AppID::SERVER:     nextTab = AppID::FACE; break;
                default:                nextTab = AppID::CLOCK; break;
            }
            switchApp(nextTab);
        }
    }
    
    // Happy reaction the moment WiFi comes up
    static bool wasOnline = false;
    if (g_wifi.isConnected() != wasOnline) {
        wasOnline = g_wifi.isConnected();
        if (wasOnline) g_face.onWifiConnect();
        static bool netUp = false;
        if (wasOnline && !netUp) {
            netUp = true;
            WebSettings::begin();
#ifdef OTA_PASSWORD
            otaBegin();
#endif
        }
    }
    if (wasOnline) {
        WebSettings::handle();
#ifdef OTA_PASSWORD
        ArduinoOTA.handle();
#endif
    }

    // 3. Read touch every pass (not once per frame) so games and taps feel instant
    static TouchEvent pending[4];
    static uint8_t pendingN = 0;
    TouchEvent te = g_touch.update();
    if (te != TouchEvent::NONE && pendingN < 4) pending[pendingN++] = te;

    // Frame rate cap
    if (!g_display.endFrame()) {
        // Yield to let WiFi/background tasks run while waiting for frame time
        delay(1);
        return;
    }

    // --- FRAME START ---
    g_display.beginFrame();

    // 4. Input. Everything acts on release (see touch_input.h); BACK goes up one level.
    static bool alarmTouch = false;   // the touch that silences the timer alarm does nothing else
    for (uint8_t i = 0; i < pendingN; i++) {
        TouchEvent ev = pending[i];
        lastAutoCycle = millis();   // any touch resets auto-cycle
        lastTouch = millis();

        if (g_alarmUntil && ev == TouchEvent::PRESS) { g_alarmUntil = 0; alarmTouch = true; continue; }
        if (alarmTouch) { if (ev != TouchEvent::HOLD) alarmTouch = false; continue; }

        if (g_menu.isActive()) {
            if (ev == TouchEvent::BACK) { g_menu.hide(); switchApp(AppID::FACE); }
            else g_menu.handleTouch(ev);
        }
        else if (g_currentApp == AppID::FACE) {
            // Tap pets; hold to the check and let go opens the menu; resting 1.5 s+ is a long pet
            if (ev == TouchEvent::TAP) g_face.onTouch();
            else if (ev == TouchEvent::LONG_PRESS) { g_face.setPetHold(0); g_display.captureScreen(); g_menu.show(AppID::FACE); }
            else if (ev == TouchEvent::HOLD) g_face.onLongTouch();
        }
        else if (g_currentApp == AppID::GAMES && appGames.inGame()) {
            appGames.handleTouch(ev);   // PRESS = play, BACK = games list
        }
        else if (ev == TouchEvent::BACK) {
            g_display.captureScreen();
            g_menu.show(g_currentApp);
        }
        else if (ev == TouchEvent::TAP || ev == TouchEvent::LONG_PRESS) {
            switch (g_currentApp) {
                case AppID::CLOCK: appClock.handleTouch(ev); break;
                case AppID::WEATHER: appWeather.handleTouch(ev); break;
                case AppID::WORLD_INFO: appWorldInfo.handleTouch(ev); break;
                case AppID::SERVER: appServer.handleTouch(ev); break;
                case AppID::GAMES: appGames.handleTouch(ev); break;
                case AppID::SETTINGS: appSettings.handleTouch(ev); break;
                default: break;
            }
        }
    }
    pendingN = 0;

    // Menu picked an app, or timed out back to Face
    if (g_menu.isActive() && g_menu.getSelectedApp() != AppID::NONE) {
        AppID nextApp = g_menu.getSelectedApp();
        g_menu.hide();
        g_menu.clearSelectedApp();
        switchApp(nextApp);
    }

    // Eyes melt happily while the finger rests on the face
    g_face.setPetHold(g_currentApp == AppID::FACE && !g_menu.isActive() && g_touch.isTouching()
                      ? g_touch.touchDuration() : 0);

    // Timer finished (on any screen): show the clock, flash the screen until touched (max 10 s)
    appClock.tick();
    // ...but never in the middle of a game run: it rings once the run ends
    if (!(g_currentApp == AppID::GAMES && appGames.isPlaying()) && appClock.takeTimerDone()) {
        if (g_menu.isActive()) { g_menu.hide(); g_menu.clearSelectedApp(); }
        switchApp(AppID::CLOCK);
        g_alarmUntil = millis() + 10000;   // then the Clock's own "time's up" stays on screen
    }
    if (g_alarmUntil && millis() > g_alarmUntil) g_alarmUntil = 0;
    g_display.display().invertDisplay(g_alarmUntil && (millis() / 400) % 2);

    if (g_touch.isTouching()) g_menu.keepAlive();

    // 5. Update logic
    if (g_menu.isActive()) {
        g_menu.update();
    } else {
        switch (g_currentApp) {
            case AppID::FACE: g_face.update(); break;
            case AppID::CLOCK: appClock.update(); break;
            case AppID::WEATHER: appWeather.update(); break;
            case AppID::WORLD_INFO: appWorldInfo.update(); break;
            case AppID::SERVER: appServer.update(); break;
            case AppID::GAMES: appGames.update(); break;
            case AppID::SETTINGS: appSettings.update(); break;
            default: break;
        }
    }
    
    // 6. Render
    if (g_display.isTransitioning()) {
        // Transition handles its own rendering blending the from-buffer with the current drawn buffer
        // So we still need to draw the current frame beneath it
    }
    
    if (g_menu.isActive()) {
        g_menu.render();
    } else {
        switch (g_currentApp) {
            case AppID::FACE: g_face.render(); break;
            case AppID::CLOCK: appClock.render(); break;
            case AppID::WEATHER: appWeather.render(); break;
            case AppID::WORLD_INFO: appWorldInfo.render(); break;
            case AppID::SERVER: appServer.render(); break;
            case AppID::GAMES: appGames.render(); break;
            case AppID::SETTINGS: appSettings.render(); break;
            default: break;
        }
    }
    
    // New owners: until the menu has been opened once, the face shows how to get there
    static bool menuSeen = g_storage.loadBool(NVS_KEY_MENU_SEEN, false);
    if (!menuSeen && g_menu.isActive()) { menuSeen = true; g_storage.saveBool(NVS_KEY_MENU_SEEN, true); }
    if (!menuSeen && g_currentApp == AppID::FACE && !g_menu.isActive() && !g_touch.isTouching() &&
        millis() > 6000 && (millis() / 1000) % 12 < 4) {
        Adafruit_SSD1306& d = g_display.display();
        int w = g_display.iconTextWidth("hold till \xFB") + 8;
        d.fillRoundRect((SCREEN_W - w) / 2, 54, w, 10, 3, SSD1306_BLACK);
        g_display.drawCenteredText("hold till \xFB", 55, 1);
    }

    // Back to the face after a while untouched; the Clock may stay up as a desk clock
    if (millis() - lastTouch > IDLE_RETURN_MS && !g_menu.isActive() && !g_alarmUntil &&
        g_currentApp != AppID::FACE && g_currentApp != AppID::CLOCK && !g_storage.getAutoCycle() &&
        !(g_currentApp == AppID::GAMES && appGames.isPlaying())) {
        switchApp(AppID::FACE);
    }

    drawHoldRing();

    // (display.show() is called by endFrame() on the next loop iteration)
}
