#include "mod_state.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace CustomCardMod {

// ---------------------------------------------------------------------------
// Camp Deck Builder & Vertical Multi-Row Scroll Helpers
// ---------------------------------------------------------------------------
bool PointInRect(double px, double py, double x1, double y1, double x2, double y2) {
    return px >= x1 && px <= x2 && py >= y1 && py <= y2;
}

double DeckViewportRight() {
    return DECK_VP_X2;
}

bool EnsureDeckScrollSurface() {
    if (g_DeckScrollSurf >= 0 &&
        YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(g_DeckScrollSurf))}).AsDouble() > 0.5) {
        return true;
    }
    g_DeckScrollSurf = YYTK::CallBuiltin("surface_create", {
        RValue::FromDouble(DECK_SURF_W),
        RValue::FromDouble(DECK_SURF_H)
    }).AsInt(-1);
    return g_DeckScrollSurf >= 0;
}

void FreeDeckScrollSurface() {
    if (g_DeckScrollSurf >= 0) {
        if (YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(g_DeckScrollSurf))}).AsDouble() > 0.5) {
            YYTK::CallBuiltin("surface_free", {RValue::FromDouble(static_cast<double>(g_DeckScrollSurf))});
        }
        g_DeckScrollSurf = -1;
    }
    g_DeckCardTargetPushed = false;
}

bool EnsureBottomBadgeSprite(CInstance* menuInst) {
    if (g_BottomBadgeSpr >= 0) return true;
    if (g_BottomBadgeAttempted) return false;
    g_BottomBadgeAttempted = true;

    double srcX = round(DECK_BADGE_X - g_DeckMenuX);
    double srcY = round(DECK_BADGE_Y - g_DeckMenuY);
    if (srcX < 0.0 || srcY < 0.0) {
        YYTK::Log(CLR_YELLOW, "Skipping bottom badge extract: invalid src (%.0f, %.0f)", srcX, srcY);
        return false;
    }

    int tmpSurf = YYTK::CallBuiltin("surface_create", {
        RValue::FromDouble(static_cast<double>(DECK_BADGE_W)),
        RValue::FromDouble(static_cast<double>(DECK_BADGE_H))
    }).AsInt(-1);
    if (tmpSurf < 0) return false;

    CInstance* drawSelf = menuInst ? menuInst : YYTK::GlobalInst();
    YYTK::CallBuiltin("surface_set_target", {RValue::FromDouble(static_cast<double>(tmpSurf))});
    YYTK::CallBuiltin("draw_clear_alpha", {RValue::FromDouble(0.0), RValue::FromDouble(0.0)});
    YYTK::CallBuiltin("draw_sprite_part", {
        RValue::FromDouble(static_cast<double>(SPR_S_OKNOKART)),
        RValue::FromDouble(0.0),
        RValue::FromDouble(srcX),
        RValue::FromDouble(srcY),
        RValue::FromDouble(static_cast<double>(DECK_BADGE_W)),
        RValue::FromDouble(static_cast<double>(DECK_BADGE_H)),
        RValue::FromDouble(0.0),
        RValue::FromDouble(0.0)
    }, drawSelf, drawSelf);
    YYTK::CallBuiltin("surface_reset_target", {});

    int totalBytes = DECK_BADGE_W * DECK_BADGE_H * 4;
    int buf = YYTK::CallBuiltin("buffer_create", {
        RValue::FromDouble(static_cast<double>(totalBytes)),
        RValue::FromDouble(0.0), // buffer_fixed
        RValue::FromDouble(1.0)  // alignment 1
    }).AsInt(-1);

    if (buf >= 0) {
        YYTK::CallBuiltin("buffer_get_surface", {
            RValue::FromDouble(static_cast<double>(buf)),
            RValue::FromDouble(static_cast<double>(tmpSurf)),
            RValue::FromDouble(0.0)
        });

        std::vector<uint8_t> px(static_cast<size_t>(totalBytes), 0);
        for (int i = 0; i < totalBytes; ++i) {
            px[static_cast<size_t>(i)] = static_cast<uint8_t>(
                YYTK::CallBuiltin("buffer_peek", {
                    RValue::FromDouble(static_cast<double>(buf)),
                    RValue::FromDouble(static_cast<double>(i)),
                    RValue::FromDouble(1.0) // buffer_u8
                }).AsInt(0) & 0xFF
            );
        }

        // Sample exterior red-slate color from top-left pixel (expected near RGB(96, 34, 23))
        int refR = px[0];
        int refG = px[1];
        int refB = px[2];
        auto isExteriorRed = [&](int x, int y) -> bool {
            size_t o = static_cast<size_t>((y * DECK_BADGE_W + x) * 4);
            if (px[o + 3] < 128) return false;
            return abs(static_cast<int>(px[o + 0]) - refR) <= 8 &&
                   abs(static_cast<int>(px[o + 1]) - refG) <= 8 &&
                   abs(static_cast<int>(px[o + 2]) - refB) <= 8;
        };

        std::vector<uint8_t> vis(static_cast<size_t>(DECK_BADGE_W * DECK_BADGE_H), 0);
        std::vector<int> q;
        q.reserve(static_cast<size_t>(DECK_BADGE_W * DECK_BADGE_H));

        for (int x = 0; x < DECK_BADGE_W; ++x) {
            if (isExteriorRed(x, 0)) {
                vis[static_cast<size_t>(x)] = 1;
                q.push_back(x);
            }
        }
        // Also seed side columns at y=0..18 in case specks cut off a corner
        for (int y = 1; y < DECK_BADGE_H; ++y) {
            for (int x : {0, DECK_BADGE_W - 1}) {
                size_t vi = static_cast<size_t>(y * DECK_BADGE_W + x);
                if (!vis[vi] && isExteriorRed(x, y)) {
                    vis[vi] = 1;
                    q.push_back(y * DECK_BADGE_W + x);
                }
            }
        }

        size_t head = 0;
        const int dx[4] = {-1, 1, 0, 0};
        const int dy[4] = {0, 0, -1, 1};
        while (head < q.size()) {
            int cur = q[head++];
            int cx = cur % DECK_BADGE_W;
            int cy = cur / DECK_BADGE_W;
            size_t o = static_cast<size_t>(cur * 4);
            px[o + 0] = 0;
            px[o + 1] = 0;
            px[o + 2] = 0;
            px[o + 3] = 0;

            for (int d = 0; d < 4; ++d) {
                int nx = cx + dx[d];
                int ny = cy + dy[d];
                if (nx < 0 || nx >= DECK_BADGE_W || ny < 0 || ny >= DECK_BADGE_H) continue;
                size_t ni = static_cast<size_t>(ny * DECK_BADGE_W + nx);
                if (!vis[ni] && isExteriorRed(nx, ny)) {
                    vis[ni] = 1;
                    q.push_back(ny * DECK_BADGE_W + nx);
                }
            }
        }

        for (int i = 0; i < DECK_BADGE_W * DECK_BADGE_H; ++i) {
            if (!vis[static_cast<size_t>(i)]) continue;
            int o = i * 4;
            for (int c = 0; c < 4; ++c) {
                YYTK::CallBuiltin("buffer_poke", {
                    RValue::FromDouble(static_cast<double>(buf)),
                    RValue::FromDouble(static_cast<double>(o + c)),
                    RValue::FromDouble(1.0), // buffer_u8
                    RValue::FromDouble(0.0)
                });
            }
        }

        YYTK::CallBuiltin("buffer_set_surface", {
            RValue::FromDouble(static_cast<double>(buf)),
            RValue::FromDouble(static_cast<double>(tmpSurf)),
            RValue::FromDouble(0.0)
        });
        YYTK::CallBuiltin("buffer_delete", {RValue::FromDouble(static_cast<double>(buf))});
    }

    g_BottomBadgeSpr = YYTK::CallBuiltin("sprite_create_from_surface", {
        RValue::FromDouble(static_cast<double>(tmpSurf)),
        RValue::FromDouble(0.0),
        RValue::FromDouble(0.0),
        RValue::FromDouble(static_cast<double>(DECK_BADGE_W)),
        RValue::FromDouble(static_cast<double>(DECK_BADGE_H)),
        RValue::FromBool(false),
        RValue::FromBool(false),
        RValue::FromDouble(0.0),
        RValue::FromDouble(0.0)
    }).AsInt(-1);

    YYTK::CallBuiltin("surface_free", {RValue::FromDouble(static_cast<double>(tmpSurf))});
    YYTK::Log(CLR_AQUA, "Extracted bottom badge contour sprite -> spr=%d (menuOrigin=%.0f,%.0f src=%.0f,%.0f)",
              g_BottomBadgeSpr, g_DeckMenuX, g_DeckMenuY, srcX, srcY);
    return g_BottomBadgeSpr >= 0;
}

bool EnsureBottomBadgeLiveSurface() {
    if (g_BottomBadgeLiveSurf >= 0 &&
        YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(g_BottomBadgeLiveSurf))}).AsDouble() > 0.5) {
        return true;
    }
    g_BottomBadgeLiveSurf = YYTK::CallBuiltin("surface_create", {
        RValue::FromDouble(static_cast<double>(DECK_BADGE_W)),
        RValue::FromDouble(static_cast<double>(DECK_BADGE_H))
    }).AsInt(-1);
    return g_BottomBadgeLiveSurf >= 0;
}

void FreeBottomBadgeLiveSurface() {
    if (g_BottomBadgeLiveSurf >= 0) {
        if (YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(g_BottomBadgeLiveSurf))}).AsDouble() > 0.5) {
            YYTK::CallBuiltin("surface_free", {RValue::FromDouble(static_cast<double>(g_BottomBadgeLiveSurf))});
        }
        g_BottomBadgeLiveSurf = -1;
    }
    g_BottomBadgeCapturedThisFrame = false;
}

bool CaptureLiveBottomBadge(CInstance* menuInst) {
    g_BottomBadgeCapturedThisFrame = false;
    if (g_BottomBadgeSpr < 0 || !EnsureBottomBadgeLiveSurface()) return false;

    int srcSurf = YYTK::CallBuiltin("surface_get_target", {}).AsInt(-1);
    if (srcSurf < 0 ||
        YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(srcSurf))}).AsDouble() < 0.5) {
        srcSurf = YYTK::GetGlobalVar("application_surface").AsInt(-1);
    }
    if (srcSurf < 0 ||
        YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(srcSurf))}).AsDouble() < 0.5) {
        return false;
    }

    double appW = YYTK::CallBuiltin("surface_get_width",  {RValue::FromDouble(static_cast<double>(srcSurf))}).AsDouble(640.0);
    double appH = YYTK::CallBuiltin("surface_get_height", {RValue::FromDouble(static_cast<double>(srcSurf))}).AsDouble(360.0);
    double camX = 0.0, camY = 0.0, camW = 640.0, camH = 360.0;
    double cam = YYTK::CallBuiltin("view_get_camera", {RValue::FromDouble(0.0)}).AsDouble(-1.0);
    if (cam >= 0.0) {
        double cw = YYTK::CallBuiltin("camera_get_view_width",  {RValue::FromDouble(cam)}).AsDouble(640.0);
        double ch = YYTK::CallBuiltin("camera_get_view_height", {RValue::FromDouble(cam)}).AsDouble(360.0);
        if (cw > 1.0 && ch > 1.0) {
            camX = YYTK::CallBuiltin("camera_get_view_x", {RValue::FromDouble(cam)}).AsDouble(0.0);
            camY = YYTK::CallBuiltin("camera_get_view_y", {RValue::FromDouble(cam)}).AsDouble(0.0);
            camW = cw;
            camH = ch;
        }
    }
    double sx = (appW > 1.0 && camW > 1.0) ? (appW / camW) : 1.0;
    double sy = (appH > 1.0 && camH > 1.0) ? (appH / camH) : 1.0;
    double partL = (DECK_BADGE_X - camX) * sx;
    double partT = (DECK_BADGE_Y - camY) * sy;
    double partW = static_cast<double>(DECK_BADGE_W) * sx;
    double partH = static_cast<double>(DECK_BADGE_H) * sy;

    if (!g_LoggedBadgeLiveCapture) {
        YYTK::Log(CLR_AQUA, "Captured live bottom badge: srcSurf=%d (%.0fx%.0f) cam=(%.0f,%.0f %.0fx%.0f) scale=(%.2f,%.2f)",
                  srcSurf, appW, appH, camX, camY, camW, camH, sx, sy);
        g_LoggedBadgeLiveCapture = true;
    }

    CInstance* drawSelf = menuInst ? menuInst : YYTK::GlobalInst();
    RValue prevColor     = YYTK::CallBuiltin("draw_get_color", {});
    RValue prevAlpha     = YYTK::CallBuiltin("draw_get_alpha", {});
    RValue prevTexFilter = YYTK::CallBuiltin("gpu_get_texfilter", {});

    YYTK::CallBuiltin("surface_set_target", {RValue::FromDouble(static_cast<double>(g_BottomBadgeLiveSurf))});
    YYTK::CallBuiltin("gpu_set_texfilter", {RValue::FromBool(false)});
    YYTK::CallBuiltin("gpu_set_blendmode", {RValue::FromDouble(0.0)}); // bm_normal
    YYTK::CallBuiltin("draw_clear_alpha", {RValue::FromDouble(0.0), RValue::FromDouble(1.0)});
    YYTK::CallBuiltin("draw_set_alpha", {RValue::FromDouble(1.0)});
    YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(16777215.0)});
    YYTK::CallBuiltin("draw_surface_part_ext", {
        RValue::FromDouble(static_cast<double>(srcSurf)),
        RValue::FromDouble(partL),
        RValue::FromDouble(partT),
        RValue::FromDouble(partW),
        RValue::FromDouble(partH),
        RValue::FromDouble(0.0),
        RValue::FromDouble(0.0),
        RValue::FromDouble(1.0 / sx),
        RValue::FromDouble(1.0 / sy),
        RValue::FromDouble(16777215.0),
        RValue::FromDouble(1.0)
    });
    // Multiply RGBA by g_BottomBadgeSpr's alpha (0 outside badge silhouette, 1 inside)
    YYTK::CallBuiltin("gpu_set_blendmode_ext", {
        RValue::FromDouble(1.0), // bm_zero
        RValue::FromDouble(5.0)  // bm_src_alpha
    });
    YYTK::CallBuiltin("draw_sprite", {
        RValue::FromDouble(static_cast<double>(g_BottomBadgeSpr)),
        RValue::FromDouble(0.0),
        RValue::FromDouble(0.0),
        RValue::FromDouble(0.0)
    }, drawSelf, drawSelf);
    YYTK::CallBuiltin("gpu_set_blendmode", {RValue::FromDouble(0.0)}); // bm_normal
    YYTK::CallBuiltin("gpu_set_texfilter", {prevTexFilter});
    YYTK::CallBuiltin("surface_reset_target", {});

    YYTK::CallBuiltin("draw_set_color", {prevColor});
    YYTK::CallBuiltin("draw_set_alpha", {prevAlpha});
    g_BottomBadgeCapturedThisFrame = true;
    return true;
}

void ResetDeckVerticalScrollState() {
    FreeDeckScrollSurface();
    FreeBottomBadgeLiveSurface();
    if (g_BottomBadgeSpr >= 0) {
        YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(g_BottomBadgeSpr))});
        g_BottomBadgeSpr = -1;
    }
    g_BottomBadgeAttempted = false;
    g_LoggedBadgeLiveCapture = false;
    g_LoggedDeckMenuGeom = false;
    for (int g = 0; g < DECK_GROUP_COUNT; ++g) {
        g_DeckGroups[g].cardTypeKey = DeckMenuTypeKeyForGroup(g);
        g_DeckGroups[g].contentTopY = DECK_TOP_Y + g * (67.0 + DECK_GROUP_GAP);
        g_DeckGroups[g].contentHeight = 67.0;
        g_DeckGroups[g].firstCardTop = g_DeckGroups[g].contentTopY + 4.0;
        g_DeckGroups[g].lastCardBot = g_DeckGroups[g].contentTopY + 61.0;
        g_DeckGroups[g].subRows = 1;
        g_DeckGroups[g].cards.clear();
        g_DeckTypeMax[g] = 0;
        g_DeckTypeTake[g] = 0;
        g_DeckTypeMin[g] = 0;
    }
    g_DeckLayoutReady = false;
    g_DeckMenuActive = false;
    g_DeckScrollY = 0.0;
    g_DeckTargetScrollY = 0.0;
    g_DeckContentHeight = DECK_VP_H;
    g_DeckMaxScrollY = 0.0;
    g_DeckVScrollDragging = false;
    g_DeckDragGrabOffset = 0.0;
    g_DeckVisibleCardCount = 0;
    g_DeckCardsDrawnThisFrame = 0;
    g_DeckSurfaceBlittedThisFrame = false;
    g_LoggedDeckCounters = false;
}

void ApplyDeckVerticalPositions() {
    g_DeckVisibleCardCount = 0;
    double scrollInt = round(g_DeckScrollY);

    for (int g = 0; g < DECK_GROUP_COUNT; ++g) {
        for (const auto& entry : g_DeckGroups[g].cards) {
            if (YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(entry.instId)}).AsDouble() < 0.5) continue;
            double sy = entry.layoutY - scrollInt;
            double cardTop = sy - 58.0;
            double cardBot = sy + 2.0;
            if (cardBot <= DECK_VP_Y1 || cardTop >= DECK_VP_Y2) {
                YYTK::SetInstVar(entry.instId, "visible", RValue::FromDouble(0.0));
                YYTK::SetInstVar(entry.instId, "x",  RValue::FromDouble(-500.0));
                YYTK::SetInstVar(entry.instId, "xx", RValue::FromDouble(-500.0));
                YYTK::SetInstVar(entry.instId, "y",  RValue::FromDouble(sy));
                YYTK::SetInstVar(entry.instId, "yy", RValue::FromDouble(sy));
            } else {
                YYTK::SetInstVar(entry.instId, "visible", RValue::FromDouble(1.0));
                YYTK::SetInstVar(entry.instId, "x",  RValue::FromDouble(entry.layoutX));
                YYTK::SetInstVar(entry.instId, "xx", RValue::FromDouble(entry.layoutX));
                YYTK::SetInstVar(entry.instId, "y",  RValue::FromDouble(sy));
                YYTK::SetInstVar(entry.instId, "yy", RValue::FromDouble(sy));
                ++g_DeckVisibleCardCount;
            }
        }
    }
}

void CaptureDeckMenuGroups() {
    for (int g = 0; g < DECK_GROUP_COUNT; ++g) {
        g_DeckGroups[g].cardTypeKey = DeckMenuTypeKeyForGroup(g);
        g_DeckGroups[g].cards.clear();
    }

    int count = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD))}).AsInt(0);
    if (count <= 0) {
        g_DeckLayoutReady = false;
        return;
    }

    struct RawCard {
        double instId;
        double xx;
        int cid;
    };
    std::vector<RawCard> rawGroups[DECK_GROUP_COUNT];

    for (int i = 0; i < count; ++i) {
        double instId = YYTK::CallBuiltin("instance_find", {
            RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD)),
            RValue::FromDouble(static_cast<double>(i))
        }).AsDouble(-1.0);
        if (instId <= 0.0) continue;

        int ctype = YYTK::GetInstVar(instId, "card_type").AsInt(-1);
        int grp = DeckMenuGroupForCardType(ctype);
        if (grp < 0 || grp >= DECK_GROUP_COUNT) continue;

        double xx = YYTK::GetInstVar(instId, "xx").AsDouble(-1.0);
        if (xx < 0.0) xx = YYTK::GetInstVar(instId, "x").AsDouble(0.0);
        int cid = YYTK::GetInstVar(instId, "card_index").AsInt(-1);
        rawGroups[grp].push_back({instId, xx, cid});
    }

    int cols = (g_DeckCardsPerRow >= 6 && g_DeckCardsPerRow <= 9) ? g_DeckCardsPerRow : 9;
    double curTopY = DECK_TOP_Y;

    for (int g = 0; g < DECK_GROUP_COUNT; ++g) {
        auto& vec = rawGroups[g];
        std::sort(vec.begin(), vec.end(), [](const RawCard& a, const RawCard& b) {
            if (fabs(a.xx - b.xx) > 1.0) return a.xx < b.xx;
            return a.cid < b.cid;
        });

        DeckGroupLayout& grp = g_DeckGroups[g];
        grp.cardTypeKey = DeckMenuTypeKeyForGroup(g);
        grp.contentTopY = curTopY;

        int n = static_cast<int>(vec.size());
        grp.subRows = std::max(1, (n + cols - 1) / cols);
        grp.contentHeight = 67.0 + static_cast<double>(grp.subRows - 1) * DECK_ROW_PITCH;
        // s_card_deck (41x58, orig y=55) spans [y - 55, y + 2]; Golden cards are 57px tall [y - 54, y + 2].
        // Using +59 (and +58 for Golden) aligns every group's card top to curTopY + 4 and gives an exact
        // 11px gap above and 11px gap below every 1px black divider across all 4 group boundaries.
        double firstRowY = (g == 4) ? (curTopY + 58.0) : (curTopY + 59.0);
        grp.firstCardTop = (g == 4) ? (firstRowY - 54.0) : (firstRowY - 55.0);
        grp.lastCardBot  = firstRowY + static_cast<double>(grp.subRows - 1) * DECK_ROW_PITCH + 2.0;

        grp.cards.reserve(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) {
            int col = i % cols;
            int row = i / cols;
            DeckCardEntry e;
            e.instId = vec[i].instId;
            e.cid = vec[i].cid;
            e.layoutX = DECK_BASE_X + static_cast<double>(col) * DECK_DX_STEP;
            e.layoutY = firstRowY + static_cast<double>(row) * DECK_ROW_PITCH;
            grp.cards.push_back(e);
        }

        curTopY += grp.contentHeight;
        if (g + 1 < DECK_GROUP_COUNT) {
            curTopY += DECK_GROUP_GAP;
        }
    }

    g_DeckContentHeight = (curTopY - DECK_VP_Y1) + DECK_BOTTOM_PAD;
    g_DeckMaxScrollY = std::max(0.0, g_DeckContentHeight - DECK_VP_H);
    if (g_DeckScrollY < 0.0) g_DeckScrollY = 0.0;
    if (g_DeckScrollY > g_DeckMaxScrollY) g_DeckScrollY = g_DeckMaxScrollY;
    if (g_DeckTargetScrollY < 0.0) g_DeckTargetScrollY = 0.0;
    if (g_DeckTargetScrollY > g_DeckMaxScrollY) g_DeckTargetScrollY = g_DeckMaxScrollY;

    g_DeckLayoutReady = true;
    ApplyDeckVerticalPositions();
}

void UpdateDeckVerticalScrollInput() {
    if (!g_DeckLayoutReady) return;

    double mx = YYTK::CallBuiltin("device_mouse_x", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
    double my = YYTK::CallBuiltin("device_mouse_y", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
    bool wheelUp   = YYTK::CallBuiltin("mouse_wheel_up",   {}).AsDouble() > 0.5;
    bool wheelDown = YYTK::CallBuiltin("mouse_wheel_down", {}).AsDouble() > 0.5;
    bool mbPressed = YYTK::CallBuiltin("mouse_check_button_pressed", {RValue::FromDouble(1.0)}).AsDouble() > 0.5;
    bool mbHeld    = YYTK::CallBuiltin("mouse_check_button",         {RValue::FromDouble(1.0)}).AsDouble() > 0.5;

    if (!mbHeld) {
        g_DeckVScrollDragging = false;
    }

    if (g_DeckMaxScrollY > 0.5) {
        double usableH = std::max(1.0, (DECK_SB_TRACK_Y2 - DECK_SB_TRACK_Y1) - DECK_SB_THUMB_H);
        double thumbY = DECK_SB_TRACK_Y1 + usableH * (g_DeckScrollY / g_DeckMaxScrollY);

        if ((wheelUp || wheelDown) && PointInRect(mx, my, 19.0, 35.0, 505.0, 325.0)) {
            if (wheelUp)   g_DeckTargetScrollY -= 32.0;
            if (wheelDown) g_DeckTargetScrollY += 32.0;
        }

        if (mbPressed) {
            if (PointInRect(mx, my, DECK_SB_X - 1.0, thumbY - 1.0, DECK_SB_X + DECK_SB_W + 1.0, thumbY + DECK_SB_THUMB_H + 1.0)) {
                g_DeckVScrollDragging = true;
                g_DeckDragGrabOffset = my - thumbY;
            } else if (PointInRect(mx, my, DECK_SB_X - 1.0, DECK_SB_TRACK_Y1, DECK_SB_X + DECK_SB_W + 1.0, DECK_SB_TRACK_Y2)) {
                double t = (my - DECK_SB_THUMB_H * 0.5 - DECK_SB_TRACK_Y1) / usableH;
                if (t < 0.0) t = 0.0;
                if (t > 1.0) t = 1.0;
                g_DeckTargetScrollY = t * g_DeckMaxScrollY;
                g_DeckVScrollDragging = true;
                g_DeckDragGrabOffset = DECK_SB_THUMB_H * 0.5;
            }
        }

        if (g_DeckVScrollDragging && mbHeld) {
            double t = (my - g_DeckDragGrabOffset - DECK_SB_TRACK_Y1) / usableH;
            if (t < 0.0) t = 0.0;
            if (t > 1.0) t = 1.0;
            g_DeckScrollY = t * g_DeckMaxScrollY;
            g_DeckTargetScrollY = g_DeckScrollY;
        } else {
            if (g_DeckTargetScrollY < 0.0) g_DeckTargetScrollY = 0.0;
            if (g_DeckTargetScrollY > g_DeckMaxScrollY) g_DeckTargetScrollY = g_DeckMaxScrollY;
            double diff = g_DeckTargetScrollY - g_DeckScrollY;
            if (fabs(diff) < 0.5) {
                g_DeckScrollY = g_DeckTargetScrollY;
            } else {
                g_DeckScrollY += diff * 0.35;
            }
        }
    } else {
        g_DeckScrollY = 0.0;
        g_DeckTargetScrollY = 0.0;
        g_DeckVScrollDragging = false;
    }

    if (g_DeckScrollY < 0.0) g_DeckScrollY = 0.0;
    if (g_DeckScrollY > g_DeckMaxScrollY) g_DeckScrollY = g_DeckMaxScrollY;
    if (g_DeckTargetScrollY < 0.0) g_DeckTargetScrollY = 0.0;
    if (g_DeckTargetScrollY > g_DeckMaxScrollY) g_DeckTargetScrollY = g_DeckMaxScrollY;

    ApplyDeckVerticalPositions();
}

void RefreshDeckCounters(CInstance* menuInst) {
    if (!menuInst) return;
    RValue arrMax  = YYTK::GetInstVar(menuInst, "type_card_max");
    RValue arrTake = YYTK::GetInstVar(menuInst, "type_card_take");
    RValue arrMin  = YYTK::GetInstVar(menuInst, "type_card_min");
    bool hasMax  = ((arrMax.Kind  & 0x0FFFFFF) == VALUE_ARRAY);
    bool hasTake = ((arrTake.Kind & 0x0FFFFFF) == VALUE_ARRAY);
    bool hasMin  = ((arrMin.Kind  & 0x0FFFFFF) == VALUE_ARRAY);

    for (int g = 0; g < DECK_GROUP_COUNT; ++g) {
        int key = DeckMenuTypeKeyForGroup(g);
        if (key < 0) continue; // Group 4 (Golden) uses star medallion instead of counts
        if (hasMax)  g_DeckTypeMax[g]  = YYTK::CallBuiltin("array_get", {arrMax,  RValue::FromDouble(static_cast<double>(key))}).AsInt(0);
        if (hasTake) g_DeckTypeTake[g] = YYTK::CallBuiltin("array_get", {arrTake, RValue::FromDouble(static_cast<double>(key))}).AsInt(0);
        if (hasMin)  g_DeckTypeMin[g]  = YYTK::CallBuiltin("array_get", {arrMin,  RValue::FromDouble(static_cast<double>(key))}).AsInt(0);

        if (!hasTake) {
            int activeCnt = 0;
            for (const auto& e : g_DeckGroups[g].cards) {
                if (YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(e.instId)}).AsDouble() > 0.5 &&
                    YYTK::GetInstVar(e.instId, "activate").AsDouble(0.0) > 0.5) {
                    ++activeCnt;
                }
            }
            g_DeckTypeTake[g] = activeCnt;
        }
    }

    g_DeckCardMin = YYTK::GetInstVar(menuInst, "card_min").AsInt(g_DeckCardMin);
    g_DeckSum     = YYTK::GetInstVar(menuInst, "deck_sum").AsInt(g_DeckSum);
    g_DeckCardMax = YYTK::GetInstVar(menuInst, "card_max").AsInt(g_DeckCardMax);

    if (!g_LoggedDeckCounters) {
        YYTK::Log(CLR_AQUA,
                  "Deck counters (hasArr=%d/%d/%d): Road=%d/%d/%d Roadside=%d/%d/%d Land=%d/%d/%d Spec=%d/%d/%d Gold=%zu cards Total=%d/%d/%d",
                  hasMax ? 1 : 0, hasTake ? 1 : 0, hasMin ? 1 : 0,
                  g_DeckTypeMax[0], g_DeckTypeTake[0], g_DeckTypeMin[0],
                  g_DeckTypeMax[1], g_DeckTypeTake[1], g_DeckTypeMin[1],
                  g_DeckTypeMax[2], g_DeckTypeTake[2], g_DeckTypeMin[2],
                  g_DeckTypeMax[3], g_DeckTypeTake[3], g_DeckTypeMin[3],
                  g_DeckGroups[4].cards.size(),
                  g_DeckCardMin, g_DeckSum, g_DeckCardMax);
        g_LoggedDeckCounters = true;
    }
}

void BeginDeckScrollSurfaceFrame(CInstance* menuInst) {
    g_DeckMenuActive = true;
    if (menuInst) {
        g_DeckMenuX = YYTK::GetInstVar(menuInst, "x").AsDouble(12.0);
        g_DeckMenuY = YYTK::GetInstVar(menuInst, "y").AsDouble(10.0);
        if (!g_LoggedDeckMenuGeom) {
            YYTK::Log(CLR_AQUA, "o_camp_deck_menu origin = (%.0f, %.0f)", g_DeckMenuX, g_DeckMenuY);
            g_LoggedDeckMenuGeom = true;
        }
    }
    if (!g_DeckLayoutReady) {
        CaptureDeckMenuGroups();
    }
    RefreshDeckCounters(menuInst);
    EnsureBottomBadgeSprite(menuInst);
    CaptureLiveBottomBadge(menuInst);

    RValue prevColor  = YYTK::CallBuiltin("draw_get_color", {});
    RValue prevAlpha  = YYTK::CallBuiltin("draw_get_alpha", {});
    RValue prevHalign = YYTK::CallBuiltin("draw_get_halign", {});
    RValue prevValign = YYTK::CallBuiltin("draw_get_valign", {});
    RValue prevFont   = YYTK::CallBuiltin("draw_get_font", {});

    auto drawRect = [](double x1, double y1, double x2, double y2, bool outline, double col) {
        YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(col)});
        YYTK::CallBuiltin("draw_rectangle", {
            RValue::FromDouble(x1), RValue::FromDouble(y1),
            RValue::FromDouble(x2), RValue::FromDouble(y2),
            RValue::FromBool(outline)
        });
    };

    CInstance* drawSelf = menuInst ? menuInst : YYTK::GlobalInst();

    // Draw Loop Hero's native s_buildingmenu interior (flat untextured red slate +
    // crisp 1px black border + real grey stone scrollbar backdrop channel).
    YYTK::CallBuiltin("draw_set_alpha", {RValue::FromDouble(1.0)});
    YYTK::CallBuiltin("draw_sprite_part", {
        RValue::FromDouble(static_cast<double>(SPR_S_BUILDINGMENU)),
        RValue::FromDouble(0.0),
        RValue::FromDouble(7.0),
        RValue::FromDouble(24.0),
        RValue::FromDouble(487.0),
        RValue::FromDouble(292.0),
        RValue::FromDouble(g_DeckMenuX + 7.0),
        RValue::FromDouble(g_DeckMenuY + 24.0)
    }, drawSelf, drawSelf);

    if (EnsureDeckScrollSurface()) {
        YYTK::CallBuiltin("surface_set_target", {RValue::FromDouble(static_cast<double>(g_DeckScrollSurf))});
        YYTK::CallBuiltin("draw_clear_alpha", {RValue::FromDouble(0.0), RValue::FromDouble(0.0)});

        double scrollInt = round(g_DeckScrollY);

        const double colBlack      = GmlRgb(0, 0, 0);
        const double colWhite      = GmlRgb(255, 255, 255);
        const double colSilverText = GmlRgb(192, 192, 192);
        const double colCountBad   = GmlRgb(220, 70, 60);
        const double colDivider    = GmlRgb(129, 89, 56);

        // 1px solid group dividers matching the vertical extender color (#815938) across x=67..479.
        for (int g = 1; g < DECK_GROUP_COUNT; ++g) {
            double divY = round((g_DeckGroups[g - 1].lastCardBot + g_DeckGroups[g].firstCardTop) * 0.5 - scrollInt);
            drawRect(67.0, divY, 479.0, divY, false, colDivider);
        }

        RValue fontBig = YYTK::GetGlobalVar("font_big");
        bool hasFontBig = ((fontBig.Kind & 0x0FFFFFF) == VALUE_REAL || (fontBig.Kind & 0x0FFFFFF) == VALUE_INT32 ||
                           (fontBig.Kind & 0x0FFFFFF) == VALUE_INT64) && fontBig.AsDouble(-1.0) >= 0.0;
        if (hasFontBig) {
            YYTK::CallBuiltin("draw_set_font", {fontBig});
        }
        YYTK::CallBuiltin("draw_set_halign", {RValue::FromDouble(1.0)}); // fa_center
        YYTK::CallBuiltin("draw_set_valign", {RValue::FromDouble(1.0)}); // fa_middle

        for (int g = 0; g < DECK_GROUP_COUNT; ++g) {
            const DeckGroupLayout& grp = g_DeckGroups[g];
            double gTop = grp.contentTopY - scrollInt;
            double gBot = gTop + grp.contentHeight;
            double medY = round(gTop + (grp.contentHeight - 67.0) * 0.5);

            // Pure B&W placeholder extender sprites behind multi-row medallions
            if (grp.subRows > 1) {
                double extX = DECK_MED_X + 9.0; // center 13px piece inside 31px medallion
                double topY = round(gTop + 4.0);
                double botY = round(gBot - 10.0);
                if (g_ExtenderTopSpr >= 0 && g_ExtenderMidSpr >= 0 && g_ExtenderBotSpr >= 0) {
                    double stemStartY = topY + 5.0;
                    double stemH = std::max(1.0, botY - stemStartY);
                    YYTK::CallBuiltin("draw_sprite_ext", {
                        RValue::FromDouble(static_cast<double>(g_ExtenderMidSpr)),
                        RValue::FromDouble(0.0),
                        RValue::FromDouble(extX),
                        RValue::FromDouble(stemStartY),
                        RValue::FromDouble(1.0),
                        RValue::FromDouble(stemH / 4.0),
                        RValue::FromDouble(0.0),
                        RValue::FromDouble(16777215.0),
                        RValue::FromDouble(1.0)
                    }, drawSelf, drawSelf);
                    YYTK::CallBuiltin("draw_sprite_ext", {
                        RValue::FromDouble(static_cast<double>(g_ExtenderTopSpr)),
                        RValue::FromDouble(0.0),
                        RValue::FromDouble(extX),
                        RValue::FromDouble(topY),
                        RValue::FromDouble(1.0),
                        RValue::FromDouble(1.0),
                        RValue::FromDouble(0.0),
                        RValue::FromDouble(16777215.0),
                        RValue::FromDouble(1.0)
                    }, drawSelf, drawSelf);
                    YYTK::CallBuiltin("draw_sprite_ext", {
                        RValue::FromDouble(static_cast<double>(g_ExtenderBotSpr)),
                        RValue::FromDouble(0.0),
                        RValue::FromDouble(extX),
                        RValue::FromDouble(botY),
                        RValue::FromDouble(1.0),
                        RValue::FromDouble(1.0),
                        RValue::FromDouble(0.0),
                        RValue::FromDouble(16777215.0),
                        RValue::FromDouble(1.0)
                    }, drawSelf, drawSelf);
                } else {
                    // Pure B&W procedural fallback if extender PNGs are missing
                    drawRect(39.0, topY, 43.0, botY + 4.0, false, colBlack);
                    drawRect(40.0, topY + 1.0, 42.0, botY + 3.0, false, colWhite);
                    drawRect(35.0, topY, 47.0, topY + 2.0, false, colBlack);
                    drawRect(36.0, topY + 1.0, 46.0, topY + 1.0, false, colWhite);
                    drawRect(35.0, botY + 2.0, 47.0, botY + 4.0, false, colBlack);
                    drawRect(36.0, botY + 3.0, 46.0, botY + 3.0, false, colWhite);
                }
            }

            if (g < 4) {
                YYTK::CallBuiltin("draw_sprite_ext", {
                    RValue::FromDouble(static_cast<double>(SPR_S_CARDCOUNTER)),
                    RValue::FromDouble(0.0),
                    RValue::FromDouble(DECK_MED_X),
                    RValue::FromDouble(medY),
                    RValue::FromDouble(1.0),
                    RValue::FromDouble(1.0),
                    RValue::FromDouble(0.0),
                    RValue::FromDouble(16777215.0),
                    RValue::FromDouble(1.0)
                }, drawSelf, drawSelf);

                int maxV  = g_DeckTypeMax[g];
                int takeV = g_DeckTypeTake[g];
                int minV  = g_DeckTypeMin[g];
                char numBuf[16];

                YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(colSilverText)});
                snprintf(numBuf, sizeof(numBuf), "%d", maxV);
                YYTK::CallBuiltin("draw_text", {RValue::FromDouble(41.5), RValue::FromDouble(medY + 11.0), YYTK::MakeString(numBuf)});

                bool bad = (takeV < minV || takeV > maxV);
                YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(bad ? colCountBad : colWhite)});
                snprintf(numBuf, sizeof(numBuf), "%d", takeV);
                YYTK::CallBuiltin("draw_text", {RValue::FromDouble(41.5), RValue::FromDouble(medY + 33.5), YYTK::MakeString(numBuf)});

                YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(colSilverText)});
                snprintf(numBuf, sizeof(numBuf), "%d", minV);
                YYTK::CallBuiltin("draw_text", {RValue::FromDouble(41.5), RValue::FromDouble(medY + 56.0), YYTK::MakeString(numBuf)});
            } else if (g_GoldenCounterSpr >= 0) {
                YYTK::CallBuiltin("draw_sprite_ext", {
                    RValue::FromDouble(static_cast<double>(g_GoldenCounterSpr)),
                    RValue::FromDouble(0.0),
                    RValue::FromDouble(DECK_MED_X),
                    RValue::FromDouble(medY),
                    RValue::FromDouble(1.0),
                    RValue::FromDouble(1.0),
                    RValue::FromDouble(0.0),
                    RValue::FromDouble(16777215.0),
                    RValue::FromDouble(1.0)
                }, drawSelf, drawSelf);
            } else {
                // Pure B&W fallback if golden_counter.png is missing
                drawRect(DECK_MED_X + 4.0, medY + 4.0, DECK_MED_X + 26.0, medY + 62.0, false, colBlack);
                drawRect(DECK_MED_X + 5.0, medY + 5.0, DECK_MED_X + 25.0, medY + 61.0, true,  colWhite);
                drawRect(DECK_MED_X + 14.0, medY + 29.0, DECK_MED_X + 16.0, medY + 37.0, false, colWhite);
                drawRect(DECK_MED_X + 11.0, medY + 32.0, DECK_MED_X + 19.0, medY + 34.0, false, colWhite);
            }
        }

        YYTK::CallBuiltin("surface_reset_target", {});
    }

    YYTK::CallBuiltin("draw_set_color",  {prevColor});
    YYTK::CallBuiltin("draw_set_alpha",  {prevAlpha});
    YYTK::CallBuiltin("draw_set_halign", {prevHalign});
    YYTK::CallBuiltin("draw_set_valign", {prevValign});
    YYTK::CallBuiltin("draw_set_font",   {prevFont});

    g_DeckCardsDrawnThisFrame = 0;
    g_DeckSurfaceBlittedThisFrame = false;
}

void BlitDeckScrollViewportAndBar() {
    if (g_DeckScrollSurf < 0 ||
        YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(g_DeckScrollSurf))}).AsDouble() < 0.5) {
        return;
    }

    RValue prevColor  = YYTK::CallBuiltin("draw_get_color", {});
    RValue prevAlpha  = YYTK::CallBuiltin("draw_get_alpha", {});
    RValue prevHalign = YYTK::CallBuiltin("draw_get_halign", {});
    RValue prevValign = YYTK::CallBuiltin("draw_get_valign", {});
    RValue prevFont   = YYTK::CallBuiltin("draw_get_font", {});

    CInstance* drawSelf = YYTK::GlobalInst();
    YYTK::CallBuiltin("draw_set_alpha", {RValue::FromDouble(1.0)});
    YYTK::CallBuiltin("draw_surface_part", {
        RValue::FromDouble(static_cast<double>(g_DeckScrollSurf)),
        RValue::FromDouble(DECK_VP_X1),
        RValue::FromDouble(DECK_VP_Y1),
        RValue::FromDouble(DECK_VP_X2 - DECK_VP_X1),
        RValue::FromDouble(DECK_VP_H),
        RValue::FromDouble(DECK_VP_X1),
        RValue::FromDouble(DECK_VP_Y1)
    });

    // Draw the exact live vanilla bottom total-counter badge (including font, spacing,
    // colors, and animated s_signal warning) ON TOP of scrolled cards.
    if (g_BottomBadgeCapturedThisFrame && g_BottomBadgeLiveSurf >= 0 &&
        YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(g_BottomBadgeLiveSurf))}).AsDouble() > 0.5) {
        YYTK::CallBuiltin("draw_surface", {
            RValue::FromDouble(static_cast<double>(g_BottomBadgeLiveSurf)),
            RValue::FromDouble(DECK_BADGE_X),
            RValue::FromDouble(DECK_BADGE_Y)
        });
    } else if (g_BottomBadgeSpr >= 0) {
        YYTK::CallBuiltin("draw_sprite_ext", {
            RValue::FromDouble(static_cast<double>(g_BottomBadgeSpr)),
            RValue::FromDouble(0.0),
            RValue::FromDouble(DECK_BADGE_X),
            RValue::FromDouble(DECK_BADGE_Y),
            RValue::FromDouble(1.0),
            RValue::FromDouble(1.0),
            RValue::FromDouble(0.0),
            RValue::FromDouble(16777215.0),
            RValue::FromDouble(1.0)
        }, drawSelf, drawSelf);

        RValue fontBig = YYTK::GetGlobalVar("font_big");
        bool hasFontBig = ((fontBig.Kind & 0x0FFFFFF) == VALUE_REAL || (fontBig.Kind & 0x0FFFFFF) == VALUE_INT32 ||
                           (fontBig.Kind & 0x0FFFFFF) == VALUE_INT64) && fontBig.AsDouble(-1.0) >= 0.0;
        if (hasFontBig) {
            YYTK::CallBuiltin("draw_set_font", {fontBig});
        }
        YYTK::CallBuiltin("draw_set_halign", {RValue::FromDouble(1.0)}); // fa_center
        YYTK::CallBuiltin("draw_set_valign", {RValue::FromDouble(1.0)}); // fa_middle

        char numBuf[16];
        YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(GmlRgb(159, 160, 137))});
        snprintf(numBuf, sizeof(numBuf), "%d", g_DeckCardMin);
        YYTK::CallBuiltin("draw_text", {RValue::FromDouble(235.0), RValue::FromDouble(317.0), YYTK::MakeString(numBuf)});

        bool badSum = (g_DeckSum < g_DeckCardMin || g_DeckSum > g_DeckCardMax);
        YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(badSum ? GmlRgb(205, 102, 39) : GmlRgb(255, 255, 255))});
        snprintf(numBuf, sizeof(numBuf), "%d", g_DeckSum);
        YYTK::CallBuiltin("draw_text", {RValue::FromDouble(262.0), RValue::FromDouble(315.0), YYTK::MakeString(numBuf)});

        YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(GmlRgb(159, 160, 137))});
        snprintf(numBuf, sizeof(numBuf), "%d", g_DeckCardMax);
        YYTK::CallBuiltin("draw_text", {RValue::FromDouble(289.0), RValue::FromDouble(317.0), YYTK::MakeString(numBuf)});
    }

    // Slide Loop Hero's native s_camp_begunok thumb directly on s_buildingmenu's grey stone backdrop
    if (g_DeckMaxScrollY > 0.5) {
        double usableH = std::max(1.0, (DECK_SB_TRACK_Y2 - DECK_SB_TRACK_Y1) - DECK_SB_THUMB_H);
        double thumbY = round(DECK_SB_TRACK_Y1 + usableH * (g_DeckScrollY / g_DeckMaxScrollY));
        double mx = YYTK::CallBuiltin("device_mouse_x", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
        double my = YYTK::CallBuiltin("device_mouse_y", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
        bool thumbHot = PointInRect(mx, my, DECK_SB_X - 1.0, thumbY - 1.0, DECK_SB_X + DECK_SB_W + 1.0, thumbY + DECK_SB_THUMB_H + 1.0);

        int maxFrames = YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(SPR_S_CAMP_BEGUNOK))}).AsInt(1);
        int subImg = 0;
        if (g_DeckVScrollDragging && maxFrames >= 3) subImg = 2;
        else if (thumbHot && maxFrames >= 2)         subImg = 1;

        YYTK::CallBuiltin("draw_sprite_ext", {
            RValue::FromDouble(static_cast<double>(SPR_S_CAMP_BEGUNOK)),
            RValue::FromDouble(static_cast<double>(subImg)),
            RValue::FromDouble(DECK_SB_X),
            RValue::FromDouble(thumbY),
            RValue::FromDouble(1.0),
            RValue::FromDouble(1.0),
            RValue::FromDouble(0.0),
            RValue::FromDouble(16777215.0),
            RValue::FromDouble(1.0)
        }, drawSelf, drawSelf);
    }

    YYTK::CallBuiltin("draw_set_color",  {prevColor});
    YYTK::CallBuiltin("draw_set_alpha",  {prevAlpha});
    YYTK::CallBuiltin("draw_set_halign", {prevHalign});
    YYTK::CallBuiltin("draw_set_valign", {prevValign});
    YYTK::CallBuiltin("draw_set_font",   {prevFont});
}

void EnsureCustomDeckCardsInCampMenu() {
    int count = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD))}).AsInt(0);
    if (count <= 0) return;

    // Remove any stray standalone o_deck_card created for a paired secondary card
    for (int i = count - 1; i >= 0; --i) {
        double instId = YYTK::CallBuiltin("instance_find", {
            RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD)),
            RValue::FromDouble(static_cast<double>(i))
        }).AsDouble(-1.0);
        if (instId <= 0.0) continue;
        int cid = YYTK::GetInstVar(instId, "card_index").AsInt(-1);
        const CustomCardDef* cdef = FindCustomCard(cid);
        if (cdef && cdef->isPairedSecondary) {
            YYTK::CallBuiltin("instance_destroy", {RValue::FromDouble(instId), RValue::FromBool(false)});
            --count;
        }
    }
    if (count <= 0) return;

    for (const auto& def : g_CustomCards) {
        if (def.isTransformedOnly || def.isPairedSecondary) continue;
        double existingInst = -1.0;
        double maxRowX      = -1.0;
        double rowY         = -1.0;
        double refDepth     = -100.0;
        int maxNum          = -1;
        std::vector<double> rowXs;

        for (int i = 0; i < count; ++i) {
            double instId = YYTK::CallBuiltin("instance_find", {
                RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD)),
                RValue::FromDouble(static_cast<double>(i))
            }).AsDouble(-1.0);
            if (instId <= 0.0) continue;

            int num = YYTK::GetInstVar(instId, "num").AsInt(-1);
            if (num > maxNum) maxNum = num;

            int cid = YYTK::GetInstVar(instId, "card_index").AsInt(-1);
            if (cid == def.id) {
                existingInst = instId;
            }

            int ctype = YYTK::GetInstVar(instId, "card_type").AsInt(-1);
            if (ctype == def.cardType && cid != def.id) {
                double xx = YYTK::GetInstVar(instId, "xx").AsDouble(-1.0);
                double yy = YYTK::GetInstVar(instId, "yy").AsDouble(-1.0);
                if (xx < 0.0) xx = YYTK::GetInstVar(instId, "x").AsDouble(0.0);
                if (yy < 0.0) yy = YYTK::GetInstVar(instId, "y").AsDouble(0.0);
                rowXs.push_back(xx);
                if (xx > maxRowX) {
                    maxRowX = xx;
                    rowY = yy;
                    refDepth = YYTK::GetInstVar(instId, "depth").AsDouble(-100.0);
                }
            }
        }

        if (maxRowX < 0.0 || rowXs.empty()) continue;

        std::sort(rowXs.begin(), rowXs.end());
        double dxStep = 46.0;
        double minStep = 1e9;
        for (size_t i = 1; i < rowXs.size(); ++i) {
            double d = rowXs[i] - rowXs[i - 1];
            if (d > 20.0 && d < 80.0 && d < minStep) {
                minStep = d;
            }
        }
        if (minStep < 100.0) {
            dxStep = minStep;
        }

        double newX = maxRowX + dxStep;
        double newY = rowY;

        if (existingInst > 0.0) {
            YYTK::SetInstVar(existingInst, "activate", RValue::FromDouble(def.inDeck ? 1.0 : 0.0));
            YYTK::SetInstVar(existingInst, "card_new", RValue::FromDouble(0.0));
            YYTK::SetInstVar(existingInst, "appear",   RValue::FromDouble(1.0));
            YYTK::SetInstVar(existingInst, "card_type", RValue::FromDouble(static_cast<double>(def.cardType)));
            YYTK::SetInstVar(existingInst, "backind", RValue::FromDouble(static_cast<double>(def.backind)));
            if (def.pairedCardId >= 0) {
                if (const CustomCardDef* paired = FindCustomCard(def.pairedCardId)) {
                    YYTK::SetInstVar(existingInst, "card_double", RValue::FromDouble(1.0));
                    YYTK::SetInstVar(existingInst, "name_dub", YYTK::MakeString(paired->name.c_str()));
                }
            }
            YYTK::SetInstVar(existingInst, "redraw", RValue::FromDouble(1.0));
            continue;
        }

        double newCard = YYTK::CallBuiltin("instance_create_depth", {
            RValue::FromDouble(newX),
            RValue::FromDouble(newY),
            RValue::FromDouble(refDepth),
            RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD))
        }).AsDouble(-1.0);
        if (newCard <= 0.0) continue;

        YYTK::SetInstVar(newCard, "x", RValue::FromDouble(newX));
        YYTK::SetInstVar(newCard, "y", RValue::FromDouble(newY));
        YYTK::SetInstVar(newCard, "xx", RValue::FromDouble(newX));
        YYTK::SetInstVar(newCard, "yy", RValue::FromDouble(newY));
        YYTK::SetInstVar(newCard, "num", RValue::FromDouble(static_cast<double>(maxNum + 1)));
        YYTK::SetInstVar(newCard, "card_index", RValue::FromDouble(static_cast<double>(def.id)));
        YYTK::SetInstVar(newCard, "card_double", RValue::FromDouble(0.0));
        YYTK::SetInstVar(newCard, "locked", RValue::FromDouble(0.0));
        YYTK::SetInstVar(newCard, "card_new", RValue::FromDouble(0.0));
        YYTK::SetInstVar(newCard, "activate", RValue::FromDouble(def.inDeck ? 1.0 : 0.0));
        YYTK::SetInstVar(newCard, "appear", RValue::FromDouble(1.0));
        YYTK::SetInstVar(newCard, "sh_t", RValue::FromDouble(0.0));
        YYTK::SetInstVar(newCard, "sh_t_spd", RValue::FromDouble(0.08));
        YYTK::SetInstVar(newCard, "redraw", RValue::FromDouble(1.0));

        RValue textArr = BuildCardTextArray(def);
        YYTK::SetInstVar(newCard, "name", YYTK::MakeString(def.name.c_str()));
        YYTK::SetInstVar(newCard, "name_dub", YYTK::MakeString(def.name.c_str()));
        if (def.pairedCardId >= 0) {
            if (const CustomCardDef* paired = FindCustomCard(def.pairedCardId)) {
                YYTK::SetInstVar(newCard, "card_double", RValue::FromDouble(1.0));
                YYTK::SetInstVar(newCard, "name_dub", YYTK::MakeString(paired->name.c_str()));
            }
        }
        YYTK::SetInstVar(newCard, "text", textArr);
        YYTK::SetInstVar(newCard, "backind", RValue::FromDouble(static_cast<double>(def.backind)));
        YYTK::SetInstVar(newCard, "card_type", RValue::FromDouble(static_cast<double>(def.cardType)));
        ++count;

        YYTK::Log(CLR_GREEN, "Spawned %s o_deck_card (id=%.0f) at (%.0f, %.0f) [row type=%d]",
                  def.name.c_str(), newCard, newX, newY, def.cardType);
    }

    SyncAllCustomCardsInGlobalDeck();
}

void SpawnCustomCardInHand(const CustomCardDef& def) {
    if (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0) <= 0 ||
        !DsListExists(YYTK::GetGlobalVar("road_list").AsDouble(-1.0)) ||
        YYTK::GetGlobalVar("menu_open").AsDouble(0.0) > 0.5) {
        YYTK::Log(CLR_YELLOW, "Ignoring %s hotkey outside active expedition.", def.name.c_str());
        return;
    }

    int handCount = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_CARD))}).AsInt(0);
    int maxCards  = YYTK::GetGlobalVar("max_cards").AsInt(12);
    if (handCount >= maxCards) {
        YYTK::Log(CLR_YELLOW, "Hand is full (%d/%d), cannot deal %s.", handCount, maxCards, def.name.c_str());
        return;
    }

    YYTK::Log(CLR_AQUA, "Spawning %s into hand (cur=%d, max=%d)...", def.name.c_str(), handCount, maxCards);
    double cardInst = YYTK::CallBuiltin("instance_create_depth", {
        RValue::FromDouble(0.0),
        RValue::FromDouble(400.0),
        RValue::FromDouble(-1000.0),
        RValue::FromDouble(static_cast<double>(OBJ_O_CARD))
    }).AsDouble(-1.0);
    if (cardInst <= 0.0) {
        YYTK::Log(CLR_RED, "instance_create_depth(o_card) failed (id=%.0f).", cardInst);
        return;
    }

    RValue textArr = BuildCardTextArray(def);
    YYTK::SetInstVar(cardInst, "card_index", RValue::FromDouble(static_cast<double>(def.id)));
    YYTK::SetInstVar(cardInst, "card_number", RValue::FromDouble(static_cast<double>(handCount)));
    YYTK::SetInstVar(cardInst, "name", YYTK::MakeString(def.name.c_str()));
    YYTK::SetInstVar(cardInst, "text", textArr);
    YYTK::SetInstVar(cardInst, "backind", RValue::FromDouble(static_cast<double>(def.backind)));
    YYTK::SetInstVar(cardInst, "card_type", RValue::FromDouble(static_cast<double>(def.cardType)));
    YYTK::SetInstVar(cardInst, "redraw", RValue::FromDouble(1.0));
    YYTK::SetInstVar(cardInst, "appear", RValue::FromDouble(1.0));

    YYTK::Log(CLR_AQUA, "Dealt %s card into hand (slot %d, id=%.0f).", def.name.c_str(), handCount, cardInst);
}

} // namespace CustomCardMod
