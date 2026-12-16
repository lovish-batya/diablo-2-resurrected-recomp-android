"""Production wiring checks; not Vulkan execution or device validation."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[4]
RENDERER = ROOT / "gfx/vulkan/engine/xbg_game.cpp"
ANDROID = ROOT / "android/jni_android.c"


def section(source, start, end):
    a = source.index(start)
    return source[a:source.index(end, a)]


def check(renderer, android):
    if 'setenv("DM_GFX_READ_PREFLIGHT", "0", 0);' not in android:
        raise AssertionError("Android global preflight default changed")
    if 'getenv("DM_GFX_READ_PREFLIGHT")' not in renderer:
        raise AssertionError("preflight override policy changed")
    preflight = section(renderer, "bool preflight_draw()", "void begin_draw(")
    if "shadow" in preflight:
        raise AssertionError("metadata shadow must not trigger preflight")
    for required in ("if(read_preflight)return pending_writebacks.empty()",
                     "producer.request_matches(", "xbg_fsr_draw_preflight(false,candidate,",
                     "[]{resolve_pending();}",
                     "pending_writebacks.empty() && pending_reports.empty()",
                     "pending_writebacks_safe_to_resolve()"):
        if required not in preflight:
            raise AssertionError("missing scoped preflight: " + required)
    draw = section(renderer, "void draw(int prim,", "\n// 3D 画面加亮")
    order = ("preflight_cpu_reads();", "fsr_probe::preflight_draw();",
             "Commands c(true);", "acquire_descriptors();",
             "fsr_probe::begin_draw(fsr_preflight_ready);")
    positions = [draw.index(item) for item in order]
    if positions != sorted(positions):
        raise AssertionError("preflight must precede all acquired draw resources")
    safety = section(renderer, "bool pending_writebacks_safe_to_resolve()", "// May synchronize")
    for required in ("for_images_overlapping(", "XbgFsrCandidate::writeback_safe(",
                     "im.source.L.size,im.gpu_written"):
        if required not in safety:
            raise AssertionError("missing writeback safety check: " + required)
    candidate = section(renderer, "VkImageView fsr_probe_input(", "\nvoid descriptors(")
    for required in ("!fsr_probe::draw_preflight_ready", "!pending_writebacks.empty()",
                     "!pending_reports.empty()", "producer_image.lock()",
                     "producer.get()!=&im", "producer.matches(",
                     "!fsr_probe::cpu_inaccessible(address,bytes)",
                     "xbg_wb_overlaps(address,bytes,target_address,target_bytes)"):
        if required not in candidate:
            raise AssertionError("missing candidate guard: " + required)
    producer = section(renderer, "void note_fxaa(", "void draw_recorded()")
    if not (producer.index("im.fmt!=VK_FORMAT_B10G11R11_UFLOAT_PACK32") <
            producer.index("cpu_inaccessible(address,bytes)") <
            producer.index("producer.record(")):
        raise AssertionError("unsupported format must not start scoped preflight")
    for required in ("xbg_fsr_source_fully_defined(covered)", "xbg_fsr_full_rectangle(", "!viewed", "target->d.format!=0x3f"):
        if required not in producer:
            raise AssertionError("missing float producer guard: " + required)
    if not (producer.index("xbg_fsr_source_fully_defined(covered)") < producer.index("producer.record(")):
        raise AssertionError("unproven source coverage must prevent producer registration")
    for required in ("producer_handle", "xbg_fsr_float_binding(", "xbg_fsr_full_rectangle(",
                     "other_attachment_safe(", "state.rt.depth,state.rt.has_dview"):
        if required not in candidate:
            raise AssertionError("missing float consumer guard: " + required)
    for start, end in (
        ("void snapshot_invalidate(uint64_t address,uint64_t bytes){", "\n// GPU-resident view"),
        ("void provenance_write(Image &im,unsigned site){", "\n// Invoked only after"),
        ("static void xbg_legacy_pool_add_now(", "static void xbg_register_texture_now("),
        ("static void xbg_texture_invalidate_now(", 'extern "C" void *xbg_host_command_memory('),
    ):
        if "fsr_probe::invalidate_range(" not in section(renderer, start, end):
            raise AssertionError("missing range invalidation at " + start)
    fast = section(renderer, "p=last_pass.pass;for(auto *im:p.images)", "++pass_fast_hits;")
    if "fsr_probe::invalidate_range(" not in fast:
        raise AssertionError("fast render-pass writes must invalidate aliases")


class FsrPreflightGuard(unittest.TestCase):
    def setUp(self):
        self.renderer = RENDERER.read_text(encoding="utf-8")
        self.android = ANDROID.read_text(encoding="utf-8")

    def test_production_contract(self):
        check(self.renderer, self.android)

    def test_negative_controls(self):
        mutations = (
            self.renderer.replace("[]{resolve_pending();}", "[]{}"),
            self.renderer.replace("pending_writebacks_safe_to_resolve()){", "true){"),
            self.renderer.replace("!fsr_probe::draw_preflight_ready", "false"),
            self.renderer.replace("producer.get()!=&im", "false"),
            self.renderer.replace("!fsr_probe::cpu_inaccessible(address,bytes)", "false"),
            self.renderer.replace("xbg_wb_overlaps(address,bytes,target_address,target_bytes)", "false"),
        )
        for renderer in mutations:
            with self.subTest():
                with self.assertRaises((AssertionError, ValueError)):
                    check(renderer, self.android)
        with self.assertRaises(AssertionError):
            check(self.renderer, self.android.replace(
                'setenv("DM_GFX_READ_PREFLIGHT", "0", 0);',
                'setenv("DM_GFX_READ_PREFLIGHT", "1", 0);'))


if __name__ == "__main__":
    unittest.main()
