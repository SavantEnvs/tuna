#pragma once
#include <deque>
#include <string>
#include <vector>
namespace shim {
struct response {
    long code;
    std::string header;
    std::string body;
};
extern std::deque<response> queue; // responses replayed by curl_easy_perform, in order
extern std::vector<std::string> urls; // URLs requested (for the selftest)
}
