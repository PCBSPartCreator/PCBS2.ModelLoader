    // The game joins two cards in SLI only when their part IDs are equal, and asks for that twice: in the
    // card's own check and in the inventory filter of the case. Cards whose model.ini names the same SliGroup
    // pass both; same chip, memory, mainboard and space are still asked for.
    typedef int (*GpuCompatibilityFn)(void* self, void* computer, void** reason, void* method);
    typedef int (*CaseFilterFn)(void* self, void* part, void* method);
    GpuCompatibilityFn o_gpuCompatibility;
    CaseFilterFn o_caseFilter;
    void* m_partOf;
    int f_pciSlots = -1, f_caseComputer = -1, f_instanceId = -1;

    // The card the game compares with: the first one installed.
    void* InstalledCard(void* computer)
    {
        void* slots = computer ? At<void*>(computer, f_pciSlots) : nullptr;
        const uintptr_t count = slots ? At<uintptr_t>(slots, 0x18) : 0;
        for (uintptr_t i = 0; i < count; ++i)
            if (void* part = At<void*>(slots, int(0x20 + i * sizeof(void*)))) return part;
        return nullptr;
    }

    void* DescOf(void* part)
    {
        void* desc = nullptr;
        return part && Invoke(m_partOf, part, nullptr, &desc) ? desc : nullptr;
    }

    bool SameSliGroup(void* mine, void* other)
    {
        if (!mine || !other || mine == other) return false;
        const PartEntry* a = ModelFor(mine);
        if (!a || a->assets->sliGroup.empty()) return false;
        const PartEntry* b = ModelFor(other);
        return b && b->assets->sliGroup == a->assets->sliGroup;
    }

    // Lends an object another ID and puts its own back even when the game throws.
    struct BorrowedId
    {
        void* object = nullptr;
        void* id = nullptr;
        int field = 0;
        void Take(void* from, void* to, int at)
        {
            object = to; field = at; id = At<void*>(to, at);
            At<void*>(to, at) = At<void*>(from, at);
        }
        ~BorrowedId() { if (object) At<void*>(object, field) = id; }
    };

    // The inventory asks again and again, so only a new answer goes to the log.
    void ReportSli(const char* check, int result, void* reason)
    {
        static std::map<std::string, int> last;
        const int length = reason ? (std::min)(At<int>(reason, 0x10), 200) : 0;
        const auto known = last.find(check);
        if (known != last.end() && known->second == result) return;
        last[check] = result;
        Log("[SLI] %s: %s (%d) %.*ls", check, result ? "refused" : "accepted", result, length, length > 0 ? &At<wchar_t>(reason, 0x14) : L"");
    }

    int GpuCompatibilityHook(void* self, void* computer, void** reason, void* method)
    {
        BorrowedId borrowed;
        void* other = g_active ? DescOf(InstalledCard(computer)) : nullptr;
        const bool pair = other && SameSliGroup(self, other);
        if (pair) borrowed.Take(self, other, f_id);
        const int result = o_gpuCompatibility(self, computer, reason, method);
        if (pair) ReportSli("card check", result, result && reason ? *reason : nullptr);
        return result;
    }

    int CaseFilterHook(void* self, void* part, void* method)
    {
        BorrowedId borrowed;
        void* installed = g_active && part ? InstalledCard(At<void*>(self, f_caseComputer)) : nullptr;
        const bool pair = installed && installed != part && SameSliGroup(DescOf(part), DescOf(installed));
        if (pair) borrowed.Take(part, installed, f_instanceId);
        const int result = o_caseFilter(self, part, method);
        if (pair) ReportSli("inventory filter", result, nullptr);
        return result;
    }

    // Without these hooks the cards of a group only pair with themselves, as in the plain game.
    void InstallSliHook(const XplApi& api)
    {
        bool wanted = false;
        for (const auto& entry : g_catalog.all()) wanted |= !entry.assets->sliGroup.empty();
        if (!wanted) return;
        void* instance = FindClass("", "PartInstance");
        void* box = FindClass("", "Case");
        f_pciSlots = CheckedField(FindClass("", "ComputerSave"), "pciSlots", "PartInstance[]");
        f_caseComputer = CheckedField(box, "m_computer", "ComputerSave");
        f_instanceId = CheckedField(instance, "m_partId", "System.String");
        m_partOf = CheckedMethod(instance, "GetPart", "PartDesc", "", false);
        void* check = HookTarget(FindClass("", "PartDescGPU"), "GetCompatiblity", "Compatibility", "ComputerSave,System.String&");
        void* filter = HookTarget(box, "GetCompatiblity", "Compatibility", "PartInstance");
        if (f_pciSlots < 0 || f_caseComputer < 0 || f_instanceId < 0 || !m_partOf || !check || !filter
            || !api.CreateHook(*static_cast<void**>(check), reinterpret_cast<void*>(GpuCompatibilityHook), reinterpret_cast<void**>(&o_gpuCompatibility))
            || !api.CreateHook(*static_cast<void**>(filter), reinterpret_cast<void*>(CaseFilterHook), reinterpret_cast<void**>(&o_caseFilter)))
            Log("[-] No SLI hook, SliGroup has no effect");
        else Log("[+] SLI groups active");
    }
