#include "LockOrderManager.h"
#include <algorithm>
#include <QDebug>

bool LockOrderManager::ValidateLockOrder(LockPriority current_priority, const std::vector<LockPriority>& held_locks) {
    if (!m_deadlock_detection_enabled) {
        return true;
    }

    // 检查是否有比当前优先级更低的锁已被持有
    for (LockPriority held_priority : held_locks) {
        if (static_cast<int>(held_priority) > static_cast<int>(current_priority)) {
            LOG_ERROR(QString(u8"锁顺序违规: 试图获取优先级%1的锁，但已持有优先级%2的锁")
                .arg(static_cast<int>(current_priority))
                .arg(static_cast<int>(held_priority)));
            return false;
        }
    }
    return true;
}

LockOrderManager::LockStatistics LockOrderManager::GetStatistics() const {
    std::lock_guard<std::mutex> lock(m_stats_mutex);
    return m_statistics;
}

void LockOrderManager::ResetStatistics() {
    std::lock_guard<std::mutex> lock(m_stats_mutex);
    m_statistics = LockStatistics{};
    LOG_INFO(QString(u8"锁统计信息已重置"));
}

void LockOrderManager::LockStatistics::Print() const {
    LOG_INFO(QString(u8"=== 锁使用统计 ==="));
    
    for (const auto& [priority, count] : lock_counts) {
        auto timeout_it = timeout_counts.find(priority);
        auto avgtime_it = avg_wait_time.find(priority);
        
        size_t timeouts = (timeout_it != timeout_counts.end()) ? timeout_it->second : 0;
        double avg_time = (avgtime_it != avg_wait_time.end()) ? avgtime_it->second : 0.0;
        
        LOG_INFO(QString(u8"锁优先级%1: 获取次数=%2, 超时次数=%3, 平均等待时间=%.2fms")
            .arg(static_cast<int>(priority))
            .arg(count)
            .arg(timeouts)
            .arg(avg_time));
    }
}
