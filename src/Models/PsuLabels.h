#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>

// Which 8-pin sockets are printed "CPU" on PCBS1's power supplies. The print is in the pictures only.
// Supplies that are not listed print "CPU / PCI-E" on all of them.
namespace PsuLabels
{
    using Spots = std::vector<std::array<float,2>>;
    inline Spots Cpu(const std::string& partId)
    {
        static const Spots strider={{-.27f,.13f},{-.17f,.13f}}, g1600={{-.02f,.01f},{-.02f,.11f}}, compact={{-.14f,-.01f}};
        static const std::map<std::string,Spots> all={
            {"EVGA_2",{{.19f,-.09f}}}, {"EVGA_6",{{.24f,-.09f}}}, {"EVGA_7",{{.07f,-.10f}}},
            {"EVGA_8",{{.11f,-.08f},{.11f,.02f}}}, {"EVGA_9",{{.14f,-.16f},{.04f,-.16f}}},
            {"EVGA_15",g1600}, {"EVGA_16",g1600},
            {"FSP_1",{{-.13f,.11f}}}, {"FSP_12",{{0,.01f}}}, {"FSP_15",{{0,.01f}}}, {"FSP_18",{{0,.01f},{0,-.08f}}},
            {"Cooler_Master_35",{{-.05f,-.03f},{.07f,-.03f}}},
            {"SilverStone_8",compact}, {"SilverStone_9",compact}, {"SilverStone_17",{{-.05f,.08f},{.07f,.08f}}},
            {"SilverStone_16",strider}, {"SilverStone_18",strider},
            {"TIC_2",strider}, {"TIC_4",strider}, {"TIC_5",strider},
        };
        const std::string prefix="PCBS1_PSU_";
        const auto found=partId.rfind(prefix,0)==0 ? all.find(partId.substr(prefix.size())) : all.end();
        return found==all.end() ? Spots{} : found->second;
    }
}
