#pragma once
#include <cstdint>

namespace Dk::Game {

namespace Hero {
constexpr uint32_t ctor = 0x804E58DC;
constexpr uint32_t dtor = 0x804E97D4;
constexpr uint32_t procMove = 0x804EA1A4;
constexpr uint32_t changeAbilityEnf = 0x804EB724;
constexpr uint32_t setDamageDirect = 0x804EB578;
constexpr uint32_t infoHeroPanel = 0x804EBC2C;
constexpr uint32_t kind = 84;
constexpr uint32_t index = 92;
constexpr uint32_t move = 164;
constexpr uint32_t hid = 220;
constexpr uint32_t abilityManager = 284;
constexpr uint32_t hitPoint = 308;
constexpr uint32_t itemCatcher = 316;
constexpr uint32_t carryItemUser = 332;
} // namespace Hero

namespace Enemy {
constexpr uint32_t ctor = 0x80372840;
constexpr uint32_t dtor = 0x80374DD0;
constexpr uint32_t procMove = 0x8037525C;
constexpr uint32_t dead = 0x803758D4;
constexpr uint32_t deadWithEffect = 0x803759C0;
constexpr uint32_t abilityKind = 52;
constexpr uint32_t location = 100;
constexpr uint32_t move = 108;
constexpr uint32_t hitPoint = 204;
constexpr uint32_t stateChanger = 396;
} // namespace Enemy

namespace EnemyDesc {
constexpr uint32_t kind = 0;
}

namespace Boss {
constexpr uint32_t ctor = 0x8024DDFC;
constexpr uint32_t dtor = 0x80250C00;
constexpr uint32_t procMove = 0x80251050;
constexpr uint32_t dead = 0x8025174C;
constexpr uint32_t isDead = 52;
constexpr uint32_t location = 444;
constexpr uint32_t move = 452;
constexpr uint32_t hitPoint = 540;
constexpr uint32_t stateChanger = 756;
} // namespace Boss

namespace BossDesc {
constexpr uint32_t kind = 4;
}

namespace Item {
constexpr uint32_t ctor = 0x805E1810;
constexpr uint32_t dtor = 0x805E2130;
constexpr uint32_t procMove = 0x805E24B4;
constexpr uint32_t deadWithEffect = 0x805E2A0C;
constexpr uint32_t setGotIt = 0x805E3150;
constexpr uint32_t kind = 20;
constexpr uint32_t location = 68;
constexpr uint32_t stateChanger = 228;
} // namespace Item

namespace ItemManager {
constexpr uint32_t chkCatchItem = 0x805E5134;
}

namespace CarryItem {
constexpr uint32_t ctor = 0x803320D4;
constexpr uint32_t dtor = 0x80333174;
constexpr uint32_t procMove = 0x80333698;
constexpr uint32_t deadWithEffect = 0x80333EFC;
constexpr uint32_t setUser = 0x80334098;
constexpr uint32_t clearUser = 0x803340D4;
constexpr uint32_t kind = 20;
constexpr uint32_t user = 92;
constexpr uint32_t location = 276;
constexpr uint32_t stateChanger = 444;
} // namespace CarryItem

namespace Move {
constexpr uint32_t updateLocation = 0x801A33CC;
constexpr uint32_t location = 0;
constexpr uint32_t velocity = 4;
} // namespace Move

namespace Location {
constexpr uint32_t pos = 0;
}

namespace Hid {
constexpr uint32_t hold = 4;
constexpr uint32_t trigger = 8;
} // namespace Hid

namespace AbilityManager {
constexpr uint32_t kind = 24;
}

namespace HitPoint {
constexpr uint32_t dec = 0x8034F59C;
constexpr uint32_t set = 0x8034F64C;
constexpr uint32_t now = 0;
constexpr uint32_t max = 4;
} // namespace HitPoint

namespace HeroPanel {
constexpr uint32_t lifeSetRate = 0x805C7A48;
}

namespace StateChangerBase {
constexpr uint32_t changeState = 0x807086D8;
constexpr uint32_t heroVtable = 0x807B5590;
constexpr uint32_t enemyVtable = 0x80797D98;
constexpr uint32_t bossVtable = 0x80771E00;
constexpr uint32_t itemVtable = 0x807CA6B8;
constexpr uint32_t carryItemVtable = 0x80788F70;
constexpr uint32_t callback = 4;
constexpr uint32_t currentState = 8;
} // namespace StateChangerBase

namespace StateCallback {
constexpr uint32_t hero = 4;
}

namespace Main {
constexpr uint32_t ctor = 0x80357CE8;
constexpr uint32_t dtor = 0x8035800C;
constexpr uint32_t updateMain = 0x803580D8;
} // namespace Main

namespace AppImpl {
constexpr uint32_t updateProcess = 0x801772F8;
}

namespace ModePanel {
constexpr uint32_t ctor = 0x80667BDC;
}

namespace Component {
constexpr uint32_t sceneChanger = 0x8023EB50;
}

namespace SceneChanger {
constexpr uint32_t changeDoor = 0x8035BA74;
constexpr uint32_t isSceneEnd = 2024;
} // namespace SceneChanger

namespace SequenceStep {
constexpr uint32_t RecipeCreate = 0x806FB3E0;
}

namespace Context {
constexpr uint32_t mapKind = 0x520;
}

namespace MapKind {
constexpr uint32_t table = 0x8072C850;
constexpr uint32_t entry = 20;
constexpr int count = 696;
} // namespace MapKind

} // namespace Dk::Game
