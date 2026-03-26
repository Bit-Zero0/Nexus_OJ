import pika
import json

def send_test_task():
    connection = pika.BlockingConnection(pika.ConnectionParameters('localhost'))
    channel = connection.channel()

    # 声明队列 (必须与 C++ 端一致)
    channel.queue_declare(queue='judge_tasks')

    task = {
        "submission_id": "SUB_MQ_PY_001",
        "question_id": 1,
        "judge_mode": "acm",
        "job_type": "submission",
        "language": "python",
        "code": "import sys\nfor line in sys.stdin:\n    print(sum(map(int, line.split())))",
        "rlimit": {
            "max_mem_limit_mb": 128,
            "max_time_limit_sec": 1,
            "max_stack_limit_mb": 16,
            "max_process_num_limit": 10,
            "max_fd_num_limit": 10,
            "max_cpu_time": 1000
        },
        "testcases_json": "[{\"input\":\"1 2\\n\", \"output\":\"3\\n\"}, {\"input\":\"10 20\\n\", \"output\":\"30\\n\"}]"
    }

    channel.basic_publish(exchange='',
                          routing_key='judge_tasks',
                          body=json.dumps(task))
    
    print(f" [x] Sent task: {task['submission_id']}")
    connection.close()

if __name__ == "__main__":
    send_test_task()
