#!/usr/bin/env python3
"""Tiny localhost server for WideSky Companion Web Editor (enables Chrome Web Bluetooth)."""
import http.server
import os
import socketserver

PORT = 8765
os.chdir(os.path.dirname(os.path.abspath(__file__)))
Handler = http.server.SimpleHTTPRequestHandler
with socketserver.TCPServer(("127.0.0.1", PORT), Handler) as httpd:
    print(f"WideSky Companion Editor serving at http://127.0.0.1:{PORT}/")
    print("Press Ctrl+C to stop.")
    httpd.serve_forever()
