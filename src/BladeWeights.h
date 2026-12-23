#pragma once
#include "model.h"
#include <cmath>
#include <cstdint>
#include <cstring>

namespace BladeWeights
{
    struct Record
    {
        uint32_t count = 0;
        float hub = 0, radius = 0;
        std::vector<float> uv, frames;
    };

    inline uint32_t Hash(const void* ptr, size_t n, uint32_t h = 2166136261u)
    {
        auto bytes = static_cast<const unsigned char*>(ptr);
        for (size_t i = 0; i < n; ++i) h = (h ^ bytes[i])*16777619u;
        return h;
    }

    inline uint32_t Key(const Piece& p)
    {
        static_assert(sizeof(int)==4 && sizeof(float)==4);
        return Hash(p.triangles.data(), p.triangles.size()*4,
                    Hash(p.positions.data(), p.positions.size()*4));
    }

    inline bool Decode(const std::vector<char>& data, const Piece& p, Record& result)
    {
        const size_t n = p.positions.size()/3;
        if (!n || data.size()<28+8*n || memcmp(data.data(),"MLB2",4)) return false;
        uint32_t header[4];
        memcpy(header,data.data()+4,sizeof header);
        if (header[0]!=Hash(data.data()+8,data.size()-8) || header[1]!=Key(p) ||
            header[2]!=n || header[3]<3 || header[3]>=50) return false;
        Record out;
        out.count=header[3];
        if(data.size()!=28+8*n+36*out.count) return false;
        out.frames.resize(9*out.count);
        memcpy(out.frames.data(),data.data()+28+8*n,36*out.count);
        for(float x:out.frames) if(!std::isfinite(x)) return false;
        memcpy(&out.hub,data.data()+20,4);
        memcpy(&out.radius,data.data()+24,4);
        if (!(out.hub>0 && out.radius>out.hub && std::isfinite(out.radius))) return false;
        out.uv.resize(n*2);
        memcpy(out.uv.data(),data.data()+28,n*8);
        for (float val:out.uv) if (!(val>=0 && val<=1)) return false;
        result=std::move(out);
        return true;
    }

    inline bool ReadLocal(const std::string& dir, const Piece& p, Record& result)
    {
        FILE* file=OpenModelFile(dir+"rotor.mlb");
        if(!file)return false;
        uint32_t header[5]={};
        bool valid=fread(header,1,20,file)==20;
        if(!valid || header[2]!=BladeWeights::Key(p) || header[4]>=50)
        {
            fclose(file);
            return false;
        }
        const size_t size=28+8*(p.positions.size()/3)+36*header[4];
        std::vector<char> bytes(size);
        memcpy(bytes.data(),header,20);
        valid=fread(bytes.data()+20,1,size-20,file)==size-20 && fgetc(file)==EOF && !ferror(file);
        fclose(file);
        return valid && Decode(bytes,p,result);
    }

    // Bring a single submesh into the direct rotor's coordinates before attaching it.
    inline bool Bake(Piece& p, const Transform3& t, const FanDef& fan, const Record& rec)
    {
        for (float scale:t.scale) if (!(scale>0 && std::isfinite(scale))) return false;
        float high=0;
        for (size_t i=0;i<p.positions.size();i+=3)
        {
            float v[3];
            Place(t,&p.positions[i],v);
            for (int j=0;j<3;++j) p.positions[i+j]=v[j]-fan.position[j];
            high=(std::max)(high,std::hypot(p.positions[i],p.positions[i+1]));
        }
        if (!(std::abs(high-rec.radius)<rec.radius*.025f)) return false;
        Transform3 rot=t;
        for (int j=0;j<3;++j) {rot.position[j]=0;rot.scale[j]=1;}
        auto rotate=[&](std::vector<float>& values,size_t stride)
        {
            for (size_t i=0;i<values.size();i+=stride)
            {
                float v[3];
                float dir[3];
                for(int j=0;j<3;++j) dir[j]=stride==3 ? values[i+j]/t.scale[j] : values[i+j]*t.scale[j];
                Place(rot,dir,v);
                float len=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
                if (len>0) for(float& x:v) x/=len;
                memcpy(values.data()+i,v,sizeof v);
            }
        };
        rotate(p.normals,3);
        rotate(p.tangents,4);
        return true;
    }
}
