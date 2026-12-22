#include "mod_state.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace CustomCardMod {

// ---------------------------------------------------------------------------
// Gameplay & Tile Helpers
// ---------------------------------------------------------------------------
bool IsRoadTileId(double tid) {
    if (tid <= 0.0) return false;
    return YYTK::GetInstVar(tid, "object_index").AsInt(-1) == OBJ_O_ROAD;
}

bool IsRoadContext(CInstance* self, const CustomCardDef& def) {
    if (!def.HasRoadSprites()) return false;
    if (def.cardType == CARD_TYPE_ROAD) return true;
    if (!self) return false;
    int objIdx = YYTK::GetInstVar(self, "object_index").AsInt(-1);
    if (objIdx == OBJ_O_ROAD) return true;
    if (objIdx == OBJ_O_NOT_ROAD) return false;
    if (objIdx == OBJ_O_TILE_REMEMBER) {
        double parentId = YYTK::GetInstVar(self, "parent_id").AsDouble(-1.0);
        if (parentId > 0.0 &&
            YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(parentId)}).AsDouble() > 0.5) {
            return IsRoadTileId(parentId);
        }
    }
    return false;
}

void ApplyCustomTileVars(double tid, const CustomCardDef& def) {
    if (tid <= 0.0) return;
    bool isRoadTile = IsRoadTileId(tid);
    bool useRoadSprites = (isRoadTile && def.HasRoadSprites());
    int glowSpr = useRoadSprites ? (def.roadGlowSpr >= 0 ? def.roadGlowSpr : SPR_S_LANDS_GLOW) : SPR_S_LANDS_GLOW;
    int buildSpr = useRoadSprites ? (def.roadBuildSpr >= 0 ? def.roadBuildSpr : SPR_S_LANDS_BUILD) : SPR_S_LANDS_BUILD;

    YYTK::SetInstVar(tid, "road_index", RValue::FromDouble(static_cast<double>(def.id)));
    YYTK::SetInstVar(tid, "img",        RValue::FromDouble(static_cast<double>(def.id)));
    YYTK::SetInstVar(tid, "spr_glow",   RValue::FromDouble(static_cast<double>(glowSpr)));
    YYTK::SetInstVar(tid, "spr_chb",    RValue::FromDouble(static_cast<double>(buildSpr)));

    if (useRoadSprites) {
        if (def.cardType != CARD_TYPE_ROAD || YYTK::GetInstVar(tid, "transform").AsInt(-1) == def.swapPlaceId) {
            YYTK::SetInstVar(tid, "transform", RValue::FromDouble(static_cast<double>(def.id)));
        }
        if (def.cardType == CARD_TYPE_ROAD) {
            YYTK::SetInstVar(tid, "roaddraw",     RValue::FromDouble(-1.0));
            YYTK::SetInstVar(tid, "sprite_index", RValue::FromDouble(static_cast<double>(SPR_S_LANDS)));
        } else {
            YYTK::SetInstVar(tid, "roaddraw",     RValue::FromDouble(static_cast<double>(def.id)));
            YYTK::SetInstVar(tid, "sprite_index", RValue::FromDouble(static_cast<double>(def.roadNormalSpr)));
        }
    } else {
        if (YYTK::GetInstVar(tid, "transform").AsInt(-1) == def.swapPlaceId) {
            YYTK::SetInstVar(tid, "transform", RValue::FromDouble(static_cast<double>(def.id)));
        }
        YYTK::SetInstVar(tid, "roaddraw", RValue::FromDouble(-1.0));
        if (!def.HasMegaSprites()) {
            YYTK::SetInstVar(tid, "sprite_index", RValue::FromDouble(static_cast<double>(SPR_S_LANDS)));
        }
    }
    ApplyCardFieldsToTileId(tid, def);
}

void FixTileRememberInstance(double remId, const CustomCardDef& def) {
    if (remId <= 0.0) return;
    int parentId = YYTK::GetInstVar(remId, "parent_id").AsInt(-1);
    int parentRoadIn = YYTK::GetInstVar(remId, "parent_roadin").AsInt(-1);
    bool useRoadSprites = (def.cardType == CARD_TYPE_ROAD && def.HasRoadSprites());
    if (!useRoadSprites && def.HasRoadSprites() && parentId > 0 &&
        YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(static_cast<double>(parentId))}).AsDouble() > 0.5) {
        useRoadSprites = IsRoadTileId(static_cast<double>(parentId));
    }

    int glowSpr = (useRoadSprites && def.roadGlowSpr >= 0) ? def.roadGlowSpr : SPR_S_LANDS_GLOW;
    if (parentId > 0 || parentRoadIn == def.swapPlaceId) {
        YYTK::SetInstVar(remId, "parent_roadin", RValue::FromDouble(static_cast<double>(def.id)));
    }
    YYTK::SetInstVar(remId, "spr_glow", RValue::FromDouble(static_cast<double>(glowSpr)));
    if (useRoadSprites && def.roadBuildSpr >= 0) {
        YYTK::SetInstVar(remId, "spr_chb", RValue::FromDouble(static_cast<double>(def.roadBuildSpr)));
    } else {
        YYTK::SetInstVar(remId, "spr_chb", RValue::FromDouble(static_cast<double>(SPR_S_LANDS_BUILD)));
        YYTK::SetInstVar(remId, "img",     RValue::FromDouble(static_cast<double>(def.id)));
        if (YYTK::GetInstVar(remId, "img_prev").AsInt(-1) == def.swapPlaceId) {
            YYTK::SetInstVar(remId, "img_prev", RValue::FromDouble(static_cast<double>(def.id)));
        }
    }
}

void SyncMapGridCellForTile(double tid, const CustomCardDef& def) {
    if (tid <= 0.0) return;
    double mapGridId = YYTK::GetGlobalVar("map_grid").AsDouble(-1.0);
    if (!DsGridExists(mapGridId)) return;

    double targetX = YYTK::GetInstVar(tid, "x").AsDouble(-1.0);
    double targetY = YYTK::GetInstVar(tid, "y").AsDouble(-1.0);
    if (targetX < 0.0 || targetY < 0.0) return;

    int gx = static_cast<int>(lround(targetX / 25.0));
    int gy = static_cast<int>(lround(targetY / 25.0));
    if (gx < 0 || gy < 0) return;

    int gw = YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(mapGridId)}).AsInt(0);
    int gh = YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(mapGridId)}).AsInt(0);
    if (gx < gw && gy < gh) {
        if (YYTK::CallBuiltin("ds_grid_get", {
            RValue::FromDouble(mapGridId), RValue::FromDouble(static_cast<double>(gx)), RValue::FromDouble(static_cast<double>(gy))
        }).AsInt(-1) == def.swapPlaceId) {
            YYTK::CallBuiltin("ds_grid_set", {
                RValue::FromDouble(mapGridId), RValue::FromDouble(static_cast<double>(gx)), RValue::FromDouble(static_cast<double>(gy)),
                RValue::FromDouble(static_cast<double>(def.id))
            });
        }
    }
}
void TriggerQuickHeal(CInstance* caller, double amount) {
    if (!OrigHeroQuickHeal || amount <= 0.0) return;
    CInstance* targetInst = caller ? caller : YYTK::GlobalInst();
    if (!targetInst) return;
    RValue arg = RValue::FromDouble(amount);
    RValue* argPtr = &arg;
    RValue res;
    OrigHeroQuickHeal(targetInst, targetInst, &res, 1, &argPtr);
}

long long TileGridKey(int gx, int gy) {
    return (static_cast<long long>(gx) << 32) | static_cast<unsigned int>(gy);
}

GridCellValues ReadAllGridsAt(int gx, int gy) {
    GridCellValues v{};
    if (gx < 0 || gy < 0) return v;

    auto readOne = [&](const char* name, bool& hasFlag, double& outVal) {
        double gid = YYTK::GetGlobalVar(name).AsDouble(-1.0);
        if (!DsGridExists(gid)) return;
        int gw = YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(gid)}).AsInt(0);
        int gh = YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(gid)}).AsInt(0);
        if (gx < gw && gy < gh) {
            outVal = YYTK::CallBuiltin("ds_grid_get", {
                RValue::FromDouble(gid), RValue::FromDouble(gx), RValue::FromDouble(gy)
            }).AsDouble(0.0);
            hasFlag = true;
            v.valid = true;
        }
    };

    readOne("map_grid",          v.hasMapGrid,      v.mapGridVal);
    readOne("map_grid_road",     v.hasRoadGrid,     v.roadGridVal);
    readOne("map_grid_road_img", v.hasRoadImgGrid,  v.roadImgGridVal);
    readOne("remember_grid",     v.hasRememberGrid, v.rememberGridVal);
    return v;
}

void WriteAllGridsAt(int gx, int gy, const GridCellValues& v, bool writeImg) {
    (void)writeImg;
    if (gx < 0 || gy < 0 || !v.valid) return;

    auto writeOne = [&](const char* name, bool hasFlag, double val) {
        if (!hasFlag) return;
        double gid = YYTK::GetGlobalVar(name).AsDouble(-1.0);
        if (!DsGridExists(gid)) return;
        int gw = YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(gid)}).AsInt(0);
        int gh = YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(gid)}).AsInt(0);
        if (gx < gw && gy < gh) {
            YYTK::CallBuiltin("ds_grid_set", {
                RValue::FromDouble(gid), RValue::FromDouble(static_cast<double>(gx)), RValue::FromDouble(static_cast<double>(gy)),
                RValue::FromDouble(val)
            });
        }
    };

    // Never overwrite static terrain grids (map_grid_road, map_grid_road_img).
    writeOne("map_grid",      v.hasMapGrid,      v.mapGridVal);
    writeOne("remember_grid", v.hasRememberGrid, v.rememberGridVal);
}

void ComputeBoardGridInfo(const std::vector<BoardTile>& rawTiles) {
    double roadGridId = YYTK::GetGlobalVar("map_grid_road").AsDouble(-1.0);
    double mapGridId  = YYTK::GetGlobalVar("map_grid").AsDouble(-1.0);
    bool hasRoadGrid  = DsGridExists(roadGridId);
    bool hasMapGrid   = DsGridExists(mapGridId);

    int gw = 21;
    int gh = 13;
    if (hasRoadGrid) {
        gw = YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(roadGridId)}).AsInt(21);
        gh = YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(roadGridId)}).AsInt(13);
    } else if (hasMapGrid) {
        gw = YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(mapGridId)}).AsInt(21);
        gh = YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(mapGridId)}).AsInt(13);
    }

    double minRoadY = 1e9;
    bool hasAnyRoad = false;
    std::vector<std::pair<double, double>> roadYDepths;

    for (const auto& t : rawTiles) {
        if (!t.isRoad) continue;
        hasAnyRoad = true;
        if (t.y < minRoadY) minRoadY = t.y;
        double d = YYTK::GetInstVar(t.tid, "depth").AsDouble(0.0);
        roadYDepths.emplace_back(t.y, d);
    }

    if (!hasAnyRoad) return;

    // Loop Hero's map_grid* ds_grids (21x13) are indexed directly by (x/25, y/25) with origin (0, 0).
    // Row gy=0 (y=0..24) sits underneath the top HUD bar; playable rows are gy=1..12 (y=25..300).
    const double originX = 0.0;
    const double originY = 0.0;
    const int minGy = (minRoadY < 20.0) ? 0 : 1;

    double depthBase = roadYDepths.empty() ? 0.0 : roadYDepths[0].second;
    double refY      = roadYDepths.empty() ? 0.0 : roadYDepths[0].first;
    double depthSlope = 0.0;
    for (size_t i = 1; i < roadYDepths.size(); ++i) {
        double dy = roadYDepths[i].first - refY;
        if (fabs(dy) >= 20.0) {
            depthSlope = (roadYDepths[i].second - depthBase) / dy;
            break;
        }
    }

    g_BoardGrid.valid      = true;
    g_BoardGrid.originX    = originX;
    g_BoardGrid.originY    = originY;
    g_BoardGrid.width      = gw;
    g_BoardGrid.height     = gh;
    g_BoardGrid.minGy      = minGy;
    g_BoardGrid.depthBase  = depthBase;
    g_BoardGrid.depthSlope = depthSlope;
    g_BoardGrid.refY       = refY;

    if (!g_LoggedBoardGrid) {
        YYTK::Log(CLR_AQUA, "BoardGridInfo: origin=(0,0) size=%dx%d minGy=%d depthBase=%.1f slope=%.3f refY=%.0f",
                  gw, gh, minGy, depthBase, depthSlope, refY);
        g_LoggedBoardGrid = true;
    }
}

std::vector<BoardTile> CollectBoardTiles(bool includeRoad, bool includeNotRoad) {
    std::vector<BoardTile> tiles;
    std::unordered_set<int> seenIds;
    double minX = 1e9;
    double minY = 1e9;

    auto collectObj = [&](int objId, bool isRoadFlag) {
        int cnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(objId))}).AsInt(0);
        for (int i = 0; i < cnt; ++i) {
            double tid = YYTK::CallBuiltin("instance_find", {
                RValue::FromDouble(static_cast<double>(objId)),
                RValue::FromDouble(static_cast<double>(i))
            }).AsDouble(-1.0);
            if (tid <= 0.0) continue;
            int intTid = static_cast<int>(tid);
            if (!seenIds.insert(intTid).second) continue;
            double tx = YYTK::GetInstVar(tid, "x").AsDouble(0.0);
            double ty = YYTK::GetInstVar(tid, "y").AsDouble(0.0);
            if (tx < minX) minX = tx;
            if (ty < minY) minY = ty;
            BoardTile bt{};
            bt.tid    = tid;
            bt.isRoad = isRoadFlag;
            bt.ridx   = YYTK::GetInstVar(tid, "road_index").AsInt(-999);
            bt.state  = YYTK::GetInstVar(tid, "state").AsInt(0);
            bt.x      = tx;
            bt.y      = ty;
            tiles.push_back(bt);
        }
    };

    if (includeNotRoad) collectObj(OBJ_O_NOT_ROAD, false);
    if (includeRoad)    collectObj(OBJ_O_ROAD, true);

    if (includeRoad && !g_BoardGrid.valid) {
        ComputeBoardGridInfo(tiles);
    }

    if (g_BoardGrid.valid) {
        for (auto& bt : tiles) {
            bt.gx = static_cast<int>(lround((bt.x - g_BoardGrid.originX) / 25.0));
            bt.gy = static_cast<int>(lround((bt.y - g_BoardGrid.originY) / 25.0));
        }
    } else if (minX < 1e8 && minY < 1e8) {
        for (auto& bt : tiles) {
            bt.gx = static_cast<int>(lround((bt.x - minX) / 25.0));
            bt.gy = static_cast<int>(lround((bt.y - minY) / 25.0));
        }
    }
    return tiles;
}

void EnsureEmptyNotRoadGridVals(const std::vector<BoardTile>& allTiles) {
    if (g_EmptyNotRoadGridVals.valid || !g_BoardGrid.valid) return;
    std::unordered_set<long long> occupied;
    occupied.reserve(allTiles.size() * 2 + 1);
    for (const auto& t : allTiles) {
        occupied.insert(TileGridKey(t.gx, t.gy));
    }
    for (int gy = g_BoardGrid.minGy; gy < g_BoardGrid.height; ++gy) {
        for (int gx = 0; gx < g_BoardGrid.width; ++gx) {
            if (occupied.find(TileGridKey(gx, gy)) == occupied.end()) {
                GridCellValues cand = ReadAllGridsAt(gx, gy);
                if (cand.valid && cand.hasMapGrid && cand.mapGridVal == -1.0 &&
                    cand.hasRoadGrid && (cand.roadGridVal == 1.0 || cand.roadGridVal == 2.0)) {
                    g_EmptyNotRoadGridVals = cand;
                    YYTK::Log(CLR_AQUA, "EmptyGridVals at (%d,%d): map=%.0f road=%.0f img=%.0f rem=%.0f",
                              gx, gy,
                              g_EmptyNotRoadGridVals.mapGridVal,
                              g_EmptyNotRoadGridVals.roadGridVal,
                              g_EmptyNotRoadGridVals.roadImgGridVal,
                              g_EmptyNotRoadGridVals.rememberGridVal);
                    return;
                }
            }
        }
    }
}

void SetOccupancyGridAt(int gx, int gy, double mapGridVal, bool updateRemember, double rememberVal) {
    if (gx < 0 || gy < 0) return;
    double mapGridId = YYTK::GetGlobalVar("map_grid").AsDouble(-1.0);
    if (DsGridExists(mapGridId)) {
        int gw = YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(mapGridId)}).AsInt(0);
        int gh = YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(mapGridId)}).AsInt(0);
        if (gx < gw && gy < gh) {
            YYTK::CallBuiltin("ds_grid_set", {
                RValue::FromDouble(mapGridId),
                RValue::FromDouble(static_cast<double>(gx)),
                RValue::FromDouble(static_cast<double>(gy)),
                RValue::FromDouble(mapGridVal)
            });
        }
    }
    if (updateRemember) {
        double remGridId = YYTK::GetGlobalVar("remember_grid").AsDouble(-1.0);
        if (DsGridExists(remGridId)) {
            int gw = YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(remGridId)}).AsInt(0);
            int gh = YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(remGridId)}).AsInt(0);
            if (gx < gw && gy < gh) {
                YYTK::CallBuiltin("ds_grid_set", {
                    RValue::FromDouble(remGridId),
                    RValue::FromDouble(static_cast<double>(gx)),
                    RValue::FromDouble(static_cast<double>(gy)),
                    RValue::FromDouble(rememberVal)
                });
            }
        }
    }
}

SavedTileState SnapshotTileState(double tid, int gx, int gy, bool isRoad) {
    SavedTileState st{};
    st.isRoad      = isRoad;
    st.gx          = gx;
    st.gy          = gy;
    st.x           = YYTK::GetInstVar(tid, "x").AsDouble(0.0);
    st.y           = YYTK::GetInstVar(tid, "y").AsDouble(0.0);
    st.depth       = YYTK::GetInstVar(tid, "depth").AsDouble(0.0);
    st.roadIndex   = YYTK::GetInstVar(tid, "road_index").AsInt(0);
    st.transform   = YYTK::GetInstVar(tid, "transform").AsInt(0);
    st.img         = YYTK::GetInstVar(tid, "img").AsInt(0);
    st.state       = YYTK::GetInstVar(tid, "state").AsInt(0);
    st.roaddraw    = YYTK::GetInstVar(tid, "roaddraw").AsDouble(-1.0);
    st.spriteIndex = YYTK::GetInstVar(tid, "sprite_index").AsInt(-1);
    st.sprGlow     = YYTK::GetInstVar(tid, "spr_glow").AsInt(-1);
    st.sprChb      = YYTK::GetInstVar(tid, "spr_chb").AsInt(-1);
    st.imageIndex  = YYTK::GetInstVar(tid, "image_index").AsDouble(0.0);
    st.roadImg     = YYTK::GetInstVar(tid, "road_img").AsInt(0);

    RValue nameRv = YYTK::GetInstVar(tid, "name");
    if ((nameRv.Kind & 0x0FFFFFF) == VALUE_STRING) {
        st.hasName = true;
        st.name = nameRv.AsCStr() ? nameRv.AsCStr() : "";
    }

    RValue textRv = YYTK::GetInstVar(tid, "text");
    int tKind = textRv.Kind & 0x0FFFFFF;
    if (tKind == VALUE_ARRAY) {
        int len = YYTK::CallBuiltin("array_length", {textRv}).AsInt(0);
        st.hasTextArr = true;
        st.textLines.reserve(static_cast<size_t>(std::max(0, len)));
        for (int i = 0; i < len; ++i) {
            RValue elem = YYTK::CallBuiltin("array_get", {textRv, RValue::FromDouble(static_cast<double>(i))});
            st.textLines.emplace_back(elem.AsCStr() ? elem.AsCStr() : "");
        }
    } else if (tKind == VALUE_STRING) {
        st.hasTextStr = true;
        st.textStr = textRv.AsCStr() ? textRv.AsCStr() : "";
    }

    st.gridVals = ReadAllGridsAt(gx, gy);
    return st;
}

void RestoreTileState(double tid, const SavedTileState& st, int gx, int gy) {
    if (tid <= 0.0) return;
    YYTK::SetInstVar(tid, "road_index",  RValue::FromDouble(static_cast<double>(st.roadIndex)));
    YYTK::SetInstVar(tid, "transform",   RValue::FromDouble(static_cast<double>(st.transform)));
    YYTK::SetInstVar(tid, "img",         RValue::FromDouble(static_cast<double>(st.img)));
    YYTK::SetInstVar(tid, "state",       RValue::FromDouble(static_cast<double>(st.state)));
    YYTK::SetInstVar(tid, "roaddraw",    RValue::FromDouble(st.roaddraw));
    YYTK::SetInstVar(tid, "image_index", RValue::FromDouble(st.imageIndex));
    if (st.spriteIndex >= 0) YYTK::SetInstVar(tid, "sprite_index", RValue::FromDouble(static_cast<double>(st.spriteIndex)));
    if (st.sprGlow >= 0)     YYTK::SetInstVar(tid, "spr_glow",     RValue::FromDouble(static_cast<double>(st.sprGlow)));
    if (st.sprChb >= 0)      YYTK::SetInstVar(tid, "spr_chb",      RValue::FromDouble(static_cast<double>(st.sprChb)));
    if (st.hasName)          YYTK::SetInstVar(tid, "name",         YYTK::MakeString(st.name.c_str()));

    if (st.hasTextArr) {
        RValue arr = YYTK::CallBuiltin("array_create", {
            RValue::FromDouble(static_cast<double>(st.textLines.size())),
            YYTK::MakeString("")
        });
        if ((arr.Kind & 0x0FFFFFF) == VALUE_ARRAY) {
            for (size_t i = 0; i < st.textLines.size(); ++i) {
                YYTK::CallBuiltin("array_set", {arr, RValue::FromDouble(static_cast<double>(i)), YYTK::MakeString(st.textLines[i].c_str())});
            }
            YYTK::SetInstVar(tid, "text", arr);
        }
    } else if (st.hasTextStr) {
        YYTK::SetInstVar(tid, "text", YYTK::MakeString(st.textStr.c_str()));
    }

    if (const CustomCardDef* restoredDef = FindCustomCard(st.roadIndex)) {
        if (restoredDef->HasMegaSprites()) {
            YYTK::SetInstVar(tid, "sprite_index", RValue::FromDouble(static_cast<double>(SPR_S_LANDS)));
            YYTK::SetInstVar(tid, "spr_glow",     RValue::FromDouble(static_cast<double>(SPR_S_LANDS_GLOW)));
            ApplyCardFieldsToTileId(tid, *restoredDef);
            g_MegaTileCardId[static_cast<int>(tid)] = restoredDef->id;
        } else {
            ApplyCustomTileVars(tid, *restoredDef);
            YYTK::SetInstVar(tid, "transform",   RValue::FromDouble(static_cast<double>(st.transform)));
            YYTK::SetInstVar(tid, "state",       RValue::FromDouble(static_cast<double>(st.state)));
            YYTK::SetInstVar(tid, "image_index", RValue::FromDouble(st.imageIndex));
        }
    }

    bool hasRem = st.gridVals.valid && st.gridVals.hasRememberGrid;
    SetOccupancyGridAt(gx, gy, static_cast<double>(st.roadIndex), hasRem, hasRem ? st.gridVals.rememberGridVal : 0.0);
}

void QueueTileFlash(double tid, const CustomCardDef& def, bool isRoad) {
    if (tid <= 0.0) return;
    TileFlashEntry e{};
    if (isRoad && def.roadBuildSpr >= 0) {
        e.spr    = def.roadBuildSpr;
        e.subimg = YYTK::GetInstVar(tid, "road_img").AsInt(0);
    } else {
        e.spr    = SPR_S_LANDS_BUILD;
        e.subimg = def.id;
    }
    e.alpha = 1.0;
    g_TileFlashAlpha[static_cast<int>(tid)] = e;
}

void QueueTileFlash(double tid, const SavedTileState& st) {
    if (tid <= 0.0) return;
    if (const CustomCardDef* restoredDef = FindCustomCard(st.roadIndex)) {
        QueueTileFlash(tid, *restoredDef, st.isRoad);
        return;
    }
    TileFlashEntry e{};
    if (st.isRoad && st.sprChb >= 0) {
        e.spr    = st.sprChb;
        e.subimg = YYTK::GetInstVar(tid, "road_img").AsInt(st.roadImg);
    } else if (st.sprChb >= 0) {
        e.spr    = st.sprChb;
        e.subimg = st.img;
    } else {
        e.spr    = SPR_S_LANDS_BUILD;
        e.subimg = std::max(0, st.roadIndex);
    }
    e.alpha = 0.85;
    g_TileFlashAlpha[static_cast<int>(tid)] = e;
}

// Forward-declare stat recalculation hooks used when tiles transform or move
RValue* __cdecl HookMountlightCheck(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);

void InvalidateBattleBackdropCache() {
    g_BattleBackdropDirty = true;
}

static const CustomCardDef* ResolveBattleBackdropCard(CInstance* fightWinInst) {
    if (!fightWinInst) return nullptr;
    static int s_CachedFightId = -1;
    static double s_CachedTargetTile = -1.0;
    static int s_CachedTileRidx = -999;
    static int s_CachedResultId = -1;

    int fightId = ::GetInstanceId(fightWinInst);
    double targetTile = YYTK::GetInstVar(fightWinInst, "target_tile").AsDouble(-1.0);
    int winRidx = YYTK::GetInstVar(fightWinInst, "road_index").AsInt(-1);
    bool targetAlive = (targetTile > 0.0) &&
                       (YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(targetTile)}).AsDouble() > 0.5);
    int tileRidx = targetAlive ? YYTK::GetInstVar(targetTile, "road_index").AsInt(-1) : winRidx;

    if (!g_BattleBackdropDirty &&
        fightId == s_CachedFightId &&
        targetTile == s_CachedTargetTile &&
        tileRidx == s_CachedTileRidx) {
        return (s_CachedResultId >= 0) ? FindCustomCard(s_CachedResultId) : nullptr;
    }

    const CustomCardDef* found = nullptr;

    // Priority 1: Direct road/dual-mode tile backdrop
    const CustomCardDef* directDef = FindCustomCard(tileRidx);
    if (!directDef) directDef = FindCustomCard(winRidx);
    if (directDef && directDef->HasBattleBackdrop()) {
        found = directDef;
    }

    // Priority 2: Orthogonally adjacent tile backdrop (lowest card ID wins deterministically)
    if (!found && targetAlive) {
        double txw = YYTK::GetInstVar(targetTile, "x").AsDouble(0.0);
        double tyw = YYTK::GetInstVar(targetTile, "y").AsDouble(0.0);
        int tx = static_cast<int>(lround((txw - g_BoardGrid.originX) / 25.0));
        int ty = static_cast<int>(lround((tyw - g_BoardGrid.originY) / 25.0));

        std::vector<BoardTile> tiles = CollectBoardTiles(true, true);
        int bestId = 1000000;
        for (const auto& t : tiles) {
            if (abs(t.gx - tx) + abs(t.gy - ty) != 1) continue;
            const CustomCardDef* def = FindCustomCard(t.ridx);
            if (def && def->HasBattleBackdrop() && def->effBattleBackdropAdjacent && def->id < bestId) {
                bestId = def->id;
                found = def;
            }
        }
    }

    g_BattleBackdropDirty = false;
    s_CachedFightId = fightId;
    s_CachedTargetTile = targetTile;
    s_CachedTileRidx = tileRidx;
    s_CachedResultId = found ? found->id : -1;
    return found;
}

void DrawCustomBattleBackdrop(CInstance* fightWinInst) {
    if (!fightWinInst) return;
    const CustomCardDef* def = ResolveBattleBackdropCard(fightWinInst);
    if (!def || !def->HasBattleBackdrop()) return;

    double wx = YYTK::GetInstVar(fightWinInst, "x").AsDouble(0.0);
    double wy = YYTK::GetInstVar(fightWinInst, "y").AsDouble(0.0);
    double rscale = YYTK::GetInstVar(fightWinInst, "road_scale").AsDouble(1.0);

    if (!g_LoggedFightWinGeom) {
        int sprIdx = YYTK::GetInstVar(fightWinInst, "sprite_index").AsInt(-1);
        int ridx   = YYTK::GetInstVar(fightWinInst, "road_index").AsInt(-1);
        double tId = YYTK::GetInstVar(fightWinInst, "target_tile").AsDouble(-1.0);
        YYTK::Log(CLR_AQUA, "o_fight_window geom: pos=(%.1f, %.1f) road_scale=%.2f spr=%d ridx=%d target_tile=%.0f",
                  wx, wy, rscale, sprIdx, ridx, tId);
        g_LoggedFightWinGeom = true;
    }

    if (rscale < 0.99) return;

    double bx = wx + 8.0;
    double byVanilla = wy + 41.0;
    double by = byVanilla + def->battleBackdropYOffset;

    RValue prevColor = YYTK::CallBuiltin("draw_get_color", {});
    RValue prevAlpha = YYTK::CallBuiltin("draw_get_alpha", {});

    // Clear vanilla 285x24 s_fight_back horizon strip so grey hills never bleed through
    YYTK::CallBuiltin("draw_set_alpha", {RValue::FromDouble(1.0)});
    YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(0.0)});
    YYTK::CallBuiltin("draw_rectangle", {
        RValue::FromDouble(bx),
        RValue::FromDouble(byVanilla),
        RValue::FromDouble(bx + 284.0),
        RValue::FromDouble(byVanilla + 23.0),
        RValue::FromBool(false)
    }, fightWinInst, fightWinInst);

    int frameIdx = 0;
    if (def->battleBackdropFrames > 1) {
        double fps = (def->battleBackdropFps > 0.01) ? def->battleBackdropFps : 4.0;
        frameIdx = static_cast<int>(floor((GetTickCount() / 1000.0) * fps)) % def->battleBackdropFrames;
        if (frameIdx < 0) frameIdx += def->battleBackdropFrames;
    }

    YYTK::CallBuiltin("draw_sprite_ext", {
        RValue::FromDouble(static_cast<double>(def->battleBackdropSpr)),
        RValue::FromDouble(static_cast<double>(frameIdx)),
        RValue::FromDouble(bx),
        RValue::FromDouble(by),
        RValue::FromDouble(1.0),
        RValue::FromDouble(1.0),
        RValue::FromDouble(0.0),
        RValue::FromDouble(16777215.0),
        RValue::FromDouble(1.0)
    }, fightWinInst, fightWinInst);

    YYTK::CallBuiltin("draw_set_color", {prevColor});
    YYTK::CallBuiltin("draw_set_alpha", {prevAlpha});

    ++g_BattleBackdropDrawnCount;
    g_LastBattleBackdropCardId = def->id;
}

void TriggerBoardStatRecalc(CInstance* caller) {
    InvalidateBattleBackdropCache();
    CInstance* target = caller ? caller : YYTK::GlobalInst();
    if (!target) return;
    RValue dummy;
    if (OrigMountlightCheck) {
        HookMountlightCheck(target, target, &dummy, 0, nullptr);
    }
    if (OrigHPmax) {
        OrigHPmax(target, target, &dummy, 0, nullptr);
    }
}

bool TriggerOnPlaceConvertAdjacent(double placedTid, const CustomCardDef& srcDef, CInstance* caller) {
    if (srcDef.convertResultId < 0) return false;
    const CustomCardDef* dstDef = FindCustomCard(srcDef.convertResultId);
    if (!dstDef) return false;

    std::vector<BoardTile> allTiles = CollectBoardTiles(true, true);
    if (allTiles.empty()) return false;

    int placedInt = static_cast<int>(placedTid);
    int px = -1;
    int py = -1;
    std::unordered_map<long long, BoardTile> gridMap;
    gridMap.reserve(allTiles.size() * 2 + 1);
    for (const auto& t : allTiles) {
        gridMap[TileGridKey(t.gx, t.gy)] = t;
        if (static_cast<int>(t.tid) == placedInt) {
            px = t.gx;
            py = t.gy;
        }
    }
    if (px < 0 || py < 0) return false;

    const int dirs8[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    int dirCount = srcDef.convertIncludeDiagonals ? 8 : 4;
    int convertedCount = 0;

    for (int d = 0; d < dirCount; ++d) {
        auto it = gridMap.find(TileGridKey(px + dirs8[d][0], py + dirs8[d][1]));
        if (it == gridMap.end()) continue;
        const BoardTile& nb = it->second;
        int nbInt = static_cast<int>(nb.tid);
        if (nbInt == placedInt) continue;
        if (nb.isRoad && !srcDef.convertIncludeRoad) continue;
        if (nb.isRoad && !dstDef->HasRoadSprites()) continue;
        if (srcDef.convertOccupiedOnly && nb.ridx <= 0) continue;
        if (nb.ridx >= 1000 || nb.ridx == 44) continue; // Campfire, Incursion, Mountain Peak
        if (nb.ridx == dstDef->id || nb.ridx == srcDef.id) continue;
        if (g_MegaTileCardId.find(nbInt) != g_MegaTileCardId.end()) continue;
        if (g_WandererSavedUnder.find(nbInt) != g_WandererSavedUnder.end()) continue;

        ApplyCustomTileVars(nb.tid, *dstDef);
        YYTK::SetInstVar(nb.tid, "transform", RValue::FromDouble(static_cast<double>(dstDef->id)));
        SetOccupancyGridAt(nb.gx, nb.gy, static_cast<double>(dstDef->id));
        QueueTileFlash(nb.tid, *dstDef, nb.isRoad);
        ++convertedCount;
    }

    if (convertedCount > 0) {
        YYTK::Log(CLR_GOLD, "%s converted %d adjacent tile(s) into %s.",
                  srcDef.name.c_str(), convertedCount, dstDef->name.c_str());
        TriggerBoardStatRecalc(caller);
        return true;
    }
    return false;
}

double GetHeroCurrentRoadTileId() {
    double roadList = YYTK::GetGlobalVar("road_list").AsDouble(-1.0);
    if (!DsListExists(roadList)) return -1.0;
    int curRoadActive = YYTK::GetGlobalVar("road_active").AsInt(-1);
    if (curRoadActive < 0) return -1.0;
    return YYTK::CallBuiltin("ds_list_find_value", {
        RValue::FromDouble(roadList), RValue::FromDouble(static_cast<double>(curRoadActive))
    }).AsDouble(-1.0);
}

bool HasAnyWandererCardDef() {
    for (const auto& def : g_CustomCards) {
        if (def.effWanderDaily) return true;
    }
    return false;
}

static void GetWandererStatePath(char* out, size_t cap) {
    snprintf(out, cap, "%s\\Assets\\CustomCard\\wanderer_state.json", YYTK::g_ExeDir);
}

static void AppendJsonEscaped(std::string& out, const std::string& s) {
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
}

static void AppendJsonDouble(std::string& out, double v) {
    if (!std::isfinite(v)) v = 0.0;
    char buf[64];
    snprintf(buf, sizeof(buf), "%.17g", v);
    out += buf;
}

void ClearWandererStateOnDisk() {
    if (g_AutoTestBlockDiskWrites) return;
    char path[MAX_PATH];
    GetWandererStatePath(path, sizeof(path));
    char tmpPath[MAX_PATH];
    snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", path);
    DeleteFileA(path);
    DeleteFileA(tmpPath);
    g_WandererDiskCleanInCamp = true;
}

void SaveWandererStateToDisk() {
    if (g_AutoTestBlockDiskWrites) return;
    char path[MAX_PATH];
    GetWandererStatePath(path, sizeof(path));
    if (g_WandererSavedUnder.empty()) {
        DeleteFileA(path);
        return;
    }

    std::string json;
    json.reserve(g_WandererSavedUnder.size() * 512 + 64);
    json += "{\"version\":1,\"wanderers\":[";

    bool first = true;
    for (const auto& kv : g_WandererSavedUnder) {
        const ActiveWanderer& aw = kv.second;
        const SavedTileState& st = aw.under;
        if (!first) json.push_back(',');
        first = false;

        json += "{\"wander_card_id\":";
        json += std::to_string(aw.wanderCardId);
        json += ",\"has_under\":";
        json += aw.hasUnder ? "true" : "false";
        json += ",\"gx\":";
        json += std::to_string(st.gx);
        json += ",\"gy\":";
        json += std::to_string(st.gy);
        json += ",\"is_road\":";
        json += st.isRoad ? "true" : "false";

        json += ",\"under\":{";
        json += "\"is_road\":"; json += st.isRoad ? "true" : "false";
        json += ",\"gx\":"; json += std::to_string(st.gx);
        json += ",\"gy\":"; json += std::to_string(st.gy);
        json += ",\"x\":"; AppendJsonDouble(json, st.x);
        json += ",\"y\":"; AppendJsonDouble(json, st.y);
        json += ",\"depth\":"; AppendJsonDouble(json, st.depth);
        json += ",\"road_index\":"; json += std::to_string(st.roadIndex);
        json += ",\"transform\":"; json += std::to_string(st.transform);
        json += ",\"img\":"; json += std::to_string(st.img);
        json += ",\"state\":"; json += std::to_string(st.state);
        json += ",\"roaddraw\":"; AppendJsonDouble(json, st.roaddraw);
        json += ",\"sprite_index\":"; json += std::to_string(st.spriteIndex);
        json += ",\"spr_glow\":"; json += std::to_string(st.sprGlow);
        json += ",\"spr_chb\":"; json += std::to_string(st.sprChb);
        json += ",\"image_index\":"; AppendJsonDouble(json, st.imageIndex);
        json += ",\"road_img\":"; json += std::to_string(st.roadImg);
        json += ",\"has_name\":"; json += st.hasName ? "true" : "false";
        json += ",\"name\":"; AppendJsonEscaped(json, st.name);
        json += ",\"has_text_arr\":"; json += st.hasTextArr ? "true" : "false";
        json += ",\"text_lines\":[";
        for (size_t i = 0; i < st.textLines.size(); ++i) {
            if (i > 0) json.push_back(',');
            AppendJsonEscaped(json, st.textLines[i]);
        }
        json += "]";
        json += ",\"has_text_str\":"; json += st.hasTextStr ? "true" : "false";
        json += ",\"text_str\":"; AppendJsonEscaped(json, st.textStr);

        const GridCellValues& gv = st.gridVals;
        json += ",\"grid_vals\":{";
        json += "\"valid\":"; json += gv.valid ? "true" : "false";
        json += ",\"has_map_grid\":"; json += gv.hasMapGrid ? "true" : "false";
        json += ",\"map_grid_val\":"; AppendJsonDouble(json, gv.mapGridVal);
        json += ",\"has_road_grid\":"; json += gv.hasRoadGrid ? "true" : "false";
        json += ",\"road_grid_val\":"; AppendJsonDouble(json, gv.roadGridVal);
        json += ",\"has_road_img_grid\":"; json += gv.hasRoadImgGrid ? "true" : "false";
        json += ",\"road_img_grid_val\":"; AppendJsonDouble(json, gv.roadImgGridVal);
        json += ",\"has_remember_grid\":"; json += gv.hasRememberGrid ? "true" : "false";
        json += ",\"remember_grid_val\":"; AppendJsonDouble(json, gv.rememberGridVal);
        json += "}}}";
    }
    json += "]}";

    char tmpPath[MAX_PATH];
    snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", path);
    FILE* f = fopen(tmpPath, "wb");
    if (!f) {
        YYTK::Log(CLR_YELLOW, "Failed to open %s for writing.", tmpPath);
        return;
    }
    size_t written = fwrite(json.data(), 1, json.size(), f);
    fclose(f);
    if (written != json.size()) {
        DeleteFileA(tmpPath);
        YYTK::Log(CLR_YELLOW, "Short write saving %s.", tmpPath);
        return;
    }
    if (!MoveFileExA(tmpPath, path, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(tmpPath);
        YYTK::Log(CLR_YELLOW, "Failed to replace %s (err=%lu).", path, static_cast<unsigned long>(GetLastError()));
        return;
    }
    g_WandererDiskCleanInCamp = false;
}

static std::vector<ActiveWanderer> LoadSavedWanderersFromDisk() {
    std::vector<ActiveWanderer> result;
    char path[MAX_PATH];
    GetWandererStatePath(path, sizeof(path));
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        return result;
    }

    JsonValue root;
    std::string err;
    if (!ParseJsonFile(path, root, err)) {
        YYTK::Log(CLR_YELLOW, "Failed to parse %s: %s", path, err.c_str());
        return result;
    }
    const JsonValue* arr = root.Find("wanderers");
    if (!arr || !arr->IsArray()) {
        return result;
    }

    result.reserve(arr->arrVal.size());
    for (const auto& item : arr->arrVal) {
        if (!item.IsObject()) continue;
        ActiveWanderer aw{};
        aw.wanderCardId = item.GetInt("wander_card_id", -1);
        aw.hasUnder     = item.GetBool("has_under", false);
        aw.under.gx     = item.GetInt("gx", 0);
        aw.under.gy     = item.GetInt("gy", 0);
        aw.under.isRoad = item.GetBool("is_road", false);

        const JsonValue* u = item.Find("under");
        if (u && u->IsObject()) {
            SavedTileState& st = aw.under;
            st.isRoad      = u->GetBool("is_road", st.isRoad);
            st.gx          = u->GetInt("gx", st.gx);
            st.gy          = u->GetInt("gy", st.gy);
            st.x           = u->GetDouble("x", 0.0);
            st.y           = u->GetDouble("y", 0.0);
            st.depth       = u->GetDouble("depth", 0.0);
            st.roadIndex   = u->GetInt("road_index", 0);
            st.transform   = u->GetInt("transform", 0);
            st.img         = u->GetInt("img", 0);
            st.state       = u->GetInt("state", 0);
            st.roaddraw    = u->GetDouble("roaddraw", -1.0);
            st.spriteIndex = u->GetInt("sprite_index", -1);
            st.sprGlow     = u->GetInt("spr_glow", -1);
            st.sprChb      = u->GetInt("spr_chb", -1);
            st.imageIndex  = u->GetDouble("image_index", 0.0);
            st.roadImg     = u->GetInt("road_img", 0);
            st.hasName     = u->GetBool("has_name", false);
            st.name        = u->GetString("name", "");
            st.hasTextArr  = u->GetBool("has_text_arr", false);
            const JsonValue* tlines = u->Find("text_lines");
            if (tlines && tlines->IsArray()) {
                st.textLines.reserve(tlines->arrVal.size());
                for (const auto& lv : tlines->arrVal) {
                    if (lv.IsString()) st.textLines.push_back(lv.strVal);
                }
            }
            st.hasTextStr = u->GetBool("has_text_str", false);
            st.textStr    = u->GetString("text_str", "");

            const JsonValue* gvJson = u->Find("grid_vals");
            if (gvJson && gvJson->IsObject()) {
                GridCellValues& gv = st.gridVals;
                gv.valid           = gvJson->GetBool("valid", false);
                gv.hasMapGrid      = gvJson->GetBool("has_map_grid", false);
                gv.mapGridVal      = gvJson->GetDouble("map_grid_val", 0.0);
                gv.hasRoadGrid     = gvJson->GetBool("has_road_grid", false);
                gv.roadGridVal     = gvJson->GetDouble("road_grid_val", 0.0);
                gv.hasRoadImgGrid  = gvJson->GetBool("has_road_img_grid", false);
                gv.roadImgGridVal  = gvJson->GetDouble("road_img_grid_val", 0.0);
                gv.hasRememberGrid = gvJson->GetBool("has_remember_grid", false);
                gv.rememberGridVal = gvJson->GetDouble("remember_grid_val", 0.0);
            }
        }
        result.push_back(std::move(aw));
    }
    return result;
}

static void HealCorruptedTerrainGrids(const std::vector<BoardTile>& allTiles) {
    double roadGridId = YYTK::GetGlobalVar("map_grid_road").AsDouble(-1.0);
    if (!DsGridExists(roadGridId)) return;

    int gw = YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(roadGridId)}).AsInt(0);
    int gh = YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(roadGridId)}).AsInt(0);
    if (gw <= 0 || gh <= 0) return;

    int validCount = 0;
    for (int gy = g_BoardGrid.minGy; gy < gh; ++gy) {
        for (int gx = 0; gx < gw; ++gx) {
            double rv = YYTK::CallBuiltin("ds_grid_get", {
                RValue::FromDouble(roadGridId),
                RValue::FromDouble(static_cast<double>(gx)),
                RValue::FromDouble(static_cast<double>(gy))
            }).AsDouble(-1.0);
            if (rv == 0.0 || rv == 1.0 || rv == 2.0) {
                ++validCount;
            }
        }
    }
    if (validCount < 50) return;

    std::unordered_map<long long, int> roadCells;
    roadCells.reserve(allTiles.size() + 1);
    for (const auto& t : allTiles) {
        if (!t.isRoad) continue;
        int rImg = YYTK::GetInstVar(t.tid, "road_img").AsInt(0);
        roadCells[TileGridKey(t.gx, t.gy)] = rImg;
    }
    if (roadCells.empty()) return;

    double roadImgGridId = YYTK::GetGlobalVar("map_grid_road_img").AsDouble(-1.0);
    bool hasImgGrid = DsGridExists(roadImgGridId);
    int imgW = hasImgGrid ? YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(roadImgGridId)}).AsInt(0) : 0;
    int imgH = hasImgGrid ? YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(roadImgGridId)}).AsInt(0) : 0;

    int healedRoadCount = 0;
    int healedImgCount = 0;
    const int dirs4[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};

    for (int gy = g_BoardGrid.minGy; gy < gh; ++gy) {
        for (int gx = 0; gx < gw; ++gx) {
            long long key = TileGridKey(gx, gy);
            int trueTerrain = 2;
            auto roadIt = roadCells.find(key);
            if (roadIt != roadCells.end()) {
                trueTerrain = 0;
            } else {
                for (const auto& d : dirs4) {
                    if (roadCells.find(TileGridKey(gx + d[0], gy + d[1])) != roadCells.end()) {
                        trueTerrain = 1;
                        break;
                    }
                }
            }

            double rv = YYTK::CallBuiltin("ds_grid_get", {
                RValue::FromDouble(roadGridId),
                RValue::FromDouble(static_cast<double>(gx)),
                RValue::FromDouble(static_cast<double>(gy))
            }).AsDouble(-1.0);
            if (rv != 0.0 && rv != 1.0 && rv != 2.0) {
                YYTK::CallBuiltin("ds_grid_set", {
                    RValue::FromDouble(roadGridId),
                    RValue::FromDouble(static_cast<double>(gx)),
                    RValue::FromDouble(static_cast<double>(gy)),
                    RValue::FromDouble(static_cast<double>(trueTerrain))
                });
                ++healedRoadCount;
            }

            if (hasImgGrid && gx < imgW && gy < imgH) {
                double iv = YYTK::CallBuiltin("ds_grid_get", {
                    RValue::FromDouble(roadImgGridId),
                    RValue::FromDouble(static_cast<double>(gx)),
                    RValue::FromDouble(static_cast<double>(gy))
                }).AsDouble(-1.0);
                if (trueTerrain == 0 && (iv < 0.0 || iv > 5.0)) {
                    YYTK::CallBuiltin("ds_grid_set", {
                        RValue::FromDouble(roadImgGridId),
                        RValue::FromDouble(static_cast<double>(gx)),
                        RValue::FromDouble(static_cast<double>(gy)),
                        RValue::FromDouble(static_cast<double>(roadIt->second))
                    });
                    ++healedImgCount;
                } else if (trueTerrain != 0 && iv != -1.0) {
                    YYTK::CallBuiltin("ds_grid_set", {
                        RValue::FromDouble(roadImgGridId),
                        RValue::FromDouble(static_cast<double>(gx)),
                        RValue::FromDouble(static_cast<double>(gy)),
                        RValue::FromDouble(-1.0)
                    });
                    ++healedImgCount;
                }
            }
        }
    }

    if (healedRoadCount > 0 || healedImgCount > 0) {
        YYTK::Log(CLR_AQUA, "Healed %d terrain cell(s) in map_grid_road and %d cell(s) in map_grid_road_img.",
                  healedRoadCount, healedImgCount);
    }
}

void RehydrateExpeditionOnLoad(CInstance* caller) {
    std::vector<BoardTile> allTiles = CollectBoardTiles(true, true);
    if (allTiles.empty() || !g_BoardGrid.valid) return;

    g_ExpeditionRehydrated = true;
    HealCorruptedTerrainGrids(allTiles);
    EnsureEmptyNotRoadGridVals(allTiles);

    if (!g_OccupiedNotRoadGridVals.valid) {
        for (const auto& t : allTiles) {
            if (!t.isRoad && t.ridx > 0 && t.ridx < 1000 && t.ridx != 44) {
                GridCellValues occVals = ReadAllGridsAt(t.gx, t.gy);
                if (occVals.valid) {
                    g_OccupiedNotRoadGridVals = occVals;
                    YYTK::Log(CLR_AQUA, "Rehydrated OccupiedGridVals from (%d,%d) ridx=%d: map=%.0f road=%.0f img=%.0f rem=%.0f",
                              t.gx, t.gy, t.ridx,
                              occVals.mapGridVal, occVals.roadGridVal, occVals.roadImgGridVal, occVals.rememberGridVal);
                    break;
                }
            }
        }
    }

    bool anyCustomOnBoard = false;
    std::unordered_map<long long, BoardTile> gridMap;
    gridMap.reserve(allTiles.size() * 2 + 1);

    for (const auto& t : allTiles) {
        gridMap[TileGridKey(t.gx, t.gy)] = t;
        const CustomCardDef* def = FindCustomCard(t.ridx);
        if (!def) continue;
        anyCustomOnBoard = true;
        if (def->HasMegaSprites()) {
            g_MegaTileCardId[static_cast<int>(t.tid)] = def->id;
            YYTK::SetInstVar(t.tid, "sprite_index", RValue::FromDouble(static_cast<double>(SPR_S_LANDS)));
            YYTK::SetInstVar(t.tid, "spr_glow",     RValue::FromDouble(static_cast<double>(SPR_S_LANDS_GLOW)));
            ApplyCardFieldsToTileId(t.tid, *def);
        } else {
            ApplyCustomTileVars(t.tid, *def);
        }
    }

    std::vector<ActiveWanderer> saved = LoadSavedWanderersFromDisk();
    int restoredCount = 0;
    for (auto& aw : saved) {
        auto it = gridMap.find(TileGridKey(aw.under.gx, aw.under.gy));
        if (it == gridMap.end()) continue;
        const BoardTile& live = it->second;
        if (live.isRoad != aw.under.isRoad || live.ridx != aw.wanderCardId) continue;
        const CustomCardDef* def = FindCustomCard(live.ridx);
        if (!def || !def->effWanderDaily) continue;
        int intTid = static_cast<int>(live.tid);
        if (g_WandererSavedUnder.find(intTid) != g_WandererSavedUnder.end()) continue;

        if (!aw.hasUnder) {
            aw.under.x = live.x;
            aw.under.y = live.y;
            aw.under.depth = YYTK::GetInstVar(live.tid, "depth").AsDouble(aw.under.depth);
            aw.under.gridVals.valid = true;
            aw.under.gridVals.hasMapGrid = true;
            aw.under.gridVals.mapGridVal = -1.0;
            aw.under.gridVals.hasRememberGrid = true;
            aw.under.gridVals.rememberGridVal = 0.0;
        }
        bool hasUnderLog = aw.hasUnder;
        int underRidxLog = aw.under.roadIndex;
        int gxLog = aw.under.gx;
        int gyLog = aw.under.gy;
        g_WandererSavedUnder[intTid] = std::move(aw);
        ++restoredCount;
        YYTK::Log(CLR_AQUA, "Rehydrated Wanderer %s at (%d,%d) -> id=%d (hasUnder=%d, underRidx=%d).",
                  def->name.c_str(), gxLog, gyLog, intTid, hasUnderLog ? 1 : 0, underRidxLog);
    }

    int fallbackCount = 0;
    for (const auto& t : allTiles) {
        const CustomCardDef* def = FindCustomCard(t.ridx);
        if (!def || !def->effWanderDaily) continue;
        int intTid = static_cast<int>(t.tid);
        if (g_WandererSavedUnder.find(intTid) != g_WandererSavedUnder.end()) continue;

        ActiveWanderer aw{};
        aw.wanderCardId = def->id;
        if (!t.isRoad) {
            aw.hasUnder       = false;
            aw.under.isRoad   = false;
            aw.under.gx       = t.gx;
            aw.under.gy       = t.gy;
            aw.under.x        = t.x;
            aw.under.y        = t.y;
            aw.under.depth    = YYTK::GetInstVar(t.tid, "depth").AsDouble(0.0);
            aw.under.gridVals = ReadAllGridsAt(t.gx, t.gy);
            aw.under.gridVals.valid = true;
            aw.under.gridVals.hasMapGrid = true;
            aw.under.gridVals.mapGridVal = -1.0;
            aw.under.gridVals.hasRememberGrid = true;
            aw.under.gridVals.rememberGridVal = 0.0;
        } else {
            aw.hasUnder = true;
            bool copiedTemplate = false;
            for (const auto& cand : allTiles) {
                if (cand.isRoad && cand.ridx == 0) {
                    aw.under = SnapshotTileState(cand.tid, cand.gx, cand.gy, true);
                    copiedTemplate = true;
                    break;
                }
            }
            aw.under.isRoad    = true;
            aw.under.gx        = t.gx;
            aw.under.gy        = t.gy;
            aw.under.x         = t.x;
            aw.under.y         = t.y;
            aw.under.depth     = YYTK::GetInstVar(t.tid, "depth").AsDouble(0.0);
            aw.under.roadIndex = 0;
            aw.under.transform = 0;
            aw.under.img       = 0;
            aw.under.state     = 0;
            aw.under.roaddraw  = -1.0;
            aw.under.roadImg   = YYTK::GetInstVar(t.tid, "road_img").AsInt(0);
            if (!copiedTemplate) {
                aw.under.spriteIndex = -1;
                aw.under.sprGlow     = -1;
                aw.under.sprChb      = -1;
            }
            GridCellValues gv = ReadAllGridsAt(t.gx, t.gy);
            if (gv.hasRoadGrid)    gv.roadGridVal    = 0.0;
            if (gv.hasRoadImgGrid) gv.roadImgGridVal = static_cast<double>(aw.under.roadImg);
            aw.under.gridVals = gv;
        }
        g_WandererSavedUnder[intTid] = std::move(aw);
        ++fallbackCount;
        YYTK::Log(CLR_AQUA, "Registered fallback Wanderer %s at (%d,%d) -> id=%d (isRoad=%d).",
                  def->name.c_str(), t.gx, t.gy, intTid, t.isRoad ? 1 : 0);
    }

    if (!g_WandererSavedUnder.empty()) {
        SaveWandererStateToDisk();
    }
    if (anyCustomOnBoard) {
        TriggerBoardStatRecalc(caller);
    }
    if (restoredCount > 0 || fallbackCount > 0) {
        YYTK::Log(CLR_AQUA, "Expedition rehydration complete: %d saved wanderer(s), %d fallback(s).",
                  restoredCount, fallbackCount);
    }
}

void ReconcileOblivionedWanderers(CInstance* caller) {
    if (g_WandererSavedUnder.empty()) return;
    bool heroAlive = (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0) > 0);
    bool restoredAny = false;
    bool stateChanged = false;

    for (auto it = g_WandererSavedUnder.begin(); it != g_WandererSavedUnder.end(); ) {
        double tid = static_cast<double>(it->first);
        if (YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(tid)}).AsDouble() < 0.5) {
            const CustomCardDef* wDef = FindCustomCard(it->second.wanderCardId);
            if (heroAlive && it->second.hasUnder && !it->second.under.isRoad &&
                (!wDef || wDef->wanderRestoreOnOblivion)) {
                double newTid = YYTK::CallBuiltin("instance_create_depth", {
                    RValue::FromDouble(it->second.under.x),
                    RValue::FromDouble(it->second.under.y),
                    RValue::FromDouble(it->second.under.depth),
                    RValue::FromDouble(static_cast<double>(OBJ_O_NOT_ROAD))
                }).AsDouble(-1.0);
                if (newTid > 0.0) {
                    RestoreTileState(newTid, it->second.under, it->second.under.gx, it->second.under.gy);
                    YYTK::SetInstVar(newTid, "road_scale",   RValue::FromDouble(1.0));
                    YYTK::SetInstVar(newTid, "appear_timer", RValue::FromDouble(0.0));
                    QueueTileFlash(newTid, it->second.under);
                    restoredAny = true;
                    YYTK::Log(CLR_AQUA, "Recreated & restored overtaken landscape tile (ridx=%d) under Oblivioned Wanderer -> new id=%d.",
                              it->second.under.roadIndex, static_cast<int>(newTid));
                }
            }
            it = g_WandererSavedUnder.erase(it);
            stateChanged = true;
            continue;
        }
        int curRidx = YYTK::GetInstVar(tid, "road_index").AsInt(-999);
        if (curRidx != it->second.wanderCardId) {
            const CustomCardDef* wDef = FindCustomCard(it->second.wanderCardId);
            if (it->second.hasUnder && (!wDef || wDef->wanderRestoreOnOblivion)) {
                RestoreTileState(tid, it->second.under, it->second.under.gx, it->second.under.gy);
                QueueTileFlash(tid, it->second.under);
                restoredAny = true;
                YYTK::Log(CLR_AQUA, "Restored overtaken tile (ridx=%d) under Oblivioned Wanderer at tile id=%d.",
                          it->second.under.roadIndex, it->first);
            }
            it = g_WandererSavedUnder.erase(it);
            stateChanged = true;
        } else {
            ++it;
        }
    }

    if (stateChanged) {
        SaveWandererStateToDisk();
    }
    if (restoredAny) {
        TriggerBoardStatRecalc(caller);
    }
}

void WriteOccupiedNotRoadGridsAt(int gx, int gy, int cardId) {
    SetOccupancyGridAt(gx, gy, static_cast<double>(cardId));
}

void ProcessDailyWanderers(CInstance* caller) {
    std::vector<BoardTile> allTiles = CollectBoardTiles(true, true);
    if (allTiles.empty() || !g_BoardGrid.valid) return;
    EnsureEmptyNotRoadGridVals(allTiles);

    std::unordered_map<long long, BoardTile> gridMap;
    std::unordered_map<int, BoardTile> byId;
    gridMap.reserve(allTiles.size() * 2 + 1);
    byId.reserve(allTiles.size() * 2 + 1);
    for (const auto& t : allTiles) {
        gridMap[TileGridKey(t.gx, t.gy)] = t;
        byId[static_cast<int>(t.tid)] = t;
    }

    // Collect all active wanderer tile IDs once so each moves at most once per day
    std::vector<int> wandererIds;
    std::unordered_set<int> wandererSet;
    for (const auto& kv : g_WandererSavedUnder) {
        if (byId.find(kv.first) != byId.end() && wandererSet.insert(kv.first).second) {
            wandererIds.push_back(kv.first);
        }
    }
    for (const auto& t : allTiles) {
        const CustomCardDef* def = FindCustomCard(t.ridx);
        if (def && def->effWanderDaily) {
            int intTid = static_cast<int>(t.tid);
            if (wandererSet.insert(intTid).second) {
                wandererIds.push_back(intTid);
            }
        }
    }
    if (wandererIds.empty()) return;

    struct WanderCandidate {
        int gx = 0;
        int gy = 0;
        bool hasInst = false;
        BoardTile tile{};
    };

    int curHeroRoadTid = static_cast<int>(GetHeroCurrentRoadTileId());
    std::unordered_set<long long> claimedDestKeys;
    const int dirs8[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    bool movedAny = false;

    for (int wInt : wandererIds) {
        auto wIt = byId.find(wInt);
        if (wIt == byId.end()) continue;
        const BoardTile& wTile = wIt->second;
        const CustomCardDef* wDef = FindCustomCard(wTile.ridx);
        if (!wDef || !wDef->effWanderDaily) continue;

        if (wInt == curHeroRoadTid) continue;
        if (wTile.isRoad && YYTK::GetInstVar(wTile.tid, "has_enemy").AsDouble(0.0) > 0.5) continue;

        int dirCount = wDef->wanderIncludeDiagonals ? 8 : 4;
        std::vector<WanderCandidate> candidates;
        for (int d = 0; d < dirCount; ++d) {
            int nx = wTile.gx + dirs8[d][0];
            int ny = wTile.gy + dirs8[d][1];
            if (nx < 0 || nx >= g_BoardGrid.width || ny < g_BoardGrid.minGy || ny >= g_BoardGrid.height) continue;

            long long nkey = TileGridKey(nx, ny);
            if (claimedDestKeys.find(nkey) != claimedDestKeys.end()) continue;

            auto nIt = gridMap.find(nkey);
            if (nIt == gridMap.end()) {
                // Empty landscape cell (no o_not_road instance exists)
                if (wDef->wanderAllowEmpty) {
                    WanderCandidate c{};
                    c.gx = nx;
                    c.gy = ny;
                    c.hasInst = false;
                    candidates.push_back(c);
                }
                continue;
            }

            const BoardTile& nb = nIt->second;
            int nbInt = static_cast<int>(nb.tid);
            if (nbInt == wInt) continue;
            if (g_WandererSavedUnder.find(nbInt) != g_WandererSavedUnder.end()) continue;
            if (const CustomCardDef* nbDef = FindCustomCard(nb.ridx)) {
                if (nbDef->effWanderDaily) continue;
            }
            if (nb.ridx >= 1000 || nb.ridx == 44) continue; // Campfire, Incursion, Mountain Peak
            if (g_MegaTileCardId.find(nbInt) != g_MegaTileCardId.end()) continue;

            if (nb.isRoad) {
                if (!wDef->wanderAllowRoad || !wDef->HasRoadSprites()) continue;
                if (nbInt == curHeroRoadTid) continue;
                if (YYTK::GetInstVar(nb.tid, "has_enemy").AsDouble(0.0) > 0.5) continue;
            }
            if (nb.ridx <= 0 && !wDef->wanderAllowEmpty) continue;
            if (nb.ridx > 0  && !wDef->wanderAllowOccupied) continue;

            WanderCandidate c{};
            c.gx = nx;
            c.gy = ny;
            c.hasInst = true;
            c.tile = nb;
            candidates.push_back(c);
        }

        if (candidates.empty()) {
            YYTK::Log(CLR_AQUA, "%s at (%d,%d) has no valid adjacent tile to wander to.",
                      wDef->name.c_str(), wTile.gx, wTile.gy);
            continue;
        }

        std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
        const WanderCandidate& cand = candidates[dist(g_WanderRng)];
        claimedDestKeys.insert(TileGridKey(cand.gx, cand.gy));

        double dstX     = g_BoardGrid.originX + static_cast<double>(cand.gx) * 25.0;
        double dstY     = g_BoardGrid.originY + static_cast<double>(cand.gy) * 25.0;
        double dstDepth = g_BoardGrid.DepthForY(dstY);

        ActiveWanderer prevState{};
        bool hadSaved = false;
        auto savedIt = g_WandererSavedUnder.find(wInt);
        if (savedIt != g_WandererSavedUnder.end()) {
            prevState = savedIt->second;
            hadSaved = true;
        }
        bool originHasUnder = (wTile.isRoad || (hadSaved && prevState.hasUnder));

        const char* dstLabel = "empty";
        int savedRidxLog = 0;

        if (!originHasUnder && !cand.hasInst) {
            // Case 1: empty-land -> empty-land (move existing o_not_road directly)
            SetOccupancyGridAt(wTile.gx, wTile.gy, -1.0, true, 0.0);

            GridCellValues dstGridVals = ReadAllGridsAt(cand.gx, cand.gy);
            dstGridVals.valid = true;
            dstGridVals.hasMapGrid = true;
            dstGridVals.mapGridVal = -1.0;
            dstGridVals.hasRememberGrid = true;
            dstGridVals.rememberGridVal = 0.0;

            YYTK::SetInstVar(wTile.tid, "x",     RValue::FromDouble(dstX));
            YYTK::SetInstVar(wTile.tid, "y",     RValue::FromDouble(dstY));
            YYTK::SetInstVar(wTile.tid, "depth", RValue::FromDouble(dstDepth));
            SetOccupancyGridAt(cand.gx, cand.gy, static_cast<double>(wDef->id));
            QueueTileFlash(wTile.tid, *wDef, false);

            ActiveWanderer nextState{};
            nextState.wanderCardId   = wDef->id;
            nextState.hasUnder       = false;
            nextState.under.isRoad   = false;
            nextState.under.gx       = cand.gx;
            nextState.under.gy       = cand.gy;
            nextState.under.x        = dstX;
            nextState.under.y        = dstY;
            nextState.under.depth    = dstDepth;
            nextState.under.gridVals = dstGridVals;
            g_WandererSavedUnder[wInt] = std::move(nextState);
            dstLabel = "empty";
        } else if (originHasUnder && !cand.hasInst) {
            // Case 2: occupied/road -> empty-land (restore old tile, spawn new o_not_road)
            GridCellValues dstGridVals = ReadAllGridsAt(cand.gx, cand.gy);
            dstGridVals.valid = true;
            dstGridVals.hasMapGrid = true;
            dstGridVals.mapGridVal = -1.0;
            dstGridVals.hasRememberGrid = true;
            dstGridVals.rememberGridVal = 0.0;
            if (hadSaved && wDef->wanderRestoreOnLeave) {
                RestoreTileState(wTile.tid, prevState.under, wTile.gx, wTile.gy);
                QueueTileFlash(wTile.tid, prevState.under);
            }
            if (hadSaved) g_WandererSavedUnder.erase(wInt);

            double newTid = YYTK::CallBuiltin("instance_create_depth", {
                RValue::FromDouble(dstX),
                RValue::FromDouble(dstY),
                RValue::FromDouble(dstDepth),
                RValue::FromDouble(static_cast<double>(OBJ_O_NOT_ROAD))
            }).AsDouble(-1.0);
            if (newTid > 0.0) {
                ApplyCustomTileVars(newTid, *wDef);
                YYTK::SetInstVar(newTid, "transform",    RValue::FromDouble(static_cast<double>(wDef->id)));
                YYTK::SetInstVar(newTid, "state",        RValue::FromDouble(0.0));
                YYTK::SetInstVar(newTid, "road_scale",   RValue::FromDouble(1.0));
                YYTK::SetInstVar(newTid, "appear_timer", RValue::FromDouble(0.0));
                SetOccupancyGridAt(cand.gx, cand.gy, static_cast<double>(wDef->id));
                QueueTileFlash(newTid, *wDef, false);

                ActiveWanderer nextState{};
                nextState.wanderCardId   = wDef->id;
                nextState.hasUnder       = false;
                nextState.under.isRoad   = false;
                nextState.under.gx       = cand.gx;
                nextState.under.gy       = cand.gy;
                nextState.under.x        = dstX;
                nextState.under.y        = dstY;
                nextState.under.depth    = dstDepth;
                nextState.under.gridVals = dstGridVals;
                g_WandererSavedUnder[static_cast<int>(newTid)] = std::move(nextState);
            }
            dstLabel = "empty";
        } else if (!originHasUnder && cand.hasInst) {
            // Case 3: empty-land -> existing tile (o_road or occupied o_not_road)
            SavedTileState dstSaved = SnapshotTileState(cand.tile.tid, cand.gx, cand.gy, cand.tile.isRoad);
            SetOccupancyGridAt(wTile.gx, wTile.gy, -1.0, true, 0.0);
            if (hadSaved) g_WandererSavedUnder.erase(wInt);
            g_TileFlashAlpha.erase(wInt);
            YYTK::CallBuiltin("instance_destroy", {RValue::FromDouble(wTile.tid), RValue::FromBool(false)});

            ApplyCustomTileVars(cand.tile.tid, *wDef);
            YYTK::SetInstVar(cand.tile.tid, "transform", RValue::FromDouble(static_cast<double>(wDef->id)));
            SetOccupancyGridAt(cand.gx, cand.gy, static_cast<double>(wDef->id));
            QueueTileFlash(cand.tile.tid, *wDef, cand.tile.isRoad);

            ActiveWanderer nextState{};
            nextState.wanderCardId = wDef->id;
            nextState.hasUnder     = true;
            nextState.under        = dstSaved;
            g_WandererSavedUnder[static_cast<int>(cand.tile.tid)] = std::move(nextState);
            dstLabel = cand.tile.isRoad ? "road" : "land";
            savedRidxLog = dstSaved.roadIndex;
        } else {
            // Case 4: occupied/road -> existing tile (o_road or occupied o_not_road)
            SavedTileState dstSaved = SnapshotTileState(cand.tile.tid, cand.gx, cand.gy, cand.tile.isRoad);
            if (hadSaved && wDef->wanderRestoreOnLeave) {
                RestoreTileState(wTile.tid, prevState.under, wTile.gx, wTile.gy);
                QueueTileFlash(wTile.tid, prevState.under);
            }
            if (hadSaved) g_WandererSavedUnder.erase(wInt);

            ApplyCustomTileVars(cand.tile.tid, *wDef);
            YYTK::SetInstVar(cand.tile.tid, "transform", RValue::FromDouble(static_cast<double>(wDef->id)));
            SetOccupancyGridAt(cand.gx, cand.gy, static_cast<double>(wDef->id));
            QueueTileFlash(cand.tile.tid, *wDef, cand.tile.isRoad);

            ActiveWanderer nextState{};
            nextState.wanderCardId = wDef->id;
            nextState.hasUnder     = true;
            nextState.under        = dstSaved;
            g_WandererSavedUnder[static_cast<int>(cand.tile.tid)] = std::move(nextState);
            dstLabel = cand.tile.isRoad ? "road" : "land";
            savedRidxLog = dstSaved.roadIndex;
        }

        movedAny = true;
        YYTK::Log(CLR_AQUA, "%s wandered from (%d,%d) to (%d,%d) [%s, saved ridx=%d].",
                  wDef->name.c_str(), wTile.gx, wTile.gy, cand.gx, cand.gy, dstLabel, savedRidxLog);
    }

    if (movedAny) {
        SaveWandererStateToDisk();
        TriggerBoardStatRecalc(caller);
    }
}

bool CheckAndFormMegaFeatures(CInstance* caller) {
    bool anyClusterRule = false;
    for (const auto& def : g_CustomCards) {
        if (def.clusterResultId >= 0) {
            anyClusterRule = true;
            break;
        }
    }
    if (!anyClusterRule) return false;

    std::vector<BoardTile> notRoads = CollectBoardTiles(false, true);
    if (notRoads.size() < 9) return false;

    bool formed = false;
    for (const auto& srcDef : g_CustomCards) {
        if (srcDef.clusterResultId < 0) continue;
        const CustomCardDef* megaDef = FindCustomCard(srcDef.clusterResultId);
        if (!megaDef) continue;

        std::unordered_map<long long, BoardTile> clusterMap;
        std::vector<std::pair<int, int>> coords;
        for (const auto& t : notRoads) {
            if (t.ridx != srcDef.id) continue;
            clusterMap[TileGridKey(t.gx, t.gy)] = t;
            coords.emplace_back(t.gy, t.gx);
        }
        if (clusterMap.size() < 9) continue;

        std::sort(coords.begin(), coords.end());
        std::unordered_set<long long> claimed;

        for (const auto& c : coords) {
            int by = c.first;
            int bx = c.second;

            bool allMatch = true;
            for (int dy = 0; dy < 3 && allMatch; ++dy) {
                for (int dx = 0; dx < 3; ++dx) {
                    long long key = TileGridKey(bx + dx, by + dy);
                    if (clusterMap.find(key) == clusterMap.end() || claimed.find(key) != claimed.end()) {
                        allMatch = false;
                        break;
                    }
                }
            }
            if (!allMatch) continue;

            double anchorX = 0.0;
            double anchorY = 0.0;
            for (int dy = 0; dy < 3; ++dy) {
                for (int dx = 0; dx < 3; ++dx) {
                    long long key = TileGridKey(bx + dx, by + dy);
                    claimed.insert(key);
                    const BoardTile& bt = clusterMap[key];
                    if (dx == 0 && dy == 0) {
                        anchorX = bt.x;
                        anchorY = bt.y;
                    }

                    int sliceIdx = dy * 3 + dx;
                    YYTK::SetInstVar(bt.tid, "road_index",   RValue::FromDouble(static_cast<double>(megaDef->id)));
                    YYTK::SetInstVar(bt.tid, "img",          RValue::FromDouble(static_cast<double>(megaDef->id)));
                    YYTK::SetInstVar(bt.tid, "transform",    RValue::FromDouble(static_cast<double>(megaDef->id)));
                    YYTK::SetInstVar(bt.tid, "state",        RValue::FromDouble(static_cast<double>(sliceIdx)));
                    YYTK::SetInstVar(bt.tid, "spr_glow",     RValue::FromDouble(static_cast<double>(SPR_S_LANDS_GLOW)));
                    YYTK::SetInstVar(bt.tid, "sprite_index", RValue::FromDouble(static_cast<double>(SPR_S_LANDS)));
                    ApplyCardFieldsToTileId(bt.tid, *megaDef);
                    SetOccupancyGridAt(bt.gx, bt.gy, static_cast<double>(megaDef->id));
                    g_MegaTileCardId[static_cast<int>(bt.tid)] = megaDef->id;
                    g_MegaFlashAlpha[static_cast<int>(bt.tid)] = 1.0;
                }
            }
            formed = true;
            YYTK::Log(CLR_GOLD, "Formed 3x3 %s at grid (%d, %d) (px %.0f, %.0f) from 9 %s.",
                      megaDef->name.c_str(), bx, by, anchorX, anchorY, srcDef.name.c_str());
        }
    }

    if (formed) {
        CInstance* target = caller ? caller : YYTK::GlobalInst();
        if (target) {
            RValue dummy;
            HookMountlightCheck(target, target, &dummy, 0, nullptr);
            if (OrigHPmax) {
                OrigHPmax(target, target, &dummy, 0, nullptr);
            }
        }
    }
    return formed;
}

double SpawnEnemyOnRoadTile(double roadTileId, int enemyId, int maxPerTile) {
    if (roadTileId <= 0.0 || enemyId < 0) return -1.0;
    if (YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(roadTileId)}).AsDouble() < 0.5) {
        return -1.0;
    }

    int firefly = YYTK::GetInstVar(roadTileId, "firefly_effect").AsInt(0);
    int cap = std::min(std::max(1, maxPerTile), std::max(0, 4 - firefly));
    if (cap <= 0) return -1.0;

    double enemyList = YYTK::GetInstVar(roadTileId, "enemy_list").AsDouble(-1.0);
    int curSize = 0;
    if (DsListExists(enemyList)) {
        curSize = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(enemyList)}).AsInt(0);
        if (curSize >= cap) return -1.0;
    }

    EnsureEnemyStatListsCoverCustomEnemies();
    SyncCustomEnemiesInTypeLists();

    double tx = YYTK::GetInstVar(roadTileId, "x").AsDouble(0.0);
    double ty = YYTK::GetInstVar(roadTileId, "y").AsDouble(0.0);
    double tdepth = YYTK::GetInstVar(roadTileId, "depth").AsDouble(0.0);
    double circle = std::max(1.0, YYTK::GetGlobalVar("circle_num").AsDouble(1.0));

    double eid = YYTK::CallBuiltin("instance_create_depth", {
        RValue::FromDouble(tx + 12.0),
        RValue::FromDouble(ty + 12.0),
        RValue::FromDouble(tdepth - 1.0),
        RValue::FromDouble(static_cast<double>(OBJ_O_ENEMY))
    }).AsDouble(-1.0);
    if (eid <= 0.0) return -1.0;

    YYTK::SetInstVar(eid, "enemy_index", RValue::FromDouble(static_cast<double>(enemyId)));
    YYTK::SetInstVar(eid, "LVL",         RValue::FromDouble(circle));
    YYTK::SetInstVar(eid, "target_tile", RValue::FromDouble(roadTileId));
    YYTK::SetInstVar(eid, "target_num",  RValue::FromDouble(static_cast<double>(curSize)));
    YYTK::SetInstVar(eid, "set",         RValue::FromDouble(1.0));

    if (const CustomEnemyDef* cdef = FindCustomEnemy(enemyId)) {
        if (cdef->mapIconSpr >= 0) {
            YYTK::SetInstVar(eid, "sprite_index", RValue::FromDouble(static_cast<double>(cdef->mapIconSpr)));
        }
    }

    if (DsListExists(enemyList)) {
        int existingIdx = YYTK::CallBuiltin("ds_list_find_index", {
            RValue::FromDouble(enemyList),
            RValue::FromDouble(eid)
        }).AsInt(-1);
        if (existingIdx < 0) {
            YYTK::CallBuiltin("ds_list_add", {
                RValue::FromDouble(enemyList),
                RValue::FromDouble(eid)
            });
        }
    }

    YYTK::Log(CLR_AQUA, "Spawned enemy id=%d (inst=%.0f) on road tile %.0f (slot=%d, cap=%d).",
              enemyId, eid, roadTileId, curSize, cap);
    return eid;
}

int TriggerOnPlaceEnemySpawn(double tileId, const CustomCardDef& def) {
    if (!def.HasEnemySpawner() || tileId <= 0.0) return 0;
    if (YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(tileId)}).AsDouble() < 0.5) {
        return 0;
    }

    if (!def.spawnOnAdjacentRoad) {
        return (SpawnEnemyOnRoadTile(tileId, def.spawnEnemyId, def.spawnMaxPerTile) > 0.0) ? 1 : 0;
    }

    std::vector<BoardTile> roads = CollectBoardTiles(true, false);
    if (roads.empty()) return 0;

    double sx = YYTK::GetInstVar(tileId, "x").AsDouble(0.0);
    double sy = YYTK::GetInstVar(tileId, "y").AsDouble(0.0);
    int sgx = static_cast<int>(lround((sx - g_BoardGrid.originX) / 25.0));
    int sgy = static_cast<int>(lround((sy - g_BoardGrid.originY) / 25.0));

    std::vector<double> candidates;
    for (const auto& rt : roads) {
        if (rt.ridx == 44) continue; // Never spawn on Camp tile
        int dist = abs(rt.gx - sgx) + abs(rt.gy - sgy);
        if (dist != 1) continue;

        int firefly = YYTK::GetInstVar(rt.tid, "firefly_effect").AsInt(0);
        int cap = std::min(std::max(1, def.spawnMaxPerTile), std::max(0, 4 - firefly));
        if (cap <= 0) continue;

        double enemyList = YYTK::GetInstVar(rt.tid, "enemy_list").AsDouble(-1.0);
        if (DsListExists(enemyList)) {
            int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(enemyList)}).AsInt(0);
            if (sz >= cap) continue;
        }
        candidates.push_back(rt.tid);
    }

    if (candidates.empty()) return 0;
    size_t pick = 0;
    if (candidates.size() > 1) {
        std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
        pick = dist(g_WanderRng);
    }
    return (SpawnEnemyOnRoadTile(candidates[pick], def.spawnEnemyId, def.spawnMaxPerTile) > 0.0) ? 1 : 0;
}

void ProcessDailyEnemySpawners() {
    bool anySpawner = false;
    for (const auto& def : g_CustomCards) {
        if (def.HasEnemySpawner()) {
            anySpawner = true;
            break;
        }
    }
    if (!anySpawner) return;

    std::vector<BoardTile> tiles = CollectBoardTiles(true, true);
    std::uniform_real_distribution<double> roll01(0.0, 1.0);

    for (const auto& t : tiles) {
        const CustomCardDef* def = FindCustomCard(t.ridx);
        if (!def || !def->HasEnemySpawner()) continue;

        int tidKey = static_cast<int>(t.tid);
        int cnt = ++g_SpawnerTileDayCounter[tidKey];
        if (cnt >= def->spawnIntervalDays) {
            g_SpawnerTileDayCounter[tidKey] = 0;
            if (def->spawnChance >= 1.0 || roll01(g_WanderRng) < def->spawnChance) {
                TriggerOnPlaceEnemySpawn(t.tid, *def);
            }
        }
    }
}

} // namespace CustomCardMod
