#include "../xbg_fsr_float_candidate.h"
#include <cassert>
#include <initializer_list>
#include <limits>

int main() {
    for (auto extent : {960u,1040u,1120u,1200u,1360u}) {
        unsigned height=extent*9/16;
        assert(xbg_fsr_full_rectangle(0,0,float(extent),float(height),0,0,extent,height,extent,height));
        assert(!xbg_fsr_full_rectangle(1,0,float(extent),float(height),0,0,extent,height,extent,height));
        assert(!xbg_fsr_full_rectangle(0,0,float(extent-1),float(height),0,0,extent,height,extent,height));
        assert(!xbg_fsr_full_rectangle(0,0,float(extent),float(height),0,1,extent,height,extent,height));
        assert(!xbg_fsr_full_rectangle(0,0,float(extent),float(height),0,0,extent,height-1,extent,height));
    }
    float nan=std::numeric_limits<float>::quiet_NaN(),inf=std::numeric_limits<float>::infinity();
    assert(!xbg_fsr_full_rectangle(nan,0,100,100,0,0,100,100,100,100));
    assert(!xbg_fsr_full_rectangle(0,0,inf,100,0,0,100,100,100,100));
    assert(!xbg_fsr_full_rectangle(0,0,0,0,0,0,0,0,0,0));
    assert(xbg_fsr_float_binding(10,0,10));
    assert(!xbg_fsr_float_binding(11,0,10));
    assert(!xbg_fsr_float_binding(10,1,10));
    assert(!xbg_fsr_float_binding(10,0,11));
    // Even geometrically complete fragments may not all write the output.
    assert(!xbg_fsr_source_fully_defined(false));
    assert(!xbg_fsr_source_fully_defined(true));
}
