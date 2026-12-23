
    typedef void* (*InstantiatePartFn)(void* self, void* loaded, void* part, void* parent, bool placeholder, void* method);
    typedef void* (*InstantiateLoadedFn)(void* self, void* loaded, bool forLoad, void* method);
    typedef void (*FinishCableFn)(void* self, void* prefab, void* cable, void* desc, void* part, void* transforms, void* endPlug, void* pc, bool snap, bool first, void* method);
    FinishCableFn o_finishCable;
    InstantiatePartFn o_instantiatePart;
    InstantiateLoadedFn o_instantiateLoaded;
    int f_loadedDesc;

    void LayLooseCables(const PartEntry& model, void* gameObject);

    void* InstantiatePartHook(void* self, void* loaded, void* part, void* parent, bool placeholder, void* method)
    {
        void* result = o_instantiatePart(self, loaded, part, parent, placeholder, method);
        if (!g_active) return result;
        void* desc = part ? At<void*>(part, f_partDesc) : nullptr;
        if (const PartEntry* model = ModelFor(desc))
        {
            SafeSwap(*model, desc, result, placeholder ? "InstantiatePart (preview)" : "InstantiatePart");
            LayLooseCables(*model, result);
        }
        else if(g_config.diagnostics)TryReference(desc,result);
        return result;
    }

    void* InstantiateLoadedHook(void* self, void* loaded, bool forLoad, void* method)
    {
        void* result = o_instantiateLoaded(self, loaded, forLoad, method);
        if (!g_active) return result;
        void* desc = loaded ? At<void*>(loaded, f_loadedDesc) : nullptr;
        if (const PartEntry* model = ModelFor(desc))
            SafeSwap(*model, desc, result, "InstantiateLoadedPart");
        else if(g_config.diagnostics)TryReference(desc,result);
        return result;
    }

    void TryRouteCable(void* cable, void* transforms)
    {
        try { RouteCable(cable, transforms); }
        catch (const std::exception& e) { Log("[-] %s, the cable takes the game's way", e.what()); }
    }

    void FinishCableHook(void* self, void* prefab, void* cable, void* desc, void* part, void* transforms, void* endPlug, void* pc, bool snap, bool first, void* method)
    {
        if (g_active)
        {
            __try { TryRouteCable(cable, transforms); }
            __except (EXCEPTION_EXECUTE_HANDLER) { Log("[-] Crash while leading a cable (0x%08X)", GetExceptionCode()); }
        }
        o_finishCable(self, prefab, cable, desc, part, transforms, endPlug, pc, snap, first, method);
    }

    // Without this hook a cable only misses the stops a model asks for.
    void InstallCableHook(const XplApi& api)
    {
        void* cable = FindClass("", "CableInstance");
        f_cableEnd = CheckedField(cable, "m_end", "PowerConnector");
        f_cableByHand = CheckedField(cable, "m_usingCableLay", "System.Boolean");
        void* finish = HookTarget(FindClass("", "Cable"), "FinishCableSetup", "System.Void",
            "UnityEngine.GameObject,CableInstance,CableDesc,PartDescCable,System.Collections.Generic.List<UnityEngine.Transform>,Plug,Case,System.Boolean,System.Boolean");
        if (f_cableEnd < 0 || f_cableByHand < 0 || !finish
            || !api.CreateHook(*static_cast<void**>(finish), reinterpret_cast<void*>(FinishCableHook), reinterpret_cast<void**>(&o_finishCable)))
            Log("[-] No cable hook, cables take the game's way");
    }
