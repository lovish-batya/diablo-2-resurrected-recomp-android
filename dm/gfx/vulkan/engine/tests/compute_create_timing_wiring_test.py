from pathlib import Path

from texture_cache_regression import balanced

engine = Path(__file__).resolve().parent.parent
source = (engine / "xbg_game.cpp").read_text()
cmake = (engine.parent / "CMakeLists.txt").read_text()
lookup = balanced(source, source.index("void pipeline_lookup("))
compute = lookup[lookup.index("else{uint64_t t0=timing_clock();VkComputePipelineCreateInfo"):]

assert "$<$<CONFIG:Debug>:XBG_COMPUTE_CREATE_DIAGNOSTIC=1>" in cmake
assert "#if defined(XBG_COMPUTE_CREATE_DIAGNOSTIC) && !defined(NDEBUG)" in compute
assert compute.index("pipeguard::begin(shader_key)") < compute.index("compute_create_timing.invoke(")
assert compute.index("compute_create_timing.invoke(") < compute.index("pipeguard::end(shader_key,made==VK_SUCCESS)")
assert compute.count("vkCreateComputePipelines(cfg.device,pipeline_cache,1,&cc,nullptr,&out.pipeline)") == 2
assert "pipeguard::record(shader_key,why);out.pipeline=VK_NULL_HANDLE;out.transient=true;return;" in compute
assert "if(!cacheable){out.transient=true;return;}" in compute
assert '"/gfx-compute-create-timing"' in source
initialize = balanced(source, source.index('extern "C" int xbg_game_initialize('))
assert initialize.index("#if defined(XBG_COMPUTE_CREATE_DIAGNOSTIC) && !defined(NDEBUG)") < initialize.index("xbg_compute_create_marker(file,path.c_str())")
assert initialize.index("xbg_compute_create_marker(file,path.c_str())") < initialize.index("#ifdef DM_COMPLETION_WAIT_SELFTEST")
assert "compute_create_timing_enabled=marker==XbgComputeMarker::enabled" in initialize
assert "const char *message=xbg_compute_marker_message(marker)" in initialize
assert "if(message){if(c->log)c->log(c->userdata,message)" in initialize
assert "if(compute_create_timing_enabled){const auto &p=compute_create_timing;" in source
print("PASS compute timing Debug gating, call placement and existing error/cache wiring")
