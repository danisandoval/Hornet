"""D0009 regression checks. Run from the repository root with a pre-change executable."""
import argparse
import csv
from pathlib import Path
import subprocess


def run(exe, out, recording, *args):
    scenes = Path("local/oracle") / recording / "scenes.tsv"
    if not scenes.is_file():
        raise FileNotFoundError(scenes)
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run([exe, "run", "--out", out, "--input", f"tools/oracle/inputs/{recording}.inp",
                    "--input-align", scenes, *args], check=True)
    with (out / "scenes.tsv").open() as stream:
        return [(int(row["frame"]), int(row["new"], 16)) for row in csv.DictReader(stream, delimiter="\t")]


def compare_original(base, exe, root):
    # All words of the player and speed, position and angles of the other 39 slots.
    words = [0x6078900 + i for i in range(0, 0x268, 4)]
    words.extend(0x6078900 + slot * 0x268 + offset for slot in range(1, 40)
                 for offset in (12, 16, 24, 32, 40, 48))
    watch = ",".join(f"{word:x}" for word in words)
    for name, binary in (("before", base), ("after", exe)):
        scenes = run(binary, root / name, "race_finish", "--fields", "12000", "--tick", "original",
                     "--watch", watch, "--watch-from", "1")
        if not any(scene == 0x11 for _, scene in scenes):
            raise RuntimeError(f"{name} did not reach gameplay")
    for filename in ("scenes.tsv", "watch.tsv"):
        with (root / "before" / filename).open("rb") as a, (root / "after" / filename).open("rb") as b:
            count = 0
            for count, (old, new) in enumerate(zip(a, b, strict=True), 1):
                if old != new:
                    raise RuntimeError(f"{filename} differs at row {count}")
            if filename == "watch.tsv" and count != 12000:
                raise RuntimeError("Incomplete original trace")
    print(f"Original matched for {len(words)} words over 12000 fields")


def check_replay(exe, root):
    out = root / "replay"
    scenes = run(exe, out, "replay_skip", "--fields", "28000", "--tick", "60", "--autodrive", "1",
                 "--watch", "06078910,06078918,0607ed8c", "--watch-from", "1")
    races = [(start, end) for (start, scene), (end, following) in zip(scenes, scenes[1:])
             if scene == 0x11 and following == 0x14]
    if len(races) < 2:
        raise RuntimeError("Missing complete time attack or replay")
    (start, end), (repeat, stop) = races[:2]
    with (out / "watch.tsv").open() as stream:
        rows = {int(row[0]): row[1:] for row in csv.reader(stream, delimiter="\t")}
    if end - start != stop - repeat or not any(int(rows[i][2], 16) >> 16 for i in range(repeat, stop)):
        raise RuntimeError("Replay duration or playback flag mismatch")
    for i in range(end - start):
        if rows[start + i][:2] != rows[repeat + i][:2]:
            raise RuntimeError(f"Replay position differs at race field {i}")
    print(f"Replay positions matched for {end - start} fields")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("--exe", type=Path, default=Path("local/build/msvc-release/src/app/hornet.exe"))
    parser.add_argument("--out", type=Path, default=Path("local/port_runs/native60"))
    args = parser.parse_args()
    compare_original(args.baseline, args.exe, args.out)
    check_replay(args.exe, args.out)
