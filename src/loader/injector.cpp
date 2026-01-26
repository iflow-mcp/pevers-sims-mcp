#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>

// Helper function to check if file exists using Windows API
bool FileExists(const char* path) {
    DWORD attrib = GetFileAttributesA(path);
    return (attrib != INVALID_FILE_ATTRIBUTES && !(attrib & FILE_ATTRIBUTE_DIRECTORY));
}

bool InjectDLL(DWORD processId, const char* dllPath) {
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, processId);
    if (!hProcess) {
        printf("[ERROR] Failed to open process. Error code: %lu\n", GetLastError());
        return false;
    }

    size_t dllPathLen = strlen(dllPath) + 1;
    LPVOID remoteDllPath = VirtualAllocEx(hProcess, NULL, dllPathLen, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remoteDllPath) {
        printf("[ERROR] Failed to allocate memory in target process. Error code: %lu\n", GetLastError());
        CloseHandle(hProcess);
        return false;
    }

    if (!WriteProcessMemory(hProcess, remoteDllPath, dllPath, dllPathLen, NULL)) {
        printf("[ERROR] Failed to write DLL path to target process. Error code: %lu\n", GetLastError());
        VirtualFreeEx(hProcess, remoteDllPath, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }

    HMODULE hKernel32 = GetModuleHandleA("kernel32.dll");
    LPVOID loadLibraryAddr = (LPVOID)GetProcAddress(hKernel32, "LoadLibraryA");

    HANDLE hThread = CreateRemoteThread(hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)loadLibraryAddr, remoteDllPath, 0, NULL);
    if (!hThread) {
        printf("[ERROR] Failed to create remote thread. Error code: %lu\n", GetLastError());
        VirtualFreeEx(hProcess, remoteDllPath, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }

    WaitForSingleObject(hThread, INFINITE);

    CloseHandle(hThread);
    VirtualFreeEx(hProcess, remoteDllPath, 0, MEM_RELEASE);
    CloseHandle(hProcess);

    printf("[SUCCESS] DLL injected successfully!\n");
    return true;
}

bool LaunchAndInject(const char* exePath, const char* dllPath, const char* workingDir) {
    // Get absolute path for the DLL
    char fullDllPath[MAX_PATH];
    GetFullPathNameA(dllPath, MAX_PATH, fullDllPath, NULL);

    printf("[INFO] Launching: %s\n", exePath);
    printf("[INFO] Working directory: %s\n", workingDir);
    printf("[INFO] DLL to inject: %s\n", fullDllPath);

    STARTUPINFOA si = { 0 };
    PROCESS_INFORMATION pi = { 0 };
    si.cb = sizeof(si);

    // Create process in suspended state with proper working directory
    if (!CreateProcessA(
        exePath,
        NULL,
        NULL,
        NULL,
        FALSE,
        CREATE_SUSPENDED,
        NULL,
        workingDir,  // Set working directory to game folder
        &si,
        &pi
    )) {
        printf("[ERROR] Failed to launch process. Error code: %lu\n", GetLastError());
        printf("[INFO] You may need to run this as Administrator\n");
        return false;
    }

    printf("[SUCCESS] Process created (PID: %lu)\n", pi.dwProcessId);
    printf("[INFO] Injecting DLL...\n");

    // Give the process a moment to initialize
    Sleep(100);

    // Inject the DLL
    bool injected = InjectDLL(pi.dwProcessId, fullDllPath);

    // Resume the process
    ResumeThread(pi.hThread);

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    return injected;
}

int main(int argc, char* argv[]) {
    printf("===========================================\n");
    printf("  Sims 1 DLL Injector\n");
    printf("===========================================\n\n");

    // Get the directory where this executable is located
    char exePath[MAX_PATH];
    char exeDir[MAX_PATH];
    char simsExePath[MAX_PATH];
    char dllPath[MAX_PATH];

    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    strcpy_s(exeDir, MAX_PATH, exePath);

    // Get directory path by removing the filename
    char* lastSlash = strrchr(exeDir, '\\');
    if (lastSlash) {
        *lastSlash = '\0';
    }

    // Look for sims.exe in the same directory as the injector
    sprintf_s(simsExePath, MAX_PATH, "%s\\sims.exe", exeDir);
    sprintf_s(dllPath, MAX_PATH, "%s\\sims_hook.dll", exeDir);

    printf("[INFO] Looking for sims.exe at: %s\n", simsExePath);

    // Check if sims.exe exists
    if (!FileExists(simsExePath)) {
        printf("[ERROR] sims.exe not found at: %s\n", simsExePath);
        printf("[INFO] Please copy sims_injector.exe and sims_hook.dll to the game folder\n");
        return 1;
    }

    // Check if DLL exists
    if (!FileExists(dllPath)) {
        printf("[ERROR] DLL not found at: %s\n", dllPath);
        printf("[INFO] Please ensure sims_hook.dll is in the same directory as the injector\n");
        return 1;
    }

    // Use the same directory as working directory so the game can find its data files
    if (!LaunchAndInject(simsExePath, dllPath, exeDir)) {
        printf("\n[FAILED] Injection failed. Try running as Administrator.\n");
        printf("Press Enter to exit...\n");
        getchar();
        return 1;
    }

    // Get temp path to inform user where log is located
    char tempPath[MAX_PATH];
    GetTempPathA(MAX_PATH, tempPath);

    printf("\n[SUCCESS] The Sims 1 launched with DLL injected!\n");
    printf("\n");
    printf("The hook is now running inside the game process.\n");
    printf("Check the log file for output:\n");
    printf("  %ssims_llm_hook.log\n", tempPath);
    printf("\n");
    printf("You can monitor the log in real-time with:\n");
    printf("  powershell Get-Content \"%ssims_llm_hook.log\" -Wait\n", tempPath);
    printf("\n");
    printf("The injector will exit now. The game is running.\n");
    printf("\n");
    printf("Exiting in 2 seconds...\n");
    Sleep(2000);

    return 0;
}
