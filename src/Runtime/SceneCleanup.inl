    // Runs on the Unity tick. Persistent assets and shared material blocks have
    // session lifetime and are deliberately outside the scene registry.
    void CollectSceneRoots()
    {
        if(!g_sceneRoots.size())return;
        g_sceneRoots.begin();
        for(const auto& ref:references)g_sceneRoots.mark(ref.fan);
        for(const auto& s:g_spinners)
        {
            for(void* obj:{s.root,s.rotator,s.ours,s.fan,s.centre,s.samples[0],s.samples[1]})
                g_sceneRoots.mark(obj);
        }
        for(const auto& lamp:g_lamps)
        {
            g_sceneRoots.mark(lamp.renderer);
            for(auto led:lamp.leds)g_sceneRoots.mark(led);
        }
        static void* live=FindMethod(FindClass("UnityEngine","Object"),"op_Implicit",1,nullptr,true);
        for(auto it=g_fixed.begin();it!=g_fixed.end();)
        {
            void* args[]={it->first};
            void* result=live?Call(live,nullptr,args):nullptr;
            if(result && !At<bool>(result,0x10))it=g_fixed.erase(it);
            else {g_sceneRoots.mark(it->first);++it;}
        }
        const auto freed=g_sceneRoots.sweep(il2cpp_gchandle_free);
        static size_t total=0, peak=0;
        static ULONGLONG next=0;
        total+=freed;
        peak=(std::max)(peak,g_sceneRoots.size()+freed);
        if(g_config.diagnostics && GetTickCount64()>=next){
            next=GetTickCount64()+30000;
            Log("[Session] sceneHandles=%zu peakAtSweep=%zu freedTotal=%zu references=%zu rotors=%zu lamps=%zu",
                g_sceneRoots.size(),peak,total,references.size(),g_spinners.size(),g_lamps.size());
        }
        if(freed && g_config.diagnostics)
            Log("[Memory] released=%zu sceneHandles=%zu rotors=%zu lamps=%zu",freed,g_sceneRoots.size(),g_spinners.size(),g_lamps.size());
    }
