#include "../xbg_fsr_control_state.h"
#include <atomic>
#include <cassert>
#include <thread>

int main() {
    XbgFsrControl c;
    auto a=c.get();
    assert(!a.requested && a.level==1 && a.status==DM_FSR_TESTPROBE_OFF);
    assert(c.seed_marker());
    a=c.get();
    assert(a.requested && a.level==1 && a.status==DM_FSR_TESTPROBE_WAITING);
    assert(c.publish(a.generation,DM_FSR_TESTPROBE_ENCODED));
    assert(c.get().status==DM_FSR_TESTPROBE_ENCODED);

    // Applying Default defeats the marker and invalidates old frame updates.
    assert(c.set(0,1)==0);
    assert(!c.seed_marker());
    assert(!c.publish(a.generation,DM_FSR_TESTPROBE_ENCODED));
    assert(!c.get().requested && c.get().status==DM_FSR_TESTPROBE_OFF);
    assert(c.set(1,2)==0);
    auto b=c.get();
    assert(b.requested && b.level==2 && b.status==DM_FSR_TESTPROBE_WAITING);
    assert(!c.publish(a.generation,DM_FSR_TESTPROBE_FALLBACK));
    assert(c.publish(b.generation,DM_FSR_TESTPROBE_FALLBACK));
    assert(c.get().status==DM_FSR_TESTPROBE_FALLBACK);
    assert(c.publish(b.generation,DM_FSR_TESTPROBE_ENCODED));
    assert(c.get().status==DM_FSR_TESTPROBE_ENCODED);
    c.invalidate();
    auto d=c.get();
    assert(d.requested && d.level==2 && d.status==DM_FSR_TESTPROBE_WAITING);
    assert(!c.publish(b.generation,DM_FSR_TESTPROBE_ENCODED));
    assert(c.set(2,2)==-2);
    assert(!c.get().requested && c.get().status==DM_FSR_TESTPROBE_OFF);
    assert(c.set(1,-1)==-2 && !c.get().requested);
    assert(c.set(1,4)==-2 && !c.get().requested);
    assert(XbgFsrControl::strength(0)==0.0f);
    assert(XbgFsrControl::strength(1)==0.2f);
    assert(XbgFsrControl::strength(2)==0.5f);
    assert(XbgFsrControl::strength(3)==1.0f);

    // Both API views represent a single request; never reinterpret an
    // unrepresentable legacy/new strength as another valid level.
    constexpr float expected[5]={0.0f,0.25f,0.5f,0.75f,1.0f};
    constexpr int legacy[5]={0,-1,2,-1,3};
    for(int level=0;level<5;level++){
        assert(c.set5(1,level)==0);
        auto s=c.get();
        assert(s.requested && s.status==DM_FSR_TESTPROBE_WAITING);
        assert(XbgFsrControl::level5(s.level)==level);
        assert(XbgFsrControl::legacy_level(s.level)==legacy[level]);
        assert(XbgFsrControl::strength(s.level)==expected[level]);
        assert(c.publish(s.generation,DM_FSR_TESTPROBE_ENCODED));
        assert(XbgFsrControl::level5(c.get().level)==level);
        assert(c.get().status==DM_FSR_TESTPROBE_ENCODED);
        c.invalidate();
        assert(XbgFsrControl::level5(c.get().level)==level);
        assert(c.get().status==DM_FSR_TESTPROBE_WAITING);
        assert(!c.publish(s.generation,DM_FSR_TESTPROBE_FALLBACK));
        assert(c.set5(0,level)==0);
        assert(!c.get().requested && c.get().status==DM_FSR_TESTPROBE_OFF);
        assert(XbgFsrControl::level5(c.get().level)==level);
    }
    constexpr int five_view[4]={0,-1,2,4};
    for(int level=0;level<4;level++){
        assert(c.set(1,level)==0);
        auto s=c.get();
        assert(XbgFsrControl::legacy_level(s.level)==level);
        assert(XbgFsrControl::level5(s.level)==five_view[level]);
    }
    assert(c.set5(1,-1)==-2 && !c.get().requested);
    assert(c.set5(1,5)==-2 && !c.get().requested);
    assert(c.set5(2,4)==-2 && !c.get().requested);

    // Both the fresh enabled default and an explicitly saved Default suppress
    // marker reads that arrive later; neither may be replaced by marker data.
    for(int requested : {0,1}){
        XbgFsrControl applied;
        int level=requested?2:0;
        assert(applied.set(requested,level)==0);
        auto before=applied.get();
        assert(!applied.seed_marker(3));
        auto after=applied.get();
        assert(after.generation==before.generation &&
               after.requested==requested && after.level==level &&
               after.status==(requested?DM_FSR_TESTPROBE_WAITING:DM_FSR_TESTPROBE_OFF));
    }

    assert(XbgFsrControl::marker_level(nullptr,0)==1);
    assert(XbgFsrControl::marker_level("",0)==1);
    assert(XbgFsrControl::marker_level("0",1)==0);
    assert(XbgFsrControl::marker_level("1\n",2)==1);
    assert(XbgFsrControl::marker_level("2",1)==2);
    assert(XbgFsrControl::marker_level("3\n",2)==3);
    assert(XbgFsrControl::marker_level("4",1)==1);
    assert(XbgFsrControl::marker_level("-1",2)==1);
    assert(XbgFsrControl::marker_level("2\nx",3)==1);
    assert(XbgFsrControl::marker_level("3 ",2)==1);
    XbgFsrControl invalid_seed;
    assert(invalid_seed.seed_marker(4) && invalid_seed.get().level==1);
    XbgFsrControl invalid_seed_negative;
    assert(invalid_seed_negative.seed_marker(-1) && invalid_seed_negative.get().level==1);
    for(int level=0;level<=3;level++){
        XbgFsrControl seeded;
        assert(seeded.seed_marker(level));
        assert(seeded.get().requested && seeded.get().level==level);
        constexpr float marker_strength[4]={0.0f,0.2f,0.5f,1.0f};
        assert(XbgFsrControl::strength(seeded.get().level)==marker_strength[level]);
    }

    for(int i=0;i<1000;i++) {
        XbgFsrControl race;
        std::thread seed([&]{race.seed_marker(3);});
        std::thread off([&]{race.set(0,1);});
        seed.join();off.join();
        assert(!race.get().requested && race.get().status==DM_FSR_TESTPROBE_OFF);
        race.invalidate();
        assert(!race.seed_marker());
    }
    for(int i=0;i<1000;i++) {
        XbgFsrControl race;
        std::thread seed([&]{race.seed_marker(3);});
        std::thread applied([&]{race.set(1,2);});
        seed.join();applied.join();
        assert(race.get().requested && race.get().level==2);
    }

    // Repeated UI writes and stale renderer publications never tear request,
    // level, or status, and a final explicit Default stays off.
    std::atomic<bool> go{false};
    std::thread ui([&]{while(!go.load()){} for(int i=0;i<50000;i++)c.set(i&1,i&3); c.set(0,1);});
    std::thread renderer([&]{go=true;for(int i=0;i<50000;i++){
        auto s=c.get();
        if(s.requested)c.publish(s.generation,(i&1)?DM_FSR_TESTPROBE_ENCODED:DM_FSR_TESTPROBE_FALLBACK);
    }});
    ui.join();renderer.join();
    auto final=c.get();
    assert(!final.requested && final.level==1 && final.status==DM_FSR_TESTPROBE_OFF);

    // Exercise every encoded strength, including the third code bit, while
    // status and generations change concurrently. No impossible codes/status.
    std::atomic<bool> start5{false},done5{false};
    std::thread ui5([&]{while(!start5.load()){} for(int i=0;i<100000;i++){
        if(i&1)c.set5(1,i%5);else c.set(1,i%4);
    } c.set5(0,4);done5=true;});
    std::thread renderer5([&]{start5=true;while(!done5.load()){
        auto s=c.get();
        assert(s.level>=0 && s.level<6);
        assert(s.status>=DM_FSR_TESTPROBE_OFF && s.status<=DM_FSR_TESTPROBE_FALLBACK);
        assert(s.requested || s.status==DM_FSR_TESTPROBE_OFF);
        if(s.requested)c.publish(s.generation,DM_FSR_TESTPROBE_ENCODED);
    }});
    ui5.join();renderer5.join();
    final=c.get();
    assert(!final.requested && XbgFsrControl::level5(final.level)==4 &&
           final.status==DM_FSR_TESTPROBE_OFF);
}
