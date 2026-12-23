#pragma once
#include <cstdint>

// Scene cleanup stays independent of the less frequent recovery scan.
struct RefreshSchedule {
    uint64_t sweepAt=0, scanAt=0;
    bool local=false, stopped=false;
    void fallback(){local=false;scanAt=0;}
    bool sweepDue(uint64_t now){
        if(now<sweepAt)return false;
        sweepAt=now+2000;
        return true;
    }
    bool scanDue(uint64_t now,bool hasMeshes,bool busy){
        if(!hasMeshes || busy || now<scanAt)return false;
        scanAt=now+(local?30000:2000);
        return true;
    }
};
