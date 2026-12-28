// Pictures and texts of the assets folder, and the Dota config. The compiler puts them in the exe (#embed of C23).
#pragma once

static const unsigned char BANNER_DAY[] = {
#embed "../assets/banner_day.png"
};
static const unsigned char BANNER_NIGHT[] = {
#embed "../assets/banner_night.png"
};
static const unsigned char DIGITS[] = {
#embed "../assets/digits.png"
};
static const unsigned char PLANETS[] = {
#embed "../assets/planets.png"
};
static const unsigned char SUN[] = {
#embed "../assets/sun.png"
};
static const unsigned char MOON[] = {
#embed "../assets/moon.png"
};
static const unsigned char ICONS[] = {
#embed "../assets/icons.png"
};
static const unsigned char CHECKED[] = {
#embed "../assets/checked.png"
};
static const unsigned char UNCHECKED[] = {
#embed "../assets/unchecked.png"
};
static const unsigned char MIXED[] = {
#embed "../assets/mixed.png"
};

// texts end with a 0
static const char DEFAULT_REMINDERS[] = {
#embed "../assets/default.txt" suffix(, 0)
};
static const char HEROES[] = {
#embed "../assets/heroes.txt" suffix(, 0)
};
static const char DOTA_CONFIG[] = {
#embed "../gamestate_integration_runes.cfg" suffix(, 0)
};
