#pragma once
#include "model.h"
#include <algorithm>
#include <cmath>

namespace FanSurface {
enum class Kind { Plastic, Metal, Transparent, Emissive, Cutout, Textured };
struct Profile {
    Kind kind = Kind::Textured;
    bool normal=false, mask=false, emissionMap=false;
};
inline Profile Classify(const MaterialDef& m,bool lit){
    Profile profile;
    profile.normal=!m.normal.empty();
    profile.mask=!m.mask.empty() && (m.metallic<0 || m.smoothness<0);
    profile.emissionMap=lit && !m.emissive.empty();
    if(m.tint[3]<.95f) profile.kind=Kind::Transparent;
    else if(m.alphaCutoff>0) profile.kind=Kind::Cutout;
    else if(lit) profile.kind=Kind::Emissive;
    else if(m.metallic>=.5f) profile.kind=Kind::Metal;
    else if(m.metallic>=0 || m.matteMask) profile.kind=Kind::Plastic;
    return profile;
}
inline bool HasLighting(const Model& model){
    return model.hasLedColour || std::any_of(model.renderers.begin(),model.renderers.end(),[](const RendererDef& part){
        return std::any_of(part.materials.begin(),part.materials.end(),[](const MaterialDef& m){
            return !m.emissive.empty() || m.emissiveColor[0]>0 || m.emissiveColor[1]>0 || m.emissiveColor[2]>0;
        });
    });
}
inline const char* Name(Kind k){
    switch(k){
        case Kind::Metal:return "metal";
        case Kind::Plastic:return "plastic";
        case Kind::Transparent:return "transparent";
        case Kind::Emissive:return "emissive";
        case Kind::Cutout:return "cutout";
        default:return "textured";
    }
}
inline bool CompatibleRole(const void* candidate,const void* wanted,const void* opposite){
    return !opposite || candidate!=opposite || candidate==wanted;
}
inline int Rank(const Profile& p,const std::wstring& words,bool sameRole){
    auto has=[&](const wchar_t* word){return words.find(word)!=std::wstring::npos;};
    if(has(L"_SURFACE_TYPE_TRANSPARENT ") || has(L"_REFRACTION_") ||
       has(L"_MATERIAL_FEATURE_") || has(L"_MAPPING_") || has(L"_DETAIL") || has(L"_ALPHATEST_ON "))return -1;
    const bool lit=has(L"_EMISSIVE_COLOR_MAP ");
    if(p.emissionMap && !lit)return -1;
    int score=10+(sameRole?4:0);
    if(lit && p.kind!=Kind::Emissive)score-=6;
    if(has(L"_MASKMAP "))score+=p.mask?12:1;
    if(has(L"_NORMALMAP "))score+=p.normal?10:-1;
    return score;
}
}
