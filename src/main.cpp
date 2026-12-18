#include "image.h"
#include <array>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <unistd.h>
#include <unordered_map>
#include <utility>
#include <vector>
#include <string>
#include <fstream>
#include <ctime>
#include <iostream>
#include <sstream>
#include <regex>
#include <sys/sysinfo.h>
#include <fcntl.h>     
#include <sys/stat.h> 
#include <numeric>
#include <algorithm>
#include <random>
#include <functional>

std::vector<std::string> get_images(const std::string& assets_dir){
    std::vector<std::string> results;
    for (const auto& entry : std::filesystem::directory_iterator(assets_dir)){
        if (!entry.is_directory()){
            results.push_back(std::filesystem::canonical(entry.path()).string());
        }
    }
    return results;
}
std::vector<int> get_order(int size, int day){
    std::vector<int> order(size); 
    std::iota(order.begin(), order.end(), 0);
    std::mt19937 gen(day);
    std::shuffle(order.begin(), order.end(), gen);
    return order;
}

struct session{
    int session_id;
    int index;
    bool active;
};

session get_session(const std::string& str){
    std::stringstream ss(str);
    std::string session_id_str, image_index_str;
    pid_t sid = -1;
    int img_idx = -1;
    bool active = false;
    if (std::getline(ss, session_id_str, ',') && std::getline(ss, image_index_str)) {
        sid = std::stoi(session_id_str);
        img_idx = std::stoi(image_index_str);
        if (kill(sid, 0) == 0) {
            active = true;
        }
    }
    if (sid == -1 || img_idx == -1){
        throw std::runtime_error{"Line was malformed and could not be parsed correctly"};
    }
    return session{sid, img_idx, active};
}

std::vector<session> parse_file(const std::string& file_path){
    std::vector<session> sessions {};
    
    if (std::filesystem::exists(file_path)) {
        std::ifstream file(file_path);
        if (file) {
            std::string line;
            while (std::getline(file, line)) {
                if (line.size() > 1) {
                    session sesh = get_session(line);
                    if (sesh.active){
                        sessions.push_back(sesh);
                    }
                }
            }
        }
        file.close();
    } 
    return sessions;
}

std::string choose_image(const std::vector<std::string>& images, std::string state_file){
    if (images.empty()) return "";

    
    pid_t current_session = getsid(0);

    std::string file_path = state_file;
    std::vector<session> active_sessions = parse_file(file_path);

    int index = -1;

    std::ofstream file(file_path);
    for (const session& sesh : active_sessions) {
        if (sesh.session_id == current_session){
            index = sesh.index;
        }
        file << sesh.session_id << ","<< sesh.index << "\n";
    }
    if (index == -1){
        std::time_t t = std::time(nullptr);
        int day_of_year = std::localtime(&t)->tm_yday;
        index = get_order(images.size(), day_of_year)[active_sessions.size() % images.size()];
        file << current_session << ","<< index << "\n";
    }
    file.close();
    return images[index];
}

template<typename K, typename V>
bool map_contains(K key, std::unordered_map<K, V>& config){
    return config.find(key) != config.end();
}

std::unordered_map<std::string, std::string> parse_config(std::string config_file){
    std::ifstream file(config_file);
    std::unordered_map<std::string, std::string> conf;
    if (!file.is_open()){
        return conf;
    }
    std::string line = "";
    while (std::getline(file, line)){
        if (line == ""){
            continue;
        }
        auto split = line.find(':');
        if (split == line.npos){
            throw std::runtime_error("Error parsing config file. Line: '" + line + "' No : found.");
        }
        std::string value = line.substr(split + 1);
        conf[line.substr(0, split)] = value.substr(value.find_first_not_of(" "), value.find_last_not_of(" "));
    }
    return conf;
}

std::unordered_map<std::string, std::string> parse_args(int argc, char* argv[]){
    std::unordered_map<std::string, std::string> args;
    if (argc > 1){
        std::string key = "";
        for (size_t i = 1; i < argc; i ++){
            std::string arg = argv[i];
            if (arg[0] == '-' && arg[1] == '-'){
                key = arg.substr(arg.find_first_not_of("-"));
                args[key] = "";
            }
            else if (key != ""){
                args[key] = arg;
            }
        }
    }
    return args;
}

std::string get_config_value(std::string key, std::unordered_map<std::string, std::string>& args, std::unordered_map<std::string, std::string>& config, std::string defualt_value){
    std::string value = defualt_value;
    if (map_contains<std::string, std::string>(key, config)){ 
        value = config[key];
    }
    if (map_contains<std::string, std::string>(key, args)){ // args overwrite config path.
        value = args[key];
    }
    return value;
}

struct settings {
    std::unordered_map<std::string, std::string> args;
    std::unordered_map<std::string, std::string> config;
};

std::string genrate_time([[maybe_unused]] settings& sets){
    std::time_t now = std::time(nullptr);
    std::tm* ltm = std::localtime(&now);
    char time_buffer[80];
    std::strftime(time_buffer, sizeof(time_buffer), "%I:%M %p", ltm);
    return std::string(time_buffer);
};
std::string genrate_date([[maybe_unused]] settings& sets){
    std::time_t now = std::time(nullptr);
    std::tm* ltm = std::localtime(&now);
    
    char date_buffer[80];
    std::strftime(date_buffer, sizeof(date_buffer), "%A, %B %d, %Y", ltm);
    return std::string(date_buffer);
};
std::string genrate_uptime([[maybe_unused]] settings& sets){
    struct sysinfo si;
    sysinfo(&si);
    long uptime_mins = si.uptime / 60;
    long uptime_hours = uptime_mins / 60;
    return std::to_string(uptime_hours) + "h " + std::to_string(uptime_mins % 60) + "m";
}
std::string generate_os_age([[maybe_unused]] settings& sets){
    std::time_t now = std::time(nullptr);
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
    return os_age_string;
}
std::string generate_batter([[maybe_unused]] settings& sets){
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
        battery_string = "No Battery"; 
    }
    return battery_string;
}

int main(int argc, char* argv[]){
    std::unordered_map<std::string, std::string> args = parse_args(argc, argv);
    if (map_contains<std::string, std::string>("help", args)){
        std::cout  << "Terminal decoration." << std::endl;
        std::cout  << "Usage: anime-fetch [FLAGS]" << std::endl;
        std::cout  << "Flags:" << std::endl;
        std::cout  << "    --config  <path>       path to config file. default = '~/.config/anime-fetch/anime-fetch.txt'" << std::endl;
        std::cout  << "    --images-path <path>   path to directory containing images. default = '~/.config/anime-fetch/assets/'" << std::endl;
        std::cout  << "    --state-file <path>    the place for the temporary state file. default = '/tmp/anime-fetch'" << std::endl;
        std::cout  << "    --print <option>       print a value options [image-path, state-file]" << std::endl;
        std::cout  << "    --clear                clear the screen before running. " << std::endl;
        std::cout << std::endl;
        std::cout  << "Style Configuration: " << std::endl;
        std::cout  << "    --width <width>   The width in cells for the image to be displayed. default = 25" << std::endl;
        std::cout  << "    --height <height> The height in cells for the image to be displayed. default = width / 2" << std::endl;
        exit(0);
    }
    std::string home = std::getenv("HOME");
    std::string config_path = home + "/.config/anime-fetch/anime-fetch.txt";
    if (map_contains<std::string, std::string>("config", args) && args["config"] != ""){
        config_path = args["config"];
    }
    std::unordered_map<std::string, std::string> config = parse_config(config_path);
    std::string images_dir = get_config_value("images-path", args, config, home + "/.config/anime-fetch/assets/");


    auto images = get_images(images_dir);
    std::string state_file = get_config_value("state-file", args, config, "/tmp/anime-fetch");
    if (map_contains<std::string, std::string>("print", args)){
        if (args["print"] == "images-path"){
            std::cout << images_dir << std::endl;
        }
        else if (args["print"] == "state-file"){
            std::cout << state_file << std::endl;
        } else {
            std::cout << "No value: '" << args["print"] << std::endl;
        }
        exit(0);
    }
    std::string image_path = choose_image(images, state_file);
    int width = 25;
    try {
        width = std::stoi(get_config_value("width", args, config, "25"));
    } 
    catch (std::invalid_argument){
        width = 25;
    }
    int height = -1;
    try {
        height = std::stoi(get_config_value("height", args, config, "-1"));
    } 
    catch (std::invalid_argument){
        height = -1;
    }
    if (height < 1){
        height = width / 2;
    }
    std::array<int, 2> size {width, height};
    std::array<int, 2> offset {0, 0};

    Image image(image_path, size, {-1, -1});

    std::regex pattern("([^/]+)\\.[^.]+$");
    std::smatch match;
    if (std::regex_search(image_path, match, pattern)) {
        image_path = match[1].str();
    }

    std::stringstream text;
    text << "\x1b[?25l";
    if (map_contains<std::string, std::string>("clear", args)){
        text << "\x1b[2J\x1b[H"; // clear screen;
    }
    if (offset[1] > 0){
        text << "\x1b[" << offset[1] << "B";
    }
    if (offset[0] > 0){
        text << "\x1b[" << offset[0] << "C";
    }
    text << image.data.str();
    using func_signature = std::function<std::string(settings&)>;
    std::vector<std::pair<std::string, func_signature>> rows {
        {"Name",      [&](settings s){return image_path;}}, 
        {"Date",      genrate_date}, 
        {"Time",      genrate_time},
        {"Battery",   generate_batter}, 
        {"Os Age",    generate_os_age}, 
        {"Up Time",   genrate_uptime}, 
    };
    settings setts{
        args,
        config
    };
    bool first = true;
    int y = 0;
    for (std::pair<std::string, func_signature> row : rows){
        if (first){
            text << "\x1b[" << size[0] + 2 << "C" << "\x1b[3;35m"<< row.first << "\x1b[0m "  <<  row.second(setts) << "\x1b[0m\n";
            first = false;
        } else {
            text << "\x1b[" << offset[0] + size[0] + 2 << "C" << "\x1b[3;35m"<< row.first << "\x1b[0m "  <<  row.second(setts) << "\x1b[0m\n";
        }
        y ++;
    }
    if (y < size[1]){
        text <<"\x1b[" << size[1] - y<< "B";
    }
    text <<"\x1b[?25h";

    std::cout << text.str();

    return 0;
}
