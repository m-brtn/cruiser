// Export the original Saltwind emblem as a linear distance, normal and roughness map.
// Run from the game root with node tools/assets/import_menu_emblem.mjs ../saltmarsh/Library
import {execFileSync} from "node:child_process";
import {readFileSync} from "node:fs";
import {join} from "node:path";

const svg = readFileSync(join(process.argv[2], "icons/emblem.svg"), "utf8");
const path = svg.match(/ d="([^"]+)"/)?.[1];
if (!svg.includes('viewBox="0 0 42 25"') || !path || !/^(\s*M\d+ \d+(H\d+|[L ]\d+ \d+)+Z)+$/.test(path))
    throw new Error("Check the updated Saltwind emblem's view box and contours before export");

// Only straight edges in this artwork. Keep distances in view box units so the
// two sails keep the same bevel even at the sharp point of the smaller sail.
const edges = [];
for (const part of path.trim().split(/Z\s*/).filter(Boolean)) {
    const points = [];
    for (const [, op, x, y] of part.matchAll(/([MLH ])(\d+)(?: (\d+))?/g))
        points.push([Number(x), op === "H" ? points.at(-1)[1] : Number(y)]);
    for (let i = 0; i < points.length; ++i)
        edges.push([points[i], points[(i + 1) % points.length]]);
}

const scale = 16, width = 48 * scale, height = 31 * scale;
const pixels = Buffer.alloc(width * height * 4);
for (let row = 0; row < height; ++row) {
    for (let col = 0; col < width; ++col) {
        const x = (col + .5) / scale - 3, y = (row + .5) / scale - 3;
        let inside = false, nearest = Infinity, nx = 0, ny = 0;
        for (const [[ax, ay], [bx, by]] of edges) {
            const dx = bx - ax, dy = by - ay;
            if ((ay > y) !== (by > y) && x < ax + dx * (y - ay) / dy) inside = !inside;
            const t = Math.min(1, Math.max(0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)));
            const u = x - ax - t * dx, v = y - ay - t * dy;
            if (u * u + v * v < nearest) {
                nearest = u * u + v * v;
                nx = u;
                ny = -v;
            }
        }
        const distance = Math.sqrt(nearest) * (inside ? 1 : -1);
        const j = (row * width + col) * 4;
        const outward = distance ? -127 / distance : 0;
        pixels[j] = Math.round(128 + nx * outward);
        pixels[j + 1] = Math.round(128 + ny * outward);
        pixels[j + 2] = Math.round(255 * (.18 + .16 * Math.min(1, Math.abs(distance) / .48)));
        pixels[j + 3] = Math.round(255 * Math.max(0, Math.min(1, .5 + distance / 6)));
    }
}
execFileSync("ffmpeg", ["-v", "error", "-f", "rawvideo", "-pixel_format", "rgba",
    "-video_size", width + "x" + height, "-i", "-", "-frames:v", "1", "-y", "assets_src/menu/emblem.png"],
    {input: pixels});
