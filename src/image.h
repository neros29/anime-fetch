#include <array>
#include <csignal>
#include <iostream>
#include <sstream>
#include <vector>
#include <fstream>
#include <array>

static std::string base64_encode(const std::vector<char>& buf) {
    static const char lookup[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((buf.size() + 2) / 3 * 4);
    
    int val = 0, valb = -6;
    for (unsigned char c : buf) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            out.push_back(lookup[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) out.push_back(lookup[((val << 8) >> (valb + 8)) & 0x3F]);
    while (out.size() % 4) out.push_back('=');
    return out;
}
class Image{
public: 
    std::stringstream data;

    std::string m_get_image_data(const std::string& filename, int coll, int row) {
        // std::ifstream file(filename, std::ios::binary);
        // if (!file) {
        //     return "";
        // }
        // std::vector<char> raw_bytes((std::istreambuf_iterator<char>(file)),
        //                              std::istreambuf_iterator<char>());
        // file.close();
        std::vector<char> raw_bytes;
        for (char i : filename){
            raw_bytes.push_back(i);
        }
        std::stringstream data;
        std::string b64_payload = base64_encode(raw_bytes);
        data << "\033_Ga=T,t=f,f=100,C=1,N=1,m=1"; 
        if (coll > 0){
            data << ",c="<< coll;
        }
        if (row > 0){
            data << ",r=" << row;
        }
        data << ";"; // t=f must be changed to t=d if you want to send image bytes rather then path.
        size_t pos = 0;
        size_t chunk_size = 4096; // Transfer safety size limit per specification block
        
        while (pos < b64_payload.size()) {
            size_t take = std::min(chunk_size, b64_payload.size() - pos);
            bool is_last = (pos + take >= b64_payload.size());
            
            if (pos > 0) {
                // Continuation packets tell Kitty if more chunks are incoming
                data << "\033_Gm=" << (is_last ? "0" : "1") << ";";
            }
            
            data << b64_payload.substr(pos, take);
            data << "\033\\"; // String Terminator (ST) control escape sequence
            
            pos += take;
        }
        return data.str();
    }
    Image(std::string filename, std::array<int, 2> size, std::array<int, 2> offset){
        if (offset[0] == -1 || offset[1] == -1){
            data << m_get_image_data(filename, size[0], size[1]);
        }else{
            data <<"\x1b[" << offset[0] << ";"<< offset[1] << "H" << m_get_image_data(filename, size[0], size[1]) << "\x1b[0m";
        }
    }
};
