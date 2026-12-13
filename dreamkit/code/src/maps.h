#pragma once
#include "dreamkit_abi.h"

namespace DkImpl {

bool AddMapHooks();

int MapCount();
int MapCurrent();
const char* MapPath(int map);
const char* MapName(int map);
int MapFind(const char* path);
int Warp(int map, int entrance);
int WarpPending();
int OnMap(DkMapFn fn, void* user);
int OnUpdate(DkUpdateFn fn, void* user);

} // namespace DkImpl
