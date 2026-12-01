#!/usr/bin/env python3
"""把工程推送到 Bitbucket（REST 2.0，多文件单次提交）。"""
import base64
import json
import os
import sys
import urllib.request
import uuid

WS = "shangege"
REPO = "kfw"
BRANCH = "master"
EMAIL = os.environ.get("BB_EMAIL", "")
TOKEN = os.environ.get("BB_TOKEN", "")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKIP_DIRS = {".git", "build", "cf", "cf2", "x", "node_modules", ".operit"}
SKIP_FILES = {"CounterFlame.ipa", "CounterFlame.ipa.operit-ref.json"}


def collect():
    out = []
    for base, dirs, files in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        for f in files:
            p = os.path.join(base, f)
            rel = os.path.relpath(p, ROOT)
            if f in SKIP_FILES or f.endswith(".ipa"):
                continue
            if os.path.getsize(p) > 2 * 1024 * 1024:
                continue
            out.append((rel, p))
    return sorted(out)


def push(batch):
    boundary = "----kfw" + uuid.uuid4().hex
    body = bytearray()

    def part(name, value):
        body.extend(("--%s\r\n" % boundary).encode())
        body.extend(('Content-Disposition: form-data; name="%s"\r\n\r\n' % name).encode())
        body.extend(value.encode())
        body.extend(b"\r\n")

    part("message", "push kfw")
    part("branch", BRANCH)

    for rel, path in batch:
        body.extend(("--%s\r\n" % boundary).encode())
        body.extend(('Content-Disposition: form-data; name="%s"\r\n' % rel).encode())
        body.extend(b"Content-Type: application/octet-stream\r\n\r\n")
        with open(path, "rb") as fh:
            body.extend(fh.read())
        body.extend(b"\r\n")

    body.extend(("--%s--\r\n" % boundary).encode())

    url = "https://api.bitbucket.org/2.0/repositories/%s/%s/src" % (WS, REPO)
    req = urllib.request.Request(url, data=bytes(body), method="POST")
    req.add_header("Authorization", "Bearer " + TOKEN)
    req.add_header("Content-Type", "multipart/form-data; boundary=" + boundary)
    try:
        with urllib.request.urlopen(req, timeout=120) as r:
            return r.status, r.read()[:200]
    except urllib.error.HTTPError as e:
        return e.code, e.read()[:400]
    except Exception as e:
        return -1, str(e).encode()


def main():
    files = collect()
    print("待推 %d 个文件" % len(files))
    ok = 0
    for i in range(0, len(files), 10):
        batch = files[i:i + 10]
        code, body = push(batch)
        print("批次 %d: %s %s" % (i // 10 + 1, code, body.decode("utf-8", "replace")[:160]))
        if code in (200, 201):
            ok += len(batch)
    print("成功 %d / %d" % (ok, len(files)))
    return 0 if ok == len(files) else 1


if __name__ == "__main__":
    sys.exit(main())