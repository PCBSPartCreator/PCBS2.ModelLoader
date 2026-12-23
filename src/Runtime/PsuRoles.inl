    // The game lets any 8-pin cable into any 8-pin socket of a power supply and takes the first free one. Where
    // the supply prints "CPU" on some of them, the other kind of cable is refused there as long as a socket of
    // its own kind is free. When none is, the game decides as before.
    typedef bool (*CanConnectFn)(void* self, void* other, void* method);
    CanConnectFn o_canConnect;
    void* m_partInstanceOf, * m_partDescOf, * m_getInParent, * m_createCables, * t_fixedCables;
    int f_fixedCase = -1;

    // 0, 1, 2 ... for the 8-pin sockets MB_8Pin, 8Pin (1), 8Pin (2) ... of the base parts; -1 for anything else.
    int EightPin(std::wstring_view id)
    {
        const auto at = std::find(PsuMatch::EIGHTS.begin(), PsuMatch::EIGHTS.end(), std::string(id.begin(), id.end()));
        return at == PsuMatch::EIGHTS.end() ? -1 : int(at - PsuMatch::EIGHTS.begin());
    }

    const PartEntry* ModelOf(void* component)
    {
        void* instance = nullptr, * desc = nullptr;
        if (!component || !m_partInstanceOf || !m_partDescOf || !Invoke(m_partInstanceOf, component, nullptr, &instance) || !instance
            || !Invoke(m_partDescOf, instance, nullptr, &desc)) return nullptr;
        return ModelFor(desc);
    }

    bool OnOurSupply(void* connector)
    {
        if (f_connectorId < 0 || f_connectorPart < 0) return false;
        const std::wstring_view id = ConnectorId(connector);
        if (id != L"115" && EightPin(id) < 0) return false;    // 115 is the board cable
        void* component = At<void*>(connector, f_connectorPart);
        // The game creates the start of a fixed cable outside the supply, so that one does not know its part.
        bool inactive = true;
        if (!component && m_getInParent && t_componentPC) component = Do(m_getInParent, Do(m_getGameObject, connector), { t_componentPC, &inactive });
        const PartEntry* model = ModelOf(component);
        return model && !model->assets->connectors.empty();
    }

    // The game lays the loose ends of fixed cables around the middle of the supply before the loader moves the
    // opening. They would move along and could end up outside the case, so the game lays them again.
    void LayLooseCables(const PartEntry& model, void* gameObject)
    {
        if (!gameObject || !m_createCables || f_fixedCase < 0 || model.assets->connectors.empty()) return;
        try
        {
            bool inactive = true;
            void* all = Do(m_getComponentsInChildren, gameObject, { t_fixedCables, &inactive });
            for (uintptr_t i = 0; all && i < At<uintptr_t>(all, 0x18); ++i)
                if (void* cables = (&At<void*>(all, 0x20))[i]; At<void*>(cables, f_fixedCase))
                {
                    Do(m_createCables, cables);
                    Trace("[PSU] loose cables laid again");
                }
        }
        catch (const std::exception& e) { Log("[-] %s, loose cables stay where they are", e.what()); }
    }

    bool WrongSocket(void* socket, void* device)
    {
        const int number = EightPin(ConnectorId(socket));
        const std::wstring_view plug = ConnectorId(device);
        const bool cpu = plug == L"012" || plug == L"013", card = plug.rfind(L"025", 0) == 0;
        const bool drive = number == int(PsuMatch::EIGHTS.size()) - 1 && (plug == L"026" || plug == L"033");
        if (number < 0 || (!cpu && !card && !drive)) return false;
        void* component = At<void*>(socket, f_connectorPart);
        const PartEntry* model = ModelOf(component);
        if (drive) return model && !model->assets->connectors.empty();     // the game takes the last ID for drives too
        const int printed = model ? model->assets->cpuSockets : 0;
        if (!printed || (number < printed) == cpu) return false;
        bool inactive = false;
        void* all = Do(m_getComponentsInChildren, Do(m_getGameObject, component), { t_connector, &inactive });
        for (uintptr_t i = 0; all && i < At<uintptr_t>(all, 0x18); ++i)
        {
            void* free = (&At<void*>(all, 0x20))[i];
            const int at = free ? EightPin(ConnectorId(free)) : -1;
            if (at >= 0 && (at < printed) == cpu && !At<bool>(free, f_connected) && !At<bool>(free, f_reserved)) return true;
        }
        return false;
    }

    bool TryWrongSocket(void* socket, void* device)
    {
        try { return WrongSocket(socket, device); }
        catch (const std::exception&) { return false; }
    }

    bool CanConnectHook(void* self, void* other, void* method)
    {
        const bool fits = o_canConnect(self, other, method);
        return fits && !(g_active && (TryWrongSocket(self, other) || TryWrongSocket(other, self)));
    }

    // Without this hook cables take the first free socket, whatever is printed on it.
    void InstallPsuRoles(const XplApi& api)
    {
        void* connector = FindClass("", "PowerConnector");
        f_connectorId = CheckedField(connector, "id", "System.String");
        f_overridePlug = CheckedField(connector, "overridePlug", "Plug");
        f_connectorName = CheckedField(connector, "m_uiName", "System.String");
        f_socketsCached = CheckedField(FindClass("", "ComponentPC"), "UseCachedPowerConnectors", "System.Boolean");
        f_connectorPart = CheckedField(connector, "m_component", "ComponentPC");
        f_connected = CheckedField(connector, "connected", "System.Boolean");
        f_reserved = CheckedField(connector, "m_isReserved", "System.Boolean");
        m_partInstanceOf = CheckedMethod(FindClass("", "ComponentPC"), "GetPartInstance", "PartInstance", "", false);
        m_partDescOf = CheckedMethod(FindClass("", "PartInstance"), "GetPart", "PartDesc", "", false);
        m_getInParent = CheckedMethod(FindClass("UnityEngine", "GameObject"), "GetComponentInParent", "UnityEngine.Component", "System.Type,System.Boolean", false);
        if (void* fixed = FindClass("", "NonModularConnector"))
        {
            t_fixedCables = il2cpp_type_get_object(il2cpp_class_get_type(fixed));
            f_fixedCase = CheckedField(fixed, "m_case", "Case");
            m_createCables = CheckedMethod(fixed, "CreateCables", "System.Void", "", false);
        }
        void* check = HookTarget(connector, "CanConnectTo", "System.Boolean", "PowerConnector");
        if (f_connectorId < 0 || f_connectorPart < 0 || f_connected < 0 || f_reserved < 0 || !m_partInstanceOf || !m_partDescOf || !check
            || !api.CreateHook(*static_cast<void**>(check), reinterpret_cast<void*>(CanConnectHook), reinterpret_cast<void**>(&o_canConnect)))
            Log("[-] No socket hook, CPU and graphics cables take any 8-pin socket");
    }
