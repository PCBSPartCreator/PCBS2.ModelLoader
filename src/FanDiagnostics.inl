// Included in the loader namespace after the IL2CPP accessors.
struct FanDiagnostics
{
    int weights = -1, hub = -1, radius = -1, materials = -1, renderer = -1;
    void* count = nullptr;
    void ResolveFields(void* fan, void* blur)
    {
        weights = FieldOffset(blur, "Weights");
        hub = FieldOffset(blur, "HubRadius");
        radius = FieldOffset(blur, "BladeRadius");
        materials = FieldOffset(blur, "BladeMaterials");
        renderer = FieldOffset(fan, "fanRenderer");
        count = FindMethod(c_mesh, "get_vertexCount", 0);
    }

    void Report(void* component, const wchar_t* id) const
    {
        if (!g_config.diagnostics || f_blurData < 0 || f_blades < 0 ||
            weights < 0 || hub < 0 || radius < 0 || materials < 0 || renderer < 0 || !count) return;
        void* data = At<void*>(component, f_blurData);
        if (!data) { Log("[Fan] %ls: no BlurData at swap", id); return; }
        void* array = At<void*>(data, weights);
        auto listCount = [data](int offset)
        {
            void* list = At<void*>(data, offset);
            return list ? At<int>(list, 0x18) : -1;
        };
        void* cached = At<void*>(component, renderer);
        void* args[] = {t_meshFilter};
        void* filter = cached ? Call(m_getComponent, cached, args) : nullptr;
        void* mesh = filter ? Call(m_getSharedMesh, filter) : nullptr;
        void* vertices = mesh ? Call(count, mesh) : nullptr;
        Log("[Fan] %ls before swap: templateVertices=%d weights=%d blades=%d materialSlots=%d hub=%.5f radius=%.5f",
            id, vertices ? At<int>(vertices, 0x10) : -1, array ? int(At<uintptr_t>(array, 0x18)) : -1,
            listCount(f_blades), listCount(materials), At<float>(data, hub), At<float>(data, radius));
    }
};
FanDiagnostics g_fanDiagnostics;
