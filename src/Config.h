#pragma once
#include <windows.h>
#include <string>

struct Config
{
    bool syncFreeBuild = false;
    bool enabled = true, soft = false, native = false, diagnostics = false, matchLighting = false, matteTest = false, repairNormals = true;
    bool allReferences=false,localRefresh=true,verbose=false;
    bool profiles=true, parameters=true;
    int shading=35;
    bool limitPsuSockets=true;
    int psuInset=20;
    std::wstring logPath, weightsDir, psuSockets;
    HMODULE module = nullptr;

    bool Load()
    {
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(this), &module))
            return false; // this Config has static storage inside the addon
        wchar_t path[2048];
        DWORD n = GetModuleFileNameW(module, path, 2048);
        if (!n || n >= 2048) return false;
        std::wstring dir(path, n);
        auto at = dir.find_last_of(L"\\/");
        if (at == std::wstring::npos) return false;
        dir.resize(at + 1);
        weightsDir = dir + L"weights\\";
        psuSockets = dir + L"PsuSockets.ini";
        logPath = dir + L"PCBS2.ModelLoader.log";
        const auto ini = dir + L"PCBS2.ModelLoader.ini";
        syncFreeBuild = GetPrivateProfileIntW(L"FreeBuild", L"SyncInventory", 0, (dir + L"PCBS1.Parts.settings").c_str()) == 1
            || GetPrivateProfileIntW(L"FreeBuild", L"SyncInventory", 0, ini.c_str()) == 1;
        enabled = GetPrivateProfileIntW(L"Addon", L"EnableModelLoader", 1, ini.c_str()) != 0;
        localRefresh=GetPrivateProfileIntW(L"Addon",L"LocalRefresh",1,ini.c_str())!=0;
        verbose=GetPrivateProfileIntW(L"Debug",L"VerboseLog",0,ini.c_str())!=0;
        limitPsuSockets=GetPrivateProfileIntW(L"PSU",L"LimitExtraSockets",1,ini.c_str())!=0;
        psuInset=GetPrivateProfileIntW(L"PSU",L"SocketInset",20,ini.c_str());
        if (psuInset<5 || psuInset>35) psuInset=20;
        profiles = GetPrivateProfileIntW(L"Fans",L"MaterialProfiles",1,ini.c_str()) != 0;
        parameters = GetPrivateProfileIntW(L"Fans",L"MaterialParameters",profiles?1:0,ini.c_str()) != 0;
        shading=GetPrivateProfileIntW(L"Fans",L"BladeShadingPercent",35,ini.c_str());
        if(shading<0 || shading>60)shading=35;
        repairNormals = GetPrivateProfileIntW(L"Fans", L"RepairRotorNormals", 1, ini.c_str()) != 0;
        matteTest = GetPrivateProfileIntW(L"Fans", L"MatteTest", 0, ini.c_str()) != 0;
        matchLighting = GetPrivateProfileIntW(L"Fans", L"MatchLighting", 1, ini.c_str()) != 0;
        allReferences = GetPrivateProfileIntW(L"Debug", L"AllFanReferences", 0, ini.c_str()) != 0;
        diagnostics = GetPrivateProfileIntW(L"Debug", L"FanDiagnostics", 0, ini.c_str()) != 0;
        wchar_t mode[32] = {};
        GetPrivateProfileStringW(L"Fans", L"Mode", L"Native", mode, 32, ini.c_str());
        native = _wcsicmp(mode, L"Native") == 0;
        soft = _wcsicmp(mode, L"Soft") == 0;
        return true;
    }
};
