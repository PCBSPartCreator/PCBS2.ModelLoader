#pragma once
#include <unordered_map>
#include <cstddef>

// A scene object may be referenced by several lamps or rotors. Hold one handle
// until no active consumer marks it. Never call IL2CPP from a static destructor.
class SceneRoots
{
    struct Entry { void* handle; bool used; };
    std::unordered_map<void*, Entry> entries;
public:
    template<class Acquire> void* keep(void* object,Acquire acquire)
    {
        if(!object)return nullptr;
        auto pair=entries.try_emplace(object,Entry{nullptr,true});
        if(pair.second)
        {
            pair.first->second.handle=acquire(object);
            if(!pair.first->second.handle){entries.erase(pair.first);return nullptr;}
        }
        pair.first->second.used=true;
        return object;
    }
    template<class Free> void discard(void* object,Free release)
    {
        auto it=entries.find(object);
        if(it==entries.end())return;
        release(it->second.handle);
        entries.erase(it);
    }
    void begin(){for(auto& it:entries)it.second.used=false;}
    void mark(void* object)
    {
        auto it=entries.find(object);
        if(it!=entries.end())it->second.used=true;
    }
    template<class Free> size_t sweep(Free release)
    {
        size_t count=0;
        for(auto it=entries.begin();it!=entries.end();)
        {
            if(it->second.used){++it;continue;}
            release(it->second.handle);
            it=entries.erase(it);
            ++count;
        }
        return count;
    }
    size_t size()const{return entries.size();}
};
