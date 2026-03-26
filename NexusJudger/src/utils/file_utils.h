#pragma once

#include <string>
#include <fstream>      // for std::ofstream, std::ifstream
#include <sstream>      // for std::stringstream
#include <filesystem>
//#include <sys/stat.h>   // for mkdir
//#include <sys/types.h>  // for mkdir

namespace fs = std::filesystem;
namespace oj {

/**
 * @brief 静态工具类, 用于文件和目录操作
 */
class FileUtils {
public:
    /**
     * @brief 将字符串内容写入指定路径的文件
     * @param path 完整的文件路径 (e.g., /tmp/run-123/main.cpp)
     * @param content 要写入的字符串
     * @return true 写入成功
     * @return false 写入失败
     */
    static bool write_file(const std::string& path, const std::string& content);

    /**
     * @brief 读取文件的全部内容到字符串
     * @param path 完整的文件路径
     * @return 文件的内容 (如果读取失败则为空字符串)
     */
    static std::string read_file(const std::string& path);

    /**
     * @brief 创建一个目录
     * @param path 要创建的目录路径
     * @return true 创建成功 (或已存在)
     * @return false 创建失败
     */
    static bool create_directory(const std::string& path);

    static bool create_output_file(const fs::path dir_path);

    static bool create_input_file(const fs::path dir_path);
    

    static bool create_compile_err_file(const fs::path dir_path);

    static bool create_err_file(const fs::path dir_path);

    static std::string add_suffix(const std::string& filename, const std::string& suffix);

    static bool create_temp_dir(const fs::path dir_path);


};

} // namespace oj