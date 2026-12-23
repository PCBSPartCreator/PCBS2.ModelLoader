#pragma once
#include <cstddef>

// Hold one Unity snapshot across ticks. Never replace an unfinished snapshot.
struct MeshBatch
{
    void* filters=nullptr;
    void* handle=nullptr;
    size_t cursor=0,count=0;
    template<class Retain> bool start(void* array,size_t length,Retain retain)
    {
        if(handle || !array || !length)return false;
        handle=retain(array);
        if(!handle)return false;
        filters=array;
        cursor=0;
        count=length;
        return true;
    }
    template<class Release> void clear(Release release)
    {
        void* old=handle;
        filters=handle=nullptr;
        cursor=count=0;
        if(old)release(old);
    }
    template<class Visit,class Release> void tick(Visit visit,Release release)
    {
        if(!handle)return;
        // At most 16 ticks for unusually large scenes.
        const size_t budget=count>4096 ? 1+(count-1)/16 : 256;
        for(size_t i=0;i<budget && cursor<count;++i)visit(filters,cursor++);
        if(cursor==count)clear(release);
    }
};
