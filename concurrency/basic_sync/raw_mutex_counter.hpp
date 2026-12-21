#pragma once
#include <mutex>

// 验证 ch06 并发与内存模型相关主题，裸锁操作

class RawMutexCounter {
    // 裸锁支持的计数器，用以验证和演示对比相关使用方法
public:

    void _lock() {
        // 仅供演示
        m.lock();
    }

    void _unlock() {
        // 仅供演示
        m.unlock();
    }

    void unsafe_increment(int n) {
        // 线程不安全
        for (int i = 0; i < n; ++i) {
            ++shared_counter;  // 数据竞争
        }
    }

    void safe_increment(int n) {
        // 线程安全
        for (int i = 0; i < n; ++i) {
            m.lock();  // 直接使用mutex的lock函数
            ++shared_counter;  // 临界区
            m.unlock();  // 手动解锁，异常不安全，提前退出也可能忘记解锁
        }
    }

    void safe_try_increment(int n) {
        // 乐观尝试
        int failed = 0;
        for (int i = 0; i < n; ++i) {
            if (m.try_lock()) {
                ++shared_counter;
                m.unlock();  // 手动解锁，异常不安全，提前退出也可能忘记解锁
            }
            else {
                failed++;
            }
        }
        // 安全记录失败次数
        fm.lock();
        shared_failed += failed;
        fm.unlock();
    }

    int get_counter() const {
        return shared_counter;
    }

    int get_failed() const {
        return shared_failed;
    }

private:
    int shared_counter = 0;
    std::mutex m;

    int shared_failed = 0;
    std::mutex fm;
};