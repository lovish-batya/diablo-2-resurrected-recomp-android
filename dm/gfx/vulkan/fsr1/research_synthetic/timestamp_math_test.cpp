#include "timestamp_math.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <vector>

int main() {
    double n=0;
    if (!timestamp_math::delta_ns(250,4,8,2.0,100,n) || n!=20.0) return 1;
    if (!timestamp_math::delta_ns(std::numeric_limits<uint64_t>::max()-2,3,64,1,100,n) || n!=6) return 2;
    if (timestamp_math::delta_ns(0,1,0,1,10,n)) return 3;
    if (timestamp_math::delta_ns(0,1,65,1,10,n)) return 4;
    if (timestamp_math::delta_ns(0,1,8,1,256,n)) return 5;
    if (timestamp_math::delta_ns(0,1,8,0,1,n)) return 6;
    if (timestamp_math::delta_ns(0,1,8,std::numeric_limits<double>::quiet_NaN(),1,n)) return 7;
    timestamp_math::Stats s{};
    std::vector<double> values;
    for(int i=21;i>=1;--i) values.push_back(i);
    if (!timestamp_math::stats(values,s) || s.min!=1 || s.median!=11 || s.p95!=20) return 8;
    if (!timestamp_math::stats({4,2},s) || s.min!=2 || s.median!=3 || s.p95!=4) return 9;
    if (timestamp_math::stats({},s) || timestamp_math::stats({-1},s)) return 10;
    std::cout << "PASS timestamp math: wrap, unsupported, period and nearest-rank p95\n";
}
