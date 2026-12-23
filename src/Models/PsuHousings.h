#pragma once
#include "model.h"
#include "Models/PsuLabels.h"
#include "Models/PsuManual.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <string>
#include <unordered_map>
#include <vector>

// Finds the cable sockets of a modular power supply in its geometry. PCBS1's helper points are often numbered,
// misplaced or missing; the socket housings always have the size of their pin count.
namespace PsuHousings
{
    struct Housing
    {
        int pins;
        float low[3], high[3];
        float row[2]={0,0};     // 5 pins only: from the centre to the middle of the pins
        bool rowKnown=false;
        float centre(int k) const { return (low[k]+high[k])/2; }
        bool upright() const { return high[1]-low[1] > high[0]-low[0]; }
        bool holds(const float* p) const
        {
            return p[0]>=low[0] && p[0]<=high[0] && p[1]>=low[1] && p[1]<=high[1];
        }
    };

    // Outer sizes of the housings in the PCBS1 models. 0 is anything else.
    inline int Pins(float width, float height)
    {
        const float a=(std::max)(width,height), b=(std::min)(width,height);
        if (b>=.026f && b<=.040f && a>=.098f && a<=.135f) return 5;
        if (b<.045f || b>.066f) return 0;
        if (a>=.062f && a<=.079f) return 6;
        if (a>=.082f && a<=.100f) return 8;
        if (a>=.101f && a<=.120f) return 10;
        if (a>=.180f && a<=.210f) return 18;
        if (a>=.235f && a<=.275f) return 24;
        return 0;
    }

    struct Pieces
    {
        std::vector<Housing> boxes;
        float bottom=1e9f, top=-1e9f;
    };

    // The bounds of every connected piece, apart from the fan.
    inline Pieces Split(const Model& model)
    {
        Pieces all;
        for (const auto& renderer : model.renderers)
        {
            if (renderer.fan>=0) continue;
            for (const auto& mesh : renderer.pieces)
            {
                const size_t count=mesh.positions.size()/3;
                std::vector<float> points(count*3);
                std::vector<int> parent(count), weld(count);
                std::iota(parent.begin(),parent.end(),0);
                std::unordered_map<uint64_t,int> places;
                places.reserve(count);
                for (size_t i=0;i<count;++i)
                {
                    float* p=&points[i*3];
                    Place(renderer.transform,&mesh.positions[i*3],p);
                    all.top=(std::max)(all.top,p[2]);
                    all.bottom=(std::min)(all.bottom,p[2]);
                    uint64_t key=0;
                    for (int k=0;k<3;++k) key=key<<21 | (uint64_t(std::llround(p[k]*10000.)+(1<<20)) & 0x1fffff);
                    weld[i]=places.emplace(key,int(i)).first->second;
                }
                auto rootOf=[&](int i) {
                    while (parent[i]!=i) i=parent[i]=parent[parent[i]];
                    return i;
                };
                for (size_t t=0;t+2<mesh.triangles.size();t+=3)
                    for (int k=1;k<3;++k)
                        parent[rootOf(weld[mesh.triangles[t+k]])]=rootOf(weld[mesh.triangles[t]]);
                std::unordered_map<int,Housing> boxes;
                for (int index : mesh.triangles)
                {
                    const float* p=&points[size_t(index)*3];
                    auto [box,fresh]=boxes.try_emplace(rootOf(weld[index]));
                    for (int k=0;k<3;++k)
                    {
                        auto& b=box->second;
                        b.low[k]=fresh ? p[k] : (std::min)(b.low[k],p[k]);
                        b.high[k]=fresh ? p[k] : (std::max)(b.high[k],p[k]);
                    }
                }
                for (auto& [root,box] : boxes)
                {
                    box.pins=Pins(box.high[0]-box.low[0],box.high[1]-box.low[1]);
                    all.boxes.push_back(box);
                }
            }
        }
        return all;
    }

    // From the lowest row up, each row from low to high x.
    inline void Sort(std::vector<Housing>& housings)
    {
        std::sort(housings.begin(),housings.end(),[](const Housing& a,const Housing& b){
            const long rowA=std::lround(a.centre(1)*50), rowB=std::lround(b.centre(1)*50);
            return rowA!=rowB ? rowA<rowB : a.centre(0)<b.centre(0);
        });
    }

    inline std::vector<Housing> Find(const Pieces& all)
    {
        std::vector<Housing> found;
        for (auto& box : all.boxes)
        {
            const float depth=box.high[2]-box.low[2];
            if (box.pins && depth>.016f && depth<.15f && box.high[2]>=all.top-.1f) found.push_back(box);
        }
        // Sockets end in one plane. Switches of the same size stand out of it.
        if (found.empty()) return found;
        std::vector<float> fronts;
        for (auto& h : found) fronts.push_back(h.high[2]);
        std::nth_element(fronts.begin(),fronts.begin()+fronts.size()/2,fronts.end());
        const float front=fronts[fronts.size()/2];
        std::vector<Housing> result;
        for (auto& h : found)
        {
            const float centre[3]={h.centre(0),h.centre(1),0};
            const bool inner=std::any_of(found.begin(),found.end(),[&](const Housing& other){
                return other.pins>h.pins && other.holds(centre);
            });
            if (!inner && std::abs(h.high[2]-front)<=.006f) result.push_back(h);
        }
        for (auto& h : result)
        {
            if (h.pins!=5) continue;
            float low[2]={1e9f,1e9f}, high[2]={-1e9f,-1e9f};
            for (auto& box : all.boxes)
            {
                const float centre[3]={box.centre(0),box.centre(1),0};
                if (box.high[0]-box.low[0]>.012f || box.high[1]-box.low[1]>.012f || !h.holds(centre)) continue;
                for (int k=0;k<2;++k) low[k]=(std::min)(low[k],centre[k]), high[k]=(std::max)(high[k],centre[k]);
            }
            const float length=(std::max)(high[0]-low[0],high[1]-low[1]);
            if (length<.078f || length>.095f) continue;
            for (int k=0;k<2;++k) h.row[k]=(low[k]+high[k])/2-h.centre(k);
            h.rowKnown=true;
        }
        Sort(result);
        return result;
    }

    // The mains inlet on the other side, with or without a flange.
    inline const Housing* Inlet(const Pieces& all)
    {
        const Housing* best=nullptr;        // the largest, as a big switch can pass too
        float area=0;
        for (auto& box : all.boxes)
        {
            const float w=box.high[0]-box.low[0], h=box.high[1]-box.low[1];
            const float wide=(std::max)(w,h), slim=(std::min)(w,h);
            if (slim<.100f || slim>.140f || wide<.140f || wide>.270f || box.high[2]-box.low[2]<.015f
                || box.low[2]>all.bottom+.045f || std::abs(box.centre(0))<.1f) continue;
            if (w*h>area) { area=w*h; best=&box; }
        }
        return best;
    }

    // Quarter turns of the plug, so that its latch meets the one of the housing: 0 is up (+y), then on towards -x.
    // The latch is the only thing beside a housing with walls facing along it. -1 is no socket at all.
    inline std::vector<int> Turns(const Model& model, const std::vector<Housing>& housings)
    {
        std::vector<std::array<float,2>> walls(housings.size(),{0,0});
        if (housings.empty()) return {};
        const float front=housings[0].high[2];
        for (const auto& renderer : model.renderers)
        {
            if (renderer.fan>=0) continue;
            for (const auto& mesh : renderer.pieces)
                for (size_t t=0;t+2<mesh.triangles.size();t+=3)
                {
                    float p[3][3], normal[3], c[3];
                    for (int k=0;k<3;++k) Place(renderer.transform,&mesh.positions[size_t(mesh.triangles[t+k])*3],p[k]);
                    for (int k=0;k<3;++k) c[k]=(p[0][k]+p[1][k]+p[2][k])/3;
                    if (c[2]<front-.07f || c[2]>front+.03f) continue;
                    if (std::any_of(housings.begin(),housings.end(),[&](const Housing& h){return h.holds(c);})) continue;
                    for (int k=0;k<3;++k)
                    {
                        const int a=(k+1)%3, b=(k+2)%3;
                        normal[k]=(p[1][a]-p[0][a])*(p[2][b]-p[0][b])-(p[1][b]-p[0][b])*(p[2][a]-p[0][a]);
                    }
                    const float area=std::sqrt(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
                    float nearest=.03f;
                    int best=-1, side=0;
                    for (size_t i=0;i<housings.size();++i)
                    {
                        const auto& h=housings[i];
                        const int across=h.upright() ? 0 : 1, along=1-across;
                        if (std::abs(c[along]-h.centre(along))>.028f || std::abs(normal[along])<.8f*area) continue;
                        const float below=h.low[across]-c[across], above=c[across]-h.high[across];
                        const float away=(std::max)(below,above);
                        if (away<nearest) { nearest=away; best=int(i); side=above>below; }
                    }
                    if (best>=0) walls[best][side]+=area;
                }
        }
        std::vector<int> turns(housings.size(),-1);
        for (size_t i=0;i<housings.size();++i)
        {
            const float low=walls[i][0], high=walls[i][1];
            if ((std::max)(low,high)<1e-5f || (std::max)(low,high)<1.3f*(std::min)(low,high)) continue;
            turns[i]=housings[i].upright() ? (low>high ? 1 : 3) : (high>low ? 0 : 2);
        }
        const bool latched=std::any_of(turns.begin(),turns.end(),[](int turn){return turn>=0;});
        for (size_t i=0;i<housings.size();++i)
        {
            if (turns[i]>=0) continue;
            // Between latched sockets one of the same size without a latch is a switch.
            if (latched && (housings[i].pins==6 || housings[i].pins==8) && (std::max)(walls[i][0],walls[i][1])<1e-5f) continue;
            // Flat drive sockets latch at their end; the game turns those plugs half round.
            if (housings[i].pins==5 && !housings[i].upright()) { turns[i]=2; continue; }
            float nearest=1e9f;
            for (size_t j=0;j<housings.size();++j)
            {
                if (turns[j]<0 || housings[j].upright()!=housings[i].upright()) continue;
                const float away=std::hypot(housings[i].centre(0)-housings[j].centre(0),4*(housings[i].centre(1)-housings[j].centre(1)));
                if (away<nearest) { nearest=away; turns[i]=turns[j]; }
            }
            if (turns[i]<0) turns[i]=housings[i].upright();
        }
        return turns;
    }

    // Sockets built as one row have no outline of their own; there PCBS1's named points tell where each one is.
    inline void Separate(std::vector<Housing>& housings, const std::vector<ConnectorDef>& points)
    {
        for (const auto& c : points)
        {
            if (housings.empty() || c.name.rfind("Connectors/8Pin",0)!=0 || !c.hasContact) continue;
            const float front=housings[0].high[2];
            if (std::abs(c.contact[2]-front)>.045f) continue;
            const auto at=std::find_if(housings.begin(),housings.end(),[&](const Housing& h){return h.holds(c.contact);});
            if (at!=housings.end() && at->pins==8) continue;
            if (at!=housings.end()) housings.erase(at);
            housings.push_back({8,{c.contact[0]-.046f,c.contact[1]-.029f,front-.06f},{c.contact[0]+.046f,c.contact[1]+.029f,front}});
        }
        Sort(housings);
    }

    // Quarter turns of the mains plug: its earth pin, the one out of line, is at the bottom when not turned.
    inline int EarthTurn(const Pieces& all, const Housing& inlet)
    {
        const int across=inlet.upright() ? 0 : 1;
        std::vector<float> pins;
        for (const auto& box : all.boxes)
        {
            const float centre[3]={box.centre(0),box.centre(1),0};
            if (inlet.holds(centre) && box.low[2]<all.bottom+.09f && box.high[2]-box.low[2]>.02f
                && (std::max)(box.high[0]-box.low[0],box.high[1]-box.low[1])<.045f) pins.push_back(box.centre(across));
        }
        if (pins.size()!=3) return -1;
        std::sort(pins.begin(),pins.end());
        const bool low=pins[1]-pins[0]>pins[2]-pins[1];
        return inlet.upright() ? (low ? 3 : 1) : (low ? 0 : 2);
    }

    inline void Turn(ConnectorDef& c, int turn)
    {
        const float half=turn*.78539816f, rotation[4]={0,0,std::sin(half),std::cos(half)};
        std::copy(rotation,rotation+4,c.rotation);
        c.measured=true;
    }

    inline void Seat(ConnectorDef& c, const Housing& h, int turn, float inset)
    {
        // The game's 5-pin plug has its origin further back than the others.
        float at[3]={h.centre(0),h.centre(1),h.high[2]-inset+(h.pins==5 ? .017f : 0)};
        if (h.rowKnown)
        {
            // Its pins are .0042 off its origin, away from the latch.
            const float angle=turn*1.57079633f;
            at[0]+=h.row[0]-std::sin(angle)*.0042f;
            at[1]+=h.row[1]+std::cos(angle)*.0042f;
        }
        Turn(c,turn);
        std::copy(at,at+3,c.position);
        std::copy(at,at+3,c.contact);
        c.hasContact=true;
        c.pins=h.pins;
    }

    inline void SetTail(ConnectorDef& c, float x, float y, int turn)
    {
        c.split=true;
        c.tail[0]=x; c.tail[1]=y;
        c.tailTurn=turn;
    }

    // The sockets as the user placed them, named in the order of the game: the CPU's 8-pins come first.
    inline int Place(Model& model, const Pieces& pieces, const std::vector<Housing>& housings,
                     const std::vector<PsuManual::Socket>& sockets, float inset, const ConnectorDef* opening)
    {
        const float front=housings.empty() ? pieces.top : housings[0].high[2];
        for (const auto& s : sockets)
            if (s.kind=="fixed" && opening)
            {
                ConnectorDef c=*opening;
                c.position[0]=s.x; c.position[1]=s.y;
                c.hasContact=false;
                auto& all=model.connectors;
                all.erase(std::remove_if(all.begin(),all.end(),[](const ConnectorDef& o){return o.name=="NonModularConnector";}),all.end());
                all.push_back(c);
                break;
            }
        int eight=0, drive=0, seated=0;
        bool board=false;
        for (const char* kind : {"24pin","18pin","cpu","pcie","drive"})
            for (const auto& s : sockets)
            {
                if (s.kind.rfind(kind,0)!=0) continue;
                const int pins=PsuManual::Pins(s.kind);
                if (pins>=18 && board) continue;
                ConnectorDef c{};
                if (pins>=18)
                {
                    c.name="Connectors/MB_24Pin";
                    board=true;
                    if (pins==18)
                        for (const auto& half : sockets)
                            if (half.kind=="10pin") { SetTail(c,half.x,half.y,half.turn); break; }
                }
                else if (pins==8) { c.name=eight ? "Connectors/8Pin ("+std::to_string(eight)+")" : "Connectors/MB_8Pin"; ++eight; }
                else c.name="Connectors/6Pin ("+std::to_string(++drive)+")";
                if (s.kind=="cpu") ++model.cpuSockets;
                Seat(c,{pins,{s.x,s.y,front},{s.x,s.y,front}},s.turn,inset);
                model.connectors.push_back(c);
                ++seated;
            }
        return seated;
    }

    // Gives every socket its PCBS2 name and place. Returns the number of sockets seated from the geometry.
    inline int Repair(Model& model, float inset, const std::vector<PsuManual::Socket>* manual=nullptr)
    {
        auto& all=model.connectors;
        auto mains=std::find_if(all.begin(),all.end(),[](const ConnectorDef& c){return c.name=="MainsConnector";});
        if (mains==all.end()) return 0;
        const auto pieces=Split(model);
        auto housings=Find(pieces);
        // Semi-modular: the game has these supplies itself, so mains plug and fixed cables stay as they are.
        const auto cables=std::find_if(all.begin(),all.end(),[](const ConnectorDef& c){return c.name=="NonModularConnector";});
        const bool fixed=cables!=all.end();
        const ConnectorDef opening=fixed ? *cables : ConnectorDef{};
        if (!housings.empty() && fixed)
        {
            all.clear();
            mains=all.end();
        }
        int seated=0;
        if (mains!=all.end())
        {
            const Housing* inlet=Inlet(pieces);
            // A turn around the cable axis alone can be right as PCBS1 has it, any other is along the axes of its own helpers.
            mains->measured=mains->turned && mains->rootRotation && std::abs(mains->rotation[0])<.1f && std::abs(mains->rotation[1])<.1f;
            int turn=inlet ? EarthTurn(pieces,*inlet) : -1;
            if (turn<0 && inlet && !mains->measured) turn=inlet->upright() ? 1 : 2;
            if (turn>=0) Turn(*mains,turn);
            if (inlet && mains->hasContact && mains->contact[2]>pieces.bottom+.06f) mains->hasContact=false;     // inside the case
            if (!mains->hasContact)
            {
                // Only the helper's own origin is known, often in the middle of the case.
                float at[3]={mains->position[0],mains->position[1],pieces.bottom+.014f};
                if (inlet)
                {
                    at[0]=inlet->centre(0); at[1]=inlet->centre(1); at[2]=inlet->low[2];
                }
                if (inlet || std::abs(at[0])>.15f)
                {
                    std::copy(at,at+3,mains->contact);
                    mains->hasContact=true;
                    ++seated;
                }
                else all.erase(mains);          // the base part's place is the better guess
            }
        }
        if (manual)
        {
            all.erase(std::remove_if(all.begin(),all.end(),[](const ConnectorDef& c){return c.name.rfind("Connectors/",0)==0;}),all.end());
            return seated+Place(model,pieces,housings,*manual,inset,fixed ? &opening : nullptr);
        }
        if (housings.empty()) return seated;
        Separate(housings,all);

        // Else PCBS1's points are numbered, misplaced or missing, so the housings alone decide.
        const auto turns=Turns(model,housings);
        all.erase(std::remove_if(all.begin(),all.end(),[](const ConnectorDef& c){return c.name.rfind("Connectors/",0)==0;}),all.end());
        std::vector<bool> used(housings.size());
        for (size_t i=0;i<housings.size();++i) used[i]=turns[i]<0;
        auto add=[&](const std::string& name,size_t i) {
            ConnectorDef c{};
            c.name="Connectors/"+name;
            Seat(c,housings[i],turns[i],inset);
            // The other half of a split board socket.
            if (housings[i].pins==18)
                for (size_t k=0;k<housings.size();++k)
                    if (housings[k].pins==10 && turns[k]>=0) { SetTail(c,housings[k].centre(0),housings[k].centre(1),turns[k]); break; }
            all.push_back(c);
            used[i]=true;
            ++seated;
        };
        for (size_t i=0;i<housings.size();++i)
            if (housings[i].pins>=18) { add("MB_24Pin",i); break; }
        // 8 pins: the CPU's first, then the graphics card's.
        std::vector<size_t> eights;
        for (const auto& id : model.partIds)
            for (const auto& at : PsuLabels::Cpu(id))
                for (size_t i=0;i<housings.size();++i)
                    if (housings[i].pins==8 && !used[i] && housings[i].holds(at.data())) { eights.push_back(i); used[i]=true; }
        model.cpuSockets=int(eights.size());
        for (size_t i=0;i<housings.size();++i)
            if (housings[i].pins==8 && !used[i]) eights.push_back(i);
        for (size_t n=0;n<eights.size();++n) add(n ? "8Pin ("+std::to_string(n)+")" : "MB_8Pin",eights[n]);
        int drive=0;
        for (size_t i=0;i<housings.size();++i)
            if (housings[i].pins<=6 && !used[i]) add("6Pin ("+std::to_string(++drive)+")",i);
        return seated;
    }
}
