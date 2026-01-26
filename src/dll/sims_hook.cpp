#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <share.h>
#include <thread>
#include <atomic>
#include <ctime>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>

#include "mcp_server.h"
#include "game_manager.h"

std::atomic<bool> g_running(true);
FILE* g_logFile = nullptr;

// Pointer chain: "sims.exe"+0x00A07194 -> +0x4 -> +0x20 -> +0x90
constexpr uintptr_t BASE_OFFSET = 0x00A07194;
constexpr uintptr_t POINTER_OFFSETS[] = { 0x4, 0x20, 0x90 };

constexpr int MCP_SERVER_PORT = 8765;
constexpr size_t MAX_PERSONS = 32;

void Log(const char* format, ...) {
    time_t now = time(NULL);
    struct tm timeinfo;
    localtime_s(&timeinfo, &now);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%H:%M:%S", &timeinfo);

    char message[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    char fullMessage[1152];
    sprintf_s(fullMessage, sizeof(fullMessage), "[%s] %s", timestamp, message);

    if (g_logFile) {
        fprintf(g_logFile, "%s\n", fullMessage);
        fflush(g_logFile);
    }

    char debugLine[1200];
    sprintf_s(debugLine, sizeof(debugLine), "[SIMS-LLM] %s\n", fullMessage);
    OutputDebugStringA(debugLine);
}

struct PersonData {
    uint32_t id;
    char name[256];
    float energy;
    float comfort;
    float hunger;
    float hygiene;
    float bladder;
    float room;
    float social;
    float fun;
    float mood;
};

enum ReadPersonsResult {
    READ_OK = 0,
    READ_ERR_GAMEMANAGER_NULL,
    READ_ERR_HOUSEMANAGER_NULL,
    READ_ERR_ARRAY_NULL,
    READ_ERR_EXCEPTION
};

int GetHouseholdMoney() {
    __try {
        HMODULE simsBase = GetModuleHandleA("sims.exe");
        if (simsBase == nullptr) return -1;

        uintptr_t address = reinterpret_cast<uintptr_t>(simsBase) + BASE_OFFSET;

        for (size_t i = 0; i < sizeof(POINTER_OFFSETS) / sizeof(POINTER_OFFSETS[0]) - 1; i++) {
            uintptr_t ptr = *reinterpret_cast<uintptr_t*>(address);
            if (ptr == 0) return -1;
            address = ptr + POINTER_OFFSETS[i];
        }

        uintptr_t finalPtr = *reinterpret_cast<uintptr_t*>(address);
        if (finalPtr == 0) return -1;

        constexpr size_t lastIdx = sizeof(POINTER_OFFSETS) / sizeof(POINTER_OFFSETS[0]) - 1;
        return *reinterpret_cast<int*>(finalPtr + POINTER_OFFSETS[lastIdx]);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

static ReadPersonsResult ReadPersonsFromMemory(PersonData* outPersons, size_t maxPersons, size_t* outCount) {
    *outCount = 0;

    __try {
        GameManager** ppGameManager = reinterpret_cast<GameManager**>(G_PGAMEMANAGER_ADDR);
        if (ppGameManager == nullptr || *ppGameManager == nullptr)
            return READ_ERR_GAMEMANAGER_NULL;

        GameManager* gameManager = *ppGameManager;
        HouseManager* houseManager = gameManager->pHouseManager;
        if (houseManager == nullptr)
            return READ_ERR_HOUSEMANAGER_NULL;

        Family* currentFamily = houseManager->pCurrentFamily;
        if (currentFamily == nullptr || IsBadReadPtr(currentFamily, sizeof(Family)))
            return READ_ERR_HOUSEMANAGER_NULL;

        FamilyMember** membersStart = currentFamily->membersStart;
        FamilyMember** membersEnd = currentFamily->membersEnd;
        if (membersStart == nullptr || membersEnd == nullptr)
            return READ_ERR_ARRAY_NULL;

        size_t memberCount = membersEnd - membersStart;
        if (memberCount > 100)
            return READ_ERR_ARRAY_NULL;

        size_t validCount = 0;
        for (FamilyMember** pm = membersStart; pm != membersEnd && validCount < maxPersons; pm++) {
            if (IsBadReadPtr(pm, sizeof(FamilyMember*))) continue;

            FamilyMember* member = *pm;
            if (member == nullptr || IsBadReadPtr(member, 0x800)) continue;

            uintptr_t memberAddr = reinterpret_cast<uintptr_t>(member);

            // Filter by selected flag (bit 1 of flags at 0x114)
            uint32_t flags_114 = *reinterpret_cast<uint32_t*>(memberAddr + 0x114);
            if (((flags_114 >> 1) & 1) == 0) continue;

            PersonData* data = &outPersons[validCount];
            data->id = 0;
            data->name[0] = '\0';

            // Get Sim pointer and read ID/name
            Sim* sim = *reinterpret_cast<Sim**>(memberAddr + 0x120);
            if (sim != nullptr && !IsBadReadPtr(sim, sizeof(Sim))) {
                uintptr_t simAddr = reinterpret_cast<uintptr_t>(sim);

                // Name at Sim+0x2C
                if (!IsBadReadPtr(reinterpret_cast<void*>(simAddr + 0x2C), 64)) {
                    strncpy_s(data->name, sizeof(data->name),
                              reinterpret_cast<const char*>(simAddr + 0x2C), _TRUNCATE);
                }

                // ID via IdentityData at Sim+0x60
                IdentityData* identity = sim->pIdentityData;
                if (identity != nullptr && !IsBadReadPtr(identity, sizeof(IdentityData))) {
                    data->id = identity->id;
                }
            }

            // Motive offsets verified from SimLog_WriteFullHeader + RecordSimLogEntry
            data->mood    = *reinterpret_cast<float*>(memberAddr + 0x79C);
            data->energy  = *reinterpret_cast<float*>(memberAddr + 0x7A4);
            data->comfort = *reinterpret_cast<float*>(memberAddr + 0x7A8);
            data->hunger  = *reinterpret_cast<float*>(memberAddr + 0x7AC);
            data->hygiene = *reinterpret_cast<float*>(memberAddr + 0x7B0);
            data->bladder = *reinterpret_cast<float*>(memberAddr + 0x7B4);
            data->room    = *reinterpret_cast<float*>(memberAddr + 0x7C4);
            data->social  = *reinterpret_cast<float*>(memberAddr + 0x7C8);
            data->fun     = *reinterpret_cast<float*>(memberAddr + 0x7CC);

            validCount++;
        }

        *outCount = validCount;
        return READ_OK;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return READ_ERR_EXCEPTION;
    }
}

std::pair<std::vector<PersonData>, std::string> GetAllPersons() {
    std::vector<PersonData> persons;
    PersonData buffer[MAX_PERSONS];
    size_t count = 0;

    ReadPersonsResult result = ReadPersonsFromMemory(buffer, MAX_PERSONS, &count);

    switch (result) {
        case READ_OK:
            for (size_t i = 0; i < count; i++)
                persons.push_back(buffer[i]);
            return {persons, ""};
        case READ_ERR_GAMEMANAGER_NULL:
            return {persons, "GameManager not initialized. The game may not be fully loaded."};
        case READ_ERR_HOUSEMANAGER_NULL:
            return {persons, "No family/lot loaded."};
        case READ_ERR_ARRAY_NULL:
            return {persons, "Person array not initialized."};
        case READ_ERR_EXCEPTION:
            return {persons, "Exception while reading memory."};
        default:
            return {persons, "Unknown error."};
    }
}

std::string FormatPersonsData(const std::vector<PersonData>& persons) {
    std::ostringstream oss;

    if (persons.empty())
        return "No Sims found on the current lot.";

    oss << "Sims on Current Lot (" << persons.size() << " Sims):\n";
    oss << "=====================================\n\n";

    for (size_t i = 0; i < persons.size(); i++) {
        const PersonData& p = persons[i];
        if (p.name[0] != '\0')
            oss << p.name << " (ID: " << p.id << ")\n";
        else
            oss << "Sim #" << (i + 1) << " (ID: " << p.id << ")\n";

        oss << std::fixed << std::setprecision(1);
        oss << "  Energy:  " << p.energy << "\n";
        oss << "  Comfort: " << p.comfort << "\n";
        oss << "  Hunger:  " << p.hunger << "\n";
        oss << "  Hygiene: " << p.hygiene << "\n";
        oss << "  Bladder: " << p.bladder << "\n";
        oss << "  Room:    " << p.room << "\n";
        oss << "  Social:  " << p.social << "\n";
        oss << "  Fun:     " << p.fun << "\n";
        oss << "  Mood:    " << p.mood << "\n";

        if (i < persons.size() - 1)
            oss << "\n";
    }

    return oss.str();
}

void RegisterMcpTools() {
    McpServerRegisterTool(
        "get_household_money",
        "Get the current household money (Simoleons) from The Sims",
        []() -> std::pair<std::string, bool> {
            int money = GetHouseholdMoney();
            if (money == -1)
                return {"Failed to read household money.", true};
            return {"Current household money: " + std::to_string(money) + " Simoleons", false};
        }
    );

    McpServerRegisterTool(
        "get_household_persons",
        "Get all Sims in the current household with their motive values",
        []() -> std::pair<std::string, bool> {
            auto [persons, error] = GetAllPersons();
            if (!error.empty())
                return {error, true};
            return {FormatPersonsData(persons), false};
        }
    );
}

void HookMainLoop() {
    char logPath[MAX_PATH];
    GetTempPathA(MAX_PATH, logPath);
    strcat_s(logPath, MAX_PATH, "sims_llm_hook.log");
    g_logFile = _fsopen(logPath, "w", _SH_DENYWR);

    Log("SIMS-LLM Hook DLL Loaded (PID: %lu, Log: %s)", GetCurrentProcessId(), logPath);

    RegisterMcpTools();
    McpServerStart(MCP_SERVER_PORT, [](const char* msg) { Log("%s", msg); });

    while (g_running)
        Sleep(1000);

    McpServerStop();
    Log("Hook terminated");

    if (g_logFile) {
        fclose(g_logFile);
        g_logFile = nullptr;
    }
}

DWORD WINAPI HookThreadProc(LPVOID lpParameter) {
    HookMainLoop();
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    switch (ul_reason_for_call) {
        case DLL_PROCESS_ATTACH: {
            DisableThreadLibraryCalls(hModule);
            HANDLE hThread = CreateThread(NULL, 0, HookThreadProc, NULL, 0, NULL);
            if (hThread) CloseHandle(hThread);
            break;
        }
        case DLL_PROCESS_DETACH:
            g_running = false;
            break;
    }
    return TRUE;
}
