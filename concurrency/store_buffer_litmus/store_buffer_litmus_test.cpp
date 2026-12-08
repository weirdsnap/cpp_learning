// store buffer 灯丝测试（博客 ch06/15）
//
// 可移植断言只有一条：seq_cst 下 r1==r2==0 绝不出现。
// relaxed 下是否出现双零取决于硬件与调度，不断言（只作演示，见 .cpp）。
#include <atomic>
#include <thread>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>

namespace {

std::atomic<int> x{0}, y{0};

long runSeqCst(long rounds) {
    long bothZero = 0;
    for (long i = 0; i < rounds; ++i) {
        x.store(0);
        y.store(0);
        int r1 = -1, r2 = -1;
        std::thread a([&] {
            x.store(1);
            r1 = y.load();
        });
        std::thread b([&] {
            y.store(1);
            r2 = x.load();
        });
        a.join();
        b.join();
        if (r1 == 0 && r2 == 0) ++bothZero;
    }
    return bothZero;
}

}  // namespace

TEST_CASE("seq_cst 下灯丝测试不会出现双零") {
    CHECK(runSeqCst(20000) == 0);
}
