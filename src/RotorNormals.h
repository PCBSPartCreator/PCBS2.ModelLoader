#pragma once
#include "BladeWeights.h"

namespace RotorNormals
{
    struct V
    {
        float x,y,z;
        V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
        V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
        V operator*(float s)const{return {x*s,y*s,z*s};}
        float dot(V b)const{return x*b.x+y*b.y+z*b.z;}
        V cross(V b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
        float length()const{return std::sqrt(dot(*this));}
        V unit()const{float d=length();return d>1e-8f?(*this)*(1/d):V{};}
    };

    inline V read(const float* p){return {p[0],p[1],p[2]};}
    inline void write(float* p,V v){p[0]=v.x;p[1]=v.y;p[2]=v.z;}

    // Area-weighted cosine of face and averaged vertex normals, in mesh space.
    inline double Agreement(const Piece& p,const std::vector<float>& normals)
    {
        double area=0,sum=0;
        for(size_t i=0;i+2<p.triangles.size();i+=3)
        {
            auto pos=[&](int k){return read(&p.positions[3*p.triangles[i+k]]);};
            auto norm=[&](int k){return read(&normals[3*p.triangles[i+k]]);};
            V face=(pos(1)-pos(0)).cross(pos(2)-pos(0));
            area+=face.length();
            sum+=face.dot((norm(0)+norm(1)+norm(2)).unit());
        }
        return area>0?sum/area:0;
    }

    inline bool Repair(Piece& p,double& before,double& after)
    {
        if(p.normals.empty() || p.normals.size()!=p.positions.size()) return false;
        const auto key=BladeWeights::Key(p);
        if(key!=0x8276f501u && key!=0x916ba368u) return false;
        before=Agreement(p,p.normals);
        if(!(std::abs(before)<0.1)) return false;
        const float sign=key==0x8276f501u?1.f:-1.f;
        auto normals=p.normals;
        for(size_t i=0;i<normals.size();i+=3)
        {
            V n=read(&normals[i]);
            if(!(std::abs(n.length()-1)<0.01f)) return false;
            write(&normals[i],V{sign*n.z,sign*n.x,n.y}.unit());
        }
        after=Agreement(p,normals);
        if(!(after>0.98)) return false;
        // These exports have no normal map. Keep tangent handedness and
        // project the existing tangent onto the corrected surface plane.
        if(p.tangents.size()==normals.size()/3*4)
            for(size_t v=0;v<normals.size()/3;++v)
            {
                V n=read(&normals[3*v]),t=read(&p.tangents[4*v]);
                V projected=t-n*t.dot(n);
                if(projected.length()<1e-4f)
                    projected=n.cross(std::abs(n.x)<0.8f?V{1,0,0}:V{0,1,0});
                write(&p.tangents[4*v],projected.unit());
            }
        p.normals.swap(normals);
        return true;
    }
}
