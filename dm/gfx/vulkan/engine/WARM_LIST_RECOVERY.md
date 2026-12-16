# Graphics warm-list recovery

Scope: `vk-pipeline-list.bin` only. No driver pipeline-cache, compute-list,
shader semantic, GPU ownership, capture or settings changes.

## Contract

`xbg_warm_list.{h,cpp}` contains the production framing scanner and persistence
implementation used by `warm::start` and the standalone fault tests. The
little-endian record format and its limits are unchanged: magic `0x57504c58`,
at most five stage keys of at most 256 bytes, at most 4096 words. The file
admission limit remains **strictly below 64 MiB**. Depth remapping and
descriptor-layout invalidation remain renderer operations, after scanning.

Healthy existing files are read, not rewritten, truncated, renamed or synced
at startup. Raw prefix bytes are not regenerated from decoded/remapped records.
Empty existing files remain valid empty lists and are not reseeded.

### Bounded materialization and duplicate records

Baseline `9af1ffc` remapped and deduplicated each record immediately. The first
helper version instead materialized all raw records before renderer deduplication,
which could retain millions of objects from a near-limit duplicate-heavy file.

The scanner now validates a record using fixed-size key spans and indexes exact
raw word-byte views before constructing any owning `Record`, strings or vectors.
Only the first record for each exact word sequence is materialized; keys/stage
counts do not participate in this equality, matching baseline selection. The
views never escape the scan; returned keys/words own their storage. Duplicate
records incur no per-record heap allocation or index growth.

The renderer still applies depth remapping and deduplication afterwards, without
any renderer edits. This preserves first-record-by-remapped-words selection:
identical raw words remap identically, and removing later exact duplicates
cannot remove the earliest member of any remapped equivalence class. Different
raw words that alias only after remapping still reach that renderer check. The
`depth24-remapped` diagnostic now counts materialized raw-unique records that
are remapped, not discarded exact duplicates; it is not a raw-file record count.

`valid_bytes` and `framed_records` advance for **every** complete record,
independently of retention. Deduplication never compacts a healthy file or
changes the raw boundary used by append/recovery. Malformed suffixes still stop
framing at the last complete record and are preserved as described below.

Optional decoded retention is additionally bounded to 65,536 records and a
64 MiB logical record/object/payload budget (`MaxRetainedRecords`,
`MaxRetainedBytes`). The byte budget accounts for `Record`, stage-string objects,
key bytes/terminators and word bytes; it is **not** an RSS/PSS limit and excludes
the raw input, allocator bookkeeping, vector spare capacity and view-index
overhead. The separate record cap bounds those per-record overheads as well.

Budget exhaustion sets `Scan::error=EFBIG`. Allocation failure sets `ENOMEM`;
the scanner then continues framing without materializing more records. Raw
buffer allocation failure is also a checked read error. `Store::start` reports
`scan-materialize` and disables persistence before **any** repair, even if a
malformed suffix also exists. Already retained first representatives may still
warm, but the entire live file stays untouched. A seed materialization error
reports `seed-scan-materialize` before creating a live file. These are resource
errors, never permission to truncate a valid but partially materialized list.
Lists beyond these retention budgets use optional partial warming and normal
runtime pipeline creation, rather than unbounded startup retention.

### Read-only warming

The original `warm::start` (`9af1ffc`) opened the list with `fopen(..., "rb")`.
Requiring a successful `O_RDWR` open regressed readable but non-writable lists.
After `O_RDWR` fails with `EACCES` or `EROFS`, the store now tries `O_RDONLY`,
retaining `O_NOFOLLOW`, `O_CLOEXEC` and `O_NONBLOCK`. A failed read-only fallback
never permits creation or seeding, even if its error is `ENOENT`.

The read-only descriptor must acquire the same lifetime, nonblocking exclusive
`flock` **before reading**. This excludes a cooperating active writer and prevents
a cooperating writer starting while this store is open. If the platform cannot
lock the read-only descriptor, loading fails closed instead of reading unlocked.
Regular-file, size, complete-read and path/inode checks still apply.

On successful read/scan, complete prefix records remain available for warming.
The persistence result is explicitly `blocked`, with stage `read-only` or
`read-only-unparsed` and the original write-open errno. The renderer already
logs that result with `persistence=0` and consumes the loaded records regardless.
This path cannot create a backup, repair/truncate, sync or write, even for a
malformed suffix. All original bytes stay at the live path; `flush` refuses work.
Read/stat/identity failures expose no decoded records and report their own error.

### Startup damage

After a checked full read, the scanner exposes the last complete raw record
boundary. On a rejected suffix the helper:

1. Exclusively creates `<list>.unparsed` and copies the **entire original**,
   including any unknown bytes and records hidden after the first framing error.
2. Checks copy completion, backup `fsync`, close and parent-directory `fsync`.
3. Checks live path/inode/size again, truncates the live inode to the valid
   boundary and checks its `fsync`.
4. Only then permits runtime writes and logs `repaired-preserved`.

The backup is a separate copy, not a hard link. Thus truncating the live inode
does not destroy evidence. Unlike replacement-by-rename, keeping the inode also
keeps its advisory lock. No post-truncate directory publication is required.
All these synchronization operations are **startup repair only**.

Any failed barrier reports its stage and errno and disables list persistence
for this session. Successfully decoded prefix records may still warm pipelines;
normal runtime pipeline creation remains available. A truncate/sync error may
leave the live prefix shortened, but the original has already been preserved.

The one backup slot is never overwritten, deleted or treated as an automatic
restore source. An occupied slot (including an incomplete copy from a prior
interruption) blocks another repair, retaining both files for explicit offline
inspection/relocation. There is no accumulating backup-name loop. During repair,
the original plus backup use less than 128 MiB of logical file bytes; physical
allocation/filesystem metadata are not predicted.

Unrecovered open errors, stat/read errors, premature EOF, nonregular files, symlinks, path replacement
and oversize files are not successful empty loads. They block persistence without
truncation. Only `ENOENT` permits creating a missing list. An optional seed is
fully read, size/framing checked and closed before creating the live list.
Seed writing then uses the same fixed-offset retry protocol as ordinary records.
An interrupted first-launch seed can leave only its complete prefix for the next
boot; no whole-seed atomicity or durability guarantee is claimed.

### Same-process short writes

The store keeps a fixed complete-record boundary and one immutable in-flight
batch. Newer records remain in a separate pending vector. Unbuffered `pwrite`
uses the batch's original offset; **`O_APPEND` is never used**.

Positive short writes and `EINTR` are handled. After `ENOSPC`, `EDQUOT` or
`EAGAIN`, a later maintenance pass verifies that the observed tail is a prefix
of that same batch, then rewrites the identical batch at the same offset.
It never appends the batch after its own partial bytes or interleaves newer work.
Unexplained tail bytes, read errors, identity changes, zero-progress writes and
other write errors (including `EIO`) disable persistence rather than overwriting
unexplained contents or pretending to have recovered a failing filesystem.

Runtime completion means **kernel-written, not power-loss durable**. There is
no runtime `fsync`, `fdatasync`, `O_SYNC` or new background writer. Close errors
and abandoned work are reported at shutdown. The same best-effort durability
limitation applies to ordinary recording and seeds; the helper does not promise
acknowledged-record survival across power loss.

Maintenance runs every 300 presents independently of driver-cache dirtiness.
Shutdown explicitly flushes the in-flight and pending batches before closing.
The existing graphics executor/mutex owns all calls; warm workers do not mutate
persistence state. A lifetime, nonblocking `flock` excludes another cooperating
writer. Noncooperating external modification/import of an active file is not
supported; detected inode/size/content changes fail closed. No renderer mutex
is transferred to the driver-cache saver.

Pending plus in-flight serialized bytes are capped below 64 MiB; newer optional
records are declined with one queue-full warning per initialization. A write
that would reach/exceed the file admission limit blocks further persistence
instead of growing a file the loader will reject. There is no eviction of live
graphics resources and no PSS/GPU-memory accounting change.

### Platform and integrity limits

Directory synchronization must actually succeed on the filesystem in use.
Unsupported directory sync (for example `EINVAL`) is a reported repair failure,
not silently accepted durability. These POSIX operations compile for Android
API 31/arm64; host fault tests are not Android filesystem/power-cut measurements.
Darwin `fsync` does not provide Apple's stronger `F_FULLFSYNC` media-flush
contract; that stronger cross-platform guarantee is **not** claimed here.

Framing is not a checksum. Payload bit changes, changed keys and corruption that
happens to form valid records are undetectable by this format and are not
repaired. Unknown but structurally bounded payloads are passed through to the
existing semantic checks. The scanner never searches forward for another magic
or calls a structurally valid prefix "uncorrupted". A format migration,
checksums, automatic evidence removal and stronger durability are separate work.

## Validation

No Vulkan instance, game files, device or private/generated host headers needed:

```sh
python3 -B dm/gfx/vulkan/engine/tests/test_warm_list.py
WARM_LIST_SANITIZE=1 python3 -B dm/gfx/vulkan/engine/tests/test_warm_list.py
python3 -B dm/gfx/vulkan/engine/tests/pipeline_recovery_test.py
python3 -B dm/gfx/vulkan/engine/tests/pipeline_memo_source_test.py
python3 -B dm/gfx/vulkan/engine/tests/compute_create_timing_wiring_test.py
python3 -B dm/gfx/vulkan/engine/tests/source_structure_test.py
python3 -B dm/tools/tests/test_warm_seed.py
```

The C++ tests link the actual helper, use only synthetic bytes in a temporary
directory, and inject syscall failures through the production I/O boundary.
They cover every truncation/partial-write offset of a record, repeated failures
and newer queued work, interrupted-write reopening, malformed framing, exact
evidence preservation, startup read/stat/EOF/oversize failures, all repair
barriers, occupied evidence, writer exclusion/path replacement, seed failures,
close failures and unchanged healthy bytes/inode/mtime. Injected `O_RDWR`
`EACCES`/`EROFS` tests cover healthy, malformed and empty read-only loads,
read/EOF/stat/size/identity failures, failed fallback without creation, symlink
refusal and writer exclusion in both directions. They explicitly assert
no runtime synchronization and preserve parseable corruption as a limitation.
The runner's source assertions only check integration; they are not substitutes
for those behavioral tests.

The scanner regression uses a 67,108,860-byte synthetic input containing
5,592,405 complete tiny duplicate records. Both normal and ASan/UBSan runs
retained one record and measured **3 allocation calls / 96 requested bytes**
inside `scan()` on this host. That measurement excludes input construction,
the raw input buffer, allocator overhead and sanitizer memory; it is not device
memory accounting. Tests assert a small constant allocation count/byte total,
not only the final vector size, so materialize-then-compact would fail.

Additional tests cover different shader keys sharing words, logical-byte and
record-count budgets, failure at each materialization allocation site, checked
raw-buffer allocation failure, resource-error preservation for live lists/seeds,
and duplicate-heavy torn-tail recovery with an unchanged raw append boundary.
The runner reads and compiles the **unchanged production `remap_depth24`**
function with CPU-only format constants, comparing baseline and new selection
for both record orders, remapping on/off and the depth16-as-D24 exception.
There is no duplicate remapper, Vulkan instance or renderer edit in this test.

Standalone Android engine compilation (temporary build; no APK/game preparation):

```sh
ANDROID_SDK_ROOT=/path/to/sdk python3 -B -c '
from pathlib import Path
import os, subprocess, tempfile
sdk = Path(os.environ["ANDROID_SDK_ROOT"]).resolve()
cmake = str(sdk / "cmake/3.31.6/bin/cmake")
with tempfile.TemporaryDirectory(prefix="xbg-warm-android-") as build:
    subprocess.run([cmake, "-S", "dm/gfx/vulkan", "-B", build, "-G", "Ninja",
        "-DCMAKE_MAKE_PROGRAM=" + str(sdk / "cmake/3.31.6/bin/ninja"),
        "-DCMAKE_TOOLCHAIN_FILE=" + str(sdk / "ndk/29.0.14206865/build/cmake/android.toolchain.cmake"),
        "-DANDROID_ABI=arm64-v8a", "-DANDROID_PLATFORM=android-31",
        "-DCMAKE_BUILD_TYPE=Debug"], check=True)
    subprocess.run([cmake, "--build", build, "--target", "dm_vulkan_engine", "-j2"], check=True)
'
```

Initial validation: all commands passed, including ASan/UBSan and all 23
Android Debug engine build steps. Android emitted five warnings in unrelated
existing renderer code (`bytes`, `sync_submit`, `support_cache`, `wait_fence`,
`gpu_poll_complete`); they were not modified. No device, power-loss, storage
latency or frame-time improvement has been measured. Normal writes still occur
on the graphics executor; this is a correctness fix, not a performance claim.

Read-only compatibility follow-up: reran `test_warm_list.py` normally and with
`WARM_LIST_SANITIZE=1`, `git diff --check`, and the standalone Android Debug
compile above. All passed (23 Android steps, the same five existing warnings).
The injected permission errors do not require a read-only mount or device.
Only the helper, its C++ fault tests and this document changed in that follow-up;
the renderer's existing diagnostic/record-consumption path needed no edits.

Duplicate-allocation follow-up: the focused normal and ASan/UBSan commands and
the standalone Android Debug engine compile passed again (23 build steps and
the same five unrelated warnings). Changes are limited to the graphics-list
helper/header, scanner regression test, focused runner and this document.
`xbg_game.cpp` and other streams were not edited.
