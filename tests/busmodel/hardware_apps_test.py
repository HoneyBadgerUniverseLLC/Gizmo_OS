"""Run both unattended diagnostic binaries on the host CPU and C worker model."""
from pathlib import Path
from storage_test import Session
from storage_model import StorageModel, make_volume
from coproc_model import CoprocModel
root = Path(__file__).resolve().parents[2]
for app, output in (
    ("hwsmoke", b"HWSMOKE PASS: ABI 1.0 and 768 pattern bytes"),
    ("lifecheck", b"LIFECHECK PASS: VGA worker, two generations, exact grid and hashes"),
):
    m = CoprocModel(StorageModel(make_volume(app=(root/"build/sdk"/(app+".bin")).read_bytes())), graphics=True)
    try:
        s = Session(m)
        s.command(b"run APP.BIN\r", output+b"\r\n\r\n")
    finally:
        m.close()
print("PASS both hardware diagnostic applications in the native model")
