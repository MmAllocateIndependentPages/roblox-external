// esp/aimbot/menu
#include "ui.h"
#include "render.h"
#include "memory.h"
#include "offsets.h"
#include <stdio.h>
#include <vector>
#include <string>
#include <mutex>
#include <math.h>

// bone ids
enum BoneId {
    BONE_HEAD, BONE_UPPERTORSO, BONE_LOWERTORSO,
    BONE_LUPPERARM, BONE_LLOWERARM, BONE_LHAND,
    BONE_RUPPERARM, BONE_RLOWERARM, BONE_RHAND,
    BONE_LUPPERLEG, BONE_LLOWERLEG, BONE_LFOOT,
    BONE_RUPPERLEG, BONE_RLOWERLEG, BONE_RFOOT,
    BONE_COUNT
};

// r15 names
static const char* BONE_NAMES_R15[] = {
    "Head", "UpperTorso", "LowerTorso",
    "LeftUpperArm", "LeftLowerArm", "LeftHand",
    "RightUpperArm", "RightLowerArm", "RightHand",
    "LeftUpperLeg", "LeftLowerLeg", "LeftFoot",
    "RightUpperLeg", "RightLowerLeg", "RightFoot"
};

// bone links
static const int SKEL_CONNECTIONS[][2] = {
    {BONE_HEAD, BONE_UPPERTORSO},
    {BONE_UPPERTORSO, BONE_LOWERTORSO},
    {BONE_UPPERTORSO, BONE_LUPPERARM}, {BONE_LUPPERARM, BONE_LLOWERARM}, {BONE_LLOWERARM, BONE_LHAND},
    {BONE_UPPERTORSO, BONE_RUPPERARM}, {BONE_RUPPERARM, BONE_RLOWERARM}, {BONE_RLOWERARM, BONE_RHAND},
    {BONE_LOWERTORSO, BONE_LUPPERLEG}, {BONE_LUPPERLEG, BONE_LLOWERLEG}, {BONE_LLOWERLEG, BONE_LFOOT},
    {BONE_LOWERTORSO, BONE_RUPPERLEG}, {BONE_RUPPERLEG, BONE_RLOWERLEG}, {BONE_RLOWERLEG, BONE_RFOOT},
};
static const int SKEL_COUNT = sizeof(SKEL_CONNECTIONS) / sizeof(SKEL_CONNECTIONS[0]);

// player data
struct CachedPlayer {
    std::string name;
    Vec3 position;
    float health;
    float maxHealth;
    bool isLocal;
    uint64_t primAddr;
    uint64_t humanoidAddr;
    uint64_t bonePrims[BONE_COUNT];
    Vec3 bonePos[BONE_COUNT];
    bool hasSkeleton;
};

// shared state
static std::vector<CachedPlayer> g_players;
static std::mutex g_playerMutex;
static int g_playerCount = 0;

// game state
inline rbx::instance_t g_datamodel;
inline rbx::instance_t g_workspace;
inline std::vector<rbx::instance_t> g_cachedPlayers;
inline uint64_t g_localPlayerAddr = 0;

// cache players
void CacheServices() {
    uint64_t module = canada->get_module_address();
    if (!module) return;

    // find ve
    uint64_t veAddr = canada->read<uint64_t>(module + Offsets::VisualEngine::Pointer);
    uint64_t gameDM = 0;

    // ve -> fakedm -> realdm
    if (veAddr && Offsets::VisualEngine::FakeDataModel) {
        uint64_t veFakeDM = canada->read<uint64_t>(veAddr + Offsets::VisualEngine::FakeDataModel);
        if (veFakeDM) {
            uint64_t realDM = canada->read<uint64_t>(veFakeDM + Offsets::FakeDataModel::RealDataModel);
            if (realDM) {
                rbx::instance_t test(realDM);
                std::string name = test.get_name();
                if (name != "LuaApp" && name != "App")
                    gameDM = realDM;
            }
        }
    }

    // dm fallback
    if (!gameDM) {
        uint64_t fakeDM = canada->read<uint64_t>(module + Offsets::FakeDataModel::Pointer);
        if (fakeDM) {
            uint64_t realDM = canada->read<uint64_t>(fakeDM + Offsets::FakeDataModel::RealDataModel);
            if (realDM) gameDM = realDM;
        }
    }

    if (!gameDM) return;

    g_datamodel = rbx::instance_t(gameDM);

    // find players
    uint64_t playersAddr = g_datamodel.find_first_child("Players");
    if (!playersAddr) playersAddr = g_datamodel.find_first_child_by_class("Players");
    if (!playersAddr) return;

    rbx::instance_t players(playersAddr);
    g_localPlayerAddr = canada->read<uint64_t>(playersAddr + Offsets::Player::LocalPlayer);
    g_cachedPlayers = players.get_children();

    std::vector<CachedPlayer> temp;
    for (const auto& player : g_cachedPlayers) {
        CachedPlayer cp = {};
        cp.name = player.get_name();
        cp.isLocal = (player.address == g_localPlayerAddr);
        cp.health = 0; cp.maxHealth = 100;
        cp.hasSkeleton = false;

        // get character
        rbx::instance_t character = player.get_model_instance();
        if (character.address) {
            // get health
            uint64_t humanoid = character.find_first_child("Humanoid");
            if (humanoid) {
                cp.humanoidAddr = humanoid;
                cp.health = canada->read<float>(humanoid + Offsets::Humanoid::Health);
                cp.maxHealth = canada->read<float>(humanoid + Offsets::Humanoid::MaxHealth);
            }

            // get hrp
            uint64_t hrp = character.find_first_child("HumanoidRootPart");
            if (hrp) {
                uint64_t prim = canada->read<uint64_t>(hrp + Offsets::BasePart::Primitive);
                if (prim) {
                    cp.primAddr = prim;
                    cp.position = canada->read<Vec3>(prim + 0x11C);
                }
            }

            // get bones
            auto children = character.get_children();
            for (const auto& child : children) {
                std::string cname = child.get_name();
                // r15 bones
                for (int b = 0; b < BONE_COUNT; b++) {
                    if (cname == BONE_NAMES_R15[b]) {
                        uint64_t prim = canada->read<uint64_t>(child.address + Offsets::BasePart::Primitive);
                        if (prim) {
                            cp.bonePrims[b] = prim;
                            cp.bonePos[b] = canada->read<Vec3>(prim + 0x11C);
                            cp.hasSkeleton = true;
                        }
                    }
                }
                // r6 fallback
                if (cname == "Torso") {
                    uint64_t prim = canada->read<uint64_t>(child.address + Offsets::BasePart::Primitive);
                    if (prim) {
                        if (!cp.bonePrims[BONE_UPPERTORSO]) { cp.bonePrims[BONE_UPPERTORSO] = prim; cp.hasSkeleton = true; }
                        if (!cp.bonePrims[BONE_LOWERTORSO]) cp.bonePrims[BONE_LOWERTORSO] = prim;
                    }
                }
                if (cname == "Left Arm") {
                    uint64_t prim = canada->read<uint64_t>(child.address + Offsets::BasePart::Primitive);
                    if (prim && !cp.bonePrims[BONE_LUPPERARM]) { cp.bonePrims[BONE_LUPPERARM] = prim; cp.hasSkeleton = true; }
                }
                if (cname == "Right Arm") {
                    uint64_t prim = canada->read<uint64_t>(child.address + Offsets::BasePart::Primitive);
                    if (prim && !cp.bonePrims[BONE_RUPPERARM]) { cp.bonePrims[BONE_RUPPERARM] = prim; cp.hasSkeleton = true; }
                }
                if (cname == "Left Leg") {
                    uint64_t prim = canada->read<uint64_t>(child.address + Offsets::BasePart::Primitive);
                    if (prim && !cp.bonePrims[BONE_LUPPERLEG]) { cp.bonePrims[BONE_LUPPERLEG] = prim; cp.hasSkeleton = true; }
                }
                if (cname == "Right Leg") {
                    uint64_t prim = canada->read<uint64_t>(child.address + Offsets::BasePart::Primitive);
                    if (prim && !cp.bonePrims[BONE_RUPPERLEG]) { cp.bonePrims[BONE_RUPPERLEG] = prim; cp.hasSkeleton = true; }
                }
            }
        }
        temp.push_back(cp);
    }
    // swap data
    {
        std::lock_guard<std::mutex> lock(g_playerMutex);
        g_players = temp;
        g_playerCount = (int)temp.size();
    }
}

// per-frame update
void UpdatePositions() {
    std::lock_guard<std::mutex> lock(g_playerMutex);
    for (auto& p : g_players) {
        if (p.isLocal) continue;
        if (p.primAddr)
            p.position = canada->read<Vec3>(p.primAddr + 0x11C);
        if (p.humanoidAddr) {
            p.health = canada->read<float>(p.humanoidAddr + Offsets::Humanoid::Health);
            p.maxHealth = canada->read<float>(p.humanoidAddr + Offsets::Humanoid::MaxHealth);
        }
        for (int b = 0; b < BONE_COUNT; b++) {
            if (p.bonePrims[b])
                p.bonePos[b] = canada->read<Vec3>(p.bonePrims[b] + 0x11C);
        }
    }
}

// hit test
static bool PointInRect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px <= x + w && py >= y && py <= y + h;
}

// key name
static const char* GetKeyName(int vk) {
    switch (vk) {
        case VK_LBUTTON: return "LMB";
        case VK_RBUTTON: return "RMB";
        case VK_MBUTTON: return "MMB";
        case VK_XBUTTON1: return "Mouse4";
        case VK_XBUTTON2: return "Mouse5";
        case VK_SHIFT: return "Shift";
        case VK_CONTROL: return "Ctrl";
        case VK_MENU: return "Alt";
        case VK_CAPITAL: return "Caps";
        default: {
            static char buf[32];
            UINT sc = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
            if (sc && GetKeyNameTextA(sc << 16, buf, sizeof(buf)))
                return buf;
            snprintf(buf, sizeof(buf), "0x%X", vk);
            return buf;
        }
    }
}

// menu vars
static int menuX = 100, menuY = 100;
static int dragOffX = 0, dragOffY = 0;
static bool dragging = false;
static bool prevMouseDown = false;
static bool prevMouseRight = false;
static bool waitingForKey = false;
static int waitFrames = 0;

// draw menu
void UI::DrawMenu(uint32_t* px, int sw, int sh, bool menuOpen, int& tab, int mouseX, int mouseY, bool mouseDown, bool mouseRightDown) {
    if (!menuOpen) {
        prevMouseDown = false;
        prevMouseRight = false;
        waitingForKey = false;
        return;
    }

    // edge detect
    bool clicked = mouseDown && !prevMouseDown;
    bool rightClicked = mouseRightDown && !prevMouseRight;
    prevMouseDown = mouseDown;
    prevMouseRight = mouseRightDown;

    // key binding (waits a few frames after click so it doesn't bind LMB)
    if (waitingForKey) {
        if (waitFrames > 0) {
            waitFrames--;
        } else {
            for (int vk = 1; vk < 166; vk++) {
                if (vk == VK_INSERT) continue;
                if (vk == VK_LBUTTON) continue;
                if (GetAsyncKeyState(vk) & 0x8000) {
                    if (vk == VK_ESCAPE) { waitingForKey = false; break; }
                    Settings::aimbotKey = vk;
                    waitingForKey = false;
                    break;
                }
            }
        }
    }

    int W = 400, H = 320;
    int titleH = 25;

    // drag titlebar
    if (mouseDown && PointInRect(mouseX, mouseY, menuX, menuY, W, titleH) && !dragging) {
        dragging = true;
        dragOffX = mouseX - menuX;
        dragOffY = mouseY - menuY;
    }
    if (!mouseDown) dragging = false;
    if (dragging) {
        menuX = mouseX - dragOffX;
        menuY = mouseY - dragOffY;
    }

    // bg + title
    Render::Fill(px, sw, sh, menuX, menuY, W, H, 0xE6181818);
    Render::Fill(px, sw, sh, menuX, menuY, W, titleH, 0xFF8C64FF);
    Render::Text(px, sw, sh, menuX + 8, menuY + 9, "roblox-external", 0xFFFFFFFF);

    // tabs
    int tabY = menuY + titleH + 5;
    uint32_t espCol = (tab == 0) ? 0xFF8C64FF : 0xFF444444;
    uint32_t aimCol = (tab == 1) ? 0xFF8C64FF : 0xFF444444;
    Render::Fill(px, sw, sh, menuX + 5, tabY, 60, 20, espCol);
    Render::Text(px, sw, sh, menuX + 20, tabY + 7, "ESP", 0xFFFFFFFF);
    Render::Fill(px, sw, sh, menuX + 70, tabY, 70, 20, aimCol);
    Render::Text(px, sw, sh, menuX + 78, tabY + 7, "Aimbot", 0xFFFFFFFF);

    if (clicked && PointInRect(mouseX, mouseY, menuX + 5, tabY, 60, 20)) tab = 0;
    if (clicked && PointInRect(mouseX, mouseY, menuX + 70, tabY, 70, 20)) tab = 1;

    int contentY = tabY + 30;
    int lx = menuX + 15;

    // checkbox
    auto toggle = [&](const char* label, bool& val, int row) {
        int y = contentY + row * 22;
        uint32_t c = val ? 0xFF8C64FF : 0xFF333333;
        Render::Fill(px, sw, sh, lx, y, 12, 12, c);
        Render::Rect(px, sw, sh, lx, y, 12, 12, 0xFF666666);
        Render::Text(px, sw, sh, lx + 18, y + 3, label, 0xFFCCCCCC);
        if (clicked && PointInRect(mouseX, mouseY, lx, y, 200, 14)) val = !val;
    };

    // slider
    auto slider = [&](const char* label, float& val, float minV, float maxV, int row) {
        int y = contentY + row * 22;
        Render::Text(px, sw, sh, lx, y, label, 0xFFCCCCCC);
        int barX = lx + 80, barW = 200;
        Render::Fill(px, sw, sh, barX, y + 3, barW, 6, 0xFF333333);
        int fillW = (int)((val - minV) / (maxV - minV) * barW);
        Render::Fill(px, sw, sh, barX, y + 3, fillW, 6, 0xFF8C64FF);
        char vbuf[16];
        snprintf(vbuf, sizeof(vbuf), "%.1f", val);
        Render::Text(px, sw, sh, barX + barW + 5, y, vbuf, 0xFFAAAAAA);
        if (mouseDown && PointInRect(mouseX, mouseY, barX, y, barW, 12)) {
            val = minV + (float)(mouseX - barX) / barW * (maxV - minV);
            if (val < minV) val = minV;
            if (val > maxV) val = maxV;
        }
    };

    if (tab == 0) {
        // esp tab
        toggle("Enabled", Settings::espEnabled, 0);
        toggle("Box", Settings::espBox, 1);
        toggle("Name", Settings::espName, 2);
        toggle("Health Bar", Settings::espHealth, 3);
        toggle("Snaplines", Settings::espSnaplines, 4);
        toggle("Distance", Settings::espDistance, 5);
        toggle("Skeleton", Settings::espSkeleton, 6);
    } else {
        // aim tab
        toggle("Enabled", Settings::aimbotEnabled, 0);
        toggle("FOV Circle", Settings::aimbotFovCircle, 1);

        slider("Smooth", Settings::aimbotSmoothing, 1.0f, 20.0f, 2);
        slider("FOV", Settings::aimbotFov, 10.0f, 500.0f, 3);

        // key bind
        int ky = contentY + 4 * 22;
        Render::Text(px, sw, sh, lx, ky, "Key:", 0xFFCCCCCC);
        int btnX = lx + 40, btnW = 80;
        uint32_t btnCol = waitingForKey ? 0xFFFF4444 : 0xFF444444;
        Render::Fill(px, sw, sh, btnX, ky, btnW, 14, btnCol);
        Render::Rect(px, sw, sh, btnX, ky, btnW, 14, 0xFF666666);
        const char* keyLabel = waitingForKey ? "press a bind..." : GetKeyName(Settings::aimbotKey);
        Render::Text(px, sw, sh, btnX + 4, ky + 4, keyLabel, 0xFFFFFFFF);
        if (clicked && PointInRect(mouseX, mouseY, btnX, ky, btnW, 14)) {
            waitingForKey = true;
            waitFrames = 10;
        }

        // hold/toggle
        int modeX = btnX + btnW + 10;
        const char* modeLabel = Settings::aimbotHoldMode ? "[Hold]" : "[Toggle]";
        Render::Text(px, sw, sh, modeX, ky + 4, modeLabel, 0xFF8C64FF);
        if (rightClicked && PointInRect(mouseX, mouseY, btnX, ky, btnW + 60, 14))
            Settings::aimbotHoldMode = !Settings::aimbotHoldMode;
    }

    // border
    Render::Rect(px, sw, sh, menuX, menuY, W, H, 0xFF8C64FF);
}

// draw esp
void UI::DrawESP(uint32_t* px, int sw, int sh, const float vm[16]) {
    if (!Settings::espEnabled) return;

    // snapshot
    std::vector<CachedPlayer> snapshot;
    {
        std::lock_guard<std::mutex> lock(g_playerMutex);
        snapshot = g_players;
    }

    for (const auto& p : snapshot) {
        if (p.isLocal) continue;
        if (p.position.x == 0 && p.position.y == 0 && p.position.z == 0) continue;
        if (p.health <= 0) continue;

        // w2s
        Vec2 screenPos;
        if (!Render::WorldToScreen(vm, (float)sw, (float)sh, p.position, screenPos)) continue;
        if (screenPos.x < -500 || screenPos.x > sw + 500 || screenPos.y < -500 || screenPos.y > sh + 500) continue;

        // box size
        Vec3 headPos = {p.position.x, p.position.y + 3.0f, p.position.z};
        Vec3 feetPos = {p.position.x, p.position.y - 3.0f, p.position.z};
        Vec2 headScreen, feetScreen;
        if (!Render::WorldToScreen(vm, (float)sw, (float)sh, headPos, headScreen)) continue;
        if (!Render::WorldToScreen(vm, (float)sw, (float)sh, feetPos, feetScreen)) continue;

        float boxH = feetScreen.y - headScreen.y;
        if (boxH < 5.0f || boxH > 2000.0f) continue;
        float boxW = boxH * 0.5f;
        int bx = (int)(screenPos.x - boxW / 2);
        int by = (int)headScreen.y;
        int bw = (int)boxW;
        int bh = (int)boxH;
        if (bw < 2) bw = 2;
        if (bh < 2) bh = 2;

        // box
        if (Settings::espBox)
            Render::Rect(px, sw, sh, bx, by, bw, bh, Settings::espBoxColor);

        // name
        if (Settings::espName)
            Render::Text(px, sw, sh, bx, by - 10, p.name.c_str(), 0xFFFFFFFF);

        // health bar + text
        if (Settings::espHealth && p.maxHealth > 0) {
            float ratio = p.health / p.maxHealth;
            if (ratio > 1.0f) ratio = 1.0f;
            if (ratio < 0.0f) ratio = 0.0f;
            int barH = (int)(bh * ratio);
            uint32_t hpCol = (ratio > 0.5f) ? 0xFF00FF00 : (ratio > 0.25f) ? 0xFFFFFF00 : 0xFFFF0000;
            Render::Fill(px, sw, sh, bx - 5, by + bh - barH, 3, barH, hpCol);
            Render::Rect(px, sw, sh, bx - 6, by, 5, bh, 0xFF000000);
            // hp text
            char hpBuf[16];
            snprintf(hpBuf, sizeof(hpBuf), "%.0f", p.health);
            Render::Text(px, sw, sh, bx - 8, by + bh - barH - 9, hpBuf, hpCol);
        }

        // snaplines
        if (Settings::espSnaplines)
            Render::Line(px, sw, sh, sw / 2, sh, (int)screenPos.x, (int)screenPos.y, 0xFF8C64FF);

        // distance
        if (Settings::espDistance) {
            float dx = p.position.x, dy = p.position.y, dz = p.position.z;
            char dbuf[32];
            snprintf(dbuf, sizeof(dbuf), "%.0fm", sqrtf(dx*dx + dy*dy + dz*dz));
            Render::Text(px, sw, sh, bx, by + bh + 3, dbuf, 0xFFAAAAAA);
        }

        // skeleton
        if (Settings::espSkeleton && p.hasSkeleton) {
            for (int s = 0; s < SKEL_COUNT; s++) {
                int a = SKEL_CONNECTIONS[s][0], b = SKEL_CONNECTIONS[s][1];
                if (!p.bonePrims[a] || !p.bonePrims[b]) continue;
                Vec3 pa = p.bonePos[a], pb = p.bonePos[b];
                if (pa.x == 0 && pa.y == 0 && pa.z == 0) continue;
                if (pb.x == 0 && pb.y == 0 && pb.z == 0) continue;
                Vec2 sa, sb;
                if (!Render::WorldToScreen(vm, (float)sw, (float)sh, pa, sa)) continue;
                if (!Render::WorldToScreen(vm, (float)sw, (float)sh, pb, sb)) continue;
                Render::Line(px, sw, sh, (int)sa.x, (int)sa.y, (int)sb.x, (int)sb.y, 0xFFFFFFFF);
            }
        }
    }

    // fov circle
    if (Settings::aimbotEnabled && Settings::aimbotFovCircle) {
        Render::Circle(px, sw, sh, sw / 2, sh / 2, (int)Settings::aimbotFov, 0x80FFFFFF);
    }
}

// camera aimbot
void UI::RunAimbot(int sw, int sh, const float vm[16]) {
    if (!Settings::aimbotEnabled) return;

    // hold/toggle
    static bool aimbotToggled = false;
    static bool prevAimKey = false;
    static std::string stickyTarget = "";
    bool aimKeyDown = GetAsyncKeyState(Settings::aimbotKey) & 0x8000;
    bool active;

    if (Settings::aimbotHoldMode) {
        active = aimKeyDown;
        if (!active) stickyTarget = "";
    } else {
        if (aimKeyDown && !prevAimKey) {
            aimbotToggled = !aimbotToggled;
            if (!aimbotToggled) stickyTarget = "";
        }
        active = aimbotToggled;
    }
    prevAimKey = aimKeyDown;
    if (!active) return;

    float cx = sw / 2.0f, cy = sh / 2.0f;
    float bestDist = Settings::aimbotFov;
    Vec2 bestScreen = {cx, cy};
    std::string bestName = "";

    std::vector<CachedPlayer> snapshot;
    {
        std::lock_guard<std::mutex> lock(g_playerMutex);
        snapshot = g_players;
    }

    // sticky aim
    if (!stickyTarget.empty()) {
        for (const auto& p : snapshot) {
            if (p.name != stickyTarget) continue;
            if (p.isLocal || p.health <= 0) { stickyTarget = ""; break; }
            if (p.position.x == 0 && p.position.y == 0 && p.position.z == 0) { stickyTarget = ""; break; }
            Vec3 headPos = p.bonePos[BONE_HEAD];
            if (headPos.x == 0 && headPos.y == 0 && headPos.z == 0)
                headPos = {p.position.x, p.position.y + 2.5f, p.position.z};
            Vec2 screen;
            if (!Render::WorldToScreen(vm, (float)sw, (float)sh, headPos, screen)) { stickyTarget = ""; break; }
            bestScreen = screen;
            bestDist = 0;
            bestName = p.name;
            break;
        }
    }

    // find new target
    if (bestDist > 0) {
        for (const auto& p : snapshot) {
            if (p.isLocal) continue;
            if (p.health <= 0) continue;
            if (p.position.x == 0 && p.position.y == 0 && p.position.z == 0) continue;

            Vec3 headPos = p.bonePos[BONE_HEAD];
            if (headPos.x == 0 && headPos.y == 0 && headPos.z == 0)
                headPos = {p.position.x, p.position.y + 2.5f, p.position.z};

            Vec2 screen;
            if (!Render::WorldToScreen(vm, (float)sw, (float)sh, headPos, screen)) continue;

            float dx = screen.x - cx, dy = screen.y - cy;
            float dist = sqrtf(dx * dx + dy * dy);
            if (dist < bestDist) {
                bestDist = dist;
                bestScreen = screen;
                bestName = p.name;
            }
        }
    }

    // move mouse
    if (bestDist < Settings::aimbotFov || !stickyTarget.empty()) {
        stickyTarget = bestName;
        float dx = (bestScreen.x - cx) / Settings::aimbotSmoothing;
        float dy = (bestScreen.y - cy) / Settings::aimbotSmoothing;
        mouse_event(MOUSEEVENTF_MOVE, (DWORD)(int)dx, (DWORD)(int)dy, 0, 0);
    }
}

// debug info
void UI::DrawDebug(uint32_t* px, int sw, int sh) {
    char buf[128];
    snprintf(buf, sizeof(buf), "players: %d | dm: 0x%llX", g_playerCount, g_datamodel.address);
    Render::Text(px, sw, sh, 5, 5, buf, 0xFF8C64FF);
}
