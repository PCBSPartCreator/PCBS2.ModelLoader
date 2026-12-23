#include "Lighting/ProbeReport.inl"

void ReportSurface(void* fan,const char* stage)
{
    if(!g_config.diagnostics || !fan || !g_native.ready) return;
    void* renderer=At<void*>(fan,g_native.cached);
    if(!renderer)return;
    static auto cls=FindClass("UnityEngine","Renderer");
    ReportProbe(renderer,fan,cls);
    ReportBlock(renderer,fan,cls);
    struct Setting {
        const char* name;
        void* method;
        Setting(const char* key):name(key),method(FindMethod(cls,key,0,nullptr,true)){}
    };
    static const Setting settings[]={"get_renderingLayerMask","get_lightProbeUsage","get_shadowCastingMode","get_reflectionProbeUsage","get_receiveShadows"};
    for(const auto& item:settings)if(item.method)
        if(auto v=Call(item.method,renderer))
            Log("[Renderer] fan=%p %s=%d",fan,item.name,!strcmp(item.name,"get_receiveShadows")?int(At<bool>(v,0x10)):At<int>(v,0x10));
    void* mats=renderer?Call(m_getMaterials,renderer):nullptr;
    for(uintptr_t slot=0;mats && slot<At<uintptr_t>(mats,0x18) && slot<16;++slot)
    {
        void* mat=(&At<void*>(mats,0x20))[slot];
        if(!mat)continue;
        auto shader=Call(m_getShader,mat);
        auto shaderName=shader?Call(m_getName,shader):nullptr;
        if(shaderName && !wcscmp(&At<wchar_t>(shaderName,0x14),L"Shader Graphs/Lit_Graph_FanBlur"))
            ReportShaderVector(mat,fan);
        void* label=Call(m_getName,mat);
        Log("[Surface] fan=%p stage=%s slot=%zu shared=%ls shader=%ls",fan,stage,size_t(slot),label?&At<wchar_t>(label,0x14):L"?",shaderName?&At<wchar_t>(shaderName,0x14):L"?");
        static void* has=FindMethod(c_material,"HasProperty",1,"System.String");
        static void* get=FindMethod(c_material,"GetFloat",1,"System.String");
        if(!has || !get) return;
        for(const char* key:{"_Metallic","_Smoothness","_SurfaceType","_AlphaCutoff","_BlendMode"})
        {
            void* args[]={il2cpp_string_new(key)};
            void* ok=Call(has,mat,args);
            if(ok && At<bool>(ok,0x10))
                if(void* val=Call(get,mat,args))
                    Log("[Surface] fan=%p slot=%zu default %s=%.4f",fan,size_t(slot),key,At<float>(val,0x10));
        }
        static auto color=FindMethod(c_material,"GetColor",1,"System.String",true);
        void* keys[]={il2cpp_string_new("_BaseColor")};
        auto ok=Call(has,mat,keys);
        if(color && ok && At<bool>(ok,0x10))
            if(auto v=Call(color,mat,keys)){
                auto rgba=&At<float>(v,0x10);
                Log("[Surface] fan=%p slot=%zu default rgba=(%.3f %.3f %.3f %.3f)",fan,size_t(slot),rgba[0],rgba[1],rgba[2],rgba[3]);
            }
    }
}
