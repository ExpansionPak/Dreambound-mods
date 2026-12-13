// netplay's exports for other mods, copy this header
// api->import_fn("netplay.info") -> NetplayInfoFn
#ifndef NETPLAY_API_H
#define NETPLAY_API_H
#include <stdint.h>

enum { NETPLAY_OFF = 0, NETPLAY_LOBBY = 1, NETPLAY_SESSION = 2 };

typedef struct NetplayInfo {
    uint32_t size; // caller sets sizeof(NetplayInfo)
    uint32_t phase;
    char room[8];
    uint32_t players;
    uint32_t self; // index into names, 0xFF in a lobby
    char names[4][24];
} NetplayInfo;

// 0 = nothing filled
typedef int (*NetplayInfoFn)(NetplayInfo* out);
#endif
