// store buffer 灯丝测试（博客 ch06/15）
//
// Dekker 形态：两个线程各写自己的原子变量，再读对方的。
// relaxed 下允许 r1==r2==0（写压在各自 store buffer 里没刷出去），
// seq_cst 下不可能。演示两种内存序的实测差异。
#include <atomic>
#include <iostream>
#include <thread>

namespace {

std::atomic<int> x{0}, y{0};

template <std::memory_order MO>
long runLitmus(long rounds) {
    long bothZero = 0;
    for (long i = 0; i < rounds; ++i) {
        x.store(0, MO);
        y.store(0, MO);
        int r1 = -1, r2 = -1;
        std::thread a([&] {
            x.store(1, MO);
            r1 = y.load(MO);
        });
        std::thread b([&] {
            y.store(1, MO);
            r2 = x.load(MO);
        });
        a.join();
        b.join();
        if (r1 == 0 && r2 == 0) ++bothZero;
    }
    return bothZero;
}

}  // namespace

int main() {
    constexpr long kRounds = 200000;
    std::cout << "relaxed both-zero: "
              << runLitmus<std::memory_order_relaxed>(kRounds) << " / " << kRounds << '\n';
    std::cout << "seq_cst both-zero: "
              << runLitmus<std::memory_order_seq_cst>(kRounds) << " / " << kRounds << '\n';
}
