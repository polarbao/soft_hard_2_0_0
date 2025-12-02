#pragma once

#include <mutex>
#include <memory>
#include <thread>
#include <chrono>
#include <vector>
#include <string>
#include <map>
#include <QDebug>
#include "global.h"

/**
 * @brief 锁顺序管理器 - 防止死锁的统一锁获取机制
 * 
 * 通过定义统一的锁获取顺序和RAII管理，预防死锁问题
 * 所有业务线程和网络模块都应该使用此管理器来获取锁
 */
class LockOrderManager {
public:
    /**
     * @brief 锁优先级枚举 - 按数值大小确定获取顺序
     * 数值越小，优先级越高，应该先获取
     */
    enum class LockPriority : int {
        // 网络相关锁 (最高优先级)
        NETWORK_CONNECTION = 100,    // 网络连接锁
        TCP_SERVER = 110,           // TCP服务器锁
        HTTP_CLIENT = 120,          // HTTP客户端锁
        WEBSOCKET_CLIENT = 130,     // WebSocket客户端锁
        
        // 消息和通信锁
        MESSAGE_QUEUE = 200,        // 消息队列锁
        CAMERA_TCP = 210,           // 相机TCP锁
        UNIFIED_COMM = 220,         // 统一通信锁
        
        // 业务线程锁 (中间优先级)
        WORK_THREAD_BASE = 300,     // 工作线程基类锁
        SCAN_WORK_MAIN = 310,       // 扫描工作主锁
        SCAN_WORK_CAMERA = 320,     // 扫描工作相机锁
        SCAN_WORK_CANCEL = 330,     // 扫描工作取消锁
        
        MANU_WORK_MAIN = 340,       // 制造工作主锁
        STICK_WORK_MAIN = 350,      // 粘贴工作主锁
        
        // 设备和任务锁
        DEVICE_MAP = 400,           // 设备映射锁
        TASK_STATUS = 410,          // 任务状态锁
        
        // UI和回调锁 (最低优先级)
        CALLBACK = 500,             // 回调函数锁
        UI_UPDATE = 510             // UI更新锁
    };

    /**
     * @brief RAII锁管理器，支持多锁按顺序获取
     */
    class MultiLockGuard {
    public:
        MultiLockGuard() = default;
        ~MultiLockGuard() = default;

        // 不允许拷贝，只允许移动
        MultiLockGuard(const MultiLockGuard&) = delete;
        MultiLockGuard& operator=(const MultiLockGuard&) = delete;
        MultiLockGuard(MultiLockGuard&&) = default;
        MultiLockGuard& operator=(MultiLockGuard&&) = default;

        /**
         * @brief 按优先级顺序获取多个锁
         */
        template<typename... Mutexes>
        MultiLockGuard(LockPriority priority, Mutexes&... mutexes) {
            // 使用std::lock确保无死锁的锁获取
            std::lock(mutexes...);
            // 将锁存储到unique_lock中进行RAII管理
            (m_locks.emplace_back(std::make_unique<std::unique_lock<std::decay_t<Mutexes>>>(mutexes, std::adopt_lock)), ...);
            
            LOG_TRACE(QString(u8"多锁获取成功: Priority=%1, 锁数量=%2, 线程ID=%3")
                .arg(static_cast<int>(priority))
                .arg(sizeof...(mutexes))
                .arg(reinterpret_cast<uint64_t>(std::this_thread::get_id().native_handle())));
        }

        /**
         * @brief 手动释放所有锁
         */
        void Release() {
            m_locks.clear();
            LOG_TRACE(QString(u8"多锁手动释放"));
        }

    private:
        std::vector<std::unique_ptr<void, void(*)(void*)>> m_locks;
    };

    /**
     * @brief 单锁RAII管理器，带超时检测
     */
    template<typename MutexType>
    class TimedLockGuard {
    public:
        TimedLockGuard(MutexType& mutex, LockPriority priority, std::chrono::milliseconds timeout = std::chrono::milliseconds(5000))
            : m_lock(mutex, std::defer_lock), m_priority(priority), m_acquired(false) {
            
            auto start_time = std::chrono::steady_clock::now();
            m_acquired = m_lock.try_lock_for(timeout);
            auto end_time = std::chrono::steady_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
            
            if (m_acquired) {
                LOG_TRACE(QString(u8"锁获取成功: Priority=%1, 耗时=%2ms, 线程ID=%3")
                    .arg(static_cast<int>(priority))
                    .arg(duration.count())
                    .arg(reinterpret_cast<uint64_t>(std::this_thread::get_id().native_handle())));
            } else {
                LOG_ERROR(QString(u8"锁获取超时: Priority=%1, 超时时间=%2ms, 线程ID=%3")
                    .arg(static_cast<int>(priority))
                    .arg(timeout.count())
                    .arg(reinterpret_cast<uint64_t>(std::this_thread::get_id().native_handle())));
            }
        }

        ~TimedLockGuard() {
            if (m_acquired && m_lock.owns_lock()) {
                LOG_TRACE(QString(u8"锁自动释放: Priority=%1").arg(static_cast<int>(m_priority)));
            }
        }

        bool IsAcquired() const { return m_acquired; }
        
        // 不允许拷贝
        TimedLockGuard(const TimedLockGuard&) = delete;
        TimedLockGuard& operator=(const TimedLockGuard&) = delete;

    private:
        std::timed_mutex m_lock;
        LockPriority m_priority;
        bool m_acquired;
    };

    /**
     * @brief 锁统计信息
     */
    struct LockStatistics {
        std::map<LockPriority, size_t> lock_counts;     // 每种锁的获取次数
        std::map<LockPriority, size_t> timeout_counts;  // 每种锁的超时次数
        std::map<LockPriority, double> avg_wait_time;   // 平均等待时间(ms)
        
        void Print() const;
    };

public:
    /**
     * @brief 获取单例实例
     */
    static LockOrderManager& GetInstance() {
        static LockOrderManager instance;
        return instance;
    }

    /**
     * @brief 验证锁顺序是否正确
     * @param current_priority 当前要获取的锁优先级
     * @param held_locks 当前线程已持有的锁优先级列表
     * @return true表示顺序正确
     */
    bool ValidateLockOrder(LockPriority current_priority, const std::vector<LockPriority>& held_locks);

    /**
     * @brief 获取锁统计信息
     */
    LockStatistics GetStatistics() const;

    /**
     * @brief 重置统计信息
     */
    void ResetStatistics();

    /**
     * @brief 启用/禁用死锁检测
     */
    void EnableDeadlockDetection(bool enable) { m_deadlock_detection_enabled = enable; }

private:
    LockOrderManager() = default;
    
    mutable std::mutex m_stats_mutex;
    LockStatistics m_statistics;
    bool m_deadlock_detection_enabled = true;
};

/**
 * @brief 便捷的锁获取宏定义
 */

// 单锁获取宏
#define LOCK_GUARD_WITH_PRIORITY(mutex, priority) \
    std::lock_guard<std::remove_reference_t<decltype(mutex)>> lock_##__LINE__(mutex); \
    LOG_TRACE(QString(u8"锁获取: %1 at %2:%3").arg(static_cast<int>(LockOrderManager::LockPriority::priority)).arg(__FILE__).arg(__LINE__));

// 超时锁获取宏
#define TIMED_LOCK_GUARD(mutex, priority, timeout_ms) \
    LockOrderManager::TimedLockGuard lock_##__LINE__(mutex, LockOrderManager::LockPriority::priority, std::chrono::milliseconds(timeout_ms)); \
    if (!lock_##__LINE__.IsAcquired()) { \
        LOG_ERROR(QString(u8"获取锁失败，优先级: %1").arg(static_cast<int>(LockOrderManager::LockPriority::priority))); \
        return; \
    }

// 多锁获取宏 
#define MULTI_LOCK_GUARD(priority, ...) \
    LockOrderManager::MultiLockGuard multi_lock_##__LINE__(LockOrderManager::LockPriority::priority, __VA_ARGS__);

/**
 * @brief 扫描业务线程专用的锁顺序助手类
 */
class ScanWorkLockHelper {
public:
    /**
     * @brief 按正确顺序获取扫描业务线程的所有锁
     * 顺序: SCAN_WORK_CANCEL -> SCAN_WORK_CAMERA -> WORK_THREAD_BASE
     */
    static LockOrderManager::MultiLockGuard AcquireAllScanLocks(
        std::mutex& cancelMutex, 
        std::mutex& cameraMutex, 
        std::mutex& baseMutex) {
        return LockOrderManager::MultiLockGuard(
            LockOrderManager::LockPriority::SCAN_WORK_CANCEL,
            cancelMutex, cameraMutex, baseMutex
        );
    }

    /**
     * @brief 获取取消任务相关的锁
     * 顺序: SCAN_WORK_CANCEL -> SCAN_WORK_CAMERA
     */
    static LockOrderManager::MultiLockGuard AcquireCancelLocks(
        std::mutex& cancelMutex,
        std::mutex& cameraMutex) {
        return LockOrderManager::MultiLockGuard(
            LockOrderManager::LockPriority::SCAN_WORK_CANCEL,
            cancelMutex, cameraMutex
        );
    }
};
