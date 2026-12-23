// The game owns material switching and generation of the UV2 stream.
// Construct independent lists before publishing any changes to the game.
struct NativeFan
{
    using Barrier = void (*)(void*,void**,void*);
    Barrier store = nullptr;
    int cached=-1, weights=-1, hub=-1, radius=-1, rim=-1, hasRim=-1;
    int old=-1, materials=-1, stream=-1;
    int morph=-1,maxRot=-1,amount=-1,colour=-1,startPower=-1;
    bool ready=false;
    void *bladeClass=nullptr,*ctor=nullptr;
    int centre=-1,normal=-1,outer=-1,inner=-1;

    void ResolveFields(void* fan,void* blur)
    {
        store=reinterpret_cast<Barrier>(GetProcAddress(GetModuleHandleA("GameAssembly.dll"),"il2cpp_gc_wbarrier_set_field"));
        cached=FieldOffset(fan,"fanRenderer");
        stream=FieldOffset(fan,"AdditionalMesh");
        morph=FieldOffset(blur,"DegreesPerBladeMorphMultiplier");
        maxRot=FieldOffset(blur,"FullSpeedMaxBladeRotCount");
        amount=FieldOffset(blur,"EffectAmount");
        colour=FieldOffset(blur,"BlurTextureColour");
        startPower=FieldOffset(blur,"EffectStartPower");
        weights=FieldOffset(blur,"Weights");
        hub=FieldOffset(blur,"HubRadius");
        radius=FieldOffset(blur,"BladeRadius");
        rim=FieldOffset(blur,"RimInnerRadius");
        hasRim=FieldOffset(blur,"HasRim");
        old=FieldOffset(blur,"OldMaterials");
        materials=FieldOffset(blur,"BladeMaterials");
        bladeClass=FindClass("","FanBlade");
        ctor=FindMethod(bladeClass,".ctor",1,"System.Int32");
        centre=FieldOffset(bladeClass,"Centre");
        normal=FieldOffset(bladeClass,"Normal");
        outer=FieldOffset(bladeClass,"OuterCentre");
        inner=FieldOffset(bladeClass,"InnerCentre");
        ready=ctor && centre>=0 && normal>=0 && outer>=0 && inner>=0 && store && f_fanAxis>=0 && cached>=0 && stream>=0 && weights>=0 && hub>=0 && radius>=0 &&
              rim>=0 && hasRim>=0 && old>=0 && materials>=0 && f_blurData>=0 &&
              f_blades>=0 && f_centreOfRotation>=0;
        if(!ready) Log("[Native] Required bindings missing. Using Clean.");
    }

    bool Accepts(void* fan,const BladeWeights::Record& rec) const
    {
        if (!ready || !fan) return false;
        void* data=At<void*>(fan,f_blurData);
        const char* reason=nullptr;
        if(!data) reason="no BlurData";
        else if(At<int>(fan,f_fanAxis)!=2) reason="unsupported axis";
        else if(At<void*>(fan,stream) || At<void*>(data,old)) reason="active blur state";
        else if(At<bool>(data,hasRim)) reason="rim";
        else if(!At<void*>(data,f_blades) || !At<void*>(data,materials)) reason="missing template lists";
        if(reason) Log("[Native] Cannot bind %u blades: %s",rec.count,reason);
        return !reason;
    }

    static void* NewList(void* source,void*& add)
    {
        void* cls=il2cpp_object_get_class(source);
        void* init=FindMethod(cls,".ctor",0);
        add=FindMethod(cls,"Add",1);
        if(!init || !add) return nullptr;
        void* list=il2cpp_object_new(cls);
        return list && Invoke(init,list,nullptr) ? list : nullptr;
    }

    bool Lists(void* data,const BladeWeights::Record& rec,void*& blades,void*& slots) const
    {
        void *addBlade=nullptr,*addSlot=nullptr;
        blades=NewList(At<void*>(data,f_blades),addBlade);
        slots=NewList(At<void*>(data,materials),addSlot);
        if(!blades || !slots || rec.frames.size()!=9*rec.count) return false;
        // The extracted submesh is the only material on this new renderer.
        int slot=0;
        void* index[]={&slot};
        if(!Invoke(addSlot,slots,index)) return false;
        for(int i=0;i<int(rec.count);++i)
        {
            void* blade=il2cpp_object_new(bladeClass);
            void* args[]={&i};
            if(!blade || !Invoke(ctor,blade,args)) return false;
            const float* frame=rec.frames.data()+9*i;
            memcpy(&At<float>(blade,normal),frame,12);
            memcpy(&At<float>(blade,outer),frame+3,12);
            memcpy(&At<float>(blade,inner),frame+6,12);
            for(int j=0;j<3;++j) At<float>(blade,centre+4*j)=(frame[3+j]+frame[6+j])*0.5f;
            void* item[]={blade};
            if(!Invoke(addBlade,blades,item)) return false;
        }
        return At<int>(blades,0x18)==int(rec.count) && At<int>(slots,0x18)==1;
    }

    bool Bind(void* fan,void* object,void* renderer,const BladeWeights::Record& rec) const
    {
        if (!object || !renderer || !Accepts(fan,rec)) return false;
        void* array=il2cpp_array_new(c_vector2,rec.uv.size()/2);
        if (!array) return false;
        memcpy(&At<char>(array,0x20),rec.uv.data(),rec.uv.size()*sizeof(float));
        void* data=At<void*>(fan,f_blurData);
        void *blades=nullptr,*slots=nullptr;
        if(!Lists(data,rec,blades,slots))
        {
            Log("[Native] Could not construct blade/material lists");
            return false;
        }
        store(data,&At<void*>(data,f_blades),blades);
        store(data,&At<void*>(data,materials),slots);
        store(data,&At<void*>(data,weights),array);
        At<float>(data,hub)=rec.hub;
        At<float>(data,radius)=At<float>(data,rim)=rec.radius;
        store(fan,&At<void*>(fan,cached),renderer);
        store(fan,&At<void*>(fan,f_rotator),object);
        return true;
    }
};
NativeFan g_native;

bool ReadBladeRecord(const Piece& p, BladeWeights::Record& result,const std::string& dir,bool local)
{
    if(local)
    {
        if(!BladeWeights::ReadLocal(dir,p,result))return false;
        if (g_config.diagnostics) Log("[Native] Local rotor.mlb key=%08x in %s",BladeWeights::Key(p),dir.c_str());
        return true;
    }
    // Older exports may still have the legacy weight directory.
    wchar_t file[32];
    swprintf_s(file,L"%08x.mlb",BladeWeights::Key(p));
    FILE* fp=nullptr;
    if (_wfopen_s(&fp,(g_config.weightsDir+file).c_str(),L"rb")) return false;
    const size_t bytes=28+8*(p.positions.size()/3);
    std::vector<char> data(bytes+36*49);
    data.resize(fread(data.data(),1,data.size(),fp));
    const bool ok=!ferror(fp) && fgetc(fp)==EOF;
    fclose(fp);
    if(!ok || !BladeWeights::Decode(data,p,result))
    {
        Log("[Native] Invalid weights: %ls",file);
        return false;
    }
    return true;
}
