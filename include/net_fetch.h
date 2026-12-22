#pragma once
// One background HTTP GET at a time, so the screen keeps animating while the Pi answers.
// start() queues a request (false while another is in flight); take() hands the body back
// to the owner that asked once it is done; a result left uncollected for 1 s (its app was
// closed) is dropped by the next start(). The body stays valid until the next start().
enum class FetchOwner : uint8_t { NONE, WEATHER, INFO, SERVER };

namespace NetFetch {
    void begin();
    bool start(FetchOwner owner, const char* url, uint16_t timeoutMs);
    bool busy();
    bool pending(FetchOwner owner);   // owner has a request queued or a result waiting
    // true once owner's request finished; ok = HTTP 200, body = response text
    bool take(FetchOwner owner, bool& ok, const char*& body);
}
