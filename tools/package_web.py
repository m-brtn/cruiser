#!/usr/bin/env python3
"""Packs the archipelago cruise (cmake --preset web -DCRUISER_ISLES=ON) for the website.

    python3 tools/package_web.py [--build build/web] [--out dist/web]

Writes cruiser.html, cruiser.js and two gzip files the page unpacks itself: cruiser.pack (the assets) and
cruiser.code (the WebAssembly). Static hosts seldom compress either, and the page can show one honest progress bar.
The page comes from web/shell.html directly, so a change of the page alone needs no new build.
"""
import argparse
import gzip
import hashlib
import pathlib
import sys

SHELL = pathlib.Path(__file__).resolve().parent.parent / "web/shell.html"

LOADER = """<script>
(async function () {
    if (!navigator.gpu) return;
    var total = @TOTAL@, done = 0;
    async function load(name) {
        var response = await fetch(name + '?v=@VERSION@');
        if (!response.ok) throw new Error(name + ' ' + response.status);
        var counter = new TransformStream({ transform: function (chunk, out) {
            done += chunk.byteLength;
            Module.setStatus('Loading (' + done + '/' + total + ')');
            out.enqueue(chunk);
        } });
        return new Response(response.body.pipeThrough(counter).pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
    }
    Module.setStatus('Loading (0/' + total + ')');
    try {
        var files = await Promise.all([load('cruiser.pack'), load('cruiser.code')]);
        Module.getPreloadedPackage = function () { return files[0]; };
        Module.instantiateWasm = function (imports, receive) {
            WebAssembly.instantiate(files[1], imports).then(function (result) {
                receive(result.instance, result.module);
            }).catch(Module.onAbort);
            return {};
        };
        var script = document.createElement('script');
        script.src = 'cruiser.js?v=@VERSION@';
        document.body.appendChild(script);
    } catch (error) {
        stopped('The download did not finish. Reload the page to try again.');
        console.error(error);
    }
})();
</script>"""


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", type=pathlib.Path, default=pathlib.Path("build/web"))
    parser.add_argument("--out", type=pathlib.Path, default=pathlib.Path("dist/web"))
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    digest = hashlib.sha256()
    total = 0
    for source, name in (("cruiser.data", "cruiser.pack"), ("cruiser.wasm", "cruiser.code")):
        raw = (args.build / source).read_bytes()
        packed = gzip.compress(raw, 9, mtime=0)
        digest.update(raw)
        total += len(packed)
        (args.out / name).write_bytes(packed)
        print(f"{name}: {len(raw) / 2**20:.1f} MiB -> {len(packed) / 2**20:.1f} MiB")
    script = (args.build / "cruiser.js").read_bytes()
    digest.update(script)
    (args.out / "cruiser.js").write_bytes(script)
    page = SHELL.read_text()
    if page.count("{{{ SCRIPT }}}") != 1:
        sys.exit("package_web: web/shell.html has no place for the script")
    loader = LOADER.replace("@TOTAL@", str(total)).replace("@VERSION@", digest.hexdigest()[:12])
    (args.out / "cruiser.html").write_text(page.replace("{{{ SCRIPT }}}", loader))
    print(f"Download: {total / 1e6:.0f} MB")


main()
