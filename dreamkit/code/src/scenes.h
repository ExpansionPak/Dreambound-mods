#pragma once
#include "dreamkit_abi.h"

namespace DkImpl {

bool AddSceneHooks();

int OnFrame(DkUpdateFn fn, void* user);
int OnMainMenu(DkUpdateFn fn, void* user);

} // namespace DkImpl
