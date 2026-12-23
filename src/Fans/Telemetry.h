#pragma once
#include <cmath>
#include <cstdint>

namespace FanTelemetry {
struct Gate {
    uint64_t next=0, heartbeat=0, surfaceAt=0;
    int state=-1;
    float speed=0, effect=0;
    bool due(uint64_t now,int flags,float rpm,float amount) {
        if(now<next)return false;
        next=now+200;
        if(flags==state && now<heartbeat && std::fabs(rpm-speed)<50.f &&
           std::fabs(amount-effect)<.02f)return false;
        speed=rpm; effect=amount; state=flags; heartbeat=now+10000;
        return true;
    }
};
}
