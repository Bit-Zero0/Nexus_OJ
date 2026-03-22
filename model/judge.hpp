#include <string>
#include <vector>
namespace oj_judge{

class Task{
public:
    Task()
    {
    }
    

private:
    std::string judge_mode;
    std::string submission_id_;
    std::string question_id_;
    std::string code_;
    std::string language_;
    std::vector<std::string> testcases_;
};


struct RlimitConfig{

};


class JudgeTask{
public:
    JudgeTask()
    {
    }
    

private:
    std::string submission_id_;
    std::string question_id_;
    std::string code_;
    std::string language_;
    RlimitConfig rlimit_config_;
    std::vector<std::string> testcases_;
};




}