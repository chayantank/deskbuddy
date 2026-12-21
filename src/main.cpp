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

static void ring(float p) {   // corner ring, filled clockwise from 12 o'clock
    Adafruit_SSD1306& d = g_display.display();
    const int cx = 119, cy = 8, r = 6;
    d.fillCircle(cx, cy, r + 2, SSD1306_BLACK);
    d.drawCircle(cx, cy, r, SSD1306_WHITE);
    for (float a = 0; a < p * 2 * PI; a += 0.12f)
        d.drawLine(cx, cy, cx + (int)roundf(sinf(a) * r), cy - (int)roundf(cosf(a) * r), SSD1306_WHITE);
}

// While the pad is held: a ring fills for 0.5 s, then becomes a check = "let go to open/select".
// In a game the ring fills toward the 2 s hold that exits.
void drawHoldRing() {
    if (!g_touch.isTouching()) return;
    unsigned long held = g_touch.touchDuration();
    bool playing = g_currentApp == AppID::GAMES && appGames.inGame() && !g_menu.isActive();
    bool onFace = g_currentApp == AppID::FACE && !g_menu.isActive();
    if (playing) { if (held >= 700) ring((float)held / TOUCH_HOLD_MS); return; }
    if (held < 150 || (onFace && held >= TOUCH_HOLD_MS)) return;   // past 2 s on the face it's just petting
    if (held < TOUCH_LONG_PRESS_MS) { ring((float)(held - 150) / (TOUCH_LONG_PRESS_MS - 150)); return; }
    Adafruit_SSD1306& d = g_display.display();
    d.fillCircle(119, 8, 8, SSD1306_BLACK);
    d.fillCircle(119, 8, 6, SSD1306_WHITE);
    d.drawLine(116, 8, 118, 10, SSD1306_BLACK);
    d.drawLine(118, 10, 122, 6, SSD1306_BLACK);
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
            g_menu.handleTouch(ev == TouchEvent::HOLD ? TouchEvent::LONG_PRESS : ev);   // any long touch selects
        }
        else if (g_currentApp == AppID::FACE) {
            // Tap pets; hold + let go opens the menu like everywhere else; resting 2 s+ is a long pet
            if (ev == TouchEvent::TAP) g_face.onTouch();
            else if (ev == TouchEvent::LONG_PRESS) { g_face.setPetHold(0); g_display.captureScreen(); g_menu.show(); }
            else if (ev == TouchEvent::HOLD) g_face.onLongTouch();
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
