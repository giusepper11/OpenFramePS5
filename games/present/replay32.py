"""Decode two local 1080p SDR 60000/1001 captures for private X2 replay."""
import argparse
import subprocess
from pathlib import Path

FRAME = 1920 * 1080 * 4
COUNT = 61


def decode(ffmpeg, source, start, output):
    if start < 0:
        raise ValueError("negative frame index")
    filters = (f"trim=start_frame={start}:end_frame={start + 121},"
               r"select=not(mod(n\,2)),scale=in_color_matrix=bt709:in_range=tv:out_range=pc,format=bgra")
    with output.open("xb") as stream:
        try:
            subprocess.run([ffmpeg, "-v", "error", "-nostdin", "-i", str(source),
                            "-map", "0:v:0", "-vf", filters, "-fps_mode", "passthrough",
                            "-f", "rawvideo", "pipe:1"], stdout=stream, check=True)
            if stream.tell() != COUNT * FRAME:
                raise ValueError("expected 61 complete 1920x1080 BGRA frames")
        except BaseException:
            stream.close()
            output.unlink()
            raise


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("directory", type=Path)
    cli.add_argument("first", type=Path)
    cli.add_argument("start_a", type=int)
    cli.add_argument("second", type=Path)
    cli.add_argument("start_b", type=int)
    cli.add_argument("--ffmpeg", default="ffmpeg")
    args = cli.parse_args()
    args.directory.mkdir()
    decode(args.ffmpeg, args.first, args.start_a, args.directory / "clip0.bgra")
    decode(args.ffmpeg, args.second, args.start_b, args.directory / "clip1.bgra")
