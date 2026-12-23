    #include "FanLighting.inl"

    void Swap(const PartEntry& part, void* gameObject,const std::wstring& lighting,bool psu)
    {
        const auto& model=*part.assets;
        bool includeInactive = true;
        void* filters = Need(Do(m_getComponentsInChildren, gameObject, { t_meshFilter, &includeInactive }), "the mesh filters");

        void* anchor = nullptr, * anchorMesh = nullptr, * material = nullptr;
        FanLight::Source rotorRole,frameRole;
        struct Candidate {void *material,*renderer,*shader;std::wstring words;};
        std::vector<Candidate> templates;
        int bestScore = -1;
        bool glowMaps = false;  // whether the chosen template samples an emissive map
        std::vector<void*> visible;
        for (uintptr_t i = 0; i < At<uintptr_t>(filters, 0x18); ++i)
        {
            void* filter = (&At<void*>(filters, 0x20))[i];
            void* mesh = Do(m_getSharedMesh, filter);
            if (g_meshes.count(mesh))
                return;     // already swapped
            void* renderer = Do(m_getComponent, filter, { t_meshRenderer });
            if (!mesh || !renderer)
                continue;
            void* enabled = Do(m_getEnabled, renderer);
            if (!enabled || !At<bool>(enabled, 0x10))
                continue;   // helper meshes of the prefab are switched off
            if (Kept(model, filter))
                continue;
            visible.push_back(renderer);

            void* name = Do(m_getName, filter);
            if (!name)
                continue;
            Trace("[*] Renderer '%ls'", &At<wchar_t>(name, 0x14));
            if(model.pcbs1Spin)
            {
                std::wstring_view label(&At<wchar_t>(name,0x14),At<int>(name,0x10));
                rotorRole.consider(renderer,FanLight::RoleScore(label,L"Fan"));
                frameRole.consider(renderer,FanLight::RoleScore(label,L"Case"));
            }
            void* materials = Do(m_getMaterials, renderer);
            for (uintptr_t m = 0; materials && m < At<uintptr_t>(materials, 0x18); ++m)
            {
                void* candidate = (&At<void*>(materials, 0x20))[m];
                if(!candidate)continue;
                auto words=Keywords(candidate);
                const int score=Score(words);
                if(model.pcbs1Spin && g_config.profiles)
                    templates.push_back({candidate,renderer,Call(m_getShader,candidate),std::move(words)});
                if (score > bestScore)
                {
                    bestScore = score;
                    material = candidate;
                }
            }
            if (model.anchorTarget == &At<wchar_t>(name, 0x14))
            {
                anchor = filter;
                anchorMesh = mesh;
            }
        }
        void *fanSource=rotorRole.renderer,*bodySource=frameRole.renderer;
        const FanLighting rotorLight(fanSource),frameLight(bodySource);
        if(model.pcbs1Spin && g_config.diagnostics)
            Log("[LightSource] %ls rotor=%p frame=%p",part.partId.c_str(),fanSource,bodySource);
        if (!model.anchorTarget.empty())
            Need(anchor, "the anchor renderer named in the manifest");
        Need(material, "a template material");
        glowMaps = bestScore >= 10;
        void* baseShader=templates.empty()?nullptr:Call(m_getShader,material);

        void* root = Need(Do(m_getTransform, gameObject), "the root transform");
        void* layer = Need(Do(m_getLayer, gameObject), "the layer");

        Transform3 pivotAt = { { 0, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } };
        if (anchor)
        {
            void* anchorObject = Need(Do(m_getGameObject, anchor), "the anchor object");
            void* anchorTransform = Need(Do(m_getTransform, anchorObject), "the anchor transform");
            layer = Need(Do(m_getLayer, anchorObject), "the layer");
            void* bounds = Need(Do(m_getBounds, anchorMesh), "the anchor bounds");
            void* world = Need(Do(m_transformPoint, anchorTransform, { &At<float>(bounds, 0x10) }), "the anchor position");
            void* local = Need(Do(m_inverseTransformPoint, root, { &At<float>(world, 0x10) }), "the anchor offset");
            for (int axis = 0; axis < 3; ++axis)
                pivotAt.position[axis] = At<float>(local, 0x10 + 4 * axis) - model.anchorCentre[axis];
        }
        else if (!visible.empty())
        {
            void* object = Need(Do(m_getGameObject, visible[0]), "a base renderer object");
            layer = Need(Do(m_getLayer, object), "the layer");
        }
        for (int axis = 0; axis < 3; ++axis)
            pivotAt.position[axis] += model.offset[axis];
        Trace("[*] Model offset %.3f %.3f %.3f", pivotAt.position[0], pivotAt.position[1], pivotAt.position[2]);

        std::vector<void*> leds;
        void* ledList = Do(m_getComponentsInChildren, gameObject, { t_led, &includeInactive });
        for (uintptr_t i = 0; ledList && i < At<uintptr_t>(ledList, 0x18); ++i)
            leds.push_back(Keeping((&At<void*>(ledList, 0x20))[i]));
        Trace("[*] %zu LED components on the base part", leds.size());


        void* layerValue = &At<int>(layer, 0x10);
        Undo undo;
        void* pivot = NewChild("LoadedModel", root, layerValue, pivotAt);
        const size_t spinnersBefore = g_spinners.size();
        const size_t lampsBefore = g_lamps.size();
        undo.add([pivot] { DiscardObject(pivot); });
        undo.add([pivot] { bool active=false; Do(m_setActive,pivot,{&active}); });
        undo.add([spinnersBefore,lampsBefore] {
            g_spinners.resize(spinnersBefore);
            g_lamps.resize(lampsBefore);
        });
        void* nativeObject=nullptr;
        void* nativeRenderer=nullptr;
        const BuiltPiece* nativePiece=nullptr;
        try
        {
            {
                bool active=false;
                Do(m_setActive,pivot,{&active});
                void* pivotTransform = Need(Do(m_getTransform, pivot), "the pivot transform");
                const std::vector<void*> fans = BuildFans(model, part.partId, gameObject, root, pivotTransform, layerValue);
                for (const BuiltPiece& piece : model.pieces)
                {
                    Transform3 placed = piece.transform;
                    void* parent = pivotTransform;
                    if (piece.fan >= 0)
                    {
                        parent = fans[piece.fan];
                        for (int axis = 0; axis < 3; ++axis)
                            placed.position[axis] -= model.fans[piece.fan].position[axis];
                    }
                    const Transform3& at = placed;
                    bool direct=piece.nativeMesh && !nativePiece && piece.fan==0 &&
                        g_spinners.size()==spinnersBefore+1 && g_spinners.back().ours==parent &&
                        g_native.Accepts(g_spinners.back().fan,piece.nativeWeights);
                    void* object = direct ? Need(Do(m_getGameObject,parent),"rotor object")
                        : NewChild(piece.name.c_str(), parent, layerValue, at);
                    void* filter = Need(Do(m_addComponent, object, { t_meshFilter }), "a mesh filter");
                    void* renderer = Need(Do(m_addComponent, object, { t_meshRenderer }), "a renderer");
                    Do(m_setSharedMesh, filter, { direct ? piece.nativeMesh : piece.mesh });
                    if (direct) {nativePiece=&piece;nativeRenderer=renderer;nativeObject=object;}
                    void* own = material;
                    bool supportsGlow=glowMaps;
                    if(baseShader && !piece.cutout && piece.profile.kind!=FanSurface::Kind::Transparent)
                    {
                        int best=-1;
                        for(const auto& option:templates)
                        {
                            if(option.shader!=baseShader)continue;
                            void* wanted=piece.fan>=0?fanSource:bodySource;
                            void* opposite=piece.fan>=0?bodySource:fanSource;
                            if(!FanSurface::CompatibleRole(option.renderer,wanted,opposite))continue;
                            int rank=FanSurface::Rank(piece.profile,option.words,option.renderer==wanted);
                            if(rank<=best)continue;
                            best=rank;own=option.material;
                            supportsGlow=option.words.find(L"_EMISSIVE_COLOR_MAP ")!=std::wstring::npos;
                        }
                        if(g_config.diagnostics)
                        {
                            void* label=Call(m_getName,own);
                            Log("[Profile] %s kind=%s selected=%s rank=%d material=%ls",piece.name.c_str(),
                                FanSurface::Name(piece.profile.kind),own==material?"base":"alternate",best,
                                label?&At<wchar_t>(label,0x14):L"?");
                        }
                    }
                    if (piece.cutout)
                        own = WithFeature(material, L"_ALPHATEST_ON ", "_ALPHATEST_ON", 2450);
                    else if (piece.glow && piece.mapped && !supportsGlow)
                        own = WithFeature(material, L"_EMISSIVE_COLOR_MAP ", "_EMISSIVE_COLOR_MAP", 0);
                    else if (piece.relief && Keywords(own).find(L"_NORMALMAP ") == std::wstring::npos)
                        own = WithFeature(own, L"_NORMALMAP ", "_NORMALMAP", 0);
                    // Clear plastic of an FBX, and PCBS1's on case fans that turn like in PCBS1.
                    if (piece.clear || (model.pcbs1Spin && piece.tint[3] < 0.95f))
                        if (void* clear = Clear(material))
                        {
                            own = clear;
                            int noShadow = 0;   // or what lies behind it is as dark as under a solid cover
                            if (piece.clear && m_setShadows) Do(m_setShadows, renderer, { &noShadow });
                        }
                    Do(m_setMaterial, renderer, { own });
                    Do(m_setBlock, renderer, { piece.block });
                    if(model.pcbs1Spin) (piece.fan>=0?rotorLight:frameLight).apply(renderer,own,piece.name.c_str());
                    if (piece.glow && !leds.empty())
                        g_lamps.push_back({ Keeping(renderer), &piece, leds, false });
                    if (piece.softMesh && piece.softBlock && f_speed >= 0 && f_defaultSpeed >= 0)
                    {
                        auto rotor = std::find_if(g_spinners.begin() + spinnersBefore, g_spinners.end(),
                            [parent](const Spinner& item) { return item.ours == parent; });
                        if (rotor == g_spinners.end()) continue;
                        void* clear = Clear(material);
                        if (!clear) continue;
                        const Transform3 hidden = { {0,0,0}, {0,0,0,1}, {0,0,0} };
                        for (void*& sample : rotor->samples)
                        {
                            if (!sample)
                                sample = Keeping(Do(m_getTransform, NewChild("ML_Sample", parent, layerValue, hidden)));
                            void* copy = NewChild("ML_SoftBlade", sample, layerValue, at);
                            void* filterCopy = Need(Do(m_addComponent, copy, { t_meshFilter }), "sample mesh");
                            void* rendererCopy = Need(Do(m_addComponent, copy, { t_meshRenderer }), "sample renderer");
                            Do(m_setSharedMesh, filterCopy, { piece.softMesh });
                            Do(m_setMaterial, rendererCopy, { clear });
                            Do(m_setBlock, rendererCopy, { piece.softBlock });
                        }
                    }
                }
                active=true;
                Do(m_setActive,pivot,{&active});
            }
            if (psu)
            {
                if (g_config.verbose)
                {
                    float low, high;
                    if (SlabAlongZ(pivot, root, {}, low, high))
                        Trace("[PSU] model depth in root: %.4f .. %.4f", low, high);
                    if (SlabAlongZ(gameObject, root, { Do(m_getTransform, pivot) }, low, high))
                        Trace("[PSU] donor depth in root: %.4f .. %.4f", low, high);
                }
                MovePsuSockets(undo, model, gameObject, root, pivotAt.position);
            }
            else MoveConnectors(undo, model, gameObject, root, pivotAt.position);
            if (model.noPowerAdapter) DropPowerAdapter(undo, gameObject);

            if (model.hasCollider && t_boxCollider)
            {
                if (void* box = Do(m_getComponent, root, { t_boxCollider }))
                {
                    float centre[3], size[3];

                    for (int axis = 0; axis < 3; ++axis)
                    {
                        centre[axis] = model.colliderCentre[axis] + pivotAt.position[axis];
                        size[axis] = model.colliderSize[axis];
                    }
                    SaveVector(undo,box,m_getBoxCentre,m_setBoxCentre);
                    SaveVector(undo,box,m_getBoxSize,m_setBoxSize);
                    Do(m_setBoxCentre, box, { centre });
                    Do(m_setBoxSize, box, { size });
                    Trace("[*] Collision box %.3f %.3f %.3f", size[0], size[1], size[2]);
                }
                else
                    Log("[-] Base part has no collision box, it fits like the base part");
            }

            // A fan turned round is shifted by the game through its model object; ours hangs there too, or it ends up off.
            if (g_spinners.size() > spinnersBefore && f_fanModel >= 0)
                if (void* fanModel = At<void*>(g_spinners.back().fan, f_fanModel))
                {
                    void* holder = Do(m_getTransform, fanModel);
                    void* name = Do(m_getName, fanModel);
                    if (holder && holder != g_spinners.back().rotator)
                    {
                        // Measured before ours hangs there: the base part's model without its screws and cable, and ours.
                        void* fan = g_spinners.back().fan;
                        auto owned = [&](int field) { void* o = field >= 0 ? At<void*>(fan, field) : nullptr; return o ? Do(m_getTransform, o) : nullptr; };
                        // In the space the game's turned position is given in: the model object's parent, which may be scaled.
                        void* space = Do(m_getParent, holder);
                        float theirLow, theirHigh, ourLow, ourHigh;
                        const bool measured = space && SlabAlongZ(fanModel, space, { owned(f_screwModel), owned(f_cableModel) }, theirLow, theirHigh)
                            && SlabAlongZ(pivot, space, {}, ourLow, ourHigh);
                        const float thicker = measured ? ((ourLow + ourHigh) - (theirLow + theirHigh)) / 2 : 0;
                        if (measured)
                            Trace("[*] Depth along the axis: base part %.4f..%.4f, ours %.4f..%.4f", theirLow, theirHigh, ourLow, ourHigh);
                        bool stays = true;
                        Do(m_setParent, Do(m_getTransform, pivot), { holder, &stays });
                        // Turned round, the game puts the base part's slab back where it was; ours lies elsewhere along
                        // the axis (thinner, or no screws), so the turned position moves by twice the difference.
                        if (measured && f_flippedPosition >= 0)
                        {
                            float oldZ=At<float>(fan, f_flippedPosition + 8);
                            undo.add([fan,oldZ]{ At<float>(fan,f_flippedPosition+8)=oldZ; });
                            At<float>(fan, f_flippedPosition + 8) -= 2 * thicker;
                            if (f_flipState >= 0 && At<bool>(fan, f_flipState))
                                if (void* at = Do(m_getLocalPosition, holder))
                                {
                                    float moved[3] = { At<float>(at, 0x10), At<float>(at, 0x14), At<float>(at, 0x18) - 2 * thicker };
                                    SaveVector(undo,holder,m_getLocalPosition,m_setLocalPosition);
                                    Do(m_setLocalPosition, holder, { moved });
                                }
                            Trace("[*] Turned position moved %.4f along the axis", -2 * thicker);
                        }
                    }
                    Trace("[*] Model hangs on the fan model '%ls'", name ? &At<wchar_t>(name, 0x14) : L"?");
                }
            // Attach the rotor to the native pivot to keep both rotations in sync.
            for (size_t i = spinnersBefore; model.pcbs1Spin && i < g_spinners.size(); ++i)
            {
                Spinner& s = g_spinners[i];
                bool stays = true;
                const Transform3 here = { { 0, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } };
                void* centre = Do(m_getTransform, NewChild("PCBS1_FanCentre", s.ours, layerValue, here));
                Do(m_setParent, centre, { Do(m_getParent, s.ours), &stays });
                void* previous=Do(m_getParent,s.ours);
                undo.add([node=s.ours,previous] {
                    bool keep=true;
                    Do(m_setParent,node,{previous,&keep});
                });
                Do(m_setParent, s.ours, { s.rotator, &stays });
                if (f_centreOfRotation >= 0)
                {
                    auto oldCentre=At<void*>(s.fan,f_centreOfRotation);
                    undo.add([fan=s.fan,oldCentre]{ At<void*>(fan,f_centreOfRotation)=oldCentre; });
                    s.centre=Keeping(centre);
                    At<void*>(s.fan, f_centreOfRotation)=s.centre;
                }
                s.own = true;
            }

            // Keep LED renderers enabled so the lighting app can still find them.
            std::vector<void*> lit;
            for (void* led : leds)
            {
                void* list = At<void*>(led, f_ledRenderers);    // List<Renderer>: items at 0x10, size at 0x18
                void* items = list ? At<void*>(list, 0x10) : nullptr;
                for (int i = 0; items && i < At<int>(list, 0x18); ++i)
                    lit.push_back((&At<void*>(items, 0x20))[i]);
            }
            bool off = false, on = true;
            for (void* renderer : visible)
            {
                if (std::find(lit.begin(), lit.end(), renderer) != lit.end())
                {
                    auto original = m_getForceOff ? Do(m_getForceOff,renderer) : nullptr;
                    bool hidden = original && At<bool>(original,0x10);
                    undo.add([renderer,hidden]() mutable { Do(m_setForceRenderingOff,renderer,{&hidden}); });
                    Do(m_setForceRenderingOff, renderer, { &on });
                }
                else
                {
                    undo.add([renderer]{ bool enabled=true; Do(m_setEnabled,renderer,{&enabled}); });
                    Do(m_setEnabled, renderer, { &off });
                }
            }
            // The selection outline is drawn from every mesh of the part, hidden or not. An empty filter has none,
            // and the game then collects the renderers again, ours included.
            if (m_refreshRenderables)
            {
                if (void* part = Do(m_getComponent, root, { t_componentPC }))
                {
                    undo.add([part]{ Do(m_refreshRenderables,part); });
                    for (void* renderer : visible)
                        if (void* filter = Do(m_getComponent, renderer, { t_meshFilter }))
                        {
                            auto original = Keeping(Need(Do(m_getSharedMesh,filter),"original mesh"));
                            undo.add([filter,original]{ Do(m_setSharedMesh,filter,{original}); });
                            Do(m_setSharedMesh, filter, { nullptr });
                        }
                    Do(m_refreshRenderables, part);
                }
                else
                    Log("[-] No part component, the selection outline keeps the base shape");
            }
            for (auto led : leds)
            {
                std::array<float,4> colour, initial;
                memcpy(colour.data(),&At<float>(led,f_ledColour),sizeof(colour));
                memcpy(initial.data(),&At<float>(led,f_defaultColour),sizeof(initial));
                bool recolour=At<bool>(led,f_allowRecolour), effects=At<bool>(led,f_allowEffects);
                auto it=g_fixed.find(led);
                bool fixed=it!=g_fixed.end();
                auto previous=fixed?it->second:colour;
                undo.add([=]{
                    memcpy(&At<float>(led,f_ledColour),colour.data(),sizeof(colour));
                    memcpy(&At<float>(led,f_defaultColour),initial.data(),sizeof(initial));
                    At<bool>(led,f_allowRecolour)=recolour;
                    At<bool>(led,f_allowEffects)=effects;
                    if(fixed)g_fixed[led]=previous;
                    else g_fixed.erase(led);
                });
            }
            FixColour(model,leds,lighting);
            undo.commit();
        }
        catch (...)
        {
            if (!undo.rollback()) Log("[-] Model rollback incomplete for %ls",part.partId.c_str());
            throw;
        }
        if (g_config.native && model.pcbs1Spin)
        {
            if (nativePiece && g_native.Bind(g_spinners.back().fan,nativeObject,nativeRenderer,nativePiece->nativeWeights))
            {
                auto& spinner=g_spinners.back();
                spinner.nativeBound=true;
                ReportSurface(spinner.fan,"bound");
                spinner.rotator=spinner.ours;
                if (g_config.diagnostics) Log("[Native] Bound %ls fan %p: %u blades, %zu vertices",part.partId.c_str(),spinner.fan,
                    nativePiece->nativeWeights.count,nativePiece->nativeWeights.uv.size()/2);
            }
            else
            {
                const bool prepared=std::any_of(model.pieces.begin(),model.pieces.end(),
                    [](const BuiltPiece& piece){return piece.nativeMesh!=nullptr;});
                Log("[Native] Clean fallback for %ls: %s",part.partId.c_str(),
                    prepared ? "incompatible template or binding failure" : "no usable rotor data");
            }
        }
        Trace("[+] Part swapped, %zu base renderers hidden", visible.size());
    }

