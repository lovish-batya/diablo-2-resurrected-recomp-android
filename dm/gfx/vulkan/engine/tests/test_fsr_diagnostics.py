"""FSR diagnostic wiring and synthetic producer tests; no Vulkan or game data."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ENGINE = Path(__file__).resolve().parents[1]
SOURCE = ENGINE / "xbg_game.cpp"
SANITIZERS = ["-fsanitize=address,undefined"] if os.environ.get("FSR_TEST_SANITIZE") == "1" else []


def section(source, start, end):
    a = source.index(start)
    return source[a:source.index(end, a)]


def check(source):
    diagnostic = section(source, "namespace fsr_probe {\n// Renderer-thread", "// Pipeline memo")
    producer = section(diagnostic, "void note_fxaa(", "void draw_recorded()")
    for token in ("state.rt.n!=1", "!target", "state.rt.has_cview[0]",
                  "xbg_fsr_identity_attachment_view(", "unsupported_view",
                  "(state.mask.mask&15)!=15", "Diag::attachment_rejections(",
                  "Diag::ProducerImage", "Diag::ProducerViewImage", "Diag::ProducerViewFormat",
                  "shadow.record(", "im.fmt!=VK_FORMAT_R8G8B8A8_UNORM",
                  "VK_FORMAT_B10G11R11_UFLOAT_PACK32", "ProducerViewport", "ProducerCoverage",
                  "Diag::ProducerPool", "Diag::ProducerRecord",
                  "producer.record("):
        assert token in producer, token
    for token in ("preflight_request=request;", "preflight_present=stats.presents.load();",
                  "preflight_producer_present=", "preflight_producer_generation=",
                  "preflight_writebacks=", "preflight_reports=", "preflight_reason="):
        assert token in diagnostic, token
    candidate = section(source, "VkImageView fsr_probe_input(", "\nvoid descriptors(")
    for token in (
        "ConsumerPendingWriteback", "ConsumerPendingReport", "ConsumerProducerExpired",
        "ConsumerProducerIdentity", "ConsumerImageIndex", "ConsumerProducerChanged",
        "ConsumerPool", "ConsumerView", "ConsumerFormat", "ConsumerLevels", "ConsumerLayers",
        "ConsumerDepth", "ConsumerSamples", "ConsumerTargetType", "ConsumerOutputMissing",
        "ConsumerOutputView", "ConsumerOutputRange", "ConsumerOutputOverlap",
        "ConsumerOutputShape", "ConsumerOutputExtent", "ConsumerSlot", "ConsumerSlotBudget",
        "ConsumerPipelineGuard", "ConsumerPipelineCreate", "ConsumerRecord",
        "producer.mismatch(", "failure_detail(why,&name)",
    ):
        assert token in candidate, token
    draw = section(source, "void draw(int prim,", "\n// 3D 画面加亮")
    for token in ("PreflightRequestChanged", "preflight_reason_name(", "ConsumerNoBinding", "ConsumerNotEncoded",
                  "ConsumerDisabled", "ConsumerCapture", "ConsumerProvenance"):
        assert token in draw, token
    assert "producer_reason" not in source
    assert 'ii.imageView=fsr_probe_input(im,registered,ii.imageView,commands.command,b.binding,element,slot)' in source
    # Inspect only the new diagnostic functions, not unrelated legacy/capture logs.
    logs = section(diagnostic, "bool diagnostic_allowed(", "bool cpu_inaccessible(")
    assert "%p" not in logs and "address=" not in logs and "capture_data" not in logs
    assert "diagnostics.take(stats.presents.load(),reason,detail)" in logs
    assert "diag limit reached" not in logs
    assert "Diag::ProducerInvalidated" in logs and "completed_draws=" in logs
    shadow = section(diagnostic, "void shadow_binding(", "\nbool process_allowed(")
    for token in ("shadow.mismatch(", "Diag::ShadowOther", "Diag::ShadowMatch",
                  "binding=%u", "view_flags=", "producer_draw="):
        assert token in shadow, token
    for token in ("resolve_pending(", "gpu_sync(", "prepare_read(", "full_barrier(",
                  "recording_slot(", "capture_data", "%p", "address="):
        assert token not in shadow, token
    assert "shadow.invalidate(address,bytes)" in diagnostic
    binding = section(source, 'if(st==4 && b.source==XBG_SOURCE_TEXTURE', "\n#endif")
    assert binding.index("fsr_probe::shadow_binding(") < binding.index("ii.imageView=fsr_probe_input(")
    assert "shadow_input_seen=false;" in diagnostic
    assert "shadow.clear();" in producer
    assert "Diag::ShadowNoBinding" in draw
    assert "#if defined(XBG_FSR_TESTPROBE) && !defined(NDEBUG)" in source[:source.index("namespace fsr_probe {")]


class FsrDiagnostics(unittest.TestCase):
    def test_observed_producer_format_mapping(self):
        # Existing startup metadata reports NVN format 63 (decimal), not
        # Vulkan format 63 and not RGBA8. Keep this chain explicit.
        nvn = (ENGINE.parents[1] / "nvn/include/nvn.h").read_text()
        source = SOURCE.read_text()
        self.assertIn("NVN_FORMAT_R11G11B10F = 0x3F", nvn)
        self.assertIn("case 0x3f:return VK_FORMAT_B10G11R11_UFLOAT_PACK32", source)
        self.assertIn("reject(im.fmt!=VK_FORMAT_R8G8B8A8_UNORM && !packed_float,D::ConsumerFormat", source)
        shader = (ENGINE.parent / "fsr1/prototype_float/easu.comp").read_text()
        self.assertIn("binding = 1, rgba16f", shader)
        self.assertIn("vec4(rgb, 1.0)", shader)

    def test_limiter(self):
        with tempfile.TemporaryDirectory(prefix="fsr-diag-limiter-") as directory:
            executable = str(Path(directory) / "limiter")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                 "-Werror", *SANITIZERS, str(ENGINE / "tests/fsr_diagnostics_test.cpp"),
                 "-o", executable],
                check=True,
            )
            subprocess.run([executable], check=True)

    def test_candidate_and_identity_view(self):
        with tempfile.TemporaryDirectory(prefix="fsr-identity-view-") as directory:
            executable = str(Path(directory) / "candidate")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                 "-Werror", *SANITIZERS, str(ENGINE / "tests/fsr_candidate_test.cpp"),
                 "-o", executable],
                check=True,
            )
            subprocess.run([executable], check=True)

    def test_shadow_identity_lifetime(self):
        with tempfile.TemporaryDirectory(prefix="fsr-shadow-") as directory:
            executable = str(Path(directory) / "shadow")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                 "-Werror", *SANITIZERS, str(ENGINE / "tests/fsr_shadow_test.cpp"),
                 "-o", executable],
                check=True,
            )
            subprocess.run([executable], check=True)

    def test_actual_shadow_logger(self):
        source = SOURCE.read_text()
        logger = section(source, "void shadow_binding(", "\nbool process_allowed(")
        harness = (ENGINE / "tests/fsr_shadow_logger_harness.cpp").read_text()
        marker = "// INJECT_PRODUCTION_SHADOW_LOGGER"
        self.assertEqual(harness.count(marker), 1)
        with tempfile.TemporaryDirectory(prefix="fsr-shadow-logger-") as directory:
            executable = str(Path(directory) / "logger")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                 "-Werror", "-Wformat=2", *SANITIZERS, "-I", str(ENGINE),
                 "-x", "c++", "-", "-o", executable],
                input=harness.replace(marker, logger), text=True, check=True,
            )
            subprocess.run([executable], check=True)

    def test_wiring_and_negative_controls(self):
        source = SOURCE.read_text()
        check(source)
        for token in ("Diag::ProducerPool", "ConsumerOutputOverlap",
                      "preflight_producer_generation=", "PreflightRequestChanged",
                      "diagnostics.take(stats.presents.load(),reason,detail)",
                      "im.fmt!=VK_FORMAT_R8G8B8A8_UNORM",
                      "xbg_fsr_identity_attachment_view(", "shadow.invalidate(address,bytes)",
                      "fsr_probe::shadow_binding("):
            with self.subTest(token=token), self.assertRaises((AssertionError, ValueError)):
                check(source.replace(token, "REMOVED"))

    def test_actual_producer_logger_resamples_current_metadata(self):
        source = SOURCE.read_text()
        allowed = section(source, "bool diagnostic_allowed(", "\nvoid diagnostic(")
        logger = section(source, "void producer_diagnostic(", "\nvoid input_diagnostic(")
        code = r'''
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>
#include "xbg_fsr_diagnostics.h"
struct view_t {
    bool set_levels=false,set_layers=false,set_format=false,set_target=false;
    int base_level=0,nlevels=0,min_layer=0,nlayers=0,format=0,target=0;
};
struct tex_t {
    struct { int format=0,target=0,width=0,height=0,levels=1,samples=1; } d;
};
struct {
    struct { int n=1; tex_t *color[8]{}; bool has_cview[8]{}; view_t cview[8]{}; } rt;
    struct { unsigned mask=15; } mask;
    struct { float x=0,y=0,width=0,height=0; } viewport;
    struct { struct { int x=0,y=0; } offset; struct { unsigned width=0,height=0; } extent; } scissor;
} state;
struct Counter { uint64_t value=0; uint64_t load() const { return value; } };
struct { Counter presents,draws; } stats;
std::vector<std::string> lines;
void xbg_logf(const char *format,...) __attribute__((format(printf,1,2)));
void xbg_logf(const char *format,...) {
    char buffer[2048];
    va_list args; va_start(args,format);
    int n=vsnprintf(buffer,sizeof(buffer),format,args);
    va_end(args);
    assert(n>=0 && static_cast<size_t>(n)<sizeof(buffer));
    lines.emplace_back(buffer);
}
namespace fsr_probe {
using Diag=XbgFsrDiagnostics;
Diag diagnostics;
struct { uint64_t generation=1; } draw_request;
int pool_status=0;
''' + allowed + "\n" + logger + r'''
}
int main() {
    using namespace fsr_probe;
    tex_t texture; texture.d.format=1; texture.d.width=640; texture.d.height=360;
    state.rt.color[0]=&texture;
    stats.presents.value=100;
    producer_diagnostic(Diag::ProducerAttachment,"attachment",Diag::AttachmentCount);
    assert(lines.size()==1 && lines[0].find("generation=1")!=std::string::npos);
    assert(lines[0].find("format=1 target=0 extent=640x360")!=std::string::npos);
    // Applying a setting and changing metadata doesn't bypass cooldown.
    draw_request.generation=2;
    texture.d.format=2; texture.d.width=1280; texture.d.height=720;
    stats.presents.value=101;
    producer_diagnostic(Diag::ProducerAttachment,"attachment",Diag::AttachmentView);
    assert(lines.size()==1);
    stats.presents.value=399;
    producer_diagnostic(Diag::ProducerAttachment,"attachment",Diag::AttachmentView);
    assert(lines.size()==1);
    stats.presents.value=400;
    producer_diagnostic(Diag::ProducerAttachment,"attachment",Diag::AttachmentView);
    assert(lines.size()==2);
    assert(lines[1].find("bits=0x4 present=400")!=std::string::npos);
    assert(lines[1].find("generation=2")!=std::string::npos);
    assert(lines[1].find("format=2 target=0 extent=1280x720")!=std::string::npos);
}
'''
        with tempfile.TemporaryDirectory(prefix="fsr-diag-resample-") as directory:
            executable = str(Path(directory) / "resample")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                 "-Werror", "-Wformat=2", *SANITIZERS, "-I", str(ENGINE),
                 "-x", "c++", "-", "-o", executable],
                input=code, text=True, check=True,
            )
            subprocess.run([executable], check=True)

    def test_actual_producer_function(self):
        source = SOURCE.read_text()
        body = section(source, "void note_fxaa(bool covered) {", "\nvoid draw_recorded()")
        code = r'''
#include <cassert>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include "xbg_fsr_candidate.h"
#include "xbg_fsr_float_candidate.h"
#include "xbg_fsr_diagnostics.h"
#include "xbg_fsr_shadow.h"
struct Shader { std::string key; bool fsr_output_written=true; };
constexpr unsigned VK_FORMAT_R8G8B8A8_UNORM=37, VK_FORMAT_B10G11R11_UFLOAT_PACK32=122, VK_SAMPLE_COUNT_1_BIT=1;
constexpr uintptr_t VK_NULL_HANDLE=0;
struct View {
    int set_levels=1,set_layers=1,set_format=1,set_target=1;
    int base_level=0,nlevels=1,min_layer=0,nlayers=1,format=37,target=1;
};
struct Texture {
    uint64_t serial=17;
    void *mem=(void*)uintptr_t(4096);
    struct Desc { int target=1,format=37; unsigned width=100,height=100,levels=1; } d;
    struct Layout { uint64_t size=4096; unsigned layers=1; } L;
};
using tex_t=Texture;
struct Image {
    Texture source;
    uintptr_t image=7;
    uint64_t last_write=5;
    unsigned width=100,height=100,levels=1,layers=1,depth=1,samples=1,fmt=37;
};
struct {
    struct { int n=1; Texture *color[8]{}; bool has_cview[8]{}; View cview[8]{}; } rt;
    struct { unsigned mask=15; } mask;
    struct { float x=0,y=0,width=100,height=100; } viewport;
    struct { struct { int32_t x=0,y=0; } offset; struct { uint32_t width=100,height=100; } extent; } scissor;
    Shader *shader[5]{};
} state;
struct { struct { uint64_t load() const { return 8; } } presents,draws; } stats;
std::map<uint64_t, std::shared_ptr<Image>> images;
namespace fsr_probe {
using Diag=XbgFsrDiagnostics;
XbgFsrCandidate producer;
std::weak_ptr<Image> producer_image;
uintptr_t producer_handle=0;
XbgFsrShadow<Image> shadow;
bool requested=true,pool_ok=true;
int emitted=0; Diag::Reason reason=Diag::Count; uint32_t bits=0;
bool enabled() { return requested; }
bool cpu_inaccessible(uint64_t,uint64_t) { return pool_ok; }
void producer_diagnostic(Diag::Reason r,const char *,uint32_t d=1) {
    ++emitted;reason=r;bits=d;
}
struct { uint64_t generation=9; } draw_request;
''' + body + r'''
}
int main() {
    using namespace fsr_probe;
    Shader fx{"ebcfcd1fa0a77dbc"}; state.shader[4]=&fx;
    Texture t{}; auto im=std::make_shared<Image>(); images.emplace(17,im);
    for(int count=0;count<2;++count)
    for(int color=0;color<2;++color)
    for(int view=0;view<2;++view)
    for(int mask=0;mask<2;++mask) {
        state.rt.n=count?1:2; state.rt.color[0]=color?&t:nullptr;
        state.rt.has_cview[0]=view; state.mask.mask=mask?15:7;
        producer.record(99,1,1,4096,4096,1); emitted=0;
        note_fxaa(true);
        if(count && color && mask) {
            assert(emitted==1 && reason==Diag::ProducerCoverage && !producer.serial());
        } else {
            assert(emitted==1 && reason==Diag::ProducerAttachment && !producer.serial());
            assert(bits==Diag::attachment_rejections(state.rt.n,color,view && !color,state.mask.mask));
        }
    }
    state.rt.n=1; state.rt.color[0]=&t;
    state.rt.has_cview[0]=true; state.mask.mask=15;
    auto invalid=[&] {
        emitted=0;producer.record(99,1,1,4096,4096,1);
        note_fxaa(true);assert(emitted==1 && reason==Diag::ProducerAttachment && bits==4 && !producer.serial());
    };
    state.rt.cview[0].base_level=1;invalid();state.rt.cview[0].base_level=0;
    state.rt.cview[0].nlevels=2;invalid();state.rt.cview[0].nlevels=1;
    state.rt.cview[0].min_layer=1;invalid();state.rt.cview[0].min_layer=0;
    state.rt.cview[0].nlayers=2;invalid();state.rt.cview[0].nlayers=1;
    state.rt.cview[0].format=63;invalid();state.rt.cview[0].format=37;
    state.rt.cview[0].target=4;invalid();state.rt.cview[0].target=1;
    t.d.levels=2;invalid();t.d.levels=1;
    t.L.layers=2;invalid();t.L.layers=1;
    // Float requires exact coverage and a full active rectangle.
    t.d.format=63;state.rt.cview[0].format=63;im->source.d.format=63;im->fmt=122;
    note_fxaa(false);assert(reason==Diag::ProducerCoverage && !producer.serial());
    assert(shadow.serial()==17 && shadow.draw()==9);
    assert(shadow.mismatch(8,9,im.get(),true,4096,4096,5,7)==0);
    state.viewport.width=99;note_fxaa(true);assert(reason==Diag::ProducerViewport && !producer.serial());
    state.viewport.width=100;note_fxaa(true);assert(reason==Diag::ProducerCoverage && !producer.serial());
    assert(shadow.serial()==17);
    t.d.format=37;state.rt.cview[0].format=37;im->fmt=37;
    note_fxaa(true);assert(reason==Diag::ProducerViewImage && !producer.serial());
    im->source.d.format=37;im->source.mem=(void*)uintptr_t(8192);
    note_fxaa(true);assert(reason==Diag::ProducerViewImage && !producer.serial());
    im->source.mem=t.mem;im->source.L.size=4095;
    note_fxaa(true);assert(reason==Diag::ProducerViewImage && !producer.serial());
    im->source.L.size=t.L.size;im->layers=2;note_fxaa(true);assert(reason==Diag::ProducerViewImage && !producer.serial());
    im->layers=1;im->width=99;note_fxaa(true);assert(reason==Diag::ProducerViewImage && !producer.serial());
    im->width=100;im->samples=2;note_fxaa(true);assert(reason==Diag::ProducerViewImage && !producer.serial());
    im->samples=1;note_fxaa(true);assert(reason==Diag::ProducerCoverage && !producer.serial());
    state.rt.has_cview[0]=false; state.mask.mask=15;
    images.clear(); note_fxaa(true); assert(reason==Diag::ProducerImage);
    images.emplace(17,im); pool_ok=false; note_fxaa(true); assert(reason==Diag::ProducerPool);
    pool_ok=true; im->source.mem=nullptr; note_fxaa(true); assert(reason==Diag::ProducerCoverage && !producer.serial());
    im->source.mem=(void*)uintptr_t(4096);
    pool_ok=true; note_fxaa(false); assert(reason==Diag::ProducerCoverage && !producer.serial());
    note_fxaa(true); assert(reason==Diag::ProducerCoverage && !producer.serial());
    fx.fsr_output_written=false;note_fxaa(true);assert(reason==Diag::ProducerCoverage && !producer.serial());
    fx.fsr_output_written=true;
    producer.record(17,8,9,4096,4096,5);
    requested=false; emitted=0; state.rt.n=2; note_fxaa(true);
    assert(!emitted && producer.serial()==17);
    requested=true; fx.key="other"; note_fxaa(true);
    assert(!emitted && producer.serial()==17);
}
'''
        with tempfile.TemporaryDirectory(prefix="fsr-diag-test-") as directory:
            executable = str(Path(directory) / "producer")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                 "-Werror", *SANITIZERS, "-I", str(ENGINE), "-x", "c++", "-", "-o", executable],
                input=code, text=True, check=True,
            )
            subprocess.run([executable], check=True)

    def test_actual_consumer_function(self):
        source = SOURCE.read_text()
        body = section(source, "VkImageView fsr_probe_input(", "\n#endif\nvoid descriptors(")
        harness = (ENGINE / "tests/fsr_input_diagnostics_harness.cpp").read_text()
        marker = "// INJECT_PRODUCTION_FUNCTION"
        self.assertEqual(harness.count(marker), 1)
        code = harness.replace(marker, body)
        with tempfile.TemporaryDirectory(prefix="fsr-diag-input-") as directory:
            executable = str(Path(directory) / "input")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                 "-Werror", *SANITIZERS, "-I", str(ENGINE), "-x", "c++", "-", "-o", executable],
                input=code, text=True, check=True,
            )
            subprocess.run([executable], check=True)

    def test_actual_preflight_function(self):
        source = SOURCE.read_text()
        body = section(source, "bool preflight_draw() {", "\nconst char *preflight_reason_name(")
        harness = (ENGINE / "tests/fsr_preflight_diagnostics_harness.cpp").read_text()
        marker = "// INJECT_PRODUCTION_PREFLIGHT"
        self.assertEqual(harness.count(marker), 1)
        with tempfile.TemporaryDirectory(prefix="fsr-diag-preflight-") as directory:
            executable = str(Path(directory) / "preflight")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                 "-Werror", *SANITIZERS, "-I", str(ENGINE), "-x", "c++", "-", "-o", executable],
                input=harness.replace(marker, body), text=True, check=True,
            )
            subprocess.run([executable], check=True)


if __name__ == "__main__":
    unittest.main()
