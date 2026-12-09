#!/usr/bin/env python3
"""Placeholder for the LSTM threshold backend: same wire protocol, fake calculation.

Receives POST /optimizer/per_ue from NrLocationHandoverAlgorithm (BackendUrl attribute): the
window of a UE, one "imsi,f1,...,f24,simTime" line per 10 ms vector, oldest first. Answers
"cS cT", the multipliers of the two location thresholds: cS in [0.9, 1], cT in [1, 1.1], or
"NA" while fewer than 200 vectors were sent. Nothing is computed from the data.
"""
import argparse
import random
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

WINDOW = 200


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_POST(self):
        if self.path != "/optimizer/per_ue":
            self.send_response(404)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        lines = [l for l in body.decode().splitlines() if l.strip()]
        first = lines[0].split(",") if lines else []
        imsi = first[0] if first else "?"
        sim_time = lines[-1].split(",")[-1] if lines else "?"

        if len(lines) < WINDOW:
            answer = "NA"
        else:
            answer = f"{random.uniform(0.9, 1.0):.6f} {random.uniform(1.0, 1.1):.6f}"
        if answer != "NA":
            print(f"t={sim_time}s UE {imsi}: {len(lines)} vectors x {len(first) - 2} features"
                  f" -> {answer}", flush=True)

        out = answer.encode()
        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Length", str(len(out)))
        self.end_headers()
        self.wfile.write(out)

    def log_message(self, format, *args):
        pass


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description="Placeholder threshold backend")
    ap.add_argument("--port", type=int, default=9090)
    args = ap.parse_args()
    print(f"Threshold server on http://localhost:{args.port}", flush=True)
    ThreadingHTTPServer(("localhost", args.port), Handler).serve_forever()
