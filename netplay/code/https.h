#pragma once

#include <cstdint>
#include <string>
#include <vector>

// small posts on their own thread, one at a time
void HttpsStart(const std::string& url);
void HttpsPost(std::vector<uint8_t> body);
// next answer, false = none yet
bool HttpsTake(std::vector<uint8_t>& reply);
// window close: give the last post a moment
void HttpsFlush(int ms);
