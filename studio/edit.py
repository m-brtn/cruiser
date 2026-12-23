"""Edit freshly captured takes without holding a whole film on disk."""

import math
import subprocess as sp
import wave
from concurrent.futures import ThreadPoolExecutor

import capture as cap
import numpy as np
from PIL import Image, ImageDraw, ImageFont


def game_data(cuts, recording, starts):
    """The gauges use the simulated motion. Preserve contact flags on rotation."""
    _, values = recording
    flight = cuts[0].take == "flight"
    rows = []
    for cut in cuts:
        first = cap.samples(cut, recording)
        starts[cut.shot] = first
        for frame in range(first, first + cut.frames):
            raw = np.asarray(
                [values.get(frame + d, values[frame])[2:] for d in (-2, -1, 0, 1, 2)]
            )
            raw[:, 4] = np.rad2deg(np.unwrap(np.deg2rad(raw[:, 4])))
            smooth = np.average(raw, axis=0, weights=(1, 2, 3, 2, 1))
            if flight:
                smooth[11:] = raw[2, 11:]
            rows.append(smooth)
    data = np.array(rows)
    data[:, 4] = np.rad2deg(np.unwrap(np.deg2rad(data[:, 4])))
    if flight and not np.any((data[:, 11] == 0) & (data[:, 15] == 0)):
        raise ValueError(
            "Both floats must clear the water before the end of the flight take"
        )
    return data


def picture(work, film, preview, take, shot, i):
    size = cap.resolution(film, take, preview)
    path = work / take / cap.filename(shot, i)
    im = Image.frombytes("RGB", size, path.read_bytes())
    if size != cap.MASTER:
        im = im.resize(cap.MASTER, Image.Resampling.LANCZOS)
    return im


def process_take(work, film, cuts, recordings, preview, starts, board):
    take = cuts[0].take
    if film == "demo":
        from demo.overlay import grade

        data = game_data(cuts, recordings[take], starts)
    else:
        from promo.grade import grade

        for cut in cuts:
            ids, _ = recordings[take]
            starts[cut.shot] = ids[cap.filename(cut.shot, cut.first)]
            if cut.shot == "sunset":
                starts["moon"] = recordings["lunar"][0][cap.filename("moon", 144)]
            for i in cut.indices():
                source, name, index = cut.source(i)
                mapping, signals = recordings[source]
                if signals[mapping[cap.filename(name, index)]][0] <= 0:
                    raise ValueError(f"Camera reached water at {name} {index}")
    offset = 0
    for cut in cuts:

        def compose(i, cut=cut, offset=offset):
            image = picture(work, film, preview, *cut.source(i))
            if film == "demo":
                return grade(image, take.title(), cut.shot, i - cut.first, offset, data)
            moon = (
                picture(work, film, preview, "lunar", "moon", i)
                if cut.shot == "sunset" and 83 < i < 144
                else None
            )
            return grade(image, take, cut.shot, i, moon)

        if preview:
            board[cut.shot] = [
                compose(i).resize((480, 216), Image.Resampling.LANCZOS)
                for i in cut.samples()
            ]
        else:
            encode(work / (cut.shot + ".mp4"), cut, compose, film)
        offset += cut.frames


def encode(path, cut, compose, film):
    print(f"  Edit {cut.shot} · {cut.frames} frames", flush=True)
    quality = "16" if film == "demo" else "15.6"
    args = [
        "ffmpeg",
        "-v",
        "error",
        "-xerror",
        "-n",
        "-f",
        "rawvideo",
        "-pix_fmt",
        "rgb24",
        "-s",
        "3840x1728",
        "-framerate",
        "24",
        "-i",
        "-",
        "-vf",
        "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
        "-colorspace",
        "bt709",
        "-color_primaries",
        "bt709",
        "-color_trc",
        "bt709",
        "-c:v",
        "libx264",
        "-preset",
        "fast",
        "-threads",
        "6",
        "-an",
        "-crf",
    ]
    with sp.Popen([*args, quality, path], stdin=sp.PIPE) as encoder:
        with ThreadPoolExecutor(3) as pool:
            indices = cut.indices()
            for start in range(0, len(indices), 6):
                for frame in pool.map(compose, indices[start : start + 6]):
                    encoder.stdin.write(frame.tobytes())
        encoder.stdin.close()
        if encoder.wait():
            raise RuntimeError(f"Encoding failed for {cut.shot}")


def storyboard(dest, board, cuts):
    canvas = Image.new("RGB", (1488, len(cuts) * 268 + 26), "#07191e")
    label = ImageFont.truetype("/System/Library/Fonts/HelveticaNeue.ttc", 20)
    draw = ImageDraw.Draw(canvas)
    frame = 0
    for row, cut in enumerate(cuts):
        y = row * 268 + 19
        draw.text(
            (16, y),
            f"{frame / cap.FPS:06.2f} s     {cut.take}   /   {cut.shot}     ·     {cut.frames} frames",
            fill="#bce1de",
            font=label,
        )
        for col, im in enumerate(board[cut.shot]):
            canvas.paste(im, (16 + 488 * col, y + 34))
        frame += cut.frames
    canvas.save(dest, quality=94)


def sound_duration(path):
    return float(
        sp.check_output(
            [
                "ffprobe",
                "-v",
                "error",
                "-select_streams",
                "a:0",
                "-show_entries",
                "stream=duration",
                "-of",
                "csv=p=0",
                path,
            ],
            text=True,
        )
    )


def promo_sound(work, cuts, starts, full):
    mix = cap.HERE / "promo" / "mix.m4a"
    if mix.is_file():
        if not math.isclose(sound_duration(mix), 36.25, abs_tol=1 / 24):
            raise ValueError("The Saltwater Rush mix must be 36.25 seconds")
        if cuts == full:
            return ["-i", mix], ["-c:a", "copy"]
        start = sum(c.frames for c in full[: full.index(cuts[0])]) / 24
        length = sum(c.frames for c in cuts) / 24
        return ["-ss", str(start), "-t", str(length), "-i", mix], [
            "-c:a",
            "aac",
            "-b:a",
            "320k",
        ]
    print("Local V11 mix absent. Using synchronized in-game sound.", flush=True)
    # A clean checkout can also make a music-free edit with live engine sound.
    from demo.audio import block, rate, read_wav

    with wave.open(str(work / "game.wav"), "wb") as track:
        track.setparams((2, 2, rate, 0, "NONE", "NONE"))
        for cut in cuts:
            start = starts[cut.shot] * block
            if cut.shot == "sunset":
                # Both cameras have sound over the dissolve. Continue on the
                # moon take after the last frame of the daylight exposure.
                split = (144 - cut.first) * block
                moon = starts["moon"] * block
                day = read_wav(work / cut.take / "take.wav")[start : start + split]
                night = read_wav(work / "lunar" / "take.wav")[
                    moon : moon + cut.frames * block - split
                ]
                data = np.concatenate((day, night))
            else:
                data = read_wav(work / cut.take / "take.wav")[
                    start : start + cut.frames * block
                ]
            if len(data) != cut.frames * block:
                raise ValueError(f"Short audio for {cut.shot}")
            fade = np.linspace(0, 1, 480)[:, None]
            data[:480] *= fade
            data[-480:] *= fade[::-1]
            track.writeframes(np.rint(data * 32768).astype("<i2").tobytes())
    return ["-i", work / "game.wav"], ["-c:a", "aac", "-b:a", "320k"]


def master(work, film, cuts, starts, full):
    edl = work / "edit.txt"
    edl.write_text(
        "".join(
            f"file '{cut.shot}.mp4'\nduration {cut.frames / 24:.9f}\n" for cut in cuts
        )
    )
    chapters = []
    metadata = []
    if film == "demo":
        from demo.audio import mix

        mix(work, cuts, starts, full)
        soundtrack = ["-i", work / "game.wav"]
        codec = ["-c:a", "aac", "-b:a", "320k"]
        if cuts == full:
            chapters = ["-f", "ffmetadata", "-i", cap.HERE / "demo" / "chapters.txt"]
            metadata = [
                "-map_metadata",
                "2",
                "-map_chapters",
                "2",
                "-metadata:s:a:0",
                "language=eng",
                "-metadata:s:v:0",
                "language=eng",
                "-metadata:s:a:0",
                "handler_name=In-game audio",
            ]
    else:
        soundtrack, codec = promo_sound(work, cuts, starts, full)
        metadata = ["-metadata", "title=Cruiser: Saltmarsh — Saltwater Rush"]
    args = ["ffmpeg", "-v", "error", "-xerror", "-n"]
    source = work / "4K.mp4"
    small = work / "Mobile.mp4"
    sp.run(
        [
            *args,
            "-f",
            "concat",
            "-safe",
            "1",
            "-i",
            edl,
            *soundtrack,
            *chapters,
            "-map",
            "0:v:0",
            "-map",
            "1:a:0",
            *metadata,
            "-c:v",
            "copy",
            *codec,
            "-movflags",
            "+faststart",
            source,
        ],
        check=True,
    )
    sp.run(
        [
            *args,
            "-i",
            source,
            *[
                "-map",
                "0:v:0",
                "-map",
                "0:a:0",
                "-map_metadata",
                "0",
                "-map_chapters",
                "0",
                "-vf",
                "scale=1920:864:flags=lanczos",
                "-c:v",
                "libx264",
                "-preset",
                "fast",
                "-crf",
                "18",
                "-threads",
                "8",
                "-pix_fmt",
                "yuv420p",
                "-colorspace",
                "bt709",
                "-color_primaries",
                "bt709",
                "-color_trc",
                "bt709",
                "-maxrate",
                "7600k",
                "-bufsize",
            ],
            "14M" if film == "demo" else "10400k",
            "-c:a",
            "copy",
            "-movflags",
            "+faststart",
            small,
        ],
        check=True,
    )
    expected = sum(c.frames for c in cuts)
    for path in (source, small):
        count = sp.check_output(
            [
                "ffprobe",
                "-v",
                "error",
                "-select_streams",
                "v:0",
                "-show_entries",
                "stream=nb_frames",
                "-of",
                "csv=p=0",
                path,
            ],
            text=True,
        )
        if int(count) != expected or abs(sound_duration(path) - expected / 24) > 0.05:
            raise ValueError(f"Duration mismatch: {path}")


def run(exe, film, selection, preview, work, destination, keep):
    full = cap.edit(film)
    cuts = [c for c in full if selection in (None, c.take)]
    if not cuts:
        raise ValueError(f"Unknown take: {selection}")
    starts = {}
    board = {}
    for take in dict.fromkeys(c.take for c in cuts):
        sources = [take, "lunar"] if take == "solar" else [take]
        logs = {name: cap.capture(exe, work, film, name, preview) for name in sources}
        process_take(
            work,
            film,
            [c for c in cuts if c.take == take],
            logs,
            preview,
            starts,
            board,
        )
        if not keep:
            for name, (ids, _) in logs.items():
                for path in ids:
                    (work / name / path).unlink()
    basename = "Cruiser-Sea-Trials-EN" if film == "demo" else "Cruiser-Saltwater-Rush"
    if selection:
        basename += "-" + selection
    if preview:
        storyboard(destination / (basename + "-Preview.jpg"), board, cuts)
    else:
        master(work, film, cuts, starts, full)
        for name in ("4K", "Mobile"):
            (work / f"{name}.mp4").rename(destination / f"{basename}-{name}.mp4")
