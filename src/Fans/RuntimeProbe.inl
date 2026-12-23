// References come only from unmodified parts. Keep the Fan alive until Unity
// destroys its native object, never assign its renderer or change its BlurData.
struct ReferenceFan {
    void* fan;
    std::wstring id;
    FanTelemetry::Gate gate{};
};
std::vector<ReferenceFan> references;
void* referenceAlive=nullptr;

void RegisterReference(void* desc,void* object)
{
    if(!desc || !object || !g_config.diagnostics || !g_native.ready)return;
    void* id=At<void*>(desc,f_id);
    if(!id)return;
    const wchar_t* name=&At<wchar_t>(id,0x14);
    if(ModelFor(desc))return;
    if(!g_config.allReferences && _wcsnicmp(name,L"Case_Fan_CORSAIR_",17) &&
       !wcsstr(name,L"LL120") && !wcsstr(name,L"LL_120"))return;
    if(_wcsnicmp(name,L"Case_Fan",8) && !wcsstr(name,L"LL120") && !wcsstr(name,L"LL_120"))return;
    if(!referenceAlive)referenceAlive=FindMethod(FindClass("UnityEngine","Object"),"op_Implicit",1,nullptr,true);
    if(!referenceAlive)return;
    bool inactive=true;
    void* args[]={t_fan,&inactive};
    auto found=Call(m_getComponentsInChildren,object,args);
    for(uintptr_t i=0;found && i<At<uintptr_t>(found,0x18) && references.size()<32;++i)
    {
        auto fan=(&At<void*>(found,0x20))[i];
        if(!fan || std::any_of(references.begin(),references.end(),[fan](const auto& r){return r.fan==fan;}))continue;
        references.push_back({Keeping(fan),name});
        Log("[Reference] id=%ls fan=%p",name,fan);
    }
}
void TryReference(void* desc,void* object)
{
    try {RegisterReference(desc,object);}
    catch(const std::exception& e){Log("[Reference] skipped: %s",e.what());}
}
void ObserveFan(void* fan,FanTelemetry::Gate& gate,ULONGLONG now,const char* source)
{
    if(now<gate.next || !g_native.ready)return;
    auto data=At<void*>(fan,f_blurData);
    if(!data){gate.next=now+200;return;}
    float speed=f_speed>=0?At<float>(fan,f_speed):-1;
    float effect=g_native.amount>=0?At<float>(data,g_native.amount):-1;
    int flags=(At<void*>(fan,g_native.stream)?1:0)|(At<void*>(data,g_native.old)?2:0);
    int prior=gate.state;
    if(!gate.due(now,flags,speed,effect))return;
    auto value=[&](int field){return field>=0?At<float>(data,field):-1.f;};
    auto color=g_native.colour>=0?&At<float>(data,g_native.colour):nullptr;
    Log("[Run] ms=%llu source=%s fan=%p speed=%.4f default=%.4f stream=%d oldMaterials=%d effect=%.4f start=%.4f morph=%.4f maxRot=%.4f rgba=(%.3f %.3f %.3f %.3f)",
        (unsigned long long)now,source,fan,speed,f_defaultSpeed>=0?At<float>(fan,f_defaultSpeed):-1.f,
        flags&1,flags>>1,effect,value(g_native.startPower),value(g_native.morph),value(g_native.maxRot),
        color?color[0]:-1.f,color?color[1]:-1.f,color?color[2]:-1.f,color?color[3]:-1.f);
    if(prior!=flags || (g_config.verbose && now>=gate.surfaceAt)){
        ReportSurface(fan,source);
        gate.surfaceAt=now+10000;
    }
}
void UpdateReferences(ULONGLONG now)
{
    for(auto it=references.begin();it!=references.end();)
    {
        if(now>=it->gate.next){
            void* args[]={it->fan};
            auto alive=Call(referenceAlive,nullptr,args);
            if(!alive || !At<bool>(alive,0x10)){it=references.erase(it);continue;}
            ObserveFan(it->fan,it->gate,now,"native");
        }
        ++it;
    }
}
