#pragma once
#include <cstdint>
#include <string>
#include <iostream>
#include <sstream>
#include <windows.h>
#include <wininet.h>
#pragma comment(lib, "wininet.lib")

namespace Offsets {
    inline std::string ClientVersion = "";

    namespace BasePart {
        inline uintptr_t Position = 0;
        inline uintptr_t Primitive = 0;
        inline uintptr_t Rotation = 0;
        inline uintptr_t Size = 0;
    }
    namespace Camera {
        inline uintptr_t CameraSubject = 0;
        inline uintptr_t FieldOfView = 0;
        inline uintptr_t Position = 0;
        inline uintptr_t Rotation = 0;
    }
    namespace DataModel {
        inline uintptr_t Workspace = 0;
    }
    namespace FakeDataModel {
        inline uintptr_t Pointer = 0;
        inline uintptr_t RealDataModel = 0;
    }
    namespace TaskScheduler {
        inline uintptr_t FakeDataModelToDataModel = 0;
        inline uintptr_t JobEnd = 0;
        inline uintptr_t JobName = 0;
        inline uintptr_t JobStart = 0;
        inline uintptr_t Pointer = 0;
        inline uintptr_t RenderJobToFakeDataModel = 0;
        inline uintptr_t RenderJobToRenderView = 0;
    }
    namespace Humanoid {
        inline uintptr_t Health = 0;
        inline uintptr_t MaxHealth = 0;
        inline uintptr_t RigType = 0;
        inline uintptr_t Walkspeed = 0;
    }
    namespace Instance {
        inline uintptr_t ChildrenEnd = 0;
        inline uintptr_t ChildrenStart = 0;
        inline uintptr_t ClassDescriptor = 0;
        inline uintptr_t ClassName = 0;
        inline uintptr_t Name = 0;
        inline uintptr_t NameContainer = 0;
        inline uintptr_t Parent = 0;
    }
    namespace Misc {
        inline uintptr_t StringLength = 0;
    }
    namespace Player {
        inline uintptr_t DisplayName = 0;
        inline uintptr_t LocalPlayer = 0;
        inline uintptr_t ModelInstance = 0;
        inline uintptr_t Team = 0;
        inline uintptr_t UserId = 0;
    }
    namespace VisualEngine {
        inline uintptr_t Dimensions = 0;
        inline uintptr_t FakeDataModel = 0;
        inline uintptr_t Pointer = 0;
        inline uintptr_t RenderView = 0;
        inline uintptr_t ViewMatrix = 0;
    }
    namespace Workspace {
        inline uintptr_t CurrentCamera = 0;
    }

    inline void assign(const std::string& ns, const std::string& name, uintptr_t val) {
        #define CHECK(NS, N, V) if (ns == #NS && name == #N) { NS::N = val; return; }
        CHECK(BasePart, Position, val) CHECK(BasePart, Primitive, val) CHECK(BasePart, Rotation, val) CHECK(BasePart, Size, val)
        CHECK(Camera, CameraSubject, val) CHECK(Camera, FieldOfView, val) CHECK(Camera, Position, val) CHECK(Camera, Rotation, val)
        CHECK(DataModel, Workspace, val)
        CHECK(FakeDataModel, Pointer, val) CHECK(FakeDataModel, RealDataModel, val)
        CHECK(Humanoid, Health, val) CHECK(Humanoid, MaxHealth, val) CHECK(Humanoid, RigType, val) CHECK(Humanoid, Walkspeed, val)
        CHECK(Instance, ChildrenEnd, val) CHECK(Instance, ChildrenStart, val) CHECK(Instance, ClassDescriptor, val)
        CHECK(Instance, ClassName, val) CHECK(Instance, Name, val) CHECK(Instance, NameContainer, val) CHECK(Instance, Parent, val)
        CHECK(Misc, StringLength, val)
        CHECK(Player, DisplayName, val) CHECK(Player, LocalPlayer, val) CHECK(Player, ModelInstance, val)
        CHECK(Player, Team, val) CHECK(Player, UserId, val)
        CHECK(VisualEngine, Dimensions, val) CHECK(VisualEngine, FakeDataModel, val) CHECK(VisualEngine, Pointer, val) CHECK(VisualEngine, RenderView, val) CHECK(VisualEngine, ViewMatrix, val)
        CHECK(Workspace, CurrentCamera, val)
        if (ns == "TaskScheduler") {
            if (name == "FakeDataModelToDataModel") { TaskScheduler::FakeDataModelToDataModel = val; FakeDataModel::RealDataModel = val; return; }
            if (name == "JobEnd") { TaskScheduler::JobEnd = val; return; }
            if (name == "JobName") { TaskScheduler::JobName = val; return; }
            if (name == "JobStart") { TaskScheduler::JobStart = val; return; }
            if (name == "Pointer") { TaskScheduler::Pointer = val; return; }
            if (name == "RenderJobToFakeDataModel") { TaskScheduler::RenderJobToFakeDataModel = val; return; }
            if (name == "RenderJobToRenderView") { TaskScheduler::RenderJobToRenderView = val; return; }
        }
        #undef CHECK
    }

    inline std::string findVersionInDir(const std::string& dir) {
        WIN32_FIND_DATAA fd;
        HANDLE hFind = FindFirstFileA((dir + "\\version-*").c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) return "";
        std::string latest;
        FILETIME latestTime = {};
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (CompareFileTime(&fd.ftLastWriteTime, &latestTime) > 0) {
                    latestTime = fd.ftLastWriteTime;
                    latest = fd.cFileName;
                }
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
        return latest;
    }

    inline std::string getRobloxVersion() {
        const char* paths[] = {
            "C:\\Program Files\\Roblox\\Versions",
            "C:\\Program Files (x86)\\Roblox\\Versions",
        };
        char localApp[MAX_PATH];
        std::string laPath;
        if (GetEnvironmentVariableA("LOCALAPPDATA", localApp, MAX_PATH))
            laPath = std::string(localApp) + "\\Roblox\\Versions";

        if (!laPath.empty()) {
            std::string v = findVersionInDir(laPath);
            if (!v.empty()) return v;
        }
        for (auto p : paths) {
            std::string v = findVersionInDir(p);
            if (!v.empty()) return v;
        }
        return "";
    }

    inline std::string httpGet(const std::string& url) {
        HINTERNET hNet = InternetOpenA("RobloxExternal/1.0", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
        if (!hNet) return "";
        HINTERNET hUrl = InternetOpenUrlA(hNet, url.c_str(), NULL, 0,
            INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_SECURE, 0);
        if (!hUrl) { InternetCloseHandle(hNet); return ""; }
        std::string result;
        char buf[4096];
        DWORD bytesRead = 0;
        while (InternetReadFile(hUrl, buf, sizeof(buf), &bytesRead) && bytesRead > 0) {
            result.append(buf, bytesRead);
            bytesRead = 0;
        }
        InternetCloseHandle(hUrl);
        InternetCloseHandle(hNet);
        return result;
    }

    inline bool fetchOffsets() {
        std::string version = getRobloxVersion();
        if (version.empty()) {
            std::cout << "[!] could not detect roblox version\n";
            return false;
        }
        ClientVersion = version;
        std::cout << "[+] roblox version: " << version << "\n";

        std::string url = "https://offsets.imtheo.lol/" + version + "/offsets.hpp";
        std::string data = httpGet(url);
        if (data.empty()) {
            std::cout << "[!] failed to fetch offsets\n";
            return false;
        }

        std::string currentNs;
        int count = 0;
        std::istringstream stream(data);
        std::string line;
        while (std::getline(stream, line)) {
            size_t nsPos = line.find("namespace ");
            if (nsPos != std::string::npos && line.find('{') != std::string::npos) {
                size_t start = nsPos + 10;
                size_t end = line.find_first_of(" {", start);
                if (end != std::string::npos)
                    currentNs = line.substr(start, end - start);
                continue;
            }
            if (line.find('}') != std::string::npos && line.find("inline") == std::string::npos) {
                if (!currentNs.empty() && currentNs != "Offsets")
                    currentNs.clear();
                continue;
            }
            size_t eqPos = line.find('=');
            if (eqPos == std::string::npos) continue;
            size_t hexPos = line.find("0x", eqPos);
            if (hexPos == std::string::npos) continue;

            size_t nameEnd = eqPos;
            while (nameEnd > 0 && line[nameEnd - 1] == ' ') nameEnd--;
            size_t nameStart = nameEnd;
            while (nameStart > 0 && line[nameStart - 1] != ' ' && line[nameStart - 1] != '\t') nameStart--;
            std::string name = line.substr(nameStart, nameEnd - nameStart);

            size_t valEnd = line.find_first_of("; ", hexPos);
            std::string valStr = line.substr(hexPos, valEnd - hexPos);
            uintptr_t val = std::stoull(valStr, nullptr, 16);

            if (!currentNs.empty() && !name.empty()) {
                assign(currentNs, name, val);
                count++;
            }
        }
        std::cout << "[+] loaded " << count << " offsets\n";
        return count > 0;
    }
}
