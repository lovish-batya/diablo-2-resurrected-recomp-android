# Image slab snapshot

In a CMake Debug build without `NDEBUG`, put `1` in `gfx-image-slab-snapshot`
beside the shader directory (Android: the runtime directory containing
`shaders`). This retains the default threshold of 600 successful presents.
Alternatively use `1 N`, for example `1 3600`, to select a threshold from
1 through 1,000,000. `N` is decimal digits only; leading zeroes are allowed.
The separator is exactly one ASCII space; no other whitespace is accepted
except one optional trailing LF or CRLF. The entire marker is at most 32 bytes
including the newline.

An absent file or exactly `0` (also allowing the optional newline) disables
it. Nonregular files, invalid content, out-of-range values, integer overflow,
and open, read or close errors are explicitly logged and leave it disabled.
The marker is read once at initialization, with no runtime polling; non-Debug
builds omit the diagnostic. Activation logs the selected threshold.

The first normal `NVN PERF` reporting boundary at or after the requested number
of successful presents emits one `NVN IMAGE_SLAB` summary and at most 33 type
lines. `requested_present` and the actual `present` are both logged; a
boundary may occur later than requested. The count includes startup and menus:
select a threshold large enough for the expected session, but a count alone
cannot guarantee the sample is in gameplay. Runs ending before that boundary
produce no snapshot. Collection walks at most 4096
slabs and 16384 free ranges, under the existing graphics mutex; it does not
wait for the GPU, access image contents or change resource lifetime. The walk
and logging still have CPU and lock-hold overhead.

Each type line reports slab count, Vulkan allocation bytes, free-list bytes,
memory-property flags and heap index. Type 32 is the invalid-type bucket.
`truncated=1` means the snapshot is incomplete, including potentially a
partially scanned slab. `overflow=1` means one or more sums saturated at
`UINT64_MAX`. `inconsistent=1` signals an invalid type, null slab, zero-size
slab, malformed/overlapping ranges or a free/live contradiction. These flags
apply to the whole snapshot; type lines also carry their own flags. Treat any
flagged result as incomplete or unreliable; absence of inconsistency is not
a proof of allocator correctness.

Allocated bytes are successful `VkDeviceMemory` slab allocation sizes, including
free space and slabs referenced by in-flight or retiring work. Free bytes are
already part of allocated bytes, not additional usage. Standalone images,
other Vulkan allocations, driver bookkeeping, and host caches are excluded.
The existing live-image requirement counter is neither the standalone total nor
additive to these slab bytes. This is not RSS, PSS, physical residency, or a
measurement of reclaimable memory. Device-local and host-visible flags can both
be present; never add these bytes to RSS/PSS or assume separate physical heaps.

Host-only tests, with no Vulkan device or private data:

```
clang++ -std=c++17 -Wall -Wextra -Werror -UNDEBUG dm/gfx/vulkan/engine/tests/image_slab_snapshot_test.cpp -o /tmp/xbg-image-slab-test
/tmp/xbg-image-slab-test
python3 dm/gfx/vulkan/engine/tests/image_slab_snapshot_wiring_test.py
```
