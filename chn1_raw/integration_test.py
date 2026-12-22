#!/usr/bin/env python3
"""Exercise the actual UDP transport and error paths on localhost."""
from pathlib import Path
import subprocess
import tempfile
import sys
import time
import socket
import os
import signal
import resource
from check_results import verify

def require(test, msg):
    if not test:
        raise RuntimeError(msg)

def free_base():
    for base in range(39300, 39400, 3):
        sockets = []
        try:
            for role in (1, 2, 3):
                s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                sockets.append(s)
                s.bind(("127.0.0.1", base+role))
            return base
        except OSError:
            pass
        finally:
            for s in sockets: s.close()
    raise RuntimeError("no local test ports available")

def args(binary, role, base, conf, seconds, out):
    return [str(binary), "--role", str(role), "--base-port", str(base),
            "--config", str(conf), "--seconds", str(seconds), "--out", str(out)]

def launch_workers(binary, base, configs, root):
    workers = []
    try:
        for i, config in enumerate(configs, 2):
            process = subprocess.Popen(args(binary, i, base, config, 15, root),
                                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            workers.append(process)
            # READY is emitted after bind. A bounded waiting loop avoids hanging CI.
            import select
            ready, _, _ = select.select([process.stdout], [], [], 5)
            require(bool(ready) and "READY" in process.stdout.readline(), f"node {i} not ready")
        return workers
    except Exception:
        stop(workers)
        raise

def stop(workers):
    for p in workers:
        if p.poll() is None: p.terminate()
    for p in workers:
        try: p.communicate(timeout=3)
        except subprocess.TimeoutExpired:
            p.kill()
            p.communicate()

def measure(binary, root, name, configs):
    out = root/name
    base = free_base()
    workers = launch_workers(binary, base, configs[1:], out)
    try:
        r = subprocess.run(args(binary, 1, base, configs[0], 2, out),
                           capture_output=True, text=True, timeout=6)
        summary, _ = verify(out)
        return r.returncode, summary
    finally:
        stop(workers)

def main():
    binary=Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="chn1-integration-") as directory:
        root=Path(directory)
        conf=root/"normal.conf"
        conf.write_text("payload_size=1024\nprocess_iters=4\ncsv_every=50\ntimeout_ms=100\n")
        changed=root/"changed.conf"
        # Deliberately change the processing iterations while preserving the wire format.
        changed.write_text("payload_size=1024\nprocess_iters=7\ncsv_every=50\ntimeout_ms=100\n")
        rc,s=measure(binary,root,"normal",[conf,conf,conf])
        require(rc==0 and int(s["completed"])>0 and int(s["invalid_results"])==0,"normal exchange fails")
        print("Normal three-process UDP exchange: PASS")
        rc,s=measure(binary,root,"wrong_computation",[conf,changed,conf])
        require(rc==1 and int(s["invalid_results"])>0,"wrong processing iterations not detected")
        print("Wrong computation detected: PASS")
        out=root/"missing_peers"
        result=subprocess.run(args(binary,1,free_base(),conf,1,out),capture_output=True,timeout=4)
        s,_=verify(out)
        require(result.returncode==1 and int(s["completed"])==0 and int(s["timeouts"])>0,"missing peers not detected")
        print("Missing responders detected: PASS")
        if sys.platform=="linux":
            # Signal demo targets only that child; disable core dumps for this smoke check.
            def no_core(): resource.setrlimit(resource.RLIMIT_CORE,(0,0))
            crash=subprocess.run([str(binary),"--crash-test"],capture_output=True,preexec_fn=no_core,timeout=3)
            require(crash.returncode==-signal.SIGSEGV,"intentional signal did not occur")
            print("SIGSEGV diagnostic mode: PASS (no core generated)")
    print("All integration scenarios passed.")
if __name__=="__main__":
    main()
