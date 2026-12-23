// Take one snapshot per template renderer before the base model is hidden.
// Keep role-specific settings per swap. No renderer references survive it.
struct FanLighting
{
    struct Property
    {
        const char* field;
        void *getter,*setter;
        bool flag;
        Property(const char* key):field(key),flag(!strcmp(key,"receiveShadows"))
        {
            static void* cls=FindClass("UnityEngine","Renderer");
            getter=FindMethod(cls,(std::string("get_")+key).c_str(),0,nullptr,true);
            setter=getter?FindMethod(cls,(std::string("set_")+key).c_str(),1,nullptr,true):nullptr;
            if(g_config.diagnostics && (!getter || !setter))Log("[Light] Optional property unavailable: %s",key);
        }
        bool read(void* renderer,int& value)const
        {
            auto boxed=getter?Call(getter,renderer):nullptr;
            if(!boxed)return false;
            value=flag?int(At<bool>(boxed,0x10)):At<int>(boxed,0x10);
            return true;
        }
    };
    static const auto& fields()
    {
        static const std::array<Property,5> props={"renderingLayerMask","lightProbeUsage","reflectionProbeUsage","shadowCastingMode","receiveShadows"};
        return props;
    }
    std::array<int,5> values{};
    std::array<bool,5> available{};
    explicit FanLighting(void* source)
    {
        if(!source || (!g_config.diagnostics && !g_config.matchLighting))return;
        for(size_t i=0;i<values.size();++i)available[i]=fields()[i].read(source,values[i]);
    }
    void apply(void* target,void* mat,const char* piece)const
    {
        if(g_config.diagnostics){
            auto label=Call(m_getName,mat);
            Log("[Light] %s material=%ls keywords=%ls",piece,label?&At<wchar_t>(label,0x14):L"?",Keywords(mat).c_str());
        }
        for(size_t i=0;i<values.size();++i){
            if(!available[i])continue;
            const auto& prop=fields()[i];
            int from=values[i],before=0;
            if(!prop.read(target,before))continue;
            int after=before;
            if(g_config.matchLighting && from!=before && prop.setter){
                bool enabled=from!=0;
                void* args[]={prop.flag?static_cast<void*>(&enabled):static_cast<void*>(&from)};
                if(!Invoke(prop.setter,target,args) || !prop.read(target,after) || after!=from)
                    Log("[Light] Failed to match %s on %s",prop.field,piece);
            }
            if(g_config.diagnostics)Log("[Light] %s %s source=%d before=%d after=%d",piece,prop.field,from,before,after);
        }
    }
};
