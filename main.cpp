#include <iostream>
#include <condition_variable>
#include <vector>
#include <queue>
#include <thread>
#include <memory>
#include <functional>

using namespace std;

const int MAX_THREADS = 1000;

class Task {
public:
    virtual void process() {
        cout << "run ......" << endl;
    }
    virtual ~Task() = default;
};

class ThreadPool {
private:
    vector<thread> work_threads;                  // 线程集合
    queue<Task *> task_queue;           // 任务队列（智能指针）
    mutex queue_mutex;                            // 队列锁
    condition_variable condition;                 // 条件变量
    bool stop;                                    // 停止标志
public:
    ThreadPool(int number = 1);
    ~ThreadPool();
    bool append(Task* request);
private:
    void worker();
};

// 构造函数
ThreadPool::ThreadPool(int number) : stop(false) {
    if (number <= 0 || number > MAX_THREADS) {
        throw invalid_argument("invalid thread number");
    }
    for (int i = 0; i < number; ++i) {
        work_threads.emplace_back(&ThreadPool::worker, this);
    }
}

// 析构函数
ThreadPool::~ThreadPool() {
    {
        unique_lock<mutex> lock(queue_mutex);
        stop = true;
    }
    condition.notify_all(); // 唤醒所有线程
    for (auto &t : work_threads) {
        if (t.joinable()) t.join();
    }
}

// 添加任务
bool ThreadPool::append(Task *request) {
    {
        unique_lock<mutex> lock(queue_mutex);
        if (stop) return false; // 停止后不再添加
        task_queue.push(request);
    }
    condition.notify_one(); // 唤醒一个等待线程
    return true;
}

// 线程函数
void ThreadPool::worker() {
    while (true) {
        Task *task;
        {
            unique_lock<mutex> lock(queue_mutex);
            while (!(stop || !task_queue.empty())) {
                condition.wait(lock);
            }
            if (stop && task_queue.empty())
                return; // 退出线程
            task = task_queue.front();
            task_queue.pop();
        }
        if (task) {
            task->process();
        }
    }
}

// 支持支持任意函数 + 任意参数的线程池
class ThreadPool_args
{
private:
    vector<thread> work_threads;
    queue<function<void()>> task_queue; // 任意可调用对象
    mutex queue_mutex;
    condition_variable condition;
    bool stop;
public:
    ThreadPool_args(int number = 1);
    ~ThreadPool_args();

    template<class F, class... Args>
    bool append(F&& f, Args&&... args);
private:
    void worker();

};

ThreadPool_args::ThreadPool_args(int number)
{
    if (number <= 0 || number > MAX_THREADS) {
        throw invalid_argument("invalid thread number");
    }
    for (int i = 0; i < number; ++i) {
        work_threads.emplace_back(&ThreadPool_args::worker, this);
    }
}

ThreadPool_args::~ThreadPool_args()
{
    {
        unique_lock<mutex> lock(queue_mutex);
        stop = true;
        condition.notify_all();
    }
    for (auto &t:work_threads) {
        if (t.joinable()) {
            t.join();
        }
    }
}

template <class F, class... Args>
bool ThreadPool_args::append(F&& f, Args&&... args)
{
    {
        unique_lock<mutex> lock(queue_mutex);
        if (stop) {
            return false;
        }
        // 使用bind函数将函数与参数绑定，转换成void()的形式
        task_queue.emplace(bind(forward<F>(f), forward<Args>(args)...));
        condition.notify_one();
    }

    return true;
}


void ThreadPool_args::worker()
{
    while (true) {
        function<void()> task;
        {
            unique_lock<mutex> lock(queue_mutex);
            while (!(stop || !task_queue.empty())) {
                condition.wait(lock);
            }
            if (stop || task_queue.empty()) return;
            task = move(task_queue.front());
            task_queue.pop();
            if (task) {
                task();
            }
        }

    }
}

// 测试
void add(int a, int b) {
    cout << "Sum: " << (a + b) << endl;
}

void print_str(string name, int times) {
    for (int i = 0; i < times; i++)
        cout << "Hello, " << name << endl;
}

int main() {
    // 仅支持单一功能函数实现测试
    ThreadPool pool(4); // 创建4个工作线程的线程池
    int i = 1;
    // 提交10个任务
    std::string str;

    while (i < 10)
    {
        Task *tt = new Task();
        //使用智能指针
        pool.append(tt);
        i++;
    }
    // 主线程等待几秒，让线程池任务执行完毕
    std::this_thread::sleep_for(std::chrono::seconds(2));
    std::cout << "Main thread finished waiting." << std::endl;


    // 支持任意函数，任意参数测试
//    ThreadPool_args pools(4);
//
//    // 添加不同类型任务
//    pools.append(add, 1, 2);
//    pools.append(print_str, "cool", 3);
//    this_thread::sleep_for(chrono::seconds(3));
}

