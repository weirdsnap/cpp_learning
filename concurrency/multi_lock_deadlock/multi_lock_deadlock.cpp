// 多把锁的死锁与三种避免方式（博客 ch06/13）
//
// 场景：两个线程都要同时持有 m1、m2。
//   - 加锁顺序不一致（A 先 m1 后 m2，B 先 m2 后 m1）→ 循环等待，死锁
//   - 修法一：统一加锁顺序，拆"循环等待"
//   - 修法二：std::lock + adopt_lock（C++11），一次拿全，拆"持有并等待"
//   - 修法三：std::scoped_lock（C++17），上面两步的合并版
//
// 注意：死锁不是 UB，是活性故障——程序状态良定义，只是线程不再推进。
#include <iostream>
#include <mutex>
#include <thread>

namespace {

std::mutex m1, m2;
int counter = 0;

constexpr int kIterations = 100000;

// 死锁版本：两个线程加锁顺序相反。
// 不作为 demo 运行——循环次数这么大时几乎必然挂死。
[[noreturn, maybe_unused]] void deadlockDemoNeverRun() {
    auto t1 = [] {
        for (int i = 0; i < kIterations; ++i) {
            m1.lock();
            m2.lock();
            ++counter;
            m2.unlock();
            m1.unlock();
        }
    };
    auto t2 = [] {
        for (int i = 0; i < kIterations; ++i) {
            m2.lock();
            m1.lock();
            ++counter;
            m1.unlock();
            m2.unlock();
        }
    };
    std::thread a(t1), b(t2);
    a.join();  // A 持 m1 等 m2、B 持 m2 等 m1 时，join 永远等不到
    b.join();
    std::exit(0);
}

// 修法一：统一加锁顺序，两个线程都按 m1 -> m2 拿，等待关系构不成环
void orderedLock() {
    for (int i = 0; i < kIterations; ++i) {
        m1.lock();
        m2.lock();
        ++counter;
        m2.unlock();
        m1.unlock();
    }
}

// 修法二：std::lock 以防死锁算法一次拿全，adopt_lock 让 lock_guard 只负责还
void stdLockPair() {
    for (int i = 0; i < kIterations; ++i) {
        std::lock(m1, m2);
        std::lock_guard<std::mutex> lk1(m1, std::adopt_lock);
        std::lock_guard<std::mutex> lk2(m2, std::adopt_lock);
        ++counter;
    }
}

// 修法三：scoped_lock 一行合并
void scopedLock() {
    for (int i = 0; i < kIterations; ++i) {
        std::scoped_lock lk(m1, m2);
        ++counter;
    }
}

void runPair(const char* name, void (*worker)()) {
    counter = 0;
    std::thread a(worker), b(worker);
    a.join();
    b.join();
    std::cout << name << ": counter = " << counter << '\n';
}

}  // namespace

int main() {
    runPair("ordered lock      ", orderedLock);
    runPair("std::lock + adopt ", stdLockPair);
    runPair("scoped_lock       ", scopedLock);
}
