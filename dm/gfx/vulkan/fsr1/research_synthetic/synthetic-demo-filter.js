// CPU implementation of the disconnected GLSL prototype, not GPU execution.
// Input is finite normalized straight-alpha RGBA in the input's numeric space.
(function (root) {
    "use strict";
    function sharpen(scene, width, height, strength) {
        if (!(scene instanceof Float32Array) || !Number.isSafeInteger(width) ||
            !Number.isSafeInteger(height) || width <= 0 || height <= 0 ||
            scene.length !== width * height * 4 ||
            !Number.isFinite(strength) || strength < 0 || strength > 1)
            throw new RangeError("Invalid image or strength");
        // True identity bypass: the browser can draw the original scene directly.
        if (strength === 0) return scene;
        const out = new Float32Array(scene);
        for (let y = 0; y < height; ++y) {
            for (let x = 0; x < width; ++x) {
                const p = 4 * (y * width + x);
                const a = scene[p + 3];
                if (a === 0) continue;
                const neighbors = [
                    4 * (y * width + Math.max(x - 1, 0)),
                    4 * (y * width + Math.min(x + 1, width - 1)),
                    4 * (Math.max(y - 1, 0) * width + x),
                    4 * (Math.min(y + 1, height - 1) * width + x)
                ];
                for (let c = 0; c < 3; ++c) {
                    const center = scene[p + c];
                    let delta = 0, lo = center, hi = center;
                    for (const n of neighbors) {
                        const na = scene[n + 3];
                        if (na > 0) {
                            const value = scene[n + c];
                            delta += Math.min(a, na) * (center - value);
                            lo = Math.min(lo, value);
                            hi = Math.max(hi, value);
                        }
                    }
                    out[p + c] = Math.max(lo, Math.min(hi, center + strength * 0.25 * delta));
                }
            }
        }
        return out;
    }
    root.SyntheticSharpen = Object.freeze({sharpen});
})(globalThis);
