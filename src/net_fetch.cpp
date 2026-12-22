#include <Arduino.h>
#include <HTTPClient.h>
#include "net_fetch.h"

namespace {
enum State : uint8_t { IDLE, QUEUED, DONE };
volatile State   s_state = IDLE;   // main loop: IDLE->QUEUED, DONE->IDLE; task: QUEUED->DONE
FetchOwner       s_owner = FetchOwner::NONE;
String           s_url, s_body;
uint16_t         s_timeout = 3000;
bool             s_ok = false;
TaskHandle_t     s_task = nullptr;
unsigned long    s_doneAt = 0;

void fetchTask(void*) {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (s_state != QUEUED) continue;
        HTTPClient http;
        http.setTimeout(s_timeout);
        http.setConnectTimeout(s_timeout);
        s_ok = http.begin(s_url) && http.GET() == HTTP_CODE_OK;
        s_body = s_ok ? http.getString() : String();
        http.end();
        s_doneAt = millis();
        s_state = DONE;
    }
}
}

namespace NetFetch {
void begin() {
    // below the Arduino loop's priority (1) would starve it on the single-core C3; same priority time-slices
    if (!s_task) xTaskCreate(fetchTask, "fetch", 8192, nullptr, 1, &s_task);
}

bool busy() { return s_state != IDLE; }

bool pending(FetchOwner owner) { return s_state != IDLE && s_owner == owner; }

bool start(FetchOwner owner, const char* url, uint16_t timeoutMs) {
    bool abandoned = s_state == DONE && millis() - s_doneAt > 1000;
    if (!s_task || (s_state != IDLE && !abandoned)) return false;
    s_owner = owner;
    s_url = url;
    s_timeout = timeoutMs;
    s_state = QUEUED;
    xTaskNotifyGive(s_task);
    return true;
}

bool take(FetchOwner owner, bool& ok, const char*& body) {
    if (s_state != DONE || s_owner != owner) return false;
    ok = s_ok;
    body = s_body.c_str();
    s_owner = FetchOwner::NONE;
    s_state = IDLE;   // body buffer is only rewritten by the next start()
    return true;
}
}
