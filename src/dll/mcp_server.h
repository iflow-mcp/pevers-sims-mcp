#pragma once

#include <string>
#include <functional>

// Callback type for tool execution
// Returns the result string and whether it was an error
using ToolCallback = std::function<std::pair<std::string, bool>()>;

// Initialize and start the MCP server on the specified port
// logFunc: function to call for logging messages
void McpServerStart(int port, std::function<void(const char*)> logFunc);

// Stop the MCP server and clean up resources
void McpServerStop();

// Register a tool with the MCP server
// name: tool name (e.g., "get_household_money")
// description: human-readable description of what the tool does
// callback: function to call when the tool is invoked
void McpServerRegisterTool(const std::string& name, const std::string& description, ToolCallback callback);
