(function () {
    "use strict";
    const W = 480, H = 272;
    function canvas(w, h) {
        const c = document.createElement("canvas");
        c.width = w; c.height = h;
        return c;
    }
    // Invented vector art, deliberately rendered at low resolution first.
    const low = canvas(120, 68), l = low.getContext("2d");
    const sky = l.createLinearGradient(0, 0, 0, 68);
    sky.addColorStop(0, "#133b59"); sky.addColorStop(0.65, "#b8a58d"); sky.addColorStop(1, "#394253");
    l.fillStyle = sky; l.fillRect(0, 0, 120, 68);
    l.fillStyle = "#e9c585"; l.beginPath(); l.arc(84, 18, 8, 0, Math.PI * 2); l.fill();
    l.fillStyle = "#65727c"; l.beginPath();
    l.moveTo(0, 47); l.lineTo(22, 23); l.lineTo(39, 43); l.lineTo(62, 20);
    l.lineTo(89, 46); l.lineTo(107, 28); l.lineTo(120, 40); l.lineTo(120, 68); l.lineTo(0, 68); l.fill();
    l.fillStyle = "#293d50"; l.fillRect(0, 49, 120, 19);
    l.fillStyle = "#564a45"; l.fillRect(37, 32, 45, 28);
    l.fillStyle = "#302e38"; l.beginPath(); l.moveTo(32, 33); l.lineTo(59, 17); l.lineTo(87, 33); l.closePath(); l.fill();
    l.fillStyle = "#f4d396"; l.fillRect(43, 38, 9, 8); l.fillRect(68, 38, 9, 8);
    l.fillStyle = "#282e37"; l.fillRect(56, 42, 8, 18);
    l.strokeStyle = "#403b3a"; l.lineWidth = 1;
    for (let x = 2; x < 120; x += 8) { l.beginPath(); l.moveTo(x, 58); l.lineTo(x + 5, 68); l.stroke(); }
    l.fillStyle = "#a9b5b0"; l.fillRect(14, 43, 2, 14); l.fillRect(103, 42, 2, 15);

    const scene = canvas(W, H), sc = scene.getContext("2d", {willReadFrequently: true});
    sc.imageSmoothingEnabled = true; sc.drawImage(low, 0, 0, W, H);
    const bytes = sc.getImageData(0, 0, W, H).data;
    const input = new Float32Array(bytes.length);
    for (let i = 0; i < bytes.length; ++i) input[i] = bytes[i] / 255;
    const original = new Float32Array(input);

    // One shared overlay is composited only AFTER each scene image.
    const ui = canvas(W, H), u = ui.getContext("2d");
    u.fillStyle = "#111926"; u.fillRect(0, 0, W, 27);
    u.fillStyle = "#f5f7fb"; u.font = "bold 12px system-ui, sans-serif"; u.fillText("SYNTHETIC UI", 10, 18);
    u.fillStyle = "#82d8c0"; u.fillRect(347, 8, 90, 10);
    u.strokeStyle = "#dce9ef"; u.strokeRect(346.5, 7.5, 91, 11);
    u.fillStyle = "#111926"; u.fillRect(10, 229, 112, 31);
    u.fillStyle = "#f6ca7e"; u.font = "11px system-ui, sans-serif"; u.fillText("DEMO  ·  100 / 100", 17, 249);

    const base = document.getElementById("baseline"), result = document.getElementById("sharpened");
    const baseZoom = document.getElementById("baselineZoom"), resultZoom = document.getElementById("sharpenedZoom");
    const slider = document.getElementById("strength"), label = document.getElementById("strengthValue");
    const filtered = canvas(W, H), fc = filtered.getContext("2d", {willReadFrequently: true});
    function drawSceneAndUI(target, source) {
        const c = target.getContext("2d", {willReadFrequently: true});
        c.clearRect(0, 0, W, H); c.drawImage(source, 0, 0); c.drawImage(ui, 0, 0);
    }
    function drawZoom(target, source) {
        const c = target.getContext("2d");
        c.imageSmoothingEnabled = false;
        c.clearRect(0, 0, target.width, target.height);
        // Includes a synthetic roof and window edge, not any UI.
        c.drawImage(source, 164, 112, 120, 60, 0, 0, 360, 180);
    }
    function render() {
        const strength = Number(slider.value);
        label.value = strength.toFixed(2); label.textContent = label.value;
        let output = scene;
        if (strength !== 0) {
            const values = SyntheticSharpen.sharpen(input, W, H, strength);
            const image = fc.createImageData(W, H);
            for (let i = 0; i < values.length; ++i) image.data[i] = Math.round(values[i] * 255);
            fc.putImageData(image, 0, 0);
            output = filtered;
        }
        drawSceneAndUI(base, scene); drawSceneAndUI(result, output);
        drawZoom(baseZoom, scene); drawZoom(resultZoom, output);
    }
    let pending = false;
    slider.addEventListener("input", function () {
        if (!pending) {
            pending = true;
            requestAnimationFrame(function () { pending = false; render(); });
        }
    });
    render();

    // Opt-in browser smoke test uses only generated pixels and DOM state.
    if (new URLSearchParams(location.search).has("test")) {
        const status = document.getElementById("demoTest");
        try {
            if (SyntheticSharpen.sharpen(input, W, H, 0) !== input) throw Error("zero is not a bypass");
            slider.value = "0"; render();
            const a = base.getContext("2d").getImageData(0, 0, W, H).data;
            const b = result.getContext("2d").getImageData(0, 0, W, H).data;
            for (let i = 0; i < a.length; ++i) if (a[i] !== b[i]) throw Error("zero output mismatch");
            slider.value = "1"; render();
            const after = result.getContext("2d").getImageData(0, 0, W, H).data;
            let changed = 0;
            for (let y = 27; y < 220; ++y) for (let x = 0; x < W; ++x) {
                const i = 4 * (y * W + x);
                if (a[i] !== after[i] || a[i + 1] !== after[i + 1] || a[i + 2] !== after[i + 2]) ++changed;
            }
            if (!changed) throw Error("strength one did not change any synthetic scene pixels");
            for (let i = 0; i < 4 * W * 27; ++i)
                if (a[i] !== after[i]) throw Error("opaque shared UI bar changed");
            for (let i = 0; i < input.length; ++i)
                if (input[i] !== original[i]) throw Error("filter modified its input");
            slider.value = "0.35";
            slider.dispatchEvent(new Event("input", {bubbles: true}));
            requestAnimationFrame(function () {
                if (label.textContent !== "0.35") {
                    status.dataset.result = "fail";
                    status.textContent = "FAIL: slider input did not update the view";
                    return;
                }
                slider.value = "0.8"; render();
                status.dataset.result = "pass";
                status.textContent = "PASS: browser zero bypass, visible scene change (" + changed +
                    " pixels), shared opaque UI bar, unchanged input, and slider input.";
            });
        } catch (e) {
            status.dataset.result = "fail";
            status.textContent = "FAIL: " + e.message;
        }
    }
})();
