#include "cpp_generator.h"
#include <sstream>

namespace oj {

std::string CppGenerator::gen_read_input(const MethodInfo& info) {
   std::stringstream ss;
    for (const auto& p : info.params) {
        // Step 1: 读取整行
        ss << "string line_" << p.name << ";\n";
        // 使用 getline 读取一行，确保完整读取 JSON 数组
        ss << "    if (!getline(cin, line_" << p.name << ")) return 0;\n";
        
        // Step 2: 映射解析器
        std::string type = map_type(p.type);
        ss << "    " << p.name << " = ";

        // --- 基础类型 ---
        if (type == "int") ss << "Serializer::parse_int(line_" << p.name << ");";
        else if (type == "string") ss << "Serializer::parse_string(line_" << p.name << ");";
        else if (type == "bool") ss << "Serializer::parse_bool(line_" << p.name << ");";
        else if (type == "char") ss << "Serializer::parse_char(line_" << p.name << ");";
        else if (type == "double") ss << "Serializer::parse_double(line_" << p.name << ");";
        else if (type == "long long") ss << "Serializer::parse_long_long(line_" << p.name << ");";
        
        // --- 链表与树 ---
        else if (type == "ListNode*") ss << "Serializer::parse_list_node(line_" << p.name << ");";
        else if (type == "TreeNode*") ss << "Serializer::parse_tree_node(line_" << p.name << ");";
        
        // --- 1D Vector ---
        else if (type == "vector<int>") ss << "Serializer::parse_vector<int>(line_" << p.name << ", Serializer::parse_int);";
        else if (type == "vector<string>") ss << "Serializer::parse_vector<string>(line_" << p.name << ", Serializer::parse_string);";
        else if (type == "vector<char>") ss << "Serializer::parse_vector<char>(line_" << p.name << ", Serializer::parse_char);";
        else if (type == "vector<bool>") ss << "Serializer::parse_vector<bool>(line_" << p.name << ", Serializer::parse_bool);";
        else if (type == "vector<double>") ss << "Serializer::parse_vector<double>(line_" << p.name << ", Serializer::parse_double);";
        
        // --- 2D Vector (嵌套解析) ---
        else if (type == "vector<vector<int>>") {
            ss << "Serializer::parse_vector<vector<int>>(line_" << p.name << ", [](string s){ return Serializer::parse_vector<int>(s, Serializer::parse_int); });";
        }
        else if (type == "vector<vector<string>>") {
            ss << "Serializer::parse_vector<vector<string>>(line_" << p.name << ", [](string s){ return Serializer::parse_vector<string>(s, Serializer::parse_string); });";
        }
        else if (type == "vector<vector<char>>") {
            ss << "Serializer::parse_vector<vector<char>>(line_" << p.name << ", [](string s){ return Serializer::parse_vector<char>(s, Serializer::parse_char); })";
        }
        
        // --- Set ---
        else if (type == "set<int>") ss << "Serializer::parse_set<int>(line_" << p.name << ", Serializer::parse_int);";
        
        // --- 默认回退 ---
        else {
            // 简单的 fallback，假设用户没有用太偏门的类型
            // 如果遇到不支持的类型，生成的代码会编译错误，提示用户
            ss << "/* Type not fully supported in auto-gen */ " << type << "();"; 
        }
        ss << "\n";
    }
    return ss.str();
}

std::string CppGenerator::gen_args(const MethodInfo& info) {
    std::string args;
    for (size_t i = 0; i < info.params.size(); ++i) {
        args += info.params[i].name;
        if (i < info.params.size() - 1) args += ", ";
    }
    return args;
}

std::string CppGenerator::gen_declarations(const MethodInfo& info) {
    std::stringstream ss;
    for (const auto& p : info.params) {
        // e.g., "int m;"
        ss << p.type << " " << p.name << ";" << std::endl;
    }
    return ss.str();
}

std::string CppGenerator::gen_return_type(const std::string& type) {
    return map_type(type);
}

std::string CppGenerator::gen_helpers() {
    return get_serializer_code();
}

std::string CppGenerator::map_type(const std::string& type) {
    if (type == "int") return "int";
    if (type == "string") return "string";
    if (type == "boolean" || type == "bool") return "bool";
    if (type == "double") return "double";
    if (type == "long") return "long long";
    // 简单处理 vector/list
    if (type.find("vector") == 0 || type.find("list") == 0) return type; 
    return type;
}

std::string CppGenerator::get_serializer_code() {
       return R"(
// === Serializer Helper Start ===

// --- 标准结构体定义 ---
struct ListNode {
    int val;
    ListNode *next;
    ListNode() : val(0), next(nullptr) {}
    ListNode(int x) : val(x), next(nullptr) {}
    ListNode(int x, ListNode *next) : val(x), next(next) {}
};

struct TreeNode {
    int val;
    TreeNode *left;
    TreeNode *right;
    TreeNode() : val(0), left(nullptr), right(nullptr) {}
    TreeNode(int x) : val(x), left(nullptr), right(nullptr) {}
    TreeNode(int x, TreeNode *left, TreeNode *right) : val(x), left(left), right(right) {}
};

class Serializer {
public:
    // --- 基础类型解析 ---
    static int parse_int(string s) { if(s=="null") return 0; return stoi(s); } // 容错
    static long long parse_long(string s) { return stoll(s); }
    static double parse_double(string s) { return stod(s); }
    static bool parse_bool(string s) { return (s == "true" || s == "1"); }
    
    static string parse_string(string s) {
        // 去除首尾的双引号 "abc" -> abc
        if (s.length() >= 2 && s.front() == '"' && s.back() == '"') {
            return s.substr(1, s.length() - 2);
        }
        // 处理单字符情况
        if (s.length() >= 2 && s.front() == '\'' && s.back() == '\'') {
            return s.substr(1, s.length() - 2);
        }
        return s;
    }
    
    static char parse_char(string s) {
        string str = parse_string(s);
        return str.empty() ? '\0' : str[0];
    }

    // --- 核心工具: 切分 ---
    // 支持 [] 和 {} 两种包围方式
    static vector<string> split_str(string s, char start_ch, char end_ch) {
        vector<string> res;
        // 去除空白
        size_t first = s.find_first_not_of(" \t\n\r");
        size_t last = s.find_last_not_of(" \t\n\r");
        if (first == string::npos) return res;
        s = s.substr(first, (last - first + 1));

        if (s.length() < 2 || s.front() != start_ch || s.back() != end_ch) return res;
        s = s.substr(1, s.length() - 2); // 去皮
        
        int balance_sq = 0; // []
        int balance_cur = 0; // {}
        int balance_ang = 0; // <>
        string current;
        for (size_t i = 0; i < s.length(); ++i) {
            char c = s[i];
            if (c == ',' && balance_sq == 0 && balance_cur == 0 && balance_ang == 0) {
                if(!current.empty()) res.push_back(current);
                current.clear();
            } else {
                if (c == '[') balance_sq++; else if (c == ']') balance_sq--;
                if (c == '{') balance_cur++; else if (c == '}') balance_cur--;
                if (c == '<') balance_ang++; else if (c == '>') balance_ang--;
                
                // 跳过分隔符后的前导空格
                if (current.empty() && c == ' ') continue;
                current += c;
            }
        }
        if (!current.empty()) res.push_back(current);
        return res;
    }

    // --- 容器解析 ---
    template<typename T>
    static vector<T> parse_vector(string s, T(*parser)(string)) {
        vector<string> items = split_str(s, '[', ']');
        vector<T> res;
        for(const string& item : items) res.push_back(parser(item));
        return res;
    }

    template<typename T>
    static set<T> parse_set(string s, T(*parser)(string)) {
        vector<string> items = split_str(s, '[', ']'); // LeetCode set 输入通常也是 []
        set<T> res;
        for(const string& item : items) res.insert(parser(item));
        return res;
    }

    // Map 解析 {"key": val}
    template<typename K, typename V>
    static map<K, V> parse_map(string s, K(*key_parser)(string), V(*val_parser)(string)) {
        vector<string> items = split_str(s, '{', '}');
        map<K, V> res;
        for(const string& item : items) {
            size_t colon = item.find(':');
            if (colon == string::npos) continue;
            string key_str = item.substr(0, colon);
            string val_str = item.substr(colon + 1);
            // 清理空格
            while(!key_str.empty() && key_str.back() == ' ') key_str.pop_back();
            while(!val_str.empty() && val_str.front() == ' ') val_str.erase(0, 1);
            res[key_parser(key_str)] = val_parser(val_str);
        }
        return res;
    }

    // --- 复杂结构解析 ---

    // ListNode: [1, 2, 3] -> 1->2->3
    static ListNode* parse_list_node(string s) {
        vector<int> nums = parse_vector<int>(s, parse_int);
        if (nums.empty()) return nullptr;
        ListNode* dummy = new ListNode(0);
        ListNode* curr = dummy;
        for (int x : nums) {
            curr->next = new ListNode(x);
            curr = curr->next;
        }
        return dummy->next;
    }

    // TreeNode: [1, null, 2, 3] -> 层序遍历构建
    static TreeNode* parse_tree_node(string s) {
        vector<string> parts = split_str(s, '[', ']');
        if (parts.empty() || parts[0] == "null") return nullptr;

        TreeNode* root = new TreeNode(stoi(parts[0]));
        queue<TreeNode*> q;
        q.push(root);
        
        size_t i = 1;
        while (!q.empty() && i < parts.size()) {
            TreeNode* curr = q.front(); q.pop();
            
            // Left child
            if (i < parts.size()) {
                if (parts[i] != "null") {
                    curr->left = new TreeNode(stoi(parts[i]));
                    q.push(curr->left);
                }
                i++;
            }
            // Right child
            if (i < parts.size()) {
                if (parts[i] != "null") {
                    curr->right = new TreeNode(stoi(parts[i]));
                    q.push(curr->right);
                }
                i++;
            }
        }
        return root;
    }

    // --- 打印函数 (序列化) ---
    static void print(int v) { cout << v; }
    static void print(long long v) { cout << v; }
    static void print(double v) { cout << v; }
    static void print(bool v) { cout << (v ? "true" : "false"); }
    static void print(string v) { cout << '"' << v << '"'; }
    static void print(char v) { cout << '"' << v << '"'; }
    static void print(const char* v) { cout << v; } // 用于null

    template<typename T>
    static void print(const vector<T>& v) {
        cout << "[";
        for(size_t i=0; i<v.size(); ++i) {
            print(v[i]);
            if(i < v.size()-1) cout << ",";
        }
        cout << "]";
    }

    static void print(ListNode* head) {
        vector<int> v;
        while(head) {
            v.push_back(head->val);
            head = head->next;
        }
        print(v);
    }

    static void print(TreeNode* root) {
        if (!root) { cout << "[]"; return; }
        vector<string> res;
        queue<TreeNode*> q;
        q.push(root);
        while(!q.empty()) {
            TreeNode* node = q.front(); q.pop();
            if(node) {
                res.push_back(to_string(node->val));
                q.push(node->left);
                q.push(node->right);
            } else {
                res.push_back("null");
            }
        }
        // 去除末尾多余的 "null"
        while(!res.empty() && res.back() == "null") res.pop_back();
        
        cout << "[";
        for(size_t i=0; i<res.size(); ++i) {
            cout << res[i];
            if(i < res.size()-1) cout << ",";
        }
        cout << "]";
    }
};
// === Serializer Helper End ===
)";
}

}