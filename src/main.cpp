// PCBS2.ModelLoader: rebuilds parts from the "models" folders anywhere under mods\.
// Resolve game methods and fields from IL2CPP metadata at startup.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <share.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
#include <algorithm>
#include <array>
#include <unordered_map>
#include <unordered_set>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <tuple>
#include <climits>
#include "xpl_api.h"
#include "model.h"
#include "Models/PsuMatch.h"
#include "Models/PsuHousings.h"
#include "Models/PlugSplit.h"
#include "Lighting/MaterialProfile.h"
#include "Models/Picture.h"
#include "FanMatte.h"
#include "version.h"
#include "Config.h"
#include "FanMotion.h"
#include "Fans/Telemetry.h"
#include "Lighting/BladeShading.h"
#include "FanGeometry.h"
#include "BladeWeights.h"
#include "RotorNormals.h"
#include <atomic>
#include "Runtime/SceneRoots.h"
#include "Runtime/Undo.h"
#include "Runtime/MeshBatch.h"
#include "Runtime/RefreshSchedule.h"
#include "Models/PartCatalog.h"
#include "Models/TextureCache.h"

namespace
{
    #include "Runtime/Logging.inl"
    ULONGLONG sessionStart=0;
    #include "Runtime/Il2Cpp.inl"
    #include "Runtime/GameBindings.inl"
    #include "Runtime/SessionAssets.inl"
    #include "Models/UnityAssets.inl"
    #include "Models/ModelCache.inl"
    #include "Models/SceneNodes.inl"
    #include "Lighting/LedState.inl"
    #include "Fans/RuntimeProbe.inl"
    #include "Fans/Rotation.inl"
    #include "Models/MaterialsAndSockets.inl"
    #include "Models/PsuSockets.inl"
    #include "Models/Swap.inl"
    #include "Runtime/SceneCleanup.inl"
    #include "Models/Instantiate.inl"
    #include "Runtime/Refresh.inl"
    #include "UI/Icons.inl"
    #include "UI/PartBadge.inl"
    #include "Runtime/Hooks.inl"
    #include "Runtime/Sli.inl"
#include "Runtime/PsuRoles.inl"
    #include "Runtime/FreeBuild.inl"

    // Unity's bundle version is an independent observation, not the CommonUI release label.
    void ReportBundleVersion()
    {
        void* getter = CheckedMethod(FindClass("UnityEngine", "Application"), "get_version", "System.String", "", true);
        void* text = nullptr;
        if (getter && Invoke(getter, nullptr, nullptr, &text) && text)
        {
            int length = At<int>(text, 0x10);
            if (length > 0 && length <= 96)
                Log("[Compatibility] Unity Application.version=%.*ls", length, &At<wchar_t>(text, 0x14));
        }
    }
}

XPL_EXPORT const char* XPL_GetName() { return "PCBS2.ModelLoader"; }
XPL_EXPORT const char* XPL_GetVersion() { return ML_VERSION_STR; }

XPL_EXPORT void XPL_Tick()
{
    if (!g_active) return;
    __try { Scan(); }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        refresh.stopped=true;
        pendingMeshes.clear(il2cpp_gchandle_free);
        Log("[-] Crash while scanning the scene");
    }
}

static bool Start()
{

    XplApi api;
    if (!LoadApi() || !XPL_ResolveApi(&api) || !api.RemoveHook || !Resolve())
    {
        Log("[-] Setup failed, check XPL 1.0.6+ and IL2CPP bindings");
        return false;
    }

    ReportBundleVersion();
    if (g_config.native)
        g_native.ResolveFields(FindClass("", "Fan"), FindClass("", "FanBlurData"));
    if (g_config.diagnostics)
        g_fanDiagnostics.ResolveFields(FindClass("", "Fan"), FindClass("", "FanBlurData"));
    LoadPsuSockets();
    FindModels(std::string(g_gameDir) + "mods\\");
    if (!g_catalog.size())
    {
        Log("[-] No model folders, addon disabled");
        return false;
    }

    void* database = FindClass("", "PartsDatabase");
    void* part = HookTarget(database, "InstantiatePart", "UnityEngine.GameObject", "PartsDatabase.LoadedPart,PartInstance,UnityEngine.Transform,System.Boolean");
    void* loaded = HookTarget(database, "InstantiateLoadedPart", "UnityEngine.GameObject", "PartsDatabase.LoadedPart,System.Boolean");
    if (!part || !loaded)
        return false;
    // LoadedPart is nested in PartsDatabase; take its class from the method's first parameter.
    f_loadedDesc = CheckedField(il2cpp_class_from_type(il2cpp_method_get_param(loaded, 0)), "Desc", "PartDesc");
    if (f_loadedDesc < 0)
        return false;

    Log("[Compatibility] Required model signatures and fields matched");
    void* setColour = HookTarget(FindClass("", "LED"), "SetColour", "System.Void", "UnityEngine.Color");
    if (!setColour || !api.CreateHook(*static_cast<void**>(setColour), reinterpret_cast<void*>(SetColourHook), reinterpret_cast<void**>(&o_setColour)))
        Log("[-] No colour hook, the lighting app can recolour single colour parts");
    // MethodInfo starts with the code pointer. XPL removes created hooks if we return false.
    if (!api.CreateHook(*static_cast<void**>(part), reinterpret_cast<void*>(InstantiatePartHook), reinterpret_cast<void**>(&o_instantiatePart))
        || !api.CreateHook(*static_cast<void**>(loaded), reinterpret_cast<void*>(InstantiateLoadedHook), reinterpret_cast<void**>(&o_instantiateLoaded)))
    {
        Log("[-] Hook failed, addon disabled");
        return false;
    }
    InstallRefresh(api);
    InstallCableHook(api);
    InstallSliHook(api);
    InstallPsuRoles(api);
    InstallPlugSplit(api);
    // Without this hook only the picture is wrong, so the addon carries on.
    void* icon = HookTarget(database, "GetProductIcon", "UnityEngine.Sprite", "PartDesc,System.Int32[],System.Boolean");
    if (!icon || !api.CreateHook(*static_cast<void**>(icon), reinterpret_cast<void*>(ProductIconHook), reinterpret_cast<void**>(&o_productIcon)))
        Log("[-] No icon hook, order and task lists show the base part");
    void* shopImage = HookTarget(FindClass("", "BaseShopItem"), "LoadImageLocal", "System.Void", "PartDesc,System.Int32[],PartInstance");
    void* inventoryImage = HookTarget(FindClass("", "ItemDisplay"), "LoadImageLocal", "System.Void", "PartDesc,System.Int32[],PartInstance");
    if (!shopImage || !api.CreateHook(*static_cast<void**>(shopImage), reinterpret_cast<void*>(ShopImageHook), reinterpret_cast<void**>(&o_shopImage)))
        Log("[-] No shop picture hook");
    if (!inventoryImage || !api.CreateHook(*static_cast<void**>(inventoryImage), reinterpret_cast<void*>(InventoryImageHook), reinterpret_cast<void**>(&o_inventoryImage)))
        Log("[-] No inventory picture hook");
    void* enter = HookTarget(FindClass("", "MouseOverToolTip"), "OnPointerEnter", "System.Void", "UnityEngine.EventSystems.PointerEventData");
    if (!enter || !m_toolTipSet || !*static_cast<void**>(m_toolTipSet) || !api.CreateHook(*static_cast<void**>(enter), reinterpret_cast<void*>(TooltipHook), reinterpret_cast<void**>(&o_tooltipEnter)))
        Log("[-] No tooltip hook, the PCBS1 mark has no text");
    if (!g_config.syncFreeBuild) Log("[FreeBuild] Inventory sync disabled in settings");
    else if (!FreeBuild::Install(api,database))
        Log("[FreeBuild] Sync unavailable, keeping the normal inventory");
    Log("[+] Ready: %zu part IDs, %zu asset groups",g_catalog.size(),g_catalog.groups());
    return true;
}

// Several mods may each bring a copy of this DLL. Only one of them may hook into the game.
XPL_EXPORT bool XPL_Initialize(const char* gameDir)
{
    if (!gameDir || !g_config.Load()) return false;
    sessionStart=GetTickCount64();
    Log("--- PCBS2.ModelLoader %s ---", XPL_GetVersion());
    Log("[Config] RepairRotorNormals=%d MatchLighting=%d MatteTest=%d FanDiagnostics=%d",
        int(g_config.repairNormals),int(g_config.matchLighting),int(g_config.matteTest),int(g_config.diagnostics));
    Log("[Config] MaterialProfiles=%d MaterialParameters=%d BladeShadingPercent=%d nativeBlurOverrides=off",
        int(g_config.profiles),int(g_config.parameters),g_config.shading);
    if (!g_config.enabled) { Log("[*] Disabled by config"); return true; }
    Log("[*] Fan mode: %s", g_config.native ? "Native" : g_config.soft ? "Soft" : "Clean");
    // XPL supplies an ANSI path. Resolve the game executable directly.
    std::wstring exe(32768, L'\0');
    DWORD length = GetModuleFileNameW(nullptr, exe.data(), DWORD(exe.size()));
    if (!length || length >= exe.size()) return false;
    exe.resize(length);
    g_gameDir = std::filesystem::path(exe).parent_path().u8string() + "\\";
    if (g_gameDir.size() > 2 && g_gameDir[1] == ':') g_gameDir = "\\\\?\\" + g_gameDir;
    char name[64];
    sprintf_s(name, "PCBS2.ModelLoader.%lu", GetCurrentProcessId());
    const HANDLE only = CreateMutexA(nullptr, FALSE, name);     // held until the game ends
    if (!only || GetLastError() == ERROR_ALREADY_EXISTS)
    {
        if (only)
            CloseHandle(only);
        Log("[*] Another copy is already running, this one stays off");
        return false;
    }
    if (Start())
    {
        g_active = true;
        return true;
    }
    CloseHandle(only);     // a different copy may still try
    return false;
}

XPL_EXPORT void XPL_Shutdown()
{
    g_active = false;
    pendingMeshes.clear(il2cpp_gchandle_free);
    if(g_config.diagnostics)Log("[Memory] shutdown sceneHandles=%zu rotors=%zu lamps=%zu",
        g_sceneRoots.size(),g_spinners.size(),g_lamps.size());
    Log("[Stats] local=%zu global=%zu filters=%zu blocks=%zu meshes=%zu elapsedMs=%llu",localChecks,fullScans,visitedFilters,submittedBlocks,g_meshes.size(),GetTickCount64()-sessionStart);
    Log("[Cache] texturesCreated=%zu reused=%zu keys=%zu keyBytes=%zu failures=%zu",g_textures.creates,g_textures.hits,g_textures.size(),g_textures.keyBytes(),g_textures.failures);
    g_sceneRoots.begin();
    const auto scene=g_sceneRoots.sweep(il2cpp_gchandle_free);
    g_sessionRoots.begin();
    const auto session=g_sessionRoots.sweep(il2cpp_gchandle_free);
    Log("[*] Shutdown: released %zu scene and %zu session handles",scene,session);
}
