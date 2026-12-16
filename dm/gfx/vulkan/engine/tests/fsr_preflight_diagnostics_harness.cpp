// Compiled by test_fsr_diagnostics.py with the real preflight function inserted.
#include "xbg_fsr_candidate.h"
#include "xbg_fsr_diagnostics.h"
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

struct Shader { std::string key; };
struct { Shader *shader[5]{}; } state;
struct { struct { uint64_t value=8; uint64_t load() const { return value; } } presents; } stats;
struct { bool active=false; } capture;
void *provenance_file=nullptr;
bool read_preflight=false;
std::vector<int> pending_writebacks,pending_reports;
bool safe_to_resolve=true,resolve_drains=true,invalidate_on_resolve=false;
unsigned resolve_count=0;
void resolve_pending();
namespace fsr_probe {
using Diag=XbgFsrDiagnostics;
XbgFsrCandidate producer;
struct Request { uint64_t generation=9; int requested=1; };
struct { Request request; Request get() const { return request; } } control;
Request preflight_request{};
Diag::Reason preflight_reason=Diag::PreflightPending;
uint64_t preflight_present=0,preflight_producer_present=0,preflight_producer_generation=0;
bool preflight_has_producer=false,preflight_global=false,preflight_metadata_valid=false,failed=false,marker_read=true;
size_t preflight_writebacks=0,preflight_reports=0;
bool process_allowed() { return true; }
bool pending_writebacks_safe_to_resolve() { return safe_to_resolve; }
// INJECT_PRODUCTION_PREFLIGHT
}
void resolve_pending() {
    ++resolve_count;
    if(invalidate_on_resolve)fsr_probe::producer.invalidate(100,50);
    if(resolve_drains){pending_writebacks.clear();pending_reports.clear();}
}
int main() {
    using namespace fsr_probe;
    Shader shader{"52aac1f2306b8fc5"};state.shader[4]=&shader;
    auto reset=[&] {
        control.request={9,1};stats.presents.value=8;read_preflight=false;
        capture.active=false;provenance_file=nullptr;failed=false;
        safe_to_resolve=true;resolve_drains=true;invalidate_on_resolve=false;resolve_count=0;
        pending_writebacks.clear();pending_reports.clear();producer.clear();
    };
    reset();assert(!preflight_draw() && preflight_reason==Diag::PreflightNoProducer);
    assert(!preflight_has_producer && preflight_present==8 && preflight_request.generation==9);
    reset();producer.record(1,7,9,100,50,4);
    assert(!preflight_draw() && preflight_reason==Diag::PreflightFrame);
    assert(preflight_has_producer && preflight_producer_present==7 && preflight_producer_generation==9);
    reset();producer.record(1,8,8,100,50,4);
    assert(!preflight_draw() && preflight_reason==Diag::PreflightGeneration);
    reset();producer.record(1,8,9,100,50,4);pending_writebacks.push_back(1);safe_to_resolve=false;
    assert(!preflight_draw() && preflight_reason==Diag::PreflightPendingUnsafe && !resolve_count);
    assert(preflight_writebacks==1 && !preflight_global);
    reset();producer.record(1,8,9,100,50,4);pending_reports.push_back(1);resolve_drains=false;
    assert(!preflight_draw() && preflight_reason==Diag::PreflightPending && resolve_count==1);
    assert(preflight_reports==1);
    reset();producer.record(1,8,9,100,50,4);pending_writebacks.push_back(1);invalidate_on_resolve=true;
    assert(preflight_draw() && resolve_count==1 && !producer.serial());
    assert(preflight_has_producer && preflight_producer_present==8);
    reset();read_preflight=true;pending_reports.push_back(1);
    assert(!preflight_draw() && preflight_global && !resolve_count);
    reset();read_preflight=true;
    assert(preflight_draw() && preflight_global && !resolve_count);
    reset();control.request.requested=0;
    assert(!preflight_draw() && !preflight_metadata_valid);
}
