#include "image.h"
#include <array>
#include <filesystem>
#include <unistd.h>
#include <vector>
#include <string>
#include <fstream>
#include <ctime>
#include <iostream>
#include <sstream>
#include <regex>
#include <sys/sysinfo.h>
#include <fcntl.h>     // Required for AT_FDCWD
#include <sys/stat.h>  // Required for statx

std::vector<std::string> get_images(std::string assets_dir){
    std::vector<std::string> results;
    for (const auto& entry : std::filesystem::directory_iterator(assets_dir)){
        if (!entry.is_directory()){
            results.push_back(entry.path().string());
        }
    }
    return results;
}

std::string choose_image(const std::vector<std::string>& images) {
    if (images.empty()) return "";
    
    std::time_t t = std::time(nullptr);
    std::tm* now = std::localtime(&t);
    int day_of_year = now->tm_yday; 
    
    pid_t current_session = getsid(0);
    std::string file_path = "/tmp/anime-fetch";
    std::vector<std::string> sessions {};
    
    // 1. Read all existing session lines safely
    if (std::filesystem::exists(file_path)) {
        std::ifstream file(file_path);
        if (!file) {
            return images[day_of_year % images.size()];
        }
        std::string line;
        while (std::getline(file, line)) {
            if (line.size() > 1) {
                sessions.push_back(line);
            }
        }
        file.close();
    } 

    int index = -1;
    std::vector<std::string> active_sessions;

    // 2. Parse sessions and filter out dead ones without breaking early
    for (const std::string& s : sessions) {
        std::stringstream ss(s);
        std::string session_id_str, image_index_str;
        
        if (std::getline(ss, session_id_str, ',') && std::getline(ss, image_index_str)) {
            pid_t sid = std::stoi(session_id_str);
            int img_idx = std::stoi(image_index_str);
            
            if (sid == current_session) {
                index = img_idx;
                active_sessions.push_back(s); // Keep our own session
            } else if (kill(sid, 0) == 0) {
                active_sessions.push_back(s); // Keep other active sessions
            }
            // Dead sessions are naturally ignored here because we don't push them
        }
    }

    // 3. If current session wasn't found, assign a new index and save state
    if (index == -1) {
        index = (active_sessions.size() + day_of_year) % images.size();
        
        // Construct the new session line
        std::string current_session_line = std::to_string(current_session) + "," + std::to_string(index);
        active_sessions.push_back(current_session_line);

        // Rewrite the file with ONLY the genuinely alive sessions + the current one
        std::ofstream file(file_path);
        for (const std::string& line : active_sessions) {
            file << line << "\n";
        }
    }

    return images[index];
}
int main(){
    int height = 25;
    auto images = get_images("assets/");
    std::string path = choose_image(images);

    std::array<int, 2> size {height, (height - 1) /2};
    std::array<int, 2> offset {2, 2};
    Image image(path, size, offset);

    // 2. Dates and Times
    std::time_t now = std::time(nullptr);
    std::tm* ltm = std::localtime(&now);
    
    char time_buffer[80];
    char date_buffer[80];
    std::strftime(time_buffer, sizeof(time_buffer), "%I:%M %p", ltm);
    std::strftime(date_buffer, sizeof(date_buffer), "%A, %B %d, %Y", ltm);

    // 3. Dynamic Uptime calculation
    struct sysinfo si;
    sysinfo(&si);
    long uptime_mins = si.uptime / 60;
    long uptime_hours = uptime_mins / 60;
    std::string uptime_string = std::to_string(uptime_hours) + "h " + std::to_string(uptime_mins % 60) + "m";

    // 4. Exact fastfetch OS Age replication using statx
    std::string os_age_string = "Unknown";
    struct statx stxbuf;
    
    // Requesting STATX_BTIME matches exactly what 'stat -c %W' does
    if (statx(AT_FDCWD, "/", AT_STATX_SYNC_AS_STAT, STATX_BTIME, &stxbuf) == 0) {
        if (stxbuf.stx_mask & STATX_BTIME) {
            std::time_t birth_install = stxbuf.stx_btime.tv_sec; // This is your %W
            double time_progression = std::difftime(now, birth_install);
            long days_difference = static_cast<long>(time_progression / 86400);
            os_age_string = std::to_string(days_difference) + " days";
        }
    }

    // 5. Battery Percentage Fetching
    std::string battery_string = "N/A";
    std::ifstream bat_file("/sys/class/power_supply/BAT0/capacity");
    if (!bat_file) {
        bat_file.open("/sys/class/power_supply/BAT1/capacity"); // Fallback for some systems
    }
    if (bat_file) {
        std::string capacity;
        if (bat_file >> capacity) {
            battery_string = capacity + "%";
        }
        bat_file.close();
    } else {
        battery_string = "Desktop / No Battery"; 
    }

    std::regex pattern("([^/]+)\\.[^.]+$");
    std::smatch match;
    if (std::regex_search(path, match, pattern)) {
        path = match[1].str();
    }

    std::stringstream text;
    text << "\x1b[?25l";
    text << "\x1b[2J\x1b[H";
    text << image.data.str();

    std::vector<std::array<std::string, 2>> rows {
        {"Name",    path}, 
        {"Date",    date_buffer}, 
        {"Time",    time_buffer},
        {"Battery", battery_string}, 
        {"Os Age",  os_age_string},
        {"Up Time", uptime_string},
    };

    int y = offset[1];
    for (std::array<std::string, 2> row : rows){
        text <<"\x1b[" << y << ";"<< offset[0] + size[0] + 3 << "H" << "\033[3;35m"<< row[0] << "\033[0m "  <<  row[1] << "\x1b[0m";
        y += 1;
    }
    text <<"\x1b[?25h";
    text <<"\x1b[" << size[1] + 1<< ";"<< 1 << "H" << "\n";

    std::cout << text.str();

    return 0;
}
