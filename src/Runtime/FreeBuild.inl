namespace FreeBuild
{
    using ShowFn = void (*)(void*, void*, void*, bool, void*);
    ShowFn original = nullptr;
    void (*readStatic)(void*, void*) = nullptr;
    void* (*unbox)(void*) = nullptr;
    void *databaseField, *controller, *status, *inventory, *lookup, *createPart, *addItem, *update;
    int mode, itemId, allowed;
    bool busy = false, stopped = false;
    std::vector<std::string> candidates;

    bool InFreeBuild()
    {
        void* game = nullptr;
        return Invoke(controller, nullptr, nullptr, &game) && game && At<int>(game, mode) == 2;
    }

    std::wstring_view Id(void* object, int field)
    {
        void* text = object ? At<void*>(object, field) : nullptr;
        if (!text) return {};
        int length = At<int>(text, 0x10);
        if (length <= 0 || length > 1024) return {};
        return { &At<wchar_t>(text, 0x14), static_cast<size_t>(length) };
    }

    bool ReadInventory(void* list, std::unordered_set<std::wstring>& owned)
    {
        auto type = il2cpp_object_get_class(list);
        auto count = CheckedMethod(type,"get_Count","System.Int32","",false);
        auto item = CheckedMethod(type,"get_Item","PartInstance","System.Int32",false);
        void* boxed = nullptr;
        if (!count || !item || !Invoke(count,list,nullptr,&boxed) || !boxed) return false;
        auto size = static_cast<int*>(unbox(boxed));
        if (!size || *size <= 0 || *size > 100000) return false;
        int n = *size;
        for (int i=0; i<n; ++i)
        {
            void* args[] = { &i };
            void* part = nullptr;
            if (!Invoke(item,list,args,&part)) return false;
            if (!part) continue;
            auto id = Id(part,itemId);
            if (id.empty()) return false;
            owned.emplace(id);
        }
        return true;
    }

    enum class Result { None, OtherMode, Waiting, Incomplete, Checked };
    Result last = Result::None;
    void Report(Result result, const char* text)
    {
        if (result != last) Log("[FreeBuild] %s",text);
        last = result;
    }

    void Sync()
    {
        if (!InFreeBuild()) return Report(Result::OtherMode,"Skipped outside confirmed Free Build");
        void *player = nullptr, *list = nullptr, *db = nullptr;
        readStatic(databaseField,&db);
        if (!db || !Invoke(status,nullptr,nullptr,&player) || !player ||
            !Invoke(inventory,player,nullptr,&list) || !list)
            return Report(Result::Waiting,"Waiting for database and inventory");
        std::unordered_set<std::wstring> owned;
        if (!ReadInventory(list,owned))
        {
            Report(Result::Incomplete,"Inventory unavailable or incomplete, no changes");
            return;
        }
        int skipped = 0;
        std::vector<std::wstring> submitted;
        for (const auto& key : candidates)
        {
            std::wstring id(key.begin(),key.end());
            if (owned.count(id)) continue;
            void* text = il2cpp_string_new(key.c_str());
            void* args[] = {text};
            void* desc = nullptr;
            if (!text || !Invoke(lookup,db,args,&desc) || !desc ||
                Id(desc,f_id) != id || !At<bool>(desc,allowed)) { ++skipped; continue; }

            int automatic = 0;
            void* make[] = {text, &automatic, nullptr};
            void* part = nullptr;
            if (!Invoke(createPart,nullptr,make,&part) || !part || Id(part,itemId) != id)
            { ++skipped; continue; }
            bool achievements = false, markNew = false, excludeBespoke = true, defer = true;
            void* add[] = {part,&achievements,&markNew,&excludeBespoke,&defer};
            if (!InFreeBuild() || !Invoke(addItem,player,add))
            {
                stopped = true;
                Log("[FreeBuild] Stopped while adding %s",key.c_str());
                break;
            }
            owned.insert(id);
            submitted.push_back(id);
        }
        if (submitted.empty())
        {
            if (last != Result::Checked)
                Log("[FreeBuild] checked=%zu submitted=0 skipped=%d",candidates.size(),skipped);
            last = Result::Checked;
            return;
        }

        last = Result::None;
        if (!InFreeBuild() || !Invoke(update,player,nullptr))
        {
            stopped = true;
            Log("[FreeBuild] Refresh failed after %zu submissions, sync stopped",submitted.size());
            return;
        }
        void* refreshed = nullptr;
        std::unordered_set<std::wstring> after;
        if (!Invoke(inventory,player,nullptr,&refreshed) || !refreshed || !ReadInventory(refreshed,after))
        {
            stopped = true;
            Log("[FreeBuild] Could not verify %zu submissions, sync stopped",submitted.size());
            return;
        }
        size_t confirmed = 0;
        for (const auto& id : submitted)
        {
            bool found = after.count(id) != 0;
            if (found) ++confirmed;
            Log("[FreeBuild] %s %ls",found ? "Added" : "Unconfirmed",id.c_str());
        }
        if (confirmed != submitted.size()) stopped = true;
        Log("[FreeBuild] checked=%zu submitted=%zu confirmed=%zu skipped=%d stopped=%d",
            candidates.size(),submitted.size(),confirmed,skipped,int(stopped));
    }

    void TrySync()
    {
        try { Sync(); }
        catch (...) { stopped = true; Log("[FreeBuild] Inventory sync stopped"); }
    }

    void Show(void* self, void* pc, void* slot, bool initial, void* method)
    {
        if (g_active && !initial && !slot && !busy && !stopped)
        {
            busy = true;
            __try { TrySync(); }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                stopped = true;
                Log("[FreeBuild] Inventory sync disabled after a native exception");
            }
            busy = false;
        }
        original(self,pc,slot,initial,method);
    }

    // Parts a mod brings itself: their data file lies beside the model. A model for one of the game's own parts has none.
    void FindCandidates()
    {
        for (const auto& entry : g_catalog.all())
        {
            const auto& id = entry.partId;
            if (id.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != std::wstring::npos) continue;
            auto xml = std::filesystem::u8path(entry.assets->dir).parent_path().parent_path() / (id+L".xml");
            std::error_code ec;
            if (std::filesystem::is_regular_file(xml,ec)) candidates.emplace_back(id.begin(),id.end());
        }
    }

    bool Bind(const XplApi& api, void* db)
    {
        HMODULE game = GetModuleHandleA("GameAssembly.dll");
        if (!game) return false;
        readStatic = reinterpret_cast<decltype(readStatic)>(GetProcAddress(game,"il2cpp_field_static_get_value"));
        unbox = reinterpret_cast<decltype(unbox)>(GetProcAddress(game,"il2cpp_object_unbox"));
        if (!readStatic || !unbox) return false;
        void* control = FindClass("","GameController");
        void* career = FindClass("","CareerStatus");
        void* instance = FindClass("","PartInstance");
        void* gameMode = FindClass("","GameMode");
        if (!gameMode || !control || !career || !instance) return false;
        auto constant = il2cpp_class_get_field_from_name(gameMode,"FREEBUILD");
        if (!constant || (il2cpp_field_get_flags(constant) & 0x50) != 0x50 ||
            RuntimeType(il2cpp_field_get_type(constant)) != "GameMode") return false;
        int value = -1;
        readStatic(constant,&value);
        if (value != 2) return false;
        databaseField = il2cpp_class_get_field_from_name(db,"s_instance");
        if (!databaseField || !(il2cpp_field_get_flags(databaseField)&0x10) ||
            RuntimeType(il2cpp_field_get_type(databaseField)) != "PartsDatabase") return false;
        mode = CheckedField(control,"m_gameMode","GameMode");
        allowed = CheckedField(FindClass("","PartDesc"),"m_inFreebuildInventory","System.Boolean");
        itemId = CheckedField(instance,"m_partId","System.String");
        controller = CheckedMethod(control,"Get","GameController","",true);
        status = CheckedMethod(career,"Get","CareerStatus","",true);
        inventory = CheckedMethod(career,"GetInventory","System.Collections.Generic.List<PartInstance>","",false);
        lookup = CheckedMethod(db,"GetPartFromID","PartDesc","System.String",false);
        createPart = CheckedMethod(instance,"NewPartInstance","PartInstance","System.String,System.Int32,System.Random",true);
        addItem = CheckedMethod(career,"AddItemToInventory","System.Void",
            "PartInstance,System.Boolean,System.Boolean,System.Boolean,System.Boolean",false);
        update = CheckedMethod(career,"UpdateInventory","System.Void","",false);
        auto show = HookTarget(FindClass("","Inventory"),"ShowInventory","System.Void","Case,PeripheralSlot,System.Boolean");
        if (!show || mode < 0 || allowed < 0 || itemId < 0 || !controller || !status ||
            !inventory || !lookup || !createPart || !addItem || !update) return false;
        FindCandidates();
        if (candidates.empty()) return false;
        Log("[FreeBuild] %zu installed IDs eligible for inventory checks",candidates.size());
        return api.CreateHook(*static_cast<void**>(show),reinterpret_cast<void*>(Show),reinterpret_cast<void**>(&original));
    }

    bool TryBind(const XplApi& api, void* db)
    {
        try { return Bind(api,db); }
        catch (...) { return false; }
    }

    bool Install(const XplApi& api, void* db)
    {
        __try { return TryBind(api,db); }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
}
