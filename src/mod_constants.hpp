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
constexpr int SPR_S_CLOSEBUTON   = 44;
constexpr int SPR_S_LINE_DECOR   = 55;
constexpr int SPR_S_OKNOKART     = 82;
constexpr int SPR_S_CARDCOUNTER  = 84;
constexpr int SPR_S_ITEMPANELDECORTOP = 104;
constexpr int SPR_S_ITEMPANELDECORBOT = 108;
constexpr int SPR_S_ENCYCLO_RAMKA = 113;
constexpr int SPR_S_NEWROAD       = 137;
constexpr int SPR_S_LANDS         = 194;
constexpr int SPR_S_LANDS_BUILD   = 198;
constexpr int SPR_S_LANDS_GLOW    = 199;
constexpr int SPR_S_CHECKBOX       = 279;
constexpr int SPR_S_RAMKAPERENOSKA = 284;
constexpr int SPR_S_CARD_FACE      = 301;
constexpr int SPR_S_BUTTON_LONG    = 804;
constexpr int SPR_S_BUTTON         = 828;
constexpr int SPR_S_BATTLESTATUSRAMKA = 853;
constexpr int SPR_S_BATTLEBOSSRAMKA   = 856;
constexpr int SPR_S_PODICONKISKILOW = 981;
constexpr int SPR_S_EMPTY_BEGUNOK  = 984;
constexpr int SPR_S_SMALLBUTTON    = 1103;
constexpr int SPR_S_CAMP_ENCYCLO_DIALOG = 123;
constexpr int SPR_S_TALKENCICLO         = 528;
constexpr int SPR_S_DIA_PORTRVAMP       = 1012;
constexpr int SPR_S_DIA_PORTRYOTA       = 1026;
constexpr int SPR_S_ENCYCLOMONSTERS     = 1082;
constexpr int SND_TALK_HERO             = 9;

constexpr int OBJ_O_DIALOG                   = 110;
constexpr int OBJ_O_RETREAT                  = 124;
constexpr int OBJ_O_DECK_CARD                = 136;
constexpr int OBJ_O_MENU_CLOSE_BUTTON        = 295;
constexpr int OBJ_O_CAMP_ENCYCLO             = 162;
constexpr int OBJ_O_CAMP_ENCYCLO_RAZDELBUTTON = 164;
constexpr int OBJ_O_CAMP_ENCYCLO_BUTTONS     = 165;
constexpr int OBJ_O_CAMP_ENCYCLO_ENEMYSPRITE = 166;
constexpr int OBJ_O_CAMP_ENCYCLO_DIALOG      = 169;
constexpr int OBJ_O_CAMP_ENCYCLO_RAZDELOPEN  = 170;
constexpr int OBJ_O_CAMP_ENCYCLO_BUTTON      = 183;
constexpr int OBJ_O_DEAD_MENU                = 196;
constexpr int OBJ_O_DEAD_BUTTON              = 197;
constexpr int OBJ_O_FIGHT_WINDOW             = 202;
constexpr int OBJ_O_FIGHT_ENEMY              = 204;
constexpr int OBJ_O_FIGHT_RANGE_ENEMY        = 205;
constexpr int OBJ_O_FIGHT_RANGE_ALLY         = 207;
constexpr int OBJ_O_FIGHT_BUFFS              = 208;
constexpr int OBJ_O_ARROWS                   = 211;
constexpr int OBJ_O_CARD                     = 219;
constexpr int OBJ_O_ENEMY                    = 220;
constexpr int OBJ_O_ROAD                     = 221;
constexpr int OBJ_O_TILE_REMEMBER            = 224;
constexpr int OBJ_O_NOT_ROAD                 = 262;
constexpr int OBJ_O_HERO                     = 263;

} // namespace CustomCardMod
