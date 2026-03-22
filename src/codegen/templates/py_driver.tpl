import sys
import json
from typing import *

# === Data Structures ===
class ListNode:
    def __init__(self, val=0, next=None):
        self.val = val
        self.next = next

class TreeNode:
    def __init__(self, val=0, left=None, right=None):
        self.val = val
        self.left = left
        self.right = right

# === User Code ===
{{USER_CODE}}
# =================

# === Helpers ===
def to_listnode(data):
    if not data:
        return None
    head = ListNode(data[0])
    curr = head
    for x in data[1:]:
        curr.next = ListNode(x)
        curr = curr.next
    return head

def to_treenode(data):
    if not data:
        return None
    if not data[0]: # handle [null] case if any
        return None
        
    root = TreeNode(data[0])
    queue = [root]
    i = 1
    while queue and i < len(data):
        node = queue.pop(0)
        
        # Left child
        if i < len(data) and data[i] is not None:
            node.left = TreeNode(data[i])
            queue.append(node.left)
        i += 1
        
        # Right child
        if i < len(data) and data[i] is not None:
            node.right = TreeNode(data[i])
            queue.append(node.right)
        i += 1
    return root

def serialize(obj):
    # TreeNode -> List
    if isinstance(obj, TreeNode):
        if not obj: return []
        res = []
        queue = [obj]
        while queue:
            node = queue.pop(0)
            if node:
                res.append(node.val)
                queue.append(node.left)
                queue.append(node.right)
            else:
                res.append(None)
        # Trim trailing Nones
        while res and res[-1] is None:
            res.pop()
        return res
        
    # ListNode -> List
    if isinstance(obj, ListNode):
        res = []
        while obj:
            res.append(obj.val)
            obj = obj.next
        return res
        
    return obj

# === Main ===
def main():
    lines = sys.stdin.read().splitlines()
    if not lines:
        return

    # Generated parsing logic
    idx = 0
    {{READ_INPUT}}

    # Call user function
    sol = Solution()
    ret = sol.{{FUNCTION_NAME}}({{ARGS}})

    # Print result (serialized as JSON string)
    # separators=(',', ':') removes whitespace to match C++ compact JSON output
    print(json.dumps(serialize(ret), separators=(',', ':')))

if __name__ == '__main__':
    main()