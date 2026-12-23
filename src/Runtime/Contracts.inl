// IL2CPP has used different separators for nested types and generic arity.
std::string RuntimeType(void* type)
{
    char* raw = type ? il2cpp_type_get_name(type) : nullptr;
    if (!raw) return {};
    std::string name(raw);
    il2cpp_free(raw);
    for (auto& ch : name) if (ch == '+' || ch == '/') ch = '.';
    for (size_t i = 0; (i = name.find("`1<", i)) != std::string::npos;)
        name.erase(i, 2);
    return name;
}

void* CheckedMethod(void* owner, const char* name, const char* result, const char* args, bool isStatic)
{
    void* iter = nullptr;
    void* match = nullptr;
    std::string observed;
    while (owner)
    {
        void* method = il2cpp_class_get_methods(owner, &iter);
        if (!method) break;
        if (strcmp(il2cpp_method_get_name(method), name) || il2cpp_method_is_generic(method)
            || il2cpp_method_is_instance(method) == isStatic) continue;
        std::string signature;
        auto count = il2cpp_method_get_param_count(method);
        bool valid = true;
        for (uint32_t i = 0; i < count; ++i)
        {
            auto type = RuntimeType(il2cpp_method_get_param(method, i));
            if (type.empty()) { valid = false; break; }
            if (i) signature += ',';
            signature += type;
        }
        auto actualResult = RuntimeType(il2cpp_method_get_return_type(method));
        if (!valid || signature != args || actualResult != result)
        {
            if (observed.empty()) observed = signature + ") -> " + actualResult;
            continue;
        }
        if (match)
        {
            Log("[Compatibility] Ambiguous method %s(%s)", name, args);
            return nullptr;
        }
        match = method;
    }
    if (!match)
    {
        Log("[Compatibility] Missing or changed %s %s(%s) -> %s", isStatic ? "static" : "instance", name, args, result);
        if (!observed.empty()) Log("[Compatibility] Candidate %s(%s", name, observed.c_str());
    }
    return match;
}

void* HookTarget(void* owner, const char* name, const char* result, const char* args)
{
    void* method = CheckedMethod(owner, name, result, args, false);
    if (method && !*static_cast<void**>(method))
    {
        Log("[Compatibility] No entry point for %s", name);
        return nullptr;
    }
    return method;
}

int CheckedField(void* owner, const char* name, const char* type)
{
    void* field = owner ? il2cpp_class_get_field_from_name(owner, name) : nullptr;
    if (field && !(il2cpp_field_get_flags(field) & 0x10) && RuntimeType(il2cpp_field_get_type(field)) == type)
    {
        size_t offset = il2cpp_field_get_offset(field);
        if (offset >= 2*sizeof(void*) && offset <= INT_MAX) return static_cast<int>(offset);
    }
    Log("[Compatibility] Missing or changed instance field %s (%s)", name, type);
    return -1;
}
