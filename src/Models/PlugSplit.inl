    // Board plugs of supplies with a split socket: the game's plug becomes one of 18 and one of 10 pins, and the
    // cable's wires follow. The socket carries two helpers: the centre of the 10-pin half and a point on its latch side.
    typedef void* (*InstantiatePlugFn)(void* self, void* prefab, void* connector, void* cable, bool start, bool riser, void* type, void* method);
    typedef void (*PinOffsetsFn)(void* self, void* method);
    InstantiatePlugFn o_instantiatePlug;
    PinOffsetsFn o_pinOffsets, o_cableSteps;
    void* t_plug, * m_getTriangles, * m_getNormals, * m_getUvs, * m_setWorldRotation;
    int f_plugPins = -1, f_descStart = -1, f_meshDesc = -1, f_meshCable = -1, f_cableStart = -1, f_meshTransforms = -1, f_startRigidity = -1, f_endRigidity = -1, f_meshParts = -1;
    std::map<std::pair<void*, int>, void*> g_shortPlugs;

    void AddTail(Undo& undo, const ConnectorDef& c, void* gameObject, void* root, void* contact, const float* shift)
    {
        void* layer = Need(Do(m_getLayer, gameObject), "the layer");
        const float up = c.tailTurn * 1.57079633f;
        for (const bool latch : { false, true })
        {
            const Transform3 none = { { 0, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } };
            void* helper = NewChild(latch ? "ML_BoardTailUp" : "ML_BoardTail", contact, &At<int>(layer, 0x10), none);
            undo.add([helper] { DiscardObject(helper); });
            float point[3] = { c.tail[0] + shift[0] - (latch ? std::sin(up) * .1f : 0), c.tail[1] + shift[1] + (latch ? std::cos(up) * .1f : 0),
                c.contact[2] + shift[2] };
            void* world = Need(Do(m_transformPoint, root, { point }), "the tail's place");
            Do(m_setPosition, Do(m_getTransform, helper), { &At<float>(world, 0x10) });
        }
    }

    void* ShortPlug(void* mesh, int columns)
    {
        const auto known = g_shortPlugs.find({ mesh, columns });
        if (known != g_shortPlugs.end()) return known->second;
        Piece body;
        auto read = [&](void* method, auto& to, size_t each)
        {
            void* array = method ? Do(method, mesh) : nullptr;
            const size_t size = array ? At<uintptr_t>(array, 0x18) * each : 0;
            to.resize(size);
            if (size) memcpy(to.data(), &At<char>(array, 0x20), size * 4);
        };
        read(m_getVertices, body.positions, 3);
        read(m_getTriangles, body.triangles, 1);
        read(m_getNormals, body.normals, 3);
        read(m_getUvs, body.uvs, 2);
        const Piece piece = PlugSplit::Shorten(body, columns);
        void* made = nullptr;
        if (!piece.triangles.empty())
        {
            Undo undo;
            made = CreateMesh(piece, undo);
            undo.commit();
        }
        else Log("[PSU] The board plug is built differently, it stays in one piece");
        g_shortPlugs[{ RetainSession(mesh), columns }] = made;
        return made;
    }

    // The 24 wire points of a plug, null for any other plug.
    void* BoardPins(void* plug)
    {
        void* pins = plug ? At<void*>(plug, f_plugPins) : nullptr;
        return pins && At<uintptr_t>(pins, 0x18) == 24 ? pins : nullptr;
    }

    void SplitPlug(void* plug, void* connector)
    {
        void* contact = plug && connector ? Do(m_getTransform, Do(m_getGameObject, connector)) : nullptr;
        void* tail = contact ? Do(m_find, contact, { il2cpp_string_new("ML_BoardTail") }) : nullptr;
        void* tailUp = tail ? Do(m_find, contact, { il2cpp_string_new("ML_BoardTailUp") }) : nullptr;
        void* pins = tailUp ? BoardPins(plug) : nullptr;
        if (!pins) return;
        void* object = Do(m_getGameObject, plug), * root = Do(m_getTransform, object);
        bool inactive = true;
        void* filters = Do(m_getComponentsInChildren, object, { t_meshFilter, &inactive });
        if (!filters || At<uintptr_t>(filters, 0x18) != 2) return;
        void* filter[2], * mesh[2];
        for (int i = 0; i < 2; ++i) mesh[i] = Need(Do(m_getSharedMesh, filter[i] = (&At<void*>(filters, 0x20))[i]), "a plug mesh");
        auto vertices = [](void* m) { void* a = Do(m_getVertices, m); return a ? At<uintptr_t>(a, 0x18) : 0; };
        if (vertices(mesh[1]) > vertices(mesh[0])) std::swap(filter[0], filter[1]), std::swap(mesh[0], mesh[1]);
        void* parts[2] = { ShortPlug(mesh[0], 9), ShortPlug(mesh[0], 5) };
        if (!parts[0] || !parts[1]) return;

        const auto at = PsuPosition(root, tail), up = PsuPosition(root, tailUp);
        const float angle = std::atan2(at[0] - up[0], up[1] - at[1]);
        void* node[2];
        for (int i = 0; i < 2; ++i) node[i] = Need(Do(m_getTransform, Do(m_getGameObject, filter[i])), "a plug part");
        float base[4], parent[4], local[4], turned[4];
        if (!RotationInPart(node[0], root, base) || !RotationInPart(Do(m_getParent, node[1]), root, parent)) return;
        const float turn[4] = { 0, 0, std::sin(angle / 2), std::cos(angle / 2) };
        Multiply(turn, base, turned);
        Relative(parent, turned, local);
        const auto body = PsuPosition(root, node[0]);
        const float place[2][3] = { { 0, body[1], body[2] },
            { at[0] - body[1] * std::sin(angle), at[1] + body[1] * std::cos(angle), body[2] } };
        Do(m_setLocalRotation, node[1], { local });
        for (int i = 0; i < 2; ++i)
        {
            float point[3] = { place[i][0], place[i][1], place[i][2] };
            void* world = Need(Do(m_transformPoint, root, { point }), "a plug part's place");
            Do(m_setPosition, node[i], { &At<float>(world, 0x10) });
            Do(m_setSharedMesh, filter[i], { parts[i] });
        }

        std::vector<std::array<float, 2>> points;
        std::vector<float> depth;
        void** pin = &At<void*>(pins, 0x20);
        for (int i = 0; i < 24; ++i)
        {
            const auto p = PsuPosition(root, pin[i]);
            points.push_back({ p[0], p[1] });
            depth.push_back(p[2]);
        }
        PlugSplit::Spread(points, at.data(), angle);
        for (int i = 0; i < 24; ++i)
        {
            float point[3] = { points[i][0], points[i][1], depth[i] };
            Do(m_setLocalPosition, pin[i], { point });
        }
        Trace("[PSU] board plug split, 10-pin half at %.4f %.4f, %.0f degrees", at[0], at[1], angle * 57.29578f);
    }

    void TrySplitPlug(void* plug, void* connector)
    {
        try { SplitPlug(plug, connector); }
        catch (const std::exception& e) { Log("[-] %s, the board plug stays in one piece", e.what()); }
    }

    void* InstantiatePlugHook(void* self, void* prefab, void* connector, void* cable, bool start, bool riser, void* type, void* method)
    {
        void* plug = o_instantiatePlug(self, prefab, connector, cable, start, riser, type, method);
        if (g_active && start)
        {
            __try { TrySplitPlug(plug, connector); }
            __except (EXCEPTION_EXECUTE_HANDLER) { Log("[-] Crash while splitting the board plug (0x%08X)", GetExceptionCode()); }
        }
        return plug;
    }

    // The split plug a cable starts at, else null.
    void* SplitStart(void* cableMesh)
    {
        void* cable = At<void*>(cableMesh, f_meshCable), * desc = At<void*>(cableMesh, f_meshDesc);
        void* connector = cable ? At<void*>(cable, f_cableStart) : nullptr;
        if (!connector || !desc || !BoardPins(At<void*>(desc, f_descStart))) return nullptr;
        void* object = Do(m_getGameObject, connector);
        if (!Do(m_find, Do(m_getTransform, object), { il2cpp_string_new("ML_BoardTailUp") })) return nullptr;
        bool inactive = true;
        void* plugs = Do(m_getComponentsInChildren, object, { t_plug, &inactive });
        for (uintptr_t i = plugs ? At<uintptr_t>(plugs, 0x18) : 0; i-- > 0;)
            if (void* plug = (&At<void*>(plugs, 0x20))[i]; BoardPins(plug)) return plug;
        return nullptr;
    }

    void* TrySplitStart(void* cableMesh)
    {
        try { return SplitStart(cableMesh); }
        catch (const std::exception&) { return nullptr; }
    }

    // The game's cables bend 1 cm behind their plugs. The wires of a wide plug then run through its housing.
    void Straighten(void* cableMesh)
    {
        try
        {
            void* points = At<void*>(cableMesh, f_meshTransforms);
            const uintptr_t count = points ? At<uintptr_t>(points, 0x18) : 0;
            if (count < 2) return;
            auto distance = [&](uintptr_t from)
            {
                float at[2][3], sum = 0;
                for (int i = 0; i < 2; ++i)
                    memcpy(at[i], &At<float>(Need(Do(m_getPosition, Need((&At<void*>(points, 0x20))[from + i], "a cable point")), "a cable point's place"), 0x10), sizeof at[i]);
                for (int k = 0; k < 3; ++k) sum += (at[1][k] - at[0][k]) * (at[1][k] - at[0][k]);
                return std::sqrt(sum);
            };
            float& start = At<float>(cableMesh, f_startRigidity), & end = At<float>(cableMesh, f_endRigidity);
            start = PlugSplit::Lead(start, distance(0), .06f);
            end = PlugSplit::Lead(end, distance(count - 2), .04f);
        }
        catch (const std::exception& e) { Log("[-] %s, the board cable keeps its bend", e.what()); }
    }

    // Turns the last 6 cm of the cable gradually into the board plug's rotation.
    void AlignEnd(void* cableMesh)
    {
        try
        {
            constexpr uintptr_t Steps = 12, Size = 0x18;    // 5 mm each; a SubTrans is collider, transform, float, int
            void* parts = At<void*>(cableMesh, f_meshParts);
            const uintptr_t count = parts ? At<uintptr_t>(parts, 0x18) : 0, steps = (std::min)(Steps, count / 2);
            if (!steps) return;
            auto part = [&](uintptr_t back) { return Need(At<void*>(parts, 0x20 + (count - 1 - back) * Size + 8), "a cable step"); };
            float plug[4], own[4], turned[4];
            memcpy(plug, &At<float>(Need(Do(m_getRotation, part(0)), "the board plug's rotation"), 0x10), sizeof plug);
            for (uintptr_t back = 1; back < steps; ++back)
            {
                memcpy(own, &At<float>(Need(Do(m_getRotation, part(back)), "a cable step's rotation"), 0x10), sizeof own);
                PlugSplit::Blend(plug, own, float(back) / steps, turned);
                Do(m_setWorldRotation, part(back), { turned });
            }
        }
        catch (const std::exception& e) { Log("[-] %s, the board cable keeps its turn", e.what()); }
    }

    // Whether this socket belongs to one of our power supplies.
    bool OnOurSupply(void* connector);

    void SoftenCable(void* cableMesh)
    {
        try
        {
            void* cable = At<void*>(cableMesh, f_meshCable), * parts = At<void*>(cableMesh, f_meshParts);
            void* connector = cable ? At<void*>(cable, f_cableStart) : nullptr;
            if (!parts || !connector || !OnOurSupply(connector)) return;
            std::vector<PlugSplit::Turn> turns(At<uintptr_t>(parts, 0x18));
            std::vector<PlugSplit::Point> places(turns.size());
            auto part = [&](size_t i) { return Need(At<void*>(parts, 0x20 + i * 0x18 + 8), "a cable step"); };
            for (size_t i = 0; i < turns.size(); ++i)
            {
                memcpy(turns[i].data(), &At<float>(Need(Do(m_getRotation, part(i)), "a cable step's rotation"), 0x10), sizeof turns[i]);
                memcpy(places[i].data(), &At<float>(Need(Do(m_getPosition, part(i)), "a cable step's place"), 0x10), sizeof places[i]);
            }
            if (!PlugSplit::Soften(places, turns)) return;
            for (size_t i = 1; i + 1 < turns.size(); ++i)
            {
                Do(m_setPosition, part(i), { places[i].data() });
                Do(m_setWorldRotation, part(i), { turns[i].data() });
            }
        }
        catch (const std::exception& e) { Log("[-] %s, a cable keeps its bends", e.what()); }
    }

    void CableStepsHook(void* self, void* method)
    {
        o_cableSteps(self, method);
        if (!g_active) return;
        if (TrySplitStart(self)) AlignEnd(self);
        else SoftenCable(self);
    }

    // Wires start where the plug prefab has its pins. For this one cable that is the split plug.
    void PinOffsetsHook(void* self, void* method)
    {
        void* plug = g_active ? TrySplitStart(self) : nullptr;
        if (!plug) { o_pinOffsets(self, method); return; }
        Straighten(self);
        void** start = &At<void*>(At<void*>(self, f_meshDesc), f_descStart);
        void* prefab = *start;
        *start = plug;
        __try { o_pinOffsets(self, method); }
        __finally { *start = prefab; }
    }

    // Without these hooks the board plug stays in one piece.
    void InstallPlugSplit(const XplApi& api)
    {
        void* plug = FindClass("", "Plug"), * cable = FindClass("", "CableInstance"), * mesh = FindClass("", "CableMesh");
        f_plugPins = CheckedField(plug, "m_pins", "UnityEngine.Transform[]");
        f_descStart = CheckedField(FindClass("", "CableDesc"), "m_start", "Plug");
        f_meshDesc = CheckedField(mesh, "m_desc", "CableDesc");
        f_meshCable = CheckedField(mesh, "m_CableInstance", "CableInstance");
        f_cableStart = CheckedField(cable, "m_start", "PowerConnector");
        f_meshTransforms = CheckedField(mesh, "m_transforms", "UnityEngine.Transform[]");
        f_startRigidity = CheckedField(mesh, "m_startRigidity", "System.Single");
        f_endRigidity = CheckedField(mesh, "m_endRigidity", "System.Single");
        f_meshParts = CheckedField(mesh, "SubTransInfo", "CableMesh.SubTrans[]");
        m_getTriangles = CheckedMethod(c_mesh, "get_triangles", "System.Int32[]", "", false);
        m_getNormals = CheckedMethod(c_mesh, "get_normals", "UnityEngine.Vector3[]", "", false);
        m_getUvs = CheckedMethod(c_mesh, "get_uv", "UnityEngine.Vector2[]", "", false);
        m_setWorldRotation = CheckedMethod(FindClass("UnityEngine", "Transform"), "set_rotation", "System.Void", "UnityEngine.Quaternion", false);
        void* steps = HookTarget(mesh, "GenerateSubTransforms", "System.Void", "");
        void* offsets = HookTarget(mesh, "SetupPinOffsets", "System.Void", "");
        void* make = HookTarget(FindClass("", "Cable"), "InstantiatePlug", "Plug",
            "Plug,PowerConnector,UnityEngine.GameObject,System.Boolean,System.Boolean,PartDesc");
        if (plug) t_plug = il2cpp_type_get_object(il2cpp_class_get_type(plug));
        if (!t_plug || f_plugPins < 0 || f_descStart < 0 || f_meshDesc < 0 || f_meshCable < 0 || f_cableStart < 0 || f_meshTransforms < 0 || f_startRigidity < 0 || f_endRigidity < 0 || !m_getTriangles || !offsets || !make
            || !api.CreateHook(*static_cast<void**>(offsets), reinterpret_cast<void*>(PinOffsetsHook), reinterpret_cast<void**>(&o_pinOffsets))
            || !api.CreateHook(*static_cast<void**>(make), reinterpret_cast<void*>(InstantiatePlugHook), reinterpret_cast<void**>(&o_instantiatePlug)))
            Log("[-] No plug hook, the board plug stays in one piece");
        else if (f_meshParts < 0 || !m_setWorldRotation || !steps
            || !api.CreateHook(*static_cast<void**>(steps), reinterpret_cast<void*>(CableStepsHook), reinterpret_cast<void**>(&o_cableSteps)))
            Log("[-] No cable hook, cables keep their sharp bends");
    }
