// Must be before windows.h
#define WIN32_LEAN_AND_MEAN

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "mcp_server.h"

#include <thread>
#include <atomic>
#include <string>
#include <vector>
#include <map>

#pragma comment(lib, "ws2_32.lib")

// Server state
static std::atomic<bool> g_serverRunning(false);
static SOCKET g_serverSocket = INVALID_SOCKET;
static std::thread g_serverThread;
static std::function<void(const char*)> g_logFunc;
static int g_serverPort = 0;

// Registered tools
struct Tool {
    std::string name;
    std::string description;
    ToolCallback callback;
};
static std::vector<Tool> g_tools;

// Helper to log messages
static void Log(const char* format, ...) {
    if (!g_logFunc) return;

    char message[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    g_logFunc(message);
}

// Simple JSON field extraction
static std::string GetJsonStringField(const std::string& json, const std::string& field) {
    std::string searchKey = "\"" + field + "\"";
    size_t pos = json.find(searchKey);
    if (pos == std::string::npos) return "";

    pos = json.find(':', pos);
    if (pos == std::string::npos) return "";

    pos = json.find_first_not_of(" \t\n\r", pos + 1);
    if (pos == std::string::npos) return "";

    if (json[pos] == '"') {
        size_t start = pos + 1;
        size_t end = json.find('"', start);
        if (end == std::string::npos) return "";
        return json.substr(start, end - start);
    }

    size_t end = json.find_first_of(",}\n\r", pos);
    if (end == std::string::npos) return "";
    return json.substr(pos, end - pos);
}

// Escape string for JSON
static std::string EscapeJson(const std::string& s) {
    std::string result;
    for (char c : s) {
        switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default: result += c; break;
        }
    }
    return result;
}

// Build tools list JSON
static std::string BuildToolsListJson() {
    std::string tools = "[";
    for (size_t i = 0; i < g_tools.size(); i++) {
        if (i > 0) tools += ",";
        tools += "{";
        tools += "\"name\":\"" + g_tools[i].name + "\",";
        tools += "\"description\":\"" + EscapeJson(g_tools[i].description) + "\",";
        tools += "\"inputSchema\":{\"type\":\"object\",\"properties\":{},\"required\":[]}";
        tools += "}";
    }
    tools += "]";
    return tools;
}

// Handle MCP JSON-RPC requests
static std::string HandleMcpRequest(const std::string& request) {
    Log("MCP Request: %.500s%s", request.c_str(), request.length() > 500 ? "..." : "");

    std::string method = GetJsonStringField(request, "method");
    std::string id = GetJsonStringField(request, "id");

    std::string response;

    if (method == "initialize") {
        response = R"({"jsonrpc":"2.0","id":")" + id + R"(","result":{)"
                   R"("protocolVersion":"2024-11-05",)"
                   R"("capabilities":{"tools":{}},)"
                   R"("serverInfo":{"name":"sims-llm","version":"1.0.0"})";
        response += "}}";
    }
    else if (method == "notifications/initialized") {
        return "";
    }
    else if (method == "tools/list") {
        response = R"({"jsonrpc":"2.0","id":")" + id + R"(","result":{)"
                   R"("tools":)" + BuildToolsListJson() + "}}";
    }
    else if (method == "tools/call") {
        size_t paramsPos = request.find("\"params\"");
        std::string toolName;
        if (paramsPos != std::string::npos) {
            std::string paramsSection = request.substr(paramsPos);
            toolName = GetJsonStringField(paramsSection, "name");
        }

        // Find and execute the tool
        bool found = false;
        for (const auto& tool : g_tools) {
            if (tool.name == toolName) {
                found = true;
                auto [content, isError] = tool.callback();

                response = R"({"jsonrpc":"2.0","id":")" + id + R"(","result":{)"
                           R"("content":[{"type":"text","text":")" + EscapeJson(content) + R"("}],)"
                           R"("isError":)" + (isError ? "true" : "false") + "}}";
                break;
            }
        }

        if (!found) {
            response = R"({"jsonrpc":"2.0","id":")" + id + R"(","error":{)"
                       R"("code":-32601,"message":"Unknown tool: )" + EscapeJson(toolName) + R"("}})";
        }
    }
    else {
        response = R"({"jsonrpc":"2.0","id":")" + id + R"(","error":{)"
                   R"("code":-32601,"message":"Method not found"}})";
    }

    Log("MCP Response: %.500s%s", response.c_str(), response.length() > 500 ? "..." : "");
    return response;
}

// Build HTTP response
static std::string BuildHttpResponse(int statusCode, const std::string& body) {
    std::string statusText;
    switch (statusCode) {
        case 200: statusText = "OK"; break;
        case 204: statusText = "No Content"; break;
        default: statusText = "OK"; break;
    }

    std::string response;
    response += "HTTP/1.1 " + std::to_string(statusCode) + " " + statusText + "\r\n";
    response += "Content-Type: application/json\r\n";
    response += "Content-Length: " + std::to_string(body.length()) + "\r\n";
    response += "Access-Control-Allow-Origin: *\r\n";
    response += "Access-Control-Allow-Methods: POST, OPTIONS\r\n";
    response += "Access-Control-Allow-Headers: Content-Type\r\n";
    response += "Connection: close\r\n";
    response += "\r\n";
    response += body;

    return response;
}

// Handle a single client connection
static void HandleClient(SOCKET clientSocket) {
    char buffer[4096];
    int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);

    if (bytesReceived > 0) {
        buffer[bytesReceived] = '\0';
        std::string request(buffer);

        std::string httpResponse;

        if (request.find("OPTIONS") == 0) {
            httpResponse = BuildHttpResponse(204, "");
        }
        else if (request.find("POST") == 0) {
            size_t bodyStart = request.find("\r\n\r\n");
            if (bodyStart != std::string::npos) {
                bodyStart += 4;
                std::string body = request.substr(bodyStart);
                std::string jsonResponse = HandleMcpRequest(body);

                if (jsonResponse.empty()) {
                    httpResponse = BuildHttpResponse(204, "");
                } else {
                    httpResponse = BuildHttpResponse(200, jsonResponse);
                }
            } else {
                httpResponse = BuildHttpResponse(200, R"({"error":"No body"})");
            }
        }
        else {
            httpResponse = BuildHttpResponse(200, R"({"error":"Use POST"})");
        }

        send(clientSocket, httpResponse.c_str(), (int)httpResponse.length(), 0);
    }

    closesocket(clientSocket);
}

// Server thread function
static void ServerLoop() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        Log("WSAStartup failed");
        return;
    }

    g_serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g_serverSocket == INVALID_SOCKET) {
        Log("Failed to create socket: %d", WSAGetLastError());
        WSACleanup();
        return;
    }

    int opt = 1;
    setsockopt(g_serverSocket, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));

    sockaddr_in serverAddr = {};
    serverAddr.sin_family = AF_INET;
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);
    serverAddr.sin_port = htons((u_short)g_serverPort);

    if (bind(g_serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        Log("Failed to bind socket: %d", WSAGetLastError());
        closesocket(g_serverSocket);
        WSACleanup();
        return;
    }

    if (listen(g_serverSocket, SOMAXCONN) == SOCKET_ERROR) {
        Log("Failed to listen: %d", WSAGetLastError());
        closesocket(g_serverSocket);
        WSACleanup();
        return;
    }

    Log("MCP Server listening on http://127.0.0.1:%d", g_serverPort);

    u_long mode = 1;
    ioctlsocket(g_serverSocket, FIONBIO, &mode);

    while (g_serverRunning) {
        SOCKET clientSocket = accept(g_serverSocket, NULL, NULL);
        if (clientSocket != INVALID_SOCKET) {
            HandleClient(clientSocket);
        }
        else {
            int err = WSAGetLastError();
            if (err != WSAEWOULDBLOCK) {
                Log("Accept error: %d", err);
            }
            Sleep(10);
        }
    }

    closesocket(g_serverSocket);
    g_serverSocket = INVALID_SOCKET;
    WSACleanup();
    Log("MCP Server shutdown");
}

// Public API

void McpServerStart(int port, std::function<void(const char*)> logFunc) {
    if (g_serverRunning) {
        return;
    }

    g_logFunc = logFunc;
    g_serverPort = port;
    g_serverRunning = true;

    Log("Starting MCP server thread...");
    g_serverThread = std::thread(ServerLoop);
}

void McpServerStop() {
    if (!g_serverRunning) {
        return;
    }

    Log("Stopping MCP server...");
    g_serverRunning = false;

    if (g_serverSocket != INVALID_SOCKET) {
        closesocket(g_serverSocket);
        g_serverSocket = INVALID_SOCKET;
    }

    if (g_serverThread.joinable()) {
        g_serverThread.join();
    }

    g_tools.clear();
    Log("MCP server stopped");
}

void McpServerRegisterTool(const std::string& name, const std::string& description, ToolCallback callback) {
    g_tools.push_back({name, description, callback});
    Log("Registered MCP tool: %s", name.c_str());
}
