// ============================================================================
// DeskBuddy — Main Application Entry
// ============================================================================
#include <Arduino.h>
#include "config.h"
#include "display_manager.h"
#include "touch_input.h"
#include "storage.h"
#include "face_renderer.h"
#include "menu_system.h"
#include "wifi_manager.h"
#include "time_service.h"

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
    
    g_touch.begin();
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

// What letting go after a press does on the current screen (shown while the pad is held)
static const char* pressAction() {
    if (g_menu.isActive()) return "OPEN";
    switch (g_currentApp) {
        case AppID::SETTINGS: return "CHANGE";
        case AppID::GAMES:    return "START";
        case AppID::CLOCK:    return "START/STOP";
        default:              return "REFRESH";
    }
}

// While the pad is held, say what will happen. Lists and apps: a corner ring fills in 0.5 s,
// then "LET GO: OPEN" appears with a bar that fills toward HOLD (back). Face: holding opens
// the menu. Games: holding leaves the game.
void drawHoldRing() {
    if (!g_touch.isTouching()) return;
    unsigned long held = g_touch.touchDuration();
    bool onFace = g_currentApp == AppID::FACE && !g_menu.isActive();
    bool playing = g_currentApp == AppID::GAMES && appGames.inGame() && !g_menu.isActive();
    if (held < (playing ? 700UL : 150UL)) return;
    Adafruit_SSD1306& d = g_display.display();

    if (onFace || playing) {   // one action only: hold to the end
        const int cx = 119, cy = 8, r = 6;
        float p = min(1.0f, (float)held / TOUCH_HOLD_MS);
        d.fillCircle(cx, cy, r + 2, SSD1306_BLACK);
        d.drawCircle(cx, cy, r, SSD1306_WHITE);
        for (float a = 0; a < p * 2 * PI; a += 0.12f)
            d.drawLine(cx, cy, cx + (int)roundf(sinf(a) * r), cy - (int)roundf(cosf(a) * r), SSD1306_WHITE);
        if (held >= 600) {
            d.fillRect(0, 54, SCREEN_W, 10, SSD1306_BLACK);
            g_display.drawCenteredText(onFace ? "keep holding: menu" : "keep holding: exit", 55, 1);
        }
        return;
    }

    if (held < TOUCH_LONG_PRESS_MS) {   // ring fills: "a press is coming"
        const int cx = 119, cy = 8, r = 6;
        float p = (float)(held - 150) / (TOUCH_LONG_PRESS_MS - 150);
        d.fillCircle(cx, cy, r + 2, SSD1306_BLACK);
        d.drawCircle(cx, cy, r, SSD1306_WHITE);
        for (float a = 0; a < p * 2 * PI; a += 0.12f)
            d.drawLine(cx, cy, cx + (int)roundf(sinf(a) * r), cy - (int)roundf(cosf(a) * r), SSD1306_WHITE);
        return;
    }
    // Ready: big inverted "LET GO: <action>", and a bar that fills toward "back"
    char buf[24];
    snprintf(buf, sizeof(buf), "LET GO: %s", pressAction());
    d.fillRect(0, 41, SCREEN_W, 23, SSD1306_BLACK);
    d.fillRoundRect(0, 41, SCREEN_W, 12, 3, SSD1306_WHITE);
    d.setTextColor(SSD1306_BLACK);
    g_display.drawCenteredText(buf, 43, 1);
    d.setTextColor(SSD1306_WHITE);
    g_display.drawCenteredText("keep holding: back", 54, 1);
    float back = min(1.0f, (float)(held - TOUCH_LONG_PRESS_MS) / (TOUCH_HOLD_MS - TOUCH_LONG_PRESS_MS));
    d.drawFastHLine(0, 63, (int)(back * SCREEN_W), SSD1306_WHITE);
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
    static unsigned long lastBackground = 0;
    if (millis() - lastBackground > 60000) { // Every minute
        appWeather.backgroundUpdate();
        lastBackground = millis();
    }
    
    // Auto-cycle tabs every 2 minutes (Clock -> Weather -> Info -> Server -> Face)
    static unsigned long lastAutoCycle = millis();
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

    // 4. Input: Face -> (long press) Menu -> (long press) App; HOLD goes back one level
    for (uint8_t i = 0; i < pendingN; i++) {
        TouchEvent ev = pending[i];
        lastAutoCycle = millis();   // any touch resets auto-cycle

        if (g_menu.isActive()) {
            if (ev == TouchEvent::HOLD) { g_menu.hide(); switchApp(AppID::FACE); }
            else g_menu.handleTouch(ev);
        }
        else if (g_currentApp == AppID::FACE) {
            // Any touch is petting; only a full hold opens the menu (there's nothing to go back to)
            if (ev == TouchEvent::TAP) g_face.onTouch();
            else if (ev == TouchEvent::LONG_PRESS) g_face.onLongTouch();
            else if (ev == TouchEvent::HOLD) { g_face.setPetHold(0); g_display.captureScreen(); g_menu.show(); }
        }
        else if (g_currentApp == AppID::GAMES && appGames.inGame()) {
            appGames.handleTouch(ev);   // PRESS = play, HOLD = back to the games list
        }
        else if (ev == TouchEvent::HOLD) {
            g_display.captureScreen();
            g_menu.show();
        }
        else if (ev != TouchEvent::PRESS) {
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
    
    drawHoldRing();

    // (display.show() is called by endFrame() on the next loop iteration)
}
