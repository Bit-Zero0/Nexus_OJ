
#include <thread>
#include <filesystem>
#include <iostream>
#include "common/json_serializer.h"
#include "utils/file_utils.h"
#include "execution/sandbox_runner.h"
#include "execution/compiler.h"


namespace fs = std::filesystem;

const std::string json_case_1 = R"({
    "submission_id": "sub-12345",
    "question_id": "q-474",
    "judge_mode": "functional",
    "job_type": "submission",
    "language": "cpp",
    "code": "int main() { ... }",
    "rlimit": {
        "max_mem_limit": 262144,
        "max_cpu_limit": 1000,
        "max_time_limit": 1000,
        "max_stack_limit": 16384,
        "max_process_num_limit": 10
    },
    "testcases_json": "[{\"input\":\"1 2\",\"output\":\"3\"}]",
    "function_details_json": "{\"function_name\":\"findMaxForm\", ...}"
})";


const fs::path TEMP_ROOT = "./temp";

const fs::path CGROUP_ROOT = "/sys/fs/cgroup/user.slice/user-" + std::to_string(getuid()) + ".slice" +"/oj";



void judge_work(){
    json  j = json::parse(json_case_1); // todo , need to change from mq pulling task_json 
    oj::JudgeTask task = j.get<oj::JudgeTask>();
    
    fs::path run_path = TEMP_ROOT /  task.submission_id;

    if(!FileUtils::create_temp_dir(run_path)){
        std::cout << "create temp directory failed! " << std::endl;
        // return -1; // err result;
    }

    if(!SandboxRunner::setup_workdir(run_path)){
        std::cout << "prepare sandbox failed! " << std::endl;
    }

    fs::path cgroup_path = CGROUP_ROOT / task.submission_id;
    // (设置 Cgroup 根目录)
    if (!oj::FileUtils::create_directory(cgroup_path.string())) {
         if (errno != EEXIST) {
            std::cerr  << "FATAL: Could not create Cgroup root dir. "
                      << "Check permissions or path: " << cgroup_path << std::endl;
            perror("mkdir cgroup");
            return ;
        }
    }
    
    oj::CompileResult compile_result = Compiler::compile(task , run_path);

    if (!compile_result.success) {
            // run_test_case(test_name, false);
    } else {
        // 2. 准备输入
        
        // 3. 运行
        // (chroot 路径现在是 /)
        // (binary_path 是 /user_binary, 假设 compiler 总是这样命名)
        std::string binary_path = "/" + oj::FileUtils::add_suffix(task.submission_id , "exe"); 
        std::cout <<"binary_path : "  << binary_path << std::endl;
        std::cout <<"run_path : "  << run_path << std::endl;

        { //for (case : cases) 
            oj::FileUtils::prepare_test_case_input(run_path, "10 20");

            oj::SingleTestResult run_result = SandboxRunner::run(
                run_path.string(),
                binary_path,
                task.rlimit
            );

            // 4. 断言
            std::string expected_stdout = "30";
            bool check1 = (run_result.exit_code == 0);
            bool check2 = (run_result.stdout_output == expected_stdout);
            
            bool passed = check1 && check2;
            if (!passed) {
                std::cout << "  - Exit Code: " << run_result.exit_code << std::endl;
                std::cout << "  - Stdout: '" << run_result.stdout_output << "'" << std::endl;
                std::cout << "  - Stderr: '" << run_result.stderr_output << "'" << std::endl;
            }

        }

    }

}



int main(){
    int thread_num = std::thread::hardware_concurrency();
    if(thread_num == 0) thread_num = 1;        


    while(true){
        std::thread t(judge_work);
     
        t.join();
    }
    return 0;
}