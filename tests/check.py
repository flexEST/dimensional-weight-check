import csv
import io
import pathlib
import subprocess
import sys
import tempfile

exe = str(pathlib.Path(sys.argv[1]).resolve())
fixtures = pathlib.Path(__file__).resolve().parents[1] / "examples"
rhead = "service,divisor_cm3_per_kg,dimension_step_mm,bill_step_g,minimum_g"
shead = "id,service,length_mm,width_mm,height_mm,actual_g,billed_g"

def run(rules, records, eol="\n"):
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        rp = root / "rules.csv"
        sp = root / "shipment.csv"
        rp.write_bytes((eol.join(rules) + eol).encode())
        sp.write_bytes((eol.join(records) + eol).encode())
        return subprocess.run([exe, rp, sp], capture_output=True, text=True)

def rows(proc):
    return list(csv.DictReader(io.StringIO(proc.stdout)))

def invalid(proc, word):
    assert (proc.returncode, proc.stdout) == (2, ""), proc
    assert word in proc.stderr, proc.stderr

p = subprocess.run([exe, fixtures / "rules.csv", fixtures / "shipments.csv"], capture_output=True, text=True)
assert p.returncode == 1
a, b, c, d = rows(p)
assert [x["basis"] for x in [a,b,c,d]] == ["dimensional", "actual", "minimum", "dimensional"]
assert [x["delta_g"] for x in [a,b,c,d]] == ["0", "0", "100", "-100"]
assert (a["rounded_length_mm"], a["volume_mm3"], a["dim_g_ceil"]) == ("330", "13794000", "2759")

r = [rhead, "S,5000,1,1,1"]
p = run(r, [shead, "P,S,10,10,50,1,1"], "\r\n")
assert p.returncode == 0 and rows(p)[0]["basis"] == "actual+dimensional+minimum"
q = run([rhead,"S,1,9999,10,0"], [shead,"P,S,100000,100000,100000,1,0"])
assert q.returncode == 1 and rows(q)[0]["estimated_g"] == "1330600739928670"
q = run([rhead, "S,5000,1,500,501"], [shead,"P,S,1,1,1,1,1000"])
assert q.returncode == 0 and rows(q)[0]["basis"] == "minimum"

valid = "P,S,10,10,50,1,1"
bad_cases = [
    (r+[r[1]], [shead,valid], "duplicate service"),
    (r, [shead,valid,valid], "duplicate shipment"),
    (r, [shead,valid,valid.replace("P,S","X,Q")], "unknown service"),
    (r, [shead,"P,S,10,10,0,1,1"], "invalid integer"),
    (r, [shead,"P,S,10,10,50,1,"], "invalid integer"),
    (r, [shead,"-P,S,10,10,50,1,1"], "cannot start"),
    (r, [shead,valid+","], "column count"),
    ([rhead,"S,0,1,1,0"], [shead,valid], "invalid integer"),
    (r, [shead], "no data rows"),
]
for rules, shipments, reason in bad_cases:
    invalid(run(rules,shipments),reason)
print(f"{len(bad_cases)+4} CLI scenarios passed")
