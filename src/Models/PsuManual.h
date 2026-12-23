#pragma once
#include <cmath>
#include <map>
#include <sstream>
#include <string>
#include <vector>

// PsuSockets.ini, built into the DLL; a file of that name beside the DLL replaces the supplies it lists. One section per part ID, one line per socket:
//   24pin | 18pin | 10pin | cpu | pcie | drive5 | drive6 | fixed    x  y  degrees
// 18pin and 10pin are the two halves of a split board socket.
// fixed is the opening all fixed cables come out of; left out, it stays where it is.
// Such a supply gets exactly these sockets. Anything left out has none.
namespace PsuManual
{
    struct Socket
    {
        std::string kind;
        float x, y;
        int turn;       // quarter turns of the plug
    };
    using Table=std::map<std::string,std::vector<Socket>>;

    inline int Pins(const std::string& kind)
    {
        return kind=="24pin" ? 24 : kind=="18pin" ? 18 : kind=="10pin" ? 10 : kind=="cpu" || kind=="pcie" ? 8 : kind=="drive5" ? 5 : kind=="drive6" ? 6 : kind=="fixed" ? 1 : 0;
    }

    // Lines that make no sense are counted in "bad" and skipped.
    inline Table Read(std::istream& in, int& bad)
    {
        Table all;
        std::vector<Socket>* part=nullptr;
        bad=0;
        for (std::string line; std::getline(in,line);)
        {
            line.erase(0,line.rfind("\xEF\xBB\xBF",0)==0 ? 3 : 0);
            line.resize((std::min)(line.size(),line.find(';')));
            std::istringstream words(line);
            Socket s;
            if (!(words>>s.kind)) continue;
            const auto end=s.kind.find(']');
            if (s.kind[0]=='[' && end!=std::string::npos) { part=&all[s.kind.substr(1,end-1)]; continue; }
            float degrees;
            if (part && Pins(s.kind) && words>>s.x>>s.y>>degrees && std::abs(s.x)<=.6f && std::abs(s.y)<=.6f && std::abs(degrees)<=360)
            {
                s.turn=(int(std::lround(degrees/90))+4)%4;
                part->push_back(s);
            }
            else ++bad;
        }
        return all;
    }
}
