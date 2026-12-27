#pragma once

#include <cstddef>
#include <cstdint>

namespace CustomCardMod {

// Loop Hero 1.155 fallback RVAs (original ImageBase = 0x00400000).
// The mod resolves these dynamically at runtime first via pattern scanning.
constexpr uintptr_t RVA_YYGMLFUNCS_TABLE   = 0x0169B6D4; // 0x01A9B6D4 - 0x00400000
constexpr uintptr_t RVA_YYCREATESTRING     = 0x0114DC80; // 0x0154DC80 - 0x00400000
constexpr uintptr_t RVA_YYERROR_SHOWDIALOG = 0x011C7FB0; // 0x015C7FB0 - 0x00400000

// Known Sprite & Object IDs from data.win
constexpr int SPR_S_BUILDINGMENU = 38;
constexpr int SPR_S_CAMP_BEGUNOK = 39;
constexpr int SPR_S_OKNOKART     = 82;
constexpr int SPR_S_CARDCOUNTER  = 84;
constexpr int SPR_S_NEWROAD      = 137;
constexpr int SPR_S_LANDS        = 194;
constexpr int SPR_S_LANDS_BUILD  = 198;
constexpr int SPR_S_LANDS_GLOW   = 199;
constexpr int SPR_S_CARD_FACE    = 301;

constexpr int OBJ_O_RETREAT       = 124;
constexpr int OBJ_O_DECK_CARD     = 136;
constexpr int OBJ_O_DEAD_MENU     = 196;
constexpr int OBJ_O_DEAD_BUTTON   = 197;
constexpr int OBJ_O_FIGHT_WINDOW  = 202;
constexpr int OBJ_O_FIGHT_ENEMY   = 204;
constexpr int OBJ_O_CARD          = 219;
constexpr int OBJ_O_ENEMY         = 220;
constexpr int OBJ_O_ROAD          = 221;
constexpr int OBJ_O_TILE_REMEMBER = 224;
constexpr int OBJ_O_NOT_ROAD      = 262;
constexpr int OBJ_O_HERO          = 263;

} // namespace CustomCardMod
