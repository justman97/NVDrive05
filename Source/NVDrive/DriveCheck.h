#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace nv {
// Measured wall time between game ticks, including waits. Synthetic replay
// input follows simulation ticks, never display rate or the wall clock.
struct DriveCheck {
    static constexpr int ticks=1200;
    static int steer(int j){
        if(j>=825&&j<840)return 1;
        if(j>=840&&j<867)return -1;
        return (j>=867&&j<879)?1:0;
    }
    int step=0;
    double previous=0.;
    bool running=false;
    std::vector<double> milliseconds;
    void start(double now){
        previous=now;
        step=0;
        milliseconds.clear();
        milliseconds.reserve(1400);
        running=true;
    }
    void record(double now){
        if(running&&now>previous&&step>=240&&step<ticks)
            milliseconds.push_back(1000.*(now-previous));
        previous=now;
    }
    struct Summary {double meanFps=0.,p99=0.,peak=0.; int slow=0,frames=0;};
    Summary summary() const {
        Summary result;
        if(milliseconds.empty())return result;
        auto ordered=milliseconds;
        std::sort(ordered.begin(),ordered.end());
        double sum=0.;
        for(double ms:ordered){
            sum+=ms;
            if(ms>20.)++result.slow;
        }
        result.frames=int(ordered.size());
        result.meanFps=1000.*result.frames/sum;
        result.p99=ordered[(99*result.frames+99)/100-1];
        result.peak=ordered.back();
        return result;
    }
};
}
