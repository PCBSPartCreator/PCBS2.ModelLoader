// Session assets outlive individual parts and are released while IL2CPP is live.
SceneRoots g_sessionRoots;
void* RetainSession(void* object,bool pin=false)
{
    return g_sessionRoots.keep(object,[pin](void* value){return il2cpp_gchandle_new(value,pin);});
}

void* PropertyKey(const char* key)
{
    // Only the loader's fixed shader keys are passed here.
    static std::map<std::string,void*,std::less<>> keys;
    auto it=keys.find(key);
    if(it!=keys.end())return it->second;
    void* value=RetainSession(il2cpp_string_new(key));
    if(value)keys.emplace(key,value);
    return value;
}
