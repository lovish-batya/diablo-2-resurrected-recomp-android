// Fixture lines are compared to the C++ reference by synthetic-demo-compare.py.
if (typeof require === "function") {
    require("./synthetic-demo-filter.js");
    globalThis.print = console.log;
} else {
    load("synthetic-demo-filter.js");
}
function check(condition, message) { if (!condition) throw Error(message); }
function fixture(w, h) {
    const data = new Float32Array(w * h * 4);
    for (let p = 0; p < w * h; ++p) {
        for (let c = 0; c < 4; ++c) data[4 * p + c] = ((4 * p + c) * 13 + 7) % 17 / 16;
        if (p % 7 === 0) data[4 * p + 3] = 0;
    }
    return data;
}
const edge = new Float32Array([0, 0, 0, 1, 0.25, 0.25, 0.25, 0.5,
                               0.75, 0.75, 0.75, 0.5, 1, 1, 1, 1]);
check(SyntheticSharpen.sharpen(edge, 4, 1, 0) === edge, "zero did not bypass");
const sharpened = SyntheticSharpen.sharpen(edge, 4, 1, 1);
check(sharpened[4] === 0.21875 && sharpened[8] === 0.78125, "weighted edge mismatch");
check(sharpened[7] === 0.5 && sharpened[11] === 0.5, "alpha changed");
check(edge[4] === 0.25 && edge[8] === 0.75, "input changed");
const hidden = new Float32Array([0.2, 0.6, 0.8, 0, 0.5, 0.5, 0.5, 1]);
const hiddenOut = SyntheticSharpen.sharpen(hidden, 2, 1, 1);
for (let i = 0; i < hidden.length; ++i) check(hidden[i] === hiddenOut[i], "transparent neighbor changed result");
let rejected = false;
try { SyntheticSharpen.sharpen(edge, 4, 1, 1.1); } catch (_) { rejected = true; }
check(rejected, "invalid strength accepted");
print("PASS synthetic JS edge/alpha/bypass checks");
for (const [w, h] of [[1,1], [1,5], [5,1], [7,5], [13,11]]) {
    const src = fixture(w, h);
    for (const strength of [0, 0.35, 1]) {
        const out = SyntheticSharpen.sharpen(src, w, h, strength);
        for (let p = 0; p < w * h; ++p) {
            check(out[4 * p + 3] === src[4 * p + 3], "alpha not preserved");
            for (let c = 0; c < 3; ++c)
                check(out[4 * p + c] >= 0 && out[4 * p + c] <= 1, "color out of range");
            print("PIXEL " + Array.from(out.slice(4 * p, 4 * p + 4), x => x.toPrecision(9)).join(" "));
        }
    }
}
