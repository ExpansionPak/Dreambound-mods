#pragma once
#include "dreamkit_abi.h"

namespace DkImpl {

bool AddActionHooks();

const char* Action(int slot);
int ActionCount();
const char* ActionName(int index);
int OnAction(DkActionFn fn, void* user);

} // namespace DkImpl
