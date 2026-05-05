#!/usr/bin/env python3
"""
在 wrench_server 目录提供静态资源，并支持将浏览器 POST 的字节码或源码写入 saved_bytecode/。
- POST /api/save_bytecode?name=… — 请求体为原始字节码
- POST /api/save_source?name=… — 请求体为 UTF-8 源码（与字节码同 stem 的 .w 便于对比）
用法: BIND_ADDR=0.0.0.0 python3 serve.py 8765
"""

import os
import re
import sys
from typing import Optional
from http.server import HTTPServer, SimpleHTTPRequestHandler
from urllib.parse import parse_qs, urlparse

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
SAVED_DIR = os.path.join(SCRIPT_DIR, "saved_bytecode")
# 仅允许简单文件名，防止路径穿越
SAFE_FILENAME = re.compile(r"^[a-zA-Z0-9._-]{1,160}$")


class WrenchServerHandler(SimpleHTTPRequestHandler):
    """默认从 SCRIPT_DIR 提供静态文件；POST /api/save_bytecode、/api/save_source 写入本地目录。"""

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=SCRIPT_DIR, **kwargs)

    def _read_post_body(self) -> Optional[bytes]:
        try:
            content_length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            self.send_error(400, "bad Content-Length")
            return None
        return self.rfile.read(content_length) if content_length > 0 else b""

    def _save_bytes_under_safe_name(self, base_name: str, body: bytes) -> str:
        """将 body 写入 saved_bytecode/base_name，返回一行说明文本。"""
        os.makedirs(SAVED_DIR, exist_ok=True)
        out_path = os.path.join(SAVED_DIR, base_name)
        with open(out_path, "wb") as out_file:
            out_file.write(body)
        return "saved: {} ({} bytes)\n".format(base_name, len(body))

    def _send_plain_created(self, response_text: str) -> None:
        encoded = response_text.encode("utf-8")
        self.send_response(201, "Created")
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(encoded)))
        self.end_headers()
        self.wfile.write(encoded)

    def do_POST(self) -> None:
        parsed = urlparse(self.path)
        if parsed.path not in ("/api/save_bytecode", "/api/save_source"):
            self.send_error(404, "not found")
            return

        query_name = parse_qs(parsed.query).get("name", ["bytecode.wbc"])
        raw_name = query_name[0] if query_name else "bytecode.wbc"
        base_name = os.path.basename(raw_name)
        if not SAFE_FILENAME.match(base_name):
            self.send_error(400, "invalid filename (use a-z A-Z 0-9 . _ - only)")
            return

        body = self._read_post_body()
        if body is None:
            return

        line = self._save_bytes_under_safe_name(base_name, body)
        self._send_plain_created(line)

    def log_message(self, log_format: str, *args) -> None:
        sys.stderr.write("%s - - [%s] %s\n" % (self.address_string(), self.log_date_time_string(), log_format % args))


def main() -> None:
    bind_address = os.environ.get("BIND_ADDR", "0.0.0.0")
    listen_port = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
    os.chdir(SCRIPT_DIR)
    server = HTTPServer((bind_address, listen_port), WrenchServerHandler)
    print("目录: {}".format(SCRIPT_DIR))
    print("监听 {}:{}".format(bind_address, listen_port))
    print("字节码保存目录: {}".format(SAVED_DIR))
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n已停止。")


if __name__ == "__main__":
    main()
