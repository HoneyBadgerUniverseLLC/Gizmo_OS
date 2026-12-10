"""Host-side package verification before wireless deployment."""
import pathlib,sys,tempfile
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from hb_package_run import inspect
from gizmo_pkg import pack
with tempfile.TemporaryDirectory() as d:
    path=pathlib.Path(d)/"sample.gpk"
    data=bytes(range(256))
    good=pack("sample","0.1.0",data)
    path.write_bytes(good)
    meta,image=inspect(path)
    assert image==data and meta["abi"]==1
    for bad in (good[:-1]+bytes([good[-1]^1]),good[:3],pack("sample","0.1.0",bytes(8193))):
        path.write_bytes(bad)
        try:inspect(path)
        except ValueError:pass
        else:raise AssertionError("invalid package accepted")
print("PASS package digest, truncation and volatile staging limit")
