# Debug provenance window

The existing `xbg_game_provenance` interface remains default-off. For an Android
native **Debug** build only, `-DDM_ANDROID_PROVENANCE_WINDOW=ON` additionally
compiles `xbg_game_provenance_window(path, first, count)`. The default and
release builds do not compile the selector; the CMake option rejects release.
For Gradle, pass `-PdmProvenanceWindow=1` to an isolated debug build.
Packaging a prebuilt JNI library bypasses this CMake check; never package a
diagnostic-enabled prebuilt library in a release.

The Android trigger polls for `provenance-window.request` under the app's
internal files directory, never the shader directory. It accepts only the
verified process's standard private files path and an app-owned regular file;
unexpected paths and symlinks are refused. Create a file containing
`FIRST COUNT\n` (decimal, count 1–64), then atomically rename it to the request
name. It makes one attempt per process, after a successful present has released
the presenter locks. The exclusive output is `provenance-window.txt` in the
same directory; an existing output prevents capture. Both files and the log
are private. Do not copy them to external storage or share them.

Instead of an ordinal, the same request can contain
`shader HEX16 COUNT\n`, where `HEX16` is a 16-character lowercase fragment
control key and count is 1–64. Supply the desired key explicitly; no
game-specific key is compiled into the selector. On the next full frame this
searches the first 100,000 eligible draw invocations and begins the window at
the **first** matching bound fragment shader, before its draw preflight. It
then records that invocation and up to `COUNT-1` following invocations in the
same frame. No earlier resource history is included. Each selected `DRAW`
includes its then-bound `fragment` key (`none` if absent); `BIND` and `IMAGE`
records retain the existing semantics and limits. It does not record pixels.

Shader-window `STOP` adds `matched` and `searchComplete`. A normal frame end
without a match has `matched=0 searchComplete=1 windowComplete=0`; it means
only that no eligible invocation with that key was observed in the searched
frame. `SCAN_LIMIT` means the next invocation exceeded the search budget and
sets `searchComplete=0`. A match sets `searchComplete=1`, but the window
itself is complete only when `windowComplete=1`, its STOP is valid, and the
close log says `io=OK`. A short frame, event/text limit, failure, shutdown, or
missing/malformed STOP remains incomplete. Searching stops at the first
match; this is not a full-frame inventory or a GPU execution/completion trace.
An invocation can be skipped or fail after selection, and bindings or
attachments can reflect declarations rather than completed work.

Call the new function only from the same-thread synchronous `cfg.present`
callback, after the presenter has released its render/window locks. It arms the
next complete frame just like the existing API. The path must be a new private
file; existing files are not overwritten. Use a unique file for each trace.
`first` is a 1-based ordinal and `count` is 1–64; overflow is rejected.

An ordinal is a nonempty backend draw invocation (including decoded indirect
draws), not a Vulkan draw or a GPU completion. An invocation may later be
skipped, expanded, or fail. The slice starts before the selected invocation's
preflight and ends immediately before the invocation after the selected
window, or at the present. Events between draws, including dispatches, clears,
and empty-draw preflight, can appear in the slice; do not attribute every event
to the most recent draw. Event order is CPU logging order, not GPU completion
order. Events and resource history outside the slice are omitted.
While armed, existing provenance disables some renderer fast paths, including
before the selected ordinal. Diagnostic timing is not representative.

Each trace has `frameComplete=0`: **it is never a full-frame trace**.
`windowComplete=1` means only that all requested ordinals were reached and
the trace closed normally (`END` or `WINDOW_END`) within the existing 2,048
event / 256 KiB bounds. A shorter frame, limit, IO error, shutdown, overflow,
or missing/malformed STOP is incomplete. An IO failure can prevent STOP from
being written; check the diagnostic close log as well. The metadata includes
addresses and must remain private.

No scene/UI boundary or absence of UI can be inferred from this diagnostic
alone. Frame selection, runtime behavior, and visual separation still require
authorized device captures and separate validation.
