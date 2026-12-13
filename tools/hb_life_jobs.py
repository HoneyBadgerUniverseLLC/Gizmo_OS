"""One bounded Pico worker task per relay, generation token guards stale submissions."""
import re
import secrets
import threading
class LifeJobs:
    def __init__(self):
        self.lock=threading.Lock()
        self.job=None
    def begin(self,rows):
        if not 3<=len(rows)<=10:raise ValueError("invalid stripe")
        with self.lock:
            if self.job is not None:raise ValueError("job already active")
            token=secrets.token_hex(4)
            self.job=[token,bytes(rows),None]
            return token
    def result(self,token):
        with self.lock:
            if self.job is None or self.job[0]!=token:raise ValueError("unknown job")
            return self.job[2]
    def clear(self,token):
        with self.lock:
            if self.job is None or self.job[0]!=token:raise ValueError("unknown job")
            self.job=None
    def handle(self,parts):
        with self.lock:
            if parts==["pico","work"]:
                if self.job is None:return "LIFE IDLE"
                return f"LIFE JOB {self.job[0]} {self.job[1].hex()}"
            if len(parts)==4 and parts[:2]==["pico","done"]:
                token,raw=parts[2:]
                if self.job is None or token!=self.job[0] or not re.fullmatch(r"[0-9a-f]+",raw) or len(raw)!=2*(len(self.job[1])-2):
                    raise ValueError("stale or malformed result")
                result=bytes.fromhex(raw)
                if self.job[2] is not None and self.job[2]!=result:raise ValueError("conflicting result")
                self.job[2]=result
                return "LIFE ACCEPTED"
            raise ValueError("invalid worker command")
