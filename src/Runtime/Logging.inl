
    std::string g_gameDir;
    Config g_config;
    std::atomic<bool> g_active{false};

    void Log(const char* format, ...)
    {
        char line[512];
        va_list args;
        va_start(args, format);
        _vsnprintf_s(line, _TRUNCATE, format, args);
        va_end(args);

        // Stays open for the session and can still be read or copied meanwhile. Flushed so a crash loses nothing.
        static FILE* f = nullptr;
        if (f || (f = _wfsopen(g_config.logPath.c_str(), L"a", _SH_DENYNO)) != nullptr)
        {
            fprintf(f, "%s\n", line);
            fflush(f);
        }
    }

    template<typename... Args> void Trace(const char* fmt,Args... args)
    {
        if(g_config.verbose)Log(fmt,args...);
    }
