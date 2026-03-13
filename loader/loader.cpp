#include <Windows.h>
#include <iostream>
#include <string>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <fstream>
#include <thread>

namespace fs = std::filesystem;

// trims leading/trailing spaces
std::string trim(const std::string& s) {
	auto start = s.begin();
	while (start != s.end() && std::isspace(*start)) start++;
	auto end = s.end();
	do {
		end--;
	} while (std::distance(start, end) > 0 && std::isspace(*end));
	return std::string(start, end + 1);
}

// gets last error message string
std::string get_last_error_as_string(DWORD err_code) {
	LPSTR msg_buf = nullptr;
	size_t size = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
		NULL, err_code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPSTR)&msg_buf, 0, NULL);

	std::string message(msg_buf, size);
	LocalFree(msg_buf);
	return message;
}

// rename file with error checking and overwrite existing backup
bool rename_file(const std::string& old_name, const std::string& new_name) {
	if (fs::exists(new_name)) {
		std::cout << "[info] backup file exists, deleting: " << new_name << "\n";
		if (!DeleteFileA(new_name.c_str())) {
			DWORD err = GetLastError();
			std::cerr << "[error] failed to delete existing backup file. code: " << err << " msg: " << get_last_error_as_string(err) << "\n";
			return false;
		}
	}
	if (!MoveFileExA(old_name.c_str(), new_name.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH)) {
		DWORD err = GetLastError();
		std::cerr << "[error] failed to rename file from '" << old_name << "' to '" << new_name << "'. code: " << err << " msg: " << get_last_error_as_string(err) << "\n";
		return false;
	}
	return true;
}

// Function to find all executables in the folder
std::vector<std::string> find_exes_in_folder(const std::string& folder_path) {
	std::vector<std::string> exe_files;
	for (const auto& entry : fs::directory_iterator(folder_path)) {
		if (entry.is_regular_file() && entry.path().extension() == ".exe") {
			exe_files.push_back(entry.path().filename().string());
		}
	}
	return exe_files;
}

// Function to search through Steam installation for all game folders with executables
std::vector<std::string> find_all_games_with_exes(const std::string& steam_folder) {
	std::vector<std::string> all_games;

	std::string steamapps_path = steam_folder + "\\steamapps\\common";
	if (!fs::exists(steamapps_path)) {
		std::cerr << "[error] steamapps folder does not exist: " << steamapps_path << "\n";
		return all_games;
	}

	for (const auto& entry : fs::directory_iterator(steamapps_path)) {
		if (entry.is_directory()) {
			std::string game_folder = entry.path().string();
			std::vector<std::string> exe_files = find_exes_in_folder(game_folder);

			if (!exe_files.empty()) {
				all_games.push_back(game_folder);  // Add game folder if it contains executables
			}
		}
	}

	return all_games;
}

// Function to get the App ID of a game based on its folder
std::string get_app_id_from_folder(const std::string& game_folder) {
	std::string app_id_path = game_folder + "\\appmanifest_*.acf";  // Find the appmanifest file which contains App ID
	for (const auto& entry : fs::directory_iterator(game_folder)) {
		if (entry.path().extension() == ".acf") {
			std::ifstream file(entry.path());
			std::string line;
			while (std::getline(file, line)) {
				if (line.find("\"appid\"") != std::string::npos) {
					size_t start = line.find(":") + 2;  // Skip ":"
					size_t end = line.find(",", start);
					return line.substr(start, end - start);
				}
			}
		}
	}
	return "";
}

void launch_game_via_steam(const std::string& app_id) {
	std::string steam_url = "steam://run/" + app_id;
	ShellExecuteA(NULL, "open", steam_url.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

bool copy_and_rename_file(const std::string& source_file, const std::string& destination_folder, const std::string& new_name) {
	std::string destination_file = destination_folder + "\\" + new_name;
	if (!CopyFileA(source_file.c_str(), destination_file.c_str(), FALSE)) {
		DWORD err = GetLastError();
		std::cerr << "[error] failed to copy file from '" << source_file << "' to '" << destination_file << "'. code: " << err << " msg: " << get_last_error_as_string(err) << "\n";
		return false;
	}
	std::cout << "[info] copied and renamed 'steam afk.exe' to game folder as: " << new_name << "\n";
	return true;
}

int main() {
	// Get Steam path
	char* program_files_x86 = nullptr;
	size_t len = 0;
	errno_t err = _dupenv_s(&program_files_x86, &len, "ProgramFiles(x86)");
	if (err || !program_files_x86) {
		std::cerr << "[error] failed to get ProgramFiles(x86) environment variable\n";
		return 1;
	}
	std::string steam_path = std::string(program_files_x86) + "\\Steam";
	free(program_files_x86);

	if (!fs::exists(steam_path)) {
		std::cerr << "[error] steam path does not exist: " << steam_path << "\n";
		return 1;
	}

	// Find all games
	std::vector<std::string> all_games = find_all_games_with_exes(steam_path);

	if (all_games.empty()) {
		std::cerr << "[error] no games found in Steam library\n";
		return 1;
	}

	// Display the list of found games
	std::cout << "Found the following games in your Steam library:\n";
	for (size_t i = 0; i < all_games.size(); ++i) {
		std::cout << i + 1 << ". " << all_games[i] << "\n";
	}

	std::cout << "Select the number of the game you want to work with: ";
	int game_choice = 0;
	std::cin >> game_choice;
	std::cin.ignore();  // Ignore newline character after number input

	if (game_choice < 1 || game_choice > all_games.size()) {
		std::cerr << "[error] invalid selection\n";
		return 1;
	}

	std::string selected_game_folder = all_games[game_choice - 1];
	std::vector<std::string> exe_files = find_exes_in_folder(selected_game_folder);

	std::cout << "Found the following executables in the selected game folder:\n";
	for (size_t i = 0; i < exe_files.size(); ++i) {
		std::cout << i + 1 << ". " << exe_files[i] << "\n";
	}

	std::cout << "Select the executable you want to work with: ";
	int exe_choice = 0;
	std::cin >> exe_choice;
	std::cin.ignore();  // Ignore newline character after number input

	if (exe_choice < 1 || exe_choice > exe_files.size()) {
		std::cerr << "[error] invalid selection\n";
		return 1;
	}

	std::string exe_name = exe_files[exe_choice - 1];
	std::string original_exe = selected_game_folder + "\\" + exe_name;
	std::string backup_exe = original_exe + ".old";

	std::cout << "Do you want to (1) replace exe or (2) revert exe? [1/2]: ";
	std::string choice_raw;
	std::getline(std::cin, choice_raw);
	std::string choice = trim(choice_raw);

	if (choice != "1" && choice != "2") {
		std::cerr << "[error] invalid choice\n";
		return 1;
	}

	if (choice == "1") {
		std::string steamafk_exe = "steam afk.exe";

		if (!fs::exists(original_exe)) {
			std::cerr << "[error] original exe does not exist: " << original_exe << "\n";
			return 1;
		}
		if (!fs::exists(steamafk_exe)) {
			std::cerr << "[error] steamafk exe does not exist: " << steamafk_exe << "\n";
			return 1;
		}

		std::cout << "[loader] renaming original exe -> backup ... ";
		if (!rename_file(original_exe, backup_exe)) return 1;
		std::cout << "done\n";

		std::cout << "[loader] copying and renaming steamafk exe -> game exe ... ";
		if (!copy_and_rename_file(steamafk_exe, selected_game_folder, exe_name)) return 1;
		std::cout << "done\n";
		std::cout << "[loader] replacement completed successfully!\n";
	}
	else if (choice == "2") {
		if (!fs::exists(backup_exe)) {
			std::cerr << "[error] backup exe does not exist: " << backup_exe << "\n";
			return 1;
		}
		if (fs::exists(original_exe)) {
			std::cout << "[loader] deleting current modified exe ... ";
			if (!DeleteFileA(original_exe.c_str())) {
				DWORD err = GetLastError();
				std::cerr << "[error] failed to delete modified exe. code: " << err << " msg: " << get_last_error_as_string(err) << "\n";
				return 1;
			}
			std::cout << "done\n";
		}
		std::cout << "[loader] restoring backup exe -> original exe ... ";
		if (!rename_file(backup_exe, original_exe)) return 1;
		std::cout << "done\n";
		std::cout << "[loader] revert completed successfully!\n";
	}

	// Get the App ID from the game's folder and launch the game
	std::string app_id = get_app_id_from_folder(selected_game_folder);
	if (!app_id.empty()) {
		std::cout << "[info] launching game with App ID: " << app_id << "\n";
		launch_game_via_steam(app_id);
	}

	return 0;
}
