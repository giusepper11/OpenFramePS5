"""Audit possible LSFG graph resizing rules against the three pinned 4K manifests.

This diagnostic never emits a pack. Dispatch coverage alone does not establish
that shader uniforms, pyramid depth and boundary conditions remain valid.
"""
import argparse
from collections import defaultdict
from hashlib import sha256
from pathlib import Path
import sys
import re

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from ngp_inventory import PROFILES


def parse(path):
    images = {}
    passes = []
    current = None
    for raw in path.read_text(encoding="ascii").splitlines():
        words = raw.split("#", 1)[0].split()
        if not words:
            continue
        if words[0] == "image":
            images[words[1]] = (int(words[3]), int(words[4]))
        elif words[0] == "pass":
            current = [words[1], int(words[2]), int(words[3]), []]
            passes.append(current)
        elif words[0] == "bind" and words[2] in ("read", "write"):
            if current is None:
                raise ValueError("binding before pass")
            current[3].append((words[2], words[3]))
    return images, passes


def candidates(manifests):
    possible = {}
    samples = defaultdict(int)
    for images, passes in manifests:
        for shader, gx, gy, bindings in passes:
            writes = [images[name] for kind, name in bindings if kind == "write"]
            reads = [images[name] for kind, name in bindings if kind == "read"]
            for kind, surfaces in (("write", writes), ("read", reads)):
                for index, (w, h) in enumerate(surfaces):
                    key = shader, kind, index
                    divisors = {d for d in range(1, 257)
                                if (w+d-1)//d == gx and (h+d-1)//d == gy}
                    possible[key] = possible.get(key, set(range(1, 257))) & divisors
                    samples[key] += 1
    return possible, samples


def dispatch_dimensions(images, label):
    match = re.fullmatch(r"([A-Z])(\d+)\.(?:[A-Z]+\.)?L(\d+)", label)
    if label in ("P1", "W1", "G1"):
        width, height = images["NEWER"]
        dx, dy = ((16, 16) if label == "G1" else (64, 64))
    elif label == "P2":
        width, height = images["PYR[6]"]
        dx, dy = 8, 8
    elif label in ("U1", "U2", "U3", "U4", "U5"):
        width, height = images["PYR[0]"]
        dx, dy = (16, 16) if label in ("U1", "U5") else (32, 32)
    elif match:
        family, number, level = match.group(1), int(match.group(2)), int(match.group(3))
        if f"PYR[{level}]" not in images:
            raise ValueError(f"missing pyramid level {label}")
        width, height = images[f"PYR[{level}]"]
        if family == "F":
            dx, dy = (16, 16) if number <= 3 else (32, 32)
        elif family in "ACK":
            fine = number in (1, 6, 7) or (family in "CK" and number == 5)
            dx, dy = (32, 16) if fine else (64, 32)
        else:
            raise ValueError(f"unknown family {label}")
    else:
        raise ValueError(f"unknown label {label}")
    return ((width+dx-1)//dx, (height+dy-1)//dy)


def audit_dispatch(path):
    """Check the dispatch rule proposed from pass labels without emitting a graph."""
    images, _ = parse(path)
    total = 0
    discrepancies = []
    for line in path.read_text(encoding="ascii").splitlines():
        body, _, comment = line.partition("#")
        fields = body.split()
        if not fields or fields[0] != "pass":
            continue
        total += 1
        label = comment.strip()
        try:
            expected = dispatch_dimensions(images, label)
        except ValueError as error:
            discrepancies.append((label, str(error)))
            continue
        actual = (int(fields[2]), int(fields[3]))
        if expected != actual:
            discrepancies.append((label, actual, expected))
    return total, discrepancies


def audit_images(path):
    """Cross-check a candidate dimension model without creating a new pack."""
    images, _ = parse(path)
    pyr = images["PYR[0]"]
    ceil2 = lambda value, n: (value+(1 << n)-1) >> n
    failures = []
    unknown = []
    for name, actual in images.items():
        m = re.match(r"PYR\[(\d+)\]", name)
        tmp = re.match(r"TMP\[(\d+)\]", name)
        feature = re.match(r"FEAT\[\d+\]\[(\d+)\]", name)
        flow = re.match(r"(?:FLOW_[A-D]|MASK_[EFGH])\[(\d+)\]", name)
        if name in ("NEWER", "OLDER", "SCRATCH", "ADDED"):
            expected = images["NEWER"]
        elif name == "ZERO":
            expected = (1, 1)
        elif m:
            n = int(m[1])
            expected = tuple(ceil2(x, n) for x in pyr)
        elif tmp:
            n = int(tmp[1])+1
            expected = tuple(ceil2(x, n) for x in pyr)
        elif feature or flow:
            n = int((feature or flow)[1])+2
            expected = tuple(ceil2(x, n) for x in pyr)
        elif name in ("HH[0][0]", "HH[0][1]", "HH[1][0]", "HH[1][1]", "UIS", "UIM"):
            expected = tuple(ceil2(x, 1) for x in pyr)
        elif name in ("WG", "WH"):
            expected = tuple(ceil2(x, 2) for x in pyr)
        elif name.startswith("SINK"):
            # Names encode dimensions; multiple levels may share 1x1.
            encoded = re.search(r"\.(\d+)x(\d+)$", name)
            expected = tuple(map(int, encoded.groups())) if encoded else None
            if expected and not any(expected == tuple(ceil2(x,n) for x in pyr) for n in range(16)):
                failures.append((name, actual, "not a pyramid size"))
        else:
            unknown.append(name)
            continue
        if expected != actual:
            failures.append((name, actual, expected))
    return len(images), failures, unknown


def resize_manifest(path, width, height, flow=33):
    """Construct an unvalidated research candidate, preserving graph topology."""
    if width < 64 or height < 64 or width % 64 or height % 8:
        raise ValueError("candidate dimensions must be at least 64 and aligned 64x8")
    images, _ = parse(path)
    old = images["PYR[0]"]
    if flow not in (25, 33, 50):
        raise ValueError("unsupported flow")
    pyramid = (width*flow//100, height*flow//100)
    def level(pair, n):
        return tuple((x+(1 << n)-1) >> n for x in pair)
    target = {}
    for name, size in images.items():
        m = re.fullmatch(r"PYR\[(\d+)\]", name)
        tmp = re.match(r"TMP\[(\d+)\]", name)
        feat = re.match(r"FEAT\[\d+\]\[(\d+)\]", name)
        motion = re.match(r"(?:FLOW_[A-D]|MASK_[EFGH])\[(\d+)\]", name)
        if name in ("NEWER", "OLDER", "SCRATCH", "ADDED"):
            target[name] = (width, height)
        elif name == "ZERO":
            target[name] = (1, 1)
        elif m:
            target[name] = level(pyramid,int(m[1]))
        elif tmp:
            target[name] = level(pyramid,int(tmp[1])+1)
        elif feat or motion:
            target[name] = level(pyramid,int((feat or motion)[1])+2)
        elif name.startswith("HH[") or name in ("UIS", "UIM"):
            target[name] = level(pyramid,1)
        elif name in ("WG", "WH"):
            target[name] = level(pyramid,2)
        elif name.startswith("SINK"):
            levels = [n for n in range(16) if level(old,n) == size]
            if not levels:
                raise ValueError(f"unknown sink level {name}")
            target[name] = level(pyramid,levels[0])
        else:
            raise ValueError(f"unrecognized image {name}")
    result = []
    for line in path.read_text(encoding="ascii").splitlines():
        fields = line.split()
        if fields and fields[0] == "image":
            w, h = target[fields[1]]
            line = re.sub(r"^(image \S+ \S+) \d+ \d+", rf"\g<1> {w} {h}", line)
        elif fields and fields[0] == "frame":
            line = f"frame {width} {height}"
        elif fields and fields[0] == "pass":
            label = line.partition("#")[2].strip()
            x,y = dispatch_dimensions(target,label)
            line = re.sub(r"^(pass \S+) \d+ \d+", rf"\g<1> {x} {y}", line)
        result.append(line)
    return "\n".join(result)+"\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kit", type=Path)
    parser.add_argument("--candidate", nargs=3, metavar=("WIDTH", "HEIGHT", "OUTPUT"))
    args = parser.parse_args()
    data = args.kit / "data"
    manifests = []
    for flow in (25, 33, 50):
        path = data / f"pack_3840x2160_f{flow}.txt"
        if sha256(path.read_bytes()).hexdigest() != PROFILES[flow][1]:
            raise ValueError(f"unverified Flow {flow} manifest")
        manifests.append(parse(path))
        if resize_manifest(path,3840,2160,flow).encode("ascii") != path.read_bytes():
            raise ValueError(f"4K Flow {flow} reconstruction differs")
        total, failures = audit_dispatch(path)
        print(f"flow={flow} dispatches={total} rule_mismatches={len(failures)}")
        for item in failures[:8]:
            print(" ", item)
        total, failures, unknown = audit_images(path)
        print(f"flow={flow} images={total} size_mismatches={len(failures)} unknown={len(unknown)}")
        for item in (failures+unknown)[:8]:
            print(" ", item)
    possible, counts = candidates(manifests)
    if args.candidate:
        width, height, output = args.candidate
        source = data / "pack_3840x2160_f33.txt"
        generated = resize_manifest(source,int(width),int(height))
        if resize_manifest(source,3840,2160).encode("ascii") != source.read_bytes():
            raise ValueError("4K reconstruction differs")
        Path(output).write_text(generated, encoding="ascii", newline="\n")
        print("Unvalidated research manifest; not approved for GPU submission", file=sys.stderr)
    for shader in sorted({key[0] for key in possible}):
        choices = [(kind, index, sorted(possible[(s, kind, index)]), counts[(s, kind, index)])
                   for s, kind, index in possible if s == shader and possible[(s, kind, index)]]
        print(shader, choices)
    ambiguous = sum(len([k for k in possible if k[0] == shader and possible[k]]) != 1
                    for shader in {key[0] for key in possible})
    print(f"ambiguous_or_uncovered_shaders={ambiguous}")


if __name__ == "__main__":
    main()
