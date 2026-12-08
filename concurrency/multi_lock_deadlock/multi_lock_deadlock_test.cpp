// 多把锁的三种安全加锁方式的正确性测试（博客 ch06/13）
//
// 只断言可移植行为：三种修法都能正常完成，且计数结果正确。
// 死锁版本不进测试——它的"正确行为"就是挂死，没法断言。
#include <mutex>
#include <thread>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>

namespace {

std::mutex m1, m2;
int counter = 0;

constexpr int kIterations = 50000;

void orderedLock() {
    for (int i = 0; i < kIterations; ++i) {
        m1.lock();
        m2.lock();
        ++counter;
        m2.unlock();
        m1.unlock();
    }
}

void stdLockPair() {
    for (int i = 0; i < kIterations; ++i) {
        std::lock(m1, m2);
        std::lock_guard<std::mutex> lk1(m1, std::adopt_lock);
        std::lock_guard<std::mutex> lk2(m2, std::adopt_lock);
        ++counter;
    }
}

void scopedLock() {
    for (int i = 0; i < kIterations; ++i) {
        std::scoped_lock lk(m1, m2);
        ++counter;
    }
}

int runPair(void (*worker)()) {
    counter = 0;
    std::thread a(worker), b(worker);
    a.join();
    b.join();
    return counter;
}

}  // namespace

TEST_CASE("统一加锁顺序") {
    CHECK(runPair(orderedLock) == 2 * kIterations);
}

TEST_CASE("std::lock + adopt_lock") {
    CHECK(runPair(stdLockPair) == 2 * kIterations);
}

TEST_CASE("scoped_lock") {
    CHECK(runPair(scopedLock) == 2 * kIterations);
}
