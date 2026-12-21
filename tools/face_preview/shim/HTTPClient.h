#pragma once
// Harness: every GET returns the JSON in g_fakeBody
#include <sstream>
#include <string>
#define HTTP_CODE_OK 200
extern std::string g_fakeBody;
struct HTTPClient {
    std::istringstream in;
    bool begin(const char*) { in.str(g_fakeBody); in.clear(); return true; }
    bool begin(const std::string&) { in.str(g_fakeBody); in.clear(); return true; }
    void setTimeout(int) {}
    int GET() { return 200; }
    std::istream& getStream() { return in; }
    void end() {}
};
