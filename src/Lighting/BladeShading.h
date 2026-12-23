#pragma once
#include "RotorNormals.h"
#include "Lighting/MaterialProfile.h"
#include <string_view>

namespace FanLight {
// Match complete final tokens, never FanShroud, CaseScrew, Fan_LED etc.
inline int RoleScore(std::wstring_view name,std::wstring_view token) {
    if(name.size()<token.size())return 0;
    const size_t start=name.size()-token.size();
    if(start && std::wstring_view(L"_-. /").find(name[start-1])==std::wstring_view::npos)return 0;
    auto fold=[](wchar_t c){return c>=L'A' && c<=L'Z'?c+32:int(c);};
    for(size_t i=0;i<token.size();++i)if(fold(name[start+i])!=fold(token[i]))return 0;
    return start?1:2;
}
struct Source {
    int score=0;
    void* renderer=nullptr;
    void consider(void* candidate,int rank){
        if(rank>score){score=rank;renderer=candidate;}
        else if(rank==score && renderer!=candidate)renderer=nullptr;
    }
};
inline bool WhiteMatte(const MaterialDef& m,bool lit){
    const float lo=(std::min)({m.tint[0],m.tint[1],m.tint[2]});
    const float hi=(std::max)({m.tint[0],m.tint[1],m.tint[2]});
    return !lit && m.tint[3]>=.999f && lo>=.90f && hi<=1 && hi-lo<=.035f &&
        m.alphaCutoff<=0 && m.emissive.empty() && m.normal.empty() && m.baseColor.empty() &&
        m.emissiveColor[0]==0 && m.emissiveColor[1]==0 && m.emissiveColor[2]==0 &&
        (m.matteMask || (m.metallic==0 && m.smoothness==0));
}
inline float smooth(float x){
    x=(std::max)(0.f,(std::min)(1.f,x));
    return x*x*(3-2*x);
}
// Input is a copy in the native rotor's Z-axis space. Only shade blade faces.
// Keep rim walls, the motor, UV streams and the tangent's handedness intact.
inline size_t Soften(Piece& p,const BladeWeights::Record& r,int percent){
    using namespace RotorNormals;
    if(percent<1 || percent>60 || !(r.radius>r.hub && r.hub>0) ||
       p.positions.size()!=p.normals.size() || p.normals.size()%3 ||
       (!p.tangents.empty() && p.tangents.size()!=p.normals.size()/3*4))return 0;
    size_t count=0;
    for(size_t i=0;i<p.positions.size()/3;++i){
        V pos=read(&p.positions[i*3]), n=read(&p.normals[i*3]);
        if(!(std::abs(n.length()-1.f)<.01f))continue;
        float radial=std::hypot(pos.x,pos.y);
        float span=r.radius-r.hub;
        float weight=percent*.01f*smooth((radial-r.hub)/(.10f*span))*
            smooth((r.radius-radial)/(.035f*span))*smooth((std::abs(n.z)-.20f)/.30f);
        if(!(weight>.0001f) || std::abs(n.z)>.9999f)continue;
        V axis{0,0,n.z>0?1.f:-1.f};
        V out=(n*(1-weight)+axis*weight).unit();
        if(!p.tangents.empty()){
            V t=read(&p.tangents[i*4]);
            V projected=t-out*t.dot(out);
            if(!(projected.length()>1e-5f))continue;
            write(&p.tangents[i*4],projected.unit());
        }
        write(&p.normals[i*3],out);
        ++count;
    }
    return count;
}
}
