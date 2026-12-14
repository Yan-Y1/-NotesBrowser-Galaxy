"""Exercise the existing --ai-refresh command with disposable, synthetic notes only."""
import json
import os
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import subprocess
import sys
import tempfile
import threading


class Reply(BaseHTTPRequestHandler):
    def log_message(self, *_):
        return

    def do_POST(self):
        assert self.path == "/v1/chat/completions"
        assert self.headers.get("Authorization") == "Bearer LOCAL_TEST_ONLY"
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        batch = json.loads(body["messages"][-1]["content"].split("\n", 1)[1])
        assert all(x["file"].startswith("fixture-") for x in batch)
        self.server.batches.append(len(batch))
        results = [{"id": x["id"], "cat": "qt"} for x in batch]
        if self.server.broken:
            results.pop()
        reply = {"choices": [{"message": {"content": json.dumps({"results": results})}}]}
        data = json.dumps(reply).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


def main(exe):
    with tempfile.TemporaryDirectory() as temp, HTTPServer(("127.0.0.1", 0), Reply) as stub:
        root = Path(temp) / "synthetic vault"
        config = root / "_笔记工具"
        config.mkdir(parents=True)
        stub.batches, stub.broken = [], False
        threading.Thread(target=stub.serve_forever, daemon=True).start()
        (config / "ai-config.json").write_text(json.dumps({
            "enabled": True, "baseUrl": f"http://127.0.0.1:{stub.server_port}/v1",
            "model": "local-test", "apiKey": "LOCAL_TEST_ONLY", "timeoutSec": 5
        }), encoding="utf-8")
        for i in range(41):
            (root / f"fixture-{i}.md").write_text(f"# fixture\nQt {i}", encoding="utf-8")
        cmd = [str(exe), "--root", str(root), "--ai-refresh"]
        env = dict(os.environ, NO_PROXY="127.0.0.1,localhost")
        def run():
            return subprocess.run(cmd, env=env, timeout=20).returncode
        cache = config / "ai-classify.json"
        assert run() == 0 and stub.batches == [20, 20, 1]
        assert len(json.loads(cache.read_text(encoding="utf-8"))["items"]) == 41
        assert run() == 0 and len(stub.batches) == 3
        before = cache.read_bytes()
        (root / "fixture-new.md").write_text("new", encoding="utf-8")
        stub.broken = True
        assert run() != 0 and cache.read_bytes() == before
        stub.broken = False
        assert run() == 0 and stub.batches[-2:] == [1, 1]
        stub.shutdown()
        print("Local AI fixture passed: batching, warm cache, malformed reply and retry.")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
