    // Set in InstallPsuRoles.
    int f_connectorId = -1, f_overridePlug = -1, f_connectorName = -1, f_connectorPart = -1, f_connected = -1, f_reserved = -1, f_socketsCached = -1;

    std::wstring_view ConnectorId(void* connector)
    {
        void* id = connector && f_connectorId >= 0 ? At<void*>(connector, f_connectorId) : nullptr;
        const int length = id ? At<int>(id, 0x10) : 0;
        return length > 0 ? std::wstring_view(&At<wchar_t>(id, 0x14), size_t(length)) : std::wstring_view();
    }

    // The TX supplies of the game tell their sockets apart by nothing but the ID.
    std::string NameById(std::wstring_view id, int& eights, int& drives)
    {
        if (std::find(PsuMatch::EIGHTS.begin(), PsuMatch::EIGHTS.end(), std::string(id.begin(), id.end())) != PsuMatch::EIGHTS.end()) return eights++ ? "8Pin (" + std::to_string(eights - 1) + ")" : "MB_8Pin";
        return "6Pin (" + std::to_string(++drives) + ")";
    }

    // The game turns a plug by another quarter where the socket's click area is higher than wide.
    bool ExtraTurn(void* contact)
    {
        void* box = t_boxCollider ? Do(m_getComponent, contact, { t_boxCollider }) : nullptr;
        if (!box) return false;
        const float* size = &At<float>(Need(Do(m_getBoxSize, box), "PSU click area"), 0x10);
        const float width = size[0], height = size[1];
        const float* scale = &At<float>(Need(Do(m_getLocalScale, contact), "PSU click area scale"), 0x10);
        return height * scale[1] > width * scale[0];
    }

    PsuMatch::Point PsuPosition(void* root, void* node)
    {
        void* world = Need(Do(m_getPosition, node), "PSU position");
        void* local = Need(Do(m_inverseTransformPoint, root, { &At<float>(world, 0x10) }), "PSU local position");
        PsuMatch::Point p;
        memcpy(p.data(), &At<float>(local, 0x10), sizeof(p));
        return p;
    }

    void SaveRotation(Undo& undo, void* node)
    {
        void* before = Need(Do(m_getLocalRotation,node),"PSU original rotation");
        std::array<float,4> saved;
        memcpy(saved.data(),&At<float>(before,0x10),sizeof(saved));
        undo.add([node,saved]() mutable { Do(m_setLocalRotation,node,{saved.data()}); });
    }

    #include "PlugSplit.inl"

    struct SocketNode { void* group; void* contact; void* connector; };

    // Copies sockets of the base part until there is one for every socket of the model.
    bool AddSockets(Undo& undo, const ModelAssets& model, void* gameObject, const std::vector<SocketNode>& nodes,
                    const std::vector<PsuMatch::Socket>& targets, void* connectors)
    {
        if (f_connectorId < 0 || f_connectorName < 0 || f_socketsCached < 0 || f_connected < 0 || f_reserved < 0 || f_connectorPart < 0 || !m_clone) return false;
        std::set<std::string> ids;
        for (uintptr_t i = 0; i < At<uintptr_t>(connectors, 0x18); ++i)
        {
            const auto id = ConnectorId((&At<void*>(connectors, 0x20))[i]);
            ids.emplace(id.begin(), id.end());
        }
        bool added = false;
        for (const auto& extra : PsuMatch::Missing(targets, model.connectors, ids))
        {
            const SocketNode* from = nullptr;
            for (size_t i = 0; i < nodes.size() && !from; ++i)
                if (targets[i].name.rfind("Connectors/", 0) == 0 && targets[i].name != "Connectors/MB_24Pin"
                    && PsuMatch::IsEight(targets[i].name) == PsuMatch::IsEight(extra.name)
                    && !At<bool>(nodes[i].connector, f_connected) && !At<bool>(nodes[i].connector, f_reserved)
                    && std::count_if(nodes.begin(), nodes.end(), [&](const SocketNode& n) { return n.group == nodes[i].group; }) == 1)
                    from = &nodes[i];
            if (!from) { Log("[-] No socket of the base part to copy for %s", extra.name.c_str()); continue; }
            void* copy = Need(Do(m_clone, nullptr, { Do(m_getGameObject, from->group), Do(m_getParent, from->group) }), "a copy of a socket");
            undo.add([copy] { DiscardObject(copy); });
            bool inactive = true;
            void* own = Need(Do(m_getComponentsInChildren, copy, { t_connector, &inactive }), "the copied socket");
            if (At<uintptr_t>(own, 0x18) != 1) throw std::runtime_error("a copied socket has several contacts");
            void* connector = At<void*>(own, 0x20);
            void* id = Need(PropertyKey(extra.id.c_str()), "a socket ID");
            At<void*>(connector, f_connectorId) = id;
            At<void*>(connector, f_connectorName) = id;
            Do(m_setName, copy, { il2cpp_string_new(extra.name.c_str() + sizeof("Connectors/") - 1) });
            // The game enlarges the click area of every new socket, and the one copied from had that already.
            void* before = t_boxCollider ? Do(m_getComponent, from->contact, { t_boxCollider }) : nullptr;
            void* after = before ? Do(m_getComponent, connector, { t_boxCollider }) : nullptr;
            if (after)
            {
                void* size = Need(Do(m_getBoxSize, before), "PSU click area");
                Do(m_setBoxSize, after, { &At<float>(size, 0x10) });
            }
            Trace("[PSU] added %s as %s", extra.name.c_str(), extra.id.c_str());
            added = true;
        }
        // The part looks its sockets up once and keeps the list.
        if (added)
            if (void* part = At<void*>(nodes[0].connector, f_connectorPart))
            {
                At<bool>(part, f_socketsCached) = false;
                undo.add([part] { At<bool>(part, f_socketsCached) = false; });
            }
        return added;
    }

    void MovePsuSockets(Undo& undo, const ModelAssets& model, void* gameObject, void* root, const float* shift)
    {
        bool inactive = true;
        void* list = nullptr;
        using Node = SocketNode;
        std::vector<Node> nodes;
        std::vector<PsuMatch::Socket> targets;
        auto collect = [&]
        {
        list = Need(Do(m_getComponentsInChildren, gameObject, { t_connector, &inactive }), "PSU connectors");
        nodes.clear();
        targets.clear();
        int eights = 0, drives = 0;
        for (uintptr_t i = 0; i < At<uintptr_t>(list, 0x18); ++i)
        {
            void* contact = Need(Do(m_getTransform, Do(m_getGameObject, (&At<void*>(list, 0x20))[i])), "PSU contact");
            void* group = nullptr;
            void* child = nullptr;
            std::string key, previous;
            std::wstring path;
            for (void* at = contact; at && at != root; at = Do(m_getParent, at))
            {
                void* raw = Need(Do(m_getName, at), "PSU node name");
                std::wstring label(&At<wchar_t>(raw,0x14), At<int>(raw,0x10));
                path = label + L"/" + path;
                std::string name(label.begin(),label.end());
                if (name == "MainsConnector" || name == "NonModularConnector")
                    group = at, key = name;
                else if (!group && name == "Connectors" && child)
                    group = child, key = "Connectors/" + previous;
                else if (!group && name == "Modular_Connectors" && child)
                    group = child, key = "Connectors/" + NameById(ConnectorId((&At<void*>(list, 0x20))[i]), eights, drives);
                child = at;
                previous = name;
            }
            auto p = PsuPosition(root,contact);
            Trace("[PSU] donor %ls %.4f %.4f %.4f",path.c_str(),p[0],p[1],p[2]);
            if (!group) continue;
            targets.push_back({key,p});
            nodes.push_back({group,contact,(&At<void*>(list, 0x20))[i]});
        }
        };
        collect();
        if (AddSockets(undo, model, gameObject, nodes, targets, list)) collect();

        for (const auto& source : model.connectors)
        {
            auto p = source.hasContact ? source.contact : source.position;
            Trace("[PSU] source %s %s %.4f %.4f %.4f",source.name.c_str(),
                source.hasContact ? "contact" : "group",p[0],p[1],p[2]);
        }
        const auto selected=PsuMatch::Match(targets,model.connectors,shift);
        const bool sockets=std::any_of(model.connectors.begin(),model.connectors.end(),
            [](const ConnectorDef& c){return c.name.rfind("Connectors/",0)==0;});
        size_t moved = 0;
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            auto [group,contact,connector] = nodes[i];
            if (selected[i] < 0)
            {
                if (sockets && targets[i].name.rfind("Connectors/",0)==0 && g_config.limitPsuSockets && m_psuActiveSelf)
                {
                    void* go=Need(Do(m_getGameObject,group),"extra PSU group");
                    if (At<bool>(Need(Do(m_psuActiveSelf,go),"PSU active state"),0x10))
                    {
                        undo.add([go]{ bool enabled=true; Do(m_setActive,go,{&enabled}); });
                        bool enabled=false;
                        Do(m_setActive,go,{&enabled});
                    }
                    Trace("[PSU] inactive %s",targets[i].name.c_str());
                }
                else Trace("[PSU] retained %s",targets[i].name.c_str());
                continue;
            }
            // All fixed cables share one opening and move with it.
            if (targets[i].name == "NonModularConnector")
            {
                const auto& opening = model.connectors[selected[i]];
                auto at = PsuPosition(root,group);
                float point[3];
                for (int k=0; k<3; ++k) point[k] = opening.position[k] + shift[k];
                SaveVector(undo,group,m_getPosition,m_setPosition);
                void* world = Need(Do(m_transformPoint,root,{point}),"the cable opening");
                Do(m_setPosition,group,{&At<float>(world,0x10)});
                Trace("[PSU] cable opening %.4f %.4f %.4f -> %.4f %.4f %.4f",at[0],at[1],at[2],point[0],point[1],point[2]);
                ++moved;
                continue;
            }
            if (std::count_if(nodes.begin(),nodes.end(),[&](Node n){ return n.group == group; }) != 1)
            {
                Trace("[PSU] shared group %s left unchanged",targets[i].name.c_str());
                continue;
            }
            const auto& source = model.connectors[selected[i]];
            const bool numbered = PsuMatch::Generic(source.name);
            SaveVector(undo,group,m_getPosition,m_setPosition);
            float now[4];
            const bool known=RotationInPart(group,root,now);
            if (known) Trace("[PSU] donor direction %s %.3f %.3f %.3f %.3f",targets[i].name.c_str(),now[0],now[1],now[2],now[3]);
            float plug[4];
            if (source.measured && known && RotationInPart(contact,root,plug))
            {
                // Turn the group by as much as its contact is off.
                void* parent = Need(Do(m_getParent,group),"PSU parent");
                const float back[4]={-plug[0],-plug[1],-plug[2],plug[3]};
                float by[4], wanted[4], parentTurn[4], local[4];
                const float quarter[4]={0,0,.70710678f,.70710678f};
                float turned[4];
                const bool extra=ExtraTurn(contact);
                if (extra) Trace("[PSU] %s: the game adds a quarter turn",targets[i].name.c_str());
                if (extra) Multiply(quarter,source.rotation,turned);
                else memcpy(turned,source.rotation,sizeof(turned));
                Multiply(turned,back,by);
                Multiply(by,now,wanted);
                if (RotationInPart(parent,root,parentTurn))
                {
                    Relative(parentTurn,wanted,local);
                    SaveRotation(undo,group);
                    Do(m_setLocalRotation,group,{local});
                }
            }
            // Only flat drive sockets take the base part's 5-pin plug; without it the cable brings its own.
            if (f_overridePlug >= 0 && source.pins && source.pins != 5 && At<void*>(connector, f_overridePlug))
            {
                void** plug = &At<void*>(connector, f_overridePlug);
                undo.add([plug, before = *plug] { *plug = before; });
                *plug = nullptr;
            }
            auto point = PsuPosition(root,group);
            auto anchor = PsuPosition(root,source.hasContact || numbered ? contact : group);
            const float* target = source.hasContact ? source.contact : source.position;
            for (int k=0; k<2; ++k) point[k] += target[k] + shift[k] - anchor[k];
            point[2] += target[2] + shift[2] - anchor[2];
            void* world = Need(Do(m_transformPoint,root,{point.data()}),"PSU target");
            Do(m_setPosition,group,{&At<float>(world,0x10)});
            if (source.split) AddTail(undo,source,gameObject,root,contact,shift);
            auto actual = PsuPosition(root,contact);
            Trace("[PSU] %s -> %s (%s) contact %.4f %.4f %.4f",source.name.c_str(),
                targets[i].name.c_str(),numbered ? "nearest" : "name",actual[0],actual[1],actual[2]);
            ++moved;
        }
        Trace("[PSU] sources=%zu donor=%zu grouped=%zu moved=%zu",model.connectors.size(),
            size_t(At<uintptr_t>(list,0x18)),nodes.size(),moved);
    }
