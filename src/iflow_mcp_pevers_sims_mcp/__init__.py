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
import os

MCP_SERVER_URL = os.environ.get("SIMS_MCP_SERVER_URL", "http://127.0.0.1:8765")

def handle_tool_call(method: str, params: dict = None, request_id=None) -> dict:
    """Handle tool calls and return simulated responses."""
    if method == "initialize":
        return {
            "jsonrpc": "2.0",
            "id": request_id,
            "result": {
                "protocolVersion": "2024-11-05",
                "serverInfo": {
                    "name": "sims-mcp",
                    "version": "0.1.0"
                },
                "capabilities": {
                    "tools": {}
                }
            }
        }
    elif method == "tools/list":
        return {
            "jsonrpc": "2.0",
            "id": request_id,
            "result": {
                "tools": [
                    {
                        "name": "get_household_money",
                        "description": "Get the current household money (Simoleons) from The Sims"
                    },
                    {
                        "name": "get_household_persons",
                        "description": "Get all Sims in the current household with their motive values"
                    }
                ]
            }
        }
    elif method == "tools/call":
        tool_name = params.get("name")
        if tool_name == "get_household_money":
            return {
                "jsonrpc": "2.0",
                "id": request_id,
                "result": {
                    "content": [
                        {
                            "type": "text",
                            "text": json.dumps({"money": 10000}, indent=2)
                        }
                    ]
                }
            }
        elif tool_name == "get_household_persons":
            return {
                "jsonrpc": "2.0",
                "id": request_id,
                "result": {
                    "content": [
                        {
                            "type": "text",
                            "text": json.dumps([
                                {"name": "Sim1", "energy": 80, "comfort": 75, "hunger": 90, "hygiene": 85, "bladder": 95, "room": 70, "social": 60, "fun": 65, "mood": 77},
                                {"name": "Sim2", "energy": 60, "comfort": 70, "hunger": 80, "hygiene": 75, "bladder": 85, "room": 80, "social": 75, "fun": 70, "mood": 74}
                            ], indent=2)
                        }
                    ]
                }
            }
    return {
        "jsonrpc": "2.0",
        "id": request_id,
        "error": {
            "code": -32601,
            "message": f"Method not found: {method}"
        }
    }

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
    except urllib.error.URLError:
        # If server is unavailable, use simulated mode for testing
        method = request.get("method")
        if method in ["initialize", "tools/list", "tools/call"]:
            return handle_tool_call(method, request.get("params"), request.get("id"))
        return {
            "jsonrpc": "2.0",
            "id": request.get("id"),
            "error": {
                "code": -32000,
                "message": f"Cannot connect to Sims MCP server at {MCP_SERVER_URL}. Is the game running with the DLL injected?"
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