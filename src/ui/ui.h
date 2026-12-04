#pragma once
#include <windows.h>
#include <cstdint>

namespace Settings {
    inline bool espEnabled = true;
    inline bool espBox = true;
    inline bool espName = true;
    inline bool espHealth = true;
    inline bool espSnaplines = false;
    inline bool espDistance = true;
    inline bool espSkeleton = false;
    inline uint32_t espColor = 0xFF8C64FF;
    inline uint32_t espBoxColor = 0xFFFFFFFF;

    inline bool aimbotEnabled = false;
    inline int aimbotKey = VK_XBUTTON1;
    inline float aimbotSmoothing = 5.0f;
    inline float aimbotFov = 150.0f;
    inline bool aimbotFovCircle = true;
    inline bool aimbotHoldMode = true;
}

namespace UI {
    void DrawMenu(uint32_t* px, int sw, int sh, bool menuOpen, int& tab, int mouseX, int mouseY, bool mouseDown, bool mouseRightDown);
    void DrawESP(uint32_t* px, int sw, int sh, const float vm[16]);
    void DrawDebug(uint32_t* px, int sw, int sh);
    void RunAimbot(int sw, int sh, const float vm[16]);
}

void CacheServices();
void UpdatePositions();
