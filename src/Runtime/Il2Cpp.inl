
#define API(ret, name, ...) ret (*name)(__VA_ARGS__);
#define IL2CPP_APIS \
    API(void*, il2cpp_domain_get, void) \
    API(void**, il2cpp_domain_get_assemblies, void*, size_t*) \
    API(void*, il2cpp_assembly_get_image, void*) \
    API(void*, il2cpp_class_from_name, void*, const char*, const char*) \
    API(void*, il2cpp_class_get_methods, void*, void**) \
    API(const char*, il2cpp_method_get_name, void*) \
    API(uint32_t, il2cpp_method_get_param_count, void*) \
    API(void*, il2cpp_method_get_param, void*, uint32_t) \
    API(void*, il2cpp_method_get_return_type, void*) \
    API(bool, il2cpp_method_is_instance, void*) \
    API(bool, il2cpp_method_is_generic, void*) \
    API(void*, il2cpp_field_get_type, void*) \
    API(uint32_t, il2cpp_field_get_flags, void*) \
    API(char*, il2cpp_type_get_name, void*) \
    API(void, il2cpp_free, void*) \
    API(void*, il2cpp_class_get_field_from_name, void*, const char*) \
    API(size_t, il2cpp_field_get_offset, void*) \
    API(void*, il2cpp_class_get_type, void*) \
    API(void*, il2cpp_type_get_object, void*) \
    API(void*, il2cpp_object_new, void*) \
    API(void*, il2cpp_array_new, void*, uintptr_t) \
    API(void*, il2cpp_runtime_invoke, void*, void*, void**, void**) \
    API(void, il2cpp_gchandle_free, void*) \
    API(void*, il2cpp_gchandle_new, void*, bool)   /* pointer sized since Unity 2023 */ \
    API(void*, il2cpp_string_new, const char*) \
    API(void*, il2cpp_object_get_class, void*) \
    API(void*, il2cpp_class_from_type, void*)

    IL2CPP_APIS
#undef API

    bool LoadApi()
    {
        HMODULE game = GetModuleHandleA("GameAssembly.dll");
        bool ok = game != nullptr;
#define API(ret, name, ...) \
        if (game && !(*reinterpret_cast<FARPROC*>(&name) = GetProcAddress(game, #name))) \
        { Log("[-] IL2CPP export missing: " #name); ok = false; }
        IL2CPP_APIS
#undef API
        return ok;
    }

    void* FindClass(const char* ns, const char* name)
    {
        size_t count = 0;
        void** assemblies = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &count);
        for (size_t i = 0; i < count; ++i)
            if (void* klass = il2cpp_class_from_name(il2cpp_assembly_get_image(assemblies[i]), ns, name))
                return klass;
        Log("[-] Class not found: %s.%s", ns, name);
        return nullptr;
    }

    #include "Runtime/Contracts.inl"

    // Matches name, parameter count and, for overloads, the comma separated parameter types.
    void* FindMethod(void* klass, const char* name, uint32_t argc, const char* types = nullptr, bool quiet = false)
    {
        void* iter = nullptr;
        while (klass)
        {
            void* method = il2cpp_class_get_methods(klass, &iter);
            if (!method)
                break;
            if (strcmp(il2cpp_method_get_name(method), name) || il2cpp_method_get_param_count(method) != argc)
                continue;
            if (!types)
                return method;
            std::string signature;
            for (uint32_t i = 0; i < argc; ++i)
            {
                char* type = il2cpp_type_get_name(il2cpp_method_get_param(method, i));
                signature += (i ? "," : "") + std::string(type ? type : "");
                il2cpp_free(type);
            }
            if (signature == types)
                return method;
        }
        if(!quiet) Log("[-] Method not found: %s(%s)", name, types ? types : "");
        return nullptr;
    }

    int FieldOffset(void* klass, const char* name)
    {
        void* field = klass ? il2cpp_class_get_field_from_name(klass, name) : nullptr;
        if (!field)
        {
            Log("[-] Field not found: %s", name);
            return -1;
        }
        return static_cast<int>(il2cpp_field_get_offset(field));
    }

    // False when the managed call threw.
    bool Invoke(void* method, void* self, void** args, void** result = nullptr)
    {
        void* exception = nullptr;
        void* value = il2cpp_runtime_invoke(method, self, args, &exception);
        if (result)
            *result = value;
        return !exception;
    }

    template <typename T>
    T& At(void* object, int offset) { return *reinterpret_cast<T*>(static_cast<char*>(object) + offset); }

