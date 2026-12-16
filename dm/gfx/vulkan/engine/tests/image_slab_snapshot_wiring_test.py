from pathlib import Path
from texture_cache_regression import balanced

engine = Path(__file__).resolve().parent.parent
source = (engine / "xbg_game.cpp").read_text()
cmake = (engine.parent / "CMakeLists.txt").read_text()
gate = "#if defined(XBG_IMAGE_SLAB_DIAGNOSTIC) && !defined(NDEBUG)"

assert "$<$<CONFIG:Debug>:XBG_IMAGE_SLAB_DIAGNOSTIC=1>" in cmake
initialize = balanced(source, source.index('extern "C" int xbg_game_initialize('))
assert initialize.index("lock(mutex)") < initialize.index(gate)
assert initialize.index("if(initialized)") < initialize.index('"/gfx-image-slab-snapshot"')
assert "image_slab_snapshot_enabled=false;image_slab_snapshot_done=false;" in initialize
assert "xbg_image_slab_marker(file,path.c_str())" in initialize
assert "image_slab_snapshot_enabled=marker.status==XbgImageSlabMarker::enabled" in initialize
assert "if(image_slab_snapshot_enabled)image_slab_snapshot_present=marker.present" in initialize
assert "xbg_image_slab_marker_message(marker.status)" in initialize
assert "requested_present=%llu" in initialize

present = balanced(source, source.index("static void xbg_present_texture_now("))
assert present.index("lock(mutex)") < present.index("perf_frame();")
assert present.index("if(r)xbg_fatalf(") < present.index("++stats.presents") < present.index("perf_frame();")
perf = balanced(source, source.index("void perf_frame(){"))
assert perf.index("if(++perf.frames<60)return;") < perf.index(gate)
assert "xbg_image_slab_due(image_slab_snapshot_enabled,image_slab_snapshot_done,image_slab_present,image_slab_snapshot_present)" in perf
assert "image_slab_snapshot_done=true;report_image_slab_snapshot(image_slab_present)" in perf
assert "xbg_image_slab_marker(" not in perf
report = balanced(source, source.index("void report(uint64_t present){"))
assert "XbgImageSlabSnapshot::collect(slabs,memories.memoryTypeCount)" in report
assert "truncated=%u overflow=%u inconsistent=%u standalone_excluded=1 rss_pss=0" in report
assert "allocated_bytes=%llu free_bytes=%llu" in report
assert "present=%llu requested_present=%llu" in report
for forbidden in ("vkWait", "vkQueue", "vkDevice", "vkMap", "vkFree", "memcpy", "%p", "serial"):
    assert forbidden not in report
assert source.count("report_image_slab_snapshot(image_slab_present)") == 1
print("PASS image slab Debug gate, initialization, bounded reporting and mutex wiring")
