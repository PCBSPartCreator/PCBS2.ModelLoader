    void TrySwap(const PartEntry& entry,void* desc,void* gameObject)
    {
        auto& model=*entry.assets;
        if (!gameObject || model.failed)
            return;
        try
        {
            if (model.pieces.empty())
            {
                model.failed = true;    // stays set only if loading throws
                BuildAssets(model,entry.partId);
                model.failed = false;
            }
            auto light=At<void*>(desc,f_lighting);
            std::wstring lighting=light?std::wstring(&At<wchar_t>(light,0x14),At<int>(light,0x10)):L"";
            static void* const psu=FindClass("","PartDescPSU");
            Swap(entry,gameObject,lighting,psu && il2cpp_object_get_class(desc)==psu);
        }
        catch (const std::exception& e)
        {
            Log("[-] %s, keeping the base model", e.what());
        }
    }

    void SafeSwap(const PartEntry& model,void* desc, void* gameObject, const char* where)
    {
        __try
        {
            Trace("[*] %ls instantiated via %s", model.partId.c_str(), where);
            TrySwap(model,desc,gameObject);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Log("[-] Crash during swap (0x%08X), keeping what the game built", GetExceptionCode());
        }
    }

