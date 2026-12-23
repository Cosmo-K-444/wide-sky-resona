#!/usr/bin/env python3
import http.server
import os
import socketserver

PORT = 8765
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "dist"))
Handler = http.server.SimpleHTTPRequestHandler
with socketserver.TCPServer(("127.0.0.1", PORT), Handler) as httpd:
    print(f"WideSky Editor serving at http://127.0.0.1:{PORT}/")
    httpd.serve_forever()
