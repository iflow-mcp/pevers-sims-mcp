#!/usr/bin/env python3
"""
MCP Bridge: Translates stdio (Claude Desktop) <-> HTTP (sims-llm DLL)

Usage in claude_desktop_config.json:
{
    "mcpServers": {
        "sims": {
            "command": "python",
            "args": ["C:\\projects\\sims-llm\\mcp_bridge.py"]
        }
    }
}
"""

import sys
import json
import urllib.request
import urllib.error

MCP_SERVER_URL = "http://127.0.0.1:8765"

def send_to_server(request: dict) -> dict | None:
    """Send JSON-RPC request to the DLL's HTTP server."""
    try:
        data = json.dumps(request).encode('utf-8')
        req = urllib.request.Request(
            MCP_SERVER_URL,
            data=data,
            headers={'Content-Type': 'application/json'}
        )
        with urllib.request.urlopen(req, timeout=5) as response:
            if response.status == 204:
                return None
            return json.loads(response.read().decode('utf-8'))
    except urllib.error.URLError as e:
        return {
            "jsonrpc": "2.0",
            "id": request.get("id"),
            "error": {
                "code": -32000,
                "message": f"Cannot connect to Sims MCP server at {MCP_SERVER_URL}. Is the game running with the DLL injected? Error: {e}"
            }
        }
    except Exception as e:
        return {
            "jsonrpc": "2.0",
            "id": request.get("id"),
            "error": {
                "code": -32000,
                "message": f"Bridge error: {e}"
            }
        }

def main():
    """Main loop: read from stdin, forward to HTTP server, write to stdout."""
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue

        try:
            request = json.loads(line)
        except json.JSONDecodeError as e:
            error_response = {
                "jsonrpc": "2.0",
                "id": None,
                "error": {
                    "code": -32700,
                    "message": f"Parse error: {e}"
                }
            }
            print(json.dumps(error_response), flush=True)
            continue

        response = send_to_server(request)

        if response is not None:
            print(json.dumps(response), flush=True)

if __name__ == "__main__":
    main()
