#pragma once
#include <string>
#include <unordered_map>
#include <vector>

// Small immutable material textures often repeat across separate models.
// Full byte equality avoids hash-only matches. Never share across color spaces.
class TextureCache {
    static constexpr size_t maxBytes=2*1024*1024, maxEntries=1024, maxFile=32*1024;
    std::unordered_map<std::string,void*> known;
    size_t bytes=0;
public:
    size_t hits=0,creates=0,failures=0;
    template<class Factory>
    void* load(const std::vector<char>& png,bool linear,Factory create){
        auto build=[&](){
            void* value=create(png,linear);
            if(value)++creates;
            else ++failures;
            return value;
        };
        if(png.empty() || png.size()>maxFile){
            return build();
        }
        std::string key(png.data(),png.size());
        key.push_back(linear?'L':'S');
        auto it=known.find(key);
        if(it!=known.end()){++hits;return it->second;}
        void* result=build();
        if(result && known.size()<maxEntries && bytes+key.size()<=maxBytes){
            const auto length=key.size();
            if(known.emplace(std::move(key),result).second)bytes+=length;
        }
        return result;
    }
    size_t keyBytes()const{return bytes;}
    size_t size()const{return known.size();}
};
