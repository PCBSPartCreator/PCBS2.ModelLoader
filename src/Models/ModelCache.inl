    struct BuiltPiece
    {
        std::string name;
        Transform3 transform;
        int fan;        // index into the model's fans, -1 when it does not spin
        void* mesh;
        void* block;    // one per piece, shared by all instances of the part
        void* glow;     // lit variant for geometry that is an LED, else null
        void* plainGlow;    // lit without the FBX's picture, for any picked colour but white; else null
        bool mapped;    // the glow comes from a texture, which the template material must support
        bool cutout;    // parts of the texture are holes
        float emissive[4];  // the glow PCBS1 gave it
        void* nativeMesh = nullptr;
        BladeWeights::Record nativeWeights;
        void* softMesh = nullptr;
        void* softBlock = nullptr;
        FanSurface::Profile profile;
        bool relief = false;    // has an FBX's normal map, which the template material must support
        bool clear = false;     // see-through part of an FBX
        float tint[4] = { 1, 1, 1, 1 };
    };

    // Built once per manifest. Mesh lookup retains stable pointers to the finished pieces.
    struct ModelAssets
    {
        bool hasLedColour = false, ownColour = false;
        float ledColour[3];
        std::string dir;
        std::vector<BuiltPiece> pieces;     // empty until the part first appears
        std::vector<ConnectorDef> connectors;
        std::vector<FanDef> fans;
        std::wstring anchorTarget;
        std::vector<std::wstring> keep;
        bool pcbs1Spin = false;
        bool noPowerAdapter = false;
        bool oneDrive = false;
        int cpuSockets = 0;
        float fanSpeed = 1;
        std::string sliGroup;               // cards of one group may run together in SLI, "" = only with itself
        bool pcbs1Mark = true;              // parts with a PCBS1_ ID that are not from PCBS1 switch it off
        float anchorCentre[3], offset[3];
        bool hasCollider;
        float colliderCentre[3], colliderSize[3];
        bool failed = false;
        void* icon = nullptr;
        bool noIcon = false;
    };
    using Catalog=PartCatalog<ModelAssets>;
    using PartEntry=Catalog::Entry;
    Catalog g_catalog;
    TextureCache g_textures;
    std::unordered_map<void*, const BuiltPiece*> g_meshes;  // every mesh built so far

    PsuManual::Table g_psuManual;

    void LoadPsuSockets()
    {
        int bad = 0;
        const HRSRC found = FindResourceW(g_config.module, L"PSUSOCKETS", MAKEINTRESOURCEW(10));
        const HGLOBAL data = found ? LoadResource(g_config.module, found) : nullptr;
        if (const void* text = data ? LockResource(data) : nullptr)
        {
            std::istringstream own(std::string(static_cast<const char*>(text), SizeofResource(g_config.module, found)));
            g_psuManual = PsuManual::Read(own, bad);
        }
        Log("[PSU] Built-in sockets: %zu supplies, %d lines not understood", g_psuManual.size(), bad);
        std::ifstream file(g_config.psuSockets);
        if (!file) return;
        const auto user = PsuManual::Read(file, bad);
        for (const auto& [id, sockets] : user) g_psuManual[id] = sockets;
        Log("[PSU] PsuSockets.ini: %zu supplies replaced or added, %d lines not understood", user.size(), bad);
    }

    // A folder named "models" with a manifest is a model; any other folder is searched further.
    void FindModels(const std::string& root)
    {
        WIN32_FIND_DATAW entry;
        const HANDLE find = FindFirstFileW(std::filesystem::u8path(root + "*").c_str(), &entry);
        if (find == INVALID_HANDLE_VALUE)
            return;
        do
        {
            if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || entry.cFileName[0] == '.'
                || (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))     // no links, they could loop
                continue;
            const std::string dir = root + std::filesystem::path(entry.cFileName).u8string() + "\\";
            if (_wcsicmp(entry.cFileName, L"models") || (!HasManifest(dir) && FbxFiles(dir).empty()))
            {
                FindModels(dir);
                continue;
            }
            try
            {
                const Json manifest = LoadManifest(dir);
                ModelAssets *common=nullptr,*legacy=nullptr;
                for (const Json& id : manifest["partIds"].items)
                {
                    std::wstring key(id.str.begin(),id.str.end());
                    // The legacy white matte fallback is keyed by part ID.
                    auto& group=(key==L"PCBS1_Case_Fan_ARCTIC_22")?legacy:common;
                    if(!g_catalog.add(std::move(key),dir,group))
                        Log("[-] Duplicate or empty part ID '%s' in %s, skipping",id.str.c_str(),dir.c_str());
                }
                if (manifest.fields.count("sliGroup"))      // asked for before the model is loaded
                    for (ModelAssets* group : { common, legacy })
                        if (group) group->sliGroup = manifest["sliGroup"].str;
                if (manifest.fields.count("pcbs1Mark") && manifest["pcbs1Mark"].str == "false")
                    for (ModelAssets* group : { common, legacy })
                        if (group) group->pcbs1Mark = false;
            }
            catch (const std::exception& e)
            {
                Log("[-] %s: %s", dir.c_str(), e.what());
            }
        } while (FindNextFileW(find, &entry));
        FindClose(find);
    }

    const PartEntry* ModelFor(void* desc)
    {
        void* id=desc?At<void*>(desc,f_id):nullptr;
        if(!id)return nullptr;
        int length=At<int>(id,0x10);
        if(length<=0)return nullptr;
        return g_catalog.find(std::wstring_view(&At<wchar_t>(id,0x14),size_t(length)));
    }

    // Builds meshes, textures and property blocks once. Called with the model folder's files on disk.
    void BuildAssets(ModelAssets& out,const std::wstring& partId)
    {
        const std::string& dir = out.dir;
        Model model = LoadModel(dir);
        const auto manual = g_psuManual.find(std::string(partId.begin(), partId.end()));
        const bool byHand = manual != g_psuManual.end();
        if (const int seated = PsuHousings::Repair(model, g_config.psuInset * .001f, byHand ? &manual->second : nullptr))
            Log("[PSU] %ls: %d sockets placed %s", partId.c_str(), seated, byHand ? "from PsuSockets.ini" : "from the geometry");
        if (model.oneDrive)
        {
            float low[3] = { 1e30f, 1e30f, 1e30f }, high[3] = { -1e30f, -1e30f, -1e30f };
            for (const auto& r : model.renderers) for (const Piece& p : r.pieces) for (size_t i = 0; i < p.positions.size(); ++i)
                low[i % 3] = (std::min)(low[i % 3], p.positions[i]), high[i % 3] = (std::max)(high[i % 3], p.positions[i]);
            Log("[FBX] %ls: %zu objects, %zu fans, LEDs %s, %.0f x %.0f x %.0f mm", partId.c_str(), model.renderers.size(), model.fans.size(),
                model.hasLedColour ? "yes" : "no", (high[0] - low[0]) * 200, (high[2] - low[2]) * 200, (high[1] - low[1]) * 200);
            for (const auto& note : model.notes) Log("[-] %ls: %s", partId.c_str(), note.c_str());
            for (const auto& c : model.connectors) Log("[FBX] socket '%s', cable stops %zu", c.name.c_str(), c.route.size());
        }
        Undo undo;
        for (const auto& r : model.renderers)
        {
            if (r.materials.empty() || r.fan < -1 || (r.fan >= 0 && size_t(r.fan) >= model.fans.size()))
                throw std::runtime_error("Invalid renderer materials or fan index");
        }
        FanGeometry::Correct(model);
        if(model.pcbs1Spin && !model.localRotor && g_config.repairNormals)
            for(auto& r:model.renderers) if(r.fan>=0)
                for(size_t k=0;k<r.pieces.size() && k<r.materials.size();++k)
                {
                    double before=0,after=0;
                    if(r.materials[k].normal.empty() && RotorNormals::Repair(r.pieces[k],before,after))
                        Log("[Normals] %ls slot=%zu agreement %.5f -> %.5f",partId.c_str(),k,before,after);
                }
        const bool ledFan=model.pcbs1Spin && FanSurface::HasLighting(model);
        const auto radii = g_config.soft && model.pcbs1Spin ? FanGeometry::Radii(model) : std::vector<float>{};

        std::map<std::string, void*> textures;
        static std::map<std::string, void*> defaults;
        auto texture = [&](const std::string& file, bool linear, uint32_t fallback)
        {
            const std::string key = file.empty() ? "#" + std::to_string(fallback) + (linear ? "l" : "s") : (linear ? "l:" : "s:")+file;
            void*& slot = file.empty()?defaults[key]:textures[key];
            if (!slot)
            {
                if (!file.empty())
                    slot = g_textures.load(file[0] == '*' ? SolidPng(file) : file[0] == '@' ? model.images.at(file) : ReadFileBytes(TextureDir(dir) + file),linear,CreateTexture);
                else
                {
                    // 1x1 PNGs: white and black for colour, (128,128,255) for a flat normal.
                    static const unsigned char white[] = { 137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,6,0,0,0,31,21,196,137,0,0,0,13,73,68,65,84,120,156,99,248,255,255,255,127,0,9,251,3,253,42,134,227,138,0,0,0,0,73,69,78,68,174,66,96,130 };
                    static const unsigned char black[] = { 137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,6,0,0,0,31,21,196,137,0,0,0,13,73,68,65,84,120,156,99,96,96,96,248,15,0,1,4,1,0,95,229,195,75,0,0,0,0,73,69,78,68,174,66,96,130 };
                    static const unsigned char flat[] = { 137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,6,0,0,0,31,21,196,137,0,0,0,13,73,68,65,84,120,156,99,104,104,248,255,31,0,6,130,2,255,179,190,81,51,0,0,0,0,73,69,78,68,174,66,96,130 };
                    const unsigned char* data = fallback == 0 ? black : fallback == 1 ? white : flat;
                    const size_t length = fallback == 0 ? sizeof(black) : fallback == 1 ? sizeof(white) : sizeof(flat);
                    slot = CreateTexture(std::vector<char>(data, data + length), linear);
                }
            }
            return slot;
        };

        // The FBX's roughness picture and its metal number in one; without it the plain mask.
        auto mask = [&](const MaterialDef& m)
        {
            if (m.roughness.empty()) return texture(m.mask, true, 1);
            const unsigned char metal = static_cast<unsigned char>(strtoul(m.mask.c_str() + 1, nullptr, 16) >> 24);
            const std::string key = "m" + std::to_string(metal) + ":" + m.roughness;
            const auto known = textures.find(key);
            if (known != textures.end()) return known->second;
            try
            {
                const std::vector<char> png = Picture::Mask(m.roughness[0] == '@' ? model.images.at(m.roughness) : ReadFileBytes(TextureDir(dir) + m.roughness), metal);
                return textures[key] = CreateTexture(png, true);
            }
            catch (const std::exception& e)
            {
                Log("[-] %ls: roughness picture left out: %s", partId.c_str(), e.what());
                return textures[key] = texture(m.mask, true, 1);
            }
        };

        std::vector<BuiltPiece> pieces;
        for (const RendererDef& renderer : model.renderers)
            for (size_t i = 0; i < renderer.pieces.size(); ++i)
            {
                if (renderer.pieces[i].triangles.empty())
                    continue;
                const MaterialDef& material = renderer.materials[i < renderer.materials.size() ? i : renderer.materials.size() - 1];
                const float black[4] = { 0, 0, 0, 1 };
                const bool isLed = material.emissiveColor[0] > 0 || material.emissiveColor[1] > 0 || material.emissiveColor[2] > 0;
                const bool picture = isLed && material.emissive[0] == '@';   // several colours, from inside an FBX
                auto makeBlock = [&](const float* emissive, float fade = 1.0f, bool pictured = true)
                {
                    void* block = Need(il2cpp_object_new(c_block), "a property block");
                    Do(m_blockCtor, block);
                    undo.add([block] { g_sessionRoots.discard(block,il2cpp_gchandle_free); });
                    Need(RetainSession(block),"a property block handle");
                    auto name = [](const char* property) { return Need(PropertyKey(property),"a shader key"); };
                    auto setTexture = [&](const char* property, void* value) { Do(m_blockSetTexture, block, { name(property), value }); };
                    auto setFloat = [&](const char* property, float value) { Do(m_blockSetFloat, block, { name(property), &value }); };
                    auto setColor = [&](const char* property, const float* value) { Do(m_blockSetColor, block, { name(property), const_cast<float*>(value) }); };

                    // Every map is set, or the template material's own maps would show on our UVs.
                    setTexture("_BaseColorMap", texture(material.baseColor, false, 1));
                    setTexture("_NormalMap", texture(material.normal, true, 2));
                    setTexture("_MaskMap", mask(material));
                    // White where there is no map, or the template's own glow map would show through.
                    setTexture("_EmissiveColorMap", texture(pictured ? material.emissive : std::string(), false, 1));
                    // Transparent HDRP can brighten overlapping dark surfaces.
                    const bool blackMetal = fade < 1 && (std::max)({ material.tint[0], material.tint[1], material.tint[2] }) < 0.2f;
                    const float tint[4] = { blackMetal ? 0 : material.tint[0], blackMetal ? 0 : material.tint[1], blackMetal ? 0 : material.tint[2], material.tint[3] * fade };
                    const float glow[4] = { emissive[0] * fade, emissive[1] * fade, emissive[2] * fade, emissive[3] };
                    setColor("_BaseColor", tint);
                    setColor("_EmissiveColor", glow);
                    setFloat("_NormalScale", material.normalScale);
                    if(fade==1 && model.pcbs1Spin && g_config.parameters && !isLed && material.tint[3]>=.95f &&
                       (material.metallic>=0 || material.smoothness>=0) && (!material.matteMask || g_config.matteTest))
                    {
                        if(g_config.diagnostics)Log("[Surface] %ls %s slot=%zu metallic=%.3f smoothness=%.3f (-1=map)",
                            partId.c_str(),renderer.source.c_str(),i,material.metallic,material.smoothness);
                        if(material.metallic>=0)setFloat("_Metallic",material.metallic);
                        if(material.smoothness>=0)setFloat("_Smoothness",material.smoothness);
                    }
                    else if(fade==1 && !isLed && g_config.matteTest && model.pcbs1Spin &&
                        (model.localRotor ? (material.matteMask && material.tint[3]==1 && material.normal.empty()
                            && material.baseColor.empty() && material.emissive.empty()
                            && (std::min)({material.tint[0],material.tint[1],material.tint[2]})>=0.9f)
                            : TestMatteSurface(partId,material)))
                    {
                        setFloat("_Metallic",0);
                        setFloat("_Smoothness",0);
                        if(g_config.diagnostics) Log("[Surface] %ls %s slot=%zu matte override applied",partId.c_str(),renderer.source.c_str(),i);
                    }
                    if (material.clear)
                    {
                        setFloat("_Metallic", material.metallic);
                        setFloat("_Smoothness", material.smoothness);
                    }
                    setFloat("_MetallicRemapMin", blackMetal ? 1.0f : 0.0f);
                    setFloat("_MetallicRemapMax", 1);
                    setFloat("_SmoothnessRemapMin", 0);
                    // Keep the samples matte to avoid duplicate highlights.
                    setFloat("_SmoothnessRemapMax", fade < 1 ? 0.0f : 1.0f);
                    setFloat("_AORemapMin", 0);
                    setFloat("_AORemapMax", 1);
                    setFloat("_AlphaCutoffEnable", material.alphaCutoff > 0 ? 1.0f : 0.0f);
                    setFloat("_AlphaCutoff", material.alphaCutoff);
                    float tiling[4] = { 1, 1, 0, 0 };
                    Do(m_blockSetVector, block, { name("_BaseColorMap_ST"), tiling });
                    if (picture)
                        Do(m_blockSetVector, block, { name("_EmissiveColorMap_ST"), tiling });
                    return block;
                };

                pieces.push_back({ renderer.source, renderer.transform, renderer.fan, CreateMesh(renderer.pieces[i],undo),
                    makeBlock(black), isLed ? makeBlock(material.emissiveColor) : nullptr,
                    picture ? makeBlock(material.emissiveColor, 1.0f, false) : nullptr,
                    !material.emissive.empty(), material.alphaCutoff > 0,
                    { material.emissiveColor[0], material.emissiveColor[1], material.emissiveColor[2], material.emissiveColor[3] } });
                pieces.back().profile=FanSurface::Classify(material,isLed);
                pieces.back().relief = material.fromFbx && !material.normal.empty();
                pieces.back().clear = material.clear;
                memcpy(pieces.back().tint, material.tint, sizeof material.tint);
                if (renderer.fan >= 0 && model.pcbs1Spin && g_config.diagnostics)
                    Log("[Fan] %ls imported=%s slot=%zu vertices=%zu led=%d", partId.c_str(),
                        renderer.source.c_str(), i, renderer.pieces[i].positions.size()/3, int(isLed));
                if (g_config.native && g_native.ready && model.pcbs1Spin && model.fans.size()==1 &&
                    renderer.fan==0 && !pieces.back().cutout)
                {
                    BladeWeights::Record rec;
                    if (ReadBladeRecord(renderer.pieces[i],rec,dir,model.localRotor))
                    {
                        Piece baked=renderer.pieces[i];
                        if (BladeWeights::Bake(baked,renderer.transform,model.fans[0],rec))
                        {
                            if (g_config.diagnostics) Log("[Native] Prepared %ls slot=%zu blades=%u vertices=%zu",partId.c_str(),i,rec.count,rec.uv.size()/2);
                            const bool matte=FanLight::WhiteMatte(material,ledFan);
                            const auto softened=matte?FanLight::Soften(baked,rec,g_config.shading):0;
                            if(g_config.diagnostics)Log("[Shading] %ls slot=%zu whiteMatte=%d changed=%zu vertices=%zu",
                                partId.c_str(),i,int(matte),softened,baked.positions.size()/3);
                            pieces.back().nativeMesh=CreateMesh(baked,undo);
                            pieces.back().nativeWeights=std::move(rec);
                        }
                        else Log("[Native] Bake rejected %ls slot=%zu",partId.c_str(),i);
                    }
                }
                if (!radii.empty() && renderer.fan >= 0 && !isLed && !pieces.back().cutout)
                {
                    const auto band = FanGeometry::OuterBand(renderer, model.fans[renderer.fan],
                        renderer.pieces[i], radii[renderer.fan]);
                    if (!band.triangles.empty())
                    {
                        pieces.back().softMesh = CreateMesh(band,undo);
                        pieces.back().softBlock = makeBlock(black, FanMotion::opacity);
                    }
                }
            }
        if (pieces.empty()) throw std::runtime_error("No drawable mesh in model");
        out.connectors = model.connectors;
        out.fans = model.fans;
        out.anchorTarget.assign(model.anchorTarget.begin(), model.anchorTarget.end());
        for (const std::string& kept : model.keep)
            out.keep.emplace_back(kept.begin(), kept.end());
        out.pcbs1Spin = model.pcbs1Spin;
        out.noPowerAdapter = model.noPowerAdapter;
        out.oneDrive = model.oneDrive;
        out.fanSpeed = model.fanSpeed;
        out.cpuSockets = model.cpuSockets;
        memcpy(out.anchorCentre, model.anchorCentre, sizeof(out.anchorCentre));
        memcpy(out.offset, model.offset, sizeof(out.offset));
        out.hasCollider = model.hasCollider;
        out.hasLedColour = model.hasLedColour;
        out.ownColour = model.ownColour;
        memcpy(out.ledColour, model.ledColour, sizeof(out.ledColour));
        memcpy(out.colliderCentre, model.colliderCentre, sizeof(out.colliderCentre));
        memcpy(out.colliderSize, model.colliderSize, sizeof(out.colliderSize));
        out.pieces = std::move(pieces);
        undo.add([&out] {
            for (const auto& piece : out.pieces)
            {
                g_meshes.erase(piece.mesh);
                g_meshes.erase(piece.nativeMesh);
                g_meshes.erase(piece.softMesh);
            }
            out.pieces.clear();
        });
        for (const BuiltPiece& piece : out.pieces)
        {
            g_meshes[piece.mesh] = &piece;
            if (piece.nativeMesh) g_meshes[piece.nativeMesh] = &piece;
            if (piece.softMesh) g_meshes[piece.softMesh] = &piece;
        }
        undo.commit();
        Trace("[+] Model loaded: %zu pieces, %zu textures", out.pieces.size(), textures.size());
    }

