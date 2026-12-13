"""Four-worker Life coordinator. Model tests only; hardware adapters supplied by caller."""
from concurrent.futures import ThreadPoolExecutor, wait
from math import isfinite
from time import monotonic
from hb_life import step

NODES = ("mac", "pico", "gizmo", "vega")


def split(board):
    if not isinstance(board, bytes) or len(board) != 8:
        raise ValueError("expected eight packed rows")
    padded = b"\0" + board + b"\0"
    return {node: padded[i:i+4] for node, i in zip(NODES, range(0, 8, 2))}


class FourWorkerCluster:
    """Commit only complete, correct generations; stop on any worker failure.

    Each worker must enforce its own finite transport deadline and cleanup.
    A coordinator deadline cannot forcibly stop an executing Python thread.
    A failed instance cannot be reused, even after late results arrive.
    Call advance from one coordinator thread only.
    """
    def __init__(self, workers, board, timeout=30.0):
        split(board)
        if set(workers) != set(NODES) or not all(callable(v) for v in workers.values()):
            raise ValueError("four explicit workers required")
        if not isfinite(timeout) or timeout <= 0:
            raise ValueError("positive finite timeout required")
        self.workers = dict(workers)
        self.board = board
        self.generation = 0
        self.timeout = timeout
        self.failed = False

    def advance(self):
        if self.failed:
            raise RuntimeError("cluster stopped; inspect workers before restarting")
        jobs = split(self.board)
        started = monotonic()
        pool = ThreadPoolExecutor(max_workers=4)
        pending = {}
        try:
            for node in NODES:
                pending[node] = pool.submit(self.workers[node], jobs[node])
            _, unfinished = wait(pending.values(), timeout=max(0, self.timeout - (monotonic()-started)))
            if unfinished:
                names = [node for node in NODES if pending[node] in unfinished]
                raise TimeoutError("worker deadline: " + ", ".join(names))
            parts = {}
            for node in NODES:
                try:
                    result = pending[node].result()
                except Exception as exc:
                    raise RuntimeError(f"{node}: worker failed") from exc
                if type(result) is not bytes or len(result) != 2 or result != step(jobs[node]):
                    raise ValueError(f"{node}: invalid stripe; generation rejected")
                parts[node] = result
            next_board = b"".join(parts[node] for node in NODES)
            self.board = next_board
            self.generation += 1
            return next_board, parts, monotonic()-started
        except BaseException:
            self.failed = True
            raise
        finally:
            pool.shutdown(wait=not self.failed, cancel_futures=True)


def selftest():
    """Deterministic offline tests; no device connection or firmware writes."""
    import random
    import threading
    rng = random.Random(20261210)
    for _ in range(128):
        board = bytes(rng.randrange(256) for _ in range(8))
        cluster = FourWorkerCluster(dict.fromkeys(NODES, step), board)
        for _ in range(8):
            expected = step(b"\0" + cluster.board + b"\0")
            actual, parts, _ = cluster.advance()
            assert actual == expected and set(parts) == set(NODES)
        assert cluster.generation == 8
    board = bytes.fromhex("0004080e00000000")
    for node in NODES:
        for invalid in (lambda _: b"", lambda _: b"\xff\xff", lambda _: bytearray(2)):
            workers = dict.fromkeys(NODES, step)
            workers[node] = invalid
            cluster = FourWorkerCluster(workers, board)
            try:
                cluster.advance()
            except ValueError:
                assert cluster.board == board and cluster.generation == 0 and cluster.failed
            else:
                raise AssertionError("accepted bad stripe")
    def fail(_):
        raise OSError("simulated transport loss")
    workers = dict.fromkeys(NODES, step)
    workers["pico"] = fail
    cluster = FourWorkerCluster(workers, board)
    try:
        cluster.advance()
    except RuntimeError:
        assert cluster.board == board and cluster.generation == 0 and cluster.failed
    else:
        raise AssertionError("accepted worker failure")
    release = threading.Event()
    def slow(rows):
        release.wait(2)
        return step(rows)
    workers = dict.fromkeys(NODES, step)
    workers["vega"] = slow
    cluster = FourWorkerCluster(workers, board, timeout=0.05)
    try:
        try:
            cluster.advance()
        except TimeoutError:
            assert cluster.board == board and cluster.generation == 0 and cluster.failed
        else:
            raise AssertionError("accepted late worker")
        try:
            cluster.advance()
        except RuntimeError:
            pass
        else:
            raise AssertionError("reused failed cluster")
    finally:
        release.set()
    print("MODEL ONLY: 1024 generations, 12 malformed/wrong stripes, transport loss, timeout and restart guard passed")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--selftest", action="store_true", required=True)
    parser.parse_args()
    selftest()
