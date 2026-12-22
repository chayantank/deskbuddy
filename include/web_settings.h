#pragma once
// Settings page served by the buddy itself: http://deskbuddy.local/ (or its IP) from a phone.
namespace WebSettings {
    void begin();    // once Wi-Fi is up
    void handle();   // every loop while online
}
