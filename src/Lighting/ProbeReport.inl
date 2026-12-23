// Some builds strip the read side of MaterialPropertyBlock. In that case the
// submitted values and the shader's own material values remain separate.
void ReportProbe(void* renderer,void* fan,void* cls)
{
    static auto anchor=FindMethod(cls,"get_probeAnchor",0,nullptr,true);
    static auto bounds=FindMethod(cls,"get_bounds",0,nullptr,true);
    auto point=anchor?Call(anchor,renderer):nullptr;
    auto position=point?Call(m_getPosition,point):nullptr;
    auto box=bounds?Call(bounds,renderer):nullptr;
    if(box){
        auto c=&At<float>(box,0x10);
        Log("[Probe] fan=%p center=(%.5f %.5f %.5f) anchor=%s",fan,c[0],c[1],c[2],
            !anchor?"unavailable":point?"explicit":"default");
    }
    // Diagnostic only. Unity stores 9 coefficients per colour channel.
    static auto sample=FindMethod(FindClass("UnityEngine","LightProbes"),"GetInterpolatedProbe",3,nullptr,true);
    if(sample && (position || box)){
        float coefficients[27]={};
        void* args[]={&At<float>(position?position:box,0x10),renderer,coefficients};
        if(Invoke(sample,nullptr,args)){
            Log("[ProbeSH] fan=%p L0=(%.5f %.5f %.5f) L1green=(%.5f %.5f %.5f)",
                fan,coefficients[0],coefficients[9],coefficients[18],coefficients[10],coefficients[11],coefficients[12]);
        }
    }
    if(position){
        auto p=&At<float>(position,0x10);
        Log("[Probe] fan=%p anchorPosition=(%.5f %.5f %.5f)",fan,p[0],p[1],p[2]);
    }
}

void ReportBlock(void* renderer,void* fan,void* cls)
{
    static auto read=FindMethod(cls,"GetPropertyBlock",1,"UnityEngine.MaterialPropertyBlock",true);
    static auto has=FindMethod(c_block,"HasProperty",1,"System.String",true);
    static auto scalar=FindMethod(c_block,"GetFloat",1,"System.String",true);
    static auto color=FindMethod(c_block,"GetColor",1,"System.String",true);
    static auto vector=FindMethod(c_block,"GetVector",1,"System.String",true);
    static void* scratch=nullptr;
    static bool attempted=false;
    if(!attempted){
        attempted=true;
        if(read && has){
            auto obj=il2cpp_object_new(c_block);
            if(obj && Invoke(m_blockCtor,obj,nullptr) && RetainSession(obj))scratch=obj;
        }
        if(!scratch)Log("[Block] readback unavailable, reporting loader submissions and material defaults separately");
    }
    if(!scratch)return;
    void* args[]={scratch};
    if(!Invoke(read,renderer,args))return;
    for(const char* key:{"_Metallic","_Smoothness","_BaseColor","_Misc"}){
        void* name[]={il2cpp_string_new(key)};
        auto present=Call(has,scratch,name);
        if(!present || !At<bool>(present,0x10))continue;
        auto get=!strcmp(key,"_BaseColor")?color:!strcmp(key,"_Misc")?vector:scalar;
        if(!get)continue;
        auto value=Call(get,scratch,name);
        if(!value)continue;
        auto f=&At<float>(value,0x10);
        if(get==scalar)Log("[Readback] fan=%p %s=%.4f",fan,key,f[0]);
        else Log("[Readback] fan=%p %s=(%.4f %.4f %.4f %.4f)",fan,key,f[0],f[1],f[2],f[3]);
    }
}

void ReportShaderVector(void* mat,void* fan)
{
    static auto get=FindMethod(c_material,"GetVector",1,"System.String",true);
    if(!get)return;
    void* name[]={il2cpp_string_new("_Misc")};
    if(auto value=Call(get,mat,name)){
        const auto v=&At<float>(value,0x10);
        Log("[Shader] fan=%p material _Misc=(%.4f %.4f %.5f %.5f)",fan,v[0],v[1],v[2],v[3]);
    }
}
