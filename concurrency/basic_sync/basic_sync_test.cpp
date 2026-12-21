#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <vector>

#include "raw_mutex_counter.hpp"
#include "raii_counter.hpp"

// ============================================================
// 1. mutex — 裸锁
// ============================================================

TEST_CASE("mutex 裸锁保护临界区") {

    // 裸锁计数器
    RawMutexCounter rc;
    // 使用安全的增加方法，先加锁然后操作共享变量然后解锁
    auto worker = [&](int n) {
        rc.safe_increment(n);
    };
    // 开两个线程
    std::thread t1(worker, 5000);
    std::thread t2(worker, 5000);
    // 等两个线程结束
    t1.join();
    t2.join();

    CHECK(rc.get_counter() == 10000);
}

TEST_CASE("try_lock 获取不到立即失败退出") {
    RawMutexCounter rc;
    // 当前线程手动拿锁
    rc._lock();

    // 另一个线程来try
    auto worker = [&](int n) {
        rc.safe_try_increment(n);
    };
    std::thread t1(worker, 5000);
    t1.join();

    // 由于当前线程持有锁，预期另一个线程无法成功，5000次全部失败
    CHECK(rc.get_failed() == 5000);

    // 当前线程手动释放
    rc._unlock();
}

TEST_CASE("try_lock 乐观尝试者") {
    RawMutexCounter rc;
    auto lock_worker = [&](int n) {
        rc.safe_increment(n);
    };
    auto try_worker = [&](int n) {
        rc.safe_try_increment(n);
    };
    // 开四个线程
    std::thread t1(lock_worker, 5000);
    std::thread t2(try_worker, 5000);
    std::thread t3(lock_worker, 5000);
    std::thread t4(try_worker, 5000);
    // 等四个线程结束
    t1.join();
    t2.join();
    t3.join();
    t4.join();
    // 乐观尝试失败次数和计数成功次数之和，与总数预期一致
    // try 失败后依然可以记录failed次数
    CHECK(rc.get_failed() + rc.get_counter() == 20000);

}

// ============================================================
// 2. lock_guard — RAII 锁包装器
// ============================================================

TEST_CASE("lock_guard RAII 自动加解锁") {
    RaiiCounter rc;

    auto worker = [&](int n) {
        for (int i = 0; i < n; ++i) {
            rc.safe_increment(5);
        }
    };

    std::thread t1(worker, 1000);
    std::thread t2(worker, 1000);
    t1.join();
    t2.join();

    CHECK(rc.get_counter() == 10000);
}

TEST_CASE("lock_guard RAII 异常路径安全") {
    RaiiCounter rc;

    CHECK_THROWS(rc.increment_and_throw(10, 3));  // 1. 异常确实飞了
    CHECK(rc.get_counter() == 3);                 // 2. 停在抛出的位置
    CHECK(rc._lock_is_free());                     // 3. 锁已释放

}

TEST_CASE("lock_guard RAII 提前退出路径安全") {
    RaiiCounter rc;

    rc.increment_and_return(10, 7);               // 1. 正常运行， 提前退出
    CHECK(rc.get_counter() == 7);                 // 2. 停在退出的位置
    CHECK(rc._lock_is_free());                     // 3. 锁已释放

}

TEST_CASE("临界区随花括号结束") {
    RaiiCounter rc;
    CHECK(rc.increment_then_probe(5));  // 函数未结束，锁已释放
    CHECK(rc.get_counter() == 5);
}

TEST_CASE("adopt_lock 构造不加锁析构解锁") {
    RaiiCounter rc;
    rc.adopt_increment(5);
    CHECK(rc.get_counter() == 5);   // 能返回说明构造没再加锁
    CHECK(rc._lock_is_free());      // 析构把锁还了
}

// ============================================================
// 3. unique_lock — 可移动、可延迟加锁
// ============================================================

TEST_CASE("unique_lock 与 condition_variable 配合") {
    std::mutex mtx;
    std::condition_variable cv;
    bool ready = false;
    bool proceeded = false;

    std::thread waiter([&] {
        std::unique_lock<std::mutex> lock(mtx);
        cv.wait(lock, [&] { return ready; });
        proceeded = true;
    });

    std::thread preparer([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        {
            std::lock_guard<std::mutex> lock(mtx);
            ready = true;
        }
        cv.notify_one();
    });

    preparer.join();
    waiter.join();

    CHECK(proceeded == true);
}

TEST_CASE("unique_lock 可移动转移所有权") {
    std::mutex mtx;

    auto get_lock = [&]() -> std::unique_lock<std::mutex> {
        std::unique_lock<std::mutex> lock(mtx);
        return lock;  // 移动
    };

    auto lock = get_lock();
    CHECK(lock.owns_lock());
    lock.unlock();
    CHECK_FALSE(lock.owns_lock());
}

TEST_CASE("unique_lock 延迟加锁") {
    std::mutex mtx;
    std::unique_lock<std::mutex> lock(mtx, std::defer_lock);
    CHECK_FALSE(lock.owns_lock());
    lock.lock();
    CHECK(lock.owns_lock());
}

// ch06-03 常规写法
TEST_CASE("持锁期间其他线程 try_lock 全部失败，且不阻塞") {
    std::mutex mtx;
    mtx.lock();  // 主线程持锁

    std::atomic<int> winners{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < 4; ++i) {
        pool.emplace_back([&] {
            std::unique_lock<std::mutex> lk(mtx, std::try_to_lock);
            if (lk.owns_lock()) ++winners;  // 理论上不会发生；拿到也要靠 RAII 放掉
        });
    }
    for (auto& t : pool) t.join();

    mtx.unlock();
    CHECK(winners.load() == 0);
}

// cv
// 选举套路：抢到锁的那个线程才干活，抢不到的直接走人（不等待、不重试）
TEST_CASE("try_to_lock 选举：只有一个执行者") {
    std::mutex mtx;
    std::atomic<int> do_work{0};

    {
        std::unique_lock<std::mutex> master(mtx, std::try_to_lock);
        REQUIRE(master.owns_lock());  // 主线程先抢到，扮演"已经在刷新的那个"

        std::vector<std::thread> pool;
        for (int i = 0; i < 4; ++i) {
            pool.emplace_back([&] {
                std::unique_lock<std::mutex> lk(mtx, std::try_to_lock);
                if (lk.owns_lock()) ++do_work;  // 抢不到就放弃
            });
        }
        for (auto& t : pool) t.join();
    }

    CHECK(do_work.load() == 0);
}

// try_lock_for
// 有超时需求就用 timed_mutex，别自旋重试
TEST_CASE("timed_mutex try_lock_for 超时即放弃") {
    std::timed_mutex mtx;
    mtx.lock();

    std::atomic<bool> got{true};
    std::thread t([&] {
        std::unique_lock<std::timed_mutex> lk(mtx, std::defer_lock);
        got.store(lk.try_lock_for(std::chrono::milliseconds(50)),
                  std::memory_order_relaxed);
    });
    t.join();

    mtx.unlock();
    CHECK_FALSE(got.load());
}

// ============================================================
// 4. scoped_lock (C++17) — 同时锁定多个 mutex
// ============================================================

TEST_CASE("scoped_lock 同时锁定多个 mutex") {
    int a = 0, b = 0;
    std::mutex mtx_a, mtx_b;

    auto worker = [&](int da, int db) {
        std::scoped_lock lock(mtx_a, mtx_b);
        a += da;
        b += db;
    };

    std::thread t1(worker, 10, 20);
    std::thread t2(worker, 30, 40);
    t1.join();
    t2.join();

    CHECK(a == 40);
    CHECK(b == 60);
}

// ============================================================
// 5. std::atomic — 原子操作
// ============================================================

TEST_CASE("atomic fetch_add 无锁递增") {
    std::atomic<int> counter{0};

    auto worker = [&](int n) {
        for (int i = 0; i < n; ++i) {
            counter.fetch_add(1, std::memory_order_relaxed);
        }
    };

    std::thread t1(worker, 10000);
    std::thread t2(worker, 10000);
    t1.join();
    t2.join();

    CHECK(counter.load() == 20000);
}

TEST_CASE("atomic CAS compare_exchange_weak") {
    std::atomic<int> val{0};

    // CAS 成功：期望值匹配
    int expected = 0;
    bool success = val.compare_exchange_weak(expected, 42);
    CHECK(success);
    CHECK(val.load() == 42);

    // CAS 失败：期望值不匹配
    expected = 0;
    success = val.compare_exchange_weak(expected, 100);
    CHECK_FALSE(success);
    CHECK(expected == 42);  // expected 被更新为当前值
}

// ============================================================
// 6. std::atomic 内存序
// ============================================================

TEST_CASE("release-acquire 建立 happens-before") {
    std::atomic<bool> flag{false};
    int data = 0;

    std::thread producer([&] {
        data = 42;
        flag.store(true, std::memory_order_release);
    });

    std::thread consumer([&] {
        while (!flag.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
        // release-acquire 保证 data == 42
        CHECK(data == 42);
    });

    producer.join();
    consumer.join();
}

TEST_CASE("relaxed 保证原子性但不保证顺序") {
    std::atomic<int> counter{0};

    auto worker = [&](int n) {
        for (int i = 0; i < n; ++i) {
            counter.fetch_add(1, std::memory_order_relaxed);
        }
    };

    std::thread t1(worker, 10000);
    std::thread t2(worker, 10000);
    t1.join();
    t2.join();

    // relaxed 保证最终结果正确（原子性）
    CHECK(counter.load() == 20000);
}

// ============================================================
// 7. 数据竞争
// ============================================================

TEST_CASE("mutex 保护消除数据竞争") {
    int counter = 0;
    std::mutex mtx;

    auto worker = [&](int n) {
        for (int i = 0; i < n; ++i) {
            std::lock_guard<std::mutex> lock(mtx);
            ++counter;
        }
    };

    std::thread t1(worker, 5000);
    std::thread t2(worker, 5000);
    t1.join();
    t2.join();

    CHECK(counter == 10000);
}

TEST_CASE("多线程只读不构成数据竞争") {
    const int data = 42;
    std::atomic<int> sum{0};

    auto reader = [&] {
        sum.fetch_add(data, std::memory_order_relaxed);
    };

    std::thread t1(reader);
    std::thread t2(reader);
    t1.join();
    t2.join();

    CHECK(sum.load() == 84);
}
