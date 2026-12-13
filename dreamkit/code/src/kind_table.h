#pragma once

namespace DkImpl {

constexpr int kEnemyKindCount = 147;
constexpr int kBossKindCount = 22;

const char* const kEnemyGameNames[] = {
    "sirkibble", "brontoburt", "waddledee", "bladeknight", "cappy", "hothead", "knucklejoe", "puppetdee",
    "armordee", "como", "gordo", "togekuki", "whippy", "pacto", "shotzo", "leafan", "waddledoo", "bouncy", "sparky",
    "needlous", "broomhatter", "scarfy", "nruff", "flamer", "tick", "watergalbo", "rocky", "bulby", "starman",
    "twister", "poppybrojr", "noddy", "cerulean", "blipper", "gigatzo", "babut", "glunk", "sisterbound", "rollball",
    "mumbies", "waddledee", "kabu", "waddledoo", "mopoo", "foley", "juckle", "bowby", "owgulf", "degout", "sheld",
    "lanzer", "chilly", "tsukikage", "pluid", "gemra", "wapodpod", "rollball", "gigatzo", "barbar", "barracu",
    "squishy", "clayn", "pierce", "searches", "walky", "elec", "waddledee", "waddledoo", "sodory", "galbo", "snowl",
    "aquarock", "waddledee", "gigatzo", "coconutbomb", "craby", "pacto", "barbar", "walf", "aquarock", "waddledee",
    "larpa", "liepa", "lupa", "leaper", "brontoburt", "armordee", "nruff", "degout", "scarfy", "carrydee",
    "rollball", "sandbag", "waddledee", "bouncy", "bowby", "sun", "sun", "sun", "rollball", "stareffect",
    "cappyhat", "lowperbullet", "lowperbullet", "lowperbullet", "lowperbullet", "whispyapple", "whispyapple",
    "doubterball", "doubterball", "doubtersnake", "doubtersnake", "doubterbomb", "parasol", "dubiorjr",
    "poppybrojrbomb", "grandlowperbullet", "zankibblecutter", "bonkersbomb", "dubiorspark", "metalgeneralball",
    "metalgeneralbit", "metalgeneralbomb", "metalgeneralmissile", "metalgeneralpatriot", "metalgeneralthunder",
    "fattybufferjr", "fattybufferwater", "fattybufferstalactite", "wapod", "goliathsnowball", "goliathiceball",
    "goliathicicle", "bombmachinemissile", "mahoroamagicball", "mahoroalowper", "mbossdead", "landiasingle",
    "landiasingle", "waddledee", "strikeboxbullet", "whispyapple", "metalgeneralmissile", "volcanorock",
    "mahoroahammer", "mahoroadead", "cappy",
};

const char* const kEnemyNames[] = {
    "Sir Kibble", "Bronto Burt", "Waddle Dee", "Blade Knight", "Cappy", "Hot Head", "Knuckle Joe",
    "Puppet Waddle Dee", "Armor Waddle Dee", "Como", "Gordo", "Totenga", "Whippy", "Pacto", "Shotzo", "Leafan",
    "Waddle Doo", "Bouncy", "Sparky", "Needlous", "Broom Hatter", "Scarfy", "Nruff", "Flamer", "Tick",
    "Water Galbo", "Rocky", "Bulby", "Starman", "Twister", "Poppy Bros. Jr.", "Noddy", "Cerulean", "Blipper",
    "Gigatzo", "Babut", "Glunk", "Bouncy Sis", "Rolling Ball", "Mumbies", "Waddle Dee", "Kabu", "Waddle Doo",
    "Mopoo", "Foley", "Jackle", "Bowby", "Owgulf", "Degout", "Shelt", "Lanzer", "Chilly", "Moonja", "Pluid",
    "Gemra", "Wapod Pot", "Rolling Ball", "Gigatzo", "Barbar", "Barracu", "Squishy", "Clayn", "Pierce", "Searches",
    "Walky", "Elec", "Waddle Dee", "Waddle Doo", "Sodory", "Galbo", "Snowl", "Aqua Rock", "Waddle Dee", "Gigatzo",
    "Coconut", "Craby", "Pacto", "Barbar", "Walf", "Aqua Rock", "Waddle Dee", "Darpa", "Dippa", "Dupa", "Leaper",
    "Bronto Burt", "Armor Waddle Dee", "Nruff", "Degout", "Scarfy", "Key Dee", "Rolling Ball", "Sandbag",
    "Waddle Dee", "Bouncy", "Bowby", "Sun", "Sun", "Sun", "Rolling Ball", "Star", "Cappy Hat", "Sphere Doomer Shot",
    "Sphere Doomer Shot", "Sphere Doomer Shot", "Sphere Doomer Shot", "Whispy Apple", "Whispy Apple",
    "Mr. Dooter Ball", "Mr. Dooter Ball", "Mr. Dooter Snake", "Mr. Dooter Snake", "Mr. Dooter Bomb", "Parasol",
    "Dubior Jr.", "Poppy Bros. Jr. Bomb", "Grand Doomer Shot", "Kibble Blade Cutter", "Bonkers Coconut",
    "Dubior Spark", "Metal General Ball", "Metal General Bit", "Metal General Bomb", "Metal General Missile",
    "Metal General Patriot", "Metal General Thunder", "Fatty Puffer Jr.", "Fatty Puffer Water",
    "Fatty Puffer Stalactite", "Wapod", "Goriath Snowball", "Goriath Iceball", "Goriath Icicle",
    "Bomb Machine Missile", "Magolor Magic Ball", "Magolor Doomer", "Mid-Boss Remains", "Landia Head",
    "Landia Head", "Waddle Dee", "Strike Box Shot", "Whispy Apple", "Metal General Missile", "Volcano Rock",
    "Magolor Hammer", "Magolor Remains", "Cappy",
};

const char* const kBossGameNames[] = {
    "lowper", "whispy", "gigantedge", "doubter", "watergalboros", "kingsdoo", "zankibble", "bonkers", "dubior",
    "grandlowper", "moundeath", "metalgeneral", "fattybuffer", "goliath", "roah", "mahoroabattle", "landia",
    "mahoroaroah", "mahoroabattle", "hrd", "galactaknight", "hrd3pilot",
};

const char* const kBossNames[] = {
    "Sphere Doomer", "Whispy Woods", "Gigant Edge", "Mr. Dooter", "Water Galboros", "King Doo", "Kibble Blade",
    "Bonkers", "Dubior", "Grand Doomer", "Moundo", "Metal General", "Fatty Puffer", "Goriath", "Lor Starcutter",
    "Magolor", "Landia", "Lor & Magolor", "Magolor Soul", "HR-D3", "Galacta Knight", "HR-D3 Pilot",
};

} // namespace DkImpl
