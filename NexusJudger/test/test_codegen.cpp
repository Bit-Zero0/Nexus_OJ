#include <iostream>
#include "../src/codegen/code_generator.h"

int main() {
    oj::CodeGenerator generator("../src/codegen/templates");

    // 示例：合并两个有序链表 (LeetCode 21)
    std::string user_code = R"(
/**
 * Definition for singly-linked list.
 * struct ListNode { ... }; // 上下文已注入，用户代码不需要重定义，或者用户代码注释掉
 */
class Solution {
public:
    ListNode* mergeTwoLists(ListNode* list1, ListNode* list2) {
        if(!list1) return list2;
        if(!list2) return list1;
        if(list1->val < list2->val) {
            list1->next = mergeTwoLists(list1->next, list2);
            return list1;
        } else {
            list2->next = mergeTwoLists(list1, list2->next);
            return list2;
        }
    }
    
    // 示例2: 矩阵 (2D Vector)
    int countGrid(vector<vector<char>>& grid) {
        return grid.size();
    }
};
)";

    std::string meta_list = R"({
        "function_name": "mergeTwoLists",
        "return_type": "ListNode*",
        "params": [
            {"name": "list1", "type": "ListNode*"},
            {"name": "list2", "type": "ListNode*"}
        ]
    })";
    
    std::string meta_grid = R"({
        "function_name": "countGrid",
        "return_type": "int",
        "params": [
            {"name": "grid", "type": "vector<vector<char>>"}
        ]
    })";

    std::cout << "=== Test 1: ListNode ===" << std::endl;
    std::cout << generator.generate("cpp", user_code, meta_list) << std::endl;
    
    std::cout << "\n=== Test 2: 2D Vector ===" << std::endl;
    std::cout << generator.generate("cpp", user_code, meta_grid) << std::endl;


    std::cout << "\n=== Test 3: Python Generation (ListNode) ===" << std::endl;
    std::string py_user_code = R"(
class Solution:
    def mergeTwoLists(self, list1: Optional[ListNode], list2: Optional[ListNode]) -> Optional[ListNode]:
        if not list1: return list2
        if not list2: return list1
        if list1.val < list2.val:
            list1.next = self.mergeTwoLists(list1.next, list2)
            return list1
        else:
            list2.next = self.mergeTwoLists(list1, list2.next)
            return list2
)";
    std::cout << generator.generate("python", py_user_code, meta_list) << std::endl;



    return 0;
}