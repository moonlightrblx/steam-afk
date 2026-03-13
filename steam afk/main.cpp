#include <Windows.h>
#include <Psapi.h>
#include <cstdio>
#include <chrono>
#include <thread>
#include <ctime>
#include <string>
#include <TlHelp32.h>

void get_process_info(char* name_buf, size_t name_size, char* path_buf, size_t path_size) {
    HMODULE hMods[1024];
    DWORD cbNeeded;
    HANDLE hProcess = GetCurrentProcess();

    if (EnumProcessModules(hProcess, hMods, sizeof(hMods), &cbNeeded) && cbNeeded >= sizeof(HMODULE)) {
        GetModuleBaseNameA(hProcess, hMods[0], name_buf, static_cast<DWORD>(name_size));
        GetModuleFileNameExA(hProcess, hMods[0], path_buf, static_cast<DWORD>(path_size));
    }
    else {
        strcpy_s(name_buf, name_size, "unknown");
        strcpy_s(path_buf, path_size, "unknown");
    }
}

void get_local_time(char* time_buf, size_t buf_size) {
    time_t now = time(0);
    struct tm local;
    localtime_s(&local, &now);
    strftime(time_buf, buf_size, "%Y-%m-%d %H:%M:%S", &local);
}

double get_memory_usage_mb() {
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return pmc.WorkingSetSize / 1024.0 / 1024.0; // MB
    }
    return 0.0;
}



void set_console_color(WORD color) {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), color);
}

int main() {
    char exe_name[64];
    char exe_path[MAX_PATH];
    get_process_info(exe_name, sizeof(exe_name), exe_path, sizeof(exe_path));

    size_t len = strlen(exe_name);
    if (len > 4 && strcmp(exe_name + len - 4, ".exe") == 0)
        exe_name[len - 4] = 0;

    auto start = std::chrono::steady_clock::now();

    while (true) {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - start).count();
        int hours = static_cast<int>(elapsed / 3600);
        int minutes = static_cast<int>((elapsed % 3600) / 60);
        int seconds = static_cast<int>(elapsed % 60);

        char time_str[64];
        get_local_time(time_str, sizeof(time_str));
        system("cls");

        set_console_color(11);
        printf("Steam AFK Tracker\n");
        set_console_color(7); 
        printf("Created by _.eliluvsyou._ on Discord <3\n");
        printf("=======================================\n");

        set_console_color(10); // green
        printf("Game:         "); set_console_color(7); printf("%s\n", exe_name);
        set_console_color(10); printf("Exe Path:     "); set_console_color(7); printf("%s\n", exe_path);
        set_console_color(10); printf("Uptime:       "); set_console_color(7); printf("%02d:%02d:%02d\n", hours, minutes, seconds);
        set_console_color(10); printf("Local Time:   "); set_console_color(7); printf("%s\n", time_str);
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    return 0;
}
