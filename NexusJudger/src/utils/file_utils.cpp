#include "file_utils.h"


namespace oj {

bool FileUtils::write_file(const std::string& path, const std::string& content) {
    // std::ofstream 会自动创建/覆盖文件
    std::ofstream file_stream(path, std::ios::out | std::ios::trunc);
    if (!file_stream.is_open()) {
        return false;
    }
    file_stream << content;
    file_stream.close();
    return true;
}

std::string FileUtils::read_file(const std::string& path) {
    std::ifstream file_stream(path);
    if (!file_stream.is_open()) {
        return "";
    }
    std::stringstream buffer;
    buffer << file_stream.rdbuf(); // 将文件缓冲区的所有内容读入 stringstream
    return buffer.str();
}

// bool FileUtils::createDirectory(const std::string& path) {
//     // mkdir 在 Linux/Unix 上的 C++ 标准方式
//     // 0755 是 rwxr-xr-x 权限
//     // mkdir 成功返回 0, 失败返回 -1
//     if (mkdir(path.c_str(), 0755) == 0) {
//         return true;
//     }
    
//     // 如果失败, 检查是否是因为目录已存在 (EEXIST)
//     if (errno == EEXIST) {
//         return true; // 目录已存在, 也算成功
//     }

//     return false; // 其他错误
// }

bool FileUtils::create_directory(const std::string& dir_path) {
    if(fs::exists(dir_path)){
        return true;
    }
    else{
        fs::create_directories(dir_path);
        return true;
    }
    return false;
}


bool FileUtils::create_output_file(const fs::path dir_path){
    if(!fs::exists(dir_path)){
        create_directory(dir_path);
    }
    fs::path output_filename = dir_path / "output.txt";
    std::ofstream file_stream(output_filename);
    if(!file_stream.is_open()){
        return false;
    }
    return true;
}

bool FileUtils::create_input_file(const fs::path dir_path){
    if(!fs::exists(dir_path)){
        create_directory(dir_path);
    }
    fs::path output_filename = dir_path / "input.txt";
    std::ofstream file_stream(output_filename);
    if(!file_stream.is_open()){
        return false;
    }
    return true;

}

bool FileUtils::create_compile_err_file(const fs::path dir_path){
    if(!fs::exists(dir_path)){
        create_directory(dir_path);
    }
    fs::path output_filename = dir_path / "compile_err.txt";
    std::ofstream file_stream(output_filename);
    if(!file_stream.is_open()){
        return false;
    }
    return true;
}

bool FileUtils::create_err_file(const fs::path dir_path){
    if(!fs::exists(dir_path)){
        create_directory(dir_path);
    }
    fs::path output_filename = dir_path / "err.txt";
    std::ofstream file_stream(output_filename);
    if(!file_stream.is_open()){
        return false;
    }
    return true;
}

std::string FileUtils::add_suffix(const std::string& filename, const std::string& suffix){
    std::string full_name = filename + '.' + suffix;
    return std::move(full_name);
}

bool FileUtils::create_temp_dir(const fs::path dir_path){
    if(fs::exists(dir_path)){
        return true;
    }
    else{
        if(!fs::create_directories(dir_path)){
            return false;
        }
        return true;
    }
}





} // namespace oj