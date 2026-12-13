#pragma once
#include "dreamkit_abi.h"

#include <cstdint>

namespace DkImpl {

struct ItemSlot {
    uint32_t addr;
    bool carry;
    int kind;
    const char* action;
    int holder;
    bool remove;
};

ItemSlot* ItemOfChanger(uint32_t changer, bool carry);
void SetItemAction(ItemSlot* item, const char* action);
bool AddItemHooks();

int ItemExists(int id);
int ItemIsCarry(int id);
int ItemKind(int id);
const char* ItemName(int id);
const char* ItemKindName(int kind, int carry);
int ItemCount();
int ItemPosition(int id, DkVec3* out);
int ItemSetPosition(int id, const DkVec3* in);
const char* ItemAction(int id);
int ItemHolder(int id);
int ItemRemove(int id);
int OnItemSpawn(DkHeroFn fn, void* user);
int OnItemDespawn(DkHeroFn fn, void* user);
int OnItemCollect(DkValueFn fn, void* user);
int OnItemPickUp(DkValueFn fn, void* user);
int OnItemDrop(DkValueFn fn, void* user);

} // namespace DkImpl
