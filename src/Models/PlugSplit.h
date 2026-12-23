#pragma once
#include "model.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <vector>

// Many supplies split the 24-pin board socket into one of 18 and one of 10 pins. The game's plug is one mesh of
// separate parts: a housing, its latch and 20 pin sleeves. Shorter plugs are made of the same parts.
namespace PlugSplit
{
    constexpr float Pitch = .0211f;     // between two columns, in plug space

    // The plug with this many columns instead of ten, centred along its long axis. Empty for any other mesh.
    inline Piece Shorten(const Piece& body, int columns)
    {
        struct Part { float low[3]={1e9f,1e9f,1e9f}, high[3]={-1e9f,-1e9f,-1e9f}; int column=-1; };
        const size_t count=body.positions.size()/3;
        std::vector<int> parent(count), weld(count);
        std::iota(parent.begin(),parent.end(),0);
        std::map<std::array<long,3>,int> places;
        for (size_t i=0;i<count;++i)
        {
            std::array<long,3> key;
            for (int k=0;k<3;++k) key[k]=std::lround(body.positions[i*3+k]*1000);
            weld[i]=places.emplace(key,int(i)).first->second;
        }
        auto rootOf=[&](int i) { while (parent[i]!=i) i=parent[i]=parent[parent[i]]; return i; };
        for (size_t t=0;t+2<body.triangles.size();t+=3)
            for (int k=1;k<3;++k) parent[rootOf(weld[body.triangles[t+k]])]=rootOf(weld[body.triangles[t]]);
        std::map<int,Part> parts;
        for (int index : body.triangles)
        {
            auto& part=parts[rootOf(weld[index])];
            for (int k=0;k<3;++k)
            {
                part.low[k]=(std::min)(part.low[k],body.positions[size_t(index)*3+k]);
                part.high[k]=(std::max)(part.high[k],body.positions[size_t(index)*3+k]);
            }
        }
        int axis=0, box=-1;
        float length=0;
        for (const auto& [root,part] : parts)
            for (int k=0;k<3;++k)
                if (part.high[k]-part.low[k]>length) { length=part.high[k]-part.low[k]; axis=k; box=root; }
        std::vector<std::pair<float,int>> pins;
        auto centre=[&](const Part& p) { return (p.low[axis]+p.high[axis])/2; };
        for (const auto& [root,part] : parts)
            if (root!=box && part.high[axis]-part.low[axis]<length*.1f) pins.push_back({centre(part),root});
        if (pins.size()!=20 || parts.size()!=22 || columns<1 || columns>10) return {};
        std::sort(pins.begin(),pins.end());
        const float pitch=(pins.back().first-pins.front().first)/9;
        for (size_t i=0;i<pins.size();++i) parts[pins[i].second].column=int(i/2);
        const float shorter=(length-(10-columns)*pitch)/length, middle=centre(parts[box]);

        Piece out;
        std::vector<int> moved(count,-1);
        for (size_t t=0;t+2<body.triangles.size();t+=3)
        {
            const int root=rootOf(weld[body.triangles[t]]);
            const Part& part=parts[root];
            if (part.column>=columns) continue;
            for (int k=0;k<3;++k)
            {
                const size_t from=size_t(body.triangles[t+k]);
                if (moved[from]<0)
                {
                    moved[from]=int(out.positions.size()/3);
                    float p[3]={body.positions[from*3],body.positions[from*3+1],body.positions[from*3+2]};
                    if (root==box) p[axis]=(p[axis]-middle)*shorter;
                    else p[axis]+=(part.column<0 ? 0 : (part.column-(columns-1)*.5f)*pitch)-centre(part);
                    out.positions.insert(out.positions.end(),p,p+3);
                    if (body.normals.size()==count*3) out.normals.insert(out.normals.end(),&body.normals[from*3],&body.normals[from*3]+3);
                    if (body.uvs.size()==count*2) out.uvs.insert(out.uvs.end(),&body.uvs[from*2],&body.uvs[from*2]+2);
                }
                out.triangles.push_back(moved[from]);
            }
        }
        return out;
    }

    // How far a cable runs straight out of a plug, in metres, at most "limit". The game's 1 cm lets the bend push the far wires
    // back into their housing. Half the way to the next cable point keeps short cables from looping.
    inline float Lead(float current, float distance, float limit)
    {
        return (std::max)(current,(std::min)(limit,distance*.5f));
    }

    // The rotation between two others, along the shorter way.
    inline void Blend(const float* from, const float* to, float part, float* out)
    {
        float dot=0, length=0;
        for (int k=0;k<4;++k) dot+=from[k]*to[k];
        for (int k=0;k<4;++k) { out[k]=from[k]*(1-part)+to[k]*(dot<0 ? -part : part); length+=out[k]*out[k]; }
        for (int k=0;k<4;++k) out[k]/=std::sqrt(length);
    }

    using Turn=std::array<float,4>;

    using Point=std::array<float,3>;

    inline Point Ahead(const Turn& q)
    {
        return {2*(q[0]*q[2]+q[1]*q[3]),2*(q[1]*q[2]-q[0]*q[3]),1-2*(q[0]*q[0]+q[1]*q[1])};
    }

    // "from" bent the shortest way until it points along "way". False if the cable turns back on itself.
    inline bool Carry(const Turn& from, const Point& way, Turn& out)
    {
        const Point a=Ahead(from);
        const float size=std::hypot(way[0],way[1],way[2]);
        const float w=1+(a[0]*way[0]+a[1]*way[1]+a[2]*way[2])/size;
        if (!(w>.01f)) return false;
        const float length=std::sqrt(2*w), cross=length*size;
        const float bend[4]={(a[1]*way[2]-a[2]*way[1])/cross,(a[2]*way[0]-a[0]*way[2])/cross,(a[0]*way[1]-a[1]*way[0])/cross,w/length};
        Multiply(bend,from.data(),out.data());
        const float unit=std::hypot(std::hypot(out[0],out[1]),out[2],out[3]);    // or rounding grows from step to step
        for (float& part : out) part/=unit;
        return true;
    }

    // How far "to" is rolled around its own direction against "from", -pi to pi.
    inline float Roll(const Turn& from, const Turn& to)
    {
        float turn[4];
        Relative(from.data(),to.data(),turn);
        return 2*(turn[3]<0 ? std::atan2(-turn[2],-turn[3]) : std::atan2(turn[2],turn[3]));
    }

    // The game's cables turn back sharply at the points they are led over and roll over where they run along their
    // own "up". This draws one soft line through the same steps: straight out of both plugs, evenly spaced, with the
    // twist between the plugs spread over the whole length. Both end steps stay as they are.
    inline bool Soften(std::vector<Point>& at, std::vector<Turn>& turns)
    {
        const size_t count=at.size();
        if (count<8 || turns.size()!=count) return false;
        const auto between=[](const Point& a, const Point& b, float part) { Point p; for (int k=0;k<3;++k) p[k]=a[k]+(b[k]-a[k])*part; return p; };
        const auto gap=[](const Point& a, const Point& b) { return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]); };
        const auto relax=[&](int rounds, size_t keep)
        {
            for (std::vector<Point> old;rounds-->0;)
            {
                old=at;
                for (size_t i=keep;i+keep<count;++i) at[i]=between(old[i],between(old[i-1],old[i+1],.5f),.5f);
            }
        };
        const auto space=[&]
        {
            std::vector<float> way(count);
            for (size_t i=1;i<count;++i) way[i]=way[i-1]+gap(at[i-1],at[i]);
            const std::vector<Point> old=at;
            for (size_t i=1,from=0;i+1<count;++i)
            {
                const float to=way.back()*float(i)/float(count-1);
                while (from+2<count && way[from+1]<to) ++from;
                at[i]=between(old[from],old[from+1],(to-way[from])/(std::max)(way[from+1]-way[from],1e-6f));
            }
            return way.back()/float(count-1);
        };
        const auto sharp=[&]
        {
            for (size_t i=1;i+1<count;++i)
                if (gap(at[i-1],at[i+1])<.94f*(gap(at[i-1],at[i])+gap(at[i],at[i+1]))) return true;    // 40 degrees
            return false;
        };
        relax(40,1);
        float step=space();
        for (int round=0;round<20 && sharp();++round) { relax(20,1); step=space(); }
        if (!(step>1e-5f)) return false;
        const size_t lead=(std::min)(size_t(10),count/3);
        const Point first=at.front(), last=at.back(), out=Ahead(turns.front()), in=Ahead(turns.back());
        for (size_t i=1;i<lead;++i)
        {
            float part=float(i)/float(lead);
            part*=part*(3-2*part);
            Point start, end;
            for (int k=0;k<3;++k) start[k]=first[k]+out[k]*step*i, end[k]=last[k]-in[k]*step*i;
            at[i]=between(start,at[i],part);
            at[count-1-i]=between(end,at[count-1-i],part);
        }
        relax(6,2);
        for (int round=0;round<4 && sharp();++round) relax(6,2);

        std::vector<Turn> even=turns;
        for (size_t i=1;i<count;++i)
        {
            Point way=in;
            if (i+1<count) for (int k=0;k<3;++k) way[k]=at[i+1][k]-at[i-1][k];
            if (!Carry(even[i-1],way,even[i])) return false;
        }
        const float twist=Roll(even.back(),turns.back());
        for (size_t i=1;i+1<count;++i)
        {
            const float half=twist*float(i)/float(count-1)/2, roll[4]={0,0,std::sin(half),std::cos(half)};
            Multiply(even[i].data(),roll,turns[i].data());
        }
        return true;
    }

    // Spreads the 24 wires: 16 to the 18-pin plug around the origin, the 8 nearest ones to the 10-pin plug at "tail",
    // turned by "angle". The points are x, y pairs in plug space and keep their row.
    // The game turns the start of a cable half around its y axis, so a wire comes out at the mirrored x.
    inline void Spread(std::vector<std::array<float,2>>& pins, const float* tail, float angle)
    {
        const float end[2]={-tail[0],tail[1]}, side=end[0]<0 ? -1.f : 1.f;
        angle=-angle;
        std::vector<size_t> order(pins.size());
        std::iota(order.begin(),order.end(),size_t(0));
        std::sort(order.begin(),order.end(),[&](size_t a,size_t b){ return pins[a][0]*side<pins[b][0]*side; });
        for (size_t i=0;i<order.size();++i)
        {
            auto& pin=pins[order[i]];
            const int column=int(i/2);
            if (column<8) { pin[0]=(column-4)*Pitch*side; continue; }
            const float x=(column-8-2)*Pitch*side, y=pin[1], c=std::cos(angle), s=std::sin(angle);
            pin={end[0]+x*c-y*s, end[1]+x*s+y*c};
        }
    }
}
