#pragma once
#include <deque>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

// Storage is append-only. A manifest can map several shop IDs to one model.
// Views in the index point into the deque, never into a managed string.
template<class Assets>
class PartCatalog {
public:
    struct Entry { std::wstring partId; Assets* assets; };
    PartCatalog()=default;
    PartCatalog(const PartCatalog&)=delete;
    PartCatalog& operator=(const PartCatalog&)=delete;

    bool add(std::wstring id,const std::string& dir,Assets*& group){
        if(id.empty() || index.find(id)!=index.end())return false;
        if(!group){
            folders.emplace_back();
            group=&folders.back();
            group->dir=dir;
        }
        entries.push_back({std::move(id),group});
        auto& entry=entries.back();
        index.emplace(entry.partId,&entry);
        return true;
    }
    const Entry* find(std::wstring_view id)const{
        auto it=index.find(id);
        return it==index.end()?nullptr:it->second;
    }
    const auto& all() const { return entries; }
    size_t size()const{return index.size();}
    size_t groups()const{return folders.size();}
private:
    std::deque<Assets> folders;
    std::deque<Entry> entries;
    std::unordered_map<std::wstring_view,const Entry*> index;
};
