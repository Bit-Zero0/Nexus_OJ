#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <algorithm>
#include <map>
#include <unordered_map>
#include <set>
#include <unordered_set>
#include <queue>
#include <stack>
#include <iomanip>

using namespace std;

// --- 注入通用的序列化/反序列化辅助函数 ---
{{HELPERS}}
// ------------------------------------

// --- 用户的代码片段 ---
{{USER_CODE}}
// --------------------

int main() {
    // 1. 为了性能，关闭 sync
    ios_base::sync_with_stdio(false);
    cin.tie(NULL);

    Solution sol;

    // 2. 定义变量
    {{DECLARATIONS}}

    // 3. 读取输入 (使用辅助函数)
    {{READ_INPUT}}

    // 4. 调用函数
    {{RETURN_TYPE}} result = sol.{{FUNCTION_NAME}}({{ARGS}});

    // 5. 打印输出 (使用辅助函数)
    Serializer::print(result);
    cout << endl;

    return 0;
}