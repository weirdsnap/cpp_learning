#pragma once
#include <mutex>
#include <stdexcept>

// 验证 ch06 并发与内存模型相关主题，使用lock_guard

class RaiiCounter {
    // RAII支持的计数器，用以验证和演示对比相关使用方法
public:

    void safe_increment(int n) {
        std::lock_guard<std::mutex> lk(m);
        // 临界区为lk的生命周期
        for (int i = 0; i < n; ++i) {
            ++shared_counter;
        }
    }

    void increment_and_throw(int n, int throw_at) {
        std::lock_guard<std::mutex> lk(m);
        // 临界区内根据条件触发异常，模拟异常路径
        for (int i = 0; i < n; ++i) {
            if (i == throw_at) {
                throw std::runtime_error("boom");
            }
            ++shared_counter;
        }
    }

    void increment_and_return(int n, int return_at) {
        std::lock_guard<std::mutex> lk(m);
        // 临界区内根据条件提前退出，模拟退出路径
        for (int i = 0; i < n; ++i) {
            if (i == return_at) {
                return;
            }
            ++shared_counter;
        }
    }

    void adopt_increment(int n) {
        m.lock();                                       // 先手动拿到锁
        std::lock_guard<std::mutex> lk(m, std::adopt_lock);  // 接管：构造不再加锁
        for (int i = 0; i < n; ++i) {
            ++shared_counter;
        }
    }                                                   // 析构：负责解锁

    bool increment_then_probe(int n) {
        {
            std::lock_guard<std::mutex> lk(m);
            for (int i = 0; i < n; ++i) {
                ++shared_counter;
            }
        }                              // 锁在这里就放了
        return _lock_is_free();         // 函数还在跑，锁已不在手上
    }

    bool _lock_is_free() {
        // 检查锁状况
        if (m.try_lock()) { m.unlock(); return true; }
        return false;
    }

    int get_counter() const {
        return shared_counter;
    }

private:
    int shared_counter = 0;
    std::mutex m;
};