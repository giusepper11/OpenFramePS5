"""Validate the Hangar tour before reporting per-profile flip statistics."""
from pathlib import Path
import struct
import sys
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sponza"))
from analyze_pace import clock


def analyze(data, hz):
    if len(data) != 16+1436*200 or struct.unpack_from("<4sIII",data) != (b"OSP1",1436,200,0):
        raise ValueError("Incomplete Hangar tour")
    rows = np.frombuffer(data, dtype="<u8", offset=16).reshape(-1,25).astype(np.int64)
    expected = [(3,p,k,int(f==0)) for p in range(1,5) for f in range(180)
                for k in ((1,0) if f else (0,))]
    if (not np.array_equal(rows[:,1:5],expected) or not np.all(np.diff(rows[:,0])==1)
            or not np.array_equal(rows[:,0],rows[:,11]) or np.any(rows[:,5]>rows[:,6])
            or np.any(rows[1:,6]<rows[:-1,7]) or np.any(np.diff(rows[:,5])<0)
            or not np.array_equal(np.diff(rows[:,5])==0,rows[:-1,3]==1)):
        raise ValueError("Invalid order, tag or sample times")
    times = clock(rows,hz)
    for i,label in enumerate(("Raster","Shadows","Reflections","Both"),1):
        mask = rows[:,2]==i
        real = mask & (rows[:,3]==0)
        intervals = np.diff(times[mask])
        latency = (times[real]-rows[real,5])[1:]
        print(f"{label:12} real {1e6/np.diff(times[real]).mean():.2f} fps  "
              f"shown {1e6/intervals.mean():.2f} fps  p95 {np.percentile(intervals,95)/1000:.2f} ms  "
              f"over 25 ms {np.sum(intervals>25000)}/{intervals.size}  "
              f"median sample to real flip {np.median(latency)/1000:.2f} ms")


if __name__ == "__main__":
    analyze(Path(sys.argv[1]).read_bytes(),int(sys.argv[2]))
