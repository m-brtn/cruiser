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
const field = new Float32Array(width * height);
for (let row = 0; row < height; ++row) {
    for (let col = 0; col < width; ++col) {
        const x = (col + .5) / scale - 3, y = (row + .5) / scale - 3;
        let inside = false, nearest = Infinity;
        for (const [[ax, ay], [bx, by]] of edges) {
            const dx = bx - ax, dy = by - ay;
            if ((ay > y) !== (by > y) && x < ax + dx * (y - ay) / dy) inside = !inside;
            const t = Math.min(1, Math.max(0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)));
            const u = x - ax - t * dx, v = y - ay - t * dy;
            nearest = Math.min(nearest, u * u + v * v);
        }
        field[row * width + col] = Math.sqrt(nearest) * (inside ? 1 : -1);
    }
}

// Soften the glass at the corners without shifting the straight runs. Derive
// the normal from the same rounded field that the shader uses for the bevel.
const radius = Math.round(.55 * scale);
function polish(source, dest, length, count, step, stride) {
    for (let i = 0; i < count; ++i) {
        const start = i * stride;
        const read = x => source[start + step * Math.min(length - 1, Math.max(x, 0))];
        let sum = 0;
        for (let x = -radius; x <= radius; ++x) sum += read(x);
        for (let x = 0; x < length; ++x) {
            dest[start + x * step] = sum / (2 * radius + 1);
            sum += read(x + radius + 1) - read(x - radius);
        }
    }
}
const temp = new Float32Array(field.length);
for (let pass = 0; pass < 3; ++pass) {
    polish(field, temp, width, height, 1, width);
    polish(temp, field, height, width, width, 1);
}
const pixels = Buffer.alloc(width * height * 4);
for (let row = 0; row < height; ++row) {
    for (let col = 0; col < width; ++col) {
        const p = row * width + col, j = 4 * p, distance = field[p];
        const nx = col && col + 1 < width ? field[p - 1] - field[p + 1] : 0;
        const ny = row && row + 1 < height ? field[p + width] - field[p - width] : 0;
        const normal = 127 / (Math.hypot(nx, ny) || 1);
        pixels[j] = Math.round(128 + nx * normal);
        pixels[j + 1] = Math.round(128 + ny * normal);
        pixels[j + 2] = Math.round(255 * (.18 + .16 * Math.min(1, Math.abs(distance) / .48)));
        pixels[j + 3] = Math.round(255 * Math.max(0, Math.min(1, .5 + distance / 3.2)));
    }
}
execFileSync("ffmpeg", ["-v", "error", "-f", "rawvideo", "-pixel_format", "rgba",
    "-video_size", width + "x" + height, "-i", "-", "-frames:v", "1", "-y", "assets_src/menu/emblem.png"],
    {input: pixels});
