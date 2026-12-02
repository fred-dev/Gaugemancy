#!/usr/bin/env python3
"""Run Python inside the open Blender via the Blender MCP add-on socket (127.0.0.1:9876).

Protocol: JSON {"type": "execute", "code": ..., "strict_json": false} + b"\\0";
reply: JSON + b"\\0". Inside the code, set `result = {...}` to return data; print() is captured.

usage: bl.py exec <file.py>     run a file
       bl.py code '<python>'    run a snippet
"""
import json
import socket
import sys


def run(code: str, timeout: float = 300.0) -> dict:
    s = socket.create_connection(("127.0.0.1", 9876), timeout=10)
    s.sendall(json.dumps({"type": "execute", "code": code, "strict_json": False}).encode() + b"\0")
    s.settimeout(timeout)
    buf = b""
    while b"\0" not in buf:
        chunk = s.recv(65536)
        if not chunk:
            break
        buf += chunk
    s.close()
    return json.loads(buf.split(b"\0")[0].decode())


if __name__ == "__main__":
    mode, arg = sys.argv[1], sys.argv[2]
    code = open(arg).read() if mode == "exec" else arg
    r = run(code)
    if r.get("stdout"):
        print(r["stdout"], end="")
    if r.get("stderr"):
        print(r["stderr"], end="", file=sys.stderr)
    if r.get("status") != "ok":
        print("ERROR:", r.get("message"), file=sys.stderr)
        sys.exit(1)
    if r.get("result"):
        print(json.dumps(r["result"], indent=1))
