#include "image.h"
#include <array>
#include <filesystem>
#include <vector>
#include <string>
#include <random>
#include <ctime>
#include <iostream>
#include <sstream>
#include <regex>
#include <sys/sysinfo.h>
#include <fcntl.h>     // Required for AT_FDCWD
#include <sys/stat.h>  // Required for statx

void clear(){
    char code[] {"\x1b[2J\x1b[H"};
    write(1, &code, sizeof(code) - 1);
}

std::vector<std::string> get_images(std::string assets_dir){
    std::vector<std::string> results;
    for (const auto& entry : std::filesystem::directory_iterator(assets_dir)){
        if (!entry.is_directory()){
            results.push_back(entry.path().string());
        }
    }
    return results;
}

std::string get_character_of_the_day(const std::vector<std::string>& images) {
    if (images.empty()) return "";

    std::time_t now = std::time(nullptr);
    std::tm* ltm = std::localtime(&now);

unsigned int hour_seed = (ltm->tm_year + 1900) * 1000000 + 
                         (ltm->tm_mon + 1) * 10000 + 
                         (ltm->tm_mday) * 100 + 
                         (ltm->tm_hour % 12); // Locks to the specific 12-hour block

    std::mt19937 gen(hour_seed);
    std::uniform_int_distribution<size_t> distrib(0, images.size() - 1);

    return images[distrib(gen)];
}

int main(){
    // 1. Image setup
    auto images = get_images("assets/");
    std::string path = get_character_of_the_day(images);
    clear();

    std::array<int, 2> size {24, 12};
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

    std::stringstream text;
    text << "\x1b[?25l";
    text << image.data.str();
    std::regex pattern("([^/]+)\\.[^.]+$");
    std::smatch match;

    if (std::regex_search(path, match, pattern)) {
        path = match[1].str();
    }

    std::vector<std::array<std::string, 2>> rows {
        {"Name", path}, 
        {"Date", date_buffer}, 
        {"Time", time_buffer},
        {"Os Age",  os_age_string},
        {"Up Time",   uptime_string},
    };

    int y = offset[1];
    for (std::array<std::string, 2> row : rows){
        text <<"\x1b[" << y << ";"<< offset[0] + size[0] + 3 << "H" << "\033[3;35m"<< row[0] << "\033[0m "  <<  row[1] << "\x1b[0m";
        y += 1;
    }
    text <<"\x1b[?25h";
    text <<"\x1b[" << size[1] + 1<< ";"<< 0 << "H" << "\n";

    std::cout << text.str();

    return 0;
}
