    std::wstring Keywords(void* material)
    {
        void* keywords = Do(m_getKeywords, material);
        std::wstring all;
        for (uintptr_t i = 0; keywords && i < At<uintptr_t>(keywords, 0x18); ++i)
        {
            void* word = (&At<void*>(keywords, 0x20))[i];
            all.append(&At<wchar_t>(word, 0x14), At<int>(word, 0x10));
            all += L' ';
        }
        return all;
    }

    // Prefer a donor shader with the required keywords. Property blocks cannot enable them.
    int Score(const std::wstring& all)
    {
        int score = all.find(L"_EMISSIVE_COLOR_MAP ") != std::wstring::npos ? 10 : 0;
        for (const wchar_t* wanted : { L"_NORMALMAP", L"_MASKMAP ", L"_ALPHATEST_ON " })
            score += all.find(wanted) != std::wstring::npos;
        return score;
    }

    bool IsUnder(void* transform, void* ancestor);

    // Puts the base part's cable sockets where the PCBS1 model has them.
    // Power sockets are paired with power sockets and display with display, in order along the card.
    void SaveVector(Undo& undo, void* object, void* getter, void* setter)
    {
        void* value = Need(Do(getter,object),"original vector");
        std::array<float,3> saved;
        memcpy(saved.data(), &At<float>(value,0x10), sizeof(saved));
        undo.add([object,setter,saved]() mutable { Do(setter,object,{ saved.data() }); });
    }

    // The game fills this slot only after the part exists, so an empty ID keeps the adapter away.
    // The slot itself stays: an adapter can still be plugged in by hand.
    void DropPowerAdapter(Undo& undo, void* gameObject)
    {
        const int adapterSlot = 23;     // Slot.SlotType
        bool includeInactive = true;
        size_t dropped = 0;
        void* slots = t_slot ? Do(m_getComponentsInChildren, gameObject, { t_slot, &includeInactive }) : nullptr;
        for (uintptr_t i = 0; slots && i < At<uintptr_t>(slots, 0x18); ++i)
        {
            void* slot = (&At<void*>(slots, 0x20))[i];
            if (At<int>(slot, f_slotType) != adapterSlot || !At<void*>(slot, f_autoPart))
                continue;
            void* id = At<void*>(slot, f_autoPart);
            undo.add([slot, id] { At<void*>(slot, f_autoPart) = id; });
            At<void*>(slot, f_autoPart) = nullptr;
            ++dropped;
        }
        if (dropped) Trace("[*] Power adapter left out (%zu slots)", dropped);
        else Log("[-] noPowerAdapter: no adapter slot changed");
    }

    // Stops hang on the socket, where RouteCable finds them by name when a cable is plugged in.
    void AddCableStops(Undo& undo, const ConnectorDef& c, void* gameObject, void* root, void* socket, const float* shift)
    {
        void* layer = Need(Do(m_getLayer, gameObject), "the layer");
        const float straight[4] = { 0, 0, 0, 1 };
        for (size_t i = 0; i < c.route.size(); ++i)
        {
            Transform3 at = { { 0, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } };
            Relative(c.turned ? c.rotation : straight, c.route[i].rotation, at.rotation);
            void* stop = NewChild(("ML_CableStop" + std::to_string(i)).c_str(), socket, &At<int>(layer, 0x10), at);
            undo.add([stop] { DiscardObject(stop); });
            float point[3];
            for (int axis = 0; axis < 3; ++axis)
                point[axis] = c.route[i].position[axis] + shift[axis];
            void* world = Need(Do(m_transformPoint, root, { point }), "a cable stop");
            Do(m_setPosition, Need(Do(m_getTransform, stop), "a cable stop"), { &At<float>(world, 0x10) });
        }
    }

    // Every base card has its power sockets pointing up, so a marker's rotation is added to the socket's own.
    // That keeps the side the plug's latch is on.
    void TurnSocket(Undo& undo, const ConnectorDef& marker, void* gameObject, void* root, void* socket, const float* shift)
    {
        float own[4], parent[4], local[4];
        if (!RotationInPart(socket, root, own) || !RotationInPart(Need(Do(m_getParent, socket), "a socket parent"), root, parent)) return;
        ConnectorDef c = marker;
        c.turned = true;
        Multiply(marker.rotation, own, c.rotation);
        for (size_t i = 0; i < c.route.size(); ++i) Multiply(marker.route[i].rotation, own, c.route[i].rotation);
        void* before = Need(Do(m_getLocalRotation, socket), "the original rotation");
        std::array<float, 4> saved;
        memcpy(saved.data(), &At<float>(before, 0x10), sizeof(saved));
        undo.add([socket, saved]() mutable { Do(m_setLocalRotation, socket, { saved.data() }); });
        Relative(parent, c.rotation, local);
        Do(m_setLocalRotation, socket, { local });
        AddCableStops(undo, c, gameObject, root, socket, shift);
    }

    // The game only asks the socket at the start of a cable (the power supply) for extra points, never the one at its end.
    void RouteCable(void* cable, void* transforms)
    {
        if (!cable || !transforms || At<bool>(cable, f_cableByHand)) return;     // cables laid by hand stay as laid
        void* end = At<void*>(cable, f_cableEnd);
        void* object = end ? Do(m_getGameObject, end) : nullptr;
        void* socket = object ? Do(m_getTransform, object) : nullptr;
        std::vector<void*> stops;
        while (socket)
        {
            void* stop = Do(m_find, socket, { il2cpp_string_new(("ML_CableStop" + std::to_string(stops.size())).c_str()) });
            if (!stop) break;
            stops.push_back(stop);
        }
        int last = At<int>(transforms, 0x18) - 1;       // List: items 0x10, size 0x18
        if (stops.empty() || last < 1) return;
        void* list = il2cpp_object_get_class(transforms);
        void* add = FindMethod(list, "Add", 1), * set = FindMethod(list, "set_Item", 2);
        if (!add || !set) return;
        void* plug = (&At<void*>(At<void*>(transforms, 0x10), 0x20))[last];
        for (size_t i = 1; i < stops.size(); ++i) Do(add, transforms, { stops[i] });
        Do(add, transforms, { plug });
        Do(set, transforms, { &last, stops[0] });
        Trace("[*] Cable led over %zu stops of the model", stops.size());
    }

    void MoveConnectors(Undo& undo, const ModelAssets& model, void* gameObject, void* root, const float* shift)
    {
        bool includeInactive = true;
        // Fan cable sockets stay on the original prefab when the export has no replacements.
        if(model.pcbs1Spin && model.connectors.empty()) return;
        void* found = Need(Do(m_getComponentsInChildren, gameObject, { t_connector, &includeInactive }), "the connectors");

        // Power supply sockets carry the same names in both games: pair them by path, not by order.
        std::vector<void*> placed;
        const auto byPath = [](const ConnectorDef& c) { return c.name.find('/') != std::string::npos || c.name == "NonModularConnector"; };
        for (const ConnectorDef& c : model.connectors)
        {
            if (!byPath(c))
                continue;
            void* at = nullptr;
            for (const char* prefix : { "", "PSU/" })   // some base parts have one more level
                if (!at)
                    at = Do(m_find, root, { il2cpp_string_new((prefix + c.name).c_str()) });
            if (!at)
                continue;
            float point[3];
            for (int axis = 0; axis < 3; ++axis)
                point[axis] = c.position[axis] + shift[axis];
            void* world = Need(Do(m_transformPoint, root, { point }), "a world position");
            SaveVector(undo, at, m_getPosition, m_setPosition);
            Do(m_setPosition, at, { &At<float>(world, 0x10) });
            if (c.turned)
            {
                void* before = Need(Do(m_getLocalRotation, at), "the original rotation");
                std::array<float, 4> saved;
                memcpy(saved.data(), &At<float>(before, 0x10), sizeof(saved));
                undo.add([at, saved]() mutable { Do(m_setLocalRotation, at, { saved.data() }); });
                float turn[4] = { c.rotation[0], c.rotation[1], c.rotation[2], c.rotation[3] };
                Do(m_setLocalRotation, at, { turn });
            }
            if (!c.route.empty()) AddCableStops(undo, c, gameObject, root, at, shift);
            placed.push_back(at);
        }

        struct Target { int pins; float x; void* transform; };     // pins: 6 or 8, 0 for displays
        std::vector<Target> targets[2];
        for (uintptr_t i = 0; i < At<uintptr_t>(found, 0x18); ++i)
        {
            void* object = Need(Do(m_getGameObject, (&At<void*>(found, 0x20))[i]), "a connector object");
            void* transform = Need(Do(m_getTransform, object), "a connector transform");
            if (std::any_of(placed.begin(), placed.end(), [&](void* group) { return IsUnder(transform, group); }))
                continue;
            void* name = Do(m_getName, object);
            void* world = Need(Do(m_getPosition, transform), "a connector position");
            void* local = Need(Do(m_inverseTransformPoint, root, { &At<float>(world, 0x10) }), "a local position");
            const float* p = &At<float>(local, 0x10);
            const bool power = name && wcsstr(&At<wchar_t>(name, 0x14), L"pin");
            Trace("[*] Connector '%ls' at %.3f %.3f %.3f", name ? &At<wchar_t>(name, 0x14) : L"?", p[0], p[1], p[2]);
            targets[power].push_back({ power ? _wtoi(&At<wchar_t>(name, 0x14)) : 0, p[0], transform });
        }

        std::vector<const ConnectorDef*> sources[2];
        for (const ConnectorDef& c : model.connectors)
            if (!byPath(c))
                sources[c.name.find("pin") != std::string::npos].push_back(&c);

        for (int kind = 0; kind < 2; ++kind)
        {
            if (sources[kind].empty() && !placed.empty())
                continue;
            std::sort(targets[kind].begin(), targets[kind].end(), [](const Target& a, const Target& b) { return std::tie(a.pins, a.x) < std::tie(b.pins, b.x); });
            std::sort(sources[kind].begin(), sources[kind].end(),
                [kind](const ConnectorDef* a, const ConnectorDef* b)
                {
                    const int pa = kind ? atoi(a->name.c_str()) : 0, pb = kind ? atoi(b->name.c_str()) : 0;
                    return std::tie(pa, a->position[0]) < std::tie(pb, b->position[0]);
                });
            if (targets[kind].size() != sources[kind].size())
            {
                Log("[-] Base part has %zu %s sockets, the model %zu; leaving them", targets[kind].size(),
                    kind ? "power" : "display", sources[kind].size());
                continue;
            }
            for (size_t i = 0; i < targets[kind].size(); ++i)
            {
                float point[3];
                for (int axis = 0; axis < 3; ++axis)
                    point[axis] = sources[kind][i]->position[axis] + shift[axis];
                void* world = Need(Do(m_transformPoint, root, { point }), "a world position");
                SaveVector(undo,targets[kind][i].transform,m_getPosition,m_setPosition);
                Do(m_setPosition, targets[kind][i].transform, { &At<float>(world, 0x10) });
                if (sources[kind][i]->marker) TurnSocket(undo, *sources[kind][i], gameObject, root, targets[kind][i].transform, shift);
            }
        }
    }

    // No material of this base part cuts holes, so a copy of the template gets the feature switched on.
    // A keyword switched on at run time only works if the game was built with that combination. A loaded material
    // of the same shader that already has the feature is proof that it was, so prefer one of those as the source.
    void* Donor(void* material, const wchar_t* keyword)
    {
        void* shader = Do(m_getShader, material);
        void* all = Do(m_findAll, nullptr, { t_material });
        void* best = material;
        int bestScore = 0;
        for (uintptr_t i = 0; all && i < At<uintptr_t>(all, 0x18); ++i)
        {
            void* candidate = (&At<void*>(all, 0x20))[i];
            if (Call(m_getShader, candidate) != shader)
                continue;
            const std::wstring words = Keywords(candidate);
            // Other UV mappings and detail maps would not fit our meshes.
            if (words.find(keyword) == std::wstring::npos || words.find(L"_MAPPING_") != std::wstring::npos
                || words.find(L"_DETAIL") != std::wstring::npos || words.find(L"_SURFACE_TYPE_TRANSPARENT") != std::wstring::npos)
                continue;
            const int score = 1 + 2 * (words.find(L"_MASKMAP ") != std::wstring::npos)
                + 2 * (words.find(L"_NORMALMAP") != std::wstring::npos);
            if (score > bestScore)
            {
                bestScore = score;
                best = candidate;
            }
        }
        if(g_config.verbose){
            void* name = Do(m_getName, best);
            Log("[*] For %ls use '%ls': %ls", keyword, name ? &At<wchar_t>(name, 0x14) : L"?", Keywords(best).c_str());
        }
        return best;
    }

    // A see-through material of the same shader, for clear plastic: the game's own, found once per shader.
    std::map<void*, void*> g_clear;

    void* Clear(void* material)
    {
        void* shader = Do(m_getShader, material);
        const bool first = !g_clear.count(shader);
        void*& slot = g_clear[shader];
        if (slot)
            return slot;     // none found: look again next time, more may be loaded by then
        void* all = Do(m_findAll, nullptr, { t_material });
        void* best = nullptr;
        int bestScore = 0;
        for (uintptr_t i = 0; all && i < At<uintptr_t>(all, 0x18); ++i)
        {
            void* candidate = (&At<void*>(all, 0x20))[i];
            if (Call(m_getShader, candidate) != shader)
                continue;
            const std::wstring words = Keywords(candidate);
            if (words.find(L"_SURFACE_TYPE_TRANSPARENT") == std::wstring::npos || words.find(L"_MAPPING_") != std::wstring::npos
                || words.find(L"_DETAIL") != std::wstring::npos || words.find(L"_REFRACTION") != std::wstring::npos)
                continue;
            // Some of the game's see-through materials add light instead (HDRP blends alpha with one, one minus alpha).
            const auto is = [&](const char* setting, float wanted) { void* key = PropertyKey(setting); void* value = key && m_getFloat ? Do(m_getFloat, candidate, { key }) : nullptr; return !value || At<float>(value, 0x10) == wanted; };
            if (!is("_DstBlend", 10) || !is("_ZWrite", 0))
                continue;
            const int score = 1 + 2 * (words.find(L"_BLENDMODE_ALPHA") != std::wstring::npos)
                + 2 * (words.find(L"_DOUBLESIDED_ON") == std::wstring::npos)
                + (words.find(L"_MASKMAP ") != std::wstring::npos) + (words.find(L"_NORMALMAP") != std::wstring::npos);
            if (score > bestScore)
                bestScore = score, best = candidate;
        }
        if (best)
        {
            if(g_config.verbose){
                void* name = Do(m_getName, best);
                Log("[*] Clear parts use '%ls': %ls", name ? &At<wchar_t>(name, 0x14) : L"?", Keywords(best).c_str());
            }
            best = Keep(best);
        }
        else if (first)
            Log("[-] No see-through material found, clear parts stay solid");
        return slot = best;
    }

    // A material like the template's, with one more shader feature. Kept per template and feature.
    std::map<std::pair<void*, std::wstring>, void*> g_materials;

    void* WithFeature(void* material, const wchar_t* keyword, const char* name, int renderQueue)
    {
        void*& slot = g_materials[{ material, keyword }];
        if (!slot)
        {
            void* copy = Need(il2cpp_object_new(c_material), "a material");
            Do(m_copyMaterial, copy, { Donor(material, keyword) });
            Do(m_enableKeyword, copy, { il2cpp_string_new(name) });
            if (renderQueue)
                Do(m_setRenderQueue, copy, { &renderQueue });
            slot = Keep(copy);
        }
        return slot;
    }

    // LED -> its only colour. The lighting app sets colours on every LED, locked or not.
    std::unordered_map<void*, std::array<float, 4>> g_fixed;

    typedef void (*SetColourFn)(void* led, const float* colour, void* method);
    SetColourFn o_setColour;

    void SetColourHook(void* led, const float* colour, void* method)
    {
        if (!g_active) return o_setColour(led, colour, method);
        const auto own = g_fixed.find(led);
        // Unity may reuse an LED address after the object is destroyed.
        if (own != g_fixed.end() && !At<bool>(led, f_allowRecolour))
            colour = own->second.data();
        o_setColour(led, colour, method);
    }

    // The base parts are RGB. A part with one LED colour gets that colour and cannot be recoloured.
    // PCBS1's LED component says the colour; the part list only says that there is just one.
    void FixColour(const ModelAssets& model, const std::vector<void*>& leds,const std::wstring& lighting)
    {
        static const struct { const wchar_t* name; float rgba[4]; } colours[] = {
            { L"Red", { 1, 0, 0, 1 } }, { L"Green", { 0, 1, 0, 1 } }, { L"Blue", { 0, 0, 1, 1 } }, { L"White", { 1, 1, 1, 1 } },
            // An unlit part on a lit base: the base's lamps would light our frame.
            { L"N/A", { 0, 0, 0, 1 } } };
        for (const auto& colour : colours)
            if (lighting == colour.name)
            {
                std::array<float, 4> shown = { colour.rgba[0], colour.rgba[1], colour.rgba[2], colour.rgba[3] };
                if (model.hasLedColour && lighting != L"N/A")
                    memcpy(shown.data(), model.ledColour, sizeof model.ledColour);
                for (void* led : leds)
                {
                    memcpy(&At<float>(led, f_ledColour), shown.data(), sizeof colour.rgba);
                    memcpy(&At<float>(led, f_defaultColour), shown.data(), sizeof colour.rgba);
                    At<bool>(led, f_allowRecolour) = false;
                    At<bool>(led, f_allowEffects) = false;
                    g_fixed[led] = shown;
                }
                Trace("[*] Fixed LED colour %.2f %.2f %.2f (part list: %ls)", shown[0], shown[1], shown[2], colour.name);
                return;
            }
        // An RGB part that starts in PCBS1's colour; the player can still change it.
        if (model.ownColour && model.hasLedColour)
            for (void* led : leds)
            {
                const float start[4] = { model.ledColour[0], model.ledColour[1], model.ledColour[2], 1 };
                memcpy(&At<float>(led, f_ledColour), start, sizeof start);
                memcpy(&At<float>(led, f_defaultColour), start, sizeof start);
            }
    }

    // Screws and cable sockets of the base part stay as they are: the player works with them.
    bool Kept(const ModelAssets& model, void* component)
    {
        void* object = model.keep.empty() ? nullptr : Do(m_getGameObject, component);
        for (void* at = object ? Do(m_getTransform, object) : nullptr; at; at = Do(m_getParent, at))
            if (void* name = Do(m_getName, at))
                if (std::find(model.keep.begin(), model.keep.end(), &At<wchar_t>(name, 0x14)) != model.keep.end())
                    return true;
        return false;
    }

    bool IsUnder(void* transform, void* ancestor)
    {
        for (void* t = transform; t; t = Do(m_getParent, t))
            if (t == ancestor)
                return true;
        return false;
    }

    // Lowest and highest point of all meshes under an object along z of `space`; meshes under `skip` left out.
    bool SlabAlongZ(void* gameObject, void* space, std::initializer_list<void*> skip, float& low, float& high)
    {
        bool inactive = true;
        void* found = Do(m_getComponentsInChildren, gameObject, { t_meshFilter, &inactive });
        low = 1e9f, high = -1e9f;
        for (uintptr_t i = 0; found && i < At<uintptr_t>(found, 0x18); ++i)
        {
            void* filter = (&At<void*>(found, 0x20))[i];
            void* transform = Do(m_getTransform, Do(m_getGameObject, filter));
            bool skipped = false;
            for (void* other : skip)
                skipped = skipped || (other && IsUnder(transform, other));
            void* mesh = skipped ? nullptr : Do(m_getSharedMesh, filter);
            void* bounds = mesh ? Do(m_getBounds, mesh) : nullptr;
            for (int corner = 0; bounds && corner < 8; ++corner)
            {
                float at[3];
                for (int k = 0; k < 3; ++k)
                    at[k] = At<float>(bounds, 0x10 + 4 * k) + ((corner >> k) & 1 ? 1 : -1) * At<float>(bounds, 0x1C + 4 * k);
                void* world = Do(m_transformPoint, transform, { at });
                void* local = world ? Do(m_inverseTransformPoint, space, { &At<float>(world, 0x10) }) : nullptr;
                if (local)
                    low = (std::min)(low, At<float>(local, 0x18)), high = (std::max)(high, At<float>(local, 0x18));
            }
        }
        return high >= low;
    }

