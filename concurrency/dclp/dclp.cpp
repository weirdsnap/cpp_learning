// 双重检查锁定（博客 ch06/16）
//
// 演示三种形态：
//   1. 错误版：裸指针 DCLP，写指针可能排到构造之前（只编译展示，不运行）
//   2. 修复版：atomic + acquire/release
//   3. 正解：Meyers singleton（C++11 起静态局部变量初始化线程安全）
#include <atomic>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

namespace {

struct Widget {
    Widget() : v(42) {}
    int v;
};

// ---- 错误版（仅展示）：p 非空不等于对象构造完成 ----
Widget* bad_p = nullptr;
std::mutex bad_m;
[[maybe_unused]] Widget* getBad() {
    if (bad_p == nullptr) {
        std::lock_guard<std::mutex> lk(bad_m);
        if (bad_p == nullptr) bad_p = new Widget;  // 分配/构造/写指针，2 和 3 可换序
    }
    return bad_p;
}

// ---- 修复版 ----
std::atomic<Widget*> good_p{nullptr};
std::mutex good_m;
Widget* getGood() {
    Widget* t = good_p.load(std::memory_order_acquire);
    if (t == nullptr) {
        std::lock_guard<std::mutex> lk(good_m);
        t = good_p.load(std::memory_order_relaxed);  // 锁内已互斥，只需读值
        if (t == nullptr) {
            t = new Widget;                          // 先构造完成
            good_p.store(t, std::memory_order_release);  // 再发布指针
        }
    }
    return t;
}

// ---- 正解 ----
Widget& getMeyers() {
    static Widget w;
    return w;
}

}  // namespace

int main() {
    constexpr int kThreads = 8, kRounds = 50000;
    std::vector<std::thread> ts;
    for (int i = 0; i < kThreads; ++i) {
        ts.emplace_back([] {
            for (int j = 0; j < kRounds; ++j) {
                if (getGood()->v != 42 || getMeyers().v != 42) {
                    std::cerr << "broken\n";
                    std::exit(1);
                }
            }
        });
    }
    for (auto& t : ts) t.join();
    std::cout << "dclp(acquire/release): " << getGood() << "\n";
    std::cout << "meyers singleton:      " << &getMeyers() << "\n";
}
