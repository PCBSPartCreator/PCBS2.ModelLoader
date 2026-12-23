    // A cloned part retains the mesh but may lose its property block.
    RefreshSchedule refresh;
    size_t localChecks=0, fullScans=0, visitedFilters=0, submittedBlocks=0;
    MeshBatch pendingMeshes;

    void RepaintOne(void* filters,size_t index)
    {
        ++visitedFilters;
        void* filter=(&At<void*>(filters,0x20))[index];
        if(!filter)return;
        void* mesh=Call(m_getSharedMesh,filter);
        const auto built=g_meshes.find(mesh);
        if(built==g_meshes.end())return;
        void* type[]={t_meshRenderer};
        const auto& piece=*built->second;
        void* block[]={mesh==piece.softMesh ? piece.softBlock : piece.block};
        if(void* renderer=Call(m_getComponent,filter,type))
            if(Invoke(m_setBlock,renderer,block))++submittedBlocks;
    }

    // The object can be a copy of an already swapped part. Reapply only blocks
    // whose mesh was built by this loader, including inactive child renderers.
    bool RefreshPart(void* part)
    {
        void* object=Call(m_getGameObject,part);
        if(!object)return false;
        bool inactive=true;
        void* args[]={t_meshFilter,&inactive};
        void* filters=Call(m_getComponentsInChildren,object,args);
        if(!filters)return false;
        ++localChecks;
        const auto n=At<uintptr_t>(filters,0x18);
        for(size_t i=0;i<n;++i)RepaintOne(filters,i);
        return true;
    }

    using ComponentStartFn=void (*)(void*,void*);
    ComponentStartFn originalComponentStart=nullptr;
    void ComponentStartHook(void* self,void* method)
    {
        originalComponentStart(self,method);
        if(!g_active || !refresh.local || refresh.stopped || g_meshes.empty() || !self)return;
        __try {
            if(!RefreshPart(self)){
                refresh.fallback();
                Log("[-] Local renderer lookup failed, using periodic refresh");
            }
        }
        __except(EXCEPTION_EXECUTE_HANDLER){
            refresh.fallback();
            Log("[-] Local refresh disabled (0x%08X), using periodic refresh",GetExceptionCode());
        }
    }

    void InstallRefresh(XplApi& api)
    {
        void* start=g_config.localRefresh?HookTarget(FindClass("","ComponentPC"),"Start","System.Void",""):nullptr;
        refresh.local=start && *static_cast<void**>(start) &&
            api.CreateHook(*static_cast<void**>(start),reinterpret_cast<void*>(ComponentStartHook),
                reinterpret_cast<void**>(&originalComponentStart));
        Log("[Refresh] %s",refresh.local?"ComponentPC.Start + 30s recovery":"2s periodic");
    }

    void StartRecovery()
    {
        ++fullScans;
        void* args[]={t_meshFilter};
        auto filters=Call(m_findAll,nullptr,args);
        if(!filters)return;
        const auto n=At<uintptr_t>(filters,0x18);
        if(n && !pendingMeshes.start(filters,n,[](void* obj){return il2cpp_gchandle_new(obj,false);})){
            for(size_t i=0;i<n;++i)RepaintOne(filters,i);
        }
    }

    void Scan()
    {
        if(refresh.stopped || (g_meshes.empty() && references.empty() && !g_sceneRoots.size()))return;
        UpdateSpinners();
        const auto now=GetTickCount64();
        if(refresh.scanDue(now,!g_meshes.empty(),pendingMeshes.handle!=nullptr))StartRecovery();
        if(refresh.sweepDue(now))CollectSceneRoots();
        pendingMeshes.tick(RepaintOne,il2cpp_gchandle_free);
        UpdateLamps();
    }
