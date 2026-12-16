# GPASS draw classes

This is a local, opt-in CPU diagnostic, not a graphics optimization. Place a
file named `gfx-pass-profile-classes` containing `1` beside the existing
`gfx-pass-profile` marker (in the parent of the configured shader directory).
Both markers are required; the ordinary profiler controls sampling. The
`NVN GCLASS marker=... requested=... enabled=...` startup line shows the
marker status and effective state. A missing marker is normal and off. Valid
contents are `1` (on) or `0` (off), optionally followed by LF or CRLF;
malformed contents and open, read, or close errors are reported and remain
off. Remove the classes marker to disable it. No setting is changed
automatically.

For each completed, available graphics GPASS interval, `NVN GCLASS` class
lines and one summary carry the same `frame`, frame-local `slot`, physical
`ring`, and interval `i` as the corresponding GPASS line. A class consists of
copied VS/FS control-key digests (or `none`), a presence bitmask for graphics
stages 1–3, and declared depth test/write/function, stencil test, depth bounds,
blend-enable and color-mask state. This is not a complete pipeline key. In
particular, other shader stages are identified by presence only. Declared
state need not equal effective attachments, coverage, or the final Vulkan
color mask. Digests do not prove shader semantics.

`draws` counts encoded guest draw calls; `verts` counts the post-expansion
vertex or index count times instances. The latter is not a unique-vertex,
invocation, fragment, or work count. A quad expanded into indices is counted
using its expanded index count. Backend clear draws are excluded, matching
the GPASS draw counters.

Each pass stores at most 32 classes. New classes after the limit and invalid
shader keys go to `other_draws`/`other_verts`; existing classes continue to
accumulate. `class_overflow` indicates capacity loss and `invalid_draws`
counts invalid identities. Counters wrap modulo 2^64 and
`arithmetic_overflow` reports a wrap during accumulation. The checked sum of
class buckets plus `other` is compared with the recorded totals:
`sum_overflow` indicates a wrap while summing and `buckets_match` is false
if either sum overflows or differs. `reconciled` also requires no accumulation
wrap and that both recorded totals match the GPASS counter differences.
Reconciliation does not mean individual classes are complete when overflow or
invalid draws occurred. `available=0 reason=allocation` means the bounded
allocation failed and no histogram was recorded.

Records are logged only when the existing timestamp pair is complete and
available after its slot's fence; missing intervals have no class lines. Check
the GPASS slot summaries for skipped, incomplete, and unavailable records.
Slot reuse clears the owned metadata. No GPU objects, addresses, resource
contents, provenance, or raw capture are retained by this diagnostic.

When enabled it allocates one fixed-size histogram per recorded graphics
interval, performs up to 32 linear key comparisons per encoded draw, and logs
up to 33 lines per interval. The existing profiler limits query pairs to 512
per sampled frame and has two physical slots; records can remain allocated
until slot reuse. Enabled CPU cost, logging perturbation, and memory use have
not been measured on a device. Timestamp spans remain overlapping, not
exclusive class costs; histograms do not time classes or establish pass roles.
