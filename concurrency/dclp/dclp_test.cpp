// 双重检查锁定修复版与 Meyers singleton 的正确性测试（博客 ch06/16）
//
// 可移植断言：多线程并发获取，返回同一实例且成员已正确构造。
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>

namespace {

struct Widget {
    Widget() : v(42) {}
    int v;
};

std::atomic<Widget*> good_p{nullptr};
std::mutex good_m;
Widget* getGood() {
    Widget* t = good_p.load(std::memory_order_acquire);
    if (t == nullptr) {
        std::lock_guard<std::mutex> lk(good_m);
        t = good_p.load(std::memory_order_relaxed);
        if (t == nullptr) {
            t = new Widget;
            good_p.store(t, std::memory_order_release);
        }
    }
    return t;
}

Widget& getMeyers() {
    static Widget w;
    return w;
}

}  // namespace

TEST_CASE("acquire/release DCLP 多线程返回同一实例") {
    std::vector<Widget*> results(8, nullptr);
    std::vector<std::thread> ts;
    for (int i = 0; i < 8; ++i) {
        ts.emplace_back([&results, i] {
            for (int j = 0; j < 10000; ++j) results[i] = getGood();
        });
    }
    for (auto& t : ts) t.join();
    for (auto* p : results) {
        CHECK(p == getGood());
        CHECK(p->v == 42);
    }
}

TEST_CASE("Meyers singleton 多线程返回同一实例") {
    std::vector<Widget*> results(8, nullptr);
    std::vector<std::thread> ts;
    for (int i = 0; i < 8; ++i) {
        ts.emplace_back([&results, i] {
            for (int j = 0; j < 10000; ++j) results[i] = &getMeyers();
        });
    }
    for (auto& t : ts) t.join();
    for (auto* p : results) {
        CHECK(p == &getMeyers());
        CHECK(p->v == 42);
    }
}
