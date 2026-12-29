#include "mod_state.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace CustomCardMod {

namespace {

bool g_LoggedCustomFaceResolve = false;

std::string ToLowerStr(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string SanitizeIdPart(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (isalnum(uc)) {
            out.push_back(static_cast<char>(tolower(uc)));
        } else {
            out.push_back('_');
        }
    }
    return out;
}

bool DirExistsRegular(const std::string& path) {
    DWORD attr = GetFileAttributesA(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool FileExistsDialogue(const std::string& path) {
    DWORD attr = GetFileAttributesA(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::vector<std::string> ListJsonFilesSorted(const std::string& dir) {
    std::vector<std::string> files;
    if (!DirExistsRegular(dir)) return files;
    WIN32_FIND_DATAA fd{};
    std::string pattern = dir + "\\*.json";
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return files;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
        files.push_back(dir + "\\" + fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(files.begin(), files.end());
    return files;
}

DialogueTriggerType ParseDialogueTriggerType(const std::string& raw) {
    std::string s = ToLowerStr(raw);
    if (s == "card_place" || s == "on_card_place" || s == "place") return DialogueTriggerType::CardPlace;
    if (s == "card_transform" || s == "on_transform" || s == "transform") return DialogueTriggerType::CardTransform;
    if (s == "enemy_encounter" || s == "encounter" || s == "battle_start") return DialogueTriggerType::EnemyEncounter;
    if (s == "enemy_kill" || s == "kill" || s == "enemy_defeat") return DialogueTriggerType::EnemyKill;
    if (s == "camp_enter" || s == "on_camp_enter" || s == "camp") return DialogueTriggerType::CampEnter;
    if (s == "expedition_start" || s == "on_expedition_start" || s == "expedition") return DialogueTriggerType::ExpeditionStart;
    return DialogueTriggerType::Manual;
}

bool ParseNonNegIntSuffix(const char* p, int& outVal) {
    if (!p || !isdigit(static_cast<unsigned char>(*p))) return false;
    int val = 0;
    while (isdigit(static_cast<unsigned char>(*p))) {
        val = val * 10 + (*p - '0');
        if (val > 100000) return false;
        ++p;
    }
    if (*p != '\0') return false;
    outVal = val;
    return true;
}

int DsListFindString(double listId, const std::string& target) {
    if (!DsListExists(listId)) return -1;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(listId)}).AsInt(0);
    for (int i = 0; i < sz; ++i) {
        RValue v = YYTK::CallBuiltin("ds_list_find_value", {
            RValue::FromDouble(listId),
            RValue::FromDouble(static_cast<double>(i))
        });
        const char* cs = v.AsCStr();
        if (cs && target == cs) return i;
    }
    return -1;
}

void DsListEnsureContainsString(double listId, const std::string& target) {
    if (!DsListExists(listId) || target.empty()) return;
    if (DsListFindString(listId, target) >= 0) return;
    YYTK::CallBuiltin("ds_list_add", {
        RValue::FromDouble(listId),
        YYTK::MakeString(target.c_str())
    });
}

void DsListRemoveAllString(double listId, const std::string& target) {
    if (!DsListExists(listId) || target.empty()) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(listId)}).AsInt(0);
    for (int i = sz - 1; i >= 0; --i) {
        RValue v = YYTK::CallBuiltin("ds_list_find_value", {
            RValue::FromDouble(listId),
            RValue::FromDouble(static_cast<double>(i))
        });
        const char* cs = v.AsCStr();
        if (cs && target == cs) {
            YYTK::CallBuiltin("ds_list_delete", {
                RValue::FromDouble(listId),
                RValue::FromDouble(static_cast<double>(i))
            });
        }
    }
}

bool StripExteriorBlackToTempPng(const std::string& srcPath, std::string& outTempPath, int& outW, int& outH) {
    outTempPath.clear();
    outW = 0;
    outH = 0;
    std::vector<uint8_t> rgba;
    if (!DecodePngToRgba(srcPath.c_str(), outW, outH, rgba) || outW <= 0 || outH <= 0) {
        return false;
    }
    size_t pxCount = static_cast<size_t>(outW) * static_cast<size_t>(outH);
    bool hasTransparent = false;
    for (size_t i = 0; i < pxCount; ++i) {
        if (rgba[i * 4u + 3u] < 250u) {
            hasTransparent = true;
            break;
        }
    }
    if (hasTransparent) {
        return false;
    }
    if (rgba[0] > 4u || rgba[1] > 4u || rgba[2] > 4u) {
        return false;
    }

    std::vector<uint8_t> visited(pxCount, 0);
    std::vector<int> queue;
    queue.reserve(static_cast<size_t>(outW + outH) * 2u);
    auto TryPush = [&](int x, int y) {
        if (x < 0 || x >= outW || y < 0 || y >= outH) return;
        size_t idx = static_cast<size_t>(y) * static_cast<size_t>(outW) + static_cast<size_t>(x);
        if (visited[idx]) return;
        size_t po = idx * 4u;
        if (rgba[po + 0] <= 4u && rgba[po + 1] <= 4u && rgba[po + 2] <= 4u) {
            visited[idx] = 1;
            rgba[po + 3] = 0;
            queue.push_back(static_cast<int>(idx));
        }
    };
    for (int x = 0; x < outW; ++x) {
        TryPush(x, 0);
        TryPush(x, outH - 1);
    }
    for (int y = 0; y < outH; ++y) {
        TryPush(0, y);
        TryPush(outW - 1, y);
    }
    size_t head = 0;
    while (head < queue.size()) {
        int cur = queue[head++];
        int cx = cur % outW;
        int cy = cur / outW;
        TryPush(cx - 1, cy);
        TryPush(cx + 1, cy);
        TryPush(cx, cy - 1);
        TryPush(cx, cy + 1);
    }

    std::string tmp = CreateTempPngPath("spk_portr");
    if (!WriteRgbaPngFile(tmp.c_str(), outW, outH, rgba.data())) {
        return false;
    }
    outTempPath = std::move(tmp);
    return true;
}

void ProcessQueuedDialogue() {
    if (g_QueuedDialogueId.empty()) return;
    if (g_QueuedDialogueDelayFrames > 0) {
        --g_QueuedDialogueDelayFrames;
        return;
    }
    if (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DIALOG))}).AsInt(0) > 0) {
        return;
    }
    std::string id = std::move(g_QueuedDialogueId);
    g_QueuedDialogueId.clear();
    if (CustomDialogueDef* def = FindCustomDialogueByDialogId(id)) {
        LaunchCustomDialogueNow(*def);
    }
}

void PollDialogueHotkeys() {
    if (g_PrevDialogueHotkeyDown.size() != g_CustomDialogues.size()) {
        g_PrevDialogueHotkeyDown.assign(g_CustomDialogues.size(), false);
    }
    bool dialogOpen = (YYTK::CallBuiltin("instance_number", {
        RValue::FromDouble(static_cast<double>(OBJ_O_DIALOG))
    }).AsInt(0) > 0);
    for (size_t i = 0; i < g_CustomDialogues.size(); ++i) {
        int vk = g_CustomDialogues[i].hotkeyVk;
        if (vk == 0) continue;
        bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        if (down && !g_PrevDialogueHotkeyDown[i] && !dialogOpen) {
            LaunchCustomDialogueNow(g_CustomDialogues[i]);
            dialogOpen = true;
        }
        g_PrevDialogueHotkeyDown[i] = down;
    }
}

} // namespace

CustomSpeakerDef* FindCustomSpeaker(const std::string& tag) {
    if (tag.empty()) return nullptr;
    for (auto& spk : g_CustomSpeakers) {
        if (spk.key == tag) return &spk;
    }
    std::string low = ToLowerStr(tag);
    for (auto& spk : g_CustomSpeakers) {
        if (ToLowerStr(spk.key) == low) return &spk;
    }
    return nullptr;
}

CustomDialogueDef* FindCustomDialogueByDialogId(const std::string& dialogId) {
    if (dialogId.empty()) return nullptr;
    for (auto& def : g_CustomDialogues) {
        if (def.dialogId == dialogId) return &def;
    }
    return nullptr;
}

CustomDialogueDef* FindCustomDialogueByKey(const std::string& key, const std::string& preferPackId) {
    if (key.empty()) return nullptr;
    size_t colon = key.find(':');
    if (colon != std::string::npos) {
        std::string pId = key.substr(0, colon);
        std::string k = key.substr(colon + 1);
        for (auto& def : g_CustomDialogues) {
            if (def.packId == pId && def.key == k) return &def;
        }
        return nullptr;
    }
    if (!preferPackId.empty()) {
        for (auto& def : g_CustomDialogues) {
            if (def.packId == preferPackId && def.key == key) return &def;
        }
    }
    for (auto& def : g_CustomDialogues) {
        if (def.key == key) return &def;
    }
    return nullptr;
}

void LoadCustomSpeakerDefs() {
    g_CustomSpeakers.clear();
    for (const auto& pack : g_LoadedPacks) {
        std::string spkDir = pack.dirPath + "\\speakers";
        std::vector<std::string> files = ListJsonFilesSorted(spkDir);
        for (const auto& filePath : files) {
            JsonValue root;
            std::string err;
            if (!ParseJsonFile(filePath.c_str(), root, err)) {
                YYTK::Log(CLR_RED, "[Dialogue] Failed to parse speaker JSON %s: %s", filePath.c_str(), err.c_str());
                continue;
            }
            if (!root.IsObject()) continue;

            CustomSpeakerDef spk;
            spk.packId = pack.id;
            spk.key = root.GetString("key", "");
            if (spk.key.empty()) {
                YYTK::Log(CLR_YELLOW, "[Dialogue] Speaker JSON missing 'key': %s", filePath.c_str());
                continue;
            }
            if (FindCustomSpeaker(spk.key) != nullptr) {
                YYTK::Log(CLR_YELLOW, "[Dialogue] Duplicate speaker key '%s' skipped (%s).", spk.key.c_str(), filePath.c_str());
                continue;
            }

            size_t slash = filePath.find_last_of("\\/");
            std::string jsonDir = (slash != std::string::npos) ? filePath.substr(0, slash) : "";

            std::string portrRel = root.GetString("portrait", "");
            if (!portrRel.empty()) {
                spk.portraitFile = ResolvePackAssetPath(portrRel, jsonDir, pack.dirPath);
            }
            spk.frames = root.GetInt("frames", 0);
            const JsonValue* fpsV = root.Find("fps");
            spk.fps = (fpsV && fpsV->IsNumber()) ? fpsV->numVal : 6.0;
            if (spk.fps < 0.0) spk.fps = 0.0;
            spk.originX = root.GetInt("origin_x", 0);
            spk.originY = root.GetInt("origin_y", 0);

            std::string sndFile = root.GetString("talk_sound_file", "");
            std::string sndRef = root.GetString("talk_sound", "");
            if (!sndFile.empty()) {
                ResolveSoundReference(sndFile, jsonDir, pack.dirPath, spk.talkSoundPath, spk.talkSoundVanillaName);
            }
            if (!sndRef.empty()) {
                std::string f, v;
                if (ResolveSoundReference(sndRef, jsonDir, pack.dirPath, f, v)) {
                    if (spk.talkSoundPath.empty()) spk.talkSoundPath = f;
                    if (spk.talkSoundVanillaName.empty()) spk.talkSoundVanillaName = v;
                }
            }

            g_CustomSpeakers.push_back(std::move(spk));
        }
    }
    YYTK::Log(CLR_GREEN, "[Dialogue] Loaded %zu custom speaker definition(s).", g_CustomSpeakers.size());
}

void LoadCustomDialogueDefs() {
    g_CustomDialogues.clear();
    for (const auto& pack : g_LoadedPacks) {
        std::string dlgDir = pack.dirPath + "\\dialogues";
        std::vector<std::string> files = ListJsonFilesSorted(dlgDir);
        for (const auto& filePath : files) {
            JsonValue root;
            std::string err;
            if (!ParseJsonFile(filePath.c_str(), root, err)) {
                YYTK::Log(CLR_RED, "[Dialogue] Failed to parse dialogue JSON %s: %s", filePath.c_str(), err.c_str());
                continue;
            }
            if (!root.IsObject()) continue;

            CustomDialogueDef def;
            def.packId = pack.id;
            def.key = root.GetString("key", "");
            if (def.key.empty()) {
                YYTK::Log(CLR_YELLOW, "[Dialogue] Dialogue JSON missing 'key': %s", filePath.c_str());
                continue;
            }
            def.configKey = pack.id + ":" + def.key;
            def.title = root.GetString("title", def.key);

            if (const JsonValue* spks = root.Find("speakers"); spks && spks->IsArray()) {
                for (const auto& item : spks->arrVal) {
                    if (item.IsString() && !item.strVal.empty()) {
                        def.speakers.push_back(item.strVal);
                    }
                }
            }
            if (def.speakers.empty()) {
                def.speakers.push_back("H");
            }

            if (const JsonValue* lines = root.Find("lines"); lines && lines->IsArray()) {
                for (const auto& item : lines->arrVal) {
                    if (!item.IsObject()) continue;
                    CustomDialogueLine line;
                    line.speakerIdx = item.GetInt("speaker", 0);
                    if (line.speakerIdx < 0 || line.speakerIdx >= static_cast<int>(def.speakers.size())) {
                        line.speakerIdx = 0;
                    }
                    line.text = item.GetString("text", "");
                    def.lines.push_back(std::move(line));
                }
            }
            if (def.lines.empty()) {
                YYTK::Log(CLR_YELLOW, "[Dialogue] Dialogue '%s' has no lines; skipping.", def.configKey.c_str());
                continue;
            }

            if (const JsonValue* trig = root.Find("trigger"); trig && trig->IsObject()) {
                def.triggerType = ParseDialogueTriggerType(trig->GetString("type", "manual"));
                def.triggerCardKey = trig->GetString("card", "");
                def.triggerEnemyKey = trig->GetString("enemy", "");
                def.triggerOnce = trig->GetBool("once", true);
            }

            if (const JsonValue* enc = root.Find("encyclopedia"); enc && enc->IsObject()) {
                def.encycloEnemyKey = enc->GetString("enemy", "");
                def.encycloCardKey = enc->GetString("card", "");
                def.encycloSlot = ToLowerStr(enc->GetString("slot", ""));
                def.encycloUnlockedByDefault = enc->GetBool("unlocked", def.encycloUnlockedByDefault);
            }
            if (root.Find("encyclopedia_unlocked") != nullptr) {
                def.encycloUnlockedByDefault = root.GetBool("encyclopedia_unlocked", def.encycloUnlockedByDefault);
            }
            if (const JsonValue* also = root.Find("also_unlock_dialogues")) {
                if (also->IsString() && !also->strVal.empty()) {
                    def.alsoUnlockKeys.push_back(also->strVal);
                } else if (also->IsArray()) {
                    for (const auto& item : also->arrVal) {
                        if (item.IsString() && !item.strVal.empty()) {
                            def.alsoUnlockKeys.push_back(item.strVal);
                        }
                    }
                }
            }

            def.hotkeyVk = ParseHotkeyVk(root.Find("hotkey"));
            g_CustomDialogues.push_back(std::move(def));
        }
    }
    g_PrevDialogueHotkeyDown.assign(g_CustomDialogues.size(), false);
    YYTK::Log(CLR_GREEN, "[Dialogue] Loaded %zu custom dialogue definition(s).", g_CustomDialogues.size());
}

void ResolveDialogueTargets() {
    std::unordered_set<std::string> claimedNativeIds;
    for (auto& def : g_CustomDialogues) {
        if (!def.triggerCardKey.empty()) {
            if (CustomCardDef* cd = FindCustomCardByKey(def.triggerCardKey, def.packId)) {
                def.triggerCardId = cd->id;
            } else {
                YYTK::Log(CLR_YELLOW, "[Dialogue] '%s' trigger card '%s' not found.",
                          def.configKey.c_str(), def.triggerCardKey.c_str());
            }
        }
        if (!def.triggerEnemyKey.empty()) {
            if (CustomEnemyDef* ed = FindCustomEnemyByKey(def.triggerEnemyKey, def.packId)) {
                def.triggerEnemyId = ed->id;
            } else {
                YYTK::Log(CLR_YELLOW, "[Dialogue] '%s' trigger enemy '%s' not found.",
                          def.configKey.c_str(), def.triggerEnemyKey.c_str());
            }
        }
        if (!def.encycloCardKey.empty()) {
            if (CustomCardDef* cd = FindCustomCardByKey(def.encycloCardKey, def.packId)) {
                def.encycloCardId = cd->id;
            } else {
                YYTK::Log(CLR_YELLOW, "[Dialogue] '%s' encyclopedia card '%s' not found.",
                          def.configKey.c_str(), def.encycloCardKey.c_str());
            }
        }
        if (!def.encycloEnemyKey.empty()) {
            if (CustomEnemyDef* ed = FindCustomEnemyByKey(def.encycloEnemyKey, def.packId)) {
                def.encycloEnemyId = ed->id;
            } else {
                YYTK::Log(CLR_YELLOW, "[Dialogue] '%s' encyclopedia enemy '%s' not found.",
                          def.configKey.c_str(), def.encycloEnemyKey.c_str());
            }
        }

        def.usesNativeEnemySlot = false;
        std::string nativeCand;
        if (def.encycloEnemyId >= FIRST_CUSTOM_ENEMY_ID) {
            if (def.encycloSlot == "encounter") {
                nativeCand = "enemy" + std::to_string(def.encycloEnemyId);
            } else if (def.encycloSlot == "kill") {
                nativeCand = "enemywin" + std::to_string(def.encycloEnemyId);
            } else if (def.encycloSlot == "alt_encounter") {
                nativeCand = "enemy" + std::to_string(def.encycloEnemyId) + ".1";
            } else if (def.encycloSlot == "alt_kill") {
                nativeCand = "enemywin" + std::to_string(def.encycloEnemyId) + ".1";
            }
        }

        if (!nativeCand.empty() && claimedNativeIds.find(nativeCand) == claimedNativeIds.end()) {
            def.dialogId = nativeCand;
            def.usesNativeEnemySlot = true;
            claimedNativeIds.insert(nativeCand);
        } else {
            def.dialogId = "cc_" + SanitizeIdPart(def.packId) + "_" + SanitizeIdPart(def.key);
        }

        YYTK::Log(CLR_AQUA, "[Dialogue] Registered '%s' -> dia_%s (title=\"%s\", nativeEnemySlot=%d, trig=%d)",
                  def.configKey.c_str(), def.dialogId.c_str(), def.title.c_str(),
                  def.usesNativeEnemySlot ? 1 : 0, static_cast<int>(def.triggerType));
    }
}

void LoadCustomSpeakerAssets() {
    for (auto& spk : g_CustomSpeakers) {
        if (!spk.portraitFile.empty()) {
            if (!FileExistsDialogue(spk.portraitFile)) {
                YYTK::Log(CLR_YELLOW, "[Dialogue] Speaker '%s' portrait not found: %s",
                          spk.key.c_str(), spk.portraitFile.c_str());
            } else {
                std::string loadPath = spk.portraitFile;
                std::string tmpPath;
                int pw = 0, ph = 0;
                if (StripExteriorBlackToTempPng(spk.portraitFile, tmpPath, pw, ph)) {
                    loadPath = tmpPath;
                }
                int frames = (spk.frames > 0) ? spk.frames : 1;
                int spr = YYTK::CallBuiltin("sprite_add", {
                    YYTK::MakeString(loadPath.c_str()),
                    RValue::FromDouble(static_cast<double>(frames)),
                    RValue::FromBool(false),
                    RValue::FromBool(false),
                    RValue::FromDouble(static_cast<double>(spk.originX)),
                    RValue::FromDouble(static_cast<double>(spk.originY))
                }).AsInt(-1);
                if (spr >= 0) {
                    YYTK::CallBuiltin("sprite_set_offset", {
                        RValue::FromDouble(static_cast<double>(spr)),
                        RValue::FromDouble(static_cast<double>(spk.originX)),
                        RValue::FromDouble(static_cast<double>(spk.originY))
                    });
                    if (frames > 1) {
                        YYTK::CallBuiltin("sprite_set_speed", {
                            RValue::FromDouble(static_cast<double>(spr)),
                            RValue::FromDouble(spk.fps > 0.0 ? spk.fps : 6.0),
                            RValue::FromDouble(0.0) // spritespeed_framespersecond
                        });
                    }
                    spk.portraitSpr = spr;
                    YYTK::Log(CLR_GREEN, "[Dialogue] Loaded speaker '%s' portrait -> spr=%d (frames=%d, orig=%d,%d)",
                              spk.key.c_str(), spr, frames, spk.originX, spk.originY);
                } else {
                    YYTK::Log(CLR_RED, "[Dialogue] sprite_add failed for speaker '%s': %s",
                              spk.key.c_str(), loadPath.c_str());
                }
            }
        }

        int snd = LoadCustomOrVanillaSound(spk.talkSoundPath, spk.talkSoundVanillaName);
        if (snd < 0) {
            snd = SND_TALK_HERO;
        }
        spk.talkSndId = snd;
        YYTK::Log(CLR_AQUA, "[Dialogue] Speaker '%s' talk sound -> snd=%d", spk.key.c_str(), spk.talkSndId);
    }
}

bool MatchCustomDialogueIniSection(const char* section) {
    if (!section || strncmp(section, "dia_", 4) != 0) return false;
    return FindCustomDialogueByDialogId(section + 4) != nullptr;
}

bool MatchCustomDialogueIniKey(const char* section, const char* key, bool& outFound, std::string& outVal) {
    outFound = false;
    outVal.clear();
    if (!section || !key || strncmp(section, "dia_", 4) != 0) return false;

    const CustomDialogueDef* def = FindCustomDialogueByDialogId(section + 4);
    if (!def) return false;

    if (strcmp(key, "dialog_list") == 0) {
        std::string s;
        for (size_t i = 0; i < def->speakers.size(); ++i) {
            if (i > 0) s.push_back(',');
            s += def->speakers[i];
        }
        // Vanilla o_dialog_Alarm_0 always reads slot 1 (right speaker) via string_char_at;
        // pad single-speaker dialogues with -EMPTY just like vanilla dia_enemywin8/25.
        if (def->speakers.size() == 1) {
            s += ",-EMPTY";
        }
        outVal = std::move(s);
        outFound = true;
        return true;
    }

    if (strcmp(key, "dialog_place") == 0) {
        std::string s;
        for (size_t i = 0; i < def->lines.size(); ++i) {
            if (i > 0) s.push_back(',');
            s += std::to_string(def->lines[i].speakerIdx);
        }
        outVal = std::move(s);
        outFound = true;
        return true;
    }

    if (strncmp(key, "text_", 5) == 0) {
        int idx = -1;
        if (!ParseNonNegIntSuffix(key + 5, idx)) return false;
        if (idx >= 0 && static_cast<size_t>(idx) < def->lines.size()) {
            outVal = NormalizeGmlText(def->lines[static_cast<size_t>(idx)].text);
            outFound = true;
        }
        return true;
    }

    return false;
}

RValue* __cdecl HookFileIniSectionExists(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 2 && args && args[1]) {
        const char* sec = args[1]->AsCStr();
        if (sec && strncmp(sec, "dia_", 4) == 0) {
            if (const CustomDialogueDef* def = FindCustomDialogueByDialogId(sec + 4)) {
                bool allow = true;
                // Keep manual native-slot enemy dialogues visible in Encyclopedia & active o_dialog
                // without letting vanilla battle start/end ___dialog auto-trigger them out of turn.
                if (def->usesNativeEnemySlot && def->triggerType == DialogueTriggerType::Manual) {
                    allow = g_InEncyclopediaDraw ||
                            YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_CAMP_ENCYCLO))}).AsInt(0) > 0 ||
                            YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DIALOG))}).AsInt(0) > 0;
                }
                if (result) *result = RValue::FromDouble(allow ? 1.0 : 0.0);
                return result;
            }
        }
    }
    return OrigFileIniSectionExists(self, other, result, argc, args);
}

RValue* __cdecl HookDialogFaces(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 1 && args && args[0]) {
        const char* raw = args[0]->AsCStr();
        if (raw && raw[0] != '\0') {
            bool hasMinus = (raw[0] == '-');
            std::string cleanTag = hasMinus ? (raw + 1) : raw;
            while (!cleanTag.empty() && (cleanTag.back() == ';' || cleanTag.back() == ' ' || cleanTag.back() == '\t')) {
                cleanTag.pop_back();
            }
            if (const CustomSpeakerDef* spk = FindCustomSpeaker(cleanTag)) {
                if (spk->portraitSpr >= 0) {
                    ++g_CustomSpeakerFaceResolveCount;
                    if (!g_LoggedCustomFaceResolve) {
                        g_LoggedCustomFaceResolve = true;
                        YYTK::Log(CLR_AQUA, "[Dialogue] Resolving custom speaker '%s' (minus=%d, argc=%d) -> spr=%d, snd=%d",
                                  spk->key.c_str(), hasMinus ? 1 : 0, argc, spk->portraitSpr, spk->talkSndId);
                    }

                    const char* slotVar = hasMinus ? "spr1" : "spr";
                    int prevSpr = self ? YYTK::GetInstVar(self, slotVar).AsInt(-1) : -1;
                    bool alreadySameCustom = (self != nullptr && prevSpr == spk->portraitSpr);
                    bool switchingFromYota = (self != nullptr && prevSpr == SPR_S_DIA_PORTRYOTA);
                    const char* proxyTag = switchingFromYota ? (hasMinus ? "-VAMP0" : "VAMP0")
                                                             : (hasMinus ? "-YOTA" : "YOTA");
                    int proxySpr = switchingFromYota ? SPR_S_DIA_PORTRVAMP : SPR_S_DIA_PORTRYOTA;

                    if (alreadySameCustom) {
                        YYTK::SetInstVar(self, slotVar, RValue::FromDouble(static_cast<double>(proxySpr)));
                    }

                    RValue origArg0 = *args[0];
                    *args[0] = YYTK::MakeString(proxyTag);
                    RValue* ret = OrigDialogFaces(self, other, result, argc, args);
                    *args[0] = origArg0;

                    if (self) {
                        for (const char* vname : {"spr", "spr1", "sprprev", "sprprev1"}) {
                            int cur = YYTK::GetInstVar(self, vname).AsInt(-1);
                            if (cur == proxySpr) {
                                YYTK::SetInstVar(self, vname, RValue::FromDouble(static_cast<double>(spk->portraitSpr)));
                            }
                        }
                        if (argc == 1 && spk->talkSndId >= 0) {
                            YYTK::SetInstVar(self, "snd", RValue::FromDouble(static_cast<double>(spk->talkSndId)));
                        }
                        RValue dnRv = YYTK::GetInstVar(self, "dialog_name");
                        if (const char* dn = dnRv.AsCStr()) {
                            if (CustomDialogueDef* def = FindCustomDialogueByDialogId(dn)) {
                                if (!def->seen) {
                                    MarkCustomDialogueSeen(*def, true);
                                }
                            }
                        }
                    }

                    if (ret) {
                        *ret = RValue::FromDouble(static_cast<double>(spk->portraitSpr));
                        return ret;
                    }
                    if (result) {
                        *result = RValue::FromDouble(static_cast<double>(spk->portraitSpr));
                    }
                    return result;
                }
            }
        }
    }
    return OrigDialogFaces(self, other, result, argc, args);
}

void SyncCustomDialoguesOpenList() {
    double dlgOpen = YYTK::GetGlobalVar("_dialogues_open").AsDouble(-1.0);
    if (!DsListExists(dlgOpen)) return;
    for (const auto& def : g_CustomDialogues) {
        if (def.seen || def.encycloUnlockedByDefault) {
            DsListEnsureContainsString(dlgOpen, def.dialogId);
        }
    }
}

void StripCustomDialoguesOpen(EncycloSaveBackup& backup) {
    backup.strippedDialoguesOpen.clear();
    double dlgOpen = YYTK::GetGlobalVar("_dialogues_open").AsDouble(-1.0);
    if (!DsListExists(dlgOpen)) return;
    for (const auto& def : g_CustomDialogues) {
        if (DsListFindString(dlgOpen, def.dialogId) >= 0) {
            backup.strippedDialoguesOpen.push_back(def.dialogId);
            DsListRemoveAllString(dlgOpen, def.dialogId);
        }
    }
}

void RestoreCustomDialoguesOpen(const EncycloSaveBackup& backup) {
    double dlgOpen = YYTK::GetGlobalVar("_dialogues_open").AsDouble(-1.0);
    if (!DsListExists(dlgOpen)) return;
    for (const auto& id : backup.strippedDialoguesOpen) {
        DsListEnsureContainsString(dlgOpen, id);
    }
}

void QueueCustomDialogue(const std::string& dialogId, int delayFrames) {
    if (dialogId.empty()) return;
    if (!g_QueuedDialogueId.empty()) return;
    if (FindCustomDialogueByDialogId(dialogId) == nullptr) return;
    g_QueuedDialogueId = dialogId;
    g_QueuedDialogueDelayFrames = std::max(0, delayFrames);
}

void MarkCustomDialogueSeen(CustomDialogueDef& def, bool saveToDisk) {
    double dlgOpen = YYTK::GetGlobalVar("_dialogues_open").AsDouble(-1.0);
    bool changed = false;
    if (!def.seen) {
        def.seen = true;
        changed = true;
    }
    if (DsListExists(dlgOpen)) {
        DsListEnsureContainsString(dlgOpen, def.dialogId);
    }
    for (const auto& linkedKey : def.alsoUnlockKeys) {
        if (CustomDialogueDef* peer = FindCustomDialogueByKey(linkedKey, def.packId)) {
            if (!peer->seen) {
                peer->seen = true;
                changed = true;
            }
            if (DsListExists(dlgOpen)) {
                DsListEnsureContainsString(dlgOpen, peer->dialogId);
            }
        }
    }
    if (changed && saveToDisk && !g_AutoTestBlockDiskWrites) {
        SaveConfig();
    }
}

bool LaunchCustomDialogueNow(CustomDialogueDef& def) {
    if (!OrigTextsAll) {
        YYTK::Log(CLR_RED, "[Dialogue] OrigTextsAll unavailable; cannot launch '%s'.", def.dialogId.c_str());
        return false;
    }
    if (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DIALOG))}).AsInt(0) > 0) {
        return false;
    }

    g_LastCreatedDialogInst = nullptr;
    double dId = YYTK::CallBuiltin("instance_create_depth", {
        RValue::FromDouble(0.0),
        RValue::FromDouble(0.0),
        RValue::FromDouble(-13500.0),
        RValue::FromDouble(static_cast<double>(OBJ_O_DIALOG))
    }).AsDouble(-1.0);
    if (dId <= 0.0) {
        YYTK::Log(CLR_RED, "[Dialogue] instance_create_depth(o_dialog) failed for '%s'.", def.dialogId.c_str());
        return false;
    }

    CInstance* dlgInst = g_LastCreatedDialogInst ? g_LastCreatedDialogInst : YYTK::GlobalInst();
    RValue a0 = YYTK::MakeString("dialog");
    RValue a1 = YYTK::MakeString(def.dialogId.c_str());
    RValue a2 = YYTK::MakeString("");
    RValue* argv[3] = {&a0, &a1, &a2};
    RValue res;
    OrigTextsAll(dlgInst, dlgInst, &res, 3, argv);
    YYTK::SetInstVar(dId, "dialog_name", YYTK::MakeString(def.dialogId.c_str()));

    MarkCustomDialogueSeen(def, true);

    ++g_CustomDialoguePlayedCount;
    YYTK::Log(CLR_GREEN, "[Dialogue] Launched '%s' (dia_%s) -> o_dialog id=%.0f.",
              def.configKey.c_str(), def.dialogId.c_str(), dId);
    return true;
}

void OnCardPlacedDialogue(int cardId) {
    if (g_AutoTestActive) return;
    for (const auto& def : g_CustomDialogues) {
        if (def.triggerType != DialogueTriggerType::CardPlace) continue;
        if (def.triggerCardId != cardId) continue;
        if (def.triggerOnce && def.seen) continue;
        QueueCustomDialogue(def.dialogId, 6);
        return;
    }
}

void OnCardTransformedDialogue(int resultCardId) {
    if (g_AutoTestActive) return;
    for (const auto& def : g_CustomDialogues) {
        if (def.triggerType != DialogueTriggerType::CardTransform) continue;
        if (def.triggerCardId != resultCardId) continue;
        if (def.triggerOnce && def.seen) continue;
        QueueCustomDialogue(def.dialogId, 10);
        return;
    }
}

void OnBattleStartDialogue(CInstance* fightWin) {
    if (g_AutoTestActive || !fightWin) return;
    int fwId = ::GetInstanceId(fightWin);
    if (fwId <= 0 || g_DialogSeenFightWinIds.find(fwId) != g_DialogSeenFightWinIds.end()) return;
    g_DialogSeenFightWinIds.insert(fwId);

    int feCnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_ENEMY))}).AsInt(0);
    for (int i = 0; i < feCnt; ++i) {
        double feId = YYTK::CallBuiltin("instance_find", {
            RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_ENEMY)),
            RValue::FromDouble(static_cast<double>(i))
        }).AsDouble(-1.0);
        if (feId <= 0.0) continue;
        int enemyId = YYTK::GetInstVar(feId, "enemy").AsInt(-1);
        for (const auto& def : g_CustomDialogues) {
            if (def.triggerType != DialogueTriggerType::EnemyEncounter) continue;
            if (def.usesNativeEnemySlot && def.encycloSlot == "encounter") continue;
            if (def.triggerEnemyId != enemyId) continue;
            if (def.triggerOnce && def.seen) continue;
            QueueCustomDialogue(def.dialogId, 2);
            return;
        }
    }
}

void OnCustomEnemyDiedInBattle(int enemyId) {
    if (enemyId < 0) return;
    if (CustomEnemyDef* def = FindCustomEnemy(enemyId)) {
        ++def->killCount;
        if (!g_AutoTestBlockDiskWrites) {
            SaveConfig();
        }
    }
    if (g_ActiveCoinFlipBattle.active &&
        g_ActiveCoinFlipBattle.isHeads &&
        enemyId == g_ActiveCoinFlipBattle.headsEnemyId) {
        g_ActiveCoinFlipBattle.headsEnemyKilled = true;
        TriggerBystanderDeathOnHeadsKill();
    }
    if (g_AutoTestActive) return;
    g_DialogPendingKillEnemyIds.insert(enemyId);
}

void OnCampTickDialogues() {
    g_ExpSettleFrames = 0;
    g_ExpStartDialogueChecked = false;
    ++g_CampSettleFrames;
    if (g_AutoTestActive) return;

    PollDialogueHotkeys();
    if (YYTK::GetGlobalVar("menu_open").AsDouble(0.0) >= 0.5) return;

    if (!g_CampEnterDialogueChecked && g_CampSettleFrames >= 20) {
        g_CampEnterDialogueChecked = true;
        for (const auto& def : g_CustomDialogues) {
            if (def.triggerType != DialogueTriggerType::CampEnter) continue;
            if (def.triggerOnce && def.seen) continue;
            QueueCustomDialogue(def.dialogId, 0);
            break;
        }
    }
    ProcessQueuedDialogue();
}

void OnExpeditionTickDialogues() {
    g_CampSettleFrames = 0;
    g_CampEnterDialogueChecked = false;
    ++g_ExpSettleFrames;
    if (g_AutoTestActive) {
        if (YYTK::GetGlobalVar("menu_open").AsDouble(0.0) < 0.5) {
            ProcessQueuedDialogue();
        }
        return;
    }

    PollDialogueHotkeys();
    if (YYTK::GetGlobalVar("menu_open").AsDouble(0.0) >= 0.5) return;

    if (!g_ExpStartDialogueChecked && g_ExpSettleFrames >= 20) {
        g_ExpStartDialogueChecked = true;
        for (const auto& def : g_CustomDialogues) {
            if (def.triggerType != DialogueTriggerType::ExpeditionStart) continue;
            if (def.triggerOnce && def.seen) continue;
            QueueCustomDialogue(def.dialogId, 0);
            break;
        }
    }

    if (!g_DialogPendingKillEnemyIds.empty() &&
        YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW))}).AsInt(0) <= 0) {
        for (int enemyId : g_DialogPendingKillEnemyIds) {
            bool queued = false;
            for (const auto& def : g_CustomDialogues) {
                if (def.triggerType != DialogueTriggerType::EnemyKill) continue;
                if (def.usesNativeEnemySlot && def.encycloSlot == "kill") continue;
                if (def.triggerEnemyId != enemyId) continue;
                if (def.triggerOnce && def.seen) continue;
                QueueCustomDialogue(def.dialogId, 4);
                queued = true;
                break;
            }
            if (queued) break;
        }
        g_DialogPendingKillEnemyIds.clear();
    }

    ProcessQueuedDialogue();
}

void ResetExpeditionDialogueState() {
    g_ExpSettleFrames = 0;
    g_ExpStartDialogueChecked = false;
    g_DialogSeenFightWinIds.clear();
    g_DialogPendingKillEnemyIds.clear();
    g_QueuedDialogueId.clear();
    g_QueuedDialogueDelayFrames = 0;
}

void PostPatchEncyclopediaDialogues(CInstance* encycloSelf, double argX, double argY) {
    if (!encycloSelf) return;

    int type = YYTK::GetInstVar(encycloSelf, "type").AsInt(-1);
    int sel  = YYTK::GetInstVar(encycloSelf, "select").AsInt(-1);
    double dlgOpen = YYTK::GetGlobalVar("_dialogues_open").AsDouble(-1.0);

    // Step A: separate native-slot enemy dialogues from custom extra dialogues
    std::vector<std::string> extraIds;
    std::vector<const CustomDialogueDef*> extras;
    std::unordered_map<std::string, const CustomDialogueDef*> nativeForSel;
    for (const auto& def : g_CustomDialogues) {
        if (type == 1 && def.encycloEnemyId == sel && sel >= 0 && def.usesNativeEnemySlot) {
            nativeForSel[def.dialogId] = &def;
        } else if (!def.usesNativeEnemySlot) {
            if (type == 0 && def.encycloCardId == sel && sel >= 0) {
                extras.push_back(&def);
                extraIds.push_back(def.dialogId);
            } else if (type == 1 && def.encycloEnemyId == sel && sel >= 0) {
                extras.push_back(&def);
                extraIds.push_back(def.dialogId);
            }
        }
    }

    // Step B: keep native-slot enemy buttons synced, destroy stale custom buttons, reuse active extras
    int existingCnt = YYTK::CallBuiltin("instance_number", {
        RValue::FromDouble(static_cast<double>(OBJ_O_CAMP_ENCYCLO_DIALOG))
    }).AsInt(0);
    bool hasVanillaDlgBtn = false;
    std::unordered_map<std::string, double> existingById;
    for (int i = existingCnt - 1; i >= 0; --i) {
        double bid = YYTK::CallBuiltin("instance_find", {
            RValue::FromDouble(static_cast<double>(OBJ_O_CAMP_ENCYCLO_DIALOG)),
            RValue::FromDouble(static_cast<double>(i))
        }).AsDouble(-1.0);
        if (bid <= 0.0) continue;
        RValue di = YYTK::GetInstVar(bid, "dialog");
        const char* cs = di.AsCStr();
        std::string dlgIdx = cs ? cs : "";

        auto nit = nativeForSel.find(dlgIdx);
        if (nit != nativeForSel.end()) {
            const CustomDialogueDef* ndef = nit->second;
            hasVanillaDlgBtn = true;
            bool isUnlocked = ndef->seen || ndef->encycloUnlockedByDefault;
            int openIdx = -1;
            if (DsListExists(dlgOpen)) {
                if (isUnlocked) {
                    DsListEnsureContainsString(dlgOpen, ndef->dialogId);
                }
                openIdx = DsListFindString(dlgOpen, ndef->dialogId);
            } else if (isUnlocked) {
                openIdx = 0;
            }
            YYTK::SetInstVar(bid, "open",     RValue::FromDouble(static_cast<double>(openIdx)));
            YYTK::SetInstVar(bid, "disabled", RValue::FromDouble(openIdx < 0 ? 1.0 : 0.0));
            if (openIdx >= 0 && !ndef->title.empty()) {
                YYTK::SetInstVar(bid, "name", YYTK::MakeString(ndef->title.c_str()));
            }
            continue;
        }

        bool isExtra = false;
        for (const auto& eid : extraIds) {
            if (eid == dlgIdx) {
                isExtra = true;
                break;
            }
        }
        if (dlgIdx.rfind("cc_", 0) == 0 && !isExtra) {
            YYTK::CallBuiltin("instance_destroy", {RValue::FromDouble(bid)});
            continue;
        }
        if (!isExtra) {
            hasVanillaDlgBtn = true;
        } else {
            existingById[dlgIdx] = bid;
        }
    }

    // Fix vanilla ___encyclopedia_draw off-by-one row height when an enemy has an odd count of
    // native dialogues (e.g. only dia_enemy<id> without dia_enemywin<id>): vanilla leaves
    // dia_create = 1 so y advances by (1-1)*22+10 = 10px instead of 32px, overlapping RESOURCE DROPS.
    if (type == 1 && !nativeForSel.empty()) {
        int neededDiaCreate = static_cast<int>((nativeForSel.size() + 1) / 2) + 1;
        int curDiaCreate = YYTK::GetInstVar(encycloSelf, "dia_create").AsInt(0);
        if (curDiaCreate > 0 && curDiaCreate < neededDiaCreate) {
            YYTK::SetInstVar(encycloSelf, "dia_create", RValue::FromDouble(static_cast<double>(neededDiaCreate)));
            YYTK::SetInstVar(encycloSelf, "surf_ready", RValue::FromDouble(0.0));
            YYTK::Log(CLR_AQUA, "[Dialogue] Adjusted enemy %d dia_create %d -> %d and queued right_surf redraw.",
                      sel, curDiaCreate, neededDiaCreate);
        }
    }

    if (extras.empty()) return;

    double curH = YYTK::GetInstVar(encycloSelf, "pedia_height_right").AsDouble(200.0);
    double encDepth = YYTK::GetInstVar(encycloSelf, "depth").AsDouble(-11000.0);
    double paneW = 310.0;
    double shiftR = YYTK::GetInstVar(encycloSelf, "pedia_shift_right").AsDouble(0.0);

    double btnStartY = curH + 12.0;
    if (!hasVanillaDlgBtn) {
        double lineY = curH + 18.0;
        if (OrigEncycloLineDraw) {
            RValue la0 = RValue::FromDouble(argX + 12.0);
            RValue la1 = RValue::FromDouble(lineY);
            RValue la2 = RValue::FromDouble(1.0);
            RValue* lArgv[3] = {&la0, &la1, &la2};
            RValue lRes;
            OrigEncycloLineDraw(encycloSelf, encycloSelf, &lRes, 3, lArgv);
        } else {
            YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(GmlRgb(120, 118, 110))});
            YYTK::CallBuiltin("draw_line", {
                RValue::FromDouble(argX + 6.0), RValue::FromDouble(lineY),
                RValue::FromDouble(argX + paneW - 6.0), RValue::FromDouble(lineY)
            });
        }

        RValue fb = YYTK::GetGlobalVar("font_big");
        if (OrigDrawSetFont) {
            RValue* fPtr = &fb;
            RValue fRes;
            OrigDrawSetFont(encycloSelf, encycloSelf, &fRes, 1, &fPtr);
        } else {
            YYTK::CallBuiltin("draw_set_font", {fb});
        }
        YYTK::CallBuiltin("draw_set_halign", {RValue::FromDouble(1.0)});
        YYTK::CallBuiltin("draw_set_valign", {RValue::FromDouble(0.0)});
        YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(GmlRgb(220, 210, 190))});
        YYTK::CallBuiltin("draw_text", {
            RValue::FromDouble(argX + 155.0),
            RValue::FromDouble(lineY + 7.0),
            YYTK::MakeString("DIALOGUES")
        });
        YYTK::CallBuiltin("draw_set_halign", {RValue::FromDouble(0.0)});
        YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(16777215.0)});
        btnStartY = lineY + 25.0;
    }

    static bool s_LoggedFirstCustomDlgBtn = false;
    for (size_t idx = 0; idx < extras.size(); ++idx) {
        const CustomDialogueDef* def = extras[idx];
        int col = static_cast<int>(idx % 2);
        int row = static_cast<int>(idx / 2);
        double btnX = (col == 0) ? (argX + 8.0) : (argX + 158.0);
        double btnBaseY = btnStartY + static_cast<double>(row) * 24.0;
        double btnId = -1.0;
        auto it = existingById.find(def->dialogId);
        if (it != existingById.end()) {
            btnId = it->second;
            YYTK::SetInstVar(btnId, "x", RValue::FromDouble(btnX));
            YYTK::SetInstVar(btnId, "y", RValue::FromDouble(btnBaseY - shiftR));
            YYTK::SetInstVar(btnId, "depth", RValue::FromDouble(encDepth - 5.0));
        } else {
            btnId = YYTK::CallBuiltin("instance_create_depth", {
                RValue::FromDouble(btnX),
                RValue::FromDouble(btnBaseY - shiftR),
                RValue::FromDouble(encDepth - 5.0),
                RValue::FromDouble(static_cast<double>(OBJ_O_CAMP_ENCYCLO_DIALOG))
            }).AsDouble(-1.0);
        }
        if (btnId > 0.0) {
            bool isUnlocked = def->seen || def->encycloUnlockedByDefault;
            int openIdx = -1;
            if (DsListExists(dlgOpen)) {
                if (isUnlocked) {
                    DsListEnsureContainsString(dlgOpen, def->dialogId);
                }
                openIdx = DsListFindString(dlgOpen, def->dialogId);
            } else if (isUnlocked) {
                openIdx = 0;
            }
            std::string label = (openIdx >= 0) ? (def->title.empty() ? def->key : def->title) : "Locked";
            YYTK::SetInstVar(btnId, "dialog",   YYTK::MakeString(def->dialogId.c_str()));
            YYTK::SetInstVar(btnId, "open",     RValue::FromDouble(static_cast<double>(openIdx)));
            YYTK::SetInstVar(btnId, "disabled", RValue::FromDouble(openIdx < 0 ? 1.0 : 0.0));
            YYTK::SetInstVar(btnId, "name",     YYTK::MakeString(label.c_str()));
            YYTK::SetInstVar(btnId, "yy",       RValue::FromDouble(btnBaseY));
            if (!s_LoggedFirstCustomDlgBtn) {
                s_LoggedFirstCustomDlgBtn = true;
                YYTK::Log(CLR_AQUA, "[Dialogue] Placed custom o_camp_encyclo_dialog '%s' at (%.0f,%.0f) open=%d name='%s' arg=(%.0f,%.0f)",
                          def->dialogId.c_str(), btnX, btnBaseY, openIdx, label.c_str(), argX, argY);
            }
        }
    }

    double totalRows = static_cast<double>((extras.size() + 1) / 2);
    YYTK::SetInstVar(encycloSelf, "pedia_height_right", RValue::FromDouble(btnStartY + totalRows * 24.0 + 12.0));
}

} // namespace CustomCardMod
